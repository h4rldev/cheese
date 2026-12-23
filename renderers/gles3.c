/***********************************/

#include <math.h>
#include <stddef.h>
#include <string.h>

#ifdef CHEESE_WAYLAND
#define WL_EGL_PLATFORM
#include <wayland-client.h>
#include <wayland-egl.h>
#endif

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/transform.h>
#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <renderers/gles3.h>
#include <renderers/gles3_shaders.h>

/***********************************/

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

#define gles3_MAX_VERTS 16384
#define gles3_RECT_SEG 10
#define gles3_ARC_SEG 36

typedef struct {
  f32 r, g, b, a;
} gles3_rgba_t;

typedef struct {
  f32 x, y;
  f32 u, v;
  f32 r, g, b, a;
} gles3_vertex_t;

typedef struct {
  i32 id;
  GLuint texture;
  u32 width, height;
  b32 mipmaps;
  cheese_texture_filter_t filter;
} gles3_texture_t;

typedef struct {
  i32 x, y, w, h;
  b32 rounded;
  f32 rx, ry, rw, rh;
  cheese_corners_t radii;
} gles3_clip_t;

typedef struct {
  arena_t *arena;
  EGLDisplay egl_display;
  EGLConfig egl_config;
  EGLContext egl_context;
  EGLSurface egl_surface;
  u32 width, height;
#ifdef CHEESE_WAYLAND
  struct wl_egl_window *egl_window;
#endif

  GLuint program;
  GLint u_viewport;
  GLint u_use_tex;
  GLint u_tex;
  GLint u_clip_enabled;
  GLint u_clip_rect;
  GLint u_clip_radii;

  GLuint vao;
  GLuint vbo;
  gles3_vertex_t *verts;
  u32 vert_count, vert_cap;
  GLuint pending_texture;

  cheese_transform_t transform;
  gles3_clip_t clip_stack[32];
  u32 clip_depth;
  b32 clip_rounded;
  f32 clip_rect[4];
  cheese_corners_t clip_radii;

  cheese_color_t clear_color;
  b32 swap_failed_logged;
  b32 has_anisotropy;
  f32 max_anisotropy;

  gles3_texture_t *textures; // Dynamic array.
  u32 texture_count, texture_cap;
  i32 next_texture_id;
} gles3_renderer_t;

static f32 gles3_min(f32 a, f32 b) { return a < b ? a : b; }

//
//
//

static gles3_rgba_t gles3_color(cheese_color_t color) {
  return (gles3_rgba_t){
      .r = (f32)((color >> 16) & 0xFF) / 255.0f,
      .g = (f32)((color >> 8) & 0xFF) / 255.0f,
      .b = (f32)((color >> 0) & 0xFF) / 255.0f,
      .a = (f32)((color >> 24) & 0xFF) / 255.0f,
  };
}

//
//
//

static gles3_rgba_t gles3_gradient_at(f32 px, f32 py, f32 x, f32 y, f32 w,
                                      f32 h, cheese_gradient_t g) {
  f32 u = w > 0.0f ? (px - x) / w : 0.0f;
  f32 v = h > 0.0f ? (py - y) / h : 0.0f;
  f32 w00 = (1.0f - u) * (1.0f - v);
  f32 w10 = u * (1.0f - v);
  f32 w01 = (1.0f - u) * v;
  f32 w11 = u * v;

  gles3_rgba_t tl = gles3_color(g.top_left);
  gles3_rgba_t tr = gles3_color(g.top_right);
  gles3_rgba_t bl = gles3_color(g.bottom_left);
  gles3_rgba_t br = gles3_color(g.bottom_right);

  return (gles3_rgba_t){
      .r = tl.r * w00 + tr.r * w10 + bl.r * w01 + br.r * w11,
      .g = tl.g * w00 + tr.g * w10 + bl.g * w01 + br.g * w11,
      .b = tl.b * w00 + tr.b * w10 + bl.b * w01 + br.b * w11,
      .a = tl.a * w00 + tr.a * w10 + bl.a * w01 + br.a * w11,
  };
}

//
//
//

static gles3_texture_t *gles3_find_texture(gles3_renderer_t *renderer,
                                           u32 texture_id) {
  for (u32 i = 0; i < renderer->texture_count; i++)
    if ((u32)renderer->textures[i].id == texture_id)
      return &renderer->textures[i];

  return null;
}

//
//
//

static void gles3_apply_clip(gles3_renderer_t *renderer) {
  if (renderer->clip_depth == 0)
    glDisable(GL_SCISSOR_TEST);
  else {
    gles3_clip_t *clip = &renderer->clip_stack[renderer->clip_depth - 1];
    glEnable(GL_SCISSOR_TEST);

    if (clip->w <= 0 || clip->h <= 0)
      glScissor(0, 0, 0, 0);
    else
      glScissor(clip->x, (i32)renderer->height - (clip->y + clip->h), clip->w,
                clip->h);
  }

  i32 rounded = -1;
  for (i32 i = (i32)renderer->clip_depth - 1; i >= 0; i--)
    if (renderer->clip_stack[i].rounded) {
      rounded = i;
      break;
    }

  if (rounded >= 0) {
    gles3_clip_t *clip = &renderer->clip_stack[rounded];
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

static void gles3_flush(gles3_renderer_t *renderer) {
  if (renderer->vert_count == 0)
    return;

  glUseProgram(renderer->program);
  glUniform2f(renderer->u_viewport, (f32)renderer->width,
              (f32)renderer->height);
  glUniform1i(renderer->u_use_tex, renderer->pending_texture ? 1 : 0);
  glUniform1i(renderer->u_tex, 0);
  glUniform1i(renderer->u_clip_enabled, renderer->clip_rounded ? 1 : 0);

  if (renderer->clip_rounded) {
    glUniform4f(renderer->u_clip_rect, renderer->clip_rect[0],
                renderer->clip_rect[1], renderer->clip_rect[2],
                renderer->clip_rect[3]);
    glUniform4f(renderer->u_clip_radii, renderer->clip_radii.top_left,
                renderer->clip_radii.top_right,
                renderer->clip_radii.bottom_right,
                renderer->clip_radii.bottom_left);
  }

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, renderer->pending_texture);
  glBindVertexArray(renderer->vao);
  glBindBuffer(GL_ARRAY_BUFFER, renderer->vbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0,
                  (GLsizeiptr)(renderer->vert_count * sizeof(gles3_vertex_t)),
                  renderer->verts);
  glDrawArrays(GL_TRIANGLES, 0, (GLsizei)renderer->vert_count);

  renderer->vert_count = 0;
}

//
//
//

static void gles3_set_texture(gles3_renderer_t *renderer, GLuint texture) {
  if (renderer->pending_texture != texture) {
    gles3_flush(renderer);
    renderer->pending_texture = texture;
  }
}

//
//
//

static void gles3_transform_point(const gles3_renderer_t *renderer, f32 *x,
                                  f32 *y) {
  f32 px = *x, py = *y;
  cheese_transform_t t = renderer->transform;

  *x = t.a * px + t.c * py + t.e;
  *y = t.b * px + t.d * py + t.f;
}

//
//
//

static f32 gles3_transform_scale(const gles3_renderer_t *renderer) {
  cheese_transform_t t = renderer->transform;
  f32 sx = sqrtf(t.a * t.a + t.b * t.b);
  f32 sy = sqrtf(t.c * t.c + t.d * t.d);

  return sx < sy ? sx : sy;
}

//
//
//

static void gles3_transform_aabb(const gles3_renderer_t *renderer, f32 x, f32 y,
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
    gles3_transform_point(renderer, &px, &py);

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

static void gles3_vert_push(gles3_renderer_t *renderer, f32 x, f32 y, f32 u,
                            f32 v, gles3_rgba_t color) {
  if (renderer->vert_count >= renderer->vert_cap)
    gles3_flush(renderer);
  if (renderer->vert_count >= renderer->vert_cap)
    return;

  gles3_transform_point(renderer, &x, &y);
  renderer->verts[renderer->vert_count++] = (gles3_vertex_t){
      x, y, u, v, color.r, color.g, color.b, color.a,
  };
}

//
//
//

static void gles3_tri(gles3_renderer_t *renderer, gles3_rgba_t c0,
                      gles3_rgba_t c1, gles3_rgba_t c2, f32 x0, f32 y0, f32 x1,
                      f32 y1, f32 x2, f32 y2) {
  gles3_vert_push(renderer, x0, y0, 0.0f, 0.0f, c0);
  gles3_vert_push(renderer, x1, y1, 0.0f, 0.0f, c1);
  gles3_vert_push(renderer, x2, y2, 0.0f, 0.0f, c2);
}

//
//
//

static void gles3_quad(gles3_renderer_t *renderer, gles3_rgba_t color, f32 x0,
                       f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3) {
  gles3_tri(renderer, color, color, color, x0, y0, x1, y1, x2, y2);
  gles3_tri(renderer, color, color, color, x0, y0, x2, y2, x3, y3);
}

//
//
//

// Scales per-corner radii so no two adjacent radii overlap a side.
static cheese_corners_t gles3_scale_radii(cheese_corners_t radius, f32 w,
                                          f32 h) {
  f32 tl = radius.top_left > 0 ? radius.top_left : 0.0f;
  f32 tr = radius.top_right > 0 ? radius.top_right : 0.0f;
  f32 br = radius.bottom_right > 0 ? radius.bottom_right : 0.0f;
  f32 bl = radius.bottom_left > 0 ? radius.bottom_left : 0.0f;

  f32 sc = 1.0f;
  if (tl + tr > w && tl + tr > 0)
    sc = gles3_min(sc, w / (tl + tr));
  if (bl + br > w && bl + br > 0)
    sc = gles3_min(sc, w / (bl + br));
  if (tl + bl > h && tl + bl > 0)
    sc = gles3_min(sc, h / (tl + bl));
  if (tr + br > h && tr + br > 0)
    sc = gles3_min(sc, h / (tr + br));

  return cheese_corners(tl * sc, tr * sc, br * sc, bl * sc);
}

//
//
//

static void gles3_draw_rect_gradient(void *userdata, cheese_corners_t radius,
                                     f32 x, f32 y, f32 w, f32 h,
                                     cheese_gradient_t colors) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || w <= 0.0f || h <= 0.0f)
    return;

  gles3_set_texture(renderer, 0);
  cheese_corners_t r = gles3_scale_radii(radius, w, h);

  f32 tl = r.top_left, tr = r.top_right, br = r.bottom_right,
      bl = r.bottom_left;
  if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
    gles3_rgba_t ctl = gles3_color(colors.top_left);
    gles3_rgba_t ctr = gles3_color(colors.top_right);
    gles3_rgba_t cbl = gles3_color(colors.bottom_left);
    gles3_rgba_t cbr = gles3_color(colors.bottom_right);

    gles3_vert_push(renderer, x, y, 0, 0, ctl);
    gles3_vert_push(renderer, x + w, y, 0, 0, ctr);
    gles3_vert_push(renderer, x + w, y + h, 0, 0, cbr);
    gles3_vert_push(renderer, x, y, 0, 0, ctl);
    gles3_vert_push(renderer, x + w, y + h, 0, 0, cbr);
    gles3_vert_push(renderer, x, y + h, 0, 0, cbl);
    return;
  }

  f32 pts[4 * (gles3_RECT_SEG + 1)][2];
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

    for (u32 i = 0; i <= gles3_RECT_SEG; i++) {
      f32 t = corners[k].a0 +
              (f32)i / (f32)gles3_RECT_SEG * (corners[k].a1 - corners[k].a0);

      pts[n][0] = corners[k].cx + corners[k].cr * cosf(t);
      pts[n][1] = corners[k].cy + corners[k].cr * sinf(t);
      n++;
    }
  }

  f32 cx = x + w * 0.5f;
  f32 cy = y + h * 0.5f;
  gles3_rgba_t cc = gles3_gradient_at(cx, cy, x, y, w, h, colors);

  for (u32 i = 0; i < n; i++) {
    f32 *a = pts[i];
    f32 *b = pts[(i + 1) % n];
    gles3_rgba_t ca = gles3_gradient_at(a[0], a[1], x, y, w, h, colors);
    gles3_rgba_t cb = gles3_gradient_at(b[0], b[1], x, y, w, h, colors);

    gles3_tri(renderer, cc, ca, cb, cx, cy, a[0], a[1], b[0], b[1]);
  }
}

//
//
//

// Flat-color rect: delegates with four equal corner colors.
static void gles3_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                            f32 y, f32 w, f32 h, cheese_color_t color) {
  gles3_draw_rect_gradient(userdata, radius, x, y, w, h,
                           (cheese_gradient_t){color, color, color, color});
}

//
//
//

static void gles3_draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                            f32 thickness, cheese_color_t color) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer)
    return;

  gles3_rgba_t c = gles3_color(color);
  f32 dx = x2 - x1;
  f32 dy = y2 - y1;
  f32 len = sqrtf(dx * dx + dy * dy);

  if (len < 0.0001f)
    return;

  gles3_set_texture(renderer, 0);

  f32 half = htils_max(thickness * 0.5f, 0.5f);
  f32 nx = -dy / len;
  f32 ny = dx / len;

  gles3_quad(renderer, c, x1 + nx * half, y1 + ny * half, x2 + nx * half,
             y2 + ny * half, x2 - nx * half, y2 - ny * half, x1 - nx * half,
             y1 - ny * half);
}

//
//
//

static void gles3_draw_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                           f32 start_angle, f32 end_angle, f32 thickness,
                           cheese_color_t color) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || radius <= 0.0f)
    return;

  gles3_set_texture(renderer, 0);

  gles3_rgba_t c = gles3_color(color);

  start_angle = fmodf(start_angle, 2.0f * (f32)M_PI);
  end_angle = fmodf(end_angle, 2.0f * (f32)M_PI);
  while (start_angle >= end_angle)
    end_angle += 2.0f * (f32)M_PI;

  f32 range = end_angle - start_angle;

  if (range <= 0.0f)
    return;

  u32 segments = (u32)(range / (2.0f * (f32)M_PI) * (f32)gles3_ARC_SEG);
  segments = htils_max(segments, 3);

  if (thickness <= 0.0f) {
    for (u32 i = 0; i < segments; i++) {
      f32 t0 = start_angle + (f32)i / (f32)segments * range;
      f32 t1 = start_angle + (f32)(i + 1) / (f32)segments * range;

      gles3_tri(renderer, c, c, c, cx, cy, cx + radius * cosf(t0),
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

    gles3_quad(renderer, c, cx + radius * cos0, cy + radius * sin0,
               cx + radius * cos1, cy + radius * sin1, cx + inner * cos1,
               cy + inner * sin1, cx + inner * cos0, cy + inner * sin0);
  }
}

//
//
//

static void gles3_draw_triangles(void *userdata,
                                 const cheese_vertex_t *vertices, u32 count) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || !vertices)
    return;

  gles3_set_texture(renderer, 0);

  for (u32 i = 0; i < count; i++)
    gles3_vert_push(renderer, vertices[i].x, vertices[i].y, 0.0f, 0.0f,
                    gles3_color(vertices[i].color));
}

//
//
//

static void gles3_draw_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                               u32 texture_id, cheese_color_t color) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  gles3_texture_t *entry =
      renderer ? gles3_find_texture(renderer, texture_id) : null;
  if (!entry)
    return;

  gles3_set_texture(renderer, entry->texture);

  gles3_rgba_t c = gles3_color(color);

  gles3_vert_push(renderer, x, y, 0.0f, 0.0f, c);
  gles3_vert_push(renderer, x + w, y, 1.0f, 0.0f, c);
  gles3_vert_push(renderer, x + w, y + h, 1.0f, 1.0f, c);
  gles3_vert_push(renderer, x, y, 0.0f, 0.0f, c);
  gles3_vert_push(renderer, x + w, y + h, 1.0f, 1.0f, c);
  gles3_vert_push(renderer, x, y + h, 0.0f, 1.0f, c);
}

//
//
//

static void gles3_emit_glyph(void *userdata, const cheese_glyph_quad_t *q) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  gles3_texture_t *entry = gles3_find_texture(renderer, q->texture_id);
  if (!entry)
    return;

  gles3_set_texture(renderer, entry->texture);

  gles3_rgba_t c = gles3_color(q->color);
  f32 x0 = q->x, y0 = q->y;
  f32 x1 = q->x + q->w, y1 = q->y + q->h;

  gles3_vert_push(renderer, x0, y0, q->u0, q->v0, c);
  gles3_vert_push(renderer, x1, y0, q->u1, q->v0, c);
  gles3_vert_push(renderer, x0, y1, q->u0, q->v1, c);
  gles3_vert_push(renderer, x1, y0, q->u1, q->v0, c);
  gles3_vert_push(renderer, x1, y1, q->u1, q->v1, c);
  gles3_vert_push(renderer, x0, y1, q->u0, q->v1, c);
}

//
//
//

static void gles3_draw_text(void *userdata, f32 x, f32 y, const string *text,
                            cheese_font_t *font, cheese_color_t color,
                            f32 scale) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer)
    return;

  cheese_font_shape_run(font, text, x, y, scale, color, gles3_emit_glyph,
                        userdata);
}

//
//
//

static void gles3_scissor_rect(gles3_renderer_t *renderer, f32 tx, f32 ty,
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
    gles3_clip_t *parent = &renderer->clip_stack[renderer->clip_depth - 1];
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

static void gles3_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  gles3_flush(renderer);

  f32 tx, ty, tw, th;
  gles3_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  gles3_clip_t *clip = &renderer->clip_stack[renderer->clip_depth];
  memset(clip, 0, sizeof(*clip));
  gles3_scissor_rect(renderer, tx, ty, tw, th, &clip->x, &clip->y, &clip->w,
                     &clip->h);

  renderer->clip_depth++;
  gles3_apply_clip(renderer);
}

//
//
//

static void gles3_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                    cheese_corners_t radius) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  gles3_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  f32 scale = gles3_transform_scale(renderer);
  cheese_corners_t scaled = {
      .top_left = radius.top_left * scale,
      .top_right = radius.top_right * scale,
      .bottom_left = radius.bottom_left * scale,
      .bottom_right = radius.bottom_right * scale,
  };

  cheese_corners_t r = gles3_scale_radii(scaled, tw, th);

  if (r.top_left <= 0.0f && r.top_right <= 0.0f && r.bottom_right <= 0.0f &&
      r.bottom_left <= 0.0f) {
    gles3_push_clip(userdata, x, y, w, h);

    return;
  }

  gles3_flush(renderer);

  gles3_clip_t *clip = &renderer->clip_stack[renderer->clip_depth];
  memset(clip, 0, sizeof(*clip));
  gles3_scissor_rect(renderer, tx, ty, tw, th, &clip->x, &clip->y, &clip->w,
                     &clip->h);

  renderer->clip_depth++;

  clip->rounded = true;
  clip->rx = tx;
  clip->ry = ty;
  clip->rw = tw;
  clip->rh = th;
  clip->radii = r;

  gles3_apply_clip(renderer);
}

//
//
//

static void gles3_pop_clip(void *userdata) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth == 0)
    return;

  gles3_flush(renderer);

  renderer->clip_depth--;
  gles3_apply_clip(renderer);
}

//
//
//

static void gles3_texture_params(gles3_renderer_t *renderer,
                                 gles3_texture_t *entry) {
  GLint min_filter = GL_NEAREST;
  GLint mag_filter = entry->filter.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR
                         ? GL_LINEAR
                         : GL_NEAREST;

  switch (entry->filter.mip_filter) {
  case CHEESE_TEXTURE_MIP_POINT:
    min_filter = entry->filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? GL_LINEAR_MIPMAP_NEAREST
                     : GL_NEAREST_MIPMAP_NEAREST;
    break;

  case CHEESE_TEXTURE_MIP_LINEAR:
    min_filter = entry->filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? GL_LINEAR_MIPMAP_LINEAR
                     : GL_NEAREST_MIPMAP_LINEAR;
    break;

  default:
    min_filter = entry->filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR
                     ? GL_LINEAR
                     : GL_NEAREST;
    break;
  }

  glBindTexture(GL_TEXTURE_2D, entry->texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min_filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag_filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  if (renderer->has_anisotropy) {
    f32 aniso =
        entry->filter.anisotropy > 1.0f ? (f32)entry->filter.anisotropy : 1.0f;
    if (aniso > renderer->max_anisotropy)
      aniso = renderer->max_anisotropy;

    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
  }
}

//
//
//

static void gles3_set_texture_filter(void *userdata, u32 texture_id,
                                     cheese_texture_filter_t filter) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  gles3_texture_t *entry =
      renderer ? gles3_find_texture(renderer, texture_id) : null;
  if (!entry)
    return;

  entry->filter = filter;
  glBindTexture(GL_TEXTURE_2D, entry->texture);
  if (filter.mip_filter != CHEESE_TEXTURE_MIP_NONE && !entry->mipmaps) {
    glGenerateMipmap(GL_TEXTURE_2D);
    entry->mipmaps = true;
  }

  gles3_texture_params(renderer, entry);
}

//
//
//

static i32 gles3_create_texture(void *userdata, u32 width, u32 height,
                                cheese_texture_format_t format, const u8 *data,
                                b32 mipmaps) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;

  if (format != CHEESE_TEXTURE_RGBA8) {
    cheese_log_error("gles3: only RGBA8 textures are supported");
    return 0;
  }

  GLuint texture = 0;
  glGenTextures(1, &texture);
  if (!texture) {
    cheese_log_error("gles3: glGenTextures failed");
    return 0;
  }

  glBindTexture(GL_TEXTURE_2D, texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, data);
  if (mipmaps)
    glGenerateMipmap(GL_TEXTURE_2D);

  if (renderer->texture_count >= renderer->texture_cap) {
    u32 cap = renderer->texture_cap ? renderer->texture_cap * 2 : 16;
    gles3_texture_t *grown = arena_alloc(renderer->arena, gles3_texture_t, cap);
    if (renderer->texture_count > 0)
      memcpy(grown, renderer->textures,
             renderer->texture_count * sizeof(*grown));

    renderer->textures = grown;
    renderer->texture_cap = cap;
  }

  i32 id = renderer->next_texture_id++;
  renderer->textures[renderer->texture_count++] = (gles3_texture_t){
      .id = id,
      .texture = texture,
      .width = width,
      .height = height,
      .mipmaps = mipmaps,
      .filter = cheese_texture_filter_point(),
  };

  gles3_texture_params(renderer,
                       &renderer->textures[renderer->texture_count - 1]);

  return id;
}

//
//
//

static void gles3_delete_texture(void *userdata, u32 texture_id) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer)
    return;

  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;

    if (renderer->pending_texture == renderer->textures[i].texture) {
      gles3_flush(renderer);
      renderer->pending_texture = 0;
    }

    glDeleteTextures(1, &renderer->textures[i].texture);
    renderer->textures[i] = renderer->textures[--renderer->texture_count];

    return;
  }
}

//
//
//

static void gles3_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                        i32 y, u32 w, u32 h, const void *data,
                                        u64 data_size) {
  (void)data_size;

  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || !data || w == 0 || h == 0)
    return;

  gles3_texture_t *entry = gles3_find_texture(renderer, texture_id);
  if (!entry)
    return;

  glBindTexture(GL_TEXTURE_2D, entry->texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, (GLsizei)w, (GLsizei)h, GL_RGBA,
                  GL_UNSIGNED_BYTE, data);

  if (entry->mipmaps)
    glGenerateMipmap(GL_TEXTURE_2D);
}

//
//
//

static void gles3_flush_deferred(void *userdata) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || renderer->egl_display == EGL_NO_DISPLAY)
    return;

  renderer->vert_count = 0;
  renderer->pending_texture = 0;
  renderer->clip_depth = 0;
  renderer->clip_rounded = false;
  renderer->transform = cheese_transform_identity();

  glDisable(GL_SCISSOR_TEST);
  glViewport(0, 0, (GLsizei)renderer->width, (GLsizei)renderer->height);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                      GL_ONE_MINUS_SRC_ALPHA);

  gles3_rgba_t clear = gles3_color(renderer->clear_color);
  glClearColor(clear.r, clear.g, clear.b, clear.a);
  glClear(GL_COLOR_BUFFER_BIT);
}

//
//
//

static void gles3_flush_draws(void *userdata) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (!renderer || renderer->egl_display == EGL_NO_DISPLAY)
    return;

  gles3_flush(renderer);

  if (!eglSwapBuffers(renderer->egl_display, renderer->egl_surface) &&
      !renderer->swap_failed_logged) {
    renderer->swap_failed_logged = true;
    cheese_log_error("gles3: eglSwapBuffers failed (0x%x)", eglGetError());
  }
}

//
//
//

static void gles3_set_transform(void *userdata, cheese_transform_t transform) {
  gles3_renderer_t *renderer = (gles3_renderer_t *)userdata;
  if (renderer)
    renderer->transform = transform;
}

//
//
//

static GLuint gles3_compile_shader(GLenum type, const char *source) {
  GLuint shader = glCreateShader(type);
  if (!shader)
    return 0;

  glShaderSource(shader, 1, &source, null);
  glCompileShader(shader);

  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (ok)
    return shader;

  char log[1024];
  GLsizei len = 0;
  glGetShaderInfoLog(shader, (GLsizei)sizeof(log) - 1, &len, log);
  log[len < (GLsizei)sizeof(log) ? len : (GLsizei)sizeof(log) - 1] = '\0';

  cheese_log_error("gles3: shader compile failed: %s", log);
  glDeleteShader(shader);
  return 0;
}

//
//
//

static GLuint gles3_build_program(void) {
  GLuint vert = gles3_compile_shader(GL_VERTEX_SHADER, gles3_vert_src);
  GLuint frag = gles3_compile_shader(GL_FRAGMENT_SHADER, gles3_frag_src);

  if (!vert || !frag) {
    if (vert)
      glDeleteShader(vert);
    if (frag)
      glDeleteShader(frag);

    return 0;
  }

  GLuint program = glCreateProgram();
  glAttachShader(program, vert);
  glAttachShader(program, frag);
  glBindAttribLocation(program, 0, "a_pos");
  glBindAttribLocation(program, 1, "a_uv");
  glBindAttribLocation(program, 2, "a_color");
  glLinkProgram(program);
  glDeleteShader(vert);
  glDeleteShader(frag);

  GLint ok = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &ok);
  if (ok)
    return program;

  char log[1024];
  GLsizei len = 0;
  glGetProgramInfoLog(program, (GLsizei)sizeof(log) - 1, &len, log);
  log[len < (GLsizei)sizeof(log) ? len : (GLsizei)sizeof(log) - 1] = '\0';

  cheese_log_error("gles3: program link failed: %s", log);
  glDeleteProgram(program);

  return 0;
}

//
//
//

static void gles3_cleanup(gles3_renderer_t *renderer) {
  if (!renderer)
    return;

  if (renderer->egl_display != EGL_NO_DISPLAY) {
    if (renderer->egl_context != EGL_NO_CONTEXT)
      eglMakeCurrent(renderer->egl_display, renderer->egl_surface,
                     renderer->egl_surface, renderer->egl_context);

    if (renderer->program)
      glDeleteProgram(renderer->program);
    if (renderer->vbo)
      glDeleteBuffers(1, &renderer->vbo);
    if (renderer->vao)
      glDeleteVertexArrays(1, &renderer->vao);

    for (u32 i = 0; i < renderer->texture_count; i++)
      glDeleteTextures(1, &renderer->textures[i].texture);
    renderer->texture_count = 0;

    eglMakeCurrent(renderer->egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                   EGL_NO_CONTEXT);
    if (renderer->egl_surface != EGL_NO_SURFACE)
      eglDestroySurface(renderer->egl_display, renderer->egl_surface);

#ifdef CHEESE_WAYLAND
    if (renderer->egl_window)
      wl_egl_window_destroy(renderer->egl_window);
#endif

    if (renderer->egl_context != EGL_NO_CONTEXT)
      eglDestroyContext(renderer->egl_display, renderer->egl_context);

    eglTerminate(renderer->egl_display);
  }

  renderer->egl_display = EGL_NO_DISPLAY;
  renderer->egl_context = EGL_NO_CONTEXT;
  renderer->egl_surface = EGL_NO_SURFACE;
}

//
//
//

cheese_renderer_t cheese_create_gles3_renderer(cheese_gles3_surface_t surface,
                                               arena_t *arena) {
  if (!arena || !surface.display || !surface.window) {
    cheese_log_error("gles3: invalid surface or arena");
    return (cheese_renderer_t){0};
  }

  gles3_renderer_t *renderer = arena_alloc_zeroed(arena, gles3_renderer_t, 1);
  renderer->arena = arena;
  renderer->egl_display = EGL_NO_DISPLAY;
  renderer->egl_context = EGL_NO_CONTEXT;
  renderer->egl_surface = EGL_NO_SURFACE;
  renderer->next_texture_id = 1;
  renderer->width = surface.width > 0 ? surface.width : 1;
  renderer->height = surface.height > 0 ? surface.height : 1;
  renderer->clear_color = 0xFF000000;
  renderer->transform = cheese_transform_identity();

  PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display =
      (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress(
          "eglGetPlatformDisplayEXT");

#if defined(CHEESE_WAYLAND)
  if (surface.backend != CHEESE_GLES3_BACKEND_WAYLAND) {
    cheese_log_error("gles3: profile was built without the X11 backend");
    return (cheese_renderer_t){0};
  }

  EGLDisplay display =
      get_platform_display
          ? get_platform_display(EGL_PLATFORM_WAYLAND_KHR, surface.display,
                                 null)
          : eglGetDisplay((EGLNativeDisplayType)surface.display);
#else
  if (surface.backend != CHEESE_GLES3_BACKEND_X11) {
    cheese_log_error("gles3: profile was built without the Wayland backend");
    return (cheese_renderer_t){0};
  }

  EGLDisplay display =
      get_platform_display
          ? get_platform_display(EGL_PLATFORM_XCB_EXT, surface.display, null)
          : eglGetDisplay((EGLNativeDisplayType)surface.display);
#endif

  if (display == EGL_NO_DISPLAY) {
    cheese_log_error("gles3: no EGL display (0x%x)", eglGetError());
    return (cheese_renderer_t){0};
  }

  renderer->egl_display = display;

  EGLint major = 0, minor = 0;
  if (!eglInitialize(display, &major, &minor)) {
    cheese_log_error("gles3: eglInitialize failed (0x%x)", eglGetError());
    gles3_cleanup(renderer);

    return (cheese_renderer_t){0};
  }

  EGLint config_attribs[] = {
      EGL_SURFACE_TYPE,
      EGL_WINDOW_BIT,
      EGL_RENDERABLE_TYPE,
      EGL_OPENGL_ES3_BIT,
      EGL_RED_SIZE,
      8,
      EGL_GREEN_SIZE,
      8,
      EGL_BLUE_SIZE,
      8,
      EGL_ALPHA_SIZE,
      8,
      EGL_NONE,
  };

  EGLConfig config = null;
  EGLint config_count = 0;

  if (!eglChooseConfig(display, config_attribs, &config, 1, &config_count) ||
      config_count < 1) {
    cheese_log_error("gles3: no ES3 EGL config (0x%x)", eglGetError());
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->egl_config = config;

  if (!eglBindAPI(EGL_OPENGL_ES_API)) {
    cheese_log_error("gles3: eglBindAPI failed (0x%x)", eglGetError());
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  EGLint context_attribs[] = {
      EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_NONE,
  };

  EGLContext context =
      eglCreateContext(display, config, EGL_NO_CONTEXT, context_attribs);

  if (context == EGL_NO_CONTEXT) {
    EGLint legacy_attribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, legacy_attribs);
  }

  if (context == EGL_NO_CONTEXT) {
    cheese_log_error("gles3: eglCreateContext failed (0x%x)", eglGetError());
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->egl_context = context;

#if defined(CHEESE_WAYLAND)
  renderer->egl_window =
      wl_egl_window_create((struct wl_surface *)surface.window,
                           (i32)renderer->width, (i32)renderer->height);

  if (!renderer->egl_window) {
    cheese_log_error("gles3: wl_egl_window_create failed");
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  EGLSurface egl_surface = eglCreateWindowSurface(
      display, config, (EGLNativeWindowType)renderer->egl_window, null);
#else
  EGLSurface egl_surface = eglCreateWindowSurface(
      display, config, (EGLNativeWindowType)(uintptr_t)surface.window, null);
#endif

  if (egl_surface == EGL_NO_SURFACE) {
    cheese_log_error("gles3: eglCreateWindowSurface failed (0x%x)",
                     eglGetError());
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->egl_surface = egl_surface;

  if (!eglMakeCurrent(display, egl_surface, egl_surface, context)) {
    cheese_log_error("gles3: eglMakeCurrent failed (0x%x)", eglGetError());
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  eglSwapInterval(display, 1);

  const char *gl_version = (const char *)glGetString(GL_VERSION);
  const char *gl_renderer = (const char *)glGetString(GL_RENDERER);
  cheese_log_debug("gles3: %s (%s)", gl_version ? gl_version : "unknown",
                   gl_renderer ? gl_renderer : "unknown");

  const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
  if (extensions && strstr(extensions, "GL_EXT_texture_filter_anisotropic")) {
    GLfloat max_aniso = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &max_aniso);
    renderer->has_anisotropy = max_aniso > 1.0f;
    renderer->max_anisotropy = max_aniso;
  }

  renderer->program = gles3_build_program();
  if (!renderer->program) {
    gles3_cleanup(renderer);
    return (cheese_renderer_t){0};
  }

  renderer->u_viewport = glGetUniformLocation(renderer->program, "u_viewport");
  renderer->u_use_tex = glGetUniformLocation(renderer->program, "u_use_tex");
  renderer->u_tex = glGetUniformLocation(renderer->program, "u_tex");
  renderer->u_clip_enabled =
      glGetUniformLocation(renderer->program, "u_clip_enabled");
  renderer->u_clip_rect =
      glGetUniformLocation(renderer->program, "u_clip_rect");
  renderer->u_clip_radii =
      glGetUniformLocation(renderer->program, "u_clip_radii");

  renderer->vert_cap = gles3_MAX_VERTS;
  renderer->verts = arena_alloc(arena, gles3_vertex_t, renderer->vert_cap);

  glGenVertexArrays(1, &renderer->vao);
  glBindVertexArray(renderer->vao);
  glGenBuffers(1, &renderer->vbo);
  glBindBuffer(GL_ARRAY_BUFFER, renderer->vbo);
  glBufferData(GL_ARRAY_BUFFER,
               (GLsizeiptr)(renderer->vert_cap * sizeof(gles3_vertex_t)), null,
               GL_DYNAMIC_DRAW);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(gles3_vertex_t),
                        (void *)offsetof(gles3_vertex_t, x));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(gles3_vertex_t),
                        (void *)offsetof(gles3_vertex_t, u));
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(gles3_vertex_t),
                        (void *)offsetof(gles3_vertex_t, r));

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                      GL_ONE_MINUS_SRC_ALPHA);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

  cheese_renderer_t result = {0};

  result.userdata = renderer;
  result.sdf_text = false;

  result.draw_rect = gles3_draw_rect;
  result.draw_rect_gradient = gles3_draw_rect_gradient;
  result.draw_triangles = gles3_draw_triangles;
  result.draw_texture = gles3_draw_texture;
  result.draw_line = gles3_draw_line;
  result.draw_arc = gles3_draw_arc;
  result.draw_text = gles3_draw_text;
  result.set_transform = gles3_set_transform;
  result.push_clip = gles3_push_clip;
  result.push_clip_rounded = gles3_push_clip_rounded;
  result.pop_clip = gles3_pop_clip;
  result.create_texture = gles3_create_texture;
  result.set_texture_filter = gles3_set_texture_filter;
  result.delete_texture = gles3_delete_texture;
  result.update_texture_region = gles3_update_texture_region;
  result.flush_deferred = gles3_flush_deferred;
  result.flush_draws = gles3_flush_draws;

  return result;
}

void cheese_gles3_resize(cheese_renderer_t *renderer, u32 width, u32 height) {
  if (!renderer || !renderer->userdata)
    return;

  gles3_renderer_t *r = (gles3_renderer_t *)renderer->userdata;

  if (width == 0)
    width = 1;
  if (height == 0)
    height = 1;
  if (r->width == width && r->height == height)
    return;

  r->width = width;
  r->height = height;

#ifdef CHEESE_WAYLAND
  if (r->egl_window)
    wl_egl_window_resize(r->egl_window, (i32)width, (i32)height, 0, 0);
#endif
}

void cheese_gles3_set_clear_color(cheese_renderer_t *renderer,
                                  cheese_color_t color) {
  if (!renderer || !renderer->userdata)
    return;

  ((gles3_renderer_t *)renderer->userdata)->clear_color = color;
}

void cheese_destroy_gles3_renderer(cheese_renderer_t *renderer) {
  if (!renderer || !renderer->userdata)
    return;

  gles3_renderer_t *r = (gles3_renderer_t *)renderer->userdata;
  gles3_cleanup(r);

  renderer->userdata = null;
}
