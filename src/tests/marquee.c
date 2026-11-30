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

static cheese_anim_marquee_t g_marquee;

static f32 tick(cheese_t *cheese, arena_t *arena, f32 dt, f32 text_w,
                f32 view_w) {
  cheese_input_t input = {.mouse_x = 0.0f, .mouse_y = 0.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  f32 offset = cheese_anim_marquee_tick(cheese, &g_marquee, text_w, view_w);
  cheese_end(cheese);
  return offset;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_anim_marquee_init(&g_marquee, 50.0f, 20.0f);
  assert(g_marquee.speed == 50.0f && g_marquee.gap == 20.0f &&
         "init stores the speed and gap");
  assert(g_marquee.offset == 0.0f && !g_marquee.active &&
         "init leaves the marquee still");

  cheese_clear_frame_needed(&cheese);
  assert(tick(&cheese, arena, 0.2f, 100.0f, 200.0f) == 0.0f &&
         "text that fits does not scroll");
  assert(!g_marquee.active && "fitting text draws one copy");
  assert(!cheese_needs_frame(&cheese) && "a static marquee does not wake");

  assert(tick(&cheese, arena, 0.2f, 300.0f, 200.0f) == 10.0f &&
         "an overflowing marquee advances by speed * dt");
  assert(g_marquee.active && "overflowing text draws two copies");
  assert(cheese_needs_frame(&cheese) && "a scrolling marquee wakes a frame");

  cheese_anim_marquee_init(&g_marquee, 100.0f, 20.0f);
  f32 max = 0.0f;
  for (u32 i = 0; i < 40; i++) {
    f32 offset = tick(&cheese, arena, 0.2f, 300.0f, 200.0f);
    assert(offset >= 0.0f && offset < 320.0f &&
           "the offset wraps inside one period");
    if (offset > max)
      max = offset;
  }
  assert(max > 280.0f && "the offset reaches the end of the period");

  cheese_anim_marquee_init(&g_marquee, -100.0f, 20.0f);
  f32 back = tick(&cheese, arena, 0.2f, 300.0f, 200.0f);
  assert(fabsf(back - 300.0f) < 0.0001f &&
         "a negative speed wraps backwards into range");

  assert(cheese_anim_marquee_tick(null, &g_marquee, 300.0f, 200.0f) == 0.0f);
  assert(cheese_anim_marquee_tick(&cheese, null, 300.0f, 200.0f) == 0.0f);
  cheese_anim_marquee_init(null, 1.0f, 1.0f);
  cheese_anim_marquee_draw(&cheese, null, 0.0f, 0.0f, null, null,
                           (cheese_color_t){0}, 0.0f);

  return 0;
}
