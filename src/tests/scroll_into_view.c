/***********************************/

#include <assert.h>
#include <stdio.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/layout.h>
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
 * @brief Draw one frame with a 300px scroll viewport and an optional reveal.
 *
 * @details The viewport sits at (10, 10) and is 100x100, so content coordinate
 * @c c is drawn at @c 10 - scroll + c and the largest scroll is 200.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena, cleared at the end.
 * @param scroll_y The bound vertical scroll state.
 * @param reveal The rect to reveal in screen space, or a zero rect for none.
 */
static void frame(cheese_t *cheese, arena_t *frame_arena,
                  cheese_state_t *scroll_y, cheese_rect_t reveal) {
  cheese_input_t input = {.window_w = 400.0f, .window_h = 400.0f};
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);

  cheese_begin_scroll(cheese, null, (cheese_semantics_t){0}, 10.0f, 10.0f,
                      cheese_px(100.0f), cheese_px(100.0f),
                      cheese_val_f32(0.0f), cheese_val_state(scroll_y));
  cheese_layout_t *flow = cheese_current_layout(cheese);
  flow->horizontal = false;
  flow->wrap = false;
  flow->columns = 0;
  flow->spacing = 0.0f;

  for (u32 row = 0; row < 5; row++) {
    f32 w = 100.0f, h = 60.0f, x, y;
    cheese_layout_place(cheese, &w, &h, &x, &y);
  }

  if (reveal.w > 0)
    cheese_scroll_into_view(cheese, (f32)reveal.x, (f32)reveal.y, (f32)reveal.w,
                            (f32)reveal.h);

  cheese_end_scroll(cheese);
  cheese_end(cheese);
  arena_clear(frame_arena);
}

/***********************************/

int main(void) {
  arena_t *arena = arena_new(MiB(32), MiB(1));
  arena_t *frame_arena = arena_new(MiB(32), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_state_t *scroll_y = cheese_state_f32(cheese.store, "scroll_y", 0.0f);

  frame(&cheese, frame_arena, scroll_y, (cheese_rect_t){0, 250, 100, 40});
  assert(cheese_state_get_f32(scroll_y) == 180.0f &&
         "a rect below the viewport scrolls down the minimum distance");

  frame(&cheese, frame_arena, scroll_y, (cheese_rect_t){0, -180, 100, 40});
  assert(cheese_state_get_f32(scroll_y) == 0.0f &&
         "a rect above the viewport scrolls back to the content start");

  cheese_state_set_f32(scroll_y, 100.0f);
  frame(&cheese, frame_arena, scroll_y, (cheese_rect_t){0, 20, 100, 40});
  assert(cheese_state_get_f32(scroll_y) == 100.0f &&
         "a visible rect leaves the scroll untouched");

  cheese_state_set_f32(scroll_y, 0.0f);
  frame(&cheese, frame_arena, scroll_y, (cheese_rect_t){0, 600, 100, 40});
  assert(cheese_state_get_f32(scroll_y) == 200.0f &&
         "a reveal past the content clamps to the largest scroll");

  cheese_state_set_f32(scroll_y, 50.0f);
  frame(&cheese, frame_arena, scroll_y, (cheese_rect_t){0, 0, 0, 0});
  assert(cheese_state_get_f32(scroll_y) == 50.0f &&
         "no reveal leaves the scroll untouched");

  cheese_input_t input = {.window_w = 400.0f, .window_h = 400.0f};
  cheese_begin(&cheese, frame_arena, null, &g_renderer, input, 0.016f);
  cheese_scroll_into_view(&cheese, 0.0f, 0.0f, 10.0f, 10.0f);
  cheese_end(&cheese);
  arena_clear(frame_arena);
  assert(cheese_state_get_f32(scroll_y) == 50.0f &&
         "a reveal outside a viewport is a no-op");

  printf("scroll_into_view: ok\n");
  arena_free(frame_arena);
  arena_free(arena);
  return 0;
}
