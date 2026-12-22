/***********************************/

#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/selection.h>
#include <cheese/core/transform.h>
#include <cheese/core/utf8.h>

#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>
#include <cheese/render/text.h>

/***********************************/

/**
 * @brief How many line heights of blank space around a selectable block a press
 * may land in and still start a selection.
 */
#define CHEESE_SELECTION_PRESS_LINES 1.5f

/**
 * @brief State the drawn-run text model's callbacks share.
 * @details Every selectable run of the frame is one model, so no callback sees
 * a run index: offsets are positions in the flat buffer the runs flatten to,
 * joined by a newline exactly as @ref cheese_selection_copy writes them.
 * `line_of` stashes the run nearest the pointer, which the following
 * `caret_from_x` call resolves.
 */
typedef struct {
  cheese_t *cheese; /**< The cheese context. */
  const cstr *flat; /**< The frame's flattened runs, null-terminated. */
  u32 flat_len;     /**< Byte length of @c flat. */
  u32 run;          /**< Run the pointer is nearest, set by @c line_of. */
} cheese_selection_ctx_t;

//
//
//

/**
 * @brief Inverse-map the pointer into a run's local space.
 * @details Runs record the transform in effect when they were drawn, so the
 * hit test works for transformed text.
 *
 * @param cheese The cheese instance.
 * @param run    The run to map into.
 * @param out_x  Receives the local pointer x.
 * @param out_y  Receives the local pointer y.
 */
static void cheese_selection_mouse_local(const cheese_t *cheese,
                                         const cheese_text_run_t *run,
                                         f32 *out_x, f32 *out_y) {
  cheese_transform_point(cheese_transform_inverse(run->transform),
                         cheese->mouse_x, cheese->mouse_y, out_x, out_y);
}

//
//
//

/**
 * @brief Map a local x to a byte offset in a run.
 * @details A bidirectional run maps through its layout's visual order, so a
 * pointer position resolves to the logical byte the glyph under it carries. A
 * plain run walks its text with the run's recorded letter spacing, so a spacing
 * change after the run was recorded cannot shift the offset.
 *
 * @param cheese   The cheese instance.
 * @param run      The run to measure.
 * @param local_x  Pointer x in the run's local space.
 *
 * @return The byte offset closest to @p local_x.
 */
static u32 cheese_selection_caret(cheese_t *cheese,
                                  const cheese_text_run_t *run, f32 local_x) {
  if (run->layout && run->layout->line_count > 0)
    return cheese_text_style_caret_from_x(cheese, &run->text_style, run->font,
                                          (const cstr *)run->text->base, 0,
                                          run->text->len, local_x);

  f32 spacing = run->font->metric_letter_spacing;
  run->font->metric_letter_spacing = run->letter_spacing;
  u32 at =
      cheese_text_caret_from_x(cheese, run->font, (const cstr *)run->text->base,
                               0, run->text->len, local_x);
  run->font->metric_letter_spacing = spacing;
  return at;
}

//
//
//

/**
 * @brief Find the run and offset nearest the pointer.
 * @details The pointer stays with the run whose line contains it, choosing the
 * horizontally closest one; outside every line it falls back to the run whose
 * box is nearest in both axes. That keeps a drag extending into the gap above
 * or below a paragraph without jumping to an unrelated column.
 *
 * @param cheese   The cheese instance.
 * @param out_run  Receives the nearest run index.
 * @param out_at   Receives the caret byte offset in that run.
 * @param out_dx   Optional: receives the horizontal distance to the run's box
 *                 (0 when the pointer is inside it). May be null.
 * @param out_dy   Optional: receives the vertical distance to the run's line
 *                 (0 when the pointer is on the line). May be null.
 *
 * @return True when a run exists to point at.
 */
static b32 cheese_selection_nearest(cheese_t *cheese, u32 *out_run, u32 *out_at,
                                    f32 *out_dx, f32 *out_dy) {
  if (!cheese || cheese->text_run_count == 0)
    return false;

  u32 best = 0;
  b32 best_in_line = false;
  f32 best_dx = 0.0f;
  f32 best_dy = 0.0f;
  f32 best_local_x = 0.0f;

  for (u32 i = 0; i < cheese->text_run_count; i++) {
    const cheese_text_run_t *run = &cheese->text_runs[i];

    f32 mx, my;
    cheese_selection_mouse_local(cheese, run, &mx, &my);

    f32 dy = my < run->top ? run->top - my
                           : (my > run->bottom ? my - run->bottom : 0.0f);
    f32 cx = mx < run->x
                 ? run->x
                 : (mx > run->x + run->width ? run->x + run->width : mx);
    f32 dx = cx > mx ? cx - mx : mx - cx;
    b32 in_line = dy <= 0.0f;

    b32 better;
    if (i == 0)
      better = true;
    else if (in_line != best_in_line)
      better = in_line;
    else if (dy != best_dy)
      better = dy < best_dy;
    else
      better = dx < best_dx;

    if (better) {
      best = i;
      best_in_line = in_line;
      best_dx = dx;
      best_dy = dy;
      best_local_x = cx;
    }
  }

  *out_run = best;
  *out_at = cheese_selection_caret(cheese, &cheese->text_runs[best],
                                   best_local_x - cheese->text_runs[best].x);
  if (out_dx)
    *out_dx = best_dx;
  if (out_dy)
    *out_dy = best_dy;
  return true;
}

//
//
//

/**
 * @brief Find the selectable run under the pointer.
 * @details Uses each run's full line box in its recorded local space, so the
 * hit test matches the highlight and a press anywhere on a line selects it.
 *
 * @param cheese The cheese context.
 * @param out_run Receives the hit run index.
 *
 * @return True when the pointer is over a run.
 */
static b32 cheese_selection_hit(const cheese_t *cheese, u32 *out_run) {
  for (u32 i = 0; i < cheese->text_run_count; i++) {
    const cheese_text_run_t *run = &cheese->text_runs[i];

    f32 mx, my;
    cheese_selection_mouse_local(cheese, run, &mx, &my);
    if (mx >= run->x && mx <= run->x + run->width && my >= run->top &&
        my <= run->bottom) {
      *out_run = i;
      return true;
    }
  }

  return false;
}

//
//
//

/**
 * @brief Whether the pointer is inside the selectable block around a run.
 * @details Unions the boxes of every run whose line touches the block
 * vertically, so a wrapped paragraph, a table row, or a labelled group is one
 * block, then allows a press within @ref CHEESE_SELECTION_PRESS_LINES line
 * heights of that block. A ragged last line therefore still lets a press land
 * in the space past its end and a card's padding works, while a press across
 * the window stays outside.
 *
 * @param cheese The cheese instance.
 * @param index  The run whose block to test.
 *
 * @return True when the pointer is within the block and its press margin.
 */
static b32 cheese_selection_block_hit(cheese_t *cheese, u32 index) {
  const cheese_text_run_t *seed = &cheese->text_runs[index];

  f32 mx, my;
  cheese_selection_mouse_local(cheese, seed, &mx, &my);

  f32 left = seed->x;
  f32 right = seed->x + seed->width;
  f32 top = seed->top;
  f32 bottom = seed->bottom;
  f32 slack = (seed->bottom - seed->top) * 0.5f;

  b32 grew = true;
  while (grew) {
    grew = false;

    for (u32 i = 0; i < cheese->text_run_count; i++) {
      const cheese_text_run_t *run = &cheese->text_runs[i];

      if (run->bottom < top - slack || run->top > bottom + slack)
        continue;

      f32 l = run->x;
      f32 r = run->x + run->width;

      if (l < left) {
        left = l;
        grew = true;
      }
      if (r > right) {
        right = r;
        grew = true;
      }
      if (run->top < top) {
        top = run->top;
        grew = true;
      }
      if (run->bottom > bottom) {
        bottom = run->bottom;
        grew = true;
      }
    }
  }

  f32 slop = (seed->bottom - seed->top) * CHEESE_SELECTION_PRESS_LINES;

  return mx >= left - slop && mx <= right + slop && my >= top - slop &&
         my <= bottom + slop;
}

//
//
//

/**
 * @brief Whether Ctrl+C was pressed this frame.
 *
 * @param cheese The cheese instance.
 *
 * @return True when a C key event arrived.
 */
static b32 cheese_selection_copy_pressed(const cheese_t *cheese) {
  for (u32 i = 0; i < cheese->key_event_count; i++) {
    const cheese_key_event_t *e = &cheese->key_events[i];
    if (e->key == CHEESE_KEY_C || e->codepoint == 'c' || e->codepoint == 'C')
      return true;
  }

  return false;
}

//
//
//

/**
 * @brief Length of the flat buffer this frame's run form.
 * @details Each selectable run is one line of the buffer, joined by a newline,
 * matching the join @ref cheese_selection_copy writes, so a flat offset means
 * the same position on the draw, gesture and copy paths.
 *
 * @param cheese The cheese context.
 *
 * @return The buffer's byte length, or 0 when no run was recorded.
 */
static u32 cheese_selection_flat_len(const cheese_t *cheese) {
  if (cheese->text_run_count == 0)
    return 0;

  const cheese_text_run_t *last =
      &cheese->text_runs[cheese->text_run_count - 1];
  return last->flat_start + last->text->len;
}

//
//
//

/**
 * @brief Materialise the frame's runs as one flat buffer.
 * @details Copies every recorded run in draw order with a newline between them,
 * so a flat offset can be turned back into text (copy) and a word or line step
 * can cross run boundaries. The buffer is null-terminated and lives in the
 * frame arena.
 *
 * @param cheese The cheese context.
 *
 * @return The buffer, or null when no run was recorded.
 */
static cstr *cheese_selection_flat(cheese_t *cheese) {
  u32 len = cheese_selection_flat_len(cheese);
  if (len == 0)
    return null;

  u8 *buf = arena_alloc_zeroed(cheese->frame_arena, u8, len + 1);
  for (u32 i = 0; i < cheese->text_run_count; i++) {
    const cheese_text_run_t *run = &cheese->text_runs[i];
    memcpy(buf + run->flat_start, run->text->base, run->text->len);

    if (i + 1 < cheese->text_run_count)
      buf[run->flat_start + run->text->len] = '\n';
  }

  return (cstr *)buf;
}

//
//
//

/**
 * @brief Model callback: pick the run nearest the pointer.
 * @details The y only selects which drawn line is nearest; the run and the
 * pointer's local x are stashed for the following caret callback, so a press in
 * a gap between runs still resolves to text.
 *
 * @param userdata The selection context.
 * @param y Pointer y, in logical space.
 *
 * @return Always 0; the run model has one virtual line.
 */
static u32 cheese_selection_ctx_line(void *userdata, f32 y) {
  cheese_selection_ctx_t *ctx = userdata;
  u32 run, at;
  (void)y;

  if (cheese_selection_nearest(ctx->cheese, &run, &at, null, null))
    ctx->run = run;

  return 0;
}

//
//
//

/**
 * @brief Model callback: map the pointer to a flat byte offset.
 * @details Resolves the run `line_of` stashed, maps the pointer into that run's
 * local space so a transformed or bidirectional run keeps working, and adds the
 * run's flat start.
 *
 * @param userdata The selection context.
 * @param line Ignored.
 * @param x Ignored; the stashed pointer position is used.
 *
 * @return The flat byte offset nearest the pointer.
 */
static u32 cheese_selection_ctx_caret(void *userdata, u32 line, f32 x) {
  cheese_selection_ctx_t *ctx = userdata;
  (void)line;
  (void)x;

  if (ctx->run >= ctx->cheese->text_run_count)
    return 0;

  const cheese_text_run_t *run = &ctx->cheese->text_runs[ctx->run];

  f32 mx, my;
  cheese_selection_mouse_local(ctx->cheese, run, &mx, &my);

  return run->flat_start +
         cheese_selection_caret(ctx->cheese, run, mx - run->x);
}

//
//
//

/**
 * @brief Move a flat byte offset by one unit over the flattened run buffer.
 * @details Word steps walk the shared word helpers; a line step crosses into
 * the next or previous run, since the flat buffer joins runs with a newline.
 *
 * @param userdata The @c cheese_selection_ctx_t.
 * @param offset The flat byte offset to move from.
 * @param direction Negative to move back, positive to move forward.
 * @param unit The unit to step by.
 *
 * @return The resulting flat byte offset.
 */
static u32 cheese_selection_ctx_move(void *userdata, u32 offset, i32 direction,
                                     cheese_text_unit_t unit) {
  cheese_selection_ctx_t *ctx = userdata;
  if (offset > ctx->flat_len)
    offset = ctx->flat_len;

  if (unit == CHEESE_TEXT_WORD)
    return direction < 0
               ? cheese_text_word_prev(ctx->flat, offset)
               : cheese_text_word_next(ctx->flat, ctx->flat_len, offset);

  if (unit == CHEESE_TEXT_LINE) {
    for (u32 i = 0; i < ctx->cheese->text_run_count; i++) {
      const cheese_text_run_t *run = &ctx->cheese->text_runs[i];
      u32 end = run->flat_start + run->text->len;

      if (offset <= end)
        return direction < 0 ? run->flat_start : end;
    }

    return ctx->flat_len;
  }

  return direction < 0 ? cheese_utf8_prev(ctx->flat, offset)
                       : cheese_utf8_next(ctx->flat, ctx->flat_len, offset);
}

//
//
//

/**
 * @brief Build the text model spanning the frame's selectable runs.
 *
 * @param ctx The context to fill; it's `cheese` must be set already.
 * @param model Receives the model.
 */
static void cheese_selection_model(cheese_selection_ctx_t *ctx,
                                   cheese_text_model_t *model) {
  ctx->flat = cheese_selection_flat(ctx->cheese);
  ctx->flat_len = cheese_selection_flat_len(ctx->cheese);

  *model = (cheese_text_model_t){
      .userdata = ctx,
      .len = ctx->flat_len,
      .line_of = cheese_selection_ctx_line,
      .caret_from_x = cheese_selection_ctx_caret,
      .caret_move = cheese_selection_ctx_move,
  };
}

//
//
//

/**
 * @brief Clamp a byte offset to the model's length.
 *
 * @param model The text model.
 * @param at The requested byte offset.
 *
 * @return The offset, clamped to @c model->len.
 */
static u32 cheese_text_select_at(const cheese_text_model_t *model, u32 at) {
  return at > model->len ? model->len : at;
}

//
//
//

void cheese_selection_record(cheese_t *cheese, const string *text,
                             cheese_font_t *font, f32 x, f32 baseline,
                             const cheese_text_layout_t *layout,
                             cheese_text_direction_t direction,
                             const cheese_text_style_snapshot_t *text_style) {
  if (!cheese || !text || !font || text->len == 0)
    return;

  cheese_text_style_snapshot_t resolved;
  if (!text_style) {
    resolved = cheese_text_style_snapshot(cheese, cheese_current_style(cheese),
                                          font, direction);
    text_style = &resolved;
  }

  if (cheese->text_run_count == cheese->text_run_cap) {
    u32 cap = cheese->text_run_cap ? cheese->text_run_cap * 2 : 16;
    cheese_text_run_t *runs =
        arena_alloc_zeroed(cheese->frame_arena, cheese_text_run_t, cap);

    if (cheese->text_runs && cheese->text_run_count)
      memcpy(runs, cheese->text_runs,
             sizeof(cheese_text_run_t) * cheese->text_run_count);

    cheese->text_runs = runs;
    cheese->text_run_cap = cap;
  }

  f32 line_height = cheese_text_style_line_height(cheese, text_style, font);
  f32 top =
      baseline - cheese_text_style_baseline_offset(cheese, text_style, font);
  f32 bottom = top + line_height;

  u32 index = cheese->text_run_count;
  u32 flat_start = 0;

  if (index > 0) {
    const cheese_text_run_t *prev = &cheese->text_runs[index - 1];
    flat_start = prev->flat_start + prev->text->len + 1;
  }

  f32 width = layout
                  ? layout->width
                  : cheese_text_style_measure(cheese, text_style, font, text);
  if (direction == CHEESE_TEXT_DIRECTION_AUTO && layout)
    direction = layout->base;

  u8 *copy = arena_alloc(cheese->frame_arena, u8, text->len + 1);
  memcpy(copy, text->base, text->len);
  copy[text->len] = '\0';

  string *held = arena_alloc(cheese->frame_arena, string, 1);
  held->base = copy;
  held->len = text->len;

  const cheese_text_layout_t *owned_layout = layout;
  if (layout) {
    cheese_text_layout_t *owned =
        arena_alloc(cheese->frame_arena, cheese_text_layout_t, 1);
    *owned = *layout;
    owned->text = (const cstr *)copy;
    owned_layout = owned;
  }

  cheese->text_runs[index] = (cheese_text_run_t){
      .text = held,
      .font = font,
      .x = x,
      .baseline = baseline,
      .top = top,
      .bottom = bottom,
      .width = width,
      .layout = owned_layout,
      .direction = direction,
      .letter_spacing = text_style->letter_spacing,
      .text_style = *text_style,
      .transform = cheese->transform,
      .flat_start = flat_start,
  };

  cheese->text_run_count++;

  cheese_text_select_t *selection = &cheese->selection;
  if (!selection->active)
    return;

  u32 run_start = flat_start;
  u32 run_end = flat_start + text->len;
  u32 start = cheese_text_select_start(selection);
  u32 end = cheese_text_select_end(selection);

  if (end <= run_start || start >= run_end)
    return;

  if (start < run_start)
    start = run_start;
  if (end > run_end)
    end = run_end;

  start -= run_start;
  end -= run_start;

  if (start == end)
    return;

  cheese_style_t *style = cheese_current_style(cheese);
  cheese_color_t color =
      style && style->focus_color ? style->focus_color : 0x803B82F6;

  if (owned_layout && owned_layout->line_count > 0) {
    for (u32 li = 0; li < owned_layout->line_count; li++) {
      const cheese_text_line_t *line = &owned_layout->lines[li];
      f32 lx = x + cheese_text_line_x(owned_layout, li);
      f32 ly = top + (f32)li * line_height;

      for (u32 i = 0; i < line->visual_count; i++) {
        const cheese_text_visual_t *visual =
            &owned_layout->visuals[line->visual_start + i];
        u32 from = start > visual->start ? start : visual->start;
        u32 to = end < visual->end ? end : visual->end;

        if (from >= to)
          continue;

        f32 oa = owned_layout->advances[from] -
                 owned_layout->advances[visual->start];
        f32 ob =
            owned_layout->advances[to] - owned_layout->advances[visual->start];
        f32 a = (visual->level & 1) ? visual->x + visual->width - oa
                                    : visual->x + oa;
        f32 b = (visual->level & 1) ? visual->x + visual->width - ob
                                    : visual->x + ob;

        if (a > b) {
          f32 swap = a;
          a = b;
          b = swap;
        }

        cheese_draw_rect_solid(cheese, (cheese_corners_t){0, 0, 0, 0}, lx + a,
                               ly, b - a, bottom - top, color);
      }
    }

    return;
  }

  f32 *prefix = arena_alloc_zeroed(cheese->frame_arena, f32, text->len + 1);
  cheese_text_style_prefix_widths(text_style, font, held, prefix);
  f32 sx = x + prefix[start];
  f32 ex = x + prefix[end];

  cheese_draw_rect_solid(cheese, (cheese_corners_t){0, 0, 0, 0}, sx, top,
                         ex - sx, bottom - top, color);
}

void cheese_selection_update(cheese_t *cheese) {
  if (!cheese)
    return;

  u32 pressed = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
  b32 left_press = (pressed & CHEESE_MOUSE_LEFT) != 0;

  u32 hover_index = 0;
  if (cheese->active_id == 0 && cheese_selection_hit(cheese, &hover_index))
    cheese_cursor_request(cheese, CHEESE_CURSOR_TEXT);

  u32 flat_len = cheese_selection_flat_len(cheese);
  if (cheese->selection.active &&
      (cheese->text_run_count == 0 || cheese->selection.anchor > flat_len ||
       cheese->selection.focus > flat_len))
    cheese_selection_clear(cheese);

  /* A press inside the text block the nearest line belongs to anchors at the
     closest position, so a paragraph's margin, a card's padding and the tail of
     a ragged line still select while a press on unrelated UI does not. */
  b32 start = false;
  if (left_press && cheese->active_id == 0) {
    u32 run, at;
    start = cheese_selection_nearest(cheese, &run, &at, null, null) &&
            cheese_selection_block_hit(cheese, run);
  }

  b32 captured = left_press && cheese->active_id != 0;

  if (left_press && cheese->active_id == 0 && !start)
    cheese_selection_clear(cheese);
  else if (!captured && cheese->text_run_count > 0) {
    cheese_selection_ctx_t ctx = {.cheese = cheese};
    cheese_text_model_t model;
    /* The logical window: a drag past it clamps to the first or last run. */
    const cheese_layout_t *root = &cheese->layout_stack[0];
    cheese_rect_t bounds = {0, 0, (u32)root->width, (u32)root->height};

    cheese_selection_model(&ctx, &model);
    cheese_text_select_pointer(cheese, &model, &cheese->selection, bounds);

    if (cheese->selection.dragging && cheese->active_id == 0)
      cheese->active_id = CHEESE_SELECTION_ID;
  }

  if (cheese->selection.active && cheese->edit_id == 0 &&
      (cheese->key_mods & CHEESE_MOD_CTRL) &&
      cheese_selection_copy_pressed(cheese))
    cheese_selection_copy(cheese);
}

void cheese_selection_clear(cheese_t *cheese) {
  if (!cheese)
    return;

  cheese_text_select_clear(&cheese->selection);

  if (cheese->active_id == CHEESE_SELECTION_ID)
    cheese->active_id = 0;
}

b32 cheese_selection_active(const cheese_t *cheese) {
  return cheese && cheese_text_select_has(&cheese->selection);
}

b32 cheese_selection_copy(cheese_t *cheese) {
  if (!cheese || !cheese->selection.active || !cheese->clipboard_set)
    return false;

  u32 flat_len = cheese_selection_flat_len(cheese);
  u32 start = cheese_text_select_start(&cheese->selection);
  u32 end = cheese_text_select_end(&cheese->selection);

  if (end > flat_len)
    end = flat_len;
  if (start > end)
    start = end;
  if (start == end)
    return false;

  const cstr *flat = cheese_selection_flat(cheese);
  if (!flat)
    return false;

  u8 *text = arena_alloc_zeroed(cheese->frame_arena, u8, end - start + 1);

  memcpy(text, flat + start, end - start);
  text[end - start] = '\0';

  cheese->clipboard_set(cheese->clipboard_userdata, (const cstr *)text);
  return true;
}

void cheese_text_select_pointer(cheese_t *cheese,
                                const cheese_text_model_t *model,
                                cheese_text_select_t *select,
                                cheese_rect_t bounds) {
  if (!cheese || !model || !select || !model->line_of || !model->caret_from_x ||
      !model->caret_move)
    return;

  f32 mx, my;
  cheese_mouse_local(cheese, &mx, &my);

  if (!(cheese->mouse_buttons & CHEESE_MOUSE_LEFT) &&
      select->click_timer > 0.0f) {
    select->click_timer -= cheese->delta_time;
    if (select->click_timer <= 0.0f) {
      select->click_timer = 0.0f;
      select->click_count = 0;
    }
  }

  u32 clicked = cheese->mouse_buttons & ~cheese->mouse_prev_buttons;
  f32 left = (f32)bounds.x;
  f32 top = (f32)bounds.y;
  f32 right = left + (f32)bounds.w;
  f32 bottom = top + (f32)bounds.h;
  b32 inside = mx >= left && mx < right && my >= top && my < bottom;

  if (clicked & CHEESE_MOUSE_LEFT) {
    if (!inside) {
      cheese_text_select_clear(select);
      return;
    }

    f32 dx = mx - select->click_x;
    f32 dy = my - select->click_y;
    if (select->click_timer > 0.0f && dx * dx + dy * dy <= 25.0f)
      select->click_count++;
    else
      select->click_count = 1;
    select->click_timer = 0.4f;
    select->click_x = mx;
    select->click_y = my;

    u32 at = model->caret_from_x(model->userdata,
                                 model->line_of(model->userdata, my), mx);
    at = cheese_text_select_at(model, at);

    if (!select->active || !(cheese->key_mods & CHEESE_MOD_SHIFT))
      select->anchor = at;
    select->focus = at;

    if (select->click_count == 2) {
      select->anchor =
          model->caret_move(model->userdata, at, -1, CHEESE_TEXT_WORD);
      select->focus =
          model->caret_move(model->userdata, at, 1, CHEESE_TEXT_WORD);
    } else if (select->click_count >= 3) {
      select->anchor =
          model->caret_move(model->userdata, at, -1, CHEESE_TEXT_LINE);
      select->focus =
          model->caret_move(model->userdata, at, 1, CHEESE_TEXT_LINE);
    }

    select->active = true;
    select->dragging = true;
    return;
  }

  if (!select->dragging)
    return;

  if (!(cheese->mouse_buttons & CHEESE_MOUSE_LEFT)) {
    select->dragging = false;
    return;
  }

  if (select->click_count >= 2) {
    f32 dx = mx - select->click_x;
    f32 dy = my - select->click_y;
    if (dx * dx + dy * dy <= 25.0f)
      return;
  }

  u32 at;
  if (my < top)
    at = 0;
  else if (my >= bottom)
    at = model->len;
  else
    at = model->caret_from_x(model->userdata,
                             model->line_of(model->userdata, my), mx);

  select->focus = cheese_text_select_at(model, at);
  select->active = true;
}

b32 cheese_text_select_key(cheese_t *cheese, const cheese_text_model_t *model,
                           cheese_text_select_t *select) {
  if (!cheese || !model || !select)
    return false;

  b32 consumed = false;

  for (u32 i = 0; i < cheese->key_event_count; i++)
    if (cheese_text_select_key_event(cheese, model, select,
                                     &cheese->key_events[i]))
      consumed = true;

  return consumed;
}

b32 cheese_text_select_key_event(cheese_t *cheese,
                                 const cheese_text_model_t *model,
                                 cheese_text_select_t *select,
                                 const cheese_key_event_t *event) {
  if (!cheese || !model || !select || !event)
    return false;

  u32 mods = event->mods;
  b32 ctrl = (mods & CHEESE_MOD_CTRL) != 0;

  if (ctrl && (event->key == CHEESE_KEY_A || event->codepoint == 'a' ||
               event->codepoint == 'A')) {
    select->anchor = 0;
    select->focus = model->len;
    select->active = true;
    return true;
  }

  if (!(mods & CHEESE_MOD_SHIFT) || !model->caret_move)
    return false;

  cheese_text_unit_t unit = ctrl ? CHEESE_TEXT_WORD : CHEESE_TEXT_CHAR;
  i32 direction;

  switch (event->key) {
  case CHEESE_KEY_LEFT:
    direction = -1;
    break;
  case CHEESE_KEY_RIGHT:
    direction = 1;
    break;
  case CHEESE_KEY_HOME:
    direction = -1;
    unit = CHEESE_TEXT_LINE;
    break;
  case CHEESE_KEY_END:
    direction = 1;
    unit = CHEESE_TEXT_LINE;
    break;
  default:
    return false;
  }

  u32 focus = cheese_text_select_at(model, select->focus);
  if (!select->active)
    select->anchor = focus;
  select->focus = model->caret_move(model->userdata, focus, direction, unit);
  select->active = true;
  return true;
}

u32 cheese_text_select_start(const cheese_text_select_t *select) {
  if (!select || !select->active)
    return 0;

  return select->anchor < select->focus ? select->anchor : select->focus;
}

u32 cheese_text_select_end(const cheese_text_select_t *select) {
  if (!select || !select->active)
    return 0;

  return select->anchor > select->focus ? select->anchor : select->focus;
}

b32 cheese_text_select_has(const cheese_text_select_t *select) {
  return select && select->active && select->anchor != select->focus;
}

void cheese_text_select_clear(cheese_text_select_t *select) {
  if (!select)
    return;

  *select = (cheese_text_select_t){0};
}

void cheese_text_select_draw(cheese_t *cheese, const cheese_text_model_t *model,
                             const cheese_text_select_t *select,
                             cheese_color_t color) {
  if (!cheese || !model || !select || !select->active || !model->caret_rect ||
      !model->line_range)
    return;

  u32 start = cheese_text_select_start(select);
  u32 end = cheese_text_select_end(select);
  if (start >= end)
    return;

  u32 first = 0;
  u32 last = 0;

  for (u32 line = 0; line <= model->len; line++) {
    u32 line_start, line_end;
    model->line_range(model->userdata, line, &line_start, &line_end);
    if (start <= line_end) {
      first = line;
      break;
    }
  }

  for (u32 line = first; line <= model->len; line++) {
    u32 line_start, line_end;
    model->line_range(model->userdata, line, &line_start, &line_end);
    last = line;
    if (end <= line_end)
      break;
  }

  for (u32 line = first; line <= last; line++) {
    u32 line_start, line_end;
    model->line_range(model->userdata, line, &line_start, &line_end);

    u32 at = start > line_start ? start : line_start;
    u32 to = end < line_end ? end : line_end;
    if (at >= to)
      continue;

    cheese_rect_t a = {0}, b = {0};
    if (model->line_rect && at == line_start && to == line_end) {
      model->line_rect(model->userdata, line, &a);
      b = a;
      b.x = a.x + (i32)a.w;
    } else {
      model->caret_rect(model->userdata, at, &a);
      model->caret_rect(model->userdata, to, &b);
    }

    f32 x0 = (f32)(a.x < b.x ? a.x : b.x);
    f32 x1 = (f32)(a.x < b.x ? b.x : a.x);

    cheese_draw_rect_solid(cheese, (cheese_corners_t){0, 0, 0, 0}, x0, (f32)a.y,
                           x1 - x0, (f32)a.h, color);
  }
}
