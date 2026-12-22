/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/overlay.h>
#include <cheese/core/state.h>

#include <cheese/render/draw.h>

#include <cheese/style.h>

/***********************************/

typedef struct {
  f32 x, y, w, h;
  cheese_corners_t radius;
} rect_record_t;

typedef struct {
  f32 x1, y1, x2, y2, thickness;
} line_record_t;

typedef struct {
  f32 cx, cy, radius, thickness;
} arc_record_t;

static rect_record_t g_rect;
static rect_record_t g_grad;
static rect_record_t g_clip;
static rect_record_t g_blur;
static rect_record_t g_tex;
static line_record_t g_line;
static arc_record_t g_arc;
static f32 g_blur_amount;
static f32 g_text_x, g_text_y, g_text_scale;
static i32 g_text_calls;

//
//
//

static void rect_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)color;
  g_rect = (rect_record_t){x, y, w, h, radius};
}

//
//
//

static void rect_gradient(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                          f32 w, f32 h, cheese_gradient_t colors) {
  (void)userdata;
  (void)colors;
  g_grad = (rect_record_t){x, y, w, h, radius};
}

//
//
//

static void blur_blur(void *userdata, f32 x, f32 y, f32 w, f32 h,
                      cheese_corners_t radius, f32 amount) {
  (void)userdata;
  g_blur = (rect_record_t){x, y, w, h, radius};
  g_blur_amount = amount;
}

//
//
//

static void text_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)text;
  (void)font;
  (void)color;
  g_text_x = x;
  g_text_y = y;
  g_text_scale = scale;
  g_text_calls++;
}

//
//
//

static void clip_push(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  g_clip = (rect_record_t){x, y, w, h, {0.0f, 0.0f, 0.0f, 0.0f}};
}

//
//
//

static void line_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)color;
  g_line = (line_record_t){x1, y1, x2, y2, thickness};
}

//
//
//

static void arc_arc(void *userdata, f32 cx, f32 cy, f32 radius, f32 start_angle,
                    f32 end_angle, f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)start_angle;
  (void)end_angle;
  (void)color;
  g_arc = (arc_record_t){cx, cy, radius, thickness};
}

//
//
//

static void tex_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                        u32 texture_id, cheese_color_t color) {
  (void)userdata;
  (void)texture_id;
  (void)color;
  g_tex = (rect_record_t){x, y, w, h, {0.0f, 0.0f, 0.0f, 0.0f}};
}

//
//
//

static void overlay_draw(cheese_t *cheese, void *userdata) {
  (void)cheese;
  (void)userdata;
}

//
//
//

static void clip_pop(void *userdata) { (void)userdata; }

//
//
//

static void stub(void *userdata) { (void)userdata; }

/***********************************/

static cheese_renderer_t g_renderer = {
    .draw_rect = rect_rect,
    .draw_rect_gradient = rect_gradient,
    .draw_text = text_text,
    .draw_line = line_line,
    .draw_arc = arc_arc,
    .draw_texture = tex_texture,
    .push_clip = clip_push,
    .pop_clip = clip_pop,
    .effects = {.backdrop_blur = blur_blur},
    .flush_deferred = stub,
    .flush_draws = stub,
};

//
//
//

static void reset_records(void) {
  g_rect = (rect_record_t){0};
  g_grad = (rect_record_t){0};
  g_clip = (rect_record_t){0};
  g_blur = (rect_record_t){0};
  g_tex = (rect_record_t){0};
  g_line = (line_record_t){0};
  g_arc = (arc_record_t){0};
  g_blur_amount = 0.0f;
  g_text_x = 0.0f;
  g_text_y = 0.0f;
  g_text_scale = 0.0f;
  g_text_calls = 0;
}

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};
  input.window_w = 800.0f;
  input.window_h = 600.0f;

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(cheese.layout_stack[0].width == 800.0f && "content_scale 0 means 1.0");

  input.content_scale = 2.0f;
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(cheese.content_scale == 2.0f);
  assert(cheese.layout_stack[0].width == 400.0f &&
         cheese.layout_stack[0].height == 300.0f);

  reset_records();
  cheese_draw_rect(&cheese, (cheese_corners_t){4.0f, 4.0f, 4.0f, 4.0f}, 10, 20,
                   30, 40, cheese_gradient_solid(cheese_color_rgb(1, 2, 3)));
  assert(g_rect.x == 20.0f && g_rect.y == 40.0f && g_rect.w == 60.0f &&
         g_rect.h == 80.0f && g_rect.radius.top_left == 8.0f);

  reset_records();
  cheese_draw_rect(
      &cheese, (cheese_corners_t){4.0f, 4.0f, 4.0f, 4.0f}, 10, 20, 30, 40,
      (cheese_gradient_t){0xFFFFFFFF, 0xFF000000, 0xFFFFFFFF, 0xFF000000});

  assert(g_grad.x == 20.0f && g_grad.y == 40.0f && g_grad.w == 60.0f &&
         g_grad.h == 80.0f && g_grad.radius.bottom_right == 8.0f);

  reset_records();
  cheese_draw_text(&cheese, 10, 20, null, null, 0, 0.5f);
  assert(g_text_calls == 1 && g_text_x == 20.0f && g_text_y == 40.0f &&
         g_text_scale == 1.0f);

  reset_records();
  cheese_push_clip(&cheese, 10, 20, 30, 40);
  assert(g_clip.x == 20.0f && g_clip.y == 40.0f && g_clip.w == 60.0f &&
         g_clip.h == 80.0f);

  reset_records();
  cheese_style_t style = cheese_style_new();
  cheese_style_prop_set_f32(&cheese, &style, cheese.core_props.bg_blur, 12.0f);
  style.corner_radius = cheese_style_radii_uniform(8.0f);
  cheese_draw_bg(&cheese, &style, 4, 5, 100, 50, cheese_color_rgb(1, 2, 3), 0,
                 1.0f);
  assert(g_blur.x == 8.0f && g_blur.y == 10.0f && g_blur.w == 200.0f &&
         g_blur.h == 100.0f && g_blur.radius.top_left == 16.0f &&
         g_blur_amount == 24.0f);

  reset_records();
  cheese_draw_line(&cheese, 10, 20, 30, 40, 2.0f, cheese_color_rgb(1, 2, 3));
  assert(g_line.x1 == 20.0f && g_line.y1 == 40.0f && g_line.x2 == 60.0f &&
         g_line.y2 == 80.0f && g_line.thickness == 4.0f);

  reset_records();
  cheese_draw_arc(&cheese, 10, 20, 5, 0.0f, 1.0f, 3.0f,
                  cheese_color_rgb(1, 2, 3));
  assert(g_arc.cx == 20.0f && g_arc.cy == 40.0f && g_arc.radius == 10.0f &&
         g_arc.thickness == 6.0f);

  reset_records();
  cheese_draw_texture(&cheese, 10, 20, 30, 40,
                      (cheese_texture_t){.id = 7}, cheese_color_rgb(1, 2, 3));
  assert(g_tex.x == 20.0f && g_tex.y == 40.0f && g_tex.w == 60.0f &&
         g_tex.h == 80.0f);

  cheese.ime_rect = (cheese_rect_t){10, 20, 30, 40};
  cheese_rect_t ime = cheese_ime_rect(&cheese);
  assert(ime.x == 10.0f && ime.y == 20.0f && ime.w == 30.0f && ime.h == 40.0f &&
         "IME rect stays logical");

  input.mouse_x = 0.0f;
  input.mouse_y = 0.0f;
  cheese_input(&cheese, input);
  cheese_clear_frame_needed(&cheese);
  assert(!cheese_needs_frame(&cheese));
  input.content_scale = 1.5f;
  cheese_input(&cheese, input);
  assert(cheese_needs_frame(&cheese) && "a scale change wakes a frame");

  cheese_overlay(&cheese, 100, 100, 50, 50, overlay_draw, null);
  cheese_end(&cheese);

  input.content_scale = 2.0f;
  input.mouse_x = 120.0f;
  input.mouse_y = 120.0f;
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(cheese.mouse_x < -1.0e8f && "logical pointer hits the overlay");

  input.mouse_x = 50.0f;
  input.mouse_y = 50.0f;
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(cheese.mouse_x == 50.0f && "pointer outside the overlay is live");

  arena_free(frame);
  return 0;
}
