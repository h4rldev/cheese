/***********************************/

#include <assert.h>
#include <math.h>
#include <unistd.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

#include <cheese/core/init.h>
#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

static u32 g_rects;
static cheese_color_t g_rect_color;
static u32 g_gradients;
static cheese_gradient_t g_gradient;
static u32 g_texts;
static cheese_color_t g_text_color;
static u32 g_lines;
static cheese_color_t g_line_color;
static u32 g_custom_calls;
static b32 g_custom_result;
static cheese_paint_ctx_t g_custom_ctx;

//
//
//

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
  g_rects++;
  g_rect_color = color;
}

//
//
//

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

//
//
//

static void stub_text(void *userdata, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)text;
  (void)font;
  (void)scale;
  g_texts++;
  g_text_color = color;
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
  g_lines++;
  g_line_color = color;
}

//
//
//

static b32 custom_paint(cheese_t *cheese, const cheese_paint_ctx_t *ctx,
                        void *userdata) {
  (void)cheese;
  (void)userdata;
  g_custom_calls++;
  g_custom_ctx = *ctx;
  return g_custom_result;
}

//
//
//

static i32 stub_create_texture(void *userdata, u32 width, u32 height,
                               cheese_texture_format_t format, const u8 *data,
                               b32 mipmaps) {
  (void)userdata;
  (void)width;
  (void)height;
  (void)format;
  (void)data;
  (void)mipmaps;
  return 1;
}

//
//
//

static void stub_delete_texture(void *userdata, u32 texture_id) {
  (void)userdata;
  (void)texture_id;
}

/***********************************/

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_rect_gradient = stub_gradient,
    .draw_text = stub_text,
    .draw_line = stub_line,
    .create_texture = stub_create_texture,
    .delete_texture = stub_delete_texture,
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
  g_texts = 0;
  g_text_color = 0;
  g_lines = 0;
  g_line_color = 0;
  g_custom_calls = 0;
  g_custom_result = true;
  g_custom_ctx = (cheese_paint_ctx_t){0};
}

//
//
//

static void draw_flat(cheese_t *cheese, cheese_style_t *style,
                      cheese_color_t flat, u32 state) {
  cheese_style_apply_state(cheese, style, state);
  cheese_draw_bg(cheese, style, 0.0f, 0.0f, 100.0f, 10.0f, flat, state, 1.0f);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  {
    cheese_style_t style = cheese_style_new();
    style.bg_color = 0xFF102030;
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0, 0, 1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0xFF102030 &&
           "flat 0 falls back to the style bg_color");

    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0xFF445566, 0,
                   1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0xFF445566 &&
           "an explicit draw color overrides the style bg_color");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.bg_color = 0xFF102030;
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0));
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0, 0, 1.0f);
    cheese_end(&cheese);
    assert(g_rects == 0 && g_gradients == 0 &&
           "a transparent solid paint does not fall back to style bg_color");

    cheese_style_t empty = cheese_style_new();
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &empty, 0.0f, 0.0f, 100.0f, 10.0f, 0, 0, 1.0f);
    cheese_end(&cheese);
    assert(g_rects == 0 && g_gradients == 0 &&
           "a transparent style background draws nothing");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.bg_color = 0;
    style.state_layer_color = 0x80FFFFFF;
    cheese_style_set_state_alpha(&cheese, &style, CHEESE_STATE_HOVERED, 0.5f);
    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_HOVERED);
    cheese_end(&cheese);
    assert(g_rects == 1 && (g_rect_color & 0xFF000000u) != 0 &&
           "a transparent bg still receives the hover state layer");
    cheese_color_t expected =
        cheese_color_lerp(0, style.state_layer_color, 0.5f);
    assert(g_rect_color == expected &&
           "the transparent flat layer uses the state alpha");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.bg_color = 0xFF203040;
    style.state_layer_color = 0xFFFFFFFF;
    cheese_style_set_state_alpha(&cheese, &style, CHEESE_STATE_HOVERED, 0.5f);
    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_HOVERED);
    cheese_end(&cheese);
    assert(g_rects == 1 &&
           g_rect_color == cheese_color_lerp(0xFF203040, 0xFFFFFFFF, 0.5f) &&
           "single-pass flat apply_state layers once");

    cheese_style_t zero = cheese_style_new();
    zero.bg_color = 0xFF203040;
    zero.hover_color = 0xFF010203;
    cheese_style_set_state_alpha(&cheese, &zero, CHEESE_STATE_HOVERED, 0.0f);
    begin(&cheese, arena);
    draw_flat(&cheese, &zero, 0, CHEESE_STATE_HOVERED);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0xFF010203 &&
           "an explicit hover color wins over alpha");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.bg_color = 0xFF111111;
    style.hover_color = 0xFF0000AA;
    style.pressed_color = 0xFF00AA00;
    style.focus_color = 0xFFAA0000;
    style.disabled_color = 0xFFAAAA00;

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_FOCUSED);
    cheese_end(&cheese);
    assert(g_rect_color == style.focus_color && "focus color applies");

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_HOVERED);
    cheese_end(&cheese);
    assert(g_rect_color == style.hover_color && "hover color applies");

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_PRESSED);
    cheese_end(&cheese);
    assert(g_rect_color == style.pressed_color && "pressed color applies");

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_DISABLED);
    cheese_end(&cheese);
    assert(g_rect_color == style.disabled_color && "disabled color applies");

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0,
              CHEESE_STATE_DISABLED | CHEESE_STATE_PRESSED |
                  CHEESE_STATE_HOVERED | CHEESE_STATE_FOCUSED);
    cheese_end(&cheese);
    assert(g_rect_color == style.disabled_color &&
           "disabled outranks the other state colors");

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0,
              CHEESE_STATE_PRESSED | CHEESE_STATE_HOVERED |
                  CHEESE_STATE_FOCUSED);
    cheese_end(&cheese);
    assert(g_rect_color == style.pressed_color &&
           "pressed outranks hover and focus");

    begin(&cheese, arena);
    draw_flat(&cheese, &style, 0, CHEESE_STATE_HOVERED | CHEESE_STATE_FOCUSED);
    cheese_end(&cheese);
    assert(g_rect_color == style.hover_color && "hover outranks focus");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.hover_color = 0xFF123456;
    cheese_gradient_t grad = {0xFF010203, 0xFF040506, 0xFF070809, 0xFF0A0B0C};
    cheese_style_prop_set_gradient(&cheese, &style,
                                   cheese.core_props.bg_gradient, grad);
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0,
                   CHEESE_STATE_HOVERED, 1.0f);
    cheese_end(&cheese);
    assert(g_gradients == 0 && g_rects == 1 &&
           g_rect_color == style.hover_color &&
           "a hover color replaces all gradient corners");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.state_layer_color = 0xFF8090A0;
    cheese_style_set_state_alpha(&cheese, &style, CHEESE_STATE_PRESSED, 0.25f);
    cheese_gradient_t grad = {0xFF010203, 0xFF040506, 0xFF070809, 0xFF0A0B0C};
    cheese_style_prop_set_gradient(&cheese, &style,
                                   cheese.core_props.bg_gradient, grad);
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0,
                   CHEESE_STATE_PRESSED, 1.0f);
    cheese_end(&cheese);
    assert(
        g_gradients == 1 &&
        g_gradient.top_left ==
            cheese_color_lerp(grad.top_left, style.state_layer_color, 0.25f) &&
        g_gradient.top_right ==
            cheese_color_lerp(grad.top_right, style.state_layer_color, 0.25f) &&
        g_gradient.bottom_right == cheese_color_lerp(grad.bottom_right,
                                                     style.state_layer_color,
                                                     0.25f) &&
        g_gradient.bottom_left == cheese_color_lerp(grad.bottom_left,
                                                    style.state_layer_color,
                                                    0.25f) &&
        "a gradient state layer tints all four corners once");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.state_layer_color = 0x80FFFFFF;
    cheese_style_set_state_alpha(&cheese, &style, CHEESE_STATE_HOVERED, 0.5f);
    cheese_gradient_t transparent = {0};
    cheese_style_set_paint(&cheese, &style, cheese_paint_gradient(transparent));
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0,
                   CHEESE_STATE_HOVERED, 1.0f);
    cheese_end(&cheese);
    assert(g_gradients == 0 && g_rects == 1 &&
           (g_rect_color & 0xFF000000u) != 0 &&
           "a transparent gradient paint still receives the state layer");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.state_layer_color = 0xFFFFFFFF;
    cheese_style_set_state_alpha(&cheese, &style, CHEESE_STATE_HOVERED, 0.5f);
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0xFF010203));
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0,
                   CHEESE_STATE_HOVERED, 1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 &&
           g_rect_color == cheese_color_lerp(0xFF010203, 0xFFFFFFFF, 0.5f) &&
           "a solid paint receives the state layer");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.hover_color = 0xFF0A0B0C;
    cheese_style_set_paint(&cheese, &style, cheese_paint_solid(0xFF010203));
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 10.0f, 0,
                   CHEESE_STATE_HOVERED, 1.0f);
    cheese_end(&cheese);
    assert(g_rects == 1 && g_rect_color == 0xFF0A0B0C &&
           "an explicit state color replaces a solid paint");

    cheese_style_t custom_style = cheese_style_new();
    custom_style.state_layer_color = 0xFFFFFFFF;
    custom_style.disabled_color = 0xFF111111;
    cheese_style_set_paint(&cheese, &custom_style,
                           cheese_paint_custom(custom_paint, (void *)0x1));
    begin(&cheese, arena);
    cheese_draw_bg(&cheese, &custom_style, 0.0f, 0.0f, 100.0f, 10.0f,
                   0xFF222222, CHEESE_STATE_DISABLED, 1.0f);
    cheese_end(&cheese);
    assert(g_custom_calls == 1 && g_rects == 0 && g_gradients == 0 &&
           g_custom_ctx.state == CHEESE_STATE_DISABLED &&
           "custom bg/paint still wins over state and gradient paths");
  }

  {
    cheese_style_t style = cheese_style_new();
    style.text_color = 0xFFAABBCC;
    string *text = string_from_cstr(arena, "hi");
    begin(&cheese, arena);
    cheese_push_style(&cheese, style);
    cheese_draw_text(&cheese, 0.0f, 0.0f, text, null, 0, 1.0f);
    assert(g_texts == 1 && g_text_color == style.text_color &&
           "text color 0 falls back to the style text_color");
    g_texts = 0;
    cheese_draw_text(&cheese, 0.0f, 0.0f, text, null, 0xFF112233, 1.0f);
    assert(g_texts == 1 && g_text_color == 0xFF112233 &&
           "an explicit text color overrides the style text_color");
    g_texts = 0;
    cheese_draw_text_ex(&cheese, 0.0f, 0.0f, text, null, 0, 1.0f,
                        CHEESE_TEXT_DIRECTION_AUTO);
    assert(g_texts == 1 && g_text_color == style.text_color &&
           "draw_text_ex color 0 falls back to the style text_color");

    cheese_style_set_text_decoration(&cheese, &style,
                                     CHEESE_TEXT_DECORATION_UNDERLINE);
    g_lines = 0;
    cheese_draw_text_decoration(&cheese, &style, 0.0f, 10.0f, 20.0f, 20.0f, 0);
    assert(g_lines == 1 && g_line_color == style.text_color &&
           "decoration color 0 falls back to the style text_color");
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
  }

  const cstr *path = "/run/current-system/sw/share/X11/fonts/DejaVuSans.ttf";
  if (access(path, R_OK) == 0) {
    arena_t *font_arena = arena_new(MiB(32), MiB(1));
    cheese_font_t *font = cheese_load_font(
        &g_renderer, font_arena, string_from_cstr(font_arena, path), 20);
    if (font) {
      cheese_style_t style = cheese_style_new();
      cheese_style_set_font_size(&style, 20);
      style.text_color = 0xFF123456;
      string *text = string_from_cstr(arena, "Hello");

      begin(&cheese, arena);
      g_texts = 0;
      cheese_draw_label(&cheese, &style, 0.0f, 0.0f, text, font, 0);
      assert(g_texts > 0 && g_text_color == style.text_color &&
             "label color 0 falls back to the given style text_color");
      g_texts = 0;
      cheese_draw_label(&cheese, &style, 0.0f, 0.0f, text, font, 0xFF654321);
      assert(g_texts > 0 && g_text_color == 0xFF654321 &&
             "an explicit label color overrides the style text_color");
      g_texts = 0;
      cheese_draw_text_box(&cheese, &style, 0.0f, 0.0f, 100.0f, 30.0f, text,
                           font, 0, CHEESE_ALIGN_START, CHEESE_ALIGN_START);
      assert(g_texts > 0 && g_text_color == style.text_color &&
             "text_box color 0 falls back to the given style text_color");
      g_texts = 0;
      cheese_draw_text_box(&cheese, &style, 0.0f, 0.0f, 100.0f, 30.0f, text,
                           font, 0xFF654321, CHEESE_ALIGN_START,
                           CHEESE_ALIGN_START);
      assert(g_texts > 0 && g_text_color == 0xFF654321 &&
             "an explicit text_box color overrides the style text_color");
      cheese_end(&cheese);
      cheese_font_destroy(font);
    }
    arena_free(font_arena);
  }

  arena_free(arena);
  return 0;
}
