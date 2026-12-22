/***********************************/

#include <htils/string.h>
#include <math.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/anim.h>
#include <cheese/core/selection.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/align.h>
#include <cheese/style/internal.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/internal.h>
#include <cheese/render/text.h>

/***********************************/

/** @brief Maximum chords a full border ring can be built from. */
#define CHEESE_BORDER_MAX_RUNS 40

/** @brief Vertices per border triangle batch (a multiple of 3). */
#define CHEESE_BORDER_BATCH_VERTS 240

/** @brief One in-flight border triangle batch. */
typedef struct {
  cheese_t *cheese;
  const cheese_style_t *style;
  cheese_vertex_t *verts;
  u32 count;
  u32 capacity;
} cheese_border_batch_t;

/** @brief Default ring part ids (one per side and per corner). */
enum {
  CHEESE_BORDER_PART_TOP,
  CHEESE_BORDER_PART_TOP_RIGHT,
  CHEESE_BORDER_PART_RIGHT,
  CHEESE_BORDER_PART_BOTTOM_RIGHT,
  CHEESE_BORDER_PART_BOTTOM,
  CHEESE_BORDER_PART_BOTTOM_LEFT,
  CHEESE_BORDER_PART_LEFT,
  CHEESE_BORDER_PART_TOP_LEFT,
};

/** @brief Saved font fields restored after a text draw or measurement. */
typedef struct {
  cheese_font_size_variant_t *active_variant; /**< Saved active variant. */
  u32 logical_size;                           /**< Saved logical font size. */
  f32 scale;                                  /**< Saved scale factor. */
  f32 weight;                                 /**< Saved weight. */
  b32 italic;                                 /**< Saved italic style. */
  f32 metric_letter_spacing;         /**< Saved logical letter spacing. */
  f32 letter_spacing;                /**< Saved device letter spacing. */
  cheese_text_direction_t direction; /**< Saved shaping direction. */
} cheese_draw_font_state_t;

//
//
//

/**
 * @brief Save every font field a text draw may temporarily change.
 * @param font The font to read.
 * @param state Receives the saved field values.
 */
static void cheese_draw_font_save(const cheese_font_t *font,
                                  cheese_draw_font_state_t *state) {
  *state = (cheese_draw_font_state_t){
      .active_variant = font->active_variant,
      .logical_size = font->logical_size,
      .scale = font->scale,
      .weight = font->weight,
      .italic = font->italic,
      .metric_letter_spacing = font->metric_letter_spacing,
      .letter_spacing = font->letter_spacing,
      .direction = font->direction,
  };
}

//
//
//

/**
 * @brief Restore font fields saved by @ref cheese_draw_font_save.
 * @param font The font to restore, or null.
 * @param state The saved field values, or null.
 */
static void cheese_draw_font_restore(cheese_font_t *font,
                                     const cheese_draw_font_state_t *state) {
  if (!font || !state)
    return;

  font->active_variant = state->active_variant;
  font->logical_size = state->logical_size;
  font->scale = state->scale;
  font->weight = state->weight;
  font->italic = state->italic;
  font->metric_letter_spacing = state->metric_letter_spacing;
  font->letter_spacing = state->letter_spacing;
  font->direction = state->direction;
}

//
//
//

/**
 * @brief Apply a text style snapshot to a font for a draw.
 * @param font The font to configure.
 * @param text_style The snapshot to apply.
 * @param spacing_scale Device multiplier for logical letter spacing.
 * @return True when a matching variant was selected.
 */
static b32
cheese_draw_font_apply(cheese_font_t *font,
                       const cheese_text_style_snapshot_t *text_style,
                       f32 spacing_scale) {
  if (!font || !text_style)
    return false;

  cheese_font_size_variant_t *variant = null;
  f32 scale = 1.0f;
  u32 size = text_style->font_size ? text_style->font_size : font->default_size;
  if (!cheese_font_style_variant(font, size, text_style->weight,
                                 text_style->italic, &variant, &scale))
    return false;

  font->active_variant = variant;
  font->logical_size = size;
  font->scale = scale;
  font->weight = text_style->weight;
  font->italic = text_style->italic;
  font->metric_letter_spacing = text_style->letter_spacing;
  font->letter_spacing = text_style->letter_spacing * spacing_scale;
  return true;
}

//
//
//

/** @brief Scale a color's alpha channel by @p alpha. */
static cheese_color_t cheese_draw_color_scale_alpha(cheese_color_t color,
                                                    f32 alpha) {
  u32 a = (u32)((f32)((color >> 24) & 0xFF) * alpha + 0.5f);
  return (color & 0x00FFFFFFu) | (a << 24);
}

//
//
//

/**
 * @brief The frame's content scale, defaulting to 1.
 *
 * @param cheese The cheese context.
 *
 * @return The scale factor.
 */

static f32 cheese_draw_scale(cheese_t *cheese) {
  return cheese->content_scale > 0.0f ? cheese->content_scale : 1.0f;
}

//
//
//

/** @brief Request one more frame when a draw inserted a new glyph.
 *
 *  @details A renderer may defer the atlas region upload to the next frame
 *  (the SDL backends do, to avoid breaking a GPU render pass mid-frame); the
 *  glyph drawn this frame then samples its not-yet-uploaded (transparent)
 *  region, so the frame must be drawn again to show it.
 *
 *  @param cheese The cheese context.
 *  @param font The font the text was drawn with.
 */
static void cheese_draw_font_note_glyphs_added(cheese_t *cheese,
                                               cheese_font_t *font) {
  cheese_font_size_variant_t *variant = font ? font->active_variant : null;
  if (!variant || !variant->glyphs_added)
    return;
  variant->glyphs_added = false;
  cheese_request_frame(cheese);
}

//
//
//

/**
 * @brief Multiply all four corner radii by a scale.
 *
 * @param c The corners.
 * @param s The scale factor.
 *
 * @return The scaled corners.
 */

static cheese_corners_t cheese_draw_scale_corners(cheese_corners_t c, f32 s) {
  return cheese_corners(c.top_left * s, c.top_right * s, c.bottom_right * s,
                        c.bottom_left * s);
}

//
//
//

/**
 * @brief Offer a non-text primitive to the resolved draw filter.
 * @details Reads the inherited `"draw/filter"` property from @p style, or from
 * the ambient current style when @p style is null, and calls it with
 * @p primitive. Draw calls made from inside the filter re-enter the public
 * helpers with @c draw_filter_depth non-zero, so they skip the filter and
 * cannot recurse.
 *
 * @param cheese The active frame.
 * @param style The style whose filter applies, or null for ambient.
 * @param primitive The primitive to offer (logical coordinates).
 *
 * @return True when the filter handled it (the caller draws nothing).
 */
static b32 cheese_draw_filter_primitive(cheese_t *cheese,
                                        const cheese_style_t *style,
                                        cheese_primitive_t *primitive) {
  if (!cheese || cheese->draw_filter_depth > 0 ||
      !cheese->core_props.draw_filter)
    return false;

  if (!style)
    style = cheese_current_style(cheese);

  cheese_prop_t value;
  if (!cheese_style_prop_get(style, cheese->core_props.draw_filter, &value) ||
      value.kind != CHEESE_PROP_PTR)
    return false;

  cheese_primitive_filter_t filter = *(cheese_primitive_filter_t *)value.ptr;
  if (!filter.fn)
    return false;

  cheese->draw_filter_depth++;
  b32 handled = filter.fn(cheese, primitive, filter.userdata);
  cheese->draw_filter_depth--;
  return handled;
}

//
//
//

/**
 * @brief Draw one rect primitive, optionally filtered by a given style.
 *
 * @param cheese The cheese context.
 * @param style The style whose filter applies, or null for ambient.
 * @param radius The corner radii.
 * @param x,y,w,h The logical rect.
 * @param colors The four corner colors.
 */
static void cheese_draw_rect_impl(cheese_t *cheese, const cheese_style_t *style,
                                  cheese_corners_t radius, f32 x, f32 y, f32 w,
                                  f32 h, cheese_gradient_t colors) {
  if (!cheese || !cheese->renderer) {
    cheese_log_error("cheese_draw_rect: Invalid renderer");
    return;
  }

  cheese_primitive_t primitive = {
      .kind = CHEESE_PRIMITIVE_RECT,
      .rect =
          {.radius = radius, .x = x, .y = y, .w = w, .h = h, .colors = colors},
  };
  if (cheese_draw_filter_primitive(cheese, style, &primitive))
    return;

  f32 s = cheese_draw_scale(cheese);
  cheese_corners_t r = cheese_draw_scale_corners(primitive.rect.radius, s);
  cheese_gradient_t c = primitive.rect.colors;

  if (!(c.top_left & 0xFF000000u) && !(c.top_right & 0xFF000000u) &&
      !(c.bottom_right & 0xFF000000u) && !(c.bottom_left & 0xFF000000u))
    return;

  b32 solid = c.top_left == c.top_right && c.top_left == c.bottom_right &&
              c.top_left == c.bottom_left;

  if (!solid && cheese->renderer->draw_rect_gradient) {
    cheese->renderer->draw_rect_gradient(
        cheese->renderer->userdata, r, primitive.rect.x * s,
        primitive.rect.y * s, primitive.rect.w * s, primitive.rect.h * s, c);
    return;
  }

  if (cheese->renderer->draw_rect)
    cheese->renderer->draw_rect(cheese->renderer->userdata, r,
                                primitive.rect.x * s, primitive.rect.y * s,
                                primitive.rect.w * s, primitive.rect.h * s,
                                c.top_left);
}

//
//
//

/**
 * @brief Draw one line primitive, optionally filtered by a given style.
 *
 * @param cheese The cheese context.
 * @param style The style whose filter applies, or null for ambient.
 * @param x1,y1 The start point in logical pixels.
 * @param x2,y2 The end point in logical pixels.
 * @param thickness The stroke thickness in logical pixels.
 * @param color The stroke color.
 */
static void cheese_draw_line_impl(cheese_t *cheese, const cheese_style_t *style,
                                  f32 x1, f32 y1, f32 x2, f32 y2, f32 thickness,
                                  cheese_color_t color) {
  if (!cheese || !cheese->renderer || !cheese->renderer->draw_line) {
    cheese_log_error(
        "cheese_draw_line: Invalid renderer or missing draw callback");
    return;
  }

  f32 s = cheese_draw_scale(cheese);
  cheese_primitive_t primitive = {
      .kind = CHEESE_PRIMITIVE_LINE,
      .line = {.x1 = x1,
               .y1 = y1,
               .x2 = x2,
               .y2 = y2,
               .thickness = thickness,
               .color = color},
  };
  if (cheese_draw_filter_primitive(cheese, style, &primitive))
    return;

  cheese->renderer->draw_line(
      cheese->renderer->userdata, primitive.line.x1 * s, primitive.line.y1 * s,
      primitive.line.x2 * s, primitive.line.y2 * s,
      primitive.line.thickness * s, primitive.line.color);
}

//
//
//

/** @brief Shared fill body for the background and part fill helpers. */
static void cheese_draw_fill_impl(cheese_t *cheese, const cheese_style_t *style,
                                  f32 x, f32 y, f32 w, f32 h,
                                  cheese_color_t flat, u32 gradient_prop,
                                  u32 state, f32 alpha) {
  if (!cheese || !style) {
    cheese_log_error("cheese_draw_fill: Invalid parameters");
    return;
  }

  cheese_paint_t paint = {0};
  if (cheese->core_props.bg_paint)
    paint = cheese_style_prop_get_paint(style, cheese->core_props.bg_paint,
                                        (cheese_paint_t){0});

  cheese_color_t draw_flat = flat ? flat : style->bg_color;
  if (paint.kind == CHEESE_PAINT_SOLID)
    draw_flat = paint.solid;

  cheese_gradient_t g = {0};
  if (gradient_prop)
    g = cheese_style_prop_get_gradient(style, gradient_prop,
                                       (cheese_gradient_t){0});
  if (paint.kind == CHEESE_PAINT_GRADIENT)
    g = paint.gradient;

  b32 has_gradient =
      g.top_left || g.top_right || g.bottom_right || g.bottom_left;
  if (paint.kind == CHEESE_PAINT_GRADIENT)
    has_gradient = true;
  else if (paint.kind == CHEESE_PAINT_SOLID)
    has_gradient = false;

  cheese_color_t state_color = cheese_style_state_color(style, state);
  f32 tint = cheese_style_state_layer_alpha(cheese, style, state);
  if (has_gradient) {
    if (state_color) {
      g.top_left = state_color;
      g.top_right = state_color;
      g.bottom_right = state_color;
      g.bottom_left = state_color;
    } else if (tint > 0.0f && style->state_layer_color) {
      g.top_left =
          cheese_color_lerp(g.top_left, style->state_layer_color, tint);
      g.top_right =
          cheese_color_lerp(g.top_right, style->state_layer_color, tint);
      g.bottom_right =
          cheese_color_lerp(g.bottom_right, style->state_layer_color, tint);
      g.bottom_left =
          cheese_color_lerp(g.bottom_left, style->state_layer_color, tint);
    }
  } else if (paint.kind == CHEESE_PAINT_SOLID) {
    if (state_color)
      draw_flat = state_color;
    else if (tint > 0.0f && style->state_layer_color)
      draw_flat = cheese_color_lerp(draw_flat, style->state_layer_color, tint);
  }

  if (has_gradient) {
    g.top_left = cheese_draw_color_scale_alpha(g.top_left, alpha);
    g.top_right = cheese_draw_color_scale_alpha(g.top_right, alpha);
    g.bottom_right = cheese_draw_color_scale_alpha(g.bottom_right, alpha);
    g.bottom_left = cheese_draw_color_scale_alpha(g.bottom_left, alpha);
  }

  cheese_color_t flat_scaled = cheese_draw_color_scale_alpha(draw_flat, alpha);
  if (paint.kind == CHEESE_PAINT_CUSTOM && paint.custom) {
    cheese_paint_ctx_t ctx = {
        .x = x,
        .y = y,
        .w = w,
        .h = h,
        .radius = cheese_style_get_corner_radii(style),
        .flat = flat_scaled,
        .gradient = g,
        .style = style,
        .state = state,
        .alpha = alpha,
    };
    if (paint.custom(cheese, &ctx, paint.userdata))
      return;
  }

  if (!has_gradient)
    g = cheese_gradient_solid(flat_scaled);

  cheese_draw_rect_impl(cheese, style, cheese_style_get_corner_radii(style), x,
                        y, w, h, g);
}

//
//
//

/**
 * @brief Emit a batch of logical-space triangles through the renderer.
 * @details Copies @p vertices into the frame arena, offers the batch to the
 * inherited primitive filter, scales each vertex to device pixels, and forwards
 * the batch to the renderer's draw_triangles slot when present. Missing
 * renderer state, null vertices or zero count is a no-op.
 *
 * @param cheese The cheese context.
 * @param style The resolved style (for the primitive filter).
 * @param vertices The logical-space triangle vertices.
 * @param count The vertex count.
 */

static void cheese_draw_triangles_impl(cheese_t *cheese,
                                       const cheese_style_t *style,
                                       const cheese_vertex_t *vertices,
                                       u32 count) {
  if (!cheese || !cheese->renderer || !cheese->renderer->draw_triangles ||
      !vertices || count == 0 || !cheese->frame_arena)
    return;

  cheese_vertex_t *scaled =
      arena_alloc(cheese->frame_arena, cheese_vertex_t, count);
  for (u32 i = 0; i < count; i++)
    scaled[i] = vertices[i];

  cheese_primitive_t primitive = {
      .kind = CHEESE_PRIMITIVE_TRIANGLES,
      .triangles = {.vertices = scaled, .count = count},
  };

  if (cheese_draw_filter_primitive(cheese, style, &primitive))
    return;

  f32 s = cheese_draw_scale(cheese);
  for (u32 i = 0; i < count; i++) {
    scaled[i].x *= s;
    scaled[i].y *= s;
  }

  cheese->renderer->draw_triangles(cheese->renderer->userdata, scaled, count);
}

//
//
//

/**
 * @brief Flush a buffered border triangle batch to the renderer.
 * @details Forwards @p batch's queued vertices through the triangle draw path
 * and resets the batch count. An empty batch is a no-op.
 *
 * @param batch The border batch to flush.
 */

static void cheese_draw_border_flush(cheese_border_batch_t *batch) {
  if (batch->count == 0)
    return;
  cheese_draw_triangles_impl(batch->cheese, batch->style, batch->verts,
                             batch->count);
  batch->count = 0;
}

//
//
//

/** @brief Append one triangle, flushing first when the batch would overflow. */
static void cheese_draw_border_tri(cheese_border_batch_t *batch, f32 x0, f32 y0,
                                   f32 x1, f32 y1, f32 x2, f32 y2,
                                   cheese_color_t color) {
  if (batch->count + 3 > batch->capacity)
    cheese_draw_border_flush(batch);

  batch->verts[batch->count++] = (cheese_vertex_t){x0, y0, color};
  batch->verts[batch->count++] = (cheese_vertex_t){x1, y1, color};
  batch->verts[batch->count++] = (cheese_vertex_t){x2, y2, color};
}

//
//
//

/** @brief Append a quad (wound @c a-b-c-d) as two triangles. */
static void cheese_draw_border_quad(cheese_border_batch_t *batch, f32 ax,
                                    f32 ay, f32 bx, f32 by, f32 cx, f32 cy,
                                    f32 dx, f32 dy, cheese_color_t color) {
  cheese_draw_border_tri(batch, ax, ay, bx, by, cx, cy, color);
  cheese_draw_border_tri(batch, ax, ay, cx, cy, dx, dy, color);
}

//
//
//

/** @brief Append one run to @p runs, advancing the arc-length cursor @p s. */
static void cheese_border_push_run(cheese_border_run_t *runs, u32 *count,
                                   u32 cap, f32 ox0, f32 oy0, f32 ox1, f32 oy1,
                                   f32 ix0, f32 iy0, f32 ix1, f32 iy1, f32 *s,
                                   cheese_color_t color, u32 part) {
  if (*count >= cap)
    return;

  cheese_border_run_t *run = &runs[*count];
  run->outer_x0 = ox0;
  run->outer_y0 = oy0;
  run->outer_x1 = ox1;
  run->outer_y1 = oy1;
  run->inner_x0 = ix0;
  run->inner_y0 = iy0;
  run->inner_x1 = ix1;
  run->inner_y1 = iy1;
  run->s0 = *s;
  *s += hypotf(ox1 - ox0, oy1 - oy0);
  run->s1 = *s;
  run->color = color;
  run->part = part;
  (*count)++;
}

//
//
//

/** @brief Append one corner arc as chords, blending @p ca/@p cb at mid-angle.
 */
static void cheese_border_push_arc(cheese_border_run_t *runs, u32 *count,
                                   u32 cap, f32 cx, f32 cy, f32 ro, f32 a0,
                                   f32 a1, f32 isx, f32 isy, f32 iex, f32 iey,
                                   cheese_color_t ca, cheese_color_t cb, f32 *s,
                                   u32 part) {
  if (ro <= 0.0f)
    return;

  f32 dsx = isx - cx, dsy = isy - cy;
  f32 dex = iex - cx, dey = iey - cy;
  f32 ri0 = hypotf(dsx, dsy);
  f32 ri1 = hypotf(dex, dey);
  if (dsx * cosf(a0) + dsy * sinf(a0) < 0.0f)
    ri0 = -ri0;
  if (dex * cosf(a1) + dey * sinf(a1) < 0.0f)
    ri1 = -ri1;

  const u32 seg = 8;
  f32 pox = cx + ro * cosf(a0), poy = cy + ro * sinf(a0), pix = isx, piy = isy;
  for (u32 i = 0; i <= seg; i++) {
    f32 t = (f32)i / (f32)seg;
    f32 a = a0 + t * (a1 - a0);
    f32 ox = cx + ro * cosf(a);
    f32 oy = cy + ro * sinf(a);

    f32 ix, iy;
    if (i == 0) {
      ix = isx;
      iy = isy;
    } else if (i == seg) {
      ix = iex;
      iy = iey;
    } else {
      f32 ri = ri0 + t * (ri1 - ri0);
      ix = cx + ri * cosf(a);
      iy = cy + ri * sinf(a);
    }

    if (i > 0)
      cheese_border_push_run(runs, count, cap, pox, poy, ox, oy, pix, piy, ix,
                             iy, s, t <= 0.5f ? ca : cb, part);
    pox = ox;
    poy = oy;
    pix = ix;
    piy = iy;
  }
}

//
//
//

/** @brief Build @p ring's path into @p runs, returning the run count. */
static u32 cheese_border_build_runs(const cheese_border_ring_t *ring, f32 x,
                                    f32 y, f32 w, f32 h,
                                    cheese_border_run_t *runs, u32 cap) {
  if (w <= 0.0f || h <= 0.0f)
    return 0;

  u32 sides = ring->sides ? ring->sides : CHEESE_SIDE_ALL;

  // L, T, R, B widths, clamped so opposite sides never overrun the box.
  f32 wl = ring->width[0] > 0 ? ring->width[0] : 0.0f;
  f32 wt = ring->width[1] > 0 ? ring->width[1] : 0.0f;
  f32 wr = ring->width[2] > 0 ? ring->width[2] : 0.0f;
  f32 wb = ring->width[3] > 0 ? ring->width[3] : 0.0f;
  if (wl + wr > w && wl + wr > 0) {
    f32 s = w / (wl + wr);
    wl *= s;
    wr *= s;
  }
  if (wt + wb > h && wt + wb > 0) {
    f32 s = h / (wt + wb);
    wt *= s;
    wb *= s;
  }

  cheese_color_t cl = ring->color[0], ct = ring->color[1], cr = ring->color[2],
                 cb = ring->color[3];

  f32 top_left = ring->radius.top_left > 0 ? ring->radius.top_left : 0.0f;
  f32 top_right = ring->radius.top_right > 0 ? ring->radius.top_right : 0.0f;
  f32 bottom_right =
      ring->radius.bottom_right > 0 ? ring->radius.bottom_right : 0.0f;
  f32 bottom_left =
      ring->radius.bottom_left > 0 ? ring->radius.bottom_left : 0.0f;

  f32 sc = 1.0f;
  if (top_left + top_right > w && top_left + top_right > 0)
    sc = htils_min(sc, w / (top_left + top_right));
  if (bottom_left + bottom_right > w && bottom_left + bottom_right > 0)
    sc = htils_min(sc, w / (bottom_left + bottom_right));
  if (top_left + bottom_left > h && top_left + bottom_left > 0)
    sc = htils_min(sc, h / (top_left + bottom_left));
  if (top_right + bottom_right > h && top_right + bottom_right > 0)
    sc = htils_min(sc, h / (top_right + bottom_right));
  top_left *= sc;
  top_right *= sc;
  bottom_left *= sc;
  bottom_right *= sc;

  u32 n = 0;
  f32 s = 0.0f;

  if (sides & CHEESE_SIDE_TOP)
    cheese_border_push_run(runs, &n, cap, x + top_left, y, x + w - top_right, y,
                           x + top_left, y + wt, x + w - top_right, y + wt, &s,
                           ct, CHEESE_BORDER_PART_TOP);
  if (sides & (CHEESE_SIDE_TOP | CHEESE_SIDE_RIGHT))
    cheese_border_push_arc(runs, &n, cap, x + w - top_right, y + top_right,
                           top_right, -0.5f * (f32)M_PI, 0.0f,
                           x + w - top_right, y + wt, x + w - wr, y + top_right,
                           ring->corner_color[1] ? ring->corner_color[1] : ct,
                           ring->corner_color[1] ? ring->corner_color[1] : cr,
                           &s, CHEESE_BORDER_PART_TOP_RIGHT);
  if (sides & CHEESE_SIDE_RIGHT)
    cheese_border_push_run(runs, &n, cap, x + w, y + top_right, x + w,
                           y + h - bottom_right, x + w - wr, y + top_right,
                           x + w - wr, y + h - bottom_right, &s, cr,
                           CHEESE_BORDER_PART_RIGHT);
  if (sides & (CHEESE_SIDE_RIGHT | CHEESE_SIDE_BOTTOM))
    cheese_border_push_arc(runs, &n, cap, x + w - bottom_right,
                           y + h - bottom_right, bottom_right, 0.0f,
                           0.5f * (f32)M_PI, x + w - wr, y + h - bottom_right,
                           x + w - bottom_right, y + h - wb,
                           ring->corner_color[2] ? ring->corner_color[2] : cr,
                           ring->corner_color[2] ? ring->corner_color[2] : cb,
                           &s, CHEESE_BORDER_PART_BOTTOM_RIGHT);
  if (sides & CHEESE_SIDE_BOTTOM)
    cheese_border_push_run(runs, &n, cap, x + w - bottom_right, y + h,
                           x + bottom_left, y + h, x + w - bottom_right,
                           y + h - wb, x + bottom_left, y + h - wb, &s, cb,
                           CHEESE_BORDER_PART_BOTTOM);
  if (sides & (CHEESE_SIDE_BOTTOM | CHEESE_SIDE_LEFT))
    cheese_border_push_arc(
        runs, &n, cap, x + bottom_left, y + h - bottom_left, bottom_left,
        0.5f * (f32)M_PI, (f32)M_PI, x + bottom_left, y + h - wb, x + wl,
        y + h - bottom_left, ring->corner_color[3] ? ring->corner_color[3] : cb,
        ring->corner_color[3] ? ring->corner_color[3] : cl, &s,
        CHEESE_BORDER_PART_BOTTOM_LEFT);
  if (sides & CHEESE_SIDE_LEFT)
    cheese_border_push_run(runs, &n, cap, x, y + h - bottom_left, x,
                           y + top_left, x + wl, y + h - bottom_left, x + wl,
                           y + top_left, &s, cl, CHEESE_BORDER_PART_LEFT);
  if (sides & (CHEESE_SIDE_LEFT | CHEESE_SIDE_TOP))
    cheese_border_push_arc(runs, &n, cap, x + top_left, y + top_left, top_left,
                           (f32)M_PI, 1.5f * (f32)M_PI, x + wl, y + top_left,
                           x + top_left, y + wt,
                           ring->corner_color[0] ? ring->corner_color[0] : cl,
                           ring->corner_color[0] ? ring->corner_color[0] : ct,
                           &s, CHEESE_BORDER_PART_TOP_LEFT);

  return n;
}

//
//
//

/** @brief The style's custom border painter, or null when absent. */
static const cheese_border_painter_t *
cheese_draw_border_painter(cheese_t *cheese, const cheese_style_t *style) {
  cheese_prop_t value;
  if (!cheese->core_props.border_painter ||
      !cheese_style_prop_get(style, cheese->core_props.border_painter,
                             &value) ||
      value.kind != CHEESE_PROP_PTR || !value.ptr)
    return null;

  const cheese_border_painter_t *painter = value.ptr;
  return painter->draw ? painter : null;
}

//
//
//

/** @brief The outer edge length of @p run. */
static f32 cheese_border_outer_len(const cheese_border_run_t *run) {
  return hypotf(run->outer_x1 - run->outer_x0, run->outer_y1 - run->outer_y0);
}

//
//
//

/** @brief Sample the band midline of @p run at @p t along its length. */
static void cheese_border_mid_point(const cheese_border_run_t *run, f32 t,
                                    f32 from, f32 to, f32 *x, f32 *y,
                                    f32 *width, cheese_color_t *color) {
  f32 mid = (from + to) * 0.5f;
  f32 ox = f32_lerp(run->outer_x0, run->outer_x1, t);
  f32 oy = f32_lerp(run->outer_y0, run->outer_y1, t);
  f32 ix = f32_lerp(run->inner_x0, run->inner_x1, t);
  f32 iy = f32_lerp(run->inner_y0, run->inner_y1, t);

  *x = f32_lerp(ox, ix, mid);
  *y = f32_lerp(oy, iy, mid);
  *width = hypotf(ox - ix, oy - iy) * (to - from);
  *color = run->color;
}

//
//
//

/** @brief Emit the band @p from..@p to across the run's @p s0..@p s1 span. */
static void cheese_border_emit_span(cheese_border_batch_t *batch,
                                    const cheese_border_run_t *run, f32 s0,
                                    f32 s1, f32 from, f32 to) {
  f32 len = run->s1 - run->s0;
  if (len <= 0.0f)
    return;

  f32 ta = (s0 - run->s0) / len;
  f32 tb = (s1 - run->s0) / len;

  f32 oax = f32_lerp(run->outer_x0, run->outer_x1, ta);
  f32 oay = f32_lerp(run->outer_y0, run->outer_y1, ta);
  f32 obx = f32_lerp(run->outer_x0, run->outer_x1, tb);
  f32 oby = f32_lerp(run->outer_y0, run->outer_y1, tb);
  f32 iax = f32_lerp(run->inner_x0, run->inner_x1, ta);
  f32 iay = f32_lerp(run->inner_y0, run->inner_y1, ta);
  f32 ibx = f32_lerp(run->inner_x0, run->inner_x1, tb);
  f32 iby = f32_lerp(run->inner_y0, run->inner_y1, tb);

  f32 ax = f32_lerp(oax, iax, from);
  f32 ay = f32_lerp(oay, iay, from);
  f32 bx = f32_lerp(obx, ibx, from);
  f32 by = f32_lerp(oby, iby, from);
  f32 cx = f32_lerp(obx, ibx, to);
  f32 cy = f32_lerp(oby, iby, to);
  f32 dx = f32_lerp(oax, iax, to);
  f32 dy = f32_lerp(oay, iay, to);

  cheese_draw_border_quad(batch, ax, ay, bx, by, cx, cy, dx, dy, run->color);
}

//
//
//

/**
 * @brief Stroke ring runs with an explicit filter style.
 * @details Draws the band from @p from to @p to, solid or dashed per @p dash
 * and @p gap with @p phase, offering each emitted line to @p style's
 * `"draw/filter"` (or the ambient style when null).
 *
 * @param cheese The cheese context.
 * @param style The style whose filter applies, or null for ambient.
 * @param runs The border runs.
 * @param count Number of runs.
 * @param from,to Normalized band extents.
 * @param dash Dash length (0 = solid).
 * @param gap Gap length.
 * @param phase Dash phase.
 */
static void cheese_border_stroke_band_style(cheese_t *cheese,
                                            const cheese_style_t *style,
                                            const cheese_border_run_t *runs,
                                            u32 count, f32 from, f32 to,
                                            f32 dash, f32 gap, f32 phase) {
  if (!cheese || !cheese->renderer || !runs || count == 0)
    return;
  if (dash <= 0.0f && !cheese->renderer->draw_triangles)
    return;
  if (dash > 0.0f && !cheese->renderer->draw_line)
    return;

  if (from > to) {
    f32 t = from;
    from = to;
    to = t;
  }
  from = htils_max(0.0f, htils_min(1.0f, from));
  to = htils_max(0.0f, htils_min(1.0f, to));
  if (from == to)
    return;

  cheese_vertex_t verts[CHEESE_BORDER_BATCH_VERTS];
  cheese_border_batch_t batch = {
      .cheese = cheese,
      .style = style,
      .verts = verts,
      .count = 0,
      .capacity = CHEESE_BORDER_BATCH_VERTS,
  };

  if (dash <= 0.0f) {
    for (u32 i = 0; i < count; i++) {
      const cheese_border_run_t *run = &runs[i];
      if (run->s1 > run->s0)
        cheese_border_emit_span(&batch, run, run->s0, run->s1, from, to);
    }
    cheese_draw_border_flush(&batch);
    return;
  }

  f32 span = dash + (gap > 0.0f ? gap : 0.0f);
  if (span <= 0.0f)
    return;

  // A capsule's round caps reach half the stroke past each end, so inset a
  // dash's ends by that much: the ink then spans the dash exactly and the rest
  // of the cycle is a real gap. A dot shorter than its caps stays whole.
  f32 cap = 0.0f;
  for (u32 i = 0; i < count; i++) {
    if (runs[i].s1 > runs[i].s0) {
      cap = 0.5f *
            hypotf(runs[i].outer_x0 - runs[i].inner_x0,
                   runs[i].outer_y0 - runs[i].inner_y0) *
            (to - from);
      break;
    }
  }

  // The pattern restarts at every part and each part fits its own whole number
  // of cycles, so all four corners come out the same instead of taking
  // whatever phase the perimeter walk reached. Lengths are outer-edge ones,
  // the contour the eye reads.
  for (u32 i = 0; i < count;) {
    u32 j = i + 1;
    while (j < count && runs[j].part == runs[i].part)
      j++;

    f32 p0 = runs[i].s0;
    f32 p1 = runs[j - 1].s1;
    if (p1 <= p0) {
      i = j;
      continue;
    }

    f32 pcycles = roundf((p1 - p0) / span);
    if (pcycles < 1.0f)
      pcycles = 1.0f;
    f32 pcycle = (p1 - p0) / pcycles;
    // Scale the dash with the fitted cycle so the part keeps its dots instead
    // of squeezing the dash to nothing.
    f32 pdash = htils_min(dash, dash * (pcycle / span));
    f32 pstart = p0 + (pcycle - pdash) * 0.5f + phase;

    // One capsule per run a dash overlaps, so a dash that turns a corner
    // follows its chords instead of cutting a single chord across the whole
    // arc. The pieces' round caps overlap at a joint, so a translucent dash
    // colour would darken there.
    for (f32 start = pstart; start < p1; start += pcycle) {
      f32 a = htils_max(start, p0);
      f32 b = htils_min(start + pdash, p1);
      if (b - a < 0.05f)
        b = htils_min(a + 0.05f, p1);
      if (b <= a)
        continue;
      if (b - a > 2.0f * cap) {
        a += cap;
        b -= cap;
      }

      f32 acc = 0.0f;
      for (u32 k = 0; k < count; k++) {
        const cheese_border_run_t *run = &runs[k];
        f32 len = cheese_border_outer_len(run);
        if (len <= 0.0f)
          continue;
        f32 base = acc;
        acc += len;

        f32 sa = htils_max(a, base);
        f32 sb = htils_min(b, acc);
        if (sb <= sa)
          continue;

        f32 ax, ay, aw, bx, by, bw;
        cheese_color_t ca;
        cheese_border_mid_point(run, (sa - base) / len, from, to, &ax, &ay, &aw,
                                &ca);
        cheese_border_mid_point(run, (sb - base) / len, from, to, &bx, &by, &bw,
                                &ca);
        cheese_draw_line_impl(cheese, style, ax, ay, bx, by, (aw + bw) * 0.5f,
                              ca);
      }
    }

    i = j;
  }

  cheese_draw_border_flush(&batch);
}

//
//
//

/** @brief Stroke @p ring with the style's dash/gap/phase properties. */
static void cheese_draw_border_default(cheese_t *cheese,
                                       const cheese_style_t *style,
                                       const cheese_border_ring_t *ring, f32 x,
                                       f32 y, f32 w, f32 h) {
  f32 dash =
      cheese_style_prop_get_f32(style, cheese->core_props.border_dash, 0.0f);
  f32 gap =
      cheese_style_prop_get_f32(style, cheese->core_props.border_gap, dash);
  f32 phase = cheese_style_prop_get_f32(
      style, cheese->core_props.border_dash_offset, 0.0f);

  if (dash <= 0.0f && cheese->renderer &&
      cheese->renderer->effects.draw_rect_stroke &&
      ring->sides == (u32)CHEESE_SIDE_ALL && ring->width[0] > 0.0f &&
      ring->width[0] == ring->width[1] && ring->width[0] == ring->width[2] &&
      ring->width[0] == ring->width[3] && ring->color[0] == ring->color[1] &&
      ring->color[0] == ring->color[2] && ring->color[0] == ring->color[3] &&
      ring->corner_color[0] == 0 && ring->corner_color[1] == 0 &&
      ring->corner_color[2] == 0 && ring->corner_color[3] == 0) {
    f32 s = cheese_draw_scale(cheese);

    cheese->renderer->effects.draw_rect_stroke(
        cheese->renderer->userdata, x * s, y * s, w * s, h * s,
        cheese_draw_scale_corners(ring->radius, s), ring->width[0] * s,
        ring->color[0]);
    return;
  }

  u32 count = 0;
  const cheese_border_run_t *runs =
      cheese_border_runs(cheese, ring, x, y, w, h, &count);
  if (runs)
    cheese_border_stroke_band_style(cheese, style, runs, count, 0.0f, 1.0f,
                                    dash, gap, phase);
}

//
//
//

/**
 * @brief Decorate a text run using its measured width and line height.
 * @details Measures @p text at the font's active logical size and forwards
 * the geometry to @ref cheese_draw_text_decoration. A null style/font or an
 * empty run is a no-op.
 *
 * @param cheese The cheese context.
 * @param style The current resolved style.
 * @param x,y The run's pen position (baseline).
 * @param text The drawn string.
 * @param font The font the run was drawn with.
 * @param color The run's color.
 */
static void
cheese_draw_text_decorate(cheese_t *cheese, const cheese_style_t *style, f32 x,
                          f32 y, const string *text, cheese_font_t *font,
                          cheese_color_t color,
                          const cheese_text_style_snapshot_t *text_style) {
  if (!style || !font || !text || !text_style)
    return;

  f32 width = cheese_text_style_measure(cheese, text_style, font, text);
  f32 line_height = cheese_text_style_line_height(cheese, text_style, font);
  cheese_draw_text_decoration(cheese, style, x, y, width, line_height, color);
}

//
//
//

/**
 * @brief The style's per-glyph filter, or an empty filter when absent.
 * @details Reads the inherited `"text/glyph"` core property. @ref
 * cheese_draw_text installs it on the font around the renderer draw call, so
 * every backend's @ref cheese_font_shape_run emission passes through it.
 *
 * @param cheese The active frame.
 * @param style The resolved style, or null.
 *
 * @return The filter, or a null filter.
 */
static cheese_glyph_filter_t
cheese_draw_glyph_filter(cheese_t *cheese, const cheese_style_t *style) {
  cheese_prop_t value;
  if (!style || !cheese->core_props.text_glyph ||
      !cheese_style_prop_get(style, cheese->core_props.text_glyph, &value) ||
      value.kind != CHEESE_PROP_PTR)
    return (cheese_glyph_filter_t){0};

  return *(cheese_glyph_filter_t *)value.ptr;
}

//
//
//

/**
 * @brief Draw one already-laid-out text run through the renderer.
 * @details The caller owns direction and selection: this draws exactly the
 * bytes it is given as one run, with the pen at @p x, @p y. It applies the
 * current style's font size, `"text/weight"`, `"text/style"`, and
 * `"text/letter_spacing"` to @p font, installs the inherited `"text/glyph"`
 * filter, scales the pen and the size by the frame's content scale, draws the
 * run's underline/strikethrough through @ref cheese_draw_text_decorate, and
 * restores every mutated font field before returning. An SDF font or a frame
 * at scale 1 draws at the logical size directly; a raster font draws at the
 * device size and then restores the logical one. A missing renderer or
 * `draw_text` slot logs and returns. Selection is recorded by
 * @ref cheese_draw_text_ex, once per logical run, so a bidi or soft-wrapped
 * line drawn through several calls does not record it twice.
 *
 * @param cheese The cheese context.
 * @param x,y The run's pen position (baseline), in logical pixels.
 * @param text The bytes to draw.
 * @param font The font to draw with.
 * @param color The run's color.
 * @param scale The caller's glyph scale, multiplied by the content scale.
 *
 * @pre @p cheese has a renderer with a `draw_text` slot.
 */
static void
cheese_draw_text_run(cheese_t *cheese, f32 x, f32 y, const string *text,
                     cheese_font_t *font, cheese_color_t color, f32 scale,
                     const cheese_text_style_snapshot_t *text_style) {
  if (!cheese || !cheese->renderer || !cheese->renderer->draw_text) {
    cheese_log_error(
        "cheese_draw_text_run: Invalid renderer or missing draw callback");
    return;
  }

  f32 s = cheese_draw_scale(cheese);
  cheese_style_t *style = cheese_current_style(cheese);
  cheese_draw_font_state_t saved = {0};
  b32 has_font = font != null;
  if (has_font)
    cheese_draw_font_save(font, &saved);

  cheese_glyph_filter_t old_glyph_filter = {0};
  cheese_t *old_glyph_cheese = null;
  if (font) {
    old_glyph_filter = font->glyph_filter;
    old_glyph_cheese = font->glyph_filter_cheese;
    font->glyph_filter = cheese_draw_glyph_filter(cheese, style);
    font->glyph_filter_cheese = font->glyph_filter.fn ? cheese : null;
  }

  b32 applied =
      has_font && text_style && cheese_draw_font_apply(font, text_style, s);
  u32 logical_size = applied ? font->logical_size : 0;

  if (s == 1.0f || !font || !logical_size) {
    cheese->renderer->draw_text(cheese->renderer->userdata, x * s, y * s, text,
                                font, color, scale * s);
    cheese_draw_font_note_glyphs_added(cheese, font);
    cheese_draw_text_decorate(cheese, style, x, y, text, font, color,
                              text_style);
    if (has_font) {
      cheese_draw_font_restore(font, &saved);
      font->glyph_filter = old_glyph_filter;
      font->glyph_filter_cheese = old_glyph_cheese;
    }
    return;
  }

  if (font->sdf) {
    cheese->renderer->draw_text(cheese->renderer->userdata, x * s, y * s, text,
                                font, color, scale * s);
    cheese_draw_font_note_glyphs_added(cheese, font);
    cheese_draw_text_decorate(cheese, style, x, y, text, font, color,
                              text_style);
    cheese_draw_font_restore(font, &saved);
    font->glyph_filter = old_glyph_filter;
    font->glyph_filter_cheese = old_glyph_cheese;
    return;
  }

  cheese_font_set_size(font, (u32)((f32)logical_size * s + 0.5f));
  cheese->renderer->draw_text(cheese->renderer->userdata, x * s, y * s, text,
                              font, color, scale);
  cheese_draw_font_note_glyphs_added(cheese, font);
  cheese_font_set_size(font, logical_size);
  cheese_draw_text_decorate(cheese, style, x, y, text, font, color, text_style);

  if (has_font) {
    cheese_draw_font_restore(font, &saved);
    font->glyph_filter = old_glyph_filter;
    font->glyph_filter_cheese = old_glyph_cheese;
  }
}

//
//
//

void cheese_flush_draws(cheese_t *cheese) {
  if (!cheese || !cheese->renderer || !cheese->renderer->flush_draws) {
    cheese_log_error(
        "cheese_flush_draws: Invalid renderer or missing flush callback");
    return;
  }

  cheese->renderer->flush_draws(cheese->renderer->userdata);
}

void cheese_draw_rect(cheese_t *cheese, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_gradient_t colors) {
  cheese_draw_rect_impl(cheese, null, radius, x, y, w, h, colors);
}

void cheese_draw_rect_solid(cheese_t *cheese, cheese_corners_t radius, f32 x,
                            f32 y, f32 w, f32 h, cheese_color_t color) {
  cheese_draw_rect(cheese, radius, x, y, w, h, cheese_gradient_solid(color));
}

void cheese_draw_shadow(cheese_t *cheese, const cheese_style_t *style, f32 x,
                        f32 y, f32 w, f32 h, f32 alpha) {
  if (!cheese || !style || !cheese->renderer || alpha <= 0.0f)
    return;

  cheese_color_t color =
      cheese_style_prop_get_color(style, cheese->core_props.shadow_color, 0);
  if (((color >> 24) & 0xFF) == 0)
    return;

  f32 blur =
      cheese_style_prop_get_f32(style, cheese->core_props.shadow_blur, 0.0f);
  if (blur < 0.0f)
    blur = 0.0f;

  f32 spread =
      cheese_style_prop_get_f32(style, cheese->core_props.shadow_spread, 0.0f);
  if (spread < 0.0f)
    spread = 0.0f;

  f32 off_x = cheese_style_prop_get_f32(
      style, cheese->core_props.shadow_offset_x, 0.0f);
  f32 off_y = cheese_style_prop_get_f32(
      style, cheese->core_props.shadow_offset_y, 0.0f);

  b32 inset =
      cheese_style_prop_get_u32(style, cheese->core_props.shadow_inset, 0) != 0;
  cheese_corners_t corners = cheese_style_get_corner_radii(style);

  b32 clipped = false;
  if (inset &&
      (cheese->renderer->push_clip_rounded || cheese->renderer->push_clip) &&
      cheese->renderer->pop_clip) {
    cheese_push_clip_rounded(cheese, x, y, w, h, corners);
    clipped = true;
  }

  if (cheese->renderer->effects.draw_shadow) {
    f32 s = cheese_draw_scale(cheese);
    cheese->renderer->effects.draw_shadow(
        cheese->renderer->userdata, x * s, y * s, w * s, h * s,
        cheese_draw_scale_corners(corners, s),
        cheese_draw_color_scale_alpha(color, alpha), blur * s, spread * s,
        off_x * s, off_y * s,
        inset ? CHEESE_SHADOW_INSET : CHEESE_SHADOW_OUTER);
  } else {
    u32 layers = blur > 0.0f ? (u32)(blur + 0.5f) : 1;
    if (layers < 1)
      layers = 1;
    if (layers > 8)
      layers = 8;

    f32 layer_alpha = alpha / (f32)layers;
    cheese_color_t layer_color =
        cheese_draw_color_scale_alpha(color, layer_alpha);

    if (!inset)
      for (u32 i = 0; i < layers; i++) {
        f32 pad = spread + blur * (f32)(layers - i) / (f32)layers;
        cheese_corners_t radius = corners;

        if (radius.top_left < 0.0f)
          radius.top_left = 0.0f;
        if (radius.top_right < 0.0f)
          radius.top_right = 0.0f;
        if (radius.bottom_left < 0.0f)
          radius.bottom_left = 0.0f;
        if (radius.bottom_right < 0.0f)
          radius.bottom_right = 0.0f;

        radius.top_left += pad;
        radius.top_right += pad;
        radius.bottom_left += pad;
        radius.bottom_right += pad;

        cheese_draw_rect_impl(cheese, style, radius, x + off_x - pad,
                              y + off_y - pad, w + pad * 2.0f, h + pad * 2.0f,
                              cheese_gradient_solid(layer_color));
      }
    else {
      cheese_corners_t square = {0};
      for (u32 i = 0; i < layers; i++) {
        f32 fade = blur * (f32)(layers - i) / (f32)layers;
        f32 top = htils_max(spread + off_y + fade, 0.0f);
        f32 bottom = htils_max(spread - off_y + fade, 0.0f);
        f32 left = htils_max(spread + off_x + fade, 0.0f);
        f32 right = htils_max(spread - off_x + fade, 0.0f);

        if (top > h)
          top = h;
        if (bottom > h - top)
          bottom = h - top;
        f32 remain_h = h - top - bottom;
        if (left > w)
          left = w;
        if (right > w - left)
          right = w - left;

        if (top > 0.0f && w > 0.0f)
          cheese_draw_rect_impl(cheese, style, square, x, y, w, top,
                                cheese_gradient_solid(layer_color));
        if (bottom > 0.0f && w > 0.0f)
          cheese_draw_rect_impl(cheese, style, square, x, y + h - bottom, w,
                                bottom, cheese_gradient_solid(layer_color));
        if (left > 0.0f && remain_h > 0.0f)
          cheese_draw_rect_impl(cheese, style, square, x, y + top, left,
                                remain_h, cheese_gradient_solid(layer_color));
        if (right > 0.0f && remain_h > 0.0f)
          cheese_draw_rect_impl(cheese, style, square, x + w - right, y + top,
                                right, remain_h,
                                cheese_gradient_solid(layer_color));
      }
    }
  }

  if (clipped)
    cheese_pop_clip(cheese);
}

void cheese_draw_bg(cheese_t *cheese, const cheese_style_t *style, f32 x, f32 y,
                    f32 w, f32 h, cheese_color_t flat, u32 state, f32 alpha) {
  if (cheese && style && cheese->core_props.bg_blur) {
    f32 blur =
        cheese_style_prop_get_f32(style, cheese->core_props.bg_blur, 0.0f);
    if (blur > 0.0f && cheese->renderer &&
        cheese->renderer->effects.backdrop_blur) {
      f32 s = cheese_draw_scale(cheese);
      f32 bx, by, bw, bh;
      cheese_transform_aabb(cheese->transform, x, y, w, h, &bx, &by, &bw, &bh);
      cheese->renderer->effects.backdrop_blur(
          cheese->renderer->userdata, bx * s, by * s, bw * s, bh * s,
          cheese_draw_scale_corners(cheese_style_get_corner_radii(style), s),
          blur * s);
    }
  }

  b32 inset =
      cheese && style &&
      cheese_style_prop_get_u32(style, cheese->core_props.shadow_inset, 0) != 0;
  if (inset) {
    cheese_draw_fill_impl(cheese, style, x, y, w, h, flat,
                          cheese ? cheese->core_props.bg_gradient : 0, state,
                          alpha);
    cheese_draw_shadow(cheese, style, x, y, w, h, alpha);
  } else {
    cheese_draw_shadow(cheese, style, x, y, w, h, alpha);
    cheese_draw_fill_impl(cheese, style, x, y, w, h, flat,
                          cheese ? cheese->core_props.bg_gradient : 0, state,
                          alpha);
  }
}

void cheese_draw_fill(cheese_t *cheese, const cheese_style_t *style, f32 x,
                      f32 y, f32 w, f32 h, cheese_color_t flat,
                      u32 gradient_prop, u32 state, f32 alpha) {
  cheese_draw_fill_impl(cheese, style, x, y, w, h, flat, gradient_prop, state,
                        alpha);
}

u32 cheese_border_ring_resolve(cheese_t *cheese, const cheese_style_t *style,
                               cheese_border_ring_t *out) {
  if (!cheese || !style || !out)
    return 0;

  f32 def_w =
      cheese_style_prop_get_f32(style, cheese->core_props.border_width, -1.0f);
  cheese_color_t def_c =
      cheese_style_prop_get_color(style, cheese->core_props.border_color, 0);
  u32 sides =
      cheese_style_prop_get_u32(style, cheese->core_props.border_sides, 0);
  if (sides == 0)
    sides = CHEESE_SIDE_ALL;

  *out = (cheese_border_ring_t){0};
  out->radius = cheese_style_get_corner_radii(style);

  for (u32 i = 0; i < 4; i++) {
    out->width[i] = cheese_style_prop_get_f32(
        style, cheese->core_props.border_side_width[i], def_w);
    out->color[i] = cheese_style_prop_get_color(
        style, cheese->core_props.border_side_color[i], def_c);
    out->corner_color[i] = cheese_style_prop_get_color(
        style, cheese->core_props.border_corner_color[i], 0);

    if (out->width[i] <= 0.0f)
      sides &= ~(1u << i);
  }

  out->sides = sides;
  return sides;
}

const cheese_border_run_t *cheese_border_runs(cheese_t *cheese,
                                              const cheese_border_ring_t *ring,
                                              f32 x, f32 y, f32 w, f32 h,
                                              u32 *count) {
  if (count)
    *count = 0;
  if (!cheese || !ring || !count || !cheese->frame_arena)
    return null;

  cheese_border_run_t *runs = arena_alloc(
      cheese->frame_arena, cheese_border_run_t, CHEESE_BORDER_MAX_RUNS);
  u32 n =
      cheese_border_build_runs(ring, x, y, w, h, runs, CHEESE_BORDER_MAX_RUNS);
  if (n == 0)
    return null;

  *count = n;
  return runs;
}

void cheese_border_stroke(cheese_t *cheese, const cheese_border_run_t *runs,
                          u32 count, f32 dash, f32 gap, f32 phase) {
  cheese_border_stroke_band_style(cheese, null, runs, count, 0.0f, 1.0f, dash,
                                  gap, phase);
}

void cheese_border_stroke_band(cheese_t *cheese,
                               const cheese_border_run_t *runs, u32 count,
                               f32 from, f32 to, f32 dash, f32 gap, f32 phase) {
  cheese_border_stroke_band_style(cheese, null, runs, count, from, to, dash,
                                  gap, phase);
}

void cheese_draw_triangles(cheese_t *cheese, const cheese_vertex_t *vertices,
                           u32 count) {
  cheese_draw_triangles_impl(cheese, null, vertices, count);
}

void cheese_draw_border(cheese_t *cheese, const cheese_style_t *style, f32 x,
                        f32 y, f32 w, f32 h) {
  if (!cheese || !cheese->renderer || !style)
    return;

  cheese_border_ring_t ring;
  if (cheese_border_ring_resolve(cheese, style, &ring) == 0)
    return;

  const cheese_border_painter_t *painter =
      cheese_draw_border_painter(cheese, style);
  if (painter) {
    painter->draw(cheese, style, &ring, x, y, w, h, painter->userdata);
    return;
  }

  cheese_draw_border_default(cheese, style, &ring, x, y, w, h);
}

void cheese_draw_focus_ring(cheese_t *cheese, const cheese_style_t *style,
                            f32 x, f32 y, f32 w, f32 h) {
  if (!cheese || !style || !cheese->renderer)
    return;

  f32 width = cheese_style_prop_get_f32(
      style, cheese->core_props.focus_ring_width, -1.0f);
  cheese_color_t color = cheese_style_prop_get_color(
      style, cheese->core_props.focus_ring_color, 0);
  if (width <= 0.0f || color == 0)
    return;

  f32 off = cheese_style_prop_get_f32(
      style, cheese->core_props.focus_ring_offset, 0.0f);
  if (off < 0.0f)
    off = 0.0f;

  cheese_border_ring_t ring = {0};
  for (u32 i = 0; i < 4; i++) {
    ring.width[i] = width;
    ring.color[i] = color;
  }

  cheese_corners_t focus_radius = cheese_style_get_corner_radii(style);
  ring.radius = (cheese_corners_t){
      htils_max(0.0f, focus_radius.top_left + off),
      htils_max(0.0f, focus_radius.top_right + off),
      htils_max(0.0f, focus_radius.bottom_left + off),
      htils_max(0.0f, focus_radius.bottom_right + off),
  };

  ring.sides = CHEESE_SIDE_ALL;

  x -= off;
  y -= off;
  w += off * 2.0f;
  h += off * 2.0f;

  const cheese_border_painter_t *painter =
      cheese_draw_border_painter(cheese, style);
  if (painter) {
    painter->draw(cheese, style, &ring, x, y, w, h, painter->userdata);
    return;
  }

  cheese_draw_border_default(cheese, style, &ring, x, y, w, h);
}

void cheese_draw_line(cheese_t *cheese, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  cheese_draw_line_impl(cheese, null, x1, y1, x2, y2, thickness, color);
}

void cheese_draw_arc(cheese_t *cheese, f32 cx, f32 cy, f32 radius,
                     f32 start_angle, f32 end_angle, f32 thickness,
                     cheese_color_t color) {
  if (!cheese || !cheese->renderer || !cheese->renderer->draw_arc) {
    cheese_log_error(
        "cheese_draw_arc: Invalid renderer or missing draw callback");
    return;
  }

  f32 s = cheese_draw_scale(cheese);
  cheese_primitive_t primitive = {
      .kind = CHEESE_PRIMITIVE_ARC,
      .arc = {.cx = cx,
              .cy = cy,
              .radius = radius,
              .start_angle = start_angle,
              .end_angle = end_angle,
              .thickness = thickness,
              .color = color},
  };
  if (cheese_draw_filter_primitive(cheese, null, &primitive))
    return;

  cheese->renderer->draw_arc(cheese->renderer->userdata, primitive.arc.cx * s,
                             primitive.arc.cy * s, primitive.arc.radius * s,
                             primitive.arc.start_angle, primitive.arc.end_angle,
                             primitive.arc.thickness * s, primitive.arc.color);
}

void cheese_draw_text_decoration(cheese_t *cheese, const cheese_style_t *style,
                                 f32 x, f32 baseline_y, f32 width,
                                 f32 line_height, cheese_color_t color) {
  if (!cheese || !style || width <= 0.0f || line_height <= 0.0f)
    return;

  if (color == 0)
    color = style->text_color;

  u32 decoration = cheese_style_prop_get_u32(
      style, cheese->core_props.text_decoration, CHEESE_TEXT_DECORATION_NONE);
  if (decoration == CHEESE_TEXT_DECORATION_NONE)
    return;

  f32 thickness = line_height * 0.06f;
  if (thickness < 1.0f)
    thickness = 1.0f;

  if (decoration & CHEESE_TEXT_DECORATION_UNDERLINE) {
    f32 underline_y = baseline_y + line_height * 0.08f;
    if (underline_y < baseline_y + 1.0f)
      underline_y = baseline_y + 1.0f;
    cheese_draw_line_impl(cheese, style, x, underline_y, x + width, underline_y,
                          thickness, color);
  }

  if (decoration & CHEESE_TEXT_DECORATION_STRIKETHROUGH) {
    f32 strike_y = baseline_y - line_height * 0.3f;
    cheese_draw_line_impl(cheese, style, x, strike_y, x + width, strike_y,
                          thickness, color);
  }
}

void cheese_draw_text(cheese_t *cheese, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale) {
  cheese_text_direction_t direction = cheese_text_direction(
      cheese, cheese_current_style(cheese), CHEESE_TEXT_DIRECTION_AUTO);

  cheese_draw_text_ex(cheese, x, y, text, font, color, scale, direction);
}

void cheese_draw_text_ex(cheese_t *cheese, f32 x, f32 y, const string *text,
                         cheese_font_t *font, cheese_color_t color, f32 scale,
                         cheese_text_direction_t direction) {
  if (!cheese || !cheese->renderer || !cheese->renderer->draw_text) {
    cheese_log_error(
        "cheese_draw_text_ex: Invalid renderer or missing draw callback");
    return;
  }

  cheese_style_t *style = cheese_current_style(cheese);
  if (color == 0 && style)
    color = style->text_color;
  if (!font || !text) {
    cheese_draw_text_run(cheese, x, y, text, font, color, scale, null);
    return;
  }

  cheese_text_style_snapshot_t snapshot =
      cheese_text_style_snapshot(cheese, style, font, direction);
  b32 bidi = cheese_text_has_bidi((const cstr *)text->base, (u32)text->len);

  if (!bidi && snapshot.direction != CHEESE_TEXT_DIRECTION_RTL) {
    if (style && cheese_style_get_selectable(cheese, style))
      cheese_selection_record(cheese, text, font, x, y, null, direction,
                              &snapshot);

    cheese_draw_text_run(cheese, x, y, text, font, color, scale, &snapshot);
    return;
  }

  cheese_draw_font_state_t saved;
  cheese_draw_font_save(font, &saved);
  cheese_draw_font_apply(font, &snapshot, 1.0f);

  cheese_text_layout_t *layout =
      cheese_text_layout(cheese, font, (const cstr *)text->base, (u32)text->len,
                         0.0f, snapshot.direction);

  if (style && cheese_style_get_selectable(cheese, style))
    cheese_selection_record(cheese, text, font, x, y, layout, direction,
                            &snapshot);

  if (layout->line_count > 0) {
    f32 line_height = cheese_text_style_line_height(cheese, &snapshot, font);

    for (u32 li = 0; li < layout->line_count; li++) {
      const cheese_text_line_t *line = &layout->lines[li];
      f32 lx = x + cheese_text_line_x(layout, li);
      f32 ly = y + (f32)li * line_height;

      for (u32 i = 0; i < line->visual_count; i++) {
        const cheese_text_visual_t *visual =
            &layout->visuals[line->visual_start + i];
        string slice = {(u8 *)(text->base + visual->start),
                        visual->end - visual->start};

        font->direction = (visual->level & 1) ? CHEESE_TEXT_DIRECTION_RTL
                                              : CHEESE_TEXT_DIRECTION_LTR;
        cheese_draw_text_run(cheese, lx + visual->x, ly, &slice, font, color,
                             scale, &snapshot);
      }
    }
  }

  cheese_draw_font_restore(font, &saved);
}

f32 cheese_draw_label(cheese_t *cheese, const cheese_style_t *style, f32 x,
                      f32 y, const string *text, cheese_font_t *font,
                      cheese_color_t color) {
  return cheese_draw_label_geometry(cheese, style, x, y, text, font, color,
                                    null);
}

f32 cheese_draw_label_geometry(cheese_t *cheese, const cheese_style_t *style,
                               f32 x, f32 y, const string *text,
                               cheese_font_t *font, cheese_color_t color,
                               cheese_text_geometry_t *geometry) {
  if (geometry)
    *geometry = (cheese_text_geometry_t){0};
  if (!cheese || !style || !font)
    return 0.0f;

  cheese_text_style_snapshot_t snapshot = cheese_text_style_snapshot(
      cheese, style, font, CHEESE_TEXT_DIRECTION_AUTO);
  f32 line_height = cheese_text_style_line_height(cheese, &snapshot, font);
  f32 baseline_offset =
      cheese_text_style_baseline_offset(cheese, &snapshot, font);
  f32 width =
      text ? cheese_text_style_measure(cheese, &snapshot, font, text) : 0.0f;
  if (geometry) {
    *geometry = (cheese_text_geometry_t){
        .x = x,
        .top = y,
        .baseline = y + baseline_offset,
        .width = width,
        .line_height = line_height,
    };
  }
  if (!text || text->len == 0)
    return line_height;

  cheese_push_style(cheese, *style);
  cheese_draw_text(cheese, x, y + baseline_offset, text, font, color, 1.0f);
  cheese_pop_style(cheese);
  return line_height;
}

cheese_text_geometry_t
cheese_text_box_place(const cheese_t *cheese, const cheese_style_t *style,
                      f32 x, f32 y, f32 w, f32 h, const string *text,
                      cheese_font_t *font, cheese_alignment_t align_x,
                      cheese_alignment_t align_y) {
  cheese_text_geometry_t geometry = {0};
  if (!cheese || !style || !font)
    return geometry;

  cheese_text_style_snapshot_t snapshot = cheese_text_style_snapshot(
      cheese, style, font, CHEESE_TEXT_DIRECTION_AUTO);
  f32 line_height = cheese_text_style_line_height(cheese, &snapshot, font);
  f32 width =
      text ? cheese_text_style_measure(cheese, &snapshot, font, text) : 0.0f;
  cheese_text_direction_t direction =
      cheese_text_direction(cheese, style, CHEESE_TEXT_DIRECTION_AUTO);
  f32 text_x = cheese_text_align_x_dir(align_x, direction, x, w, width);
  f32 top = cheese_text_align_y(align_y, y, h, line_height);
  f32 baseline =
      top + cheese_text_style_baseline_offset(cheese, &snapshot, font);

  geometry = (cheese_text_geometry_t){
      .x = text_x,
      .top = top,
      .baseline = baseline,
      .width = width,
      .line_height = line_height,
  };
  return geometry;
}

cheese_text_geometry_t
cheese_draw_text_box(cheese_t *cheese, const cheese_style_t *style, f32 x,
                     f32 y, f32 w, f32 h, const string *text,
                     cheese_font_t *font, cheese_color_t color,
                     cheese_alignment_t align_x, cheese_alignment_t align_y) {
  if (!cheese || !style || !font || !text)
    return (cheese_text_geometry_t){0};

  cheese_text_geometry_t geometry = cheese_text_box_place(
      cheese, style, x, y, w, h, text, font, align_x, align_y);
  cheese_push_style(cheese, *style);
  cheese_draw_text(cheese, geometry.x, geometry.baseline, text, font, color,
                   1.0f);
  cheese_pop_style(cheese);
  return geometry;
}

cheese_texture_filter_t cheese_texture_filter_point(void) {
  return (cheese_texture_filter_t){0};
}

cheese_texture_filter_t cheese_texture_filter_linear(void) {
  return (cheese_texture_filter_t){
      .min_filter = CHEESE_TEXTURE_FILTER_LINEAR,
      .mag_filter = CHEESE_TEXTURE_FILTER_LINEAR,
  };
}

cheese_texture_filter_t cheese_texture_filter_trilinear(void) {
  return (cheese_texture_filter_t){
      .min_filter = CHEESE_TEXTURE_FILTER_LINEAR,
      .mag_filter = CHEESE_TEXTURE_FILTER_LINEAR,
      .mip_filter = CHEESE_TEXTURE_MIP_LINEAR,
  };
}

cheese_texture_t cheese_texture_upload(cheese_t *cheese, u32 width, u32 height,
                                       const u8 *rgba8,
                                       cheese_texture_filter_t filter) {
  cheese_texture_t texture = {0};
  if (!cheese || !cheese->renderer || !cheese->renderer->create_texture ||
      width == 0 || height == 0 || !rgba8)
    return texture;

  b32 mipmaps = filter.mip_filter != CHEESE_TEXTURE_MIP_NONE;
  i32 id = cheese->renderer->create_texture(cheese->renderer->userdata, width,
                                            height, CHEESE_TEXTURE_RGBA8, rgba8,
                                            mipmaps);
  if (id <= 0)
    return texture;

  texture.id = (u32)id;
  texture.width = width;
  texture.height = height;
  if (cheese->renderer->set_texture_filter)
    cheese->renderer->set_texture_filter(cheese->renderer->userdata, texture.id,
                                         filter);
  return texture;
}

void cheese_draw_texture(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                         cheese_texture_t texture, cheese_color_t color) {
  if (!cheese || !cheese->renderer || !cheese->renderer->draw_texture) {
    cheese_log_error(
        "cheese_draw_texture: Invalid renderer or missing draw callback");
    return;
  }
  if (!texture.id)
    return;

  f32 s = cheese_draw_scale(cheese);
  cheese_primitive_t primitive = {
      .kind = CHEESE_PRIMITIVE_TEXTURE,
      .texture =
          {.x = x, .y = y, .w = w, .h = h, .texture = texture, .color = color},
  };
  if (cheese_draw_filter_primitive(cheese, null, &primitive))
    return;

  cheese->renderer->draw_texture(
      cheese->renderer->userdata, primitive.texture.x * s,
      primitive.texture.y * s, primitive.texture.w * s, primitive.texture.h * s,
      primitive.texture.texture.id, primitive.texture.color);
}

void cheese_update_texture_region(cheese_t *cheese, cheese_texture_t texture,
                                  i32 x, i32 y, u32 w, u32 h, const void *data,
                                  u64 data_size) {
  if (!cheese || !cheese->renderer ||
      !cheese->renderer->update_texture_region) {
    cheese_log_error("cheese_update_texture_region: Invalid renderer or "
                     "missing update callback");
    return;
  }
  if (!texture.id || texture.width == 0 || texture.height == 0 || !data || !w ||
      !h || x < 0 || y < 0 || (u32)x > texture.width ||
      (u32)y > texture.height || w > texture.width - (u32)x ||
      h > texture.height - (u32)y || data_size < (u64)w * h * 4) {
    cheese_log_error("cheese_update_texture_region: Invalid texture or bounds");
    return;
  }

  cheese->renderer->update_texture_region(
      cheese->renderer->userdata, texture.id, x, y, w, h, data, data_size);
}

void cheese_texture_set_filter(cheese_t *cheese, cheese_texture_t texture,
                               cheese_texture_filter_t filter) {
  if (!cheese || !texture.id || !cheese->renderer ||
      !cheese->renderer->set_texture_filter)
    return;

  cheese->renderer->set_texture_filter(cheese->renderer->userdata, texture.id,
                                       filter);
}

void cheese_texture_destroy(cheese_t *cheese, cheese_texture_t texture) {
  if (!cheese || !texture.id || !cheese->renderer ||
      !cheese->renderer->delete_texture)
    return;

  cheese->renderer->delete_texture(cheese->renderer->userdata, texture.id);
}

void cheese_push_clip(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h) {
  if (!cheese || !cheese->renderer || !cheese->renderer->push_clip) {
    cheese_log_error(
        "cheese_push_clip: Invalid renderer or missing draw callback");
    return;
  }

  f32 s = cheese_draw_scale(cheese);
  cheese->renderer->push_clip(cheese->renderer->userdata, x * s, y * s, w * s,
                              h * s);
}

void cheese_push_clip_rounded(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                              cheese_corners_t radius) {
  if (!cheese || !cheese->renderer) {
    cheese_log_error("cheese_push_clip_rounded: Invalid renderer");
    return;
  }

  f32 s = cheese_draw_scale(cheese);
  if (cheese->renderer->push_clip_rounded) {
    cheese->renderer->push_clip_rounded(cheese->renderer->userdata, x * s,
                                        y * s, w * s, h * s,
                                        cheese_draw_scale_corners(radius, s));
    return;
  }

  if (cheese->renderer->push_clip) {
    cheese->renderer->push_clip(cheese->renderer->userdata, x * s, y * s, w * s,
                                h * s);
    return;
  }

  cheese_log_error("cheese_push_clip_rounded: renderer has no clip callback");
}

void cheese_pop_clip(cheese_t *cheese) {
  if (!cheese || !cheese->renderer || !cheese->renderer->pop_clip) {
    cheese_log_error(
        "cheese_pop_clip: Invalid renderer or missing draw callback");
    return;
  }

  cheese->renderer->pop_clip(cheese->renderer->userdata);
}
