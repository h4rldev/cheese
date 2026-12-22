/***********************************/

#include <assert.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

#include <cheese/core/init.h>
#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

static u32 g_emitted;
static u32 g_first_y_set;
static f32 g_first_y;
static cheese_glyph_quad_t g_last;

static u32 g_filter_calls;
static u32 g_filter_index[8];
static u32 g_filter_count;
static f32 g_filter_time;

static cheese_color_t g_filter_color = 0xFF00FF00;

//
//
//

static void stub(void *userdata) { (void)userdata; }

static void emit(void *userdata, const cheese_glyph_quad_t *quad);

//
//
//

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  cheese_font_shape_run(font, text, x, y, scale, color, emit, null);
}

//
//
//

static void emit(void *userdata, const cheese_glyph_quad_t *quad) {
  (void)userdata;
  if (!g_first_y_set) {
    g_first_y = quad->y;
    g_first_y_set = 1;
  }
  g_last = *quad;
  g_emitted++;
}

//
//
//

static void filter(cheese_t *cheese, cheese_glyph_quad_t *quad, u32 index,
                   u32 count, void *userdata) {
  (void)userdata;
  if (g_filter_calls < 8)
    g_filter_index[g_filter_calls] = index;
  g_filter_calls++;
  g_filter_count = count;
  g_filter_time = cheese->time;
  quad->y += 10.0f;
  quad->color = g_filter_color;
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

static void reset_run(void) {
  g_emitted = 0;
  g_first_y_set = 0;
  g_first_y = 0.0f;
  g_last = (cheese_glyph_quad_t){0};
  g_filter_calls = 0;
  g_filter_count = 0;
  g_filter_time = 0.0f;
}

//
//
//

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);

  cheese_begin(&cheese, frame, null, &g_renderer, (cheese_input_t){0}, 0.5f);

  cheese_style_t style = cheese_style_new();
  cheese_prop_t value;

  assert(!cheese_style_prop_get(&style, cheese.core_props.text_glyph, &value) &&
         "an absent glyph filter is not present");

  cheese_style_set_text_glyph(&cheese, &style, filter, null);
  assert(cheese_style_prop_get(&style, cheese.core_props.text_glyph, &value) &&
         value.kind == CHEESE_PROP_PTR && "the setter stores a filter");

  cheese_style_set_text_glyph_inherit(&cheese, &style);
  assert(!cheese_style_prop_get(&style, cheese.core_props.text_glyph, &value) &&
         "inherit removes the filter");

  cheese_style_set_text_glyph(&cheese, &style, filter, null);
  cheese_style_set_text_glyph(&cheese, &style, null, null);
  assert(!cheese_style_prop_get(&style, cheese.core_props.text_glyph, &value) &&
         "a null hook clears the filter");

  cheese_style_t src = cheese_style_new();
  cheese_style_t dest = cheese_style_new();
  cheese_style_set_text_glyph(&cheese, &src, filter, null);
  cheese_style_merge(frame, &dest, &src);
  assert(cheese_style_prop_get(&dest, cheese.core_props.text_glyph, &value) &&
         "merge carries the filter");

  cheese_style_t scope = cheese_style_new();
  cheese_style_set_text_glyph(&cheese, &scope, filter, null);
  cheese_push_style(&cheese, scope);
  assert(cheese_style_prop_get(cheese_current_style(&cheese),
                               cheese.core_props.text_glyph, &value) &&
         "a pushed scope carries the filter");
  cheese_pop_style(&cheese);

  const cstr *path =
      "/run/current-system/sw/share/X11/fonts/MapleMono-Regular.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);

    if (font) {
      string *text = string_from_cstr(frame, "ABC");

      reset_run();
      cheese_draw_text(&cheese, 0.0f, 0.0f, text, font, 0xFFFFFFFF, 1.0f);
      assert(g_emitted == 3 && g_filter_calls == 0 &&
             "an absent filter leaves the run untouched");
      f32 plain_y = g_first_y;

      cheese_style_t hooked = cheese_style_new();
      cheese_style_set_text_glyph(&cheese, &hooked, filter, null);
      cheese_push_style(&cheese, hooked);

      reset_run();
      cheese_draw_text(&cheese, 0.0f, 0.0f, text, font, 0xFFFFFFFF, 1.0f);
      assert(g_emitted == 3 && g_filter_calls == 3 &&
             "the filter sees every glyph");
      assert(g_filter_count == 3 && g_filter_index[0] == 0 &&
             g_filter_index[1] == 1 && g_filter_index[2] == 2 &&
             "the filter receives the glyph index and run length");
      assert(g_first_y == plain_y + 10.0f &&
             "the filter's mutation reaches the emitted quad");
      assert(g_last.color == g_filter_color &&
             "the filter can recolor a glyph");
      assert(g_filter_time == 0.5f &&
             "the filter can read the frame's monotonic time");

      cheese_pop_style(&cheese);

      reset_run();
      cheese_draw_text(&cheese, 0.0f, 0.0f, text, font, 0xFFFFFFFF, 1.0f);
      assert(g_filter_calls == 0 &&
             "popping the scope restores the unfiltered run");

      cheese_font_destroy(font);
      cheese_font_system_destroy();
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
