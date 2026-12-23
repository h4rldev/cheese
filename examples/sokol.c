/***********************************/

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define SOKOL_GLES3
#include <sokol/sokol_app.h>
#include <sokol/sokol_gfx.h>
#include <sokol/sokol_glue.h>
#include <sokol/sokol_log.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

#include <renderers/sokol.h>

#include "apps/app.h"

/***********************************/

#define SOKOL_CLIPBOARD_MAX 8192

typedef struct {
  arena_t *arena;
  arena_t *frame_arena;
  arena_t *font_arena;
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

  char clipboard[SOKOL_CLIPBOARD_MAX];
  b32 font_system_ready;
  b32 initialized;
} app_state_t;

static app_state_t state;
static int saved_argc;
static char **saved_argv;

//
//
//

static u32 cheese_mods(u32 mods) {
  u32 out = 0;

  if (mods & SAPP_MODIFIER_SHIFT)
    out |= CHEESE_MOD_SHIFT;
  if (mods & SAPP_MODIFIER_CTRL)
    out |= CHEESE_MOD_CTRL;
  if (mods & SAPP_MODIFIER_ALT)
    out |= CHEESE_MOD_ALT;
  if (mods & SAPP_MODIFIER_SUPER)
    out |= CHEESE_MOD_SUPER;

  return out;
}

//
//
//

static cheese_key_t cheese_key_from_sapp(sapp_keycode key) {
  if (key >= SAPP_KEYCODE_A && key <= SAPP_KEYCODE_Z)
    return (cheese_key_t)(CHEESE_KEY_A + (key - SAPP_KEYCODE_A));

  if (key >= SAPP_KEYCODE_0 && key <= SAPP_KEYCODE_9)
    return (cheese_key_t)(CHEESE_KEY_0 + (key - SAPP_KEYCODE_0));

  switch (key) {
  case SAPP_KEYCODE_TAB:
    return CHEESE_KEY_TAB;
  case SAPP_KEYCODE_ENTER:
  case SAPP_KEYCODE_KP_ENTER:
    return CHEESE_KEY_ENTER;
  case SAPP_KEYCODE_SPACE:
    return CHEESE_KEY_SPACE;
  case SAPP_KEYCODE_ESCAPE:
    return CHEESE_KEY_ESCAPE;
  case SAPP_KEYCODE_BACKSPACE:
    return CHEESE_KEY_BACKSPACE;
  case SAPP_KEYCODE_DELETE:
    return CHEESE_KEY_DELETE;
  case SAPP_KEYCODE_LEFT:
    return CHEESE_KEY_LEFT;
  case SAPP_KEYCODE_RIGHT:
    return CHEESE_KEY_RIGHT;
  case SAPP_KEYCODE_UP:
    return CHEESE_KEY_UP;
  case SAPP_KEYCODE_DOWN:
    return CHEESE_KEY_DOWN;
  case SAPP_KEYCODE_HOME:
    return CHEESE_KEY_HOME;
  case SAPP_KEYCODE_END:
    return CHEESE_KEY_END;
  case SAPP_KEYCODE_PAGE_UP:
    return CHEESE_KEY_PAGE_UP;
  case SAPP_KEYCODE_PAGE_DOWN:
    return CHEESE_KEY_PAGE_DOWN;
  default:
    return CHEESE_KEY_UNKNOWN;
  }
}

//
//
//

static void push_key_event(app_state_t *s, cheese_key_t key, u32 codepoint,
                           u32 mods, b32 repeat) {
  if (s->key_event_count >= CHEESE_MAX_KEY_EVENTS)
    return;

  s->key_events[s->key_event_count++] =
      (cheese_key_event_t){key, codepoint, mods, repeat};
}

//
//
//

static const cstr *clipboard_get_cb(void *userdata) {
  app_state_t *s = (app_state_t *)userdata;
  const char *text = sapp_get_clipboard_string();
  if (!text)
    text = "";

  size_t len = strlen(text);
  if (len >= sizeof(s->clipboard))
    len = sizeof(s->clipboard) - 1;

  if (len > 0)
    memcpy(s->clipboard, text, len);
  s->clipboard[len] = '\0';

  return s->clipboard;
}

//
//
//

static void clipboard_set_cb(void *userdata, const cstr *text) {
  app_state_t *s = (app_state_t *)userdata;
  if (!text)
    text = "";

  size_t len = strlen(text);
  if (len >= sizeof(s->clipboard))
    len = sizeof(s->clipboard) - 1;

  if (len > 0)
    memcpy(s->clipboard, text, len);
  s->clipboard[len] = '\0';

  sapp_set_clipboard_string(s->clipboard);
}

//
//
//

static sapp_mouse_cursor sokol_cursor_for(cheese_cursor_t cursor) {
  switch (cursor) {
  case CHEESE_CURSOR_POINTER:
  case CHEESE_CURSOR_HAND:
  case CHEESE_CURSOR_GRABBING:
    return SAPP_MOUSECURSOR_POINTING_HAND;
  case CHEESE_CURSOR_TEXT:
    return SAPP_MOUSECURSOR_IBEAM;
  case CHEESE_CURSOR_MOVE:
    return SAPP_MOUSECURSOR_RESIZE_ALL;
  case CHEESE_CURSOR_RESIZE_EW:
    return SAPP_MOUSECURSOR_RESIZE_EW;
  case CHEESE_CURSOR_RESIZE_NS:
    return SAPP_MOUSECURSOR_RESIZE_NS;
  case CHEESE_CURSOR_RESIZE_NESW:
    return SAPP_MOUSECURSOR_RESIZE_NESW;
  case CHEESE_CURSOR_RESIZE_NWSE:
    return SAPP_MOUSECURSOR_RESIZE_NWSE;
  case CHEESE_CURSOR_NOT_ALLOWED:
    return SAPP_MOUSECURSOR_NOT_ALLOWED;
  default:
    return SAPP_MOUSECURSOR_DEFAULT;
  }
}

//
//
//

static void cursor_callback(void *userdata, cheese_cursor_t cursor) {
  (void)userdata;
  if (cursor < 0 || cursor >= CHEESE_CURSOR_MAX)
    return;

  sapp_set_mouse_cursor(sokol_cursor_for(cursor));
}

//
//
//

static f32 current_scale(void) {
  f32 scale = sapp_dpi_scale();
  return scale < 1.0f ? 1.0f : scale;
}

//
//
//

static cheese_input_t build_input(app_state_t *s) {
  f32 scale = current_scale();
  i32 width = sapp_width();
  i32 height = sapp_height();
  if (width <= 0)
    width = 1;
  if (height <= 0)
    height = 1;

  cheese_input_t input = {
      .mouse_x = s->mouse_x,
      .mouse_y = s->mouse_y,
      .mouse_buttons = s->mouse_buttons,
      .scroll_x = s->scroll_h,
      .scroll_y = s->scroll_v,
      .window_w = (f32)width,
      .window_h = (f32)height,
      .content_scale = scale,
      .key_mods = s->key_mods,
  };

  for (u32 i = 0; i < s->key_event_count; i++)
    input.key_events[i] = s->key_events[i];

  input.key_event_count = s->key_event_count;

  return input;
}

//
//
//

static void event_callback(const sapp_event *ev) {
  app_state_t *s = &state;
  if (!s->initialized)
    return;

  f32 scale = current_scale();

  switch (ev->type) {
  case SAPP_EVENTTYPE_KEY_DOWN: {
    s->key_mods = cheese_mods(ev->modifiers);
    cheese_key_t key = cheese_key_from_sapp(ev->key_code);
    push_key_event(s, key, 0, s->key_mods, ev->key_repeat);
    cheese_request_frame(&s->cheese);
  } break;

  case SAPP_EVENTTYPE_CHAR: {
    s->key_mods = cheese_mods(ev->modifiers);
    if (ev->char_code >= 32 && ev->char_code != 127)
      push_key_event(s, CHEESE_KEY_UNKNOWN, ev->char_code, s->key_mods,
                     ev->key_repeat);
    cheese_request_frame(&s->cheese);
  } break;

  case SAPP_EVENTTYPE_MOUSE_MOVE:
  case SAPP_EVENTTYPE_MOUSE_ENTER:
    s->mouse_x = ev->mouse_x / scale;
    s->mouse_y = ev->mouse_y / scale;
    break;

  case SAPP_EVENTTYPE_MOUSE_DOWN: {
    s->mouse_x = ev->mouse_x / scale;
    s->mouse_y = ev->mouse_y / scale;
    u32 mask = 0;
    switch (ev->mouse_button) {
    case SAPP_MOUSEBUTTON_LEFT:
      mask = CHEESE_MOUSE_LEFT;
      break;
    case SAPP_MOUSEBUTTON_RIGHT:
      mask = CHEESE_MOUSE_RIGHT;
      break;
    case SAPP_MOUSEBUTTON_MIDDLE:
      mask = CHEESE_MOUSE_MIDDLE;
      break;
    default:
      break;
    }
    s->mouse_buttons |= mask;
    cheese_request_frame(&s->cheese);
  } break;

  case SAPP_EVENTTYPE_MOUSE_UP: {
    s->mouse_x = ev->mouse_x / scale;
    s->mouse_y = ev->mouse_y / scale;
    u32 mask = 0;
    switch (ev->mouse_button) {
    case SAPP_MOUSEBUTTON_LEFT:
      mask = CHEESE_MOUSE_LEFT;
      break;
    case SAPP_MOUSEBUTTON_RIGHT:
      mask = CHEESE_MOUSE_RIGHT;
      break;
    case SAPP_MOUSEBUTTON_MIDDLE:
      mask = CHEESE_MOUSE_MIDDLE;
      break;
    default:
      break;
    }
    s->mouse_buttons &= ~mask;
    cheese_request_frame(&s->cheese);
  } break;

  case SAPP_EVENTTYPE_MOUSE_SCROLL:
    s->scroll_h += ev->scroll_x;
    s->scroll_v += ev->scroll_y;
    cheese_request_frame(&s->cheese);
    break;

  case SAPP_EVENTTYPE_RESIZED:
    cheese_request_frame(&s->cheese);
    break;

  case SAPP_EVENTTYPE_CLIPBOARD_PASTED: {
    const char *text = sapp_get_clipboard_string();
    if (!text)
      text = "";
    size_t len = strlen(text);
    if (len >= sizeof(s->clipboard))
      len = sizeof(s->clipboard) - 1;
    if (len > 0)
      memcpy(s->clipboard, text, len);
    s->clipboard[len] = '\0';
  } break;

  default:
    break;
  }
}

//
//
//

static void frame_callback(void) {
  app_state_t *s = &state;
  if (!s->initialized)
    return;

  static struct timespec last_clock;
  static b32 have_last = false;
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);

  f32 dt = 0.0f;
  if (have_last) {
    dt = (f32)((f64)(now.tv_sec - last_clock.tv_sec) +
               (f64)(now.tv_nsec - last_clock.tv_nsec) / 1e9);
    if (dt > 0.1f)
      dt = 0.1f;
    if (dt < 0.0f)
      dt = 0.0f;
  } else {
    have_last = true;
  }
  last_clock = now;

  cheese_input_t input = build_input(s);
  cheese_input(&s->cheese, input);
  cheese_clear_frame_needed(&s->cheese);
  cheese_dispatch(&s->cheese);

  if (s->app->tick)
    s->app->tick(s->app_state, dt);

  cheese_begin(&s->cheese, s->frame_arena, s->font, &s->renderer, input, dt);
  s->app->draw(&s->cheese, s->app_state);
  cheese_end(&s->cheese);

  s->key_event_count = 0;
  s->scroll_h = 0.0f;
  s->scroll_v = 0.0f;
  arena_clear(s->frame_arena);
}

//
//
//

static void init_callback(void) {
  app_state_t *s = &state;

  s->arena = arena_new(GiB(1), MiB(1));
  s->frame_arena = arena_new(GiB(1), MiB(1));
  s->font_arena = arena_new(GiB(1), MiB(1));

  sg_desc setup_desc = {
      .environment = sglue_environment(),
      .logger.func = slog_func,
  };
  sg_setup(&setup_desc);

  if (!sg_isvalid()) {
    cheese_log_error("Failed to initialize sokol_gfx");
    sapp_request_quit();
    return;
  }

  s->renderer = cheese_create_sokol_renderer(s->arena);
  if (!s->renderer.draw_rect || !s->renderer.draw_texture ||
      !s->renderer.draw_line || !s->renderer.draw_arc ||
      !s->renderer.draw_text || !s->renderer.push_clip ||
      !s->renderer.pop_clip || !s->renderer.create_texture ||
      !s->renderer.delete_texture) {
    cheese_log_error("Failed to create the Sokol renderer");
    sapp_request_quit();
    return;
  }

  cheese_sokol_set_clear_color(&s->renderer, 0xFF181825);

  if (!cheese_font_system_init()) {
    cheese_log_error("Failed to initialize the font system");
    sapp_request_quit();
    return;
  }
  s->font_system_ready = true;

  const cstr *font_path = saved_argc > 1
                              ? saved_argv[1]
                              : "/run/current-system/sw/share/X11/fonts/"
                                "MapleMono-CN-Regular.ttf";
  if (access(font_path, R_OK) != 0) {
    cheese_log_error("Failed to access font path '%s'", font_path);
    sapp_request_quit();
    return;
  }

  s->font = cheese_load_font(&s->renderer, s->font_arena,
                             string_from_cstr(s->font_arena, font_path), 20);
  if (!s->font) {
    cheese_log_error("Failed to load font with the path '%s'", font_path);
    sapp_request_quit();
    return;
  }

  s->cheese = cheese_default(s->arena);
  cheese_theme_t theme = cheese_theme_dark();
  cheese_theme_apply(&s->cheese, &theme);

  s->app = example_app_find(getenv("CHEESE_APP"));
  s->app_state = s->app->init(s->cheese.store, s->arena, s->font);

  cheese_set_clipboard(&s->cheese, clipboard_get_cb, clipboard_set_cb, s);
  cheese_set_cursor_callback(&s->cheese, cursor_callback, s);

  s->initialized = true;
}

//
//
//

static void cleanup_callback(void) {
  app_state_t *s = &state;

  s->initialized = false;

  if (s->app && s->app->destroy && s->app_state)
    s->app->destroy(&s->cheese, s->app_state);

  if (s->font)
    cheese_font_destroy(s->font);

  if (s->font_system_ready)
    cheese_font_system_destroy();

  if (s->renderer.userdata)
    cheese_destroy_sokol_renderer(&s->renderer);

  if (sg_isvalid())
    sg_shutdown();

  cheese_destroy(&s->cheese);

  if (s->font_arena)
    arena_free(s->font_arena);
  if (s->frame_arena)
    arena_free(s->frame_arena);
  if (s->arena)
    arena_free(s->arena);

  memset(s, 0, sizeof(*s));
}

//
//
//

sapp_desc sokol_main(int argc, char *argv[]) {
  saved_argc = argc;
  saved_argv = argv;

  return (sapp_desc){
      .init_cb = init_callback,
      .frame_cb = frame_callback,
      .cleanup_cb = cleanup_callback,
      .event_cb = event_callback,
      .width = 800,
      .height = 600,
      .sample_count = 1,
      .window_title = "cheese + Sokol",
      .high_dpi = true,
      .enable_clipboard = true,
      .clipboard_size = SOKOL_CLIPBOARD_MAX,
      .logger.func = slog_func,
  };
}
