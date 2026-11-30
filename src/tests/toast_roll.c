/***********************************/

#include <assert.h>
#include <math.h>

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

static cheese_anim_toast_state_t g_state;

//
//
//

static cheese_transform_t panel(cheese_t *cheese, f32 remaining, f32 alpha) {
  cheese_toast_t toast = {.id = 1, .duration = 2.0f, .remaining = remaining};
  return cheese_anim_toast_transform(cheese, &toast, 40.0f, 10.0f, 200.0f,
                                     44.0f, alpha, &g_state);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_input_t input = {0};

  /* No slide and no exit, so only the unroll moves the panel. */
  cheese_anim_toast_state_init(&g_state, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 16.0f);

  cheese_begin(&cheese, arena, null, &g_renderer, input, 0.016f);

  cheese_transform_t t = panel(&cheese, 2.0f, 1.0f);
  assert(t.d == 1.0f && t.e == 0.0f && t.f == 0.0f &&
         "roll 0 keeps the panel unscaled");

  g_state.entry_x = 1.0f;
  t = panel(&cheese, 2.0f, 1.0f);
  assert(t.e == 200.0f && t.d == 1.0f && "roll 0 keeps the plain slide");

  g_state.entry_x = 0.0f;
  g_state.roll = 1.0f;
  t = panel(&cheese, 2.0f, 1.0f);
  assert(t.d == 0.0f && "a fresh toast starts fully unrolled");

  f32 x = 0.0f, y = 0.0f;
  cheese_transform_point(t, 40.0f, 10.0f, &x, &y);
  assert(y == 10.0f && "the unroll keeps the panel's top edge fixed");

  t = panel(&cheese, 1.9f, 1.0f);
  assert(t.d > 0.8f && t.d < 0.9f && "the panel unrolls as it enters");

  t = panel(&cheese, 1.0f, 1.0f);
  assert(t.d == 1.0f && "the settled panel is full height");

  g_state.entry_x = 1.0f;
  t = panel(&cheese, 1.9f, 1.0f);
  cheese_transform_point(t, 240.0f, 10.0f, &x, &y);
  assert(y == 10.0f && "the pivot follows the slide offset");

  g_state.entry_x = 0.0f;
  t = panel(&cheese, 2.0f, 0.0f);
  assert(t.d == 0.0f && "a fading toast unrolls shut again");

  assert(cheese_anim_toast_transform(null, null, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f,
                                     &g_state)
                 .a == 1.0f &&
         "null arguments return the identity transform");

  cheese_toast_t toast = {.id = 2, .duration = 2.0f, .remaining = 2.0f};
  assert(cheese_anim_toast_transform(&cheese, &toast, 0.0f, 0.0f, 1.0f, 1.0f,
                                     1.0f, null)
                 .a == 1.0f &&
         "a null state returns the identity transform");

  cheese_end(&cheese);

  return 0;
}
