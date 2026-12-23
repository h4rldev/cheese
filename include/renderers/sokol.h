#ifndef CHEESE_SOKOL_RENDERER_H
#define CHEESE_SOKOL_RENDERER_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Create a Sokol-backed renderer.
 * @details Builds the shader, pipeline, vertex buffer, and default sampler
 * through sokol_gfx and draws into the swapchain returned by
 * `sglue_swapchain()`. The caller must have called `sg_setup()` with
 * `sglue_environment()` before this call. Drawing is synchronous on the calling
 * thread, `flush_deferred` begins the frame pass, and `flush_draws` ends the
 * pass and calls `sg_commit()`.
 *
 * @param arena The persistent arena the adapter state lives in.
 *
 * @pre `sg_setup()` has initialized sokol_gfx for the current Sokol app window.
 * @return The renderer vtable, or a zeroed one on failure.
 */
cheese_renderer_t cheese_create_sokol_renderer(arena_t *arena);

//
//
//

/**
 * @brief Set the color the frame is cleared to at the next @ref cheese_begin.
 *
 * @param renderer The renderer returned by @ref cheese_create_sokol_renderer.
 * @param color The clear color (AARRGGBB).
 */
void cheese_sokol_set_clear_color(cheese_renderer_t *renderer,
                                  cheese_color_t color);

//
//
//

/**
 * @brief Destroy a Sokol-backed renderer.
 * @details Releases its Sokol pipeline, buffer, shaders, samplers, images and
 * their GL textures. Call after fonts and textures using the renderer are gone
 * and before `sg_shutdown()`.
 *
 * @param renderer The renderer returned by @ref cheese_create_sokol_renderer.
 */
void cheese_destroy_sokol_renderer(cheese_renderer_t *renderer);

#endif // !CHEESE_SOKOL_RENDERER_H
