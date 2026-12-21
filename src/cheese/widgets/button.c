/***********************************/

#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/layout.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/widgets/button.h>
#include <cheese/widgets/widget.h>

/***********************************/

static u32 button_prop_pad_x;
static u32 button_prop_pad_y;

/**
 * @brief Register the button's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_button_props(cheese_t *cheese) {
  if (button_prop_pad_x)
    return;

  button_prop_pad_x =
      cheese_style_prop_register(cheese, "button/auto/pad_x", CHEESE_PROP_F32);
  button_prop_pad_y =
      cheese_style_prop_register(cheese, "button/auto/pad_y", CHEESE_PROP_F32);
}

//
//
//

u32 cheese_button_ex(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t label, cheese_font_t *font,
                     cheese_color_t bg_color, cheese_color_t hover_color,
                     cheese_color_t text_color) {
  if (!cheese || !cheese->renderer) {
    cheese_log_error("Invalid cheese or renderer");
    return 0;
  }

  cheese_widget_t scope = {0};
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_BUTTON, x, y, w, h,
                      &scope);

  cheese_style_t style;
  u32 state = cheese_widget_style(cheese, &scope, CHEESE_ROLE_BUTTON, classes,
                                  0, &style);
  b32 disabled = (state & CHEESE_STATE_DISABLED) != 0;
  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_CENTER);

  cheese_widget_cursor(cheese, &scope, &style, CHEESE_CURSOR_POINTER);
  if (text_color == 0)
    text_color = style.text_color;

  cheese_color_t draw_bg = bg_color != 0 ? bg_color : style.bg_color;
  if (!disabled && scope.hovered && hover_color != 0)
    draw_bg = hover_color;
  if (!disabled && scope.pressed && bg_color == 0)
    draw_bg = style.bg_color;

  u32 result = 0;
  if (!disabled && scope.hovered) {
    u32 clicked = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
    if (clicked & CHEESE_MOUSE_RIGHT)
      result |= CHEESE_BUTTON_CLICK_RIGHT;
    if (clicked & CHEESE_MOUSE_MIDDLE)
      result |= CHEESE_BUTTON_CLICK_MIDDLE;
  }

  if (!disabled && cheese_widget_activated(cheese, &scope))
    result |= CHEESE_BUTTON_CLICK_LEFT;

  cheese_widget_draw_bg(cheese, &scope, &style, draw_bg, state);
  cheese_widget_draw_border(cheese, &scope, &style);

  const cstr *label_cstr = cheese_value_str(label);
  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_BUTTON, label_cstr, null,
                     state & CHEESE_STATE_DISABLED, &scope);

  if (label_cstr[0] != '\0' && font) {
    string_slice label_view = HTILS_STR_SLICE(label_cstr);

    f32 pad_left = cheese_style_get_pad_left(&style);
    f32 pad_right = cheese_style_get_pad_right(&style);
    if (pad_left < 0.0f)
      pad_left = 0.0f;
    if (pad_right < 0.0f)
      pad_right = 0.0f;
    f32 content_w = w - pad_left - pad_right;
    if (content_w < 0.0f)
      content_w = 0.0f;

    cheese_draw_text_box(cheese, &style, x + pad_left, y, content_w, h,
                         &label_view, font, text_color, align,
                         CHEESE_ALIGN_CENTER);
  }

  cheese_widget_draw_focus_ring(cheese, &scope, &style);
  return result;
}

b32 cheese_button(cheese_t *cheese, const cstr *classes,
                  cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                  cheese_value_t label, cheese_font_t *font,
                  cheese_color_t bg_color, cheese_color_t hover_color,
                  cheese_color_t text_color) {
  return (cheese_button_ex(cheese, classes, semantics, x, y, w, h, label, font,
                           bg_color, hover_color, text_color) &
          CHEESE_BUTTON_CLICK_LEFT) != 0;
}

b32 cheese_button_auto(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, cheese_value_t label,
                       cheese_font_t *font) {
  cheese_button_props(cheese);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_BUTTON, classes,
                              null);

  const cstr *label_cstr = cheese_value_str(label);
  string_slice label_view = HTILS_STR_SLICE(label_cstr);

  f32 text_w = label_cstr[0] != '\0'
                   ? cheese_text_measure(cheese, &style, font, &label_view)
                   : 0.0f;
  f32 text_h = cheese_text_line_height(cheese, &style, font);
  f32 pad_w =
      cheese_style_get_pad_left(&style) + cheese_style_get_pad_right(&style);
  f32 pad_h =
      cheese_style_get_pad_top(&style) + cheese_style_get_pad_bottom(&style);

  f32 auto_pad_w = cheese_style_prop_get_f32(&style, button_prop_pad_x, 20.0f);
  f32 auto_pad_h = cheese_style_prop_get_f32(&style, button_prop_pad_y, 10.0f);
  if (auto_pad_w < 0.0f)
    auto_pad_w = 0.0f;
  if (auto_pad_h < 0.0f)
    auto_pad_h = 0.0f;

  f32 bw = text_w + (pad_w > 0.0f ? pad_w : auto_pad_w);
  f32 bh = text_h + (pad_h > 0.0f ? pad_h : auto_pad_h);

  f32 x, y;
  cheese_layout_place(cheese, &bw, &bh, &x, &y);

  return cheese_button(cheese, classes, semantics, x, y, bw, bh, label, font, 0,
                       0, 0);
}

void cheese_button_set_auto_padding(cheese_t *cheese, cheese_style_t *style,
                                    f32 pad_x, f32 pad_y) {
  if (!cheese || !style)
    return;

  cheese_button_props(cheese);
  if (pad_x < 0.0f)
    pad_x = 0.0f;
  if (pad_y < 0.0f)
    pad_y = 0.0f;

  cheese_style_prop_set_f32(cheese, style, button_prop_pad_x, pad_x);
  cheese_style_prop_set_f32(cheese, style, button_prop_pad_y, pad_y);
}
