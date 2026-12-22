/***********************************/

#include <assert.h>
#include <math.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/style/align.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static f32 g_text_x;
static f32 g_text_y;
static b32 g_text_drawn;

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

/***********************************/

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_text = stub_text,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
};

//
//
//

int main(void) {
  assert(cheese_text_align_y(CHEESE_ALIGN_START, 10.0f, 100.0f, 20.0f) ==
         10.0f);
  assert(cheese_text_align_y(CHEESE_ALIGN_FILL, 10.0f, 100.0f, 20.0f) == 10.0f);
  assert(cheese_text_align_y(CHEESE_ALIGN_CENTER, 10.0f, 100.0f, 20.0f) ==
         50.0f);
  assert(cheese_text_align_y(CHEESE_ALIGN_END, 10.0f, 100.0f, 20.0f) == 90.0f);

  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  g_text_drawn = false;
  cheese_draw_text_box(&cheese, null, 0.0f, 0.0f, 10.0f, 10.0f, null, null,
                       0xFFFFFFFF, CHEESE_ALIGN_CENTER, CHEESE_ALIGN_CENTER);
  assert(!g_text_drawn && "a null style draws nothing");
  assert(cheese_draw_label(&cheese, null, 0.0f, 0.0f, null, null, 0) == 0.0f &&
         "a null label input draws nothing");
  assert(cheese_text_baseline_offset(&cheese, null, null) == 0.0f &&
         "a null font has no baseline");

  const cstr *path = "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 20);

    if (font) {
      string *text = string_from_cstr(frame, "Hello");
      cheese_style_t style = cheese_style_new();
      cheese_style_set_font_size(&style, 20);

      f32 line_height = cheese_text_line_height(&cheese, &style, font);
      f32 text_w = cheese_text_measure(&cheese, &style, font, text);
      f32 baseline = cheese_text_baseline_offset(&cheese, &style, font);

      assert(line_height > 0.0f && text_w > 0.0f && baseline > 0.0f);
      assert(baseline >= line_height * 0.75f);

      g_text_drawn = false;
      cheese_draw_text_box(&cheese, &style, 10.0f, 20.0f, 200.0f, 40.0f, text,
                           font, 0xFFFFFFFF, CHEESE_ALIGN_CENTER,
                           CHEESE_ALIGN_CENTER);

      assert(g_text_drawn && "the box draws one run");
      assert(fabsf(g_text_x - (10.0f + (200.0f - text_w) * 0.5f)) < 0.01f &&
             "the run is centred horizontally");
      assert(fabsf(g_text_y -
                   (20.0f + (40.0f - line_height) * 0.5f + baseline)) < 0.01f &&
             "the run sits on the centred baseline");
      assert(cheese_font_get_size(font) == 20 &&
             "the pushed style leaves the font untouched");

      g_text_drawn = false;
      cheese_draw_text_box(&cheese, &style, 10.0f, 20.0f, 200.0f, 40.0f, text,
                           font, 0xFFFFFFFF, CHEESE_ALIGN_START,
                           CHEESE_ALIGN_START);

      assert(g_text_drawn && g_text_x == 10.0f &&
             "start alignment sits at the box's left edge");
      assert(g_text_y == 20.0f + baseline &&
             "start alignment sits on the line box's top");

      g_text_drawn = false;
      f32 label_h = cheese_draw_label(&cheese, &style, 12.0f, 24.0f, text, font,
                                      0xFFFFFFFF);

      assert(g_text_drawn && g_text_x == 12.0f &&
             g_text_y == 24.0f + baseline && label_h == line_height &&
             "label draws at the top-left and returns the line height");

      string_slice slice = HTILS_STR_SLICE("Hello");
      g_text_drawn = false;
      f32 slice_w = cheese_text_measure(&cheese, &style, font, &slice);
      cheese_draw_text_box(&cheese, &style, 10.0f, 20.0f, 200.0f, 40.0f, &slice,
                           font, 0xFFFFFFFF, CHEESE_ALIGN_CENTER,
                           CHEESE_ALIGN_CENTER);
      assert(g_text_drawn && fabsf(slice_w - text_w) < 0.001f &&
             fabsf(g_text_x - (10.0f + (200.0f - text_w) * 0.5f)) < 0.01f &&
             "a string_slice produces the same metrics and pixels as a string");

      string_slice empty = {.base = (u8 *)"", .len = 0};
      g_text_drawn = false;
      label_h = cheese_draw_label(&cheese, &style, 12.0f, 24.0f, &empty, font,
                                  0xFFFFFFFF);

      assert(!g_text_drawn && label_h == line_height &&
             "an empty label draws nothing and still returns the line height");

      cheese_font_destroy(font);
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
