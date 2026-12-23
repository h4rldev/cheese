#ifndef CHEESE_CAIRO_RENDERER_H
#define CHEESE_CAIRO_RENDERER_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief The X11 surface a Cairo renderer draws into.
 * @details Cairo has no Wayland window surface; the backend targets X11
 * through an XCB connection and window.
 */
typedef struct {
  void *display; /**< The `xcb_connection_t` display connection. */
  void *window;  /**< The XCB window id cast to a pointer. */
  u32 width, height; /**< Drawable size in device pixels. */
} cheese_cairo_surface_t;

/**
 * @brief Create a Cairo-backed renderer.
 * @details Creates an XCB window surface and Cairo context for @p surface.
 * Drawing goes through Cairo's vector API directly into the window surface;
 * `flush_draws` flushes the surface and the XCB connection.
 *
 * @param surface The XCB display, window, and drawable size.
 * @param arena The persistent arena the renderer and textures live in.
 *
 * @return The renderer vtable, or a zeroed one on failure.
 */
cheese_renderer_t cheese_create_cairo_renderer(cheese_cairo_surface_t surface,
                                               arena_t *arena);

//
//
//

/**
 * @brief Resize the Cairo drawable.
 *
 * @param renderer The renderer returned by @ref cheese_create_cairo_renderer.
 * @param width The new drawable width in device pixels.
 * @param height The new drawable height in device pixels.
 */
void cheese_cairo_resize(cheese_renderer_t *renderer, u32 width, u32 height);

//
//
//

/**
 * @brief Set the color the frame is cleared to at the next @ref cheese_begin.
 *
 * @param renderer The renderer returned by @ref cheese_create_cairo_renderer.
 * @param color The clear color (AARRGGBB).
 */
void cheese_cairo_set_clear_color(cheese_renderer_t *renderer,
                                  cheese_color_t color);

//
//
//

/**
 * @brief Destroy a Cairo-backed renderer.
 * @details Releases its Cairo context, surface, and textures. Call after
 * fonts and textures using the renderer are gone.
 *
 * @param renderer The renderer returned by @ref cheese_create_cairo_renderer.
 */
void cheese_destroy_cairo_renderer(cheese_renderer_t *renderer);

#endif // !CHEESE_CAIRO_RENDERER_H
