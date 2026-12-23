#ifndef CHEESE_WGPU_RENDERER_H
#define CHEESE_WGPU_RENDERER_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/** @brief The window system backing a WGPU surface. */
typedef enum {
  CHEESE_WGPU_BACKEND_WAYLAND,
  CHEESE_WGPU_BACKEND_X11,
} cheese_wgpu_backend_t;

/**
 * @brief The native surface a WGPU renderer draws into.
 * @details On Wayland @c display is the `wl_display` and @c window the
 * `wl_surface`; on X11 they are the `xcb_connection_t` and the X11 window id
 * cast to a pointer.
 */
typedef struct {
  cheese_wgpu_backend_t backend;
  void *display;
  void *window;
  u32 width, height; /**< Drawable size in device pixels. */
} cheese_wgpu_surface_t;

/**
 * @brief Create a WGPU-backed renderer.
 * @details Creates a WebGPU instance, native surface, adapter, device, queue,
 * and the render pipeline for @p surface, then uploads the embedded WGSL
 * shader. Drawing is recorded into one vertex buffer and submitted in
 * `flush_draws`, which also presents the surface texture.
 *
 * @param surface The native display, window, and drawable size.
 * @param arena The persistent arena the adapter state lives in.
 *
 * @return The renderer vtable, or a zeroed one on failure.
 */
cheese_renderer_t cheese_create_wgpu_renderer(cheese_wgpu_surface_t surface,
                                              arena_t *arena);

//
//
//

/**
 * @brief Resize the WGPU drawable.
 * @details Reconfigures the surface to the new drawable size; the next
 * @ref cheese_begin uses the new viewport.
 *
 * @param renderer The renderer returned by @ref cheese_create_wgpu_renderer.
 * @param width The new drawable width in device pixels.
 * @param height The new drawable height in device pixels.
 */
void cheese_wgpu_resize(cheese_renderer_t *renderer, u32 width, u32 height);

//
//
//

/**
 * @brief Set the color the frame is cleared to at the next @ref cheese_begin.
 *
 * @param renderer The renderer returned by @ref cheese_create_wgpu_renderer.
 * @param color The clear color (AARRGGBB).
 */
void cheese_wgpu_set_clear_color(cheese_renderer_t *renderer,
                                 cheese_color_t color);

//
//
//

/**
 * @brief Destroy a WGPU-backed renderer.
 * @details Releases its textures, pipeline, buffers, device, adapter, native
 * surface, and instance. Call after fonts and textures using the renderer are
 * gone.
 *
 * @param renderer The renderer returned by @ref cheese_create_wgpu_renderer.
 */
void cheese_destroy_wgpu_renderer(cheese_renderer_t *renderer);

#endif // !CHEESE_WGPU_RENDERER_H
