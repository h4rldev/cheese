#ifndef CHEESE_PATTERNS_CONTEXT_MENU_H
#define CHEESE_PATTERNS_CONTEXT_MENU_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Open a context menu with descriptors, custom rows, and keyboard
 * navigation.
 * @details Works like @ref cheese_context_menu but takes item descriptors
 * instead of labels. Each row is a widget-seam item with hover fill, focus
 * ring, and semantics; Up/Down move the active row (skipping disabled rows and
 * separators), and Enter/Space chooses the active row. A descriptor may set a
 * custom content callback, disabled flag, or separator flag. Call
 * @ref cheese_context_menu_open to open the menu at an explicit point.
 *
 * @param cheese The cheese context.
 * @param classes The panel's style classes, or null.
 * @param state The caller-owned menu state.
 * @param anchor The rect a right press must land inside to open the menu.
 * @param items The item descriptors.
 * @param count The item count.
 * @param font The font to measure and draw with, or null for a textless panel.
 *
 * @pre
 * - @c cheese must be valid and cannot be null.
 * - @c state must be valid and cannot be null.
 * - @c items must be valid and cannot be null when @c count is non-zero.
 *
 * @return The item index chosen on the previous frame, or -1.
 */
i32 cheese_context_menu_ex(cheese_t *cheese, const cstr *classes,
                           cheese_context_menu_t *state, cheese_rect_t anchor,
                           const cheese_context_menu_item_t *items, u32 count,
                           cheese_font_t *font);

//
//
//

/**
 * @brief Open a context menu on a right press and draw its item panel.
 * @details Call this every frame for the menu's target, passing the rect the
 * pointer must right-click:
 *
 * - a right press inside @c anchor opens the menu at the pointer (clamped into
 *   the window, inset by the resolved margin), or moves an open menu there;
 * - any other right press closes an open menu;
 * - Escape or a left click outside the panel dismisses it
 *   (@ref cheese_popup_dismissed).
 *
 * The panel is queued this frame and drawn at @ref cheese_end, so a click or
 * keyboard activation on a row is seen after this call returns: the chosen
 * index is returned by the *next* call, and a click wakes the next frame so
 * that call happens. Rows draw through the widget seam with the resolved
 * background, border, hover fill, focus ring, and text; while the pointer is
 * over an enabled row the cursor is @ref CHEESE_CURSOR_POINTER unless the style
 * resolves its own `"cursor"`.
 *
 * @param cheese The cheese context.
 * @param classes The panel's style classes, or null.
 * @param state The caller-owned menu state.
 * @param anchor The rect a right press must land inside to open the menu.
 * @param items The item labels.
 * @param count The item count.
 * @param font The font to measure and draw with, or null for a textless panel.
 *
 * @pre
 * - @c cheese must be valid and cannot be null.
 * - @c state must be valid and cannot be null.
 * - @c items must be valid and cannot be null when @c count is non-zero.
 *
 * @return The item index chosen on the previous frame, or -1.
 */
i32 cheese_context_menu(cheese_t *cheese, const cstr *classes,
                        cheese_context_menu_t *state, cheese_rect_t anchor,
                        const cstr *const *items, u32 count,
                        cheese_font_t *font);

//
//
//

/**
 * @brief Open a context menu at an explicit point.
 * @details Sets the open point, clears any pending pick, resets keyboard focus,
 * and opens the popup. The next @ref cheese_context_menu or
 * @ref cheese_context_menu_ex call draws it clamped into the window.
 *
 * @param cheese The cheese context.
 * @param state The caller-owned menu state.
 * @param x The open point x, in the caller's space.
 * @param y The open point y, in the caller's space.
 *
 * @pre
 * - @c cheese must be valid and cannot be null.
 * - @c state must be valid and cannot be null.
 */
void cheese_context_menu_open(cheese_t *cheese, cheese_context_menu_t *state,
                              f32 x, f32 y);

//
//
//

/**
 * @brief Set the panel padding and the row text inset.
 * @details Writes the widget-owned `"context_menu/pad"` property on @p style,
 * in pixels; absent, it is 4 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The padding in pixels.
 */
void cheese_context_menu_set_pad(cheese_t *cheese, cheese_style_t *style,
                                 f32 pad);

//
//
//

/**
 * @brief Set the vertical padding inside each item row.
 * @details Writes the widget-owned `"context_menu/row_pad_y"` property on
 * @p style, in pixels; absent, it is 4 px. The row height is the line height
 * plus twice this value.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The vertical row padding in pixels.
 */
void cheese_context_menu_set_row_pad(cheese_t *cheese, cheese_style_t *style,
                                     f32 pad);

//
//
//

/**
 * @brief Set the panel's minimum width.
 * @details Writes the widget-owned `"context_menu/min_width"` property on
 * @p style, in pixels; absent, it is 120 px. A wider item label widens the
 * panel past this.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param width The minimum width in pixels.
 */
void cheese_context_menu_set_min_width(cheese_t *cheese, cheese_style_t *style,
                                       f32 width);

#endif // !CHEESE_PATTERNS_CONTEXT_MENU_H
