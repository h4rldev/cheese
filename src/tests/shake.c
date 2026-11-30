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

static cheese_anim_shake_t g_shake;

static f32 local_x(cheese_t *cheese) {
  f32 x = 0.0f, y = 0.0f;
  cheese_mouse_local(cheese, &x, &y);
  return x;
}

static f32 frame(cheese_t *cheese, arena_t *arena, f32 dt) {
  cheese_input_t input = {.mouse_x = 50.0f, .mouse_y = 10.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_shake_begin(cheese, &g_shake);
  f32 x = local_x(cheese);
  cheese_anim_shake_end(cheese);
  cheese_end(cheese);
  return x;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_anim_shake_init(&g_shake, 6.0f, 0.35f, 55.0f);

  cheese_clear_frame_needed(&cheese);
  assert(frame(&cheese, arena, 0.016f) == 50.0f &&
         "an idle shake maps the pointer");
  assert(!cheese_needs_frame(&cheese) && "an idle shake does not wake");

  cheese_anim_shake_start(&g_shake);
  cheese_clear_frame_needed(&cheese);
  assert(fabsf(frame(&cheese, arena, 0.02f) - 50.0f) > 0.5f &&
         "a running shake offsets the widget");
  assert(cheese_needs_frame(&cheese) && "a running shake wakes a frame");

  for (u32 i = 0; i < 40; i++)
    frame(&cheese, arena, 0.02f);

  cheese_clear_frame_needed(&cheese);
  assert(frame(&cheese, arena, 0.02f) == 50.0f && "the shake settles exactly");
  assert(!cheese_needs_frame(&cheese) && "a settled shake does not wake");

  cheese_anim_shake_start(&g_shake);
  f32 first = frame(&cheese, arena, 0.10f);
  cheese_anim_shake_start(&g_shake);
  assert(fabsf(frame(&cheese, arena, 0.10f) - first) < 0.01f &&
         "retriggering restarts the same curve");

  cheese_anim_shake_init(null, 1.0f, 1.0f, 1.0f);
  cheese_anim_shake_start(null);
  cheese_anim_shake_begin(null, &g_shake);
  cheese_anim_shake_begin(&cheese, null);
  cheese_anim_shake_end(null);

  return 0;
}
