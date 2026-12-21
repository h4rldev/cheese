#ifndef CHEESE_WIDGETS_TOGGLE_H
#define CHEESE_WIDGETS_TOGGLE_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Shared core of toggle widgets (checkbox, radio, switch, ...).
 * @details Resolves style and metrics, hit-tests, handles focus and activation
 * (click / Enter / Space), and fills @c out. A leaf then does:
 * `cheese_toggle_begin` -> apply the value rule -> `cheese_toggle_emit` ->
 * draw its own indicator -> `cheese_toggle_label`. Tolerates a null @c font
 * (16 px fallback, no label).
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param role The semantics role (checkbox, radio, switch, ...).
 * @param x,y The toggle's top-left position.
 * @param label The label binding.
 * @param font The font to render with, or null for no label.
 * @param out Filled with the resolved geometry and interaction state.
 */
void cheese_toggle_begin(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, cheese_role_t role,
                         f32 x, f32 y, cheese_value_t label,
                         cheese_font_t *font, cheese_toggle_t *out);

//
//
//

/**
 * @brief Emit the toggle's semantics node and report its activations.
 * @details Publishes the node for the geometry and state stored in @p toggle.
 * Call it after @ref cheese_toggle_begin and before drawing the indicator.
 *
 * @param cheese The cheese context.
 * @param semantics The semantics to emit.
 * @param toggle The state filled by @ref cheese_toggle_begin.
 * @param role The semantics role.
 * @param chosen Whether the toggle is currently on.
 *
 * @return The new node's index, or -1.
 */
i32 cheese_toggle_emit(cheese_t *cheese, cheese_semantics_t semantics,
                       const cheese_toggle_t *toggle, cheese_role_t role,
                       b32 chosen);

//
//
//

/**
 * @brief Draw the toggle's label after the indicator.
 *
 * @param cheese The cheese context.
 * @param toggle The state filled by @ref cheese_toggle_begin.
 * @param font The font to render with.
 * @param color The label color.
 */
void cheese_toggle_label(cheese_t *cheese, const cheese_toggle_t *toggle,
                         cheese_font_t *font, cheese_color_t color);

//
//
//

/**
 * @brief Draw a checkbox.
 * @details @c checked is a data binding: reading it marks it draw-relevant, and
 * a click writes the toggled value back when it is state-bound.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The top-left position.
 * @param checked The checked binding.
 * @param label The label binding.
 * @param font The font to render the label with.
 *
 * @return The (possibly toggled) value.
 */
b32 cheese_checkbox(cheese_t *cheese, const cstr *classes,
                    cheese_semantics_t semantics, f32 x, f32 y,
                    cheese_value_t checked, cheese_value_t label,
                    cheese_font_t *font);

//
//
//

/**
 * @brief A checkbox placed by the current layout.
 * @details Places the checkbox with the current layout and draws it like
 * @ref cheese_checkbox.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param checked The checked binding.
 * @param label The label binding.
 * @param font The font to render the label with.
 *
 * @return The (possibly toggled) value.
 *
 * @see cheese_checkbox
 */
b32 cheese_checkbox_auto(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, cheese_value_t checked,
                         cheese_value_t label, cheese_font_t *font);

//
//
//

/**
 * @brief Draw a radio button.
 * @details @c selected is an i32 binding shared by the group: reading it marks
 * it draw-relevant, and activating this button writes @c index into it.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The top-left position.
 * @param selected The shared selection binding.
 * @param index The value this radio represents.
 * @param label The label binding.
 * @param font The font to render the label with.
 *
 * @return True when this radio is the chosen one.
 */
b32 cheese_radio(cheese_t *cheese, const cstr *classes,
                 cheese_semantics_t semantics, f32 x, f32 y,
                 cheese_value_t selected, i32 index, cheese_value_t label,
                 cheese_font_t *font);

//
//
//

/**
 * @brief A radio button placed by the current layout.
 * @details Places the radio with the current layout and draws it like
 * @ref cheese_radio.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param selected The shared selection binding.
 * @param index The value this radio represents.
 * @param label The label binding.
 * @param font The font to render the label with.
 *
 * @return True when this radio is the chosen one.
 *
 * @see cheese_radio
 */
b32 cheese_radio_auto(cheese_t *cheese, const cstr *classes,
                      cheese_semantics_t semantics, cheese_value_t selected,
                      i32 index, cheese_value_t label, cheese_font_t *font);

//
//
//

/**
 * @brief Set the gap between a toggle indicator and its label.
 * @details Sets the widget-owned `"toggle/gap"` property on @p style; absent,
 * it is 8 px.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param gap The gap in pixels.
 */
void cheese_toggle_set_gap(cheese_t *cheese, cheese_style_t *style, f32 gap);

//
//
//

/**
 * @brief Set the indicator size as a multiple of the line height.
 * @details Sets the widget-owned `"toggle/indicator/scale"` property on
 * @p style; absent, it is `0.8f`. Checkboxes, radios, and the toggle core all
 * read it.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param scale The indicator/line-height ratio.
 */
void cheese_toggle_set_indicator_scale(cheese_t *cheese, cheese_style_t *style,
                                       f32 scale);

//
//
//

/**
 * @brief Set the checkbox check mark painter.
 * @details Sets the widget-owned `"checkbox/check"` property on @p style. The
 * callback receives the indicator box and resolved ink color; returning false
 * keeps the built-in check glyph. A null @p painter.draw clears the property.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param painter The mark callback and its userdata.
 */
void cheese_checkbox_set_check(cheese_t *cheese, cheese_style_t *style,
                               cheese_mark_painter_t painter);

//
//
//

/**
 * @brief Set the radio dot painter.
 * @details Sets the widget-owned `"radio/dot"` property on @p style. The
 * callback receives the inner dot rect and resolved ink color; returning false
 * keeps the built-in dot. A null @p painter.draw clears the property.
 *
 * @param cheese The cheese context.
 * @param style The style to write.
 * @param painter The mark callback and its userdata.
 */
void cheese_radio_set_dot(cheese_t *cheese, cheese_style_t *style,
                          cheese_mark_painter_t painter);

#endif // !CHEESE_WIDGETS_TOGGLE_H
