#ifndef EXAMPLES_APPS_DASHBOARD_H
#define EXAMPLES_APPS_DASHBOARD_H

/**
 * @brief A small operations dashboard, one example app among several.
 * @details Backend-neutral: a flow-placed page with a settings sidebar and a
 * scrolling-free main column of stat cards, ring gauges, a services table, and
 * a live traffic card. The gauges are drawn through the widget seam, the
 * accent strip uses the style property bag, and the detail modal plus toasts
 * use the overlay patterns. Every value is a shared state binding fed by a
 * simulated request stream.
 */

/***********************************/

#include <cheese.h>

/***********************************/

/** @brief Number of ring gauges the dashboard draws. */
#define DASHBOARD_GAUGES 3
/** @brief Number of selectable accent colors. */
#define DASHBOARD_ACCENTS 4
/** @brief Number of rows in the services table. */
#define DASHBOARD_SERVICES 4

//
//
//

/** @brief Named styles for the dashboard app, refreshed once per frame. */
typedef struct {
  cheese_style_t page;         /**< Page surface and padding. */
  cheese_style_t card;         /**< Standard card surface. */
  cheese_style_t tight;        /**< Tight-padding card surface. */
  cheese_style_t card_shadow;  /**< Outer shadow shared by card surfaces. */
  cheese_style_t dropdown;     /**< Accent dropdown class. */
  cheese_style_t detail_panel; /**< Bordered detail modal surface. */
  cheese_style_t gauge_card;   /**< Focusable gauge card class. */
  cheese_style_t toast;        /**< Toast surface class. */
  cheese_style_t scrim;        /**< Modal scrim class. */
  cheese_style_t swatch;       /**< Accent swatch base style. */
  cheese_style_t small;        /**< 12 px muted labels. */
  cheese_style_t size13;       /**< 13 px service names and detail body. */
  cheese_style_t size20;       /**< 20 px gauge labels and sidebar title. */
  cheese_style_t size24;       /**< 24 px gauge value. */
  cheese_style_t size26;       /**< 26 px page title and main values. */
  cheese_style_t size40;       /**< 40 px detail value. */
  cheese_style_t refresh;      /**< Refresh button colors. */
  cheese_style_t export;       /**< Export button colors. */
} example_dashboard_styles_t;

//
//
//

/** @brief Persistent dashboard state (caller-owned, one per example). */
typedef struct {
  cheese_font_t *font;         /**< The font the app draws with. */
  cheese_state_store_t *store; /**< Owns the bound dashboard values. */
  cheese_state_t *range;       /**< Selected range: 0 day, 1 week, 2 month. */
  cheese_state_t *accent;      /**< Selected accent index. */
  cheese_state_t *live;        /**< Simulated requests per second. */
  cheese_state_t *spend;       /**< Simulated spend today, in currency. */
  cheese_state_t *live_on;     /**< Whether the simulated stream advances. */
  cheese_state_t *detail;      /**< Open gauge detail, index plus one. */
  cheese_state_t *debug;       /**< Draw the semantics overlay when set. */
  cheese_popup_t detail_popup; /**< The gauge detail modal's open state. */
  cheese_popup_t accent_popup; /**< The accent dropdown's open state. */
  cheese_toast_stack_t toasts; /**< Transient notices. */
  cheese_anim_color_t accent_anim; /**< The accent color's transition. */
  cheese_anim_f32_t live_anim;     /**< The smoothed request rate. */
  u32 accent_prop;                 /**< The `"dashboard/accent"` property id. */
  u64 live_sub;                    /**< The live value's subscription id. */
  u32 events;                      /**< Subscription callbacks observed. */
  u32 ticks;                       /**< Simulated stream steps emitted. */
  f32 clock; /**< Seconds accumulated toward the next step. */
  example_dashboard_styles_t styles; /**< App-local style table. */
} example_dashboard_t;

//
//
//

/**
 * @brief Initialise a dashboard's shared state.
 * @details Creates the state values the dashboard binds and subscribes to the
 * simulated request stream. Call once per example, before the first frame.
 *
 * @param s The dashboard state to initialise.
 * @param store The example's state store.
 * @param font The loaded font the app draws with.
 *
 * @pre @c s, @c store and @c font must be non-null.
 */
void dashboard_init(example_dashboard_t *s, cheese_state_store_t *store,
                    cheese_font_t *font);

//
//
//

/**
 * @brief Advance the simulated request stream.
 * @details Every 0.4 seconds, while live updates are on, it writes a new
 * request rate and spend total; the host dispatches the store's subscriptions.
 * Toasts keep ticking either way. Safe to call while no frame is open.
 *
 * @param s The dashboard state to advance.
 * @param dt Seconds since the last tick.
 *
 * @pre @c s must be non-null.
 */
void dashboard_tick(example_dashboard_t *s, f32 dt);

//
//
//

/**
 * @brief Draw one dashboard frame.
 * @details Must run between `cheese_begin` and `cheese_end`. Applies the dark
 * palette when none is set, then draws the header (title, range radios, debug
 * toggle), a settings sidebar (uptime ring, accent dropdown and swatches, live
 * toggle, refresh button, recent activity), and the main column (stat cards,
 * ring gauges, services table, traffic card), followed by the detail modal and
 * any live toasts.
 *
 * @param cheese The frame's cheese context.
 * @param s The dashboard state to draw.
 *
 * @pre @c cheese and @c s must be non-null, and a frame must be open.
 */
void dashboard_draw(cheese_t *cheese, example_dashboard_t *s);

//
//
//

/**
 * @brief App-seam wrapper: allocate and initialise a dashboard.
 * @details Allocates the dashboard state zeroed from @c persistent, runs
 * @ref dashboard_init, and initialises the toast stack from the same arena, so
 * the registry can own a state it does not know the type of.
 *
 * @param store The example's state store.
 * @param persistent The persistent arena for the dashboard state and toasts.
 * @param font The loaded font the app draws with.
 *
 * @return The initialised dashboard state, or `null` when the allocation
 * fails.
 */
void *dashboard_app_init(cheese_state_store_t *store, arena_t *persistent,
                         cheese_font_t *font);

//
//
//

/**
 * @brief App-seam wrapper: advance a dashboard's simulated stream.
 * @details Casts @c state back to `example_dashboard_t *` and calls
 * @ref dashboard_tick.
 *
 * @param state The dashboard state returned by @ref dashboard_app_init.
 * @param dt Seconds since the last tick.
 */
void dashboard_app_tick(void *state, f32 dt);

//
//
//

/**
 * @brief App-seam wrapper: draw a dashboard from a type-erased state.
 * @details Casts @c state back to `example_dashboard_t *` and calls
 * @ref dashboard_draw.
 *
 * @param cheese The frame's cheese context.
 * @param state The dashboard state returned by @ref dashboard_app_init.
 */
void dashboard_app_draw(cheese_t *cheese, void *state);

#endif // !EXAMPLES_APPS_DASHBOARD_H
