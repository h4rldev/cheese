/***********************************/

#include <assert.h>
#include <stdio.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/layout.h>
#include <cheese/core/scroll.h>
#include <cheese/core/state.h>

#include <cheese/widgets/container.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}

//
//
//

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

/***********************************/

/** @brief One recorded scroll physics call. */
typedef struct {
  u32 calls;   /**< How many times the hook ran. */
  f32 current; /**< The offset the view displayed. */
  f32 desired; /**< The offset the input asked for. */
  f32 max;     /**< The content extent. */
  f32 result;  /**< What the hook returns. */
} hook_t;

//
//
//

/**
 * @brief A physics hook that records its arguments and returns @c result.
 *
 * @param cheese The cheese context.
 * @param current The offset the view displays.
 * @param desired The offset the input asked for.
 * @param max The content extent.
 * @param userdata The @ref hook_t to record into.
 *
 * @return The hook's configured @c result.
 */
static f32 record(cheese_t *cheese, cheese_value_t offset, f32 current,
                  f32 desired, f32 max, void *userdata) {
  (void)cheese;
  (void)offset;
  hook_t *hook = (hook_t *)userdata;
  hook->calls++;
  hook->current = current;
  hook->desired = desired;
  hook->max = max;
  return hook->result;
}

//
//
//

/**
 * @brief A physics hook that holds the view still, like a momentum start.
 *
 * @param cheese The cheese context.
 * @param current The offset the view displays.
 * @param desired The offset the input asked for.
 * @param max The content extent.
 * @param userdata Unused.
 *
 * @return The offset the view already displays.
 */
static f32 hold(cheese_t *cheese, cheese_value_t offset, f32 current,
                f32 desired, f32 max, void *userdata) {
  (void)cheese;
  (void)offset;
  (void)desired;
  (void)max;
  (void)userdata;
  return current;
}

/***********************************/

/**
 * @brief Start one empty frame so the frame-scoped wheel state resets.
 *
 * @details The wheel is frame state — @ref cheese_end clears it — so tests
 * call the scroll helpers between @ref cheese_begin and @ref cheese_end.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena.
 * @param wheel_x,wheel_y The wheel delta in notches.
 */
static void begin_frame(cheese_t *cheese, arena_t *frame_arena, f32 wheel_x,
                        f32 wheel_y) {
  cheese_input_t input = {.window_w = 400.0f,
                          .window_h = 400.0f,
                          .scroll_x = wheel_x,
                          .scroll_y = wheel_y};
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);
}

//
//
//

/**
 * @brief End a frame and clear its arena.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena.
 */
static void end_frame(cheese_t *cheese, arena_t *frame_arena) {
  cheese_end(cheese);
  arena_clear(frame_arena);
}

//
//
//

/**
 * @brief Draw a 100x100 viewport at (10, 10) over 300px of content.
 *
 * @details The viewport copies its parent flow, so the test pins the flow
 * before placing rows; the content leaves 200px of scrolling at 100px tall.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena, cleared at the end.
 * @param offset The viewport's bound scroll state.
 * @param wheel_y The wheel delta in notches.
 */
static void viewport(cheese_t *cheese, arena_t *frame_arena,
                     cheese_state_t *offset, f32 wheel_y) {
  cheese_input_t input = {.window_w = 400.0f,
                          .window_h = 400.0f,
                          .mouse_x = 50.0f,
                          .mouse_y = 50.0f,
                          .scroll_y = wheel_y};
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);

  cheese_begin_scroll(cheese, null, (cheese_semantics_t){0}, 10.0f, 10.0f,
                      cheese_px(100.0f), cheese_px(100.0f),
                      cheese_val_f32(0.0f), cheese_val_state(offset));

  cheese_layout_t *flow = cheese_current_layout(cheese);
  flow->horizontal = false;
  flow->wrap = false;
  flow->columns = 0;
  flow->spacing = 0.0f;
  for (u32 row = 0; row < 5; row++) {
    f32 w = 100.0f, h = 60.0f, x, y;
    cheese_layout_place(cheese, &w, &h, &x, &y);
  }

  cheese_end_scroll(cheese);
  cheese_end(cheese);
  arena_clear(frame_arena);
}

/***********************************/

int main(void) {
  arena_t *arena = arena_new(MiB(32), MiB(1));
  arena_t *frame_arena = arena_new(MiB(32), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_state_t *offset = cheese_state_f32(cheese.store, "offset", 0.0f);

  assert(cheese_scroll_offset(cheese_val_f32(-4.0f), 100.0f) == 0.0f &&
         "a negative offset reads as the start");
  assert(cheese_scroll_offset(cheese_val_f32(140.0f), 100.0f) == 100.0f &&
         "an offset past the content reads as the end");
  assert(cheese_scroll_offset(cheese_val_f32(140.0f), -1.0f) == 0.0f &&
         "a negative extent has nowhere to scroll");

  assert(cheese_scroll_apply(&cheese, cheese_val_f32(0.0f), 40.0f, 100.0f) ==
             40.0f &&
         "a literal binding is read but never written");
  assert(cheese_scroll_apply(&cheese, cheese_val_state(offset), 140.0f,
                             100.0f) == 100.0f &&
         "apply clamps the offset to the content");
  assert(cheese_state_get_f32(offset) == 100.0f &&
         "apply stores the clamped offset");

  hook_t hook = {.result = 70.0f};
  cheese_scroll_set_physics(&cheese, record, &hook);
  assert(cheese_scroll_apply(&cheese, cheese_val_state(offset), 40.0f,
                             100.0f) == 70.0f &&
         "the physics hook owns the stored offset");
  assert(hook.calls == 1 && hook.current == 100.0f && hook.desired == 40.0f &&
         hook.max == 100.0f &&
         "the hook sees the current offset, the request and the extent");
  assert(cheese_state_get_f32(offset) == 70.0f &&
         "the hook's offset is what the binding holds");

  cheese_scroll_set_physics(&cheese, hold, null);
  assert(cheese_scroll_apply(&cheese, cheese_val_state(offset), 10.0f,
                             100.0f) == 70.0f &&
         "a holding hook leaves the view where it was");

  hook.result = 500.0f;
  cheese_scroll_set_physics(&cheese, record, &hook);
  assert(cheese_scroll_apply(&cheese, cheese_val_state(offset), 0.0f, 100.0f) ==
             100.0f &&
         "a hook that overshoots is clamped to the extent");

  cheese_scroll_set_physics(&cheese, null, &hook);
  assert(cheese.scroll_physics == null &&
         cheese.scroll_physics_userdata == null &&
         "clearing the hook clears its state");

  cheese_state_set_f32(offset, 50.0f);
  begin_frame(&cheese, frame_arena, 0.0f, 0.0f);
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
  assert(cheese_state_get_f32(offset) == 50.0f &&
         "no wheel input leaves the view alone");
  assert(!cheese.wheel_consumed && "no wheel input consumes nothing");
  end_frame(&cheese, frame_arena);

  begin_frame(&cheese, frame_arena, 0.0f, -1.0f);
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
  assert(cheese_state_get_f32(offset) == 75.0f &&
         "a notch scrolls one step toward the end");
  assert(cheese.wheel_consumed && "a moved view consumes the frame's wheel");
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
  assert(cheese_state_get_f32(offset) == 75.0f &&
         "a second wheel call in the same frame is ignored");
  end_frame(&cheese, frame_arena);

  cheese_state_set_f32(offset, 190.0f);
  begin_frame(&cheese, frame_arena, 0.0f, -1.0f);
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
  assert(cheese_state_get_f32(offset) == 200.0f &&
         "a notch past the end clamps to the largest scroll");
  end_frame(&cheese, frame_arena);

  cheese_state_set_f32(offset, 100.0f);
  begin_frame(&cheese, frame_arena, 0.0f, 1.0f);
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
  assert(cheese_state_get_f32(offset) == 75.0f &&
         "a positive notch scrolls toward the start");
  end_frame(&cheese, frame_arena);

  begin_frame(&cheese, frame_arena, 0.0f, -1.0f);
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_f32(0.0f), 0.0f,
                      200.0f, 25.0f);
  assert(!cheese.wheel_consumed &&
         "a view with no bound axis consumes nothing");
  end_frame(&cheese, frame_arena);

  cheese_state_set_f32(offset, 0.0f);
  cheese_scroll_set_physics(&cheese, hold, null);
  begin_frame(&cheese, frame_arena, 0.0f, -1.0f);
  cheese_scroll_wheel(&cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
  assert(cheese_state_get_f32(offset) == 0.0f && cheese.wheel_consumed &&
         "a holding hook takes the wheel without moving the view");
  end_frame(&cheese, frame_arena);
  cheese_scroll_set_physics(&cheese, null, null);

  viewport(&cheese, frame_arena, offset, 0.0f);
  cheese_state_set_f32(offset, 0.0f);
  hook.calls = 0;
  hook.result = 0.0f;
  cheese_scroll_set_physics(&cheese, record, &hook);
  viewport(&cheese, frame_arena, offset, -1.0f);
  assert(hook.calls == 1 && hook.desired == 25.0f &&
         "the viewport asks the physics hook for its notch");
  cheese_scroll_set_physics(&cheese, null, null);

  printf("scroll: ok\n");
  arena_free(frame_arena);
  arena_free(arena);
  return 0;
}
