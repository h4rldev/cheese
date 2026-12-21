#ifndef CHEESE_WIDGETS_IMAGE_H
#define CHEESE_WIDGETS_IMAGE_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Draw a textured image.
 * @details Draws @c texture (from @ref cheese_texture_upload) into the box with
 * the given @c fit: stretch, contain (letterbox), or cover (crop, clipped to
 * the box). The `"image/fit"` style property overrides @p fit when present.
 * @c tint modulates the texture (0 = none). A texture with @c id 0 draws
 * the style background instead, so an async decode can show a placeholder.
 * The style's corner radii clip the image and placeholder through
 * @ref cheese_push_clip_rounded, and the style border draws over the box.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit; @c name is the alt text.
 * @param x,y,w,h The destination box.
 * @param texture The uploaded texture; an id of 0 draws the background.
 * @param fit How the texture fills the box.
 * @param tint A modulation color, or 0 for the texture's own colors.
 */
void cheese_image(cheese_t *cheese, const cstr *classes,
                  cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                  cheese_texture_t texture, cheese_fit_t fit,
                  cheese_color_t tint);

//
//
//

/**
 * @brief An image placed by the current layout, sized to the texture aspect.
 * @details Allocates a box through the current layout whose height follows the
 * texture's aspect ratio, then draws it like @ref cheese_image.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit; @c name is the alt text.
 * @param texture The uploaded texture; an id of 0 draws the background.
 * @param fit How the texture fills the box.
 * @param tint A modulation color, or 0 for the texture's own colors.
 */
void cheese_image_auto(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, cheese_texture_t texture,
                       cheese_fit_t fit, cheese_color_t tint);

//
//
//

/**
 * @brief Set the image style's fit mode override.
 * @details Writes the widget-owned inherited property `"image/fit"` (I32,
 * @ref cheese_fit_t) when @p fit is a valid mode; it overrides the @c fit
 * argument passed to @ref cheese_image and @ref cheese_image_auto.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param fit The fit mode to store.
 */
void cheese_image_set_fit(cheese_t *cheese, cheese_style_t *style,
                          cheese_fit_t fit);

#endif // !CHEESE_WIDGETS_IMAGE_H
