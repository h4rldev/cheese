/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/darray.h>

#include <cheese/types.h>

#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/overlay.h>
#include <cheese/core/transform.h>

#include <cheese/render/draw.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

typedef struct {
  cheese_overlay_draw_fn draw;
  void *userdata;
  const cstr *classes;
} cheese_modal_ctx_t;

//
//
//

/**
 * @brief Draw the modal scrim and then the modal's own content.
 *
 * @param cheese The cheese context.
 * @param userdata The `cheese_modal_ctx_t` captured at enqueue time.
 */
static void cheese_modal_scrim(cheese_t *cheese, void *userdata) {
  cheese_modal_ctx_t *ctx = userdata;

  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_NONE, ctx->classes,
                              null);
  cheese_color_t bg = style.bg_color ? style.bg_color : 0x80000000u;
  f32 alpha = cheese_style_get_opacity(cheese, &style);

  cheese_draw_bg(cheese, &style, 0.0f, 0.0f, win_w, win_h, bg, 0, alpha);
  ctx->draw(cheese, ctx->userdata);
}

//
//
//

/**
 * @brief Union two integer rects, ignoring empty ones.
 *
 * @param a The first rect.
 * @param b The second rect.
 *
 * @return The smallest rect containing both.
 */
static cheese_rect_t cheese_rect_union(cheese_rect_t a, cheese_rect_t b) {
  if (b.w == 0 || b.h == 0)
    return a;
  if (a.w == 0 || a.h == 0)
    return b;

  i32 x0 = a.x < b.x ? a.x : b.x;
  i32 y0 = a.y < b.y ? a.y : b.y;
  i32 ax1 = a.x + (i32)a.w;
  i32 ay1 = a.y + (i32)a.h;
  i32 bx1 = b.x + (i32)b.w;
  i32 by1 = b.y + (i32)b.h;
  i32 x1 = ax1 > bx1 ? ax1 : bx1;
  i32 y1 = ay1 > by1 ? ay1 : by1;
  return (cheese_rect_t){x0, y0, (u32)(x1 - x0), (u32)(y1 - y0)};
}

//
//
//

/**
 * @brief Queue one deferred overlay draw and optionally publish its rect.
 * @details Appends the draw with the current transform, so the overlay is
 * replayed in the space it was queued under. A blocking overlay publishes its
 * transformed AABB into the frame's blocking union, which mutes the pointer for
 * the next frame.
 *
 * @param cheese The cheese context.
 * @param x,y,w,h The overlay's local rect.
 * @param draw The deferred draw callback.
 * @param userdata Passed through to @p draw.
 * @param blocks Whether the overlay blocks the pointer beneath it.
 * @param modal Whether the overlay is a modal with a panel rect.
 * @param panel The modal panel rect.
 */
static void overlay_push(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                         cheese_overlay_draw_fn draw, void *userdata,
                         b32 blocks, b32 modal, cheese_rect_t panel) {
  if (!cheese->overlays)
    da_new(cheese->frame_arena, cheese->overlays, 4);

  cheese_rect_t block_rect = {0};
  if (blocks) {
    f32 ox, oy, ow, oh;
    cheese_transform_aabb(cheese->transform, x, y, w, h, &ox, &oy, &ow, &oh);
    block_rect = cheese_rect_from_f32(cheese_rect_f(ox, oy, ow, oh));
    cheese->overlay_rect = cheese_rect_union(cheese->overlay_rect, block_rect);
  }

  cheese_overlay_entry_t entry = {
      .x = x,
      .y = y,
      .w = w,
      .h = h,
      .transform = cheese->transform,
      .draw = draw,
      .userdata = userdata,
      .blocks = blocks,
      .block_rect = block_rect,
      .modal = modal,
      .panel = panel,
  };

  da_append(cheese->frame_arena, cheese->overlays, entry);
}

//
//
//

void cheese_overlay(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                    cheese_overlay_draw_fn draw, void *userdata) {
  if (!cheese || !draw)
    return;

  overlay_push(cheese, x, y, w, h, draw, userdata, true, false,
               (cheese_rect_t){0});
}

void cheese_overlay_passthrough(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                                cheese_overlay_draw_fn draw, void *userdata) {
  if (!cheese || !draw)
    return;

  overlay_push(cheese, x, y, w, h, draw, userdata, false, false,
               (cheese_rect_t){0});
}

void cheese_overlay_modal(cheese_t *cheese, const cstr *classes, f32 x, f32 y,
                          f32 w, f32 h, cheese_overlay_draw_fn draw,
                          void *userdata) {
  if (!cheese || !draw)
    return;

  cheese_modal_ctx_t *ctx =
      arena_alloc_zeroed(cheese->frame_arena, cheese_modal_ctx_t, 1);
  ctx->draw = draw;
  ctx->userdata = userdata;
  ctx->classes = classes;

  overlay_push(cheese, 0.0f, 0.0f, cheese->layout_stack[0].width,
               cheese->layout_stack[0].height, cheese_modal_scrim, ctx, true,
               true, cheese_rect_from_f32(cheese_rect_f(x, y, w, h)));
}

cheese_rect_t cheese_modal_rect(const cheese_t *cheese) {
  if (!cheese || !cheese->modal_active)
    return (cheese_rect_t){0, 0, 0, 0};

  return cheese->modal_rect;
}

void cheese_popup_open(cheese_t *cheese, cheese_popup_t *popup) {
  if (!cheese || !popup)
    return;

  if (!popup->open) {
    popup->opened_frame = cheese->frame_count;
    popup->scroll = 0.0f;
  }

  popup->open = true;
}

void cheese_popup_close(cheese_popup_t *popup) {
  if (popup)
    popup->open = false;
}

void cheese_popup_dismiss(cheese_t *cheese, cheese_popup_t *popup) {
  if (popup)
    popup->open = false;

  if (cheese && cheese->overlay_active)
    cheese->overlay_active->blocks = false;
}

b32 cheese_popup_dismissed(cheese_t *cheese, cheese_popup_t *popup,
                           cheese_rect_t bounds) {
  if (!cheese || !popup || !popup->open)
    return false;

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);
  b32 inside = mx >= (f32)bounds.x && mx <= (f32)(bounds.x + bounds.w) &&
               my >= (f32)bounds.y && my <= (f32)(bounds.y + bounds.h);
  b32 clicked =
      (cheese->mouse_buttons & ~cheese->mouse_prev_buttons) & CHEESE_MOUSE_LEFT;
  b32 opened_now = popup->opened_frame == cheese->frame_count;

  b32 dismiss = cheese_key_pressed(cheese, CHEESE_KEY_ESCAPE) ||
                (clicked && !inside && !opened_now);

  if (dismiss)
    cheese_popup_dismiss(cheese, popup);

  return dismiss;
}

void cheese_overlay_flush(cheese_t *cheese) {
  if (!cheese)
    return;

  cheese->modal_active = false;
  cheese->modal_rect = (cheese_rect_t){0};
  cheese->modal_node_begin = 0;
  cheese->modal_node_end = 0;
  cheese->overlay_active = null;

  if (!cheese->overlays) {
    cheese->prev_overlay_rect = (cheese_rect_t){0};
    return;
  }

  f32 muted_x = cheese->mouse_x;
  f32 muted_y = cheese->mouse_y;
  cheese->mouse_x = cheese->raw_mouse_x;
  cheese->mouse_y = cheese->raw_mouse_y;

  for (u64 i = 0; i < da_len(cheese->overlays); i++) {
    cheese_overlay_entry_t *entry = &cheese->overlays[i];

    if (entry->modal) {
      cheese->modal_active = true;
      cheese->modal_rect = entry->panel;
      cheese->modal_node_begin =
          cheese->semantics_nodes ? da_len(cheese->semantics_nodes) : 0;
      cheese->modal_node_end = cheese->modal_node_begin;
    }

    cheese_push_transform(cheese, entry->transform);

    b32 clip = cheese->renderer && cheese->renderer->push_clip != null;
    if (clip)
      cheese_push_clip(cheese, entry->x, entry->y, entry->w, entry->h);

    cheese_layout_t child = cheese_layout_box(
        cheese_current_layout(cheese), entry->x, entry->y, entry->w, entry->h);
    cheese_push_layout(cheese, child);

    cheese->overlay_active = entry;
    entry->draw(cheese, entry->userdata);
    cheese->overlay_active = null;

    if (entry->modal)
      cheese->modal_node_end = cheese->semantics_nodes
                                   ? da_len(cheese->semantics_nodes)
                                   : cheese->modal_node_begin;

    cheese_pop_layout(cheese);
    if (clip)
      cheese_pop_clip(cheese);

    cheese_pop_transform(cheese);
  }

  cheese_rect_t blocked = {0};
  for (u64 i = 0; i < da_len(cheese->overlays); i++) {
    cheese_overlay_entry_t *entry = &cheese->overlays[i];
    if (entry->blocks)
      blocked = cheese_rect_union(blocked, entry->block_rect);
  }

  cheese->prev_overlay_rect = blocked;

  cheese->mouse_x = muted_x;
  cheese->mouse_y = muted_y;
}
