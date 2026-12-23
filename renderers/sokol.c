/***********************************/

#define SOKOL_GFX_IMPL
#define SOKOL_APP_IMPL
#define SOKOL_GLUE_IMPL
#ifndef SOKOL_GLES3
#define SOKOL_GLES3
#endif

#include <math.h>
#include <stddef.h>
#include <string.h>

#include <GLES3/gl3.h>
#include <sokol/sokol_app.h>
#include <sokol/sokol_gfx.h>
#include <sokol/sokol_glue.h>

#define SOKOL_LOG_IMPL
#include <sokol/sokol_log.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/transform.h>
#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <renderers/sokol.h>
#include <renderers/sokol_shaders.h>

/***********************************/

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

#define sokol_MAX_VERTS 16384
#define sokol_VBO_VERTS 131072
#define sokol_RECT_SEG 10
#define sokol_ARC_SEG 36

typedef struct {
  f32 r, g, b, a;
} sokol_rgba_t;

typedef struct {
  f32 x, y;
  f32 u, v;
  f32 r, g, b, a;
} sokol_vertex_t;

typedef struct {
  f32 viewport[2];
} sokol_vs_params_t;

typedef struct {
  f32 clip_rect[4];
  f32 clip_radii[4];
  i32 clip_enabled;
} sokol_fs_params_t;

typedef struct {
  GLuint texture;
  GLuint gl_sampler;
  sg_image image;
  sg_sampler sampler;
} sokol_surface_t;

typedef struct {
  i32 id;
  sokol_surface_t surface;
  u32 width, height;
  b32 mipmaps;
  cheese_texture_filter_t filter;
} sokol_texture_t;

typedef struct {
  i32 x, y, w, h;
  b32 rounded;
  f32 rx, ry, rw, rh;
  cheese_corners_t radii;
} sokol_clip_t;

typedef struct {
  arena_t *arena;
  sg_shader shader;
  sg_pipeline pipeline;
  sg_buffer vbo;
  sokol_vertex_t *verts;
  u32 vert_count, vert_cap;
  u32 width, height;
  u32 pending_texture_id;

  cheese_transform_t transform;
  sokol_clip_t clip_stack[32];
  u32 clip_depth;
  b32 clip_rounded;
  f32 clip_rect[4];
  cheese_corners_t clip_radii;

  b32 pass_active;
  b32 overflow_logged;
  b32 has_anisotropy;
  f32 max_anisotropy;
  cheese_color_t clear_color;

  sokol_surface_t white;
  sokol_texture_t *textures; // Dynamic array.
  u32 texture_count, texture_cap;
  i32 next_texture_id;
} sokol_renderer_t;

static f32 sokol_min(f32 a, f32 b) { return a < b ? a : b; }

//
//
//

static sokol_rgba_t sokol_color(cheese_color_t color) {
  return (sokol_rgba_t){
      .r = (f32)((color >> 16) & 0xFF) / 255.0f,
      .g = (f32)((color >> 8) & 0xFF) / 255.0f,
      .b = (f32)((color >> 0) & 0xFF) / 255.0f,
      .a = (f32)((color >> 24) & 0xFF) / 255.0f,
  };
}

//
//
//

static sokol_rgba_t sokol_gradient_at(f32 px, f32 py, f32 x, f32 y, f32 w,
                                      f32 h, cheese_gradient_t g) {
  f32 u = w > 0.0f ? (px - x) / w : 0.0f;
  f32 v = h > 0.0f ? (py - y) / h : 0.0f;
  f32 w00 = (1.0f - u) * (1.0f - v);
  f32 w10 = u * (1.0f - v);
  f32 w01 = (1.0f - u) * v;
  f32 w11 = u * v;

  sokol_rgba_t tl = sokol_color(g.top_left);
  sokol_rgba_t tr = sokol_color(g.top_right);
  sokol_rgba_t bl = sokol_color(g.bottom_left);
  sokol_rgba_t br = sokol_color(g.bottom_right);

  return (sokol_rgba_t){
      .r = tl.r * w00 + tr.r * w10 + bl.r * w01 + br.r * w11,
      .g = tl.g * w00 + tr.g * w10 + bl.g * w01 + br.g * w11,
      .b = tl.b * w00 + tr.b * w10 + bl.b * w01 + br.b * w11,
      .a = tl.a * w00 + tr.a * w10 + bl.a * w01 + br.a * w11,
  };
}

//
//
//

static sokol_texture_t *sokol_find_texture(sokol_renderer_t *renderer,
                                           u32 texture_id) {
  for (u32 i = 0; i < renderer->texture_count; i++)
    if ((u32)renderer->textures[i].id == texture_id)
      return &renderer->textures[i];

  return null;
}

//
//
//

static void sokol_apply_clip(sokol_renderer_t *renderer) {
  if (renderer->clip_depth == 0)
    sg_apply_scissor_rect(0, 0, (i32)renderer->width, (i32)renderer->height,
                          true);
  else {
    sokol_clip_t *clip = &renderer->clip_stack[renderer->clip_depth - 1];

    if (clip->w <= 0 || clip->h <= 0)
      sg_apply_scissor_rect(0, 0, 0, 0, true);
    else
      sg_apply_scissor_rect(clip->x, clip->y, clip->w, clip->h, true);
  }

  i32 rounded = -1;
  for (i32 i = (i32)renderer->clip_depth - 1; i >= 0; i--)
    if (renderer->clip_stack[i].rounded) {
      rounded = i;
      break;
    }

  if (rounded >= 0) {
    sokol_clip_t *clip = &renderer->clip_stack[rounded];
    renderer->clip_rounded = true;
    renderer->clip_rect[0] = clip->rx;
    renderer->clip_rect[1] = clip->ry;
    renderer->clip_rect[2] = clip->rw;
    renderer->clip_rect[3] = clip->rh;
    renderer->clip_radii = clip->radii;
  } else
    renderer->clip_rounded = false;
}

//
//
//

static void sokol_flush(sokol_renderer_t *renderer) {
  if (renderer->vert_count == 0)
    return;

  if (!renderer->pass_active) {
    renderer->vert_count = 0;

    return;
  }

  u32 bytes = renderer->vert_count * (u32)sizeof(sokol_vertex_t);
  if (sg_query_buffer_will_overflow(renderer->vbo, bytes)) {
    if (!renderer->overflow_logged) {
      renderer->overflow_logged = true;
      cheese_log_error("sokol: vertex buffer overflow, dropping draw");
    }

    renderer->vert_count = 0;

    return;
  }

  i32 offset = sg_append_buffer(
      renderer->vbo, &(sg_range){.ptr = renderer->verts, .size = bytes});

  sokol_surface_t *surface = &renderer->white;
  if (renderer->pending_texture_id != 0) {
    sokol_texture_t *entry =
        sokol_find_texture(renderer, renderer->pending_texture_id);
    if (entry)
      surface = &entry->surface;
  }

  sokol_vs_params_t vs = {
      .viewport = {(f32)renderer->width, (f32)renderer->height},
  };

  sokol_fs_params_t fs = {
      .clip_rect = {renderer->clip_rect[0], renderer->clip_rect[1],
                    renderer->clip_rect[2], renderer->clip_rect[3]},
      .clip_radii = {renderer->clip_radii.top_left,
                     renderer->clip_radii.top_right,
                     renderer->clip_radii.bottom_right,
                     renderer->clip_radii.bottom_left},
      .clip_enabled = renderer->clip_rounded ? 1 : 0,
  };

  sg_apply_pipeline(renderer->pipeline);

  sg_bindings bindings = {
      .vertex_buffers[0] = renderer->vbo,
      .vertex_buffer_offsets[0] = offset,
      .fs =
          {
              .images[0] = surface->image,
              .samplers[0] = surface->sampler,
          },
  };
  sg_apply_bindings(&bindings);
  sg_apply_uniforms(SG_SHADERSTAGE_VS, 0, &(sg_range){&vs, sizeof(vs)});
  sg_apply_uniforms(SG_SHADERSTAGE_FS, 0, &(sg_range){&fs, sizeof(fs)});
  sg_draw(0, (i32)renderer->vert_count, 1);

  renderer->vert_count = 0;
}

//
//
//

static void sokol_set_texture(sokol_renderer_t *renderer, u32 texture_id) {
  if (renderer->pending_texture_id != texture_id) {
    sokol_flush(renderer);
    renderer->pending_texture_id = texture_id;
  }
}

//
//
//

static void sokol_transform_point(const sokol_renderer_t *renderer, f32 *x,
                                  f32 *y) {
  f32 px = *x, py = *y;
  cheese_transform_t t = renderer->transform;

  *x = t.a * px + t.c * py + t.e;
  *y = t.b * px + t.d * py + t.f;
}

//
//
//

static f32 sokol_transform_scale(const sokol_renderer_t *renderer) {
  cheese_transform_t t = renderer->transform;
  f32 sx = sqrtf(t.a * t.a + t.b * t.b);
  f32 sy = sqrtf(t.c * t.c + t.d * t.d);

  return sx < sy ? sx : sy;
}

//
//
//

static void sokol_transform_aabb(const sokol_renderer_t *renderer, f32 x, f32 y,
                                 f32 w, f32 h, f32 *ox, f32 *oy, f32 *ow,
                                 f32 *oh) {
  cheese_transform_t t = renderer->transform;

  if (t.a == 1.0f && t.b == 0.0f && t.c == 0.0f && t.d == 1.0f && t.e == 0.0f &&
      t.f == 0.0f) {
    *ox = x;
    *oy = y;
    *ow = w;
    *oh = h;

    return;
  }

  f32 xs[4] = {x, x + w, x + w, x};
  f32 ys[4] = {y, y, y + h, y + h};
  f32 min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;

  for (u32 i = 0; i < 4; i++) {
    f32 px = xs[i], py = ys[i];
    sokol_transform_point(renderer, &px, &py);

    if (i == 0 || px < min_x)
      min_x = px;
    if (i == 0 || px > max_x)
      max_x = px;
    if (i == 0 || py < min_y)
      min_y = py;
    if (i == 0 || py > max_y)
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

static void sokol_vert_push(sokol_renderer_t *renderer, f32 x, f32 y, f32 u,
                            f32 v, sokol_rgba_t color) {
  if (renderer->vert_count >= renderer->vert_cap)
    sokol_flush(renderer);
  if (renderer->vert_count >= renderer->vert_cap)
    return;

  sokol_transform_point(renderer, &x, &y);
  renderer->verts[renderer->vert_count++] = (sokol_vertex_t){
      x, y, u, v, color.r, color.g, color.b, color.a,
  };
}

//
//
//

static void sokol_tri(sokol_renderer_t *renderer, sokol_rgba_t c0,
                      sokol_rgba_t c1, sokol_rgba_t c2, f32 x0, f32 y0, f32 x1,
                      f32 y1, f32 x2, f32 y2) {
  sokol_vert_push(renderer, x0, y0, 0.0f, 0.0f, c0);
  sokol_vert_push(renderer, x1, y1, 0.0f, 0.0f, c1);
  sokol_vert_push(renderer, x2, y2, 0.0f, 0.0f, c2);
}

//
//
//

static void sokol_quad(sokol_renderer_t *renderer, sokol_rgba_t color, f32 x0,
                       f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3) {
  sokol_tri(renderer, color, color, color, x0, y0, x1, y1, x2, y2);
  sokol_tri(renderer, color, color, color, x0, y0, x2, y2, x3, y3);
}

//
//
//

// Scales per-corner radii so no two adjacent radii overlap a side.
static cheese_corners_t sokol_scale_radii(cheese_corners_t radius, f32 w,
                                          f32 h) {
  f32 tl = radius.top_left > 0 ? radius.top_left : 0.0f;
  f32 tr = radius.top_right > 0 ? radius.top_right : 0.0f;
  f32 br = radius.bottom_right > 0 ? radius.bottom_right : 0.0f;
  f32 bl = radius.bottom_left > 0 ? radius.bottom_left : 0.0f;

  f32 sc = 1.0f;
  if (tl + tr > w && tl + tr > 0)
    sc = sokol_min(sc, w / (tl + tr));
  if (bl + br > w && bl + br > 0)
    sc = sokol_min(sc, w / (bl + br));
  if (tl + bl > h && tl + bl > 0)
    sc = sokol_min(sc, h / (tl + bl));
  if (tr + br > h && tr + br > 0)
    sc = sokol_min(sc, h / (tr + br));

  return cheese_corners(tl * sc, tr * sc, br * sc, bl * sc);
}

//
//
//

static void sokol_draw_rect_gradient(void *userdata, cheese_corners_t radius,
                                     f32 x, f32 y, f32 w, f32 h,
                                     cheese_gradient_t colors) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || w <= 0.0f || h <= 0.0f)
    return;

  sokol_set_texture(renderer, 0);
  cheese_corners_t r = sokol_scale_radii(radius, w, h);

  f32 tl = r.top_left, tr = r.top_right, br = r.bottom_right,
      bl = r.bottom_left;
  if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
    sokol_rgba_t ctl = sokol_color(colors.top_left);
    sokol_rgba_t ctr = sokol_color(colors.top_right);
    sokol_rgba_t cbl = sokol_color(colors.bottom_left);
    sokol_rgba_t cbr = sokol_color(colors.bottom_right);

    sokol_vert_push(renderer, x, y, 0, 0, ctl);
    sokol_vert_push(renderer, x + w, y, 0, 0, ctr);
    sokol_vert_push(renderer, x + w, y + h, 0, 0, cbr);
    sokol_vert_push(renderer, x, y, 0, 0, ctl);
    sokol_vert_push(renderer, x + w, y + h, 0, 0, cbr);
    sokol_vert_push(renderer, x, y + h, 0, 0, cbl);
    return;
  }

  f32 pts[4 * (sokol_RECT_SEG + 1)][2];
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

    for (u32 i = 0; i <= sokol_RECT_SEG; i++) {
      f32 t = corners[k].a0 +
              (f32)i / (f32)sokol_RECT_SEG * (corners[k].a1 - corners[k].a0);

      pts[n][0] = corners[k].cx + corners[k].cr * cosf(t);
      pts[n][1] = corners[k].cy + corners[k].cr * sinf(t);
      n++;
    }
  }

  f32 cx = x + w * 0.5f;
  f32 cy = y + h * 0.5f;
  sokol_rgba_t cc = sokol_gradient_at(cx, cy, x, y, w, h, colors);

  for (u32 i = 0; i < n; i++) {
    f32 *a = pts[i];
    f32 *b = pts[(i + 1) % n];
    sokol_rgba_t ca = sokol_gradient_at(a[0], a[1], x, y, w, h, colors);
    sokol_rgba_t cb = sokol_gradient_at(b[0], b[1], x, y, w, h, colors);

    sokol_tri(renderer, cc, ca, cb, cx, cy, a[0], a[1], b[0], b[1]);
  }
}

//
//
//

// Flat-color rect: delegates with four equal corner colors.
static void sokol_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                            f32 y, f32 w, f32 h, cheese_color_t color) {
  sokol_draw_rect_gradient(userdata, radius, x, y, w, h,
                           (cheese_gradient_t){color, color, color, color});
}

//
//
//

static void sokol_draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                            f32 thickness, cheese_color_t color) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer)
    return;

  sokol_rgba_t c = sokol_color(color);
  f32 dx = x2 - x1;
  f32 dy = y2 - y1;
  f32 len = sqrtf(dx * dx + dy * dy);

  if (len < 0.0001f)
    return;

  sokol_set_texture(renderer, 0);

  f32 half = htils_max(thickness * 0.5f, 0.5f);
  f32 nx = -dy / len;
  f32 ny = dx / len;

  sokol_quad(renderer, c, x1 + nx * half, y1 + ny * half, x2 + nx * half,
             y2 + ny * half, x2 - nx * half, y2 - ny * half, x1 - nx * half,
             y1 - ny * half);
}

//
//
//

static void sokol_draw_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                           f32 start_angle, f32 end_angle, f32 thickness,
                           cheese_color_t color) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || radius <= 0.0f)
    return;

  sokol_set_texture(renderer, 0);

  sokol_rgba_t c = sokol_color(color);

  start_angle = fmodf(start_angle, 2.0f * (f32)M_PI);
  end_angle = fmodf(end_angle, 2.0f * (f32)M_PI);
  while (start_angle >= end_angle)
    end_angle += 2.0f * (f32)M_PI;

  f32 range = end_angle - start_angle;

  if (range <= 0.0f)
    return;

  u32 segments = (u32)(range / (2.0f * (f32)M_PI) * (f32)sokol_ARC_SEG);
  segments = htils_max(segments, 3);

  if (thickness <= 0.0f) {
    for (u32 i = 0; i < segments; i++) {
      f32 t0 = start_angle + (f32)i / (f32)segments * range;
      f32 t1 = start_angle + (f32)(i + 1) / (f32)segments * range;

      sokol_tri(renderer, c, c, c, cx, cy, cx + radius * cosf(t0),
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

    sokol_quad(renderer, c, cx + radius * cos0, cy + radius * sin0,
               cx + radius * cos1, cy + radius * sin1, cx + inner * cos1,
               cy + inner * sin1, cx + inner * cos0, cy + inner * sin0);
  }
}

//
//
//

static void sokol_draw_triangles(void *userdata,
                                 const cheese_vertex_t *vertices, u32 count) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || !vertices)
    return;

  sokol_set_texture(renderer, 0);

  for (u32 i = 0; i < count; i++)
    sokol_vert_push(renderer, vertices[i].x, vertices[i].y, 0.0f, 0.0f,
                    sokol_color(vertices[i].color));
}

//
//
//

static void sokol_draw_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                               u32 texture_id, cheese_color_t color) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  sokol_texture_t *entry =
      renderer ? sokol_find_texture(renderer, texture_id) : null;
  if (!entry)
    return;

  sokol_set_texture(renderer, texture_id);

  sokol_rgba_t c = sokol_color(color);

  sokol_vert_push(renderer, x, y, 0.0f, 0.0f, c);
  sokol_vert_push(renderer, x + w, y, 1.0f, 0.0f, c);
  sokol_vert_push(renderer, x + w, y + h, 1.0f, 1.0f, c);
  sokol_vert_push(renderer, x, y, 0.0f, 0.0f, c);
  sokol_vert_push(renderer, x + w, y + h, 1.0f, 1.0f, c);
  sokol_vert_push(renderer, x, y + h, 0.0f, 1.0f, c);
}

//
//
//

static void sokol_emit_glyph(void *userdata, const cheese_glyph_quad_t *q) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  sokol_texture_t *entry = sokol_find_texture(renderer, q->texture_id);
  if (!entry)
    return;

  sokol_set_texture(renderer, q->texture_id);

  sokol_rgba_t c = sokol_color(q->color);
  f32 x0 = q->x, y0 = q->y;
  f32 x1 = q->x + q->w, y1 = q->y + q->h;

  sokol_vert_push(renderer, x0, y0, q->u0, q->v0, c);
  sokol_vert_push(renderer, x1, y0, q->u1, q->v0, c);
  sokol_vert_push(renderer, x0, y1, q->u0, q->v1, c);
  sokol_vert_push(renderer, x1, y0, q->u1, q->v0, c);
  sokol_vert_push(renderer, x1, y1, q->u1, q->v1, c);
  sokol_vert_push(renderer, x0, y1, q->u0, q->v1, c);
}

//
//
//

static void sokol_draw_text(void *userdata, f32 x, f32 y, const string *text,
                            cheese_font_t *font, cheese_color_t color,
                            f32 scale) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer)
    return;

  cheese_font_shape_run(font, text, x, y, scale, color, sokol_emit_glyph,
                        userdata);
}

//
//
//

static void sokol_scissor_rect(sokol_renderer_t *renderer, f32 tx, f32 ty,
                               f32 tw, f32 th, i32 *ox, i32 *oy, i32 *ow,
                               i32 *oh) {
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
    sokol_clip_t *parent = &renderer->clip_stack[renderer->clip_depth - 1];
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

  if (x1 <= x0 || y1 <= y0) {
    *ox = 0;
    *oy = 0;
    *ow = 0;
    *oh = 0;

    return;
  }

  *ox = x0;
  *oy = y0;
  *ow = x1 - x0;
  *oh = y1 - y0;
}

//
//
//

static void sokol_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  sokol_flush(renderer);

  f32 tx, ty, tw, th;
  sokol_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  sokol_clip_t *clip = &renderer->clip_stack[renderer->clip_depth];
  memset(clip, 0, sizeof(*clip));
  sokol_scissor_rect(renderer, tx, ty, tw, th, &clip->x, &clip->y, &clip->w,
                     &clip->h);

  renderer->clip_depth++;
  sokol_apply_clip(renderer);
}

//
//
//

static void sokol_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                    cheese_corners_t radius) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  sokol_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  f32 scale = sokol_transform_scale(renderer);
  cheese_corners_t scaled = {
      .top_left = radius.top_left * scale,
      .top_right = radius.top_right * scale,
      .bottom_left = radius.bottom_left * scale,
      .bottom_right = radius.bottom_right * scale,
  };

  cheese_corners_t r = sokol_scale_radii(scaled, tw, th);

  if (r.top_left <= 0.0f && r.top_right <= 0.0f && r.bottom_right <= 0.0f &&
      r.bottom_left <= 0.0f) {
    sokol_push_clip(userdata, x, y, w, h);

    return;
  }

  sokol_flush(renderer);

  sokol_clip_t *clip = &renderer->clip_stack[renderer->clip_depth];
  memset(clip, 0, sizeof(*clip));
  sokol_scissor_rect(renderer, tx, ty, tw, th, &clip->x, &clip->y, &clip->w,
                     &clip->h);

  renderer->clip_depth++;

  clip->rounded = true;
  clip->rx = tx;
  clip->ry = ty;
  clip->rw = tw;
  clip->rh = th;
  clip->radii = r;

  sokol_apply_clip(renderer);
}

//
//
//

static void sokol_pop_clip(void *userdata) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth == 0)
    return;

  sokol_flush(renderer);

  renderer->clip_depth--;
  sokol_apply_clip(renderer);
}

//
//
//

static void sokol_make_sampler(sokol_renderer_t *renderer,
                               cheese_texture_filter_t filter,
                               sokol_surface_t *surface) {
  GLint min_filter = GL_NEAREST;
  GLint mag_filter = filter.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR
                         ? GL_LINEAR
                         : GL_NEAREST;

  switch (filter.mip_filter) {
  case CHEESE_TEXTURE_MIP_POINT:
    min_filter = filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? GL_LINEAR_MIPMAP_NEAREST
                     : GL_NEAREST_MIPMAP_NEAREST;
    break;

  case CHEESE_TEXTURE_MIP_LINEAR:
    min_filter = filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? GL_LINEAR_MIPMAP_LINEAR
                     : GL_NEAREST_MIPMAP_LINEAR;
    break;

  default:
    min_filter = filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR ? GL_LINEAR
                                                                   : GL_NEAREST;
    break;
  }

  GLuint smp = 0;
  glGenSamplers(1, &smp);
  glSamplerParameteri(smp, GL_TEXTURE_MIN_FILTER, min_filter);
  glSamplerParameteri(smp, GL_TEXTURE_MAG_FILTER, mag_filter);
  glSamplerParameteri(smp, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glSamplerParameteri(smp, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  if (renderer->has_anisotropy) {
    f32 aniso = filter.anisotropy > 1.0f ? filter.anisotropy : 1.0f;
    if (aniso > renderer->max_anisotropy)
      aniso = renderer->max_anisotropy;

    glSamplerParameterf(smp, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
  }

  surface->gl_sampler = smp;

  sg_sampler_desc desc = {
      .min_filter = SG_FILTER_NEAREST,
      .mag_filter = SG_FILTER_NEAREST,
      .mipmap_filter = SG_FILTER_NEAREST,
      .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
      .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
      .gl_sampler = (u32)smp,
  };
  surface->sampler = sg_make_sampler(&desc);
}

//
//
//

static void sokol_make_surface(sokol_renderer_t *renderer,
                               sokol_surface_t *surface, GLuint texture,
                               u32 width, u32 height,
                               cheese_texture_filter_t filter) {
  surface->texture = texture;

  sg_image_desc image_desc = {
      .type = SG_IMAGETYPE_2D,
      .width = (i32)width,
      .height = (i32)height,
      .num_mipmaps = 1,
      .pixel_format = SG_PIXELFORMAT_RGBA8,
      .gl_textures = {texture},
  };
  surface->image = sg_make_image(&image_desc);

  sokol_make_sampler(renderer, filter, surface);
}

//
//
//

static void sokol_destroy_sampler(sokol_surface_t *surface) {
  if (surface->sampler.id != 0)
    sg_destroy_sampler(surface->sampler);
  if (surface->gl_sampler != 0)
    glDeleteSamplers(1, &surface->gl_sampler);

  surface->sampler = (sg_sampler){0};
  surface->gl_sampler = 0;
}

//
//
//

static void sokol_destroy_surface(sokol_surface_t *surface) {
  if (surface->image.id != 0)
    sg_destroy_image(surface->image);
  sokol_destroy_sampler(surface);
  if (surface->texture != 0)
    glDeleteTextures(1, &surface->texture);

  memset(surface, 0, sizeof(*surface));
}

//
//
//

static void sokol_set_texture_filter(void *userdata, u32 texture_id,
                                     cheese_texture_filter_t filter) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  sokol_texture_t *entry =
      renderer ? sokol_find_texture(renderer, texture_id) : null;
  if (!entry)
    return;

  entry->filter = filter;

  if (filter.mip_filter != CHEESE_TEXTURE_MIP_NONE && !entry->mipmaps) {
    glBindTexture(GL_TEXTURE_2D, entry->surface.texture);
    glGenerateMipmap(GL_TEXTURE_2D);
    entry->mipmaps = true;
    sg_reset_state_cache();
  }

  sokol_destroy_sampler(&entry->surface);
  sg_reset_state_cache();
  sokol_make_sampler(renderer, filter, &entry->surface);
  sg_reset_state_cache();
}

//
//
//

static i32 sokol_create_texture(void *userdata, u32 width, u32 height,
                                cheese_texture_format_t format, const u8 *data,
                                b32 mipmaps) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;

  if (format != CHEESE_TEXTURE_RGBA8) {
    cheese_log_error("sokol: only RGBA8 textures are supported");
    return 0;
  }

  GLuint texture = 0;
  glGenTextures(1, &texture);
  if (!texture) {
    cheese_log_error("sokol: glGenTextures failed");
    return 0;
  }

  glBindTexture(GL_TEXTURE_2D, texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, data);
  if (mipmaps)
    glGenerateMipmap(GL_TEXTURE_2D);
  sg_reset_state_cache();

  if (renderer->texture_count >= renderer->texture_cap) {
    u32 cap = renderer->texture_cap ? renderer->texture_cap * 2 : 16;
    sokol_texture_t *grown = arena_alloc(renderer->arena, sokol_texture_t, cap);
    if (renderer->texture_count > 0)
      memcpy(grown, renderer->textures,
             renderer->texture_count * sizeof(*grown));

    renderer->textures = grown;
    renderer->texture_cap = cap;
  }

  i32 id = renderer->next_texture_id++;
  sokol_texture_t *entry = &renderer->textures[renderer->texture_count++];
  memset(entry, 0, sizeof(*entry));
  entry->id = id;
  entry->width = width;
  entry->height = height;
  entry->mipmaps = mipmaps;
  entry->filter = cheese_texture_filter_point();

  sokol_make_surface(renderer, &entry->surface, texture, width, height,
                     entry->filter);

  return id;
}

//
//
//

static void sokol_delete_texture(void *userdata, u32 texture_id) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer)
    return;

  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;

    if (renderer->pending_texture_id == texture_id) {
      sokol_flush(renderer);
      renderer->pending_texture_id = 0;
    }

    sokol_destroy_surface(&renderer->textures[i].surface);
    sg_reset_state_cache();
    renderer->textures[i] = renderer->textures[--renderer->texture_count];

    return;
  }
}

//
//
//

static void sokol_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                        i32 y, u32 w, u32 h, const void *data,
                                        u64 data_size) {
  (void)data_size;

  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || !data || w == 0 || h == 0)
    return;

  sokol_texture_t *entry = sokol_find_texture(renderer, texture_id);
  if (!entry)
    return;

  glBindTexture(GL_TEXTURE_2D, entry->surface.texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, (GLsizei)w, (GLsizei)h, GL_RGBA,
                  GL_UNSIGNED_BYTE, data);

  if (entry->mipmaps)
    glGenerateMipmap(GL_TEXTURE_2D);

  sg_reset_state_cache();
}

//
//
//

static void sokol_flush_deferred(void *userdata) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || !sg_isvalid())
    return;

  i32 width = sapp_width();
  i32 height = sapp_height();
  renderer->width = width > 0 ? (u32)width : 1;
  renderer->height = height > 0 ? (u32)height : 1;

  renderer->vert_count = 0;
  renderer->pending_texture_id = 0;
  renderer->clip_depth = 0;
  renderer->clip_rounded = false;
  renderer->transform = cheese_transform_identity();

  sokol_rgba_t clear = sokol_color(renderer->clear_color);

  sg_pass pass = {
      .action =
          {
              .colors =
                  {
                      {
                          .load_action = SG_LOADACTION_CLEAR,
                          .clear_value = {clear.r, clear.g, clear.b, clear.a},
                      },
                  },
          },
      .swapchain = sglue_swapchain(),
  };
  sg_begin_pass(&pass);
  sg_apply_viewport(0, 0, (i32)renderer->width, (i32)renderer->height, true);
  renderer->pass_active = true;
  renderer->overflow_logged = false;
}

//
//
//

static void sokol_flush_draws(void *userdata) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (!renderer || !renderer->pass_active)
    return;

  sokol_flush(renderer);
  sg_end_pass();
  sg_commit();
  renderer->pass_active = false;
}

//
//
//

static void sokol_set_transform(void *userdata, cheese_transform_t transform) {
  sokol_renderer_t *renderer = (sokol_renderer_t *)userdata;
  if (renderer)
    renderer->transform = transform;
}

//
//
//

static b32 sokol_build_resources(sokol_renderer_t *renderer) {
  sg_shader_desc shader_desc = {
      .attrs =
          {
              [0] = {.name = "a_pos"},
              [1] = {.name = "a_uv"},
              [2] = {.name = "a_color"},
          },
      .vs =
          {
              .source = sokol_vert_src,
              .uniform_blocks =
                  {
                      [0] =
                          {
                              .size = sizeof(sokol_vs_params_t),
                              .layout = SG_UNIFORMLAYOUT_NATIVE,
                              .uniforms =
                                  {
                                      [0] =
                                          {
                                              .name = "u_viewport",
                                              .type = SG_UNIFORMTYPE_FLOAT2,
                                          },
                                  },
                          },
                  },
          },
      .fs =
          {
              .source = sokol_frag_src,
              .uniform_blocks =
                  {
                      [0] =
                          {
                              .size = sizeof(sokol_fs_params_t),
                              .layout = SG_UNIFORMLAYOUT_NATIVE,
                              .uniforms =
                                  {
                                      [0] =
                                          {
                                              .name = "u_clip_rect",
                                              .type = SG_UNIFORMTYPE_FLOAT4,
                                          },
                                      [1] =
                                          {
                                              .name = "u_clip_radii",
                                              .type = SG_UNIFORMTYPE_FLOAT4,
                                          },
                                      [2] =
                                          {
                                              .name = "u_clip_enabled",
                                              .type = SG_UNIFORMTYPE_INT,
                                          },
                                  },
                          },
                  },
              .images =
                  {
                      [0] =
                          {
                              .used = true,
                              .image_type = SG_IMAGETYPE_2D,
                              .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
                          },
                  },
              .samplers =
                  {
                      [0] =
                          {
                              .used = true,
                              .sampler_type = SG_SAMPLERTYPE_FILTERING,
                          },
                  },
              .image_sampler_pairs =
                  {
                      [0] =
                          {
                              .used = true,
                              .image_slot = 0,
                              .sampler_slot = 0,
                              .glsl_name = "u_tex",
                          },
                  },
          },
  };

  renderer->shader = sg_make_shader(&shader_desc);
  if (sg_query_shader_state(renderer->shader) != SG_RESOURCESTATE_VALID) {
    cheese_log_error("sokol: failed to create shader");
    return false;
  }

  sg_pipeline_desc pipeline_desc = {
      .shader = renderer->shader,
      .layout =
          {
              .attrs =
                  {
                      [0] = {.format = SG_VERTEXFORMAT_FLOAT2},
                      [1] = {.format = SG_VERTEXFORMAT_FLOAT2},
                      [2] = {.format = SG_VERTEXFORMAT_FLOAT4},
                  },
          },
      .primitive_type = SG_PRIMITIVETYPE_TRIANGLES,
      .index_type = SG_INDEXTYPE_NONE,
      .cull_mode = SG_CULLMODE_NONE,
      .sample_count = 1,
      .colors =
          {
              [0] =
                  {
                      .blend =
                          {
                              .enabled = true,
                              .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
                              .dst_factor_rgb =
                                  SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                              .src_factor_alpha = SG_BLENDFACTOR_ONE,
                              .dst_factor_alpha =
                                  SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                          },
                  },
          },
  };

  renderer->pipeline = sg_make_pipeline(&pipeline_desc);
  if (sg_query_pipeline_state(renderer->pipeline) != SG_RESOURCESTATE_VALID) {
    cheese_log_error("sokol: failed to create pipeline");
    return false;
  }

  sg_buffer_desc buffer_desc = {
      .size = sokol_VBO_VERTS * sizeof(sokol_vertex_t),
      .usage = SG_USAGE_STREAM,
  };
  renderer->vbo = sg_make_buffer(&buffer_desc);
  if (sg_query_buffer_state(renderer->vbo) != SG_RESOURCESTATE_VALID) {
    cheese_log_error("sokol: failed to create vertex buffer");
    return false;
  }

  return true;
}

//
//
//

static b32 sokol_create_white(sokol_renderer_t *renderer) {
  GLuint texture = 0;
  glGenTextures(1, &texture);
  if (!texture)
    return false;

  const u32 white = 0xFFFFFFFF;
  glBindTexture(GL_TEXTURE_2D, texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               &white);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  sg_reset_state_cache();

  sokol_make_surface(renderer, &renderer->white, texture, 1, 1,
                     cheese_texture_filter_point());

  if (sg_query_image_state(renderer->white.image) != SG_RESOURCESTATE_VALID ||
      sg_query_sampler_state(renderer->white.sampler) !=
          SG_RESOURCESTATE_VALID) {
    cheese_log_error("sokol: failed to create white texture");
    return false;
  }

  return true;
}

//
//
//

static void sokol_cleanup(sokol_renderer_t *renderer) {
  if (!renderer || !sg_isvalid())
    return;

  if (renderer->pipeline.id != 0)
    sg_destroy_pipeline(renderer->pipeline);
  if (renderer->shader.id != 0)
    sg_destroy_shader(renderer->shader);
  if (renderer->vbo.id != 0)
    sg_destroy_buffer(renderer->vbo);

  for (u32 i = 0; i < renderer->texture_count; i++)
    sokol_destroy_surface(&renderer->textures[i].surface);
  renderer->texture_count = 0;

  sokol_destroy_surface(&renderer->white);
  sg_reset_state_cache();

  renderer->pipeline = (sg_pipeline){0};
  renderer->shader = (sg_shader){0};
  renderer->vbo = (sg_buffer){0};
  renderer->pass_active = false;
}

//
//
//

cheese_renderer_t cheese_create_sokol_renderer(arena_t *arena) {
  if (!arena || !sg_isvalid()) {
    cheese_log_error("sokol: sg_setup must run before creating the renderer");
    return (cheese_renderer_t){0};
  }

  sokol_renderer_t *renderer = arena_alloc_zeroed(arena, sokol_renderer_t, 1);
  renderer->arena = arena;
  renderer->next_texture_id = 1;
  i32 width = sapp_width();
  i32 height = sapp_height();
  renderer->width = width > 0 ? (u32)width : 1;
  renderer->height = height > 0 ? (u32)height : 1;
  renderer->clear_color = 0xFF000000;
  renderer->transform = cheese_transform_identity();

  const char *gl_version = (const char *)glGetString(GL_VERSION);
  const char *gl_renderer = (const char *)glGetString(GL_RENDERER);
  cheese_log_debug("sokol: %s (%s)", gl_version ? gl_version : "unknown",
                   gl_renderer ? gl_renderer : "unknown");

  const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
  if (extensions && strstr(extensions, "GL_EXT_texture_filter_anisotropic")) {
    GLfloat max_aniso = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &max_aniso);
    renderer->has_anisotropy = max_aniso > 1.0f;
    renderer->max_anisotropy = max_aniso;
  }

  if (!sokol_build_resources(renderer)) {
    sokol_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->vert_cap = sokol_MAX_VERTS;
  renderer->verts = arena_alloc(arena, sokol_vertex_t, renderer->vert_cap);

  if (!sokol_create_white(renderer)) {
    sokol_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  cheese_renderer_t result = {0};

  result.userdata = renderer;
  result.sdf_text = false;

  result.draw_rect = sokol_draw_rect;
  result.draw_rect_gradient = sokol_draw_rect_gradient;
  result.draw_triangles = sokol_draw_triangles;
  result.draw_texture = sokol_draw_texture;
  result.draw_line = sokol_draw_line;
  result.draw_arc = sokol_draw_arc;
  result.draw_text = sokol_draw_text;
  result.set_transform = sokol_set_transform;
  result.push_clip = sokol_push_clip;
  result.push_clip_rounded = sokol_push_clip_rounded;
  result.pop_clip = sokol_pop_clip;
  result.create_texture = sokol_create_texture;
  result.set_texture_filter = sokol_set_texture_filter;
  result.delete_texture = sokol_delete_texture;
  result.update_texture_region = sokol_update_texture_region;
  result.flush_deferred = sokol_flush_deferred;
  result.flush_draws = sokol_flush_draws;

  return result;
}

//
//
//

void cheese_sokol_set_clear_color(cheese_renderer_t *renderer,
                                  cheese_color_t color) {
  if (!renderer || !renderer->userdata)
    return;

  ((sokol_renderer_t *)renderer->userdata)->clear_color = color;
}

//
//
//

void cheese_destroy_sokol_renderer(cheese_renderer_t *renderer) {
  if (!renderer || !renderer->userdata)
    return;

  sokol_renderer_t *r = (sokol_renderer_t *)renderer->userdata;
  sokol_cleanup(r);

  renderer->userdata = null;
}
