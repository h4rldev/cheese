#ifndef CHEESE_WIDGETS_BUTTON_H
#define CHEESE_WIDGETS_BUTTON_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Draw a button, returning which mouse buttons were clicked.
 * @details @c label is a data binding (see @ref cheese_value_t): a literal or a
 * state-bound value. Colors override the resolved style when non-zero.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y The top-left position.
 * @param w,h The button's size.
 * @param label The label binding.
 * @param font The font to render the label with.
 * @param bg_color Base background, or 0 for the style's.
 * @param hover_color Hover background, or 0 to derive from @c bg_color.
 * @param text_color Text color, or 0 for the style's.
 *
 * @return The CHEESE_BUTTON_CLICK_* flags for this frame.
 */
u32 cheese_button_ex(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t label, cheese_font_t *font,
                     cheese_color_t bg_color, cheese_color_t hover_color,
                     cheese_color_t text_color);

//
//
//

/**
 * @brief Draw a button with explicit colors.
 * @details Hover and pressed states, the focus ring, the pointer cursor, and
 * `CHEESE_ROLE_BUTTON` semantics come from the resolved style. A zero
 * @p bg_color uses the resolved background; a zero @p hover_color keeps the
 * normal fill; a zero @p text_color uses the resolved text color. Pressing
 * with a zero background uses the resolved background again so the state layer
 * still reads.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param x,y,w,h The button's box.
 * @param label The label binding.
 * @param font The font to render with.
 * @param bg_color The normal fill, or 0 for the resolved background.
 * @param hover_color The hover fill, or 0 to keep @p bg_color.
 * @param text_color The label color, or 0 for the resolved text color.
 *
 * @return True if the left mouse button was clicked on the button this frame.
 */
b32 cheese_button(cheese_t *cheese, const cstr *classes,
                  cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                  cheese_value_t label, cheese_font_t *font,
                  cheese_color_t bg_color, cheese_color_t hover_color,
                  cheese_color_t text_color);

//
//
//

/**
 * @brief A button sized to its label and placed by the current layout.
 * @details Measures @p label with @p font, allocates the box through the
 * current layout, and draws it like @ref cheese_button with the resolved role
 * colors.
 *
 * @param cheese The cheese context.
 * @param classes The style classes to apply.
 * @param semantics The semantics to emit.
 * @param label The label binding.
 * @param font The font to measure and render with.
 *
 * @return True if the left mouse button was clicked on the button this frame.
 */
b32 cheese_button_auto(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, cheese_value_t label,
                       cheese_font_t *font);

//
//
//

/**
 * @brief Set the padding @ref cheese_button_auto adds when the style has none.
 * @details Stored as the widget-owned inherited properties
 * `"button/auto/pad_x"` and `"button/auto/pad_y"` (F32, total padding across
 * both sides). They apply only when the resolve pads are unset; an explicit
 * style padding still wins. Negative values clamp to zero.
 *
 * @param cheese The cheese context (for the arena and prop ids).
 * @param style The style to write.
 * @param pad_x Total horizontal padding in logical pixels.
 * @param pad_y Total vertical padding in logical pixels.
 */
void cheese_button_set_auto_padding(cheese_t *cheese, cheese_style_t *style,
                                    f32 pad_x, f32 pad_y);

#endif // !CHEESE_WIDGETS_BUTTON_H
