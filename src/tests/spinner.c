/***********************************/

#include <assert.h>
#include <math.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include "examples/animations.h"

/***********************************/

static void stub(void *userdata) { (void)userdata; }

typedef struct {
  f32 cx, cy, radius, start, end, thickness;
  cheese_color_t color;
} arc_t;

static arc_t g_arcs[4];
static u32 g_arc_count;

static void stub_arc(void *userdata, f32 cx, f32 cy, f32 radius, f32 start,
                     f32 end, f32 thickness, cheese_color_t color) {
  (void)userdata;
  if (g_arc_count < 4)
    g_arcs[g_arc_count] = (arc_t){cx, cy, radius, start, end, thickness, color};
  g_arc_count++;
}

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_arc = stub_arc,
};

static cheese_anim_spinner_t g_spinner;

static void frame(cheese_t *cheese, arena_t *arena, f32 dt, f32 radius) {
  cheese_input_t input = {.mouse_x = 0.0f, .mouse_y = 0.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_anim_spinner_tick(cheese, &g_spinner, dt);
  g_arc_count = 0;
  cheese_anim_spinner_draw(cheese, &g_spinner, 10.0f, 20.0f, radius);
  cheese_end(cheese);
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_anim_spinner_init(&g_spinner, 4.0f, 1.5f, 3.0f, 0xFFFF6AC1,
                           0x33FFFFFF);
  assert(g_spinner.angle == 0.0f && "a fresh spinner starts at angle 0");

  cheese_clear_frame_needed(&cheese);
  frame(&cheese, arena, 0.25f, 12.0f);
  assert(fabsf(g_spinner.angle - 1.0f) < 0.0001f &&
         "tick advances by speed times delta");
  assert(cheese_needs_frame(&cheese) && "a running spinner wakes a frame");
  assert(g_arc_count == 2 && "track + arc");
  assert(g_arcs[0].start == 0.0f && g_arcs[0].end > 6.2f &&
         g_arcs[0].color == 0x33FFFFFF && "the track is a full ring");
  assert(g_arcs[1].start == g_spinner.angle &&
         fabsf(g_arcs[1].end - (g_spinner.angle + 1.5f)) < 0.0001f &&
         g_arcs[1].color == 0xFFFF6AC1 && "the arc starts at the head");
  assert(g_arcs[1].cx == 10.0f && g_arcs[1].cy == 20.0f &&
         g_arcs[1].radius == 12.0f && g_arcs[1].thickness == 3.0f &&
         "geometry passes through unchanged");

  for (u32 i = 0; i < 20; i++)
    frame(&cheese, arena, 0.25f, 12.0f);
  assert(g_spinner.angle >= 0.0f && g_spinner.angle < 6.2831853f &&
         "the angle wraps at a full turn");

  g_spinner.speed = 0.0f;
  f32 still = g_spinner.angle;
  cheese_clear_frame_needed(&cheese);
  frame(&cheese, arena, 0.25f, 12.0f);
  assert(g_spinner.angle == still && "speed 0 does not advance");
  assert(!cheese_needs_frame(&cheese) && "speed 0 does not wake a frame");

  g_spinner.track = 0x00FFFFFFu;
  g_arc_count = 0;
  cheese_anim_spinner_draw(&cheese, &g_spinner, 10.0f, 20.0f, 12.0f);
  assert(g_arc_count == 1 && "a transparent track draws no ring");

  g_spinner.thickness = 40.0f;
  g_arc_count = 0;
  cheese_anim_spinner_draw(&cheese, &g_spinner, 10.0f, 20.0f, 12.0f);
  assert(g_arcs[0].thickness == 12.0f && "the band never exceeds the radius");

  g_arc_count = 0;
  cheese_anim_spinner_draw(&cheese, &g_spinner, 10.0f, 20.0f, 0.0f);
  assert(g_arc_count == 0 && "no radius draws nothing");

  cheese_anim_spinner_init(&g_spinner, 4.0f, -1.0f, -2.0f, 0xFFFFFFFFu, 0);
  assert(g_spinner.sweep == 0.0f && g_spinner.thickness == 1.0f &&
         "init clamps sweep and thickness");
  g_arc_count = 0;
  cheese_anim_spinner_draw(&cheese, &g_spinner, 0.0f, 0.0f, 4.0f);
  assert(g_arc_count == 0 && "zero sweep draws no arc");

  cheese_anim_spinner_init(null, 1.0f, 1.0f, 1.0f, 0xFFFFFFFFu, 0);
  cheese_anim_spinner_tick(null, &g_spinner, 1.0f);
  cheese_anim_spinner_tick(&cheese, null, 1.0f);
  cheese_anim_spinner_draw(null, &g_spinner, 0.0f, 0.0f, 1.0f);
  cheese_anim_spinner_draw(&cheese, null, 0.0f, 0.0f, 1.0f);

  return 0;
}
