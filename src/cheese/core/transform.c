/***********************************/

#include <math.h>

#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/transform.h>

#include <cheese/log.h>

/***********************************/

static void cheese_transform_apply(cheese_t *cheese) {
  if (!cheese || !cheese->renderer || !cheese->renderer->set_transform)
    return;

  f32 s = cheese->content_scale > 0.0f ? cheese->content_scale : 1.0f;
  cheese_transform_t transform = cheese->transform;
  transform.e *= s;
  transform.f *= s;
  cheese->renderer->set_transform(cheese->renderer->userdata, transform);
}

//
//
//

cheese_transform_t cheese_transform_identity(void) {
  return (cheese_transform_t){1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
}

cheese_transform_t cheese_transform_translate(f32 x, f32 y) {
  return (cheese_transform_t){1.0f, 0.0f, 0.0f, 1.0f, x, y};
}

cheese_transform_t cheese_transform_scale(f32 sx, f32 sy) {
  return (cheese_transform_t){sx, 0.0f, 0.0f, sy, 0.0f, 0.0f};
}

cheese_transform_t cheese_transform_rotate(f32 radians) {
  f32 c = cosf(radians);
  f32 s = sinf(radians);
  return (cheese_transform_t){c, s, -s, c, 0.0f, 0.0f};
}

cheese_transform_t cheese_transform_around(cheese_transform_t transform,
                                           f32 pivot_x, f32 pivot_y) {
  return cheese_transform_mul(
      cheese_transform_translate(pivot_x, pivot_y),
      cheese_transform_mul(transform,
                           cheese_transform_translate(-pivot_x, -pivot_y)));
}

cheese_transform_t cheese_transform_mul(cheese_transform_t outer,
                                        cheese_transform_t inner) {
  return (cheese_transform_t){
      .a = outer.a * inner.a + outer.c * inner.b,
      .b = outer.b * inner.a + outer.d * inner.b,
      .c = outer.a * inner.c + outer.c * inner.d,
      .d = outer.b * inner.c + outer.d * inner.d,
      .e = outer.a * inner.e + outer.c * inner.f + outer.e,
      .f = outer.b * inner.e + outer.d * inner.f + outer.f,
  };
}

cheese_transform_t cheese_transform_inverse(cheese_transform_t transform) {
  f32 det = transform.a * transform.d - transform.b * transform.c;
  if (fabsf(det) < 1e-6f)
    return cheese_transform_identity();

  f32 inv = 1.0f / det;
  return (cheese_transform_t){
      .a = transform.d * inv,
      .b = -transform.b * inv,
      .c = -transform.c * inv,
      .d = transform.a * inv,
      .e = (transform.c * transform.f - transform.d * transform.e) * inv,
      .f = (transform.b * transform.e - transform.a * transform.f) * inv,
  };
}

void cheese_transform_point(cheese_transform_t transform, f32 x, f32 y,
                            f32 *out_x, f32 *out_y) {
  f32 px = transform.a * x + transform.c * y + transform.e;
  f32 py = transform.b * x + transform.d * y + transform.f;

  if (out_x)
    *out_x = px;
  if (out_y)
    *out_y = py;
}

void cheese_transform_aabb(cheese_transform_t transform, f32 x, f32 y, f32 w,
                           f32 h, f32 *out_x, f32 *out_y, f32 *out_w,
                           f32 *out_h) {
  f32 x0, y0, x1, y1, x2, y2, x3, y3;
  cheese_transform_point(transform, x, y, &x0, &y0);
  cheese_transform_point(transform, x + w, y, &x1, &y1);
  cheese_transform_point(transform, x, y + h, &x2, &y2);
  cheese_transform_point(transform, x + w, y + h, &x3, &y3);

  f32 min_x = fminf(fminf(x0, x1), fminf(x2, x3));
  f32 min_y = fminf(fminf(y0, y1), fminf(y2, y3));
  f32 max_x = fmaxf(fmaxf(x0, x1), fmaxf(x2, x3));
  f32 max_y = fmaxf(fmaxf(y0, y1), fmaxf(y2, y3));

  if (out_x)
    *out_x = min_x;
  if (out_y)
    *out_y = min_y;
  if (out_w)
    *out_w = max_x - min_x;
  if (out_h)
    *out_h = max_y - min_y;
}

void cheese_push_transform(cheese_t *cheese, cheese_transform_t transform) {
  if (!cheese)
    return;

  if (cheese->transform_depth >= CHEESE_STACK_MAX_DEPTH) {
    cheese_log_error("cheese_push_transform: transform stack overflow");
    return;
  }

  cheese->transform_stack[cheese->transform_depth++] = cheese->transform;
  cheese->transform = cheese_transform_mul(cheese->transform, transform);
  cheese_transform_apply(cheese);
}

void cheese_pop_transform(cheese_t *cheese) {
  if (!cheese)
    return;

  if (cheese->transform_depth == 0) {
    cheese_log_error("cheese_pop_transform: transform stack underflow");
    return;
  }

  cheese->transform = cheese->transform_stack[--cheese->transform_depth];
  cheese_transform_apply(cheese);
}

cheese_transform_t cheese_current_transform(const cheese_t *cheese) {
  return cheese ? cheese->transform : cheese_transform_identity();
}

void cheese_mouse_local(const cheese_t *cheese, f32 *out_x, f32 *out_y) {
  if (!cheese)
    return;

  cheese_transform_point(cheese_transform_inverse(cheese->transform),
                         cheese->mouse_x, cheese->mouse_y, out_x, out_y);
}
