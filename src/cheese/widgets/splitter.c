/***********************************/

#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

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

  cheese_style_t style;
  u32 draw_state =
      cheese_widget_style(cheese, &scope, CHEESE_ROLE_NONE, classes,
                          state->dragging ? CHEESE_STATE_PRESSED : 0, &style);
  b32 disabled = (draw_state & CHEESE_STATE_DISABLED) != 0;
  b32 held = (cheese->mouse_buttons & CHEESE_MOUSE_LEFT) != 0;

  if (!disabled && (scope.hovered || (state->dragging && held)))
    cheese_cursor_request(cheese, axis == CHEESE_SPLITTER_EW
                                      ? CHEESE_CURSOR_RESIZE_EW
                                      : CHEESE_CURSOR_RESIZE_NS);

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);

  if (!disabled && !state->dragging && scope.hovered) {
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

  if (disabled) {
    state->dragging = false;
    draw_state = cheese_widget_style(cheese, &scope, CHEESE_ROLE_NONE, classes,
                                     0, &style);
  } else if (state->dragging) {
    if (!held)
      state->dragging = false;
    else {
      f32 delta = axis == CHEESE_SPLITTER_EW ? mouse_x - state->press_x
                                             : mouse_y - state->press_y;
      f32 value = f32_clamp(state->press_offset + delta, min, max);

      cheese_value_set_f32(offset, value);
    }
  }

  cheese_widget_draw_bg(cheese, &scope, &style, style.bg_color, draw_state);
  cheese_widget_draw_border(cheese, &scope, &style);
  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_NONE, null, null,
                     draw_state, &scope);
}
