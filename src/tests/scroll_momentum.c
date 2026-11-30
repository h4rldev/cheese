/***********************************/

#include <assert.h>
#include <stdio.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/scroll.h>
#include <cheese/core/state.h>

#include "examples/animations.h"

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t corners, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata, (void)corners, (void)x, (void)y, (void)w, (void)h,
      (void)color;
}

//
//
//

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata, (void)x, (void)y, (void)w, (void)h;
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
 * @brief Begin a frame with the given wheel input.
 * @details The wheel is frame state: `cheese_begin` clamps it to `-1..1` and
 * `cheese_end` clears it, so it must be fed between the two.
 *
 * @param cheese The context.
 * @param frame_arena The frame arena.
 * @param dt The frame time in seconds.
 * @param wheel The vertical wheel notch, `-1..1`.
 */
static void begin_frame(cheese_t *cheese, arena_t *frame_arena, f32 dt,
                        f32 wheel) {
  cheese_input_t input = {.scroll_y = wheel};
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, dt);
}

//
//
//

static void end_frame(cheese_t *cheese, arena_t *frame_arena) {
  cheese_end(cheese);
  arena_clear(frame_arena);
}

//
//
//

/**
 * @brief Feed one wheel notch through the funnel.
 *
 * @param cheese The context.
 * @param offset The binding the notch drives.
 */
static void notch(cheese_t *cheese, cheese_state_t *offset) {
  cheese_scroll_wheel(cheese, cheese_val_f32(0.0f), cheese_val_state(offset),
                      0.0f, 200.0f, 25.0f);
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  arena_t *frame_arena = arena_new(MiB(4), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_anim_scroll_t scroll;
  cheese_state_t *offset = cheese_state_f32(cheese.store, "offset", 0.0f);

  cheese_anim_scroll_init(&scroll, 0.2f, CHEESE_EASE_LINEAR);
  cheese_anim_scroll_attach(&cheese, &scroll);
  assert(cheese.scroll_physics == cheese_anim_scroll_hook &&
         "attach installs the hook");

  begin_frame(&cheese, frame_arena, 0.05f, -1.0f);
  notch(&cheese, offset);
  assert(cheese_state_get_f32(offset) == 0.0f &&
         "the hook holds the view while the ease owns the motion");
  cheese_anim_scroll_tick(&cheese, &scroll);
  assert(cheese_state_get_f32(offset) == 6.25f &&
         "the tick glides a quarter of the way in a quarter of the duration");
  end_frame(&cheese, frame_arena);

  for (u32 i = 0; i < 3; i++) {
    begin_frame(&cheese, frame_arena, 0.05f, 0.0f);
    cheese_anim_scroll_tick(&cheese, &scroll);
    end_frame(&cheese, frame_arena);
  }
  assert(cheese_state_get_f32(offset) == 25.0f &&
         "the glide lands exactly on the notch");

  begin_frame(&cheese, frame_arena, 0.05f, 0.0f);
  cheese_clear_frame_needed(&cheese);
  cheese_anim_scroll_tick(&cheese, &scroll);
  assert(!cheese_needs_frame(&cheese) && "a settled view does not wake");
  end_frame(&cheese, frame_arena);

  begin_frame(&cheese, frame_arena, 0.05f, -1.0f);
  notch(&cheese, offset);
  cheese_anim_scroll_tick(&cheese, &scroll);
  assert(cheese_state_get_f32(offset) == 31.25f &&
         "a second notch eases on from the drawn offset");
  end_frame(&cheese, frame_arena);

  for (u32 i = 0; i < 4; i++) {
    begin_frame(&cheese, frame_arena, 0.05f, 0.0f);
    cheese_anim_scroll_tick(&cheese, &scroll);
    end_frame(&cheese, frame_arena);
  }
  assert(cheese_state_get_f32(offset) == 50.0f && "the second notch settles");

  cheese_state_set_f32(offset, 120.0f);
  begin_frame(&cheese, frame_arena, 0.05f, 0.0f);
  cheese_clear_frame_needed(&cheese);
  cheese_anim_scroll_tick(&cheese, &scroll);
  assert(cheese_state_get_f32(offset) == 120.0f &&
         "an outside write is not fought by the ease");
  assert(!cheese_needs_frame(&cheese) &&
         "a snapped ease does not wake a frame");
  end_frame(&cheese, frame_arena);

  begin_frame(&cheese, frame_arena, 0.05f, -1.0f);
  notch(&cheese, offset);
  cheese_anim_scroll_tick(&cheese, &scroll);
  assert(cheese_state_get_f32(offset) == 126.25f &&
         "the ease restarts from where the drag left it");
  end_frame(&cheese, frame_arena);

  cheese_anim_scroll_attach(&cheese, null);
  assert(cheese.scroll_physics == null && "detach clears the hook");

  cheese_state_set_f32(offset, 0.0f);
  cheese_anim_scroll_init(&scroll, 0.0f, CHEESE_EASE_LINEAR);
  begin_frame(&cheese, frame_arena, 0.05f, -1.0f);
  notch(&cheese, offset);
  assert(cheese_state_get_f32(offset) == 25.0f &&
         "zero duration snaps without a tick");
  end_frame(&cheese, frame_arena);

  cheese_anim_scroll_init(null, 0.2f, CHEESE_EASE_LINEAR);
  cheese_anim_scroll_attach(null, &scroll);
  cheese_anim_scroll_tick(null, &scroll);
  cheese_anim_scroll_tick(&cheese, null);
  assert(cheese.scroll_physics == null && "null safety");

  printf("scroll_momentum: ok\n");
  return 0;
}
