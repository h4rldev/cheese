/***********************************/

#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/core/scroll.h>
#include <cheese/core/state.h>

/***********************************/

f32 cheese_scroll_offset(cheese_value_t offset, f32 max) {
  f32 limit = max < 0.0f ? 0.0f : max;
  return f32_clamp(cheese_value_f32(offset), 0.0f, limit);
}

f32 cheese_scroll_apply(cheese_t *cheese, cheese_value_t offset, f32 desired,
                        f32 max) {
  f32 limit = max < 0.0f ? 0.0f : max;
  f32 value = f32_clamp(desired, 0.0f, limit);

  if (cheese->scroll_physics)
    value = cheese->scroll_physics(cheese, offset, cheese_value_f32(offset),
                                   value, max, cheese->scroll_physics_userdata);
  value = f32_clamp(value, 0.0f, limit);
  if (offset.state)
    cheese_value_set_f32(offset, value);
  return value;
}

void cheese_scroll_wheel(cheese_t *cheese, cheese_value_t x, cheese_value_t y,
                         f32 max_x, f32 max_y, f32 step) {
  if (cheese->wheel_consumed)
    return;
  if (cheese->scroll_x == 0.0f && cheese->scroll_y == 0.0f)
    return;

  b32 x_input = x.state && cheese->scroll_x != 0.0f;
  b32 y_input = y.state && cheese->scroll_y != 0.0f;
  if (!x_input && !y_input)
    return;

  f32 x_before = x_input ? cheese_value_f32(x) : 0.0f;
  f32 y_before = y_input ? cheese_value_f32(y) : 0.0f;
  f32 x_wanted = x_input ? x_before - cheese->scroll_x * step : 0.0f;
  f32 y_wanted = y_input ? y_before - cheese->scroll_y * step : 0.0f;
  f32 x_desired =
      x_input ? f32_clamp(x_wanted, 0.0f, max_x < 0.0f ? 0.0f : max_x) : 0.0f;
  f32 y_desired =
      y_input ? f32_clamp(y_wanted, 0.0f, max_y < 0.0f ? 0.0f : max_y) : 0.0f;
  b32 x_move = x_input && x_desired != x_before;
  b32 y_move = y_input && y_desired != y_before;
  b32 moved = x_move || y_move;

  if (x_move)
    cheese_scroll_apply(cheese, x, x_desired, max_x);
  if (y_move)
    cheese_scroll_apply(cheese, y, y_desired, max_y);

  if (moved) {
    cheese->wheel_consumed = true;
    cheese->overscroll_x = 0.0f;
    cheese->overscroll_y = 0.0f;
    cheese->overscroll_state_x = x_input ? x.state : null;
    cheese->overscroll_state_y = y_input ? y.state : null;
    return;
  }

  if (x_input) {
    cheese->overscroll_x = x_wanted - x_desired;
    cheese->overscroll_state_x = x.state;
  }

  if (y_input) {
    cheese->overscroll_y = y_wanted - y_desired;
    cheese->overscroll_state_y = y.state;
  }
}

void cheese_scroll_overscroll(const cheese_t *cheese, cheese_value_t offset,
                              f32 *out_x, f32 *out_y) {
  b32 owned = cheese && offset.state;

  if (out_x)
    *out_x = owned && cheese->overscroll_state_x == offset.state
                 ? cheese->overscroll_x
                 : 0.0f;
  if (out_y)
    *out_y = owned && cheese->overscroll_state_y == offset.state
                 ? cheese->overscroll_y
                 : 0.0f;
}

void cheese_scroll_set_physics(cheese_t *cheese, cheese_scroll_physics_fn fn,
                               void *userdata) {
  cheese->scroll_physics = fn;
  cheese->scroll_physics_userdata = fn ? userdata : null;
}
