#ifndef CHEESE_STYLE_RESOLVE_H
#define CHEESE_STYLE_RESOLVE_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Push inherited values and their classes as one lexical scope.
 * @details Equivalent to @ref cheese_push_style plus the scope's class names.
 * Later scopes win over earlier scopes during resolution.
 *
 * @param cheese The cheese context.
 * @param style The inherited values for the scope.
 * @param classes Space-separated class names, or null.
 */
void cheese_push_scope(cheese_t *cheese, cheese_style_t style,
                       const cstr *classes);

//
//
//

/**
 * @brief Pop the scope pushed by @ref cheese_push_scope.
 *
 * @param cheese The cheese instance.
 */
void cheese_pop_scope(cheese_t *cheese);

//
//
//

/**
 * @brief Push a style as the innermost scope.
 * @details Merges @p style onto the current scope, so its set fields win for
 * every widget drawn until the matching @ref cheese_pop_style; unset fields
 * keep inheriting from the scopes below.
 *
 * @param cheese The cheese instance.
 * @param style The style to merge onto the current scope.
 */
void cheese_push_style(cheese_t *cheese, cheese_style_t style);

//
//
//

/**
 * @brief Pop the style pushed by @ref cheese_push_style.
 *
 * @param cheese The cheese instance.
 */
void cheese_pop_style(cheese_t *cheese);

//
//
//

/**
 * @brief Register a named style class for this frame.
 * @details Containers push a scope carrying classes that cascade to children;
 * widgets can also name a class. Re-registering a name replaces it. The map is
 * cleared each @ref cheese_begin; use @ref cheese_style_class_register_persistent
 * for setup-time classes that survive frames.
 *
 * @param cheese The cheese context.
 * @param name The class name.
 * @param style The style to register.
 */
void cheese_style_class_register(cheese_t *cheese, const cstr *name,
                                 cheese_style_t style);

//
//
//

/**
 * @brief Register a class that persists across frames.
 * @details Deep-copies @p style (including sized pointer payloads) into the
 * context's persistent arena and stores it in the persistent class map.
 * Re-registering a name replaces it for later resolves; the previous copy
 * stays allocated in the arena, so use this for setup or rare replacement
 * rather than per-frame edits. Resolution order is frame classes, then
 * persistent classes, then built-in theme classes, so a per-frame registration
 * overrides a persistent one and a persistent one overrides a built-in.
 *
 * @param cheese The cheese context.
 * @param name The class name.
 * @param style The style to copy and register.
 *
 * @pre @c cheese must have a persistent arena from @ref cheese_default.
 */
void cheese_style_class_register_persistent(cheese_t *cheese, const cstr *name,
                                            cheese_style_t style);

//
//
//

/**
 * @brief Remove a persistent class registration.
 * @details A missing name is a no-op; the next resolve falls back to the theme
 * class or misses. Storage already allocated in the arena is not reclaimed
 * until the arena is freed.
 *
 * @param cheese The cheese context.
 * @param name The class name.
 *
 * @return True when the class was removed, False otherwise.
 */
b32 cheese_style_class_unregister_persistent(cheese_t *cheese,
                                             const cstr *name);

//
//
//

/**
 * @brief Clear every persistent class and role registration.
 * @details Per-frame registrations, scope stack and built-in theme classes are
 * untouched. The map is replaced with an empty one in the persistent arena and
 * all persistent role flags are cleared.
 *
 * @param cheese The cheese context.
 */
void cheese_style_persistent_clear(cheese_t *cheese);

//
//
//

/**
 * @brief Overlay the registered classes in @c classes onto @c style.
 *
 * @param cheese The cheese context.
 * @param style The style to modify in place.
 * @param classes Space-separated class names, or null.
 */
void cheese_style_apply_classes(cheese_t *cheese, cheese_style_t *style,
                                const cstr *classes);

//
//
//

/**
 * @brief Apply one registered class to a style, silently skipping a missing
 * name.
 * @details Unlike @ref cheese_style_apply_classes, an unregistered @p name is
 * not logged; use this for a widget-owned part class such as `slider/thumb`
 * that a consumer may never register. A registered class overrides @p style
 * field by field and by property presence.
 *
 * @param cheese The cheese context.
 * @param style The style to modify in place.
 * @param name The class name to look up.
 *
 * @return True when the class was found and applied, False otherwise.
 */
b32 cheese_style_apply_class(cheese_t *cheese, cheese_style_t *style,
                             const cstr *name);

//
//
//

/**
 * @brief Apply one interaction state to a resolved style's flat background.
 * @details Priority disabled > pressed > hover > focus; a `0` state color is
 * skipped. Without one, `state_layer_color` is blended over `bg_color` at that
 * state's alpha from @ref cheese_style_state_layer_alpha, including over a
 * transparent background, so a style or theme can tone it down. This is a
 * single-pass transform: apply it once to a freshly resolved style (passing the
 * same @p state to @ref cheese_draw_bg so gradient and paint fills receive it
 * too); calling it twice layers the state again.
 *
 * @param cheese The cheese context (for the state-alpha properties).
 * @param style The style to modify in place.
 * @param state The interaction-state bits.
 */
void cheese_style_apply_state(cheese_t *cheese, cheese_style_t *style,
                              u32 state);

//
//
//

/**
 * @brief Resolve a widget's style from the scope stack and its classes.
 * @details Fills @p out from the inherited root scope, the remaining lexical
 * scopes from outer to inner, then the widget's own @p classes; later wins by
 * presence. No role default and no state layer: use
 * @ref cheese_style_resolve_scoped for those.
 *
 * @param cheese The cheese instance.
 * @param out Receives the resolved style.
 * @param classes A space-separated class list, or null for none.
 */
void cheese_style_resolve(cheese_t *cheese, cheese_style_t *out,
                          const cstr *classes);

//
//
//

/**
 * @brief Resolve a style by scope walk.
 * @details Cascade, lowest first: the inherited root/base scope, then the typed
 * @c role default, then the remaining lexical scopes (from outer to inner),
 * then the widget's @c classes, and finally @c explicit. Later wins by
 * presence. This prevents a broad inherited value from hiding a role's more
 * specific default.
 * No specificity and no rule matcher - a widget that wants an interaction state
 * applies @ref cheese_style_apply_state to the result, and one that wants an
 * override passes @c explicit.
 *
 * @param cheese The cheese context.
 * @param out The resolved style.
 * @param role The widget's role, or @c CHEESE_ROLE_NONE for none.
 * @param classes Extra own classes, or null.
 * @param explicit A final explicit style, or null.
 */
void cheese_style_resolve_scoped(cheese_t *cheese, cheese_style_t *out,
                                 cheese_role_t role, const cstr *classes,
                                 const cheese_style_t *explicit);

//
//
//

/**
 * @brief Register a typed default style for a role (this frame).
 * @details The role default, parallel to the string role classes. Re-
 * registering replaces it; cleared each frame like the class map. Use
 * @ref cheese_style_role_register_persistent for a value that survives frames.
 *
 * @param cheese The cheese context.
 * @param role The role (@c CHEESE_ROLE_NONE and out-of-range are ignored).
 * @param style The default style.
 */
void cheese_style_role_register(cheese_t *cheese, cheese_role_t role,
                                cheese_style_t style);

//
//
//

/**
 * @brief Register a role default that persists across frames.
 * @details Deep-copies @p style into the context's persistent arena. Resolution
 * order for a role is built-in theme role, persistent role, then per-frame role
 * registration, so a per-frame role overrides a persistent one and a persistent
 * one overrides the built-in theme role.
 *
 * @param cheese The cheese context.
 * @param role The role (@c CHEESE_ROLE_NONE and out-of-range are ignored).
 * @param style The default style to copy and register.
 *
 * @pre @c cheese must have a persistent arena from @ref cheese_default.
 */
void cheese_style_role_register_persistent(cheese_t *cheese, cheese_role_t role,
                                           cheese_style_t style);

//
//
//

/**
 * @brief Remove a persistent role default.
 *
 * @param cheese The cheese context.
 * @param role The role to clear.
 *
 * @return True when a persistent role was removed, False otherwise.
 */
b32 cheese_style_role_unregister_persistent(cheese_t *cheese,
                                            cheese_role_t role);

#endif // !CHEESE_STYLE_RESOLVE_H
