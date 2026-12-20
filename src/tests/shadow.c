/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

typedef struct {
  cheese_corners_t radius;
  f32 x, y, w, h;
  cheese_color_t color;
} rect_t;

typedef struct {
  f32 x, y, w, h;
  cheese_corners_t radius;
  cheese_color_t color;
  f32 blur, spread, offset_x, offset_y;
} shadow_call_t;

static rect_t g_rects[64];
static u32 g_rect_count;

static shadow_call_t g_shadow;
static u32 g_shadow_count;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_shadow(void *userdata, f32 x, f32 y, f32 w, f32 h,
                        cheese_corners_t radius, cheese_color_t color, f32 blur,
                        f32 spread, f32 offset_x, f32 offset_y) {
  (void)userdata;
  g_shadow = (shadow_call_t){x,     y,    w,      h,        radius,
                             color, blur, spread, offset_x, offset_y};
  g_shadow_count++;
}

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  if (g_rect_count < 64)
    g_rects[g_rect_count++] = (rect_t){radius, x, y, w, h, color};
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t style = cheese_style_new();
  cheese_color_t fill = 0x11223344;

  g_rect_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_rect_count == 1 && g_rects[0].color == fill &&
         "an absent shadow draws only the fill");

  cheese_style_set_shadow_color(&cheese, &style, 0xFF000000);
  cheese_style_set_shadow_blur(&cheese, &style, 0.0f);
  cheese_style_set_shadow_offset(&cheese, &style, 5.0f, 7.0f);

  g_rect_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_rect_count == 2 && "blur 0 draws one hard shadow plus the fill");
  assert(g_rects[0].x == 5.0f && g_rects[0].y == 7.0f);
  assert(g_rects[0].w == 100.0f && g_rects[0].h == 50.0f);
  assert(g_rects[0].color == 0xFF000000);
  assert(g_rects[1].color == fill && "the fill is drawn after the shadow");

  cheese_style_set_shadow_blur(&cheese, &style, 4.0f);
  cheese_style_set_shadow_offset(&cheese, &style, 0.0f, 0.0f);

  g_rect_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_rect_count == 5 && "blur 4 draws four layers plus the fill");
  assert(g_rects[0].x == -4.0f && g_rects[0].y == -4.0f);
  assert(g_rects[0].w == 108.0f && g_rects[0].h == 58.0f);
  assert(g_rects[0].radius.top_left == 4.0f);
  assert(((g_rects[0].color >> 24) & 0xFF) == 64);
  assert(g_rects[4].color == fill);

  cheese_style_set_shadow_color(&cheese, &style, 0x00000000);

  g_rect_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_rect_count == 1 && "a transparent shadow draws only the fill");

  cheese_style_set_shadow_color(&cheese, &style, 0xFF000000);
  cheese_style_set_shadow_inherit(&cheese, &style);

  cheese_prop_t prop;
  assert(
      !cheese_style_prop_get(&style, cheese.core_props.shadow_color, &prop) &&
      "inherit removes the shadow color");
  assert(!cheese_style_prop_get(&style, cheese.core_props.shadow_blur, &prop) &&
         "inherit removes the shadow blur");
  assert(
      !cheese_style_prop_get(&style, cheese.core_props.shadow_spread, &prop) &&
      "inherit removes the shadow spread");
  assert(!cheese_style_prop_get(&style, cheese.core_props.shadow_offset_x,
                                &prop) &&
         "inherit removes the shadow x offset");
  assert(!cheese_style_prop_get(&style, cheese.core_props.shadow_offset_y,
                                &prop) &&
         "inherit removes the shadow y offset");

  g_rect_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_rect_count == 1 && "no shadow after inherit");

  g_renderer.effects.draw_shadow = stub_shadow;
  cheese_style_set_shadow_color(&cheese, &style, 0xFF000000);
  cheese_style_set_shadow_blur(&cheese, &style, 4.0f);
  cheese_style_set_shadow_spread(&cheese, &style, 3.0f);
  cheese_style_set_shadow_offset(&cheese, &style, 3.0f, 5.0f);
  style.corner_radius.top_left = cheese_style_px(6.0f);

  g_rect_count = 0;
  g_shadow_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_shadow_count == 1 && "the effect slot replaces the layered rects");
  assert(g_rect_count == 1 && "only the fill is drawn as a rect");
  assert(g_shadow.x == 0.0f && g_shadow.y == 0.0f);
  assert(g_shadow.w == 100.0f && g_shadow.h == 50.0f);
  assert(g_shadow.blur == 4.0f);
  assert(g_shadow.spread == 3.0f && "the spread reaches the effect slot");
  assert(g_shadow.offset_x == 3.0f && g_shadow.offset_y == 5.0f);
  assert(g_shadow.color == 0xFF000000);
  assert(g_shadow.radius.top_left == 6.0f);

  g_shadow_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 0.5f);
  assert(g_shadow_count == 1 && "the frame alpha folds into the shadow color");
  assert(((g_shadow.color >> 24) & 0xFF) == 128);

  g_renderer.effects.draw_shadow = null;
  g_rect_count = 0;
  g_shadow_count = 0;
  cheese_draw_bg(&cheese, &style, 0.0f, 0.0f, 100.0f, 50.0f, fill, 0, 1.0f);
  assert(g_shadow_count == 0 && "a null slot falls back to the layered rects");
  assert(g_rect_count == 5 && "blur 4 falls back to four layers plus the fill");
  assert(g_rects[0].x == -4.0f && g_rects[0].w == 114.0f &&
         "the fallback layers grow by the spread too");
  assert(g_rects[0].radius.top_left == 13.0f);

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
