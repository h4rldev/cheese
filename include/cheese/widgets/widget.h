#ifndef CHEESE_WIDGETS_WIDGET_H
#define CHEESE_WIDGETS_WIDGET_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Begin a widget's interaction scope.
 * @details Resolves identity (@ref cheese_semantics_peek_id), then fills @c out
 * with the frame's bounds, hover/focus/press/capture facts, and the base
 * `HOVERED`/`FOCUSED` state bits. Leaves read @c out instead of re-deriving the
 * pointer/focus handling; draw and layout stay in the leaf.
 *
 * @param cheese The cheese context.
 * @param semantics The widget's descriptor.
 * @param role The widget's default role.
 * @param x,y,w,h The widget's screen rect.
 * @param out Filled with the scope.
 */
void cheese_widget_begin(cheese_t *cheese, cheese_semantics_t semantics,
                         cheese_role_t role, f32 x, f32 y, f32 w, f32 h,
                         cheese_widget_t *out);

//
//
//

/**
 * @brief Resolve a widget's style and apply its interaction state.
 * @details Resolves @p role and @p classes through the style scope stack, ORs
 * @p extra_state onto @c w->state, then applies that state through
 * @ref cheese_style_apply_state. Equivalent to
 * @ref cheese_style_resolve_scoped followed by @ref cheese_style_apply_state,
 * with the effective state returned so callers pass the same bits to
 * @ref cheese_widget_draw_bg, semantics and hooks. When the resolved style sets
 * the core `"disabled"` property, @ref CHEESE_STATE_DISABLED is ORed into the
 * effective state; leaf-only bits such as @ref CHEESE_STATE_CHECKED can be
 * supplied in @p extra_state without changing the raw scope fields.
 *
 * @param cheese The cheese context.
 * @param w The scope from @ref cheese_widget_begin.
 * @param role The widget's role.
 * @param classes Extra classes, or null.
 * @param extra_state Additional @c CHEESE_STATE_* bits, or `0`.
 * @param out Receives the resolved, state-applied style.
 *
 * @return The effective state (`w->state | extra_state`).
 */
u32 cheese_widget_style(cheese_t *cheese, const cheese_widget_t *w,
                        cheese_role_t role, const cstr *classes,
                        u32 extra_state, cheese_style_t *out);

//
//
//

/**
 * @brief Request the widget's cursor while hovered.
 * @details A no-op unless @c w->hovered. Requests the resolved style cursor
 * when set, otherwise @p fallback; @p style may be null to always use the
 * fallback.
 *
 * @param cheese The cheese context.
 * @param w The scope from @ref cheese_widget_begin.
 * @param style The resolved style, or null.
 * @param fallback The cursor to request when the style leaves it unset.
 */
void cheese_widget_cursor(cheese_t *cheese, const cheese_widget_t *w,
                          const cheese_style_t *style,
                          cheese_cursor_t fallback);

//
//
//

/**
 * @brief Fill a widget's box with its resolved state-tinted background.
 * @details Draws through @ref cheese_draw_bg with the style's resolved opacity,
 * so `"bg/paint"`, gradients, blur and draw filters stay in effect. @p flat is
 * the flat fallback color, with `0` (or the resolved @c bg_color) passed the
 * same way as @ref cheese_draw_bg expects.
 *
 * @param cheese The cheese context.
 * @param w The scope whose rect is filled.
 * @param style The resolved style.
 * @param flat The plain fill color when no paint or gradient replaces it.
 * @param state The effective interaction-state bits.
 */
void cheese_widget_draw_bg(cheese_t *cheese, const cheese_widget_t *w,
                           const cheese_style_t *style, cheese_color_t flat,
                           u32 state);

//
//
//

/**
 * @brief Stroke a widget's border from its resolved style.
 * @details Draws through @ref cheese_draw_border on the scope rect, keeping
 * `"border/painter"`, dash settings and per-side properties in effect.
 *
 * @param cheese The cheese context.
 * @param w The scope whose rect is bordered.
 * @param style The resolved style.
 */
void cheese_widget_draw_border(cheese_t *cheese, const cheese_widget_t *w,
                               const cheese_style_t *style);

//
//
//

/**
 * @brief Draw the widget's focus ring while it is focused.
 * @details A no-op unless @c w->focused. Draws through
 * @ref cheese_draw_focus_ring on the scope rect.
 *
 * @param cheese The cheese context.
 * @param w The scope whose focus is drawn.
 * @param style The resolved style.
 */
void cheese_widget_draw_focus_ring(cheese_t *cheese, const cheese_widget_t *w,
                                   const cheese_style_t *style);

//
//
//

/**
 * @brief Whether the scope was activated this frame.
 * @details The single activation path: a left click while hovered, or
 * Enter/Space while focused.
 *
 * @param cheese The cheese context.
 * @param w The scope from @ref cheese_widget_begin.
 *
 * @return True if activated this frame.
 */
b32 cheese_widget_activated(const cheese_t *cheese, const cheese_widget_t *w);

//
//
//

/**
 * @brief Emit the scope's semantics node.
 *
 * @param cheese The cheese context.
 * @param semantics The widget's descriptor.
 * @param role The widget's role.
 * @param name The node's name, or null.
 * @param value The node's stringified value, or null.
 * @param extra_state Extra @c CHEESE_STATE_* bits (e.g. @c CHECKED).
 * @param w The scope from @ref cheese_widget_begin.
 *
 * @return The new node's index, or -1.
 */
i32 cheese_widget_emit(cheese_t *cheese, cheese_semantics_t semantics,
                       cheese_role_t role, const cstr *name, const cstr *value,
                       u32 extra_state, const cheese_widget_t *w);

//
//
//

/**
 * @brief The most recently begun widget's interaction snapshot.
 * @details Lets consumer draw-level hooks (paint callbacks, glyph effects,
 * primitive filters) read hover/focus/press/role for the widget currently
 * being drawn. Returns a zeroed value when @p cheese is null or no widget
 * has begun this frame.
 *
 * @param cheese The cheese context.
 *
 * @return The snapshot.
 */
cheese_interaction_t cheese_interaction(const cheese_t *cheese);

#endif // !CHEESE_WIDGETS_WIDGET_H
