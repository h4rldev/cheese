/***********************************/

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dashboard.h"

/***********************************/

/** @brief Page padding, in logical pixels. */
#define DASH_PAD 20.0f
/** @brief Gap between page rows, in logical pixels. */
#define DASH_GAP 14.0f
/** @brief Height of the header row, in logical pixels. */
#define DASH_HEADER_H 44.0f
/** @brief Width of the settings sidebar, in logical pixels. */
#define DASH_SIDE_W 200.0f
/** @brief Height of one stat card, in logical pixels. */
#define DASH_CARD_H 98.0f
/** @brief Height of one gauge card, in logical pixels. */
#define DASH_GAUGE_H 166.0f
/** @brief Height of the services card, in logical pixels. */
#define DASH_SERVICES_H 162.0f
/** @brief Height of the activity card, in logical pixels. */
#define DASH_ACTIVITY_H 130.0f
/** @brief One full turn, in radians. */
#define DASH_TAU 6.28318531f

static const cheese_color_t dash_accents[DASHBOARD_ACCENTS] = {
    0xFF7C9BFF, 0xFF6EE7B7, 0xFFFFB86B, 0xFFFF7B9C};
static const cstr *const dash_range_names[3] = {"Day", "Week", "Month"};
static const cstr *const dash_accent_names[DASHBOARD_ACCENTS] = {
    "Blue", "Green", "Amber", "Rose"};
static const cstr *const dash_gauge_names[DASHBOARD_GAUGES] = {"CPU", "Memory",
                                                               "Disk"};
static const cstr *const dash_service_names[DASHBOARD_SERVICES] = {
    "api-gateway", "auth-service", "search-index", "media-worker"};
static const cstr *const dash_recent_text[3] = {"Deploy finished",
                                                "Cache warmed", "Backup due"};
static const b32 dash_recent_warn[3] = {false, false, true};

/** @brief Every figure the dashboard shows for one selected range. */
typedef struct {
  const cstr *caption;                     /**< Traffic card caption. */
  const cstr *spend_label;                 /**< Spend card label. */
  f32 requests;                            /**< Average requests/second. */
  f32 spend;                               /**< Spend over the range. */
  f32 spend_cap;                           /**< Spend shown as a full bar. */
  f32 uptime;                              /**< Uptime fraction. */
  u32 alerts;                              /**< Alerts raised. */
  f32 load[DASHBOARD_GAUGES];              /**< CPU, memory, disk load. */
  const cstr *latency[DASHBOARD_SERVICES]; /**< Service latencies. */
  const cstr *status[DASHBOARD_SERVICES];  /**< Service statuses. */
  u32 warn_mask;                           /**< Bit per degraded service. */
} dash_range_data_t;

static const dash_range_data_t dash_ranges[3] = {
    {"Live, sampled every 0.4 s",
     "SPEND TODAY",
     64.0f,
     129.15f,
     200.0f,
     0.9998f,
     12,
     {0.62f, 0.47f, 0.81f},
     {"42 ms", "18 ms", "210 ms", "64 ms"},
     {"healthy", "healthy", "degraded", "healthy"},
     1u << 2},
    {"Averaged over this week",
     "SPEND THIS WEEK",
     58.0f,
     812.40f,
     1000.0f,
     0.9994f,
     47,
     {0.68f, 0.52f, 0.83f},
     {"48 ms", "21 ms", "260 ms", "70 ms"},
     {"healthy", "healthy", "degraded", "healthy"},
     1u << 2},
    {"Averaged over this month",
     "SPEND THIS MONTH",
     61.0f,
     3241.80f,
     4000.0f,
     0.9971f,
     138,
     {0.74f, 0.58f, 0.86f},
     {"55 ms", "25 ms", "340 ms", "82 ms"},
     {"healthy", "degraded", "degraded", "healthy"},
     (1u << 1) | (1u << 2)},
};

/**
 * @brief Resolve the selected range's figures.
 *
 * @param index The selected range index.
 *
 * @return The range's figures, or range 0 when the index is out of bounds.
 */
static const dash_range_data_t *dash_range(i32 index) {
  if (index < 0 || index > 2)
    index = 0;
  return &dash_ranges[index];
}

//
//
//

/**
 * @brief Draw one aligned text run at a placed rect.
 * @details Measures the run, aligns it horizontally, and draws it inside the
 * style's own scope, so the drawn size matches the measured size.
 *
 * @param cheese The frame's cheese context.
 * @param style The style supplying text metrics and decorations.
 * @param font The font to draw with.
 * @param x,y,w The placed rect.
 * @param text The text to draw.
 * @param color The text color.
 * @param align The horizontal alignment within the rect.
 */
static void dash_text(cheese_t *cheese, const cheese_style_t *style,
                      cheese_font_t *font, f32 x, f32 y, f32 w,
                      const cstr *text, cheese_color_t color,
                      cheese_alignment_t align) {
  const string *s = string_from_cstr(cheese->frame_arena, text);
  f32 tw = cheese_text_measure(cheese, style, font, s);
  f32 th = cheese_text_line_height(cheese, style, font);
  f32 tx = cheese_text_align_x(align, x, w, tw);
  cheese_push_scope(cheese, *style, null);
  cheese_draw_text(cheese, tx, y + th * 0.75f, s, font, color, 1.0f);
  cheese_pop_scope(cheese);
}

//
//
//

/**
 * @brief Place one full-width text line in the current layout.
 *
 * @param cheese The frame's cheese context.
 * @param style The style supplying text metrics.
 * @param font The font to draw with.
 * @param text The text to draw.
 * @param color The text color.
 */
static void dash_line(cheese_t *cheese, const cheese_style_t *style,
                      cheese_font_t *font, const cstr *text,
                      cheese_color_t color) {
  f32 w = 0.0f;
  f32 h = cheese_text_line_height(cheese, style, font);
  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);
  dash_text(cheese, style, font, x, y, w, text, color, CHEESE_ALIGN_START);
}

//
//
//

/**
 * @brief Subscription handler for the simulated request rate.
 * @details Counts dispatched updates, so the dashboard can show that the
 * subscribe/dispatch pair is live.
 *
 * @param state The value that changed.
 * @param userdata The dashboard state.
 */
static void dash_live_changed(cheese_state_t *state, void *userdata) {
  (void)state;
  example_dashboard_t *d = userdata;
  if (d)
    d->events++;
}

//
//
//

/**
 * @brief A draw filter that tints the accent card's primitives.
 * @details Every rect the sparkline draws in this scope becomes the animated
 * accent color, so the bars never repeat it per call.
 *
 * @param cheese The active frame.
 * @param primitive The primitive about to be drawn.
 * @param userdata The dashboard state.
 *
 * @return False, so the mutated primitive is drawn normally.
 */
static b32 dash_spark_filter(cheese_t *cheese, cheese_primitive_t *primitive,
                             void *userdata) {
  (void)cheese;
  example_dashboard_t *d = userdata;
  if (!d)
    return false;

  if (primitive->kind == CHEESE_PRIMITIVE_RECT)
    primitive->rect.colors = cheese_gradient_solid(d->accent_anim.current);

  return false;
}

//
//
//

/**
 * @brief A deterministic 0..1 hash for the sparkline's bar heights.
 *
 * @param x The seed.
 *
 * @return A value in 0..1.
 */
static f32 dash_noise(u32 x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return (f32)(x & 0xFFFFu) / 65535.0f;
}

//
//
//

/**
 * @brief Draw a bar sparkline under the accent draw filter.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param x,y,w,h The sparkline rect.
 * @param value The request rate shaping the bars.
 * @param range The selected range, so each range has its own series.
 */
static void dash_sparkline(cheese_t *cheese, example_dashboard_t *d, f32 x,
                           f32 y, f32 w, f32 h, u32 value, i32 range) {
  cheese_style_t filter = cheese_style_new();
  cheese_style_set_draw_filter(cheese, &filter, dash_spark_filter, d);
  cheese_push_scope(cheese, filter, null);

  u32 bars = 22;
  f32 gap = 3.0f;
  f32 bw = (w - gap * (f32)(bars - 1)) / (f32)bars;
  cheese_corners_t radius = {2.0f, 2.0f, 2.0f, 2.0f};

  for (u32 i = 0; i < bars; i++) {
    f32 base = 0.52f + 0.22f * sinf((f32)i * 0.55f + (f32)d->ticks * 0.35f +
                                    (f32)range * 1.7f);
    f32 n = dash_noise((u32)i * 2654435761u ^ value * 97u ^ d->ticks ^
                       (u32)range * 7919u);
    f32 t = base + (n - 0.5f) * 0.4f;
    if (t < 0.15f)
      t = 0.15f;
    if (t > 1.0f)
      t = 1.0f;
    f32 bh = h * t;
    cheese_draw_rect(cheese, radius, x + (f32)i * (bw + gap), y + h - bh, bw,
                     bh, cheese_gradient_solid(0xFFFFFFFF));
  }

  cheese_pop_scope(cheese);
}

//
//
//

/**
 * @brief One gauge's normalised value for the selected range.
 *
 * @param d The dashboard state.
 * @param index The gauge index.
 *
 * @return The value in 0..1.
 */
static f32 dash_gauge_value(example_dashboard_t *d, i32 index) {
  const dash_range_data_t *rd = dash_range(cheese_state_get_i32(d->range));
  f32 v = rd->load[index];
  if (v > 0.97f)
    v = 0.97f;
  if (v < 0.0f)
    v = 0.0f;
  return v;
}

//
//
//

/**
 * @brief Stroke a two-tone progress ring.
 * @details Draws the full track, then the value arc clockwise from twelve
 * o'clock, both through the renderer's anti-aliased arc primitive.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param pal The active palette.
 * @param cx,cy The ring center.
 * @param dia The ring diameter.
 * @param value The filled fraction, 0..1.
 */
static void dash_ring(cheese_t *cheese, example_dashboard_t *d,
                      const cheese_theme_t *pal, f32 cx, f32 cy, f32 dia,
                      f32 value) {
  f32 radius = dia * 0.5f;
  f32 thickness = 10.0f;

  cheese_draw_arc(cheese, cx, cy, radius, 0.0f, DASH_TAU, thickness,
                  pal->surface_variant);

  if (value <= 0.0f)
    return;
  if (value > 1.0f)
    value = 1.0f;

  // The arc shader clips a sweep with two half-planes, which only selects the
  // short way round; a sweep past half a turn must be split into convex
  // chunks. Adjacent chunks overlap by a hair so their flat caps leave no seam.
  f32 sweep = DASH_TAU * value;
  f32 start = -DASH_TAU * 0.25f;
  const f32 chunk = DASH_TAU * 0.25f;
  u32 parts = (u32)ceilf(sweep / chunk);
  if (parts == 0)
    parts = 1;
  f32 step = sweep / (f32)parts;
  for (u32 i = 0; i < parts; i++) {
    f32 a = start + step * (f32)i;
    f32 b = a + step + (i + 1 < parts ? 0.02f : 0.0f);
    cheese_draw_arc(cheese, cx, cy, radius, a, b, thickness,
                    d->accent_anim.current);
  }
}

//
//
//

/**
 * @brief Draw one clickable gauge card through the widget seam.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param pal The active palette.
 * @param index The gauge index.
 * @param x,y,w,h The card rect.
 */
static void dash_gauge(cheese_t *cheese, example_dashboard_t *d,
                       const cheese_theme_t *pal, i32 index, f32 x, f32 y,
                       f32 w, f32 h) {
  cheese_semantics_t sem = {.key = dash_gauge_names[index],
                            .name = dash_gauge_names[index]};
  cheese_widget_t scope = {0};
  cheese_widget_begin(cheese, sem, CHEESE_ROLE_BUTTON, x, y, w, h, &scope);

  u32 state = scope.state;
  if (scope.pressed || scope.active)
    state |= CHEESE_STATE_PRESSED;

  cheese_style_t card;
  cheese_style_resolve_scoped(cheese, &card, CHEESE_ROLE_NONE, "dash-card",
                              null);
  cheese_style_apply_state(cheese, &card, state);
  cheese_style_prop_set_color(
      cheese, &card, cheese->core_props.focus_ring_color, pal->primary);
  cheese_style_prop_set_f32(cheese, &card, cheese->core_props.focus_ring_width,
                            2.0f);

  f32 alpha =
      cheese_style_prop_get_f32(&card, cheese->core_props.opacity, 1.0f);
  cheese_draw_bg(cheese, &card, x, y, w, h, card.bg_color, 0, alpha);
  cheese_draw_border(cheese, &card, x, y, w, h);

  cheese_style_t label = cheese_style_new();
  cheese_style_set_text_color(&label, pal->on_surface_variant);
  cheese_style_set_font_size(&label, 20);
  dash_text(cheese, &label, d->font, x + 16.0f, y + 12.0f, w - 32.0f,
            dash_gauge_names[index], pal->on_surface_variant,
            CHEESE_ALIGN_START);

  cheese_layout_t box = cheese_layout_default();
  box.x = x + 16.0f;
  box.y = y + 40.0f;
  box.width = w - 32.0f;
  box.height = h - 56.0f;
  box.container_w = box.width;
  box.container_h = box.height;
  cheese_layout_set_align_x(&box, CHEESE_ALIGN_CENTER);
  cheese_layout_set_align_y(&box, CHEESE_ALIGN_CENTER);

  f32 dia = min(box.width, box.height);
  f32 cx = box.x + box.width * 0.5f;
  f32 cy = box.y + box.height * 0.5f;

  f32 value = dash_gauge_value(d, index);
  dash_ring(cheese, d, pal, cx, cy, dia, value);

  char buf[16];
  snprintf(buf, sizeof buf, "%u%%", (u32)(value * 100.0f + 0.5f));
  cheese_style_t num = cheese_style_new();
  cheese_style_set_text_color(&num, pal->on_surface);
  cheese_style_set_font_size(&num, 24);
  f32 tw = cheese_text_measure(cheese, &num, d->font,
                               string_from_cstr(cheese->frame_arena, buf));
  f32 th = cheese_text_line_height(cheese, &num, d->font);
  cheese_push_scope(cheese, num, null);
  cheese_draw_text(cheese, cx - tw * 0.5f, cy + th * 0.25f,
                   string_from_cstr(cheese->frame_arena, buf), d->font,
                   pal->on_surface, 1.0f);
  cheese_pop_scope(cheese);

  if (cheese_widget_activated(cheese, &scope)) {
    cheese_state_set_i32(d->detail, index + 1);
    cheese_popup_open(cheese, &d->detail_popup);
  }
  if (scope.hovered)
    cheese_cursor_request(cheese, CHEESE_CURSOR_POINTER);

  cheese_widget_emit(cheese, sem, CHEESE_ROLE_BUTTON, dash_gauge_names[index],
                     buf, value > 0.8f ? CHEESE_STATE_ACTIVE : 0, &scope);
  if (scope.focused)
    cheese_draw_focus_ring(cheese, &card, x, y, w, h);
}

//
//
//

/**
 * @brief Draw one stat card: a label, a value, and a load bar.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param pal The active palette.
 * @param label The card's label.
 * @param value The card's value text.
 * @param load The load bar's fraction, 0..1 (0 hides the bar).
 * @param x,y,w,h The card rect.
 */
static void dash_stat_card(cheese_t *cheese, example_dashboard_t *d,
                           const cheese_theme_t *pal, const cstr *label,
                           const cstr *value, f32 load, f32 x, f32 y, f32 w,
                           f32 h) {
  cheese_layout_t inner = cheese_layout_default();
  cheese_layout_set_horizontal(&inner, false);
  cheese_layout_set_spacing(&inner, 3.0f);
  cheese_layout_set_cross(&inner, CHEESE_SIZE_FILL, 0.0f);

  cheese_begin_container(cheese, "dash-tight",
                         (cheese_semantics_t){.name = label}, x, y,
                         cheese_px(w), cheese_px(h), &inner);

  cheese_style_t small = cheese_style_new();
  cheese_style_set_text_color(&small, pal->on_surface_variant);
  cheese_style_set_font_size(&small, 12);
  dash_line(cheese, &small, d->font, label, pal->on_surface_variant);

  cheese_style_t big = cheese_style_new();
  cheese_style_set_text_color(&big, pal->on_surface);
  cheese_style_set_font_size(&big, 26);
  dash_line(cheese, &big, d->font, value, pal->on_surface);

  if (load > 0.0f)
    cheese_progress_bar_auto(cheese, null, (cheese_semantics_t){.name = label},
                             cheese_val_f32(load));

  cheese_end_container(cheese);
}

//
//
//

/**
 * @brief Draw one recent-activity line with a colored dot.
 *
 * @param cheese The frame's cheese context.
 * @param font The font to draw with.
 * @param pal The active palette.
 * @param text The line's text.
 * @param warn Whether the dot uses the warning color.
 */
static void dash_recent(cheese_t *cheese, cheese_font_t *font,
                        const cheese_theme_t *pal, const cstr *text, b32 warn) {
  f32 w = 0.0f, h = 18.0f;
  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  cheese_corners_t dot = {3.0f, 3.0f, 3.0f, 3.0f};
  cheese_draw_rect(cheese, dot, x, y + 6.0f, 6.0f, 6.0f,
                   cheese_gradient_solid(warn ? pal->warning : pal->success));

  cheese_style_t small = cheese_style_new();
  cheese_style_set_text_color(&small, pal->on_surface_variant);
  cheese_style_set_font_size(&small, 12);
  dash_text(cheese, &small, font, x + 14.0f, y, w - 14.0f, text,
            pal->on_surface_variant, CHEESE_ALIGN_START);
}

//
//
//

/**
 * @brief Draw the settings sidebar.
 * @details Uptime ring, accent swatches fed by the property bag, an accent
 * dropdown, the live-updates toggle, a refresh button, and recent activity.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param pal The active palette.
 * @param x,y,w,h The sidebar card rect.
 * @param accent The selected accent index.
 * @param rd The range data.
 */
static void dash_sidebar(cheese_t *cheese, example_dashboard_t *d,
                         const cheese_theme_t *pal, f32 x, f32 y, f32 w, f32 h,
                         i32 accent, const dash_range_data_t *rd) {
  cheese_layout_t inner = cheese_layout_default();
  cheese_layout_set_horizontal(&inner, false);
  cheese_layout_set_spacing(&inner, 8.0f);
  cheese_layout_set_cross(&inner, CHEESE_SIZE_FILL, 0.0f);

  cheese_begin_container(cheese, "dash-card",
                         (cheese_semantics_t){.name = "Settings"}, x, y,
                         cheese_px(w), cheese_px(h), &inner);

  cheese_style_t small = cheese_style_new();
  cheese_style_set_text_color(&small, pal->on_surface_variant);
  cheese_style_set_font_size(&small, 12);
  dash_line(cheese, &small, d->font, "UPTIME", pal->on_surface_variant);

  f32 rw = 0.0f, rh = 110.0f;
  f32 rx, ry;
  cheese_layout_place(cheese, &rw, &rh, &rx, &ry);
  f32 dia = min(rw, rh);
  dash_ring(cheese, d, pal, rx + rw * 0.5f, ry + rh * 0.5f, dia, rd->uptime);

  char uptime[16];
  snprintf(uptime, sizeof uptime, "%.2f%%", (double)(rd->uptime * 100.0f));

  cheese_style_t big = cheese_style_new();
  cheese_style_set_text_color(&big, pal->on_surface);
  cheese_style_set_font_size(&big, 20);
  f32 tw = cheese_text_measure(cheese, &big, d->font,
                               string_from_cstr(cheese->frame_arena, uptime));
  f32 th = cheese_text_line_height(cheese, &big, d->font);
  cheese_push_scope(cheese, big, null);
  cheese_draw_text(cheese, rx + rw * 0.5f - tw * 0.5f,
                   ry + rh * 0.5f + th * 0.25f,
                   string_from_cstr(cheese->frame_arena, uptime), d->font,
                   pal->on_surface, 1.0f);
  cheese_pop_scope(cheese);

  dash_line(cheese, &small, d->font, "ACCENT", pal->on_surface_variant);

  cheese_layout_t row = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&row, true);
  cheese_layout_set_spacing(&row, 10.0f);
  cheese_layout_set_cross(&row, CHEESE_SIZE_FIT, 0.0f);
  cheese_push_layout(cheese, row);

  cheese_style_t strip = cheese_style_new();
  cheese_style_set_bg_color(&strip, pal->surface_variant);
  cheese_style_set_corner_radius_uniform(&strip, 7.0f);

  for (i32 i = 0; i < DASHBOARD_ACCENTS; i++) {
    f32 sw = 26.0f, sh = 26.0f;
    f32 sx, sy;
    cheese_layout_place(cheese, &sw, &sh, &sx, &sy);

    cheese_style_t overridden = cheese_style_new();
    cheese_style_override(cheese->frame_arena, &overridden, &strip);
    cheese_style_prop_set_color(cheese, &overridden, d->accent_prop,
                                dash_accents[i]);

    cheese_style_t merged = cheese_style_new();
    cheese_style_merge(cheese->frame_arena, &merged, &overridden);
    cheese_color_t color =
        cheese_style_prop_get_color(&merged, d->accent_prop, pal->outline);

    if (i == accent) {
      cheese_corners_t ring = {9.0f, 9.0f, 9.0f, 9.0f};
      cheese_draw_rect(cheese, ring, sx - 2.0f, sy - 2.0f, sw + 4.0f, sh + 4.0f,
                       cheese_gradient_solid(pal->on_surface));
    }

    cheese_draw_rect(cheese, merged.corner_radius, sx, sy, sw, sh,
                     cheese_gradient_solid(color));
  }

  cheese_pop_layout(cheese);
  cheese_advance_cursor(cheese, 0.0f, 30.0f);

  f32 dw = 0.0f, dh = 34.0f;
  f32 dx, dy;
  cheese_layout_place(cheese, &dw, &dh, &dx, &dy);
  i32 picked = cheese_dropdown(
      cheese, null, (cheese_semantics_t){.name = "Accent"}, dx, dy, dw, dh,
      cheese_val_state(d->accent), dash_accent_names, DASHBOARD_ACCENTS,
      &d->accent_popup, d->font);
  if (picked >= 0)
    cheese_state_set_i32(d->accent, picked);

  cheese_checkbox_auto(
      cheese, null, (cheese_semantics_t){.name = "Live updates"},
      cheese_val_state(d->live_on), cheese_val_str("Live updates"), d->font);

  f32 bw = 0.0f, bh = 34.0f;
  f32 bx, by;
  cheese_layout_place(cheese, &bw, &bh, &bx, &by);
  if (cheese_button(cheese, null, (cheese_semantics_t){.name = "Refresh"}, bx,
                    by, bw, bh, cheese_val_str("Refresh"), d->font,
                    pal->primary_container, pal->primary,
                    pal->on_primary_container)) {
    d->ticks++;
    cheese_state_set_u32(d->live, 48u + (d->ticks * 37u) % 41u);
    cheese_toast_push(&d->toasts, "Metrics refreshed", 2.5f);
  }

  f32 ew = 0.0f, eh = 34.0f;
  f32 ex, ey;
  cheese_layout_place(cheese, &ew, &eh, &ex, &ey);
  if (cheese_button(cheese, null, (cheese_semantics_t){.name = "Export"}, ex,
                    ey, ew, eh, cheese_val_str("Export report"), d->font,
                    pal->surface_variant, pal->outline, pal->on_surface))
    cheese_toast_push(&d->toasts, "Report exported", 2.5f);

  dash_line(cheese, &small, d->font, "RECENT", pal->on_surface_variant);
  for (u32 i = 0; i < 3; i++)
    dash_recent(cheese, d->font, pal, dash_recent_text[i], dash_recent_warn[i]);

  dash_line(cheese, &small, d->font, "v2.4.0 - local cluster",
            pal->on_surface_variant);

  cheese_end_container(cheese);
}

//
//
//

/**
 * @brief Draw the services table card.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param pal The active palette.
 * @param x,y,w,h The card rect.
 * @param rd The range data.
 */
static void dash_services(cheese_t *cheese, example_dashboard_t *d,
                          const cheese_theme_t *pal, f32 x, f32 y, f32 w, f32 h,
                          const dash_range_data_t *rd) {
  cheese_layout_t inner = cheese_layout_default();
  cheese_layout_set_horizontal(&inner, false);
  cheese_layout_set_spacing(&inner, 3.0f);
  cheese_layout_set_cross(&inner, CHEESE_SIZE_FILL, 0.0f);

  cheese_begin_container(cheese, "dash-tight",
                         (cheese_semantics_t){.name = "Services"}, x, y,
                         cheese_px(w), cheese_px(h), &inner);

  cheese_style_t small = cheese_style_new();
  cheese_style_set_text_color(&small, pal->on_surface_variant);
  cheese_style_set_font_size(&small, 12);
  dash_line(cheese, &small, d->font, "SERVICES", pal->on_surface_variant);

  f32 hw = 0.0f, hh = 16.0f;
  f32 hx, hy;
  cheese_layout_place(cheese, &hw, &hh, &hx, &hy);
  dash_text(cheese, &small, d->font, hx, hy, hw * 0.5f, "SERVICE",
            pal->on_surface_variant, CHEESE_ALIGN_START);
  dash_text(cheese, &small, d->font, hx + hw * 0.5f, hy, hw * 0.3f, "STATUS",
            pal->on_surface_variant, CHEESE_ALIGN_START);
  dash_text(cheese, &small, d->font, hx, hy, hw, "LATENCY",
            pal->on_surface_variant, CHEESE_ALIGN_END);

  f32 lw = 0.0f, lh = 1.0f;
  f32 lx, ly;
  cheese_layout_place(cheese, &lw, &lh, &lx, &ly);
  cheese_draw_rect(cheese, (cheese_corners_t){0}, lx, ly, lw, 1.0f,
                   cheese_gradient_solid(pal->outline));

  for (u32 i = 0; i < DASHBOARD_SERVICES; i++) {
    f32 rw = 0.0f, rh = 19.0f;
    f32 rx, ry;
    cheese_layout_place(cheese, &rw, &rh, &rx, &ry);

    cheese_style_t name = cheese_style_new();
    cheese_style_set_text_color(&name, pal->on_surface);
    cheese_style_set_font_size(&name, 13);
    dash_text(cheese, &name, d->font, rx, ry, rw * 0.5f, dash_service_names[i],
              pal->on_surface, CHEESE_ALIGN_START);

    cheese_style_t status = cheese_style_new();
    b32 warn = (rd->warn_mask & (1u << i)) != 0u;
    cheese_color_t tone = warn ? pal->warning : pal->success;
    cheese_style_set_text_color(&status, tone);
    cheese_style_set_font_size(&status, 12);
    dash_text(cheese, &status, d->font, rx + rw * 0.5f, ry, rw * 0.3f,
              rd->status[i], tone, CHEESE_ALIGN_START);

    cheese_style_t latency = cheese_style_new();
    cheese_style_set_text_color(&latency, pal->on_surface_variant);
    cheese_style_set_font_size(&latency, 12);
    dash_text(cheese, &latency, d->font, rx, ry, rw, rd->latency[i],
              pal->on_surface_variant, CHEESE_ALIGN_END);
  }

  cheese_end_container(cheese);
}

//
//
//

/**
 * @brief Draw the live traffic card: a smoothed count and a sparkline.
 *
 * @param cheese The frame's cheese context.
 * @param d The dashboard state.
 * @param pal The active palette.
 * @param x,y,w,h The card rect.
 * @param rd The range data.
 * @param range The time range.
 */
static void dash_activity(cheese_t *cheese, example_dashboard_t *d,
                          const cheese_theme_t *pal, f32 x, f32 y, f32 w, f32 h,
                          const dash_range_data_t *rd, i32 range) {
  cheese_layout_t inner = cheese_layout_default();
  cheese_layout_set_horizontal(&inner, false);
  cheese_layout_set_spacing(&inner, 4.0f);
  cheese_layout_set_cross(&inner, CHEESE_SIZE_FILL, 0.0f);

  cheese_begin_container(cheese, "dash-tight",
                         (cheese_semantics_t){.name = "Live traffic"}, x, y,
                         cheese_px(w), cheese_px(h), &inner);

  cheese_style_t small = cheese_style_new();
  cheese_style_set_text_color(&small, pal->on_surface_variant);
  cheese_style_set_font_size(&small, 12);
  dash_line(cheese, &small, d->font,
            range == 0 ? "LIVE REQUESTS / SEC" : "REQUESTS / SEC",
            pal->on_surface_variant);

  u32 shown = range == 0 ? (u32)(d->live_anim.current + 0.5f)
                         : (u32)(rd->requests + 0.5f);
  char buf[64];
  snprintf(buf, sizeof buf, "%u", shown);

  cheese_style_t big = cheese_style_new();
  cheese_style_set_text_color(&big, d->accent_anim.current);
  cheese_style_set_font_size(&big, 26);
  dash_line(cheese, &big, d->font, buf, d->accent_anim.current);

  f32 sw = 0.0f, sh = 26.0f;
  f32 sx, sy;
  cheese_layout_place(cheese, &sw, &sh, &sx, &sy);
  dash_sparkline(cheese, d, sx, sy, sw, sh, shown, range);

  dash_line(cheese, &small, d->font, rd->caption, pal->on_surface_variant);
  cheese_end_container(cheese);
}

//
//
//

/**
 * @brief Advance the simulated stream by one step.
 * @details Writes a new request rate and spend total and dispatches the
 * store's subscriptions.
 *
 * @param d The dashboard state.
 */
static void dash_step(example_dashboard_t *d) {
  if (!d || !d->store)
    return;

  d->ticks++;
  u32 live = 48u + (d->ticks * 37u) % 41u;
  f64 spend = cheese_state_get_f64(d->spend) + (f64)live * 0.0004 + 0.0021;
  cheese_state_set_u32(d->live, live);
  cheese_state_set_f64(d->spend, spend);
  cheese_state_dispatch(d->store);
}

//
//
//

/**
 * @brief Draw the deferred gauge detail modal.
 *
 * @param cheese The frame's cheese context.
 * @param userdata The dashboard state.
 */
static void dash_detail_draw(cheese_t *cheese, void *userdata) {
  example_dashboard_t *d = userdata;
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 x = (f32)d->panel.x;
  f32 y = (f32)d->panel.y;
  f32 w = (f32)d->panel.w;
  f32 h = (f32)d->panel.h;

  cheese_style_t panel;
  cheese_style_resolve_scoped(cheese, &panel, CHEESE_ROLE_NONE, "dash-card",
                              null);
  cheese_style_prop_set_color(cheese, &panel, cheese->core_props.border_color,
                              pal->outline);
  cheese_style_prop_set_f32(cheese, &panel, cheese->core_props.border_width,
                            1.0f);
  cheese_draw_bg(cheese, &panel, x, y, w, h, panel.bg_color, 0, 1.0f);
  cheese_draw_border(cheese, &panel, x, y, w, h);

  i32 index = cheese_state_get_i32(d->detail) - 1;
  if (index < 0 || index >= DASHBOARD_GAUGES)
    index = 0;

  cheese_style_t title = cheese_style_new();
  cheese_style_set_text_color(&title, pal->on_surface);
  cheese_style_set_font_size(&title, 20);
  dash_text(cheese, &title, d->font, x + 20.0f, y + 16.0f, w - 40.0f,
            dash_gauge_names[index], pal->on_surface, CHEESE_ALIGN_START);

  char buf[32];
  snprintf(buf, sizeof buf, "%u%%",
           (u32)(dash_gauge_value(d, index) * 100.0f + 0.5f));
  cheese_style_t num = cheese_style_new();
  cheese_style_set_text_color(&num, d->accent_anim.current);
  cheese_style_set_font_size(&num, 40);
  dash_text(cheese, &num, d->font, x + 20.0f, y + 50.0f, w - 40.0f, buf,
            d->accent_anim.current, CHEESE_ALIGN_START);

  cheese_style_t body = cheese_style_new();
  cheese_style_set_text_color(&body, pal->on_surface_variant);
  cheese_style_set_font_size(&body, 13);
  dash_text(cheese, &body, d->font, x + 20.0f, y + 112.0f, w - 40.0f,
            "Fed by the simulated stream.", pal->on_surface_variant,
            CHEESE_ALIGN_START);
  dash_text(cheese, &body, d->font, x + 20.0f, y + h - 34.0f, w - 40.0f,
            "Click outside or press Escape.", pal->on_surface_variant,
            CHEESE_ALIGN_START);

  cheese_popup_dismissed(cheese, &d->detail_popup, d->panel);
}

//
//
//

void dashboard_init(example_dashboard_t *s, cheese_state_store_t *store,
                    cheese_font_t *font) {
  memset(s, 0, sizeof *s);
  s->font = font;
  s->store = store;
  s->range = cheese_state_i32(store, "dashboard/range", 0);
  s->accent = cheese_state_i32(store, "dashboard/accent", 0);
  s->live = cheese_state_u32(store, "dashboard/live", 64);
  s->spend = cheese_state_f64(store, "dashboard/spend", 128.40);
  s->live_on = cheese_state_b32(store, "dashboard/live_on", true);
  s->detail = cheese_state_i32(store, "dashboard/detail", 0);
  s->debug = cheese_state_b32(store, "dashboard/debug", false);

  s->accent_anim.from = dash_accents[0];
  s->accent_anim.to = dash_accents[0];
  s->accent_anim.current = dash_accents[0];
  s->accent_anim.progress.current = 1.0f;
  s->accent_anim.progress.target = 1.0f;
  s->accent_anim.progress.duration = 0.25f;
  s->accent_anim.progress.ease = CHEESE_EASE_OUT_CUBIC;

  s->live_anim.current = 64.0f;
  s->live_anim.target = 64.0f;
  s->live_anim.speed = 9.0f;

  s->live_sub = cheese_state_subscribe(s->live, dash_live_changed, s);
}

void dashboard_tick(example_dashboard_t *s, f32 dt) {
  if (!s || !s->store)
    return;

  cheese_toast_tick(&s->toasts, dt);

  if (!cheese_state_get_b32(s->live_on))
    return;

  s->clock += dt > 0.0f ? dt : 0.0f;
  while (s->clock >= 0.4f) {
    s->clock -= 0.4f;
    dash_step(s);
  }
}

void dashboard_draw(cheese_t *cheese, example_dashboard_t *s) {
  if (!cheese || !s)
    return;

  if (!cheese_theme_palette(cheese)) {
    cheese_theme_t dark = cheese_theme_dark();
    cheese_theme_apply(cheese, &dark);
  }
  const cheese_theme_t *pal = cheese_theme_palette(cheese);

  if (s->accent_prop == 0)
    s->accent_prop = cheese_style_prop_register(cheese, "dashboard/accent",
                                                CHEESE_PROP_COLOR);

  i32 accent = cheese_state_bind_i32(s->accent);
  if (accent < 0 || accent >= DASHBOARD_ACCENTS)
    accent = 0;
  if (dash_accents[accent] != s->accent_anim.to)
    cheese_anim_color_transition(&s->accent_anim, dash_accents[accent], 0.25f,
                                 CHEESE_EASE_OUT_CUBIC);
  cheese_anim_color_tick(cheese, &s->accent_anim, cheese->delta_time);

  u32 live = cheese_state_bind_u32(s->live);
  cheese_anim_f32_to(&s->live_anim, (f32)live);
  cheese_anim_f32_tick(cheese, &s->live_anim, cheese->delta_time);

  f64 spend = cheese_state_bind_f64(s->spend);
  i32 detail = cheese_state_bind_i32(s->detail);
  b32 debug = cheese_state_bind_b32(s->debug);
  i32 range = cheese_state_bind_i32(s->range);
  const dash_range_data_t *rd = dash_range(range);

  cheese_style_t page_style = cheese_style_new();
  cheese_style_set_bg_color(&page_style, pal->background);
  cheese_style_set_padding_uniform(&page_style, DASH_PAD);
  cheese_style_class_register(cheese, "dash-page", page_style);

  cheese_style_t card_style = cheese_style_new();
  cheese_style_set_bg_color(&card_style, pal->surface);
  cheese_style_set_corner_radius_uniform(&card_style, pal->radius_lg);
  cheese_style_set_padding_uniform(&card_style, 16.0f);
  cheese_style_class_register(cheese, "dash-card", card_style);

  cheese_style_t tight_style = cheese_style_new();
  cheese_style_set_bg_color(&tight_style, pal->surface);
  cheese_style_set_corner_radius_uniform(&tight_style, pal->radius_lg);
  cheese_style_set_padding_uniform(&tight_style, 12.0f);
  cheese_style_class_register(cheese, "dash-tight", tight_style);

  cheese_style_t scrim = cheese_style_new();
  cheese_style_set_bg_color(&scrim, 0x99000000);
  cheese_style_class_register(cheese, "dash-scrim", scrim);

  cheese_style_t toast = cheese_style_new();
  cheese_style_set_bg_color(&toast, pal->surface);
  cheese_style_set_text_color(&toast, pal->on_surface);
  cheese_style_set_corner_radius_uniform(&toast, pal->radius_md);
  cheese_style_prop_set_color(cheese, &toast, cheese->core_props.border_color,
                              pal->outline);
  cheese_style_prop_set_f32(cheese, &toast, cheese->core_props.border_width,
                            1.0f);
  cheese_style_class_register(cheese, "dash-toast", toast);

  cheese_begin_container_auto(cheese, "dash-page",
                              (cheese_semantics_t){.name = "Dashboard"},
                              cheese_pct(1.0f), cheese_pct(1.0f));
  cheese_layout_set_horizontal(cheese_current_layout(cheese), false);
  cheese_layout_set_spacing(cheese_current_layout(cheese), DASH_GAP);

  cheese_layout_t row = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&row, true);
  cheese_layout_set_spacing(&row, 12.0f);
  cheese_layout_set_cross(&row, CHEESE_SIZE_FIT, 0.0f);
  cheese_push_layout(cheese, row);

  cheese_style_t title = cheese_style_new();
  cheese_style_set_text_color(&title, pal->on_surface);
  cheese_style_set_font_size(&title, 26);
  const string *title_s = string_from_cstr(cheese->frame_arena, "Operations");
  f32 tw = cheese_text_measure(cheese, &title, s->font, title_s);
  f32 th = cheese_text_line_height(cheese, &title, s->font);
  f32 ww = cheese_size_resolve(cheese_fit(), row.width, tw);
  f32 wh = cheese_size_resolve(cheese_px(th), row.height, th);
  f32 wx, wy;
  cheese_layout_place(cheese, &ww, &wh, &wx, &wy);
  cheese_push_scope(cheese, title, null);
  cheese_draw_text(cheese, wx, wy + DASH_HEADER_H * 0.5f + th * 0.25f, title_s,
                   s->font, pal->on_surface, 1.0f);
  cheese_pop_scope(cheese);

  cheese_style_t radio_style;
  cheese_style_resolve_scoped(cheese, &radio_style, CHEESE_ROLE_RADIO, null,
                              null);
  f32 radio_lh = cheese_text_line_height(cheese, &radio_style, s->font);
  u32 scale_prop = cheese_style_prop_register(cheese, "toggle/indicator/scale",
                                              CHEESE_PROP_F32);
  f32 radio_scale = cheese_style_prop_get_f32(&radio_style, scale_prop, 0.8f);
  if (radio_scale < 0.0f)
    radio_scale = 0.0f;
  f32 radio_dot = radio_lh * radio_scale;

  cheese_layout_t radio_row = *cheese_current_layout(cheese);
  radio_row.y = row.y + (DASH_HEADER_H - radio_dot) * 0.5f;
  cheese_push_layout(cheese, radio_row);
  for (i32 i = 0; i < 3; i++)
    cheese_radio_auto(cheese, null,
                      (cheese_semantics_t){.key = dash_range_names[i],
                                           .name = dash_range_names[i]},
                      cheese_val_state(s->range), i,
                      cheese_val_str(dash_range_names[i]), s->font);
  cheese_pop_layout(cheese);

  cheese_layout_t *head = cheese_current_layout(cheese);
  cheese_layout_t anchor_box = cheese_layout_default();
  anchor_box.x = head->origin_x;
  anchor_box.y = head->y;
  anchor_box.origin_x = head->origin_x;
  anchor_box.origin_y = head->y;
  anchor_box.width = head->width;
  anchor_box.height = DASH_HEADER_H;
  anchor_box.container_w = row.width;
  anchor_box.container_h = DASH_HEADER_H;
  cheese_push_layout(cheese, anchor_box);
  cheese_push_anchor(cheese, CHEESE_ANCHOR_CENTER_RIGHT, 0.0f, 0.0f);
  cheese_checkbox_auto(
      cheese, null, (cheese_semantics_t){.name = "Debug overlay"},
      cheese_val_state(s->debug), cheese_val_str("Debug"), s->font);
  cheese_pop_anchor(cheese);
  cheese_pop_layout(cheese);

  cheese_pop_layout(cheese);
  cheese_advance_cursor(cheese, 0.0f, DASH_HEADER_H);

  cheese_layout_t *page = cheese_current_layout(cheese);
  f32 body_h = page->origin_y + page->height - page->y;

  cheese_layout_t body = *page;
  cheese_layout_set_horizontal(&body, true);
  cheese_layout_set_spacing(&body, 12.0f);
  cheese_layout_set_cross(&body, CHEESE_SIZE_FIT, 0.0f);
  cheese_push_layout(cheese, body);

  f32 sw = DASH_SIDE_W, sh = body_h;
  f32 sx, sy;
  cheese_layout_place(cheese, &sw, &sh, &sx, &sy);
  dash_sidebar(cheese, s, pal, sx, sy, sw, sh, accent, rd);

  f32 mw = body.width - DASH_SIDE_W - 12.0f;
  f32 mh = body_h;
  f32 mx, my;
  cheese_layout_place(cheese, &mw, &mh, &mx, &my);

  cheese_layout_t main = cheese_layout_default();
  main.x = mx;
  main.y = my;
  main.width = mw;
  main.height = mh;
  main.origin_x = mx;
  main.origin_y = my;
  main.container_w = mw;
  main.container_h = mh;
  cheese_layout_set_horizontal(&main, false);
  cheese_layout_set_spacing(&main, DASH_GAP);
  cheese_push_layout(cheese, main);

  row = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&row, true);
  cheese_layout_set_spacing(&row, 12.0f);
  cheese_layout_set_columns(&row, 4);
  cheese_push_layout(cheese, row);

  char value[64];

  for (i32 i = 0; i < 4; i++) {
    f32 cw = 0.0f, ch = DASH_CARD_H;
    f32 cx, cy;
    cheese_layout_place(cheese, &cw, &ch, &cx, &cy);

    switch (i) {
    case 0: {
      f32 req = range == 0 ? s->live_anim.current : rd->requests;
      f32 load = req / 120.0f;
      if (load > 1.0f)
        load = 1.0f;
      snprintf(value, sizeof value, "%u", (u32)(req + 0.5f));
      dash_stat_card(cheese, s, pal, "REQUESTS", value, load, cx, cy, cw, ch);
      break;
    }
    case 1: {
      f64 sp = range == 0 ? spend : (f64)rd->spend;
      snprintf(value, sizeof value, "%.2f", (double)sp);
      dash_stat_card(cheese, s, pal, rd->spend_label, value,
                     (f32)(sp / (f64)rd->spend_cap), cx, cy, cw, ch);
      break;
    }
    case 2:
      snprintf(value, sizeof value, "%.2f%%", (double)(rd->uptime * 100.0f));
      dash_stat_card(cheese, s, pal, "UPTIME", value, rd->uptime, cx, cy, cw,
                     ch);
      break;
    default:
      snprintf(value, sizeof value, "%u", rd->alerts);
      dash_stat_card(cheese, s, pal, "ALERTS", value, 0.0f, cx, cy, cw, ch);
      break;
    }
  }

  cheese_pop_layout(cheese);
  cheese_advance_cursor(cheese, 0.0f, DASH_CARD_H);

  row = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&row, true);
  cheese_layout_set_spacing(&row, 12.0f);
  cheese_layout_set_columns(&row, DASHBOARD_GAUGES);
  cheese_push_layout(cheese, row);
  for (i32 i = 0; i < DASHBOARD_GAUGES; i++) {
    f32 cw = 0.0f, ch = DASH_GAUGE_H;
    f32 cx, cy;
    cheese_layout_place(cheese, &cw, &ch, &cx, &cy);
    dash_gauge(cheese, s, pal, i, cx, cy, cw, ch);
  }
  cheese_pop_layout(cheese);
  cheese_advance_cursor(cheese, 0.0f, DASH_GAUGE_H);

  {
    f32 cw = cheese_current_layout(cheese)->width, ch = DASH_SERVICES_H;
    f32 cx, cy;
    cheese_layout_place(cheese, &cw, &ch, &cx, &cy);
    dash_services(cheese, s, pal, cx, cy, cw, ch, rd);
  }

  {
    f32 cw = cheese_current_layout(cheese)->width, ch = DASH_ACTIVITY_H;
    f32 cx, cy;
    cheese_layout_place(cheese, &cw, &ch, &cx, &cy);
    dash_activity(cheese, s, pal, cx, cy, cw, ch, rd, range);
  }

  cheese_pop_layout(cheese);
  cheese_pop_layout(cheese);
  cheese_advance_cursor(cheese, 0.0f, body_h);

  cheese_end_container(cheese);

  if (debug)
    cheese_debug_overlay(cheese, s->font);

  if (s->detail_popup.open && detail > 0 && detail <= DASHBOARD_GAUGES) {
    f32 pw = 360.0f;
    f32 ph = 200.0f;
    f32 px = (cheese->layout_stack[0].width - pw) * 0.5f;
    f32 py = (cheese->layout_stack[0].height - ph) * 0.5f;
    s->panel = (cheese_rect_t){(i32)px, (i32)py, (u32)pw, (u32)ph};
    cheese_overlay_modal(cheese, "dash-scrim", px, py, pw, ph, dash_detail_draw,
                         s);
  }

  cheese_toast_draw(cheese, "dash-toast", &s->toasts, s->font);
}

void *dashboard_app_init(cheese_state_store_t *store, arena_t *persistent,
                         cheese_font_t *font) {
  example_dashboard_t *s = arena_alloc(persistent, example_dashboard_t, 1);
  if (!s)
    return null;
  dashboard_init(s, store, font);
  cheese_toast_stack_init(&s->toasts, persistent, 3);
  return s;
}

void dashboard_app_tick(void *state, f32 dt) { dashboard_tick(state, dt); }

void dashboard_app_draw(cheese_t *cheese, void *state) {
  dashboard_draw(cheese, state);
}
