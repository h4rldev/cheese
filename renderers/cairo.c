/***********************************/

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <cairo/cairo-xcb.h>
#include <cairo/cairo.h>
#include <xcb/xcb.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/transform.h>
#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <renderers/cairo.h>

/***********************************/

typedef struct {
  i32 id;
  cairo_surface_t *surface;
  cairo_pattern_t *pattern;
  u8 *pixels;
  u32 width, height;
  cheese_texture_format_t format;
  cheese_texture_filter_t filter;
} cairo_texture_t;

typedef struct {
  arena_t *arena;
  xcb_connection_t *connection;
  cairo_surface_t *target;
  cairo_t *present_cr;
  cairo_surface_t *image;
  cairo_t *cr;
  u32 width, height;
  cheese_transform_t transform;
  cairo_matrix_t matrix;
  u32 clip_depth;
  cheese_color_t clear_color;
  cairo_texture_t *textures;
  u32 texture_count, texture_cap;
  i32 next_texture_id;
} cairo_renderer_t;

//
//
//

static void cairo_set_color(cairo_t *cr, cheese_color_t color) {
  cairo_set_source_rgba(cr, (f32)((color >> 16) & 0xFF) / 255.0f,
                        (f32)((color >> 8) & 0xFF) / 255.0f,
                        (f32)(color & 0xFF) / 255.0f,
                        (f32)((color >> 24) & 0xFF) / 255.0f);
}

//
//
//

static void cairo_apply_matrix(cairo_renderer_t *renderer) {
  cairo_set_matrix(renderer->cr, &renderer->matrix);
}

//
//
//

static void cairo_transform_point(const cairo_renderer_t *renderer, f32 *x,
                                  f32 *y) {
  f32 px = *x, py = *y;
  cheese_transform_t t = renderer->transform;

  *x = t.a * px + t.c * py + t.e;
  *y = t.b * px + t.d * py + t.f;
}

//
//
//

static f32 cairo_transform_scale(const cairo_renderer_t *renderer) {
  cheese_transform_t t = renderer->transform;
  f32 sx = sqrtf(t.a * t.a + t.b * t.b);
  f32 sy = sqrtf(t.c * t.c + t.d * t.d);

  return sx < sy ? sx : sy;
}

//
//
//

static void cairo_transform_aabb(const cairo_renderer_t *renderer, f32 x,
                                 f32 y, f32 w, f32 h, f32 *ox, f32 *oy, f32 *ow,
                                 f32 *oh) {
  f32 xs[4] = {x, x + w, x + w, x};
  f32 ys[4] = {y, y, y + h, y + h};
  f32 min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;

  for (u32 i = 0; i < 4; i++) {
    f32 px = xs[i], py = ys[i];
    cairo_transform_point(renderer, &px, &py);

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

static cheese_corners_t cairo_scale_radii(cheese_corners_t radius, f32 w,
                                          f32 h) {
  f32 tl = radius.top_left > 0 ? radius.top_left : 0.0f;
  f32 tr = radius.top_right > 0 ? radius.top_right : 0.0f;
  f32 br = radius.bottom_right > 0 ? radius.bottom_right : 0.0f;
  f32 bl = radius.bottom_left > 0 ? radius.bottom_left : 0.0f;

  f32 sc = 1.0f;
  if (tl + tr > w && tl + tr > 0)
    sc = htils_min(sc, w / (tl + tr));
  if (bl + br > w && bl + br > 0)
    sc = htils_min(sc, w / (bl + br));
  if (tl + bl > h && tl + bl > 0)
    sc = htils_min(sc, h / (tl + bl));
  if (tr + br > h && tr + br > 0)
    sc = htils_min(sc, h / (tr + br));

  return cheese_corners(tl * sc, tr * sc, br * sc, bl * sc);
}

//
//
//

static void cairo_rounded_rect_path(cairo_t *cr, f32 x, f32 y, f32 w, f32 h,
                                    cheese_corners_t r) {
  cairo_new_path(cr);
  cairo_move_to(cr, x + r.top_left, y);
  cairo_line_to(cr, x + w - r.top_right, y);
  if (r.top_right > 0)
    cairo_arc(cr, x + w - r.top_right, y + r.top_right, r.top_right,
              -0.5f * (f32)M_PI, 0.0f);
  cairo_line_to(cr, x + w, y + h - r.bottom_right);
  if (r.bottom_right > 0)
    cairo_arc(cr, x + w - r.bottom_right, y + h - r.bottom_right,
              r.bottom_right, 0.0f, 0.5f * (f32)M_PI);
  cairo_line_to(cr, x + r.bottom_left, y + h);
  if (r.bottom_left > 0)
    cairo_arc(cr, x + r.bottom_left, y + h - r.bottom_left, r.bottom_left,
              0.5f * (f32)M_PI, (f32)M_PI);
  cairo_line_to(cr, x, y + r.top_left);
  if (r.top_left > 0)
    cairo_arc(cr, x + r.top_left, y + r.top_left, r.top_left, (f32)M_PI,
              1.5f * (f32)M_PI);
  cairo_close_path(cr);
}

//
//
//

static void cairo_draw_rect_gradient(void *userdata, cheese_corners_t radius,
                                     f32 x, f32 y, f32 w, f32 h,
                                     cheese_gradient_t colors) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || w <= 0.0f || h <= 0.0f)
    return;

  cairo_apply_matrix(renderer);
  cheese_corners_t r = cairo_scale_radii(radius, w, h);
  cairo_rounded_rect_path(renderer->cr, x, y, w, h, r);

  if (colors.top_left == colors.top_right &&
      colors.top_left == colors.bottom_right &&
      colors.top_left == colors.bottom_left) {
    cairo_set_color(renderer->cr, colors.top_left);
    cairo_fill(renderer->cr);
    return;
  }

  cairo_pattern_t *mesh = cairo_pattern_create_mesh();
  cairo_mesh_pattern_begin_patch(mesh);
  cairo_mesh_pattern_move_to(mesh, x, y);
  cairo_mesh_pattern_line_to(mesh, x + w, y);
  cairo_mesh_pattern_line_to(mesh, x + w, y + h);
  cairo_mesh_pattern_line_to(mesh, x, y + h);

  cheese_color_t corners[4] = {colors.top_left, colors.top_right,
                               colors.bottom_right, colors.bottom_left};
  for (u32 i = 0; i < 4; i++) {
    cheese_color_t c = corners[i];
    cairo_mesh_pattern_set_corner_color_rgba(
        mesh, i, (f32)((c >> 16) & 0xFF) / 255.0f,
        (f32)((c >> 8) & 0xFF) / 255.0f, (f32)(c & 0xFF) / 255.0f,
        (f32)((c >> 24) & 0xFF) / 255.0f);
  }

  cairo_mesh_pattern_end_patch(mesh);
  cairo_set_source(renderer->cr, mesh);
  cairo_fill(renderer->cr);
  cairo_pattern_destroy(mesh);
}

//
//
//

static void cairo_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                            f32 y, f32 w, f32 h, cheese_color_t color) {
  cairo_draw_rect_gradient(userdata, radius, x, y, w, h,
                           (cheese_gradient_t){color, color, color, color});
}

//
//
//

static void cairo_draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                            f32 thickness, cheese_color_t color) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer)
    return;

  f32 dx = x2 - x1;
  f32 dy = y2 - y1;
  if (dx * dx + dy * dy < 0.0001f)
    return;

  cairo_apply_matrix(renderer);
  cairo_set_color(renderer->cr, color);
  cairo_set_line_width(renderer->cr, htils_max(thickness, 1.0f));
  cairo_set_line_cap(renderer->cr, CAIRO_LINE_CAP_ROUND);
  cairo_new_path(renderer->cr);
  cairo_move_to(renderer->cr, x1, y1);
  cairo_line_to(renderer->cr, x2, y2);
  cairo_stroke(renderer->cr);
}

//
//
//

static void cairo_draw_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                           f32 start_angle, f32 end_angle, f32 thickness,
                           cheese_color_t color) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || radius <= 0.0f)
    return;

  start_angle = fmodf(start_angle, 2.0f * (f32)M_PI);
  end_angle = fmodf(end_angle, 2.0f * (f32)M_PI);
  while (start_angle >= end_angle)
    end_angle += 2.0f * (f32)M_PI;

  f32 range = end_angle - start_angle;
  if (range <= 0.0f)
    return;

  cairo_apply_matrix(renderer);
  cairo_set_color(renderer->cr, color);
  cairo_new_path(renderer->cr);

  f32 inner = htils_max(radius - thickness, 0.0f);
  if (thickness <= 0.0f || inner <= 0.0f) {
    cairo_move_to(renderer->cr, cx, cy);
    cairo_arc(renderer->cr, cx, cy, radius, start_angle, end_angle);
    cairo_close_path(renderer->cr);
    cairo_fill(renderer->cr);
    return;
  }

  cairo_arc(renderer->cr, cx, cy, radius, start_angle, end_angle);
  cairo_arc_negative(renderer->cr, cx, cy, inner, end_angle, start_angle);
  cairo_close_path(renderer->cr);
  cairo_fill(renderer->cr);
}

//
//
//

static void cairo_draw_triangles(void *userdata,
                                 const cheese_vertex_t *vertices, u32 count) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || !vertices || count < 3)
    return;

  cairo_apply_matrix(renderer);

  b32 uniform = true;
  cheese_color_t first = vertices[0].color;
  for (u32 i = 1; i < count; i++)
    if (vertices[i].color != first) {
      uniform = false;
      break;
    }

  if (uniform) {
    cairo_new_path(renderer->cr);
    for (u32 i = 0; i + 2 < count; i += 3) {
      cairo_move_to(renderer->cr, vertices[i].x, vertices[i].y);
      cairo_line_to(renderer->cr, vertices[i + 1].x, vertices[i + 1].y);
      cairo_line_to(renderer->cr, vertices[i + 2].x, vertices[i + 2].y);
      cairo_close_path(renderer->cr);
    }
    cairo_set_color(renderer->cr, first);
    cairo_fill(renderer->cr);
    return;
  }

  cairo_pattern_t *mesh = cairo_pattern_create_mesh();
  for (u32 i = 0; i + 2 < count; i += 3) {
    cairo_mesh_pattern_begin_patch(mesh);
    cairo_mesh_pattern_move_to(mesh, vertices[i].x, vertices[i].y);
    cairo_mesh_pattern_line_to(mesh, vertices[i + 1].x, vertices[i + 1].y);
    cairo_mesh_pattern_line_to(mesh, vertices[i + 2].x, vertices[i + 2].y);
    for (u32 j = 0; j < 3; j++) {
      cheese_color_t c = vertices[i + j].color;
      cairo_mesh_pattern_set_corner_color_rgba(
          mesh, j, (f32)((c >> 16) & 0xFF) / 255.0f,
          (f32)((c >> 8) & 0xFF) / 255.0f, (f32)(c & 0xFF) / 255.0f,
          (f32)((c >> 24) & 0xFF) / 255.0f);
    }
    cairo_mesh_pattern_end_patch(mesh);
  }
  cairo_set_source(renderer->cr, mesh);
  cairo_paint(renderer->cr);
  cairo_pattern_destroy(mesh);
}

//
//
//

static cairo_texture_t *cairo_find_texture(cairo_renderer_t *renderer,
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

static cairo_filter_t cairo_texture_filter(cheese_texture_filter_t filter) {
  if (filter.min_filter == CHEESE_TEXTURE_FILTER_POINT &&
      filter.mag_filter == CHEESE_TEXTURE_FILTER_POINT)
    return CAIRO_FILTER_NEAREST;

  return CAIRO_FILTER_BILINEAR;
}

//
//
//

static cairo_pattern_t *cairo_prepare_pattern(cairo_texture_t *entry, f32 x,
                                              f32 y, f32 w, f32 h, f32 u0,
                                              f32 v0, f32 u1, f32 v1,
                                              b32 mask) {
  f32 tex_w = (u1 - u0) * (f32)entry->width;
  f32 tex_h = (v1 - v0) * (f32)entry->height;
  f32 sx = w > 0.0f ? tex_w / w : 1.0f;
  f32 sy = h > 0.0f ? tex_h / h : 1.0f;

  cairo_filter_t filter = cairo_texture_filter(entry->filter);
  if (mask && fabsf(tex_w - w) < 0.01f && fabsf(tex_h - h) < 0.01f)
    filter = CAIRO_FILTER_NEAREST;
  cairo_pattern_set_filter(entry->pattern, filter);
  cairo_pattern_set_extend(entry->pattern, CAIRO_EXTEND_NONE);

  cairo_matrix_t matrix;
  cairo_matrix_init(&matrix, sx, 0.0, 0.0, sy,
                    u0 * (f32)entry->width - x * sx,
                    v0 * (f32)entry->height - y * sy);
  cairo_pattern_set_matrix(entry->pattern, &matrix);
  return entry->pattern;
}

//
//
//

static void cairo_draw_texture_impl(cairo_renderer_t *renderer,
                                    cairo_texture_t *entry, f32 x, f32 y, f32 w,
                                    f32 h, f32 u0, f32 v0, f32 u1, f32 v1,
                                    cheese_color_t color, b32 mask) {
  if (!renderer || !entry)
    return;

  cairo_apply_matrix(renderer);
  cairo_pattern_t *pattern =
      cairo_prepare_pattern(entry, x, y, w, h, u0, v0, u1, v1, mask);

  if (mask) {
    if (((color >> 24) & 0xFF) == 0)
      return;
    cairo_save(renderer->cr);
    cairo_rectangle(renderer->cr, x, y, w, h);
    cairo_clip(renderer->cr);
    cairo_set_color(renderer->cr, color);
    cairo_mask(renderer->cr, pattern);
    cairo_restore(renderer->cr);
    return;
  }

  u8 alpha = (u8)((color >> 24) & 0xFF);
  if (alpha == 0)
    return;

  u32 rgb = color & 0xFFFFFF;
  if (rgb == 0xFFFFFF) {
    if (alpha == 0xFF) {
      cairo_set_source(renderer->cr, pattern);
      cairo_rectangle(renderer->cr, x, y, w, h);
      cairo_fill(renderer->cr);
      return;
    }

    cairo_save(renderer->cr);
    cairo_rectangle(renderer->cr, x, y, w, h);
    cairo_clip(renderer->cr);
    cairo_set_source(renderer->cr, pattern);
    cairo_paint_with_alpha(renderer->cr, (f32)alpha / 255.0f);
    cairo_restore(renderer->cr);
    return;
  }

  u32 tint = (u32)entry->width * (u32)entry->height;
  cairo_surface_t *tinted =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, (int)entry->width,
                                 (int)entry->height);
  if (cairo_surface_status(tinted) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(tinted);
    return;
  }

  u8 *dst = cairo_image_surface_get_data(tinted);
  f32 tr = (f32)((color >> 16) & 0xFF) / 255.0f * ((f32)alpha / 255.0f);
  f32 tg = (f32)((color >> 8) & 0xFF) / 255.0f * ((f32)alpha / 255.0f);
  f32 tb = (f32)(color & 0xFF) / 255.0f * ((f32)alpha / 255.0f);
  f32 ta = (f32)alpha / 255.0f;

  for (u32 i = 0; i < tint; i++) {
    u8 *src = entry->pixels + (u64)i * 4;
    u8 *out = dst + (u64)i * 4;
    out[0] = (u8)((f32)src[0] * tb + 0.5f);
    out[1] = (u8)((f32)src[1] * tg + 0.5f);
    out[2] = (u8)((f32)src[2] * tr + 0.5f);
    out[3] = (u8)((f32)src[3] * ta + 0.5f);
  }
  cairo_surface_mark_dirty(tinted);

  cairo_pattern_t *tinted_pattern = cairo_pattern_create_for_surface(tinted);
  cairo_pattern_set_filter(tinted_pattern,
                           cairo_texture_filter(entry->filter));
  cairo_pattern_set_extend(tinted_pattern, CAIRO_EXTEND_NONE);
  f32 tex_w = (u1 - u0) * (f32)entry->width;
  f32 tex_h = (v1 - v0) * (f32)entry->height;
  f32 sx = w > 0.0f ? tex_w / w : 1.0f;
  f32 sy = h > 0.0f ? tex_h / h : 1.0f;
  cairo_matrix_t matrix;
  cairo_matrix_init(&matrix, sx, 0.0, 0.0, sy,
                    u0 * (f32)entry->width - x * sx,
                    v0 * (f32)entry->height - y * sy);
  cairo_pattern_set_matrix(tinted_pattern, &matrix);

  cairo_save(renderer->cr);
  cairo_rectangle(renderer->cr, x, y, w, h);
  cairo_clip(renderer->cr);
  cairo_set_source(renderer->cr, tinted_pattern);
  cairo_paint(renderer->cr);
  cairo_restore(renderer->cr);

  cairo_pattern_destroy(tinted_pattern);
  cairo_surface_destroy(tinted);
}

//
//
//

static void cairo_draw_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                               u32 texture_id, cheese_color_t color) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  cairo_texture_t *entry = cairo_find_texture(renderer, texture_id);
  if (!entry)
    return;

  cairo_draw_texture_impl(renderer, entry, x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f,
                          color, false);
}

//
//
//

static void cairo_emit_glyph(void *userdata, const cheese_glyph_quad_t *q) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  cairo_texture_t *entry = cairo_find_texture(renderer, q->texture_id);
  if (!entry || q->w <= 0.0f || q->h <= 0.0f)
    return;

  cairo_draw_texture_impl(renderer, entry, q->x, q->y, q->w, q->h, q->u0,
                          q->v0, q->u1, q->v1, q->color, true);
}

//
//
//

static void cairo_draw_text(void *userdata, f32 x, f32 y, const string *text,
                            cheese_font_t *font, cheese_color_t color,
                            f32 scale) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer)
    return;

  cheese_font_shape_run(font, text, x, y, scale, color, cairo_emit_glyph,
                        userdata);
}

//
//
//

static void cairo_set_transform(void *userdata,
                                cheese_transform_t transform) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer)
    return;

  renderer->transform = transform;
  cairo_matrix_init(&renderer->matrix, transform.a, transform.b, transform.c,
                    transform.d, transform.e, transform.f);
  cairo_apply_matrix(renderer);
}

//
//
//

static void cairo_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  cairo_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  cairo_save(renderer->cr);
  renderer->clip_depth++;
  cairo_identity_matrix(renderer->cr);
  cairo_new_path(renderer->cr);
  cairo_rectangle(renderer->cr, tx, ty, tw, th);
  cairo_clip(renderer->cr);
  cairo_apply_matrix(renderer);
}

//
//
//

static void cairo_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                    cheese_corners_t radius) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  cairo_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  f32 scale = cairo_transform_scale(renderer);
  cheese_corners_t scaled = cheese_corners(radius.top_left * scale,
                                           radius.top_right * scale,
                                           radius.bottom_right * scale,
                                           radius.bottom_left * scale);
  cheese_corners_t r = cairo_scale_radii(scaled, tw, th);

  if (r.top_left <= 0.0f && r.top_right <= 0.0f && r.bottom_right <= 0.0f &&
      r.bottom_left <= 0.0f) {
    cairo_push_clip(userdata, x, y, w, h);
    return;
  }

  cairo_save(renderer->cr);
  renderer->clip_depth++;
  cairo_identity_matrix(renderer->cr);
  cairo_rounded_rect_path(renderer->cr, tx, ty, tw, th, r);
  cairo_clip(renderer->cr);
  cairo_apply_matrix(renderer);
}

//
//
//

static void cairo_pop_clip(void *userdata) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || renderer->clip_depth == 0)
    return;

  cairo_restore(renderer->cr);
  renderer->clip_depth--;
  cairo_apply_matrix(renderer);
}

//
//
//

static void cairo_texture_convert_row(u8 *dst, const u8 *src, u32 count,
                                      cheese_texture_format_t format) {
  if (format == CHEESE_TEXTURE_R8) {
    for (u32 i = 0; i < count; i++) {
      u8 v = src[i];
      dst[i * 4] = v;
      dst[i * 4 + 1] = v;
      dst[i * 4 + 2] = v;
      dst[i * 4 + 3] = v;
    }
    return;
  }

  for (u32 i = 0; i < count; i++) {
    u8 r = src[i * 4];
    u8 g = src[i * 4 + 1];
    u8 b = src[i * 4 + 2];
    u8 a = src[i * 4 + 3];
    dst[i * 4] = (u8)((b * a + 127) / 255);
    dst[i * 4 + 1] = (u8)((g * a + 127) / 255);
    dst[i * 4 + 2] = (u8)((r * a + 127) / 255);
    dst[i * 4 + 3] = a;
  }
}

//
//
//

static void cairo_texture_convert(u8 *dst, const u8 *src, u32 width,
                                  u32 height, cheese_texture_format_t format) {
  u32 bpp = format == CHEESE_TEXTURE_R8 ? 1 : 4;
  for (u32 y = 0; y < height; y++)
    cairo_texture_convert_row(dst + (u64)y * width * 4, src + (u64)y * width * bpp,
                              width, format);
}

//
//
//

static i32 cairo_create_texture(void *userdata, u32 width, u32 height,
                                cheese_texture_format_t format, const u8 *data,
                                b32 mipmaps) {
  (void)mipmaps;

  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer)
    return 0;

  if (format != CHEESE_TEXTURE_RGBA8 && format != CHEESE_TEXTURE_R8) {
    cheese_log_error("cairo: unsupported texture format");
    return 0;
  }

  if (renderer->texture_count >= renderer->texture_cap) {
    u32 cap = renderer->texture_cap ? renderer->texture_cap * 2 : 16;
    cairo_texture_t *grown =
        arena_alloc(renderer->arena, cairo_texture_t, cap);
    if (renderer->texture_count > 0)
      memcpy(grown, renderer->textures,
             renderer->texture_count * sizeof(*grown));
    renderer->textures = grown;
    renderer->texture_cap = cap;
  }

  u8 *pixels = arena_alloc_zeroed(renderer->arena, u8,
                                  (u64)width * height * 4);
  if (!pixels)
    return 0;
  if (data)
    cairo_texture_convert(pixels, data, width, height, format);

  cairo_surface_t *surface = cairo_image_surface_create_for_data(
      pixels, CAIRO_FORMAT_ARGB32, (int)width, (int)height, (int)(width * 4));
  if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(surface);
    cheese_log_error("cairo: texture surface creation failed");
    return 0;
  }

  i32 id = renderer->next_texture_id++;
  cairo_texture_t *entry = &renderer->textures[renderer->texture_count++];
  *entry = (cairo_texture_t){
      .id = id,
      .surface = surface,
      .pattern = cairo_pattern_create_for_surface(surface),
      .pixels = pixels,
      .width = width,
      .height = height,
      .format = format,
      .filter = cheese_texture_filter_point(),
  };
  if (!entry->pattern || cairo_pattern_status(entry->pattern) != CAIRO_STATUS_SUCCESS) {
    if (entry->pattern)
      cairo_pattern_destroy(entry->pattern);
    cairo_surface_destroy(surface);
    renderer->texture_count--;
    cheese_log_error("cairo: texture pattern creation failed");
    return 0;
  }

  return id;
}

//
//
//

static void cairo_set_texture_filter(void *userdata, u32 texture_id,
                                     cheese_texture_filter_t filter) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  cairo_texture_t *entry = cairo_find_texture(renderer, texture_id);
  if (!entry)
    return;

  entry->filter = filter;
}

//
//
//

static void cairo_delete_texture(void *userdata, u32 texture_id) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer)
    return;

  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;

    cairo_texture_t *entry = &renderer->textures[i];
    if (entry->pattern)
      cairo_pattern_destroy(entry->pattern);
    if (entry->surface)
      cairo_surface_destroy(entry->surface);
    renderer->textures[i] = renderer->textures[--renderer->texture_count];
    return;
  }
}

//
//
//

static void cairo_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                        i32 y, u32 w, u32 h, const void *data,
                                        u64 data_size) {
  (void)data_size;

  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  cairo_texture_t *entry = cairo_find_texture(renderer, texture_id);
  if (!entry || !entry->surface || !data || w == 0 || h == 0)
    return;

  u32 bpp = entry->format == CHEESE_TEXTURE_R8 ? 1 : 4;
  const u8 *src = (const u8 *)data;
  for (u32 row = 0; row < h; row++) {
    u8 *dst = entry->pixels +
              ((u64)((u32)y + row) * entry->width + (u32)x) * 4;
    cairo_texture_convert_row(dst, src + (u64)row * w * bpp, w, entry->format);
  }

  cairo_surface_mark_dirty_rectangle(entry->surface, x, y, (int)w, (int)h);
}

//
//
//

static void cairo_flush_deferred(void *userdata) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || !renderer->cr)
    return;

  cairo_reset_clip(renderer->cr);
  cairo_save(renderer->cr);
  cairo_identity_matrix(renderer->cr);
  cairo_set_operator(renderer->cr, CAIRO_OPERATOR_SOURCE);
  cairo_set_color(renderer->cr, renderer->clear_color);
  cairo_paint(renderer->cr);
  cairo_restore(renderer->cr);
  cairo_set_operator(renderer->cr, CAIRO_OPERATOR_OVER);
  renderer->clip_depth = 0;
  cairo_apply_matrix(renderer);
}

//
//
//

static void cairo_flush_draws(void *userdata) {
  cairo_renderer_t *renderer = (cairo_renderer_t *)userdata;
  if (!renderer || !renderer->target || !renderer->present_cr ||
      !renderer->image)
    return;

  cairo_pattern_t *pattern =
      cairo_pattern_create_for_surface(renderer->image);
  cairo_pattern_set_filter(pattern, CAIRO_FILTER_NEAREST);
  cairo_pattern_set_extend(pattern, CAIRO_EXTEND_NONE);
  cairo_save(renderer->present_cr);
  cairo_set_operator(renderer->present_cr, CAIRO_OPERATOR_SOURCE);
  cairo_set_source(renderer->present_cr, pattern);
  cairo_paint(renderer->present_cr);
  cairo_restore(renderer->present_cr);
  cairo_pattern_destroy(pattern);

  cairo_surface_flush(renderer->target);
  if (renderer->connection)
    xcb_flush(renderer->connection);
}

//
//
//

static xcb_visualtype_t *cairo_xcb_visual(xcb_connection_t *connection) {
  const xcb_setup_t *setup = xcb_get_setup(connection);
  if (!setup)
    return null;

  xcb_screen_iterator_t screens = xcb_setup_roots_iterator(setup);
  if (!screens.rem)
    return null;

  xcb_screen_t *screen = screens.data;
  xcb_depth_iterator_t depths = xcb_screen_allowed_depths_iterator(screen);
  for (; depths.rem; xcb_depth_next(&depths)) {
    xcb_visualtype_iterator_t visuals = xcb_depth_visuals_iterator(depths.data);
    for (; visuals.rem; xcb_visualtype_next(&visuals))
      if (visuals.data->visual_id == screen->root_visual)
        return visuals.data;
  }

  return null;
}

//
//
//

cheese_renderer_t cheese_create_cairo_renderer(cheese_cairo_surface_t surface,
                                               arena_t *arena) {
  cairo_renderer_t *renderer = arena_alloc(arena, cairo_renderer_t, 1);
  if (!renderer)
    return (cheese_renderer_t){0};

  memset(renderer, 0, sizeof(*renderer));
  renderer->arena = arena;
  renderer->connection = (xcb_connection_t *)surface.display;
  renderer->width = surface.width ? surface.width : 1;
  renderer->height = surface.height ? surface.height : 1;
  renderer->next_texture_id = 1;
  renderer->transform = cheese_transform_identity();
  cairo_matrix_init_identity(&renderer->matrix);

  if (!renderer->connection || !surface.window) {
    cheese_log_error("cairo: invalid XCB surface");
    return (cheese_renderer_t){0};
  }

  xcb_visualtype_t *visual = cairo_xcb_visual(renderer->connection);
  if (!visual) {
    cheese_log_error("cairo: could not resolve XCB visual");
    return (cheese_renderer_t){0};
  }

  xcb_window_t window = (xcb_window_t)(uintptr_t)surface.window;
  renderer->image = cairo_image_surface_create(
      CAIRO_FORMAT_ARGB32, (int)renderer->width, (int)renderer->height);
  if (!renderer->image ||
      cairo_surface_status(renderer->image) != CAIRO_STATUS_SUCCESS) {
    if (renderer->image)
      cairo_surface_destroy(renderer->image);
    renderer->image = null;
    cheese_log_error("cairo: image surface creation failed");
    return (cheese_renderer_t){0};
  }

  renderer->cr = cairo_create(renderer->image);
  if (!renderer->cr || cairo_status(renderer->cr) != CAIRO_STATUS_SUCCESS) {
    if (renderer->cr)
      cairo_destroy(renderer->cr);
    cairo_surface_destroy(renderer->image);
    renderer->cr = null;
    renderer->image = null;
    cheese_log_error("cairo: context creation failed");
    return (cheese_renderer_t){0};
  }

  renderer->target = cairo_xcb_surface_create(
      renderer->connection, window, visual, (int)renderer->width,
      (int)renderer->height);
  if (!renderer->target ||
      cairo_surface_status(renderer->target) != CAIRO_STATUS_SUCCESS) {
    if (renderer->target)
      cairo_surface_destroy(renderer->target);
    cairo_destroy(renderer->cr);
    cairo_surface_destroy(renderer->image);
    renderer->target = null;
    renderer->cr = null;
    renderer->image = null;
    cheese_log_error("cairo: XCB surface creation failed");
    return (cheese_renderer_t){0};
  }

  renderer->present_cr = cairo_create(renderer->target);
  if (!renderer->present_cr ||
      cairo_status(renderer->present_cr) != CAIRO_STATUS_SUCCESS) {
    if (renderer->present_cr)
      cairo_destroy(renderer->present_cr);
    cairo_destroy(renderer->cr);
    cairo_surface_destroy(renderer->image);
    cairo_surface_destroy(renderer->target);
    renderer->present_cr = null;
    renderer->cr = null;
    renderer->image = null;
    renderer->target = null;
    cheese_log_error("cairo: target context creation failed");
    return (cheese_renderer_t){0};
  }

  cheese_renderer_t result = {0};
  result.userdata = renderer;
  result.sdf_text = false;

  result.draw_rect = cairo_draw_rect;
  result.draw_rect_gradient = cairo_draw_rect_gradient;
  result.draw_triangles = cairo_draw_triangles;
  result.draw_texture = cairo_draw_texture;
  result.draw_line = cairo_draw_line;
  result.draw_arc = cairo_draw_arc;
  result.draw_text = cairo_draw_text;
  result.set_transform = cairo_set_transform;
  result.push_clip = cairo_push_clip;
  result.push_clip_rounded = cairo_push_clip_rounded;
  result.pop_clip = cairo_pop_clip;
  result.create_texture = cairo_create_texture;
  result.set_texture_filter = cairo_set_texture_filter;
  result.delete_texture = cairo_delete_texture;
  result.update_texture_region = cairo_update_texture_region;
  result.flush_deferred = cairo_flush_deferred;
  result.flush_draws = cairo_flush_draws;

  return result;
}

//
//
//

void cheese_cairo_resize(cheese_renderer_t *renderer, u32 width, u32 height) {
  if (!renderer || !renderer->userdata)
    return;

  cairo_renderer_t *r = (cairo_renderer_t *)renderer->userdata;
  if (width == 0)
    width = 1;
  if (height == 0)
    height = 1;
  if (r->width == width && r->height == height)
    return;

  r->width = width;
  r->height = height;

  if (r->cr)
    cairo_destroy(r->cr);
  if (r->image)
    cairo_surface_destroy(r->image);

  r->image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, (int)width,
                                        (int)height);
  r->cr = r->image ? cairo_create(r->image) : null;
  if (r->target)
    cairo_xcb_surface_set_size(r->target, (int)width, (int)height);
  cairo_apply_matrix(r);
}

//
//
//

void cheese_cairo_set_clear_color(cheese_renderer_t *renderer,
                                  cheese_color_t color) {
  if (!renderer || !renderer->userdata)
    return;

  ((cairo_renderer_t *)renderer->userdata)->clear_color = color;
}

//
//
//

void cheese_destroy_cairo_renderer(cheese_renderer_t *renderer) {
  if (!renderer || !renderer->userdata)
    return;

  cairo_renderer_t *r = (cairo_renderer_t *)renderer->userdata;
  for (u32 i = 0; i < r->texture_count; i++) {
    if (r->textures[i].pattern)
      cairo_pattern_destroy(r->textures[i].pattern);
    if (r->textures[i].surface)
      cairo_surface_destroy(r->textures[i].surface);
  }

  if (r->present_cr)
    cairo_destroy(r->present_cr);
  if (r->cr)
    cairo_destroy(r->cr);
  if (r->image)
    cairo_surface_destroy(r->image);
  if (r->target)
    cairo_surface_destroy(r->target);

  renderer->userdata = null;
}
