/***********************************/

#include <assert.h>
#include <string.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/selection.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}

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
    .draw_rect = stub_rect,
    .draw_text = stub_text,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
};

//
//
//

static const cstr *g_copied = null;

//
//
//

static void clip_set(void *userdata, const cstr *text) {
  (void)userdata;
  g_copied = text;
}

//
//
//

static void draw_label_at(cheese_t *cheese, cheese_font_t *font,
                          const string *label, f32 x, f32 y, b32 selectable) {
  if (selectable) {
    cheese_style_t on = cheese_style_new();
    cheese_style_set_selectable(cheese, &on, true);
    cheese_push_style(cheese, on);
  }

  cheese_draw_text(cheese, x, y, label, font, 0xFFFFFFFF, 1.0f);

  if (selectable)
    cheese_pop_style(cheese);
}

//
//
//

static void draw_label(cheese_t *cheese, cheese_font_t *font,
                       const string *label, b32 selectable) {
  draw_label_at(cheese, font, label, 0.0f, 16.0f, selectable);
}

//
//
//

static void draw_volatile(cheese_t *cheese, cheese_font_t *font,
                          const string *label) {
  string copy = *label;

  cheese_style_t on = cheese_style_new();
  cheese_style_set_selectable(cheese, &on, true);
  cheese_push_style(cheese, on);
  cheese_draw_text(cheese, 0.0f, 16.0f, &copy, font, 0xFFFFFFFF, 1.0f);
  cheese_pop_style(cheese);
}

//
//
//

int main(void) {
  const cstr *path =
      "/run/current-system/sw/share/X11/fonts/MapleMono-Regular.ttf";
  if (access(path, R_OK) != 0)
    return 0;

  arena_t *persistent = arena_new(MiB(16), MiB(1));
  arena_t *font_arena = arena_new(MiB(32), MiB(1));
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_font_t *font = cheese_load_font(
      &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);
  if (!font) {
    arena_free(frame);
    arena_free(font_arena);
    arena_free(persistent);
    return 0;
  }

  cheese_t cheese = cheese_default(persistent);
  cheese_set_clipboard(&cheese, null, clip_set, null);

  string label = {.base = (u8 *)"Hello world", .len = 11};

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_volatile(&cheese, font, &label);
  cheese_end(&cheese);
  assert(cheese.text_run_count == 1 && "the run is recorded");
  assert(cheese.text_runs[0].text->len == label.len &&
         "the run keeps a frame copy of the descriptor");

  cstr mutable[16];
  memcpy(mutable, "Hello world", 12);
  cheese_style_t selectable = cheese_style_new();
  cheese_style_set_selectable(&cheese, &selectable, true);
  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  cheese_draw_label(&cheese, &selectable, 0.0f, 0.0f, &label, font, 0xFFFFFFFF);
  string_slice mutable_view = {.base = (u8 *)mutable, .len = 11};
  cheese_draw_label(&cheese, &selectable, 0.0f, 16.0f, &mutable_view, font,
                    0xFFFFFFFF);
  memset(mutable, 'X', 11);
  cheese_end(&cheese);
  assert(cheese.text_run_count == 2 &&
         memcmp(cheese.text_runs[1].text->base, "Hello world", 11) == 0 &&
         "a recorded run owns its bytes past the draw call");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);
  assert(cheese.text_run_count == 1 && "selectable text is recorded");
  assert(!cheese.selection.active && "no selection yet");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);
  assert(cheese.selection.active && "a press starts a selection");
  assert(cheese.selection.anchor == 0 && "the anchor is at the press point");
  assert(cheese.active_id == CHEESE_SELECTION_ID &&
         "the selection owns the pointer");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 48.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);
  assert(cheese_selection_active(&cheese) && "dragging extends the selection");
  assert(cheese.selection.focus > 0 && "the focus moved past the anchor");
  u32 expected = cheese.selection.focus;

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 48.0f,
                                .mouse_y = 16.0f,
                                .key_mods = CHEESE_MOD_CTRL,
                                .key_events = {{.key = CHEESE_KEY_C}},
                                .key_event_count = 1},
               0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);
  assert(g_copied && "Ctrl+C copies the selection");
  assert(strlen(g_copied) == expected && "the copy is the selected length");
  assert(memcmp(g_copied, "Hello world", expected) == 0 &&
         "the copy is the selected text");

  /* a double click selects the word under the pointer */
  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 20.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);

  cheese_begin(
      &cheese, frame, font, &g_renderer,
      (cheese_input_t){
          .window_w = 800, .window_h = 600, .mouse_x = 20.0f, .mouse_y = 16.0f},
      0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 20.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);
  assert(cheese.selection.anchor == 0 && cheese.selection.focus == 5 &&
         "a double click selects the word under the pointer");

  string second = {.base = (u8 *)"second line", .len = 11};

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(cheese.text_run_count == 2 && "both lines are recorded");
  assert(cheese.selection.anchor == 0 && cheese.selection.focus == 0 &&
         "the multi-run press starts on the pressed line");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 40.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(cheese_selection_active(&cheese) &&
         "dragging onto the next line extends the selection");
  assert(cheese.selection.anchor == 0 && cheese.selection.focus == 12 &&
         "the focus moved to the second run start");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 40.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT,
                                .key_mods = CHEESE_MOD_CTRL,
                                .key_events = {{.key = CHEESE_KEY_C}},
                                .key_event_count = 1},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(g_copied && strcmp(g_copied, "Hello world\n") == 0 &&
         "a cross-run copy joins the runs with a newline");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 300.0f,
                                .mouse_y = 40.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(cheese.selection.focus == 23 &&
         "dragging past the end clamps to the run end");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 300.0f,
                                .mouse_y = 40.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT,
                                .key_mods = CHEESE_MOD_CTRL,
                                .key_events = {{.key = CHEESE_KEY_C}},
                                .key_event_count = 1},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(g_copied && strcmp(g_copied, "Hello world\nsecond line") == 0 &&
         "the whole cross-run span is copied");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 300.0f,
                                .mouse_y = 40.0f},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 40.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(cheese.selection.anchor == 12 &&
         "a press on the lower line anchors there");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(cheese.selection.focus == 0 && "an upward drag reverses the span");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .key_mods = CHEESE_MOD_CTRL,
                                .key_events = {{.key = CHEESE_KEY_C}},
                                .key_event_count = 1},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(g_copied && strcmp(g_copied, "Hello world\n") == 0 &&
         "a reversed span copies in draw order");

  assert(g_copied && strcmp(g_copied, "Hello world\n") == 0 &&
         "a reversed span copies in draw order");

  /* a press far from the text does not grab the nearest run */
  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 200.0f,
                                .mouse_y = 200.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(!cheese.selection.active &&
         "a press far from the text does not start a selection");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);
  assert(cheese.selection.active && "a press on a line starts a selection");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &second, 0.0f, 40.0f, true);
  cheese_end(&cheese);

  /* the press is generous near the text: past a ragged line end and just
     below the last line both start a selection */
  string short_line = {.base = (u8 *)"second", .len = 6};
  f32 line_h = cheese_text_line_height(&cheese, null, font);

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 80.0f,
                                .mouse_y = 16.0f + line_h,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &short_line, 0.0f, 16.0f + line_h, true);
  cheese_end(&cheese);
  assert(cheese.selection.active && cheese.selection.anchor == 18 &&
         "a press past a ragged line starts a selection clamped to the line");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &short_line, 0.0f, 16.0f + line_h, true);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = 1.0f,
                                .mouse_y = 16.0f + line_h + 10.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label_at(&cheese, font, &label, 0.0f, 16.0f, true);
  draw_label_at(&cheese, font, &short_line, 0.0f, 16.0f + line_h, true);
  cheese_end(&cheese);
  assert(cheese.selection.active && cheese.selection.anchor == 12 &&
         "a press just below the last line starts a selection");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800,
                                .window_h = 600,
                                .mouse_x = -100.0f,
                                .mouse_y = 16.0f,
                                .mouse_buttons = CHEESE_MOUSE_LEFT},
               0.016f);
  draw_label(&cheese, font, &label, true);
  cheese_end(&cheese);
  assert(!cheese.selection.active &&
         "a press far outside the text does not start a selection");

  cheese_begin(&cheese, frame, font, &g_renderer,
               (cheese_input_t){.window_w = 800, .window_h = 600}, 0.016f);
  draw_label(&cheese, font, &label, false);
  cheese_end(&cheese);
  assert(cheese.text_run_count == 0 && "non-selectable text is not recorded");

  cheese_font_destroy(font);
  cheese_font_system_destroy();
  arena_free(frame);
  arena_free(font_arena);
  arena_free(persistent);
  return 0;
}
