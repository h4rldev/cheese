#ifndef CHEESE_WIDGETS_SLIDER_H
#define CHEESE_WIDGETS_SLIDER_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Shared slider behaviour: press to capture, drag to seek, arrows to
 * step.
 * @details Maps the pointer's x across the scope's `[x, x + w]` to a value in
 * `[0, 1]` while the scope owns the pointer, and steps by @c step on Left/Right
 * while the scope is focused. Writes the bound value, so a leaf can supply its
 * own track/knob/marker drawing without re-deriving the interaction.
 *
 * @param cheese The cheese context.
 * @param scope The widget scope from @ref cheese_widget_begin.
 * @param value The value binding to read and write.
 * @param step How far one arrow key moves the value.
 * @param editing Whether the scope currently has keyboard focus.
 *
 * @return The (possibly changed) value.
 */
f32 cheese_slider_begin(cheese_t *cheese, const cheese_widget_t *scope,
                        cheese_value_t value, f32 step, b32 editing);

//
//
//

/**
 * @brief A slider bound to an f32 state in @c 0.0f..1.0f.
 * @details Drag (pointer capture), a click anywhere on the track, and
 * left/right arrows when focused all write the bound state. The value is
 * clamped and reported on the semantics node.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y,w,h The slider's box.
 * @param value The value binding.
 *
 * @return The (possibly changed) value.
 */
f32 cheese_slider(cheese_t *cheese, const cstr *classes,
                  cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                  cheese_value_t value);

//
//
//

/**
 * @brief A slider placed by the current layout, filling its width.
 * @details Places the slider with the current layout and draws it like
 * @ref cheese_slider.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param value The value binding.
 *
 * @return The (possibly changed) value.
 */
f32 cheese_slider_auto(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, cheese_value_t value);

//
//
//

/**
 * @brief Set the slider fill's gradient.
 * @details Sets the widget-owned `"slider/fill/gradient"` property on
 * @p style; the filled portion draws it instead of its flat color. The track
 * keeps the core `"bg/gradient"`, so a background gradient never colors the
 * fill. The gradient spans the fill rect.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param gradient The four-corner gradient.
 */
void cheese_slider_set_fill_gradient(cheese_t *cheese, cheese_style_t *style,
                                     cheese_gradient_t gradient);

//
//
//

/**
 * @brief Set the slider track's color.
 * @details Sets the widget-owned `"slider/track/color"` property on @p style.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The track color.
 */
void cheese_slider_set_track_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color);

//
//
//

/**
 * @brief Set the slider track's opacity multiplier.
 * @details Sets the widget-owned `"slider/track/opacity"` property on @p style;
 * absent, it falls back to the core `"opacity"`.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The multiplier in `0.0f..1.0f`.
 */
void cheese_slider_set_track_opacity(cheese_t *cheese, cheese_style_t *style,
                                     f32 opacity);

//
//
//

/**
 * @brief Set the slider fill's color.
 * @details Sets the widget-owned `"slider/fill/color"` property on @p style.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The fill color.
 */
void cheese_slider_set_fill_color(cheese_t *cheese, cheese_style_t *style,
                                  cheese_color_t color);

//
//
//

/**
 * @brief Set the slider fill's opacity multiplier.
 * @details Sets the widget-owned `"slider/fill/opacity"` property on @p style;
 * absent, it falls back to the core `"opacity"`.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The multiplier in `0.0f..1.0f`.
 */
void cheese_slider_set_fill_opacity(cheese_t *cheese, cheese_style_t *style,
                                    f32 opacity);

//
//
//

/**
 * @brief Set the slider thumb's color.
 * @details Sets the widget-owned `"slider/thumb/color"` property on @p style.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The thumb color.
 */
void cheese_slider_set_thumb_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color);

//
//
//

/**
 * @brief Set the slider thumb's corner radius.
 * @details Sets the widget-owned `"slider/thumb/radius"` property on @p style;
 * absent, the thumb uses the style's corner radius.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param radius The uniform thumb radius.
 */
void cheese_slider_set_thumb_radius(cheese_t *cheese, cheese_style_t *style,
                                    f32 radius);

/**
 * @brief Set the slider thumb's square size.
 * @details Sets the widget-owned `"slider/thumb/size"` property on @p style;
 * absent, the thumb is `h * 1.6f`. It is the fallback for the thumb width and
 * height when those are not set.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param size The thumb edge length.
 */
void cheese_slider_set_thumb_size(cheese_t *cheese, cheese_style_t *style,
                                  f32 size);

//
//
//

/**
 * @brief Set the slider thumb's width.
 * @details Sets the widget-owned `"slider/thumb/width"` property on @p style;
 * absent, it falls back to `slider/thumb/size`. The thumb radius is clamped
 * to half the shorter edge.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param width The thumb width in logical pixels.
 */
void cheese_slider_set_thumb_width(cheese_t *cheese, cheese_style_t *style,
                                   f32 width);

//
//
//

/**
 * @brief Set the slider thumb's height.
 * @details Sets the widget-owned `"slider/thumb/height"` property on @p style;
 * absent, it falls back to `slider/thumb/size`. The thumb radius is clamped
 * to half the shorter edge.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param height The thumb height in logical pixels.
 */
void cheese_slider_set_thumb_height(cheese_t *cheese, cheese_style_t *style,
                                    f32 height);

//
//
//

/**
 * @brief Set the slider's arrow-key step.
 * @details Sets the widget-owned `"slider/step"` property on @p style; absent,
 * it is `0.05f` of the value range.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param step How far one Left/Right press moves the value.
 */
void cheese_slider_set_step(cheese_t *cheese, cheese_style_t *style, f32 step);

#endif // !CHEESE_WIDGETS_SLIDER_H
