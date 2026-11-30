/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

typedef struct {
  f32 x, y, w, h;
  cheese_corners_t radius;
} clip_t;

static clip_t g_rect_clip;
static clip_t g_rounded_clip;
static u32 g_rect_count;
static u32 g_rounded_count;
static u32 g_pop_count;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  g_rect_clip = (clip_t){x, y, w, h, {0.0f, 0.0f, 0.0f, 0.0f}};
  g_rect_count++;
}

//
//
//

static void stub_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                   cheese_corners_t radius) {
  (void)userdata;
  g_rounded_clip = (clip_t){x, y, w, h, radius};
  g_rounded_count++;
}

//
//
//

static void stub_pop_clip(void *userdata) {
  (void)userdata;
  g_pop_count++;
}

//
//
//

static cheese_renderer_t g_rect_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .push_clip = stub_push_clip,
    .pop_clip = stub_pop_clip,
};

static cheese_renderer_t g_rounded_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .push_clip = stub_push_clip,
    .push_clip_rounded = stub_push_clip_rounded,
    .pop_clip = stub_pop_clip,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};
  input.window_w = 400;
  input.window_h = 200;
  input.content_scale = 2.0f;

  cheese_begin(&cheese, frame, null, &g_rect_renderer, input, 0.016f);

  cheese_push_clip_rounded(&cheese, 10.0f, 20.0f, 30.0f, 40.0f,
                           (cheese_corners_t){1.0f, 2.0f, 3.0f, 4.0f});
  assert(g_rect_count == 1 && "no rounded slot falls back to push_clip");
  assert(g_rounded_count == 0);
  assert(g_rect_clip.x == 20.0f && g_rect_clip.y == 40.0f);
  assert(g_rect_clip.w == 60.0f && g_rect_clip.h == 80.0f);
  cheese_pop_clip(&cheese);
  assert(g_pop_count == 1);

  cheese_end(&cheese);

  g_rect_count = 0;
  g_rounded_count = 0;
  g_pop_count = 0;

  cheese_begin(&cheese, frame, null, &g_rounded_renderer, input, 0.016f);

  cheese_push_clip_rounded(&cheese, 10.0f, 20.0f, 30.0f, 40.0f,
                           (cheese_corners_t){1.0f, 2.0f, 3.0f, 4.0f});
  assert(g_rounded_count == 1 && "a rounded slot is preferred");
  assert(g_rect_count == 0);
  assert(g_rounded_clip.x == 20.0f && g_rounded_clip.y == 40.0f);
  assert(g_rounded_clip.w == 60.0f && g_rounded_clip.h == 80.0f);
  assert(g_rounded_clip.radius.top_left == 2.0f);
  assert(g_rounded_clip.radius.top_right == 4.0f);
  assert(g_rounded_clip.radius.bottom_left == 6.0f);
  assert(g_rounded_clip.radius.bottom_right == 8.0f);
  cheese_pop_clip(&cheese);
  assert(g_pop_count == 1);

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
