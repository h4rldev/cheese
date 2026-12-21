/***********************************/

#include <htils/basictypes.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/theme.h>
#include <cheese/style/value.h>

/***********************************/

enum {
  THEME_COLOR_NONE = 0,
  THEME_COLOR_BACKGROUND,
  THEME_COLOR_SURFACE,
  THEME_COLOR_SURFACE_VARIANT,
  THEME_COLOR_ON_SURFACE,
  THEME_COLOR_ON_SURFACE_VARIANT,
  THEME_COLOR_OUTLINE,
  THEME_COLOR_PRIMARY,
  THEME_COLOR_ON_PRIMARY,
  THEME_COLOR_PRIMARY_CONTAINER,
  THEME_COLOR_ON_PRIMARY_CONTAINER,
  THEME_COLOR_ERROR,
  THEME_COLOR_ON_ERROR,
  THEME_COLOR_SUCCESS,
  THEME_COLOR_WARNING,
};

enum {
  THEME_METRIC_NONE = 0,
  THEME_METRIC_RADIUS_SM,
  THEME_METRIC_RADIUS_MD,
  THEME_METRIC_RADIUS_LG,
  THEME_METRIC_SPACE_XS,
  THEME_METRIC_SPACE_SM,
  THEME_METRIC_SPACE_MD,
  THEME_METRIC_SPACE_LG,
};

enum {
  THEME_RULE_BORDER_WIDTH = 1u << 0,
  THEME_RULE_FOCUS_RING_WIDTH = 1u << 1,
  THEME_RULE_FOCUS_RING_OFFSET = 1u << 2,
  THEME_RULE_TEXT_ALIGN = 1u << 3,
  THEME_RULE_CURSOR = 1u << 4,
};

/**
 * @brief One class/role rule in the shared theme table.
 * @details Color and metric fields hold token keys (0 = absent); the palette
 * supplies the values, so dark and light share one table. The `flags` bits
 * mark the numeric/choice fields that are present, because `0` is a valid
 * value for them.
 */
typedef struct {
  const char *class_name;
  cheese_role_t role;
  u32 flags;
  u8 bg, text, hover, focus, state_layer;
  u8 radius;
  u8 pad_left, pad_bottom, pad_top, pad_right;
  u8 border_color, focus_ring_color;
  f32 border_width, focus_ring_width, focus_ring_offset;
  i32 text_align, cursor;
} cheese_theme_table_rule_t;

/** The built-in class/role rules, shared by every palette. */
static const cheese_theme_table_rule_t cheese_theme_table_rules[] = {
    {
        .text = THEME_COLOR_ON_SURFACE,
        .focus_ring_color = THEME_COLOR_PRIMARY,
        .focus_ring_width = 2.0f,
        .focus_ring_offset = 2.0f,
        .flags = THEME_RULE_FOCUS_RING_WIDTH | THEME_RULE_FOCUS_RING_OFFSET,
    },
    {
        .class_name = CHEESE_CLASS_CONTAINER,
        .role = CHEESE_ROLE_CONTAINER,
        .bg = THEME_COLOR_SURFACE,
        .text = THEME_COLOR_ON_SURFACE,
        .state_layer = THEME_COLOR_ON_SURFACE,
        .radius = THEME_METRIC_RADIUS_MD,
        .pad_left = THEME_METRIC_SPACE_MD,
        .pad_bottom = THEME_METRIC_SPACE_MD,
        .pad_top = THEME_METRIC_SPACE_MD,
        .pad_right = THEME_METRIC_SPACE_MD,
    },
    {
        .class_name = CHEESE_CLASS_SCROLL,
        .role = CHEESE_ROLE_SCROLL,
    },
    {
        .class_name = CHEESE_CLASS_BUTTON,
        .role = CHEESE_ROLE_BUTTON,
        .bg = THEME_COLOR_PRIMARY,
        .text = THEME_COLOR_ON_PRIMARY,
        .state_layer = THEME_COLOR_ON_PRIMARY,
        .radius = THEME_METRIC_RADIUS_SM,
        .pad_left = THEME_METRIC_SPACE_MD,
        .pad_bottom = THEME_METRIC_SPACE_XS,
        .pad_top = THEME_METRIC_SPACE_XS,
        .pad_right = THEME_METRIC_SPACE_MD,
        .flags = THEME_RULE_CURSOR,
        .cursor = CHEESE_CURSOR_POINTER,
    },
    {
        .class_name = CHEESE_CLASS_CHECKBOX,
        .role = CHEESE_ROLE_CHECKBOX,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_ON_SURFACE,
        .state_layer = THEME_COLOR_ON_SURFACE,
        .radius = THEME_METRIC_RADIUS_SM,
        .border_color = THEME_COLOR_OUTLINE,
        .flags = THEME_RULE_BORDER_WIDTH,
        .border_width = 1.0f,
    },
    {
        .class_name = CHEESE_CLASS_RADIO,
        .role = CHEESE_ROLE_RADIO,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_ON_SURFACE,
        .state_layer = THEME_COLOR_ON_SURFACE,
        .border_color = THEME_COLOR_OUTLINE,
        .flags = THEME_RULE_BORDER_WIDTH,
        .border_width = 1.0f,
    },
    {
        .class_name = CHEESE_CLASS_SLIDER,
        .role = CHEESE_ROLE_SLIDER,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_PRIMARY,
        .state_layer = THEME_COLOR_PRIMARY,
        .radius = THEME_METRIC_RADIUS_SM,
    },
    {
        .class_name = CHEESE_CLASS_SCROLLBAR,
        .role = CHEESE_ROLE_SCROLLBAR,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_OUTLINE,
    },
    {
        .class_name = CHEESE_CLASS_PROGRESS,
        .role = CHEESE_ROLE_PROGRESS_BAR,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_PRIMARY,
        .radius = THEME_METRIC_RADIUS_SM,
    },
    {
        .class_name = CHEESE_CLASS_TEXT_INPUT,
        .role = CHEESE_ROLE_TEXT_INPUT,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_ON_SURFACE,
        .state_layer = THEME_COLOR_ON_SURFACE,
        .radius = THEME_METRIC_RADIUS_SM,
        .pad_left = THEME_METRIC_SPACE_SM,
        .pad_bottom = THEME_METRIC_SPACE_XS,
        .pad_top = THEME_METRIC_SPACE_XS,
        .pad_right = THEME_METRIC_SPACE_SM,
        .border_color = THEME_COLOR_OUTLINE,
        .focus_ring_offset = 0.0f,
        .flags = THEME_RULE_BORDER_WIDTH | THEME_RULE_FOCUS_RING_OFFSET |
                 THEME_RULE_CURSOR,
        .border_width = 1.0f,
        .cursor = CHEESE_CURSOR_TEXT,
    },
    {
        .class_name = CHEESE_CLASS_DROPDOWN,
        .role = CHEESE_ROLE_DROPDOWN,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_ON_SURFACE,
        .hover = THEME_COLOR_PRIMARY_CONTAINER,
        .radius = THEME_METRIC_RADIUS_SM,
        .pad_left = THEME_METRIC_SPACE_MD,
        .pad_bottom = THEME_METRIC_SPACE_XS,
        .pad_top = THEME_METRIC_SPACE_XS,
        .pad_right = THEME_METRIC_SPACE_MD,
        .border_color = THEME_COLOR_OUTLINE,
        .focus_ring_offset = 0.0f,
        .flags = THEME_RULE_BORDER_WIDTH | THEME_RULE_FOCUS_RING_OFFSET |
                 THEME_RULE_TEXT_ALIGN | THEME_RULE_CURSOR,
        .border_width = 1.0f,
        .text_align = CHEESE_ALIGN_START,
        .cursor = CHEESE_CURSOR_POINTER,
    },
    {
        .class_name = CHEESE_CLASS_TABS,
        .role = CHEESE_ROLE_TAB,
        .bg = THEME_COLOR_SURFACE,
        .text = THEME_COLOR_ON_SURFACE_VARIANT,
        .hover = THEME_COLOR_PRIMARY_CONTAINER,
        .focus = THEME_COLOR_PRIMARY,
        .flags = THEME_RULE_TEXT_ALIGN,
        .text_align = CHEESE_ALIGN_CENTER,
    },
    {
        .class_name = CHEESE_CLASS_LIST,
        .role = CHEESE_ROLE_LIST,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .text = THEME_COLOR_ON_SURFACE,
    },
    {
        .class_name = CHEESE_CLASS_IMAGE,
        .role = CHEESE_ROLE_IMAGE,
        .bg = THEME_COLOR_SURFACE_VARIANT,
        .radius = THEME_METRIC_RADIUS_MD,
    },
};

//
//
//

/**
 * @brief Resolve a color token against the active palette.
 *
 * @param theme The active token set.
 * @param token A `THEME_COLOR_*` key; `THEME_COLOR_NONE` returns transparent.
 *
 * @return The palette color for @p token.
 */
static cheese_color_t cheese_theme_color(const cheese_theme_t *theme,
                                         u8 token) {
  switch (token) {
  case THEME_COLOR_BACKGROUND:
    return theme->background;
  case THEME_COLOR_SURFACE:
    return theme->surface;
  case THEME_COLOR_SURFACE_VARIANT:
    return theme->surface_variant;
  case THEME_COLOR_ON_SURFACE:
    return theme->on_surface;
  case THEME_COLOR_ON_SURFACE_VARIANT:
    return theme->on_surface_variant;
  case THEME_COLOR_OUTLINE:
    return theme->outline;
  case THEME_COLOR_PRIMARY:
    return theme->primary;
  case THEME_COLOR_ON_PRIMARY:
    return theme->on_primary;
  case THEME_COLOR_PRIMARY_CONTAINER:
    return theme->primary_container;
  case THEME_COLOR_ON_PRIMARY_CONTAINER:
    return theme->on_primary_container;
  case THEME_COLOR_ERROR:
    return theme->error;
  case THEME_COLOR_ON_ERROR:
    return theme->on_error;
  case THEME_COLOR_SUCCESS:
    return theme->success;
  case THEME_COLOR_WARNING:
    return theme->warning;
  case THEME_COLOR_NONE:
  default:
    return 0;
  }
}

//
//
//

/**
 * @brief Resolve a metric token against the active palette.
 *
 * @param theme The active token set.
 * @param token A `THEME_METRIC_*` key; `THEME_METRIC_NONE` returns `-1`
 * (inherit).
 *
 * @return The palette metric for @p token, or `-1.0f`.
 */
static f32 cheese_theme_metric(const cheese_theme_t *theme, u8 token) {
  switch (token) {
  case THEME_METRIC_RADIUS_SM:
    return theme->radius_sm;
  case THEME_METRIC_RADIUS_MD:
    return theme->radius_md;
  case THEME_METRIC_RADIUS_LG:
    return theme->radius_lg;
  case THEME_METRIC_SPACE_XS:
    return theme->space_xs;
  case THEME_METRIC_SPACE_SM:
    return theme->space_sm;
  case THEME_METRIC_SPACE_MD:
    return theme->space_md;
  case THEME_METRIC_SPACE_LG:
    return theme->space_lg;
  case THEME_METRIC_NONE:
  default:
    return -1.0f;
  }
}

//
//
//

/**
 * @brief Build one style from a rule and the active token set.
 *
 * @param cheese The cheese context (for the arena and core prop ids).
 * @param style The style to fill.
 * @param theme The active token set.
 * @param rule The rule to apply.
 */
static void cheese_theme_build_rule(cheese_t *cheese, cheese_style_t *style,
                                    const cheese_theme_t *theme,
                                    const cheese_theme_table_rule_t *rule) {
  if (rule->bg)
    cheese_style_set_bg_color(style, cheese_theme_color(theme, rule->bg));
  if (rule->text)
    cheese_style_set_text_color(style, cheese_theme_color(theme, rule->text));
  if (rule->hover)
    cheese_style_set_hover_color(style, cheese_theme_color(theme, rule->hover));
  if (rule->focus)
    cheese_style_set_focus_color(style, cheese_theme_color(theme, rule->focus));
  if (rule->state_layer)
    cheese_style_set_state_layer_color(
        style, cheese_theme_color(theme, rule->state_layer));
  if (rule->border_color)
    cheese_style_set_border_color(
        cheese, style, cheese_theme_color(theme, rule->border_color));
  if (rule->focus_ring_color)
    cheese_style_set_focus_ring_color(
        cheese, style, cheese_theme_color(theme, rule->focus_ring_color));

  if (rule->radius)
    cheese_style_set_corner_radius_uniform(
        style, cheese_theme_metric(theme, rule->radius));
  if (rule->pad_left || rule->pad_bottom || rule->pad_top || rule->pad_right)
    cheese_style_set_padding(style, cheese_theme_metric(theme, rule->pad_left),
                             cheese_theme_metric(theme, rule->pad_bottom),
                             cheese_theme_metric(theme, rule->pad_top),
                             cheese_theme_metric(theme, rule->pad_right));

  if (rule->flags & THEME_RULE_BORDER_WIDTH)
    cheese_style_set_border_width(cheese, style, rule->border_width);
  if (rule->flags & THEME_RULE_FOCUS_RING_WIDTH)
    cheese_style_set_focus_ring_width(cheese, style, rule->focus_ring_width);
  if (rule->flags & THEME_RULE_FOCUS_RING_OFFSET)
    cheese_style_set_focus_ring_offset(cheese, style, rule->focus_ring_offset);
  if (rule->flags & THEME_RULE_TEXT_ALIGN)
    cheese_style_prop_set_i32(cheese, style, cheese->core_props.text_align,
                              rule->text_align);
  if (rule->flags & THEME_RULE_CURSOR)
    cheese_style_set_cursor(cheese, style, (cheese_cursor_t)rule->cursor);
}

//
//
//

/**
 * @brief Whether a style carries one of the callback properties.
 * @details `bg/paint` only counts as a callback when its kind is
 * @c CHEESE_PAINT_CUSTOM; solid and gradient paints are data and allowed. The
 * four core pointer properties and the widget mark painters are callbacks by
 * definition.
 *
 * @param cheese The cheese context (for the core property ids).
 * @param style The style to inspect.
 * @param checkbox_check The interned `"checkbox/check"` property id.
 * @param radio_dot The interned `"radio/dot"` property id.
 * @param dropdown_chevron The interned `"dropdown/chevron"` property id.
 * @param tabs_indicator_painter The interned `"tabs/indicator/painter"` id.
 *
 * @return True when a callback property is present.
 */
static b32 cheese_theme_rule_has_callback(const cheese_t *cheese,
                                          const cheese_style_t *style,
                                          u32 checkbox_check, u32 radio_dot,
                                          u32 dropdown_chevron,
                                          u32 tabs_indicator_painter) {
  for (u32 i = 0; i < style->prop_count; i++) {
    const cheese_prop_t *prop = &style->props[i];
    const u32 id = prop->id;

    if (id && (id == cheese->core_props.border_painter ||
               id == cheese->core_props.text_glyph ||
               id == cheese->core_props.draw_filter || id == checkbox_check ||
               id == radio_dot || id == dropdown_chevron ||
               id == tabs_indicator_painter))
      return true;

    if (id && id == cheese->core_props.bg_paint &&
        prop->kind == CHEESE_PROP_PTR) {
      const cheese_paint_t *paint = prop->ptr;
      if (paint && paint->kind == CHEESE_PAINT_CUSTOM)
        return true;
    }
  }

  return false;
}

//
//
//

/**
 * @brief Register one style per theme rule and apply the base rule.
 * @details The classless rule becomes the root scope's style; every other rule
 * becomes a named class in the per-frame class registry.
 *
 * @param cheese The cheese context.
 * @param theme The palette and metrics to build the rules from.
 */

static void cheese_theme_register_classes(cheese_t *cheese,
                                          const cheese_theme_t *theme) {
  for (u64 i = 0; i < sizeof(cheese_theme_table_rules) /
                          sizeof(cheese_theme_table_rules[0]);
       i++) {
    const cheese_theme_table_rule_t *rule = &cheese_theme_table_rules[i];
    cheese_style_t style = cheese_style_new();
    cheese_theme_build_rule(cheese, &style, theme, rule);

    if (!rule->class_name) {
      cheese->scope_stack[0].style = style;
      cheese->style_dirty = true;
      continue;
    }

    cheese_style_class_register(cheese, rule->class_name, style);
    if (rule->role != CHEESE_ROLE_NONE)
      cheese_style_role_register(cheese, rule->role, style);
  }
}

//
//
//

cheese_theme_t cheese_theme_dark(void) {
  return (cheese_theme_t){
      .background = cheese_color_rgba(20, 18, 24, 255),
      .surface = cheese_color_rgba(28, 27, 31, 255),
      .surface_variant = cheese_color_rgba(43, 41, 48, 255),
      .on_surface = cheese_color_rgba(230, 224, 233, 255),
      .on_surface_variant = cheese_color_rgba(202, 196, 208, 255),
      .outline = cheese_color_rgba(147, 143, 153, 255),

      .primary = cheese_color_rgba(208, 188, 255, 255),
      .on_primary = cheese_color_rgba(56, 30, 114, 255),
      .primary_container = cheese_color_rgba(79, 55, 139, 255),
      .on_primary_container = cheese_color_rgba(234, 221, 255, 255),

      .error = cheese_color_rgba(242, 184, 181, 255),
      .on_error = cheese_color_rgba(96, 20, 16, 255),
      .success = cheese_color_rgba(122, 219, 143, 255),
      .warning = cheese_color_rgba(255, 180, 171, 255),

      .radius_sm = 4.0f,
      .radius_md = 8.0f,
      .radius_lg = 16.0f,
      .space_xs = 4.0f,
      .space_sm = 8.0f,
      .space_md = 12.0f,
      .space_lg = 16.0f,
  };
}

cheese_theme_t cheese_theme_light(void) {
  return (cheese_theme_t){
      .background = cheese_color_rgba(238, 232, 245, 255),
      .surface = cheese_color_rgba(254, 247, 255, 255),
      .surface_variant = cheese_color_rgba(231, 224, 236, 255),
      .on_surface = cheese_color_rgba(29, 27, 32, 255),
      .on_surface_variant = cheese_color_rgba(73, 69, 79, 255),
      .outline = cheese_color_rgba(121, 116, 126, 255),

      .primary = cheese_color_rgba(103, 80, 164, 255),
      .on_primary = cheese_color_rgba(255, 255, 255, 255),
      .primary_container = cheese_color_rgba(234, 221, 255, 255),
      .on_primary_container = cheese_color_rgba(33, 0, 93, 255),

      .error = cheese_color_rgba(179, 38, 30, 255),
      .on_error = cheese_color_rgba(255, 255, 255, 255),
      .success = cheese_color_rgba(46, 125, 50, 255),
      .warning = cheese_color_rgba(237, 108, 2, 255),

      .radius_sm = 4.0f,
      .radius_md = 8.0f,
      .radius_lg = 16.0f,
      .space_xs = 4.0f,
      .space_sm = 8.0f,
      .space_md = 12.0f,
      .space_lg = 16.0f,
  };
}

void cheese_theme_apply(cheese_t *cheese, const cheese_theme_t *theme) {
  if (!cheese || !theme) {
    cheese_log_error("cheese_theme_apply: Invalid parameters");
    return;
  }

  cheese->theme_palette = *theme;
  cheese->theme_applied = true;
}

const cheese_theme_t *cheese_theme_palette(const cheese_t *cheese) {
  return (cheese && cheese->theme_applied) ? &cheese->theme_palette : null;
}

void cheese_theme_apply_rules(cheese_t *cheese,
                              const cheese_theme_rule_t *rules, u32 count) {
  if (!cheese || (!rules && count)) {
    cheese_log_error("cheese_theme_apply_rules: Invalid parameters");
    return;
  }

  u32 checkbox_check = cheese_style_prop_register(
      cheese, CHEESE_PROP_CHECKBOX_CHECK, CHEESE_PROP_PTR);
  u32 radio_dot = cheese_style_prop_register(cheese, CHEESE_PROP_RADIO_DOT,
                                             CHEESE_PROP_PTR);
  u32 dropdown_chevron = cheese_style_prop_register(
      cheese, CHEESE_PROP_DROPDOWN_CHEVRON, CHEESE_PROP_PTR);
  u32 tabs_indicator_painter = cheese_style_prop_register(
      cheese, CHEESE_PROP_TABS_INDICATOR_PAINTER, CHEESE_PROP_PTR);

  for (u32 i = 0; i < count; i++) {
    const cheese_theme_rule_t *rule = &rules[i];

    if (cheese_theme_rule_has_callback(cheese, &rule->style, checkbox_check,
                                       radio_dot, dropdown_chevron,
                                       tabs_indicator_painter)) {
      cheese_log_error("cheese_theme_apply_rules: rule %u sets a callback "
                       "property; a theme carries values, not behaviour",
                       i);
      continue;
    }

    if (!rule->class_name) {
      cheese->scope_stack[0].style = rule->style;
      cheese->style_dirty = true;
      continue;
    }

    cheese_style_class_register(cheese, rule->class_name, rule->style);
    if (rule->role != CHEESE_ROLE_NONE)
      cheese_style_role_register(cheese, rule->role, rule->style);
  }
}

void cheese_theme_frame_begin(cheese_t *cheese) {
  if (!cheese || !cheese->theme_applied || !cheese->frame_arena)
    return;

  cheese_theme_register_classes(cheese, &cheese->theme_palette);
}
