/***********************************/

#include <assert.h>
#include <string.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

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

static f32 g_quads[8];
static u32 g_quad_count;

//
//
//

static void emit(void *userdata, const cheese_glyph_quad_t *quad) {
  (void)userdata;
  if (g_quad_count < 8)
    g_quads[g_quad_count++] = quad->x;
}

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t style = cheese_style_new();
  assert(cheese_text_letter_spacing(&cheese, &style) == 0.0f &&
         "an absent spacing is zero");

  cheese_style_set_text_letter_spacing(&cheese, &style, 3.0f);
  assert(cheese_text_letter_spacing(&cheese, &style) == 3.0f);

  cheese_style_set_text_letter_spacing_inherit(&cheese, &style);
  assert(cheese_text_letter_spacing(&cheese, &style) == 0.0f &&
         "inherit removes the property");

  cheese_style_t role = cheese_style_new();
  cheese_style_set_text_letter_spacing(&cheese, &role, 2.0f);
  cheese_style_role_register(&cheese, CHEESE_ROLE_LABEL, role);

  cheese_style_t scope = cheese_style_new();
  cheese_style_set_text_letter_spacing(&cheese, &scope, 0.5f);
  cheese_push_style(&cheese, scope);

  cheese_style_t out;
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_LABEL, null, null);
  assert(cheese_text_letter_spacing(&cheese, &out) == 0.5f &&
         "a descendant scope overrides the role default");

  cheese_style_t explicit = cheese_style_new();
  cheese_style_set_text_letter_spacing(&cheese, &explicit, 1.5f);
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_LABEL, null,
                              &explicit);
  assert(cheese_text_letter_spacing(&cheese, &out) == 1.5f &&
         "an explicit style beats the scope");

  cheese_pop_style(&cheese);

  const cstr *path =
      "/run/current-system/sw/share/X11/fonts/MapleMono-Regular.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);

    if (font) {
      string *text = string_from_cstr(frame, "AAA");

      cheese_style_t zero = cheese_style_new();
      cheese_style_t five = cheese_style_new();
      cheese_style_set_text_letter_spacing(&cheese, &five, 5.0f);

      f32 w0 = cheese_text_measure(&cheese, &zero, font, text);
      f32 w5 = cheese_text_measure(&cheese, &five, font, text);
      assert(w5 - w0 > 14.99f && w5 - w0 < 15.01f &&
             "three clusters add three spacings");

      f32 p0[4];
      f32 p5[4];
      font->metric_letter_spacing = 0.0f;
      cheese_font_prefix_widths(font, text, p0);
      font->metric_letter_spacing = 5.0f;
      cheese_font_prefix_widths(font, text, p5);
      font->metric_letter_spacing = 0.0f;

      assert(p5[3] == w5 && "prefix widths agree with the measured width");
      assert(p5[1] - p0[1] == 5.0f &&
             "the first cluster adds one spacing to the prefix");

      f32 x0[3];
      f32 x5[3];

      font->letter_spacing = 0.0f;
      g_quad_count = 0;
      cheese_font_shape_run(font, text, 0.0f, 0.0f, 1.0f, 0xFFFFFFFF, emit,
                            null);
      u32 n0 = g_quad_count;
      memcpy(x0, g_quads, sizeof(x0));

      font->letter_spacing = 5.0f;
      g_quad_count = 0;
      cheese_font_shape_run(font, text, 0.0f, 0.0f, 1.0f, 0xFFFFFFFF, emit,
                            null);
      u32 n5 = g_quad_count;
      memcpy(x5, g_quads, sizeof(x5));
      font->letter_spacing = 0.0f;

      assert(n0 == 3 && n5 == 3);
      assert(x5[1] - x0[1] == 5.0f && x5[2] - x0[2] == 10.0f &&
             "the drawn pen advances by the spacing after each cluster");

      cheese_font_destroy(font);
      cheese_font_system_destroy();
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
