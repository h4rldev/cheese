#ifndef CHEESE_CORE_INPUT_H
#define CHEESE_CORE_INPUT_H

/***********************************/

#include <cheese/types.h>

/***********************************/

/**
 * @brief Whether a non-repeat press of @c key happened this frame.
 *
 * @param cheese The cheese context.
 * @param key The key to test.
 *
 * @return True if @c key was pressed this frame.
 */
b32 cheese_key_pressed(const cheese_t *cheese, cheese_key_t key);

//
//
//

/**
 * @brief Number of key events delivered this frame.
 *
 * @param cheese The cheese context.
 *
 * @return The event count.
 */
u32 cheese_key_event_count(const cheese_t *cheese);

//
//
//

/**
 * @brief The key event at @c index, or null.
 *
 * @param cheese The cheese context.
 * @param index Event index, from @c 0 to @ref cheese_key_event_count minus one.
 *
 * @return The event, or null if out of range.
 */
const cheese_key_event_t *cheese_key_event_at(const cheese_t *cheese,
                                              u32 index);

//
//
//

/**
 * @brief The logical width of the window this frame.
 * @details Logical pixels after content scaling; zero outside a frame.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The logical window width in pixels.
 */
f32 cheese_window_width(const cheese_t *cheese);

//
//
//

/**
 * @brief The logical height of the window this frame.
 * @details Logical pixels after content scaling; zero outside a frame.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The logical window height in pixels.
 */
f32 cheese_window_height(const cheese_t *cheese);

//
//
//

/**
 * @brief The active content scale factor.
 * @details Logical-to-device pixel ratio for the current frame, or @c 1.0f
 * when unset.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The content scale factor.
 */
f32 cheese_content_scale(const cheese_t *cheese);

//
//
//

/**
 * @brief Monotonic seconds since the first frame.
 * @details Accumulates non-negative delta times across frames.
 *
 * @param cheese The cheese context, or null.
 *
 * @return Elapsed logical time in seconds.
 */
f32 cheese_time(const cheese_t *cheese);

//
//
//

/**
 * @brief Seconds since the previous frame.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The frame's delta time in seconds.
 */
f32 cheese_delta_time(const cheese_t *cheese);

//
//
//

/**
 * @brief Read the current root-space pointer position.
 * @details Logical coordinates after overlay pointer muting; use
 * @ref cheese_mouse_local for the current transform's local space.
 *
 * @param cheese The cheese context, or null.
 * @param x Receives the x position, or null.
 * @param y Receives the y position, or null.
 */
void cheese_mouse_position(const cheese_t *cheese, f32 *x, f32 *y);

//
//
//

/**
 * @brief Read the true pointer position ignoring overlay muting.
 * @details Logical root-space coordinates as delivered by the window layer.
 *
 * @param cheese The cheese context, or null.
 * @param x Receives the x position, or null.
 * @param y Receives the y position, or null.
 */
void cheese_mouse_raw_position(const cheese_t *cheese, f32 *x, f32 *y);

//
//
//

/**
 * @brief The current mouse button bitmask.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The held button mask, or zero.
 */
u32 cheese_mouse_buttons(const cheese_t *cheese);

//
//
//

/**
 * @brief Mouse buttons that went down this frame.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The pressed button bitmask, or zero.
 */
u32 cheese_mouse_pressed_buttons(const cheese_t *cheese);

//
//
//

/**
 * @brief Mouse buttons that came up this frame.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The released button bitmask, or zero.
 */
u32 cheese_mouse_released_buttons(const cheese_t *cheese);

//
//
//

/**
 * @brief Whether any of the given mouse buttons is held.
 *
 * @param cheese The cheese context, or null.
 * @param button A @c CHEESE_MOUSE_* bitmask.
 *
 * @return True if any requested button is down.
 */
b32 cheese_mouse_down(const cheese_t *cheese, u32 button);

//
//
//

/**
 * @brief Whether any of the given mouse buttons was pressed this frame.
 *
 * @param cheese The cheese context, or null.
 * @param button A @c CHEESE_MOUSE_* bitmask.
 *
 * @return True on a down edge this frame.
 */
b32 cheese_mouse_pressed(const cheese_t *cheese, u32 button);

//
//
//

/**
 * @brief Whether any of the given mouse buttons was released this frame.
 *
 * @param cheese The cheese context, or null.
 * @param button A @c CHEESE_MOUSE_* bitmask.
 *
 * @return True on an up edge this frame.
 */
b32 cheese_mouse_released(const cheese_t *cheese, u32 button);

//
//
//

/**
 * @brief The current keyboard modifier bitmask.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The @c CHEESE_MOD_* mask for this frame.
 */
u32 cheese_key_mods(const cheese_t *cheese);

//
//
//

/**
 * @brief The semantics id currently holding keyboard focus.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The focused semantics id, or zero.
 */
u64 cheese_focus_id(const cheese_t *cheese);

//
//
//

/**
 * @brief The semantics id currently owning keyboard editing.
 *
 * @param cheese The cheese context, or null.
 *
 * @return The editing semantics id, or zero.
 */
u64 cheese_edit_id(const cheese_t *cheese);

//
//
//

/**
 * @brief Request keyboard focus for a semantics id.
 * @details Sets the focus id without ending an active edit.
 *
 * @param cheese The cheese context.
 * @param id The target semantics id.
 */
void cheese_focus_request(cheese_t *cheese, u64 id);

//
//
//

/**
 * @brief Clear keyboard focus and end any active edit.
 *
 * @param cheese The cheese context, or null.
 */
void cheese_focus_clear(cheese_t *cheese);

//
//
//

/**
 * @brief Request keyboard editing ownership for a semantics id.
 * @details Sets the edit id without changing focus; pair with
 * @ref cheese_focus_request when the control should also be focused.
 *
 * @param cheese The cheese context.
 * @param id The target semantics id.
 */
void cheese_edit_request(cheese_t *cheese, u64 id);

//
//
//

/**
 * @brief End the active keyboard edit while keeping focus in place.
 *
 * @param cheese The cheese context, or null.
 */
void cheese_edit_end(cheese_t *cheese);

//
//
//

/**
 * @brief Whether a text widget is editing this frame.
 *
 * @param cheese The cheese context, or null.
 *
 * @return True when an editing buffer was published this frame.
 */
b32 cheese_edit_active(const cheese_t *cheese);

//
//
//

/**
 * @brief Read the editing buffer and caret state published this frame.
 * @details Only valid while @ref cheese_edit_active is true. Outputs are
 * zeroed and null is returned otherwise.
 *
 * @param cheese The cheese context, or null.
 * @param len Receives the buffer length in bytes, or null.
 * @param cursor Receives the caret byte offset, or null.
 * @param anchor Receives the selection anchor byte offset, or null.
 *
 * @return The editing buffer, or null when not editing.
 */
const cstr *cheese_edit_text(const cheese_t *cheese, u32 *len, u32 *cursor,
                             u32 *anchor);

//
//
//

/**
 * @brief Move keyboard focus through the focusable nodes of the tree.
 * @details Walks the current frame's semantics tree in call order (which is
 * preorder). @c dir @c >0 selects the next node, @c <0 the previous; moving
 * past an end wraps. When nothing is focused, moves to the first (or last)
 * focusable.
 *
 * @param cheese The cheese context.
 * @param dir Direction to move (@c +1 next, @c -1 previous).
 */
void cheese_focus_move(cheese_t *cheese, i32 dir);

//
//
//

/**
 * @brief Move focus to the nearest focusable node in a direction.
 * @details Scores candidates by bounds centre: axis distance + twice the
 * off-axis distance. When nothing is focused, the first focusable node wins.
 * Call directly from a custom widget that wants its own arrow keys.
 *
 * @param cheese The cheese context.
 * @param dir The focus direction (see @ref cheese_focus_dir_t).
 */
void cheese_focus_move_dir(cheese_t *cheese, cheese_focus_dir_t dir);

//
//
//

/**
 * @brief Enable/disable automatic spatial arrow-key focus movement (default
 * on).
 *
 * @param cheese The cheese context.
 * @param enabled Whether @ref cheese_focus_arrows moves focus on arrow keys.
 */
void cheese_set_arrow_nav(cheese_t *cheese, b32 enabled);

//
//
//

/**
 * @brief Apply this frame's arrow keys to spatial focus movement.
 * @internal Called from @ref cheese_end; not for consumer use.
 *
 * @param cheese The cheese context.
 */
void cheese_focus_arrows(cheese_t *cheese);

//
//
//

/**
 * @brief Claim the pointer for @c id (on press), recording the press origin.
 * @details Held until the primary button is released (cleared in
 * @ref cheese_begin). Lets a widget keep receiving a drag after the cursor
 * leaves its bounds.
 *
 * @param cheese The cheese context.
 * @param id The widget's identity.
 */
void cheese_capture(cheese_t *cheese, u64 id);

//
//
//

/**
 * @brief Whether @c id currently owns the pointer.
 *
 * @param cheese The cheese context.
 * @param id The widget's identity.
 *
 * @return True if @c id owns the pointer.
 */
b32 cheese_captured(const cheese_t *cheese, u64 id);

#endif // !CHEESE_CORE_INPUT_H
