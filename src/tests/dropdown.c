/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/layout.h>
#include <cheese/core/state.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/widgets/dropdown.h>

/***********************************/

typedef struct {
  f32 x, y, w, h;
  cheese_color_t color;
} rect_t;

static rect_t g_rects[128];
static u32 g_rect_count;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  if (g_rect_count < 128)
    g_rects[g_rect_count++] = (rect_t){x, y, w, h, color};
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

static const cstr *g_items[] = {"One", "Two", "Three"};

static u32 g_mark_calls;
static b32 g_mark_active;
static cheese_rect_t g_mark_rect;

static b32 test_mark(cheese_t *cheese, const cheese_mark_ctx_t *ctx,
                     void *userdata) {
  (void)cheese;
  assert(userdata == (void *)0x1);
  g_mark_calls++;
  g_mark_active = ctx->active;
  g_mark_rect =
      cheese_rect_from_f32(cheese_rect_f(ctx->x, ctx->y, ctx->w, ctx->h));
  return true;
}

static u32 g_row_calls;
static cheese_rect_t g_row_rect;
static u32 g_row_state;

static b32 test_row(cheese_t *cheese, const cheese_dropdown_item_t *item,
                    cheese_rect_t row, u32 state, void *userdata) {
  (void)cheese;
  assert(item->userdata == (void *)0x2);
  assert(userdata == (void *)0x2);
  g_row_calls++;
  g_row_rect = row;
  g_row_state = state;
  return true;
}

static i32 frame(cheese_t *cheese, arena_t *frame_arena,
                 cheese_state_t *selected, cheese_popup_t *state,
                 cheese_input_t input) {
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);
  i32 value = cheese_dropdown(
      cheese, null, (cheese_semantics_t){.key = "dd"}, 0.0f, 0.0f, 100.0f,
      20.0f, cheese_val_state(selected), g_items, 3, state, null);
  cheese_end(cheese);
  return value;
}

static i32 frame_items(cheese_t *cheese, arena_t *frame_arena,
                       cheese_state_t *selected, cheese_popup_t *state,
                       cheese_input_t input, const cstr *classes,
                       const cheese_style_t *style,
                       const cheese_dropdown_item_t *items, u32 count, f32 y,
                       f32 h) {
  cheese_begin(cheese, frame_arena, null, &g_renderer, input, 0.016f);
  if (style)
    cheese_style_class_register(cheese, classes, *style);
  i32 value = cheese_dropdown_ex(
      cheese, classes, (cheese_semantics_t){.key = "ddx"}, 0.0f, y, 100.0f, h,
      cheese_val_state(selected), items, count, state, null);
  cheese_end(cheese);
  return value;
}

int main(void) {
  arena_t *frame_arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame_arena);
  cheese_state_t *selected = cheese_state_i32(cheese.store, "sel", 0);
  cheese_popup_t state = {0};

  cheese_input_t press_trigger = {
      .mouse_x = 5.0f,
      .mouse_y = 10.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  frame(&cheese, frame_arena, selected, &state, press_trigger);
  assert(state.open && "a click on the trigger opens the dropdown");

  cheese_input_t release = {.mouse_x = 5.0f, .mouse_y = 10.0f};
  frame(&cheese, frame_arena, selected, &state, release);
  assert(state.open && "releasing keeps it open");

  cheese_input_t press_item = {
      .mouse_x = 50.0f,
      .mouse_y = 84.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  frame(&cheese, frame_arena, selected, &state, press_item);
  assert(!state.open && "clicking an item closes the dropdown");
  assert(cheese_state_get_i32(selected) == 2 && "the item writes the state");

  frame(&cheese, frame_arena, selected, &state, release);
  frame(&cheese, frame_arena, selected, &state, press_trigger);
  assert(state.open && "reopens");
  frame(&cheese, frame_arena, selected, &state, release);

  cheese_input_t escape = {.mouse_x = 5.0f, .mouse_y = 10.0f};
  escape.key_event_count = 1;
  escape.key_events[0] = (cheese_key_event_t){.key = CHEESE_KEY_ESCAPE};
  frame(&cheese, frame_arena, selected, &state, escape);
  assert(!state.open && "escape closes the dropdown");

  cheese_state_t *row_selected = cheese_state_i32(cheese.store, "row_sel", 0);
  cheese_popup_t mark_state = {0};
  cheese_popup_t row_popup = {0};

  cheese_style_t mark_style = cheese_style_new();
  cheese_dropdown_set_chevron(
      &cheese, &mark_style,
      (cheese_mark_painter_t){.draw = test_mark, .userdata = (void *)0x1});

  cheese_input_t center = {.mouse_x = 50.0f, .mouse_y = 50.0f};
  g_mark_calls = 0;
  frame_items(&cheese, frame_arena, row_selected, &mark_state, center,
              "mark-dd", &mark_style, null, 0, 0.0f, 20.0f);
  assert(g_mark_calls == 1 && !g_mark_active &&
         "the chevron mark painter draws the closed chevron");
  assert(g_mark_rect.x == 80 && g_mark_rect.y == 4 && g_mark_rect.w == 12 &&
         g_mark_rect.h == 12 && "the mark rect is inset in the trigger");

  g_mark_calls = 0;
  frame_items(&cheese, frame_arena, row_selected, &mark_state, press_trigger,
              "mark-dd", &mark_style, null, 0, 0.0f, 20.0f);
  assert(mark_state.open && g_mark_calls == 1 && g_mark_active &&
         "opening calls the mark painter with active true");
  frame_items(&cheese, frame_arena, row_selected, &mark_state, center,
              "mark-dd", &mark_style, null, 0, 0.0f, 20.0f);

  cheese_dropdown_item_t rows[4] = {
      {.label = "One"},
      {.label = "", .separator = true},
      {.label = "Disabled", .disabled = true},
      {.label = "Custom", .draw = test_row, .userdata = (void *)0x2},
  };
  frame_items(&cheese, frame_arena, row_selected, &row_popup, center, null,
              null, rows, 4, 0.0f, 20.0f);
  frame_items(&cheese, frame_arena, row_selected, &row_popup, press_trigger,
              null, null, rows, 4, 0.0f, 20.0f);
  assert(row_popup.open && "descriptor dropdown opens");

  g_row_calls = 0;
  frame_items(&cheese, frame_arena, row_selected, &row_popup, release, null,
              null, rows, 4, 0.0f, 20.0f);
  assert(g_row_calls == 1 && g_row_rect.y == 96 && g_row_rect.x == 4 &&
         "the custom row callback gets the inner content rect");
  assert((g_row_state & CHEESE_STATE_HOVERED) == 0 &&
         "an unhovered row carries no hovered state");

  cheese_input_t click_disabled = {
      .mouse_x = 50.0f,
      .mouse_y = 84.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  frame_items(&cheese, frame_arena, row_selected, &row_popup, click_disabled,
              null, null, rows, 4, 0.0f, 20.0f);
  assert(row_popup.open && cheese_state_get_i32(row_selected) == 0 &&
         "a disabled row cannot be chosen");
  frame_items(&cheese, frame_arena, row_selected, &row_popup, release, null,
              null, rows, 4, 0.0f, 20.0f);

  cheese_input_t click_separator = {
      .mouse_x = 50.0f,
      .mouse_y = 60.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  frame_items(&cheese, frame_arena, row_selected, &row_popup, click_separator,
              null, null, rows, 4, 0.0f, 20.0f);
  assert(row_popup.open && cheese_state_get_i32(row_selected) == 0 &&
         "a separator row cannot be chosen");
  frame_items(&cheese, frame_arena, row_selected, &row_popup, release, null,
              null, rows, 4, 0.0f, 20.0f);

  cheese_input_t click_custom = {
      .mouse_x = 50.0f,
      .mouse_y = 108.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  frame_items(&cheese, frame_arena, row_selected, &row_popup, click_custom,
              null, null, rows, 4, 0.0f, 20.0f);
  assert(!row_popup.open && cheese_state_get_i32(row_selected) == 3 &&
         "a custom row still selects and closes");

  cheese_state_t *scroll_sel = cheese_state_i32(cheese.store, "scroll_sel", 0);
  cheese_popup_t scroll_popup = {0};
  cheese_style_t scroll_style = cheese_style_new();
  cheese_style_set_bg_color(&scroll_style, 0xFF222222);
  cheese_dropdown_set_panel_max_height(&cheese, &scroll_style, 30.0f);

  cheese_input_t tall_window = {
      .mouse_x = 5.0f,
      .mouse_y = 40.0f,
      .window_w = 400.0f,
      .window_h = 60.0f,
  };
  frame_items(&cheese, frame_arena, scroll_sel, &scroll_popup, tall_window,
              "scroll-dd", &scroll_style, rows, 4, 30.0f, 20.0f);
  g_rect_count = 0;
  cheese_input_t open_scroll = {
      .mouse_x = 5.0f,
      .mouse_y = 40.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
      .window_w = 400.0f,
      .window_h = 60.0f,
  };
  frame_items(&cheese, frame_arena, scroll_sel, &scroll_popup, open_scroll,
              "scroll-dd", &scroll_style, rows, 4, 30.0f, 20.0f);
  assert(scroll_popup.open && "the max-height dropdown opens");
  b32 flipped = false;
  for (u32 i = 0; i < g_rect_count; i++)
    if (g_rects[i].x == 0.0f && g_rects[i].y == 0.0f &&
        g_rects[i].w == 100.0f && g_rects[i].h == 30.0f &&
        g_rects[i].color == 0xFF222222)
      flipped = true;
  assert(flipped && "a panel that cannot fit below flips above the trigger");

  cheese_input_t wheel = {
      .mouse_x = 5.0f,
      .mouse_y = 10.0f,
      .scroll_y = -1.0f,
      .window_w = 400.0f,
      .window_h = 60.0f,
  };
  frame_items(&cheese, frame_arena, scroll_sel, &scroll_popup, wheel,
              "scroll-dd", &scroll_style, rows, 4, 30.0f, 20.0f);
  assert(scroll_popup.scroll > 70.0f && scroll_popup.scroll < 73.0f &&
         "the wheel scrolls a max-height panel");

  arena_free(frame_arena);
  return 0;
}
