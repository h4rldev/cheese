#ifndef CHEESE_STYLE_PROP_H
#define CHEESE_STYLE_PROP_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

#define CHEESE_PROP_BORDER_COLOR "border/color"
#define CHEESE_PROP_BORDER_WIDTH "border/width"
#define CHEESE_PROP_BORDER_SIDES "border/sides"
#define CHEESE_PROP_BORDER_LEFT_WIDTH "border/left/width"
#define CHEESE_PROP_BORDER_TOP_WIDTH "border/top/width"
#define CHEESE_PROP_BORDER_RIGHT_WIDTH "border/right/width"
#define CHEESE_PROP_BORDER_BOTTOM_WIDTH "border/bottom/width"
#define CHEESE_PROP_BORDER_LEFT_COLOR "border/left/color"
#define CHEESE_PROP_BORDER_TOP_COLOR "border/top/color"
#define CHEESE_PROP_BORDER_RIGHT_COLOR "border/right/color"
#define CHEESE_PROP_BORDER_BOTTOM_COLOR "border/bottom/color"
#define CHEESE_PROP_BORDER_TOP_LEFT_COLOR "border/top_left/color"
#define CHEESE_PROP_BORDER_TOP_RIGHT_COLOR "border/top_right/color"
#define CHEESE_PROP_BORDER_BOTTOM_RIGHT_COLOR "border/bottom_right/color"
#define CHEESE_PROP_BORDER_BOTTOM_LEFT_COLOR "border/bottom_left/color"
#define CHEESE_PROP_BORDER_DASH "border/dash"
#define CHEESE_PROP_BORDER_GAP "border/gap"
#define CHEESE_PROP_BORDER_DASH_OFFSET "border/dash_offset"
#define CHEESE_PROP_BORDER_PAINTER "border/painter"
#define CHEESE_PROP_FOCUS_RING_COLOR "focus_ring/color"
#define CHEESE_PROP_FOCUS_RING_WIDTH "focus_ring/width"
#define CHEESE_PROP_FOCUS_RING_OFFSET "focus_ring/offset"
#define CHEESE_PROP_BG_GRADIENT "bg/gradient"
#define CHEESE_PROP_BG_PAINT "bg/paint"
#define CHEESE_PROP_BG_BLUR "bg/blur"
#define CHEESE_PROP_OPACITY "opacity"
#define CHEESE_PROP_TEXT_ALIGN "text/align"
#define CHEESE_PROP_TEXT_DECORATION "text/decoration"
#define CHEESE_PROP_TEXT_LINE_HEIGHT "text/line_height"
#define CHEESE_PROP_TEXT_LETTER_SPACING "text/letter_spacing"
#define CHEESE_PROP_TEXT_WEIGHT "text/weight"
#define CHEESE_PROP_TEXT_STYLE "text/style"
#define CHEESE_PROP_TEXT_DIRECTION "text/direction"
#define CHEESE_PROP_TEXT_GLYPH "text/glyph"
#define CHEESE_PROP_DRAW_FILTER "draw/filter"
#define CHEESE_PROP_CURSOR "cursor"
#define CHEESE_PROP_SELECTABLE "selectable"
#define CHEESE_PROP_DISABLED "disabled"
#define CHEESE_PROP_STATE_HOVER_ALPHA "state/hover_alpha"
#define CHEESE_PROP_STATE_FOCUS_ALPHA "state/focus_alpha"
#define CHEESE_PROP_STATE_PRESSED_ALPHA "state/pressed_alpha"
#define CHEESE_PROP_STATE_DISABLED_ALPHA "state/disabled_alpha"
#define CHEESE_PROP_SHADOW_COLOR "shadow/color"
#define CHEESE_PROP_SHADOW_BLUR "shadow/blur"
#define CHEESE_PROP_SHADOW_SPREAD "shadow/spread"
#define CHEESE_PROP_SHADOW_OFFSET_X "shadow/offset_x"
#define CHEESE_PROP_SHADOW_OFFSET_Y "shadow/offset_y"
#define CHEESE_PROP_CHECKBOX_CHECK "checkbox/check"
#define CHEESE_PROP_RADIO_DOT "radio/dot"
#define CHEESE_PROP_DROPDOWN_CHEVRON "dropdown/chevron"
#define CHEESE_PROP_TABS_INDICATOR_PAINTER "tabs/indicator/painter"

//
//
//

/**
 * @brief Intern a widget-owned property name and return its stable id.
 * @details Ids persist for the context and are 1-based (0 = none); registering
 * the same name twice returns the same id and kind. Names are namespaced by
 * convention (`"gauge/needle/angle"`, `"slider/thumb/color"`), so a third-party
 * widget adds styling fields with no core edit.
 *
 * @param cheese The cheese context.
 * @param name The property name.
 * @param kind The value representation.
 *
 * @return The property id, or `0` on failure.
 */
u32 cheese_style_prop_register(cheese_t *cheese, const cstr *name,
                               cheese_prop_kind_t kind);

//
//
//

/**
 * @brief Intern the core style property ids (@ref cheese_core_style_props_t).
 * @details Called by @ref cheese_default. Idempotent by name, so a consumer
 * that registers `"border/color"` (or any core property) itself gets the same
 * id the core draw helpers use.
 *
 * @param cheese The cheese context.
 */
void cheese_style_prop_register_core(cheese_t *cheese);

//
//
//

/**
 * @brief Write a property into a style.
 * @details Allocates from @c cheese's per-frame arena; a style with no other
 * properties costs no allocation. Replaces any existing value for @c prop.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The property id.
 * @param value The value; its @c id and @c kind are overwritten from @c prop.
 */
void cheese_style_prop_set(cheese_t *cheese, cheese_style_t *style, u32 prop,
                           cheese_prop_t value);

//
//
//

/**
 * @brief Write a color property by interned id.
 * @details Replaces any existing value; see @ref cheese_style_set_prop for
 * allocation and kind semantics.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param color The color to store.
 */
void cheese_style_prop_set_color(cheese_t *cheese, cheese_style_t *style,
                                 u32 prop, cheese_color_t color);

//
//
//

/**
 * @brief Write an f32 property by interned id.
 * @details Replaces any existing value; see @ref cheese_style_set_prop for
 * allocation and kind semantics.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param value The f32 to store.
 */
void cheese_style_prop_set_f32(cheese_t *cheese, cheese_style_t *style,
                               u32 prop, f32 value);

//
//
//

/**
 * @brief Write a u32 property by interned id.
 * @details Replaces any existing value; see @ref cheese_style_set_prop for
 * allocation and kind semantics.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param value The u32 to store.
 */
void cheese_style_prop_set_u32(cheese_t *cheese, cheese_style_t *style,
                               u32 prop, u32 value);

//
//
//

/**
 * @brief Write an i32 property by interned id.
 * @details Replaces any existing value; see @ref cheese_style_set_prop for
 * allocation and kind semantics.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param value The i32 to store.
 */
void cheese_style_prop_set_i32(cheese_t *cheese, cheese_style_t *style,
                               u32 prop, i32 value);

//
//
//

/** @brief Write a gradient property by interned id.
 * @details The @ref cheese_gradient_t is copied into the frame arena, so the
 * caller may pass a stack value that goes out of scope; replaces any existing
 * value. Stored as a @c CHEESE_PROP_PTR payload.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param gradient The four-corner gradient to copy.
 */
void cheese_style_prop_set_gradient(cheese_t *cheese, cheese_style_t *style,
                                    u32 prop, cheese_gradient_t gradient);

//
//
//

/**
 * @brief Write a paint property by interned id.
 * @details The @ref cheese_paint_t is copied into the frame arena, so the
 * caller may pass a stack value that goes out of scope; replaces any existing
 * value. Stored as a @c CHEESE_PROP_PTR payload.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param paint The fill recipe to copy.
 */
void cheese_style_prop_set_paint(cheese_t *cheese, cheese_style_t *style,
                                 u32 prop, cheese_paint_t paint);

//
//
//

/**
 * @brief Write a per-glyph filter property by interned id.
 * @details The @ref cheese_glyph_filter_t is copied into the frame arena, so
 * the caller may pass a stack value that goes out of scope; replaces any
 * existing value. Stored as a @c CHEESE_PROP_PTR payload.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param filter The hook and userdata to copy.
 */
void cheese_style_prop_set_glyph(cheese_t *cheese, cheese_style_t *style,
                                 u32 prop, cheese_glyph_filter_t filter);

//
//
//

/**
 * @brief Write a non-text draw filter property by interned id.
 * @details The @ref cheese_primitive_filter_t is copied into the frame arena,
 * so the caller may pass a stack value that goes out of scope; replaces any
 * existing value. Stored as a @c CHEESE_PROP_PTR payload.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param filter The hook and userdata to copy.
 */
void cheese_style_prop_set_draw_filter(cheese_t *cheese, cheese_style_t *style,
                                       u32 prop,
                                       cheese_primitive_filter_t filter);

//
//
//

/**
 * @brief Write a border painter property.
 * @details The @ref cheese_border_painter_t is copied into the frame arena, so
 * the caller may pass a stack value; replaces any existing value. Stored as a
 * @c CHEESE_PROP_PTR payload under @ref CHEESE_PROP_BORDER_PAINTER, which
 * @ref cheese_draw_border honours instead of its default ring stroke.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param painter The painter callback and its userdata.
 */
void cheese_style_prop_set_border_painter(cheese_t *cheese,
                                          cheese_style_t *style,
                                          cheese_border_painter_t painter);

//
//
//

/**
 * @brief Write a mark painter property by interned id.
 * @details The @ref cheese_mark_painter_t is copied into the frame arena, so
 * the caller may pass a stack value; replaces any existing value. Stored as a
 * @c CHEESE_PROP_PTR payload under a widget-owned mark property such as
 * `"checkbox/check"`, `"radio/dot"`, `"dropdown/chevron"`, or
 * `"tabs/indicator/painter"`.
 *
 * @param cheese The cheese context (for the arena).
 * @param style The style to write.
 * @param prop The interned property id.
 * @param painter The mark callback and its userdata.
 */
void cheese_style_prop_set_mark(cheese_t *cheese, cheese_style_t *style,
                                u32 prop, cheese_mark_painter_t painter);

//
//
//

/**
 * @brief Read a property from a resolved style.
 *
 * @param style The resolved style.
 * @param prop The property id.
 * @param out Filled with the value when present.
 *
 * @return True when the style carries @c prop.
 */
b32 cheese_style_prop_get(const cheese_style_t *style, u32 prop,
                          cheese_prop_t *out);

//
//
//

/**
 * @brief Read a color property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The interned property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The color, or @c fallback.
 */
cheese_color_t cheese_style_prop_get_color(const cheese_style_t *style,
                                           u32 prop, cheese_color_t fallback);

//
//
//

/**
 * @brief Read an f32 property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The interned property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The f32, or @c fallback.
 */
f32 cheese_style_prop_get_f32(const cheese_style_t *style, u32 prop,
                              f32 fallback);

//
//
//

/**
 * @brief Read a u32 property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The interned property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The u32, or @c fallback.
 */
u32 cheese_style_prop_get_u32(const cheese_style_t *style, u32 prop,
                              u32 fallback);

//
//
//

/**
 * @brief Read an i32 property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The interned property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The i32, or @c fallback.
 */
i32 cheese_style_prop_get_i32(const cheese_style_t *style, u32 prop,
                              i32 fallback);

//
//
//

/**
 * @brief Remove a property from a style's bag.
 * @details The property becomes absent, so the next resolve inherits the value
 * from an outer scope. A no-op when @p prop is absent or zero.
 *
 * @param cheese The cheese context, for the frame arena.
 * @param style The style to edit.
 * @param prop The property id.
 */
void cheese_style_prop_remove(cheese_t *cheese, cheese_style_t *style,
                              u32 prop);

//
//
//

/**
 * @brief Read a gradient property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The gradient, or @c fallback.
 */
cheese_gradient_t cheese_style_prop_get_gradient(const cheese_style_t *style,
                                                 u32 prop,
                                                 cheese_gradient_t fallback);
//
//
//

/**
 * @brief Read a paint property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The paint, or @c fallback.
 */
cheese_paint_t cheese_style_prop_get_paint(const cheese_style_t *style,
                                           u32 prop, cheese_paint_t fallback);

//
//
//

/**
 * @brief Read a mark painter property, or @c fallback when absent.
 *
 * @param style The resolved style.
 * @param prop The property id.
 * @param fallback The value to return when @c prop is absent or mistyped.
 *
 * @return The mark painter, or @c fallback.
 */
cheese_mark_painter_t
cheese_style_prop_get_mark(const cheese_style_t *style, u32 prop,
                           cheese_mark_painter_t fallback);

#endif // !CHEESE_STYLE_PROP_H
