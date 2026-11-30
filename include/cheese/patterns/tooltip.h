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
 * - once @ref cheese_tooltip_set_delay seconds elapsed the panel is placed
 *   centred below the anchor, flipped above it when it would leave the window,
 *   clamped inside the window, and queued with @ref cheese_overlay_passthrough
 *   (the pointer keeps interacting with the widget underneath).
 *
 * The panel draws the resolved style's background, border and text at the
 * resolved `"text/align"`; absent colors fall back to a dark panel with white
 * text. It also emits a LABEL semantic node naming the text.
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

#endif // !CHEESE_PATTERNS_TOOLTIP_H
