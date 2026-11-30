/***********************************/

#include <assert.h>
#include <math.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

/***********************************/

static b32 near(f32 a, f32 b) { return fabsf(a - b) < 1e-4f; }

//
//
//

static void stub_flush(void *userdata) { (void)userdata; }

//
//
//

static cheese_transform_t g_transform;
static u32 g_transform_count;
static b32 g_overlay_seen;

//
//
//

static void stub_transform(void *userdata, cheese_transform_t transform) {
  (void)userdata;
  g_transform = transform;
  g_transform_count++;
}

//
//
//

static void stub_overlay(cheese_t *cheese, void *userdata) {
  (void)userdata;

  f32 x, y;
  cheese_mouse_local(cheese, &x, &y);
  assert(near(cheese_current_transform(cheese).e, 5.0f) &&
         near(cheese_current_transform(cheese).f, 7.0f));
  assert(near(x, 5.0f) && near(y, 13.0f));
  g_overlay_seen = true;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .set_transform = stub_transform,
    .flush_deferred = stub_flush,
    .flush_draws = stub_flush,
};

int main(void) {
  cheese_transform_t transform = cheese_transform_identity();
  f32 x, y;

  cheese_transform_point(transform, 3.0f, 4.0f, &x, &y);
  assert(near(x, 3.0f) && near(y, 4.0f));

  transform = cheese_transform_translate(5.0f, 7.0f);
  cheese_transform_point(transform, 1.0f, 2.0f, &x, &y);
  assert(near(x, 6.0f) && near(y, 9.0f));

  transform = cheese_transform_scale(2.0f, 3.0f);
  cheese_transform_point(transform, 4.0f, 5.0f, &x, &y);
  assert(near(x, 8.0f) && near(y, 15.0f));

  transform = cheese_transform_rotate((f32)M_PI * 0.5f);
  cheese_transform_point(transform, 1.0f, 0.0f, &x, &y);
  assert(near(x, 0.0f) && near(y, 1.0f));

  transform = cheese_transform_around(cheese_transform_rotate((f32)M_PI * 0.5f),
                                      1.0f, 0.0f);
  cheese_transform_point(transform, 1.0f, 0.0f, &x, &y);
  assert(near(x, 1.0f) && near(y, 0.0f));
  cheese_transform_point(transform, 2.0f, 0.0f, &x, &y);
  assert(near(x, 1.0f) && near(y, 1.0f));

  transform = cheese_transform_mul(cheese_transform_translate(10.0f, 0.0f),
                                   cheese_transform_scale(2.0f, 2.0f));
  cheese_transform_point(transform, 1.0f, 1.0f, &x, &y);
  assert(near(x, 12.0f) && near(y, 2.0f));

  transform = cheese_transform_mul(cheese_transform_translate(3.0f, 4.0f),
                                   cheese_transform_rotate(0.7f));
  transform =
      cheese_transform_mul(transform, cheese_transform_scale(2.0f, 3.0f));
  cheese_transform_t inverse = cheese_transform_inverse(transform);
  cheese_transform_point(transform, 5.0f, 6.0f, &x, &y);
  cheese_transform_point(inverse, x, y, &x, &y);
  assert(near(x, 5.0f) && near(y, 6.0f));

  inverse = cheese_transform_inverse(cheese_transform_scale(0.0f, 0.0f));
  assert(near(inverse.a, 1.0f) && near(inverse.d, 1.0f) &&
         near(inverse.e, 0.0f) && near(inverse.f, 0.0f));

  f32 ax, ay, aw, ah;
  cheese_transform_aabb(cheese_transform_rotate((f32)M_PI * 0.5f), 1.0f, 0.0f,
                        2.0f, 1.0f, &ax, &ay, &aw, &ah);
  assert(near(ax, -1.0f) && near(ay, 1.0f) && near(aw, 1.0f) && near(ah, 2.0f));

  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  assert(cheese.transform_depth == 0);
  assert(near(cheese.transform.a, 1.0f) && near(cheese.transform.d, 1.0f));

  cheese_input_t input = {
      .mouse_x = 10.0f,
      .mouse_y = 20.0f,
      .content_scale = 2.0f,
  };

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(g_transform_count == 1);
  assert(near(g_transform.a, 1.0f) && near(g_transform.d, 1.0f) &&
         near(g_transform.e, 0.0f) && near(g_transform.f, 0.0f));

  cheese_push_transform(&cheese, cheese_transform_translate(5.0f, 7.0f));
  assert(cheese.transform_depth == 1);
  assert(near(cheese.transform.e, 5.0f) && near(cheese.transform.f, 7.0f));
  assert(near(g_transform.e, 10.0f) && near(g_transform.f, 14.0f));

  cheese_mouse_local(&cheese, &x, &y);
  assert(near(x, 5.0f) && near(y, 13.0f));

  cheese_push_transform(&cheese, cheese_transform_scale(2.0f, 2.0f));
  assert(cheese.transform_depth == 2);
  cheese_transform_point(cheese.transform, 0.0f, 0.0f, &x, &y);
  assert(near(x, 5.0f) && near(y, 7.0f));

  cheese_mouse_local(&cheese, &x, &y);
  assert(near(x, 2.5f) && near(y, 6.5f));

  cheese_pop_transform(&cheese);
  cheese_mouse_local(&cheese, &x, &y);
  assert(near(x, 5.0f) && near(y, 13.0f));

  cheese_widget_t widget;
  cheese_widget_begin(&cheese, (cheese_semantics_t){0}, CHEESE_ROLE_BUTTON,
                      0.0f, 0.0f, 20.0f, 20.0f, &widget);
  assert(widget.hovered && "hover uses local coordinates");

  cheese_capture(&cheese, 42);
  assert(near(cheese.press_x, 5.0f) && near(cheese.press_y, 13.0f));

  i32 node =
      cheese_semantics_emit(&cheese, (cheese_semantics_t){0}, CHEESE_ROLE_LABEL,
                            null, null, 0, (cheese_rect_t){0, 0, 20, 20});

  assert(node >= 0);
  cheese_semantics_node_t *n = cheese_semantics_at(&cheese, (u64)node);
  assert(n && n->bounds.x == 5 && n->bounds.y == 7 && n->bounds.w == 20 &&
         n->bounds.h == 20 && "semantic bounds are transformed");

  cheese_overlay(&cheese, 0.0f, 0.0f, 20.0f, 20.0f, stub_overlay, null);
  assert(cheese.overlay_rect.x == 5 && cheese.overlay_rect.y == 7 &&
         cheese.overlay_rect.w == 20 && cheese.overlay_rect.h == 20);

  cheese_pop_transform(&cheese);
  assert(cheese.transform_depth == 0);
  cheese_mouse_local(&cheese, &x, &y);
  assert(near(x, 10.0f) && near(y, 20.0f));
  assert(near(g_transform.e, 0.0f) && near(g_transform.f, 0.0f));

  cheese_end(&cheese);
  assert(g_overlay_seen && "overlay draws under its queued transform");
  arena_free(frame);
  return 0;
}
