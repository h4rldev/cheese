#ifndef CHEESE_STYLE_VALUE_H
#define CHEESE_STYLE_VALUE_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Built-in style-class names.
 * @details @ref cheese_theme_apply registers a class style and, for most
 * roles, a matching typed role style. Bare widgets are themed through their
 * role defaults; callers may still pass extra classes alongside a role.
 */
#define CHEESE_CLASS_CONTAINER "container"
#define CHEESE_CLASS_SCROLL "scroll"
#define CHEESE_CLASS_BUTTON "button"
#define CHEESE_CLASS_CHECKBOX "checkbox"
#define CHEESE_CLASS_RADIO "radio"
#define CHEESE_CLASS_SLIDER "slider"
#define CHEESE_CLASS_SCROLLBAR "scrollbar"
#define CHEESE_CLASS_PROGRESS "progress"
#define CHEESE_CLASS_TEXT_INPUT "text-input"
#define CHEESE_CLASS_DROPDOWN "dropdown"
#define CHEESE_CLASS_TABS "tabs"
#define CHEESE_CLASS_LIST "list"
#define CHEESE_CLASS_IMAGE "image"

//
//
//

/**
 * @brief Fill a style's unset fields from another style.
 * @details Inherit semantics: a field keeps its own value when it is set and
 * takes @p src's when it is not (`0` color, negative float, `0` font size), and
 * the typed property bag is merged by presence. This is the outer-to-inner
 * merge the scope stack is built from.
 *
 * @param arena Arena for any property list the merge has to copy into.
 * @param dest The style to fill in place.
 * @param src The style whose values fill @p dest's unset fields.
 */
void cheese_style_merge(arena_t *arena, cheese_style_t *dest,
                        const cheese_style_t *src);

//
//
//

/**
 * @brief Copy a style's set fields onto another style.
 * @details The inverse of @ref cheese_style_merge: only @p src's set fields
 * (non-zero color, non-negative float, non-zero font size, and each present
 * property) are written onto @p dest, so @p dest's other fields are untouched.
 *
 * @param arena Arena for any property list the copy has to allocate.
 * @param dest The style to write onto in place.
 * @param src The style whose set fields win.
 */
void cheese_style_override(arena_t *arena, cheese_style_t *dest,
                           const cheese_style_t *src);

//
//
//

/**
 * @brief Get the default style / begin a new style.
 * @details Every value starts as "inherit":
 * - colors (`bg`, `hover`, `pressed`, `disabled`, `focus`, `text`,
 *   `state_layer`): `0`;
 * - `corner_radius`, `padding`, `margin`: inherit (`-1.0f`);
 * - `font_size`: `0`.
 *
 * The property bag starts empty; see @ref cheese_style_set_prop. The core's
 * own properties (border, focus ring) are documented in
 * @ref cheese_core_style_props_t.
 *
 * @return The default style.
 */
cheese_style_t cheese_style_new(void);

//
//
//

/**
 * @brief The current top of the style stack.
 * @param cheese The cheese context.
 *
 * @return The style widgets resolve from by default.
 */
cheese_style_t *cheese_current_style(cheese_t *cheese);

//
//
//

/**
 * @brief The overlay alpha @ref cheese_style_apply_state uses for a state.
 * @details Reads the inherited core property `state/hover_alpha`,
 * `state/focus_alpha`, `state_pressed_alpha` or `state_disabled_alpha`
 * (priority disabled > pressed > hover > focus), falling back to the built-in
 * 0.12 / 0.12 / 0.08 / 0.10 when the property is absent.
 *
 * @param cheese The cheese context (for the core property ids).
 * @param style The style to read from.
 * @param state The interaction-state bits.
 *
 * @return The alpha to overlay `state_layer_color` onto the background.
 */
f32 cheese_style_state_layer_alpha(cheese_t *cheese,
                                   const cheese_style_t *style, u32 state);

//
//
//

/**
 * @brief Set the Background color.
 * @details Stored on the flat @c bg_color field; `0` means inherit, so an
 * outer scope's value shows through.
 *
 * @param style The style to write.
 * @param color The background color, or `0` to inherit.
 */
void cheese_style_set_bg_color(cheese_style_t *style, cheese_color_t color);

//
//
//

/**
 * @brief Set the Background color used while hovered.
 * @details Stored on the flat @c hover_color field; `0` means inherit, so an
 * outer scope's value shows through.
 *
 * @param style The style to write.
 * @param color The background color used while hovered, or `0` to inherit.
 */
void cheese_style_set_hover_color(cheese_style_t *style, cheese_color_t color);

//
//
//

/**
 * @brief Set the Background color used while pressed.
 * @details Stored on the flat @c pressed_color field; `0` means inherit, so an
 * outer scope's value shows through.
 *
 * @param style The style to write.
 * @param color The background color used while pressed, or `0` to inherit.
 */
void cheese_style_set_pressed_color(cheese_style_t *style,
                                    cheese_color_t color);

//
//
//

/**
 * @brief Set the Background color used while disabled.
 * @details Stored on the flat @c disabled_color field; `0` means inherit, so an
 * outer scope's value shows through.
 *
 * @param style The style to write.
 * @param color The background color used while disabled, or `0` to inherit.
 */
void cheese_style_set_disabled_color(cheese_style_t *style,
                                     cheese_color_t color);

//
//
//

/**
 * @brief Set the Background color used while focused.
 * @details Stored on the flat @c focus_color field; `0` means inherit, so an
 * outer scope's value shows through.
 *
 * @param style The style to write.
 * @param color The background color used while focused, or `0` to inherit.
 */
void cheese_style_set_focus_color(cheese_style_t *style, cheese_color_t color);

//
//
//

/**
 * @brief Set the text color.
 * @details Stored on the flat @c text_color field; `0` means inherit, so an
 * outer scope's value shows through. Widgets draw their labels with it.
 *
 * @param style The style to write.
 * @param color The text color, or `0` to inherit.
 */
void cheese_style_set_text_color(cheese_style_t *style, cheese_color_t color);

//
//
//

/**
 * @brief Set the interaction-state overlay color.
 * @details When the explicit `hover`/`pressed`/`focus`/`disabled` colors are
 * unset, @ref cheese_style_apply_state overlays this color on @c bg_color at
 * the state's alpha (see @ref cheese_style_state_layer_alpha). Stored on the
 * flat @c state_layer_color field; `0` means inherit.
 *
 * @param style The style to write.
 * @param color The overlay color, or `0` to inherit.
 */
void cheese_style_set_state_layer_color(cheese_style_t *style,
                                        cheese_color_t color);

//
//
//

/**
 * @brief Set the overlay alpha for one interaction state.
 * @details Writes the inherited core property `state/hover_alpha`,
 * `state/focus_alpha`, `state_pressed_alpha` or `state_disabled_alpha`; `0`
 * disables the overlay entirely (a flat win98-style look). When several state
 * bits are set, the one @ref cheese_style_apply_state prefers is written
 * (disabled > pressed > hover > focus).
 *
 * @param cheese The cheese context.
 * @param style The style to modify.
 * @param state The interaction-state bits.
 * @param alpha The overlay alpha, 0 = no overlay.
 */
void cheese_style_set_state_alpha(cheese_t *cheese, cheese_style_t *style,
                                  u32 state, f32 alpha);

//
//
//

/**
 * @brief Inherit one interaction state's overlay alpha again.
 * @details Removes `state/hover_alpha`, `state/focus_alpha`,
 * `state_pressed_alpha` or `state_disabled_alpha` from @c style, so an outer
 * scope or the built-in default (0.08 / 0.10 / 0.12 / 0.12) shows through.
 *
 * @param cheese The cheese context.
 * @param style The style to modify.
 * @param state The interaction-state bits.
 */
void cheese_style_set_state_alpha_inherit(cheese_t *cheese,
                                          cheese_style_t *style, u32 state);

//
//
//

/**
 * @brief Inherit the corner radius from the style stack.
 * @details Sets every corner to the inherit sentinel, so the enclosing scope's
 * radius shows through again.
 *
 * @param style The style to write.
 */
void cheese_style_set_corner_radius_inherit(cheese_style_t *style);

//
//
//

/**
 * @brief Set one corner radius on all four corners.
 *
 * @param style The style to write.
 * @param radius The radius in logical pixels, or a negative value to inherit.
 */
void cheese_style_set_corner_radius_uniform(cheese_style_t *style, f32 radius);

//
//
//

/**
 * @brief Set each corner radius individually.
 *
 * @param style The style to write.
 * @param top_left The top-left radius in logical pixels.
 * @param top_right The top-right radius in logical pixels.
 * @param bottom_left The bottom-left radius in logical pixels.
 * @param bottom_right The bottom-right radius in logical pixels.
 */
void cheese_style_set_corner_radius(cheese_style_t *style, f32 top_left,
                                    f32 top_right, f32 bottom_left,
                                    f32 bottom_right);

//
//
//

/**
 * @brief Inherit the padding from the style stack.
 * @details Sets every edge to the inherit sentinel, so the enclosing scope's
 * padding shows through again.
 *
 * @param style The style to write.
 */
void cheese_style_set_padding_inherit(cheese_style_t *style);

//
//
//

/**
 * @brief Set one padding value on all four edges.
 *
 * @param style The style to write.
 * @param padding The padding in logical pixels, or a negative value to inherit.
 */
void cheese_style_set_padding_uniform(cheese_style_t *style, f32 padding);

//
//
//

/**
 * @brief Set each padding edge individually.
 *
 * @param style The style to write.
 * @param padding_left The left edge in logical pixels.
 * @param padding_bottom The bottom edge in logical pixels.
 * @param padding_top The top edge in logical pixels.
 * @param padding_right The right edge in logical pixels.
 */
void cheese_style_set_padding(cheese_style_t *style, f32 padding_left,
                              f32 padding_bottom, f32 padding_top,
                              f32 padding_right);

//
//
//

/**
 * @brief Inherit the margin from the style stack.
 * @details Sets every edge to the inherit sentinel, so the enclosing scope's
 * margin shows through again.
 *
 * @param style The style to write.
 */
void cheese_style_set_margin_inherit(cheese_style_t *style);

//
//
//

/**
 * @brief Set one margin value on all four edges.
 *
 * @param style The style to write.
 * @param margin The margin in logical pixels, or a negative value to inherit.
 */
void cheese_style_set_margin_uniform(cheese_style_t *style, f32 margin);

//
//
//

/**
 * @brief Set each margin edge individually.
 *
 * @param style The style to write.
 * @param margin_left The left edge in logical pixels.
 * @param margin_bottom The bottom edge in logical pixels.
 * @param margin_top The top edge in logical pixels.
 * @param margin_right The right edge in logical pixels.
 */
void cheese_style_set_margin(cheese_style_t *style, f32 margin_left,
                             f32 margin_bottom, f32 margin_top,
                             f32 margin_right);

//
//
//

/**
 * @brief Set the font size.
 * @details Stored on the flat @c font_size field; `0` means inherit. Widgets
 * read it as their label size in logical pixels.
 *
 * @param style The style to write.
 * @param font_size The size in logical pixels, or `0` to inherit.
 */
void cheese_style_set_font_size(cheese_style_t *style, u32 font_size);

//
//
//

/**
 * @brief Set the cursor shown while hovering the widget.
 * @details Stored as the inherited core property `"cursor"`. Values below
 * `CHEESE_CURSOR_DEFAULT` inherit (the property is removed); values at or
 * above `CHEESE_CURSOR_MAX` are rejected.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param cursor A @ref cheese_cursor_t, or `-1` to inherit.
 */
void cheese_style_set_cursor(cheese_t *cheese, cheese_style_t *style,
                             cheese_cursor_t cursor);

//
//
//

/**
 * @brief Inherit the cursor from the style stack.
 * @details Removes the `"cursor"` property from @p style.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_cursor_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief Set whether the style's text is selectable.
 * @details A selectable style makes @ref cheese_draw_text record its run in
 * the global selection layer. Stored as the inherited core property
 * `"selectable"`; pass False to opt out.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param selectable Whether the text can be selected.
 */
void cheese_style_set_selectable(cheese_t *cheese, cheese_style_t *style,
                                 b32 selectable);

//
//
//

/**
 * @brief Inherit the selectable state from the style stack.
 * @details Removes the `"selectable"` property from @p style.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_selectable_inherit(cheese_t *cheese,
                                         cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's text decoration flags.
 * @details Stored as the inherited core property `"text/decoration"` (a
 * @ref cheese_text_decoration_t bitmask). @ref cheese_draw_text strokes the
 * requested underline/strikethrough lines automatically; @c NONE clears it.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param decoration A bitmask of @ref cheese_text_decoration_t values.
 */
void cheese_style_set_text_decoration(cheese_t *cheese, cheese_style_t *style,
                                      cheese_text_decoration_t decoration);

//
//
//

/**
 * @brief Set the style's line-height multiplier.
 * @details Stored as the inherited core property `"text/line_height"`.
 * @ref cheese_text_line_height multiplies the font's natural line height by
 * this value; absent or `<= 0` keeps the natural height. It affects text
 * widgets' line boxes (caret, selection, row heights, and auto sizing), not the
 * glyphs themselves.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param multiplier The line-height multiplier.
 */
void cheese_style_set_text_line_height(cheese_t *cheese, cheese_style_t *style,
                                       f32 multiplier);

//
//
//

/**
 * @brief Clear the style's line-height multiplier.
 * @details Removes the `"text/line_height"` core property, so an outer scope
 * shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_line_height_inherit(cheese_t *cheese,
                                               cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's letter spacing.
 * @details Stored as the inherited core property `"text/letter_spacing"` in
 * logical pixels added after each glyph cluster (including the last), so the
 * measured width and the drawn pen share one value. Negative values tighten
 * the run. Absent or `0` keeps the font's natural advances.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param spacing The extra spacing per cluster, in logical pixels.
 */
void cheese_style_set_text_letter_spacing(cheese_t *cheese,
                                          cheese_style_t *style, f32 spacing);

//
//
//

/**
 * @brief Clear the style's letter spacing.
 * @details Removes the `"text/letter_spacing"` core property, so an outer
 * scope shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_letter_spacing_inherit(cheese_t *cheese,
                                                  cheese_style_t *style);

//
//
//

/**
 * @brief Set the text direction of a style's runs.
 * @details Stored as the inherited core property `"text/direction"` (a
 * @ref cheese_text_direction_t). `AUTO` resolves the base direction from the
 * text's first strong character; `LTR` and `RTL` force it, mirroring the
 * layout and the glyphs of a run whose script the font shapes the other way.
 * Absent behaves like `AUTO`.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param direction The direction to force, or `AUTO` to resolve it.
 */
void cheese_style_set_text_direction(cheese_t *cheese, cheese_style_t *style,
                                     cheese_text_direction_t direction);

//
//
//

/**
 * @brief Clear the style's text direction.
 * @details Removes the `"text/direction"` core property, so an outer scope
 * shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_direction_inherit(cheese_t *cheese,
                                             cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's text weight.
 * @details Stored as the inherited core property `"text/weight"` (a number,
 * CSS 100..900 by convention). @ref cheese_draw_text and the measuring helpers
 * select the font face nearest this weight, so a family with a bold face draws
 * bold. Absent keeps the font's current weight.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param weight The requested numeric weight.
 */
void cheese_style_set_text_weight(cheese_t *cheese, cheese_style_t *style,
                                  f32 weight);

//
//
//

/**
 * @brief Clear the style's text weight.
 * @details Removes the `"text/weight"` core property, so an outer scope (or
 * the font's current weight) shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_weight_inherit(cheese_t *cheese,
                                          cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's text slant.
 * @details Stored as the inherited core property `"text/style"` (a
 * @ref cheese_text_style_t). @ref cheese_draw_text and the measuring helpers
 * select the nearest italic face; a normal request never takes an italic face
 * over a weight difference. Absent keeps the font's current slant.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param text_style @ref CHEESE_TEXT_STYLE_NORMAL or
 * @ref CHEESE_TEXT_STYLE_ITALIC.
 */
void cheese_style_set_text_style(cheese_t *cheese, cheese_style_t *style,
                                 cheese_text_style_t text_style);

//
//
//

/**
 * @brief Clear the style's text slant.
 * @details Removes the `"text/style"` core property, so an outer scope (or the
 * font's current slant) shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_style_inherit(cheese_t *cheese,
                                         cheese_style_t *style);

/**
 * @brief Set the style's per-glyph draw hook.
 * @details Stored as the inherited core property `"text/glyph"`
 * (@ref cheese_glyph_filter_t copied into the frame arena). Every text run
 * drawn through @ref cheese_draw_text while this style resolves passes each
 * shaped glyph through @p fn before the backend draws it, so per-character
 * effects work on any widget's label. Passing null clears the property.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param fn The per-glyph hook, or null to clear it.
 * @param userdata Passed to @p fn unchanged.
 */
void cheese_style_set_text_glyph(cheese_t *cheese, cheese_style_t *style,
                                 cheese_glyph_filter_fn fn, void *userdata);

//
//
//

/**
 * @brief Clear the style's per-glyph draw hook.
 * @details Removes the `"text/glyph"` core property, so an outer scope shows
 * through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_glyph_inherit(cheese_t *cheese,
                                         cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's non-text draw filter.
 * @details Stored as the inherited core property `"draw/filter"`
 * (@ref cheese_primitive_filter_t copied into the frame arena). Every rect
 * (solid or gradient), line, arc, triangle batch, and texture drawn through the
 * public helpers while this style resolves passes through @p fn first, so
 * effects that values cannot express (distortion, glow, texture warping)
 * reach any widget's geometry. Passing null clears the property.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param fn The draw hook, or null to clear it.
 * @param userdata Passed to @p fn unchanged.
 */
void cheese_style_set_draw_filter(cheese_t *cheese, cheese_style_t *style,
                                  cheese_primitive_filter_fn fn,
                                  void *userdata);

//
//
//

/**
 * @brief Clear the style's non-text draw filter.
 * @details Removes the `"draw/filter"` core property, so an outer scope shows
 * through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_draw_filter_inherit(cheese_t *cheese,
                                          cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's shadow color.
 * @details Stored as the inherited core property `"shadow/color"`.
 * `cheese_draw_bg` draws the shadow behind the fill when the property is
 * present and its alpha is non-zero; a transparent color disables it.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param color The shadow color.
 */
void cheese_style_set_shadow_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color);

//
//
//

/**
 * @brief Set the style's shadow softness.
 * @details Stored as the inherited core property `"shadow/blur"` in logical
 * pixels; absent or 0 draws a single hard shadow. A backend that implements the
 * `draw_shadow` effect fades a Gaussian of this width, whose alpha is 0.5 at
 * the box edge (half the shadow color's own alpha), so a color tuned for the
 * layered fallback reads stronger than it looks there; otherwise
 * `cheese_draw_bg` layers up to eight rounded rects to approximate the falloff.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param blur The blur radius in pixels.
 */
void cheese_style_set_shadow_blur(cheese_t *cheese, cheese_style_t *style,
                                  f32 blur);

//
//
//

/**
 * @brief Set the style's shadow spread.
 * @details Stored as the inherited core property `"shadow/spread"` in logical
 * pixels. The shadow's box grows by this distance before the falloff, so a
 * positive spread makes the shadow larger than the surface in every direction
 * while staying soft. A backend with a real shadow pass applies it exactly; the
 * layered fallback inflates each layer.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param spread The growth in pixels.
 */
void cheese_style_set_shadow_spread(cheese_t *cheese, cheese_style_t *style,
                                    f32 spread);

//
//
//

/**
 * @brief Set the style's shadow offset.
 * @details Stored as the inherited core properties `"shadow/offset_x"` and
 * `"shadow/offset_y"` in logical pixels.
 *
 * @param cheese The cheese context (for the arena and the core ids).
 * @param style The style to write.
 * @param x The horizontal offset.
 * @param y The vertical offset.
 */
void cheese_style_set_shadow_offset(cheese_t *cheese, cheese_style_t *style,
                                    f32 x, f32 y);

//
//
//

/**
 * @brief Clear the style's shadow.
 * @details Removes all four shadow core properties, so an outer scope shows
 * through again.
 *
 * @param cheese The cheese context (for the core ids).
 * @param style The style to write.
 */
void cheese_style_set_shadow_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief A solid-color fill recipe.
 * @details Replaces the widget's flat/gradient fill with @p color, scaled by
 * the fill opacity and the widget's resolved alpha.
 *
 * @param color The fill color.
 *
 * @return The paint value.
 */
cheese_paint_t cheese_paint_solid(cheese_color_t color);

//
//
//

/**
 * @brief A four-corner gradient fill recipe.
 * @details Replaces the widget's flat/gradient fill with @p gradient, tinted by
 * the interaction-state layer and scaled by the fill opacity exactly like
 * `"bg/gradient"`.
 *
 * @param gradient The four corner colors.
 *
 * @return The paint value.
 */
cheese_paint_t cheese_paint_gradient(cheese_gradient_t gradient);

//
//
//

/**
 * @brief A custom fill recipe.
 * @details Calls @p custom for the rect; a False return falls back to the
 * default flat/gradient fill.
 *
 * @param custom The fill callback, or null.
 * @param userdata Passed to @p custom unchanged.
 *
 * @return The paint value.
 */
cheese_paint_t cheese_paint_custom(cheese_paint_fn custom, void *userdata);

//
//
//

/**
 * @brief Set the style's fill paint.
 * @details Stored as the inherited core property `"bg/paint"` (a
 * @ref cheese_paint_t copied into the frame arena), so a paint set in an outer
 * scope reaches every descendant fill. `CHEESE_PAINT_NONE` is a real value that
 * suppresses inheritance (draws the default fill); use
 * @ref cheese_style_set_paint_inherit to make the property absent again.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param paint The fill recipe.
 */
void cheese_style_set_paint(cheese_t *cheese, cheese_style_t *style,
                            cheese_paint_t paint);

//
//
//

/**
 * @brief Clear the style's fill paint.
 * @details Removes the `"bg/paint"` core property, so an outer scope shows
 * through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_paint_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief The resolved cursor, or `-1` when it inherits.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The resolved style.
 *
 * @return A @ref cheese_cursor_t, or `-1` when absent.
 */
i32 cheese_style_get_cursor(const cheese_t *cheese,
                            const cheese_style_t *style);

//
//
//

/**
 * @brief Whether the style opts into text selection (off by default).
 *
 * @param cheese The cheese context (for the core id).
 * @param style The resolved style.
 *
 * @return True when `"selectable"` is set and non-zero.
 */
b32 cheese_style_get_selectable(const cheese_t *cheese,
                                const cheese_style_t *style);

//
//
//

/**
 * @brief Get the left padding.
 *
 * @param style The style to read.
 *
 * @return The left padding in logical pixels.
 */
static inline f32 cheese_style_get_pad_left(const cheese_style_t *style) {
  return style->padding.left;
}

//
//
//

/**
 * @brief Get the bottom padding.
 *
 * @param style The style to read.
 *
 * @return The bottom padding in logical pixels.
 */
static inline f32 cheese_style_get_pad_bottom(const cheese_style_t *style) {
  return style->padding.bottom;
}

//
//
//

/**
 * @brief Get the top padding.
 *
 * @param style The style to read.
 *
 * @return The top padding in logical pixels.
 */
static inline f32 cheese_style_get_pad_top(const cheese_style_t *style) {
  return style->padding.top;
}

//
//
//

/**
 * @brief Get the right padding.
 *
 * @param style The style to read.
 *
 * @return The right padding in logical pixels.
 */
static inline f32 cheese_style_get_pad_right(const cheese_style_t *style) {
  return style->padding.right;
}

//
//
//

/**
 * @brief Get the left margin.
 *
 * @param style The style to read.
 *
 * @return The left margin in logical pixels.
 */
static inline f32 cheese_style_get_margin_left(const cheese_style_t *style) {
  return style->margin.left;
}

//
//
//

/**
 * @brief Get the bottom margin.
 *
 * @param style The style to read.
 *
 * @return The bottom margin in logical pixels.
 */
static inline f32 cheese_style_get_margin_bottom(const cheese_style_t *style) {
  return style->margin.bottom;
}

//
//
//

/**
 * @brief Get the top margin.
 *
 * @param style The style to read.
 *
 * @return The top margin in logical pixels.
 */
static inline f32 cheese_style_get_margin_top(const cheese_style_t *style) {
  return style->margin.top;
}

//
//
//

/**
 * @brief Get the right margin.
 *
 * @param style The style to read.
 *
 * @return The right margin in logical pixels.
 */
static inline f32 cheese_style_get_margin_right(const cheese_style_t *style) {
  return style->margin.right;
}

//
//
//

/**
 * @brief Get the combined top and bottom margin.
 *
 * @param style The style to read.
 *
 * @return The vertical margin in logical pixels.
 */
static inline f32 cheese_style_get_margin_height(const cheese_style_t *style) {
  return cheese_style_get_margin_top(style) +
         cheese_style_get_margin_bottom(style);
}

//
//
//

/**
 * @brief Get the combined left and right margin.
 *
 * @param style The style to read.
 *
 * @return The horizontal margin in logical pixels.
 */
static inline f32 cheese_style_get_margin_width(const cheese_style_t *style) {
  return cheese_style_get_margin_left(style) +
         cheese_style_get_margin_right(style);
}

#endif // !CHEESE_STYLE_VALUE_H
