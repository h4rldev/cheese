#ifndef CHEESE_WIDGETS_PROGRESS_H
#define CHEESE_WIDGETS_PROGRESS_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief A progress bar bound to an f32 value in @c 0.0f..1.0f.
 * @details The value is clamped to the range.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The top-left position.
 * @param w,h The bar's size.
 * @param value The value binding.
 */
void cheese_progress_bar(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, f32 x, f32 y, f32 w,
                         f32 h, cheese_value_t value);

//
//
//

/**
 * @brief A progress bar placed by the current layout, filling its width.
 * @details Places the bar with the current layout and draws it like
 * @ref cheese_progress_bar.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param value The value binding, in @c 0.0f..1.0f.
 */
void cheese_progress_bar_auto(cheese_t *cheese, const cstr *classes,
                              cheese_semantics_t semantics,
                              cheese_value_t value);

//
//
//

/**
 * @brief Set the progress fill's gradient.
 * @details Sets the widget-owned `"progress/fill/gradient"` property on
 * @p style; the moving fill draws it instead of its flat color. The track
 * keeps the core `"bg/gradient"`, so a background gradient never colors the
 * fill. The gradient spans the fill rect.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param gradient The four-corner gradient.
 */
void cheese_progress_set_fill_gradient(cheese_t *cheese, cheese_style_t *style,
                                       cheese_gradient_t gradient);

//
//
//

/**
 * @brief Set the progress track's color.
 * @details Sets the widget-owned `"progress/track/color"` property on @p style;
 * absent, it falls back to the style background.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The track color.
 */
void cheese_progress_set_track_color(cheese_t *cheese, cheese_style_t *style,
                                     cheese_color_t color);

//
//
//

/**
 * @brief Set the progress fill's color.
 * @details Sets the widget-owned `"progress/fill/color"` property on @p style;
 * absent, it falls back to the style text color.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The fill color.
 */
void cheese_progress_set_fill_color(cheese_t *cheese, cheese_style_t *style,
                                    cheese_color_t color);

//
//
//

/**
 * @brief Set the progress track's opacity multiplier.
 * @details Sets the widget-owned `"progress/track/opacity"` property on
 * @p style; absent, it falls back to the style's core `"opacity"`.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The multiplier in `0.0f..1.0f`.
 */
void cheese_progress_set_track_opacity(cheese_t *cheese, cheese_style_t *style,
                                       f32 opacity);

//
//
//

/**
 * @brief Set the progress fill's opacity multiplier.
 * @details Sets the widget-owned `"progress/fill/opacity"` property on
 * @p style; absent, it falls back to the style's core `"opacity"`.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The multiplier in `0.0f..1.0f`.
 */
void cheese_progress_set_fill_opacity(cheese_t *cheese, cheese_style_t *style,
                                      f32 opacity);

#endif // !CHEESE_WIDGETS_PROGRESS_H
