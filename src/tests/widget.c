/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>

#include <cheese/render/draw.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/widgets/widget.h>

/***********************************/

static u32 g_rect_calls;
static u32 g_triangle_calls;
static u32 g_paint_calls;
static u32 g_border_calls;
static u32 g_cursor_calls;
static cheese_cursor_t g_cursor;
static cheese_widget_t g_scope;
static b32 g_activated;
static b32 g_allow_paint;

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
  g_rect_calls++;
}

//
//
//

static void stub_triangles(void *userdata, const cheese_vertex_t *vertices,
                           u32 count) {
  (void)userdata;
  (void)vertices;
  (void)count;
  g_triangle_calls++;
}

//
//
//

static b32 custom_paint(cheese_t *cheese, const cheese_paint_ctx_t *ctx,
                        void *userdata) {
  (void)cheese;
  (void)ctx;
  (void)userdata;
  g_paint_calls++;
  return g_allow_paint;
}

//
//
//

static void custom_border(cheese_t *cheese, const cheese_style_t *style,
                          const cheese_border_ring_t *ring, f32 x, f32 y, f32 w,
                          f32 h, void *userdata) {
  (void)cheese;
  (void)style;
  (void)ring;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)userdata;
  g_border_calls++;
}

//
//
//

static void cursor_callback(void *userdata, cheese_cursor_t cursor) {
  (void)userdata;
  g_cursor_calls++;
  g_cursor = cursor;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_triangles = stub_triangles,
};

static cheese_input_t g_input;

//
//
//

static void frame(cheese_t *cheese, arena_t *arena) {
  cheese_begin(cheese, arena, null, &g_renderer, g_input, 0.016f);
  cheese_widget_begin(cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 0.0f, 0.0f, 100.0f, 40.0f, &g_scope);
  g_activated = cheese_widget_activated(cheese, &g_scope);
  cheese_end(cheese);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_set_cursor_callback(&cheese, cursor_callback, null);

  g_input = (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 20.0f};
  frame(&cheese, arena);
  assert(g_scope.hovered && (g_scope.state & CHEESE_STATE_HOVERED) &&
         "the scope reports hover");
  assert(!g_activated && "hover alone does not activate");

  g_input = (cheese_input_t){.mouse_x = 500.0f, .mouse_y = 500.0f};
  frame(&cheese, arena);
  assert(!g_scope.hovered && !(g_scope.state & CHEESE_STATE_HOVERED) &&
         "the scope reports no hover outside");

  g_input = (cheese_input_t){
      .mouse_x = 50.0f, .mouse_y = 20.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  frame(&cheese, arena);
  assert(g_activated && g_scope.pressed &&
         g_scope.state == (CHEESE_STATE_HOVERED | CHEESE_STATE_PRESSED) &&
         "a left click activates and sets the pressed state bit");

  g_input = (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 20.0f};
  frame(&cheese, arena);

  u64 id = g_scope.id;
  cheese.focus_id = id;

  cheese_input_t enter = {.mouse_x = 500.0f, .mouse_y = 500.0f};
  enter.key_event_count = 1;
  enter.key_events[0] = (cheese_key_event_t){.key = CHEESE_KEY_ENTER};
  g_input = enter;
  frame(&cheese, arena);
  assert(g_scope.focused && (g_scope.state & CHEESE_STATE_FOCUSED) &&
         "the scope reports focus");
  assert(g_activated && "enter activates the focused scope");

  {
    cheese_begin(&cheese, arena, null, &g_renderer,
                 (cheese_input_t){.mouse_x = 50.0f,
                                  .mouse_y = 20.0f,
                                  .mouse_buttons = CHEESE_MOUSE_LEFT},
                 0.016f);
    cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                        CHEESE_ROLE_BUTTON, 0.0f, 0.0f, 100.0f, 40.0f,
                        &g_scope);
    cheese_capture(&cheese, g_scope.id);
    cheese_end(&cheese);
  }

  g_input = (cheese_input_t){
      .mouse_x = 500.0f, .mouse_y = 500.0f, .mouse_buttons = CHEESE_MOUSE_LEFT};
  frame(&cheese, arena);
  assert(!g_scope.hovered && !g_scope.pressed && g_scope.active &&
         (g_scope.state & CHEESE_STATE_PRESSED) &&
         "a captured held widget reports pressed while active");

  g_input = (cheese_input_t){.mouse_x = 500.0f, .mouse_y = 500.0f};
  frame(&cheese, arena);
  assert(!g_scope.active && !(g_scope.state & CHEESE_STATE_PRESSED) &&
         "releasing the pointer clears active and pressed");

  g_cursor_calls = 0;
  cheese_begin(&cheese, arena, null, &g_renderer,
               (cheese_input_t){.mouse_x = 50.0f, .mouse_y = 20.0f}, 0.016f);
  cheese_style_t base = {.bg_color = cheese_color_rgb(10, 10, 10),
                         .hover_color = cheese_color_rgb(20, 20, 20),
                         .pressed_color = cheese_color_rgb(30, 30, 30),
                         .disabled_color = cheese_color_rgb(40, 40, 40)};
  cheese_style_class_register(&cheese, "test-widget", base);

  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 0.0f, 0.0f, 100.0f, 40.0f, &g_scope);

  cheese_style_t style;
  u32 state = cheese_widget_style(&cheese, &g_scope, CHEESE_ROLE_BUTTON,
                                  "test-widget", 0, &style);
  assert(state == g_scope.state &&
         style.bg_color == cheese_color_rgb(20, 20, 20) &&
         "the style helper applies the scope's hover state");

  state = cheese_widget_style(&cheese, &g_scope, CHEESE_ROLE_BUTTON,
                              "test-widget", CHEESE_STATE_DISABLED, &style);
  assert((state & CHEESE_STATE_DISABLED) &&
         state == (g_scope.state | CHEESE_STATE_DISABLED) &&
         style.bg_color == cheese_color_rgb(40, 40, 40) &&
         "extra disabled state wins while the raw scope stays unchanged");
  assert(g_scope.hovered && !(g_scope.state & CHEESE_STATE_DISABLED) &&
         "extra state does not rewrite the raw scope");

  cheese_widget_cursor(&cheese, &g_scope, &style, CHEESE_CURSOR_POINTER);

  g_rect_calls = 0;
  g_paint_calls = 0;
  cheese_widget_draw_bg(&cheese, &g_scope, &style, style.bg_color, state);
  assert(g_rect_calls == 1 && g_paint_calls == 0 &&
         "the background helper draws the default fill");

  cheese_style_set_paint(&cheese, &style,
                         cheese_paint_custom(custom_paint, null));
  g_allow_paint = true;
  g_rect_calls = 0;
  cheese_widget_draw_bg(&cheese, &g_scope, &style, style.bg_color, state);
  assert(g_paint_calls == 1 && g_rect_calls == 0 &&
         "the background helper honours bg/paint");

  cheese_style_set_border_width(&cheese, &style, 2.0f);
  cheese_style_set_border_color(&cheese, &style, cheese_color_rgb(200, 30, 30));
  cheese_style_prop_set_border_painter(
      &cheese, &style, (cheese_border_painter_t){.draw = custom_border});
  g_triangle_calls = 0;
  g_border_calls = 0;
  cheese_widget_draw_border(&cheese, &g_scope, &style);
  assert(g_border_calls == 1 && g_triangle_calls == 0 &&
         "the border helper honours border/painter");

  cheese_style_set_focus_ring_width(&cheese, &style, 2.0f);
  cheese_style_set_focus_ring_color(&cheese, &style, cheese_color_rgb(1, 2, 3));
  g_border_calls = 0;
  cheese_widget_draw_focus_ring(&cheese, &g_scope, &style);
  assert(g_border_calls == 0 && "an unfocused widget draws no focus ring");

  cheese_widget_t focused = g_scope;
  focused.focused = true;
  cheese_widget_draw_focus_ring(&cheese, &focused, &style);
  assert(g_border_calls == 1 &&
         "the focus helper honours border/painter while focused");

  cheese_style_t disabled_style = style;
  cheese_style_set_disabled(&cheese, &disabled_style, true);
  g_border_calls = 0;
  cheese_widget_draw_focus_ring(&cheese, &focused, &disabled_style);
  cheese_widget_cursor(&cheese, &g_scope, &disabled_style, CHEESE_CURSOR_HAND);
  assert(g_border_calls == 0 &&
         "a disabled widget draws no focus ring and requests no cursor");

  cheese_style_class_register(&cheese, "test-disabled", disabled_style);
  u32 disabled_state = cheese_widget_style(
      &cheese, &g_scope, CHEESE_ROLE_BUTTON, "test-disabled", 0, &style);
  assert((disabled_state & CHEESE_STATE_DISABLED) &&
         "the disabled style property reaches the effective state");

  cheese_end(&cheese);
  assert(g_cursor_calls == 1 && g_cursor == CHEESE_CURSOR_POINTER &&
         "the cursor helper requests the pointer fallback while hovered");

  arena_free(arena);
  return 0;
}
