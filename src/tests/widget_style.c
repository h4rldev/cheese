/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

typedef struct {
  f32 x, y, w, h;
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
  (void)radius;
  if (g_rect_count < 64)
    g_rects[g_rect_count++] = (rect_t){x, y, w, h, color};
}

//
//
//

static void stub_triangles(void *userdata, const cheese_vertex_t *vertices,
                           u32 count) {
  (void)userdata;
  (void)vertices;
  (void)count;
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
    .draw_triangles = stub_triangles,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

static const cstr *g_labels[] = {"One", "Two", "Three"};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_state_t *tab = cheese_state_i32(cheese.store, "tab", 0);
  cheese_state_t *sel = cheese_state_i32(cheese.store, "sel", 0);
  cheese_popup_t popup = {0};

  cheese_input_t click = {
      .mouse_x = 150.0f,
      .mouse_y = 15.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };

  g_rect_count = 0;
  cheese_begin(&cheese, frame, null, &g_renderer, click, 0.016f);

  cheese_style_t tabs_style = cheese_style_new();
  cheese_tabs_set_tab_min_width(&cheese, &tabs_style, 100.0f);
  cheese_tabs_set_indicator_height(&cheese, &tabs_style, 6.0f);
  cheese_tabs_set_indicator_color(&cheese, &tabs_style,
                                  cheese_color_rgb(1, 2, 3));
  cheese_style_class_register(&cheese, "test-tabs", tabs_style);

  i32 tab_sel = cheese_tab_bar(
      &cheese, "test-tabs", (cheese_semantics_t){.key = "tabs"}, 0.0f, 0.0f,
      0.0f, 30.0f, cheese_val_state(tab), g_labels, 3, null);
  cheese_end(&cheese);

  assert(tab_sel == 1 && "the min-width prop sets the tab geometry");
  assert(cheese_state_get_i32(tab) == 1);

  b32 indicator = false;
  for (u32 i = 0; i < g_rect_count; i++)
    if (g_rects[i].h == 6.0f && g_rects[i].color == cheese_color_rgb(1, 2, 3))
      indicator = true;
  assert(indicator && "the indicator props set its height and color");

  cheese_input_t press = {
      .mouse_x = 5.0f,
      .mouse_y = 10.0f,
      .mouse_buttons = CHEESE_MOUSE_LEFT,
  };

  cheese_begin(&cheese, frame, null, &g_renderer, (cheese_input_t){0}, 0.016f);
  cheese_end(&cheese);

  g_rect_count = 0;
  cheese_begin(&cheese, frame, null, &g_renderer, press, 0.016f);

  cheese_style_t dropdown_style = cheese_style_new();
  cheese_dropdown_set_panel_pad(&cheese, &dropdown_style, 10.0f);
  cheese_dropdown_set_row_pad(&cheese, &dropdown_style, 5.0f);
  cheese_style_class_register(&cheese, "test-dropdown", dropdown_style);

  cheese_dropdown(&cheese, "test-dropdown", (cheese_semantics_t){.key = "dd"},
                  0.0f, 0.0f, 100.0f, 20.0f, cheese_val_state(sel), g_labels, 3,
                  &popup, null);
  cheese_end(&cheese);

  assert(popup.open && "the trigger opens the menu");

  b32 panel = false;
  for (u32 i = 0; i < g_rect_count; i++)
    if (g_rects[i].x == 0.0f && g_rects[i].y == 20.0f &&
        g_rects[i].w == 100.0f && g_rects[i].h == 98.0f)
      panel = true;
  assert(panel && "the panel/row padding props set the menu height");

  arena_free(frame);
  return 0;
}
