/***********************************/

#include <htils/basictypes.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/style/internal.h>
#include <cheese/style/prop.h>

/***********************************/

/**
 * @brief Validate a property entry against the registry before storing it.
 * @details Checks that @p prop is registered and that @p value's kind matches
 * the registered kind (callback properties store a pointer payload); on success
 * the value's id is set to @p prop.
 *
 * @param prop The property id.
 * @param value The entry to validate and normalize.
 *
 * @return True when the entry may be stored.
 */
static b32 cheese_style_prop_validate(u32 prop, cheese_prop_t *value) {
  if (prop == 0 || !value)
    return false;

  cheese_prop_kind_t kind;
  if (!cheese_prop_registry_kind(prop, &kind)) {
    cheese_log_error("cheese_style_prop_set: Unknown property %u", prop);
    return false;
  }

  cheese_prop_kind_t expected =
      kind == CHEESE_PROP_CALLBACK ? CHEESE_PROP_PTR : kind;
  if (value->kind != (u8)expected) {
    cheese_log_error("cheese_style_prop_set: Property %u expects kind %d, "
                     "got %u",
                     prop, (i32)expected, (u32)value->kind);
    return false;
  }

  value->id = prop;
  return true;
}

//
//
//

u32 cheese_style_prop_register(cheese_t *cheese, const cstr *name,
                               cheese_prop_kind_t kind) {
  return cheese_style_prop_register_sized(cheese, name, kind, 0);
}

u32 cheese_style_prop_register_sized(cheese_t *cheese, const cstr *name,
                                     cheese_prop_kind_t kind, u32 size) {
  if (!cheese || !name || !*name)
    return 0;

  if (kind >= CHEESE_PROP_KIND_COUNT) {
    cheese_log_error("cheese_style_prop_register: Invalid kind %d", (i32)kind);
    return 0;
  }

  if (kind != CHEESE_PROP_PTR && kind != CHEESE_PROP_CALLBACK)
    size = 0;

  return cheese_prop_registry_register(name, kind, size);
}

b32 cheese_style_prop_lookup(const cstr *name, u32 *id,
                             cheese_prop_kind_t *kind) {
  return cheese_prop_registry_find(name, id, kind);
}

b32 cheese_style_prop_is_callback(u32 prop) {
  cheese_prop_kind_t kind;
  return cheese_prop_registry_kind(prop, &kind) && kind == CHEESE_PROP_CALLBACK;
}

void cheese_style_prop_register_core(cheese_t *cheese) {
  if (!cheese)
    return;
  static const char *const side_width[4] = {
      CHEESE_PROP_BORDER_LEFT_WIDTH, CHEESE_PROP_BORDER_TOP_WIDTH,
      CHEESE_PROP_BORDER_RIGHT_WIDTH, CHEESE_PROP_BORDER_BOTTOM_WIDTH};
  static const char *const side_color[4] = {
      CHEESE_PROP_BORDER_LEFT_COLOR, CHEESE_PROP_BORDER_TOP_COLOR,
      CHEESE_PROP_BORDER_RIGHT_COLOR, CHEESE_PROP_BORDER_BOTTOM_COLOR};
  static const char *const corner_color[4] = {
      CHEESE_PROP_BORDER_TOP_LEFT_COLOR, CHEESE_PROP_BORDER_TOP_RIGHT_COLOR,
      CHEESE_PROP_BORDER_BOTTOM_RIGHT_COLOR,
      CHEESE_PROP_BORDER_BOTTOM_LEFT_COLOR};

  cheese->core_props.border_color = cheese_style_prop_register(
      cheese, CHEESE_PROP_BORDER_COLOR, CHEESE_PROP_COLOR);
  cheese->core_props.border_width = cheese_style_prop_register(
      cheese, CHEESE_PROP_BORDER_WIDTH, CHEESE_PROP_F32);
  cheese->core_props.border_sides = cheese_style_prop_register(
      cheese, CHEESE_PROP_BORDER_SIDES, CHEESE_PROP_U32);

  for (u32 i = 0; i < 4; i++) {
    cheese->core_props.border_side_width[i] =
        cheese_style_prop_register(cheese, side_width[i], CHEESE_PROP_F32);
    cheese->core_props.border_side_color[i] =
        cheese_style_prop_register(cheese, side_color[i], CHEESE_PROP_COLOR);
    cheese->core_props.border_corner_color[i] =
        cheese_style_prop_register(cheese, corner_color[i], CHEESE_PROP_COLOR);
  }

  cheese->core_props.border_dash = cheese_style_prop_register(
      cheese, CHEESE_PROP_BORDER_DASH, CHEESE_PROP_F32);
  cheese->core_props.border_gap = cheese_style_prop_register(
      cheese, CHEESE_PROP_BORDER_GAP, CHEESE_PROP_F32);
  cheese->core_props.border_dash_offset = cheese_style_prop_register(
      cheese, CHEESE_PROP_BORDER_DASH_OFFSET, CHEESE_PROP_F32);
  cheese->core_props.border_painter = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_BORDER_PAINTER, CHEESE_PROP_CALLBACK,
      sizeof(cheese_border_painter_t));

  cheese->core_props.focus_ring_color = cheese_style_prop_register(
      cheese, CHEESE_PROP_FOCUS_RING_COLOR, CHEESE_PROP_COLOR);
  cheese->core_props.focus_ring_width = cheese_style_prop_register(
      cheese, CHEESE_PROP_FOCUS_RING_WIDTH, CHEESE_PROP_F32);
  cheese->core_props.focus_ring_offset = cheese_style_prop_register(
      cheese, CHEESE_PROP_FOCUS_RING_OFFSET, CHEESE_PROP_F32);
  cheese->core_props.bg_gradient = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_BG_GRADIENT, CHEESE_PROP_PTR,
      sizeof(cheese_gradient_t));
  cheese->core_props.bg_blur =
      cheese_style_prop_register(cheese, CHEESE_PROP_BG_BLUR, CHEESE_PROP_F32);
  cheese->core_props.bg_paint = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_BG_PAINT, CHEESE_PROP_PTR, sizeof(cheese_paint_t));
  cheese->core_props.opacity =
      cheese_style_prop_register(cheese, CHEESE_PROP_OPACITY, CHEESE_PROP_F32);
  cheese->core_props.draw_filter = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_DRAW_FILTER, CHEESE_PROP_CALLBACK,
      sizeof(cheese_primitive_filter_t));
  cheese->core_props.text_align = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_ALIGN, CHEESE_PROP_I32);
  cheese->core_props.text_decoration = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_DECORATION, CHEESE_PROP_U32);
  cheese->core_props.text_line_height = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_LINE_HEIGHT, CHEESE_PROP_F32);
  cheese->core_props.text_letter_spacing = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_LETTER_SPACING, CHEESE_PROP_F32);
  cheese->core_props.text_weight = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_WEIGHT, CHEESE_PROP_F32);
  cheese->core_props.text_style = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_STYLE, CHEESE_PROP_I32);
  cheese->core_props.text_direction = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_DIRECTION, CHEESE_PROP_I32);
  cheese->core_props.text_glyph = cheese_style_prop_register_sized(
      cheese, CHEESE_PROP_TEXT_GLYPH, CHEESE_PROP_CALLBACK,
      sizeof(cheese_glyph_filter_t));
  cheese->core_props.cursor =
      cheese_style_prop_register(cheese, CHEESE_PROP_CURSOR, CHEESE_PROP_I32);
  cheese->core_props.selectable = cheese_style_prop_register(
      cheese, CHEESE_PROP_SELECTABLE, CHEESE_PROP_U32);
  cheese->core_props.disabled =
      cheese_style_prop_register(cheese, CHEESE_PROP_DISABLED, CHEESE_PROP_U32);

  cheese->core_props.state_hover_alpha = cheese_style_prop_register(
      cheese, CHEESE_PROP_STATE_HOVER_ALPHA, CHEESE_PROP_F32);
  cheese->core_props.state_focus_alpha = cheese_style_prop_register(
      cheese, CHEESE_PROP_STATE_FOCUS_ALPHA, CHEESE_PROP_F32);
  cheese->core_props.state_pressed_alpha = cheese_style_prop_register(
      cheese, CHEESE_PROP_STATE_PRESSED_ALPHA, CHEESE_PROP_F32);
  cheese->core_props.state_disabled_alpha = cheese_style_prop_register(
      cheese, CHEESE_PROP_STATE_DISABLED_ALPHA, CHEESE_PROP_F32);

  cheese->core_props.shadow_color = cheese_style_prop_register(
      cheese, CHEESE_PROP_SHADOW_COLOR, CHEESE_PROP_COLOR);
  cheese->core_props.shadow_blur = cheese_style_prop_register(
      cheese, CHEESE_PROP_SHADOW_BLUR, CHEESE_PROP_F32);
  cheese->core_props.shadow_spread = cheese_style_prop_register(
      cheese, CHEESE_PROP_SHADOW_SPREAD, CHEESE_PROP_F32);
  cheese->core_props.shadow_offset_x = cheese_style_prop_register(
      cheese, CHEESE_PROP_SHADOW_OFFSET_X, CHEESE_PROP_F32);
  cheese->core_props.shadow_offset_y = cheese_style_prop_register(
      cheese, CHEESE_PROP_SHADOW_OFFSET_Y, CHEESE_PROP_F32);
  cheese->core_props.shadow_inset = cheese_style_prop_register(
      cheese, CHEESE_PROP_SHADOW_INSET, CHEESE_PROP_U32);
}

void cheese_style_prop_set(cheese_t *cheese, cheese_style_t *style, u32 prop,
                           cheese_prop_t value) {
  if (!cheese || !style || !cheese->frame_arena)
    return;
  if (!cheese_style_prop_validate(prop, &value))
    return;

  cheese_style_prop_put(cheese->frame_arena, style, value);
}

void cheese_style_prop_set_arena(arena_t *arena, cheese_style_t *style,
                                 u32 prop, cheese_prop_t value) {
  if (!arena || !style)
    return;
  if (!cheese_style_prop_validate(prop, &value))
    return;

  value = cheese_style_prop_copy_payload(arena, value);
  cheese_style_prop_put(arena, style, value);
}

void cheese_style_prop_set_color(cheese_t *cheese, cheese_style_t *style,
                                 u32 prop, cheese_color_t color) {
  cheese_style_prop_set(
      cheese, style, prop,
      (cheese_prop_t){.kind = CHEESE_PROP_COLOR, .color = color});
}

void cheese_style_prop_set_f32(cheese_t *cheese, cheese_style_t *style,
                               u32 prop, f32 value) {
  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_F32, .f32 = value});
}

void cheese_style_prop_set_u32(cheese_t *cheese, cheese_style_t *style,
                               u32 prop, u32 value) {
  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_U32, .u32 = value});
}

void cheese_style_prop_set_i32(cheese_t *cheese, cheese_style_t *style,
                               u32 prop, i32 value) {
  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_I32, .i32 = value});
}

void cheese_style_prop_set_gradient(cheese_t *cheese, cheese_style_t *style,
                                    u32 prop, cheese_gradient_t gradient) {
  if (!cheese || !style || prop == 0 || !cheese->frame_arena)
    return;

  cheese_gradient_t *copy =
      arena_alloc(cheese->frame_arena, cheese_gradient_t, 1);
  *copy = gradient;

  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = copy});
}

void cheese_style_prop_set_paint(cheese_t *cheese, cheese_style_t *style,
                                 u32 prop, cheese_paint_t paint) {
  if (!cheese || !style || prop == 0 || !cheese->frame_arena)
    return;

  cheese_paint_t *copy = arena_alloc(cheese->frame_arena, cheese_paint_t, 1);
  *copy = paint;

  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = copy});
}

void cheese_style_prop_set_glyph(cheese_t *cheese, cheese_style_t *style,
                                 u32 prop, cheese_glyph_filter_t filter) {
  if (!cheese || !style || prop == 0 || !cheese->frame_arena)
    return;

  cheese_glyph_filter_t *copy =
      arena_alloc(cheese->frame_arena, cheese_glyph_filter_t, 1);
  *copy = filter;

  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = copy});
}

void cheese_style_prop_set_draw_filter(cheese_t *cheese, cheese_style_t *style,
                                       u32 prop,
                                       cheese_primitive_filter_t filter) {
  if (!cheese || !style || prop == 0 || !cheese->frame_arena)
    return;

  cheese_primitive_filter_t *copy =
      arena_alloc(cheese->frame_arena, cheese_primitive_filter_t, 1);
  *copy = filter;

  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = copy});
}

void cheese_style_prop_set_border_painter(cheese_t *cheese,
                                          cheese_style_t *style,
                                          cheese_border_painter_t painter) {
  if (!cheese || !style || !cheese->frame_arena)
    return;

  cheese_border_painter_t *copy =
      arena_alloc(cheese->frame_arena, cheese_border_painter_t, 1);
  *copy = painter;

  cheese_style_prop_set(cheese, style, cheese->core_props.border_painter,
                        (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = copy});
}

void cheese_style_prop_set_mark(cheese_t *cheese, cheese_style_t *style,
                                u32 prop, cheese_mark_painter_t painter) {
  if (!cheese || !style || prop == 0 || !cheese->frame_arena)
    return;

  cheese_mark_painter_t *copy =
      arena_alloc(cheese->frame_arena, cheese_mark_painter_t, 1);
  *copy = painter;

  cheese_style_prop_set(cheese, style, prop,
                        (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = copy});
}

b32 cheese_style_prop_get(const cheese_style_t *style, u32 prop,
                          cheese_prop_t *out) {
  if (!style || prop == 0)
    return false;

  for (u32 i = 0; i < style->prop_count; i++) {
    if (style->props[i].id != prop)
      continue;

    if (out)
      *out = style->props[i];

    return true;
  }

  return false;
}

cheese_color_t cheese_style_prop_get_color(const cheese_style_t *style,
                                           u32 prop, cheese_color_t fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_COLOR)
    return value.color;

  return fallback;
}

f32 cheese_style_prop_get_f32(const cheese_style_t *style, u32 prop,
                              f32 fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_F32)
    return value.f32;

  return fallback;
}

u32 cheese_style_prop_get_u32(const cheese_style_t *style, u32 prop,
                              u32 fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_U32)
    return value.u32;

  return fallback;
}

i32 cheese_style_prop_get_i32(const cheese_style_t *style, u32 prop,
                              i32 fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_I32)
    return value.i32;

  return fallback;
}

void cheese_style_prop_remove(cheese_t *cheese, cheese_style_t *style,
                              u32 prop) {
  if (!cheese || !cheese->frame_arena)
    return;
  cheese_style_prop_remove_arena(cheese->frame_arena, style, prop);
}

void cheese_style_prop_remove_arena(arena_t *arena, cheese_style_t *style,
                                    u32 prop) {
  if (!arena || !style || prop == 0)
    return;

  u32 n = style->prop_count;
  b32 found = false;
  for (u32 i = 0; i < n; i++)
    if (style->props[i].id == prop) {
      found = true;
      break;
    }
  if (!found)
    return;

  // A style is a value: copies share the prop array, so removal must not edit
  // it in place or it would strip the prop from every copy.
  cheese_prop_t *trimmed = arena_alloc(arena, cheese_prop_t, n);
  if (!trimmed)
    return;
  u32 out = 0;
  for (u32 i = 0; i < n; i++) {
    if (style->props[i].id == prop)
      continue;
    trimmed[out++] = style->props[i];
  }

  style->props = trimmed;
  style->prop_count = out;
}

cheese_gradient_t cheese_style_prop_get_gradient(const cheese_style_t *style,
                                                 u32 prop,
                                                 cheese_gradient_t fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_PTR) {
    return *(cheese_gradient_t *)value.ptr;
  }

  return fallback;
}

cheese_paint_t cheese_style_prop_get_paint(const cheese_style_t *style,
                                           u32 prop, cheese_paint_t fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_PTR)
    return *(cheese_paint_t *)value.ptr;

  return fallback;
}

cheese_mark_painter_t
cheese_style_prop_get_mark(const cheese_style_t *style, u32 prop,
                           cheese_mark_painter_t fallback) {
  cheese_prop_t value;
  if (cheese_style_prop_get(style, prop, &value) &&
      value.kind == CHEESE_PROP_PTR)
    return *(cheese_mark_painter_t *)value.ptr;

  return fallback;
}
