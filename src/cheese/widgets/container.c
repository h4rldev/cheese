/***********************************/

#include <htils/basictypes.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/layout.h>
#include <cheese/core/scroll.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>

#include <cheese/widgets/container.h>

/***********************************/

/**
 * @brief Move one scroll offset the minimum distance that reveals a rect.
 *
 * @details The scroll offset is the content coordinate shown at the viewport's
 * top edge, so a rect at content @c c is drawn at @c view_pos - scroll + c.
 * The result is clamped to the content extent, and a rect taller than the
 * viewport aligns to its start.
 *
 * @param binding The axis' bound scroll value.
 * @param view_pos The viewport's top edge in screen space.
 * @param view_len The viewport's size along the axis.
 * @param content_len The content extent along the axis.
 * @param rect_pos The rect's top edge in screen space.
 * @param rect_len The rect's size along the axis.
 *
 * @return The scroll offset that reveals the rect.
 */
static f32 scroll_reveal_axis(cheese_value_t binding, f32 view_pos,
                              f32 view_len, f32 content_len, f32 rect_pos,
                              f32 rect_len) {
  f32 scroll = cheese_value_f32(binding);
  f32 start = rect_pos - view_pos + scroll;
  f32 end = start + rect_len;
  f32 next = scroll;
  if (start < scroll) {
    next = start;
  } else if (end > scroll + view_len) {
    next = end - view_len;
  }
  f32 max = content_len - view_len;
  if (max < 0.0f)
    max = 0.0f;
  if (next < 0.0f)
    next = 0.0f;
  if (next > max)
    next = max;
  return next;
}

//
//
//

/**
 * @brief Whether a view is clamped on one axis and still cannot show a rect.
 * @details True only when the offset sits at its start or its end (so it cannot
 * move further) and the rect lies outside the viewport on that axis; that is
 * the case where the reveal has to bubble out to the next viewport.
 *
 * @param binding The scope's bound scroll value.
 * @param view_pos,view_len The viewport rect on this axis, in screen space.
 * @param content_len The scrolled content's extent on this axis.
 * @param rect_pos,rect_len The rect to reveal, in screen space.
  *
 * @return True when this view cannot reveal the rect on this axis.
 */
static b32 scroll_axis_blocked(cheese_value_t binding, f32 view_pos,
                               f32 view_len, f32 content_len, f32 rect_pos,
                               f32 rect_len) {
  f32 scroll = cheese_value_f32(binding);
  f32 max = content_len - view_len;
  if (max < 0.0f)
    max = 0.0f;
  if (scroll > 0.0f && scroll < max)
    return false;
  return rect_pos < view_pos || rect_pos + rect_len > view_pos + view_len;
}

//
//
//

void cheese_begin_container(cheese_t *cheese, const cstr *classes,
                            cheese_semantics_t semantics, f32 x, f32 y,
                            cheese_size_t w, cheese_size_t h,
                            const cheese_layout_t *layout) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_CONTAINER, classes,
                              null);

  cheese_layout_t *parent = cheese_current_layout(cheese);
  f32 rw = cheese_size_resolve(w, parent ? parent->width : 0.0f, 0.0f);
  f32 rh = cheese_size_resolve(h, parent ? parent->height : 0.0f, 0.0f);
  if (rw < 0.0f)
    rw = 0.0f;
  if (rh < 0.0f)
    rh = 0.0f;

  cheese_semantics_begin_node(
      cheese, semantics, CHEESE_ROLE_CONTAINER, null,
      (cheese_rect_t){(i32)x, (i32)y, (u32)rw, (u32)rh});

  cheese_push_scope(cheese, cheese_style_new(), classes);

  f32 pad_left = cheese_style_get_pad_left(&style);
  f32 pad_bottom = cheese_style_get_pad_bottom(&style);
  f32 pad_top = cheese_style_get_pad_top(&style);
  f32 pad_right = cheese_style_get_pad_right(&style);

  f32 alpha =
      cheese_style_prop_get_f32(&style, cheese->core_props.opacity, 1.0f);
  cheese_draw_bg(cheese, &style, x, y, rw, rh, style.bg_color, 0, alpha);
  cheese_draw_border(cheese, &style, x, y, rw, rh);

  f32 clip_x = x + pad_left - 1.0f;
  f32 clip_y = y + pad_top - 1.0f;
  f32 clip_w = rw - pad_left - pad_right + 2.0f;
  f32 clip_h = rh - pad_top - pad_bottom + 2.0f;

  cheese_push_clip(cheese, clip_x, clip_y, clip_w, clip_h);

  cheese_layout_t child = *layout;
  child.x = x + pad_left;
  child.y = y + pad_top;
  child.width = rw - pad_left - pad_right;
  child.height = rh - pad_top - pad_bottom;
  child.origin_x = child.x;
  child.origin_y = child.y;
  child.line_cross = 0.0f;
  child.container_w = rw;
  child.container_h = rh;
  child.anchor = CHEESE_ANCHOR_FLOW;

  cheese_push_layout(cheese, child);
}

void cheese_begin_container_auto(cheese_t *cheese, const cstr *classes,
                                 cheese_semantics_t semantics, cheese_size_t w,
                                 cheese_size_t h) {
  cheese_layout_t *layout = cheese_current_layout(cheese);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_CONTAINER, classes,
                              null);

  f32 margin_left = cheese_style_get_margin_left(&style);
  f32 margin_bottom = cheese_style_get_margin_bottom(&style);
  f32 margin_top = cheese_style_get_margin_top(&style);
  f32 margin_right = cheese_style_get_margin_right(&style);

  f32 rw = cheese_size_resolve(w, layout->width, 0.0f);
  f32 rh = cheese_size_resolve(h, layout->height, 0.0f);

  f32 x, y;
  cheese_layout_place(cheese, &rw, &rh, &x, &y);

  f32 inner_w = rw - margin_left - margin_right;
  f32 inner_h = rh - margin_bottom - margin_top;
  if (inner_w < 0.0f)
    inner_w = 0.0f;
  if (inner_h < 0.0f)
    inner_h = 0.0f;

  cheese_begin_container(cheese, classes, semantics, x + margin_left,
                         y + margin_top, cheese_px(inner_w), cheese_px(inner_h),
                         layout);
}

void cheese_begin_scroll(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, f32 x, f32 y,
                         cheese_size_t w, cheese_size_t h,
                         cheese_value_t scroll_x, cheese_value_t scroll_y) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_SCROLL, classes,
                              null);

  cheese_layout_t *parent = cheese_current_layout(cheese);
  f32 rw = cheese_size_resolve(w, parent ? parent->width : 0.0f, 0.0f);
  f32 rh = cheese_size_resolve(h, parent ? parent->height : 0.0f, 0.0f);

  f32 sx = cheese_value_f32(scroll_x);
  f32 sy = cheese_value_f32(scroll_y);

  u32 depth = cheese->scroll_stack_depth;
  if (depth < CHEESE_STACK_MAX_DEPTH) {
    cheese->scroll_stack_x[depth] = scroll_x;
    cheese->scroll_stack_y[depth] = scroll_y;
    cheese->scroll_view[depth] =
        (cheese_rect_t){(i32)x, (i32)y, (u32)rw, (u32)rh};
    cheese->scroll_reveal[depth] = (cheese_rect_t){0};
    cheese->scroll_stack_depth++;
  }

  cheese_semantics_begin_node(
      cheese, semantics, CHEESE_ROLE_CONTAINER, null,
      (cheese_rect_t){(i32)x, (i32)y, (u32)rw, (u32)rh});

  cheese_push_scope(cheese, cheese_style_new(), classes);
  f32 alpha =
      cheese_style_prop_get_f32(&style, cheese->core_props.opacity, 1.0f);
  cheese_draw_bg(cheese, &style, x, y, rw, rh, style.bg_color, 0, alpha);
  cheese_draw_border(cheese, &style, x, y, rw, rh);

  cheese_push_clip(cheese, x, y, rw, rh);

  cheese_layout_t child = *parent;
  child.x = x - sx;
  child.y = y - sy;
  child.width = rw;
  child.height = rh;
  child.origin_x = child.x;
  child.origin_y = child.y;
  child.line_cross = 0.0f;
  child.container_w = rw;
  child.container_h = rh;
  child.anchor = CHEESE_ANCHOR_FLOW;

  cheese_push_layout(cheese, child);
}

void cheese_scroll_into_view(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h) {
  if (cheese->scroll_stack_depth == 0)
    return;
  u32 depth = cheese->scroll_stack_depth - 1;
  cheese->scroll_reveal[depth] =
      (cheese_rect_t){(i32)x, (i32)y, (u32)w, (u32)h};
}

void cheese_end_scroll(cheese_t *cheese) {
  if (cheese->scroll_stack_depth > 0) {
    u32 i = --cheese->scroll_stack_depth;
    cheese_layout_t *child = cheese_current_layout(cheese);
    f32 used_w = child->x - child->origin_x;
    f32 used_h = child->y - child->origin_y;
    if (!cheese->scroll_stack_x[i].state && used_w > child->width)
      cheese_log_warn_once("cheese_scroll: %.0fpx of content in a %.0fpx "
                           "viewport with no bound scroll_x; it can not scroll",
                           used_w, child->width);
    if (!cheese->scroll_stack_y[i].state && used_h > child->height)
      cheese_log_warn_once("cheese_scroll: %.0fpx of content in a %.0fpx "
                           "viewport with no bound scroll_y; it can not scroll",
                           used_h, child->height);

    cheese_rect_t view = cheese->scroll_view[i];
    cheese_rect_t reveal = cheese->scroll_reveal[i];
    if (reveal.w > 0 && reveal.h > 0) {
      cheese_scroll_apply(cheese, cheese->scroll_stack_x[i],
                          scroll_reveal_axis(cheese->scroll_stack_x[i],
                                             (f32)view.x, (f32)view.w, used_w,
                                             (f32)reveal.x, (f32)reveal.w),
                          used_w - (f32)view.w);
      cheese_scroll_apply(cheese, cheese->scroll_stack_y[i],
                          scroll_reveal_axis(cheese->scroll_stack_y[i],
                                             (f32)view.y, (f32)view.h, used_h,
                                             (f32)reveal.y, (f32)reveal.h),
                          used_h - (f32)view.h);

      if (i > 0 && (scroll_axis_blocked(cheese->scroll_stack_x[i], (f32)view.x,
                                        (f32)view.w, used_w, (f32)reveal.x,
                                        (f32)reveal.w) ||
                    scroll_axis_blocked(cheese->scroll_stack_y[i], (f32)view.y,
                                        (f32)view.h, used_h, (f32)reveal.y,
                                        (f32)reveal.h)))
        cheese->scroll_reveal[i - 1] = reveal;
    }

    f32 mx, my;
    cheese_mouse_local(cheese, &mx, &my);

    b32 over = mx >= (f32)view.x && mx <= (f32)view.x + (f32)view.w &&
               my >= (f32)view.y && my <= (f32)view.y + (f32)view.h;
    if (over) {
      /* shortcut: one notch is 25% of the viewport; promote to a style prop
       * if a consumer needs a different step. */
      cheese_scroll_wheel(cheese, cheese->scroll_stack_x[i],
                          cheese->scroll_stack_y[i], used_w - (f32)view.w,
                          used_h - (f32)view.h, (f32)view.h * 0.25f);
    }
  }
  cheese_pop_layout(cheese);
  cheese_pop_clip(cheese);
  cheese_pop_scope(cheese);
  cheese_semantics_end_node(cheese);
}

void cheese_end_container(cheese_t *cheese) {
  cheese_pop_layout(cheese);
  cheese_pop_clip(cheese);
  cheese_pop_scope(cheese);
  cheese_semantics_end_node(cheese);
}
