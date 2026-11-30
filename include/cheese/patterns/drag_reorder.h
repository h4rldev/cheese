#ifndef CHEESE_PATTERNS_DRAG_REORDER_H
#define CHEESE_PATTERNS_DRAG_REORDER_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Feed one row to the reorder pattern, in draw order.
 * @details Records the frame's first row (for the gap maths), arms the drag
 * when the primary button goes down inside @c x,y,w,h, and remembers the press
 * offset so the ghost keeps the grabbed point under the pointer. Rows are
 * assumed to share @c h and to be stacked with no gaps (`cheese_list`'s
 * contract); the geometry is in the caller's current space, and the pointer is
 * mapped with @ref cheese_mouse_local to match.
 *
 * Call it before drawing the row, then skip that row's own fill while
 * @c state->dragging && @c state->source == @c index so it reads as lifted out
 * of the list.
 *
 * @param cheese The cheese context.
 * @param state The caller-owned state.
 * @param index The row's index.
 * @param count The total row count.
 * @param x,y,w,h The row's rect in the current space.
 *
 * @pre
 * - @c cheese and @c state must be valid and cannot be null.
 * - @c w and @c h must be positive.
 */
void cheese_drag_reorder_row(cheese_t *cheese, cheese_drag_reorder_t *state,
                             i32 index, i32 count, f32 x, f32 y, f32 w, f32 h);

//
//
//

/**
 * @brief Advance the drag once per frame and commit a drop.
 * @details Applies the drag threshold, moves the ghost with the pointer,
 * resolves the insertion gap from the ghost's centre (clamped to the list), and
 * on release resolves the move. Escape cancels the drag without a move.
 *
 * On the frame it returns True, @c state->move_from / @c state->move_to hold
 * the move to apply to the caller's item array (the existing entry is removed
 * first, so @c move_to is already the post-removal index). A release over the
 * source's own slot, or over the gap right below it, is not a move and returns
 * False.
 *
 * @param cheese The cheese context.
 * @param state The caller-owned state.
 * @param threshold The drag distance in logical pixels that starts the drag.
 *
 * @pre @c cheese and @c state must be valid and cannot be null.
 *
 * @return True on the frame a real move was dropped.
 */
b32 cheese_drag_reorder_frame(cheese_t *cheese, cheese_drag_reorder_t *state,
                              f32 threshold);

#endif // !CHEESE_PATTERNS_DRAG_REORDER_H
