#ifndef CHEESE_CORE_SHORTCUT_H
#define CHEESE_CORE_SHORTCUT_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Declare a keyboard shortcut for the rest of the frame.
 * @details The binding is frame-scoped: declare it every frame the owning view
 * draws, which is the view's own draw call in immediate mode. Key and
 * modifiers match exactly, so Ctrl+S, S, and Ctrl+Shift+S are three different
 * chords. A binding declared in a deeper style scope shadows one declared
 * outside it on the same chord, and a later declaration shadows an earlier one
 * at the same depth. Auto-repeat is ignored; use
 * @ref cheese_shortcut_bind_repeat when a held chord should fire again. While
 * a text field owns the keyboard (`cheese_t::edit_id` is set) a binding only
 * matches when it requires Ctrl, Alt, or Super, so typing keeps its bare keys.
 * Query with @ref cheese_shortcut in the same frame: the key event and the
 * binding are both frame state.
 *
 * @param cheese The cheese context.
 * @param action Namespaced action name, e.g. "app/quit" (compared by string).
 * @param key The key to match.
 * @param mods The exact @ref cheese_mod_key_t bits to match.
 */
void cheese_shortcut_bind(cheese_t *cheese, const cstr *action,
                          cheese_key_t key, u32 mods);

//
//
//

/**
 * @brief Declare a keyboard shortcut that also accepts auto-repeat.
 * @details Declares a chord exactly as @ref cheese_shortcut_bind does, but a
 * held chord also fires on the repeat events the windowing layer sends, which
 * suits nudges and continuous actions. The repeat policy belongs to the winning
 * binding, so an inner non-repeating binding on the same chord still fires only
 * once.
 *
 * @param cheese The cheese context.
 * @param action Namespaced action name, e.g. "editor/nudge" (compared by
 * string).
 * @param key The key to match.
 * @param mods The exact @ref cheese_mod_key_t bits to match.
 */
void cheese_shortcut_bind_repeat(cheese_t *cheese, const cstr *action,
                                 cheese_key_t key, u32 mods);

//
//
//

/**
 * @brief Whether an action's chord fired this frame.
 * @details Scans this frame's key events for the binding with the highest
 * scope depth (then the latest declaration) that matches the chord, and
 * reports whether its action is @p action. Call it in the same frame the
 * binding was declared.
 *
 * @param cheese The cheese context.
 * @param action The action name to test.
 *
 * @return True when the action's chord fired this frame.
 */
b32 cheese_shortcut(cheese_t *cheese, const cstr *action);

//
//
//

/**
 * @brief Whether a binding wins @p key this frame.
 * @details Focus navigation consults this for Tab and the arrow keys, so a
 * shortcut on one of them takes the key instead of moving the keyboard focus.
 * It uses the same winner rules and edit-mode decline as
 * @ref cheese_shortcut: an exact chord match, and a bare key declines while a
 * text field owns the keyboard.
 *
 * @param cheese The cheese context.
 * @param key The key to test.
 *
 * @return True when a binding matches a frame key event for @p key.
 */
b32 cheese_shortcut_claimed_key(cheese_t *cheese, cheese_key_t key);

#endif // !CHEESE_CORE_SHORTCUT_H
