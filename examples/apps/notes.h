#ifndef EXAMPLES_APPS_NOTES_H
#define EXAMPLES_APPS_NOTES_H

/**
 * @brief A small multi-note editor, one example app among several.
 * @details Backend-neutral: a resizable sidebar lists the notes, and the
 * editor beside it edits the selected one: a wrapping body, a single-line
 * title, a font-size dropdown, a soft-wrap toggle, a scrollbar, a live
 * word/character count, and a Clear button. Notes live in state strings only;
 * there is deliberately no file I/O, so this stays a UI demo.
 */

/***********************************/

#include <cheese.h>

/***********************************/

/** @brief The most notes the sidebar can hold. */
#define NOTES_MAX 8
/** @brief Sidebar height of one note row, in logical pixels. */
#define NOTES_LIST_ROW 38.0f
/** @brief Narrowest the sidebar may be dragged. */
#define NOTES_SIDEBAR_MIN 120.0f
/** @brief Widest the sidebar may be dragged. */
#define NOTES_SIDEBAR_MAX 320.0f
/** @brief Style class of the note text fields. */
#define NOTES_CLASS_FIELD "note-field"
/** @brief Style class of the body scrollbars. */
#define NOTES_CLASS_BAR "note-bar"
/** @brief Style class of the sidebar note list. */
#define NOTES_CLASS_LIST "note-list"
/** @brief Style class of the font-size dropdown. */
#define NOTES_CLASS_DROPDOWN "note-dropdown"
/** @brief Style class of the tooltip surface. */
#define NOTES_CLASS_TIP "note-tip"

//
//
//

/** @brief One note's bound strings and editing state. */
typedef struct {
  cheese_state_t *title;  /**< The single-line title. */
  cheese_state_t *body;   /**< The body, wrapped or multiline. */
  cheese_state_t *scroll; /**< Body vertical scroll offset, in pixels. */
  cheese_text_input_t title_state; /**< Caret/selection state of the title. */
  cheese_text_input_t body_state;  /**< Caret/selection state of the body. */
} example_note_t;

//
//
//

/** @brief Named styles for the notes app, refreshed once per frame. */
typedef struct {
  cheese_style_t page;     /**< Window background. */
  cheese_style_t side;     /**< Sidebar surface. */
  cheese_style_t row_text; /**< Note row title. */
  cheese_style_t heading;  /**< Sidebar heading. */
  cheese_style_t caption;  /**< Note count caption. */
  cheese_style_t rule;     /**< Heading underline rule. */
  cheese_style_t field;    /**< Note text field metrics. */
  cheese_style_t quiet;    /**< Note field class. */
  cheese_style_t bar;      /**< Scrollbar class. */
  cheese_style_t list;     /**< Sidebar list class. */
  cheese_style_t dropdown; /**< Font-size dropdown class. */
  cheese_style_t tip;      /**< Tooltip surface class. */
  cheese_style_t small;    /**< Word and character count. */
} example_notes_styles_t;

//
//
//

/** @brief Persistent notes state (caller-owned, one per example). */
typedef struct {
  cheese_font_t *font;         /**< The loaded font the app draws with. */
  cheese_state_store_t *store; /**< Owns the per-note state strings. */
  arena_t *undo_arena; /**< Shared snapshot storage for every note's undo. */
  example_note_t notes[NOTES_MAX]; /**< The notes, in sidebar order. */
  u32 count;                      /**< How many entries of @c notes are used. */
  cheese_state_t *selected;       /**< Index of the edited note. */
  cheese_state_t *sidebar;        /**< Sidebar width, in logical pixels. */
  cheese_state_t *list_scroll;    /**< Sidebar list scroll offset. */
  cheese_state_t *size;           /**< Font-size preset index. */
  cheese_state_t *wrap;           /**< Soft-wrap toggle. */
  cheese_splitter_t splitter;     /**< Sidebar drag state. */
  cheese_popup_t size_state;      /**< Dropdown popup state. */
  cheese_tooltip_t clear_tooltip; /**< Clear button tooltip. */
  cheese_tooltip_t new_tooltip;   /**< New note button tooltip. */
  example_notes_styles_t styles;  /**< App-local style table. */
} example_notes_t;

//
//
//

/**
 * @brief Initialise a note editor from the persistent arena.
 * @details Creates the shared state values and seeds the example notes.
 * Call once per example, before the first frame.
 *
 * @param n The notes state to initialise.
 * @param store The example's state store.
 * @param font The loaded font the app draws with.
 *
 * @pre @c n, @c store and @c font must be non-null.
 */
void notes_init(example_notes_t *n, cheese_state_store_t *store,
                cheese_font_t *font);

//
//
//

/**
 * @brief Draw one notes frame.
 * @details Must run between `cheese_begin` and `cheese_end`. Applies the dark
 * palette when the backend applied none, then draws the sidebar (heading, New
 * note button, note list), the splitter, and the editor for the selected
 * note.
 *
 * @param cheese The frame's cheese context.
 * @param n The notes state to draw.
 *
 * @pre @c cheese and @c n must be non-null, and a frame must be open.
 */
void notes_draw(cheese_t *cheese, example_notes_t *n);

//
//
//

/**
 * @brief App-seam wrapper: allocate and initialise a note editor.
 * @details Allocates the notes state zeroed from @c persistent and runs
 * @ref notes_init, so the registry can own a state it does not know the type
 * of.
 *
 * @param store The example's state store.
 * @param persistent The persistent arena for the notes state.
 * @param font The loaded font the app draws with.
 *
 * @return The initialised notes state, or `null` when the allocation fails.
 */
void *notes_app_init(cheese_state_store_t *store, arena_t *persistent,
                     cheese_font_t *font);

//
//
//

/**
 * @brief App-seam wrapper: draw a note editor from a type-erased state.
 * @details Casts @c state back to `example_notes_t *` and calls
 * @ref notes_draw.
 *
 * @param cheese The frame's cheese context.
 * @param state The notes state returned by @ref notes_app_init.
 */
void notes_app_draw(cheese_t *cheese, void *state);

//
//
//

/**
 * @brief App-seam wrapper: release a note editor's resources.
 * @details Frees the shared undo arena. Call once, before the persistent
 * arena the app was allocated from is released.
 *
 * @param cheese The frame's cheese context.
 * @param state The notes state returned by @ref notes_app_init.
 */
void notes_app_destroy(cheese_t *cheese, void *state);

#endif // !EXAMPLES_APPS_NOTES_H
