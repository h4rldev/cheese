#ifndef EXAMPLES_APPS_FILES_H
#define EXAMPLES_APPS_FILES_H

/**
 * @brief A small file browser, one example app among several.
 * @details Backend-neutral: a resizable sidebar lists the folders, and beside
 * it a breadcrumb header, a filter field and a scrollable table of the selected
 * folder's files (name, size, modified) sit above a right-click context menu
 * with Open, Rename and Delete. The tree is fixed and in memory; there is
 * deliberately no filesystem access, so this stays a UI demo.
 */

/***********************************/

#include <cheese.h>

/***********************************/

/** @brief The most files the demo tree holds. */
#define FILES_MAX 32
/** @brief The demo's folder count. */
#define FILES_FOLDERS 4
/** @brief Height of one list row, in logical pixels. */
#define FILES_LIST_ROW 34.0f
/** @brief Height of one two-line folder row, in logical pixels. */
#define FILES_FOLDER_ROW 52.0f
/** @brief Height of the folder list's section header, in logical pixels. */
#define FILES_FOLDER_HEADER 24.0f
/** @brief Narrowest the sidebar may be dragged. */
#define FILES_SIDEBAR_MIN 140.0f
/** @brief Widest the sidebar may be dragged. */
#define FILES_SIDEBAR_MAX 300.0f
/** @brief Width of the size column, in logical pixels. */
#define FILES_SIZE_W 84.0f
/** @brief Width of the modified column, in logical pixels. */
#define FILES_MOD_W 112.0f
/** @brief Style class of the filter and rename fields. */
#define FILES_CLASS_FIELD "files-field"
/** @brief Style class of the file scrollbar. */
#define FILES_CLASS_BAR "files-bar"
/** @brief Style class of the folder and file lists. */
#define FILES_CLASS_LIST "files-list"
/** @brief Style class of the context menu panel. */
#define FILES_CLASS_MENU "files-menu"

//
//
//

/** @brief One fake file: its bound name, size and age. */
typedef struct {
  cheese_state_t *name; /**< The file name, editable through Rename. */
  u32 size_kb;          /**< Size in kibibytes. */
  u32 days;             /**< Age in days; 0 is today. */
  i32 folder;           /**< Index of the owning folder. */
  b32 alive;            /**< False once deleted. */
} example_file_t;

//
//
//

/** @brief Named styles for the files app, refreshed once per frame. */
typedef struct {
  cheese_style_t page;         /**< Window background. */
  cheese_style_t side;         /**< Sidebar surface. */
  cheese_style_t heading;      /**< Sidebar heading. */
  cheese_style_t crumb;        /**< Folder path breadcrumb. */
  cheese_style_t caption;      /**< Counts and table headers. */
  cheese_style_t section;      /**< Folder list section header. */
  cheese_style_t small;        /**< Row metadata and footer text. */
  cheese_style_t file_name;    /**< File row name. */
  cheese_style_t folder_name;  /**< Folder row name. */
  cheese_style_t empty;        /**< Empty folder message. */
  cheese_style_t row_selected; /**< Selected row fill. */
  cheese_style_t row_hover;    /**< Hovered row fill. */
  cheese_style_t field;        /**< Filter and rename field class. */
  cheese_style_t bar;          /**< File scrollbar class. */
  cheese_style_t list;         /**< List wheel-step class. */
  cheese_style_t menu;         /**< Context menu panel class. */
} example_files_styles_t;

//
//
//

/** @brief Persistent browser state (caller-owned, one per example). */
typedef struct {
  cheese_font_t *font;             /**< The font the app draws with. */
  cheese_state_store_t *store;     /**< Owns the per-file name strings. */
  example_file_t files[FILES_MAX]; /**< The demo tree, folder by folder. */
  u32 count;                     /**< How many entries of @c files are used. */
  cheese_state_t *folder;        /**< Selected folder index. */
  cheese_state_t *selected;      /**< Highlighted file index. */
  cheese_state_t *filter;        /**< The filter field's text. */
  cheese_state_t *sidebar;       /**< Sidebar width, in logical pixels. */
  cheese_state_t *folder_scroll; /**< Folder list scroll offset. */
  f32 folder_offsets[FILES_FOLDERS + 2]; /**< Section header + folder rows. */
  cheese_state_t *list_scroll;           /**< File list scroll offset. */
  cheese_text_input_t filter_state; /**< Caret state of the filter field. */
  cheese_text_input_t rename_state; /**< Caret state of the rename field. */
  cheese_splitter_t splitter;       /**< Sidebar drag state. */
  cheese_context_menu_t menu;       /**< Right-click menu state. */
  i32 vis[FILES_MAX];               /**< File indices of this frame's rows. */
  u32 vis_count;                    /**< How many entries of @c vis are used. */
  i32 renaming;                     /**< File with an inline rename field. */
  b32 rename_focus; /**< Focus the inline rename field on its next draw. */
  cstr status[80];  /**< The last action, in the footer. */
  example_files_styles_t styles; /**< App-local style table. */
} example_files_t;

//
//
//

/**
 * @brief Initialise a file browser from the persistent arena.
 * @details Creates the shared state values and seeds the in-memory tree. Call
 * once per example, before the first frame.
 *
 * @param f The browser state to initialise.
 * @param store The example's state store.
 * @param font The loaded font the app draws with.
 *
 * @pre @c f, @c store and @c font must be non-null.
 */
void files_init(example_files_t *f, cheese_state_store_t *store,
                cheese_font_t *font);

//
//
//

/**
 * @brief Draw one browser frame.
 * @details Must run between `cheese_begin` and `cheese_end`. Applies the dark
 * palette when the backend applied none, then draws the folder sidebar, the
 * splitter, the breadcrumb and filter header, the file table with its
 * scrollbar, the footer, and the right-click menu.
 *
 * @param cheese The frame's cheese context.
 * @param f The browser state to draw.
 *
 * @pre @c cheese and @c f must be non-null, and a frame must be open.
 */
void files_draw(cheese_t *cheese, example_files_t *f);

//
//
//

/**
 * @brief App-seam wrapper: allocate and initialise a file browser.
 * @details Allocates the browser state zeroed from @c persistent and runs
 * @ref files_init, so the registry can own a state it does not know the type
 * of.
 *
 * @param store The example's state store.
 * @param persistent The persistent arena for the browser state.
 * @param font The loaded font the app draws with.
 *
 * @return The initialised browser state, or `null` when the allocation fails.
 */
void *files_app_init(cheese_state_store_t *store, arena_t *persistent,
                     cheese_font_t *font);

//
//
//

/**
 * @brief App-seam wrapper: draw a file browser from a type-erased state.
 * @details Casts @c state back to `example_files_t *` and calls
 * @ref files_draw.
 *
 * @param cheese The frame's cheese context.
 * @param state The browser state returned by @ref files_app_init.
 */
void files_app_draw(cheese_t *cheese, void *state);

#endif // !EXAMPLES_APPS_FILES_H
