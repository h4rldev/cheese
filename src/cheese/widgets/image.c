/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/semantics.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <cheese/widgets/image.h>

/***********************************/

static u32 image_prop_fit;

/**
 * @brief Register the image's widget-owned properties once.
 *
 * @param cheese The cheese context.
 */

static void cheese_image_props(cheese_t *cheese) {
  if (image_prop_fit)
    return;

  image_prop_fit =
      cheese_style_prop_register(cheese, "image/fit", CHEESE_PROP_I32);
}

//
//
//

void cheese_image(cheese_t *cheese, const cstr *classes,
                  cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                  cheese_texture_t texture, cheese_fit_t fit,
                  cheese_color_t tint) {
  if (!cheese || !cheese->renderer)
    return;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_IMAGE, classes, null);

  cheese_image_props(cheese);

  i32 fit_prop = cheese_style_prop_get_i32(&style, image_prop_fit, -1);
  if (fit_prop >= CHEESE_FIT_STRETCH && fit_prop <= CHEESE_FIT_COVER)
    fit = (cheese_fit_t)fit_prop;

  cheese_corners_t radius = cheese_style_get_corner_radii(&style);
  b32 rounded = radius.top_left > 0.0f || radius.top_right > 0.0f ||
                radius.bottom_left > 0.0f || radius.bottom_right > 0.0f;

  cheese_semantics_emit(cheese, semantics, CHEESE_ROLE_IMAGE, semantics.name,
                        null, 0,
                        (cheese_rect_t){(i32)x, (i32)y, (u32)w, (u32)h});

  if (!texture.id || texture.width == 0 || texture.height == 0) {
    b32 clip = rounded && (cheese->renderer->push_clip != null ||
                           cheese->renderer->push_clip_rounded != null);
    if (clip) {
      if (cheese->renderer->push_clip_rounded)
        cheese_push_clip_rounded(cheese, x, y, w, h, radius);
      else
        cheese_push_clip(cheese, x, y, w, h);
    }

    if (style.bg_color) {
      f32 alpha = cheese_style_get_opacity(cheese, &style);
      cheese_draw_bg(cheese, &style, x, y, w, h, style.bg_color, 0, alpha);
    }

    if (clip)
      cheese_pop_clip(cheese);

    cheese_draw_border(cheese, &style, x, y, w, h);
    return;
  }

  f32 tw = (f32)texture.width;
  f32 th = (f32)texture.height;
  f32 dx = x, dy = y, dw = w, dh = h;
  b32 crop = false;

  if (fit == CHEESE_FIT_CONTAIN) {
    f32 scale = htils_min(w / tw, h / th);
    dw = tw * scale;
    dh = th * scale;
    dx = x + (w - dw) * 0.5f;
    dy = y + (h - dh) * 0.5f;
  } else if (fit == CHEESE_FIT_COVER) {
    f32 scale = htils_max(w / tw, h / th);
    dw = tw * scale;
    dh = th * scale;
    dx = x + (w - dw) * 0.5f;
    dy = y + (h - dh) * 0.5f;
    crop = true;
  }

  b32 clip = (crop || rounded) && (cheese->renderer->push_clip != null ||
                                   cheese->renderer->push_clip_rounded != null);
  if (clip) {
    if (rounded && cheese->renderer->push_clip_rounded)
      cheese_push_clip_rounded(cheese, x, y, w, h, radius);
    else
      cheese_push_clip(cheese, x, y, w, h);
  }

  cheese_draw_texture(cheese, dx, dy, dw, dh, texture.id,
                      tint ? tint : 0xFFFFFFFF);

  if (clip)
    cheese_pop_clip(cheese);

  cheese_draw_border(cheese, &style, x, y, w, h);
}

void cheese_image_auto(cheese_t *cheese, const cstr *classes,
                       cheese_semantics_t semantics, cheese_texture_t texture,
                       cheese_fit_t fit, cheese_color_t tint) {
  cheese_layout_t *layout = cheese_current_layout(cheese);

  f32 w = layout->width > 0.0f
              ? layout->width
              : (texture.width > 0 ? (f32)texture.width : 100.0f);
  f32 h =
      texture.width > 0 ? w * (f32)texture.height / (f32)texture.width : 100.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  cheese_image(cheese, classes, semantics, x, y, w, h, texture, fit, tint);
}

void cheese_image_set_fit(cheese_t *cheese, cheese_style_t *style,
                          cheese_fit_t fit) {
  if (!cheese || !style)
    return;

  if (fit < CHEESE_FIT_STRETCH || fit > CHEESE_FIT_COVER) {
    cheese_log_warning("cheese_image_set_fit: Invalid fit");
    return;
  }

  cheese_image_props(cheese);
  cheese_style_prop_set_i32(cheese, style, image_prop_fit, (i32)fit);
}
