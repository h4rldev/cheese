#ifndef CHEESE_PATTERNS_TOOLTIP_H
#define CHEESE_PATTERNS_TOOLTIP_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Track one tooltip and queue its panel once the hover delay elapsed.
 * @details Call this every frame while the tooltip's target is drawn, passing
 * the target's rect. The call tests the pointer against @c anchor in the
 * current space (see @ref cheese_mouse_local):
 *
 * - leaving the anchor, or any mouse press, disarms the tooltip and clears
 *   @c shown, so a press never leaves a tooltip hanging;
 * - a new anchor rect restarts the countdown; the countdown runs on
 *   @ref cheese_t::time, and while it is pending a frame is requested so the
 *   panel appears without further input;
 * - once @ref cheese_tooltip_set_delay seconds elapsed the panel is placed by
 *   the `"tooltip/placement"` property (auto below, flipping above when it
 *   would leave the window, or forced above/below), clamped inside the
 *   `"tooltip/margin"` window edge, and queued with
 *   @ref cheese_overlay_passthrough (the pointer keeps interacting with the
 *   widget underneath). Its overlay clip expands by the style's shadow reach.
 *
 * The panel draws the resolved style's background, border and text at the
 * resolved `"text/align"`; absent colors fall back to a dark panel with white
 * text. It also emits a LABEL semantic node naming the text. A descriptor
 * content hook replaces the default label and owns its semantics.
 *
 * @param cheese The cheese context.
 * @param classes The tooltip's style classes, or null.
 * @param state The caller-owned tooltip state.
 * @param anchor The target's rect in the current space.
 * @param desc The tooltip descriptor; null or an empty text disarms it.
 *
 * @pre @c cheese must be valid and cannot be null.
 * @pre @c state must be valid and cannot be null.
 */
void cheese_tooltip_ex(cheese_t *cheese, const cstr *classes,
                       cheese_tooltip_t *state, cheese_rect_t anchor,
                       const cheese_tooltip_desc_t *desc);

//
//
//

/**
 * @brief Track one tooltip and queue its text panel once the hover delay
 * elapsed.
 * @details Equivalent to @ref cheese_tooltip_ex with a descriptor carrying
 * only @p text and @p font, so auto sizing and the default label apply.
 *
 * @param cheese The cheese context.
 * @param classes The tooltip's style classes, or null.
 * @param state The caller-owned tooltip state.
 * @param anchor The target's rect in the current space.
 * @param text The label; an empty or null text disarms the tooltip.
 * @param font The font to measure and draw with, or null for a textless panel.
 *
 * @pre @c cheese must be valid and cannot be null.
 * @pre @c state must be valid and cannot be null.
 */
void cheese_tooltip(cheese_t *cheese, const cstr *classes,
                    cheese_tooltip_t *state, cheese_rect_t anchor,
                    const cstr *text, cheese_font_t *font);

//
//
//

/**
 * @brief Set the hover delay before the tooltip appears.
 * @details Writes the widget-owned `"tooltip/delay"` property on @p style, in
 * seconds; absent, it is 0.45 s. A delay of 0 shows the panel on the first
 * hovered frame.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param delay The delay in seconds.
 */
void cheese_tooltip_set_delay(cheese_t *cheese, cheese_style_t *style,
                              f32 delay);

//
//
//

/**
 * @brief Set the gap between the anchor and the tooltip panel.
 * @details Writes the widget-owned `"tooltip/gap"` property on @p style, in
 * pixels; absent, it is 8 px. The gap also moves the flipped panel above the
 * anchor.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param gap The gap in pixels.
 */
void cheese_tooltip_set_gap(cheese_t *cheese, cheese_style_t *style, f32 gap);

//
//
//

/**
 * @brief Set the tooltip panel's text padding.
 * @details Writes the widget-owned `"tooltip/pad"` property on @p style, in
 * pixels on all four sides; absent, it is 6 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The padding in pixels.
 */
void cheese_tooltip_set_pad(cheese_t *cheese, cheese_style_t *style, f32 pad);

//
//
//

/**
 * @brief Set the tooltip panel's window edge margin.
 * @details Writes the widget-owned `"tooltip/margin"` property on @p style, in
 * pixels; absent, it is 0 px. The panel and its flipped placement are clamped
 * so they stay at least this far inside the window.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param margin The margin in pixels.
 */
void cheese_tooltip_set_margin(cheese_t *cheese, cheese_style_t *style,
                               f32 margin);

//
//
//

/**
 * @brief Set the tooltip panel's placement relative to its anchor.
 * @details Writes the widget-owned `"tooltip/placement"` property on @p style;
 * absent, it is @ref CHEESE_TOOLTIP_AUTO. Forced sides are still clamped
 * inside the window margin.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param placement The placement mode.
 */
void cheese_tooltip_set_placement(cheese_t *cheese, cheese_style_t *style,
                                  cheese_tooltip_placement_t placement);

#endif // !CHEESE_PATTERNS_TOOLTIP_H
