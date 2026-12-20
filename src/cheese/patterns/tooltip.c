/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/overlay.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

#include <cheese/style/align.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/patterns/tooltip.h>

/***********************************/

/**
 * @brief Private per-overlay context for one tooltip panel.
 */
typedef struct {
  f32 x, y, w, h;       /**< Panel rect. */
  f32 pad;              /**< Text padding on every side. */
  u32 size;             /**< Font size to draw at. */
  u32 prev_size;        /**< Active font size to restore after drawing. */
  const cstr *text;     /**< Frame-arena copy of the label. */
  cheese_font_t *font;  /**< Font, or null for the panel only. */
  cheese_style_t style; /**< Resolved tooltip style. */
} cheese_tooltip_ctx_t;

static u32 tooltip_prop_delay;
static u32 tooltip_prop_gap;
static u32 tooltip_prop_pad;

/**
 * @brief Register the tooltip's widget-owned properties once.
 * @details Idempotent; the ids are cached for the process.
 *
 * @param cheese The cheese context.
 */
static void cheese_tooltip_props(cheese_t *cheese) {
  if (tooltip_prop_delay)
    return;

  tooltip_prop_delay =
      cheese_style_prop_register(cheese, "tooltip/delay", CHEESE_PROP_F32);
  tooltip_prop_gap =
      cheese_style_prop_register(cheese, "tooltip/gap", CHEESE_PROP_F32);
  tooltip_prop_pad =
      cheese_style_prop_register(cheese, "tooltip/pad", CHEESE_PROP_F32);
}

//
//
//

/**
 * @brief Draw one queued tooltip panel, text included.
 * @details Draws the resolved background and border, emits a LABEL node, then
 * the label at the resolved `"text/align"`, restoring the font's active size
 * afterwards.
 *
 * @param cheese The cheese context.
 * @param userdata The queued @ref cheese_tooltip_ctx_t.
 */
static void cheese_tooltip_overlay(cheese_t *cheese, void *userdata) {
  cheese_tooltip_ctx_t *ctx = userdata;
  cheese_style_t style = ctx->style;

  cheese_push_style(cheese, style);

  cheese_color_t bg = style.bg_color ? style.bg_color : 0xFF1E1E1E;
  cheese_draw_bg(cheese, &style, ctx->x, ctx->y, ctx->w, ctx->h, bg, 0, 1.0f);
  cheese_draw_border(cheese, &style, ctx->x, ctx->y, ctx->w, ctx->h);

  cheese_semantics_emit(
      cheese, (cheese_semantics_t){.name = ctx->text}, CHEESE_ROLE_LABEL,
      ctx->text, null, 0,
      (cheese_rect_t){(i32)ctx->x, (i32)ctx->y, (u32)ctx->w, (u32)ctx->h});

  if (ctx->font && ctx->text && ctx->text[0] != '\0') {
    cheese_font_set_size(ctx->font, ctx->size);

    cheese_color_t text = style.text_color ? style.text_color : 0xFFFFFFFF;
    string_slice label_view = HTILS_STR_SLICE(ctx->text);
    f32 text_w = cheese_text_measure(cheese, &style, ctx->font, &label_view);
    f32 text_h = cheese_text_line_height(cheese, &style, ctx->font);

    cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
        &style, cheese->core_props.text_align, CHEESE_ALIGN_START);

    f32 tx = cheese_text_align_x_dir(
        align,
        cheese_text_direction(cheese, &style, CHEESE_TEXT_DIRECTION_AUTO),
        ctx->x + ctx->pad, ctx->w - ctx->pad * 2.0f, text_w);
    f32 ty = ctx->y + (ctx->h - text_h) * 0.5f + text_h * 0.75f;

    cheese_draw_text(cheese, tx, ty, &label_view, ctx->font, text, 1.0f);
    cheese_font_set_size(ctx->font, ctx->prev_size);
  }

  cheese_pop_style(cheese);
}

//
//
//

void cheese_tooltip(cheese_t *cheese, const cstr *classes,
                    cheese_tooltip_t *state, cheese_rect_t anchor,
                    const cstr *text, cheese_font_t *font) {
  if (!state)
    return;

  if (!cheese || !cheese->renderer || !text || text[0] == '\0') {
    state->anchor = (cheese_rect_t){0, 0, 0, 0};
    state->start = 0.0f;
    state->armed = false;
    state->shown = false;
    return;
  }

  f32 mouse_x, mouse_y;
  cheese_mouse_local(cheese, &mouse_x, &mouse_y);

  b32 inside =
      mouse_x >= (f32)anchor.x && mouse_x <= (f32)anchor.x + (f32)anchor.w &&
      mouse_y >= (f32)anchor.y && mouse_y <= (f32)anchor.y + (f32)anchor.h;
  u32 pressed = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;

  if (!inside || pressed) {
    state->anchor = (cheese_rect_t){0, 0, 0, 0};
    state->start = 0.0f;
    state->armed = false;
    state->shown = false;
    return;
  }

  b32 same = state->armed && state->anchor.x == anchor.x &&
             state->anchor.y == anchor.y && state->anchor.w == anchor.w &&
             state->anchor.h == anchor.h;
  if (!same) {
    state->anchor = anchor;
    state->start = cheese->time;
    state->armed = true;
    state->shown = false;
  }

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_NONE, classes, null);
  cheese_tooltip_props(cheese);

  f32 delay = cheese_style_prop_get_f32(&style, tooltip_prop_delay, 0.45f);
  if (delay < 0.0f)
    delay = 0.0f;

  if (!state->shown) {
    if (cheese->time - state->start < delay) {
      cheese_request_frame(cheese);
      return;
    }
    state->shown = true;
  }

  f32 pad = cheese_style_prop_get_f32(&style, tooltip_prop_pad, 6.0f);
  f32 gap = cheese_style_prop_get_f32(&style, tooltip_prop_gap, 8.0f);
  if (pad < 0.0f)
    pad = 0.0f;
  if (gap < 0.0f)
    gap = 0.0f;

  u32 prev_size = 0;
  if (font) {
    prev_size =
        font->sdf
            ? (font->logical_size ? font->logical_size : font->default_size)
            : (font->active_variant ? font->active_variant->font_size
                                    : font->default_size);
    cheese_font_set_size(font, style.font_size ? style.font_size
                                               : font->default_size);
  }

  string_slice text_view = HTILS_STR_SLICE(text);
  f32 text_w =
      font ? cheese_text_measure(cheese, &style, font, &text_view) : 0.0f;
  f32 text_h = font ? cheese_text_line_height(cheese, &style, font) : 0.0f;

  if (font)
    cheese_font_set_size(font, prev_size);

  f32 w = text_w + pad * 2.0f;
  f32 h = text_h + pad * 2.0f;

  f32 ax = (f32)anchor.x;
  f32 ay = (f32)anchor.y;
  f32 aw = (f32)anchor.w;
  f32 ah = (f32)anchor.h;
  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;

  f32 x = ax + (aw - w) * 0.5f;
  f32 y = ay + ah + gap;

  if (y + h > win_h && ay - gap - h >= 0.0f)
    y = ay - gap - h;

  x = f32_clamp(x, 0.0f, htils_max(0.0f, win_w - w));
  y = f32_clamp(y, 0.0f, htils_max(0.0f, win_h - h));

  cheese_tooltip_ctx_t *ctx =
      arena_alloc_zeroed(cheese->frame_arena, cheese_tooltip_ctx_t, 1);
  ctx->x = x;
  ctx->y = y;
  ctx->w = w;
  ctx->h = h;
  ctx->pad = pad;
  ctx->size =
      style.font_size ? style.font_size : (font ? font->default_size : 0);
  ctx->prev_size = prev_size;
  ctx->text = string_dup_to_cstr(cheese->frame_arena, &text_view);
  ctx->font = font;
  ctx->style = style;

  cheese_overlay_passthrough(cheese, x, y, w, h, cheese_tooltip_overlay, ctx);
}

void cheese_tooltip_set_delay(cheese_t *cheese, cheese_style_t *style,
                              f32 delay) {
  if (!cheese || !style)
    return;

  cheese_tooltip_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tooltip_prop_delay, delay);
}

void cheese_tooltip_set_gap(cheese_t *cheese, cheese_style_t *style, f32 gap) {
  if (!cheese || !style)
    return;

  cheese_tooltip_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tooltip_prop_gap, gap);
}

void cheese_tooltip_set_pad(cheese_t *cheese, cheese_style_t *style, f32 pad) {
  if (!cheese || !style)
    return;

  cheese_tooltip_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tooltip_prop_pad, pad);
}
