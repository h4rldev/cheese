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

/**
 * @brief Find the insertion gap nearest a content-space y position.
 * @details Binary-searches the non-decreasing prefix table and compares the
 * two surrounding gaps; a tie rounds up, matching the uniform-row rounding.
 *
 * @param offsets The row prefix offsets, @p count + 1 entries.
 * @param count The row count.
 * @param pos The position in the same content space as @p offsets.
 *
 * @return The gap index in `[0, count]`.
 */
static i32 drag_reorder_nearest_gap(const f32 *offsets, i32 count, f32 pos) {
  if (pos <= offsets[0])
    return 0;
  if (pos >= offsets[count])
    return count;

  i32 lo = 0;
  i32 hi = count;
  while (lo < hi) {
    i32 mid = lo + (hi - lo) / 2;
    if (offsets[mid] < pos)
      lo = mid + 1;
    else
      hi = mid;
  }

  if (lo <= 0)
    return 0;
  if (lo >= count)
    return count;

  f32 below = pos - offsets[lo - 1];
  f32 above = offsets[lo] - pos;
  return above <= below ? lo : lo - 1;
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

void cheese_drag_reorder_set_offsets(cheese_drag_reorder_t *state, i32 count,
                                     const f32 *offsets) {
  if (!state)
    return;

  if (!offsets || count <= 0) {
    state->offsets = null;
    state->offsets_count = 0;
    return;
  }

  state->offsets = offsets;
  state->offsets_count = count;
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
    state->gap_w = state->row_w;
    if (state->offsets && state->offsets_count == state->count &&
        state->base_index >= 0 && state->base_index < state->count) {
      f32 base_off = state->offsets[state->base_index];
      f32 pos =
          base_off + (state->ghost_y + state->row_h * 0.5f - state->base_y);
      i32 target = drag_reorder_nearest_gap(state->offsets, state->count, pos);
      state->target = target;
      state->gap_y = state->base_y + state->offsets[target] - base_off;
    } else {
      f32 gap =
          f32_clamp((state->ghost_y + state->row_h * 0.5f - state->base_y) /
                            state->row_h +
                        (f32)state->base_index,
                    0.0f, (f32)state->count);

      state->target = (i32)(gap + 0.5f);
      state->gap_y =
          state->base_y +
          ((f32)state->target - (f32)state->base_index) * state->row_h;
    }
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
