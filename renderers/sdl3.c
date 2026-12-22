/***********************************/

#include <math.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_surface.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/render/font.h>

#include <renderers/sdl3.h>

/***********************************/

#define SDL3_MAX_VERTS 4096
#define SDL3_RECT_SEG 10
#define SDL3_ARC_SEG 36

typedef struct {
  i32 id;
  SDL_Texture *texture;
  u32 width, height;
} sdl3_texture_t;

typedef struct sdl3_pending_upload {
  struct sdl3_pending_upload *next;
  u32 texture_id;
  i32 x, y;
  u32 w, h;
  u8 *data;
} sdl3_pending_upload_t;

typedef struct {
  SDL_Renderer *renderer;
  arena_t *arena;
  cheese_transform_t transform;

  sdl3_texture_t *textures; // Dynamic array.
  u32 texture_count, texture_cap;
  i32 next_texture_id;

  SDL_Rect clip_stack[32];
  u32 clip_depth;

  b32 clip_rounded[32];
  SDL_Texture *clip_targets[32];
  SDL_Texture *clip_parent_targets[32];
  SDL_FRect clip_rounded_rects[32];
  cheese_corners_t clip_rounded_radii[32];
  u32 clip_target_w, clip_target_h;
  u32 clip_used_w, clip_used_h;

  SDL_Vertex *verts;
  u32 vert_count, vert_cap;
  SDL_Texture *pending_texture;
  SDL_Texture *blur_texture;
  u32 blur_width, blur_height;
  u32 blur_factor;
  b32 blur_stale;

  arena_t *blur_scratch;
  arena_t *upload_arena;
  sdl3_pending_upload_t *pending_uploads;
} sdl3_renderer_t;

static f32 sdl3_min(f32 a, f32 b) { return a < b ? a : b; }

static SDL_FColor sdl3_color(cheese_color_t color) {
  return (SDL_FColor){
      .r = (f32)((color >> 16) & 0xFF) / 255.0f,
      .g = (f32)((color >> 8) & 0xFF) / 255.0f,
      .b = (f32)((color >> 0) & 0xFF) / 255.0f,
      .a = (f32)((color >> 24) & 0xFF) / 255.0f,
  };
}

static SDL_FColor sdl3_gradient_at(f32 px, f32 py, f32 x, f32 y, f32 w, f32 h,
                                   cheese_gradient_t g) {
  f32 u = w > 0.0f ? (px - x) / w : 0.0f;
  f32 v = h > 0.0f ? (py - y) / h : 0.0f;
  SDL_FColor tl = sdl3_color(g.top_left);
  SDL_FColor tr = sdl3_color(g.top_right);
  SDL_FColor br = sdl3_color(g.bottom_right);
  SDL_FColor bl = sdl3_color(g.bottom_left);
  f32 ux = 1.0f - u, vy = 1.0f - v;
  return (SDL_FColor){
      .r = tl.r * ux * vy + tr.r * u * vy + bl.r * ux * v + br.r * u * v,
      .g = tl.g * ux * vy + tr.g * u * vy + bl.g * ux * v + br.g * u * v,
      .b = tl.b * ux * vy + tr.b * u * vy + bl.b * ux * v + br.b * u * v,
      .a = tl.a * ux * vy + tr.a * u * vy + bl.a * ux * v + br.a * u * v,
  };
}

static sdl3_texture_t *sdl3_find_texture(sdl3_renderer_t *renderer,
                                         u32 texture_id) {
  for (u32 i = 0; i < renderer->texture_count; i++)
    if ((u32)renderer->textures[i].id == texture_id)
      return &renderer->textures[i];
  return null;
}

//
//
//

static void sdl3_transform_point(const sdl3_renderer_t *renderer, f32 *x,
                                 f32 *y) {
  f32 px = *x, py = *y;
  cheese_transform_t t = renderer->transform;
  *x = t.a * px + t.c * py + t.e;
  *y = t.b * px + t.d * py + t.f;
}

//
//
//

static f32 sdl3_transform_scale(const sdl3_renderer_t *renderer) {
  cheese_transform_t t = renderer->transform;
  f32 sx = sqrtf(t.a * t.a + t.b * t.b);
  f32 sy = sqrtf(t.c * t.c + t.d * t.d);
  return sx < sy ? sx : sy;
}

//
//
//

static void sdl3_transform_aabb(const sdl3_renderer_t *renderer, f32 x, f32 y,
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
    sdl3_transform_point(renderer, &px, &py);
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

static void vert_push(sdl3_renderer_t *renderer, f32 x, f32 y, f32 u, f32 v,
                      SDL_FColor color) {
  if (renderer->vert_count >= renderer->vert_cap)
    return;

  sdl3_transform_point(renderer, &x, &y);

  renderer->verts[renderer->vert_count++] = (SDL_Vertex){
      .position = {x, y},
      .color = color,
      .tex_coord = {u, v},
  };
}

static void vert_flush(sdl3_renderer_t *renderer, SDL_Texture *texture) {
  if (renderer->vert_count == 0)
    return;

  SDL_RenderGeometry(renderer->renderer, texture, renderer->verts,
                     (i32)renderer->vert_count, null, 0);
  renderer->vert_count = 0;
}

static void tri(sdl3_renderer_t *renderer, SDL_FColor c0, f32 x0, f32 y0,
                SDL_FColor c1, f32 x1, f32 y1, SDL_FColor c2, f32 x2, f32 y2) {
  vert_push(renderer, x0, y0, 0, 0, c0);
  vert_push(renderer, x1, y1, 0, 0, c1);
  vert_push(renderer, x2, y2, 0, 0, c2);
}

static void quad(sdl3_renderer_t *renderer, SDL_FColor color, f32 x0, f32 y0,
                 f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3) {
  tri(renderer, color, x0, y0, color, x1, y1, color, x2, y2);
  tri(renderer, color, x0, y0, color, x2, y2, color, x3, y3);
}

// Scales per-corner radii so no two adjacent radii overlap a side.
static cheese_corners_t sdl3_scale_radii(cheese_corners_t radius, f32 w,
                                         f32 h) {
  f32 tl = radius.top_left > 0 ? radius.top_left : 0.0f;
  f32 tr = radius.top_right > 0 ? radius.top_right : 0.0f;
  f32 br = radius.bottom_right > 0 ? radius.bottom_right : 0.0f;
  f32 bl = radius.bottom_left > 0 ? radius.bottom_left : 0.0f;

  f32 sc = 1.0f;
  if (tl + tr > w && tl + tr > 0)
    sc = sdl3_min(sc, w / (tl + tr));
  if (bl + br > w && bl + br > 0)
    sc = sdl3_min(sc, w / (bl + br));
  if (tl + bl > h && tl + bl > 0)
    sc = sdl3_min(sc, h / (tl + bl));
  if (tr + br > h && tr + br > 0)
    sc = sdl3_min(sc, h / (tr + br));

  return cheese_corners(tl * sc, tr * sc, br * sc, bl * sc);
}

//
//
//

static void sdl3_draw_rect_gradient(void *userdata, cheese_corners_t radius,
                                    f32 x, f32 y, f32 w, f32 h,
                                    cheese_gradient_t colors) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (w <= 0.0f || h <= 0.0f)
    return;

  cheese_corners_t r = sdl3_scale_radii(radius, w, h);
  f32 tl = r.top_left, tr = r.top_right, br = r.bottom_right,
      bl = r.bottom_left;
  if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
    SDL_FColor c_tl = sdl3_color(colors.top_left);
    SDL_FColor c_tr = sdl3_color(colors.top_right);
    SDL_FColor c_br = sdl3_color(colors.bottom_right);
    SDL_FColor c_bl = sdl3_color(colors.bottom_left);
    tri(renderer, c_tl, x, y, c_tr, x + w, y, c_br, x + w, y + h);
    tri(renderer, c_tl, x, y, c_br, x + w, y + h, c_bl, x, y + h);
    vert_flush(renderer, null);
    return;
  }

  SDL_FPoint pts[4 * (SDL3_RECT_SEG + 1) + 1];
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
      pts[n++] = (SDL_FPoint){corners[k].cx, corners[k].cy};
      continue;
    }
    for (u32 i = 0; i <= SDL3_RECT_SEG; i++) {
      f32 t = corners[k].a0 +
              (f32)i / (f32)SDL3_RECT_SEG * (corners[k].a1 - corners[k].a0);
      pts[n++] = (SDL_FPoint){corners[k].cx + corners[k].cr * cosf(t),
                              corners[k].cy + corners[k].cr * sinf(t)};
    }
  }

  f32 cx = x + w * 0.5f;
  f32 cy = y + h * 0.5f;
  SDL_FColor c_centre = sdl3_gradient_at(cx, cy, x, y, w, h, colors);
  for (u32 i = 0; i < n; i++) {
    SDL_FPoint a = pts[i];
    SDL_FPoint b = pts[(i + 1) % n];
    tri(renderer, c_centre, cx, cy,
        sdl3_gradient_at(a.x, a.y, x, y, w, h, colors), a.x, a.y,
        sdl3_gradient_at(b.x, b.y, x, y, w, h, colors), b.x, b.y);
  }
  vert_flush(renderer, null);
}

//
//
//

static void sdl3_draw_rect(void *userdata, cheese_corners_t radius, f32 x,
                           f32 y, f32 w, f32 h, cheese_color_t color) {
  sdl3_draw_rect_gradient(userdata, radius, x, y, w, h,
                          (cheese_gradient_t){color, color, color, color});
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
  return (u8)(s * 255.0f + 0.5f);
}

//
//
//

static void sdl3_downsample(const u8 *src, u32 pitch, u32 sw, u32 sh,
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
          const u8 *p = src + yy * pitch + xx * 4;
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

static b32 sdl3_in_clip_target(sdl3_renderer_t *renderer) {
  SDL_Texture *target = SDL_GetRenderTarget(renderer->renderer);
  if (!target)
    return false;

  for (u32 i = 0; i < renderer->clip_depth; i++)
    if (renderer->clip_targets[i] == target)
      return true;

  return false;
}

//
//
//

static b32 sdl3_capture_backdrop(sdl3_renderer_t *renderer, u32 factor) {
  i32 out_w = 0, out_h = 0;
  SDL_GetCurrentRenderOutputSize(renderer->renderer, &out_w, &out_h);
  if (out_w <= 0 || out_h <= 0)
    return false;

  u32 dw = ((u32)out_w + factor - 1) / factor;
  u32 dh = ((u32)out_h + factor - 1) / factor;
  if (dw == 0)
    dw = 1;
  if (dh == 0)
    dh = 1;

  SDL_Surface *shot = SDL_RenderReadPixels(renderer->renderer, null);
  if (!shot)
    return false;

  SDL_PixelFormat src_format = shot->format;

  arena_clear(renderer->blur_scratch);
  u8 *small = arena_alloc(renderer->blur_scratch, u8, (u64)dw * dh * 4);
  sdl3_downsample((const u8 *)shot->pixels, (u32)shot->pitch, (u32)shot->w,
                  (u32)shot->h, factor, small, dw, dh);
  SDL_DestroySurface(shot);

  if (!renderer->blur_texture || renderer->blur_width != dw ||
      renderer->blur_height != dh) {
    if (renderer->blur_texture)
      SDL_DestroyTexture(renderer->blur_texture);

    renderer->blur_texture =
        SDL_CreateTexture(renderer->renderer, src_format,
                          SDL_TEXTUREACCESS_STATIC, (i32)dw, (i32)dh);
    renderer->blur_width = dw;
    renderer->blur_height = dh;
  }

  renderer->blur_stale = false;
  renderer->blur_factor = factor;

  if (!renderer->blur_texture)
    return false;

  SDL_SetTextureBlendMode(renderer->blur_texture, SDL_BLENDMODE_BLEND);
  SDL_SetTextureScaleMode(renderer->blur_texture, SDL_SCALEMODE_LINEAR);
  SDL_UpdateTexture(renderer->blur_texture, null, small, (i32)(dw * 4));
  return true;
}

//
//
//

static void sdl3_draw_backdrop_blur(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                    cheese_corners_t radius, f32 blur) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (w <= 0.0f || h <= 0.0f || blur <= 0.0f)
    return;

  if (sdl3_in_clip_target(renderer))
    return;

  i32 out_w = 0, out_h = 0;
  SDL_GetCurrentRenderOutputSize(renderer->renderer, &out_w, &out_h);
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

  if (!renderer->blur_texture || renderer->blur_stale ||
      renderer->blur_factor != factor) {
    if (!sdl3_capture_backdrop(renderer, factor))
      return;
  }

  f32 u0 = (f32)rx / (f32)out_w;
  f32 v0 = (f32)ry / (f32)out_h;
  f32 u1 = (f32)(rx + rw) / (f32)out_w;
  f32 v1 = (f32)(ry + rh) / (f32)out_h;

  cheese_transform_t saved = renderer->transform;
  renderer->transform = (cheese_transform_t){.a = 1.0f, .d = 1.0f};

  cheese_corners_t r = sdl3_scale_radii(radius, w, h);
  f32 tl = r.top_left, tr = r.top_right, br = r.bottom_right,
      bl = r.bottom_left;
  f32 cx = x + w * 0.5f, cy = y + h * 0.5f;
  SDL_FColor white = {1.0f, 1.0f, 1.0f, 1.0f};

  if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
    vert_push(renderer, x, y, u0, v0, white);
    vert_push(renderer, x + w, y, u1, v0, white);
    vert_push(renderer, x + w, y + h, u1, v1, white);
    vert_push(renderer, x, y, u0, v0, white);
    vert_push(renderer, x + w, y + h, u1, v1, white);
    vert_push(renderer, x, y + h, u0, v1, white);
    vert_flush(renderer, renderer->blur_texture);
    renderer->transform = saved;
    return;
  }

  SDL_FPoint pts[4 * (SDL3_RECT_SEG + 1) + 1];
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
      pts[n++] = (SDL_FPoint){corners[k].cx, corners[k].cy};
      continue;
    }

    for (u32 i = 0; i <= SDL3_RECT_SEG; i++) {
      f32 t = corners[k].a0 +
              (f32)i / (f32)SDL3_RECT_SEG * (corners[k].a1 - corners[k].a0);
      pts[n++] = (SDL_FPoint){
          corners[k].cx + corners[k].cr * cosf(t),
          corners[k].cy + corners[k].cr * sinf(t),
      };
    }
  }

  for (u32 i = 0; i < n; i++) {
    SDL_FPoint a = pts[i];
    SDL_FPoint b = pts[(i + 1) % n];

    vert_push(renderer, cx, cy, cx / (f32)out_w, cy / (f32)out_h, white);
    vert_push(renderer, a.x, a.y, a.x / (f32)out_w, a.y / (f32)out_h, white);
    vert_push(renderer, b.x, b.y, b.x / (f32)out_w, b.y / (f32)out_h, white);
  }

  vert_flush(renderer, renderer->blur_texture);
  renderer->transform = saved;
}

//
//
//

static void sdl3_draw_triangles(void *userdata, const cheese_vertex_t *vertices,
                                u32 count) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (!renderer || !vertices)
    return;

  for (u32 i = 0; i < count; i++)
    vert_push(renderer, vertices[i].x, vertices[i].y, 0, 0,
              sdl3_color(vertices[i].color));
  vert_flush(renderer, null);
}

//
//
//

static void sdl3_draw_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                              u32 texture_id, cheese_color_t color) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  sdl3_texture_t *entry = sdl3_find_texture(renderer, texture_id);
  if (!entry)
    return;

  cheese_transform_t t = renderer->transform;
  if (t.a == 1.0f && t.b == 0.0f && t.c == 0.0f && t.d == 1.0f && t.e == 0.0f &&
      t.f == 0.0f) {
    SDL_FColor c = sdl3_color(color);
    SDL_SetTextureColorModFloat(entry->texture, c.r, c.g, c.b);
    SDL_SetTextureAlphaModFloat(entry->texture, c.a);

    SDL_FRect src = {0, 0, (f32)entry->width, (f32)entry->height};
    SDL_FRect dst = {x, y, w, h};
    SDL_RenderTexture(renderer->renderer, entry->texture, &src, &dst);
    return;
  }

  if (renderer->vert_count)
    vert_flush(renderer, renderer->pending_texture);

  SDL_SetTextureColorModFloat(entry->texture, 1.0f, 1.0f, 1.0f);
  SDL_SetTextureAlphaModFloat(entry->texture, 1.0f);

  f32 ax = x, ay = y;
  f32 bx = x + w, by = y;
  f32 cx = x + w, cy = y + h;
  f32 dx = x, dy = y + h;
  sdl3_transform_point(renderer, &ax, &ay);
  sdl3_transform_point(renderer, &bx, &by);
  sdl3_transform_point(renderer, &cx, &cy);
  sdl3_transform_point(renderer, &dx, &dy);

  SDL_FColor c = sdl3_color(color);
  SDL_Vertex v[6] = {
      {.position = {ax, ay}, .color = c, .tex_coord = {0.0f, 0.0f}},
      {.position = {bx, by}, .color = c, .tex_coord = {1.0f, 0.0f}},
      {.position = {cx, cy}, .color = c, .tex_coord = {1.0f, 1.0f}},
      {.position = {ax, ay}, .color = c, .tex_coord = {0.0f, 0.0f}},
      {.position = {cx, cy}, .color = c, .tex_coord = {1.0f, 1.0f}},
      {.position = {dx, dy}, .color = c, .tex_coord = {0.0f, 1.0f}},
  };
  SDL_RenderGeometry(renderer->renderer, entry->texture, v, 6, null, 0);
}

//
//
//

static void sdl3_draw_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                           f32 thickness, cheese_color_t color) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  SDL_FColor c = sdl3_color(color);

  f32 dx = x2 - x1;
  f32 dy = y2 - y1;
  f32 len = sqrtf(dx * dx + dy * dy);
  if (len < 0.0001f)
    return;

  f32 half = htils_max(thickness * 0.5f, 0.5f);
  f32 nx = -dy / len;
  f32 ny = dx / len;

  quad(renderer, c, x1 + nx * half, y1 + ny * half, x2 + nx * half,
       y2 + ny * half, x2 - nx * half, y2 - ny * half, x1 - nx * half,
       y1 - ny * half);
  vert_flush(renderer, null);
}

//
//
//

static void sdl3_draw_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                          f32 start_angle, f32 end_angle, f32 thickness,
                          cheese_color_t color) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (radius <= 0.0f)
    return;

  SDL_FColor c = sdl3_color(color);

  start_angle = fmodf(start_angle, 2.0f * (f32)M_PI);
  end_angle = fmodf(end_angle, 2.0f * (f32)M_PI);
  while (start_angle >= end_angle)
    end_angle += 2.0f * (f32)M_PI;

  f32 range = end_angle - start_angle;
  if (range <= 0.0f)
    return;

  u32 segments = (u32)(range / (2.0f * (f32)M_PI) * (f32)SDL3_ARC_SEG);
  segments = htils_max(segments, 3);

  if (thickness <= 0.0f) {
    for (u32 i = 0; i < segments; i++) {
      f32 t0 = start_angle + (f32)i / (f32)segments * range;
      f32 t1 = start_angle + (f32)(i + 1) / (f32)segments * range;
      tri(renderer, c, cx, cy, c, cx + radius * cosf(t0),
          cy + radius * sinf(t0), c, cx + radius * cosf(t1),
          cy + radius * sinf(t1));
    }
    vert_flush(renderer, null);
    return;
  }

  f32 inner = htils_max(radius - thickness, 0.0f);
  for (u32 i = 0; i < segments; i++) {
    f32 t0 = start_angle + (f32)i / (f32)segments * range;
    f32 t1 = start_angle + (f32)(i + 1) / (f32)segments * range;
    f32 cos0 = cosf(t0), sin0 = sinf(t0);
    f32 cos1 = cosf(t1), sin1 = sinf(t1);
    quad(renderer, c, cx + radius * cos0, cy + radius * sin0,
         cx + radius * cos1, cy + radius * sin1, cx + inner * cos1,
         cy + inner * sin1, cx + inner * cos0, cy + inner * sin0);
  }
  vert_flush(renderer, null);
}

//
//
//

static void sdl3_emit_glyph(void *userdata, const cheese_glyph_quad_t *q) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  sdl3_texture_t *entry = sdl3_find_texture(renderer, q->texture_id);
  if (!entry)
    return;

  renderer->pending_texture = entry->texture;
  SDL_FColor c = sdl3_color(q->color);

  vert_push(renderer, q->x, q->y, q->u0, q->v0, c);
  vert_push(renderer, q->x + q->w, q->y, q->u1, q->v0, c);
  vert_push(renderer, q->x, q->y + q->h, q->u0, q->v1, c);
  vert_push(renderer, q->x + q->w, q->y, q->u1, q->v0, c);
  vert_push(renderer, q->x + q->w, q->y + q->h, q->u1, q->v1, c);
  vert_push(renderer, q->x, q->y + q->h, q->u0, q->v1, c);
}

static void sdl3_draw_text(void *userdata, f32 x, f32 y, const string *text,
                           cheese_font_t *font, cheese_color_t color,
                           f32 scale) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  renderer->pending_texture = null;

  cheese_font_shape_run(font, text, x, y, scale, color, sdl3_emit_glyph,
                        userdata);

  if (renderer->pending_texture)
    vert_flush(renderer, renderer->pending_texture);
}

//
//
//

static void sdl3_clip_intersect(sdl3_renderer_t *renderer, f32 x, f32 y, f32 w,
                                f32 h, SDL_Rect *out) {
  SDL_Rect rect = {(i32)x, (i32)y, (i32)w, (i32)h};
  if (renderer->clip_depth > 0) {
    SDL_Rect parent = renderer->clip_stack[renderer->clip_depth - 1];
    i32 x1 = rect.x > parent.x ? rect.x : parent.x;
    i32 y1 = rect.y > parent.y ? rect.y : parent.y;
    i32 x2 = rect.x + rect.w;
    i32 px2 = parent.x + parent.w;
    i32 y2 = rect.y + rect.h;
    i32 py2 = parent.y + parent.h;
    if (px2 < x2)
      x2 = px2;
    if (py2 < y2)
      y2 = py2;
    if (x1 >= x2 || y1 >= y2)
      rect = (SDL_Rect){0, 0, 0, 0};
    else
      rect = (SDL_Rect){x1, y1, x2 - x1, y2 - y1};
  }
  *out = rect;
}

//
//
//

static void sdl3_clip_cutout(sdl3_renderer_t *renderer, SDL_FRect rect,
                             cheese_corners_t radius) {
  SDL_FColor clear = {0, 0, 0, 0};
  f32 x = rect.x, y = rect.y, w = rect.w, h = rect.h;
  cheese_transform_t saved = renderer->transform;
  renderer->transform = (cheese_transform_t){.a = 1.0f, .d = 1.0f};

  struct {
    f32 cx, cy, cr, a0, a1, ax, ay;
  } corners[4] = {
      {x + radius.top_left, y + radius.top_left, radius.top_left, (f32)M_PI,
       1.5f * (f32)M_PI, x, y},
      {x + w - radius.top_right, y + radius.top_right, radius.top_right,
       1.5f * (f32)M_PI, 2.0f * (f32)M_PI, x + w, y},
      {x + w - radius.bottom_right, y + h - radius.bottom_right,
       radius.bottom_right, 0.0f, 0.5f * (f32)M_PI, x + w, y + h},
      {x + radius.bottom_left, y + h - radius.bottom_left, radius.bottom_left,
       0.5f * (f32)M_PI, (f32)M_PI, x, y + h},
  };

  for (u32 k = 0; k < 4; k++) {
    f32 cr = corners[k].cr;
    if (cr <= 0.0f)
      continue;

    f32 px = corners[k].cx + cr * cosf(corners[k].a0);
    f32 py = corners[k].cy + cr * sinf(corners[k].a0);
    for (u32 i = 1; i <= SDL3_RECT_SEG; i++) {
      f32 t = corners[k].a0 +
              (corners[k].a1 - corners[k].a0) * (f32)i / (f32)SDL3_RECT_SEG;
      f32 qx = corners[k].cx + cr * cosf(t);
      f32 qy = corners[k].cy + cr * sinf(t);
      tri(renderer, clear, corners[k].ax, corners[k].ay, clear, px, py, clear,
          qx, qy);
      px = qx;
      py = qy;
    }
  }

  vert_flush(renderer, null);
  renderer->transform = saved;
}

//
//
//

static void sdl3_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  sdl3_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  SDL_Rect rect;
  sdl3_clip_intersect(renderer, tx, ty, tw, th, &rect);

  u32 depth = renderer->clip_depth;
  renderer->clip_stack[depth] = rect;
  renderer->clip_rounded[depth] = false;
  renderer->clip_parent_targets[depth] = null;
  renderer->clip_depth++;
  SDL_SetRenderClipRect(renderer->renderer, &rect);
}

//
//
//

static void sdl3_push_clip_rounded(void *userdata, f32 x, f32 y, f32 w, f32 h,
                                   cheese_corners_t radius) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (renderer->clip_depth >= 32)
    return;

  f32 tx, ty, tw, th;
  sdl3_transform_aabb(renderer, x, y, w, h, &tx, &ty, &tw, &th);

  f32 scale = sdl3_transform_scale(renderer);
  cheese_corners_t scaled = {
      .top_left = radius.top_left * scale,
      .top_right = radius.top_right * scale,
      .bottom_left = radius.bottom_left * scale,
      .bottom_right = radius.bottom_right * scale,
  };
  cheese_corners_t r = sdl3_scale_radii(scaled, tw, th);
  if (r.top_left <= 0.0f && r.top_right <= 0.0f && r.bottom_right <= 0.0f &&
      r.bottom_left <= 0.0f) {
    sdl3_push_clip(userdata, x, y, w, h);
    return;
  }

  i32 out_w = 0, out_h = 0;
  SDL_GetCurrentRenderOutputSize(renderer->renderer, &out_w, &out_h);
  if (out_w <= 0 || out_h <= 0) {
    sdl3_push_clip(userdata, x, y, w, h);
    return;
  }

  u32 need_w = (u32)out_w;
  u32 need_h = (u32)out_h;
  if (need_w > renderer->clip_target_w || need_h > renderer->clip_target_h) {
    for (u32 i = 0; i < 32; i++) {
      if (renderer->clip_targets[i]) {
        SDL_DestroyTexture(renderer->clip_targets[i]);
        renderer->clip_targets[i] = null;
      }
    }
    renderer->clip_target_w = (need_w + 127u) & ~127u;
    renderer->clip_target_h = (need_h + 127u) & ~127u;
  }
  renderer->clip_used_w = need_w;
  renderer->clip_used_h = need_h;

  u32 depth = renderer->clip_depth;
  SDL_Texture *target = renderer->clip_targets[depth];
  if (!target) {
    target = SDL_CreateTexture(
        renderer->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
        (i32)renderer->clip_target_w, (i32)renderer->clip_target_h);
    if (!target) {
      cheese_log_error("sdl3: cannot create rounded-clip target: %s",
                       SDL_GetError());
      sdl3_push_clip(userdata, x, y, w, h);
      return;
    }
    SDL_SetTextureBlendMode(target, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    SDL_SetTextureScaleMode(target, SDL_SCALEMODE_NEAREST);
    renderer->clip_targets[depth] = target;
  }

  SDL_Texture *parent = SDL_GetRenderTarget(renderer->renderer);

  if (!SDL_SetRenderTarget(renderer->renderer, target)) {
    cheese_log_error("sdl3: cannot set rounded-clip target: %s",
                     SDL_GetError());
    sdl3_push_clip(userdata, x, y, w, h);
    return;
  }

  SDL_Rect rect;
  sdl3_clip_intersect(renderer, tx, ty, tw, th, &rect);

  u8 cr, cg, cb, ca;
  SDL_GetRenderDrawColor(renderer->renderer, &cr, &cg, &cb, &ca);
  SDL_SetRenderClipRect(renderer->renderer, null);
  SDL_SetRenderDrawColor(renderer->renderer, 0, 0, 0, 0);
  SDL_RenderClear(renderer->renderer);
  SDL_SetRenderDrawColor(renderer->renderer, cr, cg, cb, ca);
  SDL_SetRenderClipRect(renderer->renderer, &rect);

  renderer->clip_stack[depth] = rect;
  renderer->clip_rounded[depth] = true;
  renderer->clip_parent_targets[depth] = parent;
  renderer->clip_rounded_rects[depth] = (SDL_FRect){tx, ty, tw, th};
  renderer->clip_rounded_radii[depth] = r;
  renderer->clip_depth++;
}

//
//
//

static void sdl3_pop_clip(void *userdata) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (renderer->clip_depth == 0)
    return;

  u32 depth = renderer->clip_depth - 1;
  if (renderer->clip_rounded[depth]) {
    SDL_Texture *target = renderer->clip_targets[depth];
    SDL_Texture *parent = renderer->clip_parent_targets[depth];

    SDL_BlendMode old_blend;
    SDL_GetRenderDrawBlendMode(renderer->renderer, &old_blend);
    SDL_SetRenderDrawBlendMode(renderer->renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderClipRect(renderer->renderer, null);
    sdl3_clip_cutout(renderer, renderer->clip_rounded_rects[depth],
                     renderer->clip_rounded_radii[depth]);
    SDL_SetRenderDrawBlendMode(renderer->renderer, old_blend);

    SDL_SetRenderTarget(renderer->renderer, parent);
    renderer->clip_depth = depth;

    if (renderer->clip_depth > 0) {
      SDL_Rect parent_rect = renderer->clip_stack[renderer->clip_depth - 1];
      SDL_SetRenderClipRect(renderer->renderer, &parent_rect);
    } else {
      SDL_SetRenderClipRect(renderer->renderer, null);
    }

    if (target) {
      SDL_SetTextureColorModFloat(target, 1.0f, 1.0f, 1.0f);
      SDL_SetTextureAlphaModFloat(target, 1.0f);
      SDL_SetTextureBlendMode(target, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
      SDL_FRect src = {0.0f, 0.0f, (f32)renderer->clip_used_w,
                       (f32)renderer->clip_used_h};
      SDL_RenderTexture(renderer->renderer, target, &src, null);
    }
    return;
  }

  renderer->clip_depth--;
  if (renderer->clip_depth > 0) {
    SDL_Rect parent = renderer->clip_stack[renderer->clip_depth - 1];
    SDL_SetRenderClipRect(renderer->renderer, &parent);
  } else {
    SDL_SetRenderClipRect(renderer->renderer, null);
  }
}

//
//
//

static void sdl3_set_texture_filter(void *userdata, u32 texture_id,
                                    cheese_texture_filter_t filter) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;
    b32 linear = filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR ||
                 filter.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR;
    SDL_SetTextureScaleMode(renderer->textures[i].texture,
                            linear ? SDL_SCALEMODE_LINEAR
                                   : SDL_SCALEMODE_NEAREST);
    return;
  }
}

static i32 sdl3_create_texture(void *userdata, u32 width, u32 height,
                               cheese_texture_format_t format, const u8 *data,
                               b32 mipmaps) {
  (void)mipmaps;

  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (format != CHEESE_TEXTURE_RGBA8) {
    cheese_log_error("sdl3: only RGBA8 textures are supported");
    return 0;
  }

  SDL_Texture *texture =
      SDL_CreateTexture(renderer->renderer, SDL_PIXELFORMAT_RGBA32,
                        SDL_TEXTUREACCESS_STATIC, (i32)width, (i32)height);
  if (!texture) {
    cheese_log_error("sdl3: SDL_CreateTexture failed: %s", SDL_GetError());
    return 0;
  }

  SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
  SDL_UpdateTexture(texture, null, data, (i32)(width * 4));

  if (renderer->texture_count >= renderer->texture_cap) {
    u32 cap = renderer->texture_cap ? renderer->texture_cap * 2 : 16;
    sdl3_texture_t *grown = arena_alloc(renderer->arena, sdl3_texture_t, cap);
    if (renderer->texture_count > 0)
      memcpy(grown, renderer->textures,
             renderer->texture_count * sizeof(*grown));
    renderer->textures = grown;
    renderer->texture_cap = cap;
  }

  i32 id = renderer->next_texture_id++;
  renderer->textures[renderer->texture_count++] =
      (sdl3_texture_t){id, texture, width, height};
  return id;
}

static void sdl3_delete_texture(void *userdata, u32 texture_id) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  for (u32 i = 0; i < renderer->texture_count; i++) {
    if ((u32)renderer->textures[i].id != texture_id)
      continue;
    SDL_DestroyTexture(renderer->textures[i].texture);
    renderer->textures[i] = renderer->textures[--renderer->texture_count];
    return;
  }
}

static void sdl3_update_texture_region(void *userdata, u32 texture_id, i32 x,
                                       i32 y, u32 w, u32 h, const void *data,
                                       u64 data_size) {
  (void)data_size;
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (!data || w == 0 || h == 0)
    return;

  u64 bytes = (u64)w * h * 4;
  u8 *copy = arena_alloc(renderer->upload_arena, u8, bytes);
  memcpy(copy, data, bytes);

  sdl3_pending_upload_t *upload =
      arena_alloc_zeroed(renderer->upload_arena, sdl3_pending_upload_t, 1);
  upload->texture_id = texture_id;
  upload->x = x;
  upload->y = y;
  upload->w = w;
  upload->h = h;
  upload->data = copy;
  upload->next = renderer->pending_uploads;
  renderer->pending_uploads = upload;
}

//
//
//

static void sdl3_flush_deferred(void *userdata) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  if (!renderer->pending_uploads)
    return;

  for (sdl3_pending_upload_t *upload = renderer->pending_uploads; upload;
       upload = upload->next) {
    sdl3_texture_t *entry = sdl3_find_texture(renderer, upload->texture_id);
    if (!entry)
      continue;

    SDL_Rect rect = {upload->x, upload->y, (i32)upload->w, (i32)upload->h};
    SDL_UpdateTexture(entry->texture, &rect, upload->data,
                      (i32)(upload->w * 4));
  }

  renderer->pending_uploads = null;
  arena_clear(renderer->upload_arena);
}

//
//
//

static void sdl3_flush_draws(void *userdata) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  renderer->blur_stale = true;
}

//
//
//

static void sdl3_set_transform(void *userdata, cheese_transform_t transform) {
  sdl3_renderer_t *renderer = (sdl3_renderer_t *)userdata;
  renderer->transform = transform;
}

//
//
//

cheese_renderer_t cheese_create_sdl3_renderer(SDL_Renderer *renderer,
                                              arena_t *arena) {
  sdl3_renderer_t *r = arena_alloc_zeroed(arena, sdl3_renderer_t, 1);
  r->renderer = renderer;
  r->arena = arena;
  r->next_texture_id = 1;
  r->vert_cap = SDL3_MAX_VERTS;
  r->verts = arena_alloc(arena, SDL_Vertex, r->vert_cap);
  r->upload_arena = arena_new(MiB(2), MiB(1));
  r->blur_scratch = arena_new(MiB(2), MiB(1));
  r->blur_stale = true;
  r->transform = (cheese_transform_t){.a = 1.0f, .d = 1.0f};

  SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

  cheese_renderer_t result = {0};
  result.userdata = r;
  result.sdf_text = false;

  result.draw_rect = sdl3_draw_rect;
  result.draw_rect_gradient = sdl3_draw_rect_gradient;
  result.draw_triangles = sdl3_draw_triangles;
  result.draw_texture = sdl3_draw_texture;
  result.draw_line = sdl3_draw_line;
  result.draw_arc = sdl3_draw_arc;
  result.draw_text = sdl3_draw_text;
  result.set_transform = sdl3_set_transform;
  result.push_clip = sdl3_push_clip;
  result.push_clip_rounded = sdl3_push_clip_rounded;
  result.pop_clip = sdl3_pop_clip;
  result.create_texture = sdl3_create_texture;
  result.set_texture_filter = sdl3_set_texture_filter;
  result.delete_texture = sdl3_delete_texture;
  result.update_texture_region = sdl3_update_texture_region;

  result.flush_deferred = sdl3_flush_deferred;
  result.flush_draws = sdl3_flush_draws;

  result.effects.backdrop_blur = sdl3_draw_backdrop_blur;

  return result;
}
