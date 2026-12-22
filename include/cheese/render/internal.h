#ifndef CHEESE_RENDER_INTERNAL_H
#define CHEESE_RENDER_INTERNAL_H

/***********************************/

#include <ft2build.h>
#include FT_FREETYPE_H

#include <harfbuzz/hb.h>

#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

/***********************************/

/** @brief FreeType aliases used by the font implementation. */
typedef FT_Face ft_face_t;
typedef FT_Library ft_library_t;
typedef FT_Error ft_error_t;
typedef FT_GlyphSlot ft_glyph_slot_t;
typedef FT_Bitmap ft_bitmap_t;
typedef FT_UInt ft_uint_t;

//
//
//

/** @brief One rasterized glyph: atlas UVs and placement metrics. */
typedef struct {
  f32 u0, v0;
  f32 u1, v1;
  f32 advance;
  f32 bearing_x;
  f32 bearing_y;
  f32 width;
  f32 height;
} cheese_glyph_t;

//
//
//

/**
 * @brief A shaped glyph resolved to the face that supplies it.
 * @details The primary face normally supplies a glyph. A codepoint it does
 * not map (`.notdef`) may be supplied by a fallback face instead, in which
 * case @c face_index names that face and @c advance is its advance.
 */
typedef struct {
  u32 glyph_id;   /**< Glyph index within @c face_index. */
  u32 face_index; /**< 0 = primary face, else 1 + fallback position. */
  f32 advance;    /**< Horizontal advance in the face's own units. */
} cheese_glyph_override_t;

//
//
//

/** @brief A cached glyph plus its temporary bitmap before atlas packing. */
typedef struct {
  cheese_glyph_t glyph;
  u32 glyph_id;
  b32 is_notdef;

  u8 *temp_bitmap_data;
  i32 atlas_x, atlas_y;
} cheese_glyph_entry_t;

//
//
//

typedef struct {
  cheese_glyph_entry_t *entry;
  i32 atlas_x, atlas_y;
  f32 u0, v0, u1, v1;
} cheese_glyph_atlas_save_t;

//
//
//

/** @brief One size variant of a font: its atlas, glyphs and metrics. */
struct cheese_font_size_variant {
  u32 font_size;
  u32 face_index; /**< 0 = primary face, else 1 + declaration position. */
  cheese_glyph_entry_t **glyphs; // Dynamic array.
  hb_font_t *hb_font;            // Font at this scale
  b32 sdf;
  b32 atlas_dirty;
  b32 glyphs_added; /**< A glyph was inserted this frame; needs a redraw. */
  u32 atlas_texture_id;
  u32 atlas_width, atlas_height;

  cheese_rect_t *free_rects; // Dynamic array.
  arena_t *arena;

  i32 ascender, descender, line_height;
};

//
//
//

/**
 * @brief A memoized shaping of one text/variant/scale triple: cumulative
 * widths and the HarfBuzz glyph run.
 */
typedef struct {
  u64 hash; /**< FNV-1a of the shaped bytes plus the variant, scale, direction
               and resolved script. */
  u32 len;  /**< Shaped text length, in bytes. */
  cheese_font_size_variant_t *variant; /**< Variant the run was shaped with. */
  f32 scale;                           /**< font->scale at shape time. */
  u8 *bytes;   /**< Copy of the shaped text, for the collision check. */
  f32 *widths; /**< text->len + 1 cumulative byte-boundary widths. */
  hb_glyph_info_t *info;    /**< Shaped glyph info, glyph_count entries. */
  hb_glyph_position_t *pos; /**< Shaped glyph positions, glyph_count entries. */
  u32 glyph_count;          /**< Number of shaped glyphs in @c info / @c pos. */
  cheese_glyph_override_t
      *overrides; /**< Supplying face per glyph, glyph_count entries. */
} cheese_font_width_entry_t;

//
//
//

/**
 * @brief One loaded face of a font: its FreeType handle plus style metadata.
 * @details Index 0 is the primary face (the same handle as the font's
 * @c ft_face convenience alias); 1 and up are additional faces in declaration
 * order. @c weight is the declared numeric weight (CSS 100..900 by
 * convention) and @c italic the declared slant. Both are metadata only: they
 * tell @ref cheese_font_set_style which face matches a requested style.
 */
typedef struct {
  ft_face_t ft_face; /**< The face's FreeType handle. */
  f32 weight;        /**< Declared weight, 100..900 by convention. */
  b32 italic;        /**< The face is an italic/oblique design. */
} cheese_font_face_t;

//
//
//

/** @brief A loaded font: its face, metrics and size variants. */
struct cheese_font {
  ft_face_t ft_face;         /**< Convenience alias for faces[0].ft_face. */
  cheese_font_face_t *faces; /**< Dynamic array of faces; index 0 is primary. */
  f32 weight;                /**< Currently requested weight. */
  b32 italic;                /**< Currently requested slant. */

  arena_t *arena;
  arena_t *scratch;
  arena_t *shape_arena;
  cheese_renderer_t *renderer;

  cheese_font_width_entry_t *width_cache;
  u32 width_cache_count;
  u32 width_cache_next;
  u64 width_cache_bytes;

  u32 notdef_glyph_id;
  u32 default_size;

  b32 sdf;                   // renderer->sdf_text: one base SDF atlas, scaled
  u32 base_size;             // pixel size the SDF atlas is generated at
  u32 logical_size;          // last requested size
  f32 scale;                 // logical_size / base_size (1.0 in bitmap mode)
  f32 letter_spacing;        // extra device px after each cluster (emission)
  f32 metric_letter_spacing; // extra logical px after each cluster (measure)
  cheese_text_direction_t
      direction; /**< Direction @ref cheese_font_shape_run and @ref
                    cheese_font_measure_text shape the next run in;
                    left-to-right for every legacy path. */
  i32 base_ascender, base_descender, base_line_height;

  cheese_font_size_variant_t **variants;
  cheese_font_size_variant_t *active_variant;

  cheese_glyph_filter_t glyph_filter; /**< Per-run hook installed by
                                       @ref cheese_draw_text. */
  cheese_t *glyph_filter_cheese;      /**< Context passed to @ref
                                         glyph_filter. */
};

//
//
//

/**
 * @brief Allocate a region from the font atlas free-list.
 * @details Finds a free region that fits @c (w, h) and carves it out, splitting
 * the source into leftover strips. The caller owns the returned rect and must
 * return it via @ref cheese_atlas_free.
 *
 * @param variant The font size variant whose atlas is being allocated from.
 * @param w The requested width.
 * @param h The requested height.
 * @param out The rect to fill with the allocated position and size.
 *
 * @pre
 * - @c variant must be a valid font size variant with an initialized free-list.
 * - @c w and @c h must be greater than 0.
 * - @c out must be a valid pointer.
 *
 * @return True if a region was allocated, False if no free region fits.
 */
b32 cheese_atlas_alloc(cheese_font_size_variant_t *variant, u32 w, u32 h,
                       cheese_rect_t *out);

//
//
//

/**
 * @brief Return a region to the font atlas free-list.
 * @details Adds the freed @c (x, y, w, h) rect back to the free-list, merging
 * it with any immediately adjacent free rect to reduce fragmentation.
 *
 * @param variant The font size variant whose atlas is being returned to.
 * @param x The x position of the region.
 * @param y The y position of the region.
 * @param w The width of the region.
 * @param h The height of the region.
 *
 * @pre
 * - @c variant must be a valid font size variant with an initialized free-list.
 * - The region must have been previously allocated via @ref cheese_atlas_alloc.
 */
void cheese_atlas_free(cheese_font_size_variant_t *variant, i32 x, i32 y, u32 w,
                       u32 h);

#endif // !CHEESE_RENDER_INTERNAL_H
