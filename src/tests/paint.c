/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include <cheese/core/anim.h>
#include <cheese/core/init.h>
#include <cheese/render/draw.h>
#include <cheese/style/prop.h>
#include <cheese/style/value.h>

/***********************************/

static u32 g_rects;
static cheese_color_t g_rect_color;
static u32 g_gradients;
static cheese_gradient_t g_gradient;

static u32 g_custom_calls;
static b32 g_custom_drew;
static cheese_paint_ctx_t g_ctx;

static void stub(void *userdata) { (void)userdata; }

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  g_rects++;
  g_rect_color = color;
}

static void stub_gradient(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                          f32 w, f32 h, cheese_gradient_t colors) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  g_gradients++;
  g_gradient = colors;
}

static b32 custom_paint(cheese_t *cheese, const cheese_paint_ctx_t *ctx,
                        void *userdata) {
  (void)cheese;
  (void)userdata;
  g_custom_calls++;
  g_ctx = *ctx;
  return g_custom_drew;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_rect_gradient = stub_gradient,
};

//
//
//

static void begin(cheese_t *cheese, arena_t *arena) {
  cheese_begin(cheese, arena, null, &g_renderer, (cheese_input_t){0}, 0.0f);
  g_rects = 0;
  g_rect_color = 0;
  g_gradients = 0;
  g_gradient = (cheese_gradient_t){0};
  g_custom_calls = 0;
  g_custom_drew = false;
  g_ctx = (cheese_paint_ctx_t){0};
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_gradients == 0 && g_rect_color == 0x11223344 &&
           "an absent paint keeps the flat fill");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0xFF00FF00));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_gradients == 0 && g_rect_color == 0xFF00FF00 &&
           "a solid paint replaces the flat fill");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0xFF00FF00));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   0.5f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0x8000FF00 &&
           "the solid paint is opacity scaled");
  }

  {
    cheese_gradient_t grad = {
        .top_left = 0xFFFF0000,
        .top_right = 0xFF00FF00,
        .bottom_right = 0xFF0000FF,
        .bottom_left = 0xFFFFFF00,
    };
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_prop_set_gradient(&cheese, &style,
                                   cheese.core_props.bg_gradient, grad);
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0xFF00FF00));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_gradients == 0 && g_rect_color == 0xFF00FF00 &&
           "a solid paint takes precedence over the gradient");
  }

  {
    cheese_gradient_t grad = {
        .top_left = 0xFFFF0000,
        .top_right = 0xFF00FF00,
        .bottom_right = 0xFF0000FF,
        .bottom_left = 0xFFFFFF00,
    };
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &style, cheese_paint_gradient(grad));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 0 && g_gradients == 1 &&
           memcmp(&g_gradient, &grad, sizeof grad) == 0 &&
           "a gradient paint replaces the corners");
  }

  {
    cheese_gradient_t grad = {
        .top_left = 0xFFFF0000,
        .top_right = 0xFF00FF00,
        .bottom_right = 0xFF0000FF,
        .bottom_left = 0xFFFFFF00,
    };
    cheese_style_t style = cheese_style_new();
    style.state_layer_color = 0xFF000000;
    f32 t =
        cheese_style_state_layer_alpha(&cheese, &style, CHEESE_STATE_HOVERED);
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &style, cheese_paint_gradient(grad));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344,
                   CHEESE_STATE_HOVERED, 1.0f);
    cheese_end(&cheese);
    assert(g_gradients == 1 &&
           g_gradient.top_left ==
               cheese_color_lerp(grad.top_left, 0xFF000000, t) &&
           g_gradient.top_right ==
               cheese_color_lerp(grad.top_right, 0xFF000000, t) &&
           g_gradient.bottom_right ==
               cheese_color_lerp(grad.bottom_right, 0xFF000000, t) &&
           g_gradient.bottom_left ==
               cheese_color_lerp(grad.bottom_left, 0xFF000000, t) &&
           "the state layer tints the gradient");
  }

  {
    cheese_gradient_t grad = {
        .top_left = 0xFFFF0000,
        .top_right = 0xFF00FF00,
        .bottom_right = 0xFF0000FF,
        .bottom_left = 0xFFFFFF00,
    };
    cheese_style_t style = cheese_style_new();
    style.state_layer_color = 0xFF000000;
    begin(&cheese, arena);
    cheese_style_set_state_alpha(&cheese, &style, CHEESE_STATE_HOVERED, 0.0f);
    cheese_style_set_paint(&cheese, &style, cheese_paint_gradient(grad));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344,
                   CHEESE_STATE_HOVERED, 1.0f);
    cheese_end(&cheese);
    assert(g_gradients == 1 && memcmp(&g_gradient, &grad, sizeof grad) == 0 &&
           "a 0 state alpha draws the gradient untinted");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    g_custom_drew = true;
    cheese_style_set_paint(&cheese, &style,
                           cheese_paint_custom(custom_paint, null));
    cheese_draw_bg(&cheese, &style, 1.0f, 2.0f, 30.0f, 4.0f, 0xAABBCCDD, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_custom_calls == 1 && g_rects == 0 && g_gradients == 0 &&
           "a custom paint that draws suppresses the default fill");
    assert(g_ctx.x == 1.0f && g_ctx.y == 2.0f && g_ctx.w == 30.0f &&
           g_ctx.h == 4.0f && g_ctx.alpha == 1.0f && g_ctx.flat == 0xAABBCCDD &&
           "the context carries the fill rect");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    g_custom_drew = false;
    cheese_style_set_paint(&cheese, &style,
                           cheese_paint_custom(custom_paint, null));
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0xAABBCCDD, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_custom_calls == 1 && g_rects == 1 && g_rect_color == 0xAABBCCDD &&
           "a custom paint that declines falls back to the default fill");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0xFF00FF00));
    cheese_style_set_paint_inherit(&cheese, &style);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0x11223344 &&
           "inheriting the paint restores the default fill");
  }

  {
    cheese_style_t src = cheese_style_new();
    cheese_style_t dest = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &src, cheese_paint_solid(0xFF00FF00));
    cheese_style_merge(arena, &dest, &src);
    cheese_draw_bg(&cheese, &dest, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0xFF00FF00 &&
           "merge carries the paint");
  }

  {
    cheese_style_t src = cheese_style_new();
    cheese_style_t dest = cheese_style_new();
    begin(&cheese, arena);
    cheese_style_set_paint(&cheese, &src, cheese_paint_solid(0xFF00FF00));
    cheese_style_override(arena, &dest, &src);
    cheese_draw_bg(&cheese, &dest, 0.0f, 0.0f, 100.0f, 10.0f, 0x11223344, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0xFF00FF00 &&
           "override carries the paint");
  }

  arena_free(arena);
  return 0;
}
