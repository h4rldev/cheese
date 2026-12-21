#ifndef CHEESE_WIDGETS_TABS_H
#define CHEESE_WIDGETS_TABS_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief A horizontal tab header bound to an i32 selection.
 * @details Draws one tab per label and writes the clicked (or Enter/Space
 * activated, while focused) index to the bound @c selected. It is only the
 * header: the caller switches on the returned index and draws the tab's content
 * itself, so any content works. Each tab emits a `TAB` node (`CHECKED` when
 * selected). Tabs are content-sized, then stretched to fill @c w when there is
 * room.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The bar's top-left position.
 * @param w,h The bar's size (0 @c w = content width).
 * @param selected The i32 selection binding.
 * @param labels The tab labels.
 * @param count Number of tabs.
 * @param font The font to render with.
 *
 * @return The (possibly changed) selection.
 */
i32 cheese_tab_bar(cheese_t *cheese, const cstr *classes,
                   cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                   cheese_value_t selected, const cstr *const *labels,
                   u32 count, cheese_font_t *font);

//
//
//

/**
 * @brief A horizontal tab header with descriptor items and optional custom tab
 * content.
 * @details Like @ref cheese_tab_bar, but each tab is a @ref cheese_tab_item_t
 * carrying a label and an optional @ref cheese_tab_item_fn that paints custom
 * content (an icon, a badge, or anything else) inside the tab's padded content
 * rect. Per-tab hover, pressed, and focus state comes from
 * @ref cheese_widget_style; left and right padding are honoured independently.
 * The selected indicator draws through @ref cheese_draw_bg on the resolved
 * style (so `"bg/paint"`, gradients, radius, and shadows apply) and can be
 * replaced with `"tabs/indicator/painter"` (see
 * @ref cheese_tabs_set_indicator_painter).
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The bar's top-left position.
 * @param w,h The bar's size (0 @c w = content width).
 * @param selected The i32 selection binding.
 * @param items The tab descriptors.
 * @param count Number of tabs.
 * @param font The font to render with.
 *
 * @return The (possibly changed) selection.
 *
 * @see cheese_tab_bar
 */
i32 cheese_tab_bar_ex(cheese_t *cheese, const cstr *classes,
                      cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                      cheese_value_t selected, const cheese_tab_item_t *items,
                      u32 count, cheese_font_t *font);

//
//
//

/**
 * @brief A tab bar placed by the current layout, filling its width.
 * @details Places the bar with the current layout and draws it like
 * @ref cheese_tab_bar.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param selected The i32 selection binding.
 * @param labels The tab labels.
 * @param count Number of tabs.
 * @param font The font to render with.
 *
 * @return The (possibly changed) selection.
 *
 * @see cheese_tab_bar
 */
i32 cheese_tab_bar_auto(cheese_t *cheese, const cstr *classes,
                        cheese_semantics_t semantics, cheese_value_t selected,
                        const cstr *const *labels, u32 count,
                        cheese_font_t *font);

//
//
//

/**
 * @brief Set the selected tab's gradient.
 * @details Sets the widget-owned `"tabs/selected/gradient"` property on
 * @p style; the selected tab's background draws it instead of its flat color.
 * Hover and unselected tabs keep the core `"bg/gradient"`, so a background
 * gradient never colors the selected tab. The gradient spans the tab rect.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param gradient The four-corner gradient.
 */
void cheese_tabs_set_selected_gradient(cheese_t *cheese, cheese_style_t *style,
                                       cheese_gradient_t gradient);

//
//
//

/**
 * @brief Set the selected tab's background opacity.
 * @details Sets the widget-owned `"tabs/selected/opacity"` property on
 * @p style. It falls back to the core `"opacity"` when absent.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The opacity multiplier.
 */
void cheese_tabs_set_selected_opacity(cheese_t *cheese, cheese_style_t *style,
                                      f32 opacity);

//
//
//

/**
 * @brief Set the unselected tabs' background opacity.
 * @details Sets the widget-owned `"tabs/background/opacity"` property on
 * @p style. It falls back to the core `"opacity"` when absent.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param opacity The opacity multiplier.
 */
void cheese_tabs_set_background_opacity(cheese_t *cheese, cheese_style_t *style,
                                        f32 opacity);

//
//
//

/**
 * @brief Set the minimum tab width.
 * @details Sets the widget-owned `"tabs/tab/min_width"` property on @p style.
 * Tabs never shrink below it; the default is 24.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param min_width The minimum width in logical pixels.
 */
void cheese_tabs_set_tab_min_width(cheese_t *cheese, cheese_style_t *style,
                                   f32 min_width);

//
//
//

/**
 * @brief Set the selected-tab indicator height.
 * @details Sets the widget-owned `"tabs/indicator/height"` property on
 * @p style. The indicator sits on the tab's bottom edge; the default is 2.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param height The indicator height in logical pixels.
 */
void cheese_tabs_set_indicator_height(cheese_t *cheese, cheese_style_t *style,
                                      f32 height);

//
//
//

/**
 * @brief Set the selected-tab indicator color.
 * @details Sets the widget-owned `"tabs/indicator/color"` property on
 * @p style. It falls back to the resolved `"focus_ring/color"` (or white).
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param color The indicator color.
 */
void cheese_tabs_set_indicator_color(cheese_t *cheese, cheese_style_t *style,
                                     cheese_color_t color);

//
//
//

/**
 * @brief Set the selected-tab indicator corner radius.
 * @details Sets the widget-owned `"tabs/indicator/radius"` property on
 * @p style. The default is 0 (square indicator); the radius applies uniformly
 * to the indicator's corners.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param radius The corner radius in logical pixels.
 */
void cheese_tabs_set_indicator_radius(cheese_t *cheese, cheese_style_t *style,
                                      f32 radius);

//
//
//

/**
 * @brief Set the selected-tab indicator painter.
 * @details Sets the widget-owned `"tabs/indicator/painter"` property on
 * @p style. The callback receives the indicator rect, resolved indicator style
 * and ink, with @c active true and @c CHEESE_STATE_CHECKED set; returning
 * false keeps the default `cheese_draw_bg` fill. A null @p painter.draw clears
 * the property.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param painter The mark callback and its userdata.
 */
void cheese_tabs_set_indicator_painter(cheese_t *cheese, cheese_style_t *style,
                                       cheese_mark_painter_t painter);

#endif // !CHEESE_WIDGETS_TABS_H
