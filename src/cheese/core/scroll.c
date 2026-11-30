/***********************************/

#include <cheese/core/scroll.h>

#include <cheese/core/state.h>

/***********************************/

/**
 * @brief Clamp a scroll offset into `0..max`.
 *
 * @param value The requested offset.
 * @param max The largest allowed offset; negative counts as 0.
 *
 * @return The clamped offset.
 */
static f32 scroll_clamp(f32 value, f32 max) {
  if (max < 0.0f)
    max = 0.0f;
  if (value < 0.0f)
    return 0.0f;
  return value > max ? max : value;
}

//
//
//

f32 cheese_scroll_offset(cheese_value_t offset, f32 max) {
  return scroll_clamp(cheese_value_f32(offset), max);
}

f32 cheese_scroll_apply(cheese_t *cheese, cheese_value_t offset, f32 desired,
                        f32 max) {
  f32 value = scroll_clamp(desired, max);

  if (cheese->scroll_physics)
    value = cheese->scroll_physics(cheese, offset, cheese_value_f32(offset),
                                   value, max, cheese->scroll_physics_userdata);
  value = scroll_clamp(value, max);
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

  if (x.state && cheese->scroll_x != 0.0f) {
    f32 before = cheese_value_f32(x);
    f32 wanted = before - cheese->scroll_x * step;
    f32 desired = scroll_clamp(wanted, max_x);
    cheese->overscroll_x = wanted - desired;
    cheese->overscroll_state_x = x.state;
    if (desired != before) {
      cheese_scroll_apply(cheese, x, desired, max_x);
      cheese->wheel_consumed = true;
    }
  }
  if (y.state && cheese->scroll_y != 0.0f) {
    f32 before = cheese_value_f32(y);
    f32 wanted = before - cheese->scroll_y * step;
    f32 desired = scroll_clamp(wanted, max_y);
    cheese->overscroll_y = wanted - desired;
    cheese->overscroll_state_y = y.state;
    if (desired != before) {
      cheese_scroll_apply(cheese, y, desired, max_y);
      cheese->wheel_consumed = true;
    }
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
