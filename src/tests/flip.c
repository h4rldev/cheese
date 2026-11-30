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

static cheese_anim_flip_t g_flip;

static void frame(cheese_t *cheese, arena_t *arena, f32 dt) {
  cheese_input_t input = {.mouse_x = 0.0f, .mouse_y = 0.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_flip_begin(cheese, &g_flip);
  cheese_end(cheese);
}

static f32 offset(cheese_t *cheese, arena_t *arena, f32 dt, u64 id, f32 y) {
  cheese_input_t input = {.mouse_x = 0.0f, .mouse_y = 0.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_flip_begin(cheese, &g_flip);
  f32 dy = cheese_anim_flip_offset(cheese, &g_flip, id, y);
  cheese_end(cheese);
  return dy;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_anim_flip_init(&g_flip, 0.2f, CHEESE_EASE_LINEAR);
  assert(g_flip.duration == 0.2f && "init stores the duration");

  cheese_clear_frame_needed(&cheese);
  assert(offset(&cheese, arena, 0.0f, 1, 20.0f) == 0.0f &&
         "an item seen for the first time does not move");
  assert(!cheese_needs_frame(&cheese) && "first sight does not wake a frame");

  assert(offset(&cheese, arena, 0.0f, 1, 60.0f) == -40.0f &&
         "a moved item is drawn at its previous position");
  assert(cheese_needs_frame(&cheese) && "a reflow wakes a frame");

  f32 mid = offset(&cheese, arena, 0.05f, 1, 60.0f);
  assert(mid < 0.0f && mid > -40.0f && "the offset eases toward 0");

  for (u32 i = 0; i < 10; i++)
    offset(&cheese, arena, 0.05f, 1, 60.0f);

  cheese_clear_frame_needed(&cheese);
  assert(offset(&cheese, arena, 0.05f, 1, 60.0f) == 0.0f &&
         "the reflow settles exactly");
  assert(!cheese_needs_frame(&cheese) && "a settled item does not wake");

  assert(offset(&cheese, arena, 0.0f, 2, 60.0f) == 0.0f);
  assert(offset(&cheese, arena, 0.0f, 2, 20.0f) == 40.0f &&
         "an item moving up is drawn below its target");

  f32 drawn = offset(&cheese, arena, 0.0f, 2, 20.0f);
  f32 next = offset(&cheese, arena, 0.0f, 2, 100.0f);
  assert(fabsf(next - (drawn - 80.0f)) < 0.0001f &&
         "a mid-flight retarget starts from the drawn position");

  for (u32 i = 0; i < 10; i++)
    offset(&cheese, arena, 0.05f, 2, 100.0f);

  frame(&cheese, arena, 0.016f);
  frame(&cheese, arena, 0.016f);
  assert(offset(&cheese, arena, 0.0f, 2, 200.0f) == 0.0f &&
         "an item not drawn for a frame is forgotten");

  cheese_anim_flip_init(&g_flip, 0.0f, CHEESE_EASE_LINEAR);
  assert(offset(&cheese, arena, 0.0f, 3, 0.0f) == 0.0f);
  assert(offset(&cheese, arena, 0.0f, 3, 50.0f) == 0.0f &&
         "a zero duration snaps without an offset");

  cheese_anim_flip_init(null, 1.0f, CHEESE_EASE_LINEAR);
  cheese_anim_flip_begin(null, &g_flip);
  cheese_anim_flip_begin(&cheese, null);
  assert(cheese_anim_flip_offset(null, &g_flip, 1, 0.0f) == 0.0f);
  assert(cheese_anim_flip_offset(&cheese, null, 1, 0.0f) == 0.0f);
  assert(cheese_anim_flip_offset(&cheese, &g_flip, 0, 0.0f) == 0.0f);

  return 0;
}
