/***********************************/

#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

#include <cheese/style/align.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/widgets/toggle.h>
#include <cheese/widgets/widget.h>

/***********************************/

#define CHEESE_TOGGLE_GAP 8.0f

static u32 toggle_prop_gap;
static u32 toggle_prop_indicator_scale;
static u32 toggle_prop_checkbox_check;
static u32 toggle_prop_radio_dot;

/**
 * @brief Register the toggle's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_toggle_props(cheese_t *cheese) {
  if (toggle_prop_gap)
    return;

  toggle_prop_gap =
      cheese_style_prop_register(cheese, "toggle/gap", CHEESE_PROP_F32);
  toggle_prop_indicator_scale = cheese_style_prop_register(
      cheese, "toggle/indicator/scale", CHEESE_PROP_F32);
  toggle_prop_checkbox_check = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_CHECKBOX_CHECK, CHEESE_PROP_CALLBACK,
      sizeof(cheese_mark_painter_t));
  toggle_prop_radio_dot = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_RADIO_DOT, CHEESE_PROP_CALLBACK,
      sizeof(cheese_mark_painter_t));
}

//
//
//

void cheese_toggle_begin(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, cheese_role_t role,
                         f32 x, f32 y, cheese_value_t label,
                         cheese_font_t *font, cheese_toggle_t *out) {
  cheese_toggle_props(cheese);

  cheese_style_t base;
  cheese_style_resolve_scoped(cheese, &base, role, classes, null);

  f32 line_height = 16.0f;
  f32 baseline_offset = 0.0f;
  if (font) {
    line_height = cheese_text_line_height(cheese, &base, font);
    baseline_offset = cheese_text_baseline_offset(cheese, &base, font);
  }

  f32 scale =
      cheese_style_prop_get_f32(&base, toggle_prop_indicator_scale, 0.8f);
  if (scale < 0.0f)
    scale = 0.0f;
  f32 gap =
      cheese_style_prop_get_f32(&base, toggle_prop_gap, CHEESE_TOGGLE_GAP);
  if (gap < 0.0f)
    gap = 0.0f;

  const cstr *label_cstr = cheese_value_str(label);
  string label_view =
      label_cstr[0] != '\0' ? HTILS_STR_SLICE(label_cstr) : (string){0};

  f32 indicator = line_height * scale;
  f32 text_w = (font && label_cstr[0] != '\0')
                   ? cheese_text_measure(cheese, &base, font, &label_view)
                   : 0.0f;
  f32 total_w = indicator + (text_w > 0.0f ? text_w + gap : 0.0f);
  f32 total_h = text_w > 0.0f ? htils_max(indicator, line_height) : indicator;

  out->x = x;
  out->y = y;
  out->total_w = total_w;
  out->total_h = total_h;
  out->indicator = indicator;
  out->indicator_y = y + (total_h - indicator) * 0.5f;
  out->line_height = line_height;
  out->baseline_offset = baseline_offset;
  out->label_w = text_w;
  out->gap = gap;
  out->label = label_cstr;
  out->label_str = label_view;

  cheese_widget_t scope;
  cheese_widget_begin(cheese, semantics, role, x, y, total_w, total_h, &scope);

  u32 state =
      cheese_widget_style(cheese, &scope, role, classes, 0, &out->style);
  b32 disabled = (state & CHEESE_STATE_DISABLED) != 0;
  out->hovered = !disabled && scope.hovered;
  out->focused = !disabled && scope.focused;
  out->activated = !disabled && cheese_widget_activated(cheese, &scope);
  out->state = state;

  cheese_widget_cursor(cheese, &scope, &out->style, CHEESE_CURSOR_POINTER);
}

i32 cheese_toggle_emit(cheese_t *cheese, cheese_semantics_t semantics,
                       const cheese_toggle_t *toggle, cheese_role_t role,
                       b32 chosen) {
  cheese_widget_t scope = {
      .x = toggle->x,
      .y = toggle->y,
      .w = toggle->total_w,
      .h = toggle->total_h,
      .state = toggle->state,
  };

  return cheese_widget_emit(cheese, semantics, role, toggle->label, null,
                            (chosen ? CHEESE_STATE_CHECKED : 0) |
                                (toggle->state & CHEESE_STATE_DISABLED),
                            &scope);
}

void cheese_toggle_label(cheese_t *cheese, const cheese_toggle_t *toggle,
                         cheese_font_t *font, cheese_color_t color) {
  if (!font || toggle->label_str.len == 0)
    return;

  f32 box_x = toggle->x + toggle->indicator + toggle->gap;
  f32 box_w = toggle->total_w - toggle->indicator - toggle->gap;
  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &toggle->style, cheese->core_props.text_align, CHEESE_ALIGN_START);
  cheese_text_direction_t dir =
      cheese_text_direction(cheese, &toggle->style, CHEESE_TEXT_DIRECTION_AUTO);
  f32 text_x =
      cheese_text_align_x_dir(align, dir, box_x, box_w, toggle->label_w);
  f32 text_y = toggle->y + (toggle->total_h - toggle->line_height) * 0.5f +
               toggle->baseline_offset;

  cheese_draw_text(cheese, text_x, text_y, &toggle->label_str, font, color,
                   1.0f);
}

b32 cheese_checkbox(cheese_t *cheese, const cstr *classes,
                    cheese_semantics_t semantics, f32 x, f32 y,
                    cheese_value_t checked, cheese_value_t label,
                    cheese_font_t *font) {
  b32 value = cheese_value_b32(checked);
  b32 result = value;

  cheese_toggle_t toggle;
  cheese_toggle_begin(cheese, classes, semantics, CHEESE_ROLE_CHECKBOX, x, y,
                      label, font, &toggle);

  if (toggle.activated)
    result = !value;

  if (result != value)
    cheese_value_set_b32(checked, result);

  cheese_toggle_emit(cheese, semantics, &toggle, CHEESE_ROLE_CHECKBOX, result);

  const cheese_style_t *style = &toggle.style;
  cheese_color_t box_color = style->bg_color;
  if (box_color == 0)
    box_color = cheese_color_rgba(255, 255, 255, 255);
  cheese_color_t text_color = style->text_color;
  if (text_color == 0)
    text_color = 0xFF000000;

  f32 box = toggle.indicator;
  f32 iy = toggle.indicator_y;

  cheese_draw_bg(cheese, style, x, iy, box, box, box_color, toggle.state,
                 cheese_style_get_opacity(cheese, style));
  cheese_draw_border(cheese, style, x, iy, box, box);

  if (result) {
    cheese_mark_painter_t painter = cheese_style_prop_get_mark(
        style, toggle_prop_checkbox_check, (cheese_mark_painter_t){0});
    cheese_mark_ctx_t ctx = {
        .x = x,
        .y = iy,
        .w = box,
        .h = box,
        .color = text_color,
        .style = style,
        .state = toggle.state | CHEESE_STATE_CHECKED,
        .active = true,
    };

    if (!painter.draw || !painter.draw(cheese, &ctx, painter.userdata)) {
      string_slice check_view = HTILS_STR_SLICE("\u2713");
      cheese_draw_text_box(cheese, style, x, iy, box, box, &check_view, font,
                           text_color, CHEESE_ALIGN_CENTER,
                           CHEESE_ALIGN_CENTER);
    }
  }

  cheese_toggle_label(cheese, &toggle, font, text_color);

  if (toggle.focused)
    cheese_draw_focus_ring(cheese, style, toggle.x, toggle.y, toggle.total_w,
                           toggle.total_h);

  return result;
}

b32 cheese_checkbox_auto(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, cheese_value_t checked,
                         cheese_value_t label, cheese_font_t *font) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_CHECKBOX, classes,
                              null);
  cheese_toggle_props(cheese);

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);
  f32 scale =
      cheese_style_prop_get_f32(&style, toggle_prop_indicator_scale, 0.8f);
  if (scale < 0.0f)
    scale = 0.0f;

  f32 spacing =
      cheese_style_prop_get_f32(&style, toggle_prop_gap, CHEESE_TOGGLE_GAP);
  if (spacing < 0.0f)
    spacing = 0.0f;

  const cstr *label_cstr = cheese_value_str(label);
  string_slice label_view = HTILS_STR_SLICE(label_cstr);

  f32 box_size = line_height * scale;
  f32 text_w = (font && label_cstr[0] != '\0')
                   ? cheese_text_measure(cheese, &style, font, &label_view)
                   : 0.0f;
  f32 total_w = box_size + (text_w > 0.0f ? text_w + spacing : 0.0f);
  f32 total_h = text_w > 0.0f ? htils_max(box_size, line_height) : box_size;

  f32 x, y;
  cheese_layout_place(cheese, &total_w, &total_h, &x, &y);
  return cheese_checkbox(cheese, classes, semantics, x, y, checked, label,
                         font);
}

b32 cheese_radio(cheese_t *cheese, const cstr *classes,
                 cheese_semantics_t semantics, f32 x, f32 y,
                 cheese_value_t selected, i32 index, cheese_value_t label,
                 cheese_font_t *font) {
  i32 current = cheese_value_i32(selected);
  b32 chosen = current == index;

  cheese_toggle_t toggle;
  cheese_toggle_begin(cheese, classes, semantics, CHEESE_ROLE_RADIO, x, y,
                      label, font, &toggle);

  if (toggle.activated) {
    cheese_value_set_i32(selected, index);
    chosen = true;
  }

  cheese_toggle_emit(cheese, semantics, &toggle, CHEESE_ROLE_RADIO, chosen);

  const cheese_style_t *style = &toggle.style;
  cheese_color_t box_color = style->bg_color;
  if (box_color == 0)
    box_color = cheese_color_rgba(255, 255, 255, 255);
  cheese_color_t text_color = style->text_color;
  if (text_color == 0)
    text_color = 0xFF000000;

  f32 dot = toggle.indicator;
  f32 iy = toggle.indicator_y;

  cheese_style_t disc = *style;
  /* The disc fill is nearly the surface color; the theme's border is what
     makes an unselected radio visible. */
  cheese_style_set_corner_radius_uniform(&disc, dot * 0.5f);
  cheese_draw_bg(cheese, &disc, x, iy, dot, dot, box_color, toggle.state,
                 cheese_style_get_opacity(cheese, &disc));
  cheese_draw_border(cheese, &disc, x, iy, dot, dot);

  if (chosen) {
    f32 inner_size = dot * 0.5f;
    f32 inner_x = x + (dot - inner_size) * 0.5f;
    f32 inner_y = iy + (dot - inner_size) * 0.5f;
    cheese_mark_painter_t painter = cheese_style_prop_get_mark(
        style, toggle_prop_radio_dot, (cheese_mark_painter_t){0});
    cheese_mark_ctx_t ctx = {
        .x = inner_x,
        .y = inner_y,
        .w = inner_size,
        .h = inner_size,
        .color = text_color,
        .style = style,
        .state = toggle.state | CHEESE_STATE_CHECKED,
        .active = true,
    };

    if (!painter.draw || !painter.draw(cheese, &ctx, painter.userdata)) {
      f32 inner_radius = inner_size * 0.5f;
      cheese_corners_t inner = {inner_radius, inner_radius, inner_radius,
                                inner_radius};
      cheese_draw_rect_solid(cheese, inner, inner_x, inner_y, inner_size,
                             inner_size, text_color);
    }
  }

  cheese_toggle_label(cheese, &toggle, font, text_color);
  if (toggle.focused)
    cheese_draw_focus_ring(cheese, style, toggle.x, toggle.y, toggle.total_w,
                           toggle.total_h);

  return chosen;
}

b32 cheese_radio_auto(cheese_t *cheese, const cstr *classes,
                      cheese_semantics_t semantics, cheese_value_t selected,
                      i32 index, cheese_value_t label, cheese_font_t *font) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_RADIO, classes, null);
  cheese_toggle_props(cheese);

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);

  f32 scale =
      cheese_style_prop_get_f32(&style, toggle_prop_indicator_scale, 0.8f);
  if (scale < 0.0f)
    scale = 0.0f;

  f32 gap =
      cheese_style_prop_get_f32(&style, toggle_prop_gap, CHEESE_TOGGLE_GAP);
  if (gap < 0.0f)
    gap = 0.0f;

  f32 dot = line_height * scale;
  const cstr *label_cstr = cheese_value_str(label);
  string_slice label_view = HTILS_STR_SLICE(label_cstr);
  f32 text_w = (font && label_cstr[0] != '\0')
                   ? cheese_text_measure(cheese, &style, font, &label_view)
                   : 0.0f;

  f32 total_w = dot + (text_w > 0.0f ? text_w + gap : 0.0f);
  f32 total_h = text_w > 0.0f ? htils_max(dot, line_height) : dot;

  f32 x, y;
  cheese_layout_place(cheese, &total_w, &total_h, &x, &y);

  return cheese_radio(cheese, classes, semantics, x, y, selected, index, label,
                      font);
}

void cheese_toggle_set_gap(cheese_t *cheese, cheese_style_t *style, f32 gap) {
  if (!cheese || !style)
    return;

  cheese_toggle_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toggle_prop_gap, gap);
}

void cheese_toggle_set_indicator_scale(cheese_t *cheese, cheese_style_t *style,
                                       f32 scale) {
  if (!cheese || !style)
    return;

  cheese_toggle_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toggle_prop_indicator_scale, scale);
}

void cheese_checkbox_set_check(cheese_t *cheese, cheese_style_t *style,
                               cheese_mark_painter_t painter) {
  if (!cheese || !style)
    return;

  cheese_toggle_props(cheese);
  if (!painter.draw) {
    cheese_style_prop_remove(cheese, style, toggle_prop_checkbox_check);
    return;
  }

  cheese_style_prop_set_mark(cheese, style, toggle_prop_checkbox_check,
                             painter);
}

void cheese_radio_set_dot(cheese_t *cheese, cheese_style_t *style,
                          cheese_mark_painter_t painter) {
  if (!cheese || !style)
    return;

  cheese_toggle_props(cheese);
  if (!painter.draw) {
    cheese_style_prop_remove(cheese, style, toggle_prop_radio_dot);
    return;
  }

  cheese_style_prop_set_mark(cheese, style, toggle_prop_radio_dot, painter);
}
