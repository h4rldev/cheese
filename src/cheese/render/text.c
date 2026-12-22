/***********************************/

#include <fribidi/fribidi.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/darray.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/utf8.h>

#include <cheese/style/prop.h>

#include <cheese/render/font.h>
#include <cheese/render/text.h>

/***********************************/

/**
 * @brief One same-level run of a bidi paragraph.
 * @details Stored in logical byte order. A line's runs are reordered into
 * display order when the line's visuals are packed.
 */
typedef struct {
  u32 start; /**< First byte of the run. */
  u32 end;   /**< One past the last byte of the run. */
  u8 level;  /**< Resolved bidi embedding level; odd means right-to-left. */
} cheese_text_slice_t;

/**
 * @brief Saved font fields restored after a temporary style application.
 * @details Records the active variant, style, spacing, direction and scale so
 * a measurement helper can switch to a snapshot and put every field back.
 */
typedef struct {
  cheese_font_size_variant_t *active_variant;
  u32 logical_size;
  f32 scale;
  f32 weight;
  b32 italic;
  f32 metric_letter_spacing;
  f32 letter_spacing;
  cheese_text_direction_t direction;
} cheese_text_font_state_t;

//
//
//

/**
 * @brief Decode a byte range into codepoints and byte offsets.
 * @details @p offsets receives `count + 1` absolute-relative byte offsets (the
 * offset of each codepoint, plus one past the end) and stays relative to
 * @p s; the caller adds the range's base offset.
 *
 * @param s The bytes to decode.
 * @param len The number of bytes.
 * @param cps Receives each codepoint, or null to count only.
 * @param offsets Receives the byte offsets, or null.
 *
 * @return The number of codepoints decoded.
 */
static u32 cheese_text_decode_range(const u8 *s, u32 len, FriBidiChar *cps,
                                    u32 *offsets) {
  u32 i = 0;
  u32 n = 0;

  while (i < len) {
    u32 units;
    u32 cp = cheese_utf8_decode((const cstr *)s, len, i, &units);

    if (cps)
      cps[n] = (FriBidiChar)cp;
    if (offsets)
      offsets[n] = i;

    i += units;
    n++;
  }

  if (offsets)
    offsets[n] = len;

  return n;
}

//
//
//

/**
 * @brief Whether a byte range holds any character that bidi reorders.
 * @details Cheap gate for the layout: a byte below 0x80 can never carry one,
 * so pure ASCII skips the FriBidi pass. Right-to-left letters, Arabic digits,
 * bidi controls and isolates all force the pass.
 *
 * @param s The bytes to inspect.
 * @param len The number of bytes.
 *
 * @return True when the range needs bidi analysis.
 */
static b32 cheese_text_needs_bidi(const cstr *s, u32 len) {
  u32 i = 0;

  while (i < len) {
    if ((u8)s[i] < 0x80) {
      i++;
      continue;
    }

    u32 units;
    u32 cp = cheese_utf8_decode(s, len, i, &units);
    FriBidiCharType type = fribidi_get_bidi_type((FriBidiChar)cp);

    if (FRIBIDI_IS_RTL(type) || type == FRIBIDI_TYPE_AN ||
        FRIBIDI_IS_EXPLICIT(type) || FRIBIDI_IS_ISOLATE(type))
      return true;

    i += units;
  }

  return false;
}

//
//
//

/**
 * @brief Resolve a paragraph's base direction from its first strong character.
 * @param s The paragraph bytes.
 * @param len The number of bytes.
 *
 * @return `RTL` or `LTR` from the first strong codepoint, or `AUTO` when the
 * paragraph holds none.
 */
static cheese_text_direction_t cheese_text_paragraph_dir(const cstr *s,
                                                         u32 len) {
  u32 i = 0;

  while (i < len) {
    u32 units;
    u32 cp = cheese_utf8_decode(s, len, i, &units);
    FriBidiCharType type = fribidi_get_bidi_type((FriBidiChar)cp);

    if (FRIBIDI_IS_STRONG(type))
      return FRIBIDI_IS_RTL(type) ? CHEESE_TEXT_DIRECTION_RTL
                                  : CHEESE_TEXT_DIRECTION_LTR;

    i += units;
  }

  return CHEESE_TEXT_DIRECTION_AUTO;
}

//
//
//

/**
 * @brief Append one line's visuals in display order.
 * @details Intersects the paragraph's level runs with the line's byte range,
 * applies rule L2 of the Unicode Bidi Algorithm (reverse every run of
 * increasing level, highest level first), then packs the runs left to right.
 *
 * @param cheese The cheese context (for the frame arena).
 * @param base The paragraph's base direction.
 * @param start First byte of the line.
 * @param end One past the last byte of the line.
 * @param adv Cumulative advances indexed by byte.
 * @param slices The paragraph's level runs, in logical order.
 * @param slice_count Number of level runs.
 * @param lines The line darray to append to.
 * @param visuals The visual darray to append to.
 */
static void cheese_text_emit_line(cheese_t *cheese,
                                  cheese_text_direction_t base, u32 start,
                                  u32 end, const f32 *adv,
                                  const cheese_text_slice_t *slices,
                                  u32 slice_count, cheese_text_line_t **lines,
                                  cheese_text_visual_t **visuals) {
  cheese_text_slice_t *order =
      arena_alloc(cheese->frame_arena, cheese_text_slice_t,
                  slice_count > 0 ? slice_count : 1);
  u32 count = 0;
  u8 max_level = 0;

  for (u32 i = 0; i < slice_count; i++) {
    u32 a = slices[i].start > start ? slices[i].start : start;
    u32 b = slices[i].end < end ? slices[i].end : end;
    if (a >= b)
      continue;

    order[count].start = a;
    order[count].end = b;
    order[count].level = slices[i].level;
    if (slices[i].level > max_level)
      max_level = slices[i].level;
    count++;
  }

  for (i32 level = (i32)max_level; level >= 1; level--) {
    u32 i = 0;
    while (i < count) {
      if (order[i].level < (u8)level) {
        i++;
        continue;
      }

      u32 j = i;
      while (j < count && order[j].level >= (u8)level)
        j++;

      for (u32 a = i, b = j - 1; a < b; a++, b--) {
        cheese_text_slice_t swap = order[a];
        order[a] = order[b];
        order[b] = swap;
      }

      i = j;
    }
  }

  u32 visual_start = (u32)da_len(*visuals);
  f32 x = 0.0f;

  for (u32 i = 0; i < count; i++) {
    cheese_text_visual_t visual;
    visual.start = order[i].start;
    visual.end = order[i].end;
    visual.level = order[i].level;
    visual.x = x;
    visual.width = adv[order[i].end] - adv[order[i].start];
    da_append(cheese->frame_arena, *visuals, visual);
    x += visual.width;
  }

  cheese_text_line_t line;
  line.start = start;
  line.end = end;
  line.visual_start = visual_start;
  line.visual_count = count;
  line.width = x;
  line.base = base;
  da_append(cheese->frame_arena, *lines, line);
}

//
//
//

/**
 * @brief Shape one direction run and add its cumulative advances.
 * @details Shapes @p [start,end) with the font's current direction and writes
 * the advances, offset by @p base, into @p adv at the run's absolute byte
 * offsets.
 *
 * @param cheese The cheese context (for the frame arena).
 * @param font The font, whose direction selects the shaping direction.
 * @param s The full text.
 * @param start First byte of the run.
 * @param end One past the last byte of the run.
 * @param base The advance accumulated before the run.
 * @param adv Cumulative advances indexed by byte; the run's slots are written.
 *
 * @return The cumulative advance at @p end.
 */
static f32 cheese_text_run_prefix(cheese_t *cheese, cheese_font_t *font,
                                  const cstr *s, u32 start, u32 end, f32 base,
                                  f32 *adv) {
  u32 n = end - start;
  f32 *tmp = arena_alloc(cheese->frame_arena, f32, n + 1);
  string_slice slice = string_slice_from_cstr((u8 *)(s + start), n);

  cheese_font_advance_prefix(font, &slice, tmp);

  for (u32 i = 0; i <= n; i++)
    adv[start + i] = base + tmp[i];

  return adv[end];
}

//
//
//

/**
 * @brief Whether a byte is part of a word.
 * @details Letters, digits, underscore, and every non-ASCII byte count, so a
 * word step keeps a UTF-8 sequence and a non-Latin word together.
 *
 * @param c The byte to test.
 *
 * @return True when the byte belongs to a word.
 */
static b32 cheese_text_is_word(u8 c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
}

//
//
//

/**
 * @brief Save every font field a style snapshot may temporarily change.
 * @param font The font to read.
 * @param state Receives the saved field values.
 */
static void cheese_text_font_save(const cheese_font_t *font,
                                  cheese_text_font_state_t *state) {
  *state = (cheese_text_font_state_t){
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
 * @brief Restore font fields saved by @ref cheese_text_font_save.
 * @param font The font to restore, or null.
 * @param state The saved field values, or null.
 */
static void cheese_text_font_restore(cheese_font_t *font,
                                     const cheese_text_font_state_t *state) {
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
 * @brief Apply a text style snapshot to a font for measurement or shaping.
 * @param font The font to configure.
 * @param style The snapshot to apply.
 * @return True when a matching variant was selected.
 */
static b32 cheese_text_style_apply(cheese_font_t *font,
                                   const cheese_text_style_snapshot_t *style) {
  if (!font || !style)
    return false;

  cheese_font_size_variant_t *variant = null;
  f32 scale = 1.0f;
  u32 size = style->font_size ? style->font_size : font->default_size;
  if (!cheese_font_style_variant(font, size, style->weight, style->italic,
                                 &variant, &scale))
    return false;

  font->active_variant = variant;
  font->logical_size = size;
  font->scale = scale;
  font->weight = style->weight;
  font->italic = style->italic;
  font->metric_letter_spacing = style->letter_spacing;
  font->letter_spacing = style->letter_spacing;
  font->direction = style->direction;
  return true;
}

//
//
//

/**
 * @brief Resolve ascender and natural line height for a style snapshot.
 * @details Uses the base SDF metrics for SDF fonts and a temporarily selected
 * raster variant otherwise, restoring the font before returning.
 * @param style The snapshot to measure.
 * @param font The font providing metrics.
 * @param ascender Receives the ascender, or null.
 * @param line_height Receives the natural line height, or null.
 */
static void cheese_text_style_metrics(const cheese_text_style_snapshot_t *style,
                                      cheese_font_t *font, f32 *ascender,
                                      f32 *line_height) {
  if (ascender)
    *ascender = 0.0f;
  if (line_height)
    *line_height = 0.0f;
  if (!style || !font)
    return;

  if (font->sdf) {
    u32 base = font->base_size;
    if (!base)
      base = font->default_size > 48 ? font->default_size : 48;
    f32 scale = base > 0 ? (f32)style->font_size / (f32)base : font->scale;
    if (scale <= 0.0f)
      scale = 1.0f;

    if (ascender)
      *ascender = (f32)(i32)((f32)font->base_ascender * scale + 0.5f);
    if (line_height)
      *line_height = (f32)(i32)((f32)font->base_line_height * scale + 0.5f);

    return;
  }

  u32 faces = font->faces ? (u32)da_len(font->faces) : 0;
  if (faces == 0) {
    if (font->active_variant) {
      if (ascender)
        *ascender = (f32)font->active_variant->ascender;
      if (line_height)
        *line_height = (f32)font->active_variant->line_height;
    }

    return;
  }

  cheese_text_font_state_t state;
  cheese_text_font_save(font, &state);
  cheese_font_size_variant_t *variant = null;
  f32 scale = 1.0f;
  u32 size = style->font_size ? style->font_size : font->default_size;
  if (cheese_font_style_variant(font, size, style->weight, style->italic,
                                &variant, &scale) &&
      variant) {
    if (ascender)
      *ascender = (f32)variant->ascender;
    if (line_height)
      *line_height = (f32)variant->line_height;
  }

  cheese_text_font_restore(font, &state);
}

//
//
//

f32 cheese_text_prefix_w(cheese_font_t *font, const cstr *base, u32 len) {
  if (!font || len == 0)
    return 0.0f;

  string_slice s = string_slice_from_cstr((u8 *)base, len);
  return cheese_font_measure_text(font, &s);
}

u32 cheese_text_word_prev(const cstr *s, u32 i) {
  while (i > 0 && !cheese_text_is_word(s[cheese_utf8_prev(s, i)]))
    i = cheese_utf8_prev(s, i);

  while (i > 0 && cheese_text_is_word(s[cheese_utf8_prev(s, i)]))
    i = cheese_utf8_prev(s, i);

  return i;
}

u32 cheese_text_word_next(const cstr *s, u32 len, u32 i) {
  while (i < len && !cheese_text_is_word((u8)s[i]))
    i = cheese_utf8_next(s, len, i);

  while (i < len && cheese_text_is_word((u8)s[i]))
    i = cheese_utf8_next(s, len, i);

  return i;
}

cheese_text_style_snapshot_t
cheese_text_style_snapshot(const cheese_t *cheese, const cheese_style_t *style,
                           const cheese_font_t *font,
                           cheese_text_direction_t direction) {
  cheese_text_style_snapshot_t out = {0};
  if (!font)
    return out;

  out.font_size =
      style && style->font_size ? style->font_size : font->default_size;
  out.weight = cheese_text_weight(cheese, style, font->weight);
  out.italic = cheese_text_italic(cheese, style, font->italic);
  out.letter_spacing = cheese_text_letter_spacing(cheese, style);
  out.line_height_scale =
      cheese && style ? cheese_style_prop_get_f32(
                            style, cheese->core_props.text_line_height, 1.0f)
                      : 1.0f;
  if (out.line_height_scale <= 0.0f)
    out.line_height_scale = 1.0f;

  if (font->sdf) {
    u32 base = font->base_size;
    out.scale = base > 0 ? (f32)out.font_size / (f32)base
                         : (font->scale > 0.0f ? font->scale : 1.0f);
  } else {
    out.scale = 1.0f;
  }

  out.direction =
      direction != CHEESE_TEXT_DIRECTION_AUTO
          ? direction
          : cheese_text_direction(cheese, style, CHEESE_TEXT_DIRECTION_AUTO);
  return out;
}

f32 cheese_text_style_line_height(const cheese_t *cheese,
                                  const cheese_text_style_snapshot_t *style,
                                  cheese_font_t *font) {
  (void)cheese;
  if (!style || !font)
    return 0.0f;

  f32 natural = 0.0f;
  cheese_text_style_metrics(style, font, null, &natural);
  if (natural <= 0.0f)
    return 0.0f;
  return natural * style->line_height_scale;
}

f32 cheese_text_style_baseline_offset(const cheese_t *cheese,
                                      const cheese_text_style_snapshot_t *style,
                                      cheese_font_t *font) {
  (void)cheese;
  if (!style || !font)
    return 0.0f;

  f32 ascender = 0.0f;
  f32 natural = 0.0f;
  cheese_text_style_metrics(style, font, &ascender, &natural);
  f32 offset = natural * style->line_height_scale * 0.75f;
  return ascender > offset ? ascender : offset;
}

f32 cheese_text_style_measure(const cheese_t *cheese,
                              const cheese_text_style_snapshot_t *style,
                              cheese_font_t *font, const string *text) {
  if (!style || !font)
    return 0.0f;

  cheese_text_font_state_t state;
  cheese_text_font_save(font, &state);
  f32 width = 0.0f;
  if (cheese_text_style_apply(font, style)) {
    cheese_text_direction_t direction = style->direction;
    if (direction == CHEESE_TEXT_DIRECTION_RTL ||
        (direction == CHEESE_TEXT_DIRECTION_AUTO && text &&
         cheese_text_has_bidi((const cstr *)text->base, (u32)text->len))) {
      cheese_text_layout_t *layout = cheese_text_layout(
          (cheese_t *)cheese, font, text ? (const cstr *)text->base : null,
          text ? (u32)text->len : 0, 0.0f, direction);
      width = layout->width;
    } else {
      width = cheese_font_measure_text(font, text);
    }
  }
  cheese_text_font_restore(font, &state);
  return width;
}

void cheese_text_style_prefix_widths(const cheese_text_style_snapshot_t *style,
                                     cheese_font_t *font, const string *text,
                                     f32 *out) {
  if (!style || !font || !text || !out)
    return;

  cheese_text_font_state_t state;
  cheese_text_font_save(font, &state);
  if (cheese_text_style_apply(font, style))
    cheese_font_prefix_widths(font, text, out);
  cheese_text_font_restore(font, &state);
}

u32 cheese_text_style_caret_from_x(cheese_t *cheese,
                                   const cheese_text_style_snapshot_t *style,
                                   cheese_font_t *font, const cstr *s,
                                   u32 start, u32 end, f32 local) {
  if (!cheese || !style || !font || local <= 0.0f || end <= start)
    return start;

  u32 n = end - start;
  f32 *cumulative_a = arena_alloc_zeroed(cheese->frame_arena, f32, n + 1);
  string_slice full = string_slice_from_cstr((u8 *)(s + start), n);
  cheese_text_style_prefix_widths(style, font, &full, cumulative_a);

  u32 i = start;
  f32 prev = 0.0f;
  while (i < end) {
    u32 next = cheese_utf8_next(s, end, i);
    f32 w = cumulative_a[next - start];
    if (local < (prev + w) * 0.5f)
      break;
    prev = w;
    i = next;
  }
  return i;
}

f32 cheese_text_line_height(const cheese_t *cheese, const cheese_style_t *style,
                            cheese_font_t *font) {
  if (!font)
    return 0.0f;

  cheese_text_style_snapshot_t snapshot = cheese_text_style_snapshot(
      cheese, style, font, CHEESE_TEXT_DIRECTION_AUTO);
  return cheese_text_style_line_height(cheese, &snapshot, font);
}

f32 cheese_text_baseline_offset(const cheese_t *cheese,
                                const cheese_style_t *style,
                                cheese_font_t *font) {
  if (!font)
    return 0.0f;

  cheese_text_style_snapshot_t snapshot = cheese_text_style_snapshot(
      cheese, style, font, CHEESE_TEXT_DIRECTION_AUTO);
  return cheese_text_style_baseline_offset(cheese, &snapshot, font);
}

f32 cheese_text_letter_spacing(const cheese_t *cheese,
                               const cheese_style_t *style) {
  if (!cheese || !style)
    return 0.0f;

  return cheese_style_prop_get_f32(
      style, cheese->core_props.text_letter_spacing, 0.0f);
}

f32 cheese_text_weight(const cheese_t *cheese, const cheese_style_t *style,
                       f32 fallback) {
  if (!cheese || !style)
    return fallback;

  return cheese_style_prop_get_f32(style, cheese->core_props.text_weight,
                                   fallback);
}

b32 cheese_text_italic(const cheese_t *cheese, const cheese_style_t *style,
                       b32 fallback) {
  if (!cheese || !style)
    return fallback;

  i32 text_style =
      cheese_style_prop_get_i32(style, cheese->core_props.text_style, -1);
  return text_style < 0 ? fallback : text_style == CHEESE_TEXT_STYLE_ITALIC;
}

b32 cheese_text_has_bidi(const cstr *s, u32 len) {
  if (!s || len == 0)
    return false;

  return cheese_text_needs_bidi(s, len);
}

cheese_text_direction_t
cheese_text_direction(const cheese_t *cheese, const cheese_style_t *style,
                      cheese_text_direction_t fallback) {
  if (!cheese || !style)
    return fallback;

  i32 direction =
      cheese_style_prop_get_i32(style, cheese->core_props.text_direction, -1);
  return direction < 0 ? fallback : (cheese_text_direction_t)direction;
}

f32 cheese_text_measure(cheese_t *cheese, const cheese_style_t *style,
                        cheese_font_t *font, const string *text) {
  if (!font)
    return 0.0f;

  cheese_text_style_snapshot_t snapshot = cheese_text_style_snapshot(
      cheese, style, font, CHEESE_TEXT_DIRECTION_AUTO);
  return cheese_text_style_measure(cheese, &snapshot, font, text);
}

cheese_text_layout_t *cheese_text_layout(cheese_t *cheese, cheese_font_t *font,
                                         const cstr *s, u32 len, f32 wrap_w,
                                         cheese_text_direction_t direction) {
  cheese_text_layout_t *layout =
      arena_alloc_zeroed(cheese->frame_arena, cheese_text_layout_t, 1);
  cheese_text_line_t *lines;
  cheese_text_visual_t *visuals;
  da_new(cheese->frame_arena, lines, 8);
  da_new(cheese->frame_arena, visuals, 8);

  f32 *adv = arena_alloc_zeroed(cheese->frame_arena, f32, len + 1);
  layout->font = font;
  layout->base = CHEESE_TEXT_DIRECTION_LTR;
  layout->text = s;
  layout->len = len;
  layout->advances = adv;

  f32 carry = 0.0f;
  b32 have_base = false;
  b32 wrap = wrap_w > 0.0f;
  u32 hard_start = 0;

  for (u32 i = 0; i <= len; i++) {
    if (i < len && s[i] != '\n')
      continue;

    u32 ps = hard_start;
    u32 pe = i;
    hard_start = i + 1;
    adv[ps] = carry;

    b32 bidi = font && cheese_text_needs_bidi(s + ps, pe - ps);
    cheese_text_direction_t dir = direction;
    if (dir == CHEESE_TEXT_DIRECTION_AUTO) {
      cheese_text_direction_t strong =
          bidi ? cheese_text_paragraph_dir(s + ps, pe - ps)
               : CHEESE_TEXT_DIRECTION_AUTO;
      dir = strong == CHEESE_TEXT_DIRECTION_AUTO ? CHEESE_TEXT_DIRECTION_LTR
                                                 : strong;
    }

    cheese_text_slice_t single = {ps, pe, 0};
    const cheese_text_slice_t *slices = &single;
    u32 slice_count = 1;

    if (bidi || dir == CHEESE_TEXT_DIRECTION_RTL) {
      cheese_text_slice_t *runs;
      da_new(cheese->frame_arena, runs, 8);

      u32 cap = pe - ps + 1;
      FriBidiChar *cps = arena_alloc(cheese->frame_arena, FriBidiChar, cap);
      u32 *offs = arena_alloc(cheese->frame_arena, u32, cap + 1);
      FriBidiCharType *types =
          arena_alloc(cheese->frame_arena, FriBidiCharType, cap);
      FriBidiBracketType *brackets =
          arena_alloc(cheese->frame_arena, FriBidiBracketType, cap);
      FriBidiLevel *levels =
          arena_alloc(cheese->frame_arena, FriBidiLevel, cap);

      u32 n = cheese_text_decode_range((const u8 *)s + ps, pe - ps, cps, offs);

      fribidi_get_bidi_types(cps, (FriBidiStrIndex)n, types);
      fribidi_get_bracket_types(cps, (FriBidiStrIndex)n, types, brackets);

      FriBidiParType par =
          dir == CHEESE_TEXT_DIRECTION_RTL ? FRIBIDI_PAR_RTL : FRIBIDI_PAR_LTR;
      if (fribidi_get_par_embedding_levels_ex(
              types, brackets, (FriBidiStrIndex)n, &par, levels) == 0) {
        for (u32 k = 0; k < n; k++)
          levels[k] = 0;
      }
      dir = par == FRIBIDI_PAR_RTL ? CHEESE_TEXT_DIRECTION_RTL
                                   : CHEESE_TEXT_DIRECTION_LTR;

      cheese_text_direction_t prev = font->direction;
      f32 running = carry;
      u32 c = 0;

      while (c < n) {
        u32 c0 = c;
        while (c < n && levels[c] == levels[c0])
          c++;

        cheese_text_slice_t run;
        run.start = ps + offs[c0];
        run.end = ps + offs[c];
        run.level = (u8)levels[c0];
        da_append(cheese->frame_arena, runs, run);

        font->direction = (levels[c0] & 1) ? CHEESE_TEXT_DIRECTION_RTL
                                           : CHEESE_TEXT_DIRECTION_LTR;
        running = cheese_text_run_prefix(cheese, font, s, run.start, run.end,
                                         running, adv);
      }

      font->direction = prev;

      slices = runs;
      slice_count = (u32)da_len(runs);
    } else if (font && pe > ps) {
      string_slice para = string_slice_from_cstr((u8 *)(s + ps), pe - ps);
      f32 *tmp = arena_alloc(cheese->frame_arena, f32, pe - ps + 1);
      cheese_font_prefix_widths(font, &para, tmp);
      for (u32 k = 0; k <= pe - ps; k++)
        adv[ps + k] = carry + tmp[k];
    }

    if (!wrap || ps == pe) {
      cheese_text_emit_line(cheese, dir, ps, pe, adv, slices, slice_count,
                            &lines, &visuals);
    } else {
      u32 start = ps;

      while (start < pe) {
        u32 fit = start;
        u32 last_space = 0;
        b32 have_space = false;
        u32 j = start;

        while (j < pe) {
          u32 next = cheese_utf8_next(s, pe, j);
          f32 w = adv[next] - adv[start];
          if (w > wrap_w && j > start)
            break;

          if (s[j] == ' ') {
            last_space = j;
            have_space = true;
          }

          fit = next;
          j = next;
        }

        u32 line_end = fit;
        if (j >= pe)
          line_end = pe;
        else if (have_space && last_space > start)
          line_end = last_space;

        cheese_text_emit_line(cheese, dir, start, line_end, adv, slices,
                              slice_count, &lines, &visuals);

        if (line_end >= pe)
          break;

        start = (line_end == last_space) ? last_space + 1 : line_end;
      }
    }

    carry = adv[pe];
    if (!have_base) {
      layout->base = dir;
      have_base = true;
    }
  }

  layout->lines = lines;
  layout->line_count = (u32)da_len(lines);
  layout->visuals = visuals;
  layout->visual_count = (u32)da_len(visuals);

  layout->width = 0.0f;
  for (u32 i = 0; i < layout->line_count; i++)
    if (lines[i].width > layout->width)
      layout->width = lines[i].width;

  return layout;
}

cheese_text_line_t *cheese_text_lines(cheese_t *cheese, cheese_font_t *font,
                                      const cstr *s, u32 len, f32 wrap_w,
                                      u32 *count) {
  cheese_text_layout_t *layout = cheese_text_layout(
      cheese, font, s, len, wrap_w, CHEESE_TEXT_DIRECTION_AUTO);

  *count = layout->line_count;
  return layout->lines;
}

u32 cheese_text_line_of(const cheese_text_line_t *lines, u32 count, u32 byte) {
  for (u32 i = 0; i < count; i++)
    if (byte >= lines[i].start && byte < lines[i].end)
      return i;

  for (u32 i = 0; i < count; i++)
    if (byte <= lines[i].end)
      return i;

  return count > 0 ? count - 1 : 0;
}

u32 cheese_text_caret_from_x(cheese_t *cheese, cheese_font_t *font,
                             const cstr *s, u32 start, u32 end, f32 local) {
  if (!cheese || !font || local <= 0.0f || end <= start)
    return start;

  u32 n = end - start;
  f32 *cumulative_a = arena_alloc_zeroed(cheese->frame_arena, f32, n + 1);
  string_slice full = string_slice_from_cstr((u8 *)(s + start), n);
  cheese_font_prefix_widths(font, &full, cumulative_a);

  u32 i = start;
  f32 prev = 0.0f;

  while (i < end) {
    u32 next = cheese_utf8_next(s, end, i);
    f32 w = cumulative_a[next - start];

    if (local < (prev + w) * 0.5f)
      break;

    prev = w;
    i = next;
  }

  return i;
}

f32 cheese_text_line_x(const cheese_text_layout_t *layout, u32 line) {
  if (!layout || line >= layout->line_count)
    return 0.0f;

  const cheese_text_line_t *l = &layout->lines[line];
  if (l->base != CHEESE_TEXT_DIRECTION_RTL)
    return 0.0f;

  return layout->width - l->width;
}

f32 cheese_text_layout_caret_x(const cheese_text_layout_t *layout, u32 line,
                               u32 byte) {
  if (!layout || !layout->advances || line >= layout->line_count)
    return 0.0f;

  const cheese_text_line_t *l = &layout->lines[line];

  /* Trailing whitespace takes the paragraph level and would strand the caret
     at the far edge of the line; the caret belongs after the last visible
     character, in that character's own direction. */
  u32 end = l->end;
  while (end > l->start &&
         (layout->text[end - 1] == ' ' || layout->text[end - 1] == '\t'))
    end--;

  u32 b = byte < end ? byte : end;
  const cheese_text_visual_t *pick = null;
  if (b > l->start) {
    for (u32 i = 0; i < l->visual_count; i++) {
      const cheese_text_visual_t *v = &layout->visuals[l->visual_start + i];
      if (b - 1 >= v->start && b - 1 < v->end) {
        pick = v;
        break;
      }
    }
  }

  if (!pick) {
    for (u32 i = 0; i < l->visual_count; i++) {
      const cheese_text_visual_t *v = &layout->visuals[l->visual_start + i];
      if (b >= v->start && b < v->end) {
        pick = v;
        break;
      }
    }
  }

  if (!pick) {
    for (u32 i = 0; i < l->visual_count; i++) {
      const cheese_text_visual_t *v = &layout->visuals[l->visual_start + i];
      if (b == v->end) {
        pick = v;
        break;
      }
    }
  }

  if (!pick && l->visual_count > 0)
    pick = &layout->visuals[l->visual_start + l->visual_count - 1];

  if (!pick)
    return 0.0f;

  f32 offset = layout->advances[b] - layout->advances[pick->start];
  return (pick->level & 1) ? pick->x + pick->width - offset : pick->x + offset;
}

u32 cheese_text_layout_caret_at(const cheese_text_layout_t *layout, u32 line,
                                f32 local) {
  if (!layout || !layout->advances || line >= layout->line_count)
    return 0;

  const cheese_text_line_t *l = &layout->lines[line];
  const cheese_text_visual_t *pick = null;

  for (u32 i = 0; i < l->visual_count; i++) {
    const cheese_text_visual_t *v = &layout->visuals[l->visual_start + i];
    b32 last = i + 1 == l->visual_count;

    if (i > 0) {
      const cheese_text_visual_t *before =
          &layout->visuals[l->visual_start + i - 1];
      if (local == v->x && before->x + before->width == v->x) {
        pick = before;
        break;
      }
    }

    if (local >= v->x && (local < v->x + v->width || last)) {
      pick = v;
      break;
    }
  }

  if (!pick) {
    if (l->visual_count == 0 || !layout->visuals)
      return l->start;

    const cheese_text_visual_t *first = &layout->visuals[l->visual_start];
    const cheese_text_visual_t *last =
        &layout->visuals[l->visual_start + l->visual_count - 1];

    if (local < 0.0f)
      return (first->level & 1) ? first->end : first->start;

    return (last->level & 1) ? last->start : last->end;
  }

  f32 prev = 0.0f;
  u32 i = pick->start;

  while (i < pick->end) {
    u32 next = cheese_utf8_next(layout->text, pick->end, i);
    f32 w = layout->advances[next] - layout->advances[pick->start];
    f32 d =
        (pick->level & 1) ? pick->width - (local - pick->x) : local - pick->x;

    if (d < (prev + w) * 0.5f)
      break;

    prev = w;
    i = next;
  }

  return i;
}

u32 cheese_text_layout_visual_step(const cheese_text_layout_t *layout, u32 line,
                                   u32 byte, i32 step) {
  if (!layout || !layout->advances || line >= layout->line_count || step == 0)
    return byte;

  const cheese_text_line_t *l = &layout->lines[line];
  if (l->visual_count == 0)
    return byte;

  const cheese_text_visual_t *v = &layout->visuals[l->visual_start];
  u32 index = 0;

  if (byte > l->start) {
    for (u32 i = 0; i < l->visual_count; i++) {
      const cheese_text_visual_t *c = &layout->visuals[l->visual_start + i];
      if (byte - 1 >= c->start && byte - 1 < c->end) {
        v = c;
        index = i;
        break;
      }
    }
  }

  i32 dir = (v->level & 1) ? -step : step;
  u32 next = dir < 0 ? cheese_utf8_prev(layout->text, byte)
                     : cheese_utf8_next(layout->text, v->end, byte);

  if (next != byte && next >= v->start && next <= v->end)
    return next;

  i32 adjacent = (i32)index + step;
  if (adjacent < 0 || adjacent >= (i32)l->visual_count)
    return byte;

  const cheese_text_visual_t *w =
      &layout->visuals[l->visual_start + (u32)adjacent];
  if (step > 0)
    return (w->level & 1) ? w->end : w->start;

  return (w->level & 1) ? w->start : w->end;
}
