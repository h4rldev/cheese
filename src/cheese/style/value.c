/***********************************/

#include <htils/basictypes.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/style/internal.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

/**
 * @brief Warn when a 0 color value clears presence to inherit.
 *
 * @param scope The calling function's name, for the message.
 */
static inline void warn_if_color_will_get_inherited(const cstr *scope) {
  cheese_log_warning("%s: Color set to 0 will be overwritten by inheritance",
                     scope);
}

//
//
//

/**
 * @brief Warn when a negative geometry value clears presence to inherit.
 *
 * @param scope The calling function's name, for the message.
 */
static inline void warn_if_float_will_get_inherited(const cstr *scope) {
  cheese_log_warning("%s: Negative values clear geometry presence to inherit",
                     scope);
}

//
//
//

/**
 * @brief Assign a named-setter geometry value by its presence rule.
 * @details A non-negative value is stored as present; a negative value clears
 * the component's presence so an outer scope shows through.
 *
 * @param len The optional length to write.
 * @param value The named-setter input in logical pixels.
 */
static inline void cheese_style_len_assign(cheese_style_len_t *len, f32 value) {
  *len = value < 0.0f ? (cheese_style_len_t){0} : cheese_style_px(value);
}

//
//
//

/**
 * @brief Fill one absent optional length from a source length.
 * @details A present source component fills an absent destination component;
 * an explicit zero is present and wins, while either absent side inherits.
 *
 * @param dest The destination optional length to fill in place.
 * @param src The source optional length.
 */
static void cheese_style_len_merge(cheese_style_len_t *dest,
                                   cheese_style_len_t src) {
  if (!dest->set && src.set)
    *dest = src;
}

//
//
//

/**
 * @brief Copy one present optional length onto a destination length.
 * @details A present source component overwrites the destination, including an
 * explicit zero; an absent source leaves the destination untouched.
 *
 * @param dest The destination optional length to write in place.
 * @param src The source optional length.
 */
static void cheese_style_len_override(cheese_style_len_t *dest,
                                      cheese_style_len_t src) {
  if (src.set)
    *dest = src;
}

//
//
//

/**
 * @brief The core property holding @c state's overlay alpha.
 * @details Priority disabled > pressed > hover > focus, matching
 * @ref cheese_style_apply_state. @c fallback receives that state's built-in
 * alpha, so a caller can read the property with the default in one step.
 *
 * @param cheese The cheese context (for the core property ids).
 * @param state The interaction-state bits.
 * @param fallback Optional out-param for the built-in alpha.
 *
 * @return The property id, or `0` for no state or an unusable context.
 */
static u32 cheese_style_state_alpha_prop(const cheese_t *cheese, u32 state,
                                         f32 *fallback) {
  if (fallback)
    *fallback = 0.0f;
  if (!cheese)
    return 0;

  if (state & CHEESE_STATE_DISABLED) {
    if (fallback)
      *fallback = 0.12f;
    return cheese->core_props.state_disabled_alpha;
  }

  if (state & CHEESE_STATE_PRESSED) {
    if (fallback)
      *fallback = 0.12f;
    return cheese->core_props.state_pressed_alpha;
  }

  if (state & CHEESE_STATE_HOVERED) {
    if (fallback)
      *fallback = 0.08f;
    return cheese->core_props.state_hover_alpha;
  }

  if (state & CHEESE_STATE_FOCUSED) {
    if (fallback)
      *fallback = 0.10f;
    return cheese->core_props.state_focus_alpha;
  }

  return 0;
}

//
//
//

void cheese_style_merge(arena_t *arena, cheese_style_t *dest,
                        const cheese_style_t *src) {
  if (dest->bg_color == 0)
    dest->bg_color = src->bg_color;
  if (dest->hover_color == 0)
    dest->hover_color = src->hover_color;
  if (dest->pressed_color == 0)
    dest->pressed_color = src->pressed_color;
  if (dest->disabled_color == 0)
    dest->disabled_color = src->disabled_color;
  if (dest->focus_color == 0)
    dest->focus_color = src->focus_color;
  if (dest->text_color == 0)
    dest->text_color = src->text_color;
  if (dest->state_layer_color == 0)
    dest->state_layer_color = src->state_layer_color;

  cheese_style_len_merge(&dest->corner_radius.top_left,
                         src->corner_radius.top_left);
  cheese_style_len_merge(&dest->corner_radius.top_right,
                         src->corner_radius.top_right);
  cheese_style_len_merge(&dest->corner_radius.bottom_left,
                         src->corner_radius.bottom_left);
  cheese_style_len_merge(&dest->corner_radius.bottom_right,
                         src->corner_radius.bottom_right);

  cheese_style_len_merge(&dest->padding.left, src->padding.left);
  cheese_style_len_merge(&dest->padding.right, src->padding.right);
  cheese_style_len_merge(&dest->padding.top, src->padding.top);
  cheese_style_len_merge(&dest->padding.bottom, src->padding.bottom);

  cheese_style_len_merge(&dest->margin.left, src->margin.left);
  cheese_style_len_merge(&dest->margin.right, src->margin.right);
  cheese_style_len_merge(&dest->margin.top, src->margin.top);
  cheese_style_len_merge(&dest->margin.bottom, src->margin.bottom);

  if (dest->font_size == 0)
    dest->font_size = src->font_size;

  if (!arena || src->prop_count == 0)
    return;

  u32 missing = 0;
  for (u32 i = 0; i < src->prop_count; i++)
    if (!cheese_style_prop_find(dest, src->props[i].id))
      missing++;
  if (missing == 0)
    return;

  u32 capacity = dest->prop_count + missing;
  cheese_prop_t *props = arena_alloc(arena, cheese_prop_t, capacity);
  if (!props)
    return;

  u32 out = 0;
  for (u32 i = 0; i < dest->prop_count; i++)
    props[out++] = dest->props[i];

  for (u32 i = 0; i < src->prop_count; i++) {
    const cheese_prop_t *prop = &src->props[i];
    if (cheese_style_prop_find(dest, prop->id))
      continue;
    b32 duplicate = false;
    for (u32 j = 0; j < out; j++)
      if (props[j].id == prop->id) {
        duplicate = true;
        break;
      }
    if (duplicate)
      continue;
    props[out++] = cheese_style_prop_copy_payload(arena, *prop);
  }

  dest->props = props;
  dest->prop_count = out;
}

void cheese_style_override(arena_t *arena, cheese_style_t *dest,
                           const cheese_style_t *src) {
  if (src->bg_color)
    dest->bg_color = src->bg_color;
  if (src->hover_color)
    dest->hover_color = src->hover_color;
  if (src->pressed_color)
    dest->pressed_color = src->pressed_color;
  if (src->disabled_color)
    dest->disabled_color = src->disabled_color;
  if (src->focus_color)
    dest->focus_color = src->focus_color;
  if (src->text_color)
    dest->text_color = src->text_color;
  if (src->state_layer_color)
    dest->state_layer_color = src->state_layer_color;

  cheese_style_len_override(&dest->corner_radius.top_left,
                            src->corner_radius.top_left);
  cheese_style_len_override(&dest->corner_radius.top_right,
                            src->corner_radius.top_right);
  cheese_style_len_override(&dest->corner_radius.bottom_left,
                            src->corner_radius.bottom_left);
  cheese_style_len_override(&dest->corner_radius.bottom_right,
                            src->corner_radius.bottom_right);

  cheese_style_len_override(&dest->padding.left, src->padding.left);
  cheese_style_len_override(&dest->padding.right, src->padding.right);
  cheese_style_len_override(&dest->padding.top, src->padding.top);
  cheese_style_len_override(&dest->padding.bottom, src->padding.bottom);

  cheese_style_len_override(&dest->margin.left, src->margin.left);
  cheese_style_len_override(&dest->margin.right, src->margin.right);
  cheese_style_len_override(&dest->margin.top, src->margin.top);
  cheese_style_len_override(&dest->margin.bottom, src->margin.bottom);

  if (src->font_size)
    dest->font_size = src->font_size;

  if (!arena || src->prop_count == 0)
    return;

  u32 capacity = dest->prop_count + src->prop_count;
  cheese_prop_t *props = arena_alloc(arena, cheese_prop_t, capacity);
  if (!props)
    return;

  u32 out = 0;
  for (u32 i = 0; i < dest->prop_count; i++)
    props[out++] = dest->props[i];

  for (u32 i = 0; i < src->prop_count; i++) {
    cheese_prop_t value = src->props[i];
    b32 replaced = false;
    for (u32 j = 0; j < out; j++) {
      if (props[j].id != value.id)
        continue;
      props[j] = value;
      replaced = true;
      break;
    }
    if (!replaced)
      props[out++] = value;
  }

  for (u32 i = 0; i < out; i++)
    props[i] = cheese_style_prop_copy_payload(arena, props[i]);

  dest->props = props;
  dest->prop_count = out;
}

cheese_style_t cheese_style_clone(arena_t *arena, const cheese_style_t *src) {
  cheese_style_t out = cheese_style_new();
  if (!arena || !src)
    return out;
  cheese_style_override(arena, &out, src);
  return out;
}

void cheese_style_persist(arena_t *arena, cheese_style_t *style) {
  if (!arena || !style)
    return;
  *style = cheese_style_clone(arena, style);
}

cheese_style_t cheese_style_new(void) { return (cheese_style_t){0}; }

cheese_style_t *cheese_current_style(cheese_t *cheese) {
  if (cheese->style_dirty) {
    cheese_style_resolve_scoped(cheese, &cheese->resolved_style,
                                CHEESE_ROLE_NONE, null, null);
    cheese->style_dirty = false;
  }

  return &cheese->resolved_style;
}

f32 cheese_style_state_layer_alpha(cheese_t *cheese,
                                   const cheese_style_t *style, u32 state) {
  f32 fallback = 0.0f;
  u32 prop = cheese_style_state_alpha_prop(cheese, state, &fallback);
  if (!style || !prop)
    return 0.0f;

  return cheese_style_prop_get_f32(style, prop, fallback);
}

void cheese_style_set_bg_color(cheese_style_t *style, cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_bg_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_bg_color");

  style->bg_color = color;
}

void cheese_style_set_hover_color(cheese_style_t *style, cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_hover_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_hover_color");

  style->hover_color = color;
}

void cheese_style_set_pressed_color(cheese_style_t *style,
                                    cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_pressed_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_pressed_color");

  style->pressed_color = color;
}

void cheese_style_set_disabled_color(cheese_style_t *style,
                                     cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_disabled_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_disabled_color");

  style->disabled_color = color;
}

void cheese_style_set_focus_color(cheese_style_t *style, cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_focus_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_focus_color");

  style->focus_color = color;
}

void cheese_style_set_text_color(cheese_style_t *style, cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_text_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_text_color");

  style->text_color = color;
}

void cheese_style_set_state_layer_color(cheese_style_t *style,
                                        cheese_color_t color) {
  if (!style) {
    cheese_log_error("cheese_style_set_state_layer_color: Invalid style");
    return;
  }

  if (color == 0)
    warn_if_color_will_get_inherited("cheese_style_set_state_layer_color");

  style->state_layer_color = color;
}

void cheese_style_set_state_alpha(cheese_t *cheese, cheese_style_t *style,
                                  u32 state, f32 alpha) {
  u32 prop = cheese_style_state_alpha_prop(cheese, state, null);
  if (!cheese || !style || !prop) {
    cheese_log_error("cheese_style_set_state_alpha: Invalid parameters");
    return;
  }

  cheese_style_prop_set_f32(cheese, style, prop, alpha);
}

void cheese_style_set_state_alpha_inherit(cheese_t *cheese,
                                          cheese_style_t *style, u32 state) {
  u32 prop = cheese_style_state_alpha_prop(cheese, state, null);
  if (!cheese || !style || !prop) {
    cheese_log_error("cheese_style_set_state_alpha_inherit: Invalid "
                     "parameters");
    return;
  }

  cheese_style_prop_remove(cheese, style, prop);
}

void cheese_style_set_corner_radius_inherit(cheese_style_t *style) {
  if (!style) {
    cheese_log_error("cheese_style_set_corner_radius_inherit: Invalid style");
    return;
  }

  style->corner_radius = (cheese_style_corners_t){0};
}

void cheese_style_set_corner_radius_uniform(cheese_style_t *style, f32 radius) {
  if (!style) {
    cheese_log_error("cheese_style_set_corner_radius_uniform: Invalid style");
    return;
  }

  if (radius < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_corner_radius_uniform");

  cheese_style_len_assign(&style->corner_radius.top_left, radius);
  cheese_style_len_assign(&style->corner_radius.top_right, radius);
  cheese_style_len_assign(&style->corner_radius.bottom_left, radius);
  cheese_style_len_assign(&style->corner_radius.bottom_right, radius);
}

void cheese_style_set_corner_radii(cheese_style_t *style, f32 top_left,
                                   f32 top_right, f32 bottom_left,
                                   f32 bottom_right) {
  if (!style) {
    cheese_log_error("cheese_style_set_corner_radii: Invalid style");
    return;
  }

  if (top_left < 0.0f || top_right < 0.0f || bottom_left < 0.0f ||
      bottom_right < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_corner_radii");

  cheese_style_len_assign(&style->corner_radius.top_left, top_left);
  cheese_style_len_assign(&style->corner_radius.top_right, top_right);
  cheese_style_len_assign(&style->corner_radius.bottom_left, bottom_left);
  cheese_style_len_assign(&style->corner_radius.bottom_right, bottom_right);
}

void cheese_style_set_padding_inherit(cheese_style_t *style) {
  if (!style) {
    cheese_log_error("cheese_style_set_padding_inherit: Invalid style");
    return;
  }

  style->padding = (cheese_style_edges_t){0};
}

void cheese_style_set_padding_uniform(cheese_style_t *style, f32 padding) {
  if (!style) {
    cheese_log_error("cheese_style_set_padding_uniform: Invalid style");
    return;
  }

  if (padding < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_padding_uniform");

  cheese_style_len_assign(&style->padding.left, padding);
  cheese_style_len_assign(&style->padding.right, padding);
  cheese_style_len_assign(&style->padding.top, padding);
  cheese_style_len_assign(&style->padding.bottom, padding);
}

void cheese_style_set_padding(cheese_style_t *style, f32 padding_left,
                              f32 padding_bottom, f32 padding_top,
                              f32 padding_right) {
  if (!style) {
    cheese_log_error("cheese_style_set_padding: Invalid style");
    return;
  }

  if (padding_left < 0.0f || padding_bottom < 0.0f || padding_top < 0.0f ||
      padding_right < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_padding");

  cheese_style_len_assign(&style->padding.left, padding_left);
  cheese_style_len_assign(&style->padding.right, padding_right);
  cheese_style_len_assign(&style->padding.top, padding_top);
  cheese_style_len_assign(&style->padding.bottom, padding_bottom);
}

void cheese_style_set_margin_inherit(cheese_style_t *style) {
  if (!style) {
    cheese_log_error("cheese_style_set_margin_inherit: Invalid style");
    return;
  }

  style->margin = (cheese_style_edges_t){0};
}

void cheese_style_set_margin_uniform(cheese_style_t *style, f32 margin) {
  if (!style) {
    cheese_log_error("cheese_style_set_margin_uniform: Invalid style");
    return;
  }

  if (margin < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_margin_uniform");

  cheese_style_len_assign(&style->margin.left, margin);
  cheese_style_len_assign(&style->margin.right, margin);
  cheese_style_len_assign(&style->margin.top, margin);
  cheese_style_len_assign(&style->margin.bottom, margin);
}

void cheese_style_set_margin(cheese_style_t *style, f32 margin_left,
                             f32 margin_bottom, f32 margin_top,
                             f32 margin_right) {
  if (!style) {
    cheese_log_error("cheese_style_set_margin: Invalid style");
    return;
  }

  if (margin_left < 0.0f || margin_bottom < 0.0f || margin_top < 0.0f ||
      margin_right < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_margin");

  cheese_style_len_assign(&style->margin.left, margin_left);
  cheese_style_len_assign(&style->margin.bottom, margin_bottom);
  cheese_style_len_assign(&style->margin.top, margin_top);
  cheese_style_len_assign(&style->margin.right, margin_right);
}

void cheese_style_set_font_size(cheese_style_t *style, u32 font_size) {
  if (!style) {
    cheese_log_error("cheese_style_set_font_size: Invalid style");
    return;
  }

  if (font_size == 0)
    cheese_log_warning("cheese_style_set_font_size: A font-size of 0 will be "
                       "overwritten by inheritance");

  style->font_size = font_size;
}

void cheese_style_set_cursor(cheese_t *cheese, cheese_style_t *style,
                             cheese_cursor_t cursor) {
  if (!cheese || !style)
    return;

  if ((i32)cursor < CHEESE_CURSOR_DEFAULT) {
    cheese_style_prop_remove(cheese, style, cheese->core_props.cursor);
    return;
  }

  if (cursor >= CHEESE_CURSOR_MAX) {
    cheese_log_warning("cheese_style_set_cursor: Invalid cursor");
    return;
  }

  cheese_style_prop_set_i32(cheese, style, cheese->core_props.cursor,
                            (i32)cursor);
}

void cheese_style_set_cursor_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.cursor);
}

void cheese_style_set_selectable(cheese_t *cheese, cheese_style_t *style,
                                 b32 selectable) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_u32(cheese, style, cheese->core_props.selectable,
                            selectable ? 1u : 0u);
}

void cheese_style_set_selectable_inherit(cheese_t *cheese,
                                         cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.selectable);
}

void cheese_style_set_disabled(cheese_t *cheese, cheese_style_t *style,
                               b32 disabled) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_u32(cheese, style, cheese->core_props.disabled,
                            disabled ? 1u : 0u);
}

void cheese_style_set_disabled_inherit(cheese_t *cheese,
                                       cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.disabled);
}

void cheese_style_set_text_decoration(cheese_t *cheese, cheese_style_t *style,
                                      cheese_text_decoration_t decoration) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_u32(cheese, style, cheese->core_props.text_decoration,
                            (u32)decoration);
}

void cheese_style_set_text_decoration_inherit(cheese_t *cheese,
                                              cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_decoration);
}

void cheese_style_set_text_line_height(cheese_t *cheese, cheese_style_t *style,
                                       f32 multiplier) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.text_line_height,
                            multiplier);
}

void cheese_style_set_text_line_height_inherit(cheese_t *cheese,
                                               cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_line_height);
}

void cheese_style_set_text_letter_spacing(cheese_t *cheese,
                                          cheese_style_t *style, f32 spacing) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style,
                            cheese->core_props.text_letter_spacing, spacing);
}

void cheese_style_set_text_letter_spacing_inherit(cheese_t *cheese,
                                                  cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style,
                           cheese->core_props.text_letter_spacing);
}

void cheese_style_set_text_direction(cheese_t *cheese, cheese_style_t *style,
                                     cheese_text_direction_t direction) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_i32(cheese, style, cheese->core_props.text_direction,
                            (i32)direction);
}

void cheese_style_set_text_direction_inherit(cheese_t *cheese,
                                             cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_direction);
}

void cheese_style_set_text_weight(cheese_t *cheese, cheese_style_t *style,
                                  f32 weight) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.text_weight,
                            weight);
}

void cheese_style_set_text_weight_inherit(cheese_t *cheese,
                                          cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_weight);
}

void cheese_style_set_text_style(cheese_t *cheese, cheese_style_t *style,
                                 cheese_text_style_t text_style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_i32(cheese, style, cheese->core_props.text_style,
                            (i32)text_style);
}

void cheese_style_set_text_style_inherit(cheese_t *cheese,
                                         cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_style);
}

void cheese_style_set_text_glyph(cheese_t *cheese, cheese_style_t *style,
                                 cheese_glyph_filter_fn fn, void *userdata) {
  if (!cheese || !style)
    return;

  if (!fn) {
    cheese_style_set_text_glyph_inherit(cheese, style);
    return;
  }

  cheese_style_prop_set_glyph(
      cheese, style, cheese->core_props.text_glyph,
      (cheese_glyph_filter_t){.fn = fn, .userdata = userdata});
}

void cheese_style_set_text_glyph_inherit(cheese_t *cheese,
                                         cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_glyph);
}

void cheese_style_set_draw_filter(cheese_t *cheese, cheese_style_t *style,
                                  cheese_primitive_filter_fn fn,
                                  void *userdata) {
  if (!cheese || !style)
    return;

  if (!fn) {
    cheese_style_set_draw_filter_inherit(cheese, style);
    return;
  }

  cheese_style_prop_set_draw_filter(
      cheese, style, cheese->core_props.draw_filter,
      (cheese_primitive_filter_t){.fn = fn, .userdata = userdata});
}

void cheese_style_set_draw_filter_inherit(cheese_t *cheese,
                                          cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.draw_filter);
}

void cheese_style_set_shadow_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_color(cheese, style, cheese->core_props.shadow_color,
                              color);
}

void cheese_style_set_shadow_blur(cheese_t *cheese, cheese_style_t *style,
                                  f32 blur) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.shadow_blur,
                            blur);
}

void cheese_style_set_shadow_spread(cheese_t *cheese, cheese_style_t *style,
                                    f32 spread) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.shadow_spread,
                            spread);
}

void cheese_style_set_shadow_offset(cheese_t *cheese, cheese_style_t *style,
                                    f32 x, f32 y) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.shadow_offset_x,
                            x);
  cheese_style_prop_set_f32(cheese, style, cheese->core_props.shadow_offset_y,
                            y);
}

void cheese_style_set_shadow_inset(cheese_t *cheese, cheese_style_t *style,
                                   b32 inset) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_u32(cheese, style, cheese->core_props.shadow_inset,
                            inset ? 1u : 0u);
}

void cheese_style_set_shadow_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_color);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_blur);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_spread);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_offset_x);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_offset_y);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_inset);
}

void cheese_style_set_border_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_color(cheese, style, cheese->core_props.border_color,
                              color);
}

void cheese_style_set_border_width(cheese_t *cheese, cheese_style_t *style,
                                   f32 width) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.border_width,
                            width);
}

void cheese_style_set_border_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.border_color);
  cheese_style_prop_remove(cheese, style, cheese->core_props.border_width);
}

void cheese_style_set_focus_ring_color(cheese_t *cheese, cheese_style_t *style,
                                       cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_color(cheese, style,
                              cheese->core_props.focus_ring_color, color);
}

void cheese_style_set_focus_ring_width(cheese_t *cheese, cheese_style_t *style,
                                       f32 width) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.focus_ring_width,
                            width);
}

void cheese_style_set_focus_ring_offset(cheese_t *cheese, cheese_style_t *style,
                                        f32 offset) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.focus_ring_offset,
                            offset);
}

void cheese_style_set_focus_ring_inherit(cheese_t *cheese,
                                         cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.focus_ring_color);
  cheese_style_prop_remove(cheese, style, cheese->core_props.focus_ring_width);
  cheese_style_prop_remove(cheese, style, cheese->core_props.focus_ring_offset);
}

cheese_paint_t cheese_paint_solid(cheese_color_t color) {
  return (cheese_paint_t){.kind = CHEESE_PAINT_SOLID, .solid = color};
}

cheese_paint_t cheese_paint_gradient(cheese_gradient_t gradient) {
  return (cheese_paint_t){.kind = CHEESE_PAINT_GRADIENT, .gradient = gradient};
}

cheese_paint_t cheese_paint_custom(cheese_paint_fn custom, void *userdata) {
  return (cheese_paint_t){
      .kind = CHEESE_PAINT_CUSTOM, .custom = custom, .userdata = userdata};
}

void cheese_style_set_paint(cheese_t *cheese, cheese_style_t *style,
                            cheese_paint_t paint) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_paint(cheese, style, cheese->core_props.bg_paint,
                              paint);
}

void cheese_style_set_paint_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.bg_paint);
}

void cheese_style_set_bg_gradient(cheese_t *cheese, cheese_style_t *style,
                                  cheese_gradient_t gradient) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_gradient(cheese, style, cheese->core_props.bg_gradient,
                                 gradient);
}

void cheese_style_set_bg_gradient_inherit(cheese_t *cheese,
                                          cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.bg_gradient);
}

void cheese_style_set_bg_blur(cheese_t *cheese, cheese_style_t *style,
                              f32 blur) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.bg_blur, blur);
}

void cheese_style_set_bg_blur_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.bg_blur);
}

void cheese_style_set_opacity(cheese_t *cheese, cheese_style_t *style,
                              f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_f32(cheese, style, cheese->core_props.opacity, opacity);
}

void cheese_style_set_opacity_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.opacity);
}

void cheese_style_set_text_align(cheese_t *cheese, cheese_style_t *style,
                                 cheese_alignment_t align) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_i32(cheese, style, cheese->core_props.text_align,
                            (i32)align);
}

void cheese_style_set_text_align_inherit(cheese_t *cheese,
                                         cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.text_align);
}

i32 cheese_style_get_cursor(const cheese_t *cheese,
                            const cheese_style_t *style) {
  if (!cheese || !style)
    return -1;

  return cheese_style_prop_get_i32(style, cheese->core_props.cursor, -1);
}

b32 cheese_style_get_selectable(const cheese_t *cheese,
                                const cheese_style_t *style) {
  if (!cheese || !style)
    return false;

  return cheese_style_prop_get_u32(style, cheese->core_props.selectable, 0) !=
         0;
}

b32 cheese_style_get_disabled(const cheese_t *cheese,
                              const cheese_style_t *style) {
  if (!cheese || !style)
    return false;

  return cheese_style_prop_get_u32(style, cheese->core_props.disabled, 0) != 0;
}

f32 cheese_style_get_opacity(const cheese_t *cheese,
                             const cheese_style_t *style) {
  if (!cheese || !style || !cheese->core_props.opacity)
    return 1.0f;

  return cheese_style_prop_get_f32(style, cheese->core_props.opacity, 1.0f);
}

cheese_style_len_t cheese_style_px(f32 value) {
  return (cheese_style_len_t){.value = value, .set = true};
}

f32 cheese_style_len_or(cheese_style_len_t value, f32 fallback) {
  return value.set ? value.value : fallback;
}

cheese_style_corners_t cheese_style_radii_uniform(f32 radius) {
  cheese_style_len_t len = cheese_style_px(radius);
  return (cheese_style_corners_t){len, len, len, len};
}

cheese_style_corners_t cheese_style_radii(f32 top_left, f32 top_right,
                                          f32 bottom_left, f32 bottom_right) {
  return (cheese_style_corners_t){
      .top_left = cheese_style_px(top_left),
      .top_right = cheese_style_px(top_right),
      .bottom_left = cheese_style_px(bottom_left),
      .bottom_right = cheese_style_px(bottom_right),
  };
}

cheese_style_edges_t cheese_style_edges_uniform(f32 value) {
  cheese_style_len_t len = cheese_style_px(value);
  return (cheese_style_edges_t){len, len, len, len};
}

cheese_style_edges_t cheese_style_edges(f32 left, f32 right, f32 top,
                                        f32 bottom) {
  return (cheese_style_edges_t){
      .left = cheese_style_px(left),
      .right = cheese_style_px(right),
      .top = cheese_style_px(top),
      .bottom = cheese_style_px(bottom),
  };
}

cheese_corners_t
cheese_style_corners_value(const cheese_style_corners_t *corners,
                           f32 fallback) {
  if (!corners)
    return (cheese_corners_t){fallback, fallback, fallback, fallback};

  return (cheese_corners_t){
      cheese_style_len_or(corners->top_left, fallback),
      cheese_style_len_or(corners->top_right, fallback),
      cheese_style_len_or(corners->bottom_right, fallback),
      cheese_style_len_or(corners->bottom_left, fallback),
  };
}

cheese_edges_t cheese_style_edges_value(const cheese_style_edges_t *edges,
                                        f32 fallback) {
  if (!edges)
    return (cheese_edges_t){fallback, fallback, fallback, fallback};

  return (cheese_edges_t){
      cheese_style_len_or(edges->left, fallback),
      cheese_style_len_or(edges->top, fallback),
      cheese_style_len_or(edges->right, fallback),
      cheese_style_len_or(edges->bottom, fallback),
  };
}

cheese_corners_t cheese_style_get_corner_radii(const cheese_style_t *style) {
  if (!style)
    return (cheese_corners_t){-1.0f, -1.0f, -1.0f, -1.0f};

  return cheese_style_corners_value(&style->corner_radius, -1.0f);
}

f32 cheese_style_get_pad_left(const cheese_style_t *style) {
  return cheese_style_len_or(style->padding.left, -1.0f);
}

f32 cheese_style_get_pad_bottom(const cheese_style_t *style) {
  return cheese_style_len_or(style->padding.bottom, -1.0f);
}

f32 cheese_style_get_pad_top(const cheese_style_t *style) {
  return cheese_style_len_or(style->padding.top, -1.0f);
}

f32 cheese_style_get_pad_right(const cheese_style_t *style) {
  return cheese_style_len_or(style->padding.right, -1.0f);
}

f32 cheese_style_get_margin_left(const cheese_style_t *style) {
  return cheese_style_len_or(style->margin.left, -1.0f);
}

f32 cheese_style_get_margin_bottom(const cheese_style_t *style) {
  return cheese_style_len_or(style->margin.bottom, -1.0f);
}

f32 cheese_style_get_margin_top(const cheese_style_t *style) {
  return cheese_style_len_or(style->margin.top, -1.0f);
}

f32 cheese_style_get_margin_right(const cheese_style_t *style) {
  return cheese_style_len_or(style->margin.right, -1.0f);
}

f32 cheese_style_get_margin_height(const cheese_style_t *style) {
  return cheese_style_get_margin_top(style) +
         cheese_style_get_margin_bottom(style);
}

f32 cheese_style_get_margin_width(const cheese_style_t *style) {
  return cheese_style_get_margin_left(style) +
         cheese_style_get_margin_right(style);
}
