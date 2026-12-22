/***********************************/

#include <math.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/overlay.h>
#include <cheese/core/selection.h>
#include <cheese/core/semantics.h>
#include <cheese/core/shortcut.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/prop.h>
#include <cheese/style/theme.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>

/***********************************/

static void cheese_edit_prune(cheese_t *cheese) {
  if (!cheese)
    return;

  u32 pressed =
      (cheese->mouse_buttons & ~cheese->mouse_prev_buttons) & CHEESE_MOUSE_LEFT;
  if (!pressed)
    return;

  if (!cheese->focus_id) {
    cheese->edit_id = 0;
    return;
  }

  cheese_semantics_node_t *node = null;
  for (u64 i = 0; i < cheese_semantics_count(cheese); i++) {
    cheese_semantics_node_t *n = cheese_semantics_at(cheese, i);
    if (n->id == cheese->focus_id) {
      node = n;
      break;
    }
  }

  b32 inside = false;
  if (node) {
    cheese_rect_t b = node->bounds;
    inside =
        cheese->mouse_x >= (f32)b.x && cheese->mouse_x <= (f32)b.x + (f32)b.w &&
        cheese->mouse_y >= (f32)b.y && cheese->mouse_y <= (f32)b.y + (f32)b.h;
  }

  if (!inside) {
    cheese->edit_id = 0;
    cheese->focus_id = 0;
  }
}

//
//
//

/**
 * @brief Hashes the IME text carried by an input frame.
 *
 * @details The pre-edit and commit pointers are only valid for the frame they
 * arrive in, so the content is fingerprinted rather than retained. Comparing
 * the hash lets an IME update of the same length (a swapped kana, a rewritten
 * candidate) request a frame on its own.
 *
 * @param input The input frame.
 *
 * @pre @p input must be valid.
 *
 * @return An FNV-1a hash over the pre-edit and commit bytes.
 */
static u64 cheese_input_ime_hash(const cheese_input_t *input) {
  u64 hash = 0xCBF29CE484222325ull;

  if (input->preedit) {
    for (u32 i = 0; i < input->preedit_len; i++) {
      hash = (hash ^ (u8)input->preedit[i]) * 0x100000001B3ull;
    }
  }

  if (input->commit) {
    for (u32 i = 0; i < input->commit_len; i++) {
      hash = (hash ^ (u8)input->commit[i]) * 0x100000001B3ull;
    }
  }

  return hash;
}

//
//
//

/**
 * @brief Compare two frames' key-event payloads.
 *
 * @param a The newer input frame.
 * @param b The previous input frame.
 *
 * @return True when counts and the clamped event payloads match.
 */
static b32 cheese_input_keys_equal(const cheese_input_t *a,
                                   const cheese_input_t *b) {
  if (a->key_event_count != b->key_event_count)
    return false;

  u32 count = htils_min(a->key_event_count, (u32)CHEESE_MAX_KEY_EVENTS);
  for (u32 i = 0; i < count; i++) {
    const cheese_key_event_t *ea = &a->key_events[i];
    const cheese_key_event_t *eb = &b->key_events[i];
    if (ea->key != eb->key || ea->codepoint != eb->codepoint ||
        ea->mods != eb->mods || ea->repeat != eb->repeat)
      return false;
  }

  return true;
}

//
//
//

cheese_t cheese_default(arena_t *persistent) {
  cheese_t cheese = {0};
  cheese.scope_stack[0] = (cheese_style_scope_t){cheese_style_new(), null};
  cheese.scope_depth = 1;
  cheese.arena = persistent;
  cheese_style_prop_register_core(&cheese);
  cheese.store = cheese_state_store_new(persistent);
  cheese.arrow_nav = true;
  cheese.cursor_last = -1;
  cheese.transform = cheese_transform_identity();
  cheese.transform_depth = 0;

  return cheese;
}

void cheese_destroy(cheese_t *cheese) {
  if (!cheese)
    return;

  if (cheese->store) {
    cheese_state_store_destroy(cheese->store);
    cheese->store = null;
  }

  if (cheese->theme_arena) {
    arena_free(cheese->theme_arena);
    cheese->theme_arena = null;
    cheese->theme_class_styles = null;
    cheese->theme_built = false;
  }
}

void cheese_set_cursor_callback(cheese_t *cheese, cheese_cursor_callback_t cb,
                                void *userdata) {
  if (!cheese)
    return;

  cheese->cursor_callback = cb;
  cheese->cursor_callback_userdata = userdata;
}

void cheese_set_clipboard(cheese_t *cheese, cheese_clipboard_get_fn get,
                          cheese_clipboard_set_fn set, void *userdata) {
  if (!cheese)
    return;

  cheese->clipboard_get = get;
  cheese->clipboard_set = set;
  cheese->clipboard_userdata = userdata;
}

void cheese_cursor_request(cheese_t *cheese, cheese_cursor_t cursor) {
  if (!cheese || cursor < CHEESE_CURSOR_DEFAULT || cursor >= CHEESE_CURSOR_MAX)
    return;

  cheese->cursor_request = cursor;
  cheese->cursor_requested = true;
}

cheese_cursor_t cheese_cursor_current(const cheese_t *cheese) {
  if (!cheese || cheese->cursor_last < 0)
    return CHEESE_CURSOR_DEFAULT;

  return (cheese_cursor_t)cheese->cursor_last;
}

void cheese_ime_request(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h) {
  if (!cheese)
    return;

  cheese->ime_active = true;
  cheese->ime_rect = cheese_rect_from_f32(cheese_rect_f(x, y, w, h));
}

b32 cheese_ime_active(const cheese_t *cheese) {
  return cheese && cheese->ime_active;
}

cheese_rect_t cheese_ime_rect(const cheese_t *cheese) {
  if (!cheese)
    return (cheese_rect_t){0, 0, 0, 0};

  return cheese->ime_rect;
}

void cheese_input(cheese_t *cheese, cheese_input_t input) {
  if (!cheese)
    return;

  u64 ime_hash = cheese_input_ime_hash(&input);
  b32 changed =
      !cheese->input_seen || ime_hash != cheese->input_ime_hash ||
      input.mouse_buttons != cheese->last_input.mouse_buttons ||
      input.key_mods != cheese->last_input.key_mods ||
      !cheese_input_keys_equal(&input, &cheese->last_input) ||
      input.window_h != cheese->last_input.window_h ||
      input.window_w != cheese->last_input.window_w ||
      input.content_scale != cheese->last_input.content_scale ||
      input.preedit_len != cheese->last_input.preedit_len ||
      input.commit_len != cheese->last_input.commit_len ||
      input.delete_before != cheese->last_input.delete_before ||
      input.delete_after != cheese->last_input.delete_after ||
      input.preedit_cursor_begin != cheese->last_input.preedit_cursor_begin ||
      input.preedit_cursor_end != cheese->last_input.preedit_cursor_end ||
      fabsf(input.mouse_x - cheese->last_input.mouse_x) > 0.5f ||
      fabsf(input.mouse_y - cheese->last_input.mouse_y) > 0.5f ||
      fabsf(input.scroll_x - cheese->last_input.scroll_x) > 0.001f ||
      fabsf(input.scroll_y - cheese->last_input.scroll_y) > 0.001f;

  cheese->last_input = input;
  cheese->input_ime_hash = ime_hash;
  cheese->input_seen = true;

  if (changed)
    cheese->input_frame_needed = true;
}

void cheese_begin(cheese_t *cheese, arena_t *frame_arena, cheese_font_t *font,
                  cheese_renderer_t *renderer, cheese_input_t input,
                  f32 delta_time) {
  cheese->renderer = renderer;
  cheese->frame_arena = frame_arena;
  cheese->content_scale =
      input.content_scale > 0.0f ? input.content_scale : 1.0f;

  cheese->transform = cheese_transform_identity();
  cheese->transform_depth = 0;
  if (renderer && renderer->set_transform)
    renderer->set_transform(renderer->userdata, cheese_transform_identity());

  cheese->preedit = null;
  cheese->preedit_len = 0;
  cheese->preedit_cursor_begin = 0;
  cheese->preedit_cursor_end = 0;

  cheese->commit = null;
  cheese->commit_len = 0;

  if (input.preedit && input.preedit_len > 0) {
    cstr *copy = arena_alloc(frame_arena, cstr, (input.preedit_len + 1));
    u32 end = input.preedit_cursor_end < input.preedit_len
                  ? input.preedit_cursor_end
                  : input.preedit_len;
    u32 begin =
        input.preedit_cursor_begin < end ? input.preedit_cursor_begin : end;

    memcpy(copy, input.preedit, input.preedit_len);
    copy[input.preedit_len] = '\0';

    cheese->preedit = copy;
    cheese->preedit_len = input.preedit_len;
    cheese->preedit_cursor_begin = begin;
    cheese->preedit_cursor_end = end;
  }

  if (input.commit && input.commit_len > 0) {
    cstr *copy = arena_alloc(frame_arena, cstr, (input.commit_len + 1));

    memcpy(copy, input.commit, input.commit_len);

    copy[input.commit_len] = '\0';
    cheese->commit = copy;
    cheese->commit_len = input.commit_len;
  }

  cheese->delete_before = input.delete_before;
  cheese->delete_after = input.delete_after;

  cheese->edit_active = false;
  cheese->edit_text = null;
  cheese->edit_text_len = 0;
  cheese->edit_cursor = 0;
  cheese->edit_anchor = 0;

  cheese->raw_mouse_x = input.mouse_x;
  cheese->raw_mouse_y = input.mouse_y;

  cheese_rect_t prev = cheese->prev_overlay_rect;
  b32 over_overlay = prev.w > 0 && input.mouse_x >= prev.x &&
                     input.mouse_x <= prev.x + prev.w &&
                     input.mouse_y >= prev.y &&
                     input.mouse_y <= prev.y + prev.h;

  cheese->overlay_blocked = over_overlay;
  cheese->mouse_x = over_overlay ? -1.0e9f : input.mouse_x;
  cheese->mouse_y = over_overlay ? -1.0e9f : input.mouse_y;

  cheese->overlays = null;
  cheese->overlay_rect = (cheese_rect_t){0};
  cheese->shortcuts = null;

  cheese->text_runs = null;
  cheese->text_run_count = 0;
  cheese->text_run_cap = 0;

  cheese->scroll_x = input.scroll_x;
  cheese->scroll_y = input.scroll_y;
  cheese->mouse_prev_buttons = cheese->mouse_buttons;
  cheese->mouse_buttons = input.mouse_buttons;
  cheese->key_mods = input.key_mods;

  if (!(cheese->mouse_buttons & CHEESE_MOUSE_LEFT))
    cheese->active_id = 0;

  cheese->key_event_count =
      htils_min(input.key_event_count, (u32)CHEESE_MAX_KEY_EVENTS);
  for (u32 i = 0; i < cheese->key_event_count; i++)
    cheese->key_events[i] = input.key_events[i];

  cheese->frame_count++;
  cheese->delta_time = delta_time;
  cheese->interaction = (cheese_interaction_t){0};
  cheese->time += delta_time > 0.0f ? delta_time : 0.0f;

  cheese_state_clear_bound(cheese->store);
  cheese_semantics_begin(cheese);

  cheese->scope_stack[0] = (cheese_style_scope_t){cheese_style_new(), null};
  cheese->scope_depth = 1;
  cheese->layout_stack[0] = cheese_layout_default();
  cheese->layout_stack[0].width = input.window_w / cheese->content_scale;
  cheese->layout_stack[0].height = input.window_h / cheese->content_scale;
  cheese->layout_stack[0].origin_x = 0.0f;
  cheese->layout_stack[0].origin_y = 0.0f;
  cheese->layout_stack_depth = 1;
  cheese->scroll_stack_depth = 0;
  cheese->wheel_consumed = false;
  cheese->overscroll_x = 0.0f;
  cheese->overscroll_y = 0.0f;
  cheese->overscroll_state_x = null;
  cheese->overscroll_state_y = null;
  cheese->class_styles = null;
  cheese->style_dirty = true;

  for (u32 i = 0; i < CHEESE_ROLE_MAX; i++)
    cheese->role_set[i] = false;

  cheese_theme_frame_begin(cheese);

  cheese->cursor_requested = false;
  cheese->ime_active = false;

  renderer->flush_deferred(renderer->userdata);

  if (font && !cheese_font_active_atlas(font, null, null))
    cheese_font_rebuild_atlas(font);
}

void cheese_end(cheese_t *cheese) {
  cheese_overlay_flush(cheese);
  cheese_flush_draws(cheese);
  cheese_selection_update(cheese);

  if (cheese->modal_active) {
    b32 inside = false;
    for (u64 i = cheese->modal_node_begin; i < cheese->modal_node_end; i++) {
      cheese_semantics_node_t *node = cheese_semantics_at(cheese, i);
      if (node && node->id == cheese->focus_id) {
        inside = true;
        break;
      }
    }

    if (!inside) {
      cheese->focus_id = 0;
      cheese->edit_id = 0;
    }
  }

  if (!cheese_shortcut_claimed_key(cheese, CHEESE_KEY_TAB) &&
      cheese_key_pressed(cheese, CHEESE_KEY_TAB))
    cheese_focus_move(cheese, (cheese->key_mods & CHEESE_MOD_SHIFT) ? -1 : 1);

  cheese_focus_arrows(cheese);
  cheese_edit_prune(cheese);
  cheese_semantics_snapshot_capture(cheese);

  cheese_cursor_t desired =
      cheese->cursor_requested ? cheese->cursor_request : CHEESE_CURSOR_DEFAULT;
  if ((i32)desired != cheese->cursor_last && cheese->cursor_callback) {
    cheese->cursor_last = (i32)desired;
    cheese->cursor_callback(cheese->cursor_callback_userdata, desired);
  }

  cheese->scroll_x = 0;
  cheese->scroll_y = 0;
}
