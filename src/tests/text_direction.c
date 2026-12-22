/***********************************/

#include <assert.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/render/font.h>

#include <cheese/render/internal.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)text;
  (void)font;
  (void)color;
  (void)scale;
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
    .draw_text = stub_text,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
    .update_texture_region = stub_update_texture_region,
};

//
//
//

static u32 g_quad_count;

static void emit(void *userdata, const cheese_glyph_quad_t *quad) {
  (void)userdata;
  (void)quad;
  g_quad_count++;
}

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  const cstr *path = "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";

  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(64), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 20);

    if (font) {
      string *hebrew =
          string_from_cstr(frame, "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d");
      string *arabic =
          string_from_cstr(frame, "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85");
      string *paren = string_from_cstr(frame, "(");
      string *latin = string_from_cstr(frame, "AVATAR To Wa");

      assert(font->direction == CHEESE_TEXT_DIRECTION_LTR &&
             "a loaded font shapes left-to-right");

      cheese_font_measure_text(font, hebrew);
      cheese_font_width_entry_t *e =
          &font->width_cache[font->width_cache_count - 1];
      assert(e->glyph_count == 4 && "hebrew shapes one glyph per letter");
      assert(e->info[0].cluster == 0 && e->info[1].cluster == 2 &&
             e->info[2].cluster == 4 && e->info[3].cluster == 6 &&
             "left-to-right shaping keeps ascending clusters");

      font->direction = CHEESE_TEXT_DIRECTION_RTL;
      cheese_font_measure_text(font, hebrew);
      e = &font->width_cache[font->width_cache_count - 1];
      assert(e->glyph_count == 4 && "hebrew keeps four glyphs");
      assert(e->info[0].cluster == 6 && e->info[1].cluster == 4 &&
             e->info[2].cluster == 2 && e->info[3].cluster == 0 &&
             "right-to-left shaping returns visual order with descending "
             "clusters");

      font->direction = CHEESE_TEXT_DIRECTION_LTR;
      cheese_font_measure_text(font, arabic);
      e = &font->width_cache[font->width_cache_count - 1];
      assert(e->glyph_count == 4 && "common script leaves arabic unjoined");

      font->direction = CHEESE_TEXT_DIRECTION_RTL;
      cheese_font_measure_text(font, arabic);
      e = &font->width_cache[font->width_cache_count - 1];
      assert(e->glyph_count == 3 && "arabic joins when shaped right-to-left");

      font->direction = CHEESE_TEXT_DIRECTION_LTR;
      cheese_font_measure_text(font, paren);
      e = &font->width_cache[font->width_cache_count - 1];
      u32 paren_ltr = e->info[0].codepoint;

      font->direction = CHEESE_TEXT_DIRECTION_RTL;
      cheese_font_measure_text(font, paren);
      e = &font->width_cache[font->width_cache_count - 1];
      assert(e->info[0].codepoint != paren_ltr &&
             "a neutral glyph mirrors in a right-to-left run");

      font->direction = CHEESE_TEXT_DIRECTION_AUTO;
      f32 auto_width = cheese_font_measure_text(font, latin);
      e = &font->width_cache[font->width_cache_count - 1];
      u32 auto_glyphs = e->glyph_count;

      font->direction = CHEESE_TEXT_DIRECTION_LTR;
      f32 ltr_width = cheese_font_measure_text(font, latin);
      e = &font->width_cache[font->width_cache_count - 1];
      assert(auto_width == ltr_width &&
             "auto keeps the legacy common-script width");
      assert(auto_glyphs == e->glyph_count &&
             "auto keeps the legacy common-script shaping");

      font->direction = CHEESE_TEXT_DIRECTION_AUTO;
      cheese_font_measure_text(font, arabic);
      e = &font->width_cache[font->width_cache_count - 1];
      assert(e->glyph_count == 4 && "auto never shapes a joined script");

      font->direction = CHEESE_TEXT_DIRECTION_RTL;
      g_quad_count = 0;
      cheese_font_shape_run(font, hebrew, 0.0f, 0.0f, 1.0f, 0xFFFFFFFF, emit,
                            null);
      assert(g_quad_count == 4 && "a right-to-left run emits every glyph");

      font->direction = CHEESE_TEXT_DIRECTION_LTR;
      g_quad_count = 0;
      cheese_font_shape_run(font, hebrew, 0.0f, 0.0f, 1.0f, 0xFFFFFFFF, emit,
                            null);
      assert(g_quad_count == 4 &&
             "restoring left-to-right restores the legacy shape");

      cheese_font_destroy(font);
      cheese_font_system_destroy();
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
