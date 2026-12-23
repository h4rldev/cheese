/***********************************/

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <bread/event.h>
#include <bread/input.h>
#include <bread/types.h>
#include <bread/window.h>

#include <cheese.h>

#include <renderers/gles3.h>

#include "apps/app.h"

/***********************************/

typedef struct {
  bread_window_t *window;
  arena_t *arena;
  arena_t *frame_arena;
  cheese_renderer_t renderer;
  cheese_t cheese;
  cheese_font_t *font;
  const example_app_t *app;
  void *app_state;

  f32 mouse_x, mouse_y;
  u32 mouse_buttons;
  f32 scroll_h, scroll_v;
  u32 key_mods;
  u32 key_event_count;
  cheese_key_event_t key_events[CHEESE_MAX_KEY_EVENTS];

  char preedit[256];
  u32 preedit_len;
  u32 preedit_cursor_begin;
  u32 preedit_cursor_end;

  char commit[1024];
  u32 commit_len;

  u32 delete_before, delete_after;

  b32 ime_active;
  cheese_rect_t ime_rect;
  b32 ime_applied_active;
  cheese_rect_t ime_applied_rect;

  cstr surrounding[4001];
  u32 surrounding_cursor, surrounding_anchor;
  u64 surrounding_hash;
  b32 surrounding_dirty;

  u32 render_w, render_h;
  f32 last_scale;
} app_state_t;

//
//
//

static u32 cheese_mods(bread_window_t *window) {
  u32 mods = bread_input_get_mods(window);
  u32 out = 0;

  if (mods & BREAD_MOD_SHIFT)
    out |= CHEESE_MOD_SHIFT;
  if (mods & BREAD_MOD_CTRL)
    out |= CHEESE_MOD_CTRL;
  if (mods & BREAD_MOD_META)
    out |= CHEESE_MOD_ALT;
  if (mods & BREAD_MOD_SUPER)
    out |= CHEESE_MOD_SUPER;

  return out;
}

//
//
//

static cheese_key_t cheese_key_from_bread(bread_key_t key) {
  if (key >= BREAD_KEY_A && key <= BREAD_KEY_Z)
    return (cheese_key_t)(CHEESE_KEY_A + (key - BREAD_KEY_A));

  if (key >= BREAD_KEY_0 && key <= BREAD_KEY_9)
    return (cheese_key_t)(CHEESE_KEY_0 + (key - BREAD_KEY_0));

  switch (key) {
  case BREAD_KEY_TAB:
    return CHEESE_KEY_TAB;
  case BREAD_KEY_ENTER:
  case BREAD_KEY_KP_ENTER:
    return CHEESE_KEY_ENTER;
  case BREAD_KEY_SPACE:
    return CHEESE_KEY_SPACE;
  case BREAD_KEY_ESCAPE:
    return CHEESE_KEY_ESCAPE;
  case BREAD_KEY_BACKSPACE:
    return CHEESE_KEY_BACKSPACE;
  case BREAD_KEY_DELETE:
    return CHEESE_KEY_DELETE;
  case BREAD_KEY_LEFT:
    return CHEESE_KEY_LEFT;
  case BREAD_KEY_RIGHT:
    return CHEESE_KEY_RIGHT;
  case BREAD_KEY_UP:
    return CHEESE_KEY_UP;
  case BREAD_KEY_DOWN:
    return CHEESE_KEY_DOWN;
  case BREAD_KEY_HOME:
    return CHEESE_KEY_HOME;
  case BREAD_KEY_END:
    return CHEESE_KEY_END;
  case BREAD_KEY_PAGE_UP:
    return CHEESE_KEY_PAGE_UP;
  case BREAD_KEY_PAGE_DOWN:
    return CHEESE_KEY_PAGE_DOWN;
  default:
    return CHEESE_KEY_UNKNOWN;
  }
}

//
//
//

static void push_key_event(app_state_t *state, cheese_key_t key, u32 codepoint,
                           u32 mods, b32 repeat) {
  if (state->key_event_count >= CHEESE_MAX_KEY_EVENTS)
    return;

  state->key_events[state->key_event_count++] =
      (cheese_key_event_t){key, codepoint, mods, repeat};
}

//
//
//

static u32 map_preedit(const cstr *src, u32 len, u32 cursor_begin,
                       u32 cursor_end, char *out, u32 cap, u32 *out_begin,
                       u32 *out_end) {
  u32 oi = 0;
  u32 ob = 0;
  u32 oe = 0;
  b32 ob_set = false;
  b32 oe_set = false;

  for (u32 i = 0; i < len;) {
    u8 c = (u8)src[i];
    u32 n = 1;
    u32 cp = c;

    if ((c & 0xE0) == 0xC0 && i + 1 < len) {
      n = 2;
      cp = ((u32)(c & 0x1F) << 6) | ((u8)src[i + 1] & 0x3F);
    } else if ((c & 0xF0) == 0xE0 && i + 2 < len) {
      n = 3;
      cp = ((u32)(c & 0x0F) << 12) | ((u32)((u8)src[i + 1] & 0x3F) << 6) |
           ((u8)src[i + 2] & 0x3F);
    } else if ((c & 0xF8) == 0xF0 && i + 3 < len) {
      n = 4;
      cp = ((u32)(c & 0x07) << 18) | ((u32)((u8)src[i + 1] & 0x3F) << 12) |
           ((u32)((u8)src[i + 2] & 0x3F) << 6) | ((u8)src[i + 3] & 0x3F);
    }

    if (!ob_set && i >= cursor_begin) {
      ob = oi;
      ob_set = true;
    }
    if (!oe_set && i >= cursor_end) {
      oe = oi;
      oe_set = true;
    }

    if (cp >= 0xFF01 && cp <= 0xFF5E)
      cp -= 0xFEE0;

    char enc[4];
    u32 en = cheese_utf8_encode(cp, enc);

    if (oi + en > cap)
      break;

    memcpy(out + oi, enc, en);
    oi += en;
    i += n;
  }

  if (!ob_set)
    ob = oi;
  if (!oe_set)
    oe = oi;

  *out_begin = ob;
  *out_end = oe;

  return oi;
}

//
//
//

static void event_callback(bread_event_t *event, void *userdata) {
  app_state_t *state = (app_state_t *)userdata;

  switch (event->type) {
  case BREAD_EVENT_KEY_PRESS: {
    bread_key_t bk = event->data.key.key;
    state->key_mods = cheese_mods(state->window);

    b32 repeat = event->data.key.repeat;

    cheese_key_t ck = cheese_key_from_bread(bk);
    u32 cp = bread_event_key_to_unicode(state->window, event);

    if (state->preedit_len > 0)
      break;

    if (ck == CHEESE_KEY_SPACE)
      push_key_event(state, ck, ' ', state->key_mods, repeat);
    else if (ck != CHEESE_KEY_UNKNOWN)
      push_key_event(state, ck, 0, state->key_mods, repeat);

    if (cp && cp != ' ' && cp >= 32 && cp != 127)
      push_key_event(state, CHEESE_KEY_UNKNOWN, cp, state->key_mods, repeat);
  } break;

  case BREAD_EVENT_KEY_RELEASE:
    state->key_mods = cheese_mods(state->window);
    break;

  case BREAD_EVENT_MOUSE_MOVE:
    state->mouse_x = event->data.mouse_move.x;
    state->mouse_y = event->data.mouse_move.y;
    break;

  case BREAD_EVENT_MOUSE_PRESS: {
    if (state->ime_applied_active && state->preedit_len > 0) {
      bread_window_text_input_disable(state->window);
      state->preedit_len = 0;
      state->preedit_cursor_begin = 0;
      state->preedit_cursor_end = 0;
      state->preedit[0] = '\0';
      state->ime_applied_active = false;
    }

    u32 mask = 0;

    switch (event->data.mouse_button.button) {
    case BREAD_MOUSE_BUTTON_LEFT:
      mask = CHEESE_MOUSE_LEFT;
      break;
    case BREAD_MOUSE_BUTTON_RIGHT:
      mask = CHEESE_MOUSE_RIGHT;
      break;
    case BREAD_MOUSE_BUTTON_MIDDLE:
      mask = CHEESE_MOUSE_MIDDLE;
      break;
    default:
      break;
    }

    state->mouse_buttons |= mask;
  } break;

  case BREAD_EVENT_MOUSE_RELEASE: {
    u32 mask = 0;

    switch (event->data.mouse_button.button) {
    case BREAD_MOUSE_BUTTON_LEFT:
      mask = CHEESE_MOUSE_LEFT;
      break;
    case BREAD_MOUSE_BUTTON_RIGHT:
      mask = CHEESE_MOUSE_RIGHT;
      break;
    case BREAD_MOUSE_BUTTON_MIDDLE:
      mask = CHEESE_MOUSE_MIDDLE;
      break;
    default:
      break;
    }

    state->mouse_buttons &= ~mask;
  } break;

  case BREAD_EVENT_MOUSE_SCROLL:
    state->scroll_h += event->data.mouse_scroll.dx;
    state->scroll_v += event->data.mouse_scroll.dy;
    break;

  case BREAD_EVENT_WINDOW_RESIZE:
    cheese_request_frame(&state->cheese);
    break;

  case BREAD_EVENT_TEXT_PREEDIT: {
    const cstr *text = event->data.text_preedit.text;

    u32 len = text ? (u32)strlen(text) : 0;
    u32 begin = event->data.text_preedit.cursor_begin < len
                    ? event->data.text_preedit.cursor_begin
                    : len;
    u32 end = event->data.text_preedit.cursor_end < len
                  ? event->data.text_preedit.cursor_end
                  : len;

    if (begin > end)
      begin = end;

    u32 mapped_begin = 0;
    u32 mapped_end = 0;
    u32 mapped_len =
        map_preedit(text ? text : "", len, begin, end, state->preedit,
                    sizeof state->preedit - 1, &mapped_begin, &mapped_end);

    state->preedit[mapped_len] = '\0';
    state->preedit_len = mapped_len;
    state->preedit_cursor_begin = mapped_begin;
    state->preedit_cursor_end = mapped_end;

    cheese_request_frame(&state->cheese);
  } break;

  case BREAD_EVENT_TEXT_COMMIT: {
    const cstr *text = event->data.text_commit.text;

    u32 len = text ? (u32)strlen(text) : 0;

    if (len >= sizeof state->commit)
      len = sizeof state->commit - 1;

    if (len)
      memcpy(state->commit, text, len);

    state->commit[len] = '\0';
    state->commit_len = len;
    state->preedit_len = 0;
    state->preedit_cursor_begin = 0;
    state->preedit_cursor_end = 0;
    state->preedit[0] = '\0';

    cheese_request_frame(&state->cheese);
  } break;

  case BREAD_EVENT_TEXT_DELETE:
    state->delete_before = event->data.text_delete.before_length;
    state->delete_after = event->data.text_delete.after_length;

    cheese_request_frame(&state->cheese);
    break;

  default:
    break;
  }
}

//
//
//

static cheese_input_t build_input(app_state_t *state, u32 width, u32 height,
                                  f32 content_scale) {
  cheese_input_t input = {
      .mouse_x = state->mouse_x,
      .mouse_y = state->mouse_y,
      .mouse_buttons = state->mouse_buttons,
      .scroll_x = state->scroll_h,
      .scroll_y = state->scroll_v,
      .window_w = (f32)width,
      .window_h = (f32)height,
      .content_scale = content_scale,
      .key_mods = state->key_mods,
      .preedit = state->preedit,
      .preedit_len = state->preedit_len,
      .preedit_cursor_begin = state->preedit_cursor_begin,
      .preedit_cursor_end = state->preedit_cursor_end,
      .commit = state->commit,
      .commit_len = state->commit_len,
      .delete_before = state->delete_before,
      .delete_after = state->delete_after,
  };

  for (u32 i = 0; i < state->key_event_count; i++)
    input.key_events[i] = state->key_events[i];

  input.key_event_count = state->key_event_count;

  return input;
}

//
//
//

static const cstr *clipboard_get_cb(void *userdata) {
  app_state_t *state = (app_state_t *)userdata;
  return bread_clipboard_get(state->window);
}

//
//
//

static void clipboard_set_cb(void *userdata, const cstr *text) {
  app_state_t *state = (app_state_t *)userdata;
  bread_clipboard_set(state->window, text);
}

//
//
//

static void cursor_callback(void *userdata, cheese_cursor_t cursor) {
  app_state_t *state = (app_state_t *)userdata;
  bread_set_cursor(state->window, (bread_cursor_type_t)cursor);
}

//
//
//

static void sync_ime(app_state_t *state) {
  state->ime_active = cheese_ime_active(&state->cheese);
  state->ime_rect = cheese_ime_rect(&state->cheese);

  state->surrounding[0] = '\0';

  u32 edit_len = 0;
  u32 edit_cursor = 0;
  u32 edit_anchor = 0;
  const cstr *edit_text = cheese_edit_active(&state->cheese)
                              ? cheese_edit_text(&state->cheese, &edit_len,
                                                 &edit_cursor, &edit_anchor)
                              : null;

  if (edit_text) {
    u32 n = edit_len;
    if (n > 4000)
      n = 4000;

    if (n > 0)
      memcpy(state->surrounding, edit_text, n);

    state->surrounding[n] = '\0';
    state->surrounding_cursor = edit_cursor < n ? edit_cursor : n;
    state->surrounding_anchor = edit_anchor < n ? edit_anchor : n;

    u64 hash = 1469598103934665603ull;
    for (u32 i = 0; i < n; i++)
      hash = (hash ^ (u8)state->surrounding[i]) * 1099511628211ull;

    hash = (hash ^ state->surrounding_cursor) * 1099511628211ull;
    hash = (hash ^ state->surrounding_anchor) * 1099511628211ull;

    if (hash != state->surrounding_hash) {
      state->surrounding_hash = hash;
      state->surrounding_dirty = true;
    }
  } else
    state->surrounding_hash = 0;

  if (state->ime_active) {
    b32 changed = !state->ime_applied_active ||
                  state->ime_rect.x != state->ime_applied_rect.x ||
                  state->ime_rect.y != state->ime_applied_rect.y ||
                  state->ime_rect.w != state->ime_applied_rect.w ||
                  state->ime_rect.h != state->ime_applied_rect.h;

    if (changed) {
      bread_window_text_input_enable(state->window, state->ime_rect.x,
                                     state->ime_rect.y, state->ime_rect.w,
                                     state->ime_rect.h);

      if (!state->ime_applied_active)
        state->surrounding_dirty = true;

      state->ime_applied_active = true;
      state->ime_applied_rect = state->ime_rect;
    }

    if (state->surrounding_dirty) {
      bread_window_text_input_set_surrounding(state->window, state->surrounding,
                                              state->surrounding_cursor,
                                              state->surrounding_anchor);
      state->surrounding_dirty = false;
    }
  } else if (state->ime_applied_active) {
    bread_window_text_input_disable(state->window);
    state->ime_applied_active = false;
  }
}

//
//
//

int main(int argc, char **argv) {
  arena_t *perm_arena = arena_new(GiB(1), MiB(1));
  arena_t *frame_arena = arena_new(GiB(1), MiB(1));
  arena_t *font_arena = arena_new(GiB(1), MiB(1));

  bread_window_t window = {
      .width = 800,
      .height = 600,
      .arena = perm_arena,
  };

  bread_window_set_class(&window, "cheese");
  bread_set_process_name("cheese");
  bread_window_init(&window);
  bread_window_set_title(&window, "cheese + GLES3");
  bread_window_set_min_size(&window, 400, 300);

  f32 scale = bread_window_get_scale(&window);
  u32 phys_w = (u32)((f32)window.width * scale + 0.5f);
  u32 phys_h = (u32)((f32)window.height * scale + 0.5f);
  if (phys_w == 0)
    phys_w = 1;
  if (phys_h == 0)
    phys_h = 1;

  bread_surface_t surface = bread_window_get_surface(&window);
  cheese_gles3_surface_t gles_surface = {
      .backend = bread_get_backend_type() == BREAD_BACKEND_X11
                     ? CHEESE_GLES3_BACKEND_X11
                     : CHEESE_GLES3_BACKEND_WAYLAND,
      .display = surface.display,
      .window = surface.handle,
      .width = phys_w,
      .height = phys_h,
  };

  cheese_renderer_t renderer =
      cheese_create_gles3_renderer(gles_surface, perm_arena);
  if (!renderer.draw_rect || !renderer.draw_texture || !renderer.draw_line ||
      !renderer.draw_arc || !renderer.draw_text || !renderer.push_clip ||
      !renderer.pop_clip || !renderer.create_texture ||
      !renderer.delete_texture) {
    cheese_log_error("Failed to create the GLES3 renderer");

    bread_window_destroy(&window);
    arena_free(font_arena);
    arena_free(frame_arena);
    arena_free(perm_arena);
    return 1;
  }

  cheese_gles3_set_clear_color(&renderer, 0xFF181825);

  if (!cheese_font_system_init()) {
    cheese_log_error("Failed to initialize font system");

    cheese_destroy_gles3_renderer(&renderer);
    bread_window_destroy(&window);
    arena_free(font_arena);
    arena_free(frame_arena);
    arena_free(perm_arena);
    return 1;
  }

  const cstr *font_path = argc > 1 ? argv[1]
                                   : "/run/current-system/sw/share/X11/fonts/"
                                     "MapleMono-CN-Regular.ttf";
  if (access(font_path, R_OK) != 0) {
    cheese_log_error("Failed to access font path '%s'", font_path);

    cheese_font_system_destroy();
    cheese_destroy_gles3_renderer(&renderer);
    bread_window_destroy(&window);
    arena_free(font_arena);
    arena_free(frame_arena);
    arena_free(perm_arena);
    return 1;
  }

  cheese_font_t *font = cheese_load_font(
      &renderer, font_arena, string_from_cstr(font_arena, font_path), 20);
  if (!font) {
    cheese_log_error("Failed to load font with the path '%s'", font_path);

    cheese_font_system_destroy();
    cheese_destroy_gles3_renderer(&renderer);
    bread_window_destroy(&window);
    arena_free(font_arena);
    arena_free(frame_arena);
    arena_free(perm_arena);
    return 1;
  }

  cheese_t cheese = cheese_default(perm_arena);
  cheese_theme_t theme = cheese_theme_dark();
  cheese_theme_apply(&cheese, &theme);

  app_state_t state = {0};
  state.window = &window;
  state.arena = perm_arena;
  state.frame_arena = frame_arena;
  state.renderer = renderer;
  state.cheese = cheese;
  state.font = font;
  state.render_w = phys_w;
  state.render_h = phys_h;
  state.last_scale = scale;

  state.app = example_app_find(getenv("CHEESE_APP"));
  state.app_state = state.app->init(state.cheese.store, perm_arena, font);

  cheese_set_clipboard(&state.cheese, clipboard_get_cb, clipboard_set_cb,
                       &state);
  cheese_set_cursor_callback(&state.cheese, cursor_callback, &state);
  bread_window_set_event_callback(&window, event_callback, &state);

  struct timespec boot_clock;
  clock_gettime(CLOCK_MONOTONIC, &boot_clock);
  f64 last_s = (f64)boot_clock.tv_sec + (f64)boot_clock.tv_nsec / 1e9;

  while (!bread_window_should_close(&window)) {
    bread_window_poll(&window);

    scale = bread_window_get_scale(&window);
    phys_w = (u32)((f32)window.width * scale + 0.5f);
    phys_h = (u32)((f32)window.height * scale + 0.5f);
    if (phys_w == 0)
      phys_w = 1;
    if (phys_h == 0)
      phys_h = 1;

    if (state.last_scale != scale) {
      state.last_scale = scale;
      cheese_request_frame(&state.cheese);
    }

    if (state.render_w != phys_w || state.render_h != phys_h) {
      state.render_w = phys_w;
      state.render_h = phys_h;
      cheese_gles3_resize(&state.renderer, phys_w, phys_h);
      cheese_request_frame(&state.cheese);
    }

    struct timespec clock_now;
    clock_gettime(CLOCK_MONOTONIC, &clock_now);
    f64 now_s = (f64)clock_now.tv_sec + (f64)clock_now.tv_nsec / 1e9;
    f32 dt = (f32)(now_s - last_s);
    if (dt > 0.1f)
      dt = 0.1f;
    if (dt < 0.0f)
      dt = 0.0f;
    last_s = now_s;

    if (state.preedit_len > 0)
      cheese_font_prepare_text(state.font, state.preedit, state.preedit_len,
                               scale);
    if (state.commit_len > 0)
      cheese_font_prepare_text(state.font, state.commit, state.commit_len,
                               scale);

    cheese_input_t input = build_input(&state, phys_w, phys_h, scale);
    cheese_input(&state.cheese, input);

    if (cheese_needs_frame(&state.cheese)) {
      cheese_clear_frame_needed(&state.cheese);

      cheese_dispatch(&state.cheese);

      if (state.app->tick)
        state.app->tick(state.app_state, dt);

      cheese_begin(&state.cheese, frame_arena, state.font, &state.renderer,
                   input, dt);
      state.app->draw(&state.cheese, state.app_state);
      cheese_end(&state.cheese);

      sync_ime(&state);

      state.key_event_count = 0;
      state.scroll_h = 0.0f;
      state.scroll_v = 0.0f;
      state.commit_len = 0;
      state.delete_before = 0;
      state.delete_after = 0;
      arena_clear(frame_arena);
    } else {
      bread_window_wait_events(&window, 16);
    }
  }

  if (state.app->destroy)
    state.app->destroy(&state.cheese, state.app_state);

  cheese_font_destroy(font);
  cheese_font_system_destroy();
  cheese_destroy_gles3_renderer(&state.renderer);
  bread_window_destroy(&window);

  cheese_destroy(&state.cheese);
  arena_free(font_arena);
  arena_free(frame_arena);
  arena_free(perm_arena);

  return 0;
}
