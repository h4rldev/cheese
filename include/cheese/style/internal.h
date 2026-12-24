#ifndef CHEESE_STYLE_INTERNAL_H
#define CHEESE_STYLE_INTERNAL_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

typedef struct {
  u32 id;
  u8 kind;
} cheese_style_prop_def_t;

//
//
//

/**
 * @brief Find a property in a style's bag by id.
 *
 * @param style The style to search.
 * @param prop The property id.
 *
 * @return A pointer to the entry, or null when absent.
 */
cheese_prop_t *cheese_style_prop_find(cheese_style_t *style, u32 prop);

//
//
//

/**
 * @brief Insert or replace a property in a style's bag.
 * @details Allocates the grown array from @p arena; replaces any entry with the
 * same id. A zero id is ignored.
 *
 * @param arena The arena to allocate from.
 * @param style The style to write.
 * @param value The entry to store.
 */
void cheese_style_prop_put(arena_t *arena, cheese_style_t *style,
                           cheese_prop_t value);

//
//
//

/**
 * @brief Register or fetch a named property's id in the process-wide registry.
 * @details Registers @p name with @p kind and @p size (the payload size for
 * pointer and callback kinds). Registering an existing name with the same kind
 * and compatible size returns its existing id; a kind or size conflict is
 * logged and fails.
 *
 * @param name The property name.
 * @param kind The property kind.
 * @param size The payload size in bytes for pointer/callback properties.
 *
 * @return The property id (1-based), or 0 on conflict or allocation failure.
 */
u32 cheese_prop_registry_register(const cstr *name, cheese_prop_kind_t kind,
                                  u32 size);

//
//
//

/**
 * @brief Look up a registered property's kind under the registry lock.
 *
 * @param prop The property id.
 * @param kind Receives the registered kind when found.
 *
 * @return True when @p prop is registered.
 */
b32 cheese_prop_registry_kind(u32 prop, cheese_prop_kind_t *kind);

//
//
//

/**
 * @brief Look up a registered property by name under the registry lock.
 * @details Never registers @p name.
 *
 * @param name The property name.
 * @param id Receives the property id when found; may be null.
 * @param kind Receives the registered kind when found; may be null.
 *
 * @return True when @p name is registered.
 */
b32 cheese_prop_registry_find(const cstr *name, u32 *id,
                              cheese_prop_kind_t *kind);

//
//
//

/**
 * @brief Look up a pointer property's stored payload size.
 *
 * @param prop The registered property id.
 *
 * @return The payload size in bytes, or 0 when unknown or not registered.
 */
u32 cheese_prop_payload_size(u32 prop);

//
//
//

/**
 * @brief Copy a property value's arena payload into @p arena.
 * @details A non-pointer value is returned unchanged; a pointer payload with a
 * registered size is copied into @p arena so the result does not alias an arena
 * that may later be cleared. An unsized pointer payload is returned shallow.
 *
 * @param arena The arena that will own the copy.
 * @param value The property value to copy.
 *
 * @return The copied value.
 */
cheese_prop_t cheese_style_prop_copy_payload(arena_t *arena,
                                             cheese_prop_t value);

//
//
//

/**
 * @brief The explicit interaction-state color for @p state, or 0 when none.
 * @details Priority disabled > pressed > hover > focus; returns the first
 * non-zero state color field on @p style.
 *
 * @param style The resolved style.
 * @param state The interaction-state bits.
 *
 * @return The state color, or 0 when no explicit color applies.
 */
cheese_color_t cheese_style_state_color(const cheese_style_t *style, u32 state);

#endif // !CHEESE_STYLE_INTERNAL_H
