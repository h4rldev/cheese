#ifndef EXAMPLES_APPS_APP_H
#define EXAMPLES_APPS_APP_H

/**
 * @brief One self-contained example app.
 * @details An app owns its persistent state and draws one full frame between
 * `cheese_begin` and `cheese_end`; it never touches the window, the renderer,
 * input or the main loop. The backend examples pick one by name
 * (`CHEESE_APP`, default `gallery`) and drive it through these hooks, so every
 * app runs on every renderer.
 */

/***********************************/

#include <cheese.h>

/***********************************/

/** @brief A named example app and its frame hooks. */
typedef struct {
  const cstr *name; /**< The selector name, matched by `CHEESE_APP`. */
  void *(*init)(cheese_state_store_t *store, arena_t *persistent,
                cheese_font_t *font); /**< Allocate and initialise the state. */
  void (*tick)(void *state, f32 dt);  /**< Advance the state by `dt` seconds. */
  void (*draw)(cheese_t *cheese, void *state);    /**< Draw one frame. */
  void (*destroy)(cheese_t *cheese, void *state); /**< Release GPU resources. */
} example_app_t;

/**
 * @brief Find an example app by name.
 * @details Names are matched exactly; the registry order is the order apps are
 * listed in `apps.c`.
 *
 * @param name The `CHEESE_APP` name, or `null` for the default.
 *
 * @return The named app, or the first registered app when `name` is `null` or
 * unknown.
 */
const example_app_t *example_app_find(const cstr *name);

#endif // !EXAMPLES_APPS_APP_H
