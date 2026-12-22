/***********************************/

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese.h>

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
 * @brief Draw the selected or hovered fill behind a list row.
 * @details Shared by the file and folder lists so their row skin stays the
 * same; the left indicator is drawn only for the selected row.
 *
 * @param cheese The frame's cheese context.
 * @param f The example_files_t (its row styles and bundle).
 * @param pal The active palette.
 * @param x,y,w,h The row's screen rect.
 * @param selected True when the row is selected.
 * @param hovered True while the pointer is over the row.
 */
static void files_row_skin(cheese_t *cheese, example_files_t *f,
                           const cheese_theme_t *pal, f32 x, f32 y, f32 w,
                           f32 h, b32 selected, b32 hovered) {
  if (!selected && !hovered)
    return;

  const cheese_style_t *skin =
      selected ? &f->styles.row_selected : &f->styles.row_hover;
  cheese_corners_t round = cheese_style_get_corner_radii(skin);
  cheese_draw_rect_solid(cheese, round, x + 4.0f, y + 2.0f, w - 8.0f, h - 4.0f,
                         skin->bg_color);
  if (selected)
    cheese_draw_rect_solid(cheese, round, x + 4.0f, y + 2.0f, 2.0f, h - 4.0f,
                           pal->primary);
}

//
//
//

/**
 * @brief Draw one file row: name, size and modified columns.
 *
 * @param cheese The frame's cheese context.
 * @param row The list row context.
 * @param userdata The example_files_t.
 */
static void files_row(cheese_t *cheese, cheese_list_row_t *row,
                      void *userdata) {
  example_files_t *f = (example_files_t *)userdata;
  i32 index = row->index;
  if (index < 0 || (u32)index >= f->vis_count)
    return;

  i32 file_index = f->vis[index];
  example_file_t *file = &f->files[file_index];
  const cheese_theme_t *pal = cheese_theme_palette(cheese);

  b32 selected = file_index == cheese_state_get_i32(f->selected);
  b32 hovered = row->widget->hovered;

  cheese_rect_t rect = row->rect;
  const cstr *file_name = cheese_state_bind_str(file->name);
  if (!file_name)
    file_name = "";
  if (*file_name)
    row->name = file_name;

  f32 x = (f32)rect.x, y = (f32)rect.y, w = (f32)rect.w, h = (f32)rect.h;
  files_row_skin(cheese, f, pal, x, y, w, h, selected, hovered);

  f32 right = x + w;
  f32 size_x = right - FILES_MOD_W - FILES_SIZE_W;
  f32 mod_x = right - FILES_MOD_W;

  if (f->renaming == file_index) {
    cstr *key = arena_alloc(cheese->frame_arena, cstr, 32);
    snprintf(key, 32, "file-rename-%d", file_index);
    cheese_push_style(cheese, f->styles.file_name);
    cheese_text_input(cheese, FILES_CLASS_FIELD,
                      (cheese_semantics_t){.key = key, .name = "file name"},
                      x + 8.0f, y + 3.0f, size_x - x - 16.0f, h - 6.0f,
                      cheese_val_state(file->name), &f->rename_state,
                      cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, f->font);
    cheese_pop_style(cheese);
  } else {
    cheese_push_clip(cheese, x, y, size_x - x - 8.0f, h);
    string_slice name_view = HTILS_STR_SLICE(file_name);
    cheese_draw_text_box(cheese, &f->styles.file_name, x + 10.0f, y,
                         size_x - x - 18.0f, h, &name_view, f->font,
                         selected ? pal->on_primary_container : pal->on_surface,
                         CHEESE_ALIGN_START, CHEESE_ALIGN_CENTER);
    cheese_pop_clip(cheese);
  }

  cstr label[24];
  files_size_label(file->size_kb, label, sizeof(label));
  string_slice size_view = HTILS_STR_SLICE(label);
  cheese_draw_text_box(
      cheese, &f->styles.small, size_x, y, FILES_SIZE_W - 10.0f, h, &size_view,
      f->font, pal->on_surface_variant, CHEESE_ALIGN_END, CHEESE_ALIGN_CENTER);

  files_age_label(file->days, label, sizeof(label));
  string_slice age_view = HTILS_STR_SLICE(label);
  cheese_draw_text_box(cheese, &f->styles.small, mod_x, y, FILES_MOD_W - 10.0f,
                       h, &age_view, f->font, pal->on_surface_variant,
                       CHEESE_ALIGN_END, CHEESE_ALIGN_CENTER);
}

//
//
//

/**
 * @brief Draw one sidebar row: the section header or a folder and its count.
 *
 * @param cheese The frame's cheese context.
 * @param row The list row context: index 0 is the section header, else
 * 1 + folder.
 * @param userdata The example_files_t.
 */
static void files_folder_row(cheese_t *cheese, cheese_list_row_t *row,
                             void *userdata) {
  example_files_t *f = (example_files_t *)userdata;
  i32 index = row->index;
  if (index < 0 || index > FILES_FOLDERS)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  b32 hovered = row->widget->hovered;
  cheese_rect_t rect = row->rect;
  f32 x = (f32)rect.x, y = (f32)rect.y, w = (f32)rect.w, h = (f32)rect.h;

  if (index == 0) {
    row->name = "LOCAL";
    cheese_push_clip(cheese, x, y, w, h);
    string_slice local = HTILS_STR_SLICE("LOCAL");
    cheese_draw_text_box(cheese, &f->styles.section, x + 10.0f, y, w - 10.0f,
                         h - 6.0f, &local, f->font, pal->on_surface_variant,
                         CHEESE_ALIGN_START, CHEESE_ALIGN_END);
    cheese_pop_clip(cheese);
    return;
  }

  i32 folder_index = index - 1;
  row->name = files_folder_names[folder_index];
  b32 selected = folder_index == cheese_state_get_i32(f->folder);

  files_row_skin(cheese, f, pal, x, y, w, h, selected, hovered);

  u32 count = 0;
  for (u32 i = 0; i < f->count; i++)
    if (f->files[i].alive && f->files[i].folder == folder_index)
      count++;

  cstr label[16];
  snprintf(label, sizeof(label), "%u files", count);

  f32 line_h = cheese_text_line_height(cheese, &f->styles.folder_name, f->font);
  f32 caption_h = cheese_text_line_height(cheese, &f->styles.caption, f->font);

  f32 top = y + (h - (line_h + caption_h)) * 0.5f;
  cheese_color_t name_color =
      selected ? pal->on_primary_container : pal->on_surface;

  string_slice name_view = HTILS_STR_SLICE(files_folder_names[folder_index]);
  string_slice label_view = HTILS_STR_SLICE(label);

  cheese_push_clip(cheese, x, y, w, h);
  cheese_draw_text_box(cheese, &f->styles.folder_name, x + 10.0f, top,
                       w - 10.0f, line_h, &name_view, f->font, name_color,
                       CHEESE_ALIGN_START, CHEESE_ALIGN_START);
  cheese_draw_text_box(cheese, &f->styles.caption, x + 10.0f, top + line_h,
                       w - 10.0f, caption_h, &label_view, f->font,
                       pal->on_surface_variant, CHEESE_ALIGN_START,
                       CHEESE_ALIGN_START);
  cheese_pop_clip(cheese);
}

//
//
//

/**
 * @brief Build the files style table and row skin colors.
 * @details Refreshed each frame after the palette is resolved because the
 * section header carries a letter-spacing prop that allocates from the current
 * frame arena.
 *
 * @param cheese The active frame.
 * @param f The browser state whose table is filled.
 * @param pal The resolved palette.
 */
static void files_styles_update(cheese_t *cheese, example_files_t *f,
                                const cheese_theme_t *pal) {
  example_files_styles_t *styles = &f->styles;

  styles->page = (cheese_style_t){.bg_color = pal->background};
  styles->side = (cheese_style_t){.bg_color = pal->surface};
  cheese_style_set_shadow_color(cheese, &styles->side, 0x40000000);
  cheese_style_set_shadow_blur(cheese, &styles->side, 12.0f);
  cheese_style_set_shadow_offset(cheese, &styles->side, 2.0f, 0.0f);
  styles->heading = (cheese_style_t){.font_size = 20};
  styles->crumb = (cheese_style_t){.font_size = 18};
  styles->caption = (cheese_style_t){.font_size = 12};
  styles->section = (cheese_style_t){.font_size = 11};
  cheese_style_set_text_letter_spacing(cheese, &styles->section, 1.2f);
  styles->small = (cheese_style_t){.font_size = 13};
  styles->file_name = (cheese_style_t){.font_size = 15};
  styles->folder_name = (cheese_style_t){.font_size = 16};
  styles->empty = (cheese_style_t){.font_size = 15};
  styles->row_selected = (cheese_style_t){
      .bg_color =
          cheese_color_lerp(pal->surface, pal->primary_container, 0.55f),
      .corner_radius = cheese_style_radii_uniform(4.0f),
  };

  styles->row_hover = (cheese_style_t){
      .bg_color = cheese_color_lerp(pal->surface, pal->on_surface, 0.06f),
      .corner_radius = cheese_style_radii_uniform(4.0f),
  };

  styles->field = (cheese_style_t){
      .bg_color = pal->surface,
      .corner_radius = cheese_style_radii_uniform(6.0f),
  };

  cheese_style_set_border_color(cheese, &styles->field, pal->outline);
  cheese_style_set_border_width(cheese, &styles->field, 1.0f);
  cheese_style_set_shadow_color(cheese, &styles->field, 0x55000000);
  cheese_style_set_shadow_blur(cheese, &styles->field, 5.0f);
  cheese_style_set_shadow_spread(cheese, &styles->field, 1.0f);
  cheese_style_set_shadow_offset(cheese, &styles->field, 0.0f, 2.0f);
  cheese_text_set_caret_color(cheese, &styles->field, pal->primary);
  cheese_text_set_caret_width(cheese, &styles->field, 1.5f);
  cheese_text_set_placeholder_color(cheese, &styles->field,
                                    pal->on_surface_variant);
  cheese_style_class_register(cheese, FILES_CLASS_FIELD, styles->field);

  styles->bar = (cheese_style_t){0};
  cheese_scrollbar_set_thumb_color(cheese, &styles->bar, pal->primary);
  cheese_scrollbar_set_track_color(cheese, &styles->bar, pal->surface_variant);
  cheese_scrollbar_set_thumb_opacity(cheese, &styles->bar, 0.85f);
  cheese_scrollbar_set_track_opacity(cheese, &styles->bar, 0.5f);
  cheese_scrollbar_set_min_thumb(cheese, &styles->bar, 32.0f);
  cheese_scrollbar_set_line_step(cheese, &styles->bar, FILES_LIST_ROW);
  cheese_style_class_register(cheese, FILES_CLASS_BAR, styles->bar);

  styles->list = (cheese_style_t){0};
  cheese_list_set_wheel_step(cheese, &styles->list, FILES_LIST_ROW * 3.0f);
  cheese_style_class_register(cheese, FILES_CLASS_LIST, styles->list);

  styles->menu = (cheese_style_t){
      .bg_color = pal->surface,
      .corner_radius = cheese_style_radii_uniform(8.0f),
  };

  cheese_style_set_border_color(cheese, &styles->menu, pal->outline);
  cheese_style_set_border_width(cheese, &styles->menu, 1.0f);
  cheese_context_menu_set_pad(cheese, &styles->menu, 6.0f);
  cheese_context_menu_set_row_pad(cheese, &styles->menu, 6.0f);
  cheese_context_menu_set_min_width(cheese, &styles->menu, 148.0f);
  cheese_style_class_register(cheese, FILES_CLASS_MENU, styles->menu);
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
  files_styles_update(cheese, f, pal);
  f32 win_w = cheese_window_width(cheese);
  f32 win_h = cheese_window_height(cheese);

  cheese_draw_bg(cheese, &f->styles.page, 0.0f, 0.0f, win_w, win_h,
                 pal->background, 0, 1.0f);

  f32 sidebar_max =
      f32_clamp(win_w * 0.45f, FILES_SIDEBAR_MIN, FILES_SIDEBAR_MAX);
  f32 sidebar = f32_clamp(cheese_state_bind_f32(f->sidebar), FILES_SIDEBAR_MIN,
                          sidebar_max);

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
      cheese_focus_request(cheese, id);
      cheese_edit_request(cheese, id);
    }
  }

  cheese_draw_bg(cheese, &f->styles.side, 0.0f, 0.0f, sidebar, win_h,
                 f->styles.side.bg_color, 0, 1.0f);
  cheese_draw_rect_solid(
      cheese, (cheese_corners_t){0}, sidebar - 1.0f, 0.0f, 1.0f, win_h,
      cheese_color_lerp(pal->surface, pal->on_surface, 0.12f));

  f32 pad = 14.0f;
  string_slice heading_view = HTILS_STR_SLICE("Files");
  f32 heading_h = cheese_draw_label(cheese, &f->styles.heading, pad, pad,
                                    &heading_view, f->font, pal->on_surface);

  cstr folder_label[24];
  snprintf(folder_label, sizeof(folder_label), "%u folders", FILES_FOLDERS);

  string_slice folder_view = HTILS_STR_SLICE(folder_label);
  f32 caption_h =
      cheese_draw_label(cheese, &f->styles.caption, pad, pad + heading_h,
                        &folder_view, f->font, pal->on_surface_variant);

  f32 y = pad + heading_h + caption_h + 12.0f;
  f32 side_w = sidebar - pad * 2.0f;
  i32 clicked = cheese_list_variable(
      cheese, FILES_CLASS_LIST, (cheese_semantics_t){.name = "folders"}, pad, y,
      side_w, win_h - y - pad, cheese_val_state(f->folder_scroll),
      FILES_FOLDERS + 1, f->folder_offsets, files_folder_row, f);
  if (clicked > 0) {
    cheese_state_set_i32(f->folder, clicked - 1);
    cheese_edit_end(cheese);
    f->renaming = -1;
    folder = clicked - 1;
  }

  cheese_splitter(cheese, null, &f->splitter,
                  (cheese_semantics_t){.name = "sidebar divider"},
                  CHEESE_SPLITTER_EW, sidebar, 0.0f, 8.0f, win_h,
                  cheese_val_state(f->sidebar), FILES_SIDEBAR_MIN, sidebar_max);

  f32 ex = sidebar + 8.0f + 18.0f;
  f32 ew = htils_max(80.0f, win_w - ex - 18.0f);

  f32 filter_w = f32_clamp(ew * 0.4f, 220.0f, 320.0f);
  filter_w = htils_min(filter_w, ew * 0.6f);

  cstr path[64];
  snprintf(path, sizeof(path), "Home / %s", files_folder_names[folder]);

  string_slice path_view = HTILS_STR_SLICE(path);
  cheese_push_clip(cheese, ex, 0.0f, ew - filter_w - 12.0f, 52.0f);
  cheese_draw_label(cheese, &f->styles.crumb, ex, 18.0f, &path_view, f->font,
                    pal->on_surface);
  cheese_pop_clip(cheese);

  cheese_text_input(
      cheese, FILES_CLASS_FIELD,
      (cheese_semantics_t){.key = "files-filter", .name = "filter"},
      ex + ew - filter_w, 18.0f, filter_w, 34.0f, cheese_val_state(f->filter),
      &f->filter_state, cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, f->font);

  const cstr *filter_text = cheese_state_bind_str(f->filter);

  f->vis_count = 0;
  u32 folder_total = 0;
  for (u32 i = 0; i < f->count; i++) {
    example_file_t *file = &f->files[i];
    if (!file->alive || file->folder != folder)
      continue;

    folder_total++;
    if (!files_contains(cheese_state_bind_str(file->name), filter_text))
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
  f32 list_h = htils_max(60.0f, win_h - list_y - 16.0f - footer_h - 6.0f);

  f32 right = ex + table_w;
  f32 size_x = right - FILES_MOD_W - FILES_SIZE_W;
  f32 mod_x = right - FILES_MOD_W;

  f32 head_h = cheese_text_line_height(cheese, &f->styles.caption, f->font);

  string_slice name_head = HTILS_STR_SLICE("Name");
  string_slice size_head = HTILS_STR_SLICE("Size");
  string_slice mod_head = HTILS_STR_SLICE("Modified");

  cheese_draw_label(cheese, &f->styles.caption, ex + 10.0f, hy, &name_head,
                    f->font, pal->on_surface_variant);
  cheese_draw_text_box(cheese, &f->styles.caption, size_x, hy,
                       FILES_SIZE_W - 10.0f, head_h, &size_head, f->font,
                       pal->on_surface_variant, CHEESE_ALIGN_END,
                       CHEESE_ALIGN_START);
  cheese_draw_text_box(cheese, &f->styles.caption, mod_x, hy,
                       FILES_MOD_W - 10.0f, head_h, &mod_head, f->font,
                       pal->on_surface_variant, CHEESE_ALIGN_END,
                       CHEESE_ALIGN_START);

  f32 max_scroll = (f32)f->vis_count * FILES_LIST_ROW - list_h;
  max_scroll = htils_max(0.0f, max_scroll);

  if (cheese_state_bind_f32(f->list_scroll) > max_scroll)
    cheese_state_set_f32(f->list_scroll, max_scroll);

  if (f->renaming >= 0 && cheese_mouse_pressed(cheese, CHEESE_MOUSE_LEFT)) {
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
      const cstr *name = cheese_state_bind_str(f->files[f->renaming].name);
      snprintf(f->status, sizeof(f->status), "Renamed %s", name);

      f->renaming = -1;
      cheese_edit_end(cheese);
    }
  }

  if (f->vis_count == 0) {
    const cstr *text = folder_total == 0 ? "This folder is empty"
                                         : "No files match the filter";
    string_slice empty_view = HTILS_STR_SLICE(text);
    cheese_draw_text_box(cheese, &f->styles.empty, ex, list_y, table_w, list_h,
                         &empty_view, f->font, pal->on_surface_variant,
                         CHEESE_ALIGN_CENTER, CHEESE_ALIGN_CENTER);
  } else {
    if (f->menu.popup.open) {
      i32 row = files_row_at(f, list_y, list_h,
                             cheese_state_get_f32(f->list_scroll), f->menu.y);
      if (row >= 0 && f->vis[row] != cheese_state_get_i32(f->selected))
        cheese_state_set_i32(f->selected, f->vis[row]);
    }

    clicked = cheese_list(cheese, FILES_CLASS_LIST,
                          (cheese_semantics_t){.name = "files"}, ex, list_y,
                          table_w, list_h, cheese_val_state(f->list_scroll),
                          f->vis_count, FILES_LIST_ROW, files_row, f);
    if (clicked >= 0) {
      cheese_state_set_i32(f->selected, f->vis[clicked]);
      if (f->vis[clicked] != f->renaming)
        cheese_edit_end(cheese);
    }

    if ((f32)f->vis_count * FILES_LIST_ROW > list_h + 0.5f)
      cheese_scrollbar(
          cheese, FILES_CLASS_BAR, (cheese_semantics_t){.name = "file bar"},
          ex + table_w + 4.0f, list_y + 2.0f, 8.0f, list_h - 4.0f,
          cheese_val_state(f->list_scroll), list_h,
          (f32)f->vis_count * FILES_LIST_ROW, CHEESE_SCROLLBAR_VERTICAL);
  }

  i32 picked = cheese_context_menu(
      cheese, FILES_CLASS_MENU, &f->menu,
      cheese_rect_from_f32(cheese_rect_f(ex, list_y, table_w, list_h)),
      files_menu_items, 3, f->font);
  i32 row = picked >= 0
                ? files_row_at(f, list_y, list_h,
                               cheese_state_get_f32(f->list_scroll), f->menu.y)
                : -1;
  if (row >= 0) {
    i32 file_index = f->vis[row];
    example_file_t *file = &f->files[file_index];
    const cstr *name = cheese_state_bind_str(file->name);

    if (picked == 0)
      snprintf(f->status, sizeof(f->status), "Opened %s", name);
    else if (picked == 1) {
      f->renaming = file_index;
      f->rename_focus = true;
      f->rename_state = (cheese_text_input_t){0};
      cheese_edit_end(cheese);
      snprintf(f->status, sizeof(f->status),
               "Rename: type a name, Enter or click away to finish");
    } else if (picked == 2) {
      file->alive = false;
      f->renaming = -1;
      cheese_state_set_i32(f->selected, 0);
      snprintf(f->status, sizeof(f->status), "Deleted %s", name);
    }
  }

  f32 small_h = cheese_text_line_height(cheese, &f->styles.small, f->font);
  f32 foot_y = list_y + list_h + 6.0f;

  string_slice status_view = HTILS_STR_SLICE(f->status);
  cheese_draw_label(cheese, &f->styles.small, ex, foot_y, &status_view, f->font,
                    pal->on_surface_variant);

  cstr count_label[48];
  if (filter_text && *filter_text)
    snprintf(count_label, sizeof(count_label), "%u of %u files", f->vis_count,
             folder_total);
  else
    snprintf(count_label, sizeof(count_label), "%u files", folder_total);

  string_slice count_view = HTILS_STR_SLICE(count_label);
  cheese_draw_text_box(cheese, &f->styles.small, ex, foot_y, ew, small_h,
                       &count_view, f->font, pal->on_surface_variant,
                       CHEESE_ALIGN_END, CHEESE_ALIGN_START);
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
