/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/state.h>

#include <cheese/widgets/splitter.h>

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

static cheese_cursor_t g_cursor = CHEESE_CURSOR_DEFAULT;

static void cursor_cb(void *userdata, cheese_cursor_t cursor) {
  (void)userdata;
  g_cursor = cursor;
}

//
//
//

static void step(cheese_t *cheese, arena_t *arena, cheese_input_t input,
                 cheese_splitter_t *state, cheese_splitter_axis_t axis, f32 x,
                 f32 y, f32 w, f32 h, cheese_value_t offset) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  cheese_splitter(cheese, null, state, (cheese_semantics_t){.key = "split"},
                  axis, x, y, w, h, offset, 80.0f, 300.0f);
  cheese_end(cheese);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_set_cursor_callback(&cheese, cursor_cb, null);

  cheese_state_t *split = cheese_state_f32(cheese.store, "split", 200.0f);
  assert(split && "the split offset state is created");
  cheese_value_t offset = cheese_val_state(split);

  cheese_input_t base = {.window_w = 800.0f, .window_h = 600.0f};

  cheese_splitter_t state = {0};

  step(&cheese, arena, base, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(!state.dragging && "an idle splitter is not dragging");
  assert(cheese_state_get_f32(split) == 200.0f &&
         "an idle splitter leaves the offset alone");
  assert(cheese.active_id == 0 && "an idle splitter captures nothing");

  cheese_input_t hover = base;
  hover.mouse_x = 103.0f;
  hover.mouse_y = 150.0f;
  step(&cheese, arena, hover, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(g_cursor == CHEESE_CURSOR_RESIZE_EW &&
         "a hover requests the resize cursor");
  assert(!state.dragging && "a hover does not drag");

  cheese_input_t press = hover;
  press.mouse_buttons = CHEESE_MOUSE_LEFT;
  step(&cheese, arena, press, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(state.dragging && "a press starts the drag");
  assert(cheese.active_id != 0 && "the drag captures the pointer");
  assert(cheese_state_get_f32(split) == 200.0f &&
         "a press without motion keeps the offset");

  cheese_input_t drag = press;
  drag.mouse_x = 143.0f;
  step(&cheese, arena, drag, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(cheese_state_get_f32(split) == 240.0f &&
         "a drag writes the offset delta");
  assert(g_cursor == CHEESE_CURSOR_RESIZE_EW &&
         "a held drag keeps the resize cursor");

  drag.mouse_x = 1000.0f;
  step(&cheese, arena, drag, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(cheese_state_get_f32(split) == 300.0f && "the offset clamps at max");

  drag.mouse_x = -200.0f;
  step(&cheese, arena, drag, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(cheese_state_get_f32(split) == 80.0f && "the offset clamps at min");

  cheese_input_t release = base;
  release.mouse_x = 400.0f;
  release.mouse_y = 300.0f;
  step(&cheese, arena, release, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(!state.dragging && "the release ends the drag");
  assert(cheese.active_id == 0 && "the release drops the capture");
  assert(cheese_state_get_f32(split) == 80.0f &&
         "the release keeps the dragged offset");
  assert(g_cursor == CHEESE_CURSOR_DEFAULT &&
         "the resize cursor ends with the drag");

  cheese_input_t outside = base;
  outside.mouse_x = 400.0f;
  outside.mouse_y = 300.0f;
  outside.mouse_buttons = CHEESE_MOUSE_LEFT;
  step(&cheese, arena, outside, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(!state.dragging && "a press outside the divider does not drag");
  assert(cheese.active_id == 0 &&
         "a press outside the divider captures nothing");

  cheese_input_t ns_hover = base;
  ns_hover.mouse_x = 110.0f;
  ns_hover.mouse_y = 13.0f;
  step(&cheese, arena, ns_hover, &state, CHEESE_SPLITTER_NS, 10.0f, 10.0f,
       200.0f, 6.0f, offset);
  assert(g_cursor == CHEESE_CURSOR_RESIZE_NS &&
         "a vertical hover requests the vertical resize cursor");

  cheese_input_t ns_press = ns_hover;
  ns_press.mouse_buttons = CHEESE_MOUSE_LEFT;
  step(&cheese, arena, ns_press, &state, CHEESE_SPLITTER_NS, 10.0f, 10.0f,
       200.0f, 6.0f, offset);
  assert(state.dragging && "a press on the horizontal divider starts the drag");

  cheese_input_t ns_drag = ns_press;
  ns_drag.mouse_y = 53.0f;
  step(&cheese, arena, ns_drag, &state, CHEESE_SPLITTER_NS, 10.0f, 10.0f,
       200.0f, 6.0f, offset);
  assert(cheese_state_get_f32(split) == 120.0f &&
         "a vertical drag writes the offset delta");

  step(&cheese, arena, release, &state, CHEESE_SPLITTER_NS, 10.0f, 10.0f,
       200.0f, 6.0f, offset);
  assert(!state.dragging && "the vertical drag ends on release");

  cheese_input_t zero_press = ns_press;
  step(&cheese, arena, zero_press, &state, CHEESE_SPLITTER_EW, 100.0f, 50.0f,
       0.0f, 200.0f, offset);
  assert(!state.dragging && "a zero-width divider does nothing");
  assert(cheese.active_id == 0 && "a zero-width divider captures nothing");

  step(&cheese, arena, press, null, CHEESE_SPLITTER_EW, 100.0f, 50.0f, 6.0f,
       200.0f, offset);
  assert(cheese_state_get_f32(split) == 120.0f &&
         "a null state draws nothing and writes nothing");

  arena_free(arena);
  return 0;
}
