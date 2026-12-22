#ifndef CHEESE_CORE_SCROLL_H
#define CHEESE_CORE_SCROLL_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief The offset a scrollable widget displays, clamped to its content.
 * @details Reads a bound offset and clamps it to `0..max`, so a value written
 * by something else (a scrollbar drag, a state write outside the frame) can
 * still be drawn safely.
 *
 * @param offset The view's offset binding.
 * @param max The largest offset the content allows; negative counts as 0.
 *
 * @return The clamped offset.
 */
f32 cheese_scroll_offset(cheese_value_t offset, f32 max);

//
//
//

/**
 * @brief Ask a view to scroll to an offset, through the scroll physics hook.
 * @details The single funnel every scrollable widget writes through: clamps
 * @p desired to `0..max`, offers it to the installed
 * @ref cheese_scroll_physics_fn (which may hold it back and move it over
 * several frames), clamps the result again and stores it in @p offset when the
 * binding has state. Without a hook this is a plain clamped write.
 *
 * @param cheese The cheese context.
 * @param offset The view's offset binding; a literal binding is not written.
 * @param desired The offset the input asked for.
 * @param max The largest offset the content allows; negative counts as 0.
 *
 * @return The offset the widget should draw with.
 */
f32 cheese_scroll_apply(cheese_t *cheese, cheese_value_t offset, f32 desired,
                        f32 max);

//
//
//

/**
 * @brief Apply this frame's wheel input to a two-axis view.
 * @details Does nothing when a widget already took the wheel or when the wheel
 * reports no movement. Each bound axis with wheel input moves by
 * `wheel * step` toward the start (a positive notch scrolls back), through
 * @ref cheese_scroll_apply; wheel magnitude is preserved, so multi-notch and
 * fractional deltas move proportionally. If any axis moves, the view marks the
 * frame's wheel as consumed so an outer view does not scroll too, and records
 * no overscroll. If every axis with input is blocked, the signed blocked
 * distance is recorded for @ref cheese_scroll_overscroll. The caller owns the
 * hover test and the step size, because those are widget anatomy.
 *
 * @param cheese The cheese context.
 * @param x The horizontal offset binding; a literal axis is left alone.
 * @param y The vertical offset binding; a literal axis is left alone.
 * @param max_x The largest horizontal offset the content allows; negative
 * counts as 0.
 * @param max_y The largest vertical offset the content allows; negative
 * counts as 0.
 * @param step How far one wheel notch moves the view, in logical pixels.
 */
void cheese_scroll_wheel(cheese_t *cheese, cheese_value_t x, cheese_value_t y,
                         f32 max_x, f32 max_y, f32 step);

//
//
//

/**
 * @brief The wheel distance a view's clamp blocked this frame.
 * @details Frame state, reset every @ref cheese_begin. When this frame's wheel
 * input could not move any axis of a view because every input axis already sat
 * at its start or its end, the blocked distance is reported here as signed
 * logical pixels: positive past the end, negative past the start. A view that
 * moved on one axis reports no overscroll on its other blocked axis. The hint
 * itself is consumer-owned, and the core only reports the distance. A view
 * further out that takes the wheel in the same frame overwrites its axes, so
 * only an overscroll at the outermost view survives to the end of the frame.
 *
 * @param cheese The cheese context; null reports 0.
 * @param offset The binding the caller owns, matched by identity.
 * @param out_x Receives the horizontal overscroll, or null to skip it.
 * @param out_y Receives the vertical overscroll, or null to skip it.
 */
void cheese_scroll_overscroll(const cheese_t *cheese, cheese_value_t offset,
                              f32 *out_x, f32 *out_y);

//
//
//

/**
 * @brief Install the scroll physics hook every scrollable widget shares.
 * @details One hook covers every view, so momentum is consumer-owned motion
 * rather than a widget feature. Passing a null function removes it and returns
 * scrolling to plain clamped writes.
 *
 * @param cheese The cheese context.
 * @param fn The hook, or null to clear it.
 * @param userdata State handed to the hook on every call.
 */
void cheese_scroll_set_physics(cheese_t *cheese, cheese_scroll_physics_fn fn,
                               void *userdata);

#endif // !CHEESE_CORE_SCROLL_H
