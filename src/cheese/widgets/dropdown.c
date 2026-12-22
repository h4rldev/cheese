/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/overlay.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/align.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/widgets/button.h>
#include <cheese/widgets/dropdown.h>
#include <cheese/widgets/widget.h>

/***********************************/

#define CHEESE_DROPDOWN_CHEVRON_SIZE 12.0f
#define CHEESE_DROPDOWN_CHEVRON_INSET 20.0f

typedef struct {
  const cheese_dropdown_item_t *items;
  u32 count;
  i32 selected;
  f32 x, y, w, row_h, pad, view_h, inner_h, max_scroll;
  cheese_style_t style;
  cheese_font_t *font;
  cheese_popup_t *state;
  cheese_value_t selected_value;
} cheese_dropdown_menu_t;

static u32 dropdown_prop_panel_pad;
static u32 dropdown_prop_panel_max_height;
static u32 dropdown_prop_row_pad;
static u32 dropdown_prop_chevron;

/**
 * @brief Register the dropdown's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_dropdown_props(cheese_t *cheese) {
  if (dropdown_prop_panel_pad)
    return;

  dropdown_prop_panel_pad =
      cheese_style_prop_register(cheese, "dropdown/panel/pad", CHEESE_PROP_F32);
  dropdown_prop_panel_max_height = cheese_style_prop_register(
      cheese, "dropdown/panel/max_height", CHEESE_PROP_F32);
  dropdown_prop_row_pad =
      cheese_style_prop_register(cheese, "dropdown/row/pad_y", CHEESE_PROP_F32);
  dropdown_prop_chevron = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_DROPDOWN_CHEVRON, CHEESE_PROP_CALLBACK,
      sizeof(cheese_mark_painter_t));
}

//
//
//

/**
 * @brief Read a descriptor label with a null-safe empty fallback.
 *
 * @param item The item descriptor, or null.
 *
 * @return The label string, never null.
 */

static const cstr *
cheese_dropdown_item_label(const cheese_dropdown_item_t *item) {
  return item && item->label ? item->label : "";
}

//
//
//

/**
 * @brief Draw the dropdown trigger using the widget seam, including its
 * chevron.
 * @details Resolves the trigger style, toggles the popup on activation, draws
 * the button shell and label with room reserved for the chevron, and calls the
 * chevron mark painter or built-in chevron. The caller later queues the panel
 * when @p state is open.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The trigger semantics.
 * @param x,y,w,h The trigger rect.
 * @param label The trigger label.
 * @param font The font to render with.
 * @param state The popup state to toggle on activation.
 */

static void cheese_dropdown_trigger(cheese_t *cheese, const cstr *classes,
                                    cheese_semantics_t semantics, f32 x, f32 y,
                                    f32 w, f32 h, const cstr *label,
                                    cheese_font_t *font,
                                    cheese_popup_t *state) {
  cheese_widget_t scope = {0};
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_BUTTON, x, y, w, h,
                      &scope);

  cheese_style_t trigger_style;
  u32 style_state = cheese_widget_style(cheese, &scope, CHEESE_ROLE_BUTTON,
                                        classes, 0, &trigger_style);
  b32 trigger_disabled = (style_state & CHEESE_STATE_DISABLED) != 0;
  cheese_widget_cursor(cheese, &scope, &trigger_style, CHEESE_CURSOR_POINTER);

  if (!trigger_disabled && cheese_widget_activated(cheese, &scope)) {
    if (state->open)
      cheese_popup_close(state);
    else
      cheese_popup_open(cheese, state);
  }

  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &trigger_style, cheese->core_props.text_align, CHEESE_ALIGN_CENTER);

  cheese_widget_draw_bg(cheese, &scope, &trigger_style, trigger_style.bg_color,
                        style_state);
  cheese_widget_draw_border(cheese, &scope, &trigger_style);

  const cstr *label_cstr = label ? label : "";
  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_BUTTON, label_cstr, null,
                     style_state & CHEESE_STATE_DISABLED, &scope);

  if (label_cstr[0] != '\0' && font) {
    string_slice label_view = HTILS_STR_SLICE(label_cstr);

    f32 pad_left = cheese_style_get_pad_left(&trigger_style);
    f32 pad_right = cheese_style_get_pad_right(&trigger_style);
    if (pad_left < 0.0f)
      pad_left = 0.0f;
    if (pad_right < 0.0f)
      pad_right = 0.0f;
    pad_right = htils_max(pad_right, CHEESE_DROPDOWN_CHEVRON_INSET);
    f32 content_w = w - pad_left - pad_right;
    if (content_w < 0.0f)
      content_w = 0.0f;

    cheese_draw_text_box(cheese, &trigger_style, x + pad_left, y, content_w, h,
                         &label_view, font, trigger_style.text_color, align,
                         CHEESE_ALIGN_CENTER);
  }

  f32 cy = y + (h - CHEESE_DROPDOWN_CHEVRON_SIZE) * 0.5f;
  f32 cx = x + w - CHEESE_DROPDOWN_CHEVRON_INSET;
  cheese_color_t ink =
      trigger_style.text_color ? trigger_style.text_color : 0xFF000000;
  cheese_mark_painter_t painter = cheese_style_prop_get_mark(
      &trigger_style, dropdown_prop_chevron, (cheese_mark_painter_t){0});
  cheese_mark_ctx_t ctx = {
      .x = cx,
      .y = cy,
      .w = CHEESE_DROPDOWN_CHEVRON_SIZE,
      .h = CHEESE_DROPDOWN_CHEVRON_SIZE,
      .color = ink,
      .style = &trigger_style,
      .state = style_state | (state->open ? CHEESE_STATE_CHECKED : 0),
      .active = state->open,
  };
  if (!painter.draw || !painter.draw(cheese, &ctx, painter.userdata)) {
    if (cheese->renderer->draw_line && (ink >> 24) != 0) {
      f32 mid_x = cx + CHEESE_DROPDOWN_CHEVRON_SIZE * 0.5f;
      f32 mid_y = y + h * 0.5f;
      f32 d = state->open ? -3.0f : 3.0f;
      cheese_draw_line(cheese, mid_x - 4.0f, mid_y - d, mid_x, mid_y + d, 1.5f,
                       ink);
      cheese_draw_line(cheese, mid_x, mid_y + d, mid_x + 4.0f, mid_y - d, 1.5f,
                       ink);
    }
  }

  cheese_widget_draw_focus_ring(cheese, &scope, &trigger_style);
}

//
//
//

/**
 * @brief Draw the open dropdown panel and its rows as overlay content.
 *
 * @param cheese The cheese context.
 * @param userdata The captured `cheese_dropdown_menu_t`.
 */

static void cheese_dropdown_draw(cheese_t *cheese, void *userdata) {
  cheese_dropdown_menu_t *menu = userdata;
  cheese_style_t *style = &menu->style;

  f32 border_w =
      cheese_style_prop_get_f32(style, cheese->core_props.border_width, -1.0f);
  if (border_w < 0.0f) {
    border_w = 1.0f;
    cheese_style_set_border_width(cheese, style, border_w);
  }

  cheese_prop_t border_color;
  if (!cheese_style_prop_get(style, cheese->core_props.border_color,
                             &border_color))
    cheese_style_set_border_color(cheese, style, 0xFF000000);

  cheese_color_t bg = style->bg_color ? style->bg_color : 0xFFFFFFFF;
  cheese_color_t text = style->text_color ? style->text_color : 0xFF000000;
  cheese_color_t hover = style->hover_color ? style->hover_color : 0x403B82F6;
  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      style, cheese->core_props.text_align, CHEESE_ALIGN_START);
  f32 panel_alpha = cheese_style_get_opacity(cheese, style);

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);
  b32 clicked = cheese_mouse_pressed(cheese, CHEESE_MOUSE_LEFT);
  b32 inside = mx >= menu->x && mx <= menu->x + menu->w && my >= menu->y &&
               my <= menu->y + menu->view_h;
  b32 inside_inner = inside && my >= menu->y + menu->pad &&
                     my <= menu->y + menu->pad + menu->inner_h;

  f32 scroll = menu->state->scroll;
  if (scroll < 0.0f)
    scroll = 0.0f;
  if (scroll > menu->max_scroll)
    scroll = menu->max_scroll;
  if (inside && menu->max_scroll > 0.0f && !cheese->wheel_consumed &&
      cheese->scroll_y != 0.0f) {
    f32 wanted = f32_clamp(scroll - cheese->scroll_y * menu->row_h * 3.0f, 0.0f,
                           menu->max_scroll);
    if (wanted != scroll) {
      scroll = wanted;
      cheese->wheel_consumed = true;
    }
  }
  menu->state->scroll = scroll;

  cheese_push_style(cheese, *style);
  cheese_draw_bg(cheese, style, menu->x, menu->y, menu->w, menu->view_h, bg, 0,
                 panel_alpha);
  cheese_draw_border(cheese, style, menu->x, menu->y, menu->w, menu->view_h);

  f32 inset = border_w > 0.0f ? border_w : 1.0f;
  b32 clipped = cheese->renderer && cheese->renderer->push_clip;
  if (clipped && menu->inner_h > 0.0f)
    cheese_push_clip(cheese, menu->x + inset, menu->y + menu->pad,
                     menu->w - inset * 2.0f, menu->inner_h);

  for (u32 i = 0; i < menu->count; i++) {
    const cheese_dropdown_item_t *item = &menu->items[i];
    const cstr *label = cheese_dropdown_item_label(item);
    f32 ry = menu->y + menu->pad + (f32)i * menu->row_h - scroll;
    if (menu->inner_h <= 0.0f || ry + menu->row_h <= menu->y + menu->pad ||
        ry >= menu->y + menu->pad + menu->inner_h)
      continue;

    f32 rx = menu->x + inset;
    f32 rw = menu->w - inset * 2.0f;
    f32 content_x = menu->x + menu->pad;
    f32 content_w = menu->w - menu->pad * 2.0f;

    cheese_widget_t row_scope = {0};
    cheese_widget_begin(cheese, (cheese_semantics_t){.name = label},
                        CHEESE_ROLE_LABEL, rx, ry, rw, menu->row_h, &row_scope);
    b32 row_hovered = inside_inner && row_scope.hovered && !item->disabled &&
                      !item->separator;

    u32 row_state = row_scope.state;
    if (item->disabled)
      row_state |= CHEESE_STATE_DISABLED;
    if (menu->selected == (i32)i)
      row_state |= CHEESE_STATE_CHECKED;

    if (row_hovered) {
      cheese_style_t row_style = *style;
      cheese_style_apply_state(cheese, &row_style, CHEESE_STATE_HOVERED);
      cheese_widget_draw_bg(cheese, &row_scope, &row_style,
                            style->hover_color ? hover : row_style.bg_color,
                            row_state);
      cheese_widget_cursor(cheese, &row_scope, &row_style,
                           CHEESE_CURSOR_POINTER);
    }

    if (!item->separator)
      cheese_widget_emit(cheese, (cheese_semantics_t){.name = label},
                         CHEESE_ROLE_LABEL, label, null,
                         row_state & ~CHEESE_STATE_HOVERED, &row_scope);

    cheese_rect_t row_rect = {(i32)content_x, (i32)ry, (u32)content_w,
                              (u32)menu->row_h};
    b32 drew = false;
    if (item->draw)
      drew = item->draw(cheese, item, row_rect, row_state, item->userdata);

    if (!drew) {
      if (item->separator) {
        cheese_color_t ink = cheese_style_prop_get_color(
            style, cheese->core_props.border_color, text);
        f32 line_y = ry + menu->row_h * 0.5f;
        if (cheese->renderer->draw_line) {
          cheese_draw_line(cheese, content_x, line_y, content_x + content_w,
                           line_y, 1.0f, ink);
        } else {
          cheese_draw_rect_solid(cheese, (cheese_corners_t){0}, content_x,
                                 line_y, content_w, 1.0f, ink);
        }
      } else if (menu->font && label[0]) {
        string_slice label_view = HTILS_STR_SLICE(label);
        cheese_color_t row_text = text;
        if (item->disabled)
          row_text = style->disabled_color ? style->disabled_color : text;
        cheese_draw_text_box(cheese, style, content_x, ry, content_w,
                             menu->row_h, &label_view, menu->font, row_text,
                             align, CHEESE_ALIGN_CENTER);
      }
    }

    if (row_hovered && clicked) {
      menu->selected = (i32)i;
      cheese_popup_dismiss(cheese, menu->state);
      cheese_value_set_i32(menu->selected_value, menu->selected);
    }
  }

  if (clipped && menu->inner_h > 0.0f)
    cheese_pop_clip(cheese);

  cheese_popup_dismissed(cheese, menu->state,
                         cheese_rect_from_f32(cheese_rect_f(
                             menu->x, menu->y, menu->w, menu->view_h)));
  cheese_pop_style(cheese);
}

//
//
//

i32 cheese_dropdown(cheese_t *cheese, const cstr *classes,
                    cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                    cheese_value_t selected, const cstr *const *items,
                    u32 count, cheese_popup_t *state, cheese_font_t *font) {
  if (count > 0 && !items)
    return 0;
  if (!cheese || !cheese->renderer || !state)
    return 0;

  cheese_dropdown_item_t *rows = null;
  if (count > 0 && cheese->frame_arena) {
    rows =
        arena_alloc_zeroed(cheese->frame_arena, cheese_dropdown_item_t, count);
    for (u32 i = 0; i < count; i++)
      rows[i].label = items[i] ? items[i] : "";
  }

  return cheese_dropdown_ex(cheese, classes, semantics, x, y, w, h, selected,
                            rows, count, state, font);
}

i32 cheese_dropdown_ex(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                       cheese_value_t selected,
                       const cheese_dropdown_item_t *items, u32 count,
                       cheese_popup_t *state, cheese_font_t *font) {
  if (!cheese || !cheese->renderer || !state)
    return 0;
  if (count > 0 && !items)
    return 0;

  cheese_dropdown_props(cheese);

  i32 sel = cheese_value_i32(selected);
  if (count == 0)
    sel = 0;
  else if (sel < 0)
    sel = 0;
  else if ((u32)sel >= count)
    sel = (i32)count - 1;

  const cstr *label = count > 0 ? cheese_dropdown_item_label(&items[sel]) : "";
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_DROPDOWN, classes,
                              null);

  cheese_dropdown_trigger(cheese, classes, semantics, x, y, w, h, label, font,
                          state);

  if (!state->open)
    return sel;

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);

  f32 pad = cheese_style_prop_get_f32(&style, dropdown_prop_panel_pad, 4.0f);
  if (pad < 0.0f)
    pad = 0.0f;

  f32 row_pad = cheese_style_prop_get_f32(&style, dropdown_prop_row_pad, 4.0f);
  if (row_pad < 0.0f)
    row_pad = 0.0f;

  f32 row_h = line_height + row_pad * 2.0f;
  f32 content_h = (f32)count * row_h;
  f32 inner_h = content_h;
  f32 max_height =
      cheese_style_prop_get_f32(&style, dropdown_prop_panel_max_height, 0.0f);
  if (max_height > 0.0f && pad * 2.0f + inner_h > max_height)
    inner_h = max_height - pad * 2.0f;
  if (inner_h < 0.0f)
    inner_h = 0.0f;

  f32 view_h = pad * 2.0f + inner_h;
  f32 max_scroll = content_h - inner_h;
  if (max_scroll < 0.0f)
    max_scroll = 0.0f;

  f32 menu_y = y + h;
  f32 window_h = cheese_window_height(cheese);
  if (window_h > 0.0f) {
    f32 space_below = window_h - (y + h);
    f32 space_above = y;
    if (view_h > space_below && space_above > space_below)
      menu_y = y - view_h;
  }

  cheese_dropdown_menu_t *menu =
      arena_alloc_zeroed(cheese->frame_arena, cheese_dropdown_menu_t, 1);
  menu->items = items;
  menu->count = count;
  menu->selected = sel;
  menu->x = x;
  menu->y = menu_y;
  menu->w = w;
  menu->row_h = row_h;
  menu->pad = pad;
  menu->view_h = view_h;
  menu->inner_h = inner_h;
  menu->max_scroll = max_scroll;
  menu->style = style;
  menu->font = font;
  menu->state = state;
  menu->selected_value = selected;

  cheese_overlay(cheese, menu->x, menu->y, menu->w, menu->view_h,
                 cheese_dropdown_draw, menu);

  return sel;
}

i32 cheese_dropdown_auto(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, cheese_value_t selected,
                         const cstr *const *items, u32 count,
                         cheese_popup_t *state, cheese_font_t *font) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_DROPDOWN, classes,
                              null);

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);

  f32 pad_y = cheese_style_get_pad_top(&style) >= 0.0f
                  ? cheese_style_get_pad_top(&style)
                  : 4.0f;

  cheese_layout_t *layout = cheese_current_layout(cheese);
  f32 w = layout->width > 0.0f ? layout->width : 200.0f;
  f32 h = line_height + pad_y * 2.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return cheese_dropdown(cheese, classes, semantics, x, y, w, h, selected,
                         items, count, state, font);
}

void cheese_dropdown_set_panel_pad(cheese_t *cheese, cheese_style_t *style,
                                   f32 pad) {
  if (!cheese || !style)
    return;

  cheese_dropdown_props(cheese);
  cheese_style_prop_set_f32(cheese, style, dropdown_prop_panel_pad, pad);
}

void cheese_dropdown_set_row_pad(cheese_t *cheese, cheese_style_t *style,
                                 f32 pad) {
  if (!cheese || !style)
    return;

  cheese_dropdown_props(cheese);
  cheese_style_prop_set_f32(cheese, style, dropdown_prop_row_pad, pad);
}

void cheese_dropdown_set_panel_max_height(cheese_t *cheese,
                                          cheese_style_t *style,
                                          f32 max_height) {
  if (!cheese || !style)
    return;

  cheese_dropdown_props(cheese);
  cheese_style_prop_set_f32(cheese, style, dropdown_prop_panel_max_height,
                            max_height < 0.0f ? 0.0f : max_height);
}

void cheese_dropdown_set_chevron(cheese_t *cheese, cheese_style_t *style,
                                 cheese_mark_painter_t painter) {
  if (!cheese || !style)
    return;

  cheese_dropdown_props(cheese);
  if (!painter.draw) {
    cheese_style_prop_remove(cheese, style, dropdown_prop_chevron);
    return;
  }

  cheese_style_prop_set_mark(cheese, style, dropdown_prop_chevron, painter);
}
