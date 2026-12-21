/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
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

#include <cheese/patterns/context_menu.h>
#include <cheese/widgets/widget.h>

/***********************************/

/**
 * @brief Private per-overlay context for one context-menu panel.
 */
typedef struct {
  const cheese_context_menu_item_t *items; /**< Item descriptors. */
  u32 count;                               /**< Item count. */
  const cstr *classes;                     /**< Panel style classes. */
  f32 x, y, w, row_h, pad;      /**< Panel rect, row height and padding. */
  cheese_font_t *font;          /**< Font, or null for the panel only. */
  cheese_style_t style;         /**< Resolved panel style. */
  cheese_context_menu_t *state; /**< Caller state, written on a pick. */
} cheese_context_menu_ctx_t;

static u32 context_menu_prop_pad;
static u32 context_menu_prop_row_pad;
static u32 context_menu_prop_min_width;

/**
 * @brief Register the context menu's widget-owned properties once.
 * @details Idempotent; the ids are cached for the process.
 *
 * @param cheese The cheese context.
 */
static void cheese_context_menu_props(cheese_t *cheese) {
  if (context_menu_prop_pad)
    return;

  context_menu_prop_pad =
      cheese_style_prop_register(cheese, "context_menu/pad", CHEESE_PROP_F32);
  context_menu_prop_row_pad = cheese_style_prop_register(
      cheese, "context_menu/row_pad_y", CHEESE_PROP_F32);
  context_menu_prop_min_width = cheese_style_prop_register(
      cheese, "context_menu/min_width", CHEESE_PROP_F32);
}

//
//
//

/**
 * @brief Test whether a point lies inside a rect.
 * @details Edge-inclusive, so a pointer exactly on the border still counts.
 *
 * @param x,y The point.
 * @param rx,ry,rw,rh The rect.
 *
 * @return True when the point is inside.
 */
static b32 context_menu_inside(f32 x, f32 y, f32 rx, f32 ry, f32 rw, f32 rh) {
  return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
}

//
//
//

/**
 * @brief Read a context-menu descriptor label with a null-safe fallback.
 *
 * @param item The item descriptor, or null.
 *
 * @return The label string, never null.
 */
static const cstr *context_menu_label(const cheese_context_menu_item_t *item) {
  return item && item->label ? item->label : "";
}

//
//
//

/**
 * @brief Whether a context-menu row can be hovered, focused, or chosen.
 *
 * @param item The row descriptor.
 *
 * @return True when the row is neither a separator nor disabled.
 */
static b32 context_menu_selectable(const cheese_context_menu_item_t *item) {
  return item && !item->disabled && !item->separator;
}

//
//
//

/**
 * @brief Find the next selectable context-menu row in a direction.
 * @details Wraps around the item list and skips disabled and separator rows.
 *
 * @param ctx The menu context.
 * @param from The current active row, or -1 when none.
 * @param delta +1 for down, -1 for up.
 *
 * @return The next selectable row index, or -1 when none exists.
 */
static i32 context_menu_next(const cheese_context_menu_ctx_t *ctx, i32 from,
                             i32 delta) {
  if (!ctx || ctx->count == 0)
    return -1;

  i32 start = from;
  if (from < 0)
    start = delta > 0 ? -1 : (i32)ctx->count;

  for (u32 step = 0; step < ctx->count; step++) {
    i32 off = delta > 0 ? (i32)step + 1 : -((i32)step + 1);
    i32 idx = (start + off) % (i32)ctx->count;
    if (idx < 0)
      idx += (i32)ctx->count;
    if (context_menu_selectable(&ctx->items[idx]))
      return idx;
  }

  return -1;
}

//
//
//

/**
 * @brief Draw one queued context-menu panel and record a pick.
 * @details Draws the panel fill and border, then each row through the widget
 * seam with hover fill, custom content, keyboard focus ring, and semantics.
 * Handles Up/Down/Enter/Space navigation and writes the chosen index on a
 * click or activation. Ends by asking @ref cheese_popup_dismissed whether the
 * panel should close this frame.
 *
 * @param cheese The cheese context.
 * @param userdata The queued @ref cheese_context_menu_ctx_t.
 */
static void cheese_context_menu_overlay(cheese_t *cheese, void *userdata) {
  cheese_context_menu_ctx_t *ctx = userdata;
  cheese_style_t style = ctx->style;
  f32 panel_h = ctx->pad * 2.0f + (f32)ctx->count * ctx->row_h;

  f32 border_w =
      cheese_style_prop_get_f32(&style, cheese->core_props.border_width, -1.0f);
  if (border_w < 0.0f) {
    border_w = 1.0f;
    cheese_style_set_border_width(cheese, &style, border_w);
  }

  cheese_prop_t border_color;
  if (!cheese_style_prop_get(&style, cheese->core_props.border_color,
                             &border_color))
    cheese_style_set_border_color(cheese, &style, 0xFF000000);

  cheese_color_t bg = style.bg_color ? style.bg_color : 0xFFFFFFFF;
  cheese_color_t text_color = style.text_color ? style.text_color : 0xFF000000;
  cheese_color_t hover = style.hover_color ? style.hover_color : 0x403B82F6;
  cheese_alignment_t align = (cheese_alignment_t)cheese_style_prop_get_i32(
      &style, cheese->core_props.text_align, CHEESE_ALIGN_START);
  f32 alpha = cheese_style_get_opacity(cheese, &style);

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);
  b32 clicked =
      (cheese->mouse_buttons & ~cheese->mouse_prev_buttons) & CHEESE_MOUSE_LEFT;

  i32 active = ctx->state->active;
  if (active < -1 || (u32)active >= ctx->count ||
      (active >= 0 && !context_menu_selectable(&ctx->items[active])))
    active = -1;
  if (cheese_key_pressed(cheese, CHEESE_KEY_DOWN))
    active = context_menu_next(ctx, active, 1);
  if (cheese_key_pressed(cheese, CHEESE_KEY_UP))
    active = context_menu_next(ctx, active, -1);
  ctx->state->active = active;

  b32 activate = cheese_key_pressed(cheese, CHEESE_KEY_ENTER) ||
                 cheese_key_pressed(cheese, CHEESE_KEY_SPACE);
  b32 key_chosen = false;
  if (activate && active >= 0) {
    ctx->state->picked = (u32)active + 1u;
    cheese_popup_close(&ctx->state->popup);
    ctx->state->active = -1;
    active = -1;
    key_chosen = true;
  }

  cheese_push_style(cheese, style);
  cheese_draw_bg(cheese, &style, ctx->x, ctx->y, ctx->w, panel_h, bg, 0, alpha);
  cheese_draw_border(cheese, &style, ctx->x, ctx->y, ctx->w, panel_h);

  f32 inset = border_w > 0.0f ? border_w : 1.0f;
  f32 rx = ctx->x + inset;
  f32 rw = ctx->w - inset * 2.0f;
  f32 content_x = ctx->x + ctx->pad;
  f32 content_w = ctx->w - ctx->pad * 2.0f;

  for (u32 i = 0; i < ctx->count; i++) {
    const cheese_context_menu_item_t *item = &ctx->items[i];
    const cstr *label = context_menu_label(item);
    f32 ry = ctx->y + ctx->pad + (f32)i * ctx->row_h;

    cheese_semantics_t row_sem = {.name = label};
    cheese_widget_t scope;
    cheese_widget_begin(cheese, row_sem, CHEESE_ROLE_MENU_ITEM, rx, ry, rw,
                        ctx->row_h, &scope);
    b32 is_active = active == (i32)i;
    b32 row_hovered =
        !key_chosen && scope.hovered && context_menu_selectable(item);

    u32 extra_state = 0;
    if (item->disabled)
      extra_state |= CHEESE_STATE_DISABLED;
    if (is_active)
      extra_state |= CHEESE_STATE_FOCUSED;

    cheese_style_t row_style;
    u32 row_state = cheese_widget_style(cheese, &scope, CHEESE_ROLE_DROPDOWN,
                                        ctx->classes, extra_state, &row_style);

    if (row_hovered) {
      b32 has_layer = style.state_layer_color && style.bg_color;
      cheese_color_t flat =
          style.hover_color ? hover : (has_layer ? row_style.bg_color : hover);
      cheese_widget_draw_bg(cheese, &scope, &row_style, flat, row_state);
      cheese_widget_cursor(cheese, &scope, &row_style, CHEESE_CURSOR_POINTER);
    }

    if (!item->separator)
      cheese_widget_emit(cheese, row_sem, CHEESE_ROLE_MENU_ITEM, label, null,
                         extra_state, &scope);

    cheese_rect_t content = {(i32)content_x, (i32)ry, (u32)content_w,
                             (u32)ctx->row_h};
    b32 drew = false;
    if (item->draw)
      drew = item->draw(cheese, item, content, row_state, item->userdata);

    if (!drew) {
      if (item->separator) {
        cheese_color_t ink = cheese_style_prop_get_color(
            &style, cheese->core_props.border_color, text_color);
        f32 line_y = ry + ctx->row_h * 0.5f;
        if (cheese->renderer->draw_line) {
          cheese_draw_line(cheese, content_x, line_y, content_x + content_w,
                           line_y, 1.0f, ink);
        } else {
          cheese_draw_rect_solid(cheese, (cheese_corners_t){0}, content_x,
                                 line_y, content_w, 1.0f, ink);
        }
      } else if (ctx->font && label[0]) {
        string_slice label_view = HTILS_STR_SLICE(label);
        cheese_color_t row_text =
            row_style.text_color ? row_style.text_color : text_color;
        if (item->disabled)
          row_text =
              row_style.disabled_color ? row_style.disabled_color : row_text;
        cheese_draw_text_box(cheese, &row_style, content_x, ry, content_w,
                             ctx->row_h, &label_view, ctx->font, row_text,
                             align, CHEESE_ALIGN_CENTER);
      }
    }

    cheese_widget_t ring_scope = scope;
    ring_scope.focused = scope.focused || is_active;
    cheese_widget_draw_focus_ring(cheese, &ring_scope, &row_style);

    if (!key_chosen && row_hovered && clicked) {
      ctx->state->picked = i + 1;
      cheese_popup_close(&ctx->state->popup);
      ctx->state->active = -1;
    }
  }

  if (cheese_popup_dismissed(
          cheese, &ctx->state->popup,
          (cheese_rect_t){(i32)ctx->x, (i32)ctx->y, (u32)ctx->w, (u32)panel_h}))
    ctx->state->active = -1;

  cheese_pop_style(cheese);
}

//
//
//

void cheese_context_menu_open(cheese_t *cheese, cheese_context_menu_t *state,
                              f32 x, f32 y) {
  if (!cheese || !state)
    return;

  state->x = x;
  state->y = y;
  state->picked = 0;
  state->active = -1;
  cheese_popup_open(cheese, &state->popup);
}

i32 cheese_context_menu_ex(cheese_t *cheese, const cstr *classes,
                           cheese_context_menu_t *state, cheese_rect_t anchor,
                           const cheese_context_menu_item_t *items, u32 count,
                           cheese_font_t *font) {
  if (!state)
    return -1;

  i32 picked = (i32)state->picked - 1;
  state->picked = 0;

  if (!cheese || !cheese->renderer || !items || count == 0) {
    cheese_popup_close(&state->popup);
    state->active = -1;
    return picked;
  }

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);

  u32 pressed = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
  if (pressed & CHEESE_MOUSE_RIGHT) {
    b32 inside_anchor = context_menu_inside(
        mx, my, (f32)anchor.x, (f32)anchor.y, (f32)anchor.w, (f32)anchor.h);
    if (inside_anchor) {
      cheese_popup_close(&state->popup);
      cheese_context_menu_open(cheese, state, mx, my);
    } else if (state->popup.open) {
      cheese_popup_close(&state->popup);
      state->active = -1;
    }
  }

  if (!state->popup.open)
    return picked;

  cheese_context_menu_props(cheese);

  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_DROPDOWN, classes,
                              null);

  f32 line_height = 16.0f;
  if (font)
    line_height = cheese_text_line_height(cheese, &style, font);

  f32 pad = cheese_style_prop_get_f32(&style, context_menu_prop_pad, 4.0f);
  f32 row_pad =
      cheese_style_prop_get_f32(&style, context_menu_prop_row_pad, 4.0f);
  f32 min_width =
      cheese_style_prop_get_f32(&style, context_menu_prop_min_width, 120.0f);
  if (pad < 0.0f)
    pad = 0.0f;
  if (row_pad < 0.0f)
    row_pad = 0.0f;
  if (min_width < 0.0f)
    min_width = 0.0f;

  f32 max_text_w = 0.0f;
  if (font) {
    for (u32 i = 0; i < count; i++) {
      const cstr *label = context_menu_label(&items[i]);
      string_slice label_view = HTILS_STR_SLICE(label);
      f32 text_w = cheese_text_measure(cheese, &style, font, &label_view);
      if (text_w > max_text_w)
        max_text_w = text_w;
    }
  }

  f32 w = max_text_w + pad * 2.0f;
  if (w < min_width)
    w = min_width;

  f32 row_h = line_height + row_pad * 2.0f;
  f32 h = pad * 2.0f + (f32)count * row_h;

  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;
  f32 margin = cheese_style_get_margin_left(&style);
  if (cheese_style_get_margin_top(&style) > margin)
    margin = cheese_style_get_margin_top(&style);
  if (cheese_style_get_margin_right(&style) > margin)
    margin = cheese_style_get_margin_right(&style);
  if (cheese_style_get_margin_bottom(&style) > margin)
    margin = cheese_style_get_margin_bottom(&style);
  if (margin < 0.0f)
    margin = 0.0f;

  f32 x = state->x;
  f32 y = state->y;
  if (x + w > win_w - margin)
    x = win_w - margin - w;
  if (x < margin)
    x = margin;
  if (y + h > win_h - margin)
    y = win_h - margin - h;
  if (y < margin)
    y = margin;

  cheese_context_menu_ctx_t *ctx =
      arena_alloc_zeroed(cheese->frame_arena, cheese_context_menu_ctx_t, 1);
  ctx->items = items;
  ctx->count = count;
  ctx->classes = classes;
  ctx->x = x;
  ctx->y = y;
  ctx->w = w;
  ctx->row_h = row_h;
  ctx->pad = pad;
  ctx->font = font;
  ctx->style = style;
  ctx->state = state;

  cheese_overlay(cheese, x, y, w, h, cheese_context_menu_overlay, ctx);
  return picked;
}

i32 cheese_context_menu(cheese_t *cheese, const cstr *classes,
                        cheese_context_menu_t *state, cheese_rect_t anchor,
                        const cstr *const *items, u32 count,
                        cheese_font_t *font) {
  if (!state)
    return -1;

  if (!cheese || !cheese->renderer || !cheese->frame_arena || !items ||
      count == 0) {
    i32 picked = (i32)state->picked - 1;
    state->picked = 0;
    cheese_popup_close(&state->popup);
    state->active = -1;
    return picked;
  }

  cheese_context_menu_item_t *rows = arena_alloc_zeroed(
      cheese->frame_arena, cheese_context_menu_item_t, count);
  for (u32 i = 0; i < count; i++)
    rows[i].label = items[i] ? items[i] : "";

  return cheese_context_menu_ex(cheese, classes, state, anchor, rows, count,
                                font);
}

void cheese_context_menu_set_pad(cheese_t *cheese, cheese_style_t *style,
                                 f32 pad) {
  if (!cheese || !style)
    return;

  cheese_context_menu_props(cheese);
  cheese_style_prop_set_f32(cheese, style, context_menu_prop_pad, pad);
}

void cheese_context_menu_set_row_pad(cheese_t *cheese, cheese_style_t *style,
                                     f32 pad) {
  if (!cheese || !style)
    return;

  cheese_context_menu_props(cheese);
  cheese_style_prop_set_f32(cheese, style, context_menu_prop_row_pad, pad);
}

void cheese_context_menu_set_min_width(cheese_t *cheese, cheese_style_t *style,
                                       f32 width) {
  if (!cheese || !style)
    return;

  cheese_context_menu_props(cheese);
  cheese_style_prop_set_f32(cheese, style, context_menu_prop_min_width, width);
}
