/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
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

#include <cheese/widgets/tabs.h>
#include <cheese/widgets/widget.h>

/***********************************/

static u32 tabs_prop_selected_opacity;
static u32 tabs_prop_selected_gradient;
static u32 tabs_prop_background_opacity;
static u32 tabs_prop_tab_min_width;
static u32 tabs_prop_indicator_height;
static u32 tabs_prop_indicator_color;

/**
 * @brief Register the tab bar's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_tabs_props(cheese_t *cheese) {
  if (tabs_prop_selected_opacity)
    return;

  tabs_prop_selected_opacity = cheese_style_prop_register(
      cheese, "tabs/selected/opacity", CHEESE_PROP_F32);
  tabs_prop_selected_gradient = cheese_style_prop_register(
      cheese, "tabs/selected/gradient", CHEESE_PROP_PTR);
  tabs_prop_background_opacity = cheese_style_prop_register(
      cheese, "tabs/background/opacity", CHEESE_PROP_F32);
  tabs_prop_tab_min_width =
      cheese_style_prop_register(cheese, "tabs/tab/min_width", CHEESE_PROP_F32);
  tabs_prop_indicator_height = cheese_style_prop_register(
      cheese, "tabs/indicator/height", CHEESE_PROP_F32);
  tabs_prop_indicator_color = cheese_style_prop_register(
      cheese, "tabs/indicator/color", CHEESE_PROP_COLOR);
}

//
//
//

i32 cheese_tab_bar(cheese_t *cheese, const cstr *classes,
                   cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                   cheese_value_t selected, const cstr *const *labels,
                   u32 count, cheese_font_t *font) {
  if (!cheese || !cheese->renderer || count == 0)
    return 0;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_TAB, classes, null);

  cheese_tabs_props(cheese);
  f32 line_height = cheese_text_line_height(cheese, &style, font);

  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_CENTER);

  f32 min_width =
      cheese_style_prop_get_f32(&style, tabs_prop_tab_min_width, 24.0f);
  if (min_width < 0.0f)
    min_width = 0.0f;

  i32 sel = cheese_value_i32(selected);
  if (sel < 0)
    sel = 0;
  if ((u32)sel >= count)
    sel = (i32)count - 1;

  f32 pad_x = cheese_style_get_pad_left(&style) >= 0.0f
                  ? cheese_style_get_pad_left(&style)
                  : 12.0f;

  f32 *tab_w = arena_alloc(cheese->frame_arena, f32, count);
  f32 total = 0.0f;
  for (u32 i = 0; i < count; i++) {
    const cstr *label = labels[i] ? labels[i] : "";
    string *label_str = string_from_cstr(cheese->frame_arena, label);
    f32 text_w = (font && label[0])
                     ? cheese_text_measure(cheese, &style, font, label_str)
                     : 0.0f;

    tab_w[i] = text_w + pad_x * 2.0f;
    if (tab_w[i] < min_width)
      tab_w[i] = min_width;
    total += tab_w[i];
  }
  if (w > 0.0f && total < w) {
    f32 extra = (w - total) / (f32)count;
    for (u32 i = 0; i < count; i++)
      tab_w[i] += extra;
  }

  cheese_color_t bg = style.bg_color;
  cheese_color_t hover = style.hover_color ? style.hover_color : 0x403B82F6;
  cheese_color_t accent = style.focus_color ? style.focus_color : 0xFFFFFFFF;
  cheese_color_t text_color = style.text_color ? style.text_color : 0xFF000000;

  f32 whole =
      cheese_style_prop_get_f32(&style, cheese->core_props.opacity, 1.0f);
  f32 selected_alpha =
      cheese_style_prop_get_f32(&style, tabs_prop_selected_opacity, whole);
  f32 bg_alpha =
      cheese_style_prop_get_f32(&style, tabs_prop_background_opacity, whole);

  f32 tx = x;
  f32 indicator_x = 0.0f;
  f32 indicator_w = 0.0f;
  for (u32 i = 0; i < count; i++) {
    const cstr *label = labels[i] ? labels[i] : "";
    b32 is_sel = (i32)i == sel;

    cheese_semantics_t tab_sem = {.key = label};

    cheese_widget_t scope;
    cheese_widget_begin(cheese, tab_sem, CHEESE_ROLE_TAB, tx, y, tab_w[i], h,
                        &scope);

    if (scope.hovered) {
      i32 cursor = cheese_style_get_cursor(cheese, &style);
      cheese_cursor_request(cheese, cursor >= 0 ? (cheese_cursor_t)cursor
                                                : CHEESE_CURSOR_POINTER);
    }

    if (is_sel || scope.hovered)
      cheese_draw_fill(cheese, &style, tx, y, tab_w[i], h, hover,
                       is_sel ? tabs_prop_selected_gradient : 0, 0,
                       is_sel ? selected_alpha : bg_alpha);
    else if (bg)
      cheese_draw_bg(cheese, &style, tx, y, tab_w[i], h, bg, 0, bg_alpha);

    if (font && label[0]) {
      string *label_str = string_from_cstr(cheese->frame_arena, label);
      f32 text_w = cheese_text_measure(cheese, &style, font, label_str);
      f32 ty = y + h * 0.5f + line_height * 0.25f;
      f32 text_x = cheese_text_align_x_dir(
          align,
          cheese_text_direction(cheese, &style, CHEESE_TEXT_DIRECTION_AUTO), tx,
          tab_w[i], text_w);
      cheese_draw_text(cheese, text_x, ty, label_str, font, text_color, 1.0f);
    }

    if (is_sel) {
      indicator_x = tx;
      indicator_w = tab_w[i];
    }

    cheese_widget_emit(cheese, tab_sem, CHEESE_ROLE_TAB, label, null,
                       is_sel ? CHEESE_STATE_CHECKED : 0, &scope);

    if (cheese_widget_activated(cheese, &scope)) {
      sel = (i32)i;
      cheese_value_set_i32(selected, sel);
    }

    if (scope.focused)
      cheese_draw_focus_ring(cheese, &style, tx, y, tab_w[i], h);

    tx += tab_w[i];
  }

  f32 indicator_h =
      cheese_style_prop_get_f32(&style, tabs_prop_indicator_height, 2.0f);
  if (indicator_h < 0.0f)
    indicator_h = 0.0f;
  cheese_color_t indicator_color =
      cheese_style_prop_get_color(&style, tabs_prop_indicator_color, accent);
  cheese_draw_rect(cheese, (cheese_corners_t){0, 0, 0, 0}, indicator_x,
                   y + h - indicator_h, indicator_w, indicator_h,
                   cheese_gradient_solid(indicator_color));

  return sel;
}

i32 cheese_tab_bar_auto(cheese_t *cheese, const cstr *classes,
                        cheese_semantics_t semantics, cheese_value_t selected,
                        const cstr *const *labels, u32 count,
                        cheese_font_t *font) {

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_TAB, classes, null);

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);

  f32 pad_y = cheese_style_get_pad_top(&style) >= 0.0f
                  ? cheese_style_get_pad_top(&style)
                  : 6.0f;

  cheese_layout_t *layout = cheese_current_layout(cheese);
  f32 w = layout->width > 0.0f ? layout->width : 200.0f;
  f32 h = line_height + pad_y * 2.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return cheese_tab_bar(cheese, classes, semantics, x, y, w, h, selected,
                        labels, count, font);
}

void cheese_tabs_set_selected_gradient(cheese_t *cheese, cheese_style_t *style,
                                       cheese_gradient_t gradient) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_gradient(cheese, style, tabs_prop_selected_gradient,
                                 gradient);
}

void cheese_tabs_set_selected_opacity(cheese_t *cheese, cheese_style_t *style,
                                      f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tabs_prop_selected_opacity, opacity);
}

void cheese_tabs_set_background_opacity(cheese_t *cheese, cheese_style_t *style,
                                        f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tabs_prop_background_opacity,
                            opacity);
}

void cheese_tabs_set_tab_min_width(cheese_t *cheese, cheese_style_t *style,
                                   f32 min_width) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tabs_prop_tab_min_width, min_width);
}

void cheese_tabs_set_indicator_height(cheese_t *cheese, cheese_style_t *style,
                                      f32 height) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tabs_prop_indicator_height, height);
}

void cheese_tabs_set_indicator_color(cheese_t *cheese, cheese_style_t *style,
                                     cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_color(cheese, style, tabs_prop_indicator_color, color);
}
