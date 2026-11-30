/***********************************/

#include <assert.h>
#include <stdio.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include "examples/animations.h"

/***********************************/

static void stub(void *userdata) { (void)userdata; }

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

static cheese_anim_overscroll_t g_nudge;

//
//
//

static f32 tick(cheese_t *cheese, arena_t *arena, f32 blocked, f32 dt) {
  cheese_begin(cheese, arena, null, &g_renderer, (cheese_input_t){0}, dt);
  f32 out = cheese_anim_overscroll_tick(cheese, &g_nudge, blocked);
  cheese_end(cheese);

  return out;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_anim_overscroll_init(&g_nudge, 0.25f, 24.0f, 12.0f);

  assert(cheese_anim_overscroll_tick(null, &g_nudge, 10.0f) == 0.0f);
  assert(cheese_anim_overscroll_tick(&cheese, null, 10.0f) == 0.0f);

  assert(tick(&cheese, arena, 0.0f, 0.016f) == 0.0f);
  cheese_clear_frame_needed(&cheese);
  assert(tick(&cheese, arena, 0.0f, 0.016f) == 0.0f);
  assert(!cheese_needs_frame(&cheese) && "a resting nudge does not wake");

  f32 out = tick(&cheese, arena, 40.0f, 0.016f);
  assert(out < 0.0f && out >= -10.0f && "the gain scales the blocked distance");

  for (u32 i = 0; i < 8; i++)
    out = tick(&cheese, arena, 400.0f, 0.016f);
  assert(out < -18.0f && out >= -24.0f && "the nudge is bounded by its limit");

  cheese_anim_overscroll_init(&g_nudge, 0.25f, 24.0f, 12.0f);
  out = tick(&cheese, arena, -40.0f, 0.016f);
  assert(out > 0.0f && out <= 10.0f && "a scroll past the start mirrors it");

  for (u32 i = 0; i < 400; i++)
    out = tick(&cheese, arena, 0.0f, 0.016f);
  assert(out > -0.01f && out < 0.01f && "the nudge eases back to rest");

  cheese_clear_frame_needed(&cheese);
  tick(&cheese, arena, 0.0f, 0.016f);
  assert(!cheese_needs_frame(&cheese) && "a settled nudge does not wake");

  printf("overscroll: ok\n");
  arena_free(arena);

  return 0;
}
