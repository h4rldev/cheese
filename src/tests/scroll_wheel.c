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

/**
 * @brief Lay out a plain vertical flow of @p rows rows, @p height tall.
 *
 * @details The scroll viewport copies its parent flow, so the test pins the
 * direction, wrapping, grid columns, and spacing before placing rows.
 *
 * @param cheese The cheese context.
 * @param rows The number of rows to place.
 * @param height The height of each row.
 *
 * @return The number of content pixels the rows occupy.
 */
static f32 rows(cheese_t *cheese, u32 rows, f32 height) {
  cheese_layout_t *flow = cheese_current_layout(cheese);
  flow->horizontal = false;
  flow->wrap = false;
  flow->columns = 0;
  flow->spacing = 0.0f;

  for (u32 row = 0; row < rows; row++) {
    f32 w = 100.0f, h = height, x, y;
    cheese_layout_place(cheese, &w, &h, &x, &y);
  }
  return (f32)rows * height;
}

//
//
//

/**
 * @brief Draw one frame: a 100x100 viewport at (10, 10) over 300px of content.
 *
 * @details Content coordinate @c c is drawn at @c 10 - scroll + c, so the
 * largest scroll is 200 and one wheel notch moves 25px. With @p inner set, a
 * second 100x100 viewport sits at (10, 60) over 360px of its own content, so a
 * pointer at (50, 80) is inside both.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena, cleared at the end.
 * @param outer The outer viewport's bound scroll state.
 * @param inner The inner viewport's bound scroll state, or null for none.
 * @param mouse_x,mouse_y The pointer position.
 * @param wheel_y The wheel delta in notches.
 */
static void frame(cheese_t *cheese, arena_t *frame_arena, cheese_state_t *outer,
                  cheese_state_t *inner, f32 mouse_x, f32 mouse_y,
                  f32 wheel_y) {
  cheese_input_t input = {.window_w = 400.0f,
                          .window_h = 400.0f,
                          .mouse_x = mouse_x,
                          .mouse_y = mouse_y,
                          .scroll_y = wheel_y};
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);

  cheese_begin_scroll(cheese, null, (cheese_semantics_t){0}, 10.0f, 10.0f,
                      100.0f, 100.0f, cheese_val_f32(0.0f),
                      cheese_val_state(outer));
  rows(cheese, 5, 60.0f);

  if (inner) {
    cheese_begin_scroll(cheese, null, (cheese_semantics_t){0}, 10.0f, 60.0f,
                        100.0f, 100.0f, cheese_val_f32(0.0f),
                        cheese_val_state(inner));
    rows(cheese, 3, 120.0f);
    cheese_end_scroll(cheese);
  }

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

  cheese_state_set_f32(outer, 50.0f);
  frame(&cheese, frame_arena, outer, null, 50.0f, 50.0f, -2.0f);
  assert(cheese_state_get_f32(outer) == 100.0f &&
         "wheel magnitude is preserved");

  cheese_state_set_f32(outer, 50.0f);
  frame(&cheese, frame_arena, outer, null, 50.0f, 50.0f, -0.5f);
  assert(cheese_state_get_f32(outer) == 62.5f &&
         "fractional wheel input moves proportionally");

  cheese_state_set_f32(outer, 0.0f);
  frame(&cheese, frame_arena, outer, null, 50.0f, 50.0f, -1.0f);
  assert(cheese_state_get_f32(outer) == 25.0f &&
         "one notch over the viewport scrolls a quarter of it");

  cheese_state_set_f32(outer, 50.0f);
  frame(&cheese, frame_arena, outer, null, 50.0f, 50.0f, 1.0f);
  assert(cheese_state_get_f32(outer) == 25.0f &&
         "a positive notch scrolls toward the start");

  cheese_state_set_f32(outer, 190.0f);
  frame(&cheese, frame_arena, outer, null, 50.0f, 50.0f, -1.0f);
  assert(cheese_state_get_f32(outer) == 200.0f &&
         "a notch past the end clamps to the largest scroll");

  cheese_state_set_f32(outer, 50.0f);
  frame(&cheese, frame_arena, outer, null, 300.0f, 300.0f, -1.0f);
  assert(cheese_state_get_f32(outer) == 50.0f &&
         "a notch outside the viewport is ignored");

  cheese_state_set_f32(outer, 50.0f);
  cheese_state_set_f32(inner, 0.0f);
  frame(&cheese, frame_arena, outer, inner, 50.0f, 80.0f, -1.0f);
  assert(cheese_state_get_f32(inner) == 25.0f &&
         "the inner viewport takes the notch");
  assert(cheese_state_get_f32(outer) == 50.0f &&
         "the outer viewport leaves a notch the inner one consumed");

  cheese_state_t *sx = cheese_state_f32(cheese.store, "sx", 0.0f);
  cheese_state_t *sy = cheese_state_f32(cheese.store, "sy", 100.0f);
  cheese_input_t diag = {.window_w = 400.0f,
                         .window_h = 400.0f,
                         .scroll_x = -1.0f,
                         .scroll_y = -1.0f};
  cheese_begin(&cheese, frame_arena, null, &g_renderer, diag, 0.016f);
  cheese_scroll_wheel(&cheese, cheese_val_state(sx), cheese_val_state(sy),
                      100.0f, 100.0f, 25.0f);
  cheese_end(&cheese);
  assert(cheese_state_get_f32(sx) == 25.0f && "x moves");
  assert(cheese_state_get_f32(sy) == 100.0f && "y stays at its end");
  f32 ox = -1.0f, oy = -1.0f;
  cheese_scroll_overscroll(&cheese, cheese_val_state(sx), &ox, &oy);
  assert(ox == 0.0f && oy == 0.0f &&
         "a view that moved on x reports no overscroll on y");
  arena_clear(frame_arena);

  printf("scroll_wheel: ok\n");
  arena_free(frame_arena);
  arena_free(arena);
  return 0;
}
