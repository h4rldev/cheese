#ifndef CHEESE_CORE_OVERLAY_H
#define CHEESE_CORE_OVERLAY_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Queue a deferred draw at the top of the z-order.
 * @details The callback runs at @ref cheese_end, after the widget tree, with a
 * clip reset to the overlay's rect and a fresh layout anchored at its top-left.
 * Use it for anything that must escape its parent's clip and draw above its
 * siblings (popovers, menus, dropdowns, dialogs); the callback may use
 * containers and the normal widget API.
 *
 * The overlay's bounds block pointer input to the tree beneath it on the next
 * frame: while the pointer sits over an overlay the main pass sees a muted
 * cursor, so hit-test inside the callback with @ref cheese_mouse_raw_position
 * instead.
 *
 * @param cheese The cheese context.
 * @param x,y The overlay's top-left position.
 * @param w,h The overlay's size; content is clipped to it.
 * @param draw The deferred draw callback.
 * @param userdata Passed through to @c draw.
 *
 * @pre @c cheese must be valid and cannot be null.
 * @pre @c draw must be valid and cannot be null.
 */
void cheese_overlay(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                    cheese_overlay_draw_fn draw, void *userdata);

//
//
//

/**
 * @brief Queue a deferred draw that does not block the pointer beneath it.
 * @details Exactly like @ref cheese_overlay (same z-order, same clip, same
 * layout), except the rect is never published as the frame's overlay bounds, so
 * the pointer keeps reaching the tree underneath. Use it for anything that
 * follows the cursor or mirrors content the pointer must keep interacting with
 * (drag ghosts, hover previews, tooltips); a popover that must swallow clicks
 * belongs to @ref cheese_overlay instead.
 *
 * @param cheese The cheese context.
 * @param x,y The overlay's top-left position.
 * @param w,h The overlay's size; content is clipped to it.
 * @param draw The deferred draw callback.
 * @param userdata Passed through to @c draw.
 *
 * @pre @c cheese must be valid and cannot be null.
 * @pre @c draw must be valid and cannot be null.
 */
void cheese_overlay_passthrough(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                                cheese_overlay_draw_fn draw, void *userdata);

//
//
//

/**
 * @brief Queue a modal overlay: a full-window scrim that occludes all input.
 * @details Like @ref cheese_overlay, but the queued draw is registered over the
 * whole window (so the tree beneath is fully blocked next frame) and a dimming
 * scrim is drawn first. @c x,y,w,h is the modal panel; the callback receives a
 * window-sized layout and can read the panel through @ref cheese_modal_rect
 * (or draw arbitrary content inside or outside it).
 *
 * The scrim resolves @ref CHEESE_ROLE_NONE with @c classes, so a class
 * carrying @ref bg_color, and/or @ref bg/blur styles it (a backdrop-blurred
 * scrim included); with no background it falls back to a flat half-transparent
 * black.
 *
 * @param cheese The cheese context.
 * @param classes The scrim's style classes, or null.
 * @param x,y The panel's top-left position.
 * @param w,h The panel's size.
 * @param draw The deferred draw callback.
 * @param userdata Passed through to @c draw.
 *
 * @pre @c cheese must be valid and cannot be null.
 * @pre @c draw must be valid and cannot be null.
 */
void cheese_overlay_modal(cheese_t *cheese, const cstr *classes, f32 x, f32 y,
                          f32 w, f32 h, cheese_overlay_draw_fn draw,
                          void *userdata);

//
//
//

/**
 * @brief Read the current modal's panel rect.
 * @details Valid while a modal overlay callback runs; returns an empty rect
 * outside a modal callback.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The topmost modal panel rect, or an empty rect.
 */
cheese_rect_t cheese_modal_rect(const cheese_t *cheese);

//
//
//

/**
 * @brief Mark a popup open (stamping the frame).
 * @details Use this rather than writing @c popup.open directly, so
 * @ref cheese_popup_dismissed can tell the opening frame apart and avoid
 * dismissing on it.
 *
 * @param cheese The cheese context.
 * @param popup The popup's state.
 */
void cheese_popup_open(cheese_t *cheese, cheese_popup_t *popup);

//
//
//

/**
 * @brief Mark a popup closed.
 *
 * @param popup The popup's state.
 */
void cheese_popup_close(cheese_popup_t *popup);

//
//
//

/**
 * @brief Close a popup from inside its overlay callback.
 * @details Closes the popup and clears this frame's pointer block for the
 * active overlay, so the next frame's click is not swallowed by a panel that
 * just closed. Prefer this over @ref cheese_popup_close inside an overlay
 * callback.
 *
 * @param cheese The cheese context, or null.
 * @param popup The popup to close, or null.
 */
void cheese_popup_dismiss(cheese_t *cheese, cheese_popup_t *popup);

//
//
//

/**
 * @brief Test whether an open popup should dismiss this frame.
 * @details The behaviour every popover repeats: Escape, a click outside
 * @c bounds, and the open-this-frame guard. Call it from the popup's overlay
 * draw callback (where the cursor is live) with the popup's screen rect. On a
 * dismissal it clears @c popup->open and returns True.
 *
 * @param cheese The cheese context.
 * @param popup The popup's state.
 * @param bounds The popup's screen rect.
 *
 * @return True if the popup was dismissed this frame.
 */
b32 cheese_popup_dismissed(cheese_t *cheese, cheese_popup_t *popup,
                           cheese_rect_t bounds);

//
//
//

/**
 * @brief Run and clear the queued overlays.
 * @details Called by @ref cheese_end; the consumer never calls it directly.
 *
 * @internal
 *
 * @param cheese The cheese context.
 */
void cheese_overlay_flush(cheese_t *cheese);

#endif // !CHEESE_CORE_OVERLAY_H
