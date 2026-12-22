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

typedef struct {
  u32 texture_id;
  u32 count;
  f32 w;
  f32 x;
} quad_record_t;

static quad_record_t g_quads;

static void emit(void *userdata, const cheese_glyph_quad_t *quad) {
  (void)userdata;
  g_quads.count++;
  if (g_quads.count > 1)
    return;
  g_quads.texture_id = quad->texture_id;
  g_quads.w = quad->w;
  g_quads.x = quad->x;
}

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  const cstr *primary =
      "/run/current-system/sw/share/X11/fonts/MapleMono-Regular.ttf";
  const cstr *fallback =
      "/run/current-system/sw/share/X11/fonts/MapleMono-CN-Regular.ttf";

  if (access(primary, R_OK) == 0 && access(fallback, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(64), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, primary), 16);

    if (font) {
      string *text = string_from_cstr(frame, "\xe6\x97\xa5");

      f32 without = cheese_font_measure_text(font, text);
      assert(without > 0.0f && "the primary face still advances .notdef");

      g_quads = (quad_record_t){0};
      cheese_font_shape_run(font, text, 0.0f, 0.0f, 1.0f, 0xFFFFFFFF, emit,
                            null);
      assert(g_quads.count == 0 &&
             "the primary face has no coverage for the codepoint");
      u32 primary_texture = font->active_variant->atlas_texture_id;
      assert(primary_texture > 0 && "the primary atlas exists");

      string *fallback_path = string_from_cstr(font_arena, fallback);
      assert(cheese_font_add_fallback(font, fallback_path) &&
             "the fallback face loads");
      assert(font->width_cache_count == 0 &&
             "adding a face clears the shaping cache");

      f32 with = cheese_font_measure_text(font, text);
      assert(with > 0.0f && with != without &&
             "the fallback glyph changes the measured width");

      g_quads = (quad_record_t){0};
      cheese_font_shape_run(font, text, 0.0f, 0.0f, 1.0f, 0xFFFFFFFF, emit,
                            null);
      assert(g_quads.count == 1 && "one fallback glyph is emitted");
      assert(g_quads.texture_id != primary_texture &&
             "the quad comes from the fallback face's atlas");
      assert(g_quads.w > 0.0f && "the fallback glyph has coverage");
      assert(g_quads.x >= 0.0f && g_quads.x < 16.0f &&
             "the glyph sits inside its advance");

      cheese_font_destroy(font);
      cheese_font_system_destroy();
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
