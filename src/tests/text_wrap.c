/***********************************/

#include <assert.h>
#include <math.h>
#include <string.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/selection.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/widgets/text.h>

#include <cheese/render/internal.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }
static b32 g_caret_seen;
static f32 g_caret_x, g_caret_y, g_caret_w, g_caret_h;
static b32 g_caret_paint_seen;
static b32 g_preedit_paint_seen;
static f32 g_preedit_h[8];
static u32 g_preedit_n;
static b32 g_auto_seen;
static f32 g_auto_w, g_auto_h;

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;

  if (color == 0xFF010203) {
    g_caret_seen = true;
    g_caret_x = x;
    g_caret_y = y;
    g_caret_w = w;
    g_caret_h = h;
  }

  if (color == 0xFFABCDEF)
    g_caret_paint_seen = true;

  if (color == 0xFF123456) {
    g_preedit_paint_seen = true;
    if (g_preedit_n < 8)
      g_preedit_h[g_preedit_n++] = h;
  }

  if (color == 0xFF778899) {
    g_auto_seen = true;
    g_auto_w = w;
    g_auto_h = h;
  }

  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}

//
//
//

static char g_text[64];
static u32 g_text_len;

//
//
//

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)font;
  (void)color;
  (void)scale;

  g_text_len = (u32)htils_min(text->len, (u64)(sizeof(g_text) - 1));
  memcpy(g_text, text->base, g_text_len);
  g_text[g_text_len] = '\0';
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

static u64 find_text_id(cheese_t *cheese) {
  for (u64 i = 0; i < cheese_semantics_count(cheese); i++) {
    cheese_semantics_node_t *n = cheese_semantics_at(cheese, i);
    if (n->role == CHEESE_ROLE_TEXT_INPUT)
      return n->id;
  }

  return 0;
}

int main(void) {
  const cstr *path =
      "/run/current-system/sw/share/X11/fonts/MapleMono-Regular.ttf";
  if (access(path, R_OK) != 0)
    return 0; // no system font: nothing to measure, skip

  arena_t *font_arena = arena_new(MiB(32), MiB(1));
  cheese_font_t *font = cheese_load_font(
      &g_renderer, font_arena, string_from_cstr(font_arena, path), 16);
  if (!font) {
    arena_free(font_arena);
    return 0;
  }

  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_semantics_t sem = {.key = "t"};

  cheese_state_t *text = cheese_state_str(
      cheese.store, "t",
      "the quick brown fox jumps over the lazy dog and keeps on running");

  cheese_state_t *scroll = cheese_state_f32(cheese.store, "scroll", 0.0f);
  cheese_text_input_t wrap_state = {0};

  cheese_input_t away = {.mouse_x = 1000.0f, .mouse_y = 1000.0f};

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);

  string *long_word = string_from_cstr(frame, "abcdefghijklmnop");
  cheese_text_layout_t *pw = cheese_text_layout(
      &cheese, font, (cstr *)long_word->base, (u32)long_word->len, 40.0f,
      CHEESE_TEXT_DIRECTION_AUTO);
  assert(pw->line_count > 1 && "a spaceless word must break mid-word");
  assert(pw->lines[0].end == pw->lines[1].start &&
         "a mid-word break shares its boundary byte");
  assert(cheese_text_line_of(pw->lines, pw->line_count, pw->lines[1].start) ==
             1 &&
         "a shared boundary byte belongs to the continuation line");

  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(text), &wrap_state,
                    cheese_val_state(scroll), CHEESE_TEXT_INPUT_WRAP, font);
  cheese_end(&cheese);
  assert(wrap_state.content_h > wrap_state.viewport_h &&
         "a long line soft-wraps past the viewport");

  cheese_state_t *mtext =
      cheese_state_str(cheese.store, "mt", cheese_state_get_str(text));
  cheese_state_t *mscroll = cheese_state_f32(cheese.store, "ms", 0.0f);
  cheese_text_input_t ml_state = {0};

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(
      &cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f, cheese_val_state(mtext),
      &ml_state, cheese_val_state(mscroll), CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(ml_state.content_h < wrap_state.content_h &&
         "without wrap the same text stays one line");

  ml_state.caret = (i32)strlen(cheese_state_get_str(mtext));
  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(
      &cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f, cheese_val_state(mtext),
      &ml_state, cheese_val_state(mscroll), CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(ml_state.scroll_x > 0.0f && "a long line scrolls horizontally");

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(mtext), &ml_state,
                    cheese_val_state(mscroll), CHEESE_TEXT_INPUT_WRAP, font);
  cheese_end(&cheese);
  assert(ml_state.scroll_x == 0.0f &&
         "switching to wrap drops the horizontal scroll");

  /* Horizontal wheel: a notch moves the view, and a caret move takes it back.
   */
  cheese_state_t *hwtext =
      cheese_state_str(cheese.store, "hw", cheese_state_get_str(text));
  cheese_text_input_t hw = {0};
  cheese_input_t h_inside = {.mouse_x = 5.0f, .mouse_y = 5.0f};
  cheese_input_t h_wheel = {.mouse_x = 5.0f, .mouse_y = 5.0f, .scroll_x = 1.0f};

  cheese_begin(&cheese, frame, font, &g_renderer, h_wheel, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(hwtext), &hw, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(hw.scroll_x > 0.0f && "a horizontal wheel notch scrolls the field");

  cheese_text_input_t step_state = {0};
  cheese_style_t step_style = cheese_style_new();
  cheese_text_set_scroll_step(&cheese, &step_style, 5.0f);
  cheese_begin(&cheese, frame, font, &g_renderer, h_wheel, 0.016f);
  cheese_push_style(&cheese, step_style);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(hwtext), &step_state, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(step_state.scroll_x == 5.0f &&
         "the scroll step prop sets the horizontal wheel distance");

  f32 wheel_x = hw.scroll_x;
  cheese_begin(&cheese, frame, font, &g_renderer, h_inside, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(hwtext), &hw, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(hw.scroll_x == wheel_x &&
         "the wheel offset survives while the caret does not move");

  hw.caret = (i32)strlen(cheese_state_get_str(hwtext));
  cheese_begin(&cheese, frame, font, &g_renderer, h_inside, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(hwtext), &hw, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(hw.scroll_x != wheel_x &&
         "moving the caret takes the horizontal offset back");

  /* A scrollbar drag writes scroll_x from outside the field; the caret follow
   * must keep it until the caret moves. */
  f32 end_x = hw.scroll_x;
  hw.scroll_x = 30.0f;
  cheese_begin(&cheese, frame, font, &g_renderer, h_inside, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(hwtext), &hw, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(end_x > 30.0f && hw.scroll_x == 30.0f &&
         "an externally set offset survives the caret follow");

  hw.caret = 3;
  cheese_begin(&cheese, frame, font, &g_renderer, h_inside, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(hwtext), &hw, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(hw.scroll_x < 30.0f && "the caret follow resumes after a caret move");

  u64 id = find_text_id(&cheese);
  assert(id != 0 && "the field emits a semantics node");

  cheese.focus_id = id;
  wrap_state.caret = (i32)strlen(cheese_state_get_str(text));

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(text), &wrap_state,
                    cheese_val_state(scroll), CHEESE_TEXT_INPUT_WRAP, font);
  cheese_end(&cheese);
  assert(cheese_state_get_f32(scroll) > 0.0f &&
         "the caret scrolls the viewport to stay visible");

  cheese_state_set_f32(scroll, 1.0e6f);

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 120.0f, 40.0f,
                    cheese_val_state(text), &wrap_state,
                    cheese_val_state(scroll), CHEESE_TEXT_INPUT_WRAP, font);
  cheese_end(&cheese);

  f32 max_scroll = wrap_state.content_h - wrap_state.viewport_h;
  assert(cheese_state_get_f32(scroll) <= max_scroll &&
         "the scroll clamps to the content");

  cheese_state_t *caret_text = cheese_state_str(cheese.store, "caret", "hi");
  cheese_text_input_t caret_state = {0};
  cheese_style_t bar_style = cheese_style_new();
  cheese_text_set_caret_color(&cheese, &bar_style, 0xFF010203);
  cheese_text_set_caret_width(&cheese, &bar_style, 2.0f);
  cheese_text_set_caret_blink(&cheese, &bar_style, 0.0f);

  cheese.focus_id = id;
  cheese.edit_id = id;

  g_caret_seen = false;
  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_push_style(&cheese, bar_style);
  string *caret_str = string_from_cstr(frame, "hi");
  f32 caret_text_w = cheese_text_measure(&cheese, &bar_style, font, caret_str);
  cheese_text_input(&cheese, null, sem, 10.0f, 20.0f, 200.0f, 40.0f,
                    cheese_val_state(caret_text), &caret_state,
                    cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);

  f32 caret_lh = font->active_variant->line_height;
  assert(g_caret_seen && g_caret_x == 16.0f && g_caret_w == 2.0f &&
         fabsf(g_caret_y - 25.0f) < 0.01f &&
         fabsf(g_caret_h - (caret_lh - 2.0f)) < 0.01f &&
         "a bar caret sits 1px inside the line at the line start");

  cheese_text_input_t caret_end = {0};
  caret_end.caret = 2;
  g_caret_seen = false;
  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_push_style(&cheese, bar_style);
  cheese_text_input(&cheese, null, sem, 10.0f, 20.0f, 200.0f, 40.0f,
                    cheese_val_state(caret_text), &caret_end,
                    cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_caret_seen && fabsf(g_caret_x - (17.0f + caret_text_w)) < 0.01f &&
         "the bar caret leaves a 1px gap after the preceding glyph");

  cheese_style_t geo_style = cheese_style_new();
  cheese_text_set_caret_color(&cheese, &geo_style, 0xFF010203);
  cheese_text_set_caret_width(&cheese, &geo_style, 2.0f);
  cheese_text_set_caret_blink(&cheese, &geo_style, 0.0f);
  cheese_text_set_caret_inset(&cheese, &geo_style, 3.0f);
  cheese_text_set_caret_gap(&cheese, &geo_style, 2.0f);
  g_caret_seen = false;
  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_push_style(&cheese, geo_style);
  cheese_text_input(&cheese, null, sem, 10.0f, 20.0f, 200.0f, 40.0f,
                    cheese_val_state(caret_text), &caret_end,
                    cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_caret_seen && fabsf(g_caret_x - (18.0f + caret_text_w)) < 0.01f &&
         fabsf(g_caret_y - 27.0f) < 0.01f &&
         fabsf(g_caret_h - (caret_lh - 6.0f)) < 0.01f &&
         "caret inset and gap props move the bar caret");

  cheese_style_t paint_style = cheese_style_new();
  cheese_style_set_paint(&cheese, &paint_style, cheese_paint_solid(0xFFABCDEF));
  g_caret_paint_seen = false;
  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_style_class_register(&cheese, CHEESE_CLASS_TEXT_CARET, paint_style);
  cheese_push_style(&cheese, geo_style);
  cheese_text_input(&cheese, null, sem, 10.0f, 20.0f, 200.0f, 40.0f,
                    cheese_val_state(caret_text), &caret_end,
                    cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_caret_paint_seen && "the text/caret class paints through bg/paint");

  cheese_state_t *empty_text = cheese_state_str(cheese.store, "empty", "");
  cheese_text_input_t empty_state = {0};
  cheese_style_t block_style = cheese_style_new();
  cheese_text_set_caret_color(&cheese, &block_style, 0xFF010203);
  cheese_text_set_caret_style(&cheese, &block_style, CHEESE_TEXT_CARET_BLOCK);
  cheese_text_set_caret_blink(&cheese, &block_style, 0.0f);
  cheese_text_set_caret_fallback_width(&cheese, &block_style, 12.0f);
  g_caret_seen = false;
  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_push_style(&cheese, block_style);
  cheese_text_input(&cheese, null, sem, 10.0f, 20.0f, 200.0f, 40.0f,
                    cheese_val_state(empty_text), &empty_state,
                    cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_caret_seen && g_caret_w == 12.0f &&
         "a block caret uses the fallback width prop on an empty line");

  cheese_style_t preedit_style = cheese_style_new();
  cheese_style_set_paint(&cheese, &preedit_style,
                         cheese_paint_solid(0xFF123456));
  cheese_text_set_preedit_underline(&cheese, &preedit_style, 4.0f);
  cheese_text_set_preedit_active_scale(&cheese, &preedit_style, 2.0f);
  cheese_state_t *ptext = cheese_state_str(cheese.store, "pt", "hi");
  cheese_text_input_t pstate = {0};
  cheese_input_t preedit_in = {0};
  preedit_in.preedit = "ka";
  preedit_in.preedit_len = 2;
  preedit_in.preedit_cursor_end = 1;
  g_preedit_n = 0;
  cheese_begin(&cheese, frame, font, &g_renderer, preedit_in, 0.016f);
  cheese_style_class_register(&cheese, CHEESE_CLASS_TEXT_PREEDIT,
                              preedit_style);
  cheese_push_style(&cheese, bar_style);
  cheese_text_input(&cheese, null, sem, 10.0f, 20.0f, 200.0f, 40.0f,
                    cheese_val_state(ptext), &pstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_preedit_paint_seen &&
         "the text/preedit class paints through bg/paint");
  b32 had8 = false, had4 = false;
  for (u32 i = 0; i < g_preedit_n; i++) {
    if (fabsf(g_preedit_h[i] - 8.0f) < 0.01f)
      had8 = true;
    if (fabsf(g_preedit_h[i] - 4.0f) < 0.01f)
      had4 = true;
  }

  assert(had8 && had4 &&
         "preedit underline props set the normal and active thickness");

  cheese_state_t *wtext = cheese_state_str(cheese.store, "w", "hello world");
  cheese_text_input_t wstate = {0};
  cheese_input_t press = {
      .mouse_x = 26.0f, .mouse_y = 8.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  cheese_input_t release = {.mouse_x = 26.0f, .mouse_y = 8.0f};

  cheese_begin(&cheese, frame, font, &g_renderer, press, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(wtext), &wstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);
  assert(wstate.select.click_count == 1 &&
         !cheese_text_select_has(&wstate.select) &&
         "a single click only places the caret");

  cheese_begin(&cheese, frame, font, &g_renderer, release, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(wtext), &wstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer, press, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(wtext), &wstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);
  assert(wstate.select.click_count == 2 &&
         cheese_text_select_start(&wstate.select) == 0 &&
         cheese_text_select_end(&wstate.select) == 5 &&
         "a double click selects the word");
  ;

  cheese_begin(&cheese, frame, font, &g_renderer, release, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(wtext), &wstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer, press, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(wtext), &wstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);
  assert(wstate.select.click_count == 3 &&
         cheese_text_select_start(&wstate.select) == 0 &&
         cheese_text_select_end(&wstate.select) == 11 &&
         "a triple click selects the line");

  cheese_state_t *phtext = cheese_state_str(cheese.store, "ph", "");
  cheese_text_input_t phstate = {0};
  phstate.placeholder = "type here";

  g_text_len = 0;
  g_text[0] = '\0';

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(phtext), &phstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);
  assert(strcmp(g_text, "type here") == 0 &&
         "an empty field draws its placeholder");

  cheese_state_set_str(phtext, "filled");

  g_text_len = 0;
  g_text[0] = '\0';

  cheese_begin(&cheese, frame, font, &g_renderer, away, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(phtext), &phstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);
  assert(strcmp(g_text, "filled") == 0 &&
         "a filled field draws its text, not the placeholder");

  cheese_state_t *mltext = cheese_state_str(cheese.store, "ml", "aa\nbb");
  cheese_text_input_t mldrag = {0};
  f32 lh = font->active_variant->line_height;
  cheese_input_t line0 = {
      .mouse_x = 2.0f, .mouse_y = 2.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  cheese_input_t line1 = {.mouse_x = 2.0f,
                          .mouse_y = lh + 6.0f,
                          .mouse_buttons = CHEESE_MOUSE_LEFT};

  cheese_begin(&cheese, frame, font, &g_renderer, line0, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 60.0f,
                    cheese_val_state(mltext), &mldrag, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);

  cheese_begin(&cheese, frame, font, &g_renderer, line1, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 60.0f,
                    cheese_val_state(mltext), &mldrag, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(cheese_text_select_start(&mldrag.select) == 0 &&
         cheese_text_select_end(&mldrag.select) == 3 &&
         "a drag across lines selects the newline too");
  cheese_clear_frame_needed(&cheese);
  u32 blink_prop = cheese_style_prop_register(&cheese, CHEESE_PROP_CARET_BLINK,
                                              CHEESE_PROP_F32);
  cheese_style_t caret_style = cheese_style_new();
  cheese_style_prop_set_f32(&cheese, &caret_style, blink_prop, 1.0f);

  cheese_state_t *ctext = cheese_state_str(cheese.store, "ct", "hi");
  cheese_text_input_t cstate = {0};
  cheese_input_t cidle = {.mouse_x = 2.0f, .mouse_y = 2.0f};

  cheese_begin(&cheese, frame, font, &g_renderer, cidle, 0.016f);
  cheese_push_style(&cheese, caret_style);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(ctext), &cstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(cheese_needs_frame(&cheese) && "a blinking caret keeps waking frames");

  cheese_state_t *masktext = cheese_state_str(cheese.store, "mk", "secret");
  cheese_text_input_t mstate = {0};
  mstate.masked = true;

  g_text_len = 0;
  g_text[0] = '\0';
  cheese_begin(&cheese, frame, font, &g_renderer, cidle, 0.016f);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(masktext), &mstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(&cheese);
  assert(strcmp(g_text, "******") == 0 &&
         "a masked field draws one star per codepoint");

  cheese_style_t mask_style = cheese_style_new();
  cheese_text_set_mask_char(&cheese, &mask_style, '#');
  g_text_len = 0;
  g_text[0] = '\0';
  cheese_begin(&cheese, frame, font, &g_renderer, cidle, 0.016f);
  cheese_push_style(&cheese, mask_style);
  cheese_text_input(&cheese, null, sem, 0.0f, 0.0f, 200.0f, 24.0f,
                    cheese_val_state(masktext), &mstate, cheese_val_f32(0.0f),
                    CHEESE_TEXT_INPUT_LINE, font);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(strcmp(g_text, "######") == 0 &&
         "the mask character prop replaces the star");

  cheese_style_t auto_style = cheese_style_new();
  cheese_style_set_bg_color(&auto_style, 0xFF778899);
  cheese_style_set_padding_uniform(&auto_style, 2.0f);
  cheese_text_set_auto_lines(&cheese, &auto_style, 6.0f);
  cheese_text_set_auto_min_width(&cheese, &auto_style, 123.0f);
  cheese_state_t *auto_text = cheese_state_str(cheese.store, "auto", "");
  cheese_text_input_t auto_state = {0};
  g_auto_seen = false;
  cheese_begin(&cheese, frame, font, &g_renderer, cidle, 0.016f);
  cheese_style_class_register(&cheese, "test-auto", auto_style);
  cheese_text_input_auto(
      &cheese, "test-auto", (cheese_semantics_t){.key = "auto"},
      cheese_val_state(auto_text), &auto_state, cheese_val_f32(0.0f),
      CHEESE_TEXT_INPUT_MULTILINE, font);
  cheese_end(&cheese);
  assert(g_auto_seen && g_auto_w == 123.0f &&
         g_auto_h > font->active_variant->line_height * 5.0f &&
         "auto sizing uses the lines and min width props");

  cheese_font_destroy(font);
  cheese_font_system_destroy();

  arena_free(frame);
  arena_free(font_arena);
  return 0;
}
