#ifndef EXAMPLES_GALLERY_H
#define EXAMPLES_GALLERY_H

/**
 * @brief Shared widget gallery for every renderer example.
 * @details Backend-neutral: owns persistent widget state (stable state names),
 * a backend-neutral tick, and the draw calls in a fixed order. Each example
 * keeps its own window, input, renderer, cursor, theme, and main loop, and
 * calls gallery_init once, gallery_tick per frame, and gallery_draw between
 * cheese_begin/cheese_end. For butter, the gallery struct lives on the render
 * thread: init/tick/draw only inside app_render; the app thread touches only
 * the thread-safe state store.
 *
 * The page is a scrollable, margin-padded board of cards: Controls, Playlist,
 * Inputs, Content, Selectable text, Splitter, and Borders. Two columns are used
 * when the logical width allows it; a narrow window (or a scaled display)
 * stacks the same cards in one column. Every card has a title, its own surface
 * and a consistent inner spacing, so each widget group has a home instead of
 * being strung together in one flow.
 *
 * Coverage: button, checkbox + radio (toggle core), slider, scrollbar,
 * progress, LINE + WRAP text, dropdown (overlay core), tabs + image content
 * (composition), a table header + resizable playlist columns, virtualized list
 * with drag-reorder and FLIP, border styles and painters, the toast pattern,
 * tooltips and a context menu.
 */

/***********************************/

#include <stdio.h>
#include <stdlib.h>

#include <htils/string.h>

#include <cheese.h>

#include "animations.h"

/***********************************/

#define GALLERY_LIST_COUNT 26
#define GALLERY_ROW_H 20.0f

/** @brief Page margin around the card board, in logical pixels. */
#define GALLERY_PAGE_PAD 16.0f
/** @brief Gap between cards, in logical pixels. */
#define GALLERY_CARD_GAP 14.0f
/** @brief Padding inside a card, in logical pixels. */
#define GALLERY_CARD_PAD 14.0f
/** @brief Spacing between widgets inside a card, in logical pixels. */
#define GALLERY_CARD_SPACING 10.0f
/** @brief Below this page width the cards stack in one column. */
#define GALLERY_WIDE_MIN 700.0f
/** @brief Left column width when the page is wide enough for two columns. */
#define GALLERY_LEFT_W 340.0f

/** @brief Persistent gallery state (caller-owned, one per example). */
typedef struct {
  cheese_font_t *font;
  cheese_state_t *reduce_motion;
  cheese_state_t *focus_gate;
  cheese_state_t *toast_roll;
  cheese_state_t *light_theme;
  cheese_state_t *checkbox;
  cheese_state_t *panel_shown;
  cheese_state_t *slider;
  cheese_state_t *progress;
  cheese_state_t *text;
  cheese_text_input_t text_state;
  cheese_state_t *choice;
  cheese_state_t *dropdown;
  cheese_popup_t dropdown_state;
  cheese_state_t *tab;
  cheese_state_t *list_scroll;
  cheese_state_t *bar_scroll;
  cheese_state_t *page_scroll;
  cheese_texture_t image;
  cheese_toast_stack_t toasts;
  cheese_state_t *text_wrap;
  cheese_text_input_t text_wrap_state;
  cheese_state_t *text_scroll;
  cheese_state_t *password;
  cheese_text_input_t password_state;
  cheese_text_input_t readonly_state;
  cheese_anim_hover_fade_t button_fade;
  cheese_anim_press_scale_t button_press;
  cheese_anim_ripple_t button_ripple;
  cheese_anim_shake_t button_shake;
  cheese_anim_rect_t tab_indicator;
  i32 last_tab; /**< The tab index drawn last frame. */
  cheese_anim_wave_text_t button_wave;
  cheese_anim_moving_gradient_t panel_gradient;
  cheese_anim_panel_t panel_reveal;
  cheese_anim_spinner_t spinner;
  cheese_anim_marquee_t marquee;
  cheese_anim_palette_t palette;
  cheese_anim_scroll_t scroll_anim;
  cheese_anim_flip_t list_flip;
  cheese_drag_reorder_t list_drag;
  i32 list_order[GALLERY_LIST_COUNT];
  u32 flip_hold;
  cheese_anim_overscroll_t list_overscroll;
  f32 list_nudge;
  cheese_anim_toast_state_t toast_anim;
  cheese_tooltip_t meow_tooltip;
  cheese_tooltip_t shake_tooltip;
  cheese_context_menu_t list_menu;
  i32 list_hover;
  cheese_table_t table;
  f32 table_widths[3];
  f32 table_col_x[4];
  cheese_splitter_t panes;
  cheese_state_t *panes_offset;
} example_gallery_t;

static const cstr *gallery_list_labels[] = {
    "Aurora Drift", "Basement Tapes", "Cobalt Hours",  "Daylight Fade",
    "Echo Chamber", "Feral Hearts",   "Glass Harbour", "Hollow Moon",
    "Ink and Rain", "Jetstream",      "Kite Flyer",    "Low Tide",
    "Midnight Bus", "Night Ferry",    "Ocean Signal",  "Paper Planes",
    "Quiet Static", "Radio Ghost",    "Saltwater",     "Tidal Lock",
    "Understory",   "Velvet Noise",   "Winter Static", "Xenon",
    "Yellow Line",  "Zero Gravity",
};

static const cstr *gallery_artists[] = {
    "Kite Flyer",  "Ocean Signal", "Glass Harbour", "Velvet Noise",
    "Night Ferry", "Paper Planes", "Radio Ghost",   "Understory",
};
#define GALLERY_ARTIST_COUNT 8

static cheese_table_col_t gallery_playlist_cols[3] = {
    {.label = "Title", .pressable = true},
    {.label = "Artist"},
    {.label = "Length"},
};

static const cstr *gallery_border_classes[] = {
    "border-solid",  "border-dashed",  "border-dotted",
    "border-double", "border-corners", "border-sides",
};
static const cstr *gallery_border_names[] = {
    "solid", "dashed", "dotted", "double", "corners", "sides",
};
#define GALLERY_BORDER_COUNT 6

static const cstr *gallery_options[] = {"One", "Two", "Three"};
static const cstr *gallery_list_menu[] = {"Play now", "Queue next",
                                          "Move to top"};
static const cstr *gallery_meows[] = {"Meow!", "Mrow!", "Mreow!", "Mrrp!",
                                      "Mew!"};
static const cstr *gallery_nyas[] = {"Nya!", "Nyaa~", "Nyah!", "Nya!!",
                                     "Nyaa?"};
#define GALLERY_MEOW_COUNT 5
#define GALLERY_NYA_COUNT 5
#define GALLERY_LIST_MENU_COUNT 3

//
//
//

/** @brief Draw one clipped table cell's text. */
static void gallery_cell_text(cheese_t *cheese, example_gallery_t *g,
                              cheese_rect_t row, f32 cx, f32 cw,
                              const string *text, f32 dy,
                              cheese_color_t color) {
  if (!g->font || !text)
    return;

  cheese_push_clip(cheese, (f32)row.x + cx, (f32)row.y + dy, cw, (f32)row.h);
  cheese_draw_text(cheese, (f32)row.x + cx + 6.0f,
                   (f32)row.y + dy + (f32)row.h - 5.0f, text, g->font, color,
                   1.0f);
  cheese_pop_clip(cheese);
}

//
//
//

/** @brief Draw one list row: reorder tracking, hover fill, FLIP, three cells.
 */
static void gallery_list_item(cheese_t *cheese, i32 index, cheese_rect_t row,
                              b32 hovered, void *userdata) {
  example_gallery_t *g = (example_gallery_t *)userdata;
  if (index < 0 || index >= GALLERY_LIST_COUNT)
    return;
  if (hovered)
    g->list_hover = index;

  cheese_drag_reorder_row(cheese, &g->list_drag, index, GALLERY_LIST_COUNT,
                          (f32)row.x, (f32)row.y, (f32)row.w, (f32)row.h);
  /* The lifted row is drawn as the ghost overlay, but still asks for an offset
     so its FLIP slot survives the drag. */
  i32 label = g->list_order[index];
  /* Only live during a reorder: FLIP would otherwise smear every wheel step. */
  f32 dy = 0.0f;
  if (g->list_drag.down || g->flip_hold > 0)
    dy = cheese_anim_flip_offset(cheese, &g->list_flip, (u64)label + 1,
                                 (f32)row.y);
  if (g->list_drag.dragging && g->list_drag.source == index)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_color_t on_surface = pal ? pal->on_surface : 0xFFFFFFFFu;
  if (hovered) {
    cheese_color_t base = pal ? pal->surface_variant : 0xFF2B2930u;
    cheese_draw_rect(
        cheese, (cheese_corners_t){0}, (f32)row.x, (f32)row.y + dy, (f32)row.w,
        (f32)row.h,
        cheese_gradient_solid(cheese_color_lerp(base, on_surface, 0.14f)));
  }

  char length[8];
  snprintf(length, sizeof(length), "%d:%02d", 2 + (label * 37) % 4,
           (label * 13) % 60);

  cheese_color_t dim = pal ? pal->on_surface_variant : 0xFFB0B0B0u;
  gallery_cell_text(
      cheese, g, row, g->table_col_x[0], g->table_col_x[1] - g->table_col_x[0],
      string_from_cstr(cheese->frame_arena, gallery_list_labels[label]), dy,
      on_surface);
  gallery_cell_text(
      cheese, g, row, g->table_col_x[1], g->table_col_x[2] - g->table_col_x[1],
      string_from_cstr(cheese->frame_arena,
                       gallery_artists[label % GALLERY_ARTIST_COUNT]),
      dy, dim);
  gallery_cell_text(cheese, g, row, g->table_col_x[2],
                    g->table_col_x[3] - g->table_col_x[2],
                    string_from_cstr(cheese->frame_arena, length), dy, dim);
}

//
//
//

/** @brief Draw the dragged row above the list, at the pointer. */
static void gallery_list_ghost(cheese_t *cheese, void *userdata) {
  example_gallery_t *g = (example_gallery_t *)userdata;
  cheese_drag_reorder_t *d = &g->list_drag;
  if (d->source < 0 || d->source >= GALLERY_LIST_COUNT)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_color_t base = pal ? pal->surface_variant : 0xFF2B2930u;
  cheese_color_t on_surface = pal ? pal->on_surface : 0xFFFFFFFFu;
  cheese_draw_rect(
      cheese, (cheese_corners_t){0}, d->ghost_x, d->ghost_y, d->ghost_w,
      d->ghost_h,
      cheese_gradient_solid(cheese_color_lerp(base, on_surface, 0.22f)));
  if (g->font) {
    const string *s = string_from_cstr(
        cheese->frame_arena, gallery_list_labels[g->list_order[d->source]]);
    cheese_draw_text(cheese, d->ghost_x + 6.0f, d->ghost_y + d->ghost_h - 5.0f,
                     s, g->font, on_surface, 1.0f);
  }
}

//
//
//

/** @brief Upload the 2x2 checker once; later frames reuse the handle. */
static void gallery_ensure_image(cheese_t *cheese, example_gallery_t *g) {
  if (g->image.id != 0)
    return;
  static const u8 pixels[4 * 4] = {
      255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255,
  };
  g->image = cheese_texture_upload(cheese, 2, 2, pixels);
}

//
//
//

/** @brief Custom border painter: two concentric rings (a double border). */
static void gallery_border_double(cheese_t *cheese, const cheese_style_t *style,
                                  const cheese_border_ring_t *ring, f32 x,
                                  f32 y, f32 w, f32 h, void *userdata) {
  (void)userdata;

  f32 width = ring->width[0];
  if (width <= 0.0f)
    return;

  f32 thin = width / 3.0f;
  f32 inset = width - thin;

  cheese_style_t pass = *style;
  cheese_style_prop_remove(cheese, &pass, cheese->core_props.border_painter);
  cheese_style_prop_set_f32(cheese, &pass, cheese->core_props.border_width,
                            thin);

  cheese_style_set_corner_radius_uniform(&pass, ring->radius.top_left);
  cheese_draw_border(cheese, &pass, x, y, w, h);

  cheese_style_set_corner_radius_uniform(
      &pass, max(0.0f, ring->radius.top_left - inset));
  cheese_draw_border(cheese, &pass, x + inset, y + inset, w - inset * 2.0f,
                     h - inset * 2.0f);
}

//
//
//

/** @brief Append a filled quad (two triangles) to an explicit vertex list. */
static void gallery_border_quad(cheese_vertex_t *verts, u32 *count, f32 x,
                                f32 y, f32 w, f32 h, cheese_color_t color) {
  cheese_vertex_t quad[6] = {
      {x, y, color}, {x + w, y, color},     {x + w, y + h, color},
      {x, y, color}, {x + w, y + h, color}, {x, y + h, color},
  };
  for (u32 i = 0; i < 6; i++)
    verts[(*count)++] = quad[i];
}

//
//
//

/** @brief Custom border painter: four L-shaped corner brackets as raw
 *  triangles, proving a painter can replace the default ring stroke. */
static void gallery_border_corners(cheese_t *cheese,
                                   const cheese_style_t *style,
                                   const cheese_border_ring_t *ring, f32 x,
                                   f32 y, f32 w, f32 h, void *userdata) {
  (void)style;
  (void)userdata;

  f32 t = 3.0f, len = 14.0f;
  cheese_color_t color = ring->color[0];
  cheese_vertex_t verts[8 * 6];
  u32 n = 0;

  for (u32 i = 0; i < 4; i++) {
    f32 cx = (i & 1) ? x + w : x;
    f32 cy = (i & 2) ? y + h : y;
    f32 sx = (i & 1) ? -1.0f : 1.0f;
    f32 sy = (i & 2) ? -1.0f : 1.0f;
    gallery_border_quad(verts, &n, min(cx, cx + sx * len),
                        cy - (sy < 0 ? t : 0), len, t, color);
    gallery_border_quad(verts, &n, cx - (sx < 0 ? t : 0),
                        min(cy, cy + sy * len), t, len, color);
  }
  cheese_draw_triangles(cheese, verts, n);
}

//
//
//

/** @brief Register the gallery's border demonstration classes for this frame.
 */
static inline void gallery_register_borders(cheese_t *cheese) {
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  if (!pal)
    return;

  cheese_style_t solid = cheese_style_new();
  cheese_style_prop_set_f32(cheese, &solid, cheese->core_props.border_width,
                            2.0f);
  cheese_style_prop_set_color(cheese, &solid, cheese->core_props.border_color,
                              pal->primary);
  cheese_style_set_corner_radius_uniform(&solid, 6.0f);
  cheese_style_class_register(cheese, "border-solid", solid);

  cheese_style_t dashed = cheese_style_new();
  cheese_style_prop_set_f32(cheese, &dashed, cheese->core_props.border_width,
                            2.0f);
  cheese_style_prop_set_color(cheese, &dashed, cheese->core_props.border_color,
                              pal->on_surface_variant);
  cheese_style_prop_set_f32(cheese, &dashed, cheese->core_props.border_dash,
                            8.0f);
  cheese_style_prop_set_f32(cheese, &dashed, cheese->core_props.border_gap,
                            5.0f);
  cheese_style_set_corner_radius_uniform(&dashed, 6.0f);
  cheese_style_class_register(cheese, "border-dashed", dashed);

  cheese_style_t dotted = cheese_style_new();
  cheese_style_prop_set_f32(cheese, &dotted, cheese->core_props.border_width,
                            3.0f);
  cheese_style_prop_set_color(cheese, &dotted, cheese->core_props.border_color,
                              pal->outline);
  cheese_style_prop_set_f32(cheese, &dotted, cheese->core_props.border_dash,
                            0.1f);
  cheese_style_prop_set_f32(cheese, &dotted, cheese->core_props.border_gap,
                            5.0f);
  cheese_style_set_corner_radius_uniform(&dotted, 6.0f);
  cheese_style_class_register(cheese, "border-dotted", dotted);

  cheese_style_t double_border = cheese_style_new();
  cheese_style_prop_set_f32(cheese, &double_border,
                            cheese->core_props.border_width, 6.0f);
  cheese_style_prop_set_color(cheese, &double_border,
                              cheese->core_props.border_color,
                              pal->on_primary_container);
  cheese_style_set_corner_radius_uniform(&double_border, 14.0f);
  cheese_style_prop_set_border_painter(
      cheese, &double_border,
      (cheese_border_painter_t){.draw = gallery_border_double});
  cheese_style_class_register(cheese, "border-double", double_border);

  cheese_style_t corners = cheese_style_new();
  cheese_style_prop_set_f32(cheese, &corners, cheese->core_props.border_width,
                            2.0f);
  cheese_style_prop_set_color(cheese, &corners, cheese->core_props.border_color,
                              cheese_color_hex(0xFFB39DDB));
  cheese_style_set_corner_radius_uniform(&corners, 0.0f);
  cheese_style_prop_set_border_painter(
      cheese, &corners,
      (cheese_border_painter_t){.draw = gallery_border_corners});
  cheese_style_class_register(cheese, "border-corners", corners);

  cheese_style_t sides = cheese_style_new();
  cheese_style_prop_set_f32(cheese, &sides,
                            cheese->core_props.border_side_width[0], 6.0f);
  cheese_style_prop_set_f32(cheese, &sides,
                            cheese->core_props.border_side_width[1], 4.0f);
  cheese_style_prop_set_f32(cheese, &sides,
                            cheese->core_props.border_side_width[2], 6.0f);
  cheese_style_prop_set_f32(cheese, &sides,
                            cheese->core_props.border_side_width[3], 4.0f);
  cheese_style_prop_set_color(
      cheese, &sides, cheese->core_props.border_side_color[0], pal->primary);
  cheese_style_prop_set_color(cheese, &sides,
                              cheese->core_props.border_side_color[1],
                              pal->primary_container);
  cheese_style_prop_set_color(cheese, &sides,
                              cheese->core_props.border_side_color[2],
                              pal->on_primary_container);
  cheese_style_prop_set_color(
      cheese, &sides, cheese->core_props.border_side_color[3], pal->outline);
  cheese_style_set_corner_radius_uniform(&sides, 0.0f);
  cheese_style_class_register(cheese, "border-sides", sides);
}

//
//
//

/** @brief Register the card surface and tooltip classes for this frame. */
static inline void gallery_register_cards(cheese_t *cheese) {
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  if (!pal)
    return;

  /* Padding only: a class in the scope stack wins over every child's role
     default, so a bg/radius/border here would repaint the radios, checkboxes
     and buttons inside the card. The CONTAINER role paints the card surface
     and its radius itself. */
  cheese_style_t card = cheese_style_new();
  cheese_style_set_padding_uniform(&card, GALLERY_CARD_PAD);
  cheese_style_class_register(cheese, "card", card);

  cheese_style_t tip = cheese_style_new();
  cheese_style_set_bg_color(&tip, pal->surface_variant);
  cheese_style_set_text_color(&tip, pal->on_surface);
  cheese_style_set_corner_radius_uniform(&tip, pal->radius_sm);
  cheese_style_prop_set_f32(cheese, &tip, cheese->core_props.border_width,
                            1.0f);
  cheese_style_prop_set_color(cheese, &tip, cheese->core_props.border_color,
                              pal->outline);
  cheese_style_class_register(cheese, "tip", tip);
}

//
//
//

/**
 * @brief Apply the win98 demo theme through the consumer theme seam.
 * @details One `cheese_theme_rule_t` row, exactly what a theme loader hands
 * over: a class name, no role, and values only. Square corners, a 2 px border
 * and no state overlay (the four state alphas are `0`) are the difference
 * between a Material and a win98 button; every value is an existing knob, so
 * this needs no core edit.
 * @param cheese The cheese context, after @ref cheese_begin.
 */
static inline void gallery_apply_theme_rules(cheese_t *cheese) {
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  if (!pal)
    return;

  cheese_theme_rule_t rule = {0};
  rule.class_name = "win98";
  rule.role = CHEESE_ROLE_NONE;
  rule.style = cheese_style_new();
  cheese_style_set_corner_radius_uniform(&rule.style, 0.0f);
  cheese_style_set_bg_color(&rule.style, pal->surface_variant);
  cheese_style_set_text_color(&rule.style, pal->on_surface);
  cheese_style_prop_set_f32(cheese, &rule.style,
                            cheese->core_props.border_width, 2.0f);
  cheese_style_prop_set_color(cheese, &rule.style,
                              cheese->core_props.border_color,
                              pal->on_surface_variant);
  cheese_style_set_state_alpha(cheese, &rule.style, CHEESE_STATE_HOVERED, 0.0f);
  cheese_style_set_state_alpha(cheese, &rule.style, CHEESE_STATE_PRESSED, 0.0f);
  cheese_theme_apply_rules(cheese, &rule, 1);
}

//
//
//

/**
 * @brief Create the gallery's states with stable names.
 * @param g The gallery to initialise.
 * @param store The cheese store (persistent arena).
 * @param arena Persistent arena for the toast stack.
 * @param font The loaded font the widgets draw with.
 */
static inline void gallery_init(example_gallery_t *g,
                                cheese_state_store_t *store, arena_t *arena,
                                cheese_font_t *font) {
  g->font = font;
  g->reduce_motion = cheese_state_b32(store, "reduce_motion", false);
  g->focus_gate = cheese_state_b32(store, "focus_gate", true);
  g->toast_roll = cheese_state_b32(store, "toast_roll", false);
  g->light_theme = cheese_state_b32(store, "light_theme", false);
  g->checkbox = cheese_state_b32(store, "checkbox", false);
  g->panel_shown = cheese_state_b32(store, "panel_shown", true);
  g->slider = cheese_state_f32(store, "slider", 0.4f);
  g->progress = cheese_state_f32(store, "progress", 0.0f);
  g->text = cheese_state_str(store, "text", "Edit me!");
  g->text_state = (cheese_text_input_t){0};
  g->text_state.undo_arena = arena;
  g->text_wrap = cheese_state_str(
      store, "text_wrap",
      "Cheese soft-wraps at the field edge. Type a long line and watch it "
      "fold onto the next row; the caret stays in view and the field scrolls "
      "when the text outgrows the box.");
  g->text_wrap_state = (cheese_text_input_t){0};
  g->text_wrap_state.undo_arena = arena;
  g->text_scroll = cheese_state_f32(store, "text_scroll", 0.0f);
  g->password_state = (cheese_text_input_t){0};
  g->password_state.undo_arena = arena;
  g->password_state.masked = true;
  g->password = cheese_state_str(store, "password", "hunter2");
  g->password_state.placeholder = "password";
  g->readonly_state = (cheese_text_input_t){0};
  g->readonly_state.readonly = true;
  g->choice = cheese_state_i32(store, "choice", 0);
  g->dropdown = cheese_state_i32(store, "dropdown", 0);
  g->dropdown_state = (cheese_popup_t){0};
  g->tab = cheese_state_i32(store, "tab", 0);
  g->list_scroll = cheese_state_f32(store, "list_scroll", 0.0f);
  g->list_drag = (cheese_drag_reorder_t){0};
  cheese_anim_overscroll_init(&g->list_overscroll, 0.25f, 24.0f, 12.0f);
  cheese_anim_flip_init(&g->list_flip, 0.18f, CHEESE_EASE_OUT_CUBIC);
  for (i32 i = 0; i < GALLERY_LIST_COUNT; i++)
    g->list_order[i] = i;
  g->bar_scroll = cheese_state_f32(store, "bar_scroll", 0.0f);
  g->page_scroll = cheese_state_f32(store, "page_scroll", 0.0f);
  g->panes_offset = cheese_state_f32(store, "panes_split", 260.0f);
  g->image = (cheese_texture_t){0};

  g->table = (cheese_table_t){.pressed = -1};
  g->table_widths[0] = 200.0f;
  g->table_widths[1] = 110.0f;
  g->table_widths[2] = 70.0f;

  if (font) {
    /* Size the first two columns to the widest cell they will show, not to
       the header labels: the data is wider, and a column narrower than its
       text bleeds into the next one. The length column absorbs the rest. */
    f32 title = 0.0f;
    f32 artist = 0.0f;
    for (u32 i = 0; i < GALLERY_LIST_COUNT; i++) {
      f32 tw = cheese_font_measure_text(
          font, string_from_cstr(arena, gallery_list_labels[i]));
      f32 aw = cheese_font_measure_text(
          font,
          string_from_cstr(arena, gallery_artists[i % GALLERY_ARTIST_COUNT]));
      if (tw > title)
        title = tw;
      if (aw > artist)
        artist = aw;
    }
    g->table_widths[0] = title + 12.0f;
    g->table_widths[1] = artist + 12.0f;
    g->table_widths[2] = 0.0f;
  }

  cheese_anim_hover_fade_init(&g->button_fade, cheese_color_hex(0xFF4F378B),
                              cheese_color_hex(0xFFD0BCFF));
  cheese_anim_press_scale_init(&g->button_press, 0.96f);
  cheese_anim_ripple_init(&g->button_ripple, 0.45f, 5.0f,
                          cheese_color_hex(0xFFFFFFFF));
  cheese_anim_shake_init(&g->button_shake, 6.0f, 0.35f, 55.0f);
  cheese_anim_rect_init(&g->tab_indicator, cheese_color_hex(0xFFFF6AC1), 0.25f);
  cheese_anim_wave_text_init(&g->button_wave, 3.0f, 0.9f, 6.0f);
  cheese_anim_moving_gradient_init(
      &g->panel_gradient, cheese_color_hex(0xFF66D9EF),
      cheese_color_hex(0xFFA6E22E), cheese_color_hex(0xFFF92672),
      cheese_color_hex(0xFFFD971F), 0.12f);
  cheese_anim_panel_init(&g->panel_reveal, 24.0f, 0.94f, 0.28f);
  cheese_anim_spinner_init(&g->spinner, 4.0f, 1.5f, 3.0f,
                           cheese_color_hex(0xFFFF6AC1),
                           cheese_color_hex(0x33FFFFFF));
  cheese_anim_marquee_init(&g->marquee, 40.0f, 32.0f);
  {
    cheese_theme_t dark = cheese_theme_dark();
    cheese_theme_t light = cheese_theme_light();
    cheese_anim_palette_init(&g->palette, &dark, &light, 0.28f,
                             CHEESE_EASE_IN_OUT_CUBIC);
  }
  cheese_anim_scroll_init(&g->scroll_anim, 0.2f, CHEESE_EASE_OUT_CUBIC);
  cheese_anim_toast_state_init(&g->toast_anim, 0.22f, 1.0f, 0.0f, 1.0f, 0.0f,
                               16.0f);

  cheese_toast_stack_init(&g->toasts, arena, 4);
  g->meow_tooltip = (cheese_tooltip_t){0};
  g->shake_tooltip = (cheese_tooltip_t){0};
  g->list_menu = (cheese_context_menu_t){0};
  g->list_hover = -1;
}

//
//
//

/**
 * @brief Advance the progress bar and age the toasts.
 * @details Backend-neutral; no window/renderer access. Wraps at 1.0.
 * @param g The gallery.
 * @param dt Seconds since the previous frame.
 */
static inline void gallery_tick(example_gallery_t *g, f32 dt) {
  if (cheese_state_get_b32(g->checkbox)) {
    f32 progress = cheese_state_get_f32(g->progress) + dt * 0.25f;
    if (progress > 1.0f)
      progress = 0.0f;
    cheese_state_set_f32(g->progress, progress);
  }
  cheese_toast_tick(&g->toasts, dt);
}

//
//
//

/**
 * @brief Draw one toast's custom content: text plus an interactive Dismiss.
 * @details Runs in the toast overlay, so the button is a normal interactive
 * cheese button clipped to the panel. The fade is carried through core
 * opacity; text is alpha-scaled because cheese_draw_text does not read it.
 *
 * @param cheese The cheese context.
 * @param id Stable toast id.
 * @param text The toast message.
 * @param x Panel left edge.
 * @param y Panel top edge.
 * @param w Panel width.
 * @param h Panel height.
 * @param style Resolved content style with fade opacity.
 * @param userdata The @ref example_gallery_t.
 */
static void gallery_toast_content(cheese_t *cheese, u64 id, const cstr *text,
                                  f32 x, f32 y, f32 w, f32 h,
                                  const cheese_style_t *style, void *userdata) {
  example_gallery_t *g = userdata;
  if (!cheese || !g || !text || !style)
    return;

  f32 opacity =
      cheese_style_prop_get_f32(style, cheese->core_props.opacity, 1.0f);
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_color_t text_color =
      cheese_anim_with_alpha(pal ? pal->on_surface : 0xFFFFFFFFu, opacity);

  string *label = string_from_cstr(cheese->frame_arena, text);
  f32 text_h = cheese_text_line_height(cheese, style, g->font);
  cheese_draw_text(cheese, x + 14.0f, y + (h - text_h) * 0.5f + text_h * 0.75f,
                   label, g->font, text_color, 1.0f);

  f32 bw = 84.0f;
  f32 bh = 28.0f;
  f32 bx = x + w - bw - 10.0f;
  f32 by = y + (h - bh) * 0.5f;

  cheese_style_t dismiss = cheese_style_new();
  cheese_style_set_bg_color(&dismiss, 0xFF5A3E8E);
  cheese_style_set_hover_color(&dismiss, 0xFF7A5EAE);
  cheese_style_set_corner_radius_uniform(&dismiss, 14.0f);
  cheese_style_set_padding_uniform(&dismiss, 8.0f);
  cheese_style_set_font_size(&dismiss, 14);
  cheese_style_class_register(cheese, "toast-dismiss", dismiss);

  if (cheese_button(cheese, "toast-dismiss",
                    (cheese_semantics_t){.name = "dismiss"}, bx, by, bw, bh,
                    cheese_val_str("Dismiss"), g->font, 0, 0, 0xFFFFFFFFu)) {
    cheese_toast_dismiss(&g->toasts, id);
  }
}

//
//
//

/** @brief The height of a card's heading line, or 0 without a font. */
static f32 gallery_heading_height(cheese_t *cheese, example_gallery_t *g) {
  if (!g->font)
    return 0.0f;

  cheese_style_t heading = cheese_style_new();
  cheese_style_set_font_size(&heading, 14);
  return cheese_text_line_height(cheese, &heading, g->font);
}

//
//
//

/**
 * @brief Open one titled card at an explicit rect.
 * @details Draws the card surface and border, draws the title at the inner
 * origin, and leaves the child flow 10 px below it. Close with
 * @ref cheese_end_container.
 */
static void gallery_card_begin(cheese_t *cheese, example_gallery_t *g, f32 x,
                               f32 y, f32 w, f32 h, const cstr *title) {
  cheese_layout_t inner = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&inner, false);
  cheese_layout_set_spacing(&inner, GALLERY_CARD_SPACING);
  cheese_begin_container(cheese, "card", (cheese_semantics_t){.key = title}, x,
                         y, cheese_px(w), cheese_px(h), &inner);

  f32 line_h = gallery_heading_height(cheese, g);
  if (line_h <= 0.0f || !title)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_style_t heading = cheese_style_new();
  cheese_style_set_font_size(&heading, 14);
  cheese_style_set_text_color(&heading,
                              pal ? pal->on_surface_variant : 0xFFB0B0B0u);

  cheese_layout_t *box = cheese_current_layout(cheese);
  cheese_push_style(cheese, heading);
  cheese_draw_text(cheese, box->x, box->y + line_h * 0.75f,
                   string_from_cstr(cheese->frame_arena, title), g->font,
                   heading.text_color, 1.0f);
  cheese_pop_style(cheese);
  cheese_advance_cursor(cheese, box->width, line_h);
}

//
//
//

/** @brief Start a horizontal row inside the current flow. */
static void gallery_row_begin(cheese_t *cheese, f32 spacing, u32 columns) {
  cheese_layout_t row = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&row, true);
  cheese_layout_set_spacing(&row, spacing);
  if (columns > 0)
    cheese_layout_set_columns(&row, columns);
  cheese_push_layout(cheese, row);
}

/** @brief End a row started by @ref gallery_row_begin and reserve its height.
 */
static void gallery_row_end(cheese_t *cheese, f32 h) {
  cheese_pop_layout(cheese);
  cheese_advance_cursor(cheese, 0.0f, h);
}

//
//
//

/** @brief Controls card: the two action buttons, toggles and progress. */
static void gallery_card_controls(cheese_t *cheese, example_gallery_t *g, f32 x,
                                  f32 y, f32 w, f32 h) {
  b32 reduce = cheese_state_get_b32(g->reduce_motion);
  gallery_card_begin(cheese, g, x, y, w, h, "Controls");

  gallery_row_begin(cheese, 8.0f, 0);
  {
    cheese_style_t button = cheese_style_new();
    if (!reduce) {
      cheese_anim_hover_fade_apply(cheese, &button, &g->button_fade);
      cheese_anim_wave_text_apply(cheese, &button, &g->button_wave);
    }

    f32 bw = 120.0f, bh = 36.0f, bx = 0.0f, by = 0.0f;
    cheese_layout_place(cheese, &bw, &bh, &bx, &by);
    if (!reduce) {
      cheese_anim_ripple_begin(cheese, &g->button_ripple, bx, by, bw, bh);
      cheese_anim_ripple_apply(cheese, &button, &g->button_ripple);
    }
    cheese_push_style(cheese, button);

    if (!reduce)
      cheese_anim_press_scale_begin(cheese, &g->button_press, bx, by, bw, bh);

    if (cheese_button(cheese, "border-corners",
                      (cheese_semantics_t){.name = "say hello"}, bx, by, bw, bh,
                      cheese_val_str("Meow!"), g->font, 0, 0,
                      cheese_color_hex(0xFFB39DDB))) {
      u32 pick = (u32)rand() % (GALLERY_MEOW_COUNT + GALLERY_NYA_COUNT);
      cheese_toast_desc_t desc = {
          .text = pick < GALLERY_MEOW_COUNT
                      ? gallery_meows[pick]
                      : gallery_nyas[pick - GALLERY_MEOW_COUNT],
          .duration = 2.0f,
          .width = 260.0f,
          .height = 44.0f,
          .content = gallery_toast_content,
          .userdata = g,
      };

      cheese_toast_push_ex(&g->toasts, &desc);
      cheese_log_info(desc.text);
    }

    if (!reduce)
      cheese_anim_press_scale_end(cheese);

    cheese_pop_style(cheese);

    cheese_tooltip(cheese, "tip", &g->meow_tooltip,
                   (cheese_rect_t){(i32)bx, (i32)by, (u32)bw, (u32)bh},
                   "Click for a random meow", g->font);
  }
  {
    f32 bw = 96.0f, bh = 36.0f, bx = 0.0f, by = 0.0f;
    cheese_layout_place(cheese, &bw, &bh, &bx, &by);

    if (!reduce)
      cheese_anim_shake_begin(cheese, &g->button_shake);

    if (cheese_button(cheese, "win98", (cheese_semantics_t){.name = "shake"},
                      bx, by, bw, bh, cheese_val_str("Nope!"), g->font, 0, 0,
                      0)) {
      if (!reduce)
        cheese_anim_shake_start(&g->button_shake);
    }

    if (!reduce)
      cheese_anim_shake_end(cheese);

    cheese_tooltip(cheese, "tip", &g->shake_tooltip,
                   (cheese_rect_t){(i32)bx, (i32)by, (u32)bw, (u32)bh},
                   "Click to shake the panel", g->font);
  }
  gallery_row_end(cheese, 36.0f);

  cheese_checkbox_auto(cheese, null,
                       (cheese_semantics_t){.name = "reduce motion"},
                       cheese_val_state(g->reduce_motion),
                       cheese_val_str("Reduce motion"), g->font);
  cheese_checkbox_auto(
      cheese, null, (cheese_semantics_t){.name = "light theme"},
      cheese_val_state(g->light_theme), cheese_val_str("Light theme"), g->font);
  cheese_checkbox_auto(
      cheese, null, (cheese_semantics_t){.name = "roll toasts"},
      cheese_val_state(g->toast_roll), cheese_val_str("Roll toasts"), g->font);
  cheese_checkbox_auto(cheese, null,
                       (cheese_semantics_t){.name = "idle when unfocused"},
                       cheese_val_state(g->focus_gate),
                       cheese_val_str("Idle when unfocused"), g->font);
  cheese_checkbox_auto(cheese, null,
                       (cheese_semantics_t){.name = "advance progress"},
                       cheese_val_state(g->checkbox),
                       cheese_val_str("Advance progress"), g->font);

  cheese_slider_auto(cheese, null, (cheese_semantics_t){.name = "slider"},
                     cheese_val_state(g->slider));

  {
    cheese_style_t bar = cheese_style_new();
    cheese_style_prop_set_f32(cheese, &bar, cheese->core_props.opacity, 0.75f);
    cheese_progress_set_fill_gradient(
        cheese, &bar,
        (cheese_gradient_t){.top_left = cheese_color_hex(0xFF66D9EF),
                            .top_right = cheese_color_hex(0xFFA6E22E),
                            .bottom_right = cheese_color_hex(0xFFF92672),
                            .bottom_left = cheese_color_hex(0xFFFD971F)});
    cheese_push_style(cheese, bar);
    cheese_progress_bar_auto(cheese, null, (cheese_semantics_t){0},
                             cheese_val_state(g->progress));
    cheese_pop_style(cheese);
  }

  gallery_row_begin(cheese, 12.0f, 0);
  {
    f32 bw = 32.0f, bh = 32.0f, bx = 0.0f, by = 0.0f;
    cheese_layout_place(cheese, &bw, &bh, &bx, &by);

    if (!reduce)
      cheese_anim_spinner_tick(cheese, &g->spinner, cheese->delta_time);

    cheese_anim_spinner_draw(cheese, &g->spinner, bx + bw * 0.5f,
                             by + bh * 0.5f, 12.0f);
  }
  {
    f32 bw = 200.0f, bh = 18.0f, bx = 0.0f, by = 0.0f;
    cheese_layout_place(cheese, &bw, &bh, &bx, &by);
    by += (32.0f - bh) * 0.5f;

    if (g->font) {
      const string *title = string_from_cstr(
          cheese->frame_arena,
          "Now playing: the quick brown fox jumps over the lazy dog");
      cheese_style_t tight = cheese_style_new();
      f32 text_w = cheese_text_measure(cheese, &tight, g->font, title);

      if (reduce)
        cheese_anim_marquee_init(&g->marquee, 40.0f, 32.0f);
      else
        cheese_anim_marquee_tick(cheese, &g->marquee, text_w, bw);

      const cheese_theme_t *pal = cheese_theme_palette(cheese);
      cheese_color_t text_color = pal ? pal->on_surface : 0xFFFFFFFFu;
      cheese_push_clip(cheese, bx, by, bw, bh);
      cheese_anim_marquee_draw(cheese, &g->marquee, bx, by + bh - 4.0f, title,
                               g->font, text_color, text_w);
      cheese_pop_clip(cheese);
    }
  }
  gallery_row_end(cheese, 32.0f);

  cheese_end_container(cheese);
}

//
//
//

/** @brief Playlist card: the table header, the list, its bar and menu. */
static void gallery_card_playlist(cheese_t *cheese, example_gallery_t *g, f32 x,
                                  f32 y, f32 w, f32 h) {
  b32 reduce = cheese_state_get_b32(g->reduce_motion);
  gallery_card_begin(cheese, g, x, y, w, h, "Playlist");

  cheese_layout_t *box = cheese_current_layout(cheese);
  f32 nx = box->x;
  f32 ny = box->y;
  f32 nw = box->width;
  f32 bottom = y + h - GALLERY_CARD_PAD;

  f32 bar_w = 12.0f;
  f32 title_w = g->table_widths[0];
  f32 artist_w = g->table_widths[1];
  f32 table_w = nw - bar_w - 6.0f;

  /* The caller owns the width policy: keep the last column readable. */
  f32 max_title = table_w - 60.0f - artist_w;
  if (title_w > max_title)
    title_w = max_title;
  f32 max_artist = table_w - 60.0f - title_w;
  if (artist_w > max_artist)
    artist_w = max_artist;
  if (title_w < 24.0f)
    title_w = 24.0f;
  if (artist_w < 24.0f)
    artist_w = 24.0f;

  g->table_widths[2] = table_w - title_w - artist_w;
  g->table_col_x[0] = 0.0f;
  g->table_col_x[1] = title_w;
  g->table_col_x[2] = title_w + artist_w;
  g->table_col_x[3] = table_w;

  f32 header_h = cheese_table_header_height(cheese, null, gallery_playlist_cols,
                                            3, g->font);
  if (header_h <= 0.0f)
    header_h = 24.0f;

  if (cheese_table_header(cheese, null, &g->table, nx, ny, table_w, header_h,
                          g->table_col_x, 3, gallery_playlist_cols,
                          g->table_widths, g->font) == 0) {
    for (i32 i = 0; i < GALLERY_LIST_COUNT; i++)
      g->list_order[i] = i;
    g->flip_hold = 24;
    cheese_request_frame(cheese);
    cheese_toast_push(&g->toasts, "Sorted by title", 1.6f);
  }

  f32 list_y = ny + header_h + 6.0f;
  f32 list_h = bottom - list_y;
  if (list_h < 40.0f)
    list_h = 40.0f;

  if (g->flip_hold > 0)
    g->flip_hold--;
  cheese_anim_flip_begin(cheese, &g->list_flip);

  f32 nudge = reduce ? 0.0f : g->list_nudge;
  cheese_push_transform(cheese, cheese_transform_translate(0.0f, nudge));
  cheese_list(cheese, null, (cheese_semantics_t){.key = "list"}, nx, list_y,
              table_w, list_h, cheese_val_state(g->list_scroll),
              GALLERY_LIST_COUNT, GALLERY_ROW_H, gallery_list_item, g);
  cheese_pop_transform(cheese);

  if (cheese_drag_reorder_frame(cheese, &g->list_drag, 6.0f)) {
    i32 from = g->list_drag.move_from;
    i32 to = g->list_drag.move_to;
    i32 moved = g->list_order[from];
    if (to > from) {
      for (i32 i = from; i < to; i++)
        g->list_order[i] = g->list_order[i + 1];
    } else {
      for (i32 i = from; i > to; i--)
        g->list_order[i] = g->list_order[i - 1];
    }
    g->list_order[to] = moved;
    g->flip_hold = 24;
    cheese_request_frame(cheese);
  }

  if (g->list_drag.dragging) {
    const cheese_theme_t *pal = cheese_theme_palette(cheese);
    cheese_draw_rect(
        cheese, (cheese_corners_t){.top_left = 1.0f, .top_right = 1.0f},
        g->list_drag.gap_x, g->list_drag.gap_y - 1.0f, g->list_drag.gap_w, 2.0f,
        cheese_gradient_solid(pal ? pal->primary : 0xFFFFFFFFu));
    cheese_overlay_passthrough(cheese, g->list_drag.ghost_x,
                               g->list_drag.ghost_y, g->list_drag.ghost_w,
                               g->list_drag.ghost_h, gallery_list_ghost, g);
  }

  cheese_scrollbar(cheese, null, (cheese_semantics_t){.name = "list bar"},
                   nx + table_w + 6.0f, list_y, bar_w, list_h,
                   cheese_val_state(g->list_scroll), list_h,
                   (f32)GALLERY_LIST_COUNT * GALLERY_ROW_H,
                   CHEESE_SCROLLBAR_VERTICAL);

  i32 picked =
      cheese_context_menu(cheese, null, &g->list_menu,
                          (cheese_rect_t){(i32)nx, (i32)(list_y + nudge),
                                          (u32)table_w, (u32)list_h},
                          gallery_list_menu, GALLERY_LIST_MENU_COUNT, g->font);
  if (picked >= 0 && g->list_hover >= 0) {
    if (picked == 0)
      cheese_toast_push(&g->toasts, "Playing now", 2.0f);
    else if (picked == 1)
      cheese_toast_push(&g->toasts, "Queued next", 2.0f);
    else if (picked == 2 && g->list_hover > 0) {
      i32 moved = g->list_order[g->list_hover];
      for (i32 i = g->list_hover; i > 0; i--)
        g->list_order[i] = g->list_order[i - 1];
      g->list_order[0] = moved;
      g->flip_hold = 24;
      cheese_request_frame(cheese);
    }
  }

  f32 blocked = 0.0f;
  cheese_scroll_overscroll(cheese, cheese_val_state(g->list_scroll), null,
                           &blocked);
  g->list_nudge =
      reduce
          ? 0.0f
          : cheese_anim_overscroll_tick(cheese, &g->list_overscroll, blocked);

  cheese_end_container(cheese);
}

//
//
//

/** @brief Inputs card: text fields, password, readonly, dropdown, radios. */
static void gallery_card_inputs(cheese_t *cheese, example_gallery_t *g, f32 x,
                                f32 y, f32 w, f32 h) {
  gallery_card_begin(cheese, g, x, y, w, h, "Inputs");

  cheese_text_input_auto(cheese, "border-solid",
                         (cheese_semantics_t){.name = "text field"},
                         cheese_val_state(g->text), &g->text_state,
                         cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, g->font);

  if (g->font) {
    cheese_layout_t *box = cheese_current_layout(cheese);
    cheese_style_t field = cheese_style_new();
    f32 line_h = cheese_text_line_height(cheese, &field, g->font);
    f32 bar_w = 12.0f;
    f32 gap = 6.0f;
    f32 fw = box->width;
    f32 fh = line_h * 5.0f + 8.0f;
    f32 fx = 0.0f, fy = 0.0f;
    cheese_layout_place(cheese, &fw, &fh, &fx, &fy);

    cheese_text_input(cheese, "border-dashed",
                      (cheese_semantics_t){.name = "wrapped field"}, fx, fy,
                      fw - bar_w - gap, fh, cheese_val_state(g->text_wrap),
                      &g->text_wrap_state, cheese_val_state(g->text_scroll),
                      CHEESE_TEXT_INPUT_WRAP, g->font);
    cheese_scrollbar(cheese, null, (cheese_semantics_t){.name = "wrap bar"},
                     fx + fw - bar_w, fy, bar_w, fh,
                     cheese_val_state(g->text_scroll),
                     g->text_wrap_state.viewport_h,
                     g->text_wrap_state.content_h, CHEESE_SCROLLBAR_VERTICAL);
  }

  cheese_text_input_auto(cheese, "border-dotted",
                         (cheese_semantics_t){.name = "password"},
                         cheese_val_state(g->password), &g->password_state,
                         cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, g->font);

  cheese_text_input_auto(
      cheese, "border-double", (cheese_semantics_t){.name = "read only"},
      cheese_val_str("read only, selectable"), &g->readonly_state,
      cheese_val_f32(0.0f), CHEESE_TEXT_INPUT_LINE, g->font);

  cheese_dropdown_auto(cheese, "border-sides",
                       (cheese_semantics_t){.name = "pick one"},
                       cheese_val_state(g->dropdown), gallery_options, 3,
                       &g->dropdown_state, g->font);

  gallery_row_begin(cheese, 12.0f, 0);
  cheese_radio_auto(cheese, null, (cheese_semantics_t){.name = "choice nyan"},
                    cheese_val_state(g->choice), 0, cheese_val_str("Nyan"),
                    g->font);
  cheese_radio_auto(cheese, null, (cheese_semantics_t){.name = "choice wan"},
                    cheese_val_state(g->choice), 1, cheese_val_str("Wan"),
                    g->font);
  cheese_radio_auto(cheese, null, (cheese_semantics_t){.name = "choice moo"},
                    cheese_val_state(g->choice), 2, cheese_val_str("Moo"),
                    g->font);
  gallery_row_end(cheese, 22.0f);

  cheese_end_container(cheese);
}

//
//
//

/** @brief Content card: tabs + image, the reveal panel and a bar. */
static void gallery_card_content(cheese_t *cheese, example_gallery_t *g, f32 x,
                                 f32 y, f32 w, f32 h) {
  b32 reduce = cheese_state_get_b32(g->reduce_motion);
  gallery_card_begin(cheese, g, x, y, w, h, "Content");

  {
    cheese_style_t tabs = cheese_style_new();
    cheese_tabs_set_indicator_color(cheese, &tabs,
                                    cheese_color_hex(0xFFFF6AC1));
    cheese_push_style(cheese, tabs);
    if (!reduce) {
      i32 tab = cheese_state_get_i32(g->tab);
      cheese_anim_rect_set_animate(&g->tab_indicator, tab != g->last_tab);
      g->last_tab = tab;
      cheese_anim_rect_begin(cheese, &g->tab_indicator);
    }

    cheese_tab_bar_auto(cheese, null, (cheese_semantics_t){.name = "tabs"},
                        cheese_val_state(g->tab), gallery_options, 3, g->font);

    if (!reduce)
      cheese_anim_rect_end(cheese);
    cheese_pop_style(cheese);
  }

  {
    f32 iw = 160.0f, ih = 112.0f, ix = 0.0f, iy = 0.0f;
    cheese_layout_place(cheese, &iw, &ih, &ix, &iy);
    cheese_fit_t fit = CHEESE_FIT_STRETCH;
    if (cheese_state_get_i32(g->tab) == 1)
      fit = CHEESE_FIT_CONTAIN;
    else if (cheese_state_get_i32(g->tab) == 2)
      fit = CHEESE_FIT_COVER;

    cheese_push_transform(cheese, cheese_transform_translate(12.0f, -6.0f));
    cheese_push_clip_rounded(cheese, ix, iy, iw, ih,
                             (cheese_corners_t){.top_left = 20.0f,
                                                .top_right = 20.0f,
                                                .bottom_left = 20.0f,
                                                .bottom_right = 20.0f});
    cheese_image(cheese, null, (cheese_semantics_t){.name = "checker"}, ix, iy,
                 iw, ih, g->image, fit, 0);
    cheese_pop_clip(cheese);
    cheese_pop_transform(cheese);
  }

  {
    b32 shown = cheese_checkbox_auto(cheese, null,
                                     (cheese_semantics_t){.name = "show panel"},
                                     cheese_val_state(g->panel_shown),
                                     cheese_val_str("Show panel"), g->font);
    if (!reduce)
      cheese_anim_panel_set(&g->panel_reveal, shown);

    f32 pw = 220.0f, ph = 44.0f, px = 0.0f, py = 0.0f;
    cheese_layout_place(cheese, &pw, &ph, &px, &py);

    b32 visible =
        reduce ? shown : (shown || g->panel_reveal.progress.current > 0.0f);
    if (visible) {
      if (!reduce)
        cheese_anim_panel_begin(cheese, &g->panel_reveal, px, py, pw, ph);

      cheese_style_t grad = cheese_style_new();
      cheese_style_set_corner_radius_uniform(&grad, 10.0f);
      if (reduce)
        cheese_style_prop_set_gradient(
            cheese, &grad, cheese->core_props.bg_gradient,
            (cheese_gradient_t){.top_left = cheese_color_hex(0xFF66D9EF),
                                .top_right = cheese_color_hex(0xFFA6E22E),
                                .bottom_right = cheese_color_hex(0xFFF92672),
                                .bottom_left = cheese_color_hex(0xFFFD971F)});
      else
        cheese_anim_moving_gradient_apply(cheese, &grad, &g->panel_gradient);
      cheese_draw_bg(cheese, &grad, px, py, pw, ph, 0, 0,
                     reduce ? 1.0f : g->panel_reveal.progress.current);

      if (!reduce)
        cheese_anim_panel_end(cheese);
    }
  }

  cheese_scrollbar_auto(cheese, null, (cheese_semantics_t){.name = "demo bar"},
                        cheese_val_state(g->bar_scroll), 120.0f, 400.0f,
                        CHEESE_SCROLLBAR_HORIZONTAL);

  cheese_end_container(cheese);
}

//
//
//

/** @brief Selectable-text card; returns its height so the page can flow on. */
static f32 gallery_card_paragraph(cheese_t *cheese, example_gallery_t *g, f32 x,
                                  f32 y, f32 w) {
  if (!g->font)
    return 0.0f;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 pad = 10.0f;

  cheese_style_t para = cheese_style_new();
  cheese_style_set_bg_color(&para, pal ? pal->surface_variant : 0xFF1E1E1Eu);
  cheese_style_set_text_color(&para, pal ? pal->on_surface : 0xFFFFFFFFu);
  cheese_style_set_corner_radius_uniform(&para, pal ? pal->radius_sm : 6.0f);
  cheese_style_prop_set_f32(cheese, &para, cheese->core_props.border_width,
                            1.0f);
  cheese_style_prop_set_color(cheese, &para, cheese->core_props.border_color,
                              pal ? pal->outline : 0xFF3C3C3Cu);
  cheese_style_set_selectable(cheese, &para, true);

  f32 line_h = cheese_text_line_height(cheese, &para, g->font);
  string *copy = string_from_cstr(
      cheese->frame_arena,
      "Drag across this paragraph to select it, then press Ctrl+C. A selection "
      "spans every selectable run in draw order, so it crosses wrapped lines "
      "and separate labels as one flow.");

  f32 text_w = w - GALLERY_CARD_PAD * 2.0f - pad * 2.0f;
  u32 count = 0;
  cheese_text_line_t *lines = cheese_text_lines(
      cheese, g->font, (const cstr *)copy->base, copy->len, text_w, &count);
  f32 para_h = (f32)count * line_h + pad * 2.0f;
  f32 head_h = gallery_heading_height(cheese, g);
  f32 card_h = GALLERY_CARD_PAD * 2.0f + head_h + GALLERY_CARD_SPACING + para_h;

  gallery_card_begin(cheese, g, x, y, w, card_h, "Selectable text");

  cheese_layout_t *box = cheese_current_layout(cheese);
  f32 px = box->x, py = box->y;

  cheese_push_style(cheese, para);
  cheese_draw_bg(cheese, &para, px, py, text_w + pad * 2.0f, para_h,
                 para.bg_color, 0, 1.0f);
  cheese_draw_border(cheese, &para, px, py, text_w + pad * 2.0f, para_h);
  for (u32 i = 0; i < count; i++) {
    string line = {.base = copy->base + lines[i].start,
                   .len = lines[i].end - lines[i].start};
    cheese_draw_text(cheese, px + pad, py + pad + line_h * ((f32)i + 0.75f),
                     &line, g->font, para.text_color, 1.0f);
  }
  cheese_pop_style(cheese);

  cheese_advance_cursor(cheese, box->width, para_h);
  cheese_end_container(cheese);
  return card_h;
}

//
//
//

/**
 * @brief Splitter card: a drag divider between a nav pane and a content pane.
 * @return The card's height.
 */
static f32 gallery_card_panes(cheese_t *cheese, example_gallery_t *g, f32 x,
                              f32 y, f32 w) {
  if (!g->font)
    return 0.0f;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 pane_h = 96.0f;
  f32 divider_w = 8.0f;
  f32 min = 80.0f;
  f32 line_h = cheese_text_line_height(cheese, null, g->font);
  f32 head_h = gallery_heading_height(cheese, g);
  f32 card_h = GALLERY_CARD_PAD * 2.0f + head_h + GALLERY_CARD_SPACING + pane_h;

  gallery_card_begin(cheese, g, x, y, w, card_h, "Splitter");

  cheese_layout_t *box = cheese_current_layout(cheese);
  f32 px = box->x, py = box->y;

  f32 max = box->width - divider_w - min;
  if (max < min)
    max = min;

  f32 split = cheese_state_get_f32(g->panes_offset);
  if (split < min)
    split = min;
  if (split > max)
    split = max;

  f32 baseline = py + pane_h * 0.5f + line_h * 0.25f;

  cheese_style_t nav = cheese_style_new();
  cheese_style_set_bg_color(&nav, pal ? pal->surface_variant : 0xFF2B2930u);
  cheese_style_set_corner_radius_uniform(&nav, pal ? pal->radius_sm : 6.0f);

  cheese_style_t content = cheese_style_new();
  cheese_style_set_bg_color(&content, pal ? pal->surface : 0xFF1E1E1Eu);
  cheese_style_set_corner_radius_uniform(&content, pal ? pal->radius_sm : 6.0f);

  cheese_color_t text_color = pal ? pal->on_surface : 0xFFFFFFFFu;

  cheese_draw_bg(cheese, &nav, px, py, split, pane_h, nav.bg_color, 0, 1.0f);
  cheese_draw_text(cheese, px + 10.0f, baseline,
                   string_from_cstr(cheese->frame_arena, "Nav"), g->font,
                   text_color, 1.0f);

  f32 right_x = px + split + divider_w;
  f32 right_w = box->width - split - divider_w;
  if (right_w > 0.0f) {
    cheese_draw_bg(cheese, &content, right_x, py, right_w, pane_h,
                   content.bg_color, 0, 1.0f);
    cheese_draw_text(cheese, right_x + 10.0f, baseline,
                     string_from_cstr(cheese->frame_arena, "Content"), g->font,
                     text_color, 1.0f);
  }

  cheese_style_t divider = cheese_style_new();
  cheese_style_set_bg_color(&divider, pal ? pal->outline : 0xFF3C3C3Cu);
  cheese_style_set_corner_radius_uniform(&divider, 3.0f);

  cheese_push_style(cheese, divider);
  cheese_splitter(cheese, null, &g->panes,
                  (cheese_semantics_t){.key = "gallery/panes"},
                  CHEESE_SPLITTER_EW, px + split, py, divider_w, pane_h,
                  cheese_val_state(g->panes_offset), min, max);
  cheese_pop_style(cheese);

  cheese_advance_cursor(cheese, box->width, pane_h);
  cheese_end_container(cheese);
  return card_h;
}

//
//
//

/** @brief Borders card: one swatch per border style/painter. */
static void gallery_card_borders(cheese_t *cheese, example_gallery_t *g, f32 x,
                                 f32 y, f32 w, f32 h) {
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  gallery_card_begin(cheese, g, x, y, w, h, "Borders");

  cheese_style_t label = cheese_style_new();
  cheese_style_set_font_size(&label, 12);
  cheese_style_set_text_color(&label,
                              pal ? pal->on_surface_variant : 0xFFB0B0B0u);
  f32 label_h =
      g->font ? cheese_text_line_height(cheese, &label, g->font) : 0.0f;

  gallery_row_begin(cheese, 10.0f, GALLERY_BORDER_COUNT);
  for (u32 i = 0; i < GALLERY_BORDER_COUNT; i++) {
    f32 bw = 96.0f, bh = 46.0f, bx = 0.0f, by = 0.0f;
    cheese_layout_place(cheese, &bw, &bh, &bx, &by);

    cheese_style_t swatch;
    cheese_style_resolve_scoped(cheese, &swatch, CHEESE_ROLE_NONE,
                                gallery_border_classes[i], null);
    cheese_draw_bg(cheese, &swatch, bx, by, bw, bh,
                   pal ? pal->surface_variant : 0xFF2B2930u, 0, 1.0f);
    cheese_draw_border(cheese, &swatch, bx, by, bw, bh);

    if (g->font && gallery_border_names[i]) {
      const string *name =
          string_from_cstr(cheese->frame_arena, gallery_border_names[i]);
      f32 tw = cheese_text_measure(cheese, &label, g->font, name);
      cheese_push_style(cheese, label);
      cheese_draw_text(cheese, bx + (bw - tw) * 0.5f,
                       by + bh * 0.5f + label_h * 0.25f, name, g->font,
                       label.text_color, 1.0f);
      cheese_pop_style(cheese);
    }
  }
  gallery_row_end(cheese, 46.0f);

  cheese_end_container(cheese);
}

//
//
//

/**
 * @brief Draw the shared page between cheese_begin and cheese_end.
 * @details Same public calls, semantics, classes, and order on every backend:
 * a scrollable board of titled cards (Controls, Playlist, Inputs, Content,
 * Selectable text, Borders), two columns when the width allows, one otherwise.
 * @param cheese The cheese context.
 * @param g The gallery.
 */
static inline void gallery_draw(cheese_t *cheese, example_gallery_t *g) {
  b32 reduce = cheese_state_get_b32(g->reduce_motion);
  b32 light_theme = cheese_state_get_b32(g->light_theme);
  if (reduce)
    cheese_theme_apply(cheese,
                       cheese_anim_palette_at(&g->palette, light_theme));
  else {
    cheese_anim_palette_set(&g->palette, light_theme);
    cheese_theme_apply(cheese, cheese_anim_palette_tick(cheese, &g->palette));
  }

  if (reduce)
    cheese_anim_scroll_attach(cheese, null);
  else {
    cheese_anim_scroll_attach(cheese, &g->scroll_anim);
    cheese_anim_scroll_tick(cheese, &g->scroll_anim);
  }

  gallery_ensure_image(cheese, g);
  gallery_register_borders(cheese);
  gallery_register_cards(cheese);
  gallery_apply_theme_rules(cheese);

  f32 win_w = cheese->layout_stack[0].width;
  f32 win_h = cheese->layout_stack[0].height;
  f32 page_w = win_w - GALLERY_PAGE_PAD * 2.0f;
  if (page_w < 200.0f)
    page_w = 200.0f;
  b32 wide = page_w >= GALLERY_WIDE_MIN;

  cheese_layout_t page = *cheese_current_layout(cheese);
  cheese_layout_set_horizontal(&page, false);
  cheese_layout_set_spacing(&page, GALLERY_CARD_GAP);
  cheese_push_layout(cheese, page);

  cheese_begin_scroll(cheese, null, (cheese_semantics_t){.key = "page"}, 0.0f,
                      0.0f, cheese_fill(), cheese_fill(), cheese_val_f32(0.0f),
                      cheese_val_state(g->page_scroll));

  {
    /* The page viewport is the window: paint it square and opaque over the
       scroll role's rounded surface. A class here would override every child's
       role style, so this is a plain draw. */
    const cheese_theme_t *pal = cheese_theme_palette(cheese);
    cheese_style_t bg = cheese_style_new();
    cheese_style_set_bg_color(&bg, pal ? pal->background : 0xFF101010u);
    cheese_draw_bg(cheese, &bg, 0.0f, 0.0f, win_w, win_h, bg.bg_color, 0, 1.0f);
  }

  cheese_layout_t *flow = cheese_current_layout(cheese);
  f32 x = GALLERY_PAGE_PAD;
  f32 y = flow->y + GALLERY_PAGE_PAD;

  if (g->font) {
    const cheese_theme_t *pal = cheese_theme_palette(cheese);
    cheese_style_t title = cheese_style_new();
    cheese_style_set_font_size(&title, 22);
    f32 line_h = cheese_text_line_height(cheese, &title, g->font);
    cheese_push_style(cheese, title);
    cheese_draw_text(cheese, x, y + line_h * 0.75f,
                     string_from_cstr(cheese->frame_arena, "cheese gallery"),
                     g->font, pal ? pal->on_surface : 0xFFFFFFFFu, 1.0f);
    cheese_pop_style(cheese);
    y += line_h + GALLERY_CARD_GAP;
  }

  /* Card heights are tuned for the examples' 20 px font (all four load 20);
     card content is clipped, not reflowed, so re-tune them if that changes. */
  f32 row1_h = 420.0f;
  f32 row2_h = 500.0f;
  f32 narrow_controls_h = 400.0f;
  f32 narrow_content_h = 360.0f;
  f32 borders_h = 124.0f;

  f32 left_w = wide ? GALLERY_LEFT_W : page_w;
  f32 right_w = wide ? page_w - left_w - GALLERY_CARD_GAP : page_w;

  if (wide) {
    gallery_card_controls(cheese, g, x, y, left_w, row1_h);
    gallery_card_playlist(cheese, g, x + left_w + GALLERY_CARD_GAP, y, right_w,
                          row1_h);
    y += row1_h + GALLERY_CARD_GAP;

    gallery_card_inputs(cheese, g, x, y, left_w, row2_h);
    gallery_card_content(cheese, g, x + left_w + GALLERY_CARD_GAP, y, right_w,
                         row2_h);
    y += row2_h + GALLERY_CARD_GAP;
  } else {
    gallery_card_playlist(cheese, g, x, y, page_w, row1_h);
    y += row1_h + GALLERY_CARD_GAP;
    gallery_card_controls(cheese, g, x, y, page_w, narrow_controls_h);
    y += narrow_controls_h + GALLERY_CARD_GAP;
    gallery_card_inputs(cheese, g, x, y, page_w, row2_h);
    y += row2_h + GALLERY_CARD_GAP;
    gallery_card_content(cheese, g, x, y, page_w, narrow_content_h);
    y += narrow_content_h + GALLERY_CARD_GAP;
  }

  y += gallery_card_paragraph(cheese, g, x, y, page_w) + GALLERY_CARD_GAP;
  y += gallery_card_panes(cheese, g, x, y, page_w) + GALLERY_CARD_GAP;
  gallery_card_borders(cheese, g, x, y, page_w, borders_h);
  y += borders_h + GALLERY_CARD_GAP;

  flow->y = y - GALLERY_CARD_GAP + GALLERY_PAGE_PAD;
  cheese_end_scroll(cheese);
  cheese_pop_layout(cheese);

  {
    const cheese_theme_t *pal = cheese_theme_palette(cheese);
    cheese_style_t toast = cheese_style_new();
    cheese_style_set_bg_color(&toast,
                              pal ? ((pal->surface & 0x00FFFFFFu) | 0x83000000u)
                                  : 0xB31E1E1Eu);
    cheese_style_set_corner_radius_uniform(&toast, 8.0f);
    cheese_style_set_shadow_color(cheese, &toast, 0x40000000);
    cheese_style_set_shadow_blur(cheese, &toast, 16.0f);
    cheese_style_set_shadow_offset(cheese, &toast, 0.0f, 4.0f);
    cheese_style_prop_set_f32(cheese, &toast, cheese->core_props.bg_blur, 8.0f);
    cheese_style_class_register(cheese, "toast", toast);

    cheese_toast_layout_t toast_layout = {
        .x = win_w - 16.0f,
        .y = 16.0f,
        .align_x = 1.0f,
        .align_y = 0.0f,
        .axis = CHEESE_TOAST_VERTICAL,
        .reverse = false,
        .gap = 8.0f,
    };

    if (reduce)
      cheese_toast_draw_ex(cheese, "toast", &g->toasts, g->font, &toast_layout,
                           null, null);
    else {
      g->toast_anim.roll = cheese_state_get_b32(g->toast_roll) ? 1.0f : 0.0f;
      cheese_anim_toast_draw(cheese, "toast", &g->toasts, g->font,
                             &toast_layout, &g->toast_anim);
    }
  }
}

#endif // !EXAMPLES_GALLERY_H
