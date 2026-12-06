/***********************************/

#include <stdio.h>
#include <string.h>

#include "notes.h"

/***********************************/

/** @brief The font-size presets the toolbar dropdown offers, in pixels. */
static const f32 notes_size_px[] = {16.0f, 20.0f, 26.0f};
/** @brief The labels of @ref notes_size_px, in the same order. */
static const cstr *notes_size_names[] = {"Small", "Normal", "Large"};

/**
 * @brief Count the whitespace-delimited words and UTF-8 codepoints in @c text.
 *
 * @param text The string to count; null counts as empty.
 * @param words Out: the word count.
 * @param chars Out: the codepoint count.
 */
static void notes_counts(const cstr *text, u32 *words, u32 *chars) {
  u32 w = 0;
  b32 in_word = false;

  if (!text)
    text = "";

  for (const cstr *p = text; *p; p++) {
    b32 space = *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r';
    if (space) {
      in_word = false;
    } else if (!in_word) {
      in_word = true;
      w++;
    }
  }

  *words = w;
  *chars = cheese_utf8_count(text, (u32)strlen(text));
}

//
//
//

/**
 * @brief Append one note and select it.
 * @details Creates the note's three state values on first use, named
 * `notes/<index>/{title,body,scroll}`; the store copies each name, so the
 * stack buffer is safe. A full sidebar is a no-op.
 *
 * @param n The notes state.
 * @param title The initial title.
 * @param body The initial body.
 *
 * @pre @c n must be non-null and @ref notes_init must have run.
 */
static void notes_add(example_notes_t *n, const cstr *title, const cstr *body) {
  if (n->count >= NOTES_MAX)
    return;

  example_note_t *note = &n->notes[n->count];
  cstr name[64];

  snprintf(name, sizeof(name), "notes/%u/title", n->count);
  note->title = cheese_state_str(n->store, name, title);
  snprintf(name, sizeof(name), "notes/%u/body", n->count);
  note->body = cheese_state_str(n->store, name, body);
  snprintf(name, sizeof(name), "notes/%u/scroll", n->count);
  note->scroll = cheese_state_f32(n->store, name, 0.0f);

  note->title_state.placeholder = "Untitled";
  note->body_state.placeholder = "Start typing...";
  note->title_state.undo_arena = n->undo_arena;
  note->body_state.undo_arena = n->undo_arena;

  cheese_state_set_i32(n->selected, (i32)n->count);
  n->count++;
}

//
//
//

/**
 * @brief Draw one sidebar row: the note's title, highlighted when selected.
 *
 * @param cheese The frame's cheese context.
 * @param index The row's note index.
 * @param row The row's screen rect.
 * @param hovered True while the pointer is over the row.
 * @param userdata The example_notes_t.
 */
static void notes_row(cheese_t *cheese, i32 index, cheese_rect_t row,
                      b32 hovered, void *userdata) {
  example_notes_t *n = (example_notes_t *)userdata;
  if (index < 0 || (u32)index >= n->count)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  example_note_t *note = &n->notes[index];
  b32 selected = index == cheese_state_get_i32(n->selected);

  if (selected || hovered) {
    cheese_color_t bg =
        selected
            ? cheese_color_lerp(pal->surface, pal->primary_container, 0.55f)
            : cheese_color_lerp(pal->surface, pal->on_surface, 0.06f);
    cheese_corners_t round = {4.0f, 4.0f, 4.0f, 4.0f};
    cheese_draw_rect(cheese, round, (f32)row.x + 4.0f, (f32)row.y + 2.0f,
                     (f32)row.w - 8.0f, (f32)row.h - 4.0f,
                     cheese_gradient_solid(bg));
    if (selected)
      cheese_draw_rect(cheese, round, (f32)row.x + 4.0f, (f32)row.y + 2.0f,
                       2.0f, (f32)row.h - 4.0f,
                       cheese_gradient_solid(pal->primary));
  }

  const cstr *title = cheese_state_get_str(note->title);
  if (!title || !*title)
    title = "Untitled";

  cheese_style_t text = cheese_style_new();
  cheese_style_set_font_size(&text, 16.0f);
  f32 line_h = cheese_text_line_height(cheese, &text, n->font);

  cheese_push_clip(cheese, (f32)row.x, (f32)row.y, (f32)row.w, (f32)row.h);
  cheese_push_style(cheese, text);
  cheese_draw_text(cheese, (f32)row.x + 10.0f,
                   (f32)row.y + ((f32)row.h - line_h) * 0.5f + line_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, title), n->font,
                   selected ? pal->on_primary_container : pal->on_surface,
                   1.0f);
  cheese_pop_style(cheese);
  cheese_pop_clip(cheese);
}

//
//
//

void notes_init(example_notes_t *n, cheese_state_store_t *store,
                cheese_font_t *font) {
  n->store = store;
  n->font = font;
  n->selected = cheese_state_i32(store, "notes/selected", 0);
  n->sidebar = cheese_state_f32(store, "notes/sidebar", 210.0f);
  n->list_scroll = cheese_state_f32(store, "notes/list/scroll", 0.0f);
  n->size = cheese_state_i32(store, "notes/size", 1);
  n->wrap = cheese_state_b32(store, "notes/wrap", true);

  notes_add(n, "Groceries", "Milk\nEggs\nBread\nCoffee");
  notes_add(n, "Ideas",
            "What to build next.\n\n- a file browser\n- a settings sheet");
  notes_add(n, "Untitled note",
            "cheese notes\n\nA live note with a wrapped body, a font size, a "
            "soft-wrap toggle and a word count. Edit either field; nothing is "
            "saved.");
  cheese_state_set_i32(n->selected, 0);
}

void notes_draw(cheese_t *cheese, example_notes_t *n) {
  if (!cheese_theme_palette(cheese)) {
    cheese_theme_t dark = cheese_theme_dark();
    cheese_theme_apply(cheese, &dark);
  }

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;

  cheese_style_t page = cheese_style_new();
  cheese_style_set_bg_color(&page, pal->background);
  cheese_draw_bg(cheese, &page, 0.0f, 0.0f, win_w, win_h, pal->background, 0,
                 1.0f);

  cheese_shortcut_bind(cheese, "notes/new", CHEESE_KEY_N, CHEESE_MOD_CTRL);
  cheese_shortcut_bind(cheese, "notes/clear", CHEESE_KEY_X,
                       CHEESE_MOD_CTRL | CHEESE_MOD_SHIFT);

  i32 sel = cheese_state_bind_i32(n->selected);
  f32 sidebar = cheese_state_bind_f32(n->sidebar);
  f32 sidebar_max = win_w * 0.45f;
  if (sidebar_max < NOTES_SIDEBAR_MIN)
    sidebar_max = NOTES_SIDEBAR_MIN;
  if (sidebar_max > NOTES_SIDEBAR_MAX)
    sidebar_max = NOTES_SIDEBAR_MAX;
  if (sidebar < NOTES_SIDEBAR_MIN)
    sidebar = NOTES_SIDEBAR_MIN;
  if (sidebar > sidebar_max)
    sidebar = sidebar_max;

  cheese_style_t side = cheese_style_new();
  cheese_style_set_bg_color(&side, pal->surface);
  cheese_draw_bg(cheese, &side, 0.0f, 0.0f, sidebar, win_h, pal->surface, 0,
                 1.0f);
  cheese_draw_rect(cheese, (cheese_corners_t){0}, sidebar - 1.0f, 0.0f, 1.0f,
                   win_h,
                   cheese_gradient_solid(cheese_color_lerp(
                       pal->surface, pal->on_surface, 0.12f)));

  f32 pad = 14.0f;
  string *title = string_from_cstr(cheese->frame_arena, "Notes");
  cheese_style_t heading = cheese_style_new();
  cheese_style_set_font_size(&heading, 20);
  cheese_style_set_text_weight(cheese, &heading, 700.0f);
  cheese_style_set_text_letter_spacing(cheese, &heading, 1.5f);
  f32 heading_h = cheese_text_line_height(cheese, &heading, n->font);
  f32 heading_w = cheese_text_measure(cheese, &heading, n->font, title);
  f32 heading_base = pad + heading_h * 0.75f;

  cheese_push_style(cheese, heading);
  cheese_draw_text(cheese, pad, heading_base, title, n->font, pal->on_surface,
                   1.0f);
  cheese_pop_style(cheese);

  cheese_style_t rule = cheese_style_new();
  cheese_style_set_text_decoration(cheese, &rule,
                                   CHEESE_TEXT_DECORATION_UNDERLINE);
  cheese_draw_text_decoration(
      cheese, &rule, pad, heading_base, heading_w, heading_h,
      cheese_color_lerp(pal->on_surface, pal->background, 0.55f));

  cstr count_label[32];
  snprintf(count_label, sizeof(count_label), "%u %s", n->count,
           n->count == 1 ? "note" : "notes");

  cheese_style_t caption = cheese_style_new();
  cheese_style_set_font_size(&caption, 12);
  cheese_style_set_text_style(cheese, &caption, CHEESE_TEXT_STYLE_ITALIC);
  f32 caption_h = cheese_text_line_height(cheese, &caption, n->font);

  cheese_push_style(cheese, caption);
  cheese_draw_text(cheese, pad, pad + heading_h + caption_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, count_label), n->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);

  f32 y = pad + heading_h + caption_h + 12.0f;
  f32 side_w = sidebar - pad * 2.0f;
  b32 can_new = n->count < NOTES_MAX;

  f32 new_y = win_h - pad - 34.0f;
  f32 list_h = new_y - 10.0f - y;
  if (list_h > 0.0f) {
    i32 clicked =
        cheese_list(cheese, null, (cheese_semantics_t){.name = "notes"}, pad, y,
                    side_w, list_h, cheese_val_state(n->list_scroll), n->count,
                    NOTES_LIST_ROW, notes_row, n);
    if (clicked >= 0) {
      cheese_state_set_i32(n->selected, clicked);
      cheese->edit_id = 0;
      sel = clicked;
    }
  }

  cheese_draw_rect(cheese, (cheese_corners_t){0}, pad, new_y - 10.0f, side_w,
                   1.0f,
                   cheese_gradient_solid(cheese_color_lerp(
                       pal->surface, pal->on_surface, 0.12f)));

  cheese_rect_t new_rect = {(i32)pad, (i32)new_y, (u32)side_w, 34};
  b32 add =
      cheese_button(cheese, null, (cheese_semantics_t){.name = "new note"}, pad,
                    new_y, side_w, 34.0f, cheese_val_str("New note"), n->font,
                    can_new ? pal->surface_variant : pal->surface, pal->outline,
                    can_new ? pal->primary : pal->on_surface_variant);
  if (cheese_shortcut(cheese, "notes/new"))
    add = true;

  if (add && can_new) {
    notes_add(n, "", "");
    cheese->edit_id = 0;
    sel = (i32)n->count - 1;
  }

  cheese_tooltip(cheese, null, &n->new_tooltip, new_rect, "New note (Ctrl+N)",
                 n->font);

  cheese_splitter(cheese, null, &n->splitter,
                  (cheese_semantics_t){.name = "sidebar divider"},
                  CHEESE_SPLITTER_EW, sidebar, 0.0f, 8.0f, win_h,
                  cheese_val_state(n->sidebar), NOTES_SIDEBAR_MIN, sidebar_max);

  if (sel < 0 || (u32)sel >= n->count)
    sel = n->count > 0 ? 0 : -1;

  f32 ex = sidebar + 8.0f + 20.0f;
  f32 ew = win_w - ex - 20.0f;
  if (ew < 40.0f)
    ew = 40.0f;

  if (sel >= 0) {
    example_note_t *note = &n->notes[sel];

    cheese_style_t field = cheese_style_new();
    i32 size = cheese_state_get_i32(n->size);
    if (size < 0 || size > 2)
      size = 1;
    cheese_style_set_font_size(&field, notes_size_px[size]);
    cheese_style_set_text_line_height(cheese, &field, 1.35f);

    cheese_style_t quiet = cheese_style_new();
    cheese_style_set_bg_color(&quiet, pal->background);
    cheese_style_prop_set_u32(cheese, &quiet, cheese->core_props.border_width,
                              0);
    cheese_text_set_caret_color(cheese, &quiet, pal->primary);
    cheese_text_set_caret_width(cheese, &quiet, 2.0f);
    cheese_text_set_caret_style(cheese, &quiet, CHEESE_TEXT_CARET_BAR);
    cheese_text_set_caret_blink(cheese, &quiet, 0.75f);
    cheese_text_set_selection_color(
        cheese, &quiet,
        cheese_color_lerp(pal->background, pal->primary, 0.35f));
    cheese_style_class_register(cheese, "note-field", quiet);

    const f32 bar_w = 8.0f;
    const f32 bar_gap = 4.0f;
    cheese_style_t bar = cheese_style_new();
    cheese_style_set_corner_radius_uniform(&bar, bar_w * 0.5f);
    cheese_style_class_register(cheese, "note-bar", bar);

    i32 picked =
        cheese_dropdown(cheese, null, (cheese_semantics_t){.name = "font size"},
                        ex, 20.0f, 132.0f, 34.0f, cheese_val_state(n->size),
                        notes_size_names, 3, &n->size_state, n->font);
    if (picked != size) {
      cheese_state_set_i32(n->size, picked);
      size = picked;
      cheese_style_set_font_size(&field, notes_size_px[size]);
    }

    cheese_checkbox(cheese, null, (cheese_semantics_t){.name = "soft wrap"},
                    ex + 144.0f, 27.0f, cheese_val_state(n->wrap),
                    cheese_val_str("Soft wrap"), n->font);
    b32 wrap = cheese_state_get_b32(n->wrap);

    f32 line_h = cheese_text_line_height(cheese, &field, n->font);
    f32 title_h = line_h + 16.0f;
    y = 20.0f + 34.0f + 10.0f;

    cheese_push_style(cheese, field);

    cstr *title_key = arena_alloc(cheese->frame_arena, cstr, 32);
    snprintf(title_key, 32, "note-title-%d", sel);
    cstr *body_key = arena_alloc(cheese->frame_arena, cstr, 32);
    snprintf(body_key, 32, "note-body-%d", sel);

    cheese_text_input(
        cheese, "note-field",
        (cheese_semantics_t){.key = title_key, .name = "note title"}, ex, y, ew,
        title_h, cheese_val_state(note->title), &note->title_state,
        cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, n->font);
    y += title_h + 10.0f;

    f32 footer_h = 34.0f;
    f32 body_h = win_h - y - 20.0f - footer_h - 10.0f;
    if (body_h < 80.0f)
      body_h = 80.0f;

    cheese_text_input(
        cheese, "note-field",
        (cheese_semantics_t){.key = body_key, .name = "note body"}, ex, y, ew,
        body_h, cheese_val_state(note->body), &note->body_state,
        cheese_val_state(note->scroll),
        wrap ? CHEESE_TEXT_INPUT_WRAP : CHEESE_TEXT_INPUT_MULTILINE, n->font);

    if (note->body_state.content_h > note->body_state.viewport_h + 0.5f)
      cheese_scrollbar(cheese, "note-bar",
                       (cheese_semantics_t){.name = "body bar"},
                       ex + ew - bar_w - bar_gap, y + bar_gap, bar_w,
                       body_h - bar_gap * 2.0f, cheese_val_state(note->scroll),
                       note->body_state.viewport_h, note->body_state.content_h,
                       CHEESE_SCROLLBAR_VERTICAL);

    if (note->body_state.content_w > note->body_state.viewport_w + 0.5f)
      note->body_state.scroll_x = cheese_scrollbar(
          cheese, "note-bar", (cheese_semantics_t){.name = "body hbar"},
          ex + bar_gap, y + body_h - bar_w - bar_gap,
          ew - bar_w - bar_gap * 2.0f, bar_w,
          cheese_val_f32(note->body_state.scroll_x),
          note->body_state.viewport_w, note->body_state.content_w,
          CHEESE_SCROLLBAR_HORIZONTAL);

    cheese_pop_style(cheese);
    y += body_h + 10.0f;

    cheese_rect_t clear_rect = {(i32)ex, (i32)y, 96, (u32)footer_h};
    b32 clear =
        cheese_button(cheese, null, (cheese_semantics_t){.name = "clear"}, ex,
                      y, 96.0f, footer_h, cheese_val_str("Clear"), n->font,
                      pal->surface, pal->outline, pal->error);
    if (cheese_shortcut(cheese, "notes/clear"))
      clear = true;

    if (clear) {
      cheese_state_set_str(note->title, "");
      cheese_state_set_str(note->body, "");
    }

    cheese_tooltip(cheese, null, &n->clear_tooltip, clear_rect,
                   "Clear the note (Ctrl+Shift+X)", n->font);

    u32 words = 0, chars = 0;
    notes_counts(cheese_state_get_str(note->body), &words, &chars);

    cstr buf[64];
    snprintf(buf, sizeof(buf), "%u words   %u chars", words, chars);

    cheese_style_t small = cheese_style_new();
    cheese_style_set_font_size(&small, 14);
    string *count = string_from_cstr(cheese->frame_arena, buf);
    f32 count_w = cheese_text_measure(cheese, &small, n->font, count);
    f32 small_h = cheese_text_line_height(cheese, &small, n->font);

    cheese_push_style(cheese, small);
    cheese_draw_text(cheese, ex + ew - count_w,
                     y + (footer_h - small_h) * 0.5f + small_h * 0.75f, count,
                     n->font, pal->on_surface_variant, 1.0f);
    cheese_pop_style(cheese);
  }
}

void *notes_app_init(cheese_state_store_t *store, arena_t *persistent,
                     cheese_font_t *font) {
  example_notes_t *n = arena_alloc_zeroed(persistent, example_notes_t, 1);
  if (!n)
    return null;

  n->undo_arena = arena_new(MiB(2), KiB(64));

  cheese_font_add_face(
      font,
      string_from_cstr(persistent, "/run/current-system/sw/share/X11/fonts/"
                                   "MapleMono-CN-Bold.ttf"),
      700.0f, false);
  cheese_font_add_face(
      font,
      string_from_cstr(persistent, "/run/current-system/sw/share/X11/fonts/"
                                   "MapleMono-CN-Italic.ttf"),
      400.0f, true);
  notes_init(n, store, font);
  return n;
}

void notes_app_destroy(cheese_t *cheese, void *state) {
  (void)cheese;
  example_notes_t *n = (example_notes_t *)state;
  if (n && n->undo_arena)
    arena_free(n->undo_arena);
}

void notes_app_draw(cheese_t *cheese, void *state) {
  notes_draw(cheese, (example_notes_t *)state);
}
