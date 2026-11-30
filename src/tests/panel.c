/***********************************/

#include <assert.h>
#include <math.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include "examples/animations.h"

/***********************************/

static void stub(void *userdata) { (void)userdata; }

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
}

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

static cheese_anim_panel_t g_panel;

static f32 frame(cheese_t *cheese, arena_t *arena, f32 dt) {
  cheese_input_t input = {.mouse_x = 20.0f, .mouse_y = 20.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_panel_begin(cheese, &g_panel, 0.0f, 0.0f, 100.0f, 40.0f);
  f32 x = 0.0f, y = 0.0f;
  cheese_mouse_local(cheese, &x, &y);
  cheese_anim_panel_end(cheese);
  cheese_end(cheese);
  return y;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_anim_panel_init(&g_panel, 24.0f, 0.94f, 0.28f);

  cheese_clear_frame_needed(&cheese);
  assert(frame(&cheese, arena, 0.016f) == 20.0f &&
         "a shown panel draws at the identity transform");
  assert(!cheese_needs_frame(&cheese) && "a shown panel does not wake");

  cheese_anim_panel_set(&g_panel, false);
  cheese_clear_frame_needed(&cheese);
  f32 y = frame(&cheese, arena, 0.05f);
  assert(y != 20.0f && "hiding moves the panel");
  assert(cheese_needs_frame(&cheese) && "a hiding panel wakes a frame");

  for (u32 i = 0; i < 10; i++)
    frame(&cheese, arena, 0.05f);

  cheese_clear_frame_needed(&cheese);
  y = frame(&cheese, arena, 0.05f);
  assert(fabsf(y + 5.53f) < 0.05f && "the hidden panel settles on its offset");
  assert(!cheese_needs_frame(&cheese) && "a hidden panel does not wake");

  cheese_anim_panel_set(&g_panel, true);
  for (u32 i = 0; i < 10; i++)
    frame(&cheese, arena, 0.05f);

  cheese_clear_frame_needed(&cheese);
  assert(frame(&cheese, arena, 0.05f) == 20.0f &&
         "the revealed panel returns to the identity transform");
  assert(!cheese_needs_frame(&cheese) && "a settled panel does not wake");

  cheese_anim_panel_init(null, 1.0f, 1.0f, 1.0f);
  cheese_anim_panel_set(null, true);
  cheese_anim_panel_begin(null, &g_panel, 0.0f, 0.0f, 1.0f, 1.0f);
  cheese_anim_panel_begin(&cheese, null, 0.0f, 0.0f, 1.0f, 1.0f);
  cheese_anim_panel_end(null);

  return 0;
}
