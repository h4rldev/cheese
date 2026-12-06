/***********************************/

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "files.h"

/***********************************/

/** @brief How many folders the sidebar offers. */
#define FILES_FOLDERS 4
/** @brief Width the scrollbar and its gap reserve inside the table. */
#define FILES_BAR_RESERVE 16.0f

/** @brief The demo's folder names, in sidebar order. */
static const cstr *files_folder_names[FILES_FOLDERS] = {"Documents", "Pictures",
                                                        "Music", "Downloads"};

/** @brief The items of the right-click menu, in pick order. */
static const cstr *files_menu_items[] = {"Open", "Rename", "Delete"};

/** @brief One seed row of the fixed demo tree. */
typedef struct {
  const cstr *name; /**< The file name. */
  u32 size_kb;      /**< Size in kibibytes. */
  u32 days;         /**< Age in days. */
  u32 folder;       /**< Index into @ref files_folder_names. */
} files_seed_t;

/** @brief The fixed tree the browser shows. */
static const files_seed_t files_seed[] = {
    {"annual-report-2026.pdf", 1240, 1, 0},
    {"meeting-notes.md", 12, 0, 0},
    {"budget.csv", 88, 3, 0},
    {"contract-draft.odt", 340, 12, 0},
    {"todo.txt", 2, 0, 0},
    {"nyan-cat.png", 512, 5, 1},
    {"sunset.jpg", 2048, 8, 1},
    {"screenshot-2026-12-05.png", 780, 0, 1},
    {"avatar.png", 96, 40, 1},
    {"wallpaper-4k.jpg", 5200, 21, 1},
    {"cobalt-hours.flac", 41000, 2, 2},
    {"midnight-drive.mp3", 8200, 6, 2},
    {"playlist.m3u", 3, 6, 2},
    {"cover-art.jpg", 640, 30, 2},
    {"cheese-0.1.tar.gz", 1560, 1, 3},
    {"installer.sh", 4, 1, 3},
    {"fonts.zip", 22000, 9, 3},
    {"manual.pdf", 3400, 9, 3},
};

//
//
//

/**
 * @brief Case-insensitive substring test.
 *
 * @param name The haystack.
 * @param needle The needle; empty (or null) matches everything.
 *
 * @return True when @c needle occurs in @c name.
 */
static b32 files_contains(const cstr *name, const cstr *needle) {
  if (!needle || !*needle)
    return true;
  u64 len = strlen(needle);
  for (const cstr *p = name; *p; p++) {
    u64 i = 0;
    while (i < len && p[i] && tolower((u8)p[i]) == tolower((u8)needle[i]))
      i++;
    if (i == len)
      return true;
  }
  return false;
}

//
//
//

/**
 * @brief Format a size for the size column.
 *
 * @param kb The size in kibibytes.
 * @param out Receives the label.
 * @param size Capacity of @c out.
 */
static void files_size_label(u32 kb, cstr *out, u64 size) {
  if (kb >= 1024)
    snprintf(out, size, "%.1f MB", (f64)kb / 1024.0);
  else
    snprintf(out, size, "%u KB", kb);
}

//
//
//

/**
 * @brief Format an age for the modified column.
 *
 * @param days The age in days.
 * @param out Receives the label.
 * @param size Capacity of @c out.
 */
static void files_age_label(u32 days, cstr *out, u64 size) {
  if (days == 0)
    snprintf(out, size, "today");
  else if (days == 1)
    snprintf(out, size, "yesterday");
  else
    snprintf(out, size, "%u days ago", days);
}

//
//
//

/**
 * @brief Append one file to the demo tree.
 * @details Creates the file's name as a state string named `files/<index>/name`
 * on first use; the store copies the name, so the stack buffer is safe.
 *
 * @param f The browser state.
 * @param name The initial file name.
 * @param size_kb The size in kibibytes.
 * @param days The age in days.
 * @param folder The owning folder index.
 *
 * @pre @c f must be non-null and @ref files_init must have run.
 */
static void files_add(example_files_t *f, const cstr *name, u32 size_kb,
                      u32 days, u32 folder) {
  if (f->count >= FILES_MAX)
    return;

  example_file_t *file = &f->files[f->count];
  cstr key[48];

  snprintf(key, sizeof(key), "files/%u/name", f->count);
  file->name = cheese_state_str(f->store, key, name);
  file->size_kb = size_kb;
  file->days = days;
  file->folder = (i32)folder;
  file->alive = true;
  f->count++;
}

//
//
//

/**
 * @brief Map a pointer y inside the file list to a visible row.
 * @details Resolves the row from the context menu's stored open point, so the
 * acted-on row never depends on a draw-time hover that goes stale.
 *
 * @param f The example_files_t (its visible map).
 * @param list_y The list viewport's top edge.
 * @param list_h The list viewport's height.
 * @param scroll The list's clamped scroll offset.
 * @param y The pointer y to resolve.
 *
 * @return The visible row index, or -1 outside the viewport or the content.
 */
static i32 files_row_at(example_files_t *f, f32 list_y, f32 list_h, f32 scroll,
                        f32 y) {
  if (y < list_y || y >= list_y + list_h)
    return -1;

  f32 content_y = y - list_y + scroll;
  if (content_y < 0.0f)
    return -1;

  i32 row = (i32)(content_y / FILES_LIST_ROW);
  return row >= 0 && (u32)row < f->vis_count ? row : -1;
}

//
//
//

/**
 * @brief Draw one file row: name, size and modified columns.
 *
 * @param cheese The frame's cheese context.
 * @param index The visible row index.
 * @param row The row's screen rect.
 * @param hovered True while the pointer is over the row.
 * @param userdata The example_files_t.
 */
static void files_row(cheese_t *cheese, i32 index, cheese_rect_t row,
                      b32 hovered, void *userdata) {
  example_files_t *f = (example_files_t *)userdata;
  if (index < 0 || (u32)index >= f->vis_count)
    return;

  i32 file_index = f->vis[index];
  example_file_t *file = &f->files[file_index];
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  b32 selected = file_index == cheese_state_get_i32(f->selected);
  f32 x = (f32)row.x, y = (f32)row.y, w = (f32)row.w, h = (f32)row.h;

  if (selected || hovered) {
    cheese_color_t bg =
        selected
            ? cheese_color_lerp(pal->surface, pal->primary_container, 0.55f)
            : cheese_color_lerp(pal->surface, pal->on_surface, 0.06f);
    cheese_corners_t round = {4.0f, 4.0f, 4.0f, 4.0f};
    cheese_draw_rect(cheese, round, x + 4.0f, y + 2.0f, w - 8.0f, h - 4.0f,
                     cheese_gradient_solid(bg));
    if (selected)
      cheese_draw_rect(cheese, round, x + 4.0f, y + 2.0f, 2.0f, h - 4.0f,
                       cheese_gradient_solid(pal->primary));
  }

  f32 right = x + w;
  f32 size_x = right - FILES_MOD_W - FILES_SIZE_W;
  f32 mod_x = right - FILES_MOD_W;

  cheese_style_t small = cheese_style_new();
  cheese_style_set_font_size(&small, 13.0f);
  f32 small_h = cheese_text_line_height(cheese, &small, f->font);
  f32 small_base = y + (h - small_h) * 0.5f + small_h * 0.75f;

  cheese_style_t name_style = cheese_style_new();
  cheese_style_set_font_size(&name_style, 15.0f);
  f32 name_h = cheese_text_line_height(cheese, &name_style, f->font);

  if (f->renaming == file_index) {
    cstr *key = arena_alloc(cheese->frame_arena, cstr, 32);
    snprintf(key, 32, "file-rename-%d", file_index);
    cheese_push_style(cheese, name_style);
    cheese_text_input(cheese, null,
                      (cheese_semantics_t){.key = key, .name = "file name"},
                      x + 8.0f, y + 3.0f, size_x - x - 16.0f, h - 6.0f,
                      cheese_val_state(file->name), &f->rename_state,
                      cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, f->font);
    cheese_pop_style(cheese);
  } else {
    cheese_push_clip(cheese, x, y, size_x - x - 8.0f, h);
    cheese_push_style(cheese, name_style);
    cheese_draw_text(
        cheese, x + 10.0f, y + (h - name_h) * 0.5f + name_h * 0.75f,
        string_from_cstr(cheese->frame_arena, cheese_state_get_str(file->name)),
        f->font, selected ? pal->on_primary_container : pal->on_surface, 1.0f);
    cheese_pop_style(cheese);
    cheese_pop_clip(cheese);
  }

  cstr label[24];

  files_size_label(file->size_kb, label, sizeof(label));
  string *size_text = string_from_cstr(cheese->frame_arena, label);
  f32 size_w = cheese_text_measure(cheese, &small, f->font, size_text);

  files_age_label(file->days, label, sizeof(label));
  string *age_text = string_from_cstr(cheese->frame_arena, label);
  f32 age_w = cheese_text_measure(cheese, &small, f->font, age_text);

  cheese_push_style(cheese, small);
  cheese_draw_text(cheese, size_x + FILES_SIZE_W - 10.0f - size_w, small_base,
                   size_text, f->font, pal->on_surface_variant, 1.0f);
  cheese_draw_text(cheese, mod_x + FILES_MOD_W - 10.0f - age_w, small_base,
                   age_text, f->font, pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
}

//
//
//

/**
 * @brief Draw one sidebar row: the section header or a folder and its count.
 *
 * @param cheese The frame's cheese context.
 * @param index The row index: 0 is the section header, else 1 + folder.
 * @param row The row's screen rect.
 * @param hovered True while the pointer is over the row.
 * @param userdata The example_files_t.
 */
static void files_folder_row(cheese_t *cheese, i32 index, cheese_rect_t row,
                             b32 hovered, void *userdata) {
  example_files_t *f = (example_files_t *)userdata;
  if (index < 0 || index > FILES_FOLDERS)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 x = (f32)row.x, y = (f32)row.y, w = (f32)row.w, h = (f32)row.h;

  if (index == 0) {
    cheese_style_t header = cheese_style_new();
    cheese_style_set_font_size(&header, 11.0f);
    cheese_style_set_text_letter_spacing(cheese, &header, 1.2f);
    f32 header_h = cheese_text_line_height(cheese, &header, f->font);
    cheese_push_clip(cheese, x, y, w, h);
    cheese_push_style(cheese, header);
    cheese_draw_text(cheese, x + 10.0f, y + h - header_h * 0.6f,
                     string_from_cstr(cheese->frame_arena, "LOCAL"), f->font,
                     pal->on_surface_variant, 1.0f);
    cheese_pop_style(cheese);
    cheese_pop_clip(cheese);
    return;
  }

  i32 folder_index = index - 1;
  b32 selected = folder_index == cheese_state_get_i32(f->folder);

  if (selected || hovered) {
    cheese_color_t bg =
        selected
            ? cheese_color_lerp(pal->surface, pal->primary_container, 0.55f)
            : cheese_color_lerp(pal->surface, pal->on_surface, 0.06f);
    cheese_corners_t round = {4.0f, 4.0f, 4.0f, 4.0f};
    cheese_draw_rect(cheese, round, x + 4.0f, y + 2.0f, w - 8.0f, h - 4.0f,
                     cheese_gradient_solid(bg));
    if (selected)
      cheese_draw_rect(cheese, round, x + 4.0f, y + 2.0f, 2.0f, h - 4.0f,
                       cheese_gradient_solid(pal->primary));
  }

  u32 count = 0;
  for (u32 i = 0; i < f->count; i++)
    if (f->files[i].alive && f->files[i].folder == folder_index)
      count++;

  cstr label[16];
  snprintf(label, sizeof(label), "%u files", count);

  cheese_style_t text = cheese_style_new();
  cheese_style_set_font_size(&text, 16.0f);
  f32 line_h = cheese_text_line_height(cheese, &text, f->font);

  cheese_style_t caption = cheese_style_new();
  cheese_style_set_font_size(&caption, 12.0f);
  f32 caption_h = cheese_text_line_height(cheese, &caption, f->font);

  f32 top = y + (h - (line_h + caption_h)) * 0.5f;
  cheese_color_t name_color =
      selected ? pal->on_primary_container : pal->on_surface;

  cheese_push_clip(cheese, x, y, w, h);
  cheese_push_style(cheese, text);
  cheese_draw_text(
      cheese, x + 10.0f, top + line_h * 0.75f,
      string_from_cstr(cheese->frame_arena, files_folder_names[folder_index]),
      f->font, name_color, 1.0f);
  cheese_pop_style(cheese);
  cheese_push_style(cheese, caption);
  cheese_draw_text(cheese, x + 10.0f, top + line_h + caption_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, label), f->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
  cheese_pop_clip(cheese);
}

//
//
//

void files_init(example_files_t *f, cheese_state_store_t *store,
                cheese_font_t *font) {
  f->store = store;
  f->font = font;
  f->folder = cheese_state_i32(store, "files/folder", 0);
  f->selected = cheese_state_i32(store, "files/selected", 0);
  f->filter = cheese_state_str(store, "files/filter", "");
  f->sidebar = cheese_state_f32(store, "files/sidebar", 220.0f);
  f->folder_scroll = cheese_state_f32(store, "files/folder/scroll", 0.0f);
  f->list_scroll = cheese_state_f32(store, "files/list/scroll", 0.0f);
  f->renaming = -1;
  f->filter_state.placeholder = "Filter files...";
  snprintf(f->status, sizeof(f->status), "Right-click a file for actions");

  f->folder_offsets[0] = 0.0f;
  for (u32 i = 0; i <= FILES_FOLDERS; i++)
    f->folder_offsets[i + 1] = FILES_FOLDER_HEADER + (f32)i * FILES_FOLDER_ROW;

  for (u32 i = 0; i < (u32)(sizeof(files_seed) / sizeof(files_seed[0])); i++)
    files_add(f, files_seed[i].name, files_seed[i].size_kb, files_seed[i].days,
              files_seed[i].folder);
}

void files_draw(cheese_t *cheese, example_files_t *f) {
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

  f32 sidebar = cheese_state_bind_f32(f->sidebar);
  f32 sidebar_max = win_w * 0.45f;
  if (sidebar_max < FILES_SIDEBAR_MIN)
    sidebar_max = FILES_SIDEBAR_MIN;
  if (sidebar_max > FILES_SIDEBAR_MAX)
    sidebar_max = FILES_SIDEBAR_MAX;
  if (sidebar < FILES_SIDEBAR_MIN)
    sidebar = FILES_SIDEBAR_MIN;
  if (sidebar > sidebar_max)
    sidebar = sidebar_max;

  i32 folder = cheese_state_bind_i32(f->folder);
  cheese_state_bind_i32(f->selected);
  if (folder < 0 || folder >= FILES_FOLDERS)
    folder = 0;

  if (f->rename_focus) {
    f->rename_focus = false;
    if (f->renaming >= 0) {
      cstr key[32];
      snprintf(key, sizeof(key), "file-rename-%d", f->renaming);
      u64 id = cheese_semantics_peek_id(
          cheese, (cheese_semantics_t){.key = key}, CHEESE_ROLE_TEXT_INPUT);
      cheese->focus_id = id;
      cheese->edit_id = id;
    }
  }

  cheese_style_t side = cheese_style_new();
  cheese_style_set_bg_color(&side, pal->surface);
  cheese_draw_bg(cheese, &side, 0.0f, 0.0f, sidebar, win_h, pal->surface, 0,
                 1.0f);
  cheese_draw_rect(cheese, (cheese_corners_t){0}, sidebar - 1.0f, 0.0f, 1.0f,
                   win_h,
                   cheese_gradient_solid(cheese_color_lerp(
                       pal->surface, pal->on_surface, 0.12f)));

  f32 pad = 14.0f;
  cheese_style_t heading = cheese_style_new();
  cheese_style_set_font_size(&heading, 20);
  f32 heading_h = cheese_text_line_height(cheese, &heading, f->font);

  cheese_push_style(cheese, heading);
  cheese_draw_text(cheese, pad, pad + heading_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, "Files"), f->font,
                   pal->on_surface, 1.0f);
  cheese_pop_style(cheese);

  cstr folder_label[24];
  snprintf(folder_label, sizeof(folder_label), "%u folders", FILES_FOLDERS);

  cheese_style_t caption = cheese_style_new();
  cheese_style_set_font_size(&caption, 12);
  f32 caption_h = cheese_text_line_height(cheese, &caption, f->font);

  cheese_push_style(cheese, caption);
  cheese_draw_text(cheese, pad, pad + heading_h + caption_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, folder_label), f->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);

  f32 y = pad + heading_h + caption_h + 12.0f;
  f32 side_w = sidebar - pad * 2.0f;

  i32 clicked = cheese_list_variable(
      cheese, null, (cheese_semantics_t){.name = "folders"}, pad, y, side_w,
      win_h - y - pad, cheese_val_state(f->folder_scroll), FILES_FOLDERS + 1,
      f->folder_offsets, files_folder_row, f);
  if (clicked > 0) {
    cheese_state_set_i32(f->folder, clicked - 1);
    cheese->edit_id = 0;
    f->renaming = -1;
    folder = clicked - 1;
  }

  cheese_splitter(cheese, null, &f->splitter,
                  (cheese_semantics_t){.name = "sidebar divider"},
                  CHEESE_SPLITTER_EW, sidebar, 0.0f, 8.0f, win_h,
                  cheese_val_state(f->sidebar), FILES_SIDEBAR_MIN, sidebar_max);

  f32 ex = sidebar + 8.0f + 18.0f;
  f32 ew = win_w - ex - 18.0f;
  if (ew < 80.0f)
    ew = 80.0f;

  f32 filter_w = ew * 0.4f;
  if (filter_w < 220.0f)
    filter_w = 220.0f;
  if (filter_w > 320.0f)
    filter_w = 320.0f;
  if (filter_w > ew * 0.6f)
    filter_w = ew * 0.6f;

  cheese_style_t crumb = cheese_style_new();
  cheese_style_set_font_size(&crumb, 18);
  f32 crumb_h = cheese_text_line_height(cheese, &crumb, f->font);

  cstr path[64];
  snprintf(path, sizeof(path), "Home / %s", files_folder_names[folder]);

  cheese_push_clip(cheese, ex, 0.0f, ew - filter_w - 12.0f, 52.0f);
  cheese_push_style(cheese, crumb);
  cheese_draw_text(cheese, ex, 18.0f + crumb_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, path), f->font,
                   pal->on_surface, 1.0f);
  cheese_pop_style(cheese);
  cheese_pop_clip(cheese);

  cheese_text_input(
      cheese, null,
      (cheese_semantics_t){.key = "files-filter", .name = "filter"},
      ex + ew - filter_w, 18.0f, filter_w, 34.0f, cheese_val_state(f->filter),
      &f->filter_state, cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, f->font);

  const cstr *filter_text = cheese_state_get_str(f->filter);

  f->vis_count = 0;
  u32 folder_total = 0;
  for (u32 i = 0; i < f->count; i++) {
    example_file_t *file = &f->files[i];
    if (!file->alive || file->folder != folder)
      continue;
    folder_total++;
    if (!files_contains(cheese_state_get_str(file->name), filter_text))
      continue;
    f->vis[f->vis_count++] = (i32)i;
  }

  if (f->renaming >= 0) {
    b32 found = false;
    for (u32 i = 0; i < f->vis_count; i++)
      if (f->vis[i] == f->renaming)
        found = true;
    if (!found)
      f->renaming = -1;
  }

  if (f->renaming >= 0 && (cheese_key_pressed(cheese, CHEESE_KEY_ENTER) ||
                           cheese_key_pressed(cheese, CHEESE_KEY_ESCAPE))) {
    b32 done = cheese_key_pressed(cheese, CHEESE_KEY_ENTER);
    f->renaming = -1;
    snprintf(f->status, sizeof(f->status), "%s",
             done ? "Renamed" : "Rename closed");
  }

  f32 hy = 62.0f;
  f32 table_w = ew - FILES_BAR_RESERVE;
  f32 list_y = hy + 22.0f;
  f32 footer_h = 22.0f;
  f32 list_h = win_h - list_y - 16.0f - footer_h - 6.0f;
  if (list_h < 60.0f)
    list_h = 60.0f;

  f32 right = ex + table_w;
  f32 size_x = right - FILES_MOD_W - FILES_SIZE_W;
  f32 mod_x = right - FILES_MOD_W;

  cheese_style_t head = cheese_style_new();
  cheese_style_set_font_size(&head, 12);
  f32 head_h = cheese_text_line_height(cheese, &head, f->font);

  string *size_head = string_from_cstr(cheese->frame_arena, "Size");
  f32 size_head_w = cheese_text_measure(cheese, &head, f->font, size_head);
  string *mod_head = string_from_cstr(cheese->frame_arena, "Modified");
  f32 mod_head_w = cheese_text_measure(cheese, &head, f->font, mod_head);

  cheese_push_style(cheese, head);
  f32 head_base = hy + head_h * 0.75f;
  cheese_draw_text(cheese, ex + 10.0f, head_base,
                   string_from_cstr(cheese->frame_arena, "Name"), f->font,
                   pal->on_surface_variant, 1.0f);
  cheese_draw_text(cheese, size_x + FILES_SIZE_W - 10.0f - size_head_w,
                   head_base, size_head, f->font, pal->on_surface_variant,
                   1.0f);
  cheese_draw_text(cheese, mod_x + FILES_MOD_W - 10.0f - mod_head_w, head_base,
                   mod_head, f->font, pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);

  f32 max_scroll = (f32)f->vis_count * FILES_LIST_ROW - list_h;
  if (max_scroll < 0.0f)
    max_scroll = 0.0f;
  if (cheese_state_bind_f32(f->list_scroll) > max_scroll)
    cheese_state_set_f32(f->list_scroll, max_scroll);

  if (f->renaming >= 0 &&
      ((cheese->mouse_buttons & ~cheese->mouse_prev_buttons) &
       CHEESE_MOUSE_LEFT)) {
    f32 mx, my;
    cheese_mouse_local(cheese, &mx, &my);

    i32 rename_row = -1;
    for (u32 i = 0; i < f->vis_count; i++)
      if (f->vis[i] == f->renaming)
        rename_row = (i32)i;

    b32 inside = false;
    if (rename_row >= 0) {
      f32 rx = ex + 8.0f;
      f32 ry = list_y + (f32)rename_row * FILES_LIST_ROW -
               cheese_state_get_f32(f->list_scroll) + 3.0f;
      f32 rw = table_w - FILES_SIZE_W - FILES_MOD_W - 16.0f;
      inside = mx >= rx && mx <= rx + rw && my >= ry &&
               my <= ry + FILES_LIST_ROW - 6.0f;
    }

    if (!inside) {
      const cstr *name = cheese_state_get_str(f->files[f->renaming].name);
      snprintf(f->status, sizeof(f->status), "Renamed %s", name);
      f->renaming = -1;
      cheese->edit_id = 0;
    }
  }

  if (f->vis_count == 0) {
    cheese_style_t empty = cheese_style_new();
    cheese_style_set_font_size(&empty, 15);
    f32 empty_h = cheese_text_line_height(cheese, &empty, f->font);
    const cstr *text = folder_total == 0 ? "This folder is empty"
                                         : "No files match the filter";
    string *empty_text = string_from_cstr(cheese->frame_arena, text);
    f32 empty_w = cheese_text_measure(cheese, &empty, f->font, empty_text);
    cheese_push_style(cheese, empty);
    cheese_draw_text(cheese, ex + (table_w - empty_w) * 0.5f,
                     list_y + (list_h - empty_h) * 0.5f + empty_h * 0.75f,
                     empty_text, f->font, pal->on_surface_variant, 1.0f);
    cheese_pop_style(cheese);
  } else {
    if (f->menu.popup.open) {
      i32 row = files_row_at(f, list_y, list_h,
                             cheese_state_get_f32(f->list_scroll), f->menu.y);
      if (row >= 0 && f->vis[row] != cheese_state_get_i32(f->selected))
        cheese_state_set_i32(f->selected, f->vis[row]);
    }

    clicked =
        cheese_list(cheese, null, (cheese_semantics_t){.name = "files"}, ex,
                    list_y, table_w, list_h, cheese_val_state(f->list_scroll),
                    f->vis_count, FILES_LIST_ROW, files_row, f);
    if (clicked >= 0) {
      cheese_state_set_i32(f->selected, f->vis[clicked]);
      if (f->vis[clicked] != f->renaming)
        cheese->edit_id = 0;
    }

    if ((f32)f->vis_count * FILES_LIST_ROW > list_h + 0.5f)
      cheese_scrollbar(cheese, null, (cheese_semantics_t){.name = "file bar"},
                       ex + table_w + 4.0f, list_y + 2.0f, 8.0f, list_h - 4.0f,
                       cheese_val_state(f->list_scroll), list_h,
                       (f32)f->vis_count * FILES_LIST_ROW,
                       CHEESE_SCROLLBAR_VERTICAL);
  }

  i32 picked = cheese_context_menu(
      cheese, null, &f->menu,
      (cheese_rect_t){(i32)ex, (i32)list_y, (u32)table_w, (u32)list_h},
      files_menu_items, 3, f->font);
  i32 row = picked >= 0
                ? files_row_at(f, list_y, list_h,
                               cheese_state_get_f32(f->list_scroll), f->menu.y)
                : -1;
  if (row >= 0) {
    i32 file_index = f->vis[row];
    example_file_t *file = &f->files[file_index];
    const cstr *name = cheese_state_get_str(file->name);

    if (picked == 0) {
      snprintf(f->status, sizeof(f->status), "Opened %s", name);
    } else if (picked == 1) {
      f->renaming = file_index;
      f->rename_focus = true;
      f->rename_state = (cheese_text_input_t){0};
      cheese->edit_id = 0;
      snprintf(f->status, sizeof(f->status),
               "Rename: type a name, Enter or click away to finish");
    } else if (picked == 2) {
      file->alive = false;
      f->renaming = -1;
      cheese_state_set_i32(f->selected, 0);
      snprintf(f->status, sizeof(f->status), "Deleted %s", name);
    }
  }

  cheese_style_t small = cheese_style_new();
  cheese_style_set_font_size(&small, 13);
  f32 small_h = cheese_text_line_height(cheese, &small, f->font);
  f32 foot_base = list_y + list_h + 6.0f + small_h * 0.75f;

  cheese_push_style(cheese, small);
  cheese_draw_text(cheese, ex, foot_base,
                   string_from_cstr(cheese->frame_arena, f->status), f->font,
                   pal->on_surface_variant, 1.0f);

  cstr count_label[48];
  if (filter_text && *filter_text)
    snprintf(count_label, sizeof(count_label), "%u of %u files", f->vis_count,
             folder_total);
  else
    snprintf(count_label, sizeof(count_label), "%u files", folder_total);
  string *count_text = string_from_cstr(cheese->frame_arena, count_label);
  f32 count_w = cheese_text_measure(cheese, &small, f->font, count_text);
  cheese_draw_text(cheese, ex + ew - count_w, foot_base, count_text, f->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
}

void *files_app_init(cheese_state_store_t *store, arena_t *persistent,
                     cheese_font_t *font) {
  example_files_t *f = arena_alloc_zeroed(persistent, example_files_t, 1);
  if (!f)
    return null;

  files_init(f, store, font);
  return f;
}

void files_app_draw(cheese_t *cheese, void *state) {
  files_draw(cheese, (example_files_t *)state);
}
