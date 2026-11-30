#ifndef CHEESE_WIDGETS_SPLITTER_H
#define CHEESE_WIDGETS_SPLITTER_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Draw a drag divider and resize the first pane with it.
 * @details A press inside `x,y,w,h` captures the pointer, and each frame while
 * the button is held writes `offset` as the first pane's extent along @p axis,
 * clamped to `[min, max]`. The divider requests @ref CHEESE_CURSOR_RESIZE_EW or
 * @ref CHEESE_CURSOR_RESIZE_NS while hovered or dragged, and draws the resolved
 * style's background, and border with state layers, so it is themed through
 * classes or the surrounding style scope like any surface.
 *
 * Because it captures on press, a drag that starts on the divider never starts
 * a text selection. There is no keyboard resize, and no double-click reset: the
 * divider is not a keyboard stop (its role is @ref CHEESE_ROLE_NONE), so Tab
 * order is unaffected.
 *
 * The offset is written only while dragging; a caller whose window shrank must
 * clamp the value it reads for layout.
 *
 * @param cheese The cheese context.
 * @param classes Style classes applied to the divider, or null.
 * @param state The caller-owned drag state.
 * @param semantics The divider's descriptor.
 * @param axis Which way the panes are divided.
 * @param x,y,w,h The divider's rect in the current space.
 * @param offset The first pane's extent along @p axis, in logical pixels.
 * @param min The smallest extent @p offset may take.
 * @param max The largest extent @p offset may take.
 *
 * @pre
 * - @c cheese and @c state must be valid and cannot be null.
 * - @c w and @c h must be positive; a non-positive rect draws nothing.
 */
void cheese_splitter(cheese_t *cheese, const cstr *classes,
                     cheese_splitter_t *state, cheese_semantics_t semantics,
                     cheese_splitter_axis_t axis, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t offset, f32 min, f32 max);

#endif // !CHEESE_WIDGETS_SPLITTER_H
