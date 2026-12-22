#ifndef CHEESE_CORE_LAYOUT_H
#define CHEESE_CORE_LAYOUT_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief The zero/base layout.
 *
 * @return A layout with a zero box, horizontal flow, spacing 4, and start
 * alignment.
 */
cheese_layout_t cheese_layout_default(void);

//
//
//

/**
 * @brief Build a horizontal flow layout.
 * @details Starts from @ref cheese_layout_default and sets @p spacing, with
 * horizontal flow and @ref CHEESE_SIZE_FIT on the cross axis, so a child keeps
 * its own height unless the caller configures it further.
 *
 * @param spacing The gap between children in logical pixels.
 *
 * @return A new horizontal layout value.
 */
cheese_layout_t cheese_layout_row(f32 spacing);

//
//
//

/**
 * @brief Build a vertical flow layout.
 * @details Starts from @ref cheese_layout_default and sets @p spacing, with
 * vertical flow and @ref CHEESE_SIZE_FIT on the cross axis, so a child keeps
 * its own width unless the caller configures it further.
 *
 * @param spacing The gap between children in logical pixels.
 *
 * @return A new vertical layout value.
 */
cheese_layout_t cheese_layout_column(f32 spacing);

//
//
//

/**
 * @brief Build a horizontal flow layout whose children fill the cross axis.
 * @details Like @ref cheese_layout_row, with the cross-axis size mode set to
 * @ref CHEESE_SIZE_FILL, so each child's height spans the layout's height.
 *
 * @param spacing The gap between children in logical pixels.
 *
 * @return A new horizontal layout value with a filled cross axis.
 */
cheese_layout_t cheese_layout_row_fill(f32 spacing);

//
//
//

/**
 * @brief Build a vertical flow layout whose children fill the cross axis.
 * @details Like @ref cheese_layout_column, with the cross-axis size mode set
 * to @ref CHEESE_SIZE_FILL, so each child's width spans the layout's width.
 *
 * @param spacing The gap between children in logical pixels.
 *
 * @return A new vertical layout value with a filled cross axis.
 */
cheese_layout_t cheese_layout_column_fill(f32 spacing);

//
//
//

/**
 * @brief Reconfigure a layout value as a horizontal flow.
 * @details Copies @p base, preserving its box, origin, container extents,
 * alignments, wrap, columns, and anchor, then sets horizontal flow with
 * @p spacing and @ref CHEESE_SIZE_FIT on the cross axis. A null @p base starts
 * from @ref cheese_layout_default. Every field remains directly readable and
 * writable after the call.
 *
 * @param base The layout to derive from, or null for the default layout.
 * @param spacing The gap between children in logical pixels.
 *
 * @return The derived horizontal layout.
 */
cheese_layout_t cheese_layout_row_from(const cheese_layout_t *base,
                                       f32 spacing);

//
//
//

/**
 * @brief Reconfigure a layout value as a vertical flow.
 * @details Copies @p base, preserving its box, origin, container extents,
 * alignments, wrap, columns, and anchor, then sets vertical flow with
 * @p spacing and @ref CHEESE_SIZE_FIT on the cross axis. A null @p base starts
 * from @ref cheese_layout_default. Every field remains directly readable and
 * writable after the call.
 *
 * @param base The layout to derive from, or null for the default layout.
 * @param spacing The gap between children in logical pixels.
 *
 * @return The derived vertical layout.
 */
cheese_layout_t cheese_layout_column_from(const cheese_layout_t *base,
                                          f32 spacing);

//
//
//

/**
 * @brief Build a sub-layout box that inherits flow settings from a base.
 * @details Copies the base layout's flow, spacing, alignment, wrap, columns,
 * cross-axis mode, and spacing settings, then initializes every geometry field
 * for the new box: @p x, @p y, @p width, @p height, origins, and line cursor.
 * The anchor is reset to @ref CHEESE_ANCHOR_FLOW with zero offsets. A null
 * @p base starts from @ref cheese_layout_default.
 *
 * @param base The layout whose flow settings to inherit, or null.
 * @param x,y The new box's top-left position.
 * @param w,h The new box's width and height.
 *
 * @return The initialized sub-layout.
 */
cheese_layout_t cheese_layout_box(const cheese_layout_t *base, f32 x, f32 y,
                                  f32 w, f32 h);

//
//
//

/**
 * @brief Convert a floating-point rect to an integer screen rect.
 * @details The integer rect covers the float rect: @c x and @c y are floored,
 * the right and bottom edges are ceiled, and the size is the difference. A
 * non-positive width or height becomes zero. This is the explicit core
 * boundary conversion; logical layout, hit-testing, and transforms stay in
 * floating point until they reach an integer ABI field.
 *
 * @param rect The logical float rect.
 *
 * @return The covering integer rect.
 */
cheese_rect_t cheese_rect_from_f32(cheese_rect_f_t rect);

//
//
//

/**
 * @brief Convert an integer screen rect to a floating-point rect.
 *
 * @param rect The integer rect.
 *
 * @return The same bounds as a logical float rect.
 */
cheese_rect_f_t cheese_rect_to_f32(cheese_rect_t rect);

//
//
//

/**
 * @brief The layout currently at the top of the stack.
 * @details Widgets place into this layout via @ref cheese_layout_place.
 *
 * @param cheese The cheese context.
 *
 * @return The current layout.
 */
cheese_layout_t *cheese_current_layout(cheese_t *cheese);

//
//
//

/**
 * @brief Build a fixed-pixel size spec.
 * @details The child keeps this extent whatever its parent's extent is.
 *
 * @param v The extent in logical pixels.
 *
 * @return A @ref cheese_size_t in @c CHEESE_SIZE_FIXED mode.
 */
static inline cheese_size_t cheese_px(f32 v) {
  return (cheese_size_t){.mode = CHEESE_SIZE_FIXED, .value = v};
}

//
//
//

/**
 * @brief Build a proportional size spec.
 * @details The child's extent is @p fraction times its parent's extent on the
 * same axis, so `0.5f` is half the parent.
 *
 * @param fraction The share of the parent extent, where `1.0f` is the whole.
 *
 * @return A @ref cheese_size_t in @c CHEESE_SIZE_PERCENT mode.
 */
static inline cheese_size_t cheese_pct(f32 fraction) {
  return (cheese_size_t){.mode = CHEESE_SIZE_PERCENT, .value = fraction};
}

//
//
//

/** @brief A size spec that fills the parent extent. */
static inline cheese_size_t cheese_fill(void) {
  return (cheese_size_t){.mode = CHEESE_SIZE_FILL};
}

//
//
//

/** @brief A size spec that fits the widget's intrinsic size. */
static inline cheese_size_t cheese_fit(void) {
  return (cheese_size_t){.mode = CHEESE_SIZE_FIT};
}

//
//
//

/**
 * @brief Resolve a size spec against a parent extent and intrinsic size.
 * @details FILL uses @c extent, PERCENT scales @c extent, FIXED uses the
 * spec's value, FIT uses @c intrinsic; the spec's min/max clamp the result.
 *
 * @param size The size spec.
 * @param extent The parent extent along this axis.
 * @param intrinsic The widget's intrinsic size.
 *
 * @return The resolved size.
 */
f32 cheese_size_resolve(cheese_size_t size, f32 extent, f32 intrinsic);

//
//
//

/**
 * @brief Place the next widget in the current layout with already-resolved
 * sizes.
 * @details Computes the widget's rect from the flow cursor and advances the
 * cursor. An anchored layout places at its anchor instead and does not advance
 * the cursor. Flow honours the cross-axis alignment: `align_y` in a horizontal
 * layout and `align_x` in a vertical one, with @c CHEESE_ALIGN_FILL stretching
 * the cross size to the layout's cross extent. The main axis always follows the
 * flow cursor. This function does not resolve a @ref cheese_size_t; use
 * @ref cheese_layout_place_size to resolve FIT, FILL, FIXED, or PERCENT first.
 *
 * @param cheese The cheese context.
 * @param w In/out widget width.
 * @param h In/out widget height.
 * @param out_x,out_y Receives the placed top-left.
 */
void cheese_layout_place(cheese_t *cheese, f32 *w, f32 *h, f32 *out_x,
                         f32 *out_y);

//
//
//

/**
 * @brief Resolve size specs and place the next widget in the current layout.
 * @details Resolves @p width and @p height against the current layout's extent
 * with @ref cheese_size_resolve using @p intrinsic_w and @p intrinsic_h, then
 * places the result through @ref cheese_layout_place. The resolved size is
 * returned after any cross-axis placement adjustment.
 *
 * @param cheese The cheese context.
 * @param width The width size spec.
 * @param height The height size spec.
 * @param intrinsic_w The widget's intrinsic width for @c CHEESE_SIZE_FIT.
 * @param intrinsic_h The widget's intrinsic height for @c CHEESE_SIZE_FIT.
 * @param out_w Receives the resolved and placed width.
 * @param out_h Receives the resolved and placed height.
 * @param out_x,out_y Receives the placed top-left.
 */
void cheese_layout_place_size(cheese_t *cheese, cheese_size_t width,
                              cheese_size_t height, f32 intrinsic_w,
                              f32 intrinsic_h, f32 *out_w, f32 *out_h,
                              f32 *out_x, f32 *out_y);

//
//
//

/**
 * @brief Manually advance the flow cursor by @c w,@c h.
 *
 * @param cheese The cheese context.
 * @param w,h The size to advance by.
 */
void cheese_advance_cursor(cheese_t *cheese, f32 w, f32 h);

//
//
//

/**
 * @brief Compute a widget's position from the layout's alignments.
 * @details Writes the origin for a widget of the given size inside the layout's
 * box (`x`, `y`, `width`, `height`) and, for @c CHEESE_ALIGN_FILL, overwrites
 * the size on that axis so the widget spans the box. @ref cheese_layout_place
 * uses it for the cross axis of a flow layout.
 *
 * @param layout The layout holding the box rect and alignments.
 * @param widget_w The widget width in; the filled width out.
 * @param widget_h The widget height in; the filled height out.
 * @param out_x Receives the widget's x origin.
 * @param out_y Receives the widget's y origin.
 */
void cheese_layout_get_aligned_pos(const cheese_layout_t *layout, f32 *widget_w,
                                   f32 *widget_h, f32 *out_x, f32 *out_y);

//
//
//

/**
 * @brief Set the layout's main axis.
 *
 * @param layout The layout to write.
 * @param horizontal True to place children left to right, false to stack them
 * top to bottom.
 */
void cheese_layout_set_horizontal(cheese_layout_t *layout, b32 horizontal);

//
//
//

/**
 * @brief Set the gap between placed widgets on the main axis.
 *
 * @param layout The layout to write.
 * @param spacing The gap in logical pixels.
 */
void cheese_layout_set_spacing(cheese_layout_t *layout, f32 spacing);

//
//
//

/**
 * @brief Set the cross-axis alignment for x.
 * @details Applies when x is the cross axis, i.e. in a vertical layout;
 * horizontal flow follows its cursor for x.
 *
 * @param layout The layout to write.
 * @param align_x The alignment applied to each child's x origin.
 */
void cheese_layout_set_align_x(cheese_layout_t *layout,
                               cheese_alignment_t align_x);

//
//
//

/**
 * @brief Set the cross-axis alignment for y.
 * @details Applies when y is the cross axis, i.e. in a horizontal layout;
 * vertical flow follows its cursor for y.
 *
 * @param layout The layout to write.
 * @param align_y The alignment applied to each child's y origin.
 */
void cheese_layout_set_align_y(cheese_layout_t *layout,
                               cheese_alignment_t align_y);

//
//
//

/**
 * @brief Enable or disable wrapping.
 *
 * @param layout The layout to write.
 * @param wrap True to start a new line when a child overflows the main extent.
 */
void cheese_layout_set_wrap(cheese_layout_t *layout, b32 wrap);

//
//
//

/**
 * @brief Lay children out in a grid of @c columns.
 * @details Implies wrapping and forces each cell's main-axis size to the column
 * width.
 *
 * @param layout The layout to write.
 * @param columns The column count; values above one turn wrapping on.
 */
void cheese_layout_set_columns(cheese_layout_t *layout, u32 columns);

//
//
//

/**
 * @brief Set the cross-axis size mode (and size for FIXED).
 *
 * @param layout The layout.
 * @param mode FIT | FILL | FIXED.
 * @param size The cross size for FIXED; ignored otherwise.
 */
void cheese_layout_set_cross(cheese_layout_t *layout, cheese_size_mode_t mode,
                             f32 size);

//
//
//

/**
 * @brief Push a layout as the current one for the following widgets.
 * @details The pushed layout re-anchors the child origin at its own position,
 * so the auto-placed widgets lay themselves out into it until the matching
 * @ref cheese_pop_layout.
 *
 * @param cheese The cheese instance.
 * @param layout The layout to install.
 */
void cheese_push_layout(cheese_t *cheese, cheese_layout_t layout);

//
//
//

/**
 * @brief Pop the layout pushed by @ref cheese_push_layout.
 *
 * @param cheese The cheese instance.
 */
void cheese_pop_layout(cheese_t *cheese);

//
//
//

/**
 * @brief Push an anchored child layout over the current one.
 * @details The next widget placed in this layout lands at @c anchor within the
 * parent's content box (inset by @c dx,@c dy) instead of the flow cursor, and
 * leaves that cursor untouched - absolute positioning. Pop with
 * @ref cheese_pop_anchor. Containers reset the anchor for their own children.
 *
 * @param cheese The cheese context.
 * @param anchor The corner/edge to anchor to (@ref CHEESE_ANCHOR_FLOW = none).
 * @param dx,dy Inset from the anchored edges (positive moves inward).
 *
 * @pre @c cheese must be valid and cannot be null.
 */
void cheese_push_anchor(cheese_t *cheese, cheese_anchor_t anchor, f32 dx,
                        f32 dy);

//
//
//

/**
 * @brief Pop the anchor pushed by @ref cheese_push_anchor.
 *
 * @param cheese The cheese instance.
 */
void cheese_pop_anchor(cheese_t *cheese);

#endif // !CHEESE_CORE_LAYOUT_H
