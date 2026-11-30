/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include "examples/animations.h"

/***********************************/

static void stub(void *userdata) { (void)userdata; }

static f32 g_x;
static f32 g_w;

static void capture_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                         f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)y;
  (void)h;
  (void)color;
  g_x = x;
  g_w = w;
}

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = capture_rect,
};

static cheese_anim_rect_t g_rect;

static void frame_key(cheese_t *cheese, arena_t *arena, f32 dt, f32 x, f32 w) {
  cheese_input_t input = {0};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_rect_begin(cheese, &g_rect);
  cheese_draw_rect(cheese, (cheese_corners_t){0}, x, 0.0f, w, 2.0f,
                   cheese_gradient_solid(cheese_color_hex(0xFFFF6AC1)));
  cheese_anim_rect_end(cheese);
  cheese_end(cheese);
}

static void frame_other(cheese_t *cheese, arena_t *arena, f32 dt) {
  cheese_input_t input = {0};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_rect_begin(cheese, &g_rect);
  cheese_draw_rect(cheese, (cheese_corners_t){0}, 400.0f, 0.0f, 10.0f, 2.0f,
                   cheese_gradient_solid(cheese_color_hex(0xFF112233)));
  cheese_anim_rect_end(cheese);
  cheese_end(cheese);
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_anim_rect_init(&g_rect, cheese_color_hex(0xFFFF6AC1), 0.25f);

  cheese_clear_frame_needed(&cheese);
  frame_key(&cheese, arena, 0.016f, 10.0f, 40.0f);
  assert(g_x == 10.0f && "the first rect draws unchanged");
  assert(!cheese_needs_frame(&cheese) && "an armed idle rect does not wake");

  frame_key(&cheese, arena, 0.10f, 100.0f, 60.0f);
  assert(g_x > 10.0f && g_x < 100.0f && "a jump eases from the old rect");
  assert(g_w > 40.0f && g_w < 60.0f && "the width eases too");
  assert(cheese_needs_frame(&cheese) && "a transition wakes a frame");

  frame_other(&cheese, arena, 0.10f);
  assert(g_x == 400.0f && "a rect in another color is untouched");

  for (u32 i = 0; i < 3; i++)
    frame_key(&cheese, arena, 0.10f, 100.0f, 60.0f);

  cheese_clear_frame_needed(&cheese);
  frame_key(&cheese, arena, 0.10f, 100.0f, 60.0f);
  assert(g_x == 100.0f && g_w == 60.0f && "the transition lands exactly");
  assert(!cheese_needs_frame(&cheese) && "a settled rect does not wake");

  cheese_anim_rect_init(&g_rect, cheese_color_hex(0xFFFF6AC1), 0.0f);
  frame_key(&cheese, arena, 0.10f, 10.0f, 40.0f);
  frame_key(&cheese, arena, 0.10f, 90.0f, 40.0f);
  assert(g_x == 90.0f && "a zero duration passes the rect through");

  cheese_anim_rect_init(null, 0, 1.0f);
  cheese_anim_rect_begin(null, &g_rect);
  cheese_anim_rect_begin(&cheese, null);
  cheese_anim_rect_filter(null, null, null);
  cheese_anim_rect_end(null);

  return 0;
}
