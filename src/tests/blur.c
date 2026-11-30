/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/render/draw.h>

#include <cheese/style.h>

/***********************************/

static i32 g_rect_calls;
static i32 g_blur_calls;

static f32 g_blur_x;
static f32 g_blur_y;
static f32 g_blur_w;
static f32 g_blur_h;
static f32 g_blur_radius;
static f32 g_blur_amount;

static void rect_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;

  g_rect_calls++;
}

//
//
//

static void blur_blur(void *userdata, f32 x, f32 y, f32 w, f32 h,
                      cheese_corners_t radius, f32 blur) {
  (void)userdata;

  g_blur_calls++;
  g_blur_x = x;
  g_blur_y = y;
  g_blur_w = w;
  g_blur_h = h;
  g_blur_radius = radius.top_left;
  g_blur_amount = blur;
}

//
//
//

static void stub(void *userdata) { (void)userdata; }

//
//
//

static cheese_renderer_t g_blur_renderer = {
    .draw_rect = rect_rect,
    .effects =
        {
            .backdrop_blur = blur_blur,
        },
    .flush_deferred = stub,
    .flush_draws = stub,
};

//
//
//

static cheese_renderer_t g_flat_renderer = {
    .draw_rect = rect_rect,
    .flush_deferred = stub,
    .flush_draws = stub,
};

//
//
//

static void reset_counts(void) {
  g_rect_calls = 0;
  g_blur_calls = 0;
  g_blur_x = 0.0f;
  g_blur_y = 0.0f;
  g_blur_w = 0.0f;
  g_blur_h = 0.0f;
  g_blur_radius = 0.0f;
  g_blur_amount = 0.0f;
}

//
//
//

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_blur_renderer, input, 0.016f);

  u32 prop = cheese.core_props.bg_blur;
  assert(prop != 0 && "core bg/blur property is registered");

  cheese_style_t absent = cheese_style_new();
  assert(cheese_style_prop_get_f32(&absent, prop, -1.0f) == -1.0f);

  cheese_style_t style = cheese_style_new();
  cheese_style_prop_set_f32(&cheese, &style, prop, 12.0f);
  assert(cheese_style_prop_get_f32(&style, prop, 0.0f) == 12.0f);
  style.corner_radius = (cheese_corners_t){8.0f, 8.0f, 8.0f, 8.0f};

  reset_counts();
  cheese_draw_bg(&cheese, &style, 4, 5, 100, 50, cheese_color_rgb(1, 2, 3), 0,
                 1.0f);
  assert(g_blur_calls == 1 && "bg/blur fires the renderer slot");
  assert(g_blur_x == 4.0f && g_blur_y == 5.0f && g_blur_w == 100.0f &&
         g_blur_h == 50.0f);
  assert(g_blur_radius == 8.0f && "the corner radius reaches the blur");
  assert(g_blur_amount == 12.0f);
  assert(g_rect_calls == 1 && "the fill still composites over the blur");

  reset_counts();
  cheese_style_t plain = cheese_style_new();
  cheese_draw_bg(&cheese, &plain, 4, 5, 100, 50, cheese_color_rgb(1, 2, 3), 0,
                 1.0f);
  assert(g_blur_calls == 0 && g_rect_calls == 1 &&
         "no bg/blur property means no blur");

  reset_counts();
  cheese_begin(&cheese, frame, null, &g_flat_renderer, input, 0.016f);
  cheese_style_t unsupported = cheese_style_new();
  cheese_style_prop_set_f32(&cheese, &unsupported, prop, 12.0f);
  cheese_draw_bg(&cheese, &unsupported, 4, 5, 100, 50,
                 cheese_color_rgb(1, 2, 3), 0, 1.0f);
  assert(g_blur_calls == 0 && g_rect_calls == 1 &&
         "a renderer without the slot falls back to the fill");

  arena_free(frame);
  return 0;
}
