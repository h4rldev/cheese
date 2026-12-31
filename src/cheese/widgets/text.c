/***********************************/

#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/anim.h>
#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/layout.h>
#include <cheese/core/scroll.h>
#include <cheese/core/selection.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>
#include <cheese/core/utf8.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/internal.h>
#include <cheese/render/text.h>

#include <cheese/widgets/text.h>
#include <cheese/widgets/widget.h>

/***********************************/

#define CHEESE_TEXT_INPUT_PAD_X 6.0f
#define CHEESE_TEXT_INPUT_PAD_Y 4.0f
#define CHEESE_TEXT_CARET_INSET 1.0f
#define CHEESE_TEXT_CARET_GAP 1.0f

#define CHEESE_TEXT_UNDO_COALESCE 0.5f

typedef struct {
  cheese_t *cheese;
  cheese_text_input_t *state;
  cheese_font_t *font;

  const cheese_style_t *style;
  cheese_text_style_snapshot_t text_style;

  cheese_value_t scroll;
  const cstr *cur;
  u32 len;

  cheese_text_line_t *lines;
  u32 line_count;

  const cheese_text_layout_t *layout;

  u32 caret_b;
  u32 caret_line;

  u32 first_line;
  u32 last_line;

  f32 x, y;
  f32 pad_left, pad_top;
  f32 inner_w, inner_h;
  f32 line_height;

  f32 scroll_x, scroll_y;

  b32 multiline;
  b32 wrap;
  b32 editing;
  b32 follow_caret;

  cheese_color_t bg;
  cheese_color_t text_color;
  cheese_color_t sel_color;
} cheese_text_draw_t;

//
//
//

typedef struct {
  cheese_t *cheese;
  cheese_font_t *font;
  cheese_text_style_snapshot_t text_style;

  const cstr *buf;
  u32 len;

  cheese_text_line_t *lines;
  u32 line_count;

  const cheese_text_layout_t *layout;

  f32 x, y;
  f32 pad_left, pad_top;
  f32 line_height;

  f32 scroll_x, scroll_y;
  f32 wrap_w;
} cheese_text_ctx_t;

//
//
//

static u32 text_prop_caret_color;
static u32 text_prop_caret_width;
static u32 text_prop_caret_style;
static u32 text_prop_caret_blink;
static u32 text_prop_selection_color;
static u32 text_prop_placeholder_color;
static u32 text_prop_caret_inset;
static u32 text_prop_caret_gap;
static u32 text_prop_caret_min_height;
static u32 text_prop_caret_fallback_width;
static u32 text_prop_mask_char;
static u32 text_prop_preedit_underline;
static u32 text_prop_preedit_active_scale;
static u32 text_prop_scroll_step;
static u32 text_prop_undo_coalesce;
static u32 text_prop_auto_lines;
static u32 text_prop_auto_min_width;

/**
 * @brief Register the text field's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_text_props(cheese_t *cheese) {
  if (text_prop_caret_color)
    return;

  text_prop_caret_color = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_COLOR, CHEESE_PROP_COLOR);
  text_prop_caret_width = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_WIDTH, CHEESE_PROP_F32);
  text_prop_caret_style = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_STYLE, CHEESE_PROP_U32);
  text_prop_caret_blink = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_BLINK, CHEESE_PROP_F32);
  text_prop_selection_color = cheese_style_prop_register(
      cheese, "text/selection/color", CHEESE_PROP_COLOR);
  text_prop_placeholder_color = cheese_style_prop_register(
      cheese, "text/placeholder/color", CHEESE_PROP_COLOR);
  text_prop_caret_inset = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_INSET, CHEESE_PROP_F32);
  text_prop_caret_gap = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_GAP, CHEESE_PROP_F32);
  text_prop_caret_min_height = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_MIN_HEIGHT, CHEESE_PROP_F32);
  text_prop_caret_fallback_width = cheese_style_prop_register(
      cheese, CHEESE_PROP_CARET_FALLBACK_WIDTH, CHEESE_PROP_F32);
  text_prop_mask_char = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_MASK_CHAR, CHEESE_PROP_U32);
  text_prop_preedit_underline = cheese_style_prop_register(
      cheese, CHEESE_PROP_PREEDIT_UNDERLINE, CHEESE_PROP_F32);
  text_prop_preedit_active_scale = cheese_style_prop_register(
      cheese, CHEESE_PROP_PREEDIT_ACTIVE_SCALE, CHEESE_PROP_F32);
  text_prop_scroll_step = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_SCROLL_STEP, CHEESE_PROP_F32);
  text_prop_undo_coalesce = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_UNDO_COALESCE, CHEESE_PROP_F32);
  text_prop_auto_lines = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_AUTO_LINES, CHEESE_PROP_F32);
  text_prop_auto_min_width = cheese_style_prop_register(
      cheese, CHEESE_PROP_TEXT_AUTO_MIN_WIDTH, CHEESE_PROP_F32);
}

//
//
//

/**
 * @brief Measure a byte range of field text with a style snapshot.
 * @param cheese The cheese context.
 * @param style The text style snapshot.
 * @param font The font to measure with.
 * @param s The UTF-8 bytes.
 * @param len The byte length.
 * @return The measured width in logical pixels.
 */
static f32 cheese_text_field_width(cheese_t *cheese,
                                   const cheese_text_style_snapshot_t *style,
                                   cheese_font_t *font, const cstr *s,
                                   u32 len) {
  if (!font || !s || len == 0)
    return 0.0f;

  string slice = string_slice_from_cstr((u8 *)s, len);
  return cheese_text_style_measure(cheese, style, font, &slice);
}

//
//
//

/**
 * @brief Clamp a byte offset to the field's current length.
 *
 * @param ctx The field context.
 * @param at The requested offset.
 *
 * @return The clamped offset.
 */
static u32 cheese_text_ctx_clamp(const cheese_text_ctx_t *ctx, u32 at) {
  return at > ctx->len ? ctx->len : at;
}

//
//
//

/**
 * @brief Map a screen y to the field's line index.
 *
 * @param ud The `cheese_text_ctx_t`.
 * @param y The screen y.
 *
 * @return The line index, clamped to the field's lines.
 */

static u32 cheese_text_ctx_line_of(void *ud, f32 y) {
  cheese_text_ctx_t *ctx = ud;

  if (!ctx || ctx->line_count == 0)
    return 0;

  f32 lh = ctx->line_height > 0.0f ? ctx->line_height : 1.0f;
  f32 local = (y - (ctx->y + ctx->pad_top) + ctx->scroll_y) / lh;

  if (local < 0.0f)
    return 0;

  u32 line = (u32)local;
  return line < ctx->line_count ? line : ctx->line_count - 1;
}

//
//
//

/**
 * @brief Map a screen x on a line to the nearest caret offset.
 *
 * @param ud The `cheese_text_ctx_t`.
 * @param line The line index.
 * @param x The screen x.
 *
 * @return The byte offset.
 */
static u32 cheese_text_ctx_caret_from_x(void *ud, u32 line, f32 x) {
  cheese_text_ctx_t *ctx = ud;

  if (!ctx || !ctx->font || !ctx->lines || line >= ctx->line_count)
    return 0;

  if (ctx->layout)
    return cheese_text_layout_caret_at(
        ctx->layout, line, x - (ctx->x + ctx->pad_left) + ctx->scroll_x);

  return cheese_text_style_caret_from_x(
      ctx->cheese, &ctx->text_style, ctx->font, ctx->buf,
      ctx->lines[line].start, ctx->lines[line].end,
      x - (ctx->x + ctx->pad_left) + ctx->scroll_x);
}

//
//
//

/**
 * @brief Move a caret offset by one character, word, or line.
 *
 * @param ud The `cheese_text_ctx_t`.
 * @param offset The starting byte offset.
 * @param direction Negative for backwards, positive for forwards.
 * @param unit The movement unit.
 *
 * @return The moved byte offset.
 */

static u32 cheese_text_ctx_caret_move(void *ud, u32 offset, i32 direction,
                                      cheese_text_unit_t unit) {
  cheese_text_ctx_t *ctx = ud;

  if (!ctx)
    return offset;

  offset = cheese_text_ctx_clamp(ctx, offset);

  if (unit == CHEESE_TEXT_CHAR)
    return direction < 0 ? cheese_utf8_prev(ctx->buf, offset)
                         : cheese_utf8_next((cstr *)ctx->buf, ctx->len, offset);

  if (unit == CHEESE_TEXT_WORD)
    return direction < 0
               ? (u32)cheese_text_word_prev(ctx->buf, offset)
               : (u32)cheese_text_word_next(ctx->buf, ctx->len, offset);

  if (!ctx->font)
    return offset;

  u32 count = 0;
  cheese_text_line_t *lines = cheese_text_lines(
      ctx->cheese, ctx->font, ctx->buf, ctx->len, ctx->wrap_w, &count);
  if (!lines || count == 0)
    return offset;

  u32 line = cheese_text_line_of(lines, count, offset);
  return direction < 0 ? lines[line].start : lines[line].end;
}

//
//
//

/**
 * @brief Resolve an offset's caret rect in screen space.
 *
 * @param ud The `cheese_text_ctx_t`.
 * @param offset The byte offset.
 * @param out Filled with the caret rect.
 */

static void cheese_text_ctx_caret_rect(void *ud, u32 offset,
                                       cheese_rect_t *out) {
  cheese_text_ctx_t *ctx = ud;

  if (!out)
    return;

  *out = (cheese_rect_t){0, 0, 0, 0};

  if (!ctx || !ctx->font || !ctx->lines || ctx->line_count == 0)
    return;

  offset = cheese_text_ctx_clamp(ctx, offset);

  u32 line = cheese_text_line_of(ctx->lines, ctx->line_count, offset);
  const cheese_text_line_t *l = &ctx->lines[line];
  u32 rel = offset > l->start ? offset - l->start : 0;
  if (rel > l->end - l->start)
    rel = l->end - l->start;

  f32 px = ctx->layout
               ? cheese_text_layout_caret_x(ctx->layout, line, offset)
               : cheese_text_field_width(ctx->cheese, &ctx->text_style,
                                         ctx->font, ctx->buf + l->start, rel);

  out->x = (i32)(ctx->x + ctx->pad_left + px - ctx->scroll_x);
  out->y = (i32)(ctx->y + ctx->pad_top + (f32)line * ctx->line_height -
                 ctx->scroll_y);
  out->w =
      (u32)(ctx->line_height * 0.5f > 1.0f ? ctx->line_height * 0.5f : 1.0f);
  out->h = (u32)(ctx->line_height > 0.0f ? ctx->line_height : 1.0f);
}

//
//
//

/**
 * @brief Report a line's byte range.
 *
 * @param ud The `cheese_text_ctx_t`.
 * @param line The line index.
 * @param start Out: the line's first byte, or null.
 * @param end Out: the line's end byte, or null.
 */

static void cheese_text_ctx_line_range(void *ud, u32 line, u32 *start,
                                       u32 *end) {
  cheese_text_ctx_t *ctx = ud;
  u32 s = 0, e = 0;

  if (ctx && ctx->lines && line < ctx->line_count) {
    s = ctx->lines[line].start;
    e = ctx->lines[line].end;
  }

  if (start)
    *start = s;
  if (end)
    *end = e;
}

//
//
//

/**
 * @brief Report a line's full box in screen space.
 * @details A line's byte range can share its first byte with the previous
 * line's end, so a byte lookup cannot span a line; this resolves both edges
 * from the line's own index.
 *
 * @param userdata The @ref cheese_text_ctx_t.
 * @param line The line index.
 * @param 0ut Written with the line's box when @p line is in range.
 */
static void cheese_text_ctx_line_rect(void *userdata, u32 line,
                                      cheese_rect_t *out) {
  cheese_text_ctx_t *ctx = userdata;
  if (!ctx || !out || !ctx->lines || line >= ctx->line_count)
    return;

  const cheese_text_line_t *l = &ctx->lines[line];
  f32 x = ctx->x + ctx->pad_left - ctx->scroll_x;
  f32 y = ctx->y + ctx->pad_top + (f32)line * ctx->line_height - ctx->scroll_y;
  f32 a = 0.0f;
  f32 b = 0.0f;

  if (ctx->layout && line < ctx->layout->line_count && l->visual_count > 0) {
    /* A line's box is its visuals' extent: on a mixed line the caret at the
       logical end sits mid-line, so two caret positions cannot span it. */
    const cheese_text_visual_t *first = &ctx->layout->visuals[l->visual_start];
    const cheese_text_visual_t *last =
        &ctx->layout->visuals[l->visual_start + l->visual_count - 1];
    a = first->x;
    b = last->x + last->width;
  } else if (ctx->font) {
    b = cheese_text_field_width(ctx->cheese, &ctx->text_style, ctx->font,
                                ctx->buf + l->start, l->end - l->start);
  }

  out->x = (i32)(x + (a < b ? a : b));
  out->y = (i32)y;
  out->w = (u32)((a < b ? b - a : a - b) + 0.5f);
  out->h = (u32)ctx->line_height;
}

//
//
//

/**
 * @brief Fills a selection model over a field's current layout and buffer.
 * @param ctx   The field context the callbacks read.
 * @param model Out: the model to hand to the selection helpers.
 */
static void cheese_text_ctx_model(cheese_text_ctx_t *ctx,
                                  cheese_text_model_t *model) {
  *model = (cheese_text_model_t){
      .userdata = ctx,
      .len = ctx->len,
      .line_of = cheese_text_ctx_line_of,
      .line_rect = cheese_text_ctx_line_rect,
      .caret_from_x = cheese_text_ctx_caret_from_x,
      .caret_move = cheese_text_ctx_caret_move,
      .caret_rect = cheese_text_ctx_caret_rect,
      .line_range = cheese_text_ctx_line_range,
  };
}

//
//
//

/**
 * @brief Copy a byte range to the platform clipboard.
 *
 * @param cheese The cheese context.
 * @param buf The buffer.
 * @param s The range start, inclusive.
 * @param e The range end, exclusive.
 *
 * @return True when the range was non-empty and copied.
 */

static b32 cheese_text_copy_range(cheese_t *cheese, const cstr *buf, u32 s,
                                  u32 e) {
  if (s == e || !cheese->clipboard_set)
    return false;

  char *sel = arena_alloc(cheese->frame_arena, char, e - s + 1);
  memcpy(sel, buf + s, e - s);
  sel[e - s] = '\0';
  cheese->clipboard_set(cheese->clipboard_userdata, sel);
  return true;
}

//
//
//

/**
 * @brief Delete `[s, e)` from a buffer and re-terminate it.
 *
 * @param buf The buffer.
 * @param len In/out byte length.
 * @param s The range start, inclusive.
 * @param e The range end, exclusive.
 */

static void cheese_text_delete_range(cstr *buf, u32 *len, u32 s, u32 e) {
  memmove(buf + s, buf + e, *len - e);
  *len -= e - s;
  buf[*len] = '\0';
}

//
//
//

/** @brief Reads the state's selection, clamped to a buffer length. */
static void cheese_text_edit_sel(const cheese_text_input_t *state, u32 len,
                                 u32 *s, u32 *e) {
  u32 start = cheese_text_select_start(&state->select);
  u32 end = cheese_text_select_end(&state->select);

  if (end > len)
    end = len;
  if (start > end)
    start = end;

  *s = start;
  *e = end;
}

//
//
//

/**
 * @brief Collapse the selection to a byte offset and place the caret.
 *
 * @param state The field state.
 * @param buf The field's text.
 * @param at The byte offset to collapse to.
 */
static void cheese_text_edit_collapse(cheese_text_input_t *state,
                                      const cstr *buf, u32 at) {
  state->caret = (i32)cheese_utf8_count(buf, at);
  state->select.anchor = at;
  state->select.focus = at;
  state->select.active = true;
}

//
//
//

/**
 * @brief Insert UTF-8 text at a byte offset.
 * @details Sanitises newlines for single-line fields, clamps to the buffer
 * capacity, and trims a split trailing UTF-8 sequence.
 *
 * @param cheese The cheese context.
 * @param buf The buffer.
 * @param cap The buffer's capacity, including the terminator.
 * @param len In/out byte length.
 * @param caret The insertion byte offset.
 * @param text The text to insert.
 * @param text_len Its byte length.
 * @param multiline Whether newlines are kept.
 * @param out_caret Out: the byte offset after the inserted text, or null.
 *
 * @return True when text was inserted.
 */
static b32 cheese_text_insert_text(cheese_t *cheese, cstr *buf, u32 cap,
                                   u32 *len, u32 caret, const cstr *text,
                                   u32 text_len, b32 multiline,
                                   u32 *out_caret) {
  if (!cheese || !buf || !len || !text || text_len == 0)
    return false;

  u32 w = 0;
  char *clean = arena_alloc(cheese->frame_arena, char, (text_len + 1));

  for (u32 i = 0; i < text_len; i++) {
    char ch = text[i];
    if (!multiline && (ch == '\n' || ch == '\r'))
      continue;

    clean[w++] = ch;
  }

  clean[w] = '\0';

  u32 avail = cap > 0 ? cap - 1 : 0;
  if (avail > *len)
    avail -= *len;
  else
    avail = 0;

  if (w > avail)
    w = avail;
  while (w > 0 && ((u8)clean[w] & 0xC0) == 0x80)
    w--;

  if (w == 0)
    return false;

  memmove(buf + caret + w, buf + caret, *len - caret);
  memcpy(buf + caret, clean, w);

  *len += w;
  buf[*len] = '\0';
  if (out_caret)
    *out_caret = caret + w;

  return true;
}

//
//
//

/**
 * @brief Paste the clipboard at a caret offset.
 *
 * @param cheese The cheese context.
 * @param buf The buffer.
 * @param cap The buffer's capacity, including the terminator.
 * @param len In/out byte length.
 * @param caret The insertion byte offset.
 * @param multiline Whether newlines are kept.
 * @param out_caret Out: the byte offset after the pasted text, or null.
 *
 * @return True when text was inserted.
 */

static b32 cheese_text_paste_text(cheese_t *cheese, cstr *buf, u32 cap,
                                  u32 *len, u32 caret, b32 multiline,
                                  u32 *out_caret) {
  if (!cheese->clipboard_get)
    return false;

  const cstr *text = cheese->clipboard_get(cheese->clipboard_userdata);
  if (!text || !*text)
    return false;

  return cheese_text_insert_text(cheese, buf, cap, len, caret, text,
                                 (u32)strlen(text), multiline, out_caret);
}

//
//
//

/**
 * @brief Extra capacity to reserve for a Ctrl+V paste announced this frame.
 *
 * @param cheese The cheese context.
 *
 * @return The clipboard's byte length when a paste key is pending, else 0.
 */

static u32 cheese_text_paste_room(cheese_t *cheese) {
  if (!cheese->clipboard_get)
    return 0;

  b32 paste = false;
  for (u32 i = 0; i < cheese->key_event_count && !paste; i++) {
    const cheese_key_event_t *ev = &cheese->key_events[i];

    if (!(ev->mods & CHEESE_MOD_CTRL))
      continue;

    if (ev->key == CHEESE_KEY_V || ev->codepoint == 'v' || ev->codepoint == 'V')
      paste = true;
  }

  if (!paste)
    return 0;

  const cstr *text = cheese->clipboard_get(cheese->clipboard_userdata);
  return text ? (u32)strlen(text) : 0;
}

//
//
//

/**
 * @brief Push an undo snapshot, coalescing edits inside the timer window.
 * @details Older entries are dropped when the ring is full or the byte budget
 * is exhausted; a coalesced push replaces the current entry.
 *
 * @param state The field state owning the undo ring.
 * @param buf The pre-edit text.
 * @param len Its byte length.
 * @param caret The caret position in characters.
 * @param anchor The selection anchor in characters.
 * @param coalesce The coalescing window in seconds; 0 makes every edit its own
 * step.
 */
static void cheese_text_undo_push(cheese_text_input_t *state, const char *buf,
                                  u32 len, i32 caret, i32 anchor,
                                  f32 coalesce) {
  if (!state->undo_arena ||
      state->undo_bytes + len + 1 > CHEESE_TEXT_UNDO_BYTES)
    return;

  char *copy = arena_alloc(state->undo_arena, char, len + 1);
  memcpy(copy, buf, len);
  copy[len] = '\0';
  state->undo_bytes += len + 1;

  if (state->undo_count > 0 && state->undo_timer > 0.0f &&
      state->undo_pos > 0) {
    state->undo[state->undo_pos] =
        (cheese_text_undo_entry_t){copy, len, caret, anchor};
    state->undo_timer = coalesce;
    return;
  }

  u32 next = state->undo_count == 0 ? 0 : state->undo_pos + 1;
  if (next >= CHEESE_TEXT_UNDO_MAX) {
    memmove(&state->undo[0], &state->undo[1],
            sizeof(cheese_text_undo_entry_t) * (CHEESE_TEXT_UNDO_MAX - 1));
    state->undo_count = CHEESE_TEXT_UNDO_MAX - 1;
    if (state->undo_pos > 0)
      state->undo_pos--;
    next = state->undo_count;
  }

  state->undo[next] = (cheese_text_undo_entry_t){copy, len, caret, anchor};
  state->undo_pos = next;
  state->undo_count = next + 1;
  state->undo_timer = coalesce;
}

//
//
//

/**
 * @brief Seed the undo ring with the pre-edit text on the first edit.
 *
 * @param state The field state.
 * @param buf The current text.
 * @param len Its byte length.
 * @param coalesce The coalescing window in seconds.
 */
static void cheese_text_undo_seed(cheese_text_input_t *state, const char *buf,
                                  u32 len, f32 coalesce) {
  if (state->undo_arena && state->undo_count == 0) {
    u32 anchor =
        state->select.active
            ? state->select.anchor
            : cheese_utf8_offset(buf, len, (u32)htils_max(0, state->caret));
    cheese_text_undo_push(state, buf, len, state->caret,
                          (i32)cheese_utf8_count(buf, anchor), coalesce);
  }
}

//
//
//

/**
 * @brief Restore the snapshot at the current undo position and select it.
 *
 * @param state The field state.
 * @param buf The buffer to overwrite.
 * @param cap The buffer's capacity, including the terminator.
 * @param len Out: the restored byte length.
 */
static void cheese_text_undo_apply(cheese_text_input_t *state, cstr *buf,
                                   u32 cap, u32 *len) {
  const cheese_text_undo_entry_t *entry = &state->undo[state->undo_pos];
  u32 avail = cap > 0 ? cap - 1 : 0;
  u32 n = htils_min(entry->len, avail);

  memcpy(buf, entry->text, n);
  buf[n] = '\0';
  *len = n;
  state->caret = entry->caret;
  state->select.anchor =
      cheese_utf8_offset(buf, n, (u32)htils_max(0, entry->anchor));
  state->select.focus =
      cheese_utf8_offset(buf, n, (u32)htils_max(0, entry->caret));
  state->select.active = true;
}

//
//
//

/**
 * @brief Map a byte offset on a line to its screen x.
 * @details Uses the run's bidirectional layout when it has one, so a caret in
 * right-to-left text sits at the offset's visual position; otherwise the
 * line's left-to-right prefix width is used.
 *
 * @param draw The text draw state.
 * @param line The line index.
 * @param byte The byte offset within the buffer.
 *
 * @return The screen x of the offset's caret.
 */

static f32 cheese_text_byte_x(const cheese_text_draw_t *draw, u32 line,
                              u32 byte) {
  const cheese_text_line_t *l = &draw->lines[line];
  u32 rel = byte > l->start ? byte - l->start : 0;
  if (rel > l->end - l->start)
    rel = l->end - l->start;

  f32 px = draw->layout
               ? cheese_text_layout_caret_x(draw->layout, line, byte)
               : cheese_text_field_width(draw->cheese, &draw->text_style,
                                         draw->font, draw->cur + l->start, rel);

  return draw->x + draw->pad_left + px - draw->scroll_x;
}

//
//
//

/**
 * @brief Scroll a field's horizontal offset by this frame's wheel input.
 * @details Mirrors @ref cheese_scroll_wheel for the field's own @c scroll_x,
 * which is a plain float rather than a bound value, so a horizontal notch
 * moves the view and is consumed. A move records @c h_scrolled so the caret
 * follow does not undo it until the caret itself moves.
 *
 * @param cheese The cheese context.
 * @param state The field state.
 * @param max The largest horizontal offset the content allows; negative counts
 * as 0.
 * @param step How far one wheel notch moves the view, in logical pixels.
 */
static void cheese_text_wheel_x(cheese_t *cheese, cheese_text_input_t *state,
                                f32 max, f32 step) {
  if (cheese->wheel_consumed || cheese->scroll_x == 0.0f || max <= 0.0f)
    return;

  f32 wanted = state->scroll_x + cheese->scroll_x * step;
  f32 desired = htils_min(max, htils_max(0.0f, wanted));
  if (desired != state->scroll_x) {
    state->scroll_x = desired;
    state->h_scrolled = true;
    cheese->wheel_consumed = true;
  }
}

//
//
//

/**
 * @brief Keep the caret and visible line window inside the scrolled view.
 *
 * @param draw The text draw state.
 */
static void cheese_text_fit_scroll(cheese_text_draw_t *draw) {
  if (draw->state && !draw->wrap) {
    if (!draw->state->h_scrolled) {
      const cheese_text_line_t *line = &draw->lines[draw->caret_line];

      f32 caret_px =
          draw->layout
              ? cheese_text_layout_caret_x(draw->layout, draw->caret_line,
                                           draw->caret_b)
              : cheese_text_field_width(draw->cheese, &draw->text_style,
                                        draw->font, draw->cur + line->start,
                                        draw->caret_b - line->start);
      f32 line_w = draw->layout
                       ? line->width
                       : cheese_text_field_width(
                             draw->cheese, &draw->text_style, draw->font,
                             draw->cur + line->start, line->end - line->start);

      if (caret_px - draw->state->scroll_x > draw->inner_w)
        draw->state->scroll_x = caret_px - draw->inner_w;

      if (caret_px - draw->state->scroll_x < 0.0f)
        draw->state->scroll_x = caret_px;

      if (line_w <= draw->inner_w)
        draw->state->scroll_x = 0.0f;
    }

    f32 max_x = draw->layout
                    ? htils_max(0.0f, draw->layout->width - draw->inner_w)
                    : 0.0f;
    draw->state->scroll_x =
        htils_min(htils_max(0.0f, draw->state->scroll_x), max_x);
    draw->scroll_x = draw->state->scroll_x;
  }

  if (draw->state) {
    draw->state->content_w = draw->layout ? draw->layout->width : 0.0f;
    draw->state->viewport_w = draw->inner_w;
  }

  if (draw->state && draw->multiline) {
    f32 content_h = (f32)draw->line_count * draw->line_height;
    f32 max_scroll = htils_max(0.0f, content_h - draw->inner_h);

    if (max_scroll > 0.0f && !draw->scroll.state)
      cheese_log_warn_once(
          "cheese_text_input: %.0fpx of content in a %.0fpx viewport with no "
          "bound scroll value; the field can not scroll",
          content_h, draw->inner_h);

    f32 caret_top = (f32)draw->caret_line * draw->line_height;
    if (draw->follow_caret) {
      if (caret_top < draw->scroll_y)
        draw->scroll_y = caret_top;

      if (caret_top + draw->line_height > draw->scroll_y + draw->inner_h)
        draw->scroll_y = caret_top + draw->line_height - draw->inner_h;
    }

    draw->scroll_y = htils_min(max_scroll, htils_max(0.0f, draw->scroll_y));

    draw->state->content_h = content_h;
    draw->state->viewport_h = draw->inner_h;
  }
}

//
//
//

/**
 * @brief Clamps the draw's line range to the lines inside the viewport.
 * @details Sets @c first_line / @c last_line so the glyph and selection loops
 * skip lines scrolled out of view. Keeps a two-line margin past the bottom
 * edge for a partially visible line and the one after it.
 *
 * @param draw The text draw state; its line range is updated in place.
 *
 * @pre @p draw has a valid @c line_count, @c line_height, @c scroll_y, and @c
 * inner_h.
 */
static void cheese_text_visible_lines(cheese_text_draw_t *draw) {
  draw->first_line = 0;
  draw->last_line = draw->line_count;

  if (draw->line_height <= 0.0f)
    return;

  if (draw->scroll_y > 0.0f) {
    u32 first = (u32)(draw->scroll_y / draw->line_height);
    draw->first_line = htils_min(first, draw->line_count);
  }

  u32 last = (u32)((draw->scroll_y + draw->inner_h) / draw->line_height) + 2;
  draw->last_line = htils_min(last, draw->line_count);
}

//
//
//

/**
 * @brief Place the baseline of one line inside the field's content box.
 *
 * @details A line advances by @c line_height, but when the font's ascent is
 * taller than three quarters of that box the first line's glyph tops would sit
 * above the content clip and be cut; the offset is the larger of the two.
 *
 * @param draw The text draw state.
 * @param line The line index.
 *
 * @return The screen y of the line's baseline.
 *
 * @pre @p draw has a valid @c font.
 */
static f32 cheese_text_baseline(const cheese_text_draw_t *draw, u32 line) {
  f32 offset = cheese_text_style_baseline_offset(draw->cheese,
                                                 &draw->text_style, draw->font);

  return draw->y + draw->pad_top + (f32)line * draw->line_height + offset -
         draw->scroll_y;
}

//
//
//

/**
 * @brief Draw the placeholder when the field is empty.
 *
 * @param draw The text draw state.
 */

static void cheese_text_draw_placeholder(const cheese_text_draw_t *draw) {
  if (draw->len != 0 || !draw->state || !draw->state->placeholder)
    return;

  string_slice hint = string_slice_from_cstr((u8 *)draw->state->placeholder,
                                             strlen(draw->state->placeholder));

  cheese_color_t hint_fallback =
      cheese_color_lerp(draw->text_color, draw->bg, 0.55f);
  cheese_color_t hint_color = cheese_style_prop_get_color(
      draw->style, text_prop_placeholder_color, hint_fallback);

  cheese_draw_text(draw->cheese, draw->x + draw->pad_left - draw->scroll_x,
                   cheese_text_baseline(draw, 0), &hint, draw->font, hint_color,
                   1.0f);
}

//
//
//

/**
 * @brief Draw the visible lines of a field.
 *
 * @param draw The text draw state.
 */
static void cheese_text_draw_glyphs(const cheese_text_draw_t *draw) {
  for (u32 i = draw->first_line; i < draw->last_line; i++) {
    if (draw->lines[i].end <= draw->lines[i].start)
      continue;

    string_slice line =
        string_slice_from_cstr((u8 *)draw->cur + draw->lines[i].start,
                               draw->lines[i].end - draw->lines[i].start);
    f32 tx = draw->x + draw->pad_left - draw->scroll_x;
    f32 ty = cheese_text_baseline(draw, i);

    if (draw->layout) {
      const cheese_text_line_t *l = &draw->lines[i];
      for (u32 v = 0; v < l->visual_count; v++) {
        const cheese_text_visual_t *vis =
            &draw->layout->visuals[l->visual_start + v];
        string_slice run = string_slice_from_cstr((u8 *)draw->cur + vis->start,
                                                  vis->end - vis->start);
        cheese_draw_text_ex(draw->cheese, tx + vis->x, ty, &run, draw->font,
                            draw->text_color, 1.0f,
                            (vis->level & 1) ? CHEESE_TEXT_DIRECTION_RTL
                                             : CHEESE_TEXT_DIRECTION_LTR);
      }
      continue;
    }

    cheese_draw_text(draw->cheese, tx, ty, &line, draw->font, draw->text_color,
                     1.0f);
  }
}

//
//
//

/**
 * @brief Right-align the base-RTL lines of a field's layout.
 * @details A layout places every line at x 0, so a base-RTL line, whose logical
 * start is its right edge hangs left. Shifting such a line's visuals by the
 * distance to the inner box's right edge puts the glyphs, the caret, the
 * selection highlight, the preedit underline and the click mapping in one
 * coordinate space, with no per-call-site offset.
 *
 * @param layout The field's layout, shifted in place.
 * @param inner_w The field's inner content width.
 *
 * @pre @p layout is the field's own, rebuilt each frame.
 */
static void cheese_text_field_align(cheese_text_layout_t *layout, f32 inner_w) {
  if (!layout)
    return;

  for (u32 i = 0; i < layout->line_count; i++) {
    const cheese_text_line_t *l = &layout->lines[i];
    if (l->base != CHEESE_TEXT_DIRECTION_RTL)
      continue;

    f32 shift = inner_w - l->width;
    if (shift <= 0.0f)
      continue;

    for (u32 v = 0; v < l->visual_count; v++)
      layout->visuals[l->visual_start + v].x += shift;
  }
}

//
//
//

/**
 * @brief Draw the caret at the current selection focus.
 * @details Draws through the `text/caret` part style so `bg/paint`, opacity,
 * and the caret geometry props reach the caret.
 *
 * @param draw The text draw state.
 */
static void cheese_text_draw_caret(const cheese_text_draw_t *draw) {
  if (!draw->editing || !draw->state || draw->state->readonly)
    return;

  cheese_text_props(draw->cheese);

  cheese_style_t caret_style = *draw->style;
  cheese_style_set_shadow_inherit(draw->cheese, &caret_style);
  cheese_style_set_corner_radii(&caret_style, 0.0f, 0.0f, 0.0f, 0.0f);
  caret_style.bg_color = 0;
  cheese_style_apply_class(draw->cheese, &caret_style, CHEESE_CLASS_TEXT_CARET);
  cheese_color_t caret_color =
      cheese_style_prop_get_color(&caret_style, text_prop_caret_color, 0);
  if (caret_color == 0)
    caret_color =
        caret_style.bg_color ? caret_style.bg_color : draw->text_color;
  f32 caret_alpha = cheese_style_get_opacity(draw->cheese, &caret_style);

  f32 caret_w =
      cheese_style_prop_get_f32(&caret_style, text_prop_caret_width, 1.5f);
  u32 caret_shape = cheese_style_prop_get_u32(
      &caret_style, text_prop_caret_style, CHEESE_TEXT_CARET_BAR);
  /* 1 s is the conventional cycle; `0` is the explicit opt-out. */
  f32 blink =
      cheese_style_prop_get_f32(&caret_style, text_prop_caret_blink, 1.0f);

  b32 caret_on = true;
  if (blink > 0.0f) {

    draw->state->caret_time += cheese_delta_time(draw->cheese);
    if (draw->state->caret_time >= blink)
      draw->state->caret_time -= blink;

    caret_on = draw->state->caret_time < blink * 0.5f;
    cheese_request_frame(draw->cheese);
  }

  if (!caret_on)
    return;

  f32 cx = cheese_text_byte_x(draw, draw->caret_line, draw->caret_b);
  f32 cy = draw->y + draw->pad_top + (f32)draw->caret_line * draw->line_height -
           draw->scroll_y;

  f32 caret_gap = cheese_style_prop_get_f32(&caret_style, text_prop_caret_gap,
                                            CHEESE_TEXT_CARET_GAP);
  if (caret_gap < 0.0f)
    caret_gap = 0.0f;
  f32 gap = 0.0f;
  if (caret_shape == CHEESE_TEXT_CARET_BAR &&
      draw->caret_b > draw->lines[draw->caret_line].start) {
    b32 rtl = draw->layout && draw->layout->lines[draw->caret_line].base ==
                                  CHEESE_TEXT_DIRECTION_RTL;
    gap = rtl ? -caret_gap : caret_gap;
  }

  f32 limit = draw->x + draw->pad_left + draw->inner_w - caret_w - gap;
  if (cx > limit)
    cx = limit;

  u32 next = cheese_utf8_next(draw->cur, draw->len, draw->caret_b);
  f32 cell_w;
  f32 cell_x = cx;

  if (draw->layout) {
    f32 a = cheese_text_layout_caret_x(draw->layout, draw->caret_line,
                                       draw->caret_b);
    f32 b = cheese_text_layout_caret_x(draw->layout, draw->caret_line, next);
    cell_w = b > a ? b - a : a - b;
    if (b < a)
      cell_x += b - a;
  } else {
    cell_w = cheese_text_field_width(draw->cheese, &draw->text_style,
                                     draw->font, draw->cur + draw->caret_b,
                                     next - draw->caret_b);
  }

  if (cell_w <= 0.0f) {
    f32 fallback = cheese_style_prop_get_f32(
        &caret_style, text_prop_caret_fallback_width, -1.0f);
    cell_w = fallback >= 0.0f ? fallback : draw->line_height * 0.5f;
  }

  if (caret_shape == CHEESE_TEXT_CARET_BLOCK)
    cheese_draw_bg(draw->cheese, &caret_style, cell_x, cy, cell_w,
                   draw->line_height, caret_color, 0, caret_alpha);

  else if (caret_shape == CHEESE_TEXT_CARET_UNDERLINE)
    cheese_draw_bg(draw->cheese, &caret_style, cell_x,
                   cy + draw->line_height - caret_w, cell_w, caret_w,
                   caret_color, 0, caret_alpha);

  else {
    f32 inset = cheese_style_prop_get_f32(&caret_style, text_prop_caret_inset,
                                          CHEESE_TEXT_CARET_INSET);
    if (inset < 0.0f)
      inset = 0.0f;
    f32 min_h = cheese_style_prop_get_f32(&caret_style,
                                          text_prop_caret_min_height, 1.0f);
    if (min_h < 0.0f)
      min_h = 0.0f;
    f32 bar_h = draw->line_height - inset * 2.0f;
    if (bar_h < min_h) {
      inset = 0.0f;
      bar_h = draw->line_height;
    }

    cheese_draw_bg(draw->cheese, &caret_style, cx + gap, cy + inset, caret_w,
                   bar_h, caret_color, 0, caret_alpha);
  }
}

//
//
//

/**
 * @brief Anchors the IME candidate window at the caret.
 * @details Called every editing frame, before the caret draw (which may be
 * blinking off). Returns early for readonly, masked, or ime-disabled fields.
 *
 * @param draw The text draw state.
 */
static void cheese_text_request_ime(const cheese_text_draw_t *draw) {
  if (!draw->editing || !draw->state || draw->state->readonly ||
      draw->state->masked || draw->state->ime_disabled)
    return;

  f32 cx = cheese_text_byte_x(draw, draw->caret_line, draw->caret_b);
  f32 cy = draw->y + draw->pad_top + (f32)draw->caret_line * draw->line_height -
           draw->scroll_y;
  f32 w = htils_max(1.0f, draw->line_height * 0.5f);

  cheese_ime_request(draw->cheese, cx, cy, w, draw->line_height);
}

//
//
//

/**
 * @brief Underline a logical byte range on one line.
 * @details With a bidirectional layout the range is underlined per visual
 * intersection, so a right-to-left range keeps its visual order; otherwise it
 * is one rectangle between the range's two byte positions.
 *
 * @param draw The text draw state.
 * @param style The resolved part style to draw with.
 * @param line The line index.
 * @param from The range's first byte.
 * @param to The range's end byte, exclusive.
 * @param y The underline's top.
 * @param h The underline's height.
 * @param color The underline color.
 * @param alpha The underline opacity.
 */
static void cheese_text_underline(const cheese_text_draw_t *draw,
                                  const cheese_style_t *style, u32 line,
                                  u32 from, u32 to, f32 y, f32 h,
                                  cheese_color_t color, f32 alpha) {
  if (from >= to)
    return;

  if (!draw->layout) {
    f32 sx = cheese_text_byte_x(draw, line, from);
    f32 ex = cheese_text_byte_x(draw, line, to);
    cheese_draw_bg(draw->cheese, style, sx, y, ex - sx, h, color, 0, alpha);
    return;
  }

  const cheese_text_line_t *l = &draw->lines[line];
  for (u32 v = 0; v < l->visual_count; v++) {
    const cheese_text_visual_t *vis =
        &draw->layout->visuals[l->visual_start + v];
    u32 s = htils_max(from, vis->start);
    u32 e = htils_min(to, vis->end);
    if (s >= e)
      continue;

    f32 a = cheese_text_byte_x(draw, line, s);
    f32 b = cheese_text_byte_x(draw, line, e);
    if (a > b) {
      f32 t = a;
      a = b;
      b = t;
    }

    cheese_draw_bg(draw->cheese, style, a, y, b - a, h, color, 0, alpha);
  }
}

//
//
//

/**
 * @brief Underlines the IME composition and accents its conversion range.
 * @details The composition glyphs are drawn by the normal text path; this
 * underlines the whole (possibly wrapped) composition and draws a thicker
 * underline in the selection color under the active conversion range
 * (cursor_begin..cursor_end), so the converting segment is marked without
 * painting over the text. Draws through the `text/preedit` part style so
 * `bg/paint`, `text/preedit/underline`, and `text/preedit/active_scale` reach
 * it. Returns early for readonly, masked, or ime-disabled fields.
 *
 * @param draw The text draw state.
 */
static void cheese_text_draw_preedit(const cheese_text_draw_t *draw) {
  if (!draw->editing || !draw->state || draw->state->readonly ||
      draw->state->masked || draw->state->ime_disabled ||
      !draw->cheese->preedit || draw->cheese->preedit_len == 0)
    return;

  u32 pre_len = draw->cheese->preedit_len;
  u32 pre_end_cursor = htils_min(draw->cheese->preedit_cursor_end, pre_len);
  u32 pre_begin_cursor =
      htils_min(draw->cheese->preedit_cursor_begin, pre_end_cursor);
  u32 pre_start = draw->caret_b - pre_end_cursor;
  u32 pre_end = pre_start + pre_len;
  u32 hl_start = pre_start + pre_begin_cursor;
  u32 hl_end = pre_start + pre_end_cursor;

  cheese_text_props(draw->cheese);
  cheese_style_t preedit_style = *draw->style;
  cheese_style_set_shadow_inherit(draw->cheese, &preedit_style);
  cheese_style_set_corner_radii(&preedit_style, 0.0f, 0.0f, 0.0f, 0.0f);
  preedit_style.bg_color = 0;
  cheese_style_apply_class(draw->cheese, &preedit_style,
                           CHEESE_CLASS_TEXT_PREEDIT);
  cheese_color_t preedit_color =
      preedit_style.bg_color ? preedit_style.bg_color : draw->text_color;
  f32 preedit_alpha = cheese_style_get_opacity(draw->cheese, &preedit_style);
  f32 underline = cheese_style_prop_get_f32(&preedit_style,
                                            text_prop_preedit_underline, -1.0f);
  if (underline < 0.0f)
    underline = htils_max(1.0f, draw->line_height * 0.06f);
  f32 active_scale = cheese_style_prop_get_f32(
      &preedit_style, text_prop_preedit_active_scale, 1.5f);
  if (active_scale < 0.0f)
    active_scale = 0.0f;

  for (u32 i = draw->first_line; i < draw->last_line; i++) {
    f32 line_top =
        draw->y + draw->pad_top + (f32)i * draw->line_height - draw->scroll_y;

    u32 hs = htils_max(hl_start, draw->lines[i].start);
    u32 he = htils_min(hl_end, draw->lines[i].end);
    cheese_text_underline(
        draw, &preedit_style, i, hs, he,
        line_top + draw->line_height - underline * active_scale,
        underline * active_scale, draw->sel_color, preedit_alpha);

    u32 rs = htils_max(pre_start, draw->lines[i].start);
    u32 re = htils_min(pre_end, draw->lines[i].end);
    cheese_text_underline(draw, &preedit_style, i, rs, re,
                          line_top + draw->line_height - underline, underline,
                          preedit_color, preedit_alpha);
  }
}

//
//
//

/**
 * @brief Resolve the string a field lays out, hit-tests and draws.
 *
 * @details A masked field displays one mask character per codepoint so the
 * caret, hit test and selection all use the masked widths; every other field
 * displays its buffer verbatim.
 *
 * @param cheese The frame context that owns the display string.
 * @param text The field buffer.
 * @param len The buffer length in bytes.
 * @param masked True to mask one mask character per codepoint.
 * @param mask_char The ASCII mask character.
 * @param out_len Receives the display string length in bytes.
 *
 * @return The display string, valid for the rest of the frame.
 */
static const cstr *cheese_text_shown(cheese_t *cheese, const cstr *text,
                                     u32 len, b32 masked, char mask_char,
                                     u32 *out_len) {
  if (!masked) {
    *out_len = len;
    return text;
  }

  u32 n = (u32)cheese_utf8_count(text, len);
  cstr *mask = arena_alloc_zeroed(cheese->frame_arena, cstr, n + 1);
  for (u32 c = 0; c < n; c++)
    mask[c] = mask_char;

  *out_len = n;
  return mask;
}

//
//
//

/**
 * @brief Apply one frame's editing to a caller-owned text buffer.
 * @details Shared implementation behind @ref cheese_text_edit and the text
 * field: applies key events, clipboard, IME and undo/redo. @p coalesce sets
 * the undo coalescing window, so the field's `text/undo/coalesce` prop reaches
 * it while the public wrapper keeps the default.
 *
 * @param cheese The cheese context.
 * @param state Persistent caret/selection state, updated in place.
 * @param buf The mutable UTF-8 buffer; NUL-terminated at @c *len.
 * @param cap The buffer's capacity in bytes, including the terminator.
 * @param len In/out byte length, updated on change.
 * @param multiline Whether Enter/Up/Down edit across lines.
 * @param font The font to render with.
 * @param wrap_w The width at which to wrap.
 * @param page_lines Lines a PageUp/PageDown jumps; 0 is treated as 1.
 * @param coalesce The undo coalescing window in seconds.
 *
 * @return True if the buffer changed.
 */
static b32 cheese_text_edit_impl(cheese_t *cheese, cheese_text_input_t *state,
                                 cstr *buf, u32 cap, u32 *len, b32 multiline,
                                 cheese_font_t *font, f32 wrap_w,
                                 u32 page_lines, f32 coalesce) {
  if (!cheese || !state || !buf || !len)
    return false;

  u32 blen = *len;
  if (!state->select.active) {
    u32 at = cheese_utf8_offset(buf, blen, (u32)htils_max(0, state->caret));
    state->select.anchor = at;
    state->select.focus = at;
    state->select.active = true;
  }
  if (state->select.focus > blen)
    state->select.focus = blen;
  if (state->select.anchor > blen)
    state->select.anchor = blen;
  u32 caret_b = state->select.focus;
  u32 anchor_b = state->select.anchor;
  b32 changed = false;
  b32 restored = false;
  b32 readonly = state->readonly;
  b32 ime = !state->masked && !state->ime_disabled;

  if (state->undo_timer > 0.0f)
    state->undo_timer -= cheese_delta_time(cheese);

  cheese_text_undo_seed(state, buf, blen, coalesce);

  if (ime && (cheese->delete_before > 0 || cheese->delete_after > 0) &&
      !readonly) {
    u32 start =
        caret_b > cheese->delete_before ? caret_b - cheese->delete_before : 0;
    u32 end = caret_b + cheese->delete_after;
    if (end > blen)
      end = blen;

    if (start < end) {
      cheese_text_delete_range(buf, &blen, start, end);
      caret_b = start;
      anchor_b = start;
      changed = true;
    }
  }

  cheese->delete_before = 0;
  cheese->delete_after = 0;

  b32 committing = ime && cheese->commit_len > 0;
  if (committing && !readonly) {
    if (caret_b != anchor_b) {
      u32 sel_start = htils_min(caret_b, anchor_b);
      u32 sel_end = htils_max(caret_b, anchor_b);
      cheese_text_delete_range(buf, &blen, sel_start, sel_end);
      caret_b = anchor_b = sel_start;
    }
    u32 out = 0;
    if (cheese_text_insert_text(cheese, buf, cap, &blen, caret_b,
                                cheese->commit, cheese->commit_len, multiline,
                                &out)) {
      caret_b = anchor_b = out;
      changed = true;
      cheese->commit_len = 0;
    }
  }

  for (u32 i = 0; i < cheese->key_event_count; i++) {
    if (ime && cheese->preedit_len > 0)
      break;

    const cheese_key_event_t *ev = &cheese->key_events[i];
    u32 mods = ev->mods;
    b32 extend = (mods & CHEESE_MOD_SHIFT) != 0;

    cheese_text_ctx_t sel_ctx = {
        .cheese = cheese,
        .buf = buf,
        .len = blen,
        .font = font,
        .wrap_w = wrap_w,
    };
    cheese_text_model_t sel_model;
    cheese_text_ctx_model(&sel_ctx, &sel_model);

    if (cheese_text_select_key_event(cheese, &sel_model, &state->select, ev)) {
      caret_b = state->select.focus;
      anchor_b = state->select.anchor;
      continue;
    }

    if (ev->key == CHEESE_KEY_LEFT || ev->key == CHEESE_KEY_RIGHT) {
      i32 dir = ev->key == CHEESE_KEY_LEFT ? -1 : 1;

      if (mods & CHEESE_MOD_CTRL)
        caret_b = dir < 0 ? cheese_text_word_prev(buf, caret_b)
                          : cheese_text_word_next(buf, blen, caret_b);
      else
        caret_b = dir < 0 ? cheese_utf8_prev(buf, caret_b)
                          : cheese_utf8_next(buf, blen, caret_b);

      anchor_b = caret_b;
      continue;
    }

    if (ev->key == CHEESE_KEY_HOME || ev->key == CHEESE_KEY_END ||
        (multiline &&
         (ev->key == CHEESE_KEY_UP || ev->key == CHEESE_KEY_DOWN ||
          ev->key == CHEESE_KEY_PAGE_UP || ev->key == CHEESE_KEY_PAGE_DOWN))) {
      u32 line_count = 0;
      cheese_text_line_t *lines =
          cheese_text_lines(cheese, font, buf, blen, wrap_w, &line_count);
      u32 li = cheese_text_line_of(lines, line_count, caret_b);
      u32 col =
          cheese_utf8_count(buf + lines[li].start, caret_b - lines[li].start);

      if (ev->key == CHEESE_KEY_HOME) {
        caret_b = lines[li].start;
      } else if (ev->key == CHEESE_KEY_END) {
        caret_b = lines[li].end;
      } else if (ev->key == CHEESE_KEY_UP && li > 0) {
        u32 off =
            cheese_utf8_offset(buf + lines[li - 1].start,
                               lines[li - 1].end - lines[li - 1].start, col);
        caret_b = lines[li - 1].start + off;
      } else if (ev->key == CHEESE_KEY_PAGE_UP ||
                 ev->key == CHEESE_KEY_PAGE_DOWN) {
        u32 page = page_lines ? page_lines : 1;
        u32 target = ev->key == CHEESE_KEY_PAGE_UP
                         ? (li > page ? li - page : 0)
                         : htils_min(line_count - 1, li + page);
        u32 off =
            cheese_utf8_offset(buf + lines[target].start,
                               lines[target].end - lines[target].start, col);
        caret_b = lines[target].start + off;
      } else if (ev->key == CHEESE_KEY_DOWN && li + 1 < line_count) {
        u32 off =
            cheese_utf8_offset(buf + lines[li + 1].start,
                               lines[li + 1].end - lines[li + 1].start, col);
        caret_b = lines[li + 1].start + off;
      }
      if (!extend)
        anchor_b = caret_b;
      continue;
    }

    if (!readonly &&
        (ev->key == CHEESE_KEY_BACKSPACE || ev->key == CHEESE_KEY_DELETE)) {
      if (caret_b != anchor_b) {
        u32 s = htils_min(caret_b, anchor_b);
        u32 e = htils_max(caret_b, anchor_b);
        memmove(buf + s, buf + e, blen - e);
        blen -= e - s;
        caret_b = anchor_b = s;
        changed = true;
      } else if (ev->key == CHEESE_KEY_BACKSPACE && caret_b > 0) {
        u32 prev = (mods & CHEESE_MOD_CTRL)
                       ? cheese_text_word_prev(buf, caret_b)
                       : cheese_utf8_prev(buf, caret_b);
        memmove(buf + prev, buf + caret_b, blen - caret_b);
        blen -= caret_b - prev;
        caret_b = anchor_b = prev;
        changed = true;
      } else if (ev->key == CHEESE_KEY_DELETE && caret_b < blen) {
        u32 next = (mods & CHEESE_MOD_CTRL)
                       ? cheese_text_word_next(buf, blen, caret_b)
                       : cheese_utf8_next(buf, blen, caret_b);
        memmove(buf + caret_b, buf + next, blen - next);
        blen -= next - caret_b;
        changed = true;
      }
      continue;
    }

    if (mods & CHEESE_MOD_CTRL) {
      u32 ccp = ev->codepoint;
      b32 is_copy = ev->key == CHEESE_KEY_C || ccp == 'c' || ccp == 'C';
      b32 is_cut =
          !readonly && (ev->key == CHEESE_KEY_X || ccp == 'x' || ccp == 'X');
      b32 is_paste =
          !readonly && (ev->key == CHEESE_KEY_V || ccp == 'v' || ccp == 'V');
      b32 is_z = ev->key == CHEESE_KEY_Z || ccp == 'z' || ccp == 'Z';
      b32 is_undo = !readonly && is_z && !(mods & CHEESE_MOD_SHIFT);
      b32 is_redo =
          !readonly && (ev->key == CHEESE_KEY_Y || ccp == 'y' || ccp == 'Y' ||
                        (is_z && (mods & CHEESE_MOD_SHIFT)));

      if (is_undo || is_redo) {
        i32 next = (i32)state->undo_pos + (is_redo ? 1 : -1);

        if (state->undo_arena && next >= 0 && next < (i32)state->undo_count) {
          state->undo_pos = (u32)next;
          cheese_text_undo_apply(state, buf, cap, &blen);
          caret_b = state->select.focus;
          anchor_b = state->select.anchor;
          changed = true;
          restored = true;
        }
      } else if ((is_copy || is_cut) && caret_b != anchor_b) {
        u32 s = htils_min(caret_b, anchor_b);
        u32 e = htils_max(caret_b, anchor_b);
        cheese_text_copy_range(cheese, buf, s, e);
        if (is_cut) {
          cheese_text_delete_range(buf, &blen, s, e);
          caret_b = anchor_b = s;
          changed = true;
        }
      } else if (is_paste) {
        if (caret_b != anchor_b) {
          u32 s = htils_min(caret_b, anchor_b);
          u32 e = htils_max(caret_b, anchor_b);
          cheese_text_delete_range(buf, &blen, s, e);
          caret_b = anchor_b = s;
          changed = true;
        }
        u32 out = 0;
        if (cheese_text_paste_text(cheese, buf, cap, &blen, caret_b, multiline,
                                   &out)) {
          caret_b = anchor_b = out;
          changed = true;
        }
      }
      continue;
    }

    if (committing)
      continue;

    u32 cp = ev->codepoint;
    if (ev->key == CHEESE_KEY_ENTER)
      cp = '\n';

    if (cp == '\n' && !multiline)
      continue;

    b32 printable =
        cp == '\n' ||
        (cp >= 32 && cp != 127 &&
         !(mods & (CHEESE_MOD_CTRL | CHEESE_MOD_ALT | CHEESE_MOD_SUPER)));
    if (!printable || readonly)
      continue;

    if (caret_b != anchor_b) {
      u32 s = htils_min(caret_b, anchor_b);
      u32 e = htils_max(caret_b, anchor_b);
      memmove(buf + s, buf + e, blen - e);
      blen -= e - s;
      caret_b = anchor_b = s;
    }

    char enc[4];
    u32 n = cheese_utf8_encode(cp, enc);
    if (blen + n < cap) {
      memmove(buf + caret_b + n, buf + caret_b, blen - caret_b);
      memcpy(buf + caret_b, enc, n);
      blen += n;
      caret_b += n;
      anchor_b = caret_b;
      changed = true;
    }
  }

  buf[blen] = '\0';
  *len = blen;
  state->caret = (i32)cheese_utf8_count(buf, caret_b);
  state->select.anchor = anchor_b;
  state->select.focus = caret_b;
  state->select.active = true;

  if (changed && !restored)
    cheese_text_undo_push(state, buf, blen, state->caret,
                          (i32)cheese_utf8_count(buf, anchor_b), coalesce);

  return changed;
}

//
//
//

b32 cheese_text_edit(cheese_t *cheese, cheese_text_input_t *state, cstr *buf,
                     u32 cap, u32 *len, b32 multiline, cheese_font_t *font,
                     f32 wrap_w, u32 page_lines) {
  return cheese_text_edit_impl(cheese, state, buf, cap, len, multiline, font,
                               wrap_w, page_lines, CHEESE_TEXT_UNDO_COALESCE);
}

b32 cheese_text_edit_copy(cheese_t *cheese, const cheese_text_input_t *state,
                          const cstr *buf) {
  if (!cheese || !state || !buf)
    return false;

  u32 len = (u32)strlen(buf);
  u32 s, e;
  cheese_text_edit_sel(state, len, &s, &e);
  return cheese_text_copy_range(cheese, buf, s, e);
}

b32 cheese_text_edit_cut(cheese_t *cheese, cheese_text_input_t *state,
                         cstr *buf, u32 cap, u32 *len) {
  (void)cap;
  if (!cheese || !state || !buf || !len)
    return false;

  u32 s, e;
  cheese_text_edit_sel(state, *len, &s, &e);

  if (!cheese_text_copy_range(cheese, buf, s, e))
    return false;

  cheese_text_undo_seed(state, buf, *len, CHEESE_TEXT_UNDO_COALESCE);
  cheese_text_delete_range(buf, len, s, e);
  cheese_text_edit_collapse(state, buf, s);
  cheese_text_undo_push(state, buf, *len, state->caret, state->select.anchor,
                        CHEESE_TEXT_UNDO_COALESCE);
  return true;
}

b32 cheese_text_edit_paste(cheese_t *cheese, cheese_text_input_t *state,
                           cstr *buf, u32 cap, u32 *len, b32 multiline) {
  if (!cheese || !state || !buf || !len)
    return false;

  u32 s, e;
  cheese_text_edit_sel(state, *len, &s, &e);
  cheese_text_undo_seed(state, buf, *len, CHEESE_TEXT_UNDO_COALESCE);

  b32 removed = false;
  if (s != e) {
    cheese_text_delete_range(buf, len, s, e);
    removed = true;
  }

  u32 out = 0;
  if (cheese_text_paste_text(cheese, buf, cap, len, s, multiline, &out)) {
    cheese_text_edit_collapse(state, buf, out);
    cheese_text_undo_push(state, buf, *len, state->caret, state->select.anchor,
                          CHEESE_TEXT_UNDO_COALESCE);
    return true;
  }

  if (removed) {
    cheese_text_edit_collapse(state, buf, s);
    cheese_text_undo_push(state, buf, *len, state->caret, state->select.anchor,
                          CHEESE_TEXT_UNDO_COALESCE);
    return true;
  }

  return false;
}

b32 cheese_text_input(cheese_t *cheese, const cstr *classes,
                      cheese_semantics_t semantics, f32 x, f32 y, f32 w, f32 h,
                      cheese_value_t text, cheese_text_input_t *state,
                      cheese_value_t scroll,
                      cheese_text_input_variant_t variant,
                      cheese_font_t *font) {
  if (!cheese || !cheese->renderer)
    return false;

  b32 multiline = variant != CHEESE_TEXT_INPUT_LINE;
  b32 wrap = variant == CHEESE_TEXT_INPUT_WRAP;

  // A wrapped field has no horizontal scroll. Clear an offset left over from a
  // no-wrap field sharing this state before the click mapping reads it.
  if (state && wrap)
    state->scroll_x = 0.0f;

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_TEXT_INPUT, classes,
                              null);
  cheese_text_props(cheese);
  u32 mask_cp = cheese_style_prop_get_u32(&style, text_prop_mask_char, '*');
  char mask_char = mask_cp >= 0x20 && mask_cp <= 0x7E ? (char)mask_cp : '*';
  f32 scroll_step =
      cheese_style_prop_get_f32(&style, text_prop_scroll_step, -1.0f);
  f32 undo_coalesce = cheese_style_prop_get_f32(&style, text_prop_undo_coalesce,
                                                CHEESE_TEXT_UNDO_COALESCE);
  if (undo_coalesce < 0.0f)
    undo_coalesce = 0.0f;

  cheese_text_style_snapshot_t text_style = cheese_text_style_snapshot(
      cheese, &style, font, CHEESE_TEXT_DIRECTION_AUTO);

  f32 old_letter_spacing = font ? font->metric_letter_spacing : 0.0f;
  u32 old_font_size = font ? cheese_font_get_size(font) : 0;
  f32 old_font_weight = font ? cheese_font_get_weight(font) : 0.0f;
  b32 old_font_italic = font ? cheese_font_is_italic(font) : false;
  if (font)
    font->metric_letter_spacing = text_style.letter_spacing;

  cheese_widget_t scope;
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_TEXT_INPUT, x, y, w, h,
                      &scope);

  b32 hovered = scope.hovered;
  b32 focused = scope.focused;
  b32 editing =
      state && cheese_edit_id(cheese) && cheese_edit_id(cheese) == scope.id;

  const cstr *cur = cheese_value_str(text);
  u32 len = (u32)strlen(cur);

  cheese_widget_cursor(cheese, &scope, &style, CHEESE_CURSOR_TEXT);

  f32 pad_left = cheese_style_get_pad_left(&style);
  f32 pad_right = cheese_style_get_pad_right(&style);
  f32 pad_top = cheese_style_get_pad_top(&style);
  f32 pad_bottom = cheese_style_get_pad_bottom(&style);
  if (pad_left < 0.0f)
    pad_left = CHEESE_TEXT_INPUT_PAD_X;
  if (pad_right < 0.0f)
    pad_right = CHEESE_TEXT_INPUT_PAD_X;
  if (pad_top < 0.0f)
    pad_top = CHEESE_TEXT_INPUT_PAD_Y;
  if (pad_bottom < 0.0f)
    pad_bottom = CHEESE_TEXT_INPUT_PAD_Y;

  f32 inner_w = w - pad_left - pad_right;
  if (inner_w < 0.0f)
    inner_w = 0.0f;

  f32 inner_h = h - pad_top - pad_bottom;
  if (inner_h < 0.0f)
    inner_h = 0.0f;

  f32 line_height = 16.0f;
  if (font) {
    cheese_font_set_style(font, text_style.font_size, text_style.weight,
                          text_style.italic);
    line_height = cheese_text_style_line_height(cheese, &text_style, font);
  }

  u32 page_lines = line_height > 0.0f ? (u32)(inner_h / line_height) : 1;
  if (page_lines < 1)
    page_lines = 1;

  f32 scroll_in = cheese_value_f32(scroll);
  if (scroll_in < 0.0f)
    scroll_in = 0.0f;

  u32 line_count = 0;
  cheese_text_line_t *lines = null;
  cheese_text_layout_t *layout = null;

  // Masked fields lay out and draw one mask character per codepoint, so the
  // caret, hit test, and selection all use the masked widths.
  u32 shown_len = len;
  const cstr *shown = cheese_text_shown(
      cheese, cur, len, state && state->masked, mask_char, &shown_len);

  if (font) {
    layout = cheese_text_layout(cheese, font, shown, shown_len,
                                wrap ? inner_w : 0.0f, text_style.direction);
    lines = layout->lines;
    line_count = layout->line_count;
    cheese_text_field_align(layout, inner_w);
  }

  f32 max_scroll = (f32)line_count * line_height - inner_h;
  if (max_scroll < 0.0f)
    max_scroll = 0.0f;

  f32 scroll_y = cheese_scroll_offset(scroll, max_scroll);
  if (multiline && hovered) {
    f32 wheel_step = scroll_step >= 0.0f ? scroll_step : line_height * 3.0f;
    cheese_scroll_wheel(cheese, cheese_val_f32(0.0f), scroll, 0.0f, max_scroll,
                        wheel_step);
    scroll_y = cheese_scroll_offset(scroll, max_scroll);
    scroll_in = scroll_y;
  }

  if (state && !wrap && hovered && layout) {
    // shortcut: one wheel gesture drives one axis; a diagonal notch takes the
    // vertical first.
    f32 max_x = htils_max(0.0f, layout->width - inner_w);
    f32 wheel_x = scroll_step >= 0.0f ? scroll_step : inner_w * 0.25f;
    cheese_text_wheel_x(cheese, state, max_x, wheel_x);
  }

  if (state && hovered && cheese_mouse_pressed(cheese, CHEESE_MOUSE_LEFT)) {
    cheese_focus_request(cheese, scope.id);
    focused = true;
    scope.focused = true;
    scope.state |= CHEESE_STATE_FOCUSED;
    cheese_edit_request(cheese, scope.id);
    editing = true;
    cheese_capture(cheese, scope.id);
  }

  if (state && editing && font) {
    cheese_text_ctx_t sel_ctx = {
        // shortcut: a masked layout holds one mask character per codepoint, so
        // its offsets match the buffer only while every codepoint is one byte;
        // multibyte masked text needs buffer<->display mapping here.
        .cheese = cheese,
        .buf = cur,
        .len = len,
        .font = font,
        .text_style = text_style,
        .layout = layout,
        .lines = lines,
        .line_count = line_count,
        .x = x,
        .y = y,
        .pad_left = pad_left,
        .pad_top = pad_top,
        .line_height = line_height,
        .scroll_x = state->scroll_x,
        .scroll_y = scroll_y,
        .wrap_w = wrap ? inner_w : 0.0f,
    };

    cheese_text_model_t sel_model;
    cheese_text_ctx_model(&sel_ctx, &sel_model);
    cheese_text_select_pointer(cheese, &sel_model, &state->select,
                               cheese_rect_from_f32(cheese_rect_f(x, y, w, h)));

    if (state->select.active)
      state->caret =
          (i32)cheese_utf8_count(cur, htils_min(state->select.focus, len));
  }

  b32 activated = false;
  if (focused && !editing && state && cheese_widget_activated(cheese, &scope)) {
    cheese_edit_request(cheese, scope.id);
    editing = true;
    activated = true;
  }

  if (editing && cheese_key_pressed(cheese, CHEESE_KEY_ESCAPE)) {
    cheese_edit_end(cheese);
    editing = false;
  }

  b32 changed = false;
  if (editing && state && !activated) {
    u32 head = CHEESE_MAX_KEY_EVENTS * 4;
    u32 paste_room = cheese_text_paste_room(cheese);

    if (cheese->commit_len + 1 > head)
      head = cheese->commit_len + 1;

    if (paste_room > head)
      head = paste_room;

    u32 cap = len + head + 1;
    for (u32 i = 0; i < state->undo_count; i++)
      cap = htils_max(cap, state->undo[i].len + head + 1);
    char *buf = arena_alloc(cheese->frame_arena, char, cap);
    memcpy(buf, cur, len);

    u32 blen = len;
    changed =
        cheese_text_edit_impl(cheese, state, buf, cap, &blen, multiline, font,
                              wrap ? inner_w : 0.0f, page_lines, undo_coalesce);
    if (changed) {
      cheese_value_set_str(text, buf);
      cur = buf;
      len = blen;
    }
  }

  if (editing && state && !state->readonly) {
    u32 cursor =
        state->select.active
            ? htils_min(state->select.focus, len)
            : cheese_utf8_offset(cur, len, (u32)htils_max(0, state->caret));
    u32 anchor =
        state->select.active ? htils_min(state->select.anchor, len) : cursor;
    cheese->edit_active = true;
    cheese->edit_text = cur;
    cheese->edit_text_len = len;
    cheese->edit_cursor = cursor;
    cheese->edit_anchor = anchor;
  }

  if (multiline && editing && state) {
    if (cheese_key_pressed(cheese, CHEESE_KEY_PAGE_DOWN))
      scroll_y += (f32)page_lines * line_height;
    else if (cheese_key_pressed(cheese, CHEESE_KEY_PAGE_UP))
      scroll_y -= (f32)page_lines * line_height;
  }

  b32 follow = state && state->caret != state->last_caret;
  if (follow)
    state->h_scrolled = false;
  else if (state && !wrap && state->scroll_x != state->last_scroll_x)
    state->h_scrolled = true;
  if (font && (changed || follow))
    cheese_font_shape_cache_clear(font);

  cheese_text_props(cheese);

  cheese_color_t bg = style.bg_color ? style.bg_color : 0xFFFFFFFF;
  cheese_color_t text_color = style.text_color ? style.text_color : 0xFF000000;
  cheese_color_t sel_fallback =
      style.focus_color ? style.focus_color : 0x803B82F6;
  cheese_color_t sel_color = cheese_style_prop_get_color(
      &style, text_prop_selection_color, sel_fallback);

  cheese_widget_draw_bg(cheese, &scope, &style, bg, 0);
  cheese_widget_draw_border(cheese, &scope, &style);
  cheese_widget_draw_focus_ring(cheese, &scope, &style);

  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_TEXT_INPUT, null, cur, 0,
                     &scope);

  f32 scroll_x = state ? state->scroll_x : 0.0f;

  if (font) {
    if (changed) {
      shown = cheese_text_shown(cheese, cur, len, state && state->masked,
                                mask_char, &shown_len);
      layout = cheese_text_layout(cheese, font, shown, shown_len,
                                  wrap ? inner_w : 0.0f, text_style.direction);
      lines = layout->lines;
      line_count = layout->line_count;
      cheese_text_field_align(layout, inner_w);
    }

    u32 caret_b = 0;
    if (state)
      caret_b = cheese_utf8_offset(cur, len, (u32)htils_max(0, state->caret));

    b32 composing = editing && state && !state->readonly && !state->masked &&
                    !state->ime_disabled && cheese->preedit &&
                    cheese->preedit_len > 0;
    u32 pre_len = composing ? cheese->preedit_len : 0;
    u32 pre_cursor =
        composing ? htils_min(cheese->preedit_cursor_end, pre_len) : 0;
    const cstr *draw_cur = shown;
    u32 draw_len = shown_len;
    u32 draw_caret = caret_b;

    if (state && state->masked)
      draw_caret = (u32)cheese_utf8_count(cur, caret_b);

    if (composing) {
      draw_len = len + pre_len;
      char *disp = arena_alloc(cheese->frame_arena, char, (draw_len + 1));

      memcpy(disp, cur, caret_b);
      memcpy(disp + caret_b, cheese->preedit, pre_len);
      memcpy(disp + caret_b + pre_len, cur + caret_b, len - caret_b);
      disp[draw_len] = '\0';

      draw_cur = disp;
      draw_caret = caret_b + pre_cursor;
      layout = cheese_text_layout(cheese, font, draw_cur, draw_len,
                                  wrap ? inner_w : 0.0f, text_style.direction);
      lines = layout->lines;
      line_count = layout->line_count;
      cheese_text_field_align(layout, inner_w);
      follow = true;
    }

    cheese_text_draw_t draw = {
        .cheese = cheese,
        .state = state,
        .font = font,
        .style = &style,
        .text_style = text_style,
        .scroll = scroll,
        .cur = draw_cur,
        .len = draw_len,
        .lines = lines,
        .line_count = line_count,
        .layout = layout,
        .caret_b = draw_caret,
        .caret_line = cheese_text_line_of(lines, line_count, draw_caret),
        .x = x,
        .y = y,
        .pad_left = pad_left,
        .pad_top = pad_top,
        .inner_w = inner_w,
        .inner_h = inner_h,
        .line_height = line_height,
        .scroll_x = scroll_x,
        .scroll_y = scroll_y,
        .multiline = multiline,
        .wrap = wrap,
        .editing = editing,
        .follow_caret = follow,
        .bg = bg,
        .text_color = text_color,
        .sel_color = sel_color,
    };

    cheese_text_fit_scroll(&draw);
    scroll_x = draw.scroll_x;
    scroll_y = draw.scroll_y;
    cheese_text_visible_lines(&draw);

    b32 clip = cheese->renderer->push_clip != null;
    if (clip)
      cheese_push_clip(cheese, x + pad_left, y + pad_top, inner_w, inner_h);

    if (editing && state && !composing) {
      cheese_text_ctx_t sel_draw_ctx = {
          .cheese = cheese,
          .buf = cur,
          .len = len,
          .font = font,
          .text_style = text_style,
          .layout = layout,
          .lines = lines,
          .line_count = line_count,
          .x = x,
          .y = y,
          .pad_left = pad_left,
          .pad_top = pad_top,
          .line_height = line_height,
          .scroll_x = scroll_x,
          .scroll_y = scroll_y,
          .wrap_w = wrap ? inner_w : 0.0f,
      };
      cheese_text_model_t sel_model;
      cheese_text_ctx_model(&sel_draw_ctx, &sel_model);
      cheese_text_select_draw(cheese, &sel_model, &state->select, sel_color);
    }

    cheese_push_style(cheese, style);
    cheese_text_draw_placeholder(&draw);
    cheese_text_draw_preedit(&draw);
    cheese_text_draw_glyphs(&draw);
    cheese_text_request_ime(&draw);
    cheese_text_draw_caret(&draw);
    cheese_pop_style(cheese);

    if (clip)
      cheese_pop_clip(cheese);
  }

  if (state) {
    state->last_caret = state->caret;
    state->last_scroll_x = state->scroll_x;
  }

  if (multiline && scroll_y != scroll_in)
    cheese_value_set_f32(scroll, scroll_y);

  if (font) {
    cheese_font_set_style(font, old_font_size, old_font_weight,
                          old_font_italic);
    font->metric_letter_spacing = old_letter_spacing;
  }

  return changed;
}

b32 cheese_text_input_auto(cheese_t *cheese, const cstr *classes,
                           cheese_semantics_t semantics, cheese_value_t text,
                           cheese_text_input_t *state, cheese_value_t scroll,
                           cheese_text_input_variant_t variant,
                           cheese_font_t *font) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_TEXT_INPUT, classes,
                              null);
  cheese_text_props(cheese);
  f32 auto_lines =
      cheese_style_prop_get_f32(&style, text_prop_auto_lines, 4.0f);
  if (auto_lines < 1.0f)
    auto_lines = 1.0f;
  f32 auto_min_w =
      cheese_style_prop_get_f32(&style, text_prop_auto_min_width, 200.0f);

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);

  f32 pad_y = cheese_style_get_pad_top(&style) >= 0.0f
                  ? cheese_style_get_pad_top(&style)
                  : CHEESE_TEXT_INPUT_PAD_Y;

  cheese_layout_t *layout = cheese_current_layout(cheese);
  f32 w = layout->width > 0.0f ? layout->width : auto_min_w;
  f32 h =
      line_height * (variant != CHEESE_TEXT_INPUT_LINE ? auto_lines : 1.0f) +
      pad_y * 2.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  return cheese_text_input(cheese, classes, semantics, x, y, w, h, text, state,
                           scroll, variant, font);
}

void cheese_text_set_caret_color(cheese_t *cheese, cheese_style_t *style,
                                 cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_color(cheese, style, text_prop_caret_color, color);
}

void cheese_text_set_caret_width(cheese_t *cheese, cheese_style_t *style,
                                 f32 width) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_caret_width, width);
}

void cheese_text_set_caret_style(cheese_t *cheese, cheese_style_t *style,
                                 cheese_text_caret_style_t shape) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_u32(cheese, style, text_prop_caret_style, (u32)shape);
}

void cheese_text_set_caret_blink(cheese_t *cheese, cheese_style_t *style,
                                 f32 seconds) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_caret_blink, seconds);
}

void cheese_text_set_selection_color(cheese_t *cheese, cheese_style_t *style,
                                     cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_color(cheese, style, text_prop_selection_color, color);
}

void cheese_text_set_placeholder_color(cheese_t *cheese, cheese_style_t *style,
                                       cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_color(cheese, style, text_prop_placeholder_color,
                              color);
}

void cheese_text_set_mask_char(cheese_t *cheese, cheese_style_t *style,
                               u32 codepoint) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_u32(cheese, style, text_prop_mask_char, codepoint);
}

void cheese_text_set_caret_inset(cheese_t *cheese, cheese_style_t *style,
                                 f32 inset) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_caret_inset, inset);
}

void cheese_text_set_caret_gap(cheese_t *cheese, cheese_style_t *style,
                               f32 gap) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_caret_gap, gap);
}

void cheese_text_set_caret_min_height(cheese_t *cheese, cheese_style_t *style,
                                      f32 height) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_caret_min_height, height);
}

void cheese_text_set_caret_fallback_width(cheese_t *cheese,
                                          cheese_style_t *style, f32 width) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_caret_fallback_width,
                            width);
}

void cheese_text_set_preedit_underline(cheese_t *cheese, cheese_style_t *style,
                                       f32 thickness) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_preedit_underline,
                            thickness);
}

void cheese_text_set_preedit_active_scale(cheese_t *cheese,
                                          cheese_style_t *style, f32 scale) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_preedit_active_scale,
                            scale);
}

void cheese_text_set_scroll_step(cheese_t *cheese, cheese_style_t *style,
                                 f32 step) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_scroll_step, step);
}

void cheese_text_set_undo_coalesce(cheese_t *cheese, cheese_style_t *style,
                                   f32 seconds) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_undo_coalesce, seconds);
}

void cheese_text_set_auto_lines(cheese_t *cheese, cheese_style_t *style,
                                f32 lines) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_auto_lines, lines);
}

void cheese_text_set_auto_min_width(cheese_t *cheese, cheese_style_t *style,
                                    f32 width) {
  if (!cheese || !style)
    return;

  cheese_text_props(cheese);
  cheese_style_prop_set_f32(cheese, style, text_prop_auto_min_width, width);
}
