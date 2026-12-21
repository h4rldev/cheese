/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>

#include <cheese/widgets/scrollbar.h>
#include <cheese/widgets/widget.h>

/***********************************/

#define CHEESE_SCROLLBAR_MIN_THUMB 24.0f
#define CHEESE_SCROLLBAR_THICKNESS 12.0f

typedef struct {
  f32 track;
  f32 thumb;
  f32 travel;
  f32 offset;
  f32 max_scroll;
} cheese_scrollbar_layout_t;

static u32 scrollbar_prop_track_color;
static u32 scrollbar_prop_thumb_color;
static u32 scrollbar_prop_track_opacity;
static u32 scrollbar_prop_thumb_opacity;
static u32 scrollbar_prop_thickness;
static u32 scrollbar_prop_min_thumb;
static u32 scrollbar_prop_line_step;

//
//
//

/**
 * @brief Register the scrollbar's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_scrollbar_props(cheese_t *cheese) {
  if (scrollbar_prop_track_color)
    return;

  scrollbar_prop_track_color = cheese_style_prop_register(
      cheese, "scrollbar/track/color", CHEESE_PROP_COLOR);
  scrollbar_prop_thumb_color = cheese_style_prop_register(
      cheese, "scrollbar/thumb/color", CHEESE_PROP_COLOR);
  scrollbar_prop_track_opacity = cheese_style_prop_register(
      cheese, "scrollbar/track/opacity", CHEESE_PROP_F32);
  scrollbar_prop_thumb_opacity = cheese_style_prop_register(
      cheese, "scrollbar/thumb/opacity", CHEESE_PROP_F32);
  scrollbar_prop_thickness = cheese_style_prop_register(
      cheese, "scrollbar/thickness", CHEESE_PROP_F32);
  scrollbar_prop_min_thumb = cheese_style_prop_register(
      cheese, "scrollbar/min_thumb", CHEESE_PROP_F32);
  scrollbar_prop_line_step = cheese_style_prop_register(
      cheese, "scrollbar/line_step", CHEESE_PROP_F32);
}

//
//
//

/**
 * @brief Read the style's minimum thumb length, or the default.
 *
 * @param style The resolved style, or null.
 *
 * @return The minimum thumb length in pixels.
 */

static f32 scrollbar_min_thumb(const cheese_style_t *style) {
  if (!style)
    return CHEESE_SCROLLBAR_MIN_THUMB;

  f32 value = cheese_style_prop_get_f32(style, scrollbar_prop_min_thumb,
                                        CHEESE_SCROLLBAR_MIN_THUMB);
  return htils_max(0.0f, value);
}

//
//
//

/**
 * @brief Read the style's keyboard line step, or the viewport default.
 *
 * @param style The resolved style, or null.
 * @param viewport The visible extent along the scrollbar axis.
 *
 * @return The line step in pixels.
 */

static f32 scrollbar_line_step(const cheese_style_t *style, f32 viewport) {
  f32 fallback = htils_max(1.0f, viewport * 0.1f);
  if (!style)
    return fallback;

  f32 value =
      cheese_style_prop_get_f32(style, scrollbar_prop_line_step, fallback);
  return htils_max(0.0f, value);
}

//
//
//

/**
 * @brief Resolve track, thumb and scroll geometry for one axis.
 * @details The thumb is clamped to a minimum size and its position maps the
 * scroll offset across the remaining track.
 *
 * @param w The scrollbar's width.
 * @param h The scrollbar's height.
 * @param viewport The visible extent along the axis.
 * @param content The total scrollable extent.
 * @param scroll The current offset.
 * @param axis Whether the scrollbar is vertical or horizontal.
 * @param min_thumb The minimum thumb length in pixels.
 * @param out Filled with the resolved geometry.
 */
static void cheese_scrollbar_layout(f32 w, f32 h, f32 viewport, f32 content,
                                    f32 scroll, cheese_scrollbar_axis_t axis,
                                    f32 min_thumb,
                                    cheese_scrollbar_layout_t *out) {
  f32 track = axis == CHEESE_SCROLLBAR_VERTICAL ? h : w;
  f32 max_scroll = htils_max(0.0f, content - viewport);
  f32 ratio = content > 0.0f ? viewport / content : 1.0f;

  f32 thumb = track * ratio;
  thumb = f32_clamp(thumb, htils_min(min_thumb, track), track);

  f32 travel = track - thumb;
  f32 clamped = f32_clamp(scroll, 0.0f, max_scroll);

  out->track = track;
  out->thumb = thumb;
  out->travel = travel;
  out->offset = max_scroll > 0.0f ? (clamped / max_scroll) * travel : 0.0f;
  out->max_scroll = max_scroll;
}

//
//
//

f32 cheese_scrollbar_begin(cheese_t *cheese, const cheese_widget_t *scope,
                           const cheese_style_t *style, cheese_value_t scroll,
                           f32 viewport, f32 content,
                           cheese_scrollbar_axis_t axis, b32 editing) {
  if (!cheese || !scope)
    return cheese_value_f32(scroll);

  cheese_scrollbar_props(cheese);
  f32 min_thumb = scrollbar_min_thumb(style);
  f32 line = scrollbar_line_step(style, viewport);

  f32 v = cheese_value_f32(scroll);
  f32 next = v;
  f32 max_scroll = htils_max(0.0f, content - viewport);

  if (scope->hovered) {
    u32 clicked = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
    if (clicked & CHEESE_MOUSE_LEFT)
      cheese_capture(cheese, scope->id);
  }

  if (cheese_captured(cheese, scope->id)) {
    cheese_scrollbar_layout_t l;
    cheese_scrollbar_layout(scope->w, scope->h, viewport, content, v, axis,
                            min_thumb, &l);

    f32 mouse_x, mouse_y;
    cheese_mouse_local(cheese, &mouse_x, &mouse_y);
    f32 pointer = axis == CHEESE_SCROLLBAR_VERTICAL ? mouse_y - scope->y
                                                    : mouse_x - scope->x;
    f32 target = pointer - l.thumb * 0.5f;
    next = l.travel > 0.0f ? (target / l.travel) * l.max_scroll : 0.0f;
  } else if (editing) {
    if (cheese_key_pressed(cheese, CHEESE_KEY_UP) ||
        cheese_key_pressed(cheese, CHEESE_KEY_LEFT))
      next -= line;
    if (cheese_key_pressed(cheese, CHEESE_KEY_DOWN) ||
        cheese_key_pressed(cheese, CHEESE_KEY_RIGHT))
      next += line;
    if (cheese_key_pressed(cheese, CHEESE_KEY_PAGE_UP))
      next -= viewport;
    if (cheese_key_pressed(cheese, CHEESE_KEY_PAGE_DOWN))
      next += viewport;
  }

  f32 wanted = next;
  next = htils_min(max_scroll, htils_max(0.0f, next));
  if (next != wanted) {
    if (axis == CHEESE_SCROLLBAR_VERTICAL) {
      cheese->overscroll_y = wanted - next;
      cheese->overscroll_state_y = scroll.state;
    } else {
      cheese->overscroll_x = wanted - next;
      cheese->overscroll_state_x = scroll.state;
    }
  }

  if (next != v) {
    v = next;
    cheese_value_set_f32(scroll, v);
  }

  return v;
}

f32 cheese_scrollbar(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t scroll, f32 viewport, f32 content,
                     cheese_scrollbar_axis_t axis) {
  if (!cheese || !cheese->renderer)
    return cheese_value_f32(scroll);

  cheese_widget_t scope;
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_SCROLLBAR, x, y, w, h,
                      &scope);

  cheese_style_t style;
  u32 state = cheese_widget_style(cheese, &scope, CHEESE_ROLE_SCROLLBAR,
                                  classes, 0, &style);
  cheese_scrollbar_props(cheese);

  cheese_style_t track_style = style;
  track_style.bg_color = 0;
  cheese_style_apply_class(cheese, &track_style, CHEESE_CLASS_SCROLLBAR_TRACK);
  cheese_style_t thumb_style = style;
  thumb_style.bg_color = 0;
  cheese_style_apply_class(cheese, &thumb_style, CHEESE_CLASS_SCROLLBAR_THUMB);

  cheese_color_t track_color =
      cheese_style_prop_get_color(&track_style, scrollbar_prop_track_color, 0);
  if (track_color == 0)
    track_color = track_style.bg_color ? track_style.bg_color : style.bg_color;
  if (track_color == 0)
    track_color = cheese_color_rgb(40, 40, 40);

  cheese_color_t thumb_color =
      cheese_style_prop_get_color(&thumb_style, scrollbar_prop_thumb_color, 0);
  if (thumb_color == 0)
    thumb_color = thumb_style.bg_color
                      ? thumb_style.bg_color
                      : (thumb_style.text_color ? thumb_style.text_color
                                                : style.text_color);
  if (thumb_color == 0)
    thumb_color = cheese_color_rgb(255, 255, 255);

  f32 track_whole = cheese_style_get_opacity(cheese, &track_style);
  f32 track_alpha = cheese_style_prop_get_f32(
      &track_style, scrollbar_prop_track_opacity, track_whole);
  f32 thumb_whole = cheese_style_get_opacity(cheese, &thumb_style);
  f32 thumb_alpha = cheese_style_prop_get_f32(
      &thumb_style, scrollbar_prop_thumb_opacity, thumb_whole);

  cheese_widget_cursor(cheese, &scope, &style, CHEESE_CURSOR_DEFAULT);

  b32 disabled = (state & CHEESE_STATE_DISABLED) != 0;
  b32 editing = !disabled && cheese->edit_id && cheese->edit_id == scope.id;
  u32 clicked = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;

  if (!disabled && scope.hovered && (clicked & CHEESE_MOUSE_LEFT)) {
    cheese->focus_id = scope.id;
    cheese->edit_id = scope.id;
    editing = true;
  }

  if (!disabled && scope.focused && !editing &&
      cheese_widget_activated(cheese, &scope)) {
    cheese->edit_id = scope.id;
    editing = true;
  }

  if (editing && cheese_key_pressed(cheese, CHEESE_KEY_ESCAPE)) {
    cheese->edit_id = 0;
    editing = false;
  }

  f32 v;
  if (disabled) {
    editing = false;
    v = htils_min(htils_max(0.0f, content - viewport),
                  htils_max(0.0f, cheese_value_f32(scroll)));
  } else
    v = cheese_scrollbar_begin(cheese, &scope, &style, scroll, viewport,
                               content, axis, editing);

  cheese_scrollbar_layout_t l;
  cheese_scrollbar_layout(w, h, viewport, content, v, axis,
                          scrollbar_min_thumb(&style), &l);

  f32 fraction = l.max_scroll > 0.0f ? v / l.max_scroll : 0.0f;
  const cstr *value_str =
      cheese_semantics_format(cheese, "%d%%", (i32)(fraction * 100.0f + 0.5f));

  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_SCROLLBAR, null, value_str,
                     state & CHEESE_STATE_DISABLED, &scope);

  cheese_draw_bg(cheese, &track_style, x, y, w, h, track_color, state,
                 track_alpha);

  f32 tx = x, ty = y, tw = w, th = h;
  if (axis == CHEESE_SCROLLBAR_VERTICAL) {
    ty = y + l.offset;
    th = l.thumb;
  } else {
    tx = x + l.offset;
    tw = l.thumb;
  }

  cheese_draw_bg(cheese, &thumb_style, tx, ty, tw, th, thumb_color, state,
                 thumb_alpha);
  cheese_widget_draw_border(cheese, &scope, &style);
  return v;
}

f32 cheese_scrollbar_auto(cheese_t *cheese, const cstr *classes,
                          cheese_semantics_t semantics, cheese_value_t scroll,
                          f32 viewport, f32 content,
                          cheese_scrollbar_axis_t axis) {
  cheese_layout_t *layout = cheese_current_layout(cheese);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_SCROLLBAR, classes,
                              null);
  cheese_scrollbar_props(cheese);
  f32 thickness = cheese_style_prop_get_f32(&style, scrollbar_prop_thickness,
                                            CHEESE_SCROLLBAR_THICKNESS);
  if (thickness < 0.0f)
    thickness = 0.0f;

  f32 w, h;
  if (axis == CHEESE_SCROLLBAR_VERTICAL) {
    w = thickness;
    h = layout->height > 0.0f ? layout->height : 100.0f;
  } else {
    w = layout->width > 0.0f ? layout->width : 100.0f;
    h = thickness;
  }

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return cheese_scrollbar(cheese, classes, semantics, x, y, w, h, scroll,
                          viewport, content, axis);
}

void cheese_scrollbar_set_track_color(cheese_t *cheese, cheese_style_t *style,
                                      cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_color(cheese, style, scrollbar_prop_track_color, color);
}

void cheese_scrollbar_set_thumb_color(cheese_t *cheese, cheese_style_t *style,
                                      cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_color(cheese, style, scrollbar_prop_thumb_color, color);
}

void cheese_scrollbar_set_track_opacity(cheese_t *cheese, cheese_style_t *style,
                                        f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_f32(cheese, style, scrollbar_prop_track_opacity,
                            opacity);
}

void cheese_scrollbar_set_thumb_opacity(cheese_t *cheese, cheese_style_t *style,
                                        f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_f32(cheese, style, scrollbar_prop_thumb_opacity,
                            opacity);
}

void cheese_scrollbar_set_thickness(cheese_t *cheese, cheese_style_t *style,
                                    f32 thickness) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_f32(cheese, style, scrollbar_prop_thickness, thickness);
}

void cheese_scrollbar_set_min_thumb(cheese_t *cheese, cheese_style_t *style,
                                    f32 min_thumb) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_f32(cheese, style, scrollbar_prop_min_thumb,
                            min_thumb < 0.0f ? 0.0f : min_thumb);
}

void cheese_scrollbar_set_line_step(cheese_t *cheese, cheese_style_t *style,
                                    f32 step) {
  if (!cheese || !style)
    return;

  cheese_scrollbar_props(cheese);
  cheese_style_prop_set_f32(cheese, style, scrollbar_prop_line_step,
                            step < 0.0f ? 0.0f : step);
}
