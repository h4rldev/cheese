/***********************************/

#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/darray.h>
#include <htils/string.h>
#include <htils/stringmap.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/anim.h>

#include <cheese/style/internal.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

static stringmap_t *cheese_style_map(cheese_t *cheese) {
  stringmap_t **map = &cheese->class_styles;
  if (!*map && cheese->frame_arena)
    *map = sm_new(cheese->frame_arena, 8);
  return *map;
}

//
//
//

/**
 * @brief Get the persistent class map, creating it on first use.
 *
 * @param cheese The cheese context.
 *
 * @return The map, or null when the context has no persistent arena.
 */
static stringmap_t *cheese_style_persistent_map(cheese_t *cheese) {
  if (!cheese->arena) {
    cheese_log_error("cheese_style_class_register_persistent: No persistent "
                     "arena");
    return null;
  }

  if (!cheese->persistent_class_styles)
    cheese->persistent_class_styles = sm_new(cheese->arena, 16);
  return cheese->persistent_class_styles;
}

//
//
//

/**
 * @brief Look up one class token across the frame, persistent and theme maps.
 *
 * @param cheese The cheese context.
 * @param base The token bytes.
 * @param len The token length.
 *
 * @return The style, or null when no layer defines the class.
 */
static cheese_style_t *cheese_style_lookup_class(cheese_t *cheese,
                                                 const u8 *base, u64 len) {
  if (!cheese || !base || len == 0)
    return null;

  string key = {.base = (u8 *)base, .len = len};
  cheese_style_t *style = null;
  if (cheese->class_styles)
    style = sm_get(cheese->class_styles, &key);
  if (!style && cheese->persistent_class_styles)
    style = sm_get(cheese->persistent_class_styles, &key);
  if (!style && cheese->theme_class_styles)
    style = sm_get(cheese->theme_class_styles, &key);
  return style;
}

//
//
//

/**
 * @brief Apply one lexical scope to @c style.
 * @details Copies set style values, then merges the scope's class names.
 * Used by both resolvers so the style and class belonging to one scope stay
 * together.
 *
 * @param cheese The cheese context.
 * @param style The style to modify in place.
 * @param scope The scope to apply.
 */
static void cheese_style_apply_scope(cheese_t *cheese, cheese_style_t *style,
                                     const cheese_style_scope_t *scope) {
  cheese_style_override(cheese->frame_arena, style, &scope->style);
  cheese_style_apply_classes(cheese, style, scope->classes);
}

//
//
//

void cheese_push_scope(cheese_t *cheese, cheese_style_t style,
                       const cstr *classes) {
  if (cheese->scope_depth < CHEESE_STACK_MAX_DEPTH - 1) {
    cheese->scope_stack[cheese->scope_depth++] =
        (cheese_style_scope_t){style, classes};
    cheese->style_dirty = true;
    return;
  }

  cheese_log_error("cheese_push_scope: Style scope is full, increase max "
                   "stack depth by defining CHEESE_STACK_MAX_DEPTH");
  return;
}

void cheese_pop_scope(cheese_t *cheese) {
  if (cheese->scope_depth > 0) {
    cheese->scope_depth--;
    cheese->style_dirty = true;
  }
}

void cheese_push_style(cheese_t *cheese, cheese_style_t style) {
  cheese_push_scope(cheese, style, null);
}

void cheese_pop_style(cheese_t *cheese) { cheese_pop_scope(cheese); }

void cheese_style_class_register(cheese_t *cheese, const cstr *name,
                                 cheese_style_t style) {
  if (!cheese || !name || !*name) {
    cheese_log_error("cheese_style_class_register: Invalid parameters");
    return;
  }

  stringmap_t *map = cheese_style_map(cheese);
  if (!map) {
    cheese_log_error("cheese_style_class_register: Failed to create map");
    return;
  }

  string key = string_slice_from_cstr((u8 *)name, strlen(name));
  sm_insert(map, &key, &style);
  cheese->style_dirty = true;
}

void cheese_style_class_register_persistent(cheese_t *cheese, const cstr *name,
                                            cheese_style_t style) {
  if (!cheese || !name || !*name) {
    cheese_log_error("cheese_style_class_register_persistent: Invalid "
                     "parameters");
    return;
  }

  stringmap_t *map = cheese_style_persistent_map(cheese);
  if (!map)
    return;

  string key = string_slice_from_cstr((u8 *)name, strlen(name));
  cheese_style_t stored = cheese_style_clone(cheese->arena, &style);
  if (sm_insert(map, &key, &stored) == NOT_FOUND) {
    cheese_log_error("cheese_style_class_register_persistent: Out of memory");
    return;
  }
  cheese->style_dirty = true;
}

b32 cheese_style_class_unregister_persistent(cheese_t *cheese,
                                             const cstr *name) {
  if (!cheese || !cheese->persistent_class_styles || !name || !*name)
    return false;

  string key = string_slice_from_cstr((u8 *)name, strlen(name));
  if (sm_kill(cheese->persistent_class_styles, &key) != KILLED)
    return false;
  cheese->style_dirty = true;
  return true;
}

void cheese_style_persistent_clear(cheese_t *cheese) {
  if (!cheese)
    return;

  if (cheese->arena)
    cheese->persistent_class_styles = sm_new(cheese->arena, 16);
  else
    cheese->persistent_class_styles = null;
  for (u32 i = 0; i < CHEESE_ROLE_MAX; i++)
    cheese->persistent_role_set[i] = false;
  cheese->style_dirty = true;
}

void cheese_style_apply_classes(cheese_t *cheese, cheese_style_t *style,
                                const cstr *classes) {
  if (!cheese || !style) {
    cheese_log_error("cheese_style_apply_classes: Invalid parameters");
    return;
  }

  if (!classes || !*classes)
    return;

  const u8 *base = (const u8 *)classes;
  u64 len = strlen(classes);
  u64 at = 0;
  while (at < len) {
    while (at < len && (base[at] == ' ' || base[at] == '\t'))
      at++;
    u64 start = at;
    while (at < len && base[at] != ' ' && base[at] != '\t')
      at++;
    if (at == start)
      break;

    cheese_style_t *cls = cheese_style_lookup_class(cheese, base + start,
                                                    at - start);
    if (cls)
      cheese_style_override(cheese->frame_arena, style, cls);
    else
      cheese_log_debug("cheese_style_apply_classes: Class '%.*s' not found",
                       (i32)(at - start), (const cstr *)(base + start));
  }
}

b32 cheese_style_apply_class(cheese_t *cheese, cheese_style_t *style,
                             const cstr *name) {
  if (!cheese || !style || !name || !*name)
    return false;

  cheese_style_t *cls =
      cheese_style_lookup_class(cheese, (const u8 *)name, strlen(name));
  if (!cls)
    return false;

  cheese_style_override(cheese->frame_arena, style, cls);
  return true;
}

void cheese_style_apply_state(cheese_t *cheese, cheese_style_t *style,
                              u32 state) {
  if (!cheese || !style)
    return;

  cheese_color_t state_color = cheese_style_state_color(style, state);
  if (state_color) {
    style->bg_color = state_color;
    return;
  }

  f32 alpha = cheese_style_state_layer_alpha(cheese, style, state);
  if (alpha > 0.0f && style->state_layer_color)
    style->bg_color =
        cheese_color_lerp(style->bg_color, style->state_layer_color, alpha);
}

void cheese_style_resolve(cheese_t *cheese, cheese_style_t *out,
                          const cstr *classes) {
  cheese_style_resolve_scoped(cheese, out, CHEESE_ROLE_NONE, classes, null);
}

void cheese_style_resolve_scoped(cheese_t *cheese, cheese_style_t *out,
                                 cheese_role_t role, const cstr *classes,
                                 const cheese_style_t *explicit) {
  if (!cheese || !out)
    return;

  *out = cheese_style_new();

  if (cheese->scope_depth > 0)
    cheese_style_apply_scope(cheese, out, &cheese->scope_stack[0]);

  if (role > CHEESE_ROLE_NONE && role < CHEESE_ROLE_MAX) {
    if (cheese->theme_role_set[role])
      cheese_style_override(cheese->frame_arena, out,
                            &cheese->theme_role_styles[role]);
    if (cheese->persistent_role_set[role])
      cheese_style_override(cheese->frame_arena, out,
                            &cheese->persistent_role_styles[role]);
    if (cheese->role_set[role])
      cheese_style_override(cheese->frame_arena, out,
                            &cheese->role_styles[role]);
  }

  for (u32 i = 1; i < cheese->scope_depth; i++)
    cheese_style_apply_scope(cheese, out, &cheese->scope_stack[i]);

  cheese_style_apply_classes(cheese, out, classes);

  if (explicit)
    cheese_style_override(cheese->frame_arena, out, explicit);
}

void cheese_style_role_register(cheese_t *cheese, cheese_role_t role,
                                cheese_style_t style) {
  if (!cheese || role <= CHEESE_ROLE_NONE || role >= CHEESE_ROLE_MAX)
    return;

  cheese->role_styles[role] = style;
  cheese->role_set[role] = true;
  cheese->style_dirty = true;
}

void cheese_style_role_register_persistent(cheese_t *cheese, cheese_role_t role,
                                           cheese_style_t style) {
  if (!cheese || !cheese->arena || role <= CHEESE_ROLE_NONE ||
      role >= CHEESE_ROLE_MAX) {
    cheese_log_error("cheese_style_role_register_persistent: Invalid "
                     "parameters");
    return;
  }

  cheese->persistent_role_styles[role] =
      cheese_style_clone(cheese->arena, &style);
  cheese->persistent_role_set[role] = true;
  cheese->style_dirty = true;
}

b32 cheese_style_role_unregister_persistent(cheese_t *cheese,
                                            cheese_role_t role) {
  if (!cheese || role <= CHEESE_ROLE_NONE || role >= CHEESE_ROLE_MAX ||
      !cheese->persistent_role_set[role])
    return false;

  cheese->persistent_role_set[role] = false;
  cheese->style_dirty = true;
  return true;
}
