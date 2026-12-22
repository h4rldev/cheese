#ifndef EXAMPLES_APPS_APP_H
#define EXAMPLES_APPS_APP_H

/**
 * @file app.h One self-contained example app.
 * @details An app owns its persistent state and draws one full frame between
 * `cheese_begin` and `cheese_end`; it never touches the window, the renderer,
 * input, or the main loop. The harness dispatches the store once before
 * `tick`; backends using a raw loop call `cheese_dispatch` once before `tick`.
 * The backend examples pick one by name, either baked in at build time
 * (`-DCHEESE_APP_DEFAULT`) or overridden with `CHEESE_APP`, so every app runs
 * on every renderer as its own executable.
 */

/***********************************/

#include <cheese.h>

/***********************************/

/** @brief A named example app and its frame hooks. */
typedef struct {
  const cstr *name; /**< The selector name, matched by `CHEESE_APP`. */
  void *(*init)(cheese_state_store_t *store, arena_t *persistent,
                cheese_font_t *font); /**< Allocate and initialise the state. */
  void (*tick)(void *state, f32 dt);  /**< Advance by `dt` after dispatch. */
  void (*draw)(cheese_t *cheese, void *state);    /**< Draw one frame. */
  void (*destroy)(cheese_t *cheese, void *state); /**< Release GPU resources. */
} example_app_t;

/**
 * @brief Find an example app by name.
 * @details Names are matched exactly; the registry order is the order apps are
 * listed in `apps.c`. A backend binary bakes its default app in at build time
 * (`-DCHEESE_APP_DEFAULT=<name>`), so a `clicker-sdl3` build runs the clicker
 * without any environment variable.
 *
 * @param name The `CHEESE_APP` name, or `null` for the build's default app.
 *
 * @return The named app, or the first registered app when `name` is unknown.
 */
const example_app_t *example_app_find(const cstr *name);

#endif // !EXAMPLES_APPS_APP_H
