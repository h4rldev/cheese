#ifndef CHEESE_WIDGETS_TABLE_H
#define CHEESE_WIDGETS_TABLE_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Measure the height a table header would take.
 * @details Resolves @p classes (and the built-in `CHEESE_ROLE_DROPDOWN` role)
 * and returns the header height, so the caller can place the body directly
 * below it: `body_y = header_y + cheese_table_header_height(...)`. The height
 * is the `"table/header/height"` property when set above zero, otherwise the
 * tallest column's line height plus twice `"table/header/row_pad_y"` (4
 * logical pixels by default). A column's line height uses its own @c font and
 * @c font_size, falling back to @p font and the resolved style size; a column
 * with no font contributes no line height, so a textless header is just its
 * vertical padding.
 *
 * @param cheese The cheese context.
 * @param classes The header's style classes, or null.
 * @param count Number of columns in @p cols and @p col_x.
 * @param cols The column descriptors, or null for a textless header.
 * @param count The column count.
 * @param font The header font, or null for a textless header.
 *
 * @pre @c cheese must be valid and cannot be null.
 *
 * @return The header height in logical pixels.
 */
f32 cheese_table_header_height(cheese_t *cheese, const cstr *classes,
                               const cheese_table_col_t *cols, u32 count,
                               cheese_font_t *font);

//
//
//

/**
 * @brief The inner rectangle of one column, on a table row.
 * @details Takes the same `col_x` prefix table the header uses, so a custom
 * cell can never drift from its column, and insets it by the resolved
 * `"table/pad_x"` on both sides (the padding is skipped when it would swallow
 * the column). Call it instead of @ref cheese_table_cell when the cell holds
 * something other than text: an icon, a bar, a nested widget, or a custom
 * draw. The header's labels use the same inset.
 *
 * @param cheese The cheese context.
 * @param style The resolved cell style (for the padding).
 * @param col_x Prefix table of `count + 1` x offsets, as for the header.
 * @param count The column count.
 * @param index The column; out of range fails.
 * @param x The row's left edge.
 * @param out_x Set to the cell's left edge.
 * @param out_w Set to the cell's width.
 *
 * @return True when the column exists and has a positive width.
 */
b32 cheese_table_cell_rect(cheese_t *cheese, const cheese_style_t *style,
                           const f32 *col_x, u32 count, u32 index, f32 x,
                           f32 *out_x, f32 *out_w);

//
//
//

/**
 * @brief Draw one cell's text inside its column.
 * @details Clips to the cell rectangle from @ref cheese_table_cell_rect and
 * draws the run with @ref cheese_draw_text_box, so the style used to measure
 * and the style used to draw are the same, and the label sits where the
 * header puts its own. Horizontal alignment is direction-aware, so a
 * right-to-left run follows the style's `"text/direction"`; both alignments
 * are the caller's choice, which is what lets one call serve a centred
 * one-line cell and a top-aligned wrapped one.
 *
 * A caller draws its rows through @ref cheese_list (or its own loop) and calls
 * this once per visible cell; the header is drawn separately with
 * @ref cheese_table_header over the same offsets.
 *
 * @param cheese The cheese context.
 * @param style The resolved cell style.
 * @param col_x Prefix table of `count + 1` x offsets, as for the header.
 * @param count The column count.
 * @param index The column to draw in; ignored when it is out of range.
 * @param x,y The row's left edge and top.
 * @param h The row height.
 * @param text The cell text, clipped to the column.
 * @param font The cell font.
 * @param color The cell color.
 * @param align_x The horizontal alignment inside the column.
 * @param align_y The vertical alignment inside the row.
 */
void cheese_table_cell(cheese_t *cheese, const cheese_style_t *style,
                       const f32 *col_x, u32 count, u32 index, f32 x, f32 y,
                       f32 h, const string *text, cheese_font_t *font,
                       cheese_color_t color, cheese_alignment_t align_x,
                       cheese_alignment_t align_y);

//
//
//

/**
 * @brief Draw a table header and report the pressable column activated this
 * frame.
 * @details Draws the resolved background and border, then each visible column:
 * a pressable column gets the widget seam's interaction (hover/pressed fill,
 * `CHEESE_ROLE_BUTTON` semantics, pointer cursor, focus ring, and Tab plus
 * Enter/Space activation) and its press is reported; a non-pressable column
 * gets its label and a `CHEESE_ROLE_LABEL` semantic only, so the caller can
 * draw its own widget in that rect. A column with @ref
 * cheese_table_col_t::content calls that hook with its padded inner cell rect
 * instead of drawing the default label. Every column's label is clipped to that
 * column and aligned by its @ref cheese_table_col_t::align_x override when
 * present, otherwise by the resolved `"text/align"` property. Columns are the
 * same x offsets the caller uses for its cells, so the header cannot drift
 * from the rows.
 *
 * When @p widths is non-null the header also supports drag-to-resize: hovering
 * within `"table/resize/grab"` px of an internal column boundary requests
 * @ref CHEESE_CURSOR_RESIZE_EW, and a left press there starts a drag instead of
 * pressing the column. While the drag is held the column left of the boundary
 * is written as its starting width plus the pointer's horizontal travel, never
 * below `"table/column/min_width"`. The written width takes effect when the
 * caller rebuilds @p col_x from @p widths next frame, so the header never
 * reflows mid-drag. A resize press is not a column activation and reports -1.
 *
 * A column whose rect lies entirely outside `[x, x + w]` is skipped. A
 * left-press edge inside the header records the column under the pointer in
 * @c state->pressed (and its frame in @c state->frame), pressable or not; a
 * held press is not a new click, and @c state->pressed is cleared to `-1` on
 * every frame where the left button is not held.
 *
 * The header is not an overlay: it draws inline and never mutes the pointer.
 *
 * @param cheese The cheese context.
 * @param classes The header's style classes, or null.
 * @param state The caller-owned header state.
 * @param x,y,w,h The header rect; pass @ref cheese_table_header_height as @c h,
 * or a non-positive value to have it measured here.
 * @param col_x Prefix table of `count + 1` x offsets: `col_x[0]` is column 0's
 * left edge relative to @p x, `col_x[i]` column @c i's, and `col_x[count]` the
 * table width. It must be non-decreasing with `col_x[0] == 0`.
 * @param cols The column descriptors, or null for no labels and no pressable
 * columns. The array must hold @p count entries.
 * @param widths Caller-owned array of @p count column widths, mutated while a
 * resize drag is held, or null to disable resizing. The caller rebuilds
 * @p col_x from it on the next frame.
 * @param font The header font, or null for a textless header.
 *
 * @pre
 * - @c cheese must be valid and cannot be null.
 * - @c state must be valid and cannot be null.
 * - @c col_x must be valid and hold `count + 1` entries when @c count is
 * non-zero.
 *
 * @return The pressable column index activated this frame, or -1.
 */
i32 cheese_table_header(cheese_t *cheese, const cstr *classes,
                        cheese_table_t *state, f32 x, f32 y, f32 w, f32 h,
                        const f32 *col_x, u32 count,
                        const cheese_table_col_t *cols, f32 *widths,
                        cheese_font_t *font);

//
//
//

/**
 * @brief Set the horizontal padding between a column edge and its label.
 * @details Writes the widget-owned `"table/header/pad_x"` property on @p style,
 * in pixels; absent, it is 8 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The horizontal padding in pixels.
 */
void cheese_table_set_pad_x(cheese_t *cheese, cheese_style_t *style, f32 pad);

//
//
//

/**
 * @brief Set the vertical padding above and below a table header's labels.
 * @details Writes the widget-owned `"table/header/row_pad_y"` property on
 * @p style, in pixels; absent, it is 4 px. The padding is added twice to the
 * measured header height.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The vertical padding in pixels.
 */
void cheese_table_set_row_pad_y(cheese_t *cheese, cheese_style_t *style,
                                f32 pad);

//
//
//

/**
 * @brief Set a table header's height, overriding the measured height.
 * @details Writes the widget-owned `"table/header/height"` property on
 * @p style, in pixels. A value above zero wins over the measured line height
 * plus padding; zero or absent measures the header from its columns.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param height The header height in pixels, or 0 to measure it.
 */
void cheese_table_set_height(cheese_t *cheese, cheese_style_t *style,
                             f32 height);

//
//
//

/**
 * @brief Set the half-width of a column boundary's resize hit zone.
 * @details Writes the widget-owned `"table/resize/grab"` property on @p style,
 * in pixels; absent, it is 4 px. A pointer within this distance of an internal
 * column boundary hovers and starts a resize drag on that boundary.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param grab The half-width of the hit zone in pixels.
 */
void cheese_table_set_resize_grab(cheese_t *cheese, cheese_style_t *style,
                                  f32 grab);

//
//
//

/**
 * @brief Set the smallest width a resize drag may give a column.
 * @details Writes the widget-owned `"table/column/min_width"` property on
 * @p style, in pixels; absent, it is 24 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param width The minimum column width in pixels.
 */
void cheese_table_set_min_width(cheese_t *cheese, cheese_style_t *style,
                                f32 width);

//
//
//

/**
 * @brief Set the vertical inset of a header column divider.
 * @details Writes `"table/divider/inset"` (F32), the distance each divider
 * stops from the header top and bottom; absent, 4 px. Negative values clamp
 * to zero, and an inset past half the header height clamps to the midpoint.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param inset The inset in logical pixels.
 */
void cheese_table_set_divider_inset(cheese_t *cheese, cheese_style_t *style,
                                    f32 inset);

//
//
//

/**
 * @brief Set the thickness of a header column divider.
 * @details Writes `"table/divider/width"` (F32); absent, 1 px. Zero hides the
 * divider; negative values clamp to zero.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param width The divider thickness in logical pixels.
 */
void cheese_table_set_divider_width(cheese_t *cheese, cheese_style_t *style,
                                    f32 width);

//
//
//

/**
 * @brief Set the thickness of a hovered or dragged header divider.
 * @details Writes `"table/divider/hot_width"` (F32); absent, 2 px. Negative
 * values clamp to zero.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param width The hot divider thickness in logical pixels.
 */
void cheese_table_set_divider_hot_width(cheese_t *cheese, cheese_style_t *style,
                                        f32 width);

//
//
//

/**
 * @brief Set the header background color override.
 * @details Writes `"table/header/bg"` (COLOR); when present it overrides the
 * resolved style background, and when absent the style background is used,
 * falling back to opaque white.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The header background color.
 */
void cheese_table_set_header_bg(cheese_t *cheese, cheese_style_t *style,
                                cheese_color_t color);

#endif // !CHEESE_WIDGETS_TABLE_H
