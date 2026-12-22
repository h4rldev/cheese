/***********************************/

#include <math.h>

#include <htils/basictypes.h>
#include <htils/darray.h>

#include <cheese/types.h>

#include <cheese/core/input.h>
#include <cheese/core/shortcut.h>
#include <cheese/core/transform.h>

/***********************************/

static b32 cheese_role_is_focusable(cheese_role_t role) {
  switch (role) {
  case CHEESE_ROLE_BUTTON:
  case CHEESE_ROLE_CHECKBOX:
  case CHEESE_ROLE_RADIO:
  case CHEESE_ROLE_SLIDER:
  case CHEESE_ROLE_LIST_ITEM:
  case CHEESE_ROLE_MENU_ITEM:
  case CHEESE_ROLE_TAB:
  case CHEESE_ROLE_TEXT_INPUT:
    return true;
  default:
    return false;
  }
}

//
//
//

/**
 * @brief Whether a semantics node can receive keyboard focus this frame.
 *
 * @param cheese The cheese context.
 * @param index The node's position in the current tree.
 * @param node The node to test.
 *
 * @return True if focusable, enabled, and inside the active modal if any.
 */
static b32 cheese_focus_node_allowed(const cheese_t *cheese, u64 index,
                                     const cheese_semantics_node_t *node) {
  if (!node || !cheese_role_is_focusable(node->role))
    return false;

  if (node->state & CHEESE_STATE_DISABLED)
    return false;

  if (cheese->modal_active &&
      (index < cheese->modal_node_begin || index >= cheese->modal_node_end))
    return false;

  return true;
}

//
//
//

b32 cheese_key_pressed(const cheese_t *cheese, cheese_key_t key) {
  if (!cheese)
    return false;

  for (u32 i = 0; i < cheese->key_event_count; i++)
    if (cheese->key_events[i].key == key && !cheese->key_events[i].repeat)
      return true;

  return false;
}

u32 cheese_key_event_count(const cheese_t *cheese) {
  return cheese ? cheese->key_event_count : 0;
}

const cheese_key_event_t *cheese_key_event_at(const cheese_t *cheese,
                                              u32 index) {
  if (!cheese || index >= cheese->key_event_count)
    return null;

  return &cheese->key_events[index];
}

f32 cheese_window_width(const cheese_t *cheese) {
  if (!cheese || cheese->layout_stack_depth == 0)
    return 0.0f;

  return cheese->layout_stack[0].width;
}

f32 cheese_window_height(const cheese_t *cheese) {
  if (!cheese || cheese->layout_stack_depth == 0)
    return 0.0f;

  return cheese->layout_stack[0].height;
}

f32 cheese_content_scale(const cheese_t *cheese) {
  if (!cheese || cheese->content_scale <= 0.0f)
    return 1.0f;

  return cheese->content_scale;
}

f32 cheese_time(const cheese_t *cheese) { return cheese ? cheese->time : 0.0f; }

f32 cheese_delta_time(const cheese_t *cheese) {
  return cheese ? cheese->delta_time : 0.0f;
}

void cheese_mouse_position(const cheese_t *cheese, f32 *x, f32 *y) {
  if (x)
    *x = cheese ? cheese->mouse_x : 0.0f;
  if (y)
    *y = cheese ? cheese->mouse_y : 0.0f;
}

void cheese_mouse_raw_position(const cheese_t *cheese, f32 *x, f32 *y) {
  if (x)
    *x = cheese ? cheese->raw_mouse_x : 0.0f;
  if (y)
    *y = cheese ? cheese->raw_mouse_y : 0.0f;
}

u32 cheese_mouse_buttons(const cheese_t *cheese) {
  return cheese ? cheese->mouse_buttons : 0;
}

u32 cheese_mouse_pressed_buttons(const cheese_t *cheese) {
  return cheese ? cheese->mouse_buttons & ~cheese->mouse_prev_buttons : 0;
}

u32 cheese_mouse_released_buttons(const cheese_t *cheese) {
  return cheese ? cheese->mouse_prev_buttons & ~cheese->mouse_buttons : 0;
}

b32 cheese_mouse_down(const cheese_t *cheese, u32 button) {
  return cheese && (cheese->mouse_buttons & button) != 0;
}

b32 cheese_mouse_pressed(const cheese_t *cheese, u32 button) {
  return cheese &&
         (cheese->mouse_buttons & ~cheese->mouse_prev_buttons & button) != 0;
}

b32 cheese_mouse_released(const cheese_t *cheese, u32 button) {
  return cheese &&
         (cheese->mouse_prev_buttons & ~cheese->mouse_buttons & button) != 0;
}

u32 cheese_key_mods(const cheese_t *cheese) {
  return cheese ? cheese->key_mods : 0;
}

u64 cheese_focus_id(const cheese_t *cheese) {
  return cheese ? cheese->focus_id : 0;
}

u64 cheese_edit_id(const cheese_t *cheese) {
  return cheese ? cheese->edit_id : 0;
}

void cheese_focus_request(cheese_t *cheese, u64 id) {
  if (cheese)
    cheese->focus_id = id;
}

void cheese_focus_clear(cheese_t *cheese) {
  if (!cheese)
    return;

  cheese->focus_id = 0;
  cheese->edit_id = 0;
}

void cheese_edit_request(cheese_t *cheese, u64 id) {
  if (cheese)
    cheese->edit_id = id;
}

void cheese_edit_end(cheese_t *cheese) {
  if (cheese)
    cheese->edit_id = 0;
}

b32 cheese_edit_active(const cheese_t *cheese) {
  return cheese ? cheese->edit_active : false;
}

const cstr *cheese_edit_text(const cheese_t *cheese, u32 *len, u32 *cursor,
                             u32 *anchor) {
  if (!cheese || !cheese->edit_active || !cheese->edit_text) {
    if (len)
      *len = 0;
    if (cursor)
      *cursor = 0;
    if (anchor)
      *anchor = 0;
    return null;
  }

  if (len)
    *len = cheese->edit_text_len;
  if (cursor)
    *cursor = cheese->edit_cursor;
  if (anchor)
    *anchor = cheese->edit_anchor;
  return cheese->edit_text;
}

void cheese_focus_move(cheese_t *cheese, i32 dir) {
  if (!cheese || !cheese->semantics_nodes)
    return;

  i64 count = (i64)da_len(cheese->semantics_nodes);
  i64 current = -1;
  i64 first = -1;
  i64 last = -1;
  i64 next = -1;
  i64 prev = -1;
  i64 prev_seen = -1;

  for (i64 i = 0; i < count; i++) {
    if (!cheese_focus_node_allowed(cheese, (u64)i, &cheese->semantics_nodes[i]))
      continue;

    if (first < 0)
      first = i;

    if (cheese->semantics_nodes[i].id == cheese->focus_id) {
      current = i;
      prev = prev_seen;
    }

    if (current >= 0 && i > current && next < 0)
      next = i;

    prev_seen = i;
    last = i;
  }

  i64 chosen;
  if (current < 0)
    chosen = (dir >= 0) ? first : last;
  else if (dir >= 0)
    chosen = (next >= 0) ? next : first;
  else
    chosen = (prev >= 0) ? prev : last;

  cheese->focus_id = (chosen >= 0) ? cheese->semantics_nodes[chosen].id : 0;
}

void cheese_focus_move_dir(cheese_t *cheese, cheese_focus_dir_t dir) {
  if (!cheese || !cheese->semantics_nodes)
    return;

  u64 count = da_len(cheese->semantics_nodes);
  i64 current = -1;

  for (u64 i = 0; i < count; i++) {
    cheese_semantics_node_t *n = &cheese->semantics_nodes[i];
    if (n->id == cheese->focus_id && cheese_focus_node_allowed(cheese, i, n)) {
      current = (i64)i;
      break;
    }
  }

  if (current < 0) {
    for (u64 i = 0; i < count; i++)
      if (cheese_focus_node_allowed(cheese, i, &cheese->semantics_nodes[i])) {
        cheese->focus_id = cheese->semantics_nodes[i].id;
        return;
      }

    return;
  }

  cheese_rect_t cur = cheese->semantics_nodes[current].bounds;
  f32 cx = (f32)cur.x + (f32)cur.w * 0.5f;
  f32 cy = (f32)cur.y + (f32)cur.h * 0.5f;

  i64 best = -1;
  f32 best_score = 0.0f;

  for (u64 i = 0; i < count; i++) {
    if ((i64)i == current)
      continue;

    cheese_semantics_node_t *n = &cheese->semantics_nodes[i];
    if (!cheese_focus_node_allowed(cheese, i, n))
      continue;

    f32 nx = (f32)n->bounds.x + (f32)n->bounds.w * 0.5f;
    f32 ny = (f32)n->bounds.y + (f32)n->bounds.h * 0.5f;
    f32 dx = nx - cx;
    f32 dy = ny - cy;
    f32 primary, cross;

    switch (dir) {
    case CHEESE_FOCUS_LEFT:
      if (dx >= -0.5f)
        continue;
      primary = -dx;
      cross = fabsf(dy);
      break;
    case CHEESE_FOCUS_RIGHT:
      if (dx <= 0.5f)
        continue;
      primary = dx;
      cross = fabsf(dy);
      break;
    case CHEESE_FOCUS_UP:
      if (dy >= -0.5f)
        continue;
      primary = -dy;
      cross = fabsf(dx);
      break;
    case CHEESE_FOCUS_DOWN:
    default:
      if (dy <= 0.5f)
        continue;
      primary = dy;
      cross = fabsf(dx);
      break;
    }

    f32 score = primary + cross * 2.0f;
    if (best < 0 || score < best_score) {
      best = (i64)i;
      best_score = score;
    }
  }

  if (best >= 0)
    cheese->focus_id = cheese->semantics_nodes[best].id;
}

void cheese_set_arrow_nav(cheese_t *cheese, b32 enabled) {
  if (cheese)
    cheese->arrow_nav = enabled;
}

void cheese_focus_arrows(cheese_t *cheese) {
  if (!cheese || !cheese->arrow_nav || cheese->edit_id)
    return;

  if (!cheese_shortcut_claimed_key(cheese, CHEESE_KEY_LEFT) &&
      cheese_key_pressed(cheese, CHEESE_KEY_LEFT))
    cheese_focus_move_dir(cheese, CHEESE_FOCUS_LEFT);
  else if (!cheese_shortcut_claimed_key(cheese, CHEESE_KEY_RIGHT) &&
           cheese_key_pressed(cheese, CHEESE_KEY_RIGHT))
    cheese_focus_move_dir(cheese, CHEESE_FOCUS_RIGHT);
  else if (!cheese_shortcut_claimed_key(cheese, CHEESE_KEY_UP) &&
           cheese_key_pressed(cheese, CHEESE_KEY_UP))
    cheese_focus_move_dir(cheese, CHEESE_FOCUS_UP);
  else if (!cheese_shortcut_claimed_key(cheese, CHEESE_KEY_DOWN) &&
           cheese_key_pressed(cheese, CHEESE_KEY_DOWN))
    cheese_focus_move_dir(cheese, CHEESE_FOCUS_DOWN);
}

void cheese_capture(cheese_t *cheese, u64 id) {
  if (!cheese)
    return;

  cheese->active_id = id;
  cheese_mouse_local(cheese, &cheese->press_x, &cheese->press_y);
}

b32 cheese_captured(const cheese_t *cheese, u64 id) {
  return cheese && id != 0 && cheese->active_id == id;
}
