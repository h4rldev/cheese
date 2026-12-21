/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/semantics.h>
#include <cheese/core/transform.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>

#include <cheese/widgets/widget.h>

/***********************************/

void cheese_widget_begin(cheese_t *cheese, cheese_semantics_t semantics,
                         cheese_role_t role, f32 x, f32 y, f32 w, f32 h,
                         cheese_widget_t *out) {
  if (!cheese || !out)
    return;

  out->x = x;
  out->y = y;
  out->w = w;
  out->h = h;
  out->id = cheese_semantics_peek_id(cheese, semantics, role);

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);
  out->hovered =
      mouse_x >= x && mouse_x <= x + w && mouse_y >= y && mouse_y <= y + h;
  out->focused = cheese->focus_id && cheese->focus_id == out->id;
  out->pressed = out->hovered && (cheese->mouse_buttons & CHEESE_MOUSE_LEFT);
  out->active = cheese_captured(cheese, out->id);

  out->state = 0;
  if (out->hovered)
    out->state |= CHEESE_STATE_HOVERED;
  if (out->focused)
    out->state |= CHEESE_STATE_FOCUSED;
  if (out->pressed || out->active)
    out->state |= CHEESE_STATE_PRESSED;

  cheese->interaction = (cheese_interaction_t){
      .id = out->id,
      .x = x,
      .y = y,
      .w = w,
      .h = h,
      .hovered = out->hovered,
      .focused = out->focused,
      .pressed = out->pressed,
      .held = out->active,
      .role = role,
      .state = out->state,
  };
}

u32 cheese_widget_style(cheese_t *cheese, const cheese_widget_t *w,
                        cheese_role_t role, const cstr *classes,
                        u32 extra_state, cheese_style_t *out) {
  u32 state = (w ? w->state : 0) | extra_state;
  if (!cheese || !out)
    return state;

  cheese_style_resolve_scoped(cheese, out, role, classes, null);
  if (cheese_style_get_disabled(cheese, out))
    state |= CHEESE_STATE_DISABLED;

  cheese_style_apply_state(cheese, out, state);
  return state;
}

void cheese_widget_cursor(cheese_t *cheese, const cheese_widget_t *w,
                          const cheese_style_t *style,
                          cheese_cursor_t fallback) {
  if (!cheese || !w || !w->hovered)
    return;

  if (style && cheese_style_get_disabled(cheese, style))
    return;

  i32 cursor = style ? cheese_style_get_cursor(cheese, style) : -1;
  cheese_cursor_request(cheese,
                        cursor >= 0 ? (cheese_cursor_t)cursor : fallback);
}

void cheese_widget_draw_bg(cheese_t *cheese, const cheese_widget_t *w,
                           const cheese_style_t *style, cheese_color_t flat,
                           u32 state) {
  if (!cheese || !w || !style)
    return;

  f32 alpha = cheese_style_get_opacity(cheese, style);
  cheese_draw_bg(cheese, style, w->x, w->y, w->w, w->h, flat, state, alpha);
}

void cheese_widget_draw_border(cheese_t *cheese, const cheese_widget_t *w,
                               const cheese_style_t *style) {
  if (!cheese || !w || !style)
    return;

  cheese_draw_border(cheese, style, w->x, w->y, w->w, w->h);
}

void cheese_widget_draw_focus_ring(cheese_t *cheese, const cheese_widget_t *w,
                                   const cheese_style_t *style) {
  if (!cheese || !w || !style || !w->focused)
    return;

  if (cheese_style_get_disabled(cheese, style))
    return;

  cheese_draw_focus_ring(cheese, style, w->x, w->y, w->w, w->h);
}

b32 cheese_widget_activated(const cheese_t *cheese, const cheese_widget_t *w) {
  if (!cheese || !w)
    return false;

  if (w->state & CHEESE_STATE_DISABLED)
    return false;

  u32 clicked = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
  if (w->hovered && (clicked & CHEESE_MOUSE_LEFT))
    return true;

  return w->focused && (cheese_key_pressed(cheese, CHEESE_KEY_ENTER) ||
                        cheese_key_pressed(cheese, CHEESE_KEY_SPACE));
}

i32 cheese_widget_emit(cheese_t *cheese, cheese_semantics_t semantics,
                       cheese_role_t role, const cstr *name, const cstr *value,
                       u32 extra_state, const cheese_widget_t *w) {
  if (!cheese || !w)
    return -1;

  return cheese_semantics_emit(
      cheese, semantics, role, name, value, w->state | extra_state,
      (cheese_rect_t){(i32)w->x, (i32)w->y, (u32)w->w, (u32)w->h});
}

cheese_interaction_t cheese_interaction(const cheese_t *cheese) {
  if (!cheese)
    return (cheese_interaction_t){0};

  return cheese->interaction;
}
