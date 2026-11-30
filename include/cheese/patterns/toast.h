#ifndef CHEESE_PATTERNS_TOAST_H
#define CHEESE_PATTERNS_TOAST_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Initialise a toast stack, allocating capacity live slots and capacity
 * pending slots.
 *
 * @param stack The stack.
 * @param arena Backing arena for the slots and copied text.
 * @param capacity Maximum live toasts; the pending queue has the same capacity.
 */
void cheese_toast_stack_init(cheese_toast_stack_t *stack, arena_t *arena,
                             u32 capacity);

//
//
//

/**
 * @brief Push a text toast.
 * @details Convenience wrapper over @ref cheese_toast_push_ex.
 *
 * @param stack The stack.
 * @param text The message.
 * @param duration Lifetime in seconds.
 */
void cheese_toast_push(cheese_toast_stack_t *stack, const cstr *text,
                       f32 duration);

//
//
//

/**
 * @brief Push a fully described toast.
 * @details @c text is copied into the stack's arena. Longer messages are
 * truncated to @ref CHEESE_TOAST_TEXT_MAX - 1 bytes. When the live slots are
 * full, the toast is queued. A queued toast is promoted by @ref
 * cheese_toast_tick as live slots free; if the pending queue is full, the new
 * toast is dropped.
 *
 * A push that matches a live toast (same text, content callback, and userdata)
 * extends that toast's remaining lifetime instead of adding a panel; a matching
 * pending toast is not queued twice. The panel keeps the geometry and content
 * captured by the first push. The oldest toast always completes its fade:
 * nothing is evicted to make room.
 *
 * @param stack The stack.
 * @param desc The toast description; must be non-null with non-null text.
 */
void cheese_toast_push_ex(cheese_toast_stack_t *stack,
                          const cheese_toast_desc_t *desc);

//
//
//

/**
 * @brief Age live toasts, drop expired ones, and promote queued toasts into
 * freed slots.
 *
 * @param stack The stack.
 * @param delta_time Seconds since the last tick.
 */
void cheese_toast_tick(cheese_toast_stack_t *stack, f32 delta_time);

//
//
//

/**
 * @brief Draw the stack with the default placement and no transform.
 * @details Equivalent to @ref cheese_toast_draw_ex with null layout and
 * transform.
 *
 * @param cheese The cheese context.
 * @param classes Style classes for the toast panel.
 * @param stack The stack.
 * @param font The font (null draws panels only).
 */
void cheese_toast_draw(cheese_t *cheese, const cstr *classes,
                       cheese_toast_stack_t *stack, cheese_font_t *font);

//
//
//

/**
 * @brief Draw the stack with consumer placement and a per-toast transform.
 * @details Computes each panel's target rect from @p layout (or the default
 * top-right vertical stack), asks @p transform for a panel transform, and
 * enqueues one clipped overlay per toast. The callback content, when present,
 * runs inside that overlay and may use normal widgets.
 *
 * @param cheese The cheese context.
 * @param classes Style classes for the toast panel.
 * @param stack The stack.
 * @param font The font (null draws panels only).
 * @param layout Placement, or null for the default.
 * @param transform Per-toast transform hook, or null for identity.
 * @param userdata Passed to @p transform.
 */
void cheese_toast_draw_ex(cheese_t *cheese, const cstr *classes,
                          cheese_toast_stack_t *stack, cheese_font_t *font,
                          const cheese_toast_layout_t *layout,
                          cheese_toast_transform_fn transform, void *userdata);

//
//
//

/**
 * @brief Dismiss a toast by id.
 * @details Shortens its remaining lifetime to the current fade window, so the
 * next ticks fade it out before removal. With a zero fade window it is removed
 * on the next tick. A queued toast is promoted when a live slot frees.
 *
 * @param stack The stack.
 * @param id Stable toast id.
 *
 * @return True when a matching live toast was found.
 */
b32 cheese_toast_dismiss(cheese_toast_stack_t *stack, u64 id);

//
//
//

/**
 * @brief Set the toast stack's screen-edge margin.
 * @details Sets the widget-owned `"toast/margin"` property on @p style;
 * absent, it is 16 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param margin The margin in pixels.
 */
void cheese_toast_set_margin(cheese_t *cheese, cheese_style_t *style,
                             f32 margin);

//
//
//

/**
 * @brief Set the vertical gap between toasts.
 * @details Sets the widget-owned `"toast/gap"` property on @p style; absent,
 * it is 8 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param gap The gap in pixels.
 */
void cheese_toast_set_gap(cheese_t *cheese, cheese_style_t *style, f32 gap);

//
//
//

/**
 * @brief Set the horizontal text padding.
 * @details Sets the widget-owned `"toast/pad_x"` property on @p style; absent,
 * it is 14 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The horizontal padding in pixels.
 */
void cheese_toast_set_pad_x(cheese_t *cheese, cheese_style_t *style, f32 pad);

//
//
//

/**
 * @brief Set the toast panel height.
 * @details Sets the widget-owned `"toast/height"` property on @p style; absent,
 * it is 40 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param h The panel height in pixels.
 */
void cheese_toast_set_height(cheese_t *cheese, cheese_style_t *style, f32 h);

//
//
//

/**
 * @brief Set the toast panel's minimum width.
 * @details Sets the widget-owned `"toast/min_width"` property on @p style;
 * absent, it is 140 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param width The minimum width in pixels.
 */
void cheese_toast_set_min_width(cheese_t *cheese, cheese_style_t *style,
                                f32 width);

//
//
//

/**
 * @brief Set the fade-out duration.
 * @details Sets the widget-owned `"toast/fade"` property on @p style; absent,
 * it is 0.25 seconds. `0` disables fading.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param fade The fade duration in seconds.
 */
void cheese_toast_set_fade(cheese_t *cheese, cheese_style_t *style, f32 fade);

#endif // !CHEESE_PATTERNS_TOAST_H
