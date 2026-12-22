/***********************************/

#include <stdlib.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_main.h>

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

#include <renderers/sdl2.h>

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
  if (mod & KMOD_SHIFT)
    out |= CHEESE_MOD_SHIFT;
  if (mod & KMOD_CTRL)
    out |= CHEESE_MOD_CTRL;
  if (mod & KMOD_ALT)
    out |= CHEESE_MOD_ALT;
  if (mod & KMOD_GUI)
    out |= CHEESE_MOD_SUPER;
  return out;
}

//
//
//

static cheese_key_t cheese_key_from_sdl(SDL_Keycode key) {
  if (key >= SDLK_a && key <= SDLK_z)
    return (cheese_key_t)(CHEESE_KEY_A + (key - SDLK_a));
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

static f32 example_content_scale(SDL_Window *window, SDL_Renderer *sdl) {
  int w = 0, h = 0, lw = 0, lh = 0;
  SDL_GetRendererOutputSize(sdl, &w, &h);
  SDL_GetWindowSize(window, &lw, &lh);

  f32 ratio = lw > 0 ? (f32)w / (f32)lw : 1.0f;
  f32 scale = ratio;
  int display = SDL_GetWindowDisplayIndex(window);
  f32 ddpi = 0.0f, hdpi = 0.0f, vdpi = 0.0f;

  if (display >= 0 && SDL_GetDisplayDPI(display, &ddpi, &hdpi, &vdpi) == 0 &&
      hdpi > 0.0f)
    scale = hdpi / 96.0f;

  if (scale < ratio)
    scale = ratio;

  return scale < 1.0f ? 1.0f : scale;
}

//
//
//

static cheese_input_t example_input(example_t *example, SDL_Window *window,
                                    SDL_Renderer *sdl) {
  cheese_input_t input = {0};

  int mx = 0, my = 0;
  Uint32 buttons = SDL_GetMouseState(&mx, &my);
  input.mouse_x = (f32)mx;
  input.mouse_y = (f32)my;

  if (buttons & SDL_BUTTON_LMASK)
    input.mouse_buttons |= CHEESE_MOUSE_LEFT;
  if (buttons & SDL_BUTTON_RMASK)
    input.mouse_buttons |= CHEESE_MOUSE_RIGHT;
  if (buttons & SDL_BUTTON_MMASK)
    input.mouse_buttons |= CHEESE_MOUSE_MIDDLE;

  int w = 0, h = 0, lw = 0, lh = 0;
  SDL_GetRendererOutputSize(sdl, &w, &h);
  SDL_GetWindowSize(window, &lw, &lh);
  input.window_w = (f32)w;
  input.window_h = (f32)h;
  input.content_scale = example_content_scale(window, sdl);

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

static void example_sync_text_input(example_t *example, SDL_Window *window,
                                    SDL_Renderer *sdl, cheese_t *cheese) {
  if (!cheese_ime_active(cheese)) {
    if (example->text_input_on) {
      SDL_StopTextInput();
      example->text_input_on = false;
      example->text_input_rect_valid = false;
    }
    return;
  }

  if (!example->text_input_on) {
    SDL_StartTextInput();
    example->text_input_on = true;
    example->text_input_rect_valid = false;
  }

  cheese_rect_t r = cheese_ime_rect(cheese);
  int w = 0, h = 0, lw = 0, lh = 0;
  SDL_GetRendererOutputSize(sdl, &w, &h);
  SDL_GetWindowSize(window, &lw, &lh);
  f32 ratio = lw > 0 ? (f32)w / (f32)lw : 1.0f;
  f32 to_window = ratio > 0 ? example_content_scale(window, sdl) / ratio : 1.0f;
  SDL_Rect rect = {(int)(r.x * to_window), (int)(r.y * to_window),
                   (int)(r.w * to_window), (int)(r.h * to_window)};

  SDL_SetTextInputRect(&rect);
  example->text_input_rect = rect;
  example->text_input_rect_valid = true;
}

//
//
//

static void example_handle_event(example_t *example, const SDL_Event *event,
                                 b32 *running) {
  switch (event->type) {
  case SDL_QUIT:
    *running = false;
    break;
  case SDL_KEYDOWN: {
    if (example->preedit_len > 0)
      break;

    u32 mods = cheese_mods((SDL_Keymod)event->key.keysym.mod);
    example_push_key(example, cheese_key_from_sdl(event->key.keysym.sym), 0,
                     mods);
  } break;

  case SDL_TEXTEDITING: {
    example_set_ime_text(example->preedit, sizeof example->preedit,
                         &example->preedit_len, event->edit.text);

    u32 start = event->edit.start > 0 ? (u32)event->edit.start : 0;
    u32 end = start + (event->edit.length > 0 ? (u32)event->edit.length : 0);

    example->preedit_cursor_begin =
        cheese_utf8_offset(example->preedit, example->preedit_len, start);
    example->preedit_cursor_end =
        cheese_utf8_offset(example->preedit, example->preedit_len, end);
    example->redraw = true;
  } break;

  case SDL_TEXTINPUT:
    example_set_ime_text(example->commit, sizeof example->commit,
                         &example->commit_len, event->text.text);
    example->preedit[0] = '\0';
    example->preedit_len = 0;
    example->preedit_cursor_begin = 0;
    example->preedit_cursor_end = 0;
    example->redraw = true;
    break;

  case SDL_MOUSEWHEEL:
    example->wheel_x += (f32)event->wheel.x;
    example->wheel_y += (f32)event->wheel.y;
    break;

  case SDL_WINDOWEVENT:
    switch (event->window.event) {
    case SDL_WINDOWEVENT_EXPOSED:
    case SDL_WINDOWEVENT_RESIZED:
    case SDL_WINDOWEVENT_SIZE_CHANGED:
      example->redraw = true;
      break;
    default:
      break;
    }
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
    return SDL_SYSTEM_CURSOR_HAND;
  case CHEESE_CURSOR_TEXT:
    return SDL_SYSTEM_CURSOR_IBEAM;
  case CHEESE_CURSOR_MOVE:
    return SDL_SYSTEM_CURSOR_SIZEALL;
  case CHEESE_CURSOR_RESIZE_EW:
    return SDL_SYSTEM_CURSOR_SIZEWE;
  case CHEESE_CURSOR_RESIZE_NS:
    return SDL_SYSTEM_CURSOR_SIZENS;
  case CHEESE_CURSOR_RESIZE_NESW:
    return SDL_SYSTEM_CURSOR_SIZENESW;
  case CHEESE_CURSOR_RESIZE_NWSE:
    return SDL_SYSTEM_CURSOR_SIZENWSE;
  case CHEESE_CURSOR_NOT_ALLOWED:
    return SDL_SYSTEM_CURSOR_NO;
  case CHEESE_CURSOR_WAIT:
    return SDL_SYSTEM_CURSOR_WAIT;
  default:
    return SDL_SYSTEM_CURSOR_ARROW;
  }
}

//
//
//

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
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "wayland,x11");
  SDL_SetHint("SDL_IME_IMPLEMENTED_UI", "composition");
  SDL_Log("IME hint: %s", SDL_GetHint("SDL_IME_IMPLEMENTED_UI"));

  if (SDL_Init(SDL_INIT_VIDEO) != 0)
    return 1;

  // SDL's 2D renderer has no MSAA switch and its Vulkan backend never reads the
  // GL attributes, so prefer a GL driver to get 4x shape AA (the list falls
  // back to vulkan/software where GL is unavailable).
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl,opengles2,vulkan,software");
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);

  SDL_Window *window = null;
  SDL_Renderer *sdl = null;
  if (SDL_CreateWindowAndRenderer(
          800, 600, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI, &window,
          &sdl) != 0)
    return 1;
  SDL_SetWindowTitle(window, "cheese + SDL2");
  SDL_SetWindowMinimumSize(window, 400, 300);

  SDL_StopTextInput();

  arena_t *persistent = arena_new(GiB(1), MiB(1));
  arena_t *frame_arena = arena_new(GiB(1), MiB(1));
  arena_t *font_arena = arena_new(GiB(1), MiB(1));

  cheese_renderer_t renderer = cheese_create_sdl2_renderer(sdl, persistent);
  if (!renderer.draw_rect || !renderer.draw_text || !renderer.create_texture) {
    cheese_log_error("Failed to create the SDL2 renderer");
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
  const example_app_t *app = example_app_find(getenv("CHEESE_APP"));
  void *app_state = app->init(cheese.store, persistent, font);

  cheese_set_cursor_callback(&cheese, example_cursor_callback, &example);

  Uint32 last = SDL_GetTicks();
  b32 running = true;

  while (running) {
    SDL_Event event;
    while (SDL_PollEvent(&event))
      example_handle_event(&example, &event, &running);

    Uint32 now = SDL_GetTicks();
    f32 dt = (f32)(now - last) / 1000.0f;
    last = now;
    if (dt > 0.1f)
      dt = 0.1f;

    f32 content_scale = example_content_scale(window, sdl);
    if (example.preedit_len > 0)
      cheese_font_prepare_text(font, example.preedit, example.preedit_len,
                               content_scale);
    if (example.commit_len > 0)
      cheese_font_prepare_text(font, example.commit, example.commit_len,
                               content_scale);

    cheese_input_t input = example_input(&example, window, sdl);
    cheese_input(&cheese, input);

    if (cheese_needs_frame(&cheese) || example.redraw) {
      example.redraw = false;
      cheese_clear_frame_needed(&cheese);

      // Direct-loop equivalent of cheese_app_update: dispatch once before
      // the app tick; rendering never dispatches.
      cheese_dispatch(&cheese);

      if (app->tick)
        app->tick(app_state, dt);

      SDL_SetRenderDrawColor(sdl, 24, 24, 37, 255);
      SDL_RenderClear(sdl);

      cheese_begin(&cheese, frame_arena, font, &renderer, input, dt);
      app->draw(&cheese, app_state);
      cheese_end(&cheese);

      example_sync_text_input(&example, window, sdl, &cheese);

      SDL_RenderPresent(sdl);
      arena_clear(frame_arena);
    } else if (SDL_WaitEventTimeout(&event, 16))
      example_handle_event(&example, &event, &running);
  }

  if (app->destroy)
    app->destroy(&cheese, app_state);
  cheese_font_destroy(font);
  cheese_font_system_destroy();

  for (u32 i = 0; i < CHEESE_CURSOR_MAX; i++)
    if (example.cursor_owned[i] && example.cursors[i])
      SDL_FreeCursor(example.cursors[i]);

  SDL_DestroyRenderer(sdl);
  SDL_DestroyWindow(window);
  SDL_Quit();

  cheese_destroy(&cheese);
  arena_free(font_arena);
  arena_free(frame_arena);
  arena_free(persistent);
  return 0;
}
