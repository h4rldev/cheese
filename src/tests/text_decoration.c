/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

typedef struct {
  f32 x1, y1, x2, y2, thickness;
  cheese_color_t color;
} line_t;

static line_t g_lines[8];
static u32 g_line_count;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  if (g_line_count < 8)
    g_lines[g_line_count++] = (line_t){x1, y1, x2, y2, thickness, color};
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_line = stub_line,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t style = cheese_style_new();
  assert(cheese_style_prop_get_u32(&style, cheese.core_props.text_decoration,
                                   0xFFFFFFFFu) == 0xFFFFFFFFu &&
         "an absent text/decoration reads the fallback");

  g_line_count = 0;
  cheese_draw_text_decoration(&cheese, &style, 10.0f, 20.0f, 100.0f, 16.0f,
                              0xFF0000FF);
  assert(g_line_count == 0 && "NONE draws nothing");

  cheese_style_set_text_decoration(&cheese, &style,
                                   CHEESE_TEXT_DECORATION_UNDERLINE);
  assert(cheese_style_prop_get_u32(&style, cheese.core_props.text_decoration,
                                   0) == CHEESE_TEXT_DECORATION_UNDERLINE);

  g_line_count = 0;
  cheese_draw_text_decoration(&cheese, &style, 10.0f, 20.0f, 100.0f, 16.0f,
                              0xFF0000FF);
  assert(g_line_count == 1);
  assert(g_lines[0].x1 == 10.0f && g_lines[0].x2 == 110.0f);
  assert(g_lines[0].y1 == g_lines[0].y2);
  assert(g_lines[0].y1 > 20.0f && g_lines[0].y1 < 22.0f);
  assert(g_lines[0].thickness == 1.0f);
  assert(g_lines[0].color == 0xFF0000FF);

  cheese_style_set_text_decoration(&cheese, &style,
                                   CHEESE_TEXT_DECORATION_STRIKETHROUGH);
  g_line_count = 0;
  cheese_draw_text_decoration(&cheese, &style, 10.0f, 20.0f, 100.0f, 16.0f,
                              0xFFFFFFFF);
  assert(g_line_count == 1);
  assert(g_lines[0].y1 < 20.0f && g_lines[0].y1 > 14.0f);

  cheese_style_set_text_decoration(&cheese, &style,
                                   CHEESE_TEXT_DECORATION_UNDERLINE |
                                       CHEESE_TEXT_DECORATION_STRIKETHROUGH);
  g_line_count = 0;
  cheese_draw_text_decoration(&cheese, &style, 10.0f, 20.0f, 100.0f, 16.0f,
                              0xFFFFFFFF);
  assert(g_line_count == 2);
  assert(g_lines[0].y1 > 20.0f && g_lines[1].y1 < 20.0f);

  g_line_count = 0;
  cheese_draw_text_decoration(&cheese, &style, 10.0f, 20.0f, 0.0f, 16.0f,
                              0xFFFFFFFF);
  assert(g_line_count == 0 && "an empty run draws nothing");

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
