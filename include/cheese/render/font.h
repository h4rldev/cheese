#ifndef CHEESE_RENDER_FONT_H
#define CHEESE_RENDER_FONT_H

/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/render/internal.h>

/***********************************/

/**
 * @brief Initialise the shared font system (FreeType + HarfBuzz).
 * @details Idempotent; call before loading any font.
 *
 * @return True on success.
 */
b32 cheese_font_system_init(void);

//
//
//

/** @brief Tear down the shared font system. */
void cheese_font_system_destroy(void);

//
//
//

/**
 * @brief Load a font at a base pixel size.
 *
 * @param renderer The renderer the font's atlas is uploaded through.
 * @param arena The persistent arena the font lives in.
 * @param path The font file path.
 * @param font_size The base pixel size.
 *
 * @return The font, or null on failure.
 */
cheese_font_t *cheese_load_font(cheese_renderer_t *renderer, arena_t *arena,
                                const string *path, u32 font_size);

//
//
//

/**
 * @brief Add a face with style metadata.
 * @details Loads @p path as a new face, appends it after the existing faces,
 * and builds its variant at every pixel size the primary face already has (SDF
 * or raster, matching that variant). The shaping cache is cleared so runs
 * resolve against the new face. Use @ref cheese_font_add_fallback for a
 * coverage-only face with no particular style.
 *
 * @param font The font.
 * @param path The font file path.
 * @param weight The face's declared numeric weight (CSS 100..900 by
 * convention).
 * @param italic Whether the face is an italic/oblique design.
 *
 * @return True when the face was loaded and added.
 */
b32 cheese_font_add_face(cheese_font_t *font, const string *path, f32 weight,
                         b32 italic);

//
//
//

/**
 * @brief Select a face by requested style and set the pixel size.
 * @details Stores @p weight/@p italic as the font's requested style and
 * activates the nearest matching face (weight distance, with a large penalty
 * for an italic mismatch; ties go to the earlier face). The chosen face's
 * variant at @p pixel_size is built on demand in the font's mode (raster or
 * SDF). With no styled face added, the primary face wins, so plain loads draw
 * exactly as before. In raster mode a call already on the selected face and
 * size returns immediately.
 *
 * @param font The font.
 * @param pixel_size The logical pixel size.
 * @param weight The requested numeric weight (CSS 100..900 by convention).
 * @param italic The requested slant.
 */
void cheese_font_set_style(cheese_font_t *font, u32 pixel_size, f32 weight,
                           b32 italic);

//
//
//

/**
 * @brief Resolve and ensure the variant for a style without changing active
 * state.
 * @details Picks the nearest face for @p weight and @p italic and returns that
 * face's variant at @p pixel_size, building missing variants on demand. In SDF
 * mode the variant is the face's base-size atlas and @p out_scale receives
 * `pixel_size / base_size`; in raster mode it is the variant at @p pixel_size
 * and @p out_scale receives `1`. This helper does not change the font's active
 * style fields or shared variant metrics, so a caller can save and restore the
 * active state itself.
 *
 * @param font The font.
 * @param pixel_size The logical pixel size.
 * @param weight The requested numeric weight.
 * @param italic The requested slant.
 * @param out_variant Receives the resolved variant; may be null.
 * @param out_scale Receives the logical scale; may be null.
 *
 * @return True when a ready variant was resolved.
 */
b32 cheese_font_style_variant(cheese_font_t *font, u32 pixel_size, f32 weight,
                              b32 italic,
                              cheese_font_size_variant_t **out_variant,
                              f32 *out_scale);

//
//
//

/**
 * @brief Get the font's currently requested weight.
 * @details Save it before a temporary @ref cheese_font_set_style and pass it
 * back when restoring.
 *
 * @param font The font, or null.
 *
 * @return The requested weight, or `0` for a null font.
 */
f32 cheese_font_get_weight(const cheese_font_t *font);

//
//
//

/**
 * @brief Get the font's currently requested slant.
 * @details Save it before a temporary @ref cheese_font_set_style and pass it
 * back when restoring.
 *
 * @param font The font, or null.
 *
 * @return True when the requested style is italic.
 */
b32 cheese_font_is_italic(const cheese_font_t *font);

//
//
//

/**
 * @brief Add a fallback face for codepoints the loaded faces do not map.
 * @details Fallback is per codepoint, not per cluster: a codepoint the primary
 * face leaves as `.notdef` is taken from the first face in declaration order
 * whose cmap maps it. A variant of the new face is built at every existing
 * primary size, and the shaping cache is cleared so runs resolve again. Emoji
 * ZWJ sequences and other multi-codepoint clusters degrade, since the cluster
 * is shaped with the primary face only. This is @ref cheese_font_add_face with
 * weight 400 and no italic.
 *
 * @param font The font.
 * @param path The fallback font file path.
 *
 * @return True when the face was loaded and added.
 */
b32 cheese_font_add_fallback(cheese_font_t *font, const string *path);

//
//
//

/**
 * @brief Destroy a font and release its atlas.
 * @details Releases every atlas texture through the renderer stored when the
 * font was loaded, then destroys the HarfBuzz and FreeType handles and the
 * font's scratch arenas. A null font is a no-op.
 *
 * @param font The font to destroy.
 */
void cheese_font_destroy(cheese_font_t *font);

//
//
//

/**
 * @brief Set the font's active logical pixel size.
 * @details Keeps the currently requested weight and slant (equivalent to
 * @ref cheese_font_set_style with the font's current style). One base atlas
 * serves every size; this rescales how it is drawn.
 *
 * @param font The font.
 * @param pixel_size The new logical size.
 */
void cheese_font_set_size(cheese_font_t *font, u32 pixel_size);

//
//
//

/**
 * @brief Get the font's active logical pixel size.
 * @details An SDF font reports its logical size; a raster font reports its
 * active variant's pixel size. Before a variant is active it reports the base
 * size. Call it before a temporary @ref cheese_font_set_size so the previous
 * size can be restored.
 *
 * @param font The font, or null.
 *
 * @return The active logical pixel size, or `0` for a null font.
 */
u32 cheese_font_get_size(const cheese_font_t *font);

//
//
//

/**
 * @brief Measure the advance width of @c label at the font's active size.
 *
 * @param font The font.
 * @param label The text to measure.
 *
 * @return The width in pixels.
 */
f32 cheese_font_measure_text(const cheese_font_t *font, const string *label);

//
//
//

/**
 * @brief Query the active glyph atlas texture and its renderer mode.
 * @details Reports the active variant's uploaded atlas texture and whether
 * that atlas is signed-distance. Returns False when the font has no active
 * variant or its atlas is absent or dirty, so a caller can request a rebuild
 * before drawing.
 *
 * @param font The font, or null.
 * @param texture_id Receives the atlas texture id, or null.
 * @param sdf Receives whether the active atlas is SDF, or null.
 *
 * @return True when an active atlas is ready to sample.
 */
b32 cheese_font_active_atlas(const cheese_font_t *font, u32 *texture_id,
                             b32 *sdf);

//
//
//

/**
 * @brief Read the active font scale and variant metrics.
 * @details @c scale is `logical_size / base_size` for an SDF font and `1` for
 * a raster font. The metrics are the active variant's raw pixel values; for
 * SDF, multiply them by @c scale to get logical pixels.
 *
 * @param font The font, or null.
 * @param scale Receives the active scale, or null.
 * @param ascender Receives the variant ascender, or null.
 * @param descender Receives the variant descender, or null.
 * @param line_height Receives the variant natural line height, or null.
 *
 * @return True when an active variant supplied the metrics.
 */
b32 cheese_font_get_metrics(const cheese_font_t *font, f32 *scale,
                            i32 *ascender, i32 *descender, i32 *line_height);

//
//
//

/**
 * @brief Read the font's internal arena usage statistics.
 * @details Reports persistent, scratch and shaping-cache arena stats for debug
 * overlays. A null font or arena reports zero usage.
 *
 * @param font The font, or null.
 * @param persistent Receives the persistent font arena stats, or null.
 * @param scratch Receives the glyph-build scratch arena stats, or null.
 * @param shape Receives the shaping-cache arena stats, or null.
 */
void cheese_font_arena_stats(const cheese_font_t *font,
                             arena_stats_t *persistent, arena_stats_t *scratch,
                             arena_stats_t *shape);

//
//
//

/**
 * @brief Drop every memoized shape.
 * @details Frees the glyph runs and width tables the font cached for measuring
 * and drawing and returns their memory to the OS; the next measure or draw
 * re-shapes on demand. Call when text that was shaped will never be drawn
 * again, such as a text field whose content just changed, so a stream of
 * transient strings cannot accumulate dead entries until the cache's byte
 * budget is hit. The font and its glyph atlas are unchanged.
 *
 * @param font The font; a null font is a no-op.
 */
void cheese_font_shape_cache_clear(cheese_font_t *font);

//
//
//

/**
 * @brief Measure every cumulative prefix width of @c text in one shape pass.
 * @details Shapes @c text once and writes, for each byte boundary @c i in
 * `[0, len]`, the advance width of the first @c i bytes into @c out[i]. A
 * caller that needs many prefix widths (line wrapping, caret mapping) shapes
 * the run once instead of re-shaping each prefix. @c out must hold `text->len +
 * 1` floats. The widths are measured over the whole run, so a substring
 * `[start, end)` measures as `out[end] - out[start]`.
 *
 * @param font The font.
 * @param text The text to shape.
 * @param out Receives `text->len + 1` cumulative widths, in pixels.
 */
void cheese_font_prefix_widths(const cheese_font_t *font, const string *text,
                               f32 *out);

//
//
//

/**
 * @brief Measure direction-independent cumulative advances of @c text.
 * @details Writes, for each byte boundary @c i in `[0, len]`, the advance width
 * of the first @c i bytes into @c out[i]. Unlike @ref cheese_font_prefix_widths
 * the result is meaningful for a run shaped right-to-left as well: each glyph's
 * advance is accumulated at its cluster's byte offset, so a right-to-left glyph
 * order still yields a byte-ordered prefix. @c out must hold `text->len + 1`
 * floats. A caller that splits a paragraph into direction runs uses it to map
 * every run's width back onto the paragraph's byte offsets.
 *
 * @param font The font, whose current @c direction selects the shaping order.
 * @param text The text to shape.
 * @param out Receives `text->len + 1` cumulative widths, in pixels.
 */
void cheese_font_advance_prefix(cheese_font_t *font, const string *text,
                                f32 *out);

//
//
//

/**
 * @brief Shape @c text and emit one quad per glyph.
 * @details Runs HarfBuzz once and calls @c emit for each glyph with its
 * destination quad and atlas coordinates, then advances by the glyph positions.
 * This is the shared text path for renderer backends: a backend maps each quad
 * to its own textured draw and never links HarfBuzz. A no-op when the font has
 * no ready atlas, or when @c text is empty.
 *
 * @param font The font (its active variant and atlas are used).
 * @param text The UTF-8 text to shape.
 * @param x,y The pen origin (baseline, matching @ref cheese_draw_text).
 * @param scale An extra scale on top of the font's logical size.
 * @param color The tint applied to every glyph.
 * @param emit Called once per glyph, in order.
 * @param userdata Passed through to @c emit.
 */
void cheese_font_shape_run(cheese_font_t *font, const string *text, f32 x,
                           f32 y, f32 scale, cheese_color_t color,
                           cheese_glyph_emit_fn emit, void *userdata);

//
//
//

/**
 * @brief Ensures the glyphs of @p text exist in the font's active atlas.
 * @details Shapes @p text and loads every glyph it needs, so the atlas
 * insertion (and a backend's deferred texture upload) happens before the next
 * frame is drawn. Call it when text becomes known outside a frame, for
 * example an IME preedit from an input event, to avoid a one-frame delay on
 * newly seen glyphs.
 *
 * @param font The font to prepare glyphs in.
 * @param text The UTF-8 text whose glyphs are needed.
 * @param len Length of @p text in bytes.
 * @param content_scale The frame's drawable-px-per-logical-px ratio. A
 * non-SDF font rasterises a separate atlas per pixel size, so the glyphs are
 * loaded at the size @ref cheese_draw_text will use; `<= 0` means 1.
 *
 * @pre @p font has an active variant.
 */
void cheese_font_prepare_text(cheese_font_t *font, const cstr *text, u32 len,
                              f32 content_scale);

//
//
//

/**
 * @brief Rebuild every dirty variant's atlas.
 * @details Repacks and re-uploads each variant whose atlas was marked dirty.
 * Each variant is rebuilt transactionally: on failure its previous atlas,
 * glyph positions and UVs are restored.
 *
 * @param font The font.
 */
void cheese_font_rebuild_atlas(cheese_font_t *font);

#endif // !CHEESE_RENDER_FONT_H
