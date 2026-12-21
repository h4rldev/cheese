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
#include <cheese/render/font.h>

#include <cheese/widgets/slider.h>
#include <cheese/widgets/widget.h>

/***********************************/

static u32 slider_prop_track_color;
static u32 slider_prop_fill_color;
static u32 slider_prop_thumb_color;
static u32 slider_prop_thumb_radius;
static u32 slider_prop_thumb_size;
static u32 slider_prop_thumb_width;
static u32 slider_prop_thumb_height;
static u32 slider_prop_step;
static u32 slider_prop_track_opacity;
static u32 slider_prop_fill_opacity;
static u32 slider_prop_fill_gradient;

/**
 * @brief Register the slider's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_slider_props(cheese_t *cheese) {
  if (slider_prop_thumb_color)
    return;

  slider_prop_track_color = cheese_style_prop_register(
      cheese, "slider/track/color", CHEESE_PROP_COLOR);
  slider_prop_fill_color = cheese_style_prop_register(
      cheese, "slider/fill/color", CHEESE_PROP_COLOR);
  slider_prop_thumb_color = cheese_style_prop_register(
      cheese, "slider/thumb/color", CHEESE_PROP_COLOR);
  slider_prop_thumb_radius = cheese_style_prop_register(
      cheese, "slider/thumb/radius", CHEESE_PROP_F32);
  slider_prop_thumb_size =
      cheese_style_prop_register(cheese, "slider/thumb/size", CHEESE_PROP_F32);
  slider_prop_thumb_width =
      cheese_style_prop_register(cheese, "slider/thumb/width", CHEESE_PROP_F32);
  slider_prop_thumb_height = cheese_style_prop_register(
      cheese, "slider/thumb/height", CHEESE_PROP_F32);
  slider_prop_step =
      cheese_style_prop_register(cheese, "slider/step", CHEESE_PROP_F32);
  slider_prop_track_opacity = cheese_style_prop_register(
      cheese, "slider/track/opacity", CHEESE_PROP_F32);
  slider_prop_fill_opacity = cheese_style_prop_register(
      cheese, "slider/fill/opacity", CHEESE_PROP_F32);
  slider_prop_fill_gradient = cheese_style_prop_register(
      cheese, "slider/fill/gradient", CHEESE_PROP_PTR);
}

//
//
//

f32 cheese_slider_begin(cheese_t *cheese, const cheese_widget_t *scope,
                        cheese_value_t value, f32 step, b32 editing) {
  if (!cheese || !scope)
    return cheese_value_f32(value);

  f32 v = htils_min(1.0f, htils_max(0.0f, cheese_value_f32(value)));
  if (scope->hovered) {
    u32 clicked = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
    if (clicked & CHEESE_MOUSE_LEFT)
      cheese_capture(cheese, scope->id);
  }

  if (cheese_captured(cheese, scope->id)) {
    f32 mouse_x, mouse_y;
    cheese_mouse_local(cheese, &mouse_x, &mouse_y);
    f32 tracked = (mouse_x - scope->x) / (scope->w > 0.0f ? scope->w : 1.0f);
    tracked = htils_min(1.0f, htils_max(0.0f, tracked));
    if (tracked != v) {
      v = tracked;
      cheese_value_set_f32(value, v);
    }
  }

  if (editing) {
    if (cheese_key_pressed(cheese, CHEESE_KEY_LEFT)) {
      v = htils_max(0.0f, v - step);
      cheese_value_set_f32(value, v);
    }
    if (cheese_key_pressed(cheese, CHEESE_KEY_RIGHT)) {
      v = htils_min(1.0f, v + step);
      cheese_value_set_f32(value, v);
    }
  }
  return v;
}

f32 cheese_slider(cheese_t *cheese, const cstr *classes,
                  cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                  cheese_value_t value) {
  if (!cheese || !cheese->renderer)
    return 0.0f;

  cheese_widget_t scope;
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_SLIDER, x, y, w, h,
                      &scope);

  cheese_style_t style;
  u32 state = cheese_widget_style(cheese, &scope, CHEESE_ROLE_SLIDER, classes,
                                  0, &style);
  cheese_slider_props(cheese);

  cheese_color_t track = cheese_style_prop_get_color(
      &style, slider_prop_track_color, style.bg_color);
  if (track == 0)
    track = cheese_color_rgba(40, 40, 40, 255);

  cheese_color_t fill = cheese_style_prop_get_color(
      &style, slider_prop_fill_color, style.text_color);
  if (fill == 0)
    fill = cheese_color_rgba(255, 255, 255, 255);

  f32 whole = cheese_style_get_opacity(cheese, &style);
  f32 track_alpha =
      cheese_style_prop_get_f32(&style, slider_prop_track_opacity, whole);
  f32 fill_alpha =
      cheese_style_prop_get_f32(&style, slider_prop_fill_opacity, whole);

  f32 knob =
      cheese_style_prop_get_f32(&style, slider_prop_thumb_size, h * 1.6f);
  f32 thumb_w =
      cheese_style_prop_get_f32(&style, slider_prop_thumb_width, knob);
  f32 thumb_h =
      cheese_style_prop_get_f32(&style, slider_prop_thumb_height, knob);
  if (thumb_w < 0.0f)
    thumb_w = 0.0f;
  if (thumb_h < 0.0f)
    thumb_h = 0.0f;

  f32 step = cheese_style_prop_get_f32(&style, slider_prop_step, 0.05f);
  if (step < 0.0f)
    step = 0.0f;

  cheese_corners_t thumb_radius = cheese_style_get_corner_radii(&style);
  f32 radius =
      cheese_style_prop_get_f32(&style, slider_prop_thumb_radius, -1.0f);
  if (radius >= 0.0f)
    thumb_radius = (cheese_corners_t){radius, radius, radius, radius};
  f32 limit = htils_min(thumb_w, thumb_h) * 0.5f;
  thumb_radius.top_left =
      htils_max(0.0f, htils_min(thumb_radius.top_left, limit));
  thumb_radius.top_right =
      htils_max(0.0f, htils_min(thumb_radius.top_right, limit));
  thumb_radius.bottom_left =
      htils_max(0.0f, htils_min(thumb_radius.bottom_left, limit));
  thumb_radius.bottom_right =
      htils_max(0.0f, htils_min(thumb_radius.bottom_right, limit));

  cheese_style_t thumb_style = style;
  thumb_style.bg_color = 0;
  cheese_style_apply_class(cheese, &thumb_style, CHEESE_CLASS_SLIDER_THUMB);

  cheese_color_t thumb_prop =
      cheese_style_prop_get_color(&style, slider_prop_thumb_color, 0);
  cheese_color_t thumb = thumb_prop;
  if (thumb == 0)
    thumb = thumb_style.bg_color ? thumb_style.bg_color : fill;

  cheese_style_set_corner_radii(
      &thumb_style, thumb_radius.top_left, thumb_radius.top_right,
      thumb_radius.bottom_left, thumb_radius.bottom_right);

  cheese_widget_cursor(cheese, &scope, &style, CHEESE_CURSOR_POINTER);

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
    v = htils_min(1.0f, htils_max(0.0f, cheese_value_f32(value)));
  } else
    v = cheese_slider_begin(cheese, &scope, value, step, editing);

  u32 extra = state & CHEESE_STATE_DISABLED;
  if (!disabled && cheese_captured(cheese, scope.id))
    extra |= CHEESE_STATE_ACTIVE;

  const cstr *value_str =
      cheese_semantics_format(cheese, "%d%%", (i32)(v * 100.0f + 0.5f));

  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_SLIDER, null, value_str,
                     extra, &scope);

  cheese_draw_bg(cheese, &style, x, y, w, h, track, state, track_alpha);

  if (v > 0.0f)
    cheese_draw_fill(cheese, &style, x, y, w * v, h, fill,
                     slider_prop_fill_gradient, state, fill_alpha);

  cheese_widget_draw_border(cheese, &scope, &style);

  f32 thumb_alpha = cheese_style_get_opacity(cheese, &thumb_style);
  cheese_draw_bg(cheese, &thumb_style, x + w * v - thumb_w * 0.5f,
                 y + (h - thumb_h) * 0.5f, thumb_w, thumb_h, thumb, state,
                 thumb_alpha);

  cheese_widget_draw_focus_ring(cheese, &scope, &style);
  return v;
}

f32 cheese_slider_auto(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, cheese_value_t value) {
  cheese_layout_t *layout = cheese_current_layout(cheese);

  f32 w = layout->width > 0.0f ? layout->width : 100.0f;
  f32 h = 16.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return cheese_slider(cheese, classes, semantics, x, y, w, h, value);
}

void cheese_slider_set_fill_gradient(cheese_t *cheese, cheese_style_t *style,
                                     cheese_gradient_t gradient) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_gradient(cheese, style, slider_prop_fill_gradient,
                                 gradient);
}

void cheese_slider_set_track_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_color(cheese, style, slider_prop_track_color, color);
}

void cheese_slider_set_track_opacity(cheese_t *cheese, cheese_style_t *style,
                                     f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_track_opacity, opacity);
}

void cheese_slider_set_fill_color(cheese_t *cheese, cheese_style_t *style,
                                  cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_color(cheese, style, slider_prop_fill_color, color);
}

void cheese_slider_set_fill_opacity(cheese_t *cheese, cheese_style_t *style,
                                    f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_fill_opacity, opacity);
}

void cheese_slider_set_thumb_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_color(cheese, style, slider_prop_thumb_color, color);
}

void cheese_slider_set_thumb_radius(cheese_t *cheese, cheese_style_t *style,
                                    f32 radius) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_thumb_radius, radius);
}

void cheese_slider_set_thumb_size(cheese_t *cheese, cheese_style_t *style,
                                  f32 size) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_thumb_size, size);
}

void cheese_slider_set_thumb_width(cheese_t *cheese, cheese_style_t *style,
                                   f32 width) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_thumb_width, width);
}

void cheese_slider_set_thumb_height(cheese_t *cheese, cheese_style_t *style,
                                    f32 height) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_thumb_height, height);
}

void cheese_slider_set_step(cheese_t *cheese, cheese_style_t *style, f32 step) {
  if (!cheese || !style)
    return;

  cheese_slider_props(cheese);
  cheese_style_prop_set_f32(cheese, style, slider_prop_step, step);
}
