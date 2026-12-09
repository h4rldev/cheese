#ifndef CHEESE_STYLE_ALIGN_H
#define CHEESE_STYLE_ALIGN_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief The left edge of content aligned inside a box.
 * @details `CHEESE_ALIGN_START` and `CHEESE_ALIGN_FILL` place the content at
 * @c box_x; `CHEESE_ALIGN_CENTER` centres it; `CHEESE_ALIGN_END` right-aligns
 * it. Widgets read `"text/align"` from the resolved style and pass the result
 * to this helper, so alignment inherits like every other style value.
 *
 * @param align The horizontal alignment.
 * @param box_x The left edge of the containing box.
 * @param box_w The width of the containing box.
 * @param text_w The width of the content.
 *
 * @return The content's left edge.
 */
static inline f32 cheese_text_align_x(cheese_alignment_t align, f32 box_x,
                                      f32 box_w, f32 text_w) {
  switch (align) {
  case CHEESE_ALIGN_CENTER:
    return box_x + (box_w - text_w) * 0.5f;
  case CHEESE_ALIGN_END:
    return box_x + box_w - text_w;
  case CHEESE_ALIGN_START:
  case CHEESE_ALIGN_FILL:
  default:
    return box_x;
  }
}

//
//
//

/**
 * @brief The left edge of content aligned inside a box, for a text direction.
 * @details The direction-aware form of @ref cheese_text_align_x: `START` and
 * `END` follow the paragraph's base direction, so a right-to-left label starts
 * at the box's right edge and ends at its left, while `CENTER` is unchanged.
 * Widgets resolve the label's direction with @ref cheese_text_direction and
 * call this helper.
 *
 * @param align The horizontal alignment.
 * @param base The paragraph's base direction.
 * @param box_x The left edge of the containing box.
 * @param box_w The width of the containing box.
 * @param text_w The width of the content.
 *
 * @return The content's left edge.
 */
static inline f32 cheese_text_align_x_dir(cheese_alignment_t align,
                                          cheese_text_direction_t base,
                                          f32 box_x, f32 box_w, f32 text_w) {
  b32 rtl = base == CHEESE_TEXT_DIRECTION_RTL;
  switch (align) {
  case CHEESE_ALIGN_CENTER:
    return box_x + (box_w - text_w) * 0.5f;
  case CHEESE_ALIGN_END:
    return rtl ? box_x : box_x + box_w - text_w;
  case CHEESE_ALIGN_START:
  case CHEESE_ALIGN_FILL:
  default:
    return rtl ? box_x + box_w - text_w : box_x;
  }
}

//
//
//

/**
 * @brief The top edge of content aligned inside a box.
 * @details `CHEESE_ALIGN_START` and `CHEESE_ALIGN_FILL` place the content at
 * @c box_y; `CHEESE_ALIGN_CENTER` centres it; `CHEESE_ALIGN_END` bottom-aligns
 * it. Vertical alignment never mirrors for right-to-left text, so this is the
 * plain counterpart of @ref cheese_text_align_x.
 *
 * @param align The vertical alignment.
 * @param box_y The top edge of the containing box.
 * @param box_h The height of the containing box.
 * @param text_h The height of the content.
 *
 * @return The content's top edge.
 */
static inline f32 cheese_text_align_y(cheese_alignment_t align, f32 box_y,
                                      f32 box_h, f32 text_h) {
  switch (align) {
  case CHEESE_ALIGN_CENTER:
    return box_y + (box_h - text_h) * 0.5f;
  case CHEESE_ALIGN_END:
    return box_y + box_h - text_h;
  case CHEESE_ALIGN_START:
  case CHEESE_ALIGN_FILL:
  default:
    return box_y;
  }
}

#endif // !CHEESE_STYLE_ALIGN_H
