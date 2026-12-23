#ifndef CHEESE_GLES3_RENDERER_H
#define CHEESE_GLES3_RENDERER_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/** @brief The window system backing a GLES3 surface. */
typedef enum {
  CHEESE_GLES3_BACKEND_WAYLAND,
  CHEESE_GLES3_BACKEND_X11,
} cheese_gles3_backend_t;

/**
 * @brief The native surface a GLES3 renderer draws into.
 * @details On Wayland @c display is the `wl_display` and @c window the
 * `wl_surface`; on X11 they are the `xcb_connection_t` and the X11 window id
 * cast to a pointer.
 */
typedef struct {
  cheese_gles3_backend_t backend;
  void *display;
  void *window;
  u32 width, height; /**< Drawable size in device pixels. */
} cheese_gles3_surface_t;

/**
 * @brief Create a GLES3-backed renderer.
 * @details Creates an EGL display, ES3 context, and window surface for
 * @p surface, then builds the shader and vertex resources. Drawing is
 * synchronous on the calling thread and `flush_draws` swaps the EGL surface.
 * The renderer must be built in a profile matching @p surface.backend.
 *
 * @param surface The native display, window, and drawable size.
 * @param arena The persistent arena the adapter state lives in.
 *
 * @return The renderer vtable, or a zeroed one on failure.
 */
cheese_renderer_t cheese_create_gles3_renderer(cheese_gles3_surface_t surface,
                                               arena_t *arena);

//
//
//

/**
 * @brief Resize the GLES3 drawable.
 * @details Resizes the Wayland EGL window when applicable and updates the
 * viewport used on the next frame.
 *
 * @param renderer The renderer returned by @ref cheese_create_gles3_renderer.
 * @param width The new drawable width in device pixels.
 * @param height The new drawable height in device pixels.
 */
void cheese_gles3_resize(cheese_renderer_t *renderer, u32 width, u32 height);

//
//
//

/**
 * @brief Set the color the frame is cleared to at the next @ref cheese_begin.
 *
 * @param renderer The renderer returned by @ref cheese_create_gles3_renderer.
 * @param color The clear color (AARRGGBB).
 */
void cheese_gles3_set_clear_color(cheese_renderer_t *renderer,
                                  cheese_color_t color);

//
//
//

/**
 * @brief Destroy a GLES3-backed renderer.
 * @details Releases its GL objects, textures, EGL surface, context, and
 * display handle. Call after fonts and textures using the renderer are gone.
 *
 * @param renderer The renderer returned by @ref cheese_create_gles3_renderer.
 */
void cheese_destroy_gles3_renderer(cheese_renderer_t *renderer);

#endif // !CHEESE_GLES3_RENDERER_H
