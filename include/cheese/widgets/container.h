#ifndef CHEESE_WIDGETS_CONTAINER_H
#define CHEESE_WIDGETS_CONTAINER_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Open a styled container at an explicit rect.
 * @details Draws the container background/border, pushes a class scope and a
 * child layout derived from @c layout's flow, anchored at the container's inner
 * origin. Children place into it. Close with @ref cheese_end_container.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The container's descriptor.
 * @param x,y The container's top-left position.
 * @param w,h The container's logical size in pixels. Containers have no
 * intrinsic size; resolve a @ref cheese_size_t with @ref cheese_size_resolve
 * before calling.
 * @param layout The parent layout to derive the child flow from.
 */
void cheese_begin_container(cheese_t *cheese, const cstr *classes,
                            cheese_semantics_t semantics, f32 x, f32 y, f32 w,
                            f32 h, const cheese_layout_t *layout);

//
//
//

/**
 * @brief Open a container placed by the current layout.
 * @details Like @ref cheese_begin_container, but places the container through
 * the current layout (or an active anchor) and applies the resolved style's
 * margins.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The container's descriptor.
 * @param w,h The container's resolved logical size in pixels. Resolve a
 * @ref cheese_size_t with @ref cheese_size_resolve before calling.
 */
void cheese_begin_container_auto(cheese_t *cheese, const cstr *classes,
                                 cheese_semantics_t semantics, f32 w, f32 h);

//
//
//

/**
 * @brief Close a container.
 *
 * @param cheese The cheese context.
 *
 * @see cheese_begin_container, cheese_begin_container_auto
 */
void cheese_end_container(cheese_t *cheese);

//
//
//

/**
 * @brief Open a scrollable viewport: children are offset by
 * @c (-scroll_x, -scroll_y) and clipped to the viewport.
 * @details While the pointer is over the viewport and no inner widget (a nested
 * viewport, list, or text field) took this frame's wheel, the wheel moves the
 * bound offsets by a quarter of the viewport per notch, clamped to the content
 * extent. An axis with no bound value is not scrolled. Direction follows the
 * list: a positive `scroll_y` notch scrolls toward the start.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The viewport's descriptor.
 * @param x,y The viewport's top-left position.
 * @param w,h The viewport's resolved logical size in pixels. Resolve a
 * @ref cheese_size_t with @ref cheese_size_resolve before calling.
 * @param scroll_x,scroll_y Bound scroll offsets in pixels.
 */
void cheese_begin_scroll(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, f32 x, f32 y, f32 w,
                         f32 h, cheese_value_t scroll_x,
                         cheese_value_t scroll_y);

//
//
//

/**
 * @brief Scroll the innermost open viewport so a rect is fully visible.
 *
 * @details Call between @ref cheese_begin_scroll and @ref cheese_end_scroll,
 * passing the rect in the coordinates it was drawn at (the current scrolled
 * space). The viewport's bound scroll values are moved the minimum distance
 * that puts the rect inside, clamped to the content extent, and the change
 * shows up on the next frame. An axis with no bound value is left alone, and
 * the call is a no-op outside a viewport. When the innermost viewport cannot
 * reach the rect because it is already at its clamp, the same rect bubbles out
 * to the next viewport, so a row inside a nested list still scrolls the page.
 *
 * @param cheese The cheese context.
 * @param x,y The rect's top-left, in the current scrolled coordinates.
 * @param w,h The rect's size in pixels.
 *
 * @see cheese_begin_scroll
 */
void cheese_scroll_into_view(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h);

//
//
//

/**
 * @brief Close the viewport opened by @ref cheese_begin_scroll.
 * @details Applies a pending @ref cheese_scroll_into_view reveal, then the
 * frame's wheel notch when the pointer is over the viewport, to the bound
 * scroll values; warns once when content overflows an unbound axis. Finally
 * pops the layout, the clip, the scope, and the semantics node.
 *
 * @param cheese The cheese instance.
 */
void cheese_end_scroll(cheese_t *cheese);

#endif // !CHEESE_WIDGETS_CONTAINER_H
