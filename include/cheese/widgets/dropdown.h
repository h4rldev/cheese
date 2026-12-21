#ifndef CHEESE_WIDGETS_DROPDOWN_H
#define CHEESE_WIDGETS_DROPDOWN_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief An anchored dropdown (combo box) bound to an i32 selection.
 * @details The trigger draws as a button labelled with the current item; a
 * click (or Enter/Space while focused) opens the list, drawn as an overlay
 * (see @ref cheese_overlay) below the trigger. Clicking an item writes the
 * bound @c selected and closes; clicking outside or Escape closes. @c items
 * must stay valid for the frame (literals are fine); @c state is caller-owned
 * and persists the open flag across frames.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The trigger's top-left position.
 * @param w,h The trigger's size (also the popover's width).
 * @param selected The i32 selection binding.
 * @param items The item labels.
 * @param count Number of items.
 * @param state Persistent open flag.
 * @param font The font to render with.
 *
 * @return The (possibly changed) selection.
 */
i32 cheese_dropdown(cheese_t *cheese, const cstr *classes,
                    cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                    cheese_value_t selected, const cstr *const *items,
                    u32 count, cheese_popup_t *state, cheese_font_t *font);

//
//
//

/**
 * @brief An anchored dropdown with descriptor items and optional row/content
 * customization.
 * @details Like @ref cheese_dropdown, but each item is a
 * @ref cheese_dropdown_item_t, so rows can be disabled, be separators, carry
 * userdata, or supply a @ref cheese_dropdown_item_fn that paints custom row
 * content. The trigger reserves room for the chevron, which can be replaced
 * with `"dropdown/chevron"` (see @ref cheese_dropdown_set_chevron). A panel
 * taller than `"dropdown/panel/max_height"` scrolls with the wheel; an open
 * panel flips above the trigger when there is more room above than below.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The trigger's top-left position.
 * @param w,h The trigger's size (also the popover's width).
 * @param selected The i32 selection binding.
 * @param items The item descriptors.
 * @param count Number of item descriptors.
 * @param state Persistent open/close and scroll state.
 * @param font The font to render with.
 *
 * @return The (possibly changed) selection.
 *
 * @see cheese_dropdown
 */
i32 cheese_dropdown_ex(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                       cheese_value_t selected,
                       const cheese_dropdown_item_t *items, u32 count,
                       cheese_popup_t *state, cheese_font_t *font);

//
//
//

/**
 * @brief A dropdown placed by the current layout, filling its width.
 * @details Places the trigger with the current layout and draws it like
 * @ref cheese_dropdown.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param selected The i32 selection binding.
 * @param items The item labels.
 * @param count Number of items.
 * @param state The caller-owned popup state.
 * @param font The font to render with.
 *
 * @return The (possibly changed) selection.
 */
i32 cheese_dropdown_auto(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, cheese_value_t selected,
                         const cstr *const *items, u32 count,
                         cheese_popup_t *state, cheese_font_t *font);

//
//
//

/**
 * @brief Set the dropdown panel padding.
 * @details Sets the widget-owned `"dropdown/panel/pad"` property on @p style.
 * It pads the panel around the rows and sets the panel height; the default is
 * 4.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The padding in logical pixels.
 */
void cheese_dropdown_set_panel_pad(cheese_t *cheese, cheese_style_t *style,
                                   f32 pad);

//
//
//

/**
 * @brief Set the dropdown row's vertical padding.
 * @details Sets the widget-owned `"dropdown/row/pad_y"` property on @p style.
 * The row height is the font line height plus twice this value; the default is
 * 4.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param pad The padding in logical pixels.
 */
void cheese_dropdown_set_row_pad(cheese_t *cheese, cheese_style_t *style,
                                 f32 pad);

//
//
//

/**
 * @brief Set the dropdown panel's maximum height.
 * @details Sets the widget-owned `"dropdown/panel/max_height"` property on
 * @p style. A value greater than zero caps the panel height and makes its rows
 * scroll vertically with the wheel; zero or absent leaves the panel unlimited.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param max_height The maximum panel height in logical pixels, or 0 for none.
 */
void cheese_dropdown_set_panel_max_height(cheese_t *cheese,
                                          cheese_style_t *style,
                                          f32 max_height);

//
//
//

/**
 * @brief Set the dropdown chevron mark painter.
 * @details Sets the widget-owned `"dropdown/chevron"` property on @p style.
 * The callback receives the chevron rect, resolved trigger style and ink, and
 * @c active set to whether the popup is open; returning false keeps the
 * built-in chevron. A null @p painter.draw clears the property.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param painter The mark callback and its userdata.
 */
void cheese_dropdown_set_chevron(cheese_t *cheese, cheese_style_t *style,
                                 cheese_mark_painter_t painter);

#endif // !CHEESE_WIDGETS_DROPDOWN_H
