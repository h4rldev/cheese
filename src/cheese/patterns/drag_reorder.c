/***********************************/

#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/transform.h>

#include <cheese/patterns/drag_reorder.h>

/***********************************/

static void drag_reorder_reset(cheese_drag_reorder_t *state) {
  state->source = -1;
  state->down = false;
  state->dragging = false;
}

//
//
//

void cheese_drag_reorder_row(cheese_t *cheese, cheese_drag_reorder_t *state,
                             i32 index, i32 count, f32 x, f32 y, f32 w, f32 h) {
  if (!cheese || !state || count <= 0 || w <= 0.0f || h <= 0.0f)
    return;

  if (state->frame != cheese->frame_count) {
    state->frame = cheese->frame_count;
    state->count = count;
    state->base_index = index;
    state->base_y = y;
    state->dropped = false;
  }

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);

  if (state->down) {
    cheese_cursor_request(cheese, CHEESE_CURSOR_GRABBING);
    return;
  }

  if (mouse_x < x || mouse_x > x + w || mouse_y < y || mouse_y > y + h)
    return;

  cheese_cursor_request(cheese, CHEESE_CURSOR_HAND);

  u32 clicked =
      (cheese->mouse_buttons & ~cheese->mouse_prev_buttons) & CHEESE_MOUSE_LEFT;
  if (!clicked)
    return;

  state->source = index;
  state->down = true;
  state->dragging = false;
  state->press_x = mouse_x;
  state->press_y = mouse_y;
  state->grab_x = mouse_x - x;
  state->grab_y = mouse_y - y;
  state->row_x = x;
  state->row_y = y;
  state->row_w = w;
  state->row_h = h;

  cheese_cursor_request(cheese, CHEESE_CURSOR_GRABBING);
}

b32 cheese_drag_reorder_frame(cheese_t *cheese, cheese_drag_reorder_t *state,
                              f32 threshold) {
  if (!cheese || !state || !state->down)
    return false;

  cheese_cursor_request(cheese, CHEESE_CURSOR_GRABBING);

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);

  if (cheese_key_pressed(cheese, CHEESE_KEY_ESCAPE)) {
    drag_reorder_reset(state);
    return false;
  }

  if (!state->dragging) {
    f32 dx = mouse_x - state->press_x;
    f32 dy = mouse_y - state->press_y;
    if (dx * dx + dy * dy >= threshold * threshold)
      state->dragging = true;
  }

  if (state->dragging) {
    state->ghost_x = state->row_x + (mouse_x - state->press_x);
    state->ghost_y = state->row_y + (mouse_y - state->press_y);
    state->ghost_w = state->row_w;
    state->ghost_h = state->row_h;

    f32 gap = f32_clamp((state->ghost_y + state->row_h * 0.5f - state->base_y) /
                                state->row_h +
                            (f32)state->base_index,
                        0.0f, (f32)state->count);

    state->target = (i32)(gap + 0.5f);
    state->gap_x = state->row_x;
    state->gap_y = state->base_y +
                   ((f32)state->target - (f32)state->base_index) * state->row_h;
    state->gap_w = state->row_w;
  }

  b32 released = !(cheese->mouse_buttons & CHEESE_MOUSE_LEFT) &&
                 (cheese->mouse_prev_buttons & CHEESE_MOUSE_LEFT);
  if (!released)
    return false;

  i32 from = state->source;
  i32 to = state->target;
  b32 moved = state->dragging && to != from && to != from + 1;
  drag_reorder_reset(state);

  if (!moved)
    return false;

  state->move_from = from;
  state->move_to = to > from ? to - 1 : to;
  state->dropped = true;
  return true;
}
