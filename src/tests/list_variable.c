/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/state.h>

#include <cheese/widgets/list.h>

/***********************************/

#define ROW_MAX 8

static i32 g_first;
static i32 g_last;
static u32 g_calls;
static f32 g_h[ROW_MAX];

static const f32 g_offsets[5] = {0.0f, 10.0f, 30.0f, 90.0f, 100.0f};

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

static void item(cheese_t *cheese, i32 index, cheese_rect_t row, b32 hovered,
                 void *userdata) {
  (void)cheese;
  (void)hovered;
  (void)userdata;
  if (g_calls == 0)
    g_first = index;
  g_last = index;
  if (index >= 0 && index < ROW_MAX)
    g_h[index] = (f32)row.h;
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

static void reset(void) {
  g_calls = 0;
  g_first = -1;
  g_last = -1;
  for (i32 i = 0; i < ROW_MAX; i++)
    g_h[i] = 0.0f;
}

//
//
//

static i32 frame(cheese_t *cheese, arena_t *arena, cheese_state_t *scroll,
                 cheese_input_t input) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  assert(cheese_list_variable(cheese, null, (cheese_semantics_t){.key = "bad"},
                              0.0f, 0.0f, 100.0f, 60.0f,
                              cheese_val_state(scroll), 4, null, item,
                              null) == -1 &&
         "a null offset table is rejected");
  assert(cheese_list_variable(cheese, null, (cheese_semantics_t){.key = "bad"},
                              0.0f, 0.0f, 100.0f, 60.0f,
                              cheese_val_state(scroll), 0, g_offsets, item,
                              null) == -1 &&
         "an empty list is rejected");
  i32 clicked = cheese_list_variable(
      cheese, null, (cheese_semantics_t){.key = "list"}, 0.0f, 0.0f, 100.0f,
      60.0f, cheese_val_state(scroll), 4, g_offsets, item, null);
  cheese_end(cheese);
  return clicked;
}

//
//
//

static i32 frame_uniform(cheese_t *cheese, arena_t *arena,
                         cheese_state_t *scroll, cheese_input_t input) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  i32 clicked = cheese_list(
      cheese, null, (cheese_semantics_t){.key = "uniform"}, 0.0f, 0.0f, 100.0f,
      60.0f, cheese_val_state(scroll), 100, 20.0f, item, null);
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

  reset();
  frame(&cheese, arena, scroll, (cheese_input_t){0});
  assert(g_first == 0 && g_last == 2 && g_calls == 3 &&
         "only the rows above the viewport bottom draw");
  assert(g_h[0] == 10.0f && g_h[1] == 20.0f && g_h[2] == 60.0f &&
         "every row keeps its own height");

  reset();
  cheese_input_t wheel = {
      .mouse_x = 50.0f, .mouse_y = 30.0f, .scroll_y = -1.0f};
  frame(&cheese, arena, scroll, wheel);
  assert(cheese_state_get_f32(scroll) == 15.0f &&
         "the variable wheel step is a quarter viewport");
  assert(g_first == 1 && g_last == 2 && g_calls == 2 &&
         "virtualization follows the offsets");

  reset();
  cheese_input_t tall = {
      .mouse_x = 50.0f, .mouse_y = 30.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(frame(&cheese, arena, scroll, tall) == 2 &&
         "a click inside the tall row maps to it");

  reset();
  frame(&cheese, arena, scroll,
        (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 2.0f});
  reset();
  cheese_input_t thin = {
      .mouse_x = 50.0f, .mouse_y = 2.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(frame(&cheese, arena, scroll, thin) == 1 &&
         "a click inside the short row maps to it");

  cheese_state_set_f32(scroll, 1000.0f);
  reset();
  frame(&cheese, arena, scroll, wheel);
  assert(cheese_state_get_f32(scroll) == 40.0f &&
         "scroll clamps to the offset table's content height");
  assert(g_first == 2 && g_last == 3 && g_calls == 2 &&
         "the last two rows draw at the clamp");
  assert(g_h[2] == 60.0f && g_h[3] == 10.0f);

  cheese_state_set_f32(scroll, 0.0f);
  reset();
  frame_uniform(&cheese, arena, scroll, (cheese_input_t){0});
  assert(g_first == 0 && g_last == 2 && g_calls == 3 &&
         "the uniform path is unchanged");

  cheese_state_set_f32(scroll, 40.0f);
  reset();
  frame_uniform(&cheese, arena, scroll, (cheese_input_t){0});
  assert(g_first == 2 && g_last == 4 && g_calls == 3 &&
         "the uniform path keeps its division-based window");

  arena_free(arena);
  return 0;
}
