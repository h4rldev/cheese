/***********************************/

#include <ft2build.h>

#include FT_MODULE_H
#include FT_FREETYPE_H

#include <harfbuzz/hb-ft.h>
#include <harfbuzz/hb.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/darray.h>
#include <htils/sort.h>
#include <htils/string.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/utf8.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/internal.h>

/***********************************/

#define CHEESE_SDF_BASE_SIZE 48
#define CHEESE_FONT_WIDTH_CACHE_SLOTS 128
#define CHEESE_FONT_WIDTH_CACHE_MAX_LEN 8192
#define CHEESE_FONT_WIDTH_CACHE_BUDGET (MiB(4))

static ft_library_t g_ft_library = null;
static b32 g_font_system_initialized = false;

static thread_local b32 g_atlas_rebuilding = false;

typedef struct {
  i32 x, y;
} skyline_node_t;

//
//
//

/**
 * @brief Sort comparator ordering glyph entries by glyph id.
 *
 * @param a First entry pointer.
 * @param b Second entry pointer.
 *
 * @return Negative, zero or positive per the usual comparator contract.
 */

static int compare_glyph_entry(const void *a, const void *b) {
  const cheese_glyph_entry_t *const *pa = a;
  const cheese_glyph_entry_t *const *pb = b;
  const cheese_glyph_entry_t *ga = *pa;
  const cheese_glyph_entry_t *gb = *pb;
  return (ga->glyph_id > gb->glyph_id) - (ga->glyph_id < gb->glyph_id);
}

//
//
//

/**
 * @brief Sort comparator ordering glyphs tallest first.
 *
 * @param a First entry pointer.
 * @param b Second entry pointer.
 *
 * @return Negative, zero or positive per the usual comparator contract.
 */

static int compare_glyph_height_desc(const void *a, const void *b) {
  const cheese_glyph_entry_t *ga = *(const cheese_glyph_entry_t **)a;
  const cheese_glyph_entry_t *gb = *(const cheese_glyph_entry_t **)b;

  if (ga->glyph.height > gb->glyph.height)
    return -1;
  if (ga->glyph.height < gb->glyph.height)
    return 1;
  return 0;
}

//
//
//

/**
 * @brief Find a cached glyph entry by glyph id in a size variant.
 * @details Binary-searches the sorted glyph array first, then falls back to a
 * linear scan when the entries are not ordered by id.
 *
 * @param variant The size variant to search.
 * @param id The glyph id.
 *
 * @return The matching entry, or null when absent.
 */

static cheese_glyph_entry_t *
cheese_variant_find_entry(cheese_font_size_variant_t *variant, u32 id) {
  u64 glyph_count = da_len(variant->glyphs);
  if (glyph_count == 0)
    return null;

  i64 lo = 0;
  i64 hi = (i64)glyph_count - 1;

  while (lo <= hi) {
    i64 mid = lo + (hi - lo) / 2;
    cheese_glyph_entry_t *mid_entry = variant->glyphs[mid];

    if (mid_entry->glyph_id == id)
      return mid_entry;

    if (mid_entry->glyph_id < id)
      lo = mid + 1;
    else
      hi = mid - 1;
  }

  for (u64 i = 0; i < glyph_count; ++i) {
    if (variant->glyphs[i]->glyph_id == id)
      return variant->glyphs[i];
  }

  return null;
}

//
//
//

/**
 * @brief Copy a glyph's temporary bitmap into the variant atlas.
 * @details Raster atlases store white RGB with the coverage in alpha; SDF
 * atlases store the single-channel distance field. A blank glyph is a no-op.
 *
 * @param variant The size variant owning the atlas.
 * @param renderer The renderer to upload through.
 * @param entry The glyph whose temporary bitmap is packed.
 *
 * @return True on success or for a blank glyph, false when the atlas cannot
 * allocate room.
 */

static b32 cheese_atlas_try_insert(cheese_font_size_variant_t *variant,
                                   cheese_renderer_t *renderer,
                                   cheese_glyph_entry_t *entry) {
  u32 gw = (u32)entry->glyph.width, gh = (u32)entry->glyph.height;
  if (gw == 0 || gh == 0 || !entry->temp_bitmap_data)
    return true;

  cheese_rect_t rect;
  if (!cheese_atlas_alloc(variant, gw, gh, &rect)) {
    cheese_log_error("cheese_atlas_try_insert: Failed to allocate rect");
    return false;
  }

  u64 bytes = variant->sdf ? (u64)gw * gh : (u64)gw * gh * 4;
  u8 *pixels = arena_alloc_zeroed(variant->arena, u8, bytes);

  if (variant->sdf)
    for (u32 i = 0; i < gw * gh; i++)
      pixels[i] = entry->temp_bitmap_data[i];
  else {
    for (u32 i = 0; i < gw * gh; i++) {
      pixels[i * 4] = 255;
      pixels[i * 4 + 1] = 255;
      pixels[i * 4 + 2] = 255;
      pixels[i * 4 + 3] = entry->temp_bitmap_data[i];
    }
  }

  renderer->update_texture_region(renderer->userdata, variant->atlas_texture_id,
                                  rect.x, rect.y, gw, gh, pixels, bytes);

  entry->atlas_x = rect.x;
  entry->atlas_y = rect.y;
  entry->glyph.u0 = (f32)rect.x / (f32)variant->atlas_width;
  entry->glyph.v0 = (f32)rect.y / (f32)variant->atlas_height;
  entry->glyph.u1 = (f32)(rect.x + (i32)gw) / (f32)variant->atlas_width;
  entry->glyph.v1 = (f32)(rect.y + (i32)gh) / (f32)variant->atlas_height;

  variant->glyphs_added = true;
  return true;
}

//
//
//

/**
 * @brief Point @p ft_face at @p variant's pixel size.
 * @details All variants of one face share its FreeType handle, whose pixel size
 * is a property of the handle, not of the variant. Both HarfBuzz's FreeType
 * backend (which reads advances at the handle's current size) and
 * @ref FT_Load_Glyph (which renders at that size) therefore need the handle
 * switched to the variant being used, or a run shaped for one size would be
 * drawn with another size's advances and bitmaps.
 *
 * @param variant The size variant about to be used.
 * @param ft_face The face's FreeType handle.
 *
 * @pre @p variant's size fits FreeType's pixel-size range.
 */
static void cheese_variant_activate(cheese_font_size_variant_t *variant,
                                    ft_face_t ft_face) {
  if (!variant || !ft_face || !ft_face->size)
    return;
  if (ft_face->size->metrics.y_ppem == variant->font_size)
    return;
  FT_Set_Pixel_Sizes(ft_face, 0, variant->font_size);
}

//
//
//

/**
 * @brief Load, rasterize and cache one glyph in a variant.
 * @details Raster variants use light hinting so the i-dot stays centred; SDF
 * variants render into a distance field instead. The cache stays sorted by
 * glyph id.
 *
 * @param variant The size variant to cache into.
 * @param ft_face The FreeType face supplying the glyph.
 * @param arena The persistent arena for the entry.
 * @param bitmap_arena The scratch arena holding the coverage bitmap.
 * @param id The glyph id.
 * @param is_notdef Whether this is the face's `.notdef` glyph.
 *
 * @return True when the glyph was loaded or already cached.
 */

static b32 cheese_variant_load_and_cache_glyph(
    cheese_font_size_variant_t *variant, ft_face_t ft_face, arena_t *arena,
    arena_t *bitmap_arena, u32 id, b32 is_notdef) {
  if (!id)
    return false;
  if (cheese_variant_find_entry(variant, id))
    return true;

  cheese_variant_activate(variant, ft_face);

  ft_error_t ft_error;
  // Light hinting leaves horizontal positions unquantized; the i-dot stays
  // centred over its stem instead of shifting a pixel left at raster sizes.
  u32 load_flags =
      variant->sdf ? FT_LOAD_DEFAULT : (FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT);
  if ((ft_error = FT_Load_Glyph(ft_face, id, load_flags)) != 0) {
    cheese_log_error("Failed to load glyph %u: %s", id,
                     FT_Error_String(ft_error));
    return false;
  }

  if (variant->sdf &&
      (ft_error = FT_Render_Glyph(ft_face->glyph, FT_RENDER_MODE_SDF)) != 0) {
    cheese_log_error("Failed to render SDF glyph %u: %s", id,
                     FT_Error_String(ft_error));
    return false;
  }

  ft_glyph_slot_t slot = ft_face->glyph;
  ft_bitmap_t *bitmap = &slot->bitmap;

  cheese_glyph_entry_t *entry =
      arena_alloc_zeroed(arena, cheese_glyph_entry_t, 1);
  entry->glyph_id = id;
  entry->is_notdef = is_notdef;
  entry->glyph.advance = (f32)slot->advance.x / 64.0f;
  entry->glyph.bearing_x = (f32)slot->bitmap_left;
  entry->glyph.bearing_y = (f32)slot->bitmap_top;
  if (bitmap->width > 0 && bitmap->rows > 0) {
    u32 width = bitmap->width;
    u32 rows = bitmap->rows;
    u32 pitch = bitmap->pitch;

    entry->glyph.width = (f32)width;
    entry->glyph.height = (f32)rows;
    entry->temp_bitmap_data = arena_alloc(bitmap_arena, u8, width * rows);

    u32 y = 0;
    for (y = 0; y < rows; y++) {
      u8 *src_row = bitmap->buffer + (y * pitch);
      u8 *dst_row = entry->temp_bitmap_data + (y * width);
      memcpy(dst_row, src_row, width);
    }
  }

  da_append(arena, variant->glyphs, entry);

  sort_unstable(variant->glyphs, da_len(variant->glyphs),
                sizeof(cheese_glyph_entry_t *), compare_glyph_entry);

  return true;
}

//
//
//

/**
 * @brief Find the lowest skyline position that fits a glyph.
 *
 * @param sl The skyline nodes.
 * @param sl_len Number of nodes.
 * @param pad Padding around the glyph.
 * @param w Atlas width.
 * @param h Atlas height.
 * @param gw Glyph width.
 * @param gh Glyph height.
 * @param best_x Out: the chosen x, or -1 when nothing fits.
 * @param best_y Out: the chosen y.
 */

static inline void get_best(skyline_node_t *sl, u32 sl_len, u32 pad, u32 w,
                            u32 h, i32 gw, i32 gh, i32 *best_x, i32 *best_y) {
  *best_y = INT32_MAX;
  *best_x = -1;

  for (u32 si = 0; si < sl_len; si++) {
    i32 cur_x = sl[si].x;
    if (cur_x + gw + (i32)pad > (i32)w)
      continue;

    i32 max_y = sl[si].y;
    for (u32 sj = si; sj < sl_len && sl[sj].x < cur_x + gw + (i32)pad; sj++)
      if (sl[sj].y > max_y)
        max_y = sl[sj].y;

    if (max_y + gh + (i32)pad <= (i32)h && max_y < *best_y) {
      *best_y = max_y;
      *best_x = cur_x;
    }
  }
}

//
//
//

/**
 * @brief Pack a variant's glyphs into an atlas bitmap with a skyline packer.
 * @details Sizes the atlas from the total glyph area, doubling a dimension
 * while it is too small, then writes the packed coverage and reports the final
 * skyline for incremental inserts.
 *
 * @param entries The glyph entries, tallest first.
 * @param count Number of entries.
 * @param sdf Whether the glyphs are distance fields (single channel).
 * @param min_dim The minimum atlas width/height, or 0.
 * @param out_width Out: the atlas width.
 * @param out_height Out: the atlas height.
 * @param out_pixels Out: the packed pixels, owned by @p arena.
 * @param arena The arena for the pixel buffer.
 * @param out_skyline Out: the resulting skyline nodes.
 * @param out_skyline_len Out: the number of skyline nodes.
 *
 * @return True when every glyph was placed.
 */

static b32 cheese_skyline_pack(cheese_glyph_entry_t **entries, u64 count,
                               b32 sdf, u32 min_dim, u32 *out_width,
                               u32 *out_height, u8 **out_pixels, arena_t *arena,
                               skyline_node_t *out_skyline,
                               u32 *out_skyline_len) {
  u64 total_area = 0;
  for (u64 i = 0; i < count; i++) {
    if (entries[i]->glyph.width > 0 && entries[i]->glyph.height > 0)
      total_area += (u64)entries[i]->glyph.width * entries[i]->glyph.height;
  }

  u32 width = min_dim ? min_dim : 64;
  u32 height = min_dim ? min_dim : 64;
  while ((u64)width * height < total_area * 2) {
    if (width == height)
      width *= 2;
    else
      height *= 2;
    if (width > 8192 || height > 8192)
      break;
  }

  u8 *pixels;
pack_again:
  pixels = arena_alloc_zeroed(arena, u8, width * height * (sdf ? 1u : 4u));
  skyline_node_t skyline[2048];
  u32 skyline_len = 1;
  skyline[0] = (skyline_node_t){0, 0};
  u32 padding = 2;

  sort_unstable(entries, count, sizeof(cheese_glyph_entry_t *),
                compare_glyph_height_desc);

  for (u64 i = 0; i < count; i++) {
    cheese_glyph_entry_t *entry = entries[i];
    if (entry->glyph_id == 48)
      cheese_log_debug("Packing M.");

    i32 gw = (i32)entry->glyph.width, gh = (i32)entry->glyph.height;
    if (gw <= 0 || gh <= 0 || !entry->temp_bitmap_data) {
      entry->atlas_x = -1;
      continue;
    }

    i32 best_x = -1, best_y = INT32_MAX;
    get_best(skyline, skyline_len, padding, width, height, gw, gh, &best_x,
             &best_y);

    while (best_x < 0 || best_y + gh + (i32)padding > (i32)height ||
           best_x + gw + (i32)padding > (i32)width) {
      u32 new_width = width, new_height = height * 2;
      if (new_height > 8192) {
        return false;
      }

      width = new_width;
      height = new_height;
      goto pack_again;
    }

    for (i32 y = 0; y < gh; y++)
      for (i32 x = 0; x < gw; x++) {
        u8 pixel = entry->temp_bitmap_data[y * gw + x];
        u32 at = (u32)(best_y + y) * width + (u32)(best_x + x);
        if (sdf)
          pixels[at] = pixel;
        else {
          pixels[at * 4] = pixels[at * 4 + 1] = pixels[at * 4 + 2] = 255;
          pixels[at * 4 + 3] = pixel;
        }
      }

    entry->atlas_x = best_x;
    entry->atlas_y = best_y;

    i32 shelf_y = best_y + gh + padding;
    i32 end_x = best_x + gw + padding;

    u32 new_len = 0;
    skyline_node_t rebuilt[2048];
    for (u32 j = 0; j < skyline_len; j++) {
      i32 x0 = skyline[j].x;
      i32 x1 = (j + 1 < skyline_len) ? skyline[j + 1].x : (i32)width;

      if (x1 <= best_x || x0 >= end_x) {
        rebuilt[new_len++] = skyline[j];
        continue;
      }

      if (x0 < best_x)
        rebuilt[new_len++] = (skyline_node_t){x0, skyline[j].y};

      rebuilt[new_len++] =
          (skyline_node_t){(x0 > best_x ? x0 : best_x), shelf_y};

      if (x1 > end_x)
        rebuilt[new_len++] = (skyline_node_t){end_x, skyline[j].y};
    }

    skyline_len = 0;
    for (u32 j = 0; j < new_len; j++) {
      if (skyline_len && skyline[skyline_len - 1].y == rebuilt[j].y)
        continue;
      skyline[skyline_len++] = rebuilt[j];
    }
  }

  *out_skyline_len = skyline_len;
  memcpy(out_skyline, skyline, sizeof(skyline_node_t) * skyline_len);

  *out_pixels = pixels;

  for (u64 k = 0; k < count; k++) {
    cheese_glyph_entry_t *entry = entries[k];
    if (entry->atlas_x >= 0) {
      f32 u0 = (f32)entry->atlas_x;
      f32 v0 = (f32)entry->atlas_y;
      f32 u1 = u0 + (f32)entry->glyph.width;
      f32 v1 = v0 + (f32)entry->glyph.height;

      entry->glyph.u0 = (u0) / (f32)width;
      entry->glyph.v0 = (v0) / (f32)height;
      entry->glyph.u1 = (u1) / (f32)width;
      entry->glyph.v1 = (v1) / (f32)height;
    }
  }

  *out_width = width;
  *out_height = height;
  return true;
}

//
//
//

/**
 * @brief Build and upload a variant's atlas from its cached glyphs.
 *
 * @param renderer The renderer receiving the atlas texture.
 * @param variant The size variant to build.
 * @param arena The arena for the packed pixels.
 *
 * @return True on success.
 */

static b32 cheese_build_atlas(cheese_renderer_t *renderer,
                              cheese_font_size_variant_t *variant,
                              arena_t *arena) {
  u64 count = da_len(variant->glyphs);
  u32 atlas_width, atlas_height;
  u8 *atlas_data;

  skyline_node_t skyline[2048];
  u32 skyline_len = 0;

  if (!cheese_skyline_pack(variant->glyphs, count, variant->sdf,
                           variant->sdf ? 1024 : 0, &atlas_width, &atlas_height,
                           &atlas_data, arena, skyline, &skyline_len)) {
    cheese_log_error("cheese_build_atlas: Failed to pack glyphs into skyline");
    return false;
  }

  sort_unstable(variant->glyphs, da_len(variant->glyphs),
                sizeof(cheese_glyph_entry_t *), compare_glyph_entry);

  i32 texture_id = renderer->create_texture(
      renderer->userdata, atlas_width, atlas_height,
      variant->sdf ? CHEESE_TEXTURE_R8 : CHEESE_TEXTURE_RGBA8, atlas_data,
      false);
  if (texture_id <= 0) {
    cheese_log_error("cheese_build_atlas: Failed to create font atlas texture "
                     "with size %ux%u",
                     atlas_width, atlas_height);
    return false;
  }

  if (renderer->set_texture_filter)
    renderer->set_texture_filter(renderer->userdata, (u32)texture_id,
                                 cheese_texture_filter_linear());

  variant->free_rects = null;
  da_new(variant->arena, variant->free_rects, 16);
  for (u32 i = 0; i < skyline_len; i++) {
    i32 x0 = skyline[i].x;
    i32 x1 = (i + 1 < skyline_len) ? skyline[i + 1].x : (i32)atlas_width;
    i32 y = skyline[i].y;
    if (y < (i32)atlas_height) {
      cheese_rect_t free = {x0, y, (u32)(x1 - x0), atlas_height - (u32)y};
      da_append(variant->arena, variant->free_rects, free);
    }
  }

  cheese_log_debug("cheese_build_atlas: Created font atlas texture with id %d",
                   texture_id);
  variant->atlas_texture_id = texture_id;
  variant->atlas_width = atlas_width;
  variant->atlas_height = atlas_height;

  cheese_log_debug(
      "cheese_built_atlas: Built font atlas of %dx%d with %lu glyphs",
      atlas_width, atlas_height, count);

  arena_clear(arena);
  return true;
}

//
//
//

/**
 * @brief Returns how many faces the font has, primary included.
 *
 * @param font The font.
 *
 * @return The face count (>= 1 once loaded), zero for a null font.
 */
static u32 cheese_font_face_count(const cheese_font_t *font) {
  return font ? (u32)da_len(font->faces) : 0;
}

//
//
//

/**
 * @brief Resolves a face index to its FreeType face.
 * @details Index 0 is the primary face; 1 and up are the faces in the order
 * they were added. An out-of-range index resolves to the primary face.
 *
 * @param font The font.
 * @param face_index The face to resolve.
 *
 * @return The FreeType face.
 */
static ft_face_t cheese_font_face(const cheese_font_t *font, u32 face_index) {
  if (face_index >= cheese_font_face_count(font))
    return font->ft_face;
  return font->faces[face_index].ft_face;
}

//
//
//

/**
 * @brief Picks the face nearest a requested style.
 * @details Compares declared weight distance and adds a large penalty for an
 * italic mismatch, so a normal request never takes an italic face over a
 * weight difference. Ties go to the earlier face.
 *
 * @param font The font.
 * @param weight The requested numeric weight.
 * @param italic The requested slant.
 *
 * @return The index of the best face.
 */
static u32 cheese_font_pick_face(const cheese_font_t *font, f32 weight,
                                 b32 italic) {
  u32 best = 0;
  f32 best_score = 0.0f;

  u32 count = cheese_font_face_count(font);
  for (u32 i = 0; i < count; i++) {
    f32 score = font->faces[i].weight > weight ? font->faces[i].weight - weight
                                               : weight - font->faces[i].weight;
    if (font->faces[i].italic != italic)
      score += 1000.0f;

    if (i == 0 || score < best_score) {
      best = i;
      best_score = score;
    }
  }

  return best;
}

//
//
//

/**
 * @brief Finds one face's variant at one pixel size.
 *
 * @param font The font.
 * @param face_index The face the variant belongs to.
 * @param font_size The variant's pixel size.
 *
 * @return The matching variant, or null when it has not been built.
 */
static cheese_font_size_variant_t *
cheese_font_variant_at(cheese_font_t *font, u32 face_index, u32 font_size) {
  for (u64 i = 0; i < da_len(font->variants); i++) {
    cheese_font_size_variant_t *variant = font->variants[i];
    if (variant->face_index == face_index && variant->font_size == font_size)
      return variant;
  }
  return null;
}

//
//
//

/**
 * @brief Decodes the UTF-8 codepoint that starts at a byte offset.
 * @details Returns 0 for an invalid lead byte or a truncated sequence, which
 * callers treat as "no fallback lookup".
 *
 * @param text The UTF-8 text.
 * @param offset The byte offset of the codepoint's first byte.
 *
 * @return The codepoint, or 0 when it cannot be decoded.
 */
static u32 cheese_font_codepoint_at(const string *text, u32 offset) {
  if (!text || offset >= text->len)
    return 0;

  const u8 *bytes = text->base;
  u8 lead = bytes[offset];
  if (lead < 0x80)
    return lead;

  u32 codepoint;
  u32 continuation;
  if ((lead & 0xE0) == 0xC0) {
    codepoint = lead & 0x1F;
    continuation = 1;
  } else if ((lead & 0xF0) == 0xE0) {
    codepoint = lead & 0x0F;
    continuation = 2;
  } else if ((lead & 0xF8) == 0xF0) {
    codepoint = lead & 0x07;
    continuation = 3;
  } else
    return 0;

  if (offset + continuation >= text->len)
    return 0;

  for (u32 i = 1; i <= continuation; i++)
    codepoint = (codepoint << 6) | (bytes[offset + i] & 0x3F);
  return codepoint;
}

//
//
//

/**
 * @brief Resolves one shaped glyph to the face that supplies it.
 * @details A glyph the active face maps resolves to that active face with its
 * shaped advance. A `.notdef` (glyph id 0) decodes the cluster's codepoint and
 * takes the first face in declaration order whose cmap maps it, with that
 * face's HarfBuzz advance. Fallback is style-blind: a styled run falls back to
 * whatever face covers the glyph, so declare styled coverage faces first when
 * that matters. When no face maps it the `.notdef` result is returned
 * unchanged.
 *
 * @param font The font; its faces are searched in declaration order.
 * @param text The shaped UTF-8 text.
 * @param info The glyph's shaped info.
 * @param pos The glyph's shaped position.
 *
 * @pre @p font has an active variant.
 *
 * @return The glyph id, face index and horizontal advance to use.
 */
static cheese_glyph_override_t
cheese_font_resolve_glyph(cheese_font_t *font, const string *text,
                          const hb_glyph_info_t *info,
                          const hb_glyph_position_t *pos) {
  u32 active_face = font->active_variant->face_index;
  cheese_glyph_override_t override = {
      .glyph_id = info->codepoint,
      .face_index = active_face,
      .advance = (f32)pos->x_advance / 64.0f,
  };

  u32 face_count = cheese_font_face_count(font);
  if (info->codepoint != 0 || face_count == 0)
    return override;

  u32 codepoint = cheese_font_codepoint_at(text, info->cluster);
  if (!codepoint)
    return override;

  for (u32 face_index = 0; face_index < face_count; face_index++) {
    u32 glyph_id =
        FT_Get_Char_Index(cheese_font_face(font, face_index), codepoint);
    if (!glyph_id)
      continue;

    cheese_font_size_variant_t *variant = cheese_font_variant_at(
        font, face_index, font->active_variant->font_size);
    if (!variant)
      continue;

    override.glyph_id = glyph_id;
    override.face_index = face_index;
    override.advance =
        (f32)hb_font_get_glyph_h_advance(variant->hb_font, glyph_id) / 64.0f;
    return override;
  }

  return override;
}

//
//
//

/**
 * @brief Builds and appends one variant of one face at one pixel size.
 * @details Rasterises the base glyphs into a fresh atlas. A primary-face
 * variant also becomes the active variant and, in SDF mode, the font's base
 * metrics.
 *
 * @param font The font.
 * @param face_index The face to build for; 0 is the primary face.
 * @param font_size The pixel size to rasterise at.
 * @param sdf Whether the atlas is signed-distance (one base size) or raster.
 *
 * @return The new variant, or null when its atlas could not be built.
 */
static cheese_font_size_variant_t *
cheese_font_variant_create(cheese_font_t *font, u32 face_index, u32 font_size,
                           b32 sdf) {
  ft_face_t face = cheese_font_face(font, face_index);

  cheese_font_size_variant_t *variant =
      arena_alloc_zeroed(font->arena, cheese_font_size_variant_t, 1);
  variant->font_size = font_size;
  variant->face_index = face_index;
  variant->arena = font->arena;
  variant->sdf = sdf;

  FT_Set_Pixel_Sizes(face, 0, font_size);
  variant->hb_font = hb_ft_font_create(face, NULL);
  variant->ascender = face->size->metrics.ascender >> 6;
  variant->descender = face->size->metrics.descender >> 6;
  variant->line_height = face->size->metrics.height >> 6;
  variant->atlas_dirty = true;

  da_new(font->arena, variant->glyphs, 64);
  da_new(font->arena, variant->free_rects, 16);

  arena_clear(font->scratch);

  u32 notdef = FT_Get_Char_Index(face, 0);
  cheese_variant_load_and_cache_glyph(variant, face, font->arena, font->scratch,
                                      notdef, true);

  if (!sdf)
    for (u32 codepoint = 32; codepoint <= 255; codepoint++) {
      u32 glyph_id = FT_Get_Char_Index(face, codepoint);
      if (glyph_id)
        cheese_variant_load_and_cache_glyph(variant, face, font->arena,
                                            font->scratch, glyph_id, false);
    }

  if (!cheese_build_atlas(font->renderer, variant, font->scratch)) {
    cheese_log_error("cheese_font_variant_create: Failed to build the atlas "
                     "of face %u at %upx",
                     face_index, font_size);
    return null;
  }
  variant->atlas_dirty = false;

  da_append(font->arena, font->variants, variant);
  hb_font_set_scale(variant->hb_font, font_size * 64, font_size * 64);

  if (face_index == 0) {
    font->active_variant = variant;

    if (sdf) {
      font->base_size = font_size;
      font->base_ascender = variant->ascender;
      font->base_descender = variant->descender;
      font->base_line_height = variant->line_height;
    }
  }

  cheese_log_debug("cheese_font_variant_create: Face %u at %upx with %llu "
                   "glyphs",
                   face_index, font_size, (u64)da_len(variant->glyphs));
  return variant;
}

//
//
//

/**
 * @brief Builds the SDF variant of every face at the base size.
 * @details The base size is the requested default size, never below
 * @ref CHEESE_SDF_BASE_SIZE. Each face's atlas is built once and scaled.
 *
 * @param font The font.
 */
static void cheese_font_build_sdf_variant(cheese_font_t *font) {
  u32 base = font->default_size > CHEESE_SDF_BASE_SIZE ? font->default_size
                                                       : CHEESE_SDF_BASE_SIZE;

  u32 face_count = cheese_font_face_count(font);
  for (u32 face_index = 0; face_index < face_count; face_index++)
    cheese_font_variant_create(font, face_index, base, true);
}

//
//
//

/**
 * @brief Returns one face's atlas entry for a glyph, loading it if needed.
 * @details Looks the glyph up in the face's variant at the active size, loads
 * and caches it from that face when missing, and inserts it into the face's
 * atlas. When the glyph is unavailable the face's `.notdef` entry is returned
 * instead.
 *
 * @param font The font.
 * @param face_index The face that should supply the glyph.
 * @param glyph_id The glyph index within that face.
 *
 * @pre @p font has an active variant.
 *
 * @return The entry, or null when the face has no variant or no `.notdef`.
 */
static cheese_glyph_entry_t *
cheese_font_entry_face(cheese_font_t *font, u32 face_index, u32 glyph_id) {
  cheese_font_size_variant_t *variant =
      cheese_font_variant_at(font, face_index, font->active_variant->font_size);
  if (!variant)
    return null;

  ft_face_t face = cheese_font_face(font, face_index);

  cheese_glyph_entry_t *entry = cheese_variant_find_entry(variant, glyph_id);
  if (entry)
    return entry;

  if (cheese_variant_load_and_cache_glyph(variant, face, font->arena,
                                          font->scratch, glyph_id, false)) {
    entry = cheese_variant_find_entry(variant, glyph_id);
    if (entry) {
      if (cheese_atlas_try_insert(variant, font->renderer, entry))
        return entry;
      variant->atlas_dirty = true;
      font->active_variant->atlas_dirty = true;
    }
  }

  u32 notdef = FT_Get_Char_Index(face, 0);
  if (notdef && glyph_id != notdef) {
    entry = cheese_variant_find_entry(variant, notdef);

    if (!entry && cheese_variant_load_and_cache_glyph(
                      variant, face, font->arena, font->scratch, notdef, true))
      entry = cheese_variant_find_entry(variant, notdef);

    if (entry)
      return entry;
  }

  return null;
}

//
//
//

/**
 * @brief Resolves the script of @p text from its first strong codepoint.
 * @details Walks the UTF-8 codepoints in order and returns the script of the
 * first one that is neither common, inherited nor unknown. Text made only of
 * those resolves to common script.
 *
 * @param text The UTF-8 text to inspect.
 *
 * @return The script as an @c hb_script_t tag, or 0 for common script.
 */
static u32 cheese_font_script_for(const string *text) {
  hb_unicode_funcs_t *funcs = hb_unicode_funcs_get_default();
  for (u32 i = 0; i < (u32)text->len;
       i = cheese_utf8_next((const cstr *)text->base, (u32)text->len, i)) {
    u32 codepoint = cheese_font_codepoint_at(text, i);
    hb_script_t script = hb_unicode_script(funcs, codepoint);
    if (script != HB_SCRIPT_COMMON && script != HB_SCRIPT_INHERITED &&
        script != HB_SCRIPT_UNKNOWN)
      return (u32)script;
  }
  return 0;
}

//
//
//

/**
 * @brief Resolves the script override the next run is shaped with.
 * @details A run shaped right-to-left resolves the script of its first strong
 * codepoint, so a joined script such as Arabic shapes with its own joins;
 * every other run keeps the legacy common-script path.
 *
 * @param font The font whose requested direction selects the path.
 * @param text The UTF-8 text to shape.
 *
 * @return The script as an @c hb_script_t tag, or 0 for the legacy path.
 */
static u32 cheese_font_shape_script(const cheese_font_t *font,
                                    const string *text) {
  if (font->direction != CHEESE_TEXT_DIRECTION_RTL)
    return 0;
  return cheese_font_script_for(text);
}

//
//
//

/**
 * @brief Shapes @p text into a fresh HarfBuzz buffer.
 * @details Shapes left-to-right with common script and English language,
 * the legacy path every measurement uses, unless the font requests
 * right-to-left shaping or a script override is given. The caller owns the
 * returned buffer and must destroy it.
 *
 * @param font The font to shape with.
 * @param text The UTF-8 text to shape.
 * @param script_override An @c hb_script_t tag to shape with, or 0 to use
 * common script.
 * @param out Receives the shaped buffer.
 *
 * @pre @p font has an active variant with a HarfBuzz font.
 */
static void cheese_font_shape_buffer(cheese_font_t *font, const string *text,
                                     u32 script_override, hb_buffer_t **out) {
  hb_buffer_t *buf = hb_buffer_create();
  hb_buffer_add_utf8(buf, (const cstr *)text->base, (int)text->len, 0, -1);
  b32 rtl = font->direction == CHEESE_TEXT_DIRECTION_RTL;
  hb_buffer_set_direction(buf, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
  hb_buffer_set_script(buf, script_override ? (hb_script_t)script_override
                                            : HB_SCRIPT_COMMON);
  hb_buffer_set_language(buf, hb_language_from_string("en", -1));
  cheese_font_size_variant_t *variant = font->active_variant;
  cheese_variant_activate(variant, cheese_font_face(font, variant->face_index));
  hb_shape(variant->hb_font, buf, NULL, 0);
  *out = buf;
}

//
//
//

/**
 * @brief Build cumulative byte widths from a shaped run.
 * @details Walks byte offsets and consumes the glyphs that end at each offset,
 * accumulating advances. One extra spacing is added per unique cluster.
 *
 * @param font The font the run was shaped with.
 * @param text The text to build the widths for.
 * @param info Shaped glyph info.
 * @param pos Shaped glyph positions.
 * @param overrides Glyph overrides for passed glyphs.
 * @param count Number of glyphs in @p info / @p pos.
 * @param len Length of the shaped text, in bytes.
 * @param out Receives @c len + 1 cumulative widths, or null to skip.
 * @param spacing Extra logical pixels added after each cluster.
 *
 * @return The total scaled width of the run.
 */
static f32 cheese_font_fill_widths(cheese_font_t *font, const string *text,
                                   const hb_glyph_info_t *info,
                                   const hb_glyph_position_t *pos,
                                   const cheese_glyph_override_t *overrides,
                                   u32 count, u32 len, f32 *out, f32 spacing) {
  f32 width = 0.0f;
  f32 extra = 0.0f;
  u32 g = 0;
  for (u32 i = 0; i <= len; i++) {
    while (g < count && info[g].cluster < i) {
      if (g == 0 || info[g].cluster != info[g - 1].cluster)
        extra += spacing;
      width += overrides
                   ? overrides[g].advance
                   : cheese_font_resolve_glyph(font, text, &info[g], &pos[g])
                         .advance;
      g++;
    }
    if (out)
      out[i] = width * font->scale + extra;
  }
  return width * font->scale + extra;
}

/**
 * @brief Emits one quad per glyph of a shaped run.
 * @details Advances a pen by each glyph's scaled advance and, for glyphs that
 * have coverage, calls @p emit with the glyph's screen-space quad.
 *
 * @param font The font the run was shaped with.
 * @param info Shaped glyph info.
 * @param pos Shaped glyph positions.
 * @param count Number of glyphs in @p info / @p pos.
 * @param x Pen origin x, in pixels.
 * @param y Pen origin y (baseline), in pixels.
 * @param scale Extra scale multiplied with @c font->scale.
 * @param color Color passed to every emitted quad.
 * @param emit Receiver for each quad.
 * @param userdata Opaque pointer forwarded to @p emit.
 */
static void cheese_font_emit_run(cheese_font_t *font, const string *text,
                                 const hb_glyph_info_t *info,
                                 const hb_glyph_position_t *pos,
                                 const cheese_glyph_override_t *overrides,
                                 u32 count, f32 x, f32 y, f32 scale,
                                 cheese_color_t color,
                                 cheese_glyph_emit_fn emit, void *userdata) {
  f32 cursor_x = x;
  f32 cursor_y = y;
  f32 s = scale * (font->scale > 0.0f ? font->scale : 1.0f);
  u32 active_face = font->active_variant->face_index;

  for (u32 i = 0; i < count; i++) {
    cheese_glyph_override_t override =
        overrides ? overrides[i]
                  : cheese_font_resolve_glyph(font, text, &info[i], &pos[i]);

    b32 cluster_end = i + 1 == count || info[i + 1].cluster != info[i].cluster;
    f32 x_advance = override.advance;
    f32 y_advance = (f32)pos[i].y_advance / 64.0f;
    f32 x_offset = override.face_index == active_face
                       ? (f32)pos[i].x_offset / 64.0f
                       : 0.0f;
    f32 y_offset = override.face_index == active_face
                       ? (f32)pos[i].y_offset / 64.0f
                       : 0.0f;

    cheese_glyph_entry_t *entry =
        cheese_font_entry_face(font, override.face_index, override.glyph_id);
    cheese_font_size_variant_t *variant = cheese_font_variant_at(
        font, override.face_index, font->active_variant->font_size);
    if (!entry || !variant || entry->glyph.width == 0 ||
        entry->glyph.height == 0) {
      cursor_x += x_advance * s;
      cursor_y += y_advance * s;
      if (cluster_end)
        cursor_x += font->letter_spacing;
      continue;
    }

    cheese_glyph_t *glyph = &entry->glyph;
    cheese_glyph_quad_t quad = {
        .x = cursor_x + (glyph->bearing_x + x_offset) * s,
        .y = cursor_y - (glyph->bearing_y + y_offset) * s,
        .w = glyph->width * s,
        .h = glyph->height * s,
        .u0 = glyph->u0,
        .v0 = glyph->v0,
        .u1 = glyph->u1,
        .v1 = glyph->v1,
        .texture_id = variant->atlas_texture_id,
        .color = color,
    };

    if (font->glyph_filter.fn)
      font->glyph_filter.fn(font->glyph_filter_cheese, &quad, i, count,
                            font->glyph_filter.userdata);

    emit(userdata, &quad);

    cursor_x += x_advance * s;
    cursor_y += y_advance * s;
    if (cluster_end)
      cursor_x += font->letter_spacing;
  }
}

/**
 * @brief Shapes @p text directly, without the cache.
 * @details Runs one HarfBuzz shape and fills @p out (when non-null) with
 * cumulative byte widths. Used for text too long to cache.
 *
 * @param font The font to shape with.
 * @param text The UTF-8 text to measure.
 * @param out Receives @c text->len + 1 cumulative widths, or null to skip.
 *
 * @pre @p font has an active variant.
 *
 * @return The total scaled width of @p text.
 */
static f32 cheese_font_shape_widths(cheese_font_t *font, const string *text,
                                    f32 *out) {
  u32 len = (u32)text->len;
  if (out)
    out[0] = 0.0f;
  if (len == 0)
    return 0.0f;

  hb_buffer_t *buf;
  u32 script = cheese_font_shape_script(font, text);
  cheese_font_shape_buffer(font, text, script, &buf);

  u32 count;
  hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buf, &count);
  hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(buf, &count);

  f32 width = cheese_font_fill_widths(font, text, info, pos, null, count, len,
                                      out, font->metric_letter_spacing);

  hb_buffer_destroy(buf);
  return width;
}

//
//
//

/**
 * @brief Returns the cached shape of @p text, shaping on a miss.
 * @details Memoizes both the cumulative widths and the HarfBuzz glyph run,
 * keyed by the exact text bytes plus the active variant and @c font->scale, so
 * repeated frames reuse one shape for measuring and for drawing. The returned
 * entry is owned by the font and stays valid until the cache's byte budget is
 * exceeded, at which point the whole cache is dropped and rebuilt on demand.
 *
 * @param font The font to shape with; the cache is updated in place.
 * @param text The UTF-8 text to shape.
 *
 * @pre @p font has an active variant.
 *
 * @return The cache entry, or null when @p text is too long or the cache is
 *         unavailable (the caller then shapes directly).
 */
static cheese_font_width_entry_t *cheese_font_run_cached(cheese_font_t *font,
                                                         const string *text) {
  if (!font->shape_arena || !font->width_cache)
    return null;

  u32 len = (u32)text->len;
  if (len > CHEESE_FONT_WIDTH_CACHE_MAX_LEN)
    return null;

  cheese_font_size_variant_t *variant = font->active_variant;
  f32 scale = font->scale;
  u32 script = cheese_font_shape_script(font, text);

  u64 hash = 14695981039346656037ull;
  for (u32 i = 0; i < len; i++) {
    hash ^= (u8)text->base[i];
    hash *= 1099511628211ull;
  }

  hash ^= (u64)(uintptr_t)variant;
  hash *= 1099511628211ull;
  hash ^= (u64)(i64)(scale * 100000.0f);
  hash *= 1099511628211ull;
  hash ^= (u64)font->direction;
  hash *= 1099511628211ull;
  hash ^= (u64)script;
  hash *= 1099511628211ull;

  for (u32 i = 0; i < font->width_cache_count; i++) {
    cheese_font_width_entry_t *e = &font->width_cache[i];
    if (e->hash != hash || e->len != len || e->variant != variant ||
        e->scale != scale)
      continue;
    if (len > 0 && memcmp(e->bytes, text->base, len) != 0)
      continue;
    return e;
  }

  hb_buffer_t *buf;
  cheese_font_shape_buffer(font, text, script, &buf);

  u32 count;
  hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buf, &count);
  hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(buf, &count);

  u64 need =
      (u64)(len + 1) * sizeof(f32) + (len > 0 ? len : 1) +
      (u64)count * (sizeof(hb_glyph_info_t) + sizeof(hb_glyph_position_t) +
                    sizeof(cheese_glyph_override_t));
  if (font->width_cache_bytes + need > CHEESE_FONT_WIDTH_CACHE_BUDGET)
    cheese_font_shape_cache_clear(font);

  cheese_font_width_entry_t *e;
  if (font->width_cache_count < CHEESE_FONT_WIDTH_CACHE_SLOTS) {
    e = &font->width_cache[font->width_cache_count++];
  } else {
    e = &font->width_cache[font->width_cache_next];
    font->width_cache_next =
        (font->width_cache_next + 1) % CHEESE_FONT_WIDTH_CACHE_SLOTS;
  }

  e->hash = hash;
  e->len = len;
  e->variant = variant;
  e->scale = scale;
  e->bytes = arena_alloc(font->shape_arena, u8, (len > 0 ? len : 1));
  if (len > 0)
    memcpy(e->bytes, text->base, len);
  e->widths = arena_alloc(font->shape_arena, f32, (len + 1));
  e->info =
      arena_alloc(font->shape_arena, hb_glyph_info_t, (count > 0 ? count : 1));
  e->pos = arena_alloc(font->shape_arena, hb_glyph_position_t,
                       (count > 0 ? count : 1));
  e->overrides = arena_alloc(font->shape_arena, cheese_glyph_override_t,
                             (count > 0 ? count : 1));
  e->glyph_count = count;
  font->width_cache_bytes += need;

  if (count > 0) {
    memcpy(e->info, info, (u64)count * sizeof(hb_glyph_info_t));
    memcpy(e->pos, pos, (u64)count * sizeof(hb_glyph_position_t));
    for (u32 i = 0; i < count; i++)
      e->overrides[i] =
          cheese_font_resolve_glyph(font, text, &info[i], &pos[i]);
  }

  cheese_font_fill_widths(font, text, info, pos, e->overrides, count, len,
                          e->widths, 0.0f);
  hb_buffer_destroy(buf);
  return e;
}

//
//
//

/**
 * @brief Count distinct clusters in a HarfBuzz glyph run.
 *
 * @param info The glyph infos.
 * @param count Number of glyphs.
 *
 * @return The number of distinct clusters.
 */

static u32 cheese_font_cluster_count(const hb_glyph_info_t *info, u32 count) {
  u32 clusters = 0;
  for (u32 i = 0; i < count; i++)
    if (i == 0 || info[i].cluster != info[i - 1].cluster)
      clusters++;
  return clusters;
}

//
//
//

/**
 * @brief Repacks and re-uploads one variant's atlas.
 * @details Transactional: on failure the variant keeps its previous texture,
 * dimensions, glyph positions and UVs.
 *
 * @param font The font the variant belongs to.
 * @param variant The variant to rebuild; skipped when not dirty.
 *
 * @pre The caller holds @c g_atlas_rebuilding.
 */
static void cheese_font_rebuild_variant(cheese_font_t *font,
                                        cheese_font_size_variant_t *variant) {
  if (!variant || !variant->atlas_dirty)
    return;

  u32 old_texture = variant->atlas_texture_id;
  u32 old_width = variant->atlas_width;
  u32 old_height = variant->atlas_height;
  u64 count = da_len(variant->glyphs);

  cheese_glyph_atlas_save_t *saved = arena_alloc(
      font->scratch, cheese_glyph_atlas_save_t, (count > 0 ? count : 1));
  for (u64 i = 0; i < count; i++) {
    cheese_glyph_entry_t *entry = variant->glyphs[i];
    saved[i] = (cheese_glyph_atlas_save_t){
        .entry = entry,
        .atlas_x = entry->atlas_x,
        .atlas_y = entry->atlas_y,
        .u0 = entry->glyph.u0,
        .v0 = entry->glyph.v0,
        .u1 = entry->glyph.u1,
        .v1 = entry->glyph.v1,
    };
  }

  if (!cheese_build_atlas(font->renderer, variant, font->scratch)) {
    for (u64 i = 0; i < count; i++) {
      cheese_glyph_atlas_save_t *save = &saved[i];
      save->entry->atlas_x = save->atlas_x;
      save->entry->atlas_y = save->atlas_y;
      save->entry->glyph.u0 = save->u0;
      save->entry->glyph.v0 = save->v0;
      save->entry->glyph.u1 = save->u1;
      save->entry->glyph.v1 = save->v1;
    }
    variant->atlas_texture_id = old_texture;
    variant->atlas_width = old_width;
    variant->atlas_height = old_height;
    arena_clear(font->scratch);
    variant->atlas_dirty = false;
    return;
  }

  if (old_texture > 0)
    font->renderer->delete_texture(font->renderer->userdata, old_texture);

  variant->atlas_dirty = false;
}

//
//
//

/**
 * @brief Build a direction-independent cumulative advance from a shaped run.
 * @details Adds each glyph's advance at its cluster's first byte and one
 * letter spacing per distinct cluster, then turns the per-cluster sums into a
 * running prefix in place, so `out[b] - out[a]` is the advance of the logical
 * byte range `[a,b)` whatever the run's shaping direction.
 *
 * @param font The font the run was shaped with; its metric letter spacing is
 * added.
 * @param text The shaped text.
 * @param info Shaped glyph info.
 * @param pos Shaped glyph positions.
 * @param overrides Glyph overrides for passed glyphs, or null to resolve.
 * @param count Number of glyphs in @p info / @p pos.
 * @param len Length of the shaped text, in bytes.
 * @param out Receives @c len + 1 cumulative advances.
 */
static void cheese_font_prefix_from_glyphs(
    cheese_font_t *font, const string *text, const hb_glyph_info_t *info,
    const hb_glyph_position_t *pos, const cheese_glyph_override_t *overrides,
    u32 count, u32 len, f32 *out) {
  for (u32 i = 0; i <= len; i++)
    out[i] = 0.0f;

  f32 spacing = font->metric_letter_spacing;
  for (u32 g = 0; g < count; g++) {
    f32 advance =
        overrides
            ? overrides[g].advance
            : cheese_font_resolve_glyph(font, text, &info[g], &pos[g]).advance;
    out[info[g].cluster] += advance * font->scale;
    if (g == 0 || info[g].cluster != info[g - 1].cluster)
      out[info[g].cluster] += spacing;
  }

  f32 running = 0.0f;
  for (u32 i = 0; i <= len; i++) {
    f32 delta = out[i];
    out[i] = running;
    running += delta;
  }
}

//
//
//

b32 cheese_font_system_init(void) {
  if (g_font_system_initialized)
    return true;

  ft_error_t error;
  ft_uint_t sdf_spread = 8;

  if ((error = FT_Init_FreeType(&g_ft_library)) != 0) {
    cheese_log_error("Failed to initialize FreeType: %s",
                     FT_Error_String(error));
    return false;
  }

  FT_Property_Set(g_ft_library, "sdf", "spread", &sdf_spread);

  g_font_system_initialized = true;
  cheese_log_debug("Font system initialized");
  return true;
}

void cheese_font_system_destroy(void) {
  if (!g_font_system_initialized)
    cheese_log_warning("Destroying font system when it wasn't initialized");

  FT_Done_FreeType(g_ft_library);
  g_font_system_initialized = false;
  g_ft_library = null;
  cheese_log_debug("Font system destroyed");
}

cheese_font_t *cheese_load_font(cheese_renderer_t *renderer, arena_t *arena,
                                const string *path, u32 font_size) {
  if (!g_font_system_initialized || !g_ft_library) {
    cheese_log_info("cheese_load_font: Font system not initialized before "
                    "loading font, starting it");
    cheese_font_system_init();
  }

  ft_face_t ft_face;
  cstr *path_cstr = string_to_cstr(path);
  ft_error_t error;

  cheese_log_debug("cheese_load_font: Loading font with path '%s'", path_cstr);

  cheese_log_debug("cheese_load_font: Creating font face");
  if ((error = FT_New_Face(g_ft_library, path_cstr, 0, &ft_face)) != 0) {
    cheese_log_error("cheese_load_font: Failed to load font: %s",
                     FT_Error_String(error));
    return null;
  }

  cheese_log_debug("cheese_load_font: Setting font size");
  if ((error = FT_Set_Pixel_Sizes(ft_face, 0, font_size)) != 0) {
    cheese_log_error("cheese_load_font: Failed to set font size: %s",
                     FT_Error_String(error));
    return null;
  }

  cheese_log_debug("cheese_load_font: Creating font");
  cheese_font_t *font = arena_alloc_zeroed(arena, cheese_font_t, 1);
  font->renderer = renderer;
  font->ft_face = ft_face;
  font->arena = arena;
  font->scratch = arena_new(GiB(1), MiB(1));
  font->shape_arena = arena_new(MiB(8), MiB(1));
  font->width_cache = arena_alloc_zeroed(arena, cheese_font_width_entry_t,
                                         CHEESE_FONT_WIDTH_CACHE_SLOTS);
  font->default_size = font_size;
  font->scale = 1.0f;
  font->direction = CHEESE_TEXT_DIRECTION_LTR;
  font->sdf = renderer ? renderer->sdf_text : false;

  da_new(arena, font->variants, 4);
  da_new(arena, font->faces, 4);
  da_append(arena, font->faces, ((cheese_font_face_t){ft_face, 400.0f, false}));
  font->weight = 400.0f;
  FT_Set_Pixel_Sizes(ft_face, 0, font_size);
  font->notdef_glyph_id = FT_Get_Char_Index(ft_face, 0);

  cheese_font_set_size(font, font_size);

  cheese_log_debug("cheese_load_font: Loaded font '%s' with size %u", path_cstr,
                   font_size);
  return font;
}

b32 cheese_font_add_face(cheese_font_t *font, const string *path, f32 weight,
                         b32 italic) {
  if (!font || !path || !g_ft_library)
    return false;

  cstr *path_cstr = string_to_cstr(path);
  ft_error_t error;
  ft_face_t face;
  if ((error = FT_New_Face(g_ft_library, path_cstr, 0, &face)) != 0) {
    cheese_log_error("cheese_font_add_face: Failed to load '%s': %s", path_cstr,
                     FT_Error_String(error));
    return false;
  }

  da_append(font->arena, font->faces,
            ((cheese_font_face_t){face, weight, italic}));
  u32 face_index = cheese_font_face_count(font) - 1;

  u64 count = da_len(font->variants);
  for (u64 i = 0; i < count; i++) {
    cheese_font_size_variant_t *primary = font->variants[i];
    if (primary->face_index != 0)
      continue;
    if (cheese_font_variant_at(font, face_index, primary->font_size))
      continue;
    cheese_font_variant_create(font, face_index, primary->font_size,
                               primary->sdf);
  }

  cheese_font_shape_cache_clear(font);
  cheese_log_debug("cheese_font_add_face: Added face %u from '%s'", face_index,
                   path_cstr);
  return true;
}

void cheese_font_set_style(cheese_font_t *font, u32 pixel_size, f32 weight,
                           b32 italic) {
  if (!font)
    return;

  font->weight = weight;
  font->italic = italic;

  u32 face_index = cheese_font_pick_face(font, weight, italic);

  if (font->sdf) {
    if (!font->active_variant)
      cheese_font_build_sdf_variant(font);
    if (!font->active_variant)
      return;

    cheese_font_size_variant_t *variant =
        cheese_font_variant_at(font, face_index, font->base_size);
    if (!variant)
      variant =
          cheese_font_variant_create(font, face_index, font->base_size, true);
    if (!variant)
      return;

    font->active_variant = variant;
    font->logical_size = pixel_size;
    font->scale = (f32)pixel_size / (f32)font->base_size;
    return;
  }

  font->scale = 1.0f;

  if (font->active_variant && font->active_variant->face_index == face_index &&
      font->active_variant->font_size == pixel_size)
    return; // Already on this face's variant.

  u32 face_count = cheese_font_face_count(font);
  for (u32 i = 0; i < face_count; i++)
    if (!cheese_font_variant_at(font, i, pixel_size))
      cheese_font_variant_create(font, i, pixel_size, false);

  cheese_font_size_variant_t *variant =
      cheese_font_variant_at(font, face_index, pixel_size);
  if (!variant)
    return;

  font->active_variant = variant;
  if (variant->atlas_dirty)
    cheese_font_rebuild_atlas(font);
}

b32 cheese_font_style_variant(cheese_font_t *font, u32 pixel_size, f32 weight,
                              b32 italic,
                              cheese_font_size_variant_t **out_variant,
                              f32 *out_scale) {
  if (!font || pixel_size == 0)
    return false;

  u32 face_index = cheese_font_pick_face(font, weight, italic);

  if (font->sdf) {
    if (!font->active_variant)
      cheese_font_build_sdf_variant(font);
    u32 base = font->base_size;
    if (!base)
      base = font->default_size > CHEESE_SDF_BASE_SIZE ? font->default_size
                                                       : CHEESE_SDF_BASE_SIZE;
    cheese_font_size_variant_t *variant =
        cheese_font_variant_at(font, face_index, base);
    if (!variant)
      variant = cheese_font_variant_create(font, face_index, base, true);
    if (!variant)
      return false;
    if (out_variant)
      *out_variant = variant;
    if (out_scale)
      *out_scale = (f32)pixel_size / (f32)base;
    return true;
  }

  u32 face_count = cheese_font_face_count(font);
  for (u32 i = 0; i < face_count; i++)
    if (!cheese_font_variant_at(font, i, pixel_size))
      cheese_font_variant_create(font, i, pixel_size, false);

  cheese_font_size_variant_t *variant =
      cheese_font_variant_at(font, face_index, pixel_size);
  if (!variant)
    return false;
  if (out_variant)
    *out_variant = variant;
  if (out_scale)
    *out_scale = 1.0f;
  return true;
}

f32 cheese_font_get_weight(const cheese_font_t *font) {
  return font ? font->weight : 0.0f;
}

b32 cheese_font_is_italic(const cheese_font_t *font) {
  return font ? font->italic : false;
}

b32 cheese_font_add_fallback(cheese_font_t *font, const string *path) {
  return cheese_font_add_face(font, path, 400.0f, false);
}

void cheese_font_destroy(cheese_font_t *font) {
  if (!font)
    return;

  cheese_renderer_t *renderer = font->renderer;
  for (u64 i = 0; i < da_len(font->variants); i++) {
    cheese_font_size_variant_t *var = font->variants[i];
    if (var->atlas_texture_id && renderer && renderer->delete_texture)
      renderer->delete_texture(renderer->userdata, var->atlas_texture_id);
    if (var->hb_font)
      hb_font_destroy(var->hb_font);
  }

  if (font->ft_face)
    FT_Done_Face(font->ft_face);

  for (u64 i = 1; i < da_len(font->faces); i++)
    if (font->faces[i].ft_face)
      FT_Done_Face(font->faces[i].ft_face);

  if (font->scratch)
    arena_free(font->scratch);

  if (font->shape_arena)
    arena_free(font->shape_arena);
}

void cheese_font_set_size(cheese_font_t *font, u32 pixel_size) {
  if (!font)
    return;

  cheese_font_set_style(font, pixel_size, font->weight, font->italic);
}

u32 cheese_font_get_size(const cheese_font_t *font) {
  if (!font)
    return 0;

  if (font->sdf)
    return font->logical_size ? font->logical_size : font->default_size;

  return font->active_variant ? font->active_variant->font_size
                              : font->default_size;
}

f32 cheese_font_measure_text(const cheese_font_t *font, const string *label) {
  if (!font || !font->active_variant || !label || label->len == 0)
    return 0.0f;

  cheese_font_width_entry_t *e =
      cheese_font_run_cached((cheese_font_t *)font, label);
  if (e)
    return e->widths[label->len] +
           font->metric_letter_spacing *
               (f32)cheese_font_cluster_count(e->info, e->glyph_count);

  return cheese_font_shape_widths((cheese_font_t *)font, label, null);
}

b32 cheese_font_active_atlas(const cheese_font_t *font, u32 *texture_id,
                             b32 *sdf) {
  if (texture_id)
    *texture_id = 0;
  if (sdf)
    *sdf = false;
  if (!font || !font->active_variant)
    return false;

  cheese_font_size_variant_t *variant = font->active_variant;
  if (texture_id)
    *texture_id = variant->atlas_texture_id;
  if (sdf)
    *sdf = variant->sdf;
  return variant->atlas_texture_id != 0 && !variant->atlas_dirty;
}

b32 cheese_font_get_metrics(const cheese_font_t *font, f32 *scale,
                            i32 *ascender, i32 *descender, i32 *line_height) {
  if (scale)
    *scale = 0.0f;
  if (ascender)
    *ascender = 0;
  if (descender)
    *descender = 0;
  if (line_height)
    *line_height = 0;
  if (!font)
    return false;

  if (scale)
    *scale = font->scale;
  if (!font->active_variant)
    return false;

  cheese_font_size_variant_t *variant = font->active_variant;
  if (ascender)
    *ascender = variant->ascender;
  if (descender)
    *descender = variant->descender;
  if (line_height)
    *line_height = variant->line_height;
  return true;
}

void cheese_font_arena_stats(const cheese_font_t *font,
                             arena_stats_t *persistent, arena_stats_t *scratch,
                             arena_stats_t *shape) {
  if (persistent)
    *persistent =
        font && font->arena ? arena_get_stats(font->arena) : (arena_stats_t){0};
  if (scratch)
    *scratch = font && font->scratch ? arena_get_stats(font->scratch)
                                     : (arena_stats_t){0};
  if (shape)
    *shape = font && font->shape_arena ? arena_get_stats(font->shape_arena)
                                       : (arena_stats_t){0};
}

void cheese_font_shape_cache_clear(cheese_font_t *font) {
  if (!font || !font->shape_arena)
    return;

  arena_clear(font->shape_arena);
  font->width_cache_count = 0;
  font->width_cache_next = 0;
  font->width_cache_bytes = 0;
}

void cheese_font_prefix_widths(const cheese_font_t *font, const string *text,
                               f32 *out) {
  if (!font || !font->active_variant || !text || !out)
    return;

  u32 len = (u32)text->len;
  out[0] = 0.0f;
  if (len == 0)
    return;

  cheese_font_width_entry_t *e =
      cheese_font_run_cached((cheese_font_t *)font, text);
  if (e) {
    if (font->metric_letter_spacing == 0.0f) {
      memcpy(out, e->widths, (len + 1) * sizeof(f32));
      return;
    }

    f32 extra = 0.0f;
    u32 g = 0;
    for (u32 i = 0; i <= len; i++) {
      while (g < e->glyph_count && e->info[g].cluster < i) {
        if (g == 0 || e->info[g].cluster != e->info[g - 1].cluster)
          extra += font->metric_letter_spacing;
        g++;
      }
      out[i] = e->widths[i] + extra;
    }
    return;
  }

  cheese_font_shape_widths((cheese_font_t *)font, text, out);
}

void cheese_font_advance_prefix(cheese_font_t *font, const string *text,
                                f32 *out) {
  if (!font || !font->active_variant || !text || !out)
    return;

  u32 len = (u32)text->len;
  out[0] = 0.0f;
  for (u32 i = 1; i <= len; i++)
    out[i] = 0.0f;
  if (len == 0)
    return;

  cheese_font_width_entry_t *e = cheese_font_run_cached(font, text);
  if (e) {
    cheese_font_prefix_from_glyphs(font, text, e->info, e->pos, e->overrides,
                                   e->glyph_count, len, out);
    return;
  }

  hb_buffer_t *buf;
  cheese_font_shape_buffer(font, text, cheese_font_shape_script(font, text),
                           &buf);

  u32 count;
  hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buf, &count);
  hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(buf, &count);

  cheese_font_prefix_from_glyphs(font, text, info, pos, null, count, len, out);
  hb_buffer_destroy(buf);
}

void cheese_font_shape_run(cheese_font_t *font, const string *text, f32 x,
                           f32 y, f32 scale, cheese_color_t color,
                           cheese_glyph_emit_fn emit, void *userdata) {
  if (!font || !font->active_variant || !text || text->len == 0 || !emit)
    return;

  cheese_font_size_variant_t *variant = font->active_variant;
  if (!variant->atlas_texture_id || variant->atlas_dirty)
    return;

  cheese_font_width_entry_t *e = cheese_font_run_cached(font, text);
  if (e) {
    cheese_font_emit_run(font, text, e->info, e->pos, e->overrides,
                         e->glyph_count, x, y, scale, color, emit, userdata);
    return;
  }

  hb_buffer_t *buf = null;
  cheese_font_shape_buffer(font, text, cheese_font_shape_script(font, text),
                           &buf);

  u32 glyph_count;
  hb_glyph_info_t *glyph_info = hb_buffer_get_glyph_infos(buf, &glyph_count);
  hb_glyph_position_t *glyph_pos =
      hb_buffer_get_glyph_positions(buf, &glyph_count);

  cheese_font_emit_run(font, text, glyph_info, glyph_pos, null, glyph_count, x,
                       y, scale, color, emit, userdata);

  hb_buffer_destroy(buf);
}

void cheese_font_prepare_text(cheese_font_t *font, const cstr *text, u32 len,
                              f32 content_scale) {
  if (!font || !font->active_variant || !text || len == 0)
    return;

  u32 logical = font->active_variant->font_size;
  u32 physical = logical;
  if (!font->sdf && content_scale > 1.0f)
    physical = (u32)((f32)logical * content_scale + 0.5f);

  if (physical != logical)
    cheese_font_set_size(font, physical);

  string run = {.base = (u8 *)text, .len = len};

  hb_buffer_t *buf = null;
  cheese_font_shape_buffer(font, &run, cheese_font_shape_script(font, &run),
                           &buf);

  u32 count = 0;
  hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buf, &count);
  hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(buf, &count);
  for (u32 i = 0; i < count; i++) {
    cheese_glyph_override_t override =
        cheese_font_resolve_glyph(font, &run, &info[i], &pos[i]);
    (void)cheese_font_entry_face(font, override.face_index, override.glyph_id);
  }

  hb_buffer_destroy(buf);

  if (physical != logical)
    cheese_font_set_size(font, logical);
}

void cheese_font_rebuild_atlas(cheese_font_t *font) {
  if (!font || !font->renderer || !font->scratch || g_atlas_rebuilding)
    return;

  g_atlas_rebuilding = true;
  for (u64 i = 0; i < da_len(font->variants); i++)
    cheese_font_rebuild_variant(font, font->variants[i]);
  g_atlas_rebuilding = false;
}
