/***********************************/

#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/semantics.h>
#include <cheese/core/transform.h>

#include <cheese/style/align.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/widgets/table.h>
#include <cheese/widgets/widget.h>

/***********************************/

static u32 table_prop_pad_x;
static u32 table_prop_row_pad_y;
static u32 table_prop_height;
static u32 table_prop_resize_grab;
static u32 table_prop_min_width;
static u32 table_prop_divider_inset;
static u32 table_prop_divider_width;
static u32 table_prop_divider_hot_width;
static u32 table_prop_header_bg;

/**
 * @brief Register the table's widget-owned properties once.
 * @details Idempotent; the ids are cached for the process.
 *
 * @param cheese The cheese context.
 */
static void cheese_table_props(cheese_t *cheese) {
  if (table_prop_pad_x)
    return;

  table_prop_pad_x =
      cheese_style_prop_register(cheese, "table/pad_x", CHEESE_PROP_F32);
  table_prop_row_pad_y = cheese_style_prop_register(
      cheese, "table/header/row_pad_y", CHEESE_PROP_F32);
  table_prop_height = cheese_style_prop_register(cheese, "table/header/height",
                                                 CHEESE_PROP_F32);
  table_prop_resize_grab =
      cheese_style_prop_register(cheese, "table/resize/grab", CHEESE_PROP_F32);
  table_prop_min_width = cheese_style_prop_register(
      cheese, "table/column/min_width", CHEESE_PROP_F32);
  table_prop_divider_inset = cheese_style_prop_register(
      cheese, "table/divider/inset", CHEESE_PROP_F32);
  table_prop_divider_width = cheese_style_prop_register(
      cheese, "table/divider/width", CHEESE_PROP_F32);
  table_prop_divider_hot_width = cheese_style_prop_register(
      cheese, "table/divider/hot_width", CHEESE_PROP_F32);
  table_prop_header_bg =
      cheese_style_prop_register(cheese, "table/header/bg", CHEESE_PROP_COLOR);
}

//
//
//

/**
 * @brief Measure one cell's line height.
 * @details Uses the cell's own font and size override, falling back to the
 * header font and the style's resolved size; returns 0 when the cell has no
 * font.
 *
 * @param cheese The cheese context.
 * @param style The header style (already resolved).
 * @param col The cell descriptor, or null.
 * @param font The header font, or null.
 *
 * @return The line height in logical pixels, or 0.
 */
static f32 table_cell_line_height(cheese_t *cheese, const cheese_style_t *style,
                                  const cheese_table_col_t *col,
                                  cheese_font_t *font) {
  cheese_font_t *cell_font = col && col->font ? col->font : font;
  if (!cell_font)
    return 0.0f;

  cheese_style_t cell_style = *style;
  if (col && col->font_size)
    cell_style.font_size = col->font_size;

  return cheese_text_line_height(cheese, &cell_style, cell_font);
}

//
//
//

/**
 * @brief Find the column whose right edge is within the resize grab zone.
 * @details Every right edge is draggable, including the table's own right
 * edge, which resizes the last column; the left edge is not. The first
 * matching boundary wins.
 *
 * @param col_x The prefix table of column x offsets.
 * @param count The column count.
 * @param x The header's left edge in local space.
 * @param mx The pointer x in local space.
 * @param grab The half-width of the hit zone in pixels.
 *
 * @return The column left of the boundary, or -1 when the pointer is outside
 * every zone.
 */
static i32 table_resize_boundary(const f32 *col_x, u32 count, f32 x, f32 mx,
                                 f32 grab) {
  for (u32 i = 1; i <= count; i++) {
    f32 boundary = x + col_x[i];
    if (mx >= boundary - grab && mx <= boundary + grab)
      return (i32)(i - 1);
  }

  return -1;
}

//
//
//

f32 cheese_table_header_height(cheese_t *cheese, const cstr *classes,
                               const cheese_table_col_t *cols, u32 count,
                               cheese_font_t *font) {
  if (!cheese)
    return 0.0f;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_DROPDOWN, classes,
                              null);
  cheese_table_props(cheese);

  f32 height = cheese_style_prop_get_f32(&style, table_prop_height, 0.0f);
  if (height > 0.0f)
    return height;

  f32 row_pad = cheese_style_prop_get_f32(&style, table_prop_row_pad_y, 4.0f);
  if (row_pad < 0.0f)
    row_pad = 0.0f;

  f32 line_height = 0.0f;
  for (u32 i = 0; i < count; i++) {
    f32 cell_height =
        table_cell_line_height(cheese, &style, cols ? &cols[i] : null, font);
    if (cell_height > line_height)
      line_height = cell_height;
  }

  return line_height + row_pad * 2.0f;
}

b32 cheese_table_cell_rect(cheese_t *cheese, const cheese_style_t *style,
                           const f32 *col_x, u32 count, u32 index, f32 x,
                           f32 *out_x, f32 *out_w) {
  if (!cheese || !style || !col_x || !out_x || !out_w || index >= count)
    return false;

  f32 cx = x + col_x[index];
  f32 cw = col_x[index + 1] - col_x[index];
  if (cw <= 0.0f)
    return false;

  cheese_table_props(cheese);

  f32 pad_x = cheese_style_prop_get_f32(style, table_prop_pad_x, 8.0f);
  if (pad_x < 0.0f)
    pad_x = 0.0f;

  if (pad_x * 2.0f < cw) {
    cx += pad_x;
    cw -= pad_x * 2.0f;
  }

  *out_x = cx;
  *out_w = cw;
  return true;
}

void cheese_table_cell(cheese_t *cheese, const cheese_style_t *style,
                       const f32 *col_x, u32 count, u32 index, f32 x, f32 y,
                       f32 h, const string *text, cheese_font_t *font,
                       cheese_color_t color, cheese_alignment_t align_x,
                       cheese_alignment_t align_y) {
  if (!font || !text)
    return;

  f32 cx, cw;
  if (!cheese_table_cell_rect(cheese, style, col_x, count, index, x, &cx, &cw))
    return;

  cheese_push_clip(cheese, cx, y, cw, h);
  cheese_draw_text_box(cheese, style, cx, y, cw, h, text, font, color, align_x,
                       align_y);
  cheese_pop_clip(cheese);
}

i32 cheese_table_header(cheese_t *cheese, const cstr *classes,
                        cheese_table_t *state, f32 x, f32 y, f32 w, f32 h,
                        const f32 *col_x, u32 count,
                        const cheese_table_col_t *cols, f32 *widths,
                        cheese_font_t *font) {
  if (!state)
    return -1;

  if (!cheese || !cheese->renderer || !col_x || count == 0) {
    if (!cheese_mouse_down(cheese, CHEESE_MOUSE_LEFT)) {
      state->pressed = -1;
      state->dragging = false;
    }

    return -1;
  }

  if (h <= 0.0f)
    h = cheese_table_header_height(cheese, classes, cols, count, font);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_DROPDOWN, classes,
                              null);
  cheese_table_props(cheese);

  f32 pad_x = cheese_style_prop_get_f32(&style, table_prop_pad_x, 8.0f);
  if (pad_x < 0.0f)
    pad_x = 0.0f;

  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_START);

  f32 alpha = cheese_style_get_opacity(cheese, &style);
  f32 grab = cheese_style_prop_get_f32(&style, table_prop_resize_grab, 4.0f);
  if (grab < 0.0f)
    grab = 0.0f;

  f32 min_width =
      cheese_style_prop_get_f32(&style, table_prop_min_width, 24.0f);
  if (min_width < 0.0f)
    min_width = 0.0f;

  cheese_color_t bg =
      cheese_style_prop_get_color(&style, table_prop_header_bg,
                                  style.bg_color ? style.bg_color : 0xFFFFFFFF);
  b32 table_disabled = cheese_style_get_disabled(cheese, &style);

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);

  b32 held = cheese_mouse_down(cheese, CHEESE_MOUSE_LEFT);
  b32 clicked = cheese_mouse_pressed(cheese, CHEESE_MOUSE_LEFT);
  b32 over = mx >= x && mx <= x + w && my >= y && my <= y + h;

  i32 hit = -1;
  if (over) {
    for (u32 i = 0; i < count; i++) {
      f32 cx = x + col_x[i];
      f32 cw = col_x[i + 1] - col_x[i];
      if (cw > 0.0f && mx >= cx && mx < cx + cw) {
        hit = (i32)i;
        break;
      }
    }
  }

  i32 resize_col = -1;
  if (widths && state->dragging && state->pressed >= 0 &&
      state->pressed < (i32)count)
    resize_col = state->pressed;
  else if (widths && over)
    resize_col = table_resize_boundary(col_x, count, x, mx, grab);

  b32 resizing_press = clicked && over && resize_col >= 0;
  if (table_disabled) {
    state->pressed = -1;
    state->dragging = false;
    resize_col = -1;
  } else if (clicked && over) {
    if (resize_col >= 0) {
      state->pressed = resize_col;
      state->dragging = true;
      state->press_x = mx;
      state->press_w = widths[resize_col];
      state->frame = (u32)cheese->frame_count;
    } else {
      state->pressed = hit;
      if (hit >= 0)
        state->frame = (u32)cheese->frame_count;
    }
  }

  if (!table_disabled && state->dragging && widths && state->pressed >= 0 &&
      state->pressed < (i32)count) {
    f32 width = state->press_w + (mx - state->press_x);
    if (width < min_width)
      width = min_width;

    widths[state->pressed] = width;
  }

  if (!held) {
    state->pressed = -1;
    state->dragging = false;
  }

  cheese_draw_bg(cheese, &style, x, y, w, h, bg, 0, alpha);
  cheese_push_clip_rounded(cheese, x, y, w, h,
                           cheese_style_get_corner_radii(&style));

  i32 picked = -1;
  for (u32 i = 0; i < count; i++) {
    f32 cx = x + col_x[i];
    f32 cw = col_x[i + 1] - col_x[i];
    if (cw <= 0.0f || cx >= x + w || cx + cw <= x)
      continue;

    const cheese_table_col_t *col = cols ? &cols[i] : null;
    const cstr *label = col ? col->label : null;
    b32 pressable = col && col->pressable;

    cheese_style_t cell_style = style;
    if (col && col->font_size)
      cell_style.font_size = col->font_size;

    cheese_widget_t scope = {0};
    u32 cell_state = 0;
    if (pressable) {
      cheese_widget_begin(cheese, (cheese_semantics_t){.name = label},
                          CHEESE_ROLE_BUTTON, cx, y, cw, h, &scope);

      cheese_widget_cursor(cheese, &scope, &cell_style, CHEESE_CURSOR_POINTER);

      cell_state = scope.state | (table_disabled ? CHEESE_STATE_DISABLED : 0);
      cheese_style_apply_state(cheese, &cell_style, cell_state);

      if (!table_disabled &&
          (cell_state & (CHEESE_STATE_HOVERED | CHEESE_STATE_PRESSED)))
        cheese_widget_draw_bg(cheese, &scope, &cell_style, cell_style.bg_color,
                              cell_state);

      if (!table_disabled && !resizing_press &&
          cheese_widget_activated(cheese, &scope))
        picked = (i32)i;

      if (cheese_style_get_selectable(cheese, &cell_style))
        cheese_style_set_selectable(cheese, &cell_style, false);

      cheese_widget_emit(cheese, (cheese_semantics_t){.name = label},
                         CHEESE_ROLE_BUTTON, label, null, 0, &scope);
    } else {
      cheese_semantics_emit(cheese, (cheese_semantics_t){.name = label},
                            CHEESE_ROLE_LABEL, label, null, 0,
                            cheese_rect_from_f32(cheese_rect_f(cx, y, cw, h)));
    }

    if (col && col->content) {
      f32 content_x, content_w;
      if (cheese_table_cell_rect(cheese, &style, col_x, count, i, x, &content_x,
                                 &content_w))
        col->content(cheese, &cell_style, label, content_x, y, content_w, h,
                     cell_state, col->userdata);
    } else {
      cheese_font_t *cell_font = col && col->font ? col->font : font;
      cheese_alignment_t cell_align =
          col && col->align_x.set ? col->align_x.value : align;
      if (cell_font && label && label[0] != '\0') {
        string_slice label_view = HTILS_STR_SLICE(label);
        cheese_table_cell(cheese, &cell_style, col_x, count, i, x, y, h,
                          &label_view, cell_font, cell_style.text_color,
                          cell_align, CHEESE_ALIGN_CENTER);
      }
    }

    if (pressable)
      cheese_widget_draw_focus_ring(cheese, &scope, &cell_style);
  }

  f32 divider_inset =
      cheese_style_prop_get_f32(&style, table_prop_divider_inset, 4.0f);
  f32 divider_width =
      cheese_style_prop_get_f32(&style, table_prop_divider_width, 1.0f);
  f32 divider_hot_width =
      cheese_style_prop_get_f32(&style, table_prop_divider_hot_width, 2.0f);
  if (divider_inset < 0.0f)
    divider_inset = 0.0f;

  divider_inset = htils_min(divider_inset, h * 0.5f);
  if (divider_width < 0.0f)
    divider_width = 0.0f;
  if (divider_hot_width < 0.0f)
    divider_hot_width = 0.0f;

  if (widths)
    for (u32 i = 1; i < count; i++) {
      f32 sx = x + col_x[i];
      b32 hot = !table_disabled && over && resize_col == (i32)(i - 1);
      cheese_color_t color =
          hot ? (style.text_color ? style.text_color
                                  : cheese_color_rgba(255, 255, 255, 255))
              : cheese_style_prop_get_color(
                    &style, cheese->core_props.border_color,
                    cheese_color_rgba(255, 255, 255, 0x60));
      f32 line_w = hot ? divider_hot_width : divider_width;
      if (line_w > 0.0f)
        cheese_draw_line(cheese, sx, y + divider_inset, sx,
                         y + h - divider_inset, line_w, color);
    }

  if (!table_disabled &&
      (state->dragging ||
       (widths && over &&
        table_resize_boundary(col_x, count, x, mx, grab) >= 0)))
    cheese_cursor_request(cheese, CHEESE_CURSOR_RESIZE_EW);
  cheese_pop_clip(cheese);
  cheese_draw_border(cheese, &style, x, y, w, h);

  return picked;
}

void cheese_table_set_pad_x(cheese_t *cheese, cheese_style_t *style, f32 pad) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_pad_x, pad);
}

void cheese_table_set_row_pad_y(cheese_t *cheese, cheese_style_t *style,
                                f32 pad) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_row_pad_y, pad);
}

void cheese_table_set_height(cheese_t *cheese, cheese_style_t *style,
                             f32 height) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_height, height);
}

void cheese_table_set_resize_grab(cheese_t *cheese, cheese_style_t *style,
                                  f32 grab) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_resize_grab, grab);
}

void cheese_table_set_min_width(cheese_t *cheese, cheese_style_t *style,
                                f32 width) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_min_width, width);
}

void cheese_table_set_divider_inset(cheese_t *cheese, cheese_style_t *style,
                                    f32 inset) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_divider_inset, inset);
}

void cheese_table_set_divider_width(cheese_t *cheese, cheese_style_t *style,
                                    f32 width) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_divider_width, width);
}

void cheese_table_set_divider_hot_width(cheese_t *cheese, cheese_style_t *style,
                                        f32 width) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_f32(cheese, style, table_prop_divider_hot_width, width);
}

void cheese_table_set_header_bg(cheese_t *cheese, cheese_style_t *style,
                                cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_table_props(cheese);
  cheese_style_prop_set_color(cheese, style, table_prop_header_bg, color);
}
