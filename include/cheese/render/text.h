#ifndef CHEESE_RENDER_TEXT_H
#define CHEESE_RENDER_TEXT_H

/***********************************/

#include <htils/basictypes.h>
#include <htils/darray.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Measure the pixel width of a text prefix.
 * @details Measures the first @c len bytes of @c base with @c font.
 * Returns `0` when the font is null or the prefix is empty.
 *
 * @param font The font to measure with.
 * @param base The start of the text.
 * @param len The number of bytes to measure.
 *
 * @return The prefix width in pixels.
 */
f32 cheese_text_prefix_w(cheese_font_t *font, const cstr *base, u32 len);

//
//
//

/**
 * @brief Move a byte offset back to the start of the previous word.
 * @details Skips bytes that are not part of a word, then walks back over the
 * word, so Ctrl+Left and Ctrl+Backspace land on a word start. Letters, digits,
 * underscore, and every non-ASCII byte count as word bytes; the walk steps
 * codepoints, so a UTF-8 sequence is never split.
 *
 * @param s The buffer.
 * @param i The starting byte offset.
 *
 * @return The previous word's start offset.
 */
u32 cheese_text_word_prev(const cstr *s, u32 i);

//
//
//

/**
 * @brief Move a byte offset forward to the end of the next word.
 * @details Skips bytes that are not part of a word, then walks forward over the
 * words, so Ctrl+Right and Ctrl+Delete land past a word. Letters, digits,
 * underscore, and every non-ASCII byte count as word bytes; the walk steps
 * codepoints, so a UTF-8 sequeence is never split.
 *
 * @param s The buffer.
 * @param len The buffer's byte length.
 * @param i The starting byte offset.
 *
 * @return The next word's end offset.
 */
u32 cheese_text_word_next(const cstr *s, u32 len, u32 i);

//
//
//

/**
 * @brief Resolve one immutable snapshot of a style and font.
 * @details Captures the logical size, weight, italic, letter spacing, line
 * height multiplier, SDF scale and direction once. A zero style `font_size`
 * falls back to the font's default size; absent weight and slant fall back to
 * the font's current values. @p direction forces the snapshot direction when it
 * is `_LTR` or `_RTL`; `AUTO` reads the style's `"text/direction"` property and
 * leaves `AUTO` when absent.
 *
 * @param cheese The cheese context, or null for no core properties.
 * @param style The resolved style, or null.
 * @param font The font, or null for a zero snapshot.
 * @param direction The paragraph direction, or `AUTO` to resolve from @p style.
 *
 * @return The immutable text style snapshot.
 */
cheese_text_style_snapshot_t
cheese_text_style_snapshot(const cheese_t *cheese, const cheese_style_t *style,
                           const cheese_font_t *font,
                           cheese_text_direction_t direction);

//
//
//

/**
 * @brief Line height for a resolved text style snapshot.
 * @details Uses the natural line height of the snapshot's selected face and
 * size (read-only for SDF fonts; raster fonts may lazily build the size
 * variant), then applies @c style->line_height_scale. The font's active variant
 * and style are restored before returning.
 *
 * @param cheese The cheese context, or null for no properties.
 * @param style The resolved text style snapshot.
 * @param font The font, or null for `0`.
 *
 * @return The effective line height in logical pixels.
 */
f32 cheese_text_style_line_height(const cheese_t *cheese,
                                  const cheese_text_style_snapshot_t *style,
                                  cheese_font_t *font);

//
//
//

/**
 * @brief Baseline offset for a resolved text style snapshot.
 * @details Three quarters of @ref cheese_text_style_line_height, raised to the
 * selected face's ascender when it is taller. Restores the font's active
 * variant and style before returning.
 *
 * @param cheese The cheese context, or null for no properties.
 * @param style The resolved text style snapshot.
 * @param font The font, or null for `0`.
 *
 * @return The baseline offset in logical pixels from the line box top.
 */
f32 cheese_text_style_baseline_offset(const cheese_t *cheese,
                                      const cheese_text_style_snapshot_t *style,
                                      cheese_font_t *font);

//
//
//

/**
 * @brief Measure text with a resolved text style snapshot.
 * @details Applies the snapshot's size, weight, italic, spacing and direction
 * to the font temporarily, measures through @ref cheese_font_measure_text or a
 * bidi layout when needed, and restores the font's active state. Measurement
 * never leaves the font's active variant, size, style, spacing or direction
 * changed.
 *
 * @param cheese The cheese context, owning the frame arena for a bidi layout.
 * @param style The resolved text style snapshot.
 * @param font The font to measure with.
 * @param text The text to measure.
 *
 * @return The measured width in logical pixels.
 */
f32 cheese_text_style_measure(const cheese_t *cheese,
                              const cheese_text_style_snapshot_t *style,
                              cheese_font_t *font, const string *text);

//
//
//

/**
 * @brief Measure every cumulative prefix width with a text style snapshot.
 * @details Temporarily applies @p style to @p font, shapes @p text once through
 * @ref cheese_font_prefix_widths, and restores the font. @p out receives
 * `text->len + 1` logical widths.
 *
 * @param style The resolved text style snapshot.
 * @param font The font to measure with.
 * @param text The text to shape.
 * @param out Receives the cumulative widths, in logical pixels.
 *
 * @pre @p out holds at least `text->len + 1` entries.
 */
void cheese_text_style_prefix_widths(const cheese_text_style_snapshot_t *style,
                                     cheese_font_t *font, const string *text,
                                     f32 *out);

//
//
//

/**
 * @brief Map a local x position to a byte offset with a style snapshot.
 * @details Uses @ref cheese_text_style_prefix_widths so caret hit-testing uses
 * the same size, weight, spacing and script as the drawn run, then restores the
 * font. Mirrors @ref cheese_text_caret_from_x for a stored run snapshot.
 *
 * @param cheese The cheese context, owning the temporary prefix array.
 * @param style The resolved text style snapshot.
 * @param font The font to shape with.
 * @param s The source bytes.
 * @param start First byte of the range.
 * @param end One past the last byte of the range.
 * @param local The x position relative to the range start.
 *
 * @return The closest byte offset in `[start, end]`.
 */
u32 cheese_text_style_caret_from_x(cheese_t *cheese,
                                   const cheese_text_style_snapshot_t *style,
                                   cheese_font_t *font, const cstr *s,
                                   u32 start, u32 end, f32 local);

//
//
//

/**
 * @brief The line height for a style and font.
 * @details Resolves one @ref cheese_text_style_snapshot_t snapshot and reads
 * the inherited core property `"text/line_height"` as a multiplier on the
 * selected face's natural line height. An absent property, a non-positive
 * multiplier, or a null font returns the natural height. Text widgets use it
 * for line boxes, caret/selection geometry, row heights, and auto sizing, so a
 * style can loosen or tighten line spacing without changing the glyphs. The
 * font's active variant and style are restored before returning.
 *
 * @param cheese The cheese context (for the core property id).
 * @param style The resolved style.
 * @param font The font, or null for no natural height.
 *
 * @return The effective line height in logical pixels.
 */
f32 cheese_text_line_height(const cheese_t *cheese, const cheese_style_t *style,
                            cheese_font_t *font);

//
//
//

/**
 * @brief The distance from a line box's top to its glyph baseline.
 * @details Three quarters of @ref cheese_text_style_line_height for the same
 * snapshot, raised to the selected face's ascender when the font's ascent is
 * taller than the line box, so tall glyphs keep their ink inside the box. Line
 * boxes advance by the line height; this offset places a single line of text
 * in one. Resolves the same @ref cheese_text_style_snapshot_t snapshot as
 * @ref cheese_text_line_height and restores the font's active variant and
 * style before returning.
 *
 * @param cheese The cheese context (for the core property ids).
 * @param style The resolved style.
 * @param font The font, or null for a zero offset.
 *
 * @return The baseline offset in logical pixels from the line box's top.
 */
f32 cheese_text_baseline_offset(const cheese_t *cheese,
                                const cheese_style_t *style,
                                cheese_font_t *font);

//
//
//

/**
 * @brief The letter spacing for a style.
 * @details Reads the inherited core property `"text/letter_spacing"` in logical
 * pixels; absent or null style returns `0`.
 *
 * @param cheese The cheese context (for the core property id).
 * @param style The resolved style.
 *
 * @return The extra spacing after each glyph cluster, in logical pixels.
 */
f32 cheese_text_letter_spacing(const cheese_t *cheese,
                               const cheese_style_t *style);

//
//
//

/**
 * @brief The text weight for a style.
 * @details Reads the inherited core property `"text/weight"` (a number, CSS
 * 100..900 by convention). Absent returns @p fallback, which a caller normally
 * passes as the font's current weight so an unstyled run keeps it.
 *
 * @param cheese The cheese context (for the core property id).
 * @param style The resolved style.
 * @param fallback The weight to return when the property is absent.
 *
 * @return The requested numeric weight.
 */
f32 cheese_text_weight(const cheese_t *cheese, const cheese_style_t *style,
                       f32 fallback);

//
//
//

/**
 * @brief The text slant for a style.
 * @details Reads the inherited core property `"text/style"` (a
 * @ref cheese_text_style_t). Absent returns @p fallback, which a caller
 * normally passes as the font's current slant so an unstyled run keeps it.
 *
 * @param cheese The cheese context (for the core property id).
 * @param style The resolved style.
 * @param fallback The slant to return when the property is absent.
 *
 * @return True when the requested style is italic.
 */
b32 cheese_text_italic(const cheese_t *cheese, const cheese_style_t *style,
                       b32 fallback);

//
//
//

/**
 * @brief Whether a string needs the bidi layout path.
 * @details True when the string contains a right-to-left character (R, AL or
 * AN) or an explicit bidi control (embedding, override or isolate). Plain
 * ASCII, Latin-1, Greek, Cyrillic, CJK, and emoji report false, so such a
 * string is laid out and drawn exactly as before.
 *
 * @param s The text.
 * @param len The number of bytes to inspect.
 *
 * @return True when the string needs bidi layout.
 */
b32 cheese_text_has_bidi(const cstr *s, u32 len);

//
//
//

/**
 * @brief The resolved text direction for a style.
 * @details Reads the inherited core property `"text/direction"`; an absent
 * property returns @c fallback. @ref CHEESE_TEXT_DIRECTION_AUTO means "resolve
 * from the paragraph's first strong character", while `_LTR` and `_RTL` force
 * that direction.
 *
 * @param cheese The cheese context (for the core property id).
 * @param style The resolved style.
 * @param fallback The direction to return when the property is absent.
 *
 * @return The resolved direction.
 */
cheese_text_direction_t cheese_text_direction(const cheese_t *cheese,
                                              const cheese_style_t *style,
                                              cheese_text_direction_t fallback);

//
//
//

/**
 * @brief Measure text with a style's font size, weight, italic and spacing.
 * @details Resolves one @ref cheese_text_style_snapshot_t snapshot and
 * delegates to @ref cheese_text_style_measure, so measuring and drawing share
 * one immutable set of size, weight, italic, spacing and direction values. The
 * font's active state is restored before returning.
 *
 * @param cheese The cheese context (for properties and a bidi layout).
 * @param style The resolved style.
 * @param font The font to measure with.
 * @param text The text to measure.
 *
 * @return The measured width in logical pixels.
 */
f32 cheese_text_measure(cheese_t *cheese, const cheese_style_t *style,
                        cheese_font_t *font, const string *text);

//
//
//

/**
 * @brief Lay text out into lines and ordered visual runs.
 * @details Splits on `\n` (i.e LF), then greedily wraps each segment at the
 * last space that fits on @c wrap_w (hard-breaking words longer than the
 * width; a `wrap_w` of `0` disables wrapping). Every paragraph with
 * right-to-left or bidi-control text is analysed with the Unicode Bidirectional
 * Algorithm and split into visual runs in display order; a paragraph without
 * bidi gets one left-to-right visual run per line. The layout is allocated
 * from @c cheese's frame arena and always holds at least one line, so it is
 * safe to index.
 *
 * @param cheese The cheese context, owning the frame arena.
 * @param font The font to measure and shape with.
 * @param s The source string.
 * @param len The number of bytes to lay out.
 * @param wrap_w The maximum width of a line, or `0` to disable wrapping.
 * @param direction `AUTO` resolves each paragraph's direction from its first
 * strong character; `_LTR` and `_RTL` force it.
 *
 * @return The frame-arena layout.
 */
cheese_text_layout_t *cheese_text_layout(cheese_t *cheese, cheese_font_t *font,
                                         const cstr *s, u32 len, f32 wrap_w,
                                         cheese_text_direction_t direction);

//
//
//

/**
 * @brief Wrap a string into lines.
 * @details Splits on `\n` (i.e LF), then greedily wraps each segment at the
 * last space that fits on @c wrap_w (hard-breaking words longer than the
 * width). A @c wrap_w of `0` disables wrapping. The returned array is allocated
 * from @c cheese's frame arena and always holds at least one line, so it is
 * safe to index. Each line's visual-run fields describe its display order;
 * call @ref cheese_text_layout directly when those runs are needed.
 *
 * @param cheese The cheese context, owning the frame arena.
 * @param font The font to measure with.
 * @param s The source string to wrap.
 * @param len The number of bytes to wrap.
 * @param wrap_w The maximum width of a line, or `0` to disable wrapping.
 * @param count The number of lines in the returned array.
 *
 * @return The line array.
 */
cheese_text_line_t *cheese_text_lines(cheese_t *cheese, cheese_font_t *font,
                                      const cstr *s, u32 len, f32 wrap_w,
                                      u32 *count);

//
//
//

/**
 * @brief Find the line that contains a byte offset.
 *
 * @param lines The line array.
 * @param count The number of lines in @c lines.
 * @param byte The byte offset in the source string.
 *
 * @return The index of the containing line, clamped to the array.
 */
u32 cheese_text_line_of(const cheese_text_line_t *lines, u32 count, u32 byte);

//
//
//

/**
 * @brief Map a local x position to the nearest byte offset in a line.
 * @details Walks the codepoints of `s[start..end]`, comparing @c local against
 * the midpoint between each codepoint's prefix width. The line is shaped once
 * and its cumulative advances are read, so the cost is linear in the line
 * length.
 *
 * @param cheese The cheese context (its frame arena holds the temporary
 * cumulative-width array.)
 * @param font Font used for measuring.
 * @param s Source string.
 * @param start First byte of the line.
 * @param end One past the last byte of the line.
 * @param local x offset from the line start, in pixels.
 *
 * @return The byte offset of the nearest caret position.
 */
u32 cheese_text_caret_from_x(cheese_t *cheese, cheese_font_t *font,
                             const cstr *s, u32 start, u32 end, f32 local);

//
//
//

/**
 * @brief Resolve a line's left edge inside its layout's block.
 * @details A base-RTL layout lays its lines out from the right, so a line
 * starts at `layout->width - line->width`; an LTR layout starts every line at
 * 0. Draw a line's visuals at `x + this`.
 * @param layout The layout that owns the line.
 * @param line The line index.
 * @pre @p layout is non-null and @p line < `layout->line_count`.
 * @return The line's left offset from the block's left edge, in logical pixels.
 */
f32 cheese_text_line_x(const cheese_text_layout_t *layout, u32 line);

//
//
//

/**
 * @brief The caret x position of a byte offset in a laid-out line.
 * @details Maps @c byte to the visual run holding the byte before it, since
 * the caret sits after the preceding character, and returns the caret
 * position within that run: left-to-right runs measure from the run's
 * left edge, right-to-left runs from its right edge, so a right-to-left caret
 * moves left as the byte offset advances.
 *
 * @param layout The layout from @ref cheese_text_layout.
 * @param line The line index.
 * @param byte The byte offset in the source string.
 *
 * @return The caret x offset from the line's left edge, in logical pixels.
 */
f32 cheese_text_layout_caret_x(const cheese_text_layout_t *layout, u32 line,
                               u32 byte);

//
//
//

/**
 * @brief Map a local x position to the nearest byte offset in a laid-out line.
 * @details Walks the codepoints of the visual run under @c local, comparing
 * @c local against the midpoint between their caret positions, so the returned
 * offset is the closest logical caret position in display order.
 *
 * @param layout The layout from @ref cheese_text_layout.
 * @param line The line index.
 * @param local The x offset from the line's left edge, in logical pixels.
 *
 * @return The byte offset of the nearest caret position.
 */
u32 cheese_text_layout_caret_at(const cheese_text_layout_t *layout, u32 line,
                                f32 local);

//
//
//

/**
 * @brief Step one caret position in visual order.
 * @details Returns the byte offset whose caret is the nearest one to the
 * right (@c step > 0) or to the left (@c step < 0) of @c byte's caret in
 * display order, so a right-to-left run is traversed right-to-left. Returns
 * @c byte unchanged when no further caret exists in that direction, so a
 * line's edge never jumps to the opposite side of the line.
 *
 * @param layout The layout from @ref cheese_text_layout.
 * @param line The line index.
 * @param byte The current byte offset.
 * @param step Positive to move right, negative to move left.
 *
 * @return The byte offset of the next caret position in display order.
 */
u32 cheese_text_layout_visual_step(const cheese_text_layout_t *layout, u32 line,
                                   u32 byte, i32 step);

#endif // !CHEESE_RENDER_TEXT_H
