/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/overlay.h>

#include <cheese/patterns/context_menu.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}

//
//
//

static void stub_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)x1;
  (void)y1;
  (void)x2;
  (void)y2;
  (void)thickness;
  (void)color;
}

//
//
//

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_line = stub_line,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

//
//
//

static i32 step(cheese_t *cheese, arena_t *arena, cheese_input_t input,
                cheese_context_menu_t *menu, cheese_rect_t anchor,
                const cstr *const *items, u32 count) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  i32 picked =
      cheese_context_menu(cheese, null, menu, anchor, items, count, null);
  cheese_end(cheese);
  return picked;
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_input_t base = {.window_w = 800.0f, .window_h = 600.0f};

  cheese_input_t right = base;
  right.mouse_x = 40.0f;
  right.mouse_y = 50.0f;
  right.mouse_buttons = CHEESE_MOUSE_RIGHT;

  cheese_input_t reopen = base;
  reopen.mouse_x = 10.0f;
  reopen.mouse_y = 10.0f;
  reopen.mouse_buttons = CHEESE_MOUSE_RIGHT;

  cheese_input_t reopen2 = base;
  reopen2.mouse_x = 190.0f;
  reopen2.mouse_y = 10.0f;
  reopen2.mouse_buttons = CHEESE_MOUSE_RIGHT;

  cheese_input_t click = base;
  click.mouse_x = 60.0f;
  click.mouse_y = 60.0f;
  click.mouse_buttons = CHEESE_MOUSE_LEFT;

  const cstr *items[3] = {"One", "Two", "Three"};
  cheese_context_menu_t menu = {0};
  cheese_rect_t anchor = {0, 0, 200, 100};

  i32 picked = step(&cheese, arena, base, &menu, anchor, items, 3);
  assert(picked == -1 && !menu.popup.open &&
         "no right press leaves the menu closed");
  assert(cheese.overlay_rect.w == 0 && "a closed menu draws nothing");

  picked = step(&cheese, arena, right, &menu, anchor, items, 3);
  assert(picked == -1 && menu.popup.open && "a right press opens the menu");
  assert(cheese.overlay_rect.x == 40 && cheese.overlay_rect.y == 50 &&
         "the panel opens at the click point");
  assert(cheese.overlay_rect.w == 120 && cheese.overlay_rect.h == 80 &&
         "3 rows of 24 px plus 4 px padding top and bottom");

  picked = step(&cheese, arena, base, &menu, anchor, items, 3);
  assert(picked == -1 && menu.popup.open && "the opening frame keeps it open");

  picked = step(&cheese, arena, click, &menu, anchor, items, 3);
  assert(picked == -1 && !menu.popup.open &&
         "the row click closes the menu and is reported next frame");

  picked = step(&cheese, arena, base, &menu, anchor, items, 3);
  assert(picked == 0 && "the first row reports index 0");
  assert(cheese.overlay_rect.w == 0 && "a closed menu draws nothing");

  picked = step(&cheese, arena, right, &menu, anchor, items, 3);
  assert(menu.popup.open);

  cheese_input_t escape = base;
  escape.key_event_count = 1;
  escape.key_events[0].key = CHEESE_KEY_ESCAPE;
  picked = step(&cheese, arena, escape, &menu, anchor, items, 3);
  assert(!menu.popup.open && "Escape dismisses the menu");

  picked = step(&cheese, arena, reopen, &menu, anchor, items, 3);
  assert(menu.popup.open);

  cheese_input_t outside = base;
  outside.mouse_x = 700.0f;
  outside.mouse_y = 500.0f;
  outside.mouse_buttons = CHEESE_MOUSE_LEFT;
  picked = step(&cheese, arena, outside, &menu, anchor, items, 3);
  assert(!menu.popup.open && "a click outside dismisses");

  picked = step(&cheese, arena, reopen2, &menu, anchor, items, 3);
  assert(menu.popup.open);

  step(&cheese, arena, base, &menu, anchor, items, 3);

  cheese_input_t right_out = outside;
  right_out.mouse_buttons = CHEESE_MOUSE_RIGHT;
  picked = step(&cheese, arena, right_out, &menu, anchor, items, 3);
  assert(!menu.popup.open && "a right press elsewhere closes the menu");

  step(&cheese, arena, base, &menu, anchor, items, 3);

  cheese_input_t corner = base;
  corner.mouse_x = 790.0f;
  corner.mouse_y = 590.0f;
  corner.mouse_buttons = CHEESE_MOUSE_RIGHT;
  cheese_rect_t full = {0, 0, 800, 600};
  picked = step(&cheese, arena, corner, &menu, full, items, 3);
  assert(menu.popup.open);
  assert(cheese.overlay_rect.x == 680 && cheese.overlay_rect.y == 520 &&
         "the panel is clamped inside the window");

  arena_free(arena);
  return 0;
}
