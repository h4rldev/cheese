#ifndef CHEESE_RENDER_DRAW_H
#define CHEESE_RENDER_DRAW_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Submit the frame's queued draws to the renderer.
 *
 * @param cheese The cheese context.
 */
void cheese_flush_draws(cheese_t *cheese);

//
//
//

/**
 * @brief Draw a rounded rectangle, solid or gradient.
 * @details Four equal corner colors take the renderer's solid fast path;
 * differing corners take its gradient path. Use @ref cheese_gradient_solid for
 * a flat fill.
 *
 * @param cheese The cheese context.
 * @param radius Per-corner radius.
 * @param x,y,w,h The rect.
 * @param colors The four corner colors.
 */
void cheese_draw_rect(cheese_t *cheese, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_gradient_t colors);

//
//
//

/**
 * @brief Draw a rounded rectangle filled with one solid color.
 * @details Convenience over @ref cheese_draw_rect with all four corners set to
 * @p color. The call still goes through the draw filter as one rect primitive
 * and reaches the same renderer path, so hooks and backend fallbacks behave
 * identically. Use @ref cheese_draw_rect directly for gradients or per-corner
 * colors.
 *
 * @param cheese The cheese context.
 * @param radius Per-corner radius.
 * @param x,y,w,h The rect.
 * @param color The solid fill color.
 */
void cheese_draw_rect_solid(cheese_t *cheese, cheese_corners_t radius, f32 x,
                            f32 y, f32 w, f32 h, cheese_color_t color);

//
//
//

/**
 * @brief Draw a style's shadow as its own pass, without its fill.
 * @details Reads inherited `"shadow/color"`, `"shadow/blur"`,
 * `"shadow/spread"`, `"shadow/offset_x"`, `"shadow/offset_y"`, and
 * `"shadow/inset"`. An outer shadow (`"shadow/inset"` absent or `0`) is drawn
 * behind and outside the box; an inset shadow (`1`) is drawn after the fill,
 * inside the box and clipped to its rounded corners, fading inward from the
 * edges. When the renderer implements
 * @ref cheese_renderer_effects_t::draw_shadow the shadow is one backend pass,
 * with blur as a Gaussian width and spread growing the outer box or shrinking
 * the unshadowed inset hole. Without that slot the draw layer layers up to
 * eight rounded fills: outer layers expand outside the box, inset bands
 * thicken toward the edges, and a blur of 0 draws one hard shadow.
 *
 * @ref cheese_draw_bg calls this automatically in the right order. Call it
 * directly to compose multiple outer lights: apply one scoped style override
 * per light and call this for each before drawing the fill. For an inset call
 * the core pushes and pops the rounded box clip around the shadow when the
 * renderer supports clipping; otherwise the inset bands stay square.
 *
 * @param cheese The cheese context.
 * @param style The resolved style carrying the shadow properties.
 * @param x,y The box's top-left corner.
 * @param w,h The box's size.
 * @param alpha The frame's opacity multiplier.
 *
 * @pre @p cheese has a renderer.
 */
void cheese_draw_shadow(cheese_t *cheese, const cheese_style_t *style, f32 x,
                        f32 y, f32 w, f32 h, f32 alpha);

//
//
//

/**
 * @brief Fill a rect with a style's background, gradient-aware.
 * @details Draw color precedence: a non-zero @p flat overrides the style's
 * `bg_color`; `0` uses the resolved `bg_color` (which @ref
 * cheese_style_apply_state has already made state-aware for flat fills). Uses
 * the `"bg/gradient"` property (see @ref cheese_core_style_props_t) when
 * present, and applies @p state once to it: an explicit state color replaces
 * all four corners, otherwise `state_layer_color` is blended over each corner
 * at the alpha for @p state (see @ref cheese_style_state_layer_alpha),
 * including transparent corners. The inherited `"bg/paint"` property takes
 * precedence: a solid paint replaces the flat color and a gradient paint
 * replaces the corners (both state-resolved), and a custom paint callback
 * receives a @ref cheese_paint_ctx_t with ready-to-draw colors; returning False
 * from the callback falls back to the default flat/gradient fill. To draw an
 * explicit transparent background, use a `bg/paint` solid paint with color `0`
 * (or a transparent gradient paint) with @p state `0`. When the `"bg/blur"`
 * property is set (a pixel radius) and the renderer implements @c
 * effects.backdrop_blur, the backdrop behind the rect is blurred first, so the
 * fill composites over frosted glass. A renderer without that slot ignores it
 * and the fill alone is the fallback. The style's shadow is drawn through
 * @ref cheese_draw_shadow: an outer shadow before the fill, or an inset
 * shadow after the fill clipped to the rounded box when `"shadow/inset"` is
 * set.
 *
 * @param cheese The cheese context.
 * @param style The resolved style (read for its gradient and state layer).
 * @param x,y,w,h The rect.
 * @param flat The plain fill color, or `0` for the style's `bg_color`.
 * @param state The interaction-state bits, for the state transform.
 * @param alpha Multiply the resolved opacity by this.
 */
void cheese_draw_bg(cheese_t *cheese, const cheese_style_t *style, f32 x, f32 y,
                    f32 w, f32 h, cheese_color_t flat, u32 state, f32 alpha);

//
//
//

/**
 * @brief Fill a rect from a specific part's gradient property.
 * @details Like @ref cheese_draw_bg, but reads the gradient from
 * @p gradient_prop rather than the core `"bg/gradient"` and draws @p flat (or
 * the style's `bg_color` when @p flat is `0`) when that property is absent, so
 * a two-part widget's foreground (a progress fill, a slider fill, a selected
 * tab) never inherits the background gradient. Pass the widget's own
 * `"<widget>/<part>/gradient"` id, or `0` for a plain flat fill. Explicit state
 * colors replace all gradient corners or a solid paint; otherwise
 * `state_layer_color` is blended over each corner (or solid paint) at the alpha
 * for @p state, as in @ref cheese_draw_bg. The inherited `"bg/paint"` property
 * takes precedence over both: solid replaces @p flat, gradient replaces the
 * corners (explicitly, even when transparent), and custom receives a @ref
 * cheese_paint_ctx_t with ready-to-draw colors, falling back to the default
 * fill when the callback returns False.
 *
 * @param cheese The cheese context.
 * @param style The resolved style.
 * @param x,y,w,h The rect.
 * @param flat The fill color, or `0` for the style's `bg_color`.
 * @param gradient_prop The part's gradient property id, or `0`.
 * @param state The interaction-state bits, for the state transform.
 * @param alpha Multiply the resolved opacity by this.
 */
void cheese_draw_fill(cheese_t *cheese, const cheese_style_t *style, f32 x,
                      f32 y, f32 w, f32 h, cheese_color_t flat,
                      u32 gradient_prop, u32 state, f32 alpha);

//
//
//

/**
 * @brief Resolve a style's border properties into a ring.
 * @details Reads `"border/width"`, `"border/sides"`, and `"border/color"`, the
 * per-side overrides (`"border/{left,top,right,bottom}/{width,color}"`) and the
 * per-corner arc colors
 * (`"border/{top_left,top_right,bottom_right,bottom_left}/color"`); see @ref
 * cheese_core_style_props_t. The ring follows @ref
 * cheese_style_get_corner_radii, and a
 * side whose resolved width is <= 0 is removed from the mask. Use it to inspect
 * or hand-build a custom border (@ref cheese_border_runs,
 * @ref cheese_border_stroke); @ref cheese_draw_border does this internally.
 *
 * @param cheese The cheese context (for the core property ids).
 * @param style The resolved style.
 * @param out Filled with the resolved ring.
 *
 * @return The enabled @ref cheese_side_t mask, or `0` when nothing would draw.
 */
u32 cheese_border_ring_resolve(cheese_t *cheese, const cheese_style_t *style,
                               cheese_border_ring_t *out);

//
//
//

/**
 * @brief Build a ring's outlined path as a run array.
 * @details Converts @p ring into the chords (@ref cheese_border_run_t) that
 * trace its outer/inner band, in logical coordinates and in perimeter order
 * (top, top-right arc, right, ...). Each side and each corner carries its own
 * @c part id, so a dash pattern restarts at every side/corner boundary. The
 * array is allocated from @c cheese's frame arena, so it lives for the rest of
 * the frame; a full rounded ring is at most 40 runs. Feed the result to @ref
 * cheese_border_stroke or @ref cheese_border_stroke_band, or walk it directly
 * for a fully custom painter. Returns null when the box is degenerate or the
 * ring resolves to nothing.
 *
 * @param cheese The cheese context (for the frame arena).
 * @param ring The resolved ring.
 * @param x,y,w,h The decorated rectangle.
 * @param count Filled with the run count (`0` on failure).
 *
 * @return The runs, or null.
 */
const cheese_border_run_t *cheese_border_runs(cheese_t *cheese,
                                              const cheese_border_ring_t *ring,
                                              f32 x, f32 y, f32 w, f32 h,
                                              u32 *count);

//
//
//

/**
 * @brief Stroke a run path, optionally dashed.
 * @details Each run is swept from its outer to its inner edge. When @p dash is
 * positive the perimeter is walked using the runs' @c s0/@c s1 arc lengths,
 * drawing @p dash logical pixels then skipping @p gap. The pattern restarts at
 * every @c part, and each part's cycle is fitted so a whole number of cycles
 * spans it; the dash is then capped so @p gap is kept, leaving an even half-gap
 * at each of the part's ends. Edges and corners therefore share the same
 * spacing; a corner too short for `dash + gap` gets a proportionally shorter
 * dash rather than a tighter gap. @p phase shifts the pattern within each part,
 * so adjacent widgets can align their dashes. @p dash <= 0 draws a solid ring.
 * Equivalent to @ref cheese_border_stroke_band with `from = 0`, `to = 1`.
 *
 * @param cheese The cheese context.
 * @param runs The run array from @ref cheese_border_runs.
 * @param count The run count.
 * @param dash Dash length in logical pixels (`<= 0` = solid).
 * @param gap Gap length in logical pixels (a non-positive gap means no gap).
 * @param phase Pattern offset in logical pixels.
 */
void cheese_border_stroke(cheese_t *cheese, const cheese_border_run_t *runs,
                          u32 count, f32 dash, f32 gap, f32 phase);

//
//
//

/**
 * @brief Stroke a run path across a fraction of its thickness, optionally
 * dashed.
 * @details Like @ref cheese_border_stroke, but fills only the band from
 * @p from to @p to across each run's cross-section, where `0` is the outer edge
 * and `1` the inner edge (arguments are swapped if reversed, then clamped to
 * `0..1`). Two calls such as `(0, 1/3)` and `(2/3, 1)` draw a double border;
 * any stripe pattern can be built the same way.
 *
 * @param cheese The cheese context.
 * @param runs The run array from @ref cheese_border_runs.
 * @param count The run count.
 * @param from Outer cross-section fraction (`0` = outer edge).
 * @param to Inner cross-section fraction (`1` = inner edge).
 * @param dash Dash length in logical pixels (`<= 0` = solid).
 * @param gap Gap length in logical pixels (a non-positive gap means no gap).
 * @param phase Pattern offset in logical pixels.
 */
void cheese_border_stroke_band(cheese_t *cheese,
                               const cheese_border_run_t *runs, u32 count,
                               f32 from, f32 to, f32 dash, f32 gap, f32 phase);

//
//
//

/**
 * @brief Draw raw triangles in logical coordinates.
 * @details Scales every vertex by @c cheese->content_scale and forwards to the
 * renderer's @c draw_triangles slot. The entry point for a custom
 * @ref cheese_border_painter_fn that does not use the built-in run stroke.
 *
 * @param cheese The cheese context.
 * @param vertices The triangles (three vertices each).
 * @param count The vertex count; a multiple of three.
 */
void cheese_draw_triangles(cheese_t *cheese, const cheese_vertex_t *vertices,
                           u32 count);

//
//
//

/**
 * @brief Draw a widget's border ring from its resolved style.
 * @details Resolves the ring (see @ref cheese_border_ring_resolve) and draws
 * it. When the style carries a `"border/painter"` property
 * (@ref cheese_style_prop_set_border_painter) that painter is called instead,
 * which allows any border shape or pattern at all. Otherwise the core strokes
 * the ring, honouring `"border/dash"`, `"border/gap"`, and
 * `"border/dash_offset"` for dashed and dotted borders; a dash of `0` is a
 * solid ring. A no-op when every side resolves to width <= 0 or the renderer
 * has no @c draw_triangles slot.
 *
 * @param cheese The cheese context.
 * @param style The resolved style carrying the border properties.
 * @param x,y,w,h The bordered box.
 */
void cheese_draw_border(cheese_t *cheese, const cheese_style_t *style, f32 x,
                        f32 y, f32 w, f32 h);

//
//
//

/**
 * @brief Draw a widget's focus ring from its resolved style.
 * @details Reads the `"focus_ring/width"`, `"focus_ring/color"`, and
 * `"focus_ring/offset"` properties (see @ref cheese_core_style_props_t); a
 * no-op unless the width is positive and the color is set. Drawn that many
 * pixels outside `[x,y,w,h]`, following the widget's corner radius grown by the
 * offset. Call it while the widget is focused, after drawing its content.
 * Custom painter affects focus rings as well.
 *
 * @param cheese The cheese context.
 * @param style The resolved style carrying the focus-ring properties.
 * @param x,y,w,h The focused widget's box.
 */
void cheese_draw_focus_ring(cheese_t *cheese, const cheese_style_t *style,
                            f32 x, f32 y, f32 w, f32 h);

//
//
//

/**
 * @brief Draw a line between two points.
 *
 * @param cheese The cheese context.
 * @param x1,y1,x2,y2 The endpoints.
 * @param thickness The line width.
 * @param color The line color.
 */
void cheese_draw_line(cheese_t *cheese, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color);

//
//
//

/**
 * @brief Draw an arc.
 * @details Filled when @c thickness is `0`, otherwise a ring band of that
 * width.
 *
 * @param cheese The cheese context.
 * @param cx,cy The centre.
 * @param radius The outer radius.
 * @param start_angle,end_angle The swept angles in radians.
 * @param thickness The band width, or `0` for a filled sector.
 * @param color The color.
 */
void cheese_draw_arc(cheese_t *cheese, f32 cx, f32 cy, f32 radius,
                     f32 start_angle, f32 end_angle, f32 thickness,
                     cheese_color_t color);
//
//
//

/**
 * @brief Draw a text run's underline/strikethrough decoration.
 * @details Reads the style's `"text/decoration"` core property (a
 * @ref cheese_text_decoration_t bitmask) and strokes the requested lines in
 * @p color. The caller supplies the run's width and line height, so the
 * helper also works for text the caller draws itself; @ref cheese_draw_text
 * calls it automatically using the current style. The underline sits just
 * below @p baseline_y, the strikethrough at roughly the glyph midline, and
 * the stroke is at least one logical pixel thick.
 *
 * @param cheese The cheese context.
 * @param style The style carrying `"text/decoration"`.
 * @param x The run's left edge.
 * @param baseline_y The run's glyph baseline.
 * @param width The run's width.
 * @param line_height The font's logical line height.
 * @param color The decoration color, or `0` for @p style's `text_color`.
 */
void cheese_draw_text_decoration(cheese_t *cheese, const cheese_style_t *style,
                                 f32 x, f32 baseline_y, f32 width,
                                 f32 line_height, cheese_color_t color);

//
//
//

/**
 * @brief Draw text.
 * @details @c y is the glyph baseline, not the top of the text.
 *
 * @param cheese The cheese context.
 * @param x,y The pen position (baseline).
 * @param text The string to draw.
 * @param font The font.
 * @param color The text color, or `0` for the resolved style's `text_color`.
 * @param scale An extra scale on top of the font's logical size.
 */
void cheese_draw_text(cheese_t *cheese, f32 x, f32 y, const string *text,
                      cheese_font_t *font, cheese_color_t color, f32 scale);

//
//
//

/**
 * @brief Draw text with an explicit direction.
 * @details @c y is the glyph baseline, not the top of the text. Text that
 * needs bidi is laid out into visual runs and drawn run by run in display
 * order, one renderer call each; text without bidi is drawn as one run.
 * `CHEESE_TEXT_DIRECTION_AUTO` resolves each paragraph's direction from its
 * first strong character, `_LTR` and `_RTL` force it.
 *
 * @param cheese The cheese context.
 * @param x,y The pen position (baseline).
 * @param text The string to draw.
 * @param font The font.
 * @param color The text color, or `0` for the resolved style's `text_color`.
 * @param scale An extra scale on top of the font's logical size.
 * @param direction The paragraph direction, or `AUTO` to resolve it.
 */
void cheese_draw_text_ex(cheese_t *cheese, f32 x, f32 y, const string *text,
                         cheese_font_t *font, cheese_color_t color, f32 scale,
                         cheese_text_direction_t direction);

//
//
//

/**
 * @details Pushes @p style for the draw, places the baseline one line box below
 * @p y, and draws @p text from @p x. This is @ref cheese_draw_text_box with
 * `START` alignment on both axes and a box one line high; use the box form for
 * centring, ending, or direction-aware alignment. The text pointer may refer to
 * an arena-owned @ref string or a borrowed @ref string_slice, since both share
 * the same layout.
 *
 * @pre @p text holds no line break; a wrapped block is drawn line by line.
 *
 * @param cheese The cheese context.
 * @param style The resolved style (font size, weight, italic, direction).
 * @param x,y The label's top-left corner.
 * @param text The single line of text.
 * @param font The font.
 * @param color The text color, or `0` for the resolved style's `text_color`.
 *
 * @return The resolved line height in logical pixels (also for an empty
 * string, which draws nothing), or 0 on null input.
 */
f32 cheese_draw_label(cheese_t *cheese, const cheese_style_t *style, f32 x,
                      f32 y, const string *text, cheese_font_t *font,
                      cheese_color_t color);

//
//
//

/**
 * @brief Draw a label and report its placed geometry.
 * @details Same draw as @ref cheese_draw_label, filling @p geometry with the
 * placed x, line-box top, baseline, measured width and line height so callers
 * can draw decorations without re-measuring. Pass null when only the returned
 * line height is needed.
 *
 * @param cheese The cheese context.
 * @param style The resolved style.
 * @param x,y The label's top-left corner.
 * @param text The single line of text.
 * @param font The font.
 * @param color The text color, or `0` for the resolved style's `text_color`.
 * @param geometry Receives the placed geometry, or null.
 *
 * @return The resolved line height in logical pixels, or 0 on null input.
 */
f32 cheese_draw_label_geometry(cheese_t *cheese, const cheese_style_t *style,
                               f32 x, f32 y, const string *text,
                               cheese_font_t *font, cheese_color_t color,
                               cheese_text_geometry_t *geometry);

//
//
//

/**
 * @brief Compute the geometry of one line placed in a box.
 * @details Measures @p text once with @p style using one text style snapshot,
 * aligns it horizontally and vertically inside the box, and returns the placed
 * geometry without drawing. @ref cheese_draw_text_box draws through this same
 * placement.
 *
 * @param cheese The cheese context.
 * @param style The resolved style.
 * @param x,y The box's top-left corner.
 * @param w,h The box's size.
 * @param text The single-line text.
 * @param font The font.
 * @param align_x The horizontal alignment.
 * @param align_y The vertical alignment.
 *
 * @return The placed geometry; all fields are zero for null input.
 */
cheese_text_geometry_t
cheese_text_box_place(const cheese_t *cheese, const cheese_style_t *style,
                      f32 x, f32 y, f32 w, f32 h, const string *text,
                      cheese_font_t *font, cheese_alignment_t align_x,
                      cheese_alignment_t align_y);

//
//
//

/**
 * @brief Draw one line of NUL-terminated text aligned inside a box.
 * @details Measures the text with @p style, aligns it horizontally and
 * vertically, and draws it at the resulting baseline, so the style used to
 * measure and the style used to draw are the same. Horizontal alignment is
 * direction-aware (`START`/`END` follow a right-to-left paragraph's base
 * direction); vertical alignment is not. The style is pushed for the draw only
 * and the caller's scope is restored. This is the convenience form for a
 * NUL-terminated label; @ref cheese_draw_text_box_len draws an explicit byte
 * range for non-NUL slices or embedded NUL bytes.
 *
 * @pre @p text holds no line break; a wrapped block is drawn line by line.
 *
 * @param cheese The cheese context.
 * @param style The resolved style (font size, weight, italic, direction).
 * @param x,y The box's top-left corner.
 * @param w,h The box's size.
 * @param text The single-line NUL-terminated text.
 * @param font The font.
 * @param color The text color, or `0` for resolved style's `text_color`.
 * @param align_x The horizontal alignment inside the box.
 * @param align_y The vertical alignment inside the box.
 */
cheese_text_geometry_t
cheese_draw_text_box(cheese_t *cheese, const cheese_style_t *style, f32 x,
                     f32 y, f32 w, f32 h, const string *text,
                     cheese_font_t *font, cheese_color_t color,
                     cheese_alignment_t align_x, cheese_alignment_t align_y);

//
//
//

/**
 * @brief A point-sampling texture filter with no mip filtering.
 * @details All-zero configuration: POINT min and mag filters, no mip chain.
 *
 * @return The filter.
 */
cheese_texture_filter_t cheese_texture_filter_point(void);

//
//
//

/**
 * @brief A bilinear texture filter with no mip filtering.
 * @details LINEAR min and mag filters, MIP_NONE, no anisotropy. The upload
 * asks for no mip chain unless the filter uses mips.
 *
 * @return The filter.
 */
cheese_texture_filter_t cheese_texture_filter_linear(void);

//
//
//

/**
 * @brief A trilinear texture filter.
 * @details LINEAR min and mag filters, MIP_LINEAR, no anisotropy. The upload
 * asks for a mip chain.
 *
 * @return The filter.
 */
cheese_texture_filter_t cheese_texture_filter_trilinear(void);

//
//
//

/**
 * @brief Upload RGBA8 pixels to the renderer and return a texture handle.
 * @details The pixels are non-premultiplied, row-major, top-left origin. This
 * is the seam an external decoder (Wuffs/SDL_image/stb/...) plugs into: it
 * produces an RGBA8 buffer, the consumer uploads once, then draws the handle
 * every frame. The upload asks for a full mip chain when @c filter selects
 * mip filtering, then installs @c filter on the renderer when the backend has
 * a filter seam. A backend without mip support still returns a one-level
 * texture.
 *
 * @param cheese The cheese context.
 * @param width The texture width in pixels.
 * @param height The texture height in pixels.
 * @param rgba8 The pixel data, `width * height * 4` bytes.
 * @param filter The sampling configuration to install.
 *
 * @return The texture handle, or an id of 0 on failure.
 */
cheese_texture_t cheese_texture_upload(cheese_t *cheese, u32 width, u32 height,
                                       const u8 *rgba8,
                                       cheese_texture_filter_t filter);

//
//
//

/**
 * @brief Draw a texture into a box.
 * @details A zero handle draws nothing. The handle is passed intact to the
 * inherited `"draw/filter"`, which may replace it before the renderer draws.
 *
 * @param cheese The cheese context.
 * @param x,y,w,h The destination box.
 * @param texture The texture handle returned by @ref cheese_texture_upload.
 * @param color A tint, or `0` for the texture's own colors.
 */
void cheese_draw_texture(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                         cheese_texture_t texture, cheese_color_t color);

//
//
//

/**
 * @brief Update a sub-rectangle of an uploaded texture.
 * @details Rejects a zero handle, a missing renderer slot, an empty data
 * pointer, or a region whose bounds leave the stored `width`/`height`; a
 * rejected call logs and does nothing.
 *
 * @param cheese The cheese context.
 * @param texture The texture handle returned by @ref cheese_texture_upload.
 * @param x,y,w,h The region to replace, in texture pixels.
 * @param data The pixel data, `w * h * 4` RGBA8 bytes.
 * @param data_size The size of @c data in bytes.
 */
void cheese_update_texture_region(cheese_t *cheese, cheese_texture_t texture,
                                  i32 x, i32 y, u32 w, u32 h, const void *data,
                                  u64 data_size);

//
//
//

/**
 * @brief Replace how a texture is sampled.
 * @details POINT keeps pixel art crisp; LINEAR smooths a scaled photo or
 * bitmap. Per-backend limits: butter honors all four fields and clamps
 * anisotropy to the device maximum; raylib honors min, mag, mip filter and
 * anisotropy up to 16x; SDL2 and SDL3 implement nearest/linear min sampling
 * and ignore mip and anisotropy. A mip filter only samples a chain the upload
 * requested; changing to a mip filter after uploading without one leaves
 * level 0 in use. A backend without this seam keeps its own default.
 *
 * @param cheese The cheese context.
 * @param texture The texture to retune; an id of 0 is a no-op.
 * @param filter The sampling configuration.
 */
void cheese_texture_set_filter(cheese_t *cheese, cheese_texture_t texture,
                               cheese_texture_filter_t filter);

//
//
//

/**
 * @brief Release a texture returned by @ref cheese_texture_upload.
 *
 * @param cheese The cheese context.
 * @param texture The texture handle to destroy; an id of 0 is a no-op.
 */
void cheese_texture_destroy(cheese_t *cheese, cheese_texture_t texture);

//
//
//

/**
 * @brief Push a scissor rect that clips subsequent draws.
 *
 * @param cheese The cheese context.
 * @param x,y,w,h The clip rect.
 */
void cheese_push_clip(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h);

//
//
//

/**
 * @brief Push a rounded-rect clip that clips subsequent draws.
 * @details Uses the renderer's `push_clip_rounded` slot when available so the
 * backend can clip to the four corner radii; a backend without the slot falls
 * back to the axis-aligned bounding rect via `push_clip`, which still clips
 * the content but leaves square corners. The radii are logical pixels and the
 * core scales them to device pixels before calling the backend.
 *
 * @param cheese The cheese context.
 * @param x,y,w,h The clip rect.
 * @param radius The per-corner radii.
 */
void cheese_push_clip_rounded(cheese_t *cheese, f32 x, f32 y, f32 w, f32 h,
                              cheese_corners_t radius);

//
//
//

/**
 * @brief Pop the clip pushed by @ref cheese_push_clip.
 * @details Restores the clip that was active before the matching push, so
 * nested clips unwind in order.
 *
 * @param cheese The cheese instance.
 */
void cheese_pop_clip(cheese_t *cheese);

#endif // !CHEESE_RENDER_DRAW_H
