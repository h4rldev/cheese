#ifndef CHEESE_STYLE_THEME_H
#define CHEESE_STYLE_THEME_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief The built-in dark palette.
 *
 * @return A dark @ref cheese_theme_t.
 */
cheese_theme_t cheese_theme_dark(void);

//
//
//

/**
 * @brief The built-in light palette.
 *
 * @return A light @ref cheese_theme_t.
 */
cheese_theme_t cheese_theme_light(void);

//
//
//

/**
 * @brief Set the active palette for every following frame.
 * @details Call once after @ref cheese_default; the palette persists, and
 * @ref cheese_begin re-registers its built-in role-class styles each frame.
 * @ref cheese_theme_palette returns what is active.
 *
 * @param cheese The cheese context.
 * @param theme The palette to apply; copied, so it need not outlive the call.
 *
 * @pre @c cheese and @c theme must be valid and cannot be null.
 */
void cheese_theme_apply(cheese_t *cheese, const cheese_theme_t *theme);

//
//
//

/**
 * @brief The active palette, or null when none was applied.
 *
 * @param cheese The cheese context.
 *
 * @return The palette set by @ref cheese_theme_apply, or null.
 */
const cheese_theme_t *cheese_theme_palette(const cheese_t *cheese);

//
//
//

/**
 * @brief Apply a consumer theme's class/role rows for this frame.
 * @details Call after @ref cheese_begin, before drawing: the rows are
 * frame-scoped like every other style registration, so the caller owns the
 * array and may rebuild it per frame. Rows are applied in order, so a later row
 * for the same name wins; they are applied after the built-in palette rows that
 * @ref cheese_begin registered, so any row here overrides its built-in
 * counterpart. A row with a @c null class name writes the root/base scope style
 * instead. A row that carries a callback property (`bg/paint` CUSTOM,
 * `border/painter`, `text/glyph`, `draw/filter`) is rejected with a logged
 * error: a theme supplies values, never behaviour. Data-shaped pointer
 * properties (gradients) are allowed.
 *
 * @param cheese The cheese context.
 * @param rules The rows to apply.
 * @param count The number of rows.
 *
 * @pre @c cheese must be valid and cannot be null.
 * @pre @c rules must hold @c count valid rows when @c count is non-zero.
 */
void cheese_theme_apply_rules(cheese_t *cheese,
                              const cheese_theme_rule_t *rules, u32 count);

//
//
//

/**
 * @brief Re-register the active palette's built-in classes for a new frame.
 * @internal Called from @ref cheese_begin; not for consumer use.
 *
 * @param cheese The cheese context.
 */
void cheese_theme_frame_begin(cheese_t *cheese);

#endif // !CHEESE_STYLE_THEME_H
