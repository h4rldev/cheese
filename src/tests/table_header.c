/***********************************/

#include <assert.h>
#include <math.h>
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

#include <cheese/widgets/table.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static f32 g_line_y1, g_line_y2, g_line_thickness;
static u32 g_cell_calls;
static f32 g_cell_x, g_cell_y, g_cell_w, g_cell_h;
static u32 g_cell_state;

static void custom_cell(cheese_t *cheese, const cheese_style_t *style,
                        const cstr *label, f32 x, f32 y, f32 w, f32 h,
                        u32 state, void *userdata) {
  (void)cheese;
  (void)style;
  (void)label;
  (void)userdata;
  g_cell_calls++;
  g_cell_x = x;
  g_cell_y = y;
  g_cell_w = w;
  g_cell_h = h;
  g_cell_state = state;
}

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

static void stub_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)x1;
  (void)x2;
  (void)color;
  g_line_y1 = y1;
  g_line_y2 = y2;
  g_line_thickness = thickness;
}

//
//
//

static f32 g_line_y1, g_line_y2, g_line_thickness;
static f32 g_text_x;
static b32 g_text_drawn;
static u32 g_cell_calls;

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)y;
  (void)text;
  (void)font;
  (void)color;
  (void)scale;
  g_text_x = x;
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

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_line = stub_line,
    .draw_text = stub_text,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

//
//
//

static cheese_cursor_t g_cursor = CHEESE_CURSOR_DEFAULT;

static void cursor_cb(void *userdata, cheese_cursor_t cursor) {
  (void)userdata;
  g_cursor = cursor;
}

//
//
//

static const f32 g_col_x[4] = {0.0f, 50.0f, 140.0f, 200.0f};

static cheese_table_col_t g_cols[3] = {
    {.label = "One"},
    {.label = "Two"},
    {.label = "Three"},
};

//
//
//

static i32 step(cheese_t *cheese, arena_t *arena, cheese_input_t input,
                cheese_table_t *state, f32 w, f32 *widths) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  i32 picked = cheese_table_header(cheese, null, state, 100.0f, 50.0f, w, 0.0f,
                                   g_col_x, 3, g_cols, widths, null);
  cheese_end(cheese);
  return picked;
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_set_cursor_callback(&cheese, cursor_cb, null);

  cheese_input_t base = {.window_w = 800.0f, .window_h = 600.0f};

  cheese_begin(&cheese, arena, null, &g_renderer, base, 0.016f);
  assert(cheese_table_header_height(&cheese, null, g_cols, 3, null) == 8.0f &&
         "a textless header is twice the default row padding");

  cheese_style_t s = cheese_style_new();
  cheese_table_set_height(&cheese, &s, 30.0f);
  cheese_push_style(&cheese, s);
  assert(cheese_table_header_height(&cheese, null, g_cols, 3, null) == 30.0f &&
         "an explicit height wins over the measured height");
  cheese_pop_style(&cheese);
  cheese_end(&cheese);

  cheese_table_t state = {0};
  assert(step(&cheese, arena, base, &state, 300.0f, null) == -1 &&
         "an idle header reports nothing");
  assert(state.pressed == -1 && "an idle header clears the pressed column");

  cheese_input_t hover = base;
  hover.mouse_x = 160.0f;
  hover.mouse_y = 52.0f;
  assert(step(&cheese, arena, hover, &state, 300.0f, null) == -1 &&
         "hover alone does not report a column");
  assert(state.pressed == -1 && "hover alone does not press a column");

  cheese_input_t press = hover;
  press.mouse_buttons = CHEESE_MOUSE_LEFT;
  assert(step(&cheese, arena, press, &state, 300.0f, null) == -1 &&
         "a non-pressable column is not reported");
  assert(state.pressed == 1 && "the pressed column is recorded");

  assert(step(&cheese, arena, press, &state, 300.0f, null) == -1 &&
         "a held press is not a click");
  assert(state.pressed == 1 && "a held press keeps the recorded column");

  assert(step(&cheese, arena, base, &state, 300.0f, null) == -1 &&
         "the release frame reports nothing");
  assert(state.pressed == -1 && "the release clears the pressed column");

  cheese_input_t right = base;
  right.mouse_x = 350.0f;
  right.mouse_y = 52.0f;
  right.mouse_buttons = CHEESE_MOUSE_LEFT;
  assert(step(&cheese, arena, right, &state, 300.0f, null) == -1 &&
         "a press past the last column reports nothing");
  assert(state.pressed == -1 && "a press past the last column presses none");

  cheese_input_t outside = base;
  outside.mouse_x = 160.0f;
  outside.mouse_y = 200.0f;
  outside.mouse_buttons = CHEESE_MOUSE_LEFT;
  assert(step(&cheese, arena, outside, &state, 300.0f, null) == -1 &&
         "a press outside the header reports nothing");

  g_cols[1].pressable = true;

  assert(step(&cheese, arena, hover, &state, 300.0f, null) == -1 &&
         "a pressable column is not activated by hover");

  assert(step(&cheese, arena, press, &state, 300.0f, null) == 1 &&
         "a pressable column is reported on press");
  assert(state.pressed == 1 && "the pressable press records the column");

  assert(step(&cheese, arena, base, &state, 300.0f, null) == -1 &&
         "the pressable release reports nothing");

  cheese_input_t tab = base;
  tab.key_events[0] = (cheese_key_event_t){.key = CHEESE_KEY_TAB};
  tab.key_event_count = 1;
  assert(step(&cheese, arena, tab, &state, 300.0f, null) == -1 &&
         "Tab focuses without activating");

  cheese_input_t enter = base;
  enter.key_events[0] = (cheese_key_event_t){.key = CHEESE_KEY_ENTER};
  enter.key_event_count = 1;
  assert(step(&cheese, arena, enter, &state, 300.0f, null) == 1 &&
         "Enter activates the focused pressable column");

  assert(cheese.overlay_rect.w == 0 && "the header is not an overlay");

  /* Drag-to-resize: column 0's right boundary is at x + 50 = 150. */
  f32 widths[3] = {50.0f, 90.0f, 60.0f};

  cheese_input_t boundary = base;
  boundary.mouse_x = 151.0f;
  boundary.mouse_y = 52.0f;

  assert(step(&cheese, arena, boundary, &state, 300.0f, widths) == -1 &&
         "hovering a boundary reports nothing");
  assert(g_cursor == CHEESE_CURSOR_RESIZE_EW &&
         "a boundary hover requests the resize cursor");

  cheese_input_t grab = boundary;
  grab.mouse_buttons = CHEESE_MOUSE_LEFT;
  assert(step(&cheese, arena, grab, &state, 300.0f, widths) == -1 &&
         "a boundary press does not activate the column under it");
  assert(state.dragging && state.pressed == 0 &&
         "the boundary press starts a drag on the left column");
  assert(widths[0] == 50.0f && "a press without motion keeps the width");

  grab.mouse_x = 161.0f;
  assert(step(&cheese, arena, grab, &state, 300.0f, widths) == -1 &&
         "a drag frame reports nothing");
  assert(widths[0] == 60.0f && "dragging right grows the column");
  assert(g_cursor == CHEESE_CURSOR_RESIZE_EW &&
         "a held drag keeps the resize cursor");

  grab.mouse_x = 80.0f;
  (void)step(&cheese, arena, grab, &state, 300.0f, widths);
  assert(widths[0] == 24.0f && "the width clamps at the default minimum");

  cheese_input_t release = boundary;
  release.mouse_x = 191.0f;
  release.mouse_buttons = 0;
  assert(step(&cheese, arena, release, &state, 300.0f, widths) == -1 &&
         "the release frame reports nothing");
  assert(!state.dragging && state.pressed == -1 && "the release ends the drag");
  assert(widths[0] == 90.0f && "the release keeps the dragged position");
  assert(g_cursor != CHEESE_CURSOR_RESIZE_EW &&
         "the resize cursor ends with the drag");

  cheese_input_t off = base;
  off.mouse_x = 156.0f; /* 6 px from the boundary: outside the 4 px grab. */
  off.mouse_y = 52.0f;
  (void)step(&cheese, arena, off, &state, 300.0f, widths);
  assert(g_cursor != CHEESE_CURSOR_RESIZE_EW &&
         "a pointer outside the grab zone is not a resize");

  cheese_input_t tail = base;
  tail.mouse_x = 299.0f;
  tail.mouse_y = 52.0f;
  (void)step(&cheese, arena, tail, &state, 300.0f, widths);
  assert(g_cursor == CHEESE_CURSOR_RESIZE_EW &&
         "the table's right edge requests the resize cursor");

  tail.mouse_buttons = CHEESE_MOUSE_LEFT;
  (void)step(&cheese, arena, tail, &state, 300.0f, widths);
  assert(state.dragging && state.pressed == 2 &&
         "the right edge starts a drag on the last column");

  tail.mouse_x = 289.0f;
  (void)step(&cheese, arena, tail, &state, 300.0f, widths);
  assert(widths[2] == 50.0f &&
         "dragging the right edge resizes the last column");

  cheese_input_t done = base;
  done.mouse_x = 289.0f;
  (void)step(&cheese, arena, done, &state, 300.0f, widths);

  cheese_style_t custom = cheese_style_new();
  cheese_table_set_divider_inset(&cheese, &custom, 2.0f);
  cheese_table_set_divider_width(&cheese, &custom, 3.0f);
  cheese_table_set_divider_hot_width(&cheese, &custom, 5.0f);
  cheese_table_set_header_bg(&cheese, &custom, 0xFF112233);
  g_cols[0].content = custom_cell;
  g_cell_calls = 0;
  cheese_begin(&cheese, arena, null, &g_renderer, base, 0.016f);
  cheese_push_style(&cheese, custom);
  (void)cheese_table_header(&cheese, null, &state, 100.0f, 50.0f, 300.0f, 0.0f,
                            g_col_x, 3, g_cols, widths, null);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_cell_calls == 1 && g_cell_x == 108.0f && g_cell_y == 50.0f &&
         g_cell_w == 34.0f && g_cell_h == 8.0f && g_cell_state == 0 &&
         "the content hook gets the padded inner cell rect");
  assert(g_line_y1 == 52.0f && g_line_y2 == 56.0f && g_line_thickness == 3.0f &&
         "the divider props control inset and thickness");

  const cstr *font_path =
      "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";
  if (access(font_path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, font_path), 20);
    if (font) {
      const f32 align_col_x[2] = {0.0f, 300.0f};
      cheese_table_col_t align_col = {.label = "One"};
      cheese_table_t align_state = {0};
      const string *label = string_from_cstr(arena, "One");
      cheese_style_t measure_style = cheese_style_new();
      f32 text_w = cheese_text_measure(&cheese, &measure_style, font, label);
      cheese_style_t centered = cheese_style_new();
      cheese_style_set_text_align(&cheese, &centered, CHEESE_ALIGN_CENTER);

      g_text_drawn = false;
      cheese_begin(&cheese, arena, null, &g_renderer, base, 0.016f);
      cheese_push_style(&cheese, centered);
      (void)cheese_table_header(&cheese, null, &align_state, 100.0f, 50.0f,
                                300.0f, 30.0f, align_col_x, 1, &align_col, null,
                                font);
      cheese_pop_style(&cheese);
      cheese_end(&cheese);
      assert(g_text_drawn && "a labelled column draws its text");
      assert(fabsf(g_text_x - (108.0f + (284.0f - text_w) * 0.5f)) < 0.01f &&
             "an absent align_x follows the header text/align");

      align_col.align_x = cheese_align(CHEESE_ALIGN_START);
      g_text_drawn = false;
      cheese_begin(&cheese, arena, null, &g_renderer, base, 0.016f);
      cheese_push_style(&cheese, centered);
      (void)cheese_table_header(&cheese, null, &align_state, 100.0f, 50.0f,
                                300.0f, 30.0f, align_col_x, 1, &align_col, null,
                                font);
      cheese_pop_style(&cheese);
      cheese_end(&cheese);
      assert(g_text_drawn && fabsf(g_text_x - 108.0f) < 0.01f &&
             "an explicit START align_x wins over a centered text/align");

      align_col.align_x = cheese_align(CHEESE_ALIGN_END);
      g_text_drawn = false;
      cheese_begin(&cheese, arena, null, &g_renderer, base, 0.016f);
      cheese_push_style(&cheese, centered);
      (void)cheese_table_header(&cheese, null, &align_state, 100.0f, 50.0f,
                                300.0f, 30.0f, align_col_x, 1, &align_col, null,
                                font);
      cheese_pop_style(&cheese);
      cheese_end(&cheese);
      assert(g_text_drawn &&
             fabsf(g_text_x - (108.0f + 284.0f - text_w)) < 0.01f &&
             "an explicit END align_x right-aligns the label");

      cheese_font_destroy(font);
    }
    arena_free(font_arena);
  }

  arena_free(arena);
  return 0;
}
