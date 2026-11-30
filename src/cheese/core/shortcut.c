/***********************************/

#include <string.h>

#include <htils/basictypes.h>
#include <htils/darray.h>

#include <cheese/types.h>

#include <cheese/core/shortcut.h>

/***********************************/

/**
 * @brief The binding that wins one key event, or null.
 * @details Filters on an exact key and modifier match, prefers the deepest
 * style scope and then the latest declaration, and declines while a text field
 * owns the keyboard unless the chord requires Ctrl, Alt or Super. A repeat
 * event is allowed only when the winning binding asked for repeats.
 *
 * @param cheese The cheese context.
 * @param event The frame key event to resolve.
 *
 * @return The winning binding, or null when nothing claims the event.
 */
static const cheese_shortcut_binding_t *
shortcut_winner(const cheese_t *cheese, const cheese_key_event_t *event) {
  if (event->key == CHEESE_KEY_UNKNOWN)
    return null;

  if (cheese->edit_id &&
      !(event->mods & (CHEESE_MOD_CTRL | CHEESE_MOD_ALT | CHEESE_MOD_SUPER)))
    return null;

  const cheese_shortcut_binding_t *best = null;
  u32 count = da_len(cheese->shortcuts);
  for (u32 i = 0; i < count; i++) {
    const cheese_shortcut_binding_t *binding = &cheese->shortcuts[i];
    if (binding->key != event->key || binding->mods != event->mods)
      continue;
    if (!best || binding->depth >= best->depth)
      best = binding;
  }

  if (best && event->repeat && !best->repeat)
    return null;

  return best;
}

//
//
//

/**
 * @brief Append a binding to the frame's shortcut table.
 * @details Allocates the table on first use and records the current style
 * scope depth, so an inner binding shadows an outer one.
 *
 * @param cheese The cheese context.
 * @param action Namespaced action name.
 * @param key The key to match.
 * @param mods The exact modifier bits to match.
 * @param repeat Whether auto-repeat events are accepted.
 */
static void shortcut_push(cheese_t *cheese, const cstr *action,
                          cheese_key_t key, u32 mods, b32 repeat) {
  if (!cheese || !action || key == CHEESE_KEY_UNKNOWN)
    return;

  if (!cheese->shortcuts)
    da_new(cheese->frame_arena, cheese->shortcuts, 8);

  cheese_shortcut_binding_t binding = {action, key, mods, cheese->scope_depth,
                                       repeat};
  da_append(cheese->frame_arena, cheese->shortcuts, binding);
}

//
//
//

void cheese_shortcut_bind(cheese_t *cheese, const cstr *action,
                          cheese_key_t key, u32 mods) {
  shortcut_push(cheese, action, key, mods, false);
}

void cheese_shortcut_bind_repeat(cheese_t *cheese, const cstr *action,
                                 cheese_key_t key, u32 mods) {
  shortcut_push(cheese, action, key, mods, true);
}

b32 cheese_shortcut(cheese_t *cheese, const cstr *action) {
  if (!cheese || !action)
    return false;

  for (u32 i = 0; i < cheese->key_event_count; i++) {
    const cheese_shortcut_binding_t *binding =
        shortcut_winner(cheese, &cheese->key_events[i]);
    if (binding && strcmp(binding->action, action) == 0)
      return true;
  }

  return false;
}

b32 cheese_shortcut_claimed_key(cheese_t *cheese, cheese_key_t key) {
  if (!cheese)
    return false;

  for (u32 i = 0; i < cheese->key_event_count; i++) {
    const cheese_key_event_t *event = &cheese->key_events[i];
    if (event->key == key && shortcut_winner(cheese, event))
      return true;
  }

  return false;
}
