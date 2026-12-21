/***********************************/

#include <stdio.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/scroll.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <cheese/widgets/list.h>
#include <cheese/widgets/widget.h>

/***********************************/

static u32 list_prop_wheel_step;

/**
 * @brief Register the list's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */
static void cheese_list_props(cheese_t *cheese) {
  if (list_prop_wheel_step)
    return;

  list_prop_wheel_step =
      cheese_style_prop_register(cheese, "list/wheel_step", CHEESE_PROP_F32);
}

//
//
//

/**
 * @brief Finds the first row that can intersect a viewport at @p scroll.
 *
 * @details Binary-searches the largest index whose top edge is at or above
 * @p scroll; prefix offsets are non-decreasing, so that row is the first one
 * that can be visible.
 *
 * @param offsets The row prefix offsets, `count + 1` entries.
 * @param count The number of rows; must be greater than zero.
 * @param scroll The clamped vertical scroll offset in pixels.
 *
 * @pre @p count > 0 and @p offsets is non-decreasing with `offsets[0] == 0`.
 *
 * @return The first visible row index, in `[0, count)`.
 */
static i32 list_first_variable(const f32 *offsets, i32 count, f32 scroll) {
  i32 lo = 0;
  i32 hi = count - 1;
  while (lo < hi) {
    i32 mid = lo + (hi - lo + 1) / 2;
    if (offsets[mid] <= scroll)
      lo = mid;
    else
      hi = mid - 1;
  }
  return lo;
}

//
//
//

/**
 * @brief Draws a virtualized list with uniform or caller-supplied row heights.
 *
 * @details With @p offsets null every row is @p row_height tall and the visible
 * range comes from division. With @p offsets set the visible range is a binary
 * search plus a forward walk over the prefix table, so uneven rows (headers,
 * dividers, wrapped text) work with no per-frame pass over the data.
 *
 * @param cheese The cheese context.
 * @param classes Extra style classes, or null.
 * @param semantics The list's semantics descriptor.
 * @param x,y The viewport's top-left position.
 * @param w,h The viewport's size.
 * @param scroll_y Bound vertical scroll offset in pixels.
 * @param count Number of items.
 * @param row_height The uniform row height, ignored when @p offsets is set.
 * @param offsets Row prefix offsets (`count + 1` entries), or null for uniform
 * rows.
 * @param draw_item Draws one visible row, or null to skip drawing.
 * @param userdata Passed through to @p draw_item.
 *
 * @return The clicked row index, or -1.
 */
static i32 list_impl(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                     cheese_value_t scroll_y, u32 count, f32 row_height,
                     const f32 *offsets, cheese_list_item_fn draw_item,
                     void *userdata) {
  if (!cheese || !cheese->renderer)
    return -1;
  if (offsets ? count == 0 : row_height <= 0.0f)
    return -1;

  cheese_list_props(cheese);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_LIST, classes, null);
  f32 alpha = cheese_style_get_opacity(cheese, &style);

  f32 content_h = offsets ? offsets[count] : (f32)count * row_height;
  f32 max_scroll = htils_max(0.0f, content_h - h);
  if (max_scroll > 0.0f && !scroll_y.state)
    cheese_log_warn_once("cheese_list: %.0fpx of content in a %.0fpx viewport "
                         "with no bound scroll value; the list can not scroll",
                         content_h, h);

  f32 scroll = cheese_scroll_offset(scroll_y, max_scroll);

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);
  b32 over =
      mouse_x >= x && mouse_x <= x + w && mouse_y >= y && mouse_y <= y + h;

  if (over) {
    f32 step = cheese_style_prop_get_f32(&style, list_prop_wheel_step, -1.0f);
    if (step < 0.0f)
      step = offsets ? h * 0.25f : htils_max(row_height * 3.0f, h * 0.25f);
    cheese_scroll_wheel(cheese, cheese_val_f32(0.0f), scroll_y, 0.0f,
                        max_scroll, step);
    scroll = cheese_scroll_offset(scroll_y, max_scroll);
  }

  cheese_semantics_begin_node(cheese, semantics, CHEESE_ROLE_CONTAINER, null,
                              (cheese_rect_t){(i32)x, (i32)y, (u32)w, (u32)h});

  cheese_draw_bg(cheese, &style, x, y, w, h, style.bg_color, 0, alpha);
  cheese_draw_border(cheese, &style, x, y, w, h);

  b32 clip = cheese->renderer->push_clip != null;
  if (clip)
    cheese_push_clip(cheese, x, y, w, h);

  i32 first;
  i32 last;
  if (offsets) {
    first = list_first_variable(offsets, (i32)count, scroll);
    last = first;
    while (last < (i32)count && offsets[last] < scroll + h)
      last++;
  } else {
    first = (i32)(scroll / row_height);
    f32 range = scroll + h;
    last = (i32)(range / row_height);
    if (range - (f32)last * row_height > 0.0f)
      last++;
    if (first < 0)
      first = 0;
    if (last > (i32)count)
      last = (i32)count;
  }

  i32 result = -1;

  const cstr *base =
      semantics.key ? semantics.key : (semantics.name ? semantics.name : "row");

  for (i32 i = first; i < last; i++) {
    f32 ry;
    f32 rh;
    if (offsets) {
      ry = y - scroll + offsets[i];
      rh = offsets[i + 1] - offsets[i];
    } else {
      ry = y - scroll + (f32)i * row_height;
      rh = row_height;
    }

    u32 key_len = (u32)strlen(base) + 16;
    cstr *key = arena_alloc(cheese->frame_arena, cstr, key_len);
    snprintf(key, key_len, "%s#%d", base, i);

    cheese_semantics_t row_sem = semantics;
    row_sem.key = key;

    cheese_widget_t row_widget;
    cheese_widget_begin(cheese, row_sem, CHEESE_ROLE_LIST_ITEM, x, ry, w, rh,
                        &row_widget);

    cheese_list_row_t row_view = {
        .index = i,
        .rect = {(i32)x, (i32)ry, (u32)w, (u32)rh},
        .name = semantics.name,
        .widget = &row_widget,
    };

    if (draw_item)
      draw_item(cheese, &row_view, userdata);

    if (row_widget.focused) {
      cheese_style_t row_style;
      cheese_widget_style(cheese, &row_widget, CHEESE_ROLE_LIST_ITEM, classes,
                          0, &row_style);
      f32 off = cheese_style_prop_get_f32(
          &row_style, cheese->core_props.focus_ring_offset, 0.0f);
      f32 ring_w = cheese_style_prop_get_f32(
          &row_style, cheese->core_props.focus_ring_width, 0.0f);
      f32 inset = (off > 0.0f ? off : 0.0f) + (ring_w > 0.0f ? ring_w : 0.0f);
      if (inset * 2.0f < w && inset * 2.0f < rh)
        cheese_draw_focus_ring(cheese, &row_style, x + inset, ry + inset,
                               w - inset * 2.0f, rh - inset * 2.0f);
    }

    row_sem.name = row_view.name;
    cheese_widget_emit(cheese, row_sem, CHEESE_ROLE_LIST_ITEM,
                       row_view.name ? row_view.name : semantics.name, null, 0,
                       &row_widget);

    if (cheese_widget_activated(cheese, &row_widget))
      result = i;
  }

  if (clip)
    cheese_pop_clip(cheese);

  cheese_semantics_end_node(cheese);

  return result;
}

//
//
//

i32 cheese_list(cheese_t *cheese, const cstr *classes,
                cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                cheese_value_t scroll_y, u32 count, f32 row_height,
                cheese_list_item_fn draw_item, void *userdata) {
  return list_impl(cheese, classes, semantics, x, y, w, h, scroll_y, count,
                   row_height, null, draw_item, userdata);
}

i32 cheese_list_variable(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, f32 x, f32 y, f32 w,
                         f32 h, cheese_value_t scroll_y, u32 count,
                         const f32 *offsets, cheese_list_item_fn draw_item,
                         void *userdata) {
  if (!offsets || count == 0)
    return -1;

  return list_impl(cheese, classes, semantics, x, y, w, h, scroll_y, count,
                   0.0f, offsets, draw_item, userdata);
}

i32 cheese_list_auto(cheese_t *cheese, const cstr *classes,
                     cheese_semantics_t semantics, cheese_value_t scroll_y,
                     u32 count, f32 row_height, cheese_list_item_fn draw_item,
                     void *userdata) {
  cheese_layout_t *layout = cheese_current_layout(cheese);

  f32 w = layout->width > 0.0f ? layout->width : 200.0f;
  f32 h = layout->height > 0.0f ? layout->height : 200.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return list_impl(cheese, classes, semantics, x, y, w, h, scroll_y, count,
                   row_height, null, draw_item, userdata);
}

i32 cheese_list_variable_auto(cheese_t *cheese, const cstr *classes,
                              cheese_semantics_t semantics,
                              cheese_value_t scroll_y, u32 count,
                              const f32 *offsets, cheese_list_item_fn draw_item,
                              void *userdata) {
  if (!offsets || count == 0)
    return -1;

  cheese_layout_t *layout = cheese_current_layout(cheese);

  f32 w = layout->width > 0.0f ? layout->width : 200.0f;
  f32 h = layout->height > 0.0f ? layout->height : 200.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return list_impl(cheese, classes, semantics, x, y, w, h, scroll_y, count,
                   0.0f, offsets, draw_item, userdata);
}

void cheese_list_set_wheel_step(cheese_t *cheese, cheese_style_t *style,
                                f32 step) {
  if (!cheese || !style)
    return;

  cheese_list_props(cheese);
  cheese_style_prop_set_f32(cheese, style, list_prop_wheel_step,
                            step < 0.0f ? 0.0f : step);
}
