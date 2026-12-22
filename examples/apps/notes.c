/***********************************/

#include <stdio.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese.h>

#include "notes.h"

/***********************************/

/** @brief The font-size presets the toolbar dropdown offers, in pixels. */
static const f32 notes_size_px[] = {16.0f, 20.0f, 26.0f};
/** @brief The labels of @ref notes_size_px, in the same order. */
static const cstr *notes_size_names[] = {"Small", "Normal", "Large"};
/** @brief Body scrollbar thickness, in logical pixels. */
static const f32 notes_bar_w = 8.0f;
/** @brief Body scrollbar inset from the field edges, in logical pixels. */
static const f32 notes_bar_gap = 4.0f;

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
 * @param row The list row context.
 * @param userdata The example_notes_t.
 */
static void notes_row(cheese_t *cheese, cheese_list_row_t *row,
                      void *userdata) {
  example_notes_t *n = (example_notes_t *)userdata;
  i32 index = row->index;
  if (index < 0 || (u32)index >= n->count)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  example_note_t *note = &n->notes[index];
  b32 selected = index == cheese_state_get_i32(n->selected);
  b32 hovered = row->widget->hovered;
  cheese_rect_t rect = row->rect;

  if (selected || hovered) {
    cheese_color_t bg =
        selected
            ? cheese_color_lerp(pal->surface, pal->primary_container, 0.55f)
            : cheese_color_lerp(pal->surface, pal->on_surface, 0.06f);
    cheese_corners_t round = {4.0f, 4.0f, 4.0f, 4.0f};
    cheese_draw_rect_solid(cheese, round, (f32)rect.x + 4.0f,
                           (f32)rect.y + 2.0f, (f32)rect.w - 8.0f,
                           (f32)rect.h - 4.0f, bg);
    if (selected)
      cheese_draw_rect_solid(cheese, round, (f32)rect.x + 4.0f,
                             (f32)rect.y + 2.0f, 2.0f, (f32)rect.h - 4.0f,
                             pal->primary);
  }

  const cstr *title = cheese_state_bind_str(note->title);
  if (!title || !*title)
    title = "Untitled";

  row->name = title;
  string_slice title_view = HTILS_STR_SLICE(title);
  cheese_push_clip(cheese, (f32)rect.x, (f32)rect.y, (f32)rect.w, (f32)rect.h);
  cheese_draw_text_box(cheese, &n->styles.row_text, (f32)rect.x + 10.0f,
                       (f32)rect.y, (f32)rect.w - 10.0f, (f32)rect.h,
                       &title_view, n->font,
                       selected ? pal->on_primary_container : pal->on_surface,
                       CHEESE_ALIGN_START, CHEESE_ALIGN_CENTER);
  cheese_pop_clip(cheese);
}

//
//
//

/**
 * @brief Build the notes style table and register its classes.
 * @details Refreshed each frame after the palette is resolved because the
 * heading, caption, rule and note-field styles carry props that allocate from
 * the current frame arena. The field slot follows the current font-size preset.
 *
 * @param cheese The active frame.
 * @param n The notes state whose table is filled.
 * @param pal The resolved palette.
 */
static void notes_styles_update(cheese_t *cheese, example_notes_t *n,
                                const cheese_theme_t *pal) {
  example_notes_styles_t *styles = &n->styles;

  styles->page = (cheese_style_t){.bg_color = pal->background};
  styles->side = (cheese_style_t){.bg_color = pal->surface};
  cheese_style_set_shadow_color(cheese, &styles->side, 0x40000000);
  cheese_style_set_shadow_blur(cheese, &styles->side, 12.0f);
  cheese_style_set_shadow_offset(cheese, &styles->side, 2.0f, 0.0f);
  styles->row_text = (cheese_style_t){.font_size = 16.0f};

  styles->heading = (cheese_style_t){.font_size = 20.0f};
  cheese_style_set_text_weight(cheese, &styles->heading, 700.0f);
  cheese_style_set_text_letter_spacing(cheese, &styles->heading, 1.5f);

  styles->caption = (cheese_style_t){.font_size = 12.0f};
  cheese_style_set_text_style(cheese, &styles->caption,
                              CHEESE_TEXT_STYLE_ITALIC);

  styles->rule = (cheese_style_t){0};
  cheese_style_set_text_decoration(cheese, &styles->rule,
                                   CHEESE_TEXT_DECORATION_UNDERLINE);

  i32 size = cheese_state_get_i32(n->size);
  if (size < 0 || size > 2)
    size = 1;
  styles->field = (cheese_style_t){0};
  cheese_style_set_font_size(&styles->field, notes_size_px[size]);
  cheese_style_set_text_line_height(cheese, &styles->field, 1.35f);

  styles->quiet = (cheese_style_t){.bg_color = pal->background};
  cheese_style_set_border_width(cheese, &styles->quiet, 0.0f);
  cheese_style_set_shadow_color(cheese, &styles->quiet, 0x55000000);
  cheese_style_set_shadow_blur(cheese, &styles->quiet, 6.0f);
  cheese_style_set_shadow_spread(cheese, &styles->quiet, 1.0f);
  cheese_style_set_shadow_offset(cheese, &styles->quiet, 0.0f, 2.0f);
  cheese_style_set_shadow_inset(cheese, &styles->quiet, true);
  cheese_text_set_caret_color(cheese, &styles->quiet, pal->primary);
  cheese_text_set_caret_width(cheese, &styles->quiet, 2.0f);
  cheese_text_set_caret_style(cheese, &styles->quiet, CHEESE_TEXT_CARET_BAR);
  cheese_text_set_caret_blink(cheese, &styles->quiet, 0.75f);
  cheese_text_set_caret_inset(cheese, &styles->quiet, 2.0f);
  cheese_text_set_caret_min_height(cheese, &styles->quiet, 10.0f);
  cheese_text_set_scroll_step(cheese, &styles->quiet,
                              notes_size_px[size] * 2.5f);
  cheese_text_set_undo_coalesce(cheese, &styles->quiet, 0.35f);
  cheese_text_set_placeholder_color(cheese, &styles->quiet,
                                    pal->on_surface_variant);
  cheese_text_set_selection_color(
      cheese, &styles->quiet,
      cheese_color_lerp(pal->background, pal->primary, 0.35f));
  cheese_style_class_register(cheese, NOTES_CLASS_FIELD, styles->quiet);

  styles->bar = (cheese_style_t){
      .corner_radius = cheese_style_radii_uniform(notes_bar_w * 0.5f)};
  cheese_scrollbar_set_thumb_color(cheese, &styles->bar, pal->primary);
  cheese_scrollbar_set_track_color(cheese, &styles->bar, pal->surface_variant);
  cheese_scrollbar_set_thumb_opacity(cheese, &styles->bar, 0.85f);
  cheese_scrollbar_set_track_opacity(cheese, &styles->bar, 0.5f);
  cheese_scrollbar_set_min_thumb(cheese, &styles->bar, 28.0f);
  cheese_scrollbar_set_line_step(cheese, &styles->bar, 28.0f);
  cheese_style_class_register(cheese, NOTES_CLASS_BAR, styles->bar);

  styles->list = (cheese_style_t){0};
  cheese_list_set_wheel_step(cheese, &styles->list, NOTES_LIST_ROW * 3.0f);
  cheese_style_class_register(cheese, NOTES_CLASS_LIST, styles->list);

  styles->dropdown = (cheese_style_t){0};
  cheese_dropdown_set_panel_pad(cheese, &styles->dropdown, 6.0f);
  cheese_dropdown_set_row_pad(cheese, &styles->dropdown, 5.0f);
  cheese_dropdown_set_panel_max_height(cheese, &styles->dropdown, 160.0f);
  cheese_style_class_register(cheese, NOTES_CLASS_DROPDOWN, styles->dropdown);

  styles->tip = (cheese_style_t){
      .bg_color = pal->surface_variant,
      .text_color = pal->on_surface,
      .corner_radius = cheese_style_radii_uniform(pal->radius_sm),
  };
  cheese_tooltip_set_delay(cheese, &styles->tip, 0.25f);
  cheese_tooltip_set_gap(cheese, &styles->tip, 10.0f);
  cheese_tooltip_set_pad(cheese, &styles->tip, 7.0f);
  cheese_tooltip_set_margin(cheese, &styles->tip, 8.0f);
  cheese_style_set_shadow_color(cheese, &styles->tip, 0x66000000);
  cheese_style_set_shadow_blur(cheese, &styles->tip, 8.0f);
  cheese_style_set_shadow_spread(cheese, &styles->tip, 1.0f);
  cheese_style_set_shadow_offset(cheese, &styles->tip, 0.0f, 3.0f);
  cheese_style_class_register(cheese, NOTES_CLASS_TIP, styles->tip);

  styles->small = (cheese_style_t){.font_size = 14.0f};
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
  notes_styles_update(cheese, n, pal);
  f32 win_w = cheese_window_width(cheese);
  f32 win_h = cheese_window_height(cheese);

  cheese_draw_bg(cheese, &n->styles.page, 0.0f, 0.0f, win_w, win_h,
                 pal->background, 0, 1.0f);

  cheese_shortcut_bind(cheese, "notes/new", CHEESE_KEY_N, CHEESE_MOD_CTRL);
  cheese_shortcut_bind(cheese, "notes/clear", CHEESE_KEY_X,
                       CHEESE_MOD_CTRL | CHEESE_MOD_SHIFT);

  i32 sel = cheese_state_bind_i32(n->selected);
  f32 sidebar_max =
      f32_clamp(win_w * 0.45f, NOTES_SIDEBAR_MIN, NOTES_SIDEBAR_MAX);
  f32 sidebar = f32_clamp(cheese_state_bind_f32(n->sidebar), NOTES_SIDEBAR_MIN,
                          sidebar_max);

  cheese_draw_bg(cheese, &n->styles.side, 0.0f, 0.0f, sidebar, win_h,
                 pal->surface, 0, 1.0f);
  cheese_draw_rect_solid(
      cheese, (cheese_corners_t){0}, sidebar - 1.0f, 0.0f, 1.0f, win_h,
      cheese_color_lerp(pal->surface, pal->on_surface, 0.12f));

  f32 pad = 14.0f;
  string_slice title = HTILS_STR_SLICE("Notes");
  cheese_text_geometry_t heading_geometry;
  f32 heading_h =
      cheese_draw_label_geometry(cheese, &n->styles.heading, pad, pad, &title,
                                 n->font, pal->on_surface, &heading_geometry);

  cheese_draw_text_decoration(
      cheese, &n->styles.rule, heading_geometry.x, heading_geometry.baseline,
      heading_geometry.width, heading_geometry.line_height,
      cheese_color_lerp(pal->on_surface, pal->background, 0.55f));

  cstr count_label[32];
  snprintf(count_label, sizeof(count_label), "%u %s", n->count,
           n->count == 1 ? "note" : "notes");

  string_slice count_view = HTILS_STR_SLICE(count_label);
  f32 caption_h =
      cheese_draw_label(cheese, &n->styles.caption, pad, pad + heading_h,
                        &count_view, n->font, pal->on_surface_variant);

  f32 y = pad + heading_h + caption_h + 12.0f;
  f32 side_w = sidebar - pad * 2.0f;
  b32 can_new = n->count < NOTES_MAX;

  f32 new_y = win_h - pad - 34.0f;
  f32 list_h = new_y - 10.0f - y;
  if (list_h > 0.0f) {
    i32 clicked = cheese_list(cheese, NOTES_CLASS_LIST,
                              (cheese_semantics_t){.name = "notes"}, pad, y,
                              side_w, list_h, cheese_val_state(n->list_scroll),
                              n->count, NOTES_LIST_ROW, notes_row, n);
    if (clicked >= 0) {
      cheese_state_set_i32(n->selected, clicked);
      cheese_edit_end(cheese);
      sel = clicked;
    }
  }

  cheese_draw_rect_solid(
      cheese, (cheese_corners_t){0}, pad, new_y - 10.0f, side_w, 1.0f,
      cheese_color_lerp(pal->surface, pal->on_surface, 0.12f));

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
    cheese_edit_end(cheese);
    sel = (i32)n->count - 1;
  }

  cheese_tooltip(cheese, NOTES_CLASS_TIP, &n->new_tooltip, new_rect,
                 "New note (Ctrl+N)", n->font);

  cheese_splitter(cheese, null, &n->splitter,
                  (cheese_semantics_t){.name = "sidebar divider"},
                  CHEESE_SPLITTER_EW, sidebar, 0.0f, 8.0f, win_h,
                  cheese_val_state(n->sidebar), NOTES_SIDEBAR_MIN, sidebar_max);

  if (sel < 0 || (u32)sel >= n->count)
    sel = n->count > 0 ? 0 : -1;

  f32 ex = sidebar + 8.0f + 20.0f;
  f32 ew = htils_max(40.0f, win_w - ex - 20.0f);

  if (sel >= 0) {
    example_note_t *note = &n->notes[sel];
    i32 size = cheese_state_get_i32(n->size);
    if (size < 0 || size > 2)
      size = 1;

    i32 picked = cheese_dropdown(
        cheese, NOTES_CLASS_DROPDOWN, (cheese_semantics_t){.name = "font size"},
        ex, 20.0f, 132.0f, 34.0f, cheese_val_state(n->size), notes_size_names,
        3, &n->size_state, n->font);
    if (picked != size) {
      cheese_state_set_i32(n->size, picked);
      size = picked;
      cheese_style_set_font_size(&n->styles.field, notes_size_px[size]);
    }

    cheese_checkbox(cheese, null, (cheese_semantics_t){.name = "soft wrap"},
                    ex + 144.0f, 27.0f, cheese_val_state(n->wrap),
                    cheese_val_str("Soft wrap"), n->font);
    b32 wrap = cheese_state_get_b32(n->wrap);
    f32 title_h =
        cheese_text_line_height(cheese, &n->styles.field, n->font) + 16.0f;
    y = 20.0f + 34.0f + 10.0f;

    cheese_push_style(cheese, n->styles.field);

    cstr *title_key = arena_alloc(cheese->frame_arena, cstr, 32);
    snprintf(title_key, 32, "note-title-%d", sel);
    cstr *body_key = arena_alloc(cheese->frame_arena, cstr, 32);
    snprintf(body_key, 32, "note-body-%d", sel);

    cheese_text_input(
        cheese, NOTES_CLASS_FIELD,
        (cheese_semantics_t){.key = title_key, .name = "note title"}, ex, y, ew,
        title_h, cheese_val_state(note->title), &note->title_state,
        cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, n->font);
    y += title_h + 10.0f;

    f32 footer_h = 34.0f;
    f32 body_h = htils_max(80.0f, win_h - y - 20.0f - footer_h - 10.0f);

    cheese_text_input(
        cheese, NOTES_CLASS_FIELD,
        (cheese_semantics_t){.key = body_key, .name = "note body"}, ex, y, ew,
        body_h, cheese_val_state(note->body), &note->body_state,
        cheese_val_state(note->scroll),
        wrap ? CHEESE_TEXT_INPUT_WRAP : CHEESE_TEXT_INPUT_MULTILINE, n->font);

    if (note->body_state.content_h > note->body_state.viewport_h + 0.5f)
      cheese_scrollbar(
          cheese, NOTES_CLASS_BAR, (cheese_semantics_t){.name = "body bar"},
          ex + ew - notes_bar_w - notes_bar_gap, y + notes_bar_gap, notes_bar_w,
          body_h - notes_bar_gap * 2.0f, cheese_val_state(note->scroll),
          note->body_state.viewport_h, note->body_state.content_h,
          CHEESE_SCROLLBAR_VERTICAL);

    if (note->body_state.content_w > note->body_state.viewport_w + 0.5f)
      note->body_state.scroll_x = cheese_scrollbar(
          cheese, NOTES_CLASS_BAR, (cheese_semantics_t){.name = "body hbar"},
          ex + notes_bar_gap, y + body_h - notes_bar_w - notes_bar_gap,
          ew - notes_bar_w - notes_bar_gap * 2.0f, notes_bar_w,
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

    cheese_tooltip(cheese, NOTES_CLASS_TIP, &n->clear_tooltip, clear_rect,
                   "Clear the note (Ctrl+Shift+X)", n->font);

    u32 words = 0, chars = 0;
    notes_counts(cheese_state_bind_str(note->body), &words, &chars);

    cstr buf[64];
    snprintf(buf, sizeof(buf), "%u words   %u chars", words, chars);

    string_slice count = HTILS_STR_SLICE(buf);
    cheese_draw_text_box(cheese, &n->styles.small, ex, y, ew, footer_h, &count,
                         n->font, pal->on_surface_variant, CHEESE_ALIGN_END,
                         CHEESE_ALIGN_CENTER);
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
