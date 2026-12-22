/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/input.h>
#include <cheese/core/layout.h>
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
  f32 x, y, w, h;                    /**< Panel rect. */
  f32 pad;                           /**< Text padding on every side. */
  const cstr *text;                  /**< Frame-arena copy of the label. */
  cheese_font_t *font;               /**< Font, or null for the panel only. */
  cheese_tooltip_content_fn content; /**< Content hook, or null. */
  void *content_userdata;            /**< Passed to the content hook. */
  cheese_style_t style;              /**< Resolved tooltip style. */
} cheese_tooltip_ctx_t;

static u32 tooltip_prop_delay;
static u32 tooltip_prop_gap;
static u32 tooltip_prop_pad;
static u32 tooltip_prop_margin;
static u32 tooltip_prop_placement;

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
  tooltip_prop_margin =
      cheese_style_prop_register(cheese, "tooltip/margin", CHEESE_PROP_F32);
  tooltip_prop_placement =
      cheese_style_prop_register(cheese, "tooltip/placement", CHEESE_PROP_I32);
}

//
//
//

/**
 * @brief Resolve the tooltip style's shadow reach in logical pixels.
 * @details The overlay clip is the panel's own rect, so it is widened by the
 * shadow blur, offset, and padding or the falloff ring is scissored away.
 *
 * @param cheese The cheese context (for the core property ids).
 * @param style The resolved tooltip style.
 *
 * @return The shadow reach in pixels, or 0 without a shadow.
 */
static f32 cheese_tooltip_shadow_pad(cheese_t *cheese,
                                     const cheese_style_t *style) {
  f32 blur =
      cheese_style_prop_get_f32(style, cheese->core_props.shadow_blur, 0.0f);
  if (blur <= 0.0f)
    return 0.0f;

  f32 ox = cheese_style_prop_get_f32(style, cheese->core_props.shadow_offset_x,
                                     0.0f);
  f32 oy = cheese_style_prop_get_f32(style, cheese->core_props.shadow_offset_y,
                                     0.0f);
  if (ox < 0.0f)
    ox = -ox;
  if (oy < 0.0f)
    oy = -oy;
  return blur + 2.0f + (ox > oy ? ox : oy);
}

//
//
//

/**
 * @brief Draw one queued tooltip panel, text included.
 * @details Draws the resolved background and border. A content hook replaces
 * the default label and owns its semantics; otherwise a LABEL node is emitted
 * and the label drawn at the resolved `"text/align"`.
 *
 * @param cheese The cheese context.
 * @param userdata The queued @ref cheese_tooltip_ctx_t.
 */
static void cheese_tooltip_overlay(cheese_t *cheese, void *userdata) {
  cheese_tooltip_ctx_t *ctx = userdata;
  cheese_style_t style = ctx->style;

  cheese_color_t bg = style.bg_color ? style.bg_color : 0xFF1E1E1E;
  cheese_color_t text = style.text_color ? style.text_color : 0xFFFFFFFF;
  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_START);

  cheese_push_style(cheese, style);
  cheese_draw_bg(cheese, &style, ctx->x, ctx->y, ctx->w, ctx->h, bg, 0, 1.0f);
  cheese_draw_border(cheese, &style, ctx->x, ctx->y, ctx->w, ctx->h);

  if (ctx->content) {
    ctx->content(cheese, ctx->text, ctx->x, ctx->y, ctx->w, ctx->h, &style,
                 ctx->content_userdata);
    cheese_pop_style(cheese);
    return;
  }

  cheese_semantics_emit(
      cheese, (cheese_semantics_t){.name = ctx->text}, CHEESE_ROLE_LABEL,
      ctx->text, null, 0,
      cheese_rect_from_f32(cheese_rect_f(ctx->x, ctx->y, ctx->w, ctx->h)));

  if (ctx->font && ctx->text && ctx->text[0] != '\0') {
    string_slice label_view = HTILS_STR_SLICE(ctx->text);
    cheese_draw_text_box(cheese, &style, ctx->x + ctx->pad, ctx->y,
                         ctx->w - ctx->pad * 2.0f, ctx->h, &label_view,
                         ctx->font, text, align, CHEESE_ALIGN_CENTER);
  }

  cheese_pop_style(cheese);
}

//
//
//

void cheese_tooltip_ex(cheese_t *cheese, const cstr *classes,
                       cheese_tooltip_t *state, cheese_rect_t anchor,
                       const cheese_tooltip_desc_t *desc) {
  if (!state)
    return;

  if (!cheese || !cheese->renderer || !desc || !desc->text ||
      desc->text[0] == '\0') {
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
  b32 pressed = cheese_mouse_pressed_buttons(cheese) != 0;

  if (!inside || pressed) {
    state->anchor = (cheese_rect_t){0, 0, 0, 0};
    state->start = 0.0f;
    state->armed = false;
    state->shown = false;
    return;
  }

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_NONE, classes, null);
  cheese_tooltip_props(cheese);

  f32 delay = cheese_style_prop_get_f32(&style, tooltip_prop_delay, 0.45f);
  if (delay < 0.0f)
    delay = 0.0f;

  b32 same = state->armed && state->anchor.x == anchor.x &&
             state->anchor.y == anchor.y && state->anchor.w == anchor.w &&
             state->anchor.h == anchor.h;
  if (!same) {
    state->anchor = anchor;
    state->start = cheese_time(cheese);
    state->armed = true;
    state->shown = false;
  }

  if (!state->shown) {
    if (cheese_time(cheese) - state->start < delay) {
      cheese_request_frame(cheese);
      return;
    }

    state->shown = true;
  }

  f32 pad = cheese_style_prop_get_f32(&style, tooltip_prop_pad, 6.0f);
  f32 gap = cheese_style_prop_get_f32(&style, tooltip_prop_gap, 8.0f);
  f32 margin = cheese_style_prop_get_f32(&style, tooltip_prop_margin, 0.0f);
  if (pad < 0.0f)
    pad = 0.0f;
  if (gap < 0.0f)
    gap = 0.0f;
  if (margin < 0.0f)
    margin = 0.0f;

  cheese_tooltip_placement_t placement =
      (cheese_tooltip_placement_t)cheese_style_prop_get_i32(
          &style, tooltip_prop_placement, CHEESE_TOOLTIP_AUTO);
  if (placement != CHEESE_TOOLTIP_BELOW && placement != CHEESE_TOOLTIP_ABOVE)
    placement = CHEESE_TOOLTIP_AUTO;

  string_slice text_view = HTILS_STR_SLICE(desc->text);
  f32 text_w = desc->font
                   ? cheese_text_measure(cheese, &style, desc->font, &text_view)
                   : 0.0f;
  f32 text_h =
      desc->font ? cheese_text_line_height(cheese, &style, desc->font) : 0.0f;

  f32 w = desc->width > 0.0f ? desc->width : text_w + pad * 2.0f;
  f32 h = desc->height > 0.0f ? desc->height : text_h + pad * 2.0f;

  f32 ax = (f32)anchor.x;
  f32 ay = (f32)anchor.y;
  f32 aw = (f32)anchor.w;
  f32 ah = (f32)anchor.h;
  f32 win_w = cheese_window_width(cheese);
  f32 win_h = cheese_window_height(cheese);

  f32 x = ax + (aw - w) * 0.5f;
  f32 y;
  if (placement == CHEESE_TOOLTIP_ABOVE) {
    y = ay - gap - h;
  } else if (placement == CHEESE_TOOLTIP_BELOW) {
    y = ay + ah + gap;
  } else {
    y = ay + ah + gap;
    if (y + h > win_h - margin && ay - gap - h >= margin)
      y = ay - gap - h;
  }

  f32 max_x = win_w - margin - w;
  f32 max_y = win_h - margin - h;
  if (max_x < margin)
    max_x = margin;
  if (max_y < margin)
    max_y = margin;
  x = f32_clamp(x, margin, max_x);
  y = f32_clamp(y, margin, max_y);

  f32 shadow_pad = cheese_tooltip_shadow_pad(cheese, &style);

  cheese_tooltip_ctx_t *ctx =
      arena_alloc_zeroed(cheese->frame_arena, cheese_tooltip_ctx_t, 1);
  ctx->x = x;
  ctx->y = y;
  ctx->w = w;
  ctx->h = h;
  ctx->pad = pad;
  ctx->text = string_dup_to_cstr(cheese->frame_arena, &text_view);
  ctx->font = desc->font;
  ctx->content = desc->content;
  ctx->content_userdata = desc->userdata;
  ctx->style = style;

  cheese_overlay_passthrough(cheese, x - shadow_pad, y - shadow_pad,
                             w + shadow_pad * 2.0f, h + shadow_pad * 2.0f,
                             cheese_tooltip_overlay, ctx);
}

void cheese_tooltip(cheese_t *cheese, const cstr *classes,
                    cheese_tooltip_t *state, cheese_rect_t anchor,
                    const cstr *text, cheese_font_t *font) {
  cheese_tooltip_desc_t desc = {.text = text, .font = font};
  cheese_tooltip_ex(cheese, classes, state, anchor, &desc);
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

void cheese_tooltip_set_margin(cheese_t *cheese, cheese_style_t *style,
                               f32 margin) {
  if (!cheese || !style)
    return;

  cheese_tooltip_props(cheese);
  cheese_style_prop_set_f32(cheese, style, tooltip_prop_margin, margin);
}

void cheese_tooltip_set_placement(cheese_t *cheese, cheese_style_t *style,
                                  cheese_tooltip_placement_t placement) {
  if (!cheese || !style)
    return;

  cheese_tooltip_props(cheese);
  cheese_style_prop_set_i32(cheese, style, tooltip_prop_placement,
                            (i32)placement);
}
