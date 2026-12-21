#ifndef CHEESE_WIDGETS_SCROLLBAR_H
#define CHEESE_WIDGETS_SCROLLBAR_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Shared scrollbar behaviour: press to jump, capture, drag, page keys.
 * @details Maps the thumb position along the scope's track to a pixel scroll
 * offset in `[0, content - viewport]` while the scope owns the pointer, and
 * steps by the style's `"scrollbar/line_step"` (defaulting to 10% of the
 * viewport) on arrow keys / a full viewport on PageUp/PageDown while focused.
 * The minimum thumb size comes from `"scrollbar/min_thumb"` (default 24 px).
 * The pointer centres the thumb on press (no carried grab offset), so the
 * interaction needs no caller state. Writes the bound value and returns it, so
 * a leaf can supply its own thumb drawing.
 *
 * @param cheese The cheese context.
 * @param scope The widget scope whose bounds are the track.
 * @param style The resolved style carrying the scrollbar geometry props, or
 * null for defaults.
 * @param scroll The scroll binding, in pixels.
 * @param viewport The visible extent, in pixels.
 * @param content The total scrollable extent, in pixels.
 * @param axis The scrollbar's orientation.
 * @param editing Whether the scope is focused and the pointer is captured.
 *
 * @return The (possibly changed) scroll offset.
 */
f32 cheese_scrollbar_begin(cheese_t *cheese, const cheese_widget_t *scope,
                           const cheese_style_t *style, cheese_value_t scroll,
                           f32 viewport, f32 content,
                           cheese_scrollbar_axis_t axis, b32 editing);

//
//
//

/**
 * @brief A scrollbar bound to an f32 state in pixels.
 * @details Drag (pointer capture), a click anywhere on the track, and
 * arrow/Page keys when focused all write the bound state, clamped to
 * `0..content - viewport`. The thumb is sized from the viewport/content ratio
 * (never smaller than 24 px). Draws no scrollbar when `content <= viewport` is
 * the caller's choice: just skip the call.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The top-left position.
 * @param w,h The track size.
 * @param scroll The scroll binding, in pixels.
 * @param viewport The visible extent, in pixels.
 * @param content The total scrollable extent, in pixels.
 * @param axis The scrollbar's orientation.
 *
 * @return The (possibly changed) scroll offset.
 */
f32 cheese_scrollbar(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t scroll, f32 viewport, f32 content,
                     cheese_scrollbar_axis_t axis);

//
//
//

/**
 * @brief A scrollbar placed by the current layout.
 * @details Vertical places a 12 px-wide track filling the layout height;
 * horizontal fills the width at 12 px tall.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param scroll The scroll binding, in pixels.
 * @param viewport The visible extent, in pixels.
 * @param content The total scrollable extent, in pixels.
 * @param axis The scrollbar's orientation.
 *
 * @return The (possibly changed) scroll offset.
 *
 * @see cheese_scrollbar
 */
f32 cheese_scrollbar_auto(cheese_t *cheese, const cstr *classes,
                          cheese_semantics_t semantics, cheese_value_t scroll,
                          f32 viewport, f32 content,
                          cheese_scrollbar_axis_t axis);

//
//
//

/**
 * @brief Set the scrollbar track's color.
 * @details Sets the widget-owned `"scrollbar/track/color"` property on
 * @p style; absent, it falls back to the style background.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The track color.
 */
void cheese_scrollbar_set_track_color(cheese_t *cheese, cheese_style_t *style,
                                      cheese_color_t color);

//
//
//

/**
 * @brief Set the scrollbar thumb's color.
 * @details Sets the widget-owned `"scrollbar/thumb/color"` property on
 * @p style; absent, it falls back to the style text color.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The thumb color.
 */
void cheese_scrollbar_set_thumb_color(cheese_t *cheese, cheese_style_t *style,
                                      cheese_color_t color);

//
//
//

/**
 * @brief Set the scrollbar track's opacity multiplier.
 * @details Sets the widget-owned `"scrollbar/track/opacity"` property on
 * @p style; absent, it falls back to the core `"opacity"`.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The multiplier in `0.0f..1.0f`.
 */
void cheese_scrollbar_set_track_opacity(cheese_t *cheese, cheese_style_t *style,
                                        f32 opacity);

//
//
//

/**
 * @brief Set the scrollbar thumb's opacity multiplier.
 * @details Sets the widget-owned `"scrollbar/thumb/opacity"` property on
 * @p style; absent, it falls back to the core `"opacity"`.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The multiplier in `0.0f..1.0f`.
 */
void cheese_scrollbar_set_thumb_opacity(cheese_t *cheese, cheese_style_t *style,
                                        f32 opacity);

//
//
//

/**
 * @brief Set the scrollbar's cross-axis thickness.
 * @details Sets the widget-owned `"scrollbar/thickness"` property on @p style;
 * absent, it is 12 px. `cheese_scrollbar_auto` uses it for the track's
 * cross-axis size.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param thickness The track thickness in pixels.
 */
void cheese_scrollbar_set_thickness(cheese_t *cheese, cheese_style_t *style,
                                    f32 thickness);

//
//
//

/**
 * @brief Set the scrollbar's minimum thumb length.
 * @details Sets the widget-owned `"scrollbar/min_thumb"` property on @p style,
 * in logical pixels; absent, it is 24 px. Clamped to zero and to the track
 * length.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param min_thumb The minimum thumb length in pixels.
 */
void cheese_scrollbar_set_min_thumb(cheese_t *cheese, cheese_style_t *style,
                                    f32 min_thumb);

//
//
//

/**
 * @brief Set the scrollbar's keyboard line step.
 * @details Sets the widget-owned `"scrollbar/line_step"` property on @p style,
 * in logical pixels per arrow key step; absent, it is 10% of the viewport.
 * Clamped to zero.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param step The arrow-key step in pixels.
 */
void cheese_scrollbar_set_line_step(cheese_t *cheese, cheese_style_t *style,
                                    f32 step);

#endif // !CHEESE_WIDGETS_SCROLLBAR_H
