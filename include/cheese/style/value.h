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
#define CHEESE_CLASS_SLIDER_THUMB "slider/thumb"
#define CHEESE_CLASS_SCROLLBAR "scrollbar"
#define CHEESE_CLASS_SCROLLBAR_TRACK "scrollbar/track"
#define CHEESE_CLASS_SCROLLBAR_THUMB "scrollbar/thumb"
#define CHEESE_CLASS_PROGRESS "progress"
#define CHEESE_CLASS_PROGRESS_TRACK "progress/track"
#define CHEESE_CLASS_PROGRESS_FILL "progress/fill"
#define CHEESE_CLASS_TEXT_INPUT "text-input"
#define CHEESE_CLASS_TEXT_CARET "text/caret"
#define CHEESE_CLASS_TEXT_PREEDIT "text/preedit"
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
 * takes @p src's when it is not (`0` color, `0` font size, a geometry wrapper
 * with @c set True, or a property present in the bag). Geometry copies each
 * component independently where @p src's wrapper is present and @p dest's is
 * absent, so explicit zero components and partial corners/edges survive. The
 * typed property bag is merged by presence. This is the outer-to-inner merge
 * the scope stack is built from.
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
 * (non-zero color, non-zero font size, each geometry component whose wrapper
 * has @c set True, and each present property) are written onto @p dest, so
 * @p dest's other fields are untouched. An explicit zero geometry component is
 * set and therefore overwrites @p dest.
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
 * @brief Deep-copy a style into an explicit arena.
 * @details Copies every set field and property into @p arena; a sized pointer
 * payload is copied too, so the result never aliases the source's arena. Merge
 * and override now allocate the result property array once per operation (or
 * reuse the existing array when nothing changes), so a clone costs one array
 * allocation plus one per sized pointer payload.
 *
 * @param arena The arena that will own the returned style's property storage.
 * @param src The source style.
 *
 * @return The cloned style, or an empty style when either argument is null.
 */
cheese_style_t cheese_style_clone(arena_t *arena, const cheese_style_t *src);

//
//
//

/**
 * @brief Move a style's property storage into an explicit arena in place.
 * @details Replaces @p style with a deep clone owned by @p arena. Use after
 * building a style table with the normal frame-arena setters, or directly with
 * @ref cheese_style_prop_set_arena on a style that has no pointer props; a
 * subsequent frame-arena setter on a persistent style is safe only for scalar
 * or existing props, so rebuild and persist again after a PTR change.
 *
 * @param arena The arena that will own the style's property storage.
 * @param style The style to persist in place.
 */
void cheese_style_persist(arena_t *arena, cheese_style_t *style);

//
//
//

/**
 * @brief Get the default style / begin a new style.
 * @details Every value starts as "inherit":
 * - colors (`bg`, `hover`, `pressed`, `disabled`, `focus`, `text`,
 *   `state_layer`): `0`;
 * - `corner_radius`, `padding`, `margin`: geometry wrappers with @c set False;
 * - `font_size`: `0`.
 *
 * The property bag starts empty; see @ref cheese_style_prop_set. A
 * zero-initialized @ref cheese_style_t is equivalent to this sparse style, so
 * designated initializers can build styles directly. The core's own properties
 * (border, focus ring) are documented in @ref cheese_core_style_props_t.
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
 * @details Clears every corner's presence so the enclosing scope's radius
 * shows through again.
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
 * @param radius The radius in logical pixels; a negative value clears all
 * four corners to inherit.
 */
void cheese_style_set_corner_radius_uniform(cheese_style_t *style, f32 radius);

//
//
//

/**
 * @brief Set each corner radius individually.
 * @details Each non-negative value sets that corner's presence; a negative
 * value clears that corner's presence to inherit.
 *
 * @param style The style to write.
 * @param top_left The top-left radius in logical pixels.
 * @param top_right The top-right radius in logical pixels.
 * @param bottom_left The bottom-left radius in logical pixels.
 * @param bottom_right The bottom-right radius in logical pixels.
 */
void cheese_style_set_corner_radii(cheese_style_t *style, f32 top_left,
                                   f32 top_right, f32 bottom_left,
                                   f32 bottom_right);

//
//
//

/**
 * @brief Inherit the padding from the style stack.
 * @details Clears every edge's presence so the enclosing scope's padding shows
 * through again.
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
 * @param padding The padding in logical pixels; a negative value clears all
 * four edges to inherit.
 */
void cheese_style_set_padding_uniform(cheese_style_t *style, f32 padding);

//
//
//

/**
 * @brief Set each padding edge individually.
 * @details Each non-negative value sets that edge's presence; a negative value
 * clears that edge's presence to inherit.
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
 * @details Clears every edge's presence so the enclosing scope's margin shows
 * through again.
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
 * @param margin The margin in logical pixels; a negative value clears all four
 * edges to inherit.
 */
void cheese_style_set_margin_uniform(cheese_style_t *style, f32 margin);

//
//
//

/**
 * @brief Set each margin edge individually.
 * @details Each non-negative value sets that edge's presence; a negative value
 * clears that edge's presence to inherit.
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
 * @brief Mark the style's widget as disabled.
 * @details Stored as the inherited core property `"disabled"`. Interactive
 * widgets read it through the widget seam: they ignore clicks, key activation
 * and pointer capture, skip the pointer cursor and focus ring, and draw with
 * `CHEESE_STATE_DISABLED`. Pass False to re-enable.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param disabled Whether the widget is disabled.
 */
void cheese_style_set_disabled(cheese_t *cheese, cheese_style_t *style,
                               b32 disabled);

//
//
//

/**
 * @brief Inherit the disabled state from the style stack.
 * @details Removes the `"disabled"` property from @p style.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_disabled_inherit(cheese_t *cheese, cheese_style_t *style);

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
 * @brief Clear the style's text decoration flags.
 * @details Removes the `"text/decoration"` core property, so an outer scope
 * shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_decoration_inherit(cheese_t *cheese,
                                              cheese_style_t *style);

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
 * pixels. For an outer shadow the box grows by this distance before the
 * falloff, so a positive spread makes the shadow larger than the surface in
 * every direction while staying soft. For an inset shadow the unshadowed inner
 * hole shrinks by this distance, so the shadow reaches further inward. A
 * backend with a real shadow pass applies it exactly; the layered fallback
 * inflates each outer layer or thickens each inset band.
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
 * `"shadow/offset_y"` in logical pixels. A positive offset moves an outer
 * shadow right and down; on an inset shadow it shifts the unshadowed hole the
 * same way, so the shadow shows on the opposite (top and left) interior edges.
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
 * @brief Make the style's shadow inset or outer.
 * @details Stored as the inherited core property `"shadow/inset"` (`1` =
 * inset, `0` = outer). An inset shadow is painted after the fill, inside the
 * box and clipped to its rounded box, fading from the edges inward; spread
 * thickens the dark band and offset shifts the unshadowed hole. An outer
 * shadow is painted behind and outside the box as before.
 * @ref cheese_draw_bg applies that ordering automatically; a direct
 * @ref cheese_draw_shadow call owns it (outer before the fill, inset after).
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param inset True for an inset shadow, False for an outer shadow.
 */
void cheese_style_set_shadow_inset(cheese_t *cheese, cheese_style_t *style,
                                   b32 inset);

//
//
//

/**
 * @brief Clear the style's shadow.
 * @details Removes every shadow core property (color, blur, spread, offsets,
 * and inset mode), so an outer scope shows through again.
 *
 * @param cheese The cheese context (for the core ids).
 * @param style The style to write.
 */
void cheese_style_set_shadow_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's shared border color.
 * @details Stored as the inherited core property `"border/color"`.
 * @ref cheese_draw_border uses it for every side unless a per-side color
 * property overrides it. A zero color is still present and draws no border.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param color The border color.
 */
void cheese_style_set_border_color(cheese_t *cheese, cheese_style_t *style,
                                   cheese_color_t color);

//
//
//

/**
 * @brief Set the style's shared border width.
 * @details Stored as the inherited core property `"border/width"` in logical
 * pixels. @ref cheese_draw_border uses it for every side unless a per-side
 * width property overrides it. An explicit `0` is present and disables the
 * border; absent inherits an outer scope's width.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param width The border width in logical pixels.
 */
void cheese_style_set_border_width(cheese_t *cheese, cheese_style_t *style,
                                   f32 width);

//
//
//

/**
 * @brief Clear the style's shared border color and width.
 * @details Removes the `"border/color"` and `"border/width"` core properties
 * so an outer scope supplies them again. Per-side widths and colors, dashes,
 * and a border painter stay untouched.
 *
 * @param cheese The cheese context (for the core ids).
 * @param style The style to write.
 */
void cheese_style_set_border_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's focus-ring color.
 * @details Stored as the inherited core property `"focus_ring/color"`.
 * @ref cheese_draw_focus_ring uses it together with `"focus_ring/width"`; a
 * zero color is still present but draws nothing.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param color The focus-ring color.
 */
void cheese_style_set_focus_ring_color(cheese_t *cheese, cheese_style_t *style,
                                       cheese_color_t color);

//
//
//

/**
 * @brief Set the style's focus-ring width.
 * @details Stored as the inherited core property `"focus_ring/width"` in
 * logical pixels. @ref cheese_draw_focus_ring draws nothing when this width is
 * absent, zero, or negative; an explicit `0` is still a present value.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param width The ring stroke width in logical pixels.
 */
void cheese_style_set_focus_ring_width(cheese_t *cheese, cheese_style_t *style,
                                       f32 width);

//
//
//

/**
 * @brief Set the style's focus-ring offset.
 * @details Stored as the inherited core property `"focus_ring/offset"` in
 * logical pixels. @ref cheese_draw_focus_ring inflates the rect and its corner
 * radii by this distance; a negative value reads as zero.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param offset The outward offset in logical pixels.
 */
void cheese_style_set_focus_ring_offset(cheese_t *cheese, cheese_style_t *style,
                                        f32 offset);

//
//
//

/**
 * @brief Clear the style's focus ring.
 * @details Removes the `"focus_ring/color"`, `"focus_ring/width"`, and
 * `"focus_ring/offset"` core properties, so an outer scope shows through again.
 *
 * @param cheese The cheese context (for the core ids).
 * @param style The style to write.
 */
void cheese_style_set_focus_ring_inherit(cheese_t *cheese,
                                         cheese_style_t *style);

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
 * @brief Set the style's four-corner background gradient.
 * @details Stored as the inherited core property `"bg/gradient"` (copied into
 * the frame arena), used when `"bg/paint"` does not replace the fill. A
 * solid-color gradient is a valid present value.
 *
 * @param cheese The cheese context (for the arena and the core id).
 * @param style The style to write.
 * @param gradient The four corner colors.
 */
void cheese_style_set_bg_gradient(cheese_t *cheese, cheese_style_t *style,
                                  cheese_gradient_t gradient);

//
//
//

/**
 * @brief Clear the style's background gradient.
 * @details Removes the `"bg/gradient"` core property, so an outer scope shows
 * through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_bg_gradient_inherit(cheese_t *cheese,
                                          cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's backdrop blur radius.
 * @details Stored as the inherited core property `"bg/blur"` in logical
 * pixels; a renderer with a backdrop-blur effect blurs what lies behind the
 * background before drawing it.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 * @param blur The blur radius in logical pixels.
 */
void cheese_style_set_bg_blur(cheese_t *cheese, cheese_style_t *style,
                              f32 blur);

//
//
//

/**
 * @brief Clear the style's backdrop blur.
 * @details Removes the `"bg/blur"` core property, so an outer scope shows
 * through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_bg_blur_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's fill opacity multiplier.
 * @details Stored as the inherited core property `"opacity"` (F32). It scales
 * the fill and any shadow drawn by @ref cheese_draw_bg; an explicit zero is a
 * real fully transparent value.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 * @param opacity The fill opacity multiplier.
 */
void cheese_style_set_opacity(cheese_t *cheese, cheese_style_t *style,
                              f32 opacity);

//
//
//

/**
 * @brief Clear the style's fill opacity.
 * @details Removes the `"opacity"` core property, so an outer scope or the
 * default `1.0f` shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_opacity_inherit(cheese_t *cheese, cheese_style_t *style);

//
//
//

/**
 * @brief Set the style's horizontal text alignment.
 * @details Stored as the inherited core property `"text/align"` (an I32
 * carrying a @ref cheese_alignment_t). Widgets that align labels read it, and
 * @ref cheese_text_align_x lays text out from it.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 * @param align The horizontal alignment.
 */
void cheese_style_set_text_align(cheese_t *cheese, cheese_style_t *style,
                                 cheese_alignment_t align);

//
//
//

/**
 * @brief Clear the style's text alignment.
 * @details Removes the `"text/align"` core property, so an outer scope or the
 * widget's default alignment shows through again.
 *
 * @param cheese The cheese context (for the core id).
 * @param style The style to write.
 */
void cheese_style_set_text_align_inherit(cheese_t *cheese,
                                         cheese_style_t *style);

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
 * @brief Whether the style marks its widget disabled (off by default).
 *
 * @param cheese The cheese context (for the core id).
 * @param style The resolved style.
 *
 * @return True when `"disabled"` is set and non-zero.
 */
b32 cheese_style_get_disabled(const cheese_t *cheese,
                              const cheese_style_t *style);

//
//
//

/**
 * @brief Read the style's core fill opacity.
 * @details Reads the inherited core property `"opacity"` (F32), falling back
 * to `1.0f` when absent. An explicit `0` is a real fully transparent value.
 *
 * @param cheese The cheese context (for the core property id).
 * @param style The style to read.
 *
 * @return The fill opacity multiplier, default `1.0f`.
 */
f32 cheese_style_get_opacity(const cheese_t *cheese,
                             const cheese_style_t *style);

//
//
//

/**
 * @brief Mark a logical length as present.
 * @details Stores @p value with @c set True, so `0` is a real present length.
 * Named geometry setters treat negative input as inherit instead.
 *
 * @param value The length in logical pixels.
 *
 * @return The present optional length.
 */
cheese_style_len_t cheese_style_px(f32 value);

//
//
//

/**
 * @brief Read an optional logical length with a fallback.
 * @details Returns the stored value when @c set is True (including zero),
 * otherwise @p fallback.
 *
 * @param value The optional length to read.
 * @param fallback The value to use when absent.
 *
 * @return The present length or @p fallback.
 */
f32 cheese_style_len_or(cheese_style_len_t value, f32 fallback);

//
//
//

/**
 * @brief Build present corner radii for all four corners.
 * @details Sets every corner to @p radius with presence set, so zero is a real
 * radius.
 *
 * @param radius The radius in logical pixels.
 *
 * @return Four present corners equal to @p radius.
 */
cheese_style_corners_t cheese_style_radii_uniform(f32 radius);

//
//
//

/**
 * @brief Build present corner radii for each corner individually.
 * @details Every corner is present, so zero is a real radius.
 *
 * @param top_left The top-left radius in logical pixels.
 * @param top_right The top-right radius in logical pixels.
 * @param bottom_left The bottom-left radius in logical pixels.
 * @param bottom_right The bottom-right radius in logical pixels.
 *
 * @return The four present corners.
 */
cheese_style_corners_t cheese_style_radii(f32 top_left, f32 top_right,
                                          f32 bottom_left, f32 bottom_right);

//
//
//

/**
 * @brief Build present edge lengths for all four edges.
 * @details Sets every edge to @p value with presence set, so zero is a real
 * length.
 *
 * @param value The edge length in logical pixels.
 *
 * @return Four present edges equal to @p value.
 */
cheese_style_edges_t cheese_style_edges_uniform(f32 value);

//
//
//

/**
 * @brief Build present edge lengths for each edge individually.
 * @details Every edge is present, so zero is a real length and the order
 * matches @ref cheese_edges_t (left, right, top, bottom).
 *
 * @param left The left edge in logical pixels.
 * @param right The right edge in logical pixels.
 * @param top The top edge in logical pixels.
 * @param bottom The bottom edge in logical pixels.
 *
 * @return The four present edges.
 */
cheese_style_edges_t cheese_style_edges(f32 left, f32 right, f32 top,
                                        f32 bottom);

//
//
//

/**
 * @brief Resolve optional corners to concrete floating-point radii.
 * @details Each unset component becomes @p fallback; a present zero stays zero.
 *
 * @param corners The optional corners to resolve, or null for all fallback.
 * @param fallback The value for unset components.
 *
 * @return Concrete corner radii.
 */
cheese_corners_t
cheese_style_corners_value(const cheese_style_corners_t *corners, f32 fallback);

//
//
//

/**
 * @brief Resolve optional edges to concrete floating-point lengths.
 * @details Each unset edge becomes @p fallback; a present zero stays zero.
 *
 * @param edges The optional edges to resolve, or null for all fallback.
 * @param fallback The value for unset edges.
 *
 * @return Concrete edge lengths in @ref cheese_edges_t order.
 */
cheese_edges_t cheese_style_edges_value(const cheese_style_edges_t *edges,
                                        f32 fallback);

//
//
//

/**
 * @brief Get the style's concrete corner radii.
 * @details Resolves the optional corner wrappers with a `-1.0f` fallback for
 * every unset component, the value renderers and clamping code expect. A
 * present zero stays zero.
 *
 * @param style The style to read.
 *
 * @return The concrete corner radii, with `-1.0f` for absent corners.
 */
cheese_corners_t cheese_style_get_corner_radii(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the left padding.
 * @details Reads the optional left padding edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The left padding in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_pad_left(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the bottom padding.
 * @details Reads the optional bottom padding edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The bottom padding in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_pad_bottom(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the top padding.
 * @details Reads the optional top padding edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The top padding in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_pad_top(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the right padding.
 * @details Reads the optional right padding edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The right padding in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_pad_right(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the left margin.
 * @details Reads the optional left margin edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The left margin in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_margin_left(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the bottom margin.
 * @details Reads the optional bottom margin edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The bottom margin in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_margin_bottom(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the top margin.
 * @details Reads the optional top margin edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The top margin in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_margin_top(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the right margin.
 * @details Reads the optional right margin edge, falling back to `-1.0f` when
 * unset.
 *
 * @param style The style to read.
 *
 * @return The right margin in logical pixels, or `-1.0f` when unset.
 */
f32 cheese_style_get_margin_right(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the combined top and bottom margin.
 * @details Resolves the optional top and bottom margin edges with `-1.0f`
 * fallbacks and adds them.
 *
 * @param style The style to read.
 *
 * @return The vertical margin in logical pixels.
 */
f32 cheese_style_get_margin_height(const cheese_style_t *style);

//
//
//

/**
 * @brief Get the combined left and right margin.
 * @details Resolves the optional left and right margin edges with `-1.0f`
 * fallbacks and adds them.
 *
 * @param style The style to read.
 *
 * @return The horizontal margin in logical pixels.
 */
f32 cheese_style_get_margin_width(const cheese_style_t *style);

#endif // !CHEESE_STYLE_VALUE_H
