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

//
//
//

/**
 * @brief Decode one UTF-8 codepoint.
 * @details An invalid or truncated sequence decodes as U+FFFD and consumes one
 * byte, so the walk always advances.
 *
 * @param s The bytes to decode.
 * @param avail Bytes available from @p s.
 * @param units Receives the number of bytes consumed.
 *
 * @return The decoded codepoint.
 */
static u32 cheese_text_decode(const u8 *s, u32 avail, u32 *units) {
  u32 lead = s[0];
  u32 need;
  u32 cp;
  u32 min;

  if (lead < 0x80) {
    *units = 1;
    return lead;
  }

  if ((lead & 0xE0) == 0xC0) {
    need = 1;
    cp = lead & 0x1F;
    min = 0x80;
  } else if ((lead & 0xF0) == 0xE0) {
    need = 2;
    cp = lead & 0x0F;
    min = 0x800;
  } else if ((lead & 0xF8) == 0xF0) {
    need = 3;
    cp = lead & 0x07;
    min = 0x10000;
  } else {
    *units = 1;
    return 0xFFFD;
  }

  if (1 + need > avail) {
    *units = 1;
    return 0xFFFD;
  }

  for (u32 k = 1; k <= need; k++) {
    if ((s[k] & 0xC0) != 0x80) {
      *units = 1;
      return 0xFFFD;
    }

    cp = (cp << 6) | (s[k] & 0x3F);
  }

  if (cp < min || cp > 0x10FFFF) {
    *units = 1;
    return 0xFFFD;
  }

  *units = need + 1;
  return cp;
}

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
    u32 cp = cheese_text_decode(s + i, len - i, &units);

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
    u32 cp = cheese_text_decode((const u8 *)s + i, len - i, &units);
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
    u32 cp = cheese_text_decode((const u8 *)s + i, len - i, &units);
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

f32 cheese_text_line_height(const cheese_t *cheese, const cheese_style_t *style,
                            const cheese_font_t *font) {
  if (!font)
    return 0.0f;

  cheese_font_t *mutable_font = (cheese_font_t *)font;
  u32 prev = cheese_font_get_size(mutable_font);
  f32 prev_weight = cheese_font_get_weight(mutable_font);
  b32 prev_italic = cheese_font_is_italic(mutable_font);
  u32 target = (style && style->font_size) ? style->font_size
                                           : mutable_font->default_size;
  cheese_font_set_style(mutable_font, target,
                        cheese_text_weight(cheese, style, prev_weight),
                        cheese_text_italic(cheese, style, prev_italic));

  f32 natural = mutable_font->active_variant
                    ? (f32)mutable_font->active_variant->line_height
                    : 0.0f;
  f32 result = natural;
  if (cheese && style && natural > 0.0f) {
    f32 multiplier = cheese_style_prop_get_f32(
        style, cheese->core_props.text_line_height, 1.0f);
    if (multiplier > 0.0f)
      result = natural * multiplier;
  }

  cheese_font_set_style(mutable_font, prev, prev_weight, prev_italic);
  return result;
}

f32 cheese_text_baseline_offset(const cheese_t *cheese,
                                const cheese_style_t *style,
                                const cheese_font_t *font) {
  if (!font)
    return 0.0f;

  f32 offset = cheese_text_line_height(cheese, style, font) * 0.75f;

  cheese_font_t *mutable_font = (cheese_font_t *)font;
  u32 prev = cheese_font_get_size(mutable_font);
  f32 prev_weight = cheese_font_get_weight(mutable_font);
  b32 prev_italic = cheese_font_is_italic(mutable_font);
  u32 target = (style && style->font_size) ? style->font_size
                                           : mutable_font->default_size;
  cheese_font_set_style(mutable_font, target,
                        cheese_text_weight(cheese, style, prev_weight),
                        cheese_text_italic(cheese, style, prev_italic));
  f32 ascent = mutable_font->active_variant
                   ? (f32)mutable_font->active_variant->ascender
                   : 0.0f;
  cheese_font_set_style(mutable_font, prev, prev_weight, prev_italic);

  return ascent > offset ? ascent : offset;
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

f32 cheese_text_measure(const cheese_t *cheese, const cheese_style_t *style,
                        const cheese_font_t *font, const string *text) {
  if (!font)
    return 0.0f;

  cheese_font_t *mutable_font = (cheese_font_t *)font;
  u32 prev_size = cheese_font_get_size(mutable_font);
  f32 prev_weight = cheese_font_get_weight(mutable_font);
  b32 prev_italic = cheese_font_is_italic(mutable_font);
  u32 target = (style && style->font_size) ? style->font_size
                                           : mutable_font->default_size;

  cheese_font_set_style(mutable_font, target,
                        cheese_text_weight(cheese, style, prev_weight),
                        cheese_text_italic(cheese, style, prev_italic));

  f32 old = mutable_font->metric_letter_spacing;
  mutable_font->metric_letter_spacing =
      cheese_text_letter_spacing(cheese, style);

  cheese_text_direction_t direction =
      cheese_text_direction(cheese, style, CHEESE_TEXT_DIRECTION_AUTO);

  f32 width;
  if (direction == CHEESE_TEXT_DIRECTION_RTL ||
      (direction == CHEESE_TEXT_DIRECTION_AUTO && text &&
       cheese_text_has_bidi((const cstr *)text->base, (u32)text->len))) {
    cheese_text_layout_t *layout =
        cheese_text_layout((cheese_t *)cheese, mutable_font,
                           text ? (const cstr *)text->base : null,
                           text ? (u32)text->len : 0, 0.0f, direction);
    width = layout->width;
  } else {
    width = cheese_font_measure_text(font, text);
  }

  mutable_font->metric_letter_spacing = old;

  cheese_font_set_style(mutable_font, prev_size, prev_weight, prev_italic);
  return width;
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
