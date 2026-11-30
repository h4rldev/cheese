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

//
//
//

/**
 * @brief Lay out a plain vertical flow of @p rows rows, @p height tall.
 *
 * @param cheese The cheese context.
 * @param rows The number of rows to place.
 * @param height The height of each row.
 */
static void rows(cheese_t *cheese, u32 rows, f32 height) {
  cheese_layout_t *flow = cheese_current_layout(cheese);
  flow->horizontal = false;
  flow->wrap = false;
  flow->columns = 0;
  flow->spacing = 0.0f;

  for (u32 row = 0; row < rows; row++) {
    f32 w = 100.0f, h = height, x, y;
    cheese_layout_place(cheese, &w, &h, &x, &y);
  }
}

//
//
//

/**
 * @brief Draw one frame with an inner viewport nested inside an outer one.
 *
 * @details The outer viewport is 100x100 at (10, 10) over 300px of content, so
 * its largest scroll is 200 and one wheel notch is 25px. The inner viewport is
 * 100x100 at (10, 60) over 360px, so its largest scroll is 260; a pointer at
 * (50, 80) is inside both.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena, cleared at the end.
 * @param outer The outer viewport's bound scroll state.
 * @param inner The inner viewport's bound scroll state.
 * @param mouse_x,mouse_y The pointer position.
 * @param wheel_y The wheel delta in notches.
 * @param reveal_y The screen top of a rect to reveal inside the inner viewport,
 * or 0 for no reveal request.
 */
static void frame(cheese_t *cheese, arena_t *frame_arena, cheese_state_t *outer,
                  cheese_state_t *inner, f32 mouse_x, f32 mouse_y, f32 wheel_y,
                  f32 reveal_y) {
  cheese_input_t input = {.window_w = 400.0f,
                          .window_h = 400.0f,
                          .mouse_x = mouse_x,
                          .mouse_y = mouse_y,
                          .scroll_y = wheel_y};
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);

  cheese_begin_scroll(cheese, null, (cheese_semantics_t){0}, 10.0f, 10.0f,
                      cheese_px(100.0f), cheese_px(100.0f),
                      cheese_val_f32(0.0f), cheese_val_state(outer));
  rows(cheese, 5, 60.0f);

  cheese_begin_scroll(cheese, null, (cheese_semantics_t){0}, 10.0f, 60.0f,
                      cheese_px(100.0f), cheese_px(100.0f),
                      cheese_val_f32(0.0f), cheese_val_state(inner));
  rows(cheese, 3, 120.0f);
  if (reveal_y > 0.0f)
    cheese_scroll_into_view(cheese, 10.0f, reveal_y, 100.0f, 20.0f);
  cheese_end_scroll(cheese);

  cheese_end_scroll(cheese);
  cheese_end(cheese);
  arena_clear(frame_arena);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(32), MiB(1));
  arena_t *frame_arena = arena_new(MiB(32), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_state_t *outer = cheese_state_f32(cheese.store, "outer", 0.0f);
  cheese_state_t *inner = cheese_state_f32(cheese.store, "inner", 0.0f);

  cheese_state_set_f32(inner, 0.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, -1.0f, 0.0f);
  assert(cheese_state_get_f32(inner) == 25.0f &&
         "a view with room takes the notch");
  assert(cheese_state_get_f32(outer) == 0.0f &&
         "an inner view that moved keeps the notch from its parent");

  f32 ox, oy;
  cheese_scroll_overscroll(&cheese, cheese_val_state(outer), &ox, &oy);
  assert(oy == 0.0f && "a view that moved reports no overscroll");

  cheese_state_set_f32(inner, 260.0f);
  cheese_state_set_f32(outer, 0.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, -1.0f, 0.0f);
  assert(cheese_state_get_f32(inner) == 260.0f &&
         "a view already at its end can not move");
  assert(cheese_state_get_f32(outer) == 25.0f &&
         "the notch falls through to the outer viewport");

  cheese_scroll_overscroll(&cheese, cheese_val_state(outer), &ox, &oy);
  assert(oy == 0.0f && "a parent that scrolled clears the overscroll");

  cheese_state_set_f32(inner, 260.0f);
  cheese_state_set_f32(outer, 200.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, -1.0f, 0.0f);
  cheese_scroll_overscroll(&cheese, cheese_val_state(outer), &ox, &oy);
  assert(oy == 25.0f &&
         "every view at its end reports the blocked distance as overscroll");

  cheese_scroll_overscroll(&cheese, cheese_val_state(inner), &ox, &oy);
  assert(oy == 0.0f && "a view that did not block does not claim the distance");

  cheese_state_set_f32(inner, 0.0f);
  cheese_state_set_f32(outer, 0.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, 1.0f, 0.0f);
  assert(cheese_state_get_f32(inner) == 0.0f &&
         cheese_state_get_f32(outer) == 0.0f &&
         "a notch past the start moves nothing");
  cheese_scroll_overscroll(&cheese, cheese_val_state(outer), &ox, &oy);
  assert(oy == -25.0f && "past the start reports a negative overscroll");

  cheese_state_set_f32(inner, 260.0f);
  cheese_state_set_f32(outer, 0.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, 0.0f, 380.0f);
  assert(cheese_state_get_f32(outer) == 200.0f &&
         "a reveal the inner view can not reach bubbles to the outer one");

  cheese_state_set_f32(inner, 0.0f);
  cheese_state_set_f32(outer, 0.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, 0.0f, 200.0f);
  assert(cheese_state_get_f32(inner) == 60.0f &&
         "the inner view reveals a rect it can reach");
  assert(cheese_state_get_f32(outer) == 0.0f &&
         "a reveal the inner view satisfied does not move the outer one");

  printf("scroll_nested: ok\n");
  arena_free(frame_arena);
  arena_free(arena);
  return 0;
}
