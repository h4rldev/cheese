/***********************************/

#include <string.h>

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
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

#include <cheese/patterns/toast.h>

/***********************************/

/**
 * @brief Private per-overlay context for one toast panel.
 */
typedef struct {
  f32 x, y, w, h;                  /**< Panel rect. */
  f32 alpha;                       /**< Fade alpha. */
  f32 pad_x;                       /**< Horizontal text padding. */
  u64 id;                          /**< Stable toast identity. */
  const cstr *text;                /**< Frame-arena copy of the message. */
  cheese_toast_content_fn content; /**< Content hook, or null. */
  void *content_userdata;          /**< Passed to the content hook. */
  cheese_font_t *font;             /**< Font, or null for panel only. */
  cheese_style_t style;            /**< Resolved toast style. */
} cheese_toast_ctx_t;

static u32 toast_prop_margin;
static u32 toast_prop_gap;
static u32 toast_prop_pad_x;
static u32 toast_prop_height;
static u32 toast_prop_min_width;
static u32 toast_prop_fade;

/**
 * @brief Register the toast pattern's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_toast_props(cheese_t *cheese) {
  if (toast_prop_margin)
    return;

  toast_prop_margin =
      cheese_style_prop_register(cheese, "toast/margin", CHEESE_PROP_F32);
  toast_prop_gap =
      cheese_style_prop_register(cheese, "toast/gap", CHEESE_PROP_F32);
  toast_prop_pad_x =
      cheese_style_prop_register(cheese, "toast/pad_x", CHEESE_PROP_F32);
  toast_prop_height =
      cheese_style_prop_register(cheese, "toast/height", CHEESE_PROP_F32);
  toast_prop_min_width =
      cheese_style_prop_register(cheese, "toast/min_width", CHEESE_PROP_F32);
  toast_prop_fade =
      cheese_style_prop_register(cheese, "toast/fade", CHEESE_PROP_F32);
}

//
//
//

/**
 * @brief Compute a toast's alpha inside its fade window.
 *
 * @param toast The toast.
 * @param fade The fade duration in seconds; 0 disables fading.
 *
 * @return 1 outside the window, ramping linearly to 0 at the end.
 */

static f32 cheese_toast_alpha(const cheese_toast_t *toast, f32 fade) {
  if (fade <= 0.0f || toast->remaining >= fade)
    return 1.0f;

  return f32_clamp(toast->remaining / fade, 0.0f, 1.0f);
}

//
//
//

/**
 * @brief Multiply a color's alpha channel by a factor.
 *
 * @param color The color.
 * @param alpha The factor in `0.0f..1.0f`.
 *
 * @return The color with the scaled alpha.
 */

static cheese_color_t cheese_toast_with_alpha(cheese_color_t color, f32 alpha) {
  u32 a = (u32)((f32)((color >> 24) & 0xFF) * alpha);
  return (color & 0x00FFFFFFu) | (a << 24);
}

//
//
//

/**
 * @brief Fade a style's border colors by a factor.
 * @details Copies only the present border color properties into a scaled
 * value so the border fades with the panel; the caller's style is untouched.
 *
 * @param cheese The cheese context (for the core property ids and arena).
 * @param style Border style to scale in place.
 * @param alpha The fade factor in `0.0f..1.0f`.
 */
static void cheese_toast_fade_border(cheese_t *cheese, cheese_style_t *style,
                                     f32 alpha) {
  if (!cheese || !style || alpha >= 1.0f)
    return;

  cheese_color_t color =
      cheese_style_prop_get_color(style, cheese->core_props.border_color, 0);
  if (color)
    cheese_style_prop_set_color(cheese, style, cheese->core_props.border_color,
                                cheese_toast_with_alpha(color, alpha));

  for (u32 i = 0; i < 4; i++) {
    color = cheese_style_prop_get_color(
        style, cheese->core_props.border_side_color[i], 0);
    if (color)
      cheese_style_prop_set_color(cheese, style,
                                  cheese->core_props.border_side_color[i],
                                  cheese_toast_with_alpha(color, alpha));

    color = cheese_style_prop_get_color(
        style, cheese->core_props.border_corner_color[i], 0);
    if (color)
      cheese_style_prop_set_color(cheese, style,
                                  cheese->core_props.border_corner_color[i],
                                  cheese_toast_with_alpha(color, alpha));
  }
}

//
//
//

/**
 * @brief Draw one toast panel, its content, and optional default text.
 * @details The panel background and border are drawn in the pattern's style,
 * with the border faded by the panel alpha. When a content hook is present it
 * owns the inside of the panel; the pattern otherwise emits a label and draws
 * centred text.
 *
 * @param cheese The cheese context.
 * @param userdata The @ref cheese_toast_ctx_t.
 */
static void cheese_toast_overlay(cheese_t *cheese, void *userdata) {
  cheese_toast_ctx_t *ctx = userdata;
  cheese_style_t style = ctx->style;

  cheese_color_t bg = style.bg_color ? style.bg_color : 0xFF1E1E1E;
  cheese_color_t text = style.text_color ? style.text_color : 0xFFFFFFFF;
  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_CENTER);

  cheese_draw_bg(cheese, &style, ctx->x, ctx->y, ctx->w, ctx->h, bg, 0,
                 ctx->alpha);
  cheese_style_t border_style = style;
  cheese_toast_fade_border(cheese, &border_style, ctx->alpha);
  cheese_draw_border(cheese, &border_style, ctx->x, ctx->y, ctx->w, ctx->h);

  if (ctx->content) {
    f32 base = cheese_style_get_opacity(cheese, &style);
    cheese_style_t content_style = style;

    // Content sits on the panel, so it must not cast the panel's shadow.
    cheese_style_set_shadow_inherit(cheese, &content_style);
    cheese_style_set_opacity(cheese, &content_style, base * ctx->alpha);
    cheese_push_style(cheese, content_style);
    ctx->content(cheese, ctx->id, ctx->text, ctx->x, ctx->y, ctx->w, ctx->h,
                 &content_style, ctx->content_userdata);
    cheese_pop_style(cheese);
    return;
  }

  cheese_semantics_emit(
      cheese, (cheese_semantics_t){.name = ctx->text}, CHEESE_ROLE_LABEL,
      ctx->text, null, 0,
      cheese_rect_from_f32(cheese_rect_f(ctx->x, ctx->y, ctx->w, ctx->h)));

  if (!ctx->font || !ctx->text || ctx->text[0] == '\0')
    return;

  string_slice label_view = HTILS_STR_SLICE(ctx->text);
  cheese_draw_text_box(cheese, &style, ctx->x + ctx->pad_x, ctx->y,
                       ctx->w - ctx->pad_x * 2.0f, ctx->h, &label_view,
                       ctx->font, cheese_toast_with_alpha(text, ctx->alpha),
                       align, CHEESE_ALIGN_CENTER);
}

//
//
//

/**
 * @brief Copy a descriptor into a toast slot.
 * @details Copies the text into the bounded buffer and copies the content
 * callback, userdata and requested geometry. Identity and lifetime are not
 * set by this helper.
 *
 * @param toast Destination toast.
 * @param desc Source descriptor.
 */
static void cheese_toast_fill(cheese_toast_t *toast,
                              const cheese_toast_desc_t *desc) {
  toast->remaining = desc->duration;
  toast->duration = desc->duration;
  toast->width = desc->width;
  toast->height = desc->height;
  toast->content = desc->content;
  toast->content_userdata = desc->userdata;

  size_t len = strlen(desc->text);
  if (len >= CHEESE_TOAST_TEXT_MAX)
    len = CHEESE_TOAST_TEXT_MAX - 1;
  memcpy(toast->text, desc->text, len);
  toast->text[len] = '\0';
}

//
//
//

/**
 * @brief Test whether a stored toast matches an incoming push.
 * @details Compares the visible text (truncation-safe), the content callback,
 * and the callback userdata, so a distinct action never coalesces into an
 * unrelated panel.
 *
 * @param toast The stored toast.
 * @param desc The incoming descriptor.
 *
 * @return True when both describe the same toast.
 */
static b32 cheese_toast_matches(const cheese_toast_t *toast,
                                const cheese_toast_desc_t *desc) {
  return strncmp(toast->text, desc->text, CHEESE_TOAST_TEXT_MAX) == 0 &&
         toast->content == desc->content &&
         toast->content_userdata == desc->userdata;
}

//
//
//

void cheese_toast_stack_init(cheese_toast_stack_t *stack, arena_t *arena,
                             u32 capacity) {
  if (!stack)
    return;

  stack->arena = arena;
  stack->capacity = capacity;
  stack->count = 0;
  stack->pending_capacity = capacity;
  stack->pending_count = 0;
  stack->next_id = 1;
  stack->fade = 0.25f;

  if (capacity) {
    stack->items = arena_alloc_zeroed(arena, cheese_toast_t, capacity);
    stack->pending = arena_alloc_zeroed(arena, cheese_toast_t, capacity);
  } else {
    stack->items = null;
    stack->pending = null;
  }
}

void cheese_toast_push(cheese_toast_stack_t *stack, const cstr *text,
                       f32 duration) {
  cheese_toast_desc_t desc = {
      .text = text,
      .duration = duration,
      .width = 0.0f,
      .height = 0.0f,
      .content = null,
      .userdata = null,
  };
  cheese_toast_push_ex(stack, &desc);
}

void cheese_toast_push_ex(cheese_toast_stack_t *stack,
                          const cheese_toast_desc_t *desc) {
  if (!stack || !desc || !desc->text || stack->capacity == 0 || !stack->items ||
      !stack->pending)
    return;

  for (u32 i = 0; i < stack->count; i++)
    if (cheese_toast_matches(&stack->items[i], desc)) {
      if (desc->duration > stack->items[i].remaining)
        stack->items[i].remaining = desc->duration;
      return;
    }

  for (u32 i = 0; i < stack->pending_count; i++)
    if (cheese_toast_matches(&stack->pending[i], desc))
      return;

  if (stack->count >= stack->capacity) {
    if (stack->pending_count >= stack->pending_capacity)
      return;

    cheese_toast_t *pending = &stack->pending[stack->pending_count++];
    cheese_toast_fill(pending, desc);
    pending->id = 0;
    return;
  }

  cheese_toast_t *toast = &stack->items[stack->count++];
  if (stack->next_id == 0)
    stack->next_id = 1;
  toast->id = stack->next_id++;
  cheese_toast_fill(toast, desc);
}

void cheese_toast_tick(cheese_toast_stack_t *stack, f32 delta_time) {
  if (!stack)
    return;

  u32 live = 0;
  for (u32 i = 0; i < stack->count; i++) {
    cheese_toast_t toast = stack->items[i];
    toast.remaining -= delta_time;
    if (toast.remaining > 0.0f)
      stack->items[live++] = toast;
  }
  stack->count = live;

  while (stack->count < stack->capacity && stack->pending_count > 0) {
    cheese_toast_t toast = stack->pending[0];
    for (u32 i = 1; i < stack->pending_count; i++)
      stack->pending[i - 1] = stack->pending[i];
    stack->pending_count--;

    if (stack->next_id == 0)
      stack->next_id = 1;
    toast.id = stack->next_id++;
    toast.remaining = toast.duration;
    stack->items[stack->count++] = toast;
  }
}

void cheese_toast_draw(cheese_t *cheese, const cstr *classes,
                       cheese_toast_stack_t *stack, cheese_font_t *font) {
  cheese_toast_draw_ex(cheese, classes, stack, font, null, null, null);
}

void cheese_toast_draw_ex(cheese_t *cheese, const cstr *classes,
                          cheese_toast_stack_t *stack, cheese_font_t *font,
                          const cheese_toast_layout_t *layout,
                          cheese_toast_transform_fn transform, void *userdata) {
  if (!cheese || !cheese->renderer || !stack || stack->count == 0)
    return;

  cheese_request_frame(cheese);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_NONE, classes, null);
  cheese_toast_props(cheese);

  // The overlay clip is the toast's own rect, so widen it by the shadow's
  // reach or the falloff ring is scissored away and only the tint under the
  // translucent fill remains.
  f32 shadow_pad = 0.0f;
  f32 shadow_blur =
      cheese_style_prop_get_f32(&style, cheese->core_props.shadow_blur, 0.0f);
  if (shadow_blur > 0.0f) {
    f32 ox = cheese_style_prop_get_f32(
        &style, cheese->core_props.shadow_offset_x, 0.0f);
    f32 oy = cheese_style_prop_get_f32(
        &style, cheese->core_props.shadow_offset_y, 0.0f);
    if (ox < 0.0f)
      ox = -ox;
    if (oy < 0.0f)
      oy = -oy;
    shadow_pad = shadow_blur + 2.0f + (ox > oy ? ox : oy);
  }

  f32 win_w = cheese_window_width(cheese);
  f32 margin = cheese_style_prop_get_f32(&style, toast_prop_margin, 16.0f);
  f32 gap = cheese_style_prop_get_f32(&style, toast_prop_gap, 8.0f);
  f32 pad_x = cheese_style_prop_get_f32(&style, toast_prop_pad_x, 14.0f);
  f32 default_h = cheese_style_prop_get_f32(&style, toast_prop_height, 40.0f);
  f32 min_width =
      cheese_style_prop_get_f32(&style, toast_prop_min_width, 140.0f);
  f32 fade = cheese_style_prop_get_f32(&style, toast_prop_fade, 0.25f);

  if (margin < 0.0f)
    margin = 0.0f;
  if (gap < 0.0f)
    gap = 0.0f;
  if (pad_x < 0.0f)
    pad_x = 0.0f;
  if (default_h < 0.0f)
    default_h = 0.0f;
  if (min_width < 0.0f)
    min_width = 0.0f;
  if (fade < 0.0f)
    fade = 0.0f;

  stack->fade = fade;
  cheese_toast_layout_t place;
  if (layout) {
    place = *layout;
  } else {
    place = (cheese_toast_layout_t){
        .x = win_w - margin,
        .y = margin,
        .align_x = 1.0f,
        .align_y = 0.0f,
        .axis = CHEESE_TOAST_VERTICAL,
        .reverse = false,
        .gap = -1.0f,
    };
  }

  place.align_x = f32_clamp(place.align_x, 0.0f, 1.0f);
  place.align_y = f32_clamp(place.align_y, 0.0f, 1.0f);

  f32 stack_gap = place.gap >= 0.0f ? place.gap : gap;
  if (stack_gap < 0.0f)
    stack_gap = 0.0f;

  u32 n = stack->count;
  f32 *widths = arena_alloc(cheese->frame_arena, f32, n);
  f32 *heights = arena_alloc(cheese->frame_arena, f32, n);

  f32 total = 0.0f;
  for (u32 i = 0; i < n; i++) {
    const cheese_toast_t *toast = &stack->items[i];
    f32 w = toast->width > 0.0f ? toast->width : min_width;
    if (font && toast->text[0] != '\0') {
      string_slice label_view = HTILS_STR_SLICE(toast->text);
      f32 text_w =
          cheese_text_measure(cheese, &style, font, &label_view) + pad_x * 2.0f;
      if (text_w > w)
        w = text_w;
    }

    f32 h = toast->height > 0.0f ? toast->height : default_h;
    widths[i] = w;
    heights[i] = h;
    total += place.axis == CHEESE_TOAST_HORIZONTAL ? w : h;
  }

  total += stack_gap * (f32)(n - 1);
  f32 cursor = (place.axis == CHEESE_TOAST_HORIZONTAL
                    ? place.x - total * place.align_x
                    : place.y - total * place.align_y) +
               (place.reverse ? total : 0.0f);

  for (u32 i = 0; i < n; i++) {
    const cheese_toast_t *toast = &stack->items[i];
    f32 w = widths[i];
    f32 h = heights[i];
    f32 x;
    f32 y;

    if (place.axis == CHEESE_TOAST_HORIZONTAL) {
      if (place.reverse) {
        cursor -= w;
        x = cursor;
        cursor -= stack_gap;
        y = place.y - h * place.align_y;
      } else {
        x = cursor;
        cursor += w + stack_gap;
        y = place.y - h * place.align_y;
      }
    } else {
      x = place.x - w * place.align_x;
      if (place.reverse) {
        cursor -= h;
        y = cursor;
        cursor -= stack_gap;
      } else {
        y = cursor;
        cursor += h + stack_gap;
      }
    }

    if (!layout && x < margin)
      x = margin;

    f32 alpha = cheese_toast_alpha(toast, fade);
    cheese_toast_ctx_t *ctx =
        arena_alloc_zeroed(cheese->frame_arena, cheese_toast_ctx_t, 1);
    ctx->x = x;
    ctx->y = y;
    ctx->w = w;
    ctx->h = h;
    ctx->alpha = alpha;
    ctx->pad_x = pad_x;
    ctx->id = toast->id;
    ctx->content = toast->content;
    ctx->content_userdata = toast->content_userdata;
    ctx->font = font;
    ctx->style = style;

    cstr *text = arena_alloc(cheese->frame_arena, cstr, CHEESE_TOAST_TEXT_MAX);
    size_t len = strlen(toast->text);
    if (len >= CHEESE_TOAST_TEXT_MAX)
      len = CHEESE_TOAST_TEXT_MAX - 1;

    memcpy(text, toast->text, len);
    text[len] = '\0';
    ctx->text = text;

    cheese_transform_t panel =
        transform ? transform(cheese, toast, x, y, w, h, alpha, userdata)
                  : cheese_transform_identity();

    cheese_push_transform(cheese, panel);
    cheese_overlay(cheese, x - shadow_pad, y - shadow_pad,
                   w + shadow_pad * 2.0f, h + shadow_pad * 2.0f,
                   cheese_toast_overlay, ctx);
    cheese_pop_transform(cheese);
  }
}

b32 cheese_toast_dismiss(cheese_toast_stack_t *stack, u64 id) {
  if (!stack || id == 0)
    return false;

  f32 fade = stack->fade;
  for (u32 i = 0; i < stack->count; i++)
    if (stack->items[i].id == id) {
      if (fade <= 0.0f)
        stack->items[i].remaining = 0.0f;
      else if (stack->items[i].remaining > fade)
        stack->items[i].remaining = fade;

      return true;
    }

  return false;
}

void cheese_toast_set_margin(cheese_t *cheese, cheese_style_t *style,
                             f32 margin) {
  if (!cheese || !style)
    return;

  cheese_toast_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toast_prop_margin, margin);
}

void cheese_toast_set_gap(cheese_t *cheese, cheese_style_t *style, f32 gap) {
  if (!cheese || !style)
    return;

  cheese_toast_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toast_prop_gap, gap);
}

void cheese_toast_set_pad_x(cheese_t *cheese, cheese_style_t *style, f32 pad) {
  if (!cheese || !style)
    return;

  cheese_toast_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toast_prop_pad_x, pad);
}

void cheese_toast_set_height(cheese_t *cheese, cheese_style_t *style, f32 h) {
  if (!cheese || !style)
    return;

  cheese_toast_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toast_prop_height, h);
}

void cheese_toast_set_min_width(cheese_t *cheese, cheese_style_t *style,
                                f32 width) {
  if (!cheese || !style)
    return;

  cheese_toast_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toast_prop_min_width, width);
}

void cheese_toast_set_fade(cheese_t *cheese, cheese_style_t *style, f32 fade) {
  if (!cheese || !style)
    return;

  cheese_toast_props(cheese);
  cheese_style_prop_set_f32(cheese, style, toast_prop_fade, fade);
}
