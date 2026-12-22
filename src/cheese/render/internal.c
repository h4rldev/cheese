/***********************************/

#include <htils/basictypes.h>
#include <htils/darray.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/render/internal.h>

/***********************************/

b32 cheese_atlas_alloc(cheese_font_size_variant_t *variant, u32 w, u32 h,
                       cheese_rect_t *out) {
  if (!variant || !out || w == 0 || h == 0) {
    cheese_log_error("cheese_atlas_alloc: Invalid parameters");
    return false;
  }

  for (u64 i = 0; i < da_len(variant->free_rects); i++) {
    cheese_rect_t *fr = &variant->free_rects[i];
    if (fr->w < w || fr->h < h)
      continue;

    out->x = fr->x;
    out->y = fr->y;
    out->w = w;
    out->h = h;

    if (fr->w == w && fr->h == h)
      da_remove_at(variant->free_rects, i);
    else if (fr->w == w) {
      fr->y += (i32)h;
      fr->h -= h;
    } else if (fr->h == h) {
      fr->x += (i32)w;
      fr->w -= w;
    } else {
      u32 orig_h = fr->h;
      i32 orig_x = fr->x;
      i32 orig_y = fr->y;
      u32 orig_w = fr->w;
      cheese_rect_t right = {orig_x + (i32)w, orig_y, orig_w - w, orig_h};
      da_append(variant->arena, variant->free_rects, right);
      fr = &variant->free_rects[i];
      fr->x = orig_x;
      fr->w = w;
      fr->h = orig_h - h;
      fr->y = orig_y + (i32)h;
    }

    return true;
  }
  return false;
}

void cheese_atlas_free(cheese_font_size_variant_t *variant, i32 x, i32 y, u32 w,
                       u32 h) {
  if (!variant) {
    cheese_log_error("cheese_atlas_free: Missing variant");
    return;
  }

  for (u64 i = 0; i < da_len(variant->free_rects); i++) {
    cheese_rect_t *fr = &variant->free_rects[i];

    if (fr->y == y && fr->h == h && fr->x == x + (i32)w) {
      fr->x = x;
      fr->w += w;
      return;
    }

    if (fr->x == x && fr->w == w && fr->y == y + (i32)h) {
      fr->y = y;
      fr->h += h;
      return;
    }

    if (fr->y == y && fr->h == h && x == fr->x + (i32)fr->w) {
      fr->w += w;
      return;
    }

    if (fr->x == x && fr->w == w && y == fr->y + (i32)fr->h) {
      fr->h += h;
      return;
    }
  }

  cheese_rect_t temp = {x, y, w, h};
  da_append(variant->arena, variant->free_rects, temp);
}
