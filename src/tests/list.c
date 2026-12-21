/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

#include <cheese/style/resolve.h>

#include <cheese/widgets/list.h>

/***********************************/

static i32 g_first;
static u32 g_calls;
static b32 g_hovered;
static b32 g_pressed;
static b32 g_focused;
static u32 g_state;
static u64 g_id;
static const cstr *g_seen_name;

static void stub(void *userdata) { (void)userdata; }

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

static void item(cheese_t *cheese, cheese_list_row_t *row, void *userdata) {
  (void)cheese;
  (void)userdata;
  if (row->index == 0) {
    row->name = "first row";
    g_seen_name = row->name;
  }

  if (g_calls == 0) {
    g_first = row->index;
    g_id = row->widget->id;
  }

  if (row->widget->hovered || row->widget->focused) {
    g_hovered = row->widget->hovered;
    g_pressed = row->widget->pressed;
    g_focused = row->widget->focused;
    g_state = row->widget->state;
  }

  g_calls++;
}

//
//
//

static void stub_rect(void *userdata, cheese_corners_t corners, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)corners;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .draw_rect = stub_rect,
    .flush_deferred = stub,
    .flush_draws = stub,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

static i32 frame(cheese_t *cheese, arena_t *arena, cheese_state_t *scroll,
                 cheese_input_t input) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  i32 clicked = cheese_list(cheese, null, (cheese_semantics_t){.key = "list"},
                            0.0f, 0.0f, 100.0f, 60.0f, cheese_val_state(scroll),
                            100, 20.0f, item, null);
  cheese_end(cheese);
  return clicked;
}

//
//
//

static i32 frame_stepped(cheese_t *cheese, arena_t *arena,
                         cheese_state_t *scroll, cheese_input_t input) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  cheese_style_t stepped = {0};
  cheese_list_set_wheel_step(cheese, &stepped, 17.0f);
  cheese_style_class_register(cheese, "stepped", stepped);
  i32 clicked = cheese_list(
      cheese, "stepped", (cheese_semantics_t){.key = "list"}, 0.0f, 0.0f,
      100.0f, 60.0f, cheese_val_state(scroll), 100, 20.0f, item, null);
  cheese_end(cheese);
  return clicked;
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_state_t *scroll = cheese_state_f32(cheese.store, "scroll", 0.0f);

  g_calls = 0;
  g_first = -1;
  frame(&cheese, arena, scroll,
        (cheese_input_t){.mouse_x = 500.0f, .mouse_y = 500.0f});
  assert(g_first == 0 && g_calls == 3 && "only the visible rows draw");
  assert(cheese_state_get_f32(scroll) == 0.0f);
  assert(g_id != 0 && g_state == 0 &&
         "a row scope carries its widget identity");
  b32 found_custom_name = false;
  for (u64 i = 0; i < cheese_semantics_count(&cheese); i++) {
    cheese_semantics_node_t *node = cheese_semantics_at(&cheese, i);
    if (node && node->role == CHEESE_ROLE_LIST_ITEM && node->name &&
        strcmp(node->name, "first row") == 0) {
      found_custom_name = true;
      break;
    }
  }
  assert(found_custom_name && "a callback can replace a row's semantics name");

  g_calls = 0;
  g_first = -1;
  cheese_input_t wheel = {
      .mouse_x = 50.0f, .mouse_y = 30.0f, .scroll_y = -1.0f};
  frame(&cheese, arena, scroll, wheel);
  assert(cheese_state_get_f32(scroll) == 60.0f && "the wheel scrolls");
  assert(g_first == 3 && "virtualization follows the offset");

  g_calls = 0;
  g_hovered = false;
  g_pressed = false;
  g_focused = false;
  g_state = 0;
  g_id = 0;
  cheese_input_t press = {
      .mouse_x = 50.0f,
      .mouse_y = 30.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  i32 clicked = frame(&cheese, arena, scroll, press);
  assert(clicked == 4 && "clicking a row returns its index");
  assert(g_hovered && g_pressed && (g_state & CHEESE_STATE_HOVERED) &&
         (g_state & CHEESE_STATE_PRESSED) &&
         "the callback sees the row hovered and pressed state");

  cheese_input_t tab = {.key_event_count = 1};
  tab.key_events[0] =
      (cheese_key_event_t){.key = CHEESE_KEY_TAB, .codepoint = 0, .mods = 0};
  frame(&cheese, arena, scroll, tab);
  assert(cheese.focus_id != 0 && "tab focuses the first visible row");

  g_calls = 0;
  g_focused = false;
  g_state = 0;
  u64 focused = cheese.focus_id;
  cheese_input_t enter = {.key_event_count = 1};
  enter.key_events[0] =
      (cheese_key_event_t){.key = CHEESE_KEY_ENTER, .codepoint = 0, .mods = 0};
  clicked = frame(&cheese, arena, scroll, enter);
  assert(clicked == 3 && "enter activates the focused row");
  assert(cheese.focus_id == focused && "focus stays on the row");
  assert(g_focused && (g_state & CHEESE_STATE_FOCUSED) &&
         "the callback sees the row focused state");

  cheese_state_set_f32(scroll, 0.0f);
  cheese_input_t wheel2 = {
      .mouse_x = 50.0f, .mouse_y = 30.0f, .scroll_y = -1.0f};
  frame_stepped(&cheese, arena, scroll, wheel2);
  assert(cheese_state_get_f32(scroll) == 17.0f &&
         "the list/wheel_step prop sets the wheel step");

  cheese_state_set_f32(scroll, 1900.0f);
  cheese_input_t fling = {
      .mouse_x = 50.0f, .mouse_y = 30.0f, .scroll_y = -1.0f};
  frame(&cheese, arena, scroll, fling);
  assert(cheese_state_get_f32(scroll) == 1940.0f && "scroll clamps to content");

  arena_free(arena);
  return 0;
}
