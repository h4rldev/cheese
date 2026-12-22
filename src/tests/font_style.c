/***********************************/

#include <assert.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/render/internal.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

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

typedef struct {
  u32 texture_id;
  f32 w;
} quad_record_t;

static quad_record_t g_quads;

static void emit(void *userdata, const cheese_glyph_quad_t *quad) {
  (void)userdata;
  g_quads.texture_id = quad->texture_id;
  g_quads.w = quad->w;
}

//
//
//

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)scale;
  if (font && text)
    cheese_font_shape_run(font, text, x, y, 1.0f, color, emit, null);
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

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  const cstr *regular = "/run/current-system/sw/share/X11/fonts/"
                        "DejaVuSans.ttf";
  const cstr *bold = "/run/current-system/sw/share/X11/fonts/"
                     "DejaVuSans-Bold.ttf";
  const cstr *italic = "/run/current-system/sw/share/X11/fonts/"
                       "DejaVuSans-Oblique.ttf";

  if (access(regular, R_OK) == 0 && access(bold, R_OK) == 0 &&
      access(italic, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(64), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, regular), 16);

    if (font) {
      string *text = string_from_cstr(frame, "Hello Wg");

      f32 regular_w = cheese_font_measure_text(font, text);
      assert(regular_w > 0.0f && "the primary face measures");
      assert(font->active_variant->face_index == 0 &&
             "the primary face is active by default");
      u32 regular_texture = font->active_variant->atlas_texture_id;

      string *bold_path = string_from_cstr(font_arena, bold);
      string *italic_path = string_from_cstr(font_arena, italic);
      assert(cheese_font_add_face(font, bold_path, 700.0f, false) &&
             "the bold face loads");
      assert(cheese_font_add_face(font, italic_path, 400.0f, true) &&
             "the italic face loads");
      assert(font->faces[1].weight == 700.0f &&
             "face 1 carries its declared weight");
      assert(font->faces[2].italic && "face 2 is declared italic");

      cheese_font_set_style(font, 16, 700.0f, false);
      assert(font->active_variant->face_index == 1 &&
             "700 selects the bold face");
      assert(cheese_font_get_weight(font) == 700.0f &&
             !cheese_font_is_italic(font) && "getters report the request");

      f32 bold_w = cheese_font_measure_text(font, text);
      assert(bold_w > 0.0f && bold_w != regular_w &&
             "the bold face changes the measured width");
      assert(font->active_variant->atlas_texture_id != regular_texture &&
             "the bold face uses its own atlas");

      cheese_font_set_style(font, 16, 500.0f, false);
      assert(font->active_variant->face_index == 0 &&
             "500 is nearest the regular face");
      cheese_font_set_style(font, 16, 650.0f, false);
      assert(font->active_variant->face_index == 1 &&
             "650 is nearest the bold face");

      cheese_font_set_style(font, 16, 400.0f, true);
      assert(font->active_variant->face_index == 2 &&
             "an italic request selects the italic face");
      cheese_font_set_style(font, 16, 400.0f, false);
      assert(font->active_variant->face_index == 0 &&
             "a normal request never takes the italic face");

      cheese_font_set_style(font, 16, 700.0f, false);
      cheese_font_set_size(font, 20);
      assert(font->active_variant->face_index == 1 &&
             "a size change keeps the selected face");
      assert(font->active_variant->font_size == 20 &&
             "a size change builds the new size");
      cheese_font_set_size(font, 16);
      cheese_font_set_style(font, 16, 400.0f, false);

      g_quads = (quad_record_t){0};
      cheese_draw_text(&cheese, 0.0f, 0.0f, text, font, 0xFFFFFFFF, 1.0f);
      assert(g_quads.texture_id == regular_texture &&
             "the ambient style draws the regular face");

      cheese_style_t style = cheese_style_new();
      cheese_style_set_text_weight(&cheese, &style, 700.0f);
      cheese_push_scope(&cheese, style, null);

      f32 scoped_w = cheese_text_measure(&cheese, cheese_current_style(&cheese),
                                         font, text);
      assert(scoped_w == bold_w &&
             "a scoped text/weight reaches the measuring path");

      g_quads = (quad_record_t){0};
      cheese_draw_text(&cheese, 0.0f, 0.0f, text, font, 0xFFFFFFFF, 1.0f);
      assert(g_quads.texture_id != regular_texture &&
             "a scoped text/weight draws from the bold atlas");

      cheese_pop_scope(&cheese);

      g_quads = (quad_record_t){0};
      cheese_draw_text(&cheese, 0.0f, 0.0f, text, font, 0xFFFFFFFF, 1.0f);
      assert(g_quads.texture_id == regular_texture &&
             "the style restores after the scope pops");

      cheese_font_destroy(font);
      cheese_font_system_destroy();
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
