/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>

#include <cheese/render/draw.h>

#include <cheese/widgets/splitter.h>
#include <cheese/widgets/widget.h>

/***********************************/

void cheese_splitter(cheese_t *cheese, const cstr *classes,
                     cheese_splitter_t *state, cheese_semantics_t semantics,
                     cheese_splitter_axis_t axis, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t offset, f32 min, f32 max) {
  if (!cheese || !cheese->renderer || !state || w <= 0.0f || h <= 0.0f)
    return;

  cheese_widget_t scope;
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_NONE, x, y, w, h, &scope);

  b32 held = (cheese->mouse_buttons & CHEESE_MOUSE_LEFT) != 0;

  if (scope.hovered || (state->dragging && held))
    cheese_cursor_request(cheese, axis == CHEESE_SPLITTER_EW
                                      ? CHEESE_CURSOR_RESIZE_EW
                                      : CHEESE_CURSOR_RESIZE_NS);

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);

  if (!state->dragging && scope.hovered) {
    u32 clicked = (cheese->mouse_buttons & ~cheese->mouse_prev_buttons) &
                  CHEESE_MOUSE_LEFT;
    if (clicked) {
      state->dragging = true;
      state->press_x = mouse_x;
      state->press_y = mouse_y;
      state->press_offset = cheese_value_f32(offset);
      cheese_capture(cheese, scope.id);
    }
  }

  if (state->dragging) {
    if (!held)
      state->dragging = false;
    else {
      f32 delta = axis == CHEESE_SPLITTER_EW ? mouse_x - state->press_x
                                             : mouse_y - state->press_y;
      f32 value = state->press_offset + delta;

      if (value < min)
        value = min;
      if (value > max)
        value = max;

      cheese_value_set_f32(offset, value);
    }
  }

  u32 draw_state = scope.state;
  if (state->dragging)
    draw_state |= CHEESE_STATE_PRESSED;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_NONE, classes, null);
  cheese_style_apply_state(cheese, &style, draw_state);

  f32 alpha =
      cheese_style_prop_get_f32(&style, cheese->core_props.opacity, 1.0f);

  cheese_draw_bg(cheese, &style, x, y, w, h, style.bg_color, draw_state, alpha);
  cheese_draw_border(cheese, &style, x, y, w, h);

  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_NONE, null, null,
                     draw_state, &scope);
}
