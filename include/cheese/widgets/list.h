#ifndef CHEESE_WIDGETS_LIST_H
#define CHEESE_WIDGETS_LIST_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief A virtualized vertical list bound to a scroll offset.
 * @details Only the rows intersecting the viewport are drawn (via @c
 * draw_item), so the item count can be large. Every row is @c row_height tall;
 * for uneven rows use @ref cheese_list_variable. The wheel scrolls when the
 * pointer is over the viewport (positive @c scroll_y scrolls toward the start);
 * @c scroll_y is clamped to the content. It emits a `CONTAINER` node around the
 * visible rows; rows may emit their own semantics from @c draw_item.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The viewport's top-left position.
 * @param w,h The viewport's size.
 * @param scroll_y Bound vertical scroll offset in pixels.
 * @param count Number of items.
 * @param row_height The fixed row height in pixels.
 * @param draw_item Draws one visible row (its widget scope, rect, and
 * semantics name), or null to skip drawing.
 * @param userdata Passed through to @c draw_item.
 *
 * @return The clicked row index, or -1.
 */
i32 cheese_list(cheese_t *cheese, const cstr *classes,
                cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                cheese_value_t scroll_y, u32 count, f32 row_height,
                cheese_list_item_fn draw_item, void *userdata);

//
//
//

/**
 * @brief A virtualized vertical list with caller-supplied, uneven row heights.
 * @details Only the rows intersecting the viewport are drawn (via @c
 * draw_item), so the item count can be large. Row geometry comes from a
 * `count + 1` prefix-offset table: `offsets[i]` is row `i`'s top edge in
 * content space and `offsets[count]` is the content height, so a row's height
 * is `offsets[i + 1] - offsets[i]`. The table must be non-decreasing with
 * `offsets[0] == 0`; the caller owns it and may cache it, rebuilding it only
 * when the data or the layout width changes. Section headers, dividers, and
 * wrapped rows are one tall (or short) entry each, and a row's rect is both its
 * draw box and its hover/click box. The wheel scrolls a quarter viewport per
 * notch when the pointer is over the viewport; @c scroll_y is clamped to
 * `offsets[count]`. It emits a `CONTAINER` node around the visible rows; rows
 * may emit their own semantics from @c draw_item.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The viewport's top-left position.
 * @param w,h The viewport's size.
 * @param scroll_y Bound vertical scroll offset in pixels.
 * @param count Number of items; must be greater than zero.
 * @param offsets Row prefix offsets, `count + 1` non-decreasing entries with
 * `offsets[0] == 0`.
 * @param draw_item Draws one visible row (its widget scope, rect, and
 * semantics name), or null to skip drawing.
 *
 * @return The clicked row index, or -1 (also when @p offsets is null or
 * @p count is zero).
 */
i32 cheese_list_variable(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, f32 x, f32 y, f32 w,
                         f32 h, cheese_value_t scroll_y, u32 count,
                         const f32 *offsets, cheese_list_item_fn draw_item,
                         void *userdata);

//
//
//

/**
 * @brief A uniform-height list placed by the current layout (fills width,
 * height from layout).
 * @details Places the list with the current layout and draws it like
 * @ref cheese_list.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param scroll_y Bound vertical scroll offset in pixels.
 * @param count Number of items.
 * @param row_height The fixed row height in pixels.
 * @param draw_item Draws one visible row (its widget scope, rect, and
 * semantics name), or null to skip drawing.
 * @param userdata Passed through to @c draw_item.
 *
 * @return The clicked row index, or -1.
 */
i32 cheese_list_auto(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, cheese_value_t scroll_y,
                     u32 count, f32 row_height, cheese_list_item_fn draw_item,
                     void *userdata);

//
//
//

/**
 * @brief An uneven-height list placed by the current layout (fills width,
 * height from layout).
 * @details Places the list with the current layout and draws it like
 * @ref cheese_list_variable.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param scroll_y Bound vertical scroll offset in pixels.
 * @param count Number of items; must be greater than zero.
 * @param offsets Row prefix offsets, `count + 1` non-decreasing entries with
 * `offsets[0] == 0`.
 * @param draw_item Draws one visible row (its widget scope, rect, and
 * semantics name), or null to skip drawing.
 *
 * @return The clicked row index, or -1 (also when @p offsets is null or
 * @p count is zero).
 */
i32 cheese_list_variable_auto(cheese_t *cheese, const cstr *classes,
                              cheese_semantics_t semantics,
                              cheese_value_t scroll_y, u32 count,
                              const f32 *offsets, cheese_list_item_fn draw_item,
                              void *userdata);

//
//
//

/**
 * @brief Set the wheel scroll step for a list.
 * @details Writes the widget-owned `"list/wheel_step"` property on @p style,
 * in logical pixels per wheel notch. When absent, a uniform list uses
 * `max(row_height * 3, h * 0.25)` and a variable list uses `h * 0.25`.
 * Negative values clamp to zero.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param step The scroll step in pixels.
 */
void cheese_list_set_wheel_step(cheese_t *cheese, cheese_style_t *style,
                                f32 step);

#endif // !CHEESE_WIDGETS_LIST_H
