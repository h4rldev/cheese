/***********************************/

#include <stdio.h>

#include "settings.h"

/***********************************/

/** @brief The control font size at the bottom of the text size slider. */
#define SETTINGS_TEXT_MIN 13.0f
/** @brief The control font size at the top of the text size slider. */
#define SETTINGS_TEXT_MAX 21.0f

/** @brief The theme dropdown's items, in pick order. */
static const cstr *settings_theme_names[] = {"Dark", "Light"};

//
//
//

/**
 * @brief Draw one form row: a rounded surface with its label on the left.
 *
 * @param cheese The frame's cheese context.
 * @param label_style The label's style, pushed for the label text.
 * @param pal The active palette.
 * @param x,y,w,h The row's rect.
 * @param font The font the label draws with.
 * @param label The label text.
 */
static void settings_row(cheese_t *cheese, const cheese_style_t *row_bg,
                         cheese_style_t label_style, const cheese_theme_t *pal,
                         f32 x, f32 y, f32 w, f32 h, cheese_font_t *font,
                         const cstr *label) {
  cheese_draw_bg(cheese, row_bg, x, y, w, h, row_bg->bg_color, 0, 1.0f);

  cheese_push_style(cheese, label_style);
  f32 line_h = cheese_text_line_height(cheese, &label_style, font);
  cheese_draw_text(cheese, x + 16.0f, y + (h - line_h) * 0.5f + line_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, label), font,
                   pal->on_surface, 1.0f);
  cheese_pop_style(cheese);
}

//
//
//

/**
 * @brief Draw the reset confirmation modal.
 * @details Centre a panel over the window, ask the question, and either close
 * on Cancel, restore every default on Reset, or dismiss on Escape / an outside
 * click.
 *
 * @param cheese The frame's cheese context.
 * @param userdata The `example_settings_t` the modal belongs to.
 */
static void settings_confirm_draw(cheese_t *cheese, void *userdata) {
  example_settings_t *s = userdata;
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;

  const f32 pw = 380.0f;
  const f32 ph = 176.0f;
  f32 px = (win_w - pw) * 0.5f;
  f32 py = (win_h - ph) * 0.5f;

  cheese_style_t surface = cheese_style_new();
  cheese_style_set_bg_color(&surface, pal->surface);
  cheese_style_t panel = cheese_style_new();
  cheese_style_set_corner_radius_uniform(&panel, 12.0f);
  cheese_style_merge(cheese->frame_arena, &panel, &surface);
  cheese_draw_bg(cheese, &panel, px, py, pw, ph, panel.bg_color, 0, 1.0f);

  cheese_style_t title = cheese_style_new();
  cheese_style_set_font_size(&title, 20.0f);
  cheese_push_style(cheese, title);
  f32 title_h = cheese_text_line_height(cheese, &title, s->font);
  cheese_draw_text(cheese, px + 20.0f, py + 18.0f + title_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, "Reset settings?"),
                   s->font, pal->on_surface, 1.0f);
  cheese_pop_style(cheese);

  cheese_style_t body = cheese_style_new();
  cheese_style_set_font_size(&body, 14.0f);
  cheese_push_style(cheese, body);
  f32 body_h = cheese_text_line_height(cheese, &body, s->font);
  cheese_draw_text(cheese, px + 20.0f,
                   py + 18.0f + title_h + 10.0f + body_h * 0.75f,
                   string_from_cstr(cheese->frame_arena,
                                    "Every setting returns to its default."),
                   s->font, pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);

  const f32 bw = 96.0f;
  const f32 bh = 34.0f;
  f32 by = py + ph - 16.0f - bh;
  f32 text_size = cheese_state_get_f32(s->text_size);
  cheese_style_t control = cheese_style_new();
  cheese_style_set_font_size(
      &control,
      SETTINGS_TEXT_MIN + text_size * (SETTINGS_TEXT_MAX - SETTINGS_TEXT_MIN));
  cheese_push_style(cheese, control);
  b32 cancel =
      cheese_button(cheese, null, (cheese_semantics_t){.name = "cancel reset"},
                    px + pw - 16.0f - bw - 8.0f - bw, by, bw, bh,
                    cheese_val_str("Cancel"), s->font, 0, 0, pal->on_primary);
  b32 reset = cheese_button(
      cheese, null, (cheese_semantics_t){.name = "confirm reset"},
      px + pw - 16.0f - bw, by, bw, bh, cheese_val_str("Reset"), s->font,
      pal->error, cheese_color_lerp(pal->error, pal->on_error, 0.15f),
      pal->on_error);
  cheese_pop_style(cheese);

  if (reset) {
    cheese_state_set_i32(s->theme, 0);
    cheese_state_set_f32(s->text_size, SETTINGS_TEXT_SIZE_DEFAULT);
    cheese_state_set_i32(s->density, 0);
    cheese_popup_close(&s->confirm);
  } else if (cancel) {
    cheese_popup_close(&s->confirm);
  } else {
    cheese_popup_dismissed(cheese, &s->confirm,
                           (cheese_rect_t){(i32)px, (i32)py, (u32)pw, (u32)ph});
  }
}

//
//
//

void settings_init(example_settings_t *s, cheese_state_store_t *store,
                   cheese_font_t *font) {
  s->font = font;
  s->store = store;
  s->theme = cheese_state_i32(store, "settings/theme", 0);
  s->text_size =
      cheese_state_f32(store, "settings/text_size", SETTINGS_TEXT_SIZE_DEFAULT);
  s->density = cheese_state_i32(store, "settings/density", 0);
  cheese_theme_t dark = cheese_theme_dark();
  cheese_theme_t light = cheese_theme_light();
  cheese_anim_palette_init(&s->palette, &dark, &light, 0.28f,
                           CHEESE_EASE_IN_OUT_CUBIC);
}

void settings_draw(cheese_t *cheese, example_settings_t *s) {
  i32 theme_index = cheese_state_bind_i32(s->theme);
  f32 text_size = cheese_state_bind_f32(s->text_size);
  i32 density = cheese_state_bind_i32(s->density);

  cheese_anim_palette_set(&s->palette, theme_index == 1);
  cheese_theme_apply(cheese, cheese_anim_palette_tick(cheese, &s->palette));
  const cheese_theme_t *pal = cheese_theme_palette(cheese);

  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;

  cheese_style_t page = cheese_style_new();
  cheese_style_set_bg_color(&page, pal->background);
  cheese_draw_bg(cheese, &page, 0.0f, 0.0f, win_w, win_h, pal->background, 0,
                 1.0f);

  cheese_style_t label_style = cheese_style_new();
  cheese_style_set_font_size(&label_style, 15.0f);
  cheese_style_set_text_line_height(cheese, &label_style, 1.2f);

  cheese_style_t control_style = cheese_style_new();
  cheese_style_set_font_size(
      &control_style,
      SETTINGS_TEXT_MIN + text_size * (SETTINGS_TEXT_MAX - SETTINGS_TEXT_MIN));

  cheese_style_t row_bg = cheese_style_new();
  cheese_style_set_bg_color(&row_bg, pal->surface);
  cheese_style_set_corner_radius_uniform(&row_bg, 10.0f);

  cheese_style_t slider_style = cheese_style_new();
  cheese_slider_set_track_color(cheese, &slider_style, pal->surface_variant);
  cheese_slider_set_fill_gradient(
      cheese, &slider_style,
      (cheese_gradient_t){.top_left = pal->primary,
                          .top_right = pal->primary_container,
                          .bottom_right = pal->primary_container,
                          .bottom_left = pal->primary});
  cheese_slider_set_thumb_color(cheese, &slider_style, pal->on_surface);
  cheese_slider_set_thumb_radius(cheese, &slider_style, 6.0f);
  cheese_slider_set_thumb_size(cheese, &slider_style, 28.0f);
  cheese_slider_set_track_opacity(cheese, &slider_style, 0.6f);
  cheese_slider_set_fill_opacity(cheese, &slider_style, 0.9f);

  cheese_style_t scrim = cheese_style_new();
  cheese_style_set_bg_color(&scrim, 0x99000000);
  cheese_style_class_register(cheese, "settings-scrim", scrim);

  f32 col_w = win_w - 48.0f;
  if (col_w < SETTINGS_MIN_W)
    col_w = SETTINGS_MIN_W;
  if (col_w > SETTINGS_MAX_W)
    col_w = SETTINGS_MAX_W;
  f32 x = (win_w - col_w) * 0.5f;
  if (x < 0.0f)
    x = 0.0f;

  f32 y = 28.0f;
  cheese_style_t heading = cheese_style_new();
  cheese_style_override(cheese->frame_arena, &heading, &label_style);
  cheese_style_set_font_size(&heading, 24.0f);
  cheese_push_style(cheese, heading);
  f32 heading_h = cheese_text_line_height(cheese, &heading, s->font);
  cheese_draw_text(cheese, x, y + heading_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, "Settings"), s->font,
                   pal->on_surface, 1.0f);
  cheese_pop_style(cheese);
  y += heading_h + 4.0f;

  cheese_style_t caption = cheese_style_new();
  cheese_style_override(cheese->frame_arena, &caption, &label_style);
  cheese_style_set_font_size(&caption, 13.0f);
  cheese_push_style(cheese, caption);
  f32 caption_h = cheese_text_line_height(cheese, &caption, s->font);
  cheese_draw_text(
      cheese, x, y + caption_h * 0.75f,
      string_from_cstr(cheese->frame_arena, "Preferences for this window."),
      s->font, pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
  y += caption_h + 22.0f;

  cheese_style_t section = cheese_style_new();
  cheese_style_override(cheese->frame_arena, &section, &label_style);
  cheese_style_set_font_size(&section, 12.0f);
  cheese_style_set_text_letter_spacing(cheese, &section, 1.0f);
  cheese_push_style(cheese, section);
  f32 section_h = cheese_text_line_height(cheese, &section, s->font);
  cheese_draw_text(cheese, x, y + section_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, "Appearance"), s->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
  y += section_h + 8.0f;

  f32 row_h = density == 1 ? SETTINGS_ROW_COMPACT : SETTINGS_ROW;
  f32 control_x = x + SETTINGS_LABEL;
  f32 control_w = col_w - SETTINGS_LABEL - 16.0f;

  settings_row(cheese, &row_bg, label_style, pal, x, y, col_w, row_h, s->font,
               "Theme");
  f32 dw = control_w - 8.0f;
  if (dw > 200.0f)
    dw = 200.0f;
  cheese_push_style(cheese, control_style);
  i32 picked = cheese_dropdown(
      cheese, null, (cheese_semantics_t){.name = "theme"}, control_x,
      y + (row_h - 34.0f) * 0.5f, dw, 34.0f, cheese_val_state(s->theme),
      settings_theme_names, 2, &s->theme_popup, s->font);
  cheese_pop_style(cheese);
  if (picked >= 0 && picked < 2)
    cheese_state_set_i32(s->theme, picked);
  y += row_h + 8.0f;

  settings_row(cheese, &row_bg, label_style, pal, x, y, col_w, row_h, s->font,
               "Text size");
  f32 sw = control_w - 56.0f;
  cheese_push_style(cheese, slider_style);
  f32 v = cheese_slider(cheese, null, (cheese_semantics_t){.name = "text size"},
                        control_x, y + (row_h - 28.0f) * 0.5f, sw, 28.0f,
                        cheese_val_state(s->text_size));
  cheese_pop_style(cheese);
  cstr *px_text = arena_alloc(cheese->frame_arena, cstr, 16);
  snprintf(px_text, 16, "%d px",
           (i32)(SETTINGS_TEXT_MIN +
                 v * (SETTINGS_TEXT_MAX - SETTINGS_TEXT_MIN) + 0.5f));
  cheese_style_t value_style = cheese_style_new();
  cheese_style_override(cheese->frame_arena, &value_style, &label_style);
  cheese_style_set_font_size(&value_style, 13.0f);
  cheese_push_style(cheese, value_style);
  f32 value_w =
      cheese_text_measure(cheese, &value_style, s->font,
                          string_from_cstr(cheese->frame_arena, px_text));
  f32 value_h = cheese_text_line_height(cheese, &value_style, s->font);
  cheese_draw_text(cheese, x + col_w - 16.0f - value_w,
                   y + (row_h - value_h) * 0.5f + value_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, px_text), s->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
  y += row_h + 8.0f;

  y += 14.0f;
  cheese_push_style(cheese, section);
  cheese_draw_text(cheese, x, y + section_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, "Layout"), s->font,
                   pal->on_surface_variant, 1.0f);
  cheese_pop_style(cheese);
  y += section_h + 8.0f;

  settings_row(cheese, &row_bg, label_style, pal, x, y, col_w, row_h, s->font,
               "Density");
  cheese_push_style(cheese, control_style);
  f32 radio_h = cheese_text_line_height(cheese, &control_style, s->font);
  f32 radio_y = y + (row_h - radio_h) * 0.5f;
  string *comfort_label = string_from_cstr(cheese->frame_arena, "Comfortable");
  cheese_radio(cheese, null, (cheese_semantics_t){.name = "comfortable rows"},
               control_x, radio_y, cheese_val_state(s->density), 0,
               cheese_val_str("Comfortable"), s->font);
  f32 comfort_w =
      radio_h * 0.8f + 8.0f +
      cheese_text_measure(cheese, &control_style, s->font, comfort_label);
  cheese_radio(cheese, null, (cheese_semantics_t){.name = "compact rows"},
               control_x + comfort_w + 24.0f, radio_y,
               cheese_val_state(s->density), 1, cheese_val_str("Compact"),
               s->font);
  cheese_pop_style(cheese);
  y += row_h + 8.0f;

  settings_row(cheese, &row_bg, label_style, pal, x, y, col_w, row_h, s->font,
               "Defaults");
  string *reset_label =
      string_from_cstr(cheese->frame_arena, "Restore defaults");
  const f32 reset_w =
      32.0f + cheese_text_measure(cheese, &control_style, s->font, reset_label);
  cheese_push_style(cheese, control_style);
  b32 reset = cheese_button(
      cheese, null, (cheese_semantics_t){.name = "reset settings"},
      x + col_w - 16.0f - reset_w, y + (row_h - 34.0f) * 0.5f, reset_w, 34.0f,
      cheese_val_str("Restore defaults"), s->font, pal->error,
      cheese_color_lerp(pal->error, pal->on_error, 0.15f), pal->on_error);
  cheese_pop_style(cheese);
  if (reset)
    cheese_popup_open(cheese, &s->confirm);

  if (s->confirm.open)
    cheese_overlay_modal(cheese, "settings-scrim", 0.0f, 0.0f, win_w, win_h,
                         settings_confirm_draw, s);
}

void *settings_app_init(cheese_state_store_t *store, arena_t *persistent,
                        cheese_font_t *font) {
  example_settings_t *s = arena_alloc_zeroed(persistent, example_settings_t, 1);
  if (!s)
    return null;
  settings_init(s, store, font);
  return s;
}

void settings_app_draw(cheese_t *cheese, void *state) {
  settings_draw(cheese, (example_settings_t *)state);
}
