/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

typedef struct {
  cheese_corners_t radius;
  f32 x, y, w, h;
  cheese_color_t color;
} rect_t;

static rect_t g_rects[16];
static u32 g_rect_count;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  if (g_rect_count < 16)
    g_rects[g_rect_count++] = (rect_t){radius, x, y, w, h, color};
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t style = cheese_style_new();
  cheese_style_set_corner_radius(&style, 1.0f, 2.0f, 3.0f, 4.0f);
  assert(style.corner_radius.top_left == 1.0f);
  assert(style.corner_radius.top_right == 2.0f);
  assert(style.corner_radius.bottom_left == 3.0f);
  assert(style.corner_radius.bottom_right == 4.0f);

  cheese_style_set_corner_radius_uniform(&style, 5.0f);
  assert(style.corner_radius.top_left == 5.0f);
  assert(style.corner_radius.top_right == 5.0f);
  assert(style.corner_radius.bottom_left == 5.0f);
  assert(style.corner_radius.bottom_right == 5.0f);

  cheese_style_set_corner_radius_inherit(&style);
  assert(style.corner_radius.top_left == -1.0f);
  assert(style.corner_radius.top_right == -1.0f);
  assert(style.corner_radius.bottom_left == -1.0f);
  assert(style.corner_radius.bottom_right == -1.0f);

  cheese_style_t dest = cheese_style_new();
  cheese_style_set_corner_radius_uniform(&dest, 5.0f);
  cheese_style_t src = cheese_style_new();
  src.corner_radius.top_right = 7.0f;
  src.corner_radius.bottom_right = 9.0f;
  cheese_style_override(frame, &dest, &src);
  assert(dest.corner_radius.top_left == 5.0f);
  assert(dest.corner_radius.top_right == 7.0f);
  assert(dest.corner_radius.bottom_left == 5.0f);
  assert(dest.corner_radius.bottom_right == 9.0f);

  cheese_style_t merged = cheese_style_new();
  merged.corner_radius.bottom_left = 3.0f;
  merged.corner_radius.bottom_right = 4.0f;
  cheese_style_t base = cheese_style_new();
  cheese_style_set_corner_radius_uniform(&base, 2.0f);
  cheese_style_merge(frame, &merged, &base);
  assert(merged.corner_radius.top_left == 2.0f);
  assert(merged.corner_radius.top_right == 2.0f);
  assert(merged.corner_radius.bottom_left == 3.0f);
  assert(merged.corner_radius.bottom_right == 4.0f);

  cheese_style_t scope = cheese_style_new();
  cheese_style_set_corner_radius(&scope, 1.0f, 2.0f, 3.0f, 4.0f);
  cheese_push_style(&cheese, scope);

  cheese_style_t out;
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_NONE, null, null);
  assert(out.corner_radius.top_left == 1.0f);
  assert(out.corner_radius.top_right == 2.0f);
  assert(out.corner_radius.bottom_left == 3.0f);
  assert(out.corner_radius.bottom_right == 4.0f);

  cheese_style_t explicit = cheese_style_new();
  cheese_style_set_corner_radius(&explicit, 9.0f, 8.0f, 7.0f, 6.0f);
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_NONE, null, &explicit);
  assert(out.corner_radius.top_left == 9.0f);
  assert(out.corner_radius.top_right == 8.0f);
  assert(out.corner_radius.bottom_left == 7.0f);
  assert(out.corner_radius.bottom_right == 6.0f);

  cheese_pop_style(&cheese);

  cheese_style_t drawn = cheese_style_new();
  cheese_style_set_corner_radius(&drawn, 1.0f, 2.0f, 3.0f, 4.0f);

  g_rect_count = 0;
  cheese_draw_bg(&cheese, &drawn, 10.0f, 20.0f, 100.0f, 50.0f, 0xFF112233, 0,
                 1.0f);
  assert(g_rect_count == 1 && "the fill reaches draw_rect once");
  assert(g_rects[0].radius.top_left == 1.0f);
  assert(g_rects[0].radius.top_right == 2.0f);
  assert(g_rects[0].radius.bottom_left == 3.0f);
  assert(g_rects[0].radius.bottom_right == 4.0f);
  assert(g_rects[0].x == 10.0f && g_rects[0].y == 20.0f);
  assert(g_rects[0].w == 100.0f && g_rects[0].h == 50.0f);
  assert(g_rects[0].color == 0xFF112233);

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
