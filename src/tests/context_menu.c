/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/overlay.h>
#include <cheese/core/semantics.h>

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

static u32 g_custom_calls;
static u32 g_custom_state;
static void *g_custom_userdata;
static cheese_rect_t g_custom_rect;

//
//
//

static b32 custom_row(cheese_t *cheese, const cheese_context_menu_item_t *item,
                      cheese_rect_t content, u32 state, void *userdata) {
  (void)cheese;
  (void)item;
  g_custom_calls++;
  g_custom_state = state;
  g_custom_userdata = userdata;
  g_custom_rect = content;
  return true;
}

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

static i32 step_ex(cheese_t *cheese, arena_t *arena, cheese_input_t input,
                   cheese_context_menu_t *menu, cheese_rect_t anchor,
                   const cheese_context_menu_item_t *items, u32 count) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  i32 picked =
      cheese_context_menu_ex(cheese, null, menu, anchor, items, count, null);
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

  cheese_context_menu_t menu2 = {0};
  cheese_rect_t anchor2 = {0, 0, 200, 100};
  const cheese_context_menu_item_t rows[4] = {
      {.label = "One"},
      {.label = "Disabled", .disabled = true},
      {.separator = true},
      {.label = "Custom", .draw = custom_row, .userdata = (void *)0x1234},
  };

  cheese_context_menu_open(&cheese, &menu2, 10.0f, 10.0f);
  picked = step_ex(&cheese, arena, base, &menu2, anchor2, rows, 4);
  assert(picked == -1 && menu2.popup.open &&
         "the explicit open helper opens the menu");
  assert(cheese.overlay_rect.x == 10 && cheese.overlay_rect.y == 10 &&
         cheese.overlay_rect.w == 120 && cheese.overlay_rect.h == 104 &&
         "4 descriptor rows use the same padding and row geometry");

  b32 found_menu_item = false;
  for (u64 i = 0; i < cheese_semantics_count(&cheese); i++) {
    cheese_semantics_node_t *node = cheese_semantics_at(&cheese, i);
    if (node && node->name && strcmp(node->name, "Custom") == 0) {
      found_menu_item = node->role == CHEESE_ROLE_MENU_ITEM;
      break;
    }
  }
  assert(found_menu_item && "descriptor rows emit MENU_ITEM semantics");

  cheese_input_t disabled_click = base;
  disabled_click.mouse_x = 20.0f;
  disabled_click.mouse_y = 50.0f;
  disabled_click.mouse_buttons = CHEESE_MOUSE_LEFT;
  picked = step_ex(&cheese, arena, disabled_click, &menu2, anchor2, rows, 4);
  assert(picked == -1 && menu2.popup.open &&
         "a disabled row ignores the click and leaves the menu open");
  step_ex(&cheese, arena, base, &menu2, anchor2, rows, 4);

  g_custom_calls = 0;
  g_custom_state = 0;
  g_custom_userdata = null;
  cheese_input_t custom_click = base;
  custom_click.mouse_x = 20.0f;
  custom_click.mouse_y = 98.0f;
  custom_click.mouse_buttons = CHEESE_MOUSE_LEFT;
  picked = step_ex(&cheese, arena, custom_click, &menu2, anchor2, rows, 4);
  assert(picked == -1 && !menu2.popup.open && "the custom row closes on click");
  assert(g_custom_calls == 1 && g_custom_userdata == (void *)0x1234 &&
         "the custom content callback runs with its userdata");
  assert(g_custom_state & CHEESE_STATE_HOVERED &&
         "the custom row receives its hover state");
  assert(g_custom_rect.x == 14 && g_custom_rect.y == 86 &&
         g_custom_rect.w == 112 && g_custom_rect.h == 24 &&
         "custom content receives the padded row content rect");
  picked = step_ex(&cheese, arena, base, &menu2, anchor2, rows, 4);
  assert(picked == 3 && "the custom row reports its index next frame");

  cheese_context_menu_open(&cheese, &menu2, 10.0f, 10.0f);
  cheese_input_t away = base;
  away.mouse_x = 500.0f;
  away.mouse_y = 500.0f;
  step_ex(&cheese, arena, away, &menu2, anchor2, rows, 4);

  cheese_input_t down = away;
  down.key_event_count = 1;
  down.key_events[0].key = CHEESE_KEY_DOWN;
  step_ex(&cheese, arena, down, &menu2, anchor2, rows, 4);
  assert(menu2.active == 0 && "Down selects the first row");

  g_custom_state = 0;
  step_ex(&cheese, arena, down, &menu2, anchor2, rows, 4);
  assert(menu2.active == 3 &&
         "Down skips disabled rows and separators and reaches the custom row");
  assert(g_custom_state & CHEESE_STATE_FOCUSED &&
         "the keyboard-active custom row receives the FOCUSED state");

  cheese_input_t enter = away;
  enter.key_event_count = 1;
  enter.key_events[0].key = CHEESE_KEY_ENTER;
  picked = step_ex(&cheese, arena, enter, &menu2, anchor2, rows, 4);
  assert(picked == -1 && !menu2.popup.open &&
         "Enter chooses the active row and closes the menu");
  picked = step_ex(&cheese, arena, away, &menu2, anchor2, rows, 4);
  assert(picked == 3 && "Enter reports the active index next frame");

  arena_free(arena);
  return 0;
}
