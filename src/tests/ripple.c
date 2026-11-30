/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include "examples/animations.h"

/***********************************/

static u32 g_arcs;

static void stub(void *userdata) { (void)userdata; }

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

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
}

static void stub_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                     f32 start_angle, f32 end_angle, f32 thickness,
                     cheese_color_t color) {
  (void)userdata;
  (void)cx;
  (void)cy;
  (void)radius;
  (void)start_angle;
  (void)end_angle;
  (void)thickness;
  (void)color;

  assert(radius > 0.0f && "a ring never has a zero radius");
  g_arcs++;
}

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_arc = stub_arc,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

static cheese_anim_ripple_t g_ripple;

static void frame(cheese_t *cheese, arena_t *arena, f32 mx, f32 my, b32 down,
                  f32 dt) {
  cheese_input_t input = {
      .mouse_x = mx,
      .mouse_y = my,
      .mouse_buttons = down ? CHEESE_MOUSE_LEFT : 0,
  };
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  g_arcs = 0;
  cheese_style_t style = cheese_style_new();
  cheese_anim_ripple_begin(cheese, &g_ripple, 0.0f, 0.0f, 100.0f, 40.0f);
  cheese_anim_ripple_apply(cheese, &style, &g_ripple);
  cheese_draw_bg(cheese, &style, 0.0f, 0.0f, 100.0f, 40.0f, 0xFF112233, 0,
                 1.0f);
  cheese_end(cheese);
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_anim_ripple_init(&g_ripple, 0.4f, 5.0f, 0xFFFFFFFF);

  frame(&cheese, arena, 20.0f, 10.0f, false, 0.016f);
  assert(g_arcs == 0 && "idle draws no ring");

  frame(&cheese, arena, 20.0f, 10.0f, true, 0.016f);
  assert(g_arcs == 1 && "a fresh press spawns one ring");

  frame(&cheese, arena, 20.0f, 10.0f, true, 0.016f);
  assert(g_arcs == 1 && "holding does not spawn again");

  frame(&cheese, arena, 20.0f, 10.0f, false, 0.016f);
  frame(&cheese, arena, 400.0f, 300.0f, true, 0.016f);
  assert(g_arcs == 1 && "a press outside the rect spawns nothing");

  for (u32 i = 0; i < 16; i++) {
    frame(&cheese, arena, 20.0f, 10.0f, false, 0.05f);
    frame(&cheese, arena, 20.0f, 10.0f, true, 0.05f);
  }
  assert(g_arcs >= 1 && g_arcs <= 4 && "rings are bounded by four slots");

  for (u32 i = 0; i < 40; i++)
    frame(&cheese, arena, 20.0f, 10.0f, false, 0.05f);
  assert(g_arcs == 0 && "rings expire");

  return 0;
}
