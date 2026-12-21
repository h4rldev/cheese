/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/overlay.h>
#include <cheese/core/transform.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/patterns/tooltip.h>

/***********************************/

static f32 g_rect_x;
static f32 g_rect_y;
static f32 g_rect_w;
static f32 g_rect_h;
static i32 g_rects;

static f32 g_clip_x;
static f32 g_clip_y;
static f32 g_clip_w;
static f32 g_clip_h;

static i32 g_content_calls;
static f32 g_content_x;
static f32 g_content_y;
static f32 g_content_w;
static f32 g_content_h;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)color;

  g_rect_x = x;
  g_rect_y = y;
  g_rect_w = w;
  g_rect_h = h;
  g_rects++;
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
  g_clip_x = x;
  g_clip_y = y;
  g_clip_w = w;
  g_clip_h = h;
}

//
//
//

static void stub_content(cheese_t *cheese, const cstr *text, f32 x, f32 y,
                         f32 w, f32 h, const cheese_style_t *style,
                         void *userdata) {
  (void)cheese;
  (void)text;
  (void)style;
  (void)userdata;
  g_content_calls++;
  g_content_x = x;
  g_content_y = y;
  g_content_w = w;
  g_content_h = h;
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

static void frame(cheese_t *cheese, arena_t *arena, cheese_input_t input,
                  f32 dt, cheese_tooltip_t *tip, cheese_rect_t anchor,
                  const cstr *text) {
  g_rects = 0;
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  cheese_tooltip(cheese, null, tip, anchor, text, null);
  cheese_end(cheese);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_input_t base = {.window_w = 800.0f, .window_h = 600.0f};

  cheese_input_t hover = base;
  hover.mouse_x = 140.0f;
  hover.mouse_y = 110.0f;

  cheese_rect_t anchor = {100, 100, 80, 20};

  cheese_tooltip_t tip = {0};

  frame(&cheese, arena, base, 0.25f, &tip, anchor, "Tip");
  assert(g_rects == 0 && "away from the anchor shows nothing");

  frame(&cheese, arena, hover, 0.25f, &tip, anchor, "Tip");
  assert(tip.armed && !tip.shown && "hovering arms the delay");
  assert(g_rects == 0 && "the delay has not elapsed");

  frame(&cheese, arena, hover, 0.25f, &tip, anchor, "Tip");
  assert(!tip.shown && g_rects == 0 && "0.25 s is under the 0.45 s delay");

  frame(&cheese, arena, hover, 0.25f, &tip, anchor, "Tip");
  assert(tip.shown && g_rects == 1 && "the panel appears once the delay ends");
  assert(g_rect_w == 12.0f && g_rect_h == 12.0f &&
         "a textless panel is twice the 6 px padding");
  assert(g_rect_x == 134.0f && "the panel is centred on the anchor");
  assert(g_rect_y == 128.0f && "the panel sits the 8 px gap below");
  assert(cheese.overlay_rect.w == 0 && "a tooltip never blocks the pointer");

  frame(&cheese, arena, base, 0.25f, &tip, anchor, "Tip");
  assert(!tip.shown && g_rects == 0 && "leaving hides the panel");

  frame(&cheese, arena, hover, 0.25f, &tip, anchor, "Tip");
  assert(!tip.shown && "the delay restarts after a leave");

  cheese_input_t press = hover;
  press.mouse_buttons = CHEESE_MOUSE_LEFT;
  frame(&cheese, arena, press, 0.25f, &tip, anchor, "Tip");
  assert(!tip.armed && !tip.shown && g_rects == 0 && "a press hides it");

  cheese_tooltip_t instant = {0};
  cheese_rect_t low = {100, 580, 80, 20};
  cheese_input_t low_hover = hover;
  low_hover.mouse_y = 590.0f;

  g_rects = 0;
  cheese_begin(&cheese, arena, null, &g_renderer, low_hover, 0.25f);
  cheese_style_t style = cheese_style_new();
  cheese_tooltip_set_delay(&cheese, &style, 0.0f);
  cheese_push_style(&cheese, style);
  cheese_tooltip(&cheese, null, &instant, low, "Tip", null);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);

  assert(instant.shown && g_rects == 1 && "a zero delay shows at once");
  assert(g_rect_y == 560.0f && "the panel flips above a low anchor");
  assert(g_rect_x == 134.0f && "the flipped panel stays centred");

  frame(&cheese, arena, hover, 0.25f, &instant, anchor, "");
  assert(!instant.armed && !instant.shown && g_rects == 0 &&
         "empty text disarms the tooltip");

  cheese_tooltip_t custom = {0};
  cheese_tooltip_desc_t desc = {
      .text = "Tip",
      .width = 80.0f,
      .height = 30.0f,
      .content = stub_content,
  };
  cheese_begin(&cheese, arena, null, &g_renderer, hover, 0.25f);
  cheese_style_t custom_style = cheese_style_new();
  cheese_tooltip_set_delay(&cheese, &custom_style, 0.0f);
  cheese_tooltip_set_placement(&cheese, &custom_style, CHEESE_TOOLTIP_ABOVE);
  cheese_style_set_shadow_blur(&cheese, &custom_style, 4.0f);
  cheese_push_style(&cheese, custom_style);
  g_content_calls = 0;
  cheese_tooltip_ex(&cheese, null, &custom, anchor, &desc);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_content_calls == 1 && "a content hook draws the tooltip panel");
  assert(g_content_x == 100.0f && g_content_y == 62.0f &&
         g_content_w == 80.0f && g_content_h == 30.0f &&
         "forced above placement and explicit size reach the content hook");
  assert(g_clip_x == 94.0f && g_clip_y == 56.0f && g_clip_w == 92.0f &&
         g_clip_h == 42.0f &&
         "the tooltip overlay clip expands by the shadow reach");

  cheese_tooltip_t margined = {0};
  cheese_rect_t right = {760, 100, 40, 20};
  cheese_input_t right_hover = hover;
  right_hover.mouse_x = 770.0f;
  cheese_begin(&cheese, arena, null, &g_renderer, right_hover, 0.25f);
  cheese_style_t margin_style = cheese_style_new();
  cheese_tooltip_set_delay(&cheese, &margin_style, 0.0f);
  cheese_tooltip_set_margin(&cheese, &margin_style, 20.0f);
  cheese_push_style(&cheese, margin_style);
  cheese_tooltip_ex(&cheese, null, &margined, right, &desc);
  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  assert(g_content_calls == 2 && g_content_x == 700.0f &&
         g_content_y == 128.0f &&
         "the margin prop clamps the panel inside the window");

  arena_free(arena);
  return 0;
}
