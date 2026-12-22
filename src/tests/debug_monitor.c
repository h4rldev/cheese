/***********************************/

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/debug.h>

#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/style/value.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
}

//
//
//

typedef struct {
  f32 x, y, w, h;
} rect_record_t;

static rect_record_t g_panel = {0};
static u32 g_rect_count = 0;

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)color;
  if (g_rect_count == 0)
    g_panel = (rect_record_t){x, y, w, h};
  g_rect_count++;
}

//
//
//

typedef struct {
  f32 x, y;
} text_record_t;

static text_record_t g_texts[32];
static u32 g_text_count = 0;

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)text;
  (void)font;
  (void)color;
  (void)scale;
  if (g_text_count < 32)
    g_texts[g_text_count] = (text_record_t){x, y};
  g_text_count++;
}

//
//
//

static i32 g_texture_id;

static i32 stub_create_texture(void *userdata, u32 width, u32 height,
                               cheese_texture_format_t format, const u8 *data,
                               b32 mipmaps) {
  (void)userdata;
  (void)width;
  (void)height;
  (void)format;
  (void)data;
  (void)mipmaps;
  return ++g_texture_id;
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

static void stub_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                       i32 y, u32 w, u32 h, const void *data,
                                       u64 data_size) {
  (void)userdata;
  (void)texture_id;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)data;
  (void)data_size;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_text = stub_text,
    .push_clip = stub_clip,
    .pop_clip = stub,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
    .update_texture_region = stub_update_texture_region,
};

/***********************************/

int main(void) {
  const cstr *path = "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *frame = arena_new(MiB(32), MiB(1));
    arena_t *font_arena = arena_new(MiB(64), MiB(1));
    cheese_t cheese = cheese_default(frame);
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);

    if (font) {
      cheese_input_t input = {.window_w = 800.0f, .window_h = 600.0f};
      cheese_begin(&cheese, frame, font, &g_renderer, input, 0.016f);

      cheese_debug_metrics_t metrics = {0};
      cheese_debug_monitor(&cheese, font, 0.0f, 0.0f, 800.0f, 600.0f,
                           CHEESE_ALIGN_START, CHEESE_ALIGN_START, 0.0f,
                           CHEESE_DEBUG_PAGE_OVERVIEW, &metrics);
      cheese_end(&cheese);

      cheese_style_t style = cheese_style_new();
      f32 line_h = cheese_text_line_height(&cheese, &style, font);
      assert(line_h > 0.0f);
      assert(g_rect_count > 0);
      assert(fabsf(g_panel.h - (12.0f * line_h + 30.0f)) < 0.05f &&
             "monitor height follows the resolved line height");
      assert(g_text_count == 12);
      assert(fabsf(g_texts[2].y - g_texts[1].y - line_h) < 0.05f &&
             "monitor rows advance by the resolved line height");

      cheese_font_destroy(font);
    }

    cheese_destroy(&cheese);
    arena_free(font_arena);
    arena_free(frame);
  }

  printf("debug_monitor: ok\n");
  return 0;
}
