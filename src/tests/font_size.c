/***********************************/

#include "cheese/core/state.h"
#include "cheese/render/font.h"
#include "cheese/types.h"
#include "cheese/widgets/text.h"
#include <assert.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static u32 g_draw_size;

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)text;
  (void)color;
  (void)scale;
  g_draw_size = cheese_font_get_size(font);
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

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  const cstr *path =
      "/run/current-system/sw/share/X11/fonts/MapleMono-Regular.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);
    assert(font);

    string *text = string_from_cstr(frame, "AAA");

    cheese_style_t small = cheese_style_new();
    cheese_style_t big = cheese_style_new();
    cheese_style_set_font_size(&big, 32);

    cheese_font_set_size(font, 16);
    f32 w16 = cheese_text_measure(&cheese, &small, font, text);
    assert(cheese_font_get_size(font) == 16 &&
           "measure restores the ambient size");

    cheese_font_set_size(font, 40);
    f32 w32 = cheese_text_measure(&cheese, &big, font, text);
    assert(w32 > w16 && "measure uses the style's font size");
    assert(cheese_font_get_size(font) == 40 &&
           "measure leaves the ambient size unchanged");

    f32 h16 = cheese_text_line_height(&cheese, &small, font);
    f32 h32 = cheese_text_line_height(&cheese, &big, font);
    assert(h32 > h16 && "line height uses the style's font size");
    assert(cheese_font_get_size(font) == 40 &&
           "line height leaves the ambient size unchanged");

    cheese_style_t button_style = cheese_style_new();
    cheese_style_set_font_size(&button_style, 32);
    cheese_style_class_register(&cheese, "big-button", button_style);

    cheese_font_set_size(font, 40);
    g_draw_size = 0;
    cheese_button_ex(&cheese, "big-button", (cheese_semantics_t){.name = "a"},
                     0, 0, 120, 36, cheese_val_str("AAA"), font, 0, 0, 0);
    assert(g_draw_size == 32 && "the widget draws at the style's font size");
    assert(cheese_font_get_size(font) == 40 &&
           "the widget restores the ambient size");

    g_draw_size = 0;
    cheese_button_ex(&cheese, null, (cheese_semantics_t){.name = "b"}, 0, 0,
                     120, 36, cheese_val_str("AAA"), font, 0, 0, 0);
    assert(g_draw_size == 16 &&
           "a following widget draws at its own style's size");
    assert(cheese_font_get_size(font) == 40 &&
           "the following widget restores the ambient size");

    cheese_state_t *field_text =
        cheese_state_str(cheese.store, "field-text", "AAA");
    cheese_text_input_t field_state = {0};
    cheese_font_set_size(font, 40);
    g_draw_size = 0;
    cheese_text_input(&cheese, "big-button",
                      (cheese_semantics_t){.key = "field"}, 0, 0, 120, 36,
                      cheese_val_state(field_text), &field_state,
                      cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
    assert(g_draw_size == 32 && "a text field draws at its own style's size");
    assert(cheese_font_get_size(font) == 40 &&
           "the text field restores the ambient size");

    cheese_font_destroy(font);
    cheese_font_system_destroy();
    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
