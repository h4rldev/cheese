#ifndef EXAMPLES_APPS_GALLERY_H
#define EXAMPLES_APPS_GALLERY_H

/**
 * @brief The shared widget gallery, one example app among several.
 * @details Backend-neutral: owns persistent widget state (stable state names),
 * a backend-neutral tick, and the draw calls in a fixed order. The backend
 * examples own the window, input, renderer, cursor and theme, and drive the
 * gallery through the `example_app_t` hooks in `app.h`; `gallery_init`,
 * `gallery_tick` and `gallery_draw` stay public for the headless golden test.
 *
 * The page is a scrollable, margin-padded board of cards: Controls, Playlist,
 * Inputs, Content, Selectable text, Splitter, and Borders. Two columns are used
 * when the logical width allows it; a narrow window (or a scaled display)
 * stacks the same cards in one column. Every card has a title, its own surface
 * and a consistent inner spacing, so each widget group has a home instead of
 * being strung together in one flow.
 *
 * Coverage: button, checkbox + radio (toggle core), slider, scrollbar,
 * progress, LINE + WRAP text, dropdown (overlay core), tabs + image content
 * (composition), a table header + resizable playlist columns, virtualized list
 * with drag-reorder and FLIP, border styles and painters, the toast pattern,
 * tooltips, and a context menu.
 */

/***********************************/

#include <cheese.h>

#include "../animations.h"

/***********************************/

#define GALLERY_LIST_COUNT 26
#define GALLERY_ROW_H 20.0f

/** @brief Page margin around the card board, in logical pixels. */
#define GALLERY_PAGE_PAD 16.0f
/** @brief Gap between cards, in logical pixels. */
#define GALLERY_CARD_GAP 14.0f
/** @brief Padding inside a card, in logical pixels. */
#define GALLERY_CARD_PAD 14.0f
/** @brief Spacing between widgets inside a card, in logical pixels. */
#define GALLERY_CARD_SPACING 10.0f
/** @brief Below this page width the cards stack in one column. */
#define GALLERY_WIDE_MIN 700.0f
/** @brief Left column width when the page is wide enough for two columns. */
#define GALLERY_LEFT_W 340.0f

/** @brief Persistent gallery state (caller-owned, one per example). */
typedef struct {
  cheese_font_t *font;
  cheese_state_t *reduce_motion;
  cheese_state_t *focus_gate;
  cheese_state_t *toast_roll;
  cheese_state_t *light_theme;
  cheese_state_t *checkbox;
  cheese_state_t *panel_shown;
  cheese_state_t *slider;
  cheese_state_t *progress;
  cheese_state_t *text;
  cheese_text_input_t text_state;
  cheese_state_t *choice;
  cheese_state_t *dropdown;
  cheese_popup_t dropdown_state;
  cheese_state_t *tab;
  cheese_state_t *list_scroll;
  cheese_state_t *bar_scroll;
  cheese_state_t *page_scroll;
  cheese_texture_t image;
  cheese_toast_stack_t toasts;
  cheese_state_t *text_wrap;
  cheese_text_input_t text_wrap_state;
  cheese_state_t *text_scroll;
  cheese_state_t *password;
  cheese_text_input_t password_state;
  cheese_text_input_t readonly_state;
  cheese_anim_hover_fade_t button_fade;
  cheese_anim_press_scale_t button_press;
  cheese_anim_ripple_t button_ripple;
  cheese_anim_shake_t button_shake;
  cheese_anim_rect_t tab_indicator;
  i32 last_tab; /**< The tab index drawn last frame. */
  cheese_anim_wave_text_t button_wave;
  cheese_anim_moving_gradient_t panel_gradient;
  cheese_anim_panel_t panel_reveal;
  cheese_anim_spinner_t spinner;
  cheese_anim_marquee_t marquee;
  cheese_anim_palette_t palette;
  cheese_anim_scroll_t scroll_anim;
  cheese_anim_flip_t list_flip;
  cheese_drag_reorder_t list_drag;
  i32 list_order[GALLERY_LIST_COUNT];
  u32 flip_hold;
  cheese_anim_overscroll_t list_overscroll;
  f32 list_nudge;
  cheese_anim_toast_state_t toast_anim;
  cheese_tooltip_t meow_tooltip;
  cheese_tooltip_t shake_tooltip;
  cheese_context_menu_t list_menu;
  i32 list_hover;
  cheese_table_t table;
  f32 table_widths[3];
  f32 table_col_x[4];
  cheese_splitter_t panes;
  cheese_state_t *panes_offset;
} example_gallery_t;

/**
 * @brief Initialise a gallery from the persistent arena.
 * @details Creates (or adopts) the named state values, resets the widget
 * states and builds the gallery's font-sized animations. Call once per
 * example, before the first frame.
 *
 * @param g The gallery to initialise.
 * @param store The example's state store.
 * @param persistent The persistent arena for every gallery-owned value.
 * @param font The loaded font the widgets draw with.
 *
 * @pre @c g, @c store, @c persistent, and @c font must be non-null.
 */
void gallery_init(example_gallery_t *g, cheese_state_store_t *store,
                  arena_t *persistent, cheese_font_t *font);

/**
 * @brief Advance the gallery's caller-owned animation by one frame.
 * @details Ticks the presets and the toast stack; call once per frame before
 * `gallery_draw`, with the frame's delta time.
 *
 * @param g The gallery to advance.
 * @param dt The frame delta time in seconds.
 *
 * @pre @c g must be non-null.
 */
void gallery_tick(example_gallery_t *g, f32 dt);

/**
 * @brief Draw one gallery frame.
 * @details Must run between `cheese_begin` and `cheese_end`. Lays the card
 * board out from the current logical window size and draws every card in a
 * fixed order.
 *
 * @param cheese The frame's cheese context.
 * @param g The gallery to draw.
 *
 * @pre @c cheese and @c g must be non-null, and a frame must be open.
 */
void gallery_draw(cheese_t *cheese, example_gallery_t *g);

/**
 * @brief App-seam wrapper: allocate and initialise a gallery.
 * @details Allocates the gallery zeroed from @c persistent and runs
 * `gallery_init`, so the registry can own a state it does not know the type of.
 *
 * @param store The example's state store.
 * @param persistent The persistent arena for the gallery.
 * @param font The loaded font the widgets draw with.
 *
 * @return The initialised gallery, or `null` when the allocation fails.
 */
void *gallery_app_init(cheese_state_store_t *store, arena_t *persistent,
                       cheese_font_t *font);

/**
 * @brief App-seam wrapper: advance a gallery from a type-erased state.
 * @details Casts @c state back to `example_gallery_t *` and calls
 * `gallery_tick`.
 *
 * @param state The gallery returned by `gallery_app_init`.
 * @param dt The frame delta time in seconds.
 */
void gallery_app_tick(void *state, f32 dt);

/**
 * @brief App-seam wrapper: draw a gallery from a type-erased state.
 * @details Casts @c state back to `example_gallery_t *` and calls
 * `gallery_draw`.
 *
 * @param cheese The frame's cheese context.
 * @param state The gallery returned by `gallery_app_init`.
 */
void gallery_app_draw(cheese_t *cheese, void *state);

/**
 * @brief App-seam wrapper: release a gallery's GPU resources.
 * @details Destroys the gallery's checker texture through @c cheese. The state
 * itself lives in the persistent arena and is freed with it.
 *
 * @param cheese The cheese context that owns the texture.
 * @param state The gallery returned by `gallery_app_init`.
 */
void gallery_app_destroy(cheese_t *cheese, void *state);

#endif // !EXAMPLES_APPS_GALLERY_H
