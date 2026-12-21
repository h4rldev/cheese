/***********************************/

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/core/layout.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <cheese/widgets/progress.h>

/***********************************/

static u32 progress_prop_track_opacity;
static u32 progress_prop_fill_opacity;
static u32 progress_prop_fill_gradient;
static u32 progress_prop_track_color;
static u32 progress_prop_fill_color;

/**
 * @brief Register the progress bar's widget-owned style props once.
 *
 * @param cheese The cheese context.
 */

static void cheese_progress_props(cheese_t *cheese) {
  if (progress_prop_track_opacity)
    return;

  progress_prop_track_opacity = cheese_style_prop_register(
      cheese, "progress/track/opacity", CHEESE_PROP_F32);
  progress_prop_fill_opacity = cheese_style_prop_register(
      cheese, "progress/fill/opacity", CHEESE_PROP_F32);
  progress_prop_fill_gradient = cheese_style_prop_register(
      cheese, "progress/fill/gradient", CHEESE_PROP_PTR);
  progress_prop_track_color = cheese_style_prop_register(
      cheese, "progress/track/color", CHEESE_PROP_COLOR);
  progress_prop_fill_color = cheese_style_prop_register(
      cheese, "progress/fill/color", CHEESE_PROP_COLOR);
}

//
//
//

void cheese_progress_bar(cheese_t *cheese, const cstr *classes,
                         cheese_semantics_t semantics, f32 x, f32 y, f32 w,
                         f32 h, cheese_value_t value) {
  cheese_style_t style;
  cheese_style_resolve_scoped(cheese, &style, CHEESE_ROLE_PROGRESS_BAR, classes,
                              null);
  cheese_progress_props(cheese);

  cheese_style_t track_style = style;
  track_style.bg_color = 0;
  cheese_style_apply_class(cheese, &track_style, CHEESE_CLASS_PROGRESS_TRACK);

  cheese_style_t fill_style = style;
  fill_style.bg_color = 0;
  if (cheese->core_props.bg_gradient)
    cheese_style_prop_remove(cheese, &fill_style,
                             cheese->core_props.bg_gradient);
  cheese_style_apply_class(cheese, &fill_style, CHEESE_CLASS_PROGRESS_FILL);

  cheese_color_t track_color =
      cheese_style_prop_get_color(&track_style, progress_prop_track_color, 0);
  if (track_color == 0)
    track_color = track_style.bg_color ? track_style.bg_color : style.bg_color;
  if (track_color == 0)
    track_color = cheese_color_rgba(40, 40, 40, 255);

  cheese_color_t fill_color =
      cheese_style_prop_get_color(&fill_style, progress_prop_fill_color, 0);
  if (fill_color == 0)
    fill_color = fill_style.bg_color
                     ? fill_style.bg_color
                     : (fill_style.text_color ? fill_style.text_color
                                              : style.text_color);
  if (fill_color == 0)
    fill_color = cheese_color_rgba(255, 255, 255, 255);

  f32 track_whole = cheese_style_get_opacity(cheese, &track_style);
  f32 track_alpha = cheese_style_prop_get_f32(
      &track_style, progress_prop_track_opacity, track_whole);
  f32 fill_whole = cheese_style_get_opacity(cheese, &fill_style);
  f32 fill_alpha = cheese_style_prop_get_f32(
      &fill_style, progress_prop_fill_opacity, fill_whole);

  cheese_gradient_t fill_gradient = cheese_style_prop_get_gradient(
      &fill_style, progress_prop_fill_gradient, (cheese_gradient_t){0});
  if (cheese->core_props.bg_gradient &&
      (fill_gradient.top_left || fill_gradient.top_right ||
       fill_gradient.bottom_right || fill_gradient.bottom_left))
    cheese_style_prop_set_gradient(
        cheese, &fill_style, cheese->core_props.bg_gradient, fill_gradient);

  f32 progress = cheese_value_f32(value);
  progress = htils_min(1.0f, htils_max(0.0f, progress));

  const cstr *value_str =
      cheese_semantics_format(cheese, "%d%%", (i32)(progress * 100.0f + 0.5f));

  cheese_semantics_emit(cheese, semantics, CHEESE_ROLE_PROGRESS_BAR, null,
                        value_str, 0,
                        (cheese_rect_t){(i32)x, (i32)y, (u32)w, (u32)h});

  cheese_draw_bg(cheese, &track_style, x, y, w, h, track_color, 0, track_alpha);

  if (progress > 0.0f)
    cheese_draw_bg(cheese, &fill_style, x, y, w * progress, h, fill_color, 0,
                   fill_alpha);

  cheese_draw_border(cheese, &style, x, y, w, h);
}

void cheese_progress_bar_auto(cheese_t *cheese, const cstr *classes,
                              cheese_semantics_t semantics,
                              cheese_value_t value) {
  cheese_layout_t *layout = cheese_current_layout(cheese);

  f32 w = layout->width > 0.0f ? layout->width : 100.0f;
  f32 h = 8.0f;

  f32 x, y;
  cheese_layout_place(cheese, &w, &h, &x, &y);

  cheese_progress_bar(cheese, classes, semantics, x, y, w, h, value);
}

void cheese_progress_set_fill_gradient(cheese_t *cheese, cheese_style_t *style,
                                       cheese_gradient_t gradient) {
  if (!cheese || !style)
    return;

  cheese_progress_props(cheese);
  cheese_style_prop_set_gradient(cheese, style, progress_prop_fill_gradient,
                                 gradient);
}

void cheese_progress_set_track_color(cheese_t *cheese, cheese_style_t *style,
                                     cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_progress_props(cheese);
  cheese_style_prop_set_color(cheese, style, progress_prop_track_color, color);
}

void cheese_progress_set_fill_color(cheese_t *cheese, cheese_style_t *style,
                                    cheese_color_t color) {
  if (!cheese || !style)
    return;

  cheese_progress_props(cheese);
  cheese_style_prop_set_color(cheese, style, progress_prop_fill_color, color);
}

void cheese_progress_set_track_opacity(cheese_t *cheese, cheese_style_t *style,
                                       f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_progress_props(cheese);
  cheese_style_prop_set_f32(cheese, style, progress_prop_track_opacity,
                            opacity);
}

void cheese_progress_set_fill_opacity(cheese_t *cheese, cheese_style_t *style,
                                      f32 opacity) {
  if (!cheese || !style)
    return;

  cheese_progress_props(cheese);
  cheese_style_prop_set_f32(cheese, style, progress_prop_fill_opacity, opacity);
}
