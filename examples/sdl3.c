/***********************************/

#include <stdio.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include <SDL3/SDL_video.h>
#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

#include <renderers/sdl3.h>

#include "apps/app.h"

/***********************************/

typedef struct {
  f32 wheel_x, wheel_y;
  cheese_key_event_t key_events[CHEESE_MAX_KEY_EVENTS];
  u32 key_event_count;

  SDL_Cursor *cursors[CHEESE_CURSOR_MAX];
  b32 cursor_owned[CHEESE_CURSOR_MAX];
  b32 redraw;

  b32 text_input_on;
  SDL_Rect text_input_rect;
  b32 text_input_rect_valid;

  cstr preedit[256];
  u32 preedit_len;
  u32 preedit_cursor_begin;
  u32 preedit_cursor_end;

  cstr commit[1024];
  u32 commit_len;
} example_t;

//
//
//

static u32 cheese_mods(SDL_Keymod mod) {
  u32 out = 0;
  if (mod & SDL_KMOD_SHIFT)
    out |= CHEESE_MOD_SHIFT;
  if (mod & SDL_KMOD_CTRL)
    out |= CHEESE_MOD_CTRL;
  if (mod & SDL_KMOD_ALT)
    out |= CHEESE_MOD_ALT;
  if (mod & SDL_KMOD_GUI)
    out |= CHEESE_MOD_SUPER;
  return out;
}

//
//
//

static cheese_key_t cheese_key_from_sdl(SDL_Keycode key) {
  if (key >= SDLK_A && key <= SDLK_Z)
    return (cheese_key_t)(CHEESE_KEY_A + (key - SDLK_A));
  if (key >= SDLK_0 && key <= SDLK_9)
    return (cheese_key_t)(CHEESE_KEY_0 + (key - SDLK_0));

  switch (key) {
  case SDLK_TAB:
    return CHEESE_KEY_TAB;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    return CHEESE_KEY_ENTER;
  case SDLK_SPACE:
    return CHEESE_KEY_SPACE;
  case SDLK_ESCAPE:
    return CHEESE_KEY_ESCAPE;
  case SDLK_BACKSPACE:
    return CHEESE_KEY_BACKSPACE;
  case SDLK_DELETE:
    return CHEESE_KEY_DELETE;
  case SDLK_LEFT:
    return CHEESE_KEY_LEFT;
  case SDLK_RIGHT:
    return CHEESE_KEY_RIGHT;
  case SDLK_UP:
    return CHEESE_KEY_UP;
  case SDLK_DOWN:
    return CHEESE_KEY_DOWN;
  case SDLK_HOME:
    return CHEESE_KEY_HOME;
  case SDLK_END:
    return CHEESE_KEY_END;
  case SDLK_PAGEUP:
    return CHEESE_KEY_PAGE_UP;
  case SDLK_PAGEDOWN:
    return CHEESE_KEY_PAGE_DOWN;
  default:
    return CHEESE_KEY_UNKNOWN;
  }
}

//
//
//

static void example_push_key(example_t *example, cheese_key_t key,
                             u32 codepoint, u32 mods) {
  if (example->key_event_count >= CHEESE_MAX_KEY_EVENTS)
    return;
  example->key_events[example->key_event_count++] =
      (cheese_key_event_t){key, codepoint, mods, false};
}

// Copies SDL text into a fixed IME buffer, truncating if necessary and
// folding fullwidth ASCII (U+FF01..U+FF5E) to its plain ASCII form.
static void example_set_ime_text(char *dst, u32 cap, u32 *len,
                                 const char *text) {
  u32 n = 0;
  u32 text_len = text ? (u32)strlen(text) : 0;

  for (u32 i = 0; i < text_len && n + 4 < cap;) {
    u32 next = cheese_utf8_next(text, text_len, i);
    u32 bytes = next - i;
    u32 cp = (u8)text[i];

    if (bytes == 2) {
      cp = ((u32)((u8)text[i] & 0x1F) << 6) | ((u8)text[i + 1] & 0x3F);
    } else if (bytes == 3) {
      cp = ((u32)((u8)text[i] & 0x0F) << 12) |
           ((u32)((u8)text[i + 1] & 0x3F) << 6) | ((u8)text[i + 2] & 0x3F);
    } else if (bytes == 4) {
      cp = ((u32)((u8)text[i] & 0x07) << 18) |
           ((u32)((u8)text[i + 1] & 0x3F) << 12) |
           ((u32)((u8)text[i + 2] & 0x3F) << 6) | ((u8)text[i + 3] & 0x3F);
    }

    if (cp >= 0xFF01 && cp <= 0xFF5E)
      cp -= 0xFEE0;

    char enc[4];
    u32 en = cheese_utf8_encode(cp, enc);
    if (n + en >= cap)
      break;

    memcpy(dst + n, enc, en);
    n += en;
    i = next;
  }

  dst[n] = '\0';
  *len = n;
}

//
//
//

static f32 example_content_scale(SDL_Window *window) {
  i32 w = 0, h = 0, lw = 0, lh = 0;
  SDL_GetWindowSizeInPixels(window, &w, &h);
  SDL_GetWindowSize(window, &lw, &lh);
  f32 ratio = lw > 0 ? (f32)w / (f32)lw : 1.0f;
  f32 scale = SDL_GetWindowDisplayScale(window);
  if (scale < ratio)
    scale = ratio;
  return scale < 1.0f ? 1.0f : scale;
}

//
//
//

static cheese_input_t example_input(example_t *example, SDL_Window *window) {
  cheese_input_t input = {0};

  SDL_MouseButtonFlags buttons =
      SDL_GetMouseState(&input.mouse_x, &input.mouse_y);
  if (buttons & SDL_BUTTON_LMASK)
    input.mouse_buttons |= CHEESE_MOUSE_LEFT;
  if (buttons & SDL_BUTTON_RMASK)
    input.mouse_buttons |= CHEESE_MOUSE_RIGHT;
  if (buttons & SDL_BUTTON_MMASK)
    input.mouse_buttons |= CHEESE_MOUSE_MIDDLE;

  i32 w = 0, h = 0, lw = 0, lh = 0;
  SDL_GetWindowSizeInPixels(window, &w, &h);
  SDL_GetWindowSize(window, &lw, &lh);
  input.window_w = (f32)w;
  input.window_h = (f32)h;
  input.content_scale = example_content_scale(window);

  f32 ratio = lw > 0 ? (f32)w / (f32)lw : 1.0f;
  f32 to_logical = ratio / input.content_scale;
  input.mouse_x *= to_logical;
  input.mouse_y *= to_logical;

  input.preedit = example->preedit;
  input.preedit_len = example->preedit_len;
  input.preedit_cursor_begin = example->preedit_cursor_begin;
  input.preedit_cursor_end = example->preedit_cursor_end;

  input.commit = example->commit;
  input.commit_len = example->commit_len;
  example->commit_len = 0;

  input.scroll_x = example->wheel_x;
  input.scroll_y = example->wheel_y;
  input.key_mods = cheese_mods(SDL_GetModState());

  input.key_event_count = example->key_event_count;
  for (u32 i = 0; i < example->key_event_count; i++)
    input.key_events[i] = example->key_events[i];

  example->wheel_x = 0.0f;
  example->wheel_y = 0.0f;
  example->key_event_count = 0;

  return input;
}

//
//
//

// Keeps SDL's text input (and thus the IME candidate window) in sync with the
// field cheese edited this frame: SDL places the candidate popup at the last
// text input area, so it must follow the caret.
static void example_sync_text_input(example_t *example, SDL_Window *window,
                                    cheese_t *cheese) {
  if (!cheese_ime_active(cheese)) {
    if (example->text_input_on) {
      SDL_StopTextInput(window);
      example->text_input_on = false;
      example->text_input_rect_valid = false;
    }
    return;
  }

  if (!example->text_input_on) {
    SDL_StartTextInput(window);
    example->text_input_on = true;
    example->text_input_rect_valid = false;
  }

  cheese_rect_t r = cheese_ime_rect(cheese);
  i32 w = 0, h = 0, lw = 0, lh = 0;
  SDL_GetWindowSizeInPixels(window, &w, &h);
  SDL_GetWindowSize(window, &lw, &lh);
  f32 ratio = lw > 0 ? (f32)w / (f32)lw : 1.0f;
  f32 to_window = ratio > 0 ? example_content_scale(window) / ratio : 1.0f;
  SDL_Rect rect = {(int)(r.x * to_window), (int)(r.y * to_window),
                   (int)(r.w * to_window), (int)(r.h * to_window)};

  SDL_SetTextInputArea(window, &rect, 0);
  example->text_input_rect = rect;
  example->text_input_rect_valid = true;
}

//
//
//

static void example_handle_event(example_t *example, const SDL_Event *event,
                                 b32 *running) {
  switch (event->type) {
  case SDL_EVENT_QUIT:
    *running = false;
    break;

  case SDL_EVENT_KEY_DOWN: {
    if (example->preedit_len > 0)
      break;
    u32 mods = cheese_mods(event->key.mod);
    example_push_key(example, cheese_key_from_sdl(event->key.key), 0, mods);
  } break;

  case SDL_EVENT_TEXT_EDITING: {
    example_set_ime_text(example->preedit, sizeof example->preedit,
                         &example->preedit_len, event->edit.text);
    fprintf(stderr, "EDITING '%s' start=%d len=%d\n", event->edit.text,
            event->edit.start, event->edit.length);
    u32 start = event->edit.start > 0 ? (u32)event->edit.start : 0;
    u32 end = start + (event->edit.length > 0 ? (u32)event->edit.length : 0);

    example->preedit_cursor_begin =
        cheese_utf8_offset(example->preedit, example->preedit_len, start);
    example->preedit_cursor_end =
        cheese_utf8_offset(example->preedit, example->preedit_len, end);
    example->redraw = true;
  } break;

  case SDL_EVENT_TEXT_INPUT:
    example_set_ime_text(example->commit, sizeof example->commit,
                         &example->commit_len, event->text.text);
    example->preedit[0] = '\0';
    example->preedit_len = 0;
    example->preedit_cursor_begin = 0;
    example->preedit_cursor_end = 0;
    example->redraw = true;
    break;

  case SDL_EVENT_MOUSE_WHEEL:
    example->wheel_x += event->wheel.x;
    example->wheel_y += event->wheel.y;
    break;

  case SDL_EVENT_WINDOW_EXPOSED:
  case SDL_EVENT_WINDOW_RESIZED:
  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    example->redraw = true;
    break;
  default:
    break;
  }
}

//
//
//

static SDL_SystemCursor sdl_cursor_for(cheese_cursor_t cursor) {
  switch (cursor) {
  case CHEESE_CURSOR_POINTER:
  case CHEESE_CURSOR_HAND:
    return SDL_SYSTEM_CURSOR_POINTER;
  case CHEESE_CURSOR_TEXT:
    return SDL_SYSTEM_CURSOR_TEXT;
  case CHEESE_CURSOR_MOVE:
    return SDL_SYSTEM_CURSOR_MOVE;
  case CHEESE_CURSOR_RESIZE_EW:
    return SDL_SYSTEM_CURSOR_EW_RESIZE;
  case CHEESE_CURSOR_RESIZE_NS:
    return SDL_SYSTEM_CURSOR_NS_RESIZE;
  case CHEESE_CURSOR_RESIZE_NESW:
    return SDL_SYSTEM_CURSOR_NESW_RESIZE;
  case CHEESE_CURSOR_RESIZE_NWSE:
    return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
  case CHEESE_CURSOR_NOT_ALLOWED:
    return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
  case CHEESE_CURSOR_WAIT:
    return SDL_SYSTEM_CURSOR_WAIT;
  default:
    return SDL_SYSTEM_CURSOR_DEFAULT;
  }
}

// cheese emits DEFAULT at cheese_begin and the hovered widget emits its own
// cursor during draw, so applying each call immediately would set the cursor
// twice per frame (default -> hover) and the change lands late on Wayland.
// Record the frame's last request and apply it once, only when it changes.
// cheese emits the frame's cursor once, on change, so apply it directly.
static void example_cursor_callback(void *userdata, cheese_cursor_t cursor) {
  example_t *example = (example_t *)userdata;
  if (cursor < 0 || cursor >= CHEESE_CURSOR_MAX)
    return;

  SDL_Cursor *sdl_cursor = example->cursors[cursor];
  if (!sdl_cursor) {
    if (cursor == CHEESE_CURSOR_DEFAULT) {
      sdl_cursor = SDL_GetDefaultCursor(); // library-owned
    } else {
      sdl_cursor = SDL_CreateSystemCursor(sdl_cursor_for(cursor));
      example->cursor_owned[cursor] = true;
    }
    if (!sdl_cursor)
      sdl_cursor = SDL_GetDefaultCursor();
    example->cursors[cursor] = sdl_cursor;
  }

  SDL_SetCursor(sdl_cursor);
}

//
//
//

int main(int argc, char **argv) {
  // Prefer the native backend on a Wayland session. SDL's X11 backend ignores
  // a cursor set while it has no mouse focus and only re-applies it on the next
  // pointer event, so SDL_SetCursor appears to lag.
  if (!SDL_getenv("SDL_VIDEODRIVER"))
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
  SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
  SDL_Log("IME hint: %s", SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI));

  if (!SDL_Init(SDL_INIT_VIDEO))
    return 1;

  cheese_log_info("SDL3 video driver: %s", SDL_GetCurrentVideoDriver());

  // SDL's 2D renderer has no MSAA switch and its Vulkan backend never reads the
  // GL attributes, so prefer a GL driver to get 4x shape AA (the list falls
  // back to vulkan/software where GL is unavailable).
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl,opengles2,vulkan,software");
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);

  SDL_Window *window = null;
  SDL_Renderer *sdl = null;
  if (!SDL_CreateWindowAndRenderer(
          "cheese + SDL3", 800, 600,
          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &sdl))
    return 1;

  SDL_SetWindowMinimumSize(window, 400, 300);
  SDL_StopTextInput(window);

  {
    int samples = 0;
    SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &samples);
    cheese_log_info("SDL3 renderer: %s (%d samples)", SDL_GetRendererName(sdl),
                    samples);
  }

  arena_t *persistent = arena_new(GiB(1), MiB(1));
  arena_t *frame_arena = arena_new(GiB(1), MiB(1));
  arena_t *font_arena = arena_new(GiB(1), MiB(1));

  cheese_renderer_t renderer = cheese_create_sdl3_renderer(sdl, persistent);
  if (!renderer.draw_rect || !renderer.draw_text || !renderer.create_texture) {
    cheese_log_error("Failed to create the SDL3 renderer");
    return 1;
  }

  if (!cheese_font_system_init()) {
    cheese_log_error("Failed to initialize the font system");
    return 1;
  }

  const cstr *font_path = argc > 1 ? argv[1]
                                   : "/run/current-system/sw/share/X11/fonts/"
                                     "MapleMono-CN-Regular.ttf";
  cheese_font_t *font = cheese_load_font(
      &renderer, font_arena, string_from_cstr(font_arena, font_path), 20);
  if (!font) {
    cheese_log_error("Failed to load the font '%s'", font_path);
    return 1;
  }

  cheese_t cheese = cheese_default(persistent);

  cheese_theme_t theme = cheese_theme_dark();
  cheese_theme_apply(&cheese, &theme);

  example_t example = {0};
  cheese_set_cursor_callback(&cheese, example_cursor_callback, &example);
  const example_app_t *app = example_app_find(getenv("CHEESE_APP"));
  void *app_state = app->init(cheese.store, persistent, font);

  u64 last = SDL_GetTicks();
  b32 running = true;

  while (running) {
    SDL_Event event;
    while (SDL_PollEvent(&event))
      example_handle_event(&example, &event, &running);

    u64 now = SDL_GetTicks();
    f32 dt = (f32)(now - last) / 1000.0f;
    last = now;
    if (dt > 0.1f)
      dt = 0.1f;

    f32 content_scale = example_content_scale(window);
    if (example.preedit_len > 0)
      cheese_font_prepare_text(font, example.preedit, example.preedit_len,
                               content_scale);
    if (example.commit_len > 0)
      cheese_font_prepare_text(font, example.commit, example.commit_len,
                               content_scale);

    static i32 last_pw, last_ph, last_lw, last_lh;
    i32 pw = 0, ph = 0, lw = 0, lh = 0;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    SDL_GetWindowSize(window, &lw, &lh);
    if (pw != last_pw || ph != last_ph || lw != last_lw || lh != last_lh) {
      cheese_log_info("window pixels %dx%d logical %dx%d display scale %.3f",
                      pw, ph, lw, lh, SDL_GetWindowDisplayScale(window));
      last_pw = pw;
      last_ph = ph;
      last_lw = lw;
      last_lh = lh;
    }

    cheese_input_t input = example_input(&example, window);
    cheese_input(&cheese, input);

    if (cheese_needs_frame(&cheese) || example.redraw) {
      example.redraw = false;
      cheese_clear_frame_needed(&cheese);

      if (app->tick)
        app->tick(app_state, dt);

      SDL_SetRenderDrawColor(sdl, 24, 24, 37, 255);
      SDL_RenderClear(sdl);

      cheese_begin(&cheese, frame_arena, font, &renderer, input, dt);
      app->draw(&cheese, app_state);
      cheese_end(&cheese);

      example_sync_text_input(&example, window, &cheese);

      SDL_RenderPresent(sdl);
      arena_clear(frame_arena);
    } else if (SDL_WaitEventTimeout(&event, 16))
      example_handle_event(&example, &event, &running);
  }

  if (app->destroy)
    app->destroy(&cheese, app_state);
  cheese_font_destroy(&renderer, font);
  cheese_font_system_destroy();

  for (u32 i = 0; i < CHEESE_CURSOR_MAX; i++)
    if (example.cursor_owned[i] && example.cursors[i])
      SDL_DestroyCursor(example.cursors[i]);

  SDL_DestroyRenderer(sdl);
  SDL_DestroyWindow(window);
  SDL_Quit();

  arena_free(font_arena);
  arena_free(frame_arena);
  arena_free(persistent);
  return 0;
}
