#ifndef EXAMPLES_APPS_SETTINGS_H
#define EXAMPLES_APPS_SETTINGS_H

/**
 * @brief A small settings sheet, one example app among several.
 * @details Backend-neutral: a centred column of form rows puts a label beside
 * its control, setting the window palette, the control text size, and the row
 * density, and a Reset button asks for confirmation through a modal before it
 * restores the defaults. Every value is a shared state binding, so the sheet is
 * a demo of the form-row, dropdown and modal seams.
 */

/***********************************/

#include <cheese.h>

#include "../animations.h"

/***********************************/

/** @brief Height of one form row, in logical pixels. */
#define SETTINGS_ROW 52.0f
/** @brief Height of one form row in compact density, in logical pixels. */
#define SETTINGS_ROW_COMPACT 40.0f
/** @brief Width of a row's label column, in logical pixels. */
#define SETTINGS_LABEL 150.0f
/** @brief Narrowest the centred column may get, in logical pixels. */
#define SETTINGS_MIN_W 280.0f
/** @brief Widest the centred column may get, in logical pixels. */
#define SETTINGS_MAX_W 560.0f
/** @brief The slider position that maps to the default text size. */
#define SETTINGS_TEXT_SIZE_DEFAULT 0.375f

//
//
//

/** @brief Named styles for the settings app, refreshed once per frame. */
typedef struct {
  cheese_style_t page;        /**< Window background. */
  cheese_style_t label;       /**< Form row labels. */
  cheese_style_t heading;     /**< Page heading. */
  cheese_style_t caption;     /**< Page caption and readouts. */
  cheese_style_t section;     /**< Section heading. */
  cheese_style_t modal_title; /**< Confirmation modal title. */
  cheese_style_t modal_body;  /**< Confirmation modal body. */
  cheese_style_t control;     /**< Control font style from the text size. */
  cheese_style_t row;         /**< Form row surface. */
  cheese_style_t modal_panel; /**< Confirmation modal surface. */
  cheese_style_t slider;      /**< Text size slider skin. */
  cheese_style_t destructive; /**< Destructive button colors. */
  cheese_style_t scrim;       /**< Modal scrim surface. */
  cheese_style_t radio;       /**< Density radio class. */
  cheese_style_t dropdown;    /**< Theme dropdown class. */
} example_settings_styles_t;

//
//
//

/** @brief Persistent settings state (caller-owned, one per example). */
typedef struct {
  cheese_font_t *font;           /**< The font the app draws with. */
  cheese_state_store_t *store;   /**< Owns the bound settings values. */
  cheese_state_t *theme;         /**< Palette index: 0 dark, 1 light. */
  cheese_state_t *text_size;     /**< Control text size, 0 to 1. */
  cheese_state_t *density;       /**< Row density: 0 comfortable, 1 compact. */
  cheese_anim_palette_t palette; /**< The dark/light crossfade state. */
  cheese_popup_t theme_popup;    /**< The theme dropdown's open state. */
  cheese_popup_t confirm;        /**< The reset confirmation modal. */
  example_settings_styles_t styles; /**< App-local style table. */
} example_settings_t;

//
//
//

/**
 * @brief Initialise a settings sheet from the persistent arena.
 * @details Creates the shared state values the sheet binds. Call once per
 * example, before the first frame.
 *
 * @param s The sheet state to initialise.
 * @param store The example's state store.
 * @param font The loaded font the app draws with.
 *
 * @pre @c s, @c store and @c font must be non-null.
 */
void settings_init(example_settings_t *s, cheese_state_store_t *store,
                   cheese_font_t *font);

//
//
//

/**
 * @brief Draw one settings frame.
 * @details Must run between `cheese_begin` and `cheese_end`. Applies the bound
 * palette, then draws the centred column of form rows: a theme dropdown, a text
 * size slider, a compact density checkbox, and a reset button, plus the reset
 * confirmation modal while it is open.
 *
 * @param cheese The frame's cheese context.
 * @param s The sheet state to draw.
 *
 * @pre @c cheese and @c s must be non-null, and a frame must be open.
 */
void settings_draw(cheese_t *cheese, example_settings_t *s);

//
//
//

/**
 * @brief App-seam wrapper: allocate and initialise a settings sheet.
 * @details Allocates the sheet state zeroed from @c persistent and runs
 * @ref settings_init, so the registry can own a state it does not know the type
 * of.
 *
 * @param store The example's state store.
 * @param persistent The persistent arena for the sheet state.
 * @param font The loaded font the app draws with.
 *
 * @return The initialised sheet state, or `null` when the allocation fails.
 */
void *settings_app_init(cheese_state_store_t *store, arena_t *persistent,
                        cheese_font_t *font);

//
//
//

/**
 * @brief App-seam wrapper: draw a settings sheet from a type-erased state.
 * @details Casts @c state back to `example_settings_t *` and calls
 * @ref settings_draw.
 *
 * @param cheese The frame's cheese context.
 * @param state The sheet state returned by @ref settings_app_init.
 */
void settings_app_draw(cheese_t *cheese, void *state);

#endif // !EXAMPLES_APPS_SETTINGS_H
