/***********************************/

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/transform.h>
#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <renderers/wgpu.h>
#include <renderers/wgpu_shaders.h>

/***********************************/

#define wgpu_MAX_VERTS 131072
#define wgpu_MAX_BATCHES 16384
#define wgpu_MAX_TEXTURES 512
#define wgpu_RECT_SEG 10
#define wgpu_ARC_SEG 36

typedef struct {
  f32 r, g, b, a;
} wgpu_rgba_t;

typedef struct {
  f32 x, y;
  f32 u, v;
  f32 r, g, b, a;
  f32 clip_x, clip_y, clip_w, clip_h;
  f32 radius_tl, radius_tr, radius_br, radius_bl;
} wgpu_vertex_t;

typedef struct {
  u32 x, y, w, h;
} wgpu_scissor_t;

typedef struct {
  i32 x, y, w, h;
  b32 rounded;
  f32 rx, ry, rw, rh;
  cheese_corners_t radii;
} wgpu_clip_t;

typedef struct {
  i32 id;
  WGPUTexture texture;
  WGPUTextureView view;
  WGPUSampler sampler;
  WGPUBindGroup bind_group;
  u32 width, height;
  cheese_texture_filter_t filter;
} wgpu_texture_t;

typedef struct {
  u32 first;
  u32 count;
  u32 texture_id;
  wgpu_scissor_t scissor;
} wgpu_batch_t;

typedef struct {
  arena_t *arena;
  WGPUInstance instance;
  WGPUSurface surface;
  WGPUAdapter adapter;
  WGPUDevice device;
  WGPUQueue queue;
  WGPUTextureFormat surface_format;
  b32 surface_configured;

  WGPUShaderModule shader;
  WGPUBindGroupLayout bind_group_layout;
  WGPUPipelineLayout pipeline_layout;
  WGPURenderPipeline pipeline;
  WGPUBuffer vbo;

  wgpu_vertex_t *verts;
  u32 vert_count, vert_cap;
  wgpu_batch_t *batches;
  u32 batch_count;
  b32 batch_ok;
  b32 overflow_logged;

  u32 width, height;
  cheese_transform_t transform;
  wgpu_clip_t clip_stack[32];
  u32 clip_depth;
  wgpu_scissor_t current_scissor;
  f32 clip_rect[4];
  f32 clip_radii[4];

  cheese_color_t clear_color;
  b32 present_failed_logged;

  wgpu_texture_t white;
  wgpu_texture_t *textures;
  u32 texture_count, texture_cap;
  i32 next_texture_id;
} wgpu_renderer_t;

//
//
//

static f32 wgpu_min(f32 a, f32 b) { return a < b ? a : b; }

//
//
//

static wgpu_rgba_t wgpu_color(cheese_color_t color) {
  return (wgpu_rgba_t){
      .r = (f32)((color >> 16) & 0xFF) / 255.0f,
      .g = (f32)((color >> 8) & 0xFF) / 255.0f,
      .b = (f32)(color & 0xFF) / 255.0f,
      .a = (f32)((color >> 24) & 0xFF) / 255.0f,
  };
}

//
//
//

static wgpu_rgba_t wgpu_gradient_at(f32 px, f32 py, f32 x, f32 y, f32 w, f32 h,
                                    cheese_gradient_t colors) {
  f32 tx = w > 0.0f ? (px - x) / w : 0.0f;
  f32 ty = h > 0.0f ? (py - y) / h : 0.0f;
  tx = tx < 0.0f ? 0.0f : (tx > 1.0f ? 1.0f : tx);
  ty = ty < 0.0f ? 0.0f : (ty > 1.0f ? 1.0f : ty);

  wgpu_rgba_t tl = wgpu_color(colors.top_left);
  wgpu_rgba_t tr = wgpu_color(colors.top_right);
  wgpu_rgba_t bl = wgpu_color(colors.bottom_left);
  wgpu_rgba_t br = wgpu_color(colors.bottom_right);

  f32 top[4] = {
      tl.r + (tr.r - tl.r) * tx,
      tl.g + (tr.g - tl.g) * tx,
      tl.b + (tr.b - tl.b) * tx,
      tl.a + (tr.a - tl.a) * tx,
  };
  f32 bot[4] = {
      bl.r + (br.r - bl.r) * tx,
      bl.g + (br.g - bl.g) * tx,
      bl.b + (br.b - bl.b) * tx,
      bl.a + (br.a - bl.a) * tx,
  };

  return (wgpu_rgba_t){
      top[0] + (bot[0] - top[0]) * ty,
      top[1] + (bot[1] - top[1]) * ty,
      top[2] + (bot[2] - top[2]) * ty,
      top[3] + (bot[3] - top[3]) * ty,
  };
}

//
//
//

static void wgpu_log_message(const cstr *prefix, WGPUStringView message) {
  if (!message.data) {
    cheese_log_error("%s", prefix);
    return;
  }

  u32 len;
  if (message.length == WGPU_STRLEN)
    len = (u32)strlen(message.data);
  else
    len = message.length > 512 ? 512 : (u32)message.length;

  cheese_log_error("%s: %.*s", prefix, (i32)len, message.data);
}

//
//
//

static wgpu_texture_t *wgpu_find_texture(wgpu_renderer_t *renderer,
                                         u32 texture_id) {
  if (!renderer)
    return null;

  for (u32 i = 0; i < renderer->texture_count; i++)
    if ((u32)renderer->textures[i].id == texture_id)
      return &renderer->textures[i];

  return null;
}

//
//
//

static wgpu_scissor_t wgpu_scissor_rect(wgpu_renderer_t *renderer, f32 tx,
                                        f32 ty, f32 tw, f32 th) {
  i32 x0 = (i32)floorf(tx);
  i32 y0 = (i32)floorf(ty);
  i32 x1 = (i32)ceilf(tx + tw);
  i32 y1 = (i32)ceilf(ty + th);

  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;

  if (x1 > (i32)renderer->width)
    x1 = (i32)renderer->width;
  if (y1 > (i32)renderer->height)
    y1 = (i32)renderer->height;

  if (renderer->clip_depth > 0) {
    wgpu_clip_t *parent = &renderer->clip_stack[renderer->clip_depth - 1];
    i32 px0 = parent->x;
    i32 py0 = parent->y;
    i32 px1 = parent->x + parent->w;
    i32 py1 = parent->y + parent->h;

    if (x0 < px0)
      x0 = px0;
    if (y0 < py0)
      y0 = py0;
    if (x1 > px1)
      x1 = px1;
    if (y1 > py1)
      y1 = py1;
  }

  if (x1 <= x0 || y1 <= y0)
    return (wgpu_scissor_t){0, 0, 0, 0};

  return (wgpu_scissor_t){(u32)x0, (u32)y0, (u32)(x1 - x0), (u32)(y1 - y0)};
}

//
//
//

static void wgpu_apply_clip(wgpu_renderer_t *renderer) {
  if (renderer->clip_depth > 0) {
    wgpu_clip_t *clip = &renderer->clip_stack[renderer->clip_depth - 1];
    renderer->current_scissor = (wgpu_scissor_t){(u32)clip->x, (u32)clip->y,
                                                 (u32)clip->w, (u32)clip->h};
  } else
    renderer->current_scissor =
        (wgpu_scissor_t){0, 0, renderer->width, renderer->height};

  i32 rounded = -1;
  for (i32 i = (i32)renderer->clip_depth - 1; i >= 0; i--)
    if (renderer->clip_stack[i].rounded) {
      rounded = i;
      break;
    }

  if (rounded >= 0) {
    wgpu_clip_t *clip = &renderer->clip_stack[rounded];
    renderer->clip_rect[0] = clip->rx;
    renderer->clip_rect[1] = clip->ry;
    renderer->clip_rect[2] = clip->rw;
    renderer->clip_rect[3] = clip->rh;
    renderer->clip_radii[0] = clip->radii.top_left;
    renderer->clip_radii[1] = clip->radii.top_right;
    renderer->clip_radii[2] = clip->radii.bottom_right;
    renderer->clip_radii[3] = clip->radii.bottom_left;
  } else {
    renderer->clip_rect[0] = 0.0f;
    renderer->clip_rect[1] = 0.0f;
    renderer->clip_rect[2] = 0.0f;
    renderer->clip_rect[3] = 0.0f;
    renderer->clip_radii[0] = -1.0f;
    renderer->clip_radii[1] = -1.0f;
    renderer->clip_radii[2] = -1.0f;
    renderer->clip_radii[3] = -1.0f;
  }
}

//
//
//

static void wgpu_transform_point(const wgpu_renderer_t *renderer, f32 *x,
                                 f32 *y) {
  f32 px = *x, py = *y;
  cheese_transform_t t = renderer->transform;

  *x = t.a * px + t.c * py + t.e;
  *y = t.b * px + t.d * py + t.f;
}

//
//
//

static f32 wgpu_transform_scale(const wgpu_renderer_t *renderer) {
  cheese_transform_t t = renderer->transform;
  f32 sx = sqrtf(t.a * t.a + t.b * t.b);
  f32 sy = sqrtf(t.c * t.c + t.d * t.d);

  return wgpu_min(sx, sy);
}

//
//
//

static void wgpu_transform_aabb(const wgpu_renderer_t *renderer, f32 x, f32 y,
                                f32 w, f32 h, f32 *ox, f32 *oy, f32 *ow,
                                f32 *oh) {
  f32 xs[4] = {x, x + w, x + w, x};
  f32 ys[4] = {y, y, y + h, y + h};
  f32 min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;

  for (u32 i = 0; i < 4; i++) {
    f32 px = xs[i], py = ys[i];
    wgpu_transform_point(renderer, &px, &py);

    if (i == 0) {
      min_x = max_x = px;
      min_y = max_y = py;
      continue;
    }

    if (px < min_x)
      min_x = px;
    if (px > max_x)
      max_x = px;
    if (py < min_y)
      min_y = py;
    if (py > max_y)
      max_y = py;
  }

  *ox = floorf(min_x);
  *oy = floorf(min_y);
  *ow = ceilf(max_x) - *ox;
  *oh = ceilf(max_y) - *oy;
}

//
//
//

static void wgpu_prepare_batch(wgpu_renderer_t *renderer, u32 texture_id) {
  if (renderer->batch_count > 0) {
    wgpu_batch_t *last = &renderer->batches[renderer->batch_count - 1];
    if (last->texture_id == texture_id &&
        last->scissor.x == renderer->current_scissor.x &&
        last->scissor.y == renderer->current_scissor.y &&
        last->scissor.w == renderer->current_scissor.w &&
        last->scissor.h == renderer->current_scissor.h) {
      renderer->batch_ok = true;
      return;
    }
  }

  if (renderer->batch_count >= wgpu_MAX_BATCHES) {
    renderer->batch_ok = false;
    if (!renderer->overflow_logged) {
      renderer->overflow_logged = true;
      cheese_log_error("wgpu: batch buffer overflow");
    }
    return;
  }

  wgpu_batch_t *batch = &renderer->batches[renderer->batch_count++];
  batch->first = renderer->vert_count;
  batch->count = 0;
  batch->texture_id = texture_id;
  batch->scissor = renderer->current_scissor;
  renderer->batch_ok = true;
}

//
//
//

static void wgpu_vert_push(wgpu_renderer_t *renderer, f32 x, f32 y, f32 u,
                           f32 v, wgpu_rgba_t color) {
  if (!renderer->batch_ok)
    return;

  if (renderer->vert_count >= renderer->vert_cap) {
    renderer->batch_ok = false;
    if (!renderer->overflow_logged) {
      renderer->overflow_logged = true;
      cheese_log_error("wgpu: vertex buffer overflow");
    }
    return;
  }

  wgpu_transform_point(renderer, &x, &y);

  f32 nx = x / (f32)renderer->width * 2.0f - 1.0f;
  f32 ny = 1.0f - y / (f32)renderer->height * 2.0f;

  renderer->verts[renderer->vert_count++] = (wgpu_vertex_t){
      nx,
      ny,
      u,
      v,
      color.r,
      color.g,
      color.b,
      color.a,
      renderer->clip_rect[0],
      renderer->clip_rect[1],
      renderer->clip_rect[2],
      renderer->clip_rect[3],
      renderer->clip_radii[0],
      renderer->clip_radii[1],
      renderer->clip_radii[2],
      renderer->clip_radii[3],
  };

  renderer->batches[renderer->batch_count - 1].count++;
}

//
//
//

static void wgpu_tri(wgpu_renderer_t *renderer, wgpu_rgba_t c0, wgpu_rgba_t c1,
                     wgpu_rgba_t c2, f32 x0, f32 y0, f32 x1, f32 y1, f32 x2,
                     f32 y2) {
  wgpu_vert_push(renderer, x0, y0, 0.0f, 0.0f, c0);
  wgpu_vert_push(renderer, x1, y1, 0.0f, 0.0f, c1);
  wgpu_vert_push(renderer, x2, y2, 0.0f, 0.0f, c2);
}

//
//
//

static void wgpu_quad(wgpu_renderer_t *renderer, wgpu_rgba_t color, f32 x0,
                      f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3) {
  wgpu_tri(renderer, color, color, color, x0, y0, x1, y1, x2, y2);
  wgpu_tri(renderer, color, color, color, x0, y0, x2, y2, x3, y3);
}

//
//
//

// Scales per-corner radii so no two adjacent radii overlap a side.
static cheese_corners_t wgpu_scale_radii(cheese_corners_t radius, f32 w,
                                         f32 h) {
  f32 tl = radius.top_left > 0 ? radius.top_left : 0.0f;
  f32 tr = radius.top_right > 0 ? radius.top_right : 0.0f;
  f32 br = radius.bottom_right > 0 ? radius.bottom_right : 0.0f;
  f32 bl = radius.bottom_left > 0 ? radius.bottom_left : 0.0f;

  f32 sc = 1.0f;
  if (tl + tr > w && tl + tr > 0)
    sc = wgpu_min(sc, w / (tl + tr));
  if (bl + br > w && bl + br > 0)
    sc = wgpu_min(sc, w / (bl + br));
  if (tl + bl > h && tl + bl > 0)
    sc = wgpu_min(sc, h / (tl + bl));
  if (tr + br > h && tr + br > 0)
    sc = wgpu_min(sc, h / (tr + br));

  return cheese_corners(tl * sc, tr * sc, br * sc, bl * sc);
}

//
//
//

static void wgpu_draw_rect_gradient(void *userdata, cheese_corners_t radius,
                                    f32 x, f32 y, f32 w, f32 h,
                                    cheese_gradient_t colors) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || w <= 0.0f || h <= 0.0f)
    return;

  wgpu_prepare_batch(renderer, 0);
  cheese_corners_t r = wgpu_scale_radii(radius, w, h);

  f32 tl = r.top_left, tr = r.top_right, br = r.bottom_right,
      bl = r.bottom_left;
  if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
    wgpu_rgba_t ctl = wgpu_color(colors.top_left);
    wgpu_rgba_t ctr = wgpu_color(colors.top_right);
    wgpu_rgba_t cbl = wgpu_color(colors.bottom_left);
    wgpu_rgba_t cbr = wgpu_color(colors.bottom_right);

    wgpu_vert_push(renderer, x, y, 0, 0, ctl);
    wgpu_vert_push(renderer, x + w, y, 0, 0, ctr);
    wgpu_vert_push(renderer, x + w, y + h, 0, 0, cbr);
    wgpu_vert_push(renderer, x, y, 0, 0, ctl);
    wgpu_vert_push(renderer, x + w, y + h, 0, 0, cbr);
    wgpu_vert_push(renderer, x, y + h, 0, 0, cbl);
    return;
  }

  f32 pts[4 * (wgpu_RECT_SEG + 1)][2];
  u32 n = 0;

  struct {
    f32 cx, cy, cr, a0, a1;
  } corners[4] = {
      {x + tl, y + tl, tl, (f32)M_PI, 1.5f * (f32)M_PI},
      {x + w - tr, y + tr, tr, 1.5f * (f32)M_PI, 2.0f * (f32)M_PI},
      {x + w - br, y + h - br, br, 0.0f, 0.5f * (f32)M_PI},
      {x + bl, y + h - bl, bl, 0.5f * (f32)M_PI, (f32)M_PI},
  };

  for (u32 k = 0; k < 4; k++) {
    if (corners[k].cr <= 0.0f) {
      pts[n][0] = corners[k].cx;
      pts[n][1] = corners[k].cy;
      n++;

      continue;
    }

    for (u32 i = 0; i <= wgpu_RECT_SEG; i++) {
      f32 t = corners[k].a0 +
              (f32)i / (f32)wgpu_RECT_SEG * (corners[k].a1 - corners[k].a0);

      pts[n][0] = corners[k].cx + corners[k].cr * cosf(t);
      pts[n][1] = corners[k].cy + corners[k].cr * sinf(t);
      n++;
    }
  }

  f32 cx = x + w * 0.5f;
  f32 cy = y + h * 0.5f;
  wgpu_rgba_t cc = wgpu_gradient_at(cx, cy, x, y, w, h, colors);

  for (u32 i = 0; i < n; i++) {
    f32 *a = pts[i];
    f32 *b = pts[(i + 1) % n];
    wgpu_rgba_t ca = wgpu_gradient_at(a[0], a[1], x, y, w, h, colors);
    wgpu_rgba_t cb = wgpu_gradient_at(b[0], b[1], x, y, w, h, colors);

    wgpu_tri(renderer, cc, ca, cb, cx, cy, a[0], a[1], b[0], b[1]);
  }
}

//
//
//

// Flat-color rect: delegates with four equal corner colors.
static void wgpu_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                           f32 y, f32 w, f32 h, cheese_color_t color) {
  wgpu_draw_rect_gradient(userdata, radius, x, y, w, h,
                          (cheese_gradient_t){color, color, color, color});
}

//
//
//

static void wgpu_draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                           f32 thickness, cheese_color_t color) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer)
    return;

  wgpu_rgba_t c = wgpu_color(color);
  f32 dx = x2 - x1;
  f32 dy = y2 - y1;
  f32 len = sqrtf(dx * dx + dy * dy);

  if (len < 0.0001f)
    return;

  wgpu_prepare_batch(renderer, 0);

  f32 half = htils_max(thickness * 0.5f, 0.5f);
  f32 nx = -dy / len;
  f32 ny = dx / len;

  wgpu_quad(renderer, c, x1 + nx * half, y1 + ny * half, x2 + nx * half,
            y2 + ny * half, x2 - nx * half, y2 - ny * half, x1 - nx * half,
            y1 - ny * half);
}

//
//
//

static void wgpu_draw_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                          f32 start_angle, f32 end_angle, f32 thickness,
                          cheese_color_t color) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || radius <= 0.0f)
    return;

  wgpu_prepare_batch(renderer, 0);

  wgpu_rgba_t c = wgpu_color(color);

  start_angle = fmodf(start_angle, 2.0f * (f32)M_PI);
  end_angle = fmodf(end_angle, 2.0f * (f32)M_PI);
  while (start_angle >= end_angle)
    end_angle += 2.0f * (f32)M_PI;

  f32 range = end_angle - start_angle;

  if (range <= 0.0f)
    return;

  u32 segments = (u32)(range / (2.0f * (f32)M_PI) * (f32)wgpu_ARC_SEG);
  segments = htils_max(segments, 3);

  if (thickness <= 0.0f) {
    for (u32 i = 0; i < segments; i++) {
      f32 t0 = start_angle + (f32)i / (f32)segments * range;
      f32 t1 = start_angle + (f32)(i + 1) / (f32)segments * range;

      wgpu_tri(renderer, c, c, c, cx, cy, cx + radius * cosf(t0),
               cy + radius * sinf(t0), cx + radius * cosf(t1),
               cy + radius * sinf(t1));
    }

    return;
  }

  f32 inner = htils_max(radius - thickness, 0.0f);

  for (u32 i = 0; i < segments; i++) {
    f32 t0 = start_angle + (f32)i / (f32)segments * range;
    f32 t1 = start_angle + (f32)(i + 1) / (f32)segments * range;
    f32 cos0 = cosf(t0), sin0 = sinf(t0);
    f32 cos1 = cosf(t1), sin1 = sinf(t1);

    wgpu_quad(renderer, c, cx + radius * cos0, cy + radius * sin0,
              cx + radius * cos1, cy + radius * sin1, cx + inner * cos1,
              cy + inner * sin1, cx + inner * cos0, cy + inner * sin0);
  }
}

//
//
//

static void wgpu_draw_triangles(void *userdata, const cheese_vertex_t *vertices,
                                u32 count) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || !vertices)
    return;

  wgpu_prepare_batch(renderer, 0);

  for (u32 i = 0; i < count; i++)
    wgpu_vert_push(renderer, vertices[i].x, vertices[i].y, 0.0f, 0.0f,
                   wgpu_color(vertices[i].color));
}

//
//
//

static void wgpu_draw_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                              u32 texture_id, cheese_color_t color) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  wgpu_texture_t *entry =
      renderer ? wgpu_find_texture(renderer, texture_id) : null;
  if (!entry)
    return;

  wgpu_prepare_batch(renderer, texture_id);

  wgpu_rgba_t c = wgpu_color(color);

  wgpu_vert_push(renderer, x, y, 0.0f, 0.0f, c);
  wgpu_vert_push(renderer, x + w, y, 1.0f, 0.0f, c);
  wgpu_vert_push(renderer, x + w, y + h, 1.0f, 1.0f, c);
  wgpu_vert_push(renderer, x, y, 0.0f, 0.0f, c);
  wgpu_vert_push(renderer, x + w, y + h, 1.0f, 1.0f, c);
  wgpu_vert_push(renderer, x, y + h, 0.0f, 1.0f, c);
}

//
//
//

static void wgpu_emit_glyph(void *userdata, const cheese_glyph_quad_t *q) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  wgpu_texture_t *entry = wgpu_find_texture(renderer, q->texture_id);
  if (!entry)
    return;

  wgpu_prepare_batch(renderer, q->texture_id);

  wgpu_rgba_t c = wgpu_color(q->color);
  f32 x0 = q->x, y0 = q->y;
  f32 x1 = q->x + q->w, y1 = q->y + q->h;

  wgpu_vert_push(renderer, x0, y0, q->u0, q->v0, c);
  wgpu_vert_push(renderer, x1, y0, q->u1, q->v0, c);
  wgpu_vert_push(renderer, x0, y1, q->u0, q->v1, c);
  wgpu_vert_push(renderer, x1, y0, q->u1, q->v0, c);
  wgpu_vert_push(renderer, x1, y1, q->u1, q->v1, c);
  wgpu_vert_push(renderer, x0, y1, q->u0, q->v1, c);
}

//
//
//

static void wgpu_draw_text(void *userdata, f32 x, f32 y, const string *text,
                           cheese_font_t *font, cheese_color_t color,
                           f32 scale) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer)
    return;

  cheese_font_shape_run(font, text, x, y, scale, color, wgpu_emit_glyph,
                        userdata);
}

//
//
//

static void wgpu_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  wgpu_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  wgpu_clip_t *clip = &renderer->clip_stack[renderer->clip_depth];
  memset(clip, 0, sizeof(*clip));
  wgpu_scissor_t sc = wgpu_scissor_rect(renderer, tx, ty, tw, th);
  clip->x = (i32)sc.x;
  clip->y = (i32)sc.y;
  clip->w = (i32)sc.w;
  clip->h = (i32)sc.h;

  renderer->clip_depth++;
  wgpu_apply_clip(renderer);
}

//
//
//

static void wgpu_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                   cheese_corners_t radius) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  wgpu_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  f32 scale = wgpu_transform_scale(renderer);
  cheese_corners_t scaled = {
      .top_left = radius.top_left * scale,
      .top_right = radius.top_right * scale,
      .bottom_left = radius.bottom_left * scale,
      .bottom_right = radius.bottom_right * scale,
  };

  cheese_corners_t r = wgpu_scale_radii(scaled, tw, th);

  if (r.top_left <= 0.0f && r.top_right <= 0.0f && r.bottom_right <= 0.0f &&
      r.bottom_left <= 0.0f) {
    wgpu_push_clip(userdata, x, y, w, h);

    return;
  }

  wgpu_clip_t *clip = &renderer->clip_stack[renderer->clip_depth];
  memset(clip, 0, sizeof(*clip));
  wgpu_scissor_t sc = wgpu_scissor_rect(renderer, tx, ty, tw, th);
  clip->x = (i32)sc.x;
  clip->y = (i32)sc.y;
  clip->w = (i32)sc.w;
  clip->h = (i32)sc.h;

  renderer->clip_depth++;

  clip->rounded = true;
  clip->rx = tx;
  clip->ry = ty;
  clip->rw = tw;
  clip->rh = th;
  clip->radii = r;

  wgpu_apply_clip(renderer);
}

//
//
//

static void wgpu_pop_clip(void *userdata) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth == 0)
    return;

  renderer->clip_depth--;
  wgpu_apply_clip(renderer);
}

//
//
//

static void wgpu_release_binding(wgpu_texture_t *entry) {
  if (!entry)
    return;

  if (entry->bind_group) {
    wgpuBindGroupRelease(entry->bind_group);
    entry->bind_group = null;
  }

  if (entry->sampler) {
    wgpuSamplerRelease(entry->sampler);
    entry->sampler = null;
  }
}

//
//
//

static b32 wgpu_create_binding(wgpu_renderer_t *renderer,
                               wgpu_texture_t *entry) {
  if (!renderer || !entry || !entry->view)
    return false;

  WGPUSamplerDescriptor sd = WGPU_SAMPLER_DESCRIPTOR_INIT;
  sd.addressModeU = WGPUAddressMode_ClampToEdge;
  sd.addressModeV = WGPUAddressMode_ClampToEdge;
  sd.addressModeW = WGPUAddressMode_ClampToEdge;
  sd.magFilter = entry->filter.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? WGPUFilterMode_Linear
                     : WGPUFilterMode_Nearest;
  sd.minFilter = entry->filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? WGPUFilterMode_Linear
                     : WGPUFilterMode_Nearest;
  sd.mipmapFilter = entry->filter.mip_filter == CHEESE_TEXTURE_MIP_LINEAR
                        ? WGPUMipmapFilterMode_Linear
                        : WGPUMipmapFilterMode_Nearest;
  sd.maxAnisotropy = 1;

  WGPUSampler sampler = wgpuDeviceCreateSampler(renderer->device, &sd);
  if (!sampler) {
    cheese_log_error("wgpu: sampler creation failed");
    return false;
  }

  WGPUBindGroupEntry entries[2] = {0};
  entries[0].binding = 0;
  entries[0].sampler = sampler;
  entries[1].binding = 1;
  entries[1].textureView = entry->view;

  WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
  bgd.layout = renderer->bind_group_layout;
  bgd.entryCount = 2;
  bgd.entries = entries;

  WGPUBindGroup bind_group = wgpuDeviceCreateBindGroup(renderer->device, &bgd);
  if (!bind_group) {
    wgpuSamplerRelease(sampler);
    cheese_log_error("wgpu: bind group creation failed");
    return false;
  }

  wgpu_release_binding(entry);
  entry->sampler = sampler;
  entry->bind_group = bind_group;

  return true;
}

//
//
//

static void wgpu_release_texture(wgpu_texture_t *entry) {
  if (!entry)
    return;

  wgpu_release_binding(entry);

  if (entry->view) {
    wgpuTextureViewRelease(entry->view);
    entry->view = null;
  }

  if (entry->texture) {
    wgpuTextureRelease(entry->texture);
    entry->texture = null;
  }

  entry->id = 0;
}

//
//
//

static WGPUTexture wgpu_make_texture(wgpu_renderer_t *renderer, u32 width,
                                     u32 height, WGPUTextureFormat format,
                                     const u8 *data) {
  WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
  td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
  td.dimension = WGPUTextureDimension_2D;
  td.size.width = width;
  td.size.height = height;
  td.size.depthOrArrayLayers = 1;
  td.format = format;
  td.mipLevelCount = 1;
  td.sampleCount = 1;

  WGPUTexture texture = wgpuDeviceCreateTexture(renderer->device, &td);
  if (!texture)
    return null;

  if (data) {
    WGPUTexelCopyTextureInfo dest = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    dest.texture = texture;
    dest.mipLevel = 0;
    dest.aspect = WGPUTextureAspect_All;

    WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
    layout.bytesPerRow = width * 4;
    layout.rowsPerImage = height;

    WGPUExtent3D extent = WGPU_EXTENT_3D_INIT;
    extent.width = width;
    extent.height = height;
    extent.depthOrArrayLayers = 1;

    wgpuQueueWriteTexture(renderer->queue, &dest, data,
                          (size_t)width * height * 4, &layout, &extent);
  }

  return texture;
}

//
//
//

static void wgpu_set_texture_filter(void *userdata, u32 texture_id,
                                    cheese_texture_filter_t filter) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  wgpu_texture_t *entry =
      renderer ? wgpu_find_texture(renderer, texture_id) : null;
  if (!entry)
    return;

  entry->filter = filter;
  wgpu_create_binding(renderer, entry);
}

//
//
//

static i32 wgpu_create_texture(void *userdata, u32 width, u32 height,
                               cheese_texture_format_t format, const u8 *data,
                               b32 mipmaps) {
  (void)mipmaps;

  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;

  if (format != CHEESE_TEXTURE_RGBA8) {
    cheese_log_error("wgpu: only RGBA8 textures are supported");
    return 0;
  }

  if (renderer->texture_count >= renderer->texture_cap) {
    u32 cap = renderer->texture_cap ? renderer->texture_cap * 2 : 16;
    wgpu_texture_t *grown = arena_alloc(renderer->arena, wgpu_texture_t, cap);
    if (renderer->texture_count > 0)
      memcpy(grown, renderer->textures,
             renderer->texture_count * sizeof(*grown));

    renderer->textures = grown;
    renderer->texture_cap = cap;
  }

  if (renderer->texture_count >= wgpu_MAX_TEXTURES) {
    cheese_log_error("wgpu: texture limit reached");
    return 0;
  }

  WGPUTexture texture = wgpu_make_texture(renderer, width, height,
                                          WGPUTextureFormat_RGBA8Unorm, data);
  if (!texture) {
    cheese_log_error("wgpu: texture creation failed");
    return 0;
  }

  WGPUTextureView view = wgpuTextureCreateView(texture, null);
  if (!view) {
    wgpuTextureRelease(texture);
    cheese_log_error("wgpu: texture view creation failed");
    return 0;
  }

  i32 id = renderer->next_texture_id++;
  wgpu_texture_t *entry = &renderer->textures[renderer->texture_count++];
  *entry = (wgpu_texture_t){
      .id = id,
      .texture = texture,
      .view = view,
      .width = width,
      .height = height,
      .filter = cheese_texture_filter_point(),
  };

  if (!wgpu_create_binding(renderer, entry)) {
    renderer->texture_count--;
    wgpu_release_texture(entry);
    return 0;
  }

  return id;
}

//
//
//

static void wgpu_delete_texture(void *userdata, u32 texture_id) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer)
    return;

  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;

    wgpu_release_texture(&renderer->textures[i]);
    renderer->textures[i] = renderer->textures[--renderer->texture_count];

    return;
  }
}

//
//
//

static void wgpu_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                       i32 y, u32 w, u32 h, const void *data,
                                       u64 data_size) {
  (void)data_size;

  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || !data || w == 0 || h == 0)
    return;

  wgpu_texture_t *entry = wgpu_find_texture(renderer, texture_id);
  if (!entry)
    return;

  WGPUTexelCopyTextureInfo dest = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
  dest.texture = entry->texture;
  dest.mipLevel = 0;
  dest.origin.x = (u32)x;
  dest.origin.y = (u32)y;
  dest.origin.z = 0;
  dest.aspect = WGPUTextureAspect_All;

  WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
  layout.bytesPerRow = w * 4;
  layout.rowsPerImage = h;

  WGPUExtent3D extent = WGPU_EXTENT_3D_INIT;
  extent.width = w;
  extent.height = h;
  extent.depthOrArrayLayers = 1;

  wgpuQueueWriteTexture(renderer->queue, &dest, data, (size_t)w * h * 4,
                        &layout, &extent);
}

//
//
//

static void wgpu_flush_deferred(void *userdata) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer)
    return;

  renderer->vert_count = 0;
  renderer->batch_count = 0;
  renderer->batch_ok = false;
  renderer->clip_depth = 0;
  renderer->transform = cheese_transform_identity();
  wgpu_apply_clip(renderer);
}

//
//
//

static void wgpu_configure_surface(wgpu_renderer_t *renderer) {
  WGPUSurfaceConfiguration config = WGPU_SURFACE_CONFIGURATION_INIT;
  config.device = renderer->device;
  config.format = renderer->surface_format;
  config.usage = WGPUTextureUsage_RenderAttachment;
  config.width = renderer->width;
  config.height = renderer->height;
  config.presentMode = WGPUPresentMode_Fifo;
  config.alphaMode = WGPUCompositeAlphaMode_Auto;

  wgpuSurfaceConfigure(renderer->surface, &config);
  renderer->surface_configured = true;
}

//
//
//

static void wgpu_flush_draws(void *userdata) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (!renderer || !renderer->surface || !renderer->device)
    return;

  if (!renderer->surface_configured)
    wgpu_configure_surface(renderer);

  WGPUSurfaceTexture surface_texture = WGPU_SURFACE_TEXTURE_INIT;
  wgpuSurfaceGetCurrentTexture(renderer->surface, &surface_texture);

  if (surface_texture.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
      surface_texture.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
    wgpu_configure_surface(renderer);
    WGPUSurfaceTexture fresh = WGPU_SURFACE_TEXTURE_INIT;
    surface_texture = fresh;
    wgpuSurfaceGetCurrentTexture(renderer->surface, &surface_texture);
  }

  if ((surface_texture.status !=
           WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
       surface_texture.status !=
           WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) ||
      !surface_texture.texture) {
    if (!renderer->present_failed_logged) {
      renderer->present_failed_logged = true;
      cheese_log_error("wgpu: surface texture acquisition failed (%d)",
                       (i32)surface_texture.status);
    }
    if (surface_texture.texture)
      wgpuTextureRelease(surface_texture.texture);
    return;
  }

  WGPUTextureView view = wgpuTextureCreateView(surface_texture.texture, null);
  if (!view) {
    wgpuTextureRelease(surface_texture.texture);
    cheese_log_error("wgpu: surface texture view creation failed");
    return;
  }

  if (renderer->vert_count > 0)
    wgpuQueueWriteBuffer(renderer->queue, renderer->vbo, 0, renderer->verts,
                         (size_t)renderer->vert_count * sizeof(wgpu_vertex_t));

  WGPUCommandEncoderDescriptor enc_desc = WGPU_COMMAND_ENCODER_DESCRIPTOR_INIT;
  WGPUCommandEncoder encoder =
      wgpuDeviceCreateCommandEncoder(renderer->device, &enc_desc);

  wgpu_rgba_t clear = wgpu_color(renderer->clear_color);
  WGPURenderPassColorAttachment color_attachment =
      WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
  color_attachment.view = view;
  color_attachment.loadOp = WGPULoadOp_Clear;
  color_attachment.storeOp = WGPUStoreOp_Store;
  color_attachment.clearValue = (WGPUColor){clear.r, clear.g, clear.b, clear.a};

  WGPURenderPassDescriptor pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
  pass_desc.colorAttachmentCount = 1;
  pass_desc.colorAttachments = &color_attachment;

  WGPURenderPassEncoder pass =
      wgpuCommandEncoderBeginRenderPass(encoder, &pass_desc);

  if (renderer->batch_count > 0 && renderer->vert_count > 0) {
    wgpuRenderPassEncoderSetPipeline(pass, renderer->pipeline);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, renderer->vbo, 0,
                                         (u64)renderer->vert_count *
                                             sizeof(wgpu_vertex_t));

    for (u32 i = 0; i < renderer->batch_count; i++) {
      wgpu_batch_t *batch = &renderer->batches[i];
      if (batch->count == 0 || batch->scissor.w == 0 || batch->scissor.h == 0)
        continue;

      wgpu_texture_t *entry =
          batch->texture_id ? wgpu_find_texture(renderer, batch->texture_id)
                            : &renderer->white;
      if (!entry || !entry->bind_group)
        entry = &renderer->white;
      if (!entry || !entry->bind_group)
        continue;

      wgpuRenderPassEncoderSetBindGroup(pass, 0, entry->bind_group, 0, null);
      wgpuRenderPassEncoderSetScissorRect(pass, batch->scissor.x,
                                          batch->scissor.y, batch->scissor.w,
                                          batch->scissor.h);
      wgpuRenderPassEncoderDraw(pass, batch->count, 1, batch->first, 0);
    }
  }

  wgpuRenderPassEncoderEnd(pass);
  wgpuRenderPassEncoderRelease(pass);

  WGPUCommandBufferDescriptor cmd_desc = WGPU_COMMAND_BUFFER_DESCRIPTOR_INIT;
  WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, &cmd_desc);
  wgpuQueueSubmit(renderer->queue, 1, &commands);
  wgpuCommandBufferRelease(commands);
  wgpuCommandEncoderRelease(encoder);

  WGPUStatus status = wgpuSurfacePresent(renderer->surface);
  if (status != WGPUStatus_Success && !renderer->present_failed_logged) {
    renderer->present_failed_logged = true;
    cheese_log_error("wgpu: surface present failed (%d)", (i32)status);
  }

  wgpuTextureViewRelease(view);
  wgpuTextureRelease(surface_texture.texture);
}

//
//
//

static void wgpu_set_transform(void *userdata, cheese_transform_t transform) {
  wgpu_renderer_t *renderer = (wgpu_renderer_t *)userdata;
  if (renderer)
    renderer->transform = transform;
}

//
//
//

static void wgpu_on_uncaptured_error(WGPUDevice const *device,
                                     WGPUErrorType type, WGPUStringView message,
                                     void *userdata1, void *userdata2) {
  (void)device;
  (void)type;
  (void)userdata1;
  (void)userdata2;
  wgpu_log_message("wgpu: uncaptured error", message);
}

//
//
//

static void wgpu_on_device_lost(WGPUDevice const *device,
                                WGPUDeviceLostReason reason,
                                WGPUStringView message, void *userdata1,
                                void *userdata2) {
  (void)device;
  (void)reason;
  (void)userdata1;
  (void)userdata2;
  wgpu_log_message("wgpu: device lost", message);
}

//
//
//

typedef struct {
  WGPUAdapter adapter;
  WGPURequestAdapterStatus status;
  b32 done;
} wgpu_adapter_request_t;

static void wgpu_on_adapter_request(WGPURequestAdapterStatus status,
                                    WGPUAdapter adapter, WGPUStringView message,
                                    void *userdata1, void *userdata2) {
  (void)userdata2;
  wgpu_adapter_request_t *request = (wgpu_adapter_request_t *)userdata1;
  request->status = status;
  request->adapter = adapter;
  request->done = true;

  if (status != WGPURequestAdapterStatus_Success)
    wgpu_log_message("wgpu: adapter request failed", message);
}

//
//
//

typedef struct {
  WGPUDevice device;
  WGPURequestDeviceStatus status;
  b32 done;
} wgpu_device_request_t;

static void wgpu_on_device_request(WGPURequestDeviceStatus status,
                                   WGPUDevice device, WGPUStringView message,
                                   void *userdata1, void *userdata2) {
  (void)userdata2;
  wgpu_device_request_t *request = (wgpu_device_request_t *)userdata1;
  request->status = status;
  request->device = device;
  request->done = true;

  if (status != WGPURequestDeviceStatus_Success)
    wgpu_log_message("wgpu: device request failed", message);
}

//
//
//

static b32 wgpu_wait_done(WGPUInstance instance, b32 *done) {
  for (u32 i = 0; i < 100000 && !*done; i++)
    wgpuInstanceProcessEvents(instance);

  return *done;
}

//
//
//

static b32 wgpu_build_pipeline(wgpu_renderer_t *renderer) {
  WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
  wgsl.code = (WGPUStringView){wgpu_shader_src, WGPU_STRLEN};

  WGPUShaderModuleDescriptor smd = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
  smd.nextInChain = &wgsl.chain;

  renderer->shader = wgpuDeviceCreateShaderModule(renderer->device, &smd);
  if (!renderer->shader) {
    cheese_log_error("wgpu: shader module creation failed");
    return false;
  }

  WGPUBindGroupLayoutEntry entries[2] = {0};
  entries[0].binding = 0;
  entries[0].visibility = WGPUShaderStage_Fragment;
  entries[0].sampler.type = WGPUSamplerBindingType_Filtering;
  entries[1].binding = 1;
  entries[1].visibility = WGPUShaderStage_Fragment;
  entries[1].texture.sampleType = WGPUTextureSampleType_Float;
  entries[1].texture.viewDimension = WGPUTextureViewDimension_2D;

  WGPUBindGroupLayoutDescriptor bgl_desc =
      WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
  bgl_desc.entryCount = 2;
  bgl_desc.entries = entries;

  renderer->bind_group_layout =
      wgpuDeviceCreateBindGroupLayout(renderer->device, &bgl_desc);
  if (!renderer->bind_group_layout) {
    cheese_log_error("wgpu: bind group layout creation failed");
    return false;
  }

  WGPUPipelineLayoutDescriptor pl_desc = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
  pl_desc.bindGroupLayoutCount = 1;
  pl_desc.bindGroupLayouts = &renderer->bind_group_layout;

  renderer->pipeline_layout =
      wgpuDeviceCreatePipelineLayout(renderer->device, &pl_desc);
  if (!renderer->pipeline_layout) {
    cheese_log_error("wgpu: pipeline layout creation failed");
    return false;
  }

  WGPUVertexAttribute attributes[5] = {0};
  attributes[0].format = WGPUVertexFormat_Float32x2;
  attributes[0].offset = offsetof(wgpu_vertex_t, x);
  attributes[0].shaderLocation = 0;
  attributes[1].format = WGPUVertexFormat_Float32x2;
  attributes[1].offset = offsetof(wgpu_vertex_t, u);
  attributes[1].shaderLocation = 1;
  attributes[2].format = WGPUVertexFormat_Float32x4;
  attributes[2].offset = offsetof(wgpu_vertex_t, r);
  attributes[2].shaderLocation = 2;
  attributes[3].format = WGPUVertexFormat_Float32x4;
  attributes[3].offset = offsetof(wgpu_vertex_t, clip_x);
  attributes[3].shaderLocation = 3;
  attributes[4].format = WGPUVertexFormat_Float32x4;
  attributes[4].offset = offsetof(wgpu_vertex_t, radius_tl);
  attributes[4].shaderLocation = 4;

  WGPUVertexBufferLayout vertex_buffer = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
  vertex_buffer.stepMode = WGPUVertexStepMode_Vertex;
  vertex_buffer.arrayStride = sizeof(wgpu_vertex_t);
  vertex_buffer.attributeCount = 5;
  vertex_buffer.attributes = attributes;

  WGPUBlendState blend = WGPU_BLEND_STATE_INIT;
  blend.color.operation = WGPUBlendOperation_Add;
  blend.color.srcFactor = WGPUBlendFactor_SrcAlpha;
  blend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
  blend.alpha.operation = WGPUBlendOperation_Add;
  blend.alpha.srcFactor = WGPUBlendFactor_One;
  blend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;

  WGPUColorTargetState target = WGPU_COLOR_TARGET_STATE_INIT;
  target.format = renderer->surface_format;
  target.blend = &blend;
  target.writeMask = WGPUColorWriteMask_All;

  WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
  fragment.module = renderer->shader;
  fragment.entryPoint = (WGPUStringView){"fs_main", WGPU_STRLEN};
  fragment.targetCount = 1;
  fragment.targets = &target;

  WGPURenderPipelineDescriptor pipeline_desc =
      WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
  pipeline_desc.layout = renderer->pipeline_layout;
  pipeline_desc.vertex.module = renderer->shader;
  pipeline_desc.vertex.entryPoint = (WGPUStringView){"vs_main", WGPU_STRLEN};
  pipeline_desc.vertex.bufferCount = 1;
  pipeline_desc.vertex.buffers = &vertex_buffer;
  pipeline_desc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
  pipeline_desc.primitive.frontFace = WGPUFrontFace_CCW;
  pipeline_desc.primitive.cullMode = WGPUCullMode_None;
  pipeline_desc.multisample.count = 1;
  pipeline_desc.multisample.mask = 0xFFFFFFFF;
  pipeline_desc.multisample.alphaToCoverageEnabled = WGPU_FALSE;
  pipeline_desc.fragment = &fragment;

  renderer->pipeline =
      wgpuDeviceCreateRenderPipeline(renderer->device, &pipeline_desc);
  if (!renderer->pipeline) {
    cheese_log_error("wgpu: render pipeline creation failed");
    return false;
  }

  return true;
}

//
//
//

static void wgpu_cleanup(wgpu_renderer_t *renderer) {
  if (!renderer)
    return;

  for (u32 i = 0; i < renderer->texture_count; i++)
    wgpu_release_texture(&renderer->textures[i]);
  renderer->texture_count = 0;

  wgpu_release_texture(&renderer->white);

  if (renderer->pipeline) {
    wgpuRenderPipelineRelease(renderer->pipeline);
    renderer->pipeline = null;
  }

  if (renderer->pipeline_layout) {
    wgpuPipelineLayoutRelease(renderer->pipeline_layout);
    renderer->pipeline_layout = null;
  }

  if (renderer->bind_group_layout) {
    wgpuBindGroupLayoutRelease(renderer->bind_group_layout);
    renderer->bind_group_layout = null;
  }

  if (renderer->shader) {
    wgpuShaderModuleRelease(renderer->shader);
    renderer->shader = null;
  }

  if (renderer->vbo) {
    wgpuBufferRelease(renderer->vbo);
    renderer->vbo = null;
  }

  if (renderer->surface) {
    if (renderer->surface_configured)
      wgpuSurfaceUnconfigure(renderer->surface);
    wgpuSurfaceRelease(renderer->surface);
    renderer->surface = null;
    renderer->surface_configured = false;
  }

  if (renderer->queue) {
    wgpuQueueRelease(renderer->queue);
    renderer->queue = null;
  }

  if (renderer->device) {
    wgpuDeviceRelease(renderer->device);
    renderer->device = null;
  }

  if (renderer->adapter) {
    wgpuAdapterRelease(renderer->adapter);
    renderer->adapter = null;
  }

  if (renderer->instance) {
    wgpuInstanceRelease(renderer->instance);
    renderer->instance = null;
  }
}

//
//
//

cheese_renderer_t cheese_create_wgpu_renderer(cheese_wgpu_surface_t surface,
                                              arena_t *arena) {
  if (!arena || !surface.display || !surface.window) {
    cheese_log_error("wgpu: invalid surface or arena");
    return (cheese_renderer_t){0};
  }

  wgpu_renderer_t *renderer = arena_alloc_zeroed(arena, wgpu_renderer_t, 1);
  renderer->arena = arena;
  renderer->width = surface.width > 0 ? surface.width : 1;
  renderer->height = surface.height > 0 ? surface.height : 1;
  renderer->clear_color = 0xFF000000;
  renderer->transform = cheese_transform_identity();
  renderer->next_texture_id = 1;

  WGPUInstanceExtras instance_extras = {0};
  instance_extras.chain.sType = (WGPUSType)WGPUSType_InstanceExtras;
  instance_extras.backends = WGPUInstanceBackend_Vulkan;
  WGPUInstanceDescriptor instance_desc = WGPU_INSTANCE_DESCRIPTOR_INIT;
  instance_desc.nextInChain = &instance_extras.chain;
  renderer->instance = wgpuCreateInstance(&instance_desc);
  if (!renderer->instance) {
    cheese_log_error("wgpu: instance creation failed");
    return (cheese_renderer_t){0};
  }

  WGPUSurfaceDescriptor surface_desc = WGPU_SURFACE_DESCRIPTOR_INIT;
  WGPUSurfaceSourceWaylandSurface wayland =
      WGPU_SURFACE_SOURCE_WAYLAND_SURFACE_INIT;
  WGPUSurfaceSourceXCBWindow xcb = WGPU_SURFACE_SOURCE_XCB_WINDOW_INIT;
  if (surface.backend == CHEESE_WGPU_BACKEND_WAYLAND) {
    wayland.display = surface.display;
    wayland.surface = surface.window;
    surface_desc.nextInChain = &wayland.chain;
  } else {
    xcb.connection = surface.display;
    xcb.window = (uint32_t)(uintptr_t)surface.window;
    surface_desc.nextInChain = &xcb.chain;
  }

  renderer->surface =
      wgpuInstanceCreateSurface(renderer->instance, &surface_desc);
  if (!renderer->surface) {
    cheese_log_error("wgpu: surface creation failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  WGPURequestAdapterOptions adapter_options = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
  adapter_options.compatibleSurface = renderer->surface;

  wgpu_adapter_request_t adapter_request = {0};
  WGPURequestAdapterCallbackInfo adapter_cb =
      WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
  adapter_cb.mode = WGPUCallbackMode_AllowProcessEvents;
  adapter_cb.callback = wgpu_on_adapter_request;
  adapter_cb.userdata1 = &adapter_request;

  wgpuInstanceRequestAdapter(renderer->instance, &adapter_options, adapter_cb);
  if (!wgpu_wait_done(renderer->instance, &adapter_request.done) ||
      adapter_request.status != WGPURequestAdapterStatus_Success ||
      !adapter_request.adapter) {
    cheese_log_error("wgpu: adapter request failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->adapter = adapter_request.adapter;

  WGPUDeviceDescriptor device_desc = WGPU_DEVICE_DESCRIPTOR_INIT;
  device_desc.deviceLostCallbackInfo.callback = wgpu_on_device_lost;
  device_desc.uncapturedErrorCallbackInfo.callback = wgpu_on_uncaptured_error;

  wgpu_device_request_t device_request = {0};
  WGPURequestDeviceCallbackInfo device_cb =
      WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
  device_cb.mode = WGPUCallbackMode_AllowProcessEvents;
  device_cb.callback = wgpu_on_device_request;
  device_cb.userdata1 = &device_request;

  wgpuAdapterRequestDevice(renderer->adapter, &device_desc, device_cb);
  if (!wgpu_wait_done(renderer->instance, &device_request.done) ||
      device_request.status != WGPURequestDeviceStatus_Success ||
      !device_request.device) {
    cheese_log_error("wgpu: device request failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->device = device_request.device;
  renderer->queue = wgpuDeviceGetQueue(renderer->device);
  if (!renderer->queue) {
    cheese_log_error("wgpu: queue retrieval failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  WGPUSurfaceCapabilities caps = WGPU_SURFACE_CAPABILITIES_INIT;
  if (wgpuSurfaceGetCapabilities(renderer->surface, renderer->adapter, &caps) !=
          WGPUStatus_Success ||
      caps.formatCount == 0 || !caps.formats) {
    cheese_log_error("wgpu: surface capabilities query failed");
    wgpuSurfaceCapabilitiesFreeMembers(caps);
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->surface_format = caps.formats[0];
  for (size_t i = 0; i < caps.formatCount; i++) {
    if (caps.formats[i] == WGPUTextureFormat_BGRA8Unorm ||
        caps.formats[i] == WGPUTextureFormat_RGBA8Unorm) {
      renderer->surface_format = caps.formats[i];
      break;
    }
  }
  wgpuSurfaceCapabilitiesFreeMembers(caps);

  wgpu_configure_surface(renderer);

  if (!wgpu_build_pipeline(renderer)) {
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->vert_cap = wgpu_MAX_VERTS;
  renderer->verts = arena_alloc(arena, wgpu_vertex_t, renderer->vert_cap);
  renderer->batches = arena_alloc(arena, wgpu_batch_t, wgpu_MAX_BATCHES);

  WGPUBufferDescriptor buffer_desc = WGPU_BUFFER_DESCRIPTOR_INIT;
  buffer_desc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
  buffer_desc.size = (u64)renderer->vert_cap * sizeof(wgpu_vertex_t);
  renderer->vbo = wgpuDeviceCreateBuffer(renderer->device, &buffer_desc);
  if (!renderer->vbo) {
    cheese_log_error("wgpu: vertex buffer creation failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  u8 white_pixels[4] = {255, 255, 255, 255};
  renderer->white.texture = wgpu_make_texture(
      renderer, 1, 1, WGPUTextureFormat_RGBA8Unorm, white_pixels);
  if (!renderer->white.texture) {
    cheese_log_error("wgpu: white texture creation failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->white.view = wgpuTextureCreateView(renderer->white.texture, null);
  renderer->white.width = 1;
  renderer->white.height = 1;
  renderer->white.filter = cheese_texture_filter_point();
  if (!renderer->white.view ||
      !wgpu_create_binding(renderer, &renderer->white)) {
    cheese_log_error("wgpu: white texture binding creation failed");
    wgpu_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  wgpu_apply_clip(renderer);

  cheese_renderer_t result = {0};
  result.userdata = renderer;
  result.sdf_text = false;

  result.draw_rect = wgpu_draw_rect;
  result.draw_rect_gradient = wgpu_draw_rect_gradient;
  result.draw_triangles = wgpu_draw_triangles;
  result.draw_texture = wgpu_draw_texture;
  result.draw_line = wgpu_draw_line;
  result.draw_arc = wgpu_draw_arc;
  result.draw_text = wgpu_draw_text;
  result.set_transform = wgpu_set_transform;
  result.push_clip = wgpu_push_clip;
  result.push_clip_rounded = wgpu_push_clip_rounded;
  result.pop_clip = wgpu_pop_clip;
  result.create_texture = wgpu_create_texture;
  result.set_texture_filter = wgpu_set_texture_filter;
  result.delete_texture = wgpu_delete_texture;
  result.update_texture_region = wgpu_update_texture_region;
  result.flush_deferred = wgpu_flush_deferred;
  result.flush_draws = wgpu_flush_draws;

  return result;
}

//
//
//

void cheese_wgpu_resize(cheese_renderer_t *renderer, u32 width, u32 height) {
  if (!renderer || !renderer->userdata)
    return;

  wgpu_renderer_t *r = (wgpu_renderer_t *)renderer->userdata;

  if (width == 0)
    width = 1;
  if (height == 0)
    height = 1;
  if (r->width == width && r->height == height)
    return;

  r->width = width;
  r->height = height;

  if (r->surface && r->device)
    wgpu_configure_surface(r);

  wgpu_apply_clip(r);
}

//
//
//

void cheese_wgpu_set_clear_color(cheese_renderer_t *renderer,
                                 cheese_color_t color) {
  if (!renderer || !renderer->userdata)
    return;

  ((wgpu_renderer_t *)renderer->userdata)->clear_color = color;
}

//
//
//

void cheese_destroy_wgpu_renderer(cheese_renderer_t *renderer) {
  if (!renderer || !renderer->userdata)
    return;

  wgpu_renderer_t *r = (wgpu_renderer_t *)renderer->userdata;
  wgpu_cleanup(r);

  renderer->userdata = null;
}
