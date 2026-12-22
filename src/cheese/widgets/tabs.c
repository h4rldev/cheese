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
static u32 tabs_prop_indicator_radius;
static u32 tabs_prop_indicator_painter;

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
  tabs_prop_selected_gradient = cheese_style_prop_register_sized(
      cheese, "tabs/selected/gradient", CHEESE_PROP_PTR,
      sizeof(cheese_gradient_t));
  tabs_prop_background_opacity = cheese_style_prop_register(
      cheese, "tabs/background/opacity", CHEESE_PROP_F32);
  tabs_prop_tab_min_width =
      cheese_style_prop_register(cheese, "tabs/tab/min_width", CHEESE_PROP_F32);
  tabs_prop_indicator_height = cheese_style_prop_register(
      cheese, "tabs/indicator/height", CHEESE_PROP_F32);
  tabs_prop_indicator_color = cheese_style_prop_register(
      cheese, "tabs/indicator/color", CHEESE_PROP_COLOR);
  tabs_prop_indicator_radius = cheese_style_prop_register(
      cheese, "tabs/indicator/radius", CHEESE_PROP_F32);
  tabs_prop_indicator_painter = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_TABS_INDICATOR_PAINTER, CHEESE_PROP_CALLBACK,
      sizeof(cheese_mark_painter_t));
}

//
//
//

/**
 * @brief Read a tab descriptor label with a null-safe empty fallback.
 *
 * @param item The tab descriptor, or null.
 *
 * @return The label string, never null.
 */

static const cstr *cheese_tab_item_label(const cheese_tab_item_t *item) {
  return item && item->label ? item->label : "";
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
  if (count > 0 && !labels)
    return 0;

  cheese_tab_item_t *items =
      arena_alloc_zeroed(cheese->frame_arena, cheese_tab_item_t, count);
  for (u32 i = 0; i < count; i++)
    items[i].label = labels[i] ? labels[i] : "";

  return cheese_tab_bar_ex(cheese, classes, semantics, x, y, w, h, selected,
                           items, count, font);
}

i32 cheese_tab_bar_ex(cheese_t *cheese, const cstr *classes,
                      cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                      cheese_value_t selected, const cheese_tab_item_t *items,
                      u32 count, cheese_font_t *font) {
  if (!cheese || !cheese->renderer || count == 0)
    return 0;
  if (!items)
    return 0;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_TAB, classes, null);
  cheese_tabs_props(cheese);

  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_CENTER);
  f32 min_width =
      cheese_style_prop_get_f32(&style, tabs_prop_tab_min_width, 24.0f);
  if (min_width < 0.0f)
    min_width = 0.0f;

  f32 base_left = cheese_style_get_pad_left(&style);
  f32 base_right = cheese_style_get_pad_right(&style);
  f32 pad_left = base_left >= 0.0f ? base_left : 12.0f;
  f32 pad_right =
      base_right >= 0.0f ? base_right : (base_left >= 0.0f ? base_left : 12.0f);

  cheese_color_t hover = style.hover_color ? style.hover_color : 0x403B82F6;
  cheese_color_t accent = style.focus_color ? style.focus_color : 0xFFFFFFFF;
  cheese_color_t text_color = style.text_color ? style.text_color : 0xFF000000;
  f32 whole = cheese_style_get_opacity(cheese, &style);
  f32 selected_alpha =
      cheese_style_prop_get_f32(&style, tabs_prop_selected_opacity, whole);
  f32 bg_alpha =
      cheese_style_prop_get_f32(&style, tabs_prop_background_opacity, whole);

  i32 sel = cheese_value_i32(selected);
  if (sel < 0)
    sel = 0;
  if ((u32)sel >= count)
    sel = (i32)count - 1;

  f32 *tab_w = arena_alloc(cheese->frame_arena, f32, count);
  f32 total = 0.0f;
  for (u32 i = 0; i < count; i++) {
    const cstr *label = cheese_tab_item_label(&items[i]);
    string_slice label_view = HTILS_STR_SLICE(label);
    f32 text_w = (font && label[0])
                     ? cheese_text_measure(cheese, &style, font, &label_view)
                     : 0.0f;

    tab_w[i] = text_w + pad_left + pad_right;
    if (tab_w[i] < min_width)
      tab_w[i] = min_width;
    total += tab_w[i];
  }

  if (w > 0.0f && total < w) {
    f32 extra = (w - total) / (f32)count;
    for (u32 i = 0; i < count; i++)
      tab_w[i] += extra;
  }

  f32 tx = x;
  f32 indicator_x = 0.0f;
  f32 indicator_w = 0.0f;
  for (u32 i = 0; i < count; i++) {
    const cheese_tab_item_t *item = &items[i];
    const cstr *label = cheese_tab_item_label(item);
    b32 is_sel = (i32)i == sel;

    cheese_semantics_t tab_sem = {.key = label};
    cheese_widget_t scope;
    cheese_widget_begin(cheese, tab_sem, CHEESE_ROLE_TAB, tx, y, tab_w[i], h,
                        &scope);

    cheese_style_t tab_style;
    u32 tab_state =
        cheese_widget_style(cheese, &scope, CHEESE_ROLE_TAB, classes,
                            is_sel ? CHEESE_STATE_CHECKED : 0, &tab_style);
    b32 tab_disabled = (tab_state & CHEESE_STATE_DISABLED) != 0;
    cheese_widget_cursor(cheese, &scope, &tab_style, CHEESE_CURSOR_POINTER);

    if (is_sel || (!tab_disabled && scope.hovered)) {
      cheese_color_t flat = is_sel ? hover : tab_style.bg_color;
      cheese_draw_fill(cheese, &tab_style, tx, y, tab_w[i], h, flat,
                       is_sel ? tabs_prop_selected_gradient : 0, 0,
                       is_sel ? selected_alpha : bg_alpha);
    } else if (tab_style.bg_color) {
      cheese_draw_bg(cheese, &tab_style, tx, y, tab_w[i], h, tab_style.bg_color,
                     0, bg_alpha);
    }

    f32 content_x = tx + pad_left;
    f32 content_w = tab_w[i] - pad_left - pad_right;
    if (content_w < 0.0f)
      content_w = 0.0f;
    cheese_rect_t content = {(i32)content_x, (i32)y, (u32)content_w, (u32)h};
    b32 drew = false;
    if (item->draw)
      drew = item->draw(cheese, item, content, tab_state, item->userdata);

    if (!drew && font && label[0]) {
      string_slice label_view = HTILS_STR_SLICE(label);
      cheese_color_t tab_text =
          tab_style.text_color ? tab_style.text_color : text_color;
      cheese_draw_text_box(cheese, &tab_style, content_x, y, content_w, h,
                           &label_view, font, tab_text, align,
                           CHEESE_ALIGN_CENTER);
    }

    if (is_sel) {
      indicator_x = tx;
      indicator_w = tab_w[i];
    }

    cheese_widget_emit(cheese, tab_sem, CHEESE_ROLE_TAB, label, null,
                       (is_sel ? CHEESE_STATE_CHECKED : 0) |
                           (tab_state & CHEESE_STATE_DISABLED),
                       &scope);

    if (!tab_disabled && cheese_widget_activated(cheese, &scope)) {
      sel = (i32)i;
      cheese_value_set_i32(selected, sel);
    }

    cheese_widget_draw_focus_ring(cheese, &scope, &tab_style);
    tx += tab_w[i];
  }

  f32 indicator_h =
      cheese_style_prop_get_f32(&style, tabs_prop_indicator_height, 2.0f);
  if (indicator_h < 0.0f)
    indicator_h = 0.0f;

  cheese_color_t indicator_color =
      cheese_style_prop_get_color(&style, tabs_prop_indicator_color, accent);
  f32 indicator_radius =
      cheese_style_prop_get_f32(&style, tabs_prop_indicator_radius, 0.0f);
  if (indicator_radius < 0.0f)
    indicator_radius = 0.0f;

  cheese_style_t indicator_style = style;
  cheese_style_set_corner_radius_uniform(&indicator_style, indicator_radius);
  f32 indicator_y = y + h - indicator_h;
  cheese_mark_painter_t painter = cheese_style_prop_get_mark(
      &style, tabs_prop_indicator_painter, (cheese_mark_painter_t){0});
  cheese_mark_ctx_t ctx = {
      .x = indicator_x,
      .y = indicator_y,
      .w = indicator_w,
      .h = indicator_h,
      .color = indicator_color,
      .style = &indicator_style,
      .state = CHEESE_STATE_CHECKED,
      .active = true,
  };
  if (!painter.draw || !painter.draw(cheese, &ctx, painter.userdata)) {
    cheese_draw_bg(cheese, &indicator_style, indicator_x, indicator_y,
                   indicator_w, indicator_h, indicator_color, 0,
                   cheese_style_get_opacity(cheese, &indicator_style));
  }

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

void cheese_tabs_set_indicator_radius(cheese_t *cheese, cheese_style_t *style,
                                      f32 radius) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tabs_prop_indicator_radius, radius);
}

void cheese_tabs_set_indicator_painter(cheese_t *cheese, cheese_style_t *style,
                                       cheese_mark_painter_t painter) {
  if (!cheese || !style)
    return;

  cheese_tabs_props(cheese);
  if (!painter.draw) {
    cheese_style_prop_remove(cheese, style, tabs_prop_indicator_painter);
    return;
  }

  cheese_style_prop_set_mark(cheese, style, tabs_prop_indicator_painter,
                             painter);
}
