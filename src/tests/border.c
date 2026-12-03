/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/render/draw.h>

#include <cheese/style.h>

/***********************************/

static u32 g_tri_verts;
static u32 g_tri_calls;
static u32 g_line_calls;
static u32 g_painter_hits;

//
//
//

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void draw_triangles(void *userdata, const cheese_vertex_t *vertices,
                           u32 count) {
  (void)userdata;
  (void)vertices;
  g_tri_verts += count;
  g_tri_calls++;
}

//
//
//

static void draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)x1;
  (void)y1;
  (void)x2;
  (void)y2;
  (void)thickness;
  (void)color;
  g_line_calls++;
}

//
//
//

static void painter(cheese_t *cheese, const cheese_style_t *style,
                    const cheese_border_ring_t *ring, f32 x, f32 y, f32 w,
                    f32 h, void *userdata) {
  (void)cheese;
  (void)style;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)userdata;

  assert(ring->sides == CHEESE_SIDE_ALL);
  g_painter_hits++;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .draw_triangles = draw_triangles,
    .draw_line = draw_line,
    .flush_deferred = stub,
    .flush_draws = stub,
};

//
//
//

static void reset_counts(void) {
  g_tri_verts = 0;
  g_tri_calls = 0;
  g_line_calls = 0;
}

//
//
//

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t style = cheese_style_new();
  cheese_style_prop_set_f32(&cheese, &style, cheese.core_props.border_width,
                            2.0f);
  cheese_style_prop_set_color(&cheese, &style, cheese.core_props.border_color,
                              cheese_color_rgb(200, 30, 30));

  cheese_border_ring_t ring;
  u32 sides = cheese_border_ring_resolve(&cheese, &style, &ring);
  assert(sides == CHEESE_SIDE_ALL && "all sides resolve when a width is set");
  assert(ring.sides == CHEESE_SIDE_ALL);
  for (u32 i = 0; i < 4; i++) {
    assert(ring.width[i] == 2.0f);
    assert(ring.color[i] == cheese_color_rgb(200, 30, 30));
  }

  u32 count = 0;
  const cheese_border_run_t *runs =
      cheese_border_runs(&cheese, &ring, 10, 10, 200, 100, &count);
  assert(runs && count > 0 && count <= 40);
  f32 s = runs[0].s0;
  for (u32 i = 0; i < count; i++) {
    assert(runs[i].s0 == s && "runs are contiguous");
    assert(runs[i].s1 > runs[i].s0);
    s = runs[i].s1;
  }

  reset_counts();
  cheese_draw_border(&cheese, &style, 10, 10, 200, 100);
  u32 solid_verts = g_tri_verts;
  assert(solid_verts > 0 && g_tri_calls > 0);

  cheese_style_prop_set_f32(&cheese, &style, cheese.core_props.border_dash,
                            4.0f);
  cheese_style_prop_set_f32(&cheese, &style, cheese.core_props.border_gap,
                            2.0f);

  reset_counts();
  cheese_draw_border(&cheese, &style, 10, 10, 200, 100);
  assert(g_line_calls > 0 && g_tri_verts == 0 &&
         "dashes stroke anti-aliased lines, not triangles");

  reset_counts();
  cheese_border_stroke_band(&cheese, runs, count, 0.0f, 1.0f / 3.0f, 0.0f, 0.0f,
                            0.0f);
  cheese_border_stroke_band(&cheese, runs, count, 2.0f / 3.0f, 1.0f, 0.0f, 0.0f,
                            0.0f);
  assert(g_tri_verts > solid_verts && "two bands draw more than one stroke");

  cheese_style_t painted = cheese_style_new();
  cheese_style_prop_set_f32(&cheese, &painted, cheese.core_props.border_width,
                            2.0f);
  cheese_style_prop_set_color(&cheese, &painted, cheese.core_props.border_color,
                              cheese_color_rgb(200, 30, 30));
  cheese_style_prop_set_border_painter(
      &cheese, &painted, (cheese_border_painter_t){.draw = painter});

  reset_counts();
  cheese_draw_border(&cheese, &painted, 10, 10, 200, 100);
  assert(g_painter_hits == 1 && "the painter replaces the default stroke");
  assert(g_tri_verts == 0);

  arena_free(frame);
  return 0;
}
