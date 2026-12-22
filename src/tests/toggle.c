/***********************************/

#include <assert.h>
#include <math.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/render/font.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/widgets/toggle.h>

/***********************************/

typedef struct {
  f32 x, y, w, h;
  cheese_color_t color;
} rect_record_t;

static rect_record_t g_rects[64];
static u32 g_rect_count;
static b32 g_text_drawn;
static f32 g_text_x;
static f32 g_text_y;
static u32 g_mark_calls;
static cheese_mark_ctx_t g_mark_ctx;
static b32 g_mark_result = true;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  if (g_rect_count < 64)
    g_rects[g_rect_count++] = (rect_record_t){x, y, w, h, color};
}

//
//
//

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)text;
  (void)font;
  (void)color;
  (void)scale;
  g_text_x = x;
  g_text_y = y;
  g_text_drawn = true;
}

//
//
//

static i32 stub_create_texture(void *userdata, u32 width, u32 height,
                               cheese_texture_format_t format, const u8 *data,
                               b32 mipmaps) {
  (void)userdata;
  (void)width;
  (void)height;
  (void)format;
  (void)data;
  (void)mipmaps;
  return 1;
}

//
//
//

static void stub_delete_texture(void *userdata, u32 texture_id) {
  (void)userdata;
  (void)texture_id;
}

//
//
//

static b32 mark_fn(cheese_t *cheese, const cheese_mark_ctx_t *ctx,
                   void *userdata) {
  (void)cheese;
  (void)userdata;
  g_mark_calls++;
  g_mark_ctx = *ctx;
  return g_mark_result;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_text = stub_text,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t away = {.mouse_x = 500.0f, .mouse_y = 500.0f};

  g_rect_count = 0;
  g_mark_calls = 0;
  g_mark_result = true;
  g_text_drawn = false;
  cheese_begin(&cheese, frame, null, &g_renderer, away, 0.016f);
  {
    cheese_style_t style = cheese_style_new();
    cheese_style_set_paint(&cheese, &style,
                           cheese_paint_solid(cheese_color_rgb(9, 8, 7)));
    cheese_checkbox_set_check(
        &cheese, &style,
        (cheese_mark_painter_t){.draw = mark_fn, .userdata = null});
    cheese_style_class_register(&cheese, "test-check", style);

    cheese_checkbox(&cheese, "test-check", (cheese_semantics_t){.key = "c"},
                    0.0f, 0.0f, cheese_val_b32(true), cheese_val_str(""), null);
  }
  cheese_end(&cheese);

  assert(g_rect_count == 1 && g_rects[0].w == 12.8f && g_rects[0].h == 12.8f &&
         g_rects[0].color == cheese_color_rgb(9, 8, 7) &&
         "the checkbox indicator uses its resolved paint");
  assert(g_mark_calls == 1 && g_mark_ctx.active &&
         (g_mark_ctx.state & CHEESE_STATE_CHECKED) && g_mark_ctx.w == 12.8f &&
         g_mark_ctx.color == 0xFF000000 &&
         "the checkbox/check painter receives the box and ink color");
  assert(!g_text_drawn && "a handled mark suppresses the built-in glyph");

  g_rect_count = 0;
  g_mark_calls = 0;
  g_mark_result = false;
  cheese_begin(&cheese, frame, null, &g_renderer, away, 0.016f);
  {
    cheese_style_t style = cheese_style_new();
    cheese_style_set_text_color(&style, cheese_color_rgb(1, 2, 3));
    cheese_radio_set_dot(
        &cheese, &style,
        (cheese_mark_painter_t){.draw = mark_fn, .userdata = null});
    cheese_style_class_register(&cheese, "test-radio", style);

    cheese_radio(&cheese, "test-radio", (cheese_semantics_t){.key = "r"}, 0.0f,
                 0.0f, cheese_val_i32(0), 0, cheese_val_str(""), null);
  }
  cheese_end(&cheese);

  assert(g_mark_calls == 1 && g_mark_ctx.active && g_mark_ctx.x == 3.2f &&
         g_mark_ctx.y == 3.2f && g_mark_ctx.w == 6.4f &&
         g_mark_ctx.color == cheese_color_rgb(1, 2, 3) &&
         "the radio/dot painter receives the inner dot and ink color");
  assert(g_rect_count == 2 && g_rects[1].x == 3.2f && g_rects[1].w == 6.4f &&
         g_rects[1].color == cheese_color_rgb(1, 2, 3) &&
         "returning false keeps the built-in dot");

  g_rect_count = 0;
  g_mark_calls = 0;
  g_mark_result = true;
  cheese_begin(&cheese, frame, null, &g_renderer, away, 0.016f);
  {
    cheese_style_t style = cheese_style_new();
    cheese_style_set_text_color(&style, cheese_color_rgb(1, 2, 3));
    cheese_radio_set_dot(
        &cheese, &style,
        (cheese_mark_painter_t){.draw = mark_fn, .userdata = null});
    cheese_style_class_register(&cheese, "test-radio", style);

    cheese_radio(&cheese, "test-radio", (cheese_semantics_t){.key = "r"}, 0.0f,
                 0.0f, cheese_val_i32(0), 0, cheese_val_str(""), null);
  }
  cheese_end(&cheese);

  assert(g_mark_calls == 1 && g_rect_count == 1 &&
         "a handled radio dot suppresses the built-in dot");

  const cstr *path = "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 20);

    if (font) {
      g_text_drawn = false;
      cheese_begin(&cheese, frame, null, &g_renderer, away, 0.016f);
      cheese_toggle_t toggle;
      cheese_toggle_begin(&cheese, null, (cheese_semantics_t){.key = "t"},
                          CHEESE_ROLE_CHECKBOX, 10.0f, 20.0f,
                          cheese_val_str("Label"), font, &toggle);

      assert(toggle.total_h >= toggle.line_height &&
             toggle.total_h == (toggle.indicator > toggle.line_height
                                    ? toggle.indicator
                                    : toggle.line_height) &&
             "the hit box covers the full label line height");
      assert(fabsf(toggle.indicator_y -
                   (20.0f + (toggle.total_h - toggle.indicator) * 0.5f)) <
                 0.001f &&
             "the indicator is centered in the hit box");
      assert(toggle.label_w > 0.0f && "the label width is measured");

      cheese_toggle_label(&cheese, &toggle, font, 0xFFFFFFFF);
      cheese_end(&cheese);

      assert(g_text_drawn &&
             g_text_x == toggle.x + toggle.indicator + toggle.gap &&
             g_text_y == toggle.y +
                             (toggle.total_h - toggle.line_height) * 0.5f +
                             toggle.baseline_offset &&
             "the label draws inside the full-height widget box");

      cheese_font_destroy(font);
    }

    arena_free(font_arena);
  }

  arena_free(frame);
  return 0;
}
