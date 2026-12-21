/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

#define ROWS 5
#define ROW_X 10.0f
#define ROW_Y 100.0f
#define ROW_W 200.0f
#define ROW_H 20.0f
#define THRESHOLD 6.0f

/***********************************/

static void stub(void *userdata) { (void)userdata; }

static void stub_draw(cheese_t *cheese, void *userdata) {
  (void)cheese;
  (void)userdata;
}

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

static cheese_input_t g_input;

static cheese_drag_reorder_t g_drag;

//
//
//

static b32 step(cheese_t *cheese, arena_t *arena, i32 first, i32 count,
                f32 scroll) {
  cheese_begin(cheese, arena, null, &g_renderer, g_input, 0.016f);
  for (i32 i = first; i < first + count; i++)
    cheese_drag_reorder_row(cheese, &g_drag, i, ROWS, ROW_X,
                            ROW_Y + (f32)i * ROW_H - scroll, ROW_W, ROW_H);
  b32 moved = cheese_drag_reorder_frame(cheese, &g_drag, THRESHOLD);
  cheese_end(cheese);
  return moved;
}

static b32 rows(cheese_t *cheese, arena_t *arena) {
  return step(cheese, arena, 0, ROWS, 0.0f);
}

static b32 press(cheese_t *cheese, arena_t *arena, f32 x, f32 y) {
  g_input = (cheese_input_t){
      .mouse_x = x, .mouse_y = y, .mouse_buttons = CHEESE_MOUSE_LEFT};
  return rows(cheese, arena);
}

static b32 move(cheese_t *cheese, arena_t *arena, f32 x, f32 y) {
  g_input = (cheese_input_t){
      .mouse_x = x, .mouse_y = y, .mouse_buttons = CHEESE_MOUSE_LEFT};
  return rows(cheese, arena);
}

static b32 release(cheese_t *cheese, arena_t *arena, f32 x, f32 y) {
  g_input = (cheese_input_t){.mouse_x = x, .mouse_y = y, .mouse_buttons = 0};
  return rows(cheese, arena);
}

static b32 variable_rows(cheese_t *cheese, arena_t *arena,
                         cheese_drag_reorder_t *state, const f32 *offsets,
                         i32 first, i32 count, f32 scroll) {
  cheese_begin(cheese, arena, null, &g_renderer, g_input, 0.016f);
  cheese_drag_reorder_set_offsets(state, count, offsets);
  for (i32 i = first; i < count; i++)
    cheese_drag_reorder_row(cheese, state, i, count, ROW_X,
                            ROW_Y + offsets[i] - scroll, ROW_W,
                            offsets[i + 1] - offsets[i]);
  b32 moved = cheese_drag_reorder_frame(cheese, state, THRESHOLD);
  cheese_end(cheese);
  return moved;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_drag_reorder_row(null, &g_drag, 0, ROWS, 0, 0, 10, 10);
  assert(!cheese_drag_reorder_frame(null, &g_drag, THRESHOLD));
  cheese_drag_reorder_row(&cheese, null, 0, ROWS, 0, 0, 10, 10);
  assert(!cheese_drag_reorder_frame(&cheese, null, THRESHOLD));
  assert(!cheese_drag_reorder_frame(&cheese, &g_drag, THRESHOLD) &&
         "an idle pattern never commits");

  g_input = (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 110.0f};
  assert(!rows(&cheese, arena) && !g_drag.down);
  assert(cheese.cursor_request == CHEESE_CURSOR_HAND &&
         "hovering a row shows the hand");

  assert(!press(&cheese, arena, 50.0f, 110.0f));
  assert(g_drag.down && g_drag.source == 0 && !g_drag.dragging &&
         "a press on a row arms it without dragging");
  assert(g_drag.grab_x == 40.0f && g_drag.grab_y == 10.0f &&
         "the press offset is kept for the ghost");

  assert(cheese.cursor_request == CHEESE_CURSOR_GRABBING &&
         "holding a row shows the grabbing hand");

  assert(!move(&cheese, arena, 50.0f, 113.0f));
  assert(!g_drag.dragging && "a move under the threshold does not drag");
  assert(!release(&cheese, arena, 50.0f, 113.0f));
  assert(!g_drag.down && !g_drag.dragging && "a click is not a move");

  assert(!press(&cheese, arena, 50.0f, 110.0f));
  assert(!move(&cheese, arena, 50.0f, 150.0f));
  assert(g_drag.dragging && "passing the threshold starts the drag");
  assert(g_drag.ghost_x == 10.0f && g_drag.ghost_y == 140.0f &&
         "the ghost follows the pointer by the press offset");
  assert(g_drag.ghost_w == ROW_W && g_drag.ghost_h == ROW_H);
  assert(g_drag.target == 3 && "the ghost centre picks the insertion gap");
  assert(g_drag.gap_y == 160.0f && g_drag.gap_x == ROW_X &&
         g_drag.gap_w == ROW_W && "the indicator sits on the gap");

  assert(release(&cheese, arena, 50.0f, 150.0f));
  assert(g_drag.dropped && g_drag.move_from == 0 && g_drag.move_to == 2 &&
         "a drop below the source shifts the destination by one");
  assert(!g_drag.down && !g_drag.dragging);

  assert(!press(&cheese, arena, 50.0f, 150.0f));
  assert(g_drag.source == 2);
  assert(!move(&cheese, arena, 50.0f, 105.0f));
  assert(g_drag.target == 0 && "dragging above the first row clamps to gap 0");
  assert(release(&cheese, arena, 50.0f, 105.0f));
  assert(g_drag.move_from == 2 && g_drag.move_to == 0 &&
         "a move upward needs no index shift");

  assert(!press(&cheese, arena, 50.0f, 130.0f));
  assert(!move(&cheese, arena, 50.0f, 138.0f));
  assert(!release(&cheese, arena, 50.0f, 138.0f) &&
         "dropping into its own slot below is not a move");
  assert(!g_drag.dropped);

  assert(!press(&cheese, arena, 50.0f, 170.0f));
  assert(!move(&cheese, arena, 50.0f, 190.0f));
  assert(release(&cheese, arena, 50.0f, 260.0f));
  assert(g_drag.target == ROWS &&
         "dragging past the last row clamps to the end");
  assert(g_drag.move_from == 3 && g_drag.move_to == ROWS - 1);

  assert(!press(&cheese, arena, 50.0f, 110.0f));
  assert(!move(&cheese, arena, 50.0f, 150.0f));
  g_input.key_event_count = 1;
  g_input.key_events[0] = (cheese_key_event_t){.key = CHEESE_KEY_ESCAPE};
  assert(!rows(&cheese, arena) && "escape cancels without a move");
  assert(!g_drag.down && !g_drag.dragging);
  g_input.key_event_count = 0;
  assert(!release(&cheese, arena, 50.0f, 150.0f));
  assert(!g_drag.dropped && "a cancelled drag never commits");

  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 90.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!step(&cheese, arena, 2, 3, 60.0f));
  assert(g_drag.down && g_drag.source == 2 &&
         "a scrolled, culled list still arms the pressed row");
  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 130.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!step(&cheese, arena, 2, 3, 60.0f));
  assert(g_drag.target == ROWS &&
         "the gap maths follow the first drawn row, not row zero");
  g_input =
      (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 130.0f, .mouse_buttons = 0};
  assert(step(&cheese, arena, 2, 3, 60.0f));
  assert(g_drag.move_from == 2 && g_drag.move_to == ROWS - 1);

  cheese_drag_reorder_t var = {0};
  const f32 offsets[5] = {0.0f, 10.0f, 30.0f, 90.0f, 100.0f};
  cheese_drag_reorder_set_offsets(null, 4, offsets);
  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 105.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!variable_rows(&cheese, arena, &var, offsets, 0, 4, 0.0f));
  assert(var.down && var.source == 0 && var.row_h == 10.0f &&
         "variable row press records the real row rect");
  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 170.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!variable_rows(&cheese, arena, &var, offsets, 0, 4, 0.0f));
  assert(var.dragging && var.ghost_h == 10.0f &&
         "the variable ghost keeps the source row height");
  assert(var.target == 3 && var.gap_y == 190.0f &&
         "uneven rows resolve the nearest insertion gap and gap line");
  g_input =
      (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 170.0f, .mouse_buttons = 0};
  assert(variable_rows(&cheese, arena, &var, offsets, 0, 4, 0.0f));
  assert(var.move_from == 0 && var.move_to == 2 &&
         "variable-row drops share the post-removal destination rule");

  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 150.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!variable_rows(&cheese, arena, &var, offsets, 0, 4, 0.0f));
  assert(var.source == 2 && var.row_h == 60.0f);
  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 0.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!variable_rows(&cheese, arena, &var, offsets, 0, 4, 0.0f));
  assert(var.target == 0 && var.gap_y == 100.0f &&
         "a tall row dragged above the list clamps to gap zero");
  g_input =
      (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 0.0f, .mouse_buttons = 0};
  assert(variable_rows(&cheese, arena, &var, offsets, 0, 4, 0.0f));
  assert(var.move_from == 2 && var.move_to == 0);

  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 125.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!variable_rows(&cheese, arena, &var, offsets, 2, 4, 70.0f));
  assert(var.down && var.source == 3 && var.base_index == 2 &&
         "a scrolled variable list records its first visible row");
  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 10.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  assert(!variable_rows(&cheese, arena, &var, offsets, 2, 4, 70.0f));
  assert(var.target == 0 && var.gap_y == 30.0f &&
         "variable gap maths follow the first drawn row's offsets");
  g_input =
      (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 10.0f, .mouse_buttons = 0};
  assert(variable_rows(&cheese, arena, &var, offsets, 2, 4, 70.0f));
  assert(var.move_from == 3 && var.move_to == 0);

  g_input = (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 50.0f};
  cheese_begin(&cheese, arena, null, &g_renderer, g_input, 0.016f);
  cheese_overlay_passthrough(&cheese, 40.0f, 40.0f, 40.0f, 40.0f, stub_draw,
                             null);
  cheese_end(&cheese);
  cheese_begin(&cheese, arena, null, &g_renderer, g_input, 0.016f);
  assert(!cheese.overlay_blocked && cheese.mouse_x == 50.0f &&
         "a passthrough overlay leaves the pointer it follows alone");
  cheese_end(&cheese);

  cheese_begin(&cheese, arena, null, &g_renderer, g_input, 0.016f);
  cheese_overlay(&cheese, 40.0f, 40.0f, 40.0f, 40.0f, stub_draw, null);
  cheese_end(&cheese);
  cheese_begin(&cheese, arena, null, &g_renderer, g_input, 0.016f);
  assert(cheese.overlay_blocked && "a plain overlay still blocks beneath it");
  cheese_end(&cheese);

  arena_free(arena);
  return 0;
}
