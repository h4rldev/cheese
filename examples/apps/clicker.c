/***********************************/

#include <math.h>
#include <stdio.h>

#include <htils/basictypes.h>

#include "clicker.h"

/***********************************/

/**
 * @brief The cost of the next autoclicker when @c autos are already owned.
 *
 * @param autos The owned autoclicker count.
 *
 * @return The next autoclicker's cost in points.
 */
static f32 clicker_cost(i32 autos) {
  return CLICKER_BASE_COST * (f32)(autos + 1);
}

//
//
//

/**
 * @brief The click surface's shared press channel.
 * @details Created on demand in the clicker's persistent animation state, so
 * the custom fill and the score glyph hook read the same 0..1 value.
 *
 * @param c The clicker.
 *
 * @return The `"click/press"` animator.
 */
static cheese_anim_f32_t *clicker_press(example_clicker_t *c) {
  return cheese_anim_state_f32(&c->anims, "click/press");
}

//
//
//

/**
 * @brief Paint the click surface, brightening it by the held press.
 * @details Installed as the style's `"bg/paint"`, so the fill is one custom
 * recipe the widget itself would otherwise draw. @c ctx->flat already carries
 * the interaction tint, so only the press is added here; the raw rect helper
 * is used because @ref cheese_draw_bg would re-enter this callback.
 *
 * @param cheese The active frame.
 * @param ctx The resolved fill.
 * @param userdata The clicker.
 *
 * @return True, replacing the default fill.
 */
static b32 clicker_click_paint(cheese_t *cheese, const cheese_paint_ctx_t *ctx,
                               void *userdata) {
  example_clicker_t *c = userdata;
  if (!cheese || !ctx || !c)
    return false;

  u8 alpha = (u8)(ctx->flat >> 24);
  cheese_color_t tint = cheese_color_rgba(255, 255, 255, alpha);
  cheese_color_t color =
      cheese_color_lerp(ctx->flat, tint, 0.22f * clicker_press(c)->current);

  cheese_draw_rect(cheese, ctx->radius, ctx->x, ctx->y, ctx->w, ctx->h,
                   cheese_gradient_solid(color));
  return true;
}

//
//
//

/**
 * @brief Lift the score glyphs in an arc while the click surface is held.
 * @details Installed as the score style's inherited `"text/glyph"`, so the
 * effect is per glyph, draw-only (layout, hit testing, and semantics are
 * untouched) and follows the same press channel as the fill.
 *
 * @param cheese The active frame (supplies the content scale).
 * @param quad The glyph quad, in device pixels.
 * @param index Zero-based glyph index.
 * @param count Number of glyphs in the run.
 * @param userdata The clicker.
 */
static void clicker_score_glyph(cheese_t *cheese, cheese_glyph_quad_t *quad,
                                u32 index, u32 count, void *userdata) {
  example_clicker_t *c = userdata;
  if (!cheese || !quad || !c || count == 0)
    return;

  f32 arc = sinf(3.14159265f * (f32)(index + 1) / (f32)(count + 1));
  quad->y -= arc * clicker_press(c)->current * 10.0f * cheese->content_scale;
}

//
//
//

/**
 * @brief Draw one line of text centred in a box.
 * @details The caller pushes @c style first, because @ref cheese_draw_text
 * resolves its font size from the frame's style scope; @c style is only used
 * here for measuring.
 *
 * @param cheese The frame's cheese context.
 * @param c The clicker (supplies the font).
 * @param style The active style of the text.
 * @param x The box's left edge.
 * @param y The box's top edge.
 * @param w The box's width.
 * @param color The text color.
 * @param text The label to draw.
 */
static void clicker_center_text(cheese_t *cheese, example_clicker_t *c,
                                const cheese_style_t *style, f32 x, f32 y,
                                f32 w, cheese_color_t color, const cstr *text) {
  string *s = string_from_cstr(cheese->frame_arena, text);
  f32 line_h = cheese_text_line_height(cheese, style, c->font);
  f32 text_w = cheese_text_measure(cheese, style, c->font, s);

  cheese_draw_text(cheese,
                   cheese_text_align_x(CHEESE_ALIGN_CENTER, x, w, text_w),
                   y + line_h * 0.75f, s, c->font, color, 1.0f);
}

//
//
//

/**
 * @brief Draw the click surface as a hand-rolled widget and report a click.
 * @details `cheese_widget_begin` publishes the interaction snapshot, the style
 * is resolved and state-tinted like a base button, the fill is replaced
 * through `"bg/paint"`, a click kicks the shared press channel into a one-shot
 * pulse (so the squash never waits on the mouse being lifted), and the press
 * captures the pointer so the held style survives dragging off the surface
 * until release. `cheese_widget_emit` publishes the semantics node.
 *
 * @param cheese The active frame.
 * @param c The clicker (supplies the font and the press channel).
 * @param x The surface's left edge.
 * @param y The surface's top edge.
 * @param w The surface's width.
 * @param h The surface's height.
 *
 * @return True on a click (a left press edge, or Enter/Space while focused).
 */
static b32 clicker_click_button(cheese_t *cheese, example_clicker_t *c, f32 x,
                                f32 y, f32 w, f32 h) {
  cheese_semantics_t semantics = {.name = "click", .role = CHEESE_ROLE_BUTTON};
  cheese_widget_t scope = {0};
  cheese_widget_begin(cheese, semantics, CHEESE_ROLE_BUTTON, x, y, w, h,
                      &scope);

  b32 activated = cheese_widget_activated(cheese, &scope);
  if (activated) {
    cheese_capture(cheese, scope.id);
    cheese_anim_f32_t *press = clicker_press(c);
    press->current = 1.0f;
    cheese_anim_f32_transition(press, 0.0f, 0.18f, CHEESE_EASE_OUT_QUAD);
    cheese_request_frame(cheese);
  }

  u32 state = scope.state;
  if (scope.pressed || scope.active)
    state |= CHEESE_STATE_PRESSED;

  cheese_style_t style = cheese_style_new();
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_BUTTON, null, null);
  cheese_style_apply_state(cheese, &style, state);
  cheese_style_set_paint(cheese, &style,
                         cheese_paint_custom(clicker_click_paint, c));

  if (scope.hovered)
    cheese_cursor_request(cheese, CHEESE_CURSOR_POINTER);

  f32 alpha =
      cheese_style_prop_get_f32(&style, cheese->core_props.opacity, 1.0f);
  cheese_draw_bg(cheese, &style, x, y, w, h, style.bg_color, state, alpha);
  cheese_draw_border(cheese, &style, x, y, w, h);
  cheese_widget_emit(cheese, semantics, CHEESE_ROLE_BUTTON, "Click", null, 0,
                     &scope);

  string *label = string_from_cstr(cheese->frame_arena, "Click");
  f32 text_w = cheese_text_measure(cheese, &style, c->font, label);
  f32 text_h = cheese_text_line_height(cheese, &style, c->font);
  cheese_draw_text(
      cheese,
      cheese_text_align_x_dir(
          CHEESE_ALIGN_CENTER,
          cheese_text_direction(cheese, &style, CHEESE_TEXT_DIRECTION_AUTO), x,
          w, text_w),
      y + (h - text_h) * 0.5f + text_h * 0.75f, label, c->font,
      style.text_color, 1.0f);

  if (scope.focused)
    cheese_draw_focus_ring(cheese, &style, x, y, w, h);

  return activated;
}

//
//
//

void clicker_init(example_clicker_t *c, arena_t *persistent,
                  cheese_state_store_t *store, cheese_font_t *font) {
  c->font = font;
  cheese_anim_state_init(&c->anims, persistent);
  c->clicks = cheese_state_u32(store, "clicker/clicks", 0);
  c->score = cheese_state_f32(store, "clicker/score", 0.0f);
  c->autos = cheese_state_i32(store, "clicker/autoclickers", 0);
}

void clicker_tick(example_clicker_t *c, f32 dt) {
  i32 autos = cheese_state_get_i32(c->autos);
  if (autos <= 0 || dt <= 0.0f)
    return;

  cheese_state_set_f32(c->score, cheese_state_get_f32(c->score) +
                                     (f32)autos * CLICKER_AUTO_RATE * dt);
}

void clicker_draw(cheese_t *cheese, example_clicker_t *c) {
  cheese_anim_state_begin(&c->anims);
  cheese_anim_state_tick(cheese, &c->anims, cheese->delta_time);

  if (!cheese_theme_palette(cheese)) {
    cheese_theme_t dark = cheese_theme_dark();
    cheese_theme_apply(cheese, &dark);
  }

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;
  f32 col_w = win_w - 48.0f;
  if (col_w > 340.0f)
    col_w = 340.0f;
  if (col_w < 120.0f)
    col_w = 120.0f;

  f32 x = (win_w - col_w) * 0.5f;
  f32 y = (win_h - 320.0f) * 0.5f;
  if (y < 24.0f)
    y = 24.0f;

  cheese_style_t page = cheese_style_new();
  cheese_style_set_bg_color(&page, pal->background);
  cheese_draw_bg(cheese, &page, 0.0f, 0.0f, win_w, win_h, pal->background, 0,
                 1.0f);

  f32 score = cheese_state_bind_f32(c->score);
  u32 clicks = cheese_state_bind_u32(c->clicks);
  i32 autos = cheese_state_bind_i32(c->autos);

  cstr buf[96];
  cheese_style_t heading = cheese_style_new();
  cheese_style_set_font_size(&heading, 26);
  cheese_push_style(cheese, heading);
  clicker_center_text(cheese, c, &heading, x, y, col_w, pal->on_surface,
                      "Clicker");
  cheese_pop_style(cheese);
  y += cheese_text_line_height(cheese, &heading, c->font) + 10.0f;

  cheese_style_t big = cheese_style_new();
  cheese_style_set_font_size(&big, 44);
  cheese_style_set_text_glyph(cheese, &big, clicker_score_glyph, c);
  snprintf(buf, sizeof(buf), "%d", (i32)score);

  cheese_push_style(cheese, big);
  clicker_center_text(cheese, c, &big, x, y, col_w, pal->on_surface, buf);
  cheese_pop_style(cheese);
  y += cheese_text_line_height(cheese, &big, c->font) + 2.0f;

  cheese_style_t small = cheese_style_new();
  cheese_style_set_font_size(&small, 14);
  snprintf(buf, sizeof(buf), "%u clicks   %.2f / s", clicks,
           (f32)autos * CLICKER_AUTO_RATE);

  cheese_push_style(cheese, small);
  clicker_center_text(cheese, c, &small, x, y, col_w, pal->on_surface_variant,
                      buf);
  cheese_pop_style(cheese);
  y += cheese_text_line_height(cheese, &small, c->font) + 22.0f;

  f32 bw = col_w, bh = 64.0f;
  f32 scale = 1.0f - 0.06f * clicker_press(c)->current;
  cheese_push_transform(
      cheese, cheese_transform_around(cheese_transform_scale(scale, scale),
                                      x + bw * 0.5f, y + bh * 0.5f));

  if (clicker_click_button(cheese, c, x, y, bw, bh)) {
    cheese_state_set_u32(c->clicks, clicks + 1);
    cheese_state_set_f32(c->score, score + 1.0f);
  }

  cheese_pop_transform(cheese);
  y += bh + 14.0f;

  f32 cost = clicker_cost(autos);
  b32 afford = score >= cost;
  snprintf(buf, sizeof(buf), "Autoclicker  (%.0f)", cost);
  if (cheese_button(cheese, null,
                    (cheese_semantics_t){.name = "buy autoclicker"}, x, y,
                    col_w, 44.0f, cheese_val_str(buf), c->font,
                    afford ? 0 : pal->surface_variant, 0,
                    afford ? 0 : pal->on_surface_variant) &&
      afford) {
    cheese_state_set_f32(c->score, score - cost);
    cheese_state_set_i32(c->autos, autos + 1);
  }

  y += 44.0f + 10.0f;
  if (cheese_button(cheese, null, (cheese_semantics_t){.name = "reset"}, x, y,
                    col_w, 36.0f, cheese_val_str("Reset"), c->font,
                    pal->surface_variant, 0, pal->on_surface_variant)) {
    cheese_state_set_u32(c->clicks, 0);
    cheese_state_set_f32(c->score, 0.0f);
    cheese_state_set_i32(c->autos, 0);
  }

  if (autos > 0)
    cheese_request_frame(cheese);
}

void *clicker_app_init(cheese_state_store_t *store, arena_t *persistent,
                       cheese_font_t *font) {
  example_clicker_t *c = arena_alloc_zeroed(persistent, example_clicker_t, 1);
  if (c)
    clicker_init(c, persistent, store, font);

  return c;
}

void clicker_app_tick(void *state, f32 dt) {
  clicker_tick((example_clicker_t *)state, dt);
}

void clicker_app_draw(cheese_t *cheese, void *state) {
  clicker_draw(cheese, (example_clicker_t *)state);
}
