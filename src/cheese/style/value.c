/***********************************/

#include <htils/basictypes.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/style/internal.h>
#include <cheese/style/prop.h>
#include <cheese/style/value.h>

/***********************************/

static inline void warn_if_color_will_get_inherited(const cstr *scope) {
  cheese_log_warning("%s: Color set to 0 will be overwritten by inheritance",
                     scope);
}

//
//
//

/**
 * @brief Warn when a negative float would silently inherit.
 *
 * @param scope The calling function's name, for the message.
 */

static inline void warn_if_float_will_get_inherited(const cstr *scope) {
  cheese_log_warning("%s: Negative floats will be overwritten by inheritance",
                     scope);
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

  if (dest->corner_radius.top_left < 0.0f)
    dest->corner_radius.top_left = src->corner_radius.top_left;
  if (dest->corner_radius.top_right < 0.0f)
    dest->corner_radius.top_right = src->corner_radius.top_right;
  if (dest->corner_radius.bottom_right < 0.0f)
    dest->corner_radius.bottom_right = src->corner_radius.bottom_right;
  if (dest->corner_radius.bottom_left < 0.0f)
    dest->corner_radius.bottom_left = src->corner_radius.bottom_left;

  if (dest->padding.left < 0.0f)
    dest->padding.left = src->padding.left;
  if (dest->padding.bottom < 0.0f)
    dest->padding.bottom = src->padding.bottom;
  if (dest->padding.top < 0.0f)
    dest->padding.top = src->padding.top;
  if (dest->padding.right < 0.0f)
    dest->padding.right = src->padding.right;

  if (dest->margin.left < 0.0f)
    dest->margin.left = src->margin.left;
  if (dest->margin.right < 0.0f)
    dest->margin.right = src->margin.right;
  if (dest->margin.top < 0.0f)
    dest->margin.top = src->margin.top;
  if (dest->margin.bottom < 0.0f)
    dest->margin.bottom = src->margin.bottom;

  if (dest->font_size == 0)
    dest->font_size = src->font_size;

  for (u32 i = 0; i < src->prop_count; i++) {
    const cheese_prop_t *prop = &src->props[i];
    if (cheese_style_prop_find(dest, prop->id))
      continue;

    cheese_style_prop_put(arena, dest, *prop);
  }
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

  if (src->corner_radius.top_left >= 0.0f)
    dest->corner_radius.top_left = src->corner_radius.top_left;
  if (src->corner_radius.top_right >= 0.0f)
    dest->corner_radius.top_right = src->corner_radius.top_right;
  if (src->corner_radius.bottom_right >= 0.0f)
    dest->corner_radius.bottom_right = src->corner_radius.bottom_right;
  if (src->corner_radius.bottom_left >= 0.0f)
    dest->corner_radius.bottom_left = src->corner_radius.bottom_left;

  if (src->padding.left >= 0.0f)
    dest->padding.left = src->padding.left;
  if (src->padding.right >= 0.0f)
    dest->padding.right = src->padding.right;
  if (src->padding.top >= 0.0f)
    dest->padding.top = src->padding.top;
  if (src->padding.bottom >= 0.0f)
    dest->padding.bottom = src->padding.bottom;

  if (src->margin.left >= 0.0f)
    dest->margin.left = src->margin.left;
  if (src->margin.right >= 0.0f)
    dest->margin.right = src->margin.right;
  if (src->margin.top >= 0.0f)
    dest->margin.top = src->margin.top;
  if (src->margin.bottom >= 0.0f)
    dest->margin.bottom = src->margin.bottom;

  if (src->font_size)
    dest->font_size = src->font_size;

  for (u32 i = 0; i < src->prop_count; i++)
    cheese_style_prop_put(arena, dest, src->props[i]);
}

cheese_style_t cheese_style_new(void) {
  return (cheese_style_t){
      .bg_color = 0,
      .hover_color = 0,
      .pressed_color = 0,
      .disabled_color = 0,
      .focus_color = 0,
      .text_color = 0,
      .state_layer_color = 0,

      .corner_radius = {-1.0f, -1.0f, -1.0f, -1.0f},
      .padding = {-1.0f, -1.0f, -1.0f, -1.0f},
      .margin = {-1.0f, -1.0f, -1.0f, -1.0f},

      .font_size = 0,

      .props = null,
      .prop_count = 0,
  };
}

cheese_style_t *cheese_current_style(cheese_t *cheese) {
  if (cheese->style_dirty) {
    cheese_style_t resolved = cheese_style_new();
    for (u32 i = cheese->scope_depth; i-- > 0;)
      cheese_style_merge(cheese->frame_arena, &resolved,
                         &cheese->scope_stack[i].style);

    cheese->resolved_style = resolved;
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

  style->corner_radius = (cheese_corners_t){-1.0f, -1.0f, -1.0f, -1.0f};
}

void cheese_style_set_corner_radius_uniform(cheese_style_t *style, f32 radius) {
  if (!style) {
    cheese_log_error("cheese_style_set_corner_radius_uniform: Invalid style");
    return;
  }

  if (radius < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_corner_radius_uniform");

  style->corner_radius.top_left = radius;
  style->corner_radius.top_right = radius;
  style->corner_radius.bottom_left = radius;
  style->corner_radius.bottom_right = radius;
}

void cheese_style_set_corner_radius(cheese_style_t *style, f32 top_left,
                                    f32 top_right, f32 bottom_left,
                                    f32 bottom_right) {
  if (!style) {
    cheese_log_error("cheese_style_set_corner_radius: Invalid style");
    return;
  }

  if (top_left < 0.0f || top_right < 0.0f || bottom_left < 0.0f ||
      bottom_right < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_corner_radius");

  style->corner_radius.top_left = top_left;
  style->corner_radius.top_right = top_right;
  style->corner_radius.bottom_left = bottom_left;
  style->corner_radius.bottom_right = bottom_right;
}

void cheese_style_set_padding_inherit(cheese_style_t *style) {
  if (!style) {
    cheese_log_error("cheese_style_set_padding_inherit: Invalid style");
    return;
  }

  style->padding = (cheese_edges_t){-1.0f, -1.0f, -1.0f, -1.0f};
}

void cheese_style_set_padding_uniform(cheese_style_t *style, f32 padding) {
  if (!style) {
    cheese_log_error("cheese_style_set_padding_uniform: Invalid style");
    return;
  }

  if (padding < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_padding_uniform");

  style->padding.left = padding;
  style->padding.right = padding;
  style->padding.top = padding;
  style->padding.bottom = padding;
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

  style->padding.left = padding_left;
  style->padding.right = padding_right;
  style->padding.top = padding_top;
  style->padding.bottom = padding_bottom;
}

void cheese_style_set_margin_inherit(cheese_style_t *style) {
  if (!style) {
    cheese_log_error("cheese_style_set_margin_inherit: Invalid style");
    return;
  }

  style->margin = (cheese_edges_t){-1.0f, -1.0f, -1.0f, -1.0f};
}

void cheese_style_set_margin_uniform(cheese_style_t *style, f32 margin) {
  if (!style) {
    cheese_log_error("cheese_style_set_margin_uniform: Invalid style");
    return;
  }

  if (margin < 0.0f)
    warn_if_float_will_get_inherited("cheese_style_set_margin_uniform");

  style->margin.left = margin;
  style->margin.right = margin;
  style->margin.top = margin;
  style->margin.bottom = margin;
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

  style->margin.left = margin_left;
  style->margin.bottom = margin_bottom;
  style->margin.top = margin_top;
  style->margin.right = margin_right;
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

b32 cheese_style_get_selectable(const cheese_t *cheese,
                                const cheese_style_t *style) {
  if (!cheese || !style)
    return false;

  return cheese_style_prop_get_u32(style, cheese->core_props.selectable, 0) !=
         0;
}

i32 cheese_style_get_cursor(const cheese_t *cheese,
                            const cheese_style_t *style) {
  if (!cheese || !style)
    return -1;

  return cheese_style_prop_get_i32(style, cheese->core_props.cursor, -1);
}

void cheese_style_set_text_decoration(cheese_t *cheese, cheese_style_t *style,
                                      cheese_text_decoration_t decoration) {
  if (!cheese || !style)
    return;

  cheese_style_prop_set_u32(cheese, style, cheese->core_props.text_decoration,
                            (u32)decoration);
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

void cheese_style_set_shadow_inherit(cheese_t *cheese, cheese_style_t *style) {
  if (!cheese || !style)
    return;

  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_color);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_blur);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_spread);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_offset_x);
  cheese_style_prop_remove(cheese, style, cheese->core_props.shadow_offset_y);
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
