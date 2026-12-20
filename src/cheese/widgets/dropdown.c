/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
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

typedef struct {
  const cstr *const *items;
  u32 count;
  i32 selected;
  f32 x, y, w, row_h, pad;
  cheese_style_t style;
  cheese_font_t *font;
  cheese_popup_t *state;
  cheese_value_t selected_value;
} cheese_dropdown_menu_t;

static u32 dropdown_prop_panel_pad;
static u32 dropdown_prop_row_pad;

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
  dropdown_prop_row_pad =
      cheese_style_prop_register(cheese, "dropdown/row/pad_y", CHEESE_PROP_F32);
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
  cheese_push_style(cheese, menu->style);

  f32 panel_h = menu->pad * 2.0f + (f32)menu->count * menu->row_h;

  cheese_color_t bg = menu->style.bg_color ? menu->style.bg_color : 0xFFFFFFFF;
  cheese_color_t text =
      menu->style.text_color ? menu->style.text_color : 0xFF000000;
  cheese_color_t hover =
      menu->style.hover_color ? menu->style.hover_color : 0x403B82F6;

  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &menu->style, cheese->core_props.text_align, CHEESE_ALIGN_START);
  f32 line_height = cheese_text_line_height(cheese, &menu->style, menu->font);

  f32 border_w = cheese_style_prop_get_f32(
      &menu->style, cheese->core_props.border_width, -1.0f);
  if (border_w < 0.0f) {
    border_w = 1.0f;
    cheese_style_prop_set_f32(cheese, &menu->style,
                              cheese->core_props.border_width, border_w);
  }

  cheese_prop_t border_color;
  if (!cheese_style_prop_get(&menu->style, cheese->core_props.border_color,
                             &border_color))
    cheese_style_prop_set_color(cheese, &menu->style,
                                cheese->core_props.border_color, 0xFF000000);

  f32 panel_alpha =
      cheese_style_prop_get_f32(&menu->style, cheese->core_props.opacity, 1.0f);
  cheese_draw_bg(cheese, &menu->style, menu->x, menu->y, menu->w, panel_h, bg,
                 0, panel_alpha);

  cheese_draw_border(cheese, &menu->style, menu->x, menu->y, menu->w, panel_h);

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);

  b32 clicked =
      (cheese->mouse_buttons & ~cheese->mouse_prev_buttons) & CHEESE_MOUSE_LEFT;
  b32 inside = mx >= menu->x && mx <= menu->x + menu->w && my >= menu->y &&
               my <= menu->y + panel_h;

  if (inside) {
    i32 cursor = cheese_style_get_cursor(cheese, &menu->style);
    cheese_cursor_request(cheese, cursor >= 0 ? (cheese_cursor_t)cursor
                                              : CHEESE_CURSOR_POINTER);
  }

  for (u32 i = 0; i < menu->count; i++) {
    f32 ry = menu->y + menu->pad + (f32)i * menu->row_h;
    b32 row_hovered = mx >= menu->x && mx <= menu->x + menu->w && my >= ry &&
                      my <= ry + menu->row_h;

    if (row_hovered) {
      f32 inset = border_w > 0.0f ? border_w : 1.0f;
      cheese_draw_rect(cheese, menu->style.corner_radius, menu->x + inset, ry,
                       menu->w - inset * 2.0f, menu->row_h,
                       cheese_gradient_solid(hover));
    }

    cheese_semantics_emit(
        cheese, (cheese_semantics_t){.name = menu->items[i]}, CHEESE_ROLE_LABEL,
        menu->items[i], null, 0,
        (cheese_rect_t){(i32)menu->x, (i32)ry, (u32)menu->w, (u32)menu->row_h});

    if (menu->font && menu->items[i][0]) {
      string_slice label_view = HTILS_STR_SLICE(menu->items[i]);
      f32 text_w =
          cheese_text_measure(cheese, &menu->style, menu->font, &label_view);
      f32 ty = ry + menu->row_h * 0.5f + line_height * 0.25f;
      f32 text_x = cheese_text_align_x_dir(
          align,
          cheese_text_direction(cheese, &menu->style,
                                CHEESE_TEXT_DIRECTION_AUTO),
          menu->x + menu->pad, menu->w - menu->pad * 2.0f, text_w);
      cheese_draw_text(cheese, text_x, ty, &label_view, menu->font, text, 1.0f);
    }

    if (row_hovered && clicked) {
      menu->selected = (i32)i;
      cheese_popup_close(menu->state);
      cheese_value_set_i32(menu->selected_value, menu->selected);
    }
  }
  cheese_popup_dismissed(
      cheese, menu->state,
      (cheese_rect_t){(i32)menu->x, (i32)menu->y, (u32)menu->w, (u32)panel_h});
  cheese_pop_style(cheese);
}

//
//
//

i32 cheese_dropdown(cheese_t *cheese, const cstr *classes,
                    cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                    cheese_value_t selected, const cstr *const *items,
                    u32 count, cheese_popup_t *state, cheese_font_t *font) {
  if (!cheese || !cheese->renderer || !state)
    return 0;

  cheese_dropdown_props(cheese);

  i32 sel = cheese_value_i32(selected);
  if (count == 0)
    sel = 0;
  else if (sel < 0)
    sel = 0;
  else if ((u32)sel >= count)
    sel = (i32)count - 1;

  const cstr *label = (items && count > 0 && items[sel]) ? items[sel] : "";

  cheese_push_scope(cheese, cheese_style_new(), "dropdown");
  u32 clicks = cheese_button_ex(cheese, classes, semantics, x, y, w, h,
                                cheese_val_str(label), font, 0, 0, 0);
  cheese_pop_scope(cheese);

  if (cheese->renderer->draw_line) {
    cheese_style_t trigger;
    cheese_style_resolve_scoped(cheese, &trigger, CHEESE_ROLE_DROPDOWN, classes,
                                null);
    cheese_color_t ink = trigger.text_color;
    if ((ink >> 24) != 0) {
      f32 cx = x + w - 14.0f;
      f32 cy = y + h * 0.5f;
      f32 d = state->open ? -3.0f : 3.0f;
      cheese_draw_line(cheese, cx - 4.0f, cy - d, cx, cy + d, 1.5f, ink);
      cheese_draw_line(cheese, cx, cy + d, cx + 4.0f, cy - d, 1.5f, ink);
    }
  }

  if (clicks & CHEESE_BUTTON_CLICK_LEFT) {
    if (state->open) {
      cheese_popup_close(state);
    } else {
      cheese_popup_open(cheese, state);
    }
  }

  if (state->open) {
    cheese_style_t style;
    cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_DROPDOWN, classes,
                                null);

    f32 line_height = 16.0f;
    if (font)
      line_height = cheese_text_line_height(cheese, &style, font);

    f32 pad = cheese_style_prop_get_f32(&style, dropdown_prop_panel_pad, 4.0f);
    if (pad < 0.0f)
      pad = 0.0f;

    f32 row_pad =
        cheese_style_prop_get_f32(&style, dropdown_prop_row_pad, 4.0f);
    if (row_pad < 0.0f)
      row_pad = 0.0f;

    f32 row_h = line_height + row_pad * 2.0f;

    cheese_dropdown_menu_t *menu =
        arena_alloc_zeroed(cheese->frame_arena, cheese_dropdown_menu_t, 1);
    menu->items = items;
    menu->count = count;
    menu->selected = sel;
    menu->x = x;
    menu->y = y + h;
    menu->w = w;
    menu->row_h = row_h;
    menu->pad = pad;
    menu->style = style;
    menu->font = font;
    menu->state = state;
    menu->selected_value = selected;

    cheese_overlay(cheese, menu->x, menu->y, menu->w,
                   pad * 2.0f + (f32)count * row_h, cheese_dropdown_draw, menu);
  }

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
