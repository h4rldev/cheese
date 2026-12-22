/***********************************/

#include <assert.h>
#include <math.h>
#include <string.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/selection.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

#include <cheese/style/align.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/widgets/text.h>

#include <cheese/render/internal.h>

/***********************************/

/** @brief Largest width difference treated as equal. */
static const f32 EPSILON = 0.01f;

//
//
//

/** @brief One text run recorded by the stub renderer. */
typedef struct {
  f32 x;                             /**< The pen x the run was drawn at. */
  cheese_text_direction_t direction; /**< The font's shaping direction. */
  u32 len;                           /**< The number of bytes in the run. */
  u8 bytes[64];                      /**< The run's bytes, truncated to fit. */
} run_record_t;

/** @brief Recorded runs, in draw order. */
static run_record_t g_runs[16];

/** @brief Number of recorded runs. */
static u32 g_run_count;

/** @brief One filled rect recorded by the stub renderer. */
typedef struct {
  f32 x; /**< Left edge. */
  f32 y; /**< Top edge. */
  f32 w; /**< Width. */
  f32 h; /**< Height. */
} rect_record_t;

/** @brief Recorded rects, in draw order. */
static rect_record_t g_rects[64];

/** @brief Number of recorded rects. */
static u32 g_rect_count;

/** @brief Clipboard text captured by the stub. */
static char g_clipboard[256];

//
//
//

/**
 * @brief A renderer stub that records nothing.
 *
 * @param userdata Ignored.
 */
static void stub(void *userdata) { (void)userdata; }

//
//
//

/** @brief Next texture id handed out by the stub renderer. */
static i32 g_texture_id;

/**
 * @brief Hand out a unique texture id.
 *
 * @param userdata Ignored.
 * @param width Ignored.
 * @param height Ignored.
 * @param format Ignored.
 * @param data Ignored.
 *
 * @return A fresh texture id.
 */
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

/**
 * @brief Forget a texture.
 *
 * @param userdata Ignored.
 * @param texture_id Ignored.
 */
static void stub_delete_texture(void *userdata, u32 texture_id) {
  (void)userdata;
  (void)texture_id;
}

//
//
//

/**
 * @brief Accept an atlas region upload.
 * @details The atlas insert calls this through the renderer vtable, so the
 * slot must exist even when the pixels are dropped.
 *
 * @param userdata Ignored.
 * @param texture_id Ignored.
 * @param x Ignored.
 * @param y Ignored.
 * @param w Ignored.
 * @param h Ignored.
 * @param data Ignored.
 * @param data_size Ignored.
 */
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

/**
 * @brief Record a filled rect.
 *
 * @param userdata Ignored.
 * @param radius Ignored.
 * @param x Left edge.
 * @param y Top edge.
 * @param w Width.
 * @param h Height.
 * @param color Ignored.
 */
static void stub_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                           f32 y, f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)color;

  if (g_rect_count < 64)
    g_rects[g_rect_count++] = (rect_record_t){x, y, w, h};
}

//
//
//

/**
 * @brief Capture the text copied to the clipboard.
 *
 * @param userdata Ignored.
 * @param text The copied text.
 */
static void stub_clipboard_set(void *userdata, const cstr *text) {
  (void)userdata;

  u32 i = 0;

  while (text[i] != '\0' && i < sizeof(g_clipboard) - 1) {
    g_clipboard[i] = text[i];
    i++;
  }

  g_clipboard[i] = '\0';
}

//
//
//

/**
 * @brief Drop an emitted glyph quad.
 *
 * @param userdata Ignored.
 * @param quad Ignored.
 */
static void stub_emit(void *userdata, const cheese_glyph_quad_t *quad) {
  (void)userdata;
  (void)quad;
}

//
//
//

/**
 * @brief Record a text run and shape it.
 * @details Keeps the pen x, the shaping direction, and the run's bytes, then
 * shapes the run so its glyphs reach the atlas exactly as a real backend
 * would.
 *
 * @param userdata Ignored.
 * @param x The pen x.
 * @param y The baseline.
 * @param text The run.
 * @param font The font.
 * @param color The tint.
 * @param scale The extra scale.
 */
static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)scale;

  if (font && text && g_run_count < 16) {
    run_record_t *run = &g_runs[g_run_count++];
    run->x = x;
    run->direction = font->direction;
    run->len = (u32)text->len;
    for (u32 i = 0; i < run->len && i < sizeof(run->bytes); i++)
      run->bytes[i] = (u8)text->base[i];
  }

  if (font && text)
    cheese_font_shape_run(font, text, x, y, 1.0f, color, stub_emit, null);
}

//
//
//

/** @brief The renderer the font and draw calls run through. */
static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_draw_rect,
    .draw_text = stub_text,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
    .update_texture_region = stub_update_texture_region,
};

//
//
//

/**
 * @brief Layout a string with the given direction.
 *
 * @param cheese The cheese context.
 * @param font The font.
 * @param text The string.
 * @param direction The direction to force, or `AUTO`.
 *
 * @return The layout.
 */
static cheese_text_layout_t *layout_of(cheese_t *cheese, cheese_font_t *font,
                                       const string *text,
                                       cheese_text_direction_t direction) {
  return cheese_text_layout(cheese, font, (const cstr *)text->base,
                            (u32)text->len, 0.0f, direction);
}

//
//
//

/**
 * @brief Build a one-event frame input for a key press.
 * @details Returns an input with a single key event and no pointer state.
 *
 * @param key The key pressed.
 * @param codepoint The typed codepoint, or `0` for a non-text key.
 * @param mods The active key modifiers.
 *
 * @return The frame input.
 */
static cheese_input_t key_event(cheese_key_t key, u32 codepoint, u32 mods) {
  cheese_input_t in = {0};
  in.key_event_count = 1;
  in.key_events[0] =
      (cheese_key_event_t){.key = key, .codepoint = codepoint, .mods = mods};
  return in;
}

//
//
//

/**
 * @brief Draw one frame of a single-line text field.
 * @details Runs @ref cheese_begin, the field widget and @ref cheese_end with
 * the given input, so a test can drive the field's keyboard behaviour one
 * frame at a time.
 *
 * @param cheese The cheese context.
 * @param frame The frame arena.
 * @param font The font to render with.
 * @param field The string binding the field edits.
 * @param state The field's persistent editing state.
 * @param input The frame's input.
 *
 * @pre @p cheese, @p frame, @p field, and @p state are non-null.
 *
 * @see cheese_text_input().
 */
static void field_frame(cheese_t *cheese, arena_t *frame, cheese_font_t *font,
                        cheese_state_t *field, cheese_text_input_t *state,
                        cheese_input_t input) {
  cheese_begin(cheese, frame, null, &g_renderer, input, 0.016f);
  cheese_text_input(cheese, null, (cheese_semantics_t){.key = "bidi_field"},
                    0.0f, 0.0f, 200.0f, 24.0f, cheese_val_state(field), state,
                    cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, font);
  cheese_end(cheese);
}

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
    arena_t *font_arena = arena_new(MiB(64), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 20);

    if (font) {
      cheese_text_layout_t *empty_layout = cheese_text_layout(
          &cheese, font, "", 0, 0.0f, CHEESE_TEXT_DIRECTION_AUTO);
      assert(cheese_text_layout_caret_at(empty_layout, 0, 4.0f) == 0 &&
             "an empty line places the caret at its start");

      const cstr *hebrew = "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D";
      const cstr *mixed_rtl = "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D"
                              " abc";
      const cstr *mixed_ltr = "abc "
                              "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D";
      const cstr *rlo = "\xE2\x80\xAB"
                        "abc";

      string *he = string_from_cstr(frame, hebrew);
      string *rtl_text = string_from_cstr(frame, mixed_rtl);
      string *ltr_text = string_from_cstr(frame, mixed_ltr);
      string *latin = string_from_cstr(frame, "abc");

      assert(!cheese_text_has_bidi("abc", 3));
      assert(cheese_text_has_bidi(hebrew, 8));
      assert(cheese_text_has_bidi(rlo, 6));

      const cheese_style_t *style = cheese_current_style(&cheese);

      cheese_text_layout_t *latin_layout =
          layout_of(&cheese, font, latin, CHEESE_TEXT_DIRECTION_AUTO);
      assert(latin_layout->line_count == 1);
      assert(latin_layout->lines[0].visual_count >= 1);
      assert(latin_layout->width > 0.0f);
      assert(latin_layout->advances != null);
      assert(latin_layout->base == CHEESE_TEXT_DIRECTION_LTR);
      assert(latin_layout->lines[0].base == CHEESE_TEXT_DIRECTION_LTR);
      assert(latin_layout->lines[0].start == 0 &&
             latin_layout->lines[0].end == 3);

      cheese_text_layout_t *h =
          layout_of(&cheese, font, he, CHEESE_TEXT_DIRECTION_AUTO);
      assert(h->line_count == 1);
      assert(h->base == CHEESE_TEXT_DIRECTION_RTL);
      assert(h->lines[0].base == CHEESE_TEXT_DIRECTION_RTL);
      assert(h->visual_count >= 1);
      assert(h->visuals[0].level & 1);
      assert(h->lines[0].start == 0 && h->lines[0].end == 8);
      assert(fabsf(h->width + -cheese_text_measure(&cheese, style, font, he)) <
             EPSILON);

      cheese_font_width_entry_t *ltr_entry = null;
      cheese_font_width_entry_t *rtl_entry = null;

      font->direction = CHEESE_TEXT_DIRECTION_LTR;
      cheese_font_measure_text(font, he);
      font->direction = CHEESE_TEXT_DIRECTION_RTL;
      cheese_font_measure_text(font, he);
      font->direction = CHEESE_TEXT_DIRECTION_LTR;

      for (u32 i = 0; i < font->width_cache_count; i++) {
        cheese_font_width_entry_t *entry = &font->width_cache[i];
        if (entry->len != 8 || memcmp(entry->bytes, hebrew, 8) != 0)
          continue;
        if (entry->info[0].cluster == 0)
          ltr_entry = entry;
        else if (entry->info[0].cluster == 6)
          rtl_entry = entry;
      }

      assert(ltr_entry != null && rtl_entry != null);
      assert(ltr_entry != rtl_entry);
      assert(ltr_entry->glyph_count == 4 && rtl_entry->glyph_count == 4);
      assert(ltr_entry->info[3].cluster == 6);
      assert(rtl_entry->info[3].cluster == 0);

      cheese_text_layout_t *rtl_mixed =
          layout_of(&cheese, font, rtl_text, CHEESE_TEXT_DIRECTION_AUTO);
      assert(rtl_mixed->base == CHEESE_TEXT_DIRECTION_RTL);
      assert(rtl_mixed->lines[0].visual_count == 2);
      const cheese_text_visual_t *first =
          &rtl_mixed->visuals[rtl_mixed->lines[0].visual_start];
      const cheese_text_visual_t *second = first + 1;
      assert(first->start == 9 && first->end == 12);
      assert(first->level == 2 && !(first->level & 1));
      assert(first->x == 0.0f);
      assert(second->start == 0 && second->end == 9);
      assert(second->level & 1);
      assert(fabsf(second->x - first->width) < EPSILON);

      cheese_text_layout_t *ltr_mixed =
          layout_of(&cheese, font, ltr_text, CHEESE_TEXT_DIRECTION_AUTO);
      assert(ltr_mixed->base == CHEESE_TEXT_DIRECTION_LTR);
      const cheese_text_line_t *line = &ltr_mixed->lines[0];
      assert(line->visual_count == 2);
      const cheese_text_visual_t *latin_run =
          &ltr_mixed->visuals[line->visual_start];
      const cheese_text_visual_t *hebrew_run = latin_run + 1;
      assert(latin_run->start == 0 && latin_run->end == 4);
      assert(latin_run->level == 0 && latin_run->x == 0.0f);
      assert(hebrew_run->start == 4 && hebrew_run->end == 12);
      assert(hebrew_run->level & 1);

      assert(cheese_text_align_x_dir(CHEESE_ALIGN_START,
                                     CHEESE_TEXT_DIRECTION_RTL, 10.0f, 100.0f,
                                     30.0f) == 80.0f);
      assert(cheese_text_align_x_dir(CHEESE_ALIGN_END,
                                     CHEESE_TEXT_DIRECTION_LTR, 10.0f, 100.0f,
                                     30.0f) == 80.0f);
      assert(cheese_text_align_x_dir(CHEESE_ALIGN_CENTER,
                                     CHEESE_TEXT_DIRECTION_RTL, 10.0f, 100.0f,
                                     30.0f) == 45.0f);
      assert(cheese_text_align_x_dir(CHEESE_ALIGN_START,
                                     CHEESE_TEXT_DIRECTION_LTR, 10.0f, 100.0f,
                                     30.0f) == 10.0f);
      assert(cheese_text_align_x_dir(CHEESE_ALIGN_END,
                                     CHEESE_TEXT_DIRECTION_RTL, 10.0f, 100.0f,
                                     30.0f) == 10.0f);

      f32 start_x = cheese_text_layout_caret_x(h, 0, 0);
      f32 mid_x = cheese_text_layout_caret_x(h, 0, 4);
      f32 end_x = cheese_text_layout_caret_x(h, 0, 8);
      assert(fabsf(start_x - h->width) < EPSILON);
      assert(fabsf(end_x) < EPSILON);
      assert(start_x > mid_x && mid_x > end_x);
      assert(cheese_text_layout_visual_step(h, 0, 0, -1) == 2);
      assert(cheese_text_layout_visual_step(h, 0, 0, 1) == 0);
      assert(cheese_text_layout_visual_step(h, 0, 8, -1) == 8);
      assert(cheese_text_layout_caret_at(h, 0, -10.0f) == 8);
      assert(cheese_text_layout_caret_at(h, 0, h->width + 10.0f) == 0);
      assert(cheese_text_layout_visual_step(h, 0, 8, 1) == 6);
      assert(cheese_text_layout_visual_step(latin_layout, 0, 0, 1) == 1);
      assert(cheese_text_layout_visual_step(latin_layout, 0, 3, -1) == 2);
      assert(cheese_text_layout_visual_step(latin_layout, 0, 0, -1) == 0);

      f32 right = cheese_text_layout_caret_x(ltr_mixed, 0, 4);
      f32 step1 = cheese_text_layout_caret_x(ltr_mixed, 0, 6);
      f32 step2 = cheese_text_layout_caret_x(ltr_mixed, 0, 8);
      f32 left = cheese_text_layout_caret_x(ltr_mixed, 0, 12);
      assert(step1 > step2 && step2 > left);
      assert(fabsf(left - right) < EPSILON);

      f32 latin_caret = cheese_text_layout_caret_x(ltr_mixed, 0, 0);
      assert(latin_caret == 0.0f);

      string *rtl_tail = string_from_cstr(frame, "שלום abc ");
      cheese_text_layout_t *tail_layout =
          layout_of(&cheese, font, rtl_tail, CHEESE_TEXT_DIRECTION_AUTO);
      assert(tail_layout->base == CHEESE_TEXT_DIRECTION_RTL);
      assert(cheese_text_layout_caret_x(tail_layout, 0, (u32)rtl_tail->len) >
             EPSILON);
      assert(
          cheese_text_layout_caret_x(tail_layout, 0, (u32)rtl_tail->len) >
          cheese_text_layout_caret_x(tail_layout, 0, (u32)rtl_tail->len - 2));

      cheese_style_t forced = cheese_style_new();
      cheese_style_set_text_direction(&cheese, &forced,
                                      CHEESE_TEXT_DIRECTION_RTL);
      cheese_push_scope(&cheese, forced, null);
      assert(cheese_text_direction(&cheese, cheese_current_style(&cheese),
                                   CHEESE_TEXT_DIRECTION_AUTO) ==
             CHEESE_TEXT_DIRECTION_RTL);

      cheese_text_layout_t *forced_mixed =
          layout_of(&cheese, font, ltr_text, CHEESE_TEXT_DIRECTION_RTL);
      assert(forced_mixed->base == CHEESE_TEXT_DIRECTION_RTL);
      assert(forced_mixed->lines[0].visual_count == 2);
      const cheese_text_visual_t *forced_first =
          &forced_mixed->visuals[forced_mixed->lines[0].visual_start];
      assert(forced_first->start == 3 && (forced_first->level & 1));

      g_run_count = 0;
      cheese_draw_text(&cheese, 0.0f, 0.0f, latin, font, 0xFFFFFFFF, 1.0f);
      assert(g_run_count == 1);
      assert(g_runs[0].direction == CHEESE_TEXT_DIRECTION_LTR);
      assert(g_runs[0].len == 3 && g_runs[0].x == 0.0f);

      g_run_count = 0;
      cheese_draw_text(&cheese, 0.0f, 0.0f, ltr_text, font, 0xFFFFFFFF, 1.0f);
      assert(g_run_count == 2);
      assert(g_runs[0].direction == CHEESE_TEXT_DIRECTION_RTL);
      assert(g_runs[0].len == 9 && g_runs[0].x == 0.0f);
      assert(g_runs[1].direction == CHEESE_TEXT_DIRECTION_LTR);
      assert(g_runs[1].len == 3 && g_runs[1].x > 0.0f);
      cheese_pop_scope(&cheese);

      cheese_pop_scope(&cheese);

      cheese_style_t selectable = cheese_style_new();
      cheese_style_set_selectable(&cheese, &selectable, true);
      cheese_push_scope(&cheese, selectable, null);

      cheese.clipboard_set = stub_clipboard_set;
      cheese.clipboard_userdata = null;

      cheese.text_run_count = 0;
      cheese_draw_text(&cheese, 100.0f, 50.0f, rtl_text, font, 0xFFFFFFFF,
                       1.0f);
      assert(cheese.text_run_count == 1);

      const cheese_text_run_t *recorded = &cheese.text_runs[0];
      assert(recorded->layout != null);
      assert(recorded->direction == CHEESE_TEXT_DIRECTION_RTL);
      assert(fabsf(recorded->width - rtl_mixed->width) < EPSILON);

      f32 run_width = recorded->width;
      u32 visual_count = recorded->layout->lines[0].visual_count;
      assert(visual_count == 2);

      cheese.selection.active = true;
      cheese.selection.anchor = 0;
      cheese.selection.focus = (u32)rtl_text->len;

      cheese.text_run_count = 0;
      g_rect_count = 0;
      cheese_draw_text(&cheese, 100.0f, 50.0f, rtl_text, font, 0xFFFFFFFF,
                       1.0f);
      assert(g_rect_count == visual_count);

      f32 lo = 1e9f;
      f32 hi = -1e9f;

      for (u32 i = 0; i < g_rect_count; i++) {
        if (g_rects[i].x < lo)
          lo = g_rects[i].x;
        if (g_rects[i].x + g_rects[i].w > hi)
          hi = g_rects[i].x + g_rects[i].w;
      }

      assert(fabsf(lo - 100.0f) < EPSILON);
      assert(fabsf(hi - (100.0f + run_width)) < EPSILON);

      assert(cheese_selection_copy(&cheese));
      assert(strlen(g_clipboard) == (u64)rtl_text->len);
      assert(memcmp(g_clipboard, rtl_text->base, rtl_text->len) == 0);

      cheese_selection_clear(&cheese);
      cheese_pop_scope(&cheese);

      cheese_state_t *field =
          cheese_state_str(cheese.store, "bidi_field", hebrew);
      cheese_text_input_t field_state = {0};
      cheese_input_t click = {0};
      click.mouse_x = 1.0f;
      click.mouse_y = 1.0f;
      click.mouse_buttons = CHEESE_MOUSE_LEFT;

      field_frame(&cheese, frame, font, field, &field_state, click);

      field_state.caret = 0;
      field_state.select.active = false;
      field_frame(&cheese, frame, font, field, &field_state,
                  key_event(CHEESE_KEY_LEFT, 0, 0));
      assert(field_state.caret == 0);
      assert(field_state.select.focus == 0);

      field_state.caret = 4;
      field_state.select.active = false;
      field_frame(&cheese, frame, font, field, &field_state,
                  key_event(CHEESE_KEY_RIGHT, 0, 0));
      assert(field_state.caret == 4);
      assert(field_state.select.focus == 8);

      field_state.caret = 0;
      field_state.select.active = false;
      field_frame(&cheese, frame, font, field, &field_state,
                  key_event(CHEESE_KEY_RIGHT, 0, 0));
      assert(field_state.caret == 1);
      assert(field_state.select.focus == 2);

      field_state.caret = 4;
      field_state.select.active = false;
      field_frame(&cheese, frame, font, field, &field_state,
                  key_event(CHEESE_KEY_LEFT, 0, 0));
      assert(field_state.caret == 3);
      assert(field_state.select.focus == 6);

      cheese_font_destroy(font);
      cheese_font_system_destroy();
    }

    arena_free(font_arena);
  }

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
