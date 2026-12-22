/***********************************/

#include <assert.h>
#include <math.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/style/prop.h>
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
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  const cstr *path = "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);
    assert(font != null);

    string *text = string_from_cstr(frame, "Hello style");
    cheese_style_t style = cheese_style_new();
    cheese_style_set_font_size(&style, 28);
    cheese_style_set_text_letter_spacing(&cheese, &style, 2.0f);
    cheese_style_set_text_line_height(&cheese, &style, 1.5f);

    cheese_font_size_variant_t *before_active = font->active_variant;
    u32 before_size = font->logical_size;
    f32 before_scale = font->scale;
    f32 before_weight = font->weight;
    b32 before_italic = font->italic;
    f32 before_metric = font->metric_letter_spacing;
    f32 before_device = font->letter_spacing;
    cheese_text_direction_t before_dir = font->direction;
    i32 before_lh = before_active->line_height;

    cheese_text_style_snapshot_t snap = cheese_text_style_snapshot(
        &cheese, &style, font, CHEESE_TEXT_DIRECTION_AUTO);
    assert(snap.font_size == 28);
    assert(fabsf(snap.letter_spacing - 2.0f) < 0.001f);
    assert(fabsf(snap.line_height_scale - 1.5f) < 0.001f);

    f32 w = cheese_text_measure(&cheese, &style, font, text);
    assert(w > 0.0f);
    f32 lh = cheese_text_line_height(&cheese, &style, font);
    f32 base = cheese_text_baseline_offset(&cheese, &style, font);
    assert(lh > 0.0f && base > 0.0f);

    assert(font->active_variant == before_active);
    assert(font->logical_size == before_size);
    assert(font->scale == before_scale);
    assert(font->weight == before_weight);
    assert(font->italic == before_italic);
    assert(font->metric_letter_spacing == before_metric);
    assert(font->letter_spacing == before_device);
    assert(font->direction == before_dir);
    assert(before_active->line_height == before_lh);

    g_text_drawn = false;
    cheese_text_geometry_t box = cheese_draw_text_box(
        &cheese, &style, 10.0f, 20.0f, 200.0f, 60.0f, text, font, 0xFFFFFFFF,
        CHEESE_ALIGN_CENTER, CHEESE_ALIGN_CENTER);
    assert(g_text_drawn);
    assert(fabsf(box.width - w) < 0.01f);
    assert(fabsf(box.line_height - lh) < 0.01f);
    assert(fabsf(box.x - (10.0f + (200.0f - w) * 0.5f)) < 0.01f);
    assert(fabsf(box.baseline - (20.0f + (60.0f - lh) * 0.5f + base)) < 0.01f);
    assert(fabsf(g_text_x - box.x) < 0.01f);
    assert(fabsf(g_text_y - box.baseline) < 0.01f);

    cheese_text_geometry_t placed = cheese_text_box_place(
        &cheese, &style, 10.0f, 20.0f, 200.0f, 60.0f, text, font,
        CHEESE_ALIGN_CENTER, CHEESE_ALIGN_CENTER);
    assert(fabsf(placed.x - box.x) < 0.001f);
    assert(fabsf(placed.baseline - box.baseline) < 0.001f);
    assert(fabsf(placed.width - box.width) < 0.001f);

    cheese_text_geometry_t label = {0};
    g_text_drawn = false;
    f32 label_h = cheese_draw_label_geometry(&cheese, &style, 14.0f, 18.0f,
                                             text, font, 0xFFFFFFFF, &label);
    assert(g_text_drawn && fabsf(label_h - lh) < 0.01f);
    assert(fabsf(label.x - 14.0f) < 0.001f);
    assert(fabsf(label.top - 18.0f) < 0.001f);
    assert(fabsf(label.baseline - (18.0f + base)) < 0.01f);
    assert(fabsf(label.width - w) < 0.01f);
    assert(fabsf(label.line_height - lh) < 0.01f);

    cheese_font_destroy(font);
    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
