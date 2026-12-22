/***********************************/

#include <stdio.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese.h>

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
 * @brief Build the settings style table from the active palette.
 * @details Refreshed every frame because the palette crossfade changes values
 * during the transition and several styles carry prop-bag entries allocated
 * from the current frame arena.
 *
 * @param cheese The active frame.
 * @param s The sheet state whose table is filled.
 * @param pal The resolved palette.
 * @param text_size The control text size, 0 to 1.
 */
static void settings_styles_update(cheese_t *cheese, example_settings_t *s,
                                   const cheese_theme_t *pal, f32 text_size) {
  example_settings_styles_t *styles = &s->styles;

  styles->page = (cheese_style_t){.bg_color = pal->background};
  styles->label = (cheese_style_t){.font_size = 15};
  cheese_style_set_text_line_height(cheese, &styles->label, 1.2f);
  styles->heading = styles->label;
  cheese_style_set_font_size(&styles->heading, 24.0f);
  styles->caption = styles->label;
  cheese_style_set_font_size(&styles->caption, 13.0f);
  styles->section = styles->label;
  cheese_style_set_font_size(&styles->section, 12.0f);
  cheese_style_set_text_letter_spacing(cheese, &styles->section, 1.0f);
  styles->modal_title = (cheese_style_t){.font_size = 20};
  styles->modal_body = (cheese_style_t){.font_size = 14};
  styles->control = (cheese_style_t){
      .font_size = (u32)(SETTINGS_TEXT_MIN +
                         text_size * (SETTINGS_TEXT_MAX - SETTINGS_TEXT_MIN)),
  };

  styles->row = (cheese_style_t){
      .bg_color = pal->surface,
      .corner_radius = cheese_style_radii_uniform(10.0f),
  };

  cheese_style_set_shadow_color(cheese, &styles->row, 0x40000000);
  cheese_style_set_shadow_blur(cheese, &styles->row, 8.0f);
  cheese_style_set_shadow_spread(cheese, &styles->row, 1.0f);
  cheese_style_set_shadow_offset(cheese, &styles->row, 0.0f, 3.0f);
  styles->modal_panel = styles->row;
  styles->modal_panel.corner_radius = cheese_style_radii_uniform(12.0f);
  cheese_style_set_shadow_color(cheese, &styles->modal_panel, 0x66000000);
  cheese_style_set_shadow_blur(cheese, &styles->modal_panel, 24.0f);
  cheese_style_set_shadow_spread(cheese, &styles->modal_panel, 2.0f);
  cheese_style_set_shadow_offset(cheese, &styles->modal_panel, 0.0f, 8.0f);
  styles->slider = (cheese_style_t){0};
  cheese_slider_set_track_color(cheese, &styles->slider, pal->surface_variant);
  cheese_slider_set_fill_gradient(
      cheese, &styles->slider,
      (cheese_gradient_t){.top_left = pal->primary,
                          .top_right = pal->primary_container,
                          .bottom_right = pal->primary_container,
                          .bottom_left = pal->primary});
  cheese_slider_set_thumb_color(cheese, &styles->slider, pal->on_surface);
  cheese_slider_set_thumb_radius(cheese, &styles->slider, 6.0f);
  cheese_slider_set_thumb_size(cheese, &styles->slider, 28.0f);
  cheese_slider_set_thumb_width(cheese, &styles->slider, 22.0f);
  cheese_slider_set_thumb_height(cheese, &styles->slider, 28.0f);
  cheese_slider_set_step(cheese, &styles->slider, 0.0625f);
  cheese_slider_set_track_opacity(cheese, &styles->slider, 0.6f);
  cheese_slider_set_fill_opacity(cheese, &styles->slider, 0.9f);
  styles->destructive = (cheese_style_t){
      .bg_color = pal->error,
      .hover_color = cheese_color_lerp(pal->error, pal->on_error, 0.15f),
      .text_color = pal->on_error,
  };
  styles->scrim = (cheese_style_t){.bg_color = 0x99000000};

  styles->radio = (cheese_style_t){0};
  cheese_toggle_set_gap(cheese, &styles->radio, 7.0f);
  cheese_toggle_set_indicator_scale(cheese, &styles->radio, 0.76f);
  cheese_style_class_register(cheese, "settings-radio", styles->radio);

  styles->dropdown = (cheese_style_t){0};
  cheese_dropdown_set_panel_pad(cheese, &styles->dropdown, 6.0f);
  cheese_dropdown_set_row_pad(cheese, &styles->dropdown, 6.0f);
  cheese_dropdown_set_panel_max_height(cheese, &styles->dropdown, 180.0f);
  cheese_style_class_register(cheese, "settings-dropdown", styles->dropdown);
}

//
//
//

/**
 * @brief Draw one form row: a rounded surface with its label on the left.
 *
 * @param cheese The frame's cheese context.
 * @param s The sheet state supplying the row and label styles.
 * @param pal The active palette.
 * @param x,y,w,h The row's rect.
 * @param label The label text.
 */
static void settings_row(cheese_t *cheese, const example_settings_t *s,
                         const cheese_theme_t *pal, f32 x, f32 y, f32 w, f32 h,
                         const cstr *label) {
  string_slice label_view = HTILS_STR_SLICE(label);

  cheese_draw_bg(cheese, &s->styles.row, x, y, w, h, pal->surface, 0, 1.0f);
  cheese_draw_text_box(cheese, &s->styles.label, x + 16.0f, y, w - 16.0f, h,
                       &label_view, s->font, pal->on_surface,
                       CHEESE_ALIGN_START, CHEESE_ALIGN_CENTER);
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
  cheese_rect_t panel = cheese_modal_rect(cheese);
  f32 px = (f32)panel.x;
  f32 py = (f32)panel.y;
  f32 pw = (f32)panel.w;
  f32 ph = (f32)panel.h;

  cheese_draw_bg(cheese, &s->styles.modal_panel, px, py, pw, ph,
                 s->styles.modal_panel.bg_color, 0, 1.0f);
  string_slice title_text = HTILS_STR_SLICE("Reset settings?");
  f32 title_h =
      cheese_draw_label(cheese, &s->styles.modal_title, px + 20.0f, py + 18.0f,
                        &title_text, s->font, pal->on_surface);

  string_slice body_text =
      HTILS_STR_SLICE("Every setting returns to its default.");
  cheese_draw_label(cheese, &s->styles.modal_body, px + 20.0f,
                    py + 18.0f + title_h + 10.0f, &body_text, s->font,
                    pal->on_surface_variant);

  const f32 bw = 96.0f;
  const f32 bh = 34.0f;
  f32 by = py + ph - 16.0f - bh;
  cheese_push_style(cheese, s->styles.control);
  b32 cancel =
      cheese_button(cheese, null, (cheese_semantics_t){.name = "cancel reset"},
                    px + pw - 16.0f - bw - 8.0f - bw, by, bw, bh,
                    cheese_val_str("Cancel"), s->font, 0, 0, 0);
  b32 reset = cheese_button(
      cheese, null, (cheese_semantics_t){.name = "confirm reset"},
      px + pw - 16.0f - bw, by, bw, bh, cheese_val_str("Reset"), s->font,
      s->styles.destructive.bg_color, s->styles.destructive.hover_color,
      s->styles.destructive.text_color);
  cheese_pop_style(cheese);

  if (reset) {
    cheese_state_set_i32(s->theme, 0);
    cheese_state_set_f32(s->text_size, SETTINGS_TEXT_SIZE_DEFAULT);
    cheese_state_set_i32(s->density, 0);
    cheese_popup_dismiss(cheese, &s->confirm);
  } else if (cancel)
    cheese_popup_dismiss(cheese, &s->confirm);
  else {
    cheese_popup_dismissed(cheese, &s->confirm,
                           cheese_rect_from_f32(cheese_rect_f(px, py, pw, ph)));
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
  settings_styles_update(cheese, s, pal, text_size);

  f32 win_w = cheese_window_width(cheese);
  f32 win_h = cheese_window_height(cheese);

  cheese_draw_bg(cheese, &s->styles.page, 0.0f, 0.0f, win_w, win_h,
                 pal->background, 0, 1.0f);

  cheese_style_class_register(cheese, "settings-scrim", s->styles.scrim);

  f32 col_w = f32_clamp(win_w - 48.0f, SETTINGS_MIN_W, SETTINGS_MAX_W);
  f32 x = (win_w - col_w) * 0.5f;
  x = htils_max(0.0f, x);

  f32 y = 28.0f;
  string_slice heading_text = HTILS_STR_SLICE("Settings");
  y += cheese_draw_label(cheese, &s->styles.heading, x, y, &heading_text,
                         s->font, pal->on_surface) +
       4.0f;

  string_slice caption_text = HTILS_STR_SLICE("Preferences for this window.");
  y += cheese_draw_label(cheese, &s->styles.caption, x, y, &caption_text,
                         s->font, pal->on_surface_variant) +
       22.0f;

  string_slice appear_text = HTILS_STR_SLICE("Appearance");
  y += cheese_draw_label(cheese, &s->styles.section, x, y, &appear_text,
                         s->font, pal->on_surface_variant) +
       8.0f;

  f32 row_h = density == 1 ? SETTINGS_ROW_COMPACT : SETTINGS_ROW;
  f32 control_x = x + SETTINGS_LABEL;
  f32 control_w = col_w - SETTINGS_LABEL - 16.0f;

  settings_row(cheese, s, pal, x, y, col_w, row_h, "Theme");
  f32 dw = control_w - 8.0f;
  if (dw > 200.0f)
    dw = 200.0f;
  cheese_push_style(cheese, s->styles.control);

  i32 picked = cheese_dropdown(cheese, "settings-dropdown",
                               (cheese_semantics_t){.name = "theme"}, control_x,
                               y + (row_h - 34.0f) * 0.5f, dw, 34.0f,
                               cheese_val_state(s->theme), settings_theme_names,
                               2, &s->theme_popup, s->font);
  cheese_pop_style(cheese);
  if (picked >= 0 && picked < 2)
    cheese_state_set_i32(s->theme, picked);

  y += row_h + 8.0f;

  settings_row(cheese, s, pal, x, y, col_w, row_h, "Text size");
  f32 sw = control_w - 56.0f;
  cheese_push_style(cheese, s->styles.slider);
  f32 v = cheese_slider(cheese, null, (cheese_semantics_t){.name = "text size"},
                        control_x, y + (row_h - 28.0f) * 0.5f, sw, 28.0f,
                        cheese_val_state(s->text_size));
  cheese_pop_style(cheese);
  cstr px_text[16];
  snprintf(px_text, sizeof(px_text), "%d px",
           (i32)(SETTINGS_TEXT_MIN +
                 v * (SETTINGS_TEXT_MAX - SETTINGS_TEXT_MIN) + 0.5f));

  string_slice px_view = HTILS_STR_SLICE(px_text);
  cheese_draw_text_box(cheese, &s->styles.caption, x, y, col_w - 16.0f, row_h,
                       &px_view, s->font, pal->on_surface_variant,
                       CHEESE_ALIGN_END, CHEESE_ALIGN_CENTER);
  y += row_h + 8.0f + 14.0f;

  string_slice layout_text = HTILS_STR_SLICE("Layout");
  y += cheese_draw_label(cheese, &s->styles.section, x, y, &layout_text,
                         s->font, pal->on_surface_variant) +
       8.0f;

  settings_row(cheese, s, pal, x, y, col_w, row_h, "Density");
  cheese_push_style(cheese, s->styles.control);
  f32 radio_h = cheese_text_line_height(cheese, &s->styles.control, s->font);
  f32 radio_y = y + (row_h - radio_h) * 0.5f;

  string_slice comfort_label = HTILS_STR_SLICE("Comfortable");
  cheese_radio(cheese, "settings-radio",
               (cheese_semantics_t){.name = "comfortable rows"}, control_x,
               radio_y, cheese_val_state(s->density), 0,
               cheese_val_str("Comfortable"), s->font);

  f32 comfort_w =
      radio_h * 0.76f + 7.0f +
      cheese_text_measure(cheese, &s->styles.control, s->font, &comfort_label);

  cheese_radio(
      cheese, "settings-radio", (cheese_semantics_t){.name = "compact rows"},
      control_x + comfort_w + 24.0f, radio_y, cheese_val_state(s->density), 1,
      cheese_val_str("Compact"), s->font);
  cheese_pop_style(cheese);
  y += row_h + 8.0f;

  settings_row(cheese, s, pal, x, y, col_w, row_h, "Defaults");

  string_slice reset_label = HTILS_STR_SLICE("Restore defaults");
  const f32 reset_w = 32.0f + cheese_text_measure(cheese, &s->styles.control,
                                                  s->font, &reset_label);
  cheese_push_style(cheese, s->styles.control);
  b32 reset = cheese_button(
      cheese, null, (cheese_semantics_t){.name = "reset settings"},
      x + col_w - 16.0f - reset_w, y + (row_h - 34.0f) * 0.5f, reset_w, 34.0f,
      cheese_val_str("Restore defaults"), s->font,
      s->styles.destructive.bg_color, s->styles.destructive.hover_color,
      s->styles.destructive.text_color);
  cheese_pop_style(cheese);

  if (reset)
    cheese_popup_open(cheese, &s->confirm);

  if (s->confirm.open) {
    const f32 pw = 380.0f;
    const f32 ph = 176.0f;
    f32 px = (win_w - pw) * 0.5f;
    f32 py = (win_h - ph) * 0.5f;
    cheese_overlay_modal(cheese, "settings-scrim", px, py, pw, ph,
                         settings_confirm_draw, s);
  }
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
