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

#include <cheese/widgets/tabs.h>

/***********************************/

typedef struct {
  f32 x, y, w, h;
  cheese_corners_t radius;
  cheese_color_t color;
} rect_t;

static rect_t g_rects[64];
static u32 g_rect_count;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  if (g_rect_count < 64)
    g_rects[g_rect_count++] = (rect_t){x, y, w, h, radius, color};
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
};

static u32 g_content_calls;
static cheese_rect_t g_content_rect;
static u32 g_content_state;

static b32 test_tab_content(cheese_t *cheese, const cheese_tab_item_t *item,
                            cheese_rect_t content, u32 state, void *userdata) {
  (void)cheese;
  assert(item->userdata == (void *)0x1);
  assert(userdata == (void *)0x1);
  g_content_calls++;
  g_content_rect = content;
  g_content_state = state;
  return true;
}

static u32 g_indicator_calls;
static cheese_rect_t g_indicator_rect;
static cheese_color_t g_indicator_color;
static b32 g_indicator_active;

static b32 test_indicator(cheese_t *cheese, const cheese_mark_ctx_t *ctx,
                          void *userdata) {
  (void)cheese;
  assert(userdata == (void *)0x2);
  g_indicator_calls++;
  g_indicator_rect =
      cheese_rect_from_f32(cheese_rect_f(ctx->x, ctx->y, ctx->w, ctx->h));
  g_indicator_color = ctx->color;
  g_indicator_active = ctx->active;
  return true;
}

static i32 frame_items(cheese_t *cheese, arena_t *arena,
                       cheese_state_t *selected, cheese_input_t input,
                       const cstr *classes, const cheese_style_t *style,
                       const cheese_tab_item_t *items, u32 count) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  if (style)
    cheese_style_class_register(cheese, classes, *style);
  i32 value = cheese_tab_bar_ex(
      cheese, classes, (cheese_semantics_t){.key = "tabs-ex"}, 0.0f, 0.0f, 0.0f,
      30.0f, cheese_val_state(selected), items, count, null);
  cheese_end(cheese);
  return value;
}

static const cstr *g_labels[] = {"One", "Two", "Three"};

static i32 frame(cheese_t *cheese, arena_t *arena, cheese_state_t *selected,
                 cheese_input_t input) {
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.016f);
  i32 value = cheese_tab_bar(cheese, null, (cheese_semantics_t){.key = "tabs"},
                             0.0f, 0.0f, 200.0f, 30.0f,
                             cheese_val_state(selected), g_labels, 3, null);
  cheese_end(cheese);
  return value;
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_state_t *selected = cheese_state_i32(cheese.store, "tab", 0);

  cheese_input_t click = {
      .mouse_x = 100.0f,
      .mouse_y = 15.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  i32 value = frame(&cheese, arena, selected, click);
  assert(value == 1 && "clicking a tab selects it");
  assert(cheese_state_get_i32(selected) == 1 && "the selection is written");

  frame(&cheese, arena, selected, (cheese_input_t){0});

  cheese_input_t click2 = {
      .mouse_x = 166.0f,
      .mouse_y = 15.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  value = frame(&cheese, arena, selected, click2);
  assert(value == 2 && "the third tab selects");

  cheese_state_t *custom_sel = cheese_state_i32(cheese.store, "custom_tab", 0);
  cheese_tab_item_t items[2] = {
      {.label = "Left", .draw = test_tab_content, .userdata = (void *)0x1},
      {.label = "Right"},
  };
  cheese_style_t pad_style = cheese_style_new();
  cheese_tabs_set_tab_min_width(&cheese, &pad_style, 100.0f);
  cheese_style_set_padding(&pad_style, 10.0f, 0.0f, 0.0f, 30.0f);

  cheese_input_t away = {.mouse_x = 300.0f, .mouse_y = 150.0f};
  g_content_calls = 0;
  frame_items(&cheese, arena, custom_sel, away, "tab-pad", &pad_style, items,
              2);
  assert(g_content_calls == 1 && "the per-tab content callback runs once");
  assert(g_content_rect.x == 10 && g_content_rect.w == 60 &&
         "both left and right tab padding are honoured");
  assert((g_content_state & CHEESE_STATE_CHECKED) != 0 &&
         "the selected tab passes CHECKED to its content painter");

  cheese_input_t click_right = {
      .mouse_x = 150.0f,
      .mouse_y = 15.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };
  value = frame_items(&cheese, arena, custom_sel, click_right, "tab-pad",
                      &pad_style, items, 2);
  assert(value == 1 && cheese_state_get_i32(custom_sel) == 1 &&
         "a descriptor tab still selects on click");

  cheese_style_t ind_style = cheese_style_new();
  cheese_tabs_set_tab_min_width(&cheese, &ind_style, 100.0f);
  cheese_tabs_set_indicator_height(&cheese, &ind_style, 6.0f);
  cheese_tabs_set_indicator_color(&cheese, &ind_style,
                                  cheese_color_rgb(1, 2, 3));
  cheese_tabs_set_indicator_radius(&cheese, &ind_style, 4.0f);
  g_rect_count = 0;
  frame_items(&cheese, arena, custom_sel, away, "tab-ind", &ind_style, items,
              2);
  b32 rounded = false;
  for (u32 i = 0; i < g_rect_count; i++)
    if (g_rects[i].h == 6.0f && g_rects[i].color == cheese_color_rgb(1, 2, 3) &&
        g_rects[i].radius.top_left == 4.0f)
      rounded = true;
  assert(rounded && "the indicator radius prop sets the indicator corners");

  cheese_style_t paint_style = cheese_style_new();
  cheese_tabs_set_tab_min_width(&cheese, &paint_style, 100.0f);
  cheese_tabs_set_indicator_height(&cheese, &paint_style, 5.0f);
  cheese_tabs_set_indicator_color(&cheese, &paint_style,
                                  cheese_color_rgb(4, 5, 6));
  cheese_tabs_set_indicator_painter(
      &cheese, &paint_style,
      (cheese_mark_painter_t){.draw = test_indicator, .userdata = (void *)0x2});
  g_indicator_calls = 0;
  frame_items(&cheese, arena, custom_sel, away, "tab-paint", &paint_style,
              items, 2);
  assert(g_indicator_calls == 1 && g_indicator_active &&
         g_indicator_color == cheese_color_rgb(4, 5, 6) &&
         g_indicator_rect.y == 25 && g_indicator_rect.h == 5 &&
         "the indicator painter gets the selected tab rect and ink");

  arena_free(arena);
  return 0;
}
