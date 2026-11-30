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

static b32 has_rect(f32 x, f32 y, f32 w, f32 h, cheese_color_t color) {
  for (u32 i = 0; i < g_rect_count; i++)
    if (g_rects[i].x == x && g_rects[i].y == y && g_rects[i].w == w &&
        g_rects[i].h == h && g_rects[i].color == color)
      return true;

  return false;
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

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_state_t *slider_state = cheese_state_f32(cheese.store, "slider", 0.5f);
  cheese_state_t *scroll_state = cheese_state_f32(cheese.store, "scroll", 0.0f);
  cheese_toast_stack_t toasts;
  cheese_toast_stack_init(&toasts, frame, 4);
  cheese_toast_push(&toasts, "Hello", 5.0f);

  cheese_input_t input = {
      .window_w = 400.0f,
      .window_h = 200.0f,
      .content_scale = 1.0f,
  };

  g_rect_count = 0;
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t slider_style = cheese_style_new();
  cheese_slider_set_track_color(&cheese, &slider_style,
                                cheese_color_rgb(10, 20, 30));
  cheese_slider_set_fill_color(&cheese, &slider_style,
                               cheese_color_rgb(40, 50, 60));
  cheese_slider_set_thumb_color(&cheese, &slider_style,
                                cheese_color_rgb(70, 80, 90));
  cheese_slider_set_thumb_size(&cheese, &slider_style, 30.0f);
  cheese_slider_set_thumb_radius(&cheese, &slider_style, 5.0f);
  cheese_style_class_register(&cheese, "test-slider", slider_style);

  cheese_style_t progress_style = cheese_style_new();
  cheese_progress_set_track_color(&cheese, &progress_style,
                                  cheese_color_rgb(11, 21, 31));
  cheese_progress_set_fill_color(&cheese, &progress_style,
                                 cheese_color_rgb(41, 51, 61));
  cheese_style_class_register(&cheese, "test-progress", progress_style);

  cheese_style_t scrollbar_style = cheese_style_new();
  cheese_scrollbar_set_track_color(&cheese, &scrollbar_style,
                                   cheese_color_rgb(12, 22, 32));
  cheese_scrollbar_set_thumb_color(&cheese, &scrollbar_style,
                                   cheese_color_rgb(42, 52, 62));
  cheese_style_class_register(&cheese, "test-scrollbar", scrollbar_style);

  cheese_style_t toggle_style = cheese_style_new();
  cheese_toggle_set_gap(&cheese, &toggle_style, 4.0f);
  cheese_toggle_set_indicator_scale(&cheese, &toggle_style, 0.5f);
  cheese_style_class_register(&cheese, "test-toggle", toggle_style);

  cheese_style_t list_style = cheese_style_new();
  cheese_style_set_bg_color(&list_style, cheese_color_rgb(13, 23, 33));
  cheese_style_class_register(&cheese, "test-list", list_style);

  cheese_style_t text_style = cheese_style_new();
  cheese_text_set_caret_color(&cheese, &text_style,
                              cheese_color_rgb(15, 25, 35));
  cheese_text_set_caret_width(&cheese, &text_style, 3.0f);
  cheese_text_set_caret_style(&cheese, &text_style,
                              CHEESE_TEXT_CARET_UNDERLINE);
  cheese_text_set_caret_blink(&cheese, &text_style, 0.5f);
  cheese_text_set_selection_color(&cheese, &text_style,
                                  cheese_color_rgb(16, 26, 36));
  cheese_text_set_placeholder_color(&cheese, &text_style,
                                    cheese_color_rgb(17, 27, 37));

  cheese_style_t toast_style = cheese_style_new();
  cheese_style_set_bg_color(&toast_style, cheese_color_rgb(14, 24, 34));
  cheese_toast_set_margin(&cheese, &toast_style, 10.0f);
  cheese_toast_set_min_width(&cheese, &toast_style, 200.0f);
  cheese_toast_set_height(&cheese, &toast_style, 50.0f);
  cheese_toast_set_pad_x(&cheese, &toast_style, 20.0f);
  cheese_style_class_register(&cheese, "test-toast", toast_style);

  cheese_slider(&cheese, "test-slider", (cheese_semantics_t){.key = "slider"},
                0.0f, 0.0f, 100.0f, 20.0f, cheese_val_state(slider_state));

  cheese_progress_bar(&cheese, "test-progress",
                      (cheese_semantics_t){.key = "progress"}, 0.0f, 30.0f,
                      100.0f, 10.0f, cheese_val_f32(0.5f));

  cheese_scrollbar(&cheese, "test-scrollbar",
                   (cheese_semantics_t){.key = "scrollbar"}, 120.0f, 0.0f,
                   12.0f, 100.0f, cheese_val_state(scroll_state), 100.0f,
                   200.0f, CHEESE_SCROLLBAR_VERTICAL);

  cheese_toggle_t toggle;
  cheese_toggle_begin(
      &cheese, "test-toggle", (cheese_semantics_t){.key = "toggle"},
      CHEESE_ROLE_CHECKBOX, 0.0f, 50.0f, cheese_val_str("T"), null, &toggle);
  cheese_toggle_emit(&cheese, (cheese_semantics_t){.key = "toggle"}, &toggle,
                     CHEESE_ROLE_CHECKBOX, false);

  cheese_list(&cheese, "test-list", (cheese_semantics_t){.key = "list"}, 0.0f,
              100.0f, 100.0f, 60.0f, cheese_val_state(scroll_state), 10, 20.0f,
              null, null);

  cheese_toast_draw(&cheese, "test-toast", &toasts, null);
  cheese_end(&cheese);

  assert(toggle.indicator == 8.0f && "the indicator scale sets the box");
  assert(toggle.gap == 4.0f && "the gap sets the label offset");

  assert(has_rect(0.0f, 0.0f, 100.0f, 20.0f, cheese_color_rgb(10, 20, 30)) &&
         "the slider track uses its color prop");
  assert(has_rect(0.0f, 0.0f, 50.0f, 20.0f, cheese_color_rgb(40, 50, 60)) &&
         "the slider fill uses its color prop");
  assert(has_rect(35.0f, -5.0f, 30.0f, 30.0f, cheese_color_rgb(70, 80, 90)) &&
         "the slider thumb uses its size and color props");

  assert(has_rect(0.0f, 30.0f, 100.0f, 10.0f, cheese_color_rgb(11, 21, 31)) &&
         "the progress track uses its color prop");
  assert(has_rect(0.0f, 30.0f, 50.0f, 10.0f, cheese_color_rgb(41, 51, 61)) &&
         "the progress fill uses its color prop");

  assert(has_rect(120.0f, 0.0f, 12.0f, 100.0f, cheese_color_rgb(12, 22, 32)) &&
         "the scrollbar track uses its color prop");
  assert(has_rect(120.0f, 0.0f, 12.0f, 50.0f, cheese_color_rgb(42, 52, 62)) &&
         "the scrollbar thumb uses its color prop");

  assert(has_rect(0.0f, 100.0f, 100.0f, 60.0f, cheese_color_rgb(13, 23, 33)) &&
         "the list draws its resolved background");

  assert(has_rect(190.0f, 10.0f, 200.0f, 50.0f, cheese_color_rgb(14, 24, 34)) &&
         "the toast geometry props place the panel");

  u32 caret_color = cheese_style_prop_register(&cheese, CHEESE_PROP_CARET_COLOR,
                                               CHEESE_PROP_COLOR);
  u32 caret_width = cheese_style_prop_register(&cheese, CHEESE_PROP_CARET_WIDTH,
                                               CHEESE_PROP_F32);
  u32 caret_style = cheese_style_prop_register(&cheese, CHEESE_PROP_CARET_STYLE,
                                               CHEESE_PROP_U32);
  u32 caret_blink = cheese_style_prop_register(&cheese, CHEESE_PROP_CARET_BLINK,
                                               CHEESE_PROP_F32);
  u32 selection_color = cheese_style_prop_register(
      &cheese, "text/selection/color", CHEESE_PROP_COLOR);
  u32 placeholder_color = cheese_style_prop_register(
      &cheese, "text/placeholder/color", CHEESE_PROP_COLOR);

  assert(cheese_style_prop_get_color(&text_style, caret_color, 0) ==
         cheese_color_rgb(15, 25, 35));
  assert(cheese_style_prop_get_f32(&text_style, caret_width, 0) == 3.0f);
  assert(cheese_style_prop_get_u32(&text_style, caret_style, 0) ==
         CHEESE_TEXT_CARET_UNDERLINE);
  assert(cheese_style_prop_get_f32(&text_style, caret_blink, 0) == 0.5f);
  assert(cheese_style_prop_get_color(&text_style, selection_color, 0) ==
         cheese_color_rgb(16, 26, 36));
  assert(cheese_style_prop_get_color(&text_style, placeholder_color, 0) ==
         cheese_color_rgb(17, 27, 37));

  arena_free(frame);
  return 0;
}
