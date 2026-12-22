/***********************************/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <raylib.h>

#define RLGL_IMPLEMENTATIOn
#include <rlgl.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/render/font.h>

#include <renderers/raylib.h>

/***********************************/

#define raylib_RECT_SEG 10

typedef struct {
  i32 id;
  Texture2D texture;
  u32 width, height;
} raylib_texture_t;

typedef struct {
  arena_t *arena;
  arena_t *blur_scratch;

  raylib_texture_t *textures; // Dynamic array.
  u32 texture_count, texture_cap;
  i32 next_texture_id;

  Rectangle clip_stack[32];
  u32 clip_depth;

  b32 clip_rounded[32];
  RenderTexture2D clip_targets[32];
  i32 clip_parent_depth[32];
  Rectangle clip_rounded_rects[32];
  cheese_corners_t clip_rounded_radii[32];
  i32 clip_target_depth;
  u32 clip_target_w, clip_target_h;

  cheese_transform_t transform;
  b32 base_valid;
  Matrix base_modelview;

  Texture2D blur_texture;
  u32 blur_width, blur_height;
} raylib_renderer_t;

static Color raylib_color(cheese_color_t color) {
  return (Color){
      .r = (u8)((color >> 16) & 0xFF),
      .g = (u8)((color >> 8) & 0xFF),
      .b = (u8)((color >> 0) & 0xFF),
      .a = (u8)((color >> 24) & 0xFF),
  };
}

// Bilinearly samples the four-corner gradient at a screen-space point.
static Color raylib_gradient_at(f32 px, f32 py, f32 x, f32 y, f32 w, f32 h,
                                cheese_gradient_t g) {
  f32 u = w > 0.0f ? (px - x) / w : 0.0f;
  f32 v = h > 0.0f ? (py - y) / h : 0.0f;

  f32 w00 = (1.0f - u) * (1.0f - v);
  f32 w10 = u * (1.0f - v);
  f32 w01 = (1.0f - u) * v;
  f32 w11 = u * v;

  f32 r = w00 * (f32)((g.top_left >> 16) & 0xFF) +
          w10 * (f32)((g.top_right >> 16) & 0xFF) +
          w01 * (f32)((g.bottom_left >> 16) & 0xFF) +
          w11 * (f32)((g.bottom_right >> 16) & 0xFF);
  f32 gg = w00 * (f32)((g.top_left >> 8) & 0xFF) +
           w10 * (f32)((g.top_right >> 8) & 0xFF) +
           w01 * (f32)((g.bottom_left >> 8) & 0xFF) +
           w11 * (f32)((g.bottom_right >> 8) & 0xFF);
  f32 b = w00 * (f32)(g.top_left & 0xFF) + w10 * (f32)(g.top_right & 0xFF) +
          w01 * (f32)(g.bottom_left & 0xFF) +
          w11 * (f32)(g.bottom_right & 0xFF);
  f32 a = w00 * (f32)((g.top_left >> 24) & 0xFF) +
          w10 * (f32)((g.top_right >> 24) & 0xFF) +
          w01 * (f32)((g.bottom_left >> 24) & 0xFF) +
          w11 * (f32)((g.bottom_right >> 24) & 0xFF);

  return (Color){
      .r = (u8)(r + 0.5f),
      .g = (u8)(gg + 0.5f),
      .b = (u8)(b + 0.5f),
      .a = (u8)(a + 0.5f),
  };
}

static void raylib_vtx(f32 x, f32 y, Color c) {
  rlColor4ub(c.r, c.g, c.b, c.a);
  rlVertex2f(x, y);
}

//
//
//

static void raylib_shape_uv(void) {
  Texture2D tex = GetShapesTexture();
  Rectangle rec = GetShapesTextureRectangle();

  rlTexCoord2f((rec.x + rec.width * 0.5f) / (f32)tex.width,
               (rec.y + rec.height * 0.5f) / (f32)tex.height);
}

//
//
//

static raylib_texture_t *raylib_find_texture(raylib_renderer_t *renderer,
                                             u32 texture_id) {
  for (u32 i = 0; i < renderer->texture_count; i++)
    if ((u32)renderer->textures[i].id == texture_id)
      return &renderer->textures[i];
  return null;
}

//
//
//

static void raylib_emit_glyph(void *userdata, const cheese_glyph_quad_t *quad) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  raylib_texture_t *entry = raylib_find_texture(renderer, quad->texture_id);
  if (!entry)
    return;

  if (getenv("CHEESE_GLYPH_TRACE")) {
    static u32 traced;
    static b32 dumped;
    if (!dumped && quad->h > 30.0f) {
      Image img = LoadImageFromTexture(entry->texture);
      ExportImage(img, "/tmp/glyph_atlas.png");
      UnloadImage(img);
      dumped = true;
    }
    if (traced++ < 8192)
      fprintf(stderr,
              "glyph tex=%u atlas=%ux%u quad=%.2f,%.2f %.2fx%.2f "
              "uv=%.6f,%.6f-%.6f,%.6f\n",
              quad->texture_id, entry->width, entry->height, quad->x, quad->y,
              quad->w, quad->h, quad->u0, quad->v0, quad->u1, quad->v1);
  }

  f32 tw = (f32)entry->width;
  f32 th = (f32)entry->height;
  Rectangle source = {
      quad->u0 * tw,
      quad->v0 * th,
      (quad->u1 - quad->u0) * tw,
      (quad->v1 - quad->v0) * th,
  };
  Rectangle dest = {quad->x, quad->y, quad->w, quad->h};

  DrawTexturePro(entry->texture, source, dest, (Vector2){0}, 0.0f,
                 raylib_color(quad->color));
}

//
//
//

static void raylib_draw_rect_gradient(void *userdata, cheese_corners_t radius,
                                      f32 x, f32 y, f32 w, f32 h,
                                      cheese_gradient_t colors) {
  (void)userdata;
  if (w <= 0.0f || h <= 0.0f)
    return;

  f32 maxr = htils_min(w, h) * 0.5f;
  f32 tl = f32_clamp(radius.top_left, 0.0f, maxr);
  f32 tr = f32_clamp(radius.top_right, 0.0f, maxr);
  f32 br = f32_clamp(radius.bottom_right, 0.0f, maxr);
  f32 bl = f32_clamp(radius.bottom_left, 0.0f, maxr);

  bool flat = colors.top_left == colors.top_right &&
              colors.top_left == colors.bottom_right &&
              colors.top_left == colors.bottom_left;
  f32 rmax = tl > tr ? tl : tr;
  rmax = rmax > br ? rmax : br;
  rmax = rmax > bl ? rmax : bl;
  if (flat && rmax > 0.0f) {
    f32 rmin = w < h ? w : h;
    DrawRectangleRounded((Rectangle){x, y, w, h}, rmax / (rmin * 0.5f),
                         raylib_RECT_SEG, raylib_color(colors.top_left));
    return;
  }
  if (flat) {
    DrawRectangleRec((Rectangle){x, y, w, h}, raylib_color(colors.top_left));
    return;
  }

  rlSetTexture(GetShapesTexture().id);
  rlBegin(RL_QUADS);

  if (y + (tl > tr ? tl : tr) > y) {
    f32 yy0 = y;
    f32 yy1 = y + (tl > tr ? tl : tr);
    f32 xx0 = x + tl;
    f32 xx1 = x + w - tr;
    raylib_shape_uv();
    raylib_vtx(xx0, yy0, raylib_gradient_at(xx0, yy0, x, y, w, h, colors));
    raylib_shape_uv();
    raylib_vtx(xx0, yy1, raylib_gradient_at(xx0, yy1, x, y, w, h, colors));
    raylib_shape_uv();
    raylib_vtx(xx1, yy1, raylib_gradient_at(xx1, yy1, x, y, w, h, colors));
    raylib_shape_uv();
    raylib_vtx(xx1, yy0, raylib_gradient_at(xx1, yy0, x, y, w, h, colors));
  }

  {
    f32 yy0 = y + (tl > tr ? tl : tr);
    f32 yy1 = y + h - (bl > br ? bl : br);
    if (yy1 > yy0) {
      raylib_shape_uv();
      raylib_vtx(x, yy0, raylib_gradient_at(x, yy0, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(x, yy1, raylib_gradient_at(x, yy1, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(x + w, yy1,
                 raylib_gradient_at(x + w, yy1, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(x + w, yy0,
                 raylib_gradient_at(x + w, yy0, x, y, w, h, colors));
    }
  }

  if (y + h - (bl > br ? bl : br) < y + h) {
    f32 yy0 = y + h - (bl > br ? bl : br);
    f32 yy1 = y + h;
    f32 xx0 = x + bl;
    f32 xx1 = x + w - br;
    raylib_shape_uv();
    raylib_vtx(xx0, yy0, raylib_gradient_at(xx0, yy0, x, y, w, h, colors));
    raylib_shape_uv();
    raylib_vtx(xx0, yy1, raylib_gradient_at(xx0, yy1, x, y, w, h, colors));
    raylib_shape_uv();
    raylib_vtx(xx1, yy1, raylib_gradient_at(xx1, yy1, x, y, w, h, colors));
    raylib_shape_uv();
    raylib_vtx(xx1, yy0, raylib_gradient_at(xx1, yy0, x, y, w, h, colors));
  }

  if (tl > 0.0f || bl > 0.0f) {
    f32 yy0 = y + tl;
    f32 yy1 = y + h - bl;
    f32 xx0 = x;
    f32 xx1 = x + (tl > bl ? tl : bl);
    if (yy1 > yy0) {
      raylib_shape_uv();
      raylib_vtx(xx0, yy0, raylib_gradient_at(xx0, yy0, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(xx0, yy1, raylib_gradient_at(xx0, yy1, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(xx1, yy1, raylib_gradient_at(xx1, yy1, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(xx1, yy0, raylib_gradient_at(xx1, yy0, x, y, w, h, colors));
    }
  }

  if (tr > 0.0f || br > 0.0f) {
    f32 yy0 = y + tr;
    f32 yy1 = y + h - br;
    f32 xx0 = x + w - (tr > br ? tr : br);
    f32 xx1 = x + w;
    if (yy1 > yy0) {
      raylib_shape_uv();
      raylib_vtx(xx0, yy0, raylib_gradient_at(xx0, yy0, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(xx0, yy1, raylib_gradient_at(xx0, yy1, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(xx1, yy1, raylib_gradient_at(xx1, yy1, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(xx1, yy0, raylib_gradient_at(xx1, yy0, x, y, w, h, colors));
    }
  }

  f32 ccx[4] = {x + tl, x + w - tr, x + w - br, x + bl};
  f32 ccy[4] = {y + tl, y + tr, y + h - br, y + h - bl};
  f32 ccr[4] = {tl, tr, br, bl};
  f32 ca0[4] = {(f32)M_PI, 1.5f * (f32)M_PI, 0.0f, 0.5f * (f32)M_PI};
  f32 ca1[4] = {1.5f * (f32)M_PI, 2.0f * (f32)M_PI, 0.5f * (f32)M_PI,
                (f32)M_PI};
  for (u32 k = 0; k < 4; k++) {
    if (ccr[k] <= 0.0f)
      continue;
    f32 cx = ccx[k];
    f32 cy = ccy[k];
    Color ccen = raylib_gradient_at(cx, cy, x, y, w, h, colors);
    f32 step = (ca1[k] - ca0[k]) / (f32)raylib_RECT_SEG;
    for (u32 i = 0; i < raylib_RECT_SEG; i += 2) {
      u32 i2 = htils_min(i + 2, raylib_RECT_SEG);
      f32 ax = cx + ccr[k] * cosf(ca0[k] + (f32)i * step);
      f32 ay = cy + ccr[k] * sinf(ca0[k] + (f32)i * step);
      f32 bx = cx + ccr[k] * cosf(ca0[k] + (f32)(i + 1) * step);
      f32 by = cy + ccr[k] * sinf(ca0[k] + (f32)(i + 1) * step);
      f32 dx = cx + ccr[k] * cosf(ca0[k] + (f32)i2 * step);
      f32 dy = cy + ccr[k] * sinf(ca0[k] + (f32)i2 * step);
      raylib_shape_uv();
      raylib_vtx(cx, cy, ccen);
      raylib_shape_uv();
      raylib_vtx(dx, dy, raylib_gradient_at(dx, dy, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(bx, by, raylib_gradient_at(bx, by, x, y, w, h, colors));
      raylib_shape_uv();
      raylib_vtx(ax, ay, raylib_gradient_at(ax, ay, x, y, w, h, colors));
    }
  }

  rlEnd();
  rlSetTexture(0);
}

//
//
//

// Flat-color rect: delegates with four equal corner colors.
static void raylib_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                             f32 y, f32 w, f32 h, cheese_color_t color) {
  raylib_draw_rect_gradient(userdata, radius, x, y, w, h,
                            (cheese_gradient_t){color, color, color, color});
}

//
//
//

static void raylib_vtx_uv(f32 x, f32 y, f32 u, f32 v) {
  rlTexCoord2f(u, v);
  rlColor4ub(255, 255, 255, 255);
  rlVertex2f(x, y);
}

//
//
//

static f32 srgb_to_linear(u8 c) {
  f32 s = (f32)c / 255.0f;
  return s <= 0.04045f ? s / 12.92f : powf((s + 0.055f) / 1.055f, 2.4f);
}

//
//
//

static u8 linear_to_srgb(f32 c) {
  if (c <= 0.0f)
    return 0;
  if (c >= 1.0f)
    return 255;

  f32 s = c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1.0f / 2.4f) - 0.055f;
  return (u8)(s * 255.0f + 0.05f);
}

//
//
//

static void raylib_downsample(const u8 *src, u32 stride, u32 sw, u32 sh,
                              u32 factor, u8 *dst, u32 dw, u32 dh) {
  f32 lut[256];
  for (u32 i = 0; i < 256; i++)
    lut[i] = srgb_to_linear((u8)i);

  for (u32 y = 0; y < dh; y++) {
    for (u32 x = 0; x < dw; x++) {
      f32 sr = 0.0f, sg = 0.0f, sb = 0.0f;
      u32 sa = 0, n = 0;
      u32 x0 = x * factor, y0 = y * factor;

      for (u32 yy = y0; yy < y0 + factor && yy < sh; yy++) {
        for (u32 xx = x0; xx < x0 + factor && xx < sw; xx++) {
          const u8 *p = src + ((u64)yy * stride + xx) * 4;
          sr += lut[p[0]];
          sg += lut[p[1]];
          sb += lut[p[2]];
          sa += p[3];
          n++;
        }
      }

      if (n == 0)
        n = 1;

      f32 inv = 1.0f / (f32)n;
      u8 *d = dst + (y * dw + x) * 4;
      d[0] = linear_to_srgb(sr * inv);
      d[1] = linear_to_srgb(sg * inv);
      d[2] = linear_to_srgb(sb * inv);
      d[3] = (u8)(sa / n);
    }
  }
}

//
//
//

static Matrix raylib_matrix_from_transform(cheese_transform_t t) {
  Matrix m = {0};
  m.m0 = t.a;
  m.m1 = t.b;
  m.m4 = t.c;
  m.m5 = t.d;
  m.m10 = 1.0f;
  m.m12 = t.e;
  m.m13 = t.f;
  m.m15 = 1.0f;
  return m;
}

//
//
//

static Matrix raylib_matrix_mul(Matrix left, Matrix right) {
  Matrix result = {0};

  result.m0 = left.m0 * right.m0 + left.m1 * right.m4 + left.m2 * right.m8 +
              left.m3 * right.m12;
  result.m1 = left.m0 * right.m1 + left.m1 * right.m5 + left.m2 * right.m9 +
              left.m3 * right.m13;
  result.m2 = left.m0 * right.m2 + left.m1 * right.m6 + left.m2 * right.m10 +
              left.m3 * right.m14;
  result.m3 = left.m0 * right.m3 + left.m1 * right.m7 + left.m2 * right.m11 +
              left.m3 * right.m15;
  result.m4 = left.m4 * right.m0 + left.m5 * right.m4 + left.m6 * right.m8 +
              left.m7 * right.m12;
  result.m5 = left.m4 * right.m1 + left.m5 * right.m5 + left.m6 * right.m9 +
              left.m7 * right.m13;
  result.m6 = left.m4 * right.m2 + left.m5 * right.m6 + left.m6 * right.m10 +
              left.m7 * right.m14;
  result.m7 = left.m4 * right.m3 + left.m5 * right.m7 + left.m6 * right.m11 +
              left.m7 * right.m15;
  result.m8 = left.m8 * right.m0 + left.m9 * right.m4 + left.m10 * right.m8 +
              left.m11 * right.m12;
  result.m9 = left.m8 * right.m1 + left.m9 * right.m5 + left.m10 * right.m9 +
              left.m11 * right.m13;
  result.m10 = left.m8 * right.m2 + left.m9 * right.m6 + left.m10 * right.m10 +
               left.m11 * right.m14;
  result.m11 = left.m8 * right.m3 + left.m9 * right.m7 + left.m10 * right.m11 +
               left.m11 * right.m15;
  result.m12 = left.m12 * right.m0 + left.m13 * right.m4 + left.m14 * right.m8 +
               left.m15 * right.m12;
  result.m13 = left.m12 * right.m1 + left.m13 * right.m5 + left.m14 * right.m9 +
               left.m15 * right.m13;
  result.m14 = left.m12 * right.m2 + left.m13 * right.m6 +
               left.m14 * right.m10 + left.m15 * right.m14;
  result.m15 = left.m12 * right.m3 + left.m13 * right.m7 +
               left.m14 * right.m11 + left.m15 * right.m15;

  return result;
}

//
//
//

static void raylib_apply_transform(raylib_renderer_t *renderer) {
  Matrix m = raylib_matrix_from_transform(renderer->transform);
  if (renderer->clip_target_depth < 0) {
    if (!renderer->base_valid) {
      renderer->base_modelview = rlGetMatrixModelview();
      renderer->base_valid = true;
    }
    m = raylib_matrix_mul(renderer->base_modelview, m);
  }

  rlDrawRenderBatchActive();
  rlSetMatrixModelview(m);
}

//
//
//

static void raylib_screen_space(raylib_renderer_t *renderer) {
  if (renderer->clip_target_depth < 0 && !renderer->base_valid) {
    renderer->base_modelview = rlGetMatrixModelview();
    renderer->base_valid = true;
  }

  rlDrawRenderBatchActive();
  if (renderer->clip_target_depth >= 0)
    rlSetMatrixModelview(
        (Matrix){.m0 = 1.0f, .m5 = 1.0f, .m10 = 1.0f, .m15 = 1.0f});
  else if (renderer->base_valid)
    rlSetMatrixModelview(renderer->base_modelview);
  else
    rlSetMatrixModelview(
        (Matrix){.m0 = 1.0f, .m5 = 1.0f, .m10 = 1.0f, .m15 = 1.0f});
}

//
//
//

static f32 raylib_transform_scale(cheese_transform_t t) {
  f32 sx = sqrtf(t.a * t.a + t.b * t.b);
  f32 sy = sqrtf(t.c * t.c + t.d * t.d);
  return sx < sy ? sx : sy;
}

//
//
//

static void raylib_transform_aabb(cheese_transform_t t, f32 x, f32 y, f32 w,
                                  f32 h, f32 *ox, f32 *oy, f32 *ow, f32 *oh) {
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
    f32 px = t.a * xs[i] + t.c * ys[i] + t.e;
    f32 py = t.b * xs[i] + t.d * ys[i] + t.f;
    if (i == 0 || px < min_x)
      min_x = px;
    if (i == 0 || py < min_y)
      min_y = py;
    if (i == 0 || px > max_x)
      max_x = px;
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

static void raylib_set_transform(void *userdata, cheese_transform_t transform) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  if (!renderer->base_valid) {
    renderer->base_modelview = rlGetMatrixModelview();
    renderer->base_valid = true;
  }

  renderer->transform = transform;
  raylib_apply_transform(renderer);
}

//
//
//

static void raylib_draw_backdrop_blur(void *userdata, f32 x, f32 y, f32 w,
                                      f32 h, cheese_corners_t radius,
                                      f32 blur) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  if (w <= 0.0f || h <= 0.0f || blur <= 0.0f)
    return;

  if (renderer->clip_target_depth >= 0)
    return;

  i32 out_w = GetScreenWidth();
  i32 out_h = GetScreenHeight();
  if (out_w <= 0 || out_h <= 0)
    return;

  i32 rx = (i32)x, ry = (i32)y;
  i32 rw = (i32)w, rh = (i32)h;

  if (rx < 0) {
    rw += rx;
    rx = 0;
  }

  if (ry < 0) {
    rh += ry;
    ry = 0;
  }

  if (rx + rw > out_w)
    rw = out_w - rx;
  if (ry + rh > out_h)
    rh = out_h - ry;

  if (rw <= 0 || rh <= 0)
    return;

  u32 factor = (u32)(blur + 0.5f);
  factor = htils_min(htils_max(factor, 1), 16);

  u32 dw = ((u32)rw + factor - 1) / factor;
  u32 dh = ((u32)rh + factor - 1) / factor;

  if (dw == 0)
    dw = 1;
  if (dh == 0)
    dh = 1;

  rlDrawRenderBatchActive();
  ucstr *screen = rlReadScreenPixels(out_w, out_h);
  if (!screen)
    return;

  arena_clear(renderer->blur_scratch);
  u8 *small = arena_alloc(renderer->blur_scratch, u8, (u64)dw * dh * 4);
  raylib_downsample(screen + ((u64)ry * out_w + rx) * 4, (u32)out_w, (u32)rw,
                    (u32)rh, factor, small, dw, dh);
  MemFree(screen);

  if (renderer->blur_texture.id == 0 || renderer->blur_width != dw ||
      renderer->blur_height != dh) {
    if (renderer->blur_texture.id != 0)
      UnloadTexture(renderer->blur_texture);

    Image img = {
        .data = small,
        .width = (i32)dw,
        .height = (i32)dh,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
    };

    renderer->blur_texture = LoadTextureFromImage(img);
    SetTextureFilter(renderer->blur_texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(renderer->blur_texture, TEXTURE_WRAP_CLAMP);
    renderer->blur_width = dw;
    renderer->blur_height = dh;

    if (renderer->blur_texture.id == 0)
      return;
  } else {
    UpdateTexture(renderer->blur_texture, small);
  }

  raylib_screen_space(renderer);
  rlSetTexture(renderer->blur_texture.id);
  rlBegin(RL_QUADS);

  f32 tl = radius.top_left > 0 ? radius.top_left : 0.0f;
  f32 tr = radius.top_right > 0 ? radius.top_right : 0.0f;
  f32 br = radius.bottom_right > 0 ? radius.bottom_right : 0.0f;
  f32 bl = radius.bottom_left > 0 ? radius.bottom_left : 0.0f;

  if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
    raylib_vtx_uv(x, y, 0.0f, 0.0f);
    raylib_vtx_uv(x + w, y, 1.0f, 0.0f);
    raylib_vtx_uv(x + w, y + h, 1.0f, 1.0f);
    raylib_vtx_uv(x, y + h, 0.0f, 1.0f);
  } else {
    f32 top = y + (tl > tr ? tl : tr);
    if (top > y) {
      raylib_vtx_uv(x + tl, y, tl / w, 0.0f);
      raylib_vtx_uv(x + tl, top, tl / w, (top - y) / h);
      raylib_vtx_uv(x + w - tr, top, (w - tr) / w, (top - y) / h);
      raylib_vtx_uv(x + w - tr, y, (w - tr) / w, 0.0f);
    }

    f32 mid = y + h - (bl > br ? bl : br);
    if (mid > top) {
      raylib_vtx_uv(x, top, 0.0f, (top - y) / h);
      raylib_vtx_uv(x, mid, 0.0f, (mid - y) / h);
      raylib_vtx_uv(x + w, mid, 1.0f, (mid - y) / h);
      raylib_vtx_uv(x + w, top, 1.0f, (top - y) / h);
    }

    f32 bottom = y + h - (bl > br ? bl : br);
    if (bottom < y + h) {
      raylib_vtx_uv(x + bl, bottom, bl / w, (bottom - y) / h);
      raylib_vtx_uv(x + bl, y + h, bl / w, 1.0f);
      raylib_vtx_uv(x + w - br, y + h, (w - br) / w, 1.0f);
      raylib_vtx_uv(x + w - br, bottom, (w - br) / w, (bottom - y) / h);
    }

    f32 left = x + (tl > bl ? tl : bl);
    if (left > x) {
      raylib_vtx_uv(x, y + tl, 0.0f, tl / h);
      raylib_vtx_uv(left, y + tl, (left - x) / w, tl / h);
      raylib_vtx_uv(left, y + h - bl, (left - x) / w, (h - bl) / h);
      raylib_vtx_uv(x, y + h - bl, 0.0f, (h - bl) / h);
    }

    f32 right = x + w - (tr > br ? tr : br);
    if (right < x + w) {
      raylib_vtx_uv(right, y + tr, (right - x) / w, tr / h);
      raylib_vtx_uv(x + w, y + tr, 1.0f, tr / h);
      raylib_vtx_uv(x + w, y + h - br, 1.0f, (h - br) / h);
      raylib_vtx_uv(right, y + h - br, (right - x) / w, (h - br) / h);
    }

    f32 ccx[4] = {x + tl, x + w - tr, x + w - br, x + bl};
    f32 ccy[4] = {y + tl, y + tr, y + h - br, y + h - bl};
    f32 ccr[4] = {tl, tr, br, bl};
    f32 ca0[4] = {(f32)M_PI, 1.5f * (f32)M_PI, 0.0f, 0.5f * (f32)M_PI};
    f32 ca1[4] = {1.5f * (f32)M_PI, 2.0f * (f32)M_PI, 0.5f * (f32)M_PI,
                  (f32)M_PI};

    for (u32 k = 0; k < 4; k++) {
      if (ccr[k] <= 0.0f)
        continue;

      f32 ccxu = (ccx[k] - x) / w;
      f32 ccyu = (ccy[k] - y) / h;
      f32 step = (ca1[k] - ca0[k]) / (f32)raylib_RECT_SEG;

      for (u32 i = 0; i < raylib_RECT_SEG; i += 2) {
        u32 i2 = htils_min(i + 2, raylib_RECT_SEG);
        f32 ax = ccx[k] + ccr[k] * cosf(ca0[k] + (f32)i * step);
        f32 ay = ccy[k] + ccr[k] * sinf(ca0[k] + (f32)i * step);
        f32 bx = ccx[k] + ccr[k] * cosf(ca0[k] + (f32)(i + 1) * step);
        f32 by = ccy[k] + ccr[k] * sinf(ca0[k] + (f32)(i + 1) * step);
        f32 dx = ccx[k] + ccr[k] * cosf(ca0[k] + (f32)i2 * step);
        f32 dy = ccy[k] + ccr[k] * sinf(ca0[k] + (f32)i2 * step);

        raylib_vtx_uv(ccx[k], ccy[k], ccxu, ccyu);
        raylib_vtx_uv(dx, dy, (dx - x) / w, (dy - y) / h);
        raylib_vtx_uv(bx, by, (bx - x) / w, (by - y) / h);
        raylib_vtx_uv(ax, ay, (ax - x) / w, (ay - y) / h);
      }
    }
  }

  rlEnd();
  rlSetTexture(0);
  raylib_apply_transform(renderer);
}

//
//
//

static void raylib_draw_triangles(void *userdata,
                                  const cheese_vertex_t *vertices, u32 count) {
  (void)userdata;
  if (!vertices || count == 0)
    return;

  // Cheese emits arbitrary 2D winding; rlgl enables backface culling at init.
  rlDisableBackfaceCulling();
  rlSetTexture(GetShapesTexture().id);
  rlBegin(RL_QUADS);
  for (u32 i = 0; i + 2 < count; i += 3) {
    const cheese_vertex_t *a = &vertices[i];
    const cheese_vertex_t *b = &vertices[i + 1];
    const cheese_vertex_t *c = &vertices[i + 2];
    raylib_shape_uv();
    raylib_vtx(a->x, a->y, raylib_color(a->color));
    raylib_shape_uv();
    raylib_vtx(b->x, b->y, raylib_color(b->color));
    raylib_shape_uv();
    raylib_vtx(c->x, c->y, raylib_color(c->color));
    raylib_shape_uv();
    raylib_vtx(c->x, c->y, raylib_color(c->color));
  }
  rlEnd();
  rlSetTexture(0);
}

//
//
//

static void raylib_draw_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                u32 texture_id, cheese_color_t color) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  raylib_texture_t *entry = raylib_find_texture(renderer, texture_id);
  if (!entry)
    return;

  Rectangle source = {0, 0, (f32)entry->width, (f32)entry->height};
  Rectangle dest = {x, y, w, h};
  DrawTexturePro(entry->texture, source, dest, (Vector2){0}, 0.0f,
                 raylib_color(color));
}

//
//
//

static void raylib_draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                             f32 thickness, cheese_color_t color) {
  (void)userdata;

  thickness = htils_max(thickness, 1.0f);
  DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, thickness,
             raylib_color(color));
}

//
//
//

static void raylib_draw_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                            f32 start_angle, f32 end_angle, f32 thickness,
                            cheese_color_t color) {
  (void)userdata;
  if (radius <= 0.0f)
    return;

  start_angle = fmodf(start_angle, 2.0f * PI);
  end_angle = fmodf(end_angle, 2.0f * PI);
  while (start_angle >= end_angle)
    end_angle += 2.0f * PI;

  f32 range = end_angle - start_angle;
  if (range <= 0.0f)
    return;

  i32 segments = (i32)(range / (2.0f * PI) * 36.0f);
  segments = htils_max(segments, 3);

  f32 a0 = f32_degrees(start_angle);
  f32 a1 = f32_degrees(end_angle);

  if (thickness <= 0.0f) {
    DrawCircleSector((Vector2){cx, cy}, radius, a0, a1, segments,
                     raylib_color(color));
    return;
  }

  f32 inner = htils_max(radius - thickness, 0.0f);
  DrawRing((Vector2){cx, cy}, inner, radius, a0, a1, segments,
           raylib_color(color));
}

//
//
//

static void raylib_draw_text(void *userdata, f32 x, f32 y, const string *text,
                             cheese_font_t *font, cheese_color_t color,
                             f32 scale) {
  cheese_font_shape_run(font, text, x, y, scale, color, raylib_emit_glyph,
                        userdata);
}

//
//
//

static cheese_corners_t raylib_clip_radii(cheese_corners_t r, f32 w, f32 h) {
  f32 maxr = (w < h ? w : h) * 0.5f;
  r.top_left = f32_clamp(r.top_left, 0.0f, maxr);
  r.top_right = f32_clamp(r.top_right, 0.0f, maxr);
  r.bottom_right = f32_clamp(r.bottom_right, 0.0f, maxr);
  r.bottom_left = f32_clamp(r.bottom_left, 0.0f, maxr);
  return r;
}

//
//
//

static void raylib_clip_intersect(raylib_renderer_t *renderer, f32 x, f32 y,
                                  f32 w, f32 h, Rectangle *out) {
  Rectangle rect = {x, y, w, h};
  if (renderer->clip_depth > 0) {
    Rectangle parent = renderer->clip_stack[renderer->clip_depth - 1];
    f32 x1 = rect.x > parent.x ? rect.x : parent.x;
    f32 y1 = rect.y > parent.y ? rect.y : parent.y;
    f32 x2 = rect.x + rect.width;
    f32 px2 = parent.x + parent.width;
    f32 y2 = rect.y + rect.height;
    f32 py2 = parent.y + parent.height;
    if (px2 < x2)
      x2 = px2;
    if (py2 < y2)
      y2 = py2;
    if (x1 >= x2 || y1 >= y2)
      rect = (Rectangle){0, 0, 0, 0};
    else
      rect = (Rectangle){x1, y1, x2 - x1, y2 - y1};
  }
  *out = rect;
}

//
//
//

static void raylib_clip_cutout(Rectangle rect, cheese_corners_t radius) {
  f32 x = rect.x, y = rect.y, w = rect.width, h = rect.height;

  struct {
    f32 cx, cy, cr, a0, a1, ax, ay;
  } corners[4] = {
      {x + radius.top_left, y + radius.top_left, radius.top_left, (f32)PI,
       1.5f * (f32)PI, x, y},
      {x + w - radius.top_right, y + radius.top_right, radius.top_right,
       1.5f * (f32)PI, 2.0f * (f32)PI, x + w, y},
      {x + w - radius.bottom_right, y + h - radius.bottom_right,
       radius.bottom_right, 0.0f, 0.5f * (f32)PI, x + w, y + h},
      {x + radius.bottom_left, y + h - radius.bottom_left, radius.bottom_left,
       0.5f * (f32)PI, (f32)PI, x, y + h},
  };

  for (u32 k = 0; k < 4; k++) {
    f32 cr = corners[k].cr;
    if (cr <= 0.0f)
      continue;

    f32 px = corners[k].cx + cr * cosf(corners[k].a0);
    f32 py = corners[k].cy + cr * sinf(corners[k].a0);
    for (u32 i = 1; i <= raylib_RECT_SEG; i++) {
      f32 a = corners[k].a0 +
              (corners[k].a1 - corners[k].a0) * (f32)i / (f32)raylib_RECT_SEG;
      f32 qx = corners[k].cx + cr * cosf(a);
      f32 qy = corners[k].cy + cr * sinf(a);
      DrawTriangle((Vector2){corners[k].ax, corners[k].ay}, (Vector2){px, py},
                   (Vector2){qx, qy}, BLANK);
      px = qx;
      py = qy;
    }
  }
}

//
//
//

static void raylib_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  if (renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  raylib_transform_aabb(renderer->transform, x, y, w, h, &tx, &ty, &tw, &th);

  Rectangle rect;
  raylib_clip_intersect(renderer, tx, ty, tw, th, &rect);

  u32 depth = renderer->clip_depth;
  renderer->clip_stack[depth] = rect;
  renderer->clip_rounded[depth] = false;
  renderer->clip_depth++;
  BeginScissorMode((i32)rect.x, (i32)rect.y, (i32)rect.width, (i32)rect.height);
}

//
//
//

static void raylib_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                     cheese_corners_t radius) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  if (renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  raylib_transform_aabb(renderer->transform, x, y, w, h, &tx, &ty, &tw, &th);

  f32 scale = raylib_transform_scale(renderer->transform);
  cheese_corners_t scaled = {
      .top_left = radius.top_left * scale,
      .top_right = radius.top_right * scale,
      .bottom_right = radius.bottom_right * scale,
      .bottom_left = radius.bottom_left * scale,
  };
  cheese_corners_t r = raylib_clip_radii(scaled, tw, th);
  if (r.top_left <= 0.0f && r.top_right <= 0.0f && r.bottom_right <= 0.0f &&
      r.bottom_left <= 0.0f) {
    raylib_push_clip(userdata, x, y, w, h);
    return;
  }

  i32 out_w = GetScreenWidth();
  i32 out_h = GetScreenHeight();
  if (out_w <= 0 || out_h <= 0) {
    raylib_push_clip(userdata, x, y, w, h);
    return;
  }

  if ((u32)out_w != renderer->clip_target_w ||
      (u32)out_h != renderer->clip_target_h) {
    for (u32 i = 0; i < 32; i++) {
      if (renderer->clip_targets[i].texture.id == 0)
        continue;
      UnloadRenderTexture(renderer->clip_targets[i]);
      renderer->clip_targets[i] = (RenderTexture2D){0};
    }
    renderer->clip_target_w = (u32)out_w;
    renderer->clip_target_h = (u32)out_h;
  }

  u32 depth = renderer->clip_depth;
  RenderTexture2D target = renderer->clip_targets[depth];
  if (target.texture.id == 0) {
    target = LoadRenderTexture(out_w, out_h);
    if (target.texture.id == 0) {
      cheese_log_error("raylib: cannot create rounded-clip target");
      raylib_push_clip(userdata, x, y, w, h);
      return;
    }
    renderer->clip_targets[depth] = target;
  }

  EndScissorMode();
  BeginTextureMode(target);
  ClearBackground(BLANK);

  i32 parent_depth = renderer->clip_target_depth;
  renderer->clip_parent_depth[depth] = parent_depth;
  renderer->clip_target_depth = (i32)depth;
  raylib_apply_transform(renderer);

  Rectangle rect;
  raylib_clip_intersect(renderer, tx, ty, tw, th, &rect);
  BeginScissorMode((i32)rect.x, (i32)rect.y, (i32)rect.width, (i32)rect.height);

  renderer->clip_stack[depth] = rect;
  renderer->clip_rounded[depth] = true;
  renderer->clip_rounded_rects[depth] = (Rectangle){tx, ty, tw, th};
  renderer->clip_rounded_radii[depth] = r;
  renderer->clip_depth++;
}

//
//
//

static void raylib_pop_clip(void *userdata) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  if (renderer->clip_depth == 0)
    return;

  u32 depth = renderer->clip_depth - 1;
  if (renderer->clip_rounded[depth]) {
    raylib_screen_space(renderer);
    EndScissorMode();
    BeginBlendMode(BLEND_CUSTOM);
    rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD);
    raylib_clip_cutout(renderer->clip_rounded_rects[depth],
                       renderer->clip_rounded_radii[depth]);
    EndBlendMode();

    i32 parent_depth = renderer->clip_parent_depth[depth];
    EndTextureMode();
    if (parent_depth >= 0)
      BeginTextureMode(renderer->clip_targets[parent_depth]);

    renderer->clip_target_depth = parent_depth;
    renderer->clip_depth = depth;

    if (renderer->clip_depth > 0) {
      Rectangle parent = renderer->clip_stack[renderer->clip_depth - 1];
      BeginScissorMode((i32)parent.x, (i32)parent.y, (i32)parent.width,
                       (i32)parent.height);
    }

    raylib_screen_space(renderer);

    RenderTexture2D target = renderer->clip_targets[depth];
    f32 tw = (f32)target.texture.width;
    f32 th = (f32)target.texture.height;
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    DrawTextureRec(target.texture, (Rectangle){0, 0, tw, -th}, (Vector2){0, 0},
                   WHITE);
    EndBlendMode();
    raylib_apply_transform(renderer);
    return;
  }

  renderer->clip_depth--;
  EndScissorMode();

  if (renderer->clip_depth > 0) {
    Rectangle parent = renderer->clip_stack[renderer->clip_depth - 1];
    BeginScissorMode((i32)parent.x, (i32)parent.y, (i32)parent.width,
                     (i32)parent.height);
  }
}

//
//
//

static i32 raylib_min_filter(cheese_texture_filter_t filter) {
  b32 linear = filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR;
  if (filter.mip_filter == CHEESE_TEXTURE_MIP_NONE)
    return linear ? RL_TEXTURE_FILTER_LINEAR : RL_TEXTURE_FILTER_NEAREST;

  b32 mip_linear = filter.mip_filter == CHEESE_TEXTURE_MIP_LINEAR;
  if (linear && mip_linear)
    return RL_TEXTURE_FILTER_MIP_LINEAR;
  if (linear)
    return RL_TEXTURE_FILTER_LINEAR_MIP_NEAREST;
  if (mip_linear)
    return RL_TEXTURE_FILTER_NEAREST_MIP_LINEAR;
  return RL_TEXTURE_FILTER_MIP_NEAREST;
}

//
//
//

static void raylib_set_texture_filter(void *userdata, u32 texture_id,
                                      cheese_texture_filter_t filter) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  raylib_texture_t *entry = raylib_find_texture(renderer, texture_id);
  if (!entry)
    return;

  rlTextureParameters(entry->texture.id, RL_TEXTURE_MAG_FILTER,
                      filter.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR
                          ? RL_TEXTURE_FILTER_LINEAR
                          : RL_TEXTURE_FILTER_NEAREST);
  rlTextureParameters(entry->texture.id, RL_TEXTURE_MIN_FILTER,
                      raylib_min_filter(filter));
  u32 anisotropy = htils_min(filter.anisotropy, 16u);
  rlTextureParameters(entry->texture.id, RL_TEXTURE_FILTER_ANISOTROPIC,
                      anisotropy > 1 ? (i32)anisotropy : 1);
}

//
//
//

static i32 raylib_create_texture(void *userdata, u32 width, u32 height,
                                 cheese_texture_format_t format, const u8 *data,
                                 b32 mipmaps) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;

  Image image = {
      .data = (void *)data,
      .width = (i32)width,
      .height = (i32)height,
      .mipmaps = 1,
      .format = format == CHEESE_TEXTURE_R8 ? PIXELFORMAT_UNCOMPRESSED_GRAYSCALE
                                            : PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
  };

  Texture2D texture = LoadTextureFromImage(image);
  if (texture.id == 0) {
    cheese_log_error("raylib: failed to upload texture %ux%u", width, height);
    return 0;
  }

  if (mipmaps)
    GenTextureMipmaps(&texture);
  SetTextureFilter(texture, TEXTURE_FILTER_POINT);
  if (renderer->texture_count >= renderer->texture_cap) {
    u32 cap = renderer->texture_cap ? renderer->texture_cap * 2 : 16;
    raylib_texture_t *grown =
        arena_alloc(renderer->arena, raylib_texture_t, cap);
    if (renderer->texture_count > 0)
      memcpy(grown, renderer->textures,
             renderer->texture_count * sizeof(*grown));
    renderer->textures = grown;
    renderer->texture_cap = cap;
  }

  i32 id = renderer->next_texture_id++;
  renderer->textures[renderer->texture_count++] =
      (raylib_texture_t){id, texture, width, height};
  return id;
}

//
//
//

static void raylib_delete_texture(void *userdata, u32 texture_id) {
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;
    rlDrawRenderBatchActive();
    UnloadTexture(renderer->textures[i].texture);
    renderer->textures[i] = renderer->textures[--renderer->texture_count];
    return;
  }
}

//
//
//

static void raylib_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                         i32 y, u32 w, u32 h, const void *data,
                                         u64 data_size) {
  (void)data_size;
  raylib_renderer_t *renderer = (raylib_renderer_t *)userdata;
  raylib_texture_t *entry = raylib_find_texture(renderer, texture_id);
  if (!entry)
    return;

  UpdateTextureRec(entry->texture, (Rectangle){(f32)x, (f32)y, (f32)w, (f32)h},
                   data);
  if (entry->texture.mipmaps > 1)
    GenTextureMipmaps(&entry->texture);
}

//
//
//

static void raylib_flush_deferred(void *userdata) { (void)userdata; }

//
//
//

static void raylib_flush_draws(void *userdata) { (void)userdata; }

//
//
//

cheese_renderer_t cheese_create_raylib_renderer(arena_t *arena) {
  raylib_renderer_t *renderer = arena_alloc_zeroed(arena, raylib_renderer_t, 1);
  renderer->arena = arena;
  renderer->blur_scratch = arena_new(MiB(2), MiB(1));
  renderer->next_texture_id = 1;
  renderer->clip_target_depth = -1;
  renderer->transform = (cheese_transform_t){1, 0, 0, 1, 0, 0};

  cheese_renderer_t result = {0};
  result.userdata = renderer;
  result.sdf_text = false;

  result.draw_rect = raylib_draw_rect;
  result.draw_rect_gradient = raylib_draw_rect_gradient;
  result.draw_triangles = raylib_draw_triangles;
  result.draw_texture = raylib_draw_texture;
  result.draw_line = raylib_draw_line;
  result.draw_arc = raylib_draw_arc;
  result.draw_text = raylib_draw_text;
  result.set_transform = raylib_set_transform;
  result.push_clip = raylib_push_clip;
  result.push_clip_rounded = raylib_push_clip_rounded;
  result.pop_clip = raylib_pop_clip;
  result.create_texture = raylib_create_texture;
  result.set_texture_filter = raylib_set_texture_filter;
  result.delete_texture = raylib_delete_texture;
  result.update_texture_region = raylib_update_texture_region;

  result.flush_deferred = raylib_flush_deferred;
  result.flush_draws = raylib_flush_draws;

  result.effects.backdrop_blur = raylib_draw_backdrop_blur;
  return result;
}
