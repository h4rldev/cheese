/***********************************/

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese.h>

#include "player.h"

/***********************************/

#define PLAYER_ART_SIZE 128
#define PLAYER_SONG_COUNT 14
#define PLAYER_TWO_PI 6.2831853f
#define PLAYER_MARGIN 32.0f
#define PLAYER_COLUMN_W 320.0f
#define PLAYER_COLUMN_GAP 40.0f
#define PLAYER_DISC_R 148.0f
#define PLAYER_ROW_H 44.0f
#define PLAYER_CELL_PAD 8.0f
#define PLAYER_TRANSPORT 52.0f
#define PLAYER_RTL_WEIGHT 500.0f

/** @brief The transport glyph a button draws. */
typedef enum {
  PLAYER_ICON_PREV,
  PLAYER_ICON_PLAY,
  PLAYER_ICON_PAUSE,
  PLAYER_ICON_STOP,
  PLAYER_ICON_NEXT,
} player_icon_t;

/** @brief One catalogue entry: the fixed metadata every track owns. */
typedef struct {
  const cstr *title;         /**< The track name. */
  const cstr *artist;        /**< The performing artist. */
  const cstr *album;         /**< The album the track belongs to. */
  f32 duration;              /**< Length in seconds. */
  u32 seed;                  /**< Seed of the generated cover art. */
  const cstr *const *lyrics; /**< Lyric lines, or null. */
  u32 lyric_count;           /**< Number of lyric lines. */
  b32 rtl;                   /**< The title reads right to left. */
} player_song_t;

//
//
//

static const cstr *const player_lyrics_tape[] = {
    "Neon on the wet street",      "counting every hour",
    "the city keeps its own time", "and I keep the light on",
    "until the tape runs out",
};

static const cstr *const player_lyrics_ferry[] = {
    "Ferry lights across the bay", "two notes and a long way home",
    "the water holds the sound",   "long after the horn is gone",
    "and the harbour keeps it",
};

static const cstr *const player_lyrics_night[] = {
    "الليل يفتح نافذته", "والشارع يكتب اسمه", "أسمع صوت المدينة",
    "يغني بلا كلمات",    "حتى الصباح",
};

static const player_song_t player_songs[] = {
    {"Cobalt Hours", "Nyan Cat", "Neon Tapes", 198.0f, 0x1A2B3C4Du,
     player_lyrics_tape, 5, false},
    {"Paper Lanterns", "Kite Season", "Slow Air", 224.0f, 0x51F0AA21u, null, 0,
     false},
    {"Midnight Ferry", "The Long Way", "Harbour Lights", 176.0f, 0x7C31D0E9u,
     player_lyrics_ferry, 5, false},
    {"أغنية الليل", "ليلى", "صوت المدينة", 241.0f, 0x2E44B1F7u,
     player_lyrics_night, 5, true},
    {"Static Bloom", "Halo Static", "Grain", 203.0f, 0x6D9E3A55u, null, 0,
     false},
    {"Glass Harbour", "Nova Minor", "Tide Tables", 189.0f, 0x0F3C7A81u, null, 0,
     false},
    {"Copper Rain", "Nyan Cat", "Neon Tapes", 212.0f, 0x4B7D21C3u, null, 0,
     false},
    {"Slow Cartography", "Kite Season", "Slow Air", 258.0f, 0x9A11E5D7u, null,
     0, false},
    {"Diesel Hymn", "The Long Way", "Harbour Lights", 167.0f, 0x33C0AB19u, null,
     0, false},
    {"Salt & Signal", "Nova Minor", "Tide Tables", 231.0f, 0x77E2B40Fu, null, 0,
     false},
    {"Paper Lanterns (Reprise)", "Kite Season", "Slow Air", 141.0f, 0x1D5F8E23u,
     null, 0, false},
    {"Neon Rain", "Halo Static", "Grain", 205.0f, 0x5A3E77B1u, null, 0, false},
    {"Blue Hour", "Nyan Cat", "Neon Tapes", 193.0f, 0x8C2D4F61u, null, 0,
     false},
    {"Last Ferry", "The Long Way", "Harbour Lights", 219.0f, 0x6F90C3A5u, null,
     0, false},
};

//
//
//

/**
 * @brief Mix a 32-bit value into a well-spread hash.
 * @details The cover art's only randomness, so a track's art is identical on
 * every run and the golden scenes stay stable.
 *
 * @param x The value to mix.
 *
 * @return The mixed value.
 */
static u32 player_mix(u32 x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

//
//
//

/**
 * @brief Fill an RGBA8 buffer with deterministic procedural cover art.
 * @details A diagonal two-colour wash, a radial highlight, and per-pixel grain,
 * all derived from @p seed. There is no decoder and no image file.
 *
 * @param out The destination buffer, @c size * @c size * 4 bytes.
 * @param size The square edge length in pixels.
 * @param seed The catalogue entry's seed.
 */
static void player_make_art(u8 *out, u32 size, u32 seed) {
  u32 a = player_mix(seed);
  u32 b = player_mix(seed ^ 0x9E3779B9u);
  u8 from[3] = {(u8)(40 + a % 160), (u8)(30 + (a >> 8) % 140),
                (u8)(60 + (a >> 16) % 160)};
  u8 to[3] = {(u8)(60 + b % 195), (u8)(60 + (b >> 8) % 195),
              (u8)(60 + (b >> 16) % 195)};

  for (u32 y = 0; y < size; y++) {
    for (u32 x = 0; x < size; x++) {
      f32 t = ((f32)x + (f32)y) / (2.0f * (f32)size);
      f32 nx = ((f32)x / (f32)size) - 0.5f;
      f32 ny = ((f32)y / (f32)size) - 0.5f;
      f32 glow = 1.0f - (nx * nx + ny * ny) * 1.6f;
      glow = htils_max(0.0f, glow);

      u32 noise = player_mix(seed ^ (x * 0x9E3779B1u) ^ (y * 0x85EBCA77u));
      f32 grain = ((f32)(noise & 0xFFu) - 128.0f) * 0.09f;
      u8 *px = out + ((u64)y * size + x) * 4;

      for (u32 c = 0; c < 3; c++) {
        f32 v = (f32)from[c] + ((f32)to[c] - (f32)from[c]) * t;
        v = v * (0.55f + 0.65f * glow) + grain;
        v = f32_clamp(v, 0.0f, 255.0f);
        px[c] = (u8)v;
      }

      px[3] = 255;
    }
  }
}

//
//
//

/**
 * @brief Upload the current track's cover when it changed.
 * @details The texture is created once and rewritten in place afterwards, so a
 * track change allocates no GPU image. A create that fails leaves `art.id` at
 * 0 and is retried on the next frame rather than latching a blank cover.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param track The playing catalogue id.
 */
static void player_art_sync(cheese_t *cheese, example_player_t *p, u32 track) {
  if (p->art_ready && p->art_track == track)
    return;

  u8 *pixels = arena_alloc(cheese->frame_arena, u8,
                           PLAYER_ART_SIZE * PLAYER_ART_SIZE * 4);
  if (!pixels)
    return;

  player_make_art(pixels, PLAYER_ART_SIZE, player_songs[track].seed);
  if (p->art.id == 0) {
    p->art = cheese_texture_upload(cheese, PLAYER_ART_SIZE, PLAYER_ART_SIZE,
                                   pixels, cheese_texture_filter_linear());
    if (p->art.id == 0)
      return;
  } else
    cheese_update_texture_region(cheese, p->art, 0, 0, PLAYER_ART_SIZE,
                                 PLAYER_ART_SIZE, pixels,
                                 PLAYER_ART_SIZE * PLAYER_ART_SIZE * 4);

  p->art_track = track;
  p->art_ready = true;
}

//
//
//

/**
 * @brief Format a duration as `m:ss`.
 *
 * @param seconds The duration in seconds.
 * @param out The destination buffer.
 * @param cap The buffer's capacity in bytes.
 */
static void player_time(f64 seconds, cstr *out, u32 cap) {
  if (seconds < 0.0)
    seconds = 0.0;

  u32 total = (u32)seconds;
  snprintf(out, cap, "%u:%02u", total / 60u, total % 60u);
}

//
//
//

/**
 * @brief Find a catalogue id's position in the queue.
 *
 * @param p The player state.
 * @param track The catalogue id.
 *
 * @return The queue index, or -1 when the id is not queued.
 */
static i32 player_queue_index(const example_player_t *p, u32 track) {
  for (u32 i = 0; i < p->queue_count; i++) {
    if (p->queue[i] == track)
      return (i32)i;
  }
  return -1;
}

//
//
//

/**
 * @brief Start a catalogue entry, which the track subscription turns into a
 * fresh position and a running transport.
 *
 * @param p The player state.
 * @param track The catalogue id to play.
 */
static void player_play(example_player_t *p, u32 track) {
  cheese_state_set_u32(p->track, track);
}

//
//
//

/**
 * @brief Step to the neighbouring queue entry, wrapping at both ends.
 *
 * @param p The player state.
 * @param delta -1 for the previous track, 1 for the next.
 */
static void player_step(example_player_t *p, i32 delta) {
  if (p->queue_count == 0)
    return;

  i32 at = player_queue_index(p, cheese_state_get_u32(p->track));
  if (at < 0)
    at = 0;

  i32 next = (at + delta) % (i32)p->queue_count;
  if (next < 0)
    next += (i32)p->queue_count;

  player_play(p, p->queue[next]);
}

//
//
//

/**
 * @brief Flip the transport latch.
 *
 * @param p The player state.
 */
static void player_toggle(example_player_t *p) {
  cheese_state_set_b32(p->playing, !cheese_state_get_b32(p->playing));
}

//
//
//

/**
 * @brief Stop playback and rewind to the start of the track.
 *
 * @param p The player state.
 */
static void player_stop(example_player_t *p) {
  cheese_state_set_b32(p->playing, false);
  cheese_state_set_f64(p->position, 0.0);
}

//
//
//

/**
 * @brief Restart playback whenever the playing track changes.
 * @details Reached through @ref cheese_state_dispatch, so a selection made by
 * the queue, the transport, a shortcut, or the end of a track all take the same
 * path.
 *
 * @param state The value that changed.
 * @param userdata The `example_player_t`.
 */
static void player_track_changed(cheese_state_t *state, void *userdata) {
  example_player_t *p = (example_player_t *)userdata;
  (void)state;

  cheese_state_set_f64(p->position, 0.0);
  cheese_state_set_b32(p->playing, true);
}

//
//
//

/**
 * @brief Apply the player's RTL text modifier to one style.
 * @details Sets the fallback face weight and right-to-left direction used by
 * every RTL variant in the player style table.
 *
 * @param cheese The frame's cheese context.
 * @param style The style to modify.
 */
static void player_style_rtl(cheese_t *cheese, cheese_style_t *style) {
  cheese_style_set_text_weight(cheese, style, PLAYER_RTL_WEIGHT);
  cheese_style_set_text_direction(cheese, style, CHEESE_TEXT_DIRECTION_RTL);
}

//
//
//

/**
 * @brief Build the player style table and register its classes.
 * @details Refreshed every frame because palette colors, prop-bag widget
 * styles, decoration, and RTL text props allocate from the current frame
 * arena.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state whose table is filled.
 * @param pal The active palette.
 */
static void player_styles_update(cheese_t *cheese, example_player_t *p,
                                 const cheese_theme_t *pal) {
  example_player_styles_t *styles = &p->styles;

  styles->page = (cheese_style_t){.bg_color = pal->background};
  styles->surface = (cheese_style_t){
      .bg_color = pal->surface,
      .corner_radius = cheese_style_radii_uniform(pal->radius_md),
  };

  cheese_style_set_shadow_color(cheese, &styles->surface, 0x55000000);
  cheese_style_set_shadow_blur(cheese, &styles->surface, 14.0f);
  cheese_style_set_shadow_spread(cheese, &styles->surface, 1.0f);
  cheese_style_set_shadow_offset(cheese, &styles->surface, 2.0f, 4.0f);
  styles->dialog = styles->surface;
  styles->dialog.corner_radius = cheese_style_radii_uniform(12.0f);
  cheese_style_set_shadow_color(cheese, &styles->dialog, 0x66000000);
  cheese_style_set_shadow_blur(cheese, &styles->dialog, 24.0f);
  cheese_style_set_shadow_spread(cheese, &styles->dialog, 2.0f);
  cheese_style_set_shadow_offset(cheese, &styles->dialog, 0.0f, 8.0f);
  styles->header = (cheese_style_t){0};
  styles->small = (cheese_style_t){.font_size = 13};
  styles->value = (cheese_style_t){.font_size = 15};
  styles->value_rtl = styles->value;
  player_style_rtl(cheese, &styles->value_rtl);
  styles->lyric = (cheese_style_t){.font_size = 20};
  styles->lyric_rtl = styles->lyric;
  player_style_rtl(cheese, &styles->lyric_rtl);
  styles->detail_title = (cheese_style_t){.font_size = 22};
  styles->detail_title_rtl = styles->detail_title;
  player_style_rtl(cheese, &styles->detail_title_rtl);
  styles->title = (cheese_style_t){.font_size = 24};
  styles->title_rtl = styles->title;
  player_style_rtl(cheese, &styles->title_rtl);
  styles->body = (cheese_style_t){.font_size = 16};
  styles->detail_body = (cheese_style_t){.font_size = 14};
  styles->detail_body_rtl = styles->detail_body;
  player_style_rtl(cheese, &styles->detail_body_rtl);
  styles->underline = (cheese_style_t){0};
  cheese_style_set_text_decoration(cheese, &styles->underline,
                                   CHEESE_TEXT_DECORATION_UNDERLINE);
  styles->progress = (cheese_style_t){0};
  cheese_progress_set_track_color(
      cheese, &styles->progress,
      cheese_color_lerp(pal->surface_variant, pal->on_surface, 0.14f));
  cheese_progress_set_fill_color(cheese, &styles->progress, pal->primary);
  cheese_progress_set_fill_gradient(cheese, &styles->progress,
                                    (cheese_gradient_t){
                                        .top_left = pal->primary,
                                        .top_right = pal->primary_container,
                                        .bottom_right = pal->primary_container,
                                        .bottom_left = pal->primary,
                                    });
  cheese_progress_set_track_opacity(cheese, &styles->progress, 0.8f);
  cheese_progress_set_fill_opacity(cheese, &styles->progress, 1.0f);
  styles->scrollbar = (cheese_style_t){0};
  cheese_scrollbar_set_thumb_color(cheese, &styles->scrollbar, pal->primary);
  cheese_scrollbar_set_track_color(
      cheese, &styles->scrollbar,
      cheese_color_lerp(pal->surface, pal->outline, 0.35f));
  cheese_scrollbar_set_thickness(cheese, &styles->scrollbar, 6.0f);
  cheese_scrollbar_set_thumb_opacity(cheese, &styles->scrollbar, 0.85f);
  cheese_scrollbar_set_track_opacity(cheese, &styles->scrollbar, 0.55f);
  cheese_scrollbar_set_min_thumb(cheese, &styles->scrollbar, 36.0f);
  cheese_scrollbar_set_line_step(cheese, &styles->scrollbar, 28.0f);
  styles->queue_current = (cheese_style_t){
      .bg_color =
          cheese_color_lerp(pal->surface, pal->primary_container, 0.55f),
      .corner_radius = cheese_style_radii_uniform(6.0f),
  };

  styles->queue_hover = (cheese_style_t){
      .bg_color = cheese_color_lerp(pal->surface, pal->on_surface, 0.06f),
      .corner_radius = cheese_style_radii_uniform(6.0f),
  };

  styles->tip = (cheese_style_t){
      .bg_color = pal->surface_variant,
      .text_color = pal->on_surface,
      .corner_radius = cheese_style_radii_uniform(pal->radius_sm),
  };

  cheese_tooltip_set_gap(cheese, &styles->tip, 8.0f);
  cheese_tooltip_set_pad(cheese, &styles->tip, 7.0f);
  cheese_style_set_shadow_color(cheese, &styles->tip, 0x55000000);
  cheese_style_set_shadow_blur(cheese, &styles->tip, 8.0f);
  cheese_style_set_shadow_spread(cheese, &styles->tip, 1.0f);
  cheese_style_set_shadow_offset(cheese, &styles->tip, 0.0f, 3.0f);
  styles->scrim = (cheese_style_t){
      .bg_color = cheese_color_rgba(0, 0, 0, 120),
  };

  styles->tabs = (cheese_style_t){0};
  cheese_tabs_set_indicator_height(cheese, &styles->tabs, 3.0f);
  cheese_tabs_set_indicator_color(cheese, &styles->tabs, pal->primary);
  cheese_tabs_set_indicator_radius(cheese, &styles->tabs, 1.5f);
  cheese_tabs_set_tab_min_width(cheese, &styles->tabs, 56.0f);
  cheese_tabs_set_background_opacity(cheese, &styles->tabs, 0.88f);
  cheese_style_class_register(cheese, "player-tabs", styles->tabs);

  styles->queue_list = (cheese_style_t){0};
  cheese_list_set_wheel_step(cheese, &styles->queue_list, PLAYER_ROW_H * 4.0f);
  cheese_style_class_register(cheese, "player-queue", styles->queue_list);

  styles->queue_head = (cheese_style_t){0};
  cheese_table_set_divider_inset(cheese, &styles->queue_head, 5.0f);
  cheese_table_set_divider_width(cheese, &styles->queue_head, 1.0f);
  cheese_table_set_divider_hot_width(cheese, &styles->queue_head, 2.0f);
  cheese_table_set_resize_grab(cheese, &styles->queue_head, 5.0f);
  cheese_table_set_min_width(cheese, &styles->queue_head, 52.0f);
  cheese_style_class_register(cheese, "player-queue-head", styles->queue_head);

  cheese_style_class_register(cheese, "player-tip", styles->tip);
  cheese_style_class_register(cheese, "player-scrim", styles->scrim);
}

//
//
//

/**
 * @brief Bind the player's global chords and apply the ones that fired.
 * @details Space toggles, the arrows step through the queue and S stops. The
 * bindings are frame-scoped, so they exist only while this app is drawn.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 */
static void player_shortcuts(cheese_t *cheese, example_player_t *p) {
  cheese_shortcut_bind(cheese, "player/toggle", CHEESE_KEY_SPACE, 0u);
  cheese_shortcut_bind(cheese, "player/next", CHEESE_KEY_RIGHT, 0u);
  cheese_shortcut_bind(cheese, "player/prev", CHEESE_KEY_LEFT, 0u);
  cheese_shortcut_bind(cheese, "player/stop", CHEESE_KEY_S, 0u);

  if (cheese_shortcut(cheese, "player/toggle"))
    player_toggle(p);
  if (cheese_shortcut(cheese, "player/next"))
    player_step(p, 1);
  if (cheese_shortcut(cheese, "player/prev"))
    player_step(p, -1);
  if (cheese_shortcut(cheese, "player/stop"))
    player_stop(p);
}

//
//
//

/**
 * @brief Draw one transport glyph.
 *
 * @param cheese The frame's cheese context.
 * @param icon The glyph to draw.
 * @param cx The glyph's horizontal centre.
 * @param cy The glyph's vertical centre.
 * @param size The glyph's extent in logical pixels.
 * @param color The glyph's colour.
 */
static void player_icon(cheese_t *cheese, player_icon_t icon, f32 cx, f32 cy,
                        f32 size, cheese_color_t color) {
  cheese_vertex_t v[3];
  f32 half = size * 0.5f;
  cheese_gradient_t solid = cheese_gradient_solid(color);

  switch (icon) {
  case PLAYER_ICON_PLAY:
    v[0] = (cheese_vertex_t){cx - half * 0.7f, cy - half, color};
    v[1] = (cheese_vertex_t){cx - half * 0.7f, cy + half, color};
    v[2] = (cheese_vertex_t){cx + half * 0.9f, cy, color};
    cheese_draw_triangles(cheese, v, 3);
    break;
  case PLAYER_ICON_PREV:
  case PLAYER_ICON_NEXT: {
    f32 dir = icon == PLAYER_ICON_PREV ? -1.0f : 1.0f;
    f32 base = cx - dir * half * 0.55f;
    f32 apex = cx + dir * half * 0.35f;
    v[0] = (cheese_vertex_t){base, cy - half, color};
    v[1] = (cheese_vertex_t){base, cy + half, color};
    v[2] = (cheese_vertex_t){apex, cy, color};
    cheese_draw_triangles(cheese, v, 3);
    cheese_corners_t bar = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 bar_w = half * 0.16f;
    cheese_draw_rect(cheese, bar, cx + dir * half * 0.62f - bar_w * 0.5f,
                     cy - half, bar_w, size, solid);
    break;
  }
  case PLAYER_ICON_PAUSE: {
    cheese_corners_t bar = {1.0f, 1.0f, 1.0f, 1.0f};
    cheese_draw_rect(cheese, bar, cx - half * 0.7f, cy - half, size * 0.24f,
                     size, solid);
    cheese_draw_rect(cheese, bar, cx + half * 0.46f, cy - half, size * 0.24f,
                     size, solid);
    break;
  }
  case PLAYER_ICON_STOP: {
    cheese_corners_t bar = {2.0f, 2.0f, 2.0f, 2.0f};
    cheese_draw_rect(cheese, bar, cx - half * 0.72f, cy - half * 0.72f,
                     size * 0.72f, size * 0.72f, solid);
    break;
  }
  }
}

//
//
//

/**
 * @brief Draw and hit-test one transport button.
 * @details The button is a plain widget scope with a circular fill, an eased
 * hover scale from the app's animation channels, and a tooltip. The caller
 * applies the returned activation.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param channel The animation channel name that carries the hover scale.
 * @param name The button's accessible name and tooltip.
 * @param x The button's left edge.
 * @param y The button's top edge.
 * @param size The button's edge length.
 * @param icon The glyph to draw.
 * @param primary True for the filled play/pause button.
 *
 * @return True when the button was activated this frame.
 */
static b32 player_transport_button(cheese_t *cheese, example_player_t *p,
                                   const cstr *channel, const cstr *name, f32 x,
                                   f32 y, f32 size, player_icon_t icon,
                                   b32 primary) {
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_widget_t scope = {0};
  cheese_widget_begin(cheese, (cheese_semantics_t){.name = name},
                      CHEESE_ROLE_BUTTON, x, y, size, size, &scope);

  u32 state = scope.state;
  b32 activated = cheese_widget_activated(cheese, &scope);
  if (activated)
    cheese_capture(cheese, scope.id);

  cheese_anim_f32_t *scale =
      cheese_anim_state_f32_init(&p->anims, channel, 1.0f, 18.0f);
  if (scale)
    cheese_anim_f32_to(scale, scope.hovered ? 1.09f : 1.0f);

  f32 s = scale ? scale->current : 1.0f;
  f32 cx = x + size * 0.5f;
  f32 cy = y + size * 0.5f;

  cheese_push_transform(
      cheese, cheese_transform_around(cheese_transform_scale(s, s), cx, cy));

  cheese_color_t fill = primary ? pal->primary : pal->surface_variant;
  cheese_color_t ink = primary ? pal->on_primary : pal->on_surface;
  if (scope.hovered)
    fill = cheese_color_lerp(fill, ink, primary ? 0.12f : 0.08f);
  if (state & CHEESE_STATE_PRESSED)
    fill = cheese_color_lerp(fill, ink, 0.20f);

  cheese_draw_arc(cheese, cx, cy, size * 0.5f, 0.0f, PLAYER_TWO_PI, 0.0f, fill);
  player_icon(cheese, icon, cx, cy, size * 0.34f, ink);

  cheese_pop_transform(cheese);

  cheese_widget_cursor(cheese, &scope, null, CHEESE_CURSOR_POINTER);
  cheese_widget_emit(cheese, (cheese_semantics_t){.name = name},
                     CHEESE_ROLE_BUTTON, name, null, 0, &scope);
  cheese_tooltip(cheese, "player-tip", &p->tip,
                 cheese_rect_from_f32(cheese_rect_f(x, y, size, size)), name,
                 p->font);

  return activated;
}

//
//
//

/**
 * @brief Draw the spinning vinyl and its cover, and open the detail on a click.
 * @details The disc, its grooves and its sheen lines are pushed through one
 * rotation transform; the cover sits on top, unrotated, inside a circular clip.
 * The click test inverse-maps the pointer through that same rotation.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param pal The active palette.
 * @param playing True while the transport is running.
 * @param cx The disc's horizontal centre.
 * @param cy The disc's vertical centre.
 * @param r The disc's radius.
 */
static void player_draw_disc(cheese_t *cheese, example_player_t *p,
                             const cheese_theme_t *pal, b32 playing, f32 cx,
                             f32 cy, f32 r) {
  if (playing) {
    p->disc_angle += cheese_delta_time(cheese) * 0.8f;
    while (p->disc_angle > PLAYER_TWO_PI)
      p->disc_angle -= PLAYER_TWO_PI;
  }

  cheese_color_t vinyl =
      cheese_color_lerp(pal->surface_variant, cheese_color_rgb(0, 0, 0), 0.72f);
  cheese_color_t sheen = cheese_color_lerp(vinyl, pal->on_surface, 0.12f);
  cheese_color_t groove = cheese_color_lerp(vinyl, pal->on_surface, 0.05f);

  cheese_transform_t spin =
      cheese_transform_around(cheese_transform_rotate(p->disc_angle), cx, cy);

  cheese_push_transform(cheese, spin);
  cheese_draw_arc(cheese, cx, cy, r, 0.0f, PLAYER_TWO_PI, 0.0f, vinyl);
  cheese_draw_arc(cheese, cx, cy, r - 3.0f, 0.0f, PLAYER_TWO_PI, 2.0f, sheen);
  for (u32 i = 1; i <= 3; i++)
    cheese_draw_arc(cheese, cx, cy, r * (0.40f + 0.16f * (f32)i), 0.0f,
                    PLAYER_TWO_PI, 1.0f, groove);
  for (u32 i = 0; i < 12; i++) {
    f32 angle = (f32)i * (PLAYER_TWO_PI / 12.0f);
    f32 ca = cosf(angle);
    f32 sa = sinf(angle);
    cheese_draw_line(cheese, cx + ca * r * 0.52f, cy + sa * r * 0.52f,
                     cx + ca * r * 0.94f, cy + sa * r * 0.94f, 2.0f, sheen);
  }
  cheese_pop_transform(cheese);

  f32 art = r * 0.62f;
  cheese_style_t cover = {.corner_radius =
                              cheese_style_radii_uniform(art * 0.5f)};
  cheese_push_style(cheese, cover);
  cheese_image(cheese, null,
               (cheese_semantics_t){.name = "cover", .role = CHEESE_ROLE_IMAGE},
               cx - art * 0.5f, cy - art * 0.5f, art, art, p->art,
               CHEESE_FIT_COVER, 0);
  cheese_pop_style(cheese);

  f32 mx = 0.0f;
  f32 my = 0.0f;
  f32 lx = 0.0f;
  f32 ly = 0.0f;
  cheese_mouse_local(cheese, &mx, &my);
  cheese_transform_point(cheese_transform_inverse(spin), mx, my, &lx, &ly);
  f32 dx = lx - cx;
  f32 dy = ly - cy;
  if (dx * dx + dy * dy <= r * r) {
    cheese_cursor_request(cheese, CHEESE_CURSOR_POINTER);
    if (cheese_mouse_pressed(cheese, CHEESE_MOUSE_LEFT))
      cheese_popup_open(cheese, &p->detail);
  }
}

//
//
//

/**
 * @brief Draw the seek bar and apply a drag to the position.
 * @details The bar is a progress widget; the knob, the minute ticks and the
 * capture live here, so a press anywhere on the bar jumps and a held drag
 * scrubs.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param pal The active palette.
 * @param x The bar's left edge.
 * @param y The bar's top edge.
 * @param w The bar's width.
 * @param duration The track's length in seconds.
 * @param pos The elapsed position in seconds.
 */
static void player_seek(cheese_t *cheese, example_player_t *p,
                        const cheese_theme_t *pal, f32 x, f32 y, f32 w,
                        f32 duration, f64 pos) {
  cheese_widget_t scope = {0};
  cheese_widget_begin(cheese, (cheese_semantics_t){.name = "Seek"},
                      CHEESE_ROLE_SLIDER, x, y - 7.0f, w, 22.0f, &scope);
  if (scope.pressed)
    cheese_capture(cheese, scope.id);

  if (scope.active && duration > 0.0f && w > 0.0f) {
    f32 mx = 0.0f;
    f32 my = 0.0f;
    cheese_mouse_local(cheese, &mx, &my);

    f32 t = f32_clamp((mx - x) / w, 0.0f, 1.0f);
    pos = (f64)t * (f64)duration;
    cheese_state_set_f64(p->position, pos);
  }

  cheese_widget_cursor(cheese, &scope, null, CHEESE_CURSOR_POINTER);

  f32 t = duration > 0.0f ? (f32)(pos / (f64)duration) : 0.0f;
  t = f32_clamp(t, 0.0f, 1.0f);
  f32 cy = y + 4.0f;

  u32 marks = (u32)(duration / 30.0f + 0.5f);
  for (u32 i = 1; i < marks; i++) {
    f32 tx = x + w * (f32)i / (f32)marks;
    tx = floorf(tx) + 0.5f;
    cheese_draw_line(cheese, tx, cy + 9.0f, tx, cy + 13.0f, 1.0f, pal->outline);
  }

  cheese_push_style(cheese, p->styles.progress);
  cheese_progress_bar(
      cheese, null,
      (cheese_semantics_t){.name = "Progress", .role = CHEESE_ROLE_NONE}, x,
      cy - 3.0f, w, 6.0f, cheese_val_f32(t));
  cheese_pop_style(cheese);

  f32 kx = x + w * t;
  cheese_draw_arc(cheese, kx, cy, 7.0f, 0.0f, PLAYER_TWO_PI, 0.0f,
                  pal->surface);
  cheese_draw_arc(cheese, kx, cy, 7.0f, 0.0f, PLAYER_TWO_PI, 2.0f,
                  pal->primary);
}

//
//
//

/**
 * @brief Draw the lyrics panel, underlining the line the position is inside.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param pal The active palette.
 * @param x The panel's left edge.
 * @param y The panel's top edge.
 * @param w The panel's width.
 * @param track The playing catalogue id.
 * @param pos The elapsed position in seconds.
 */
static void player_draw_lyrics(cheese_t *cheese, example_player_t *p,
                               const cheese_theme_t *pal, f32 x, f32 y, f32 w,
                               u32 track, f64 pos) {
  const player_song_t *song = &player_songs[track];
  if (!song->lyrics || song->lyric_count == 0) {
    string_slice empty = HTILS_STR_SLICE("No lyrics for this track.");
    cheese_draw_label(cheese, &p->styles.body, x, y, &empty, p->font,
                      pal->on_surface_variant);
    return;
  }

  f32 t = song->duration > 0.0f ? (f32)(pos / (f64)song->duration) : 0.0f;
  u32 current = (u32)(t * (f32)song->lyric_count);
  if (current >= song->lyric_count)
    current = song->lyric_count - 1;

  const cheese_style_t *lyric =
      song->rtl ? &p->styles.lyric_rtl : &p->styles.lyric;
  f32 line_h = cheese_text_line_height(cheese, lyric, p->font);
  f32 step = line_h + 14.0f;

  for (u32 i = 0; i < song->lyric_count; i++) {
    string_slice line = HTILS_STR_SLICE(song->lyrics[i]);
    b32 now = i == current;
    f32 top = y + (f32)i * step;

    cheese_text_geometry_t geometry =
        cheese_draw_text_box(cheese, lyric, x, top, w, line_h, &line, p->font,
                             now ? pal->primary : pal->on_surface_variant,
                             CHEESE_ALIGN_START, CHEESE_ALIGN_START);
    if (now)
      cheese_draw_text_decoration(cheese, &p->styles.underline, geometry.x,
                                  geometry.baseline, geometry.width,
                                  geometry.line_height, pal->primary);
  }
}

//
//
//

/**
 * @brief Draw the metadata panel for the playing track.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param pal The active palette.
 * @param x The panel's left edge.
 * @param y The panel's top edge.
 * @param w The panel's width.
 * @param track The playing catalogue id.
 */
static void player_draw_info(cheese_t *cheese, example_player_t *p,
                             const cheese_theme_t *pal, f32 x, f32 y, f32 w,
                             u32 track) {
  const player_song_t *song = &player_songs[track];
  cstr duration[16];
  player_time((f64)song->duration, duration, sizeof duration);

  const cstr *labels[] = {"Title",  "Artist", "Album", "Duration",
                          "Format", "Source", "Plays", "Added"};
  const cstr *values[] = {song->title,
                          song->artist,
                          song->album,
                          duration,
                          "FLAC 24-bit / 96 kHz",
                          "Local library",
                          "128",
                          "2026-11-02"};

  f32 row_h = 34.0f;

  for (u32 i = 0; i < 8; i++) {
    f32 ry = y + (f32)i * row_h;
    if (i > 0)
      cheese_draw_line(cheese, x, ry, x + w, ry, 1.0f,
                       cheese_color_lerp(pal->surface, pal->outline, 0.5f));

    string_slice label_view = HTILS_STR_SLICE(labels[i]);
    string_slice value_view = HTILS_STR_SLICE(values[i]);
    cheese_draw_text_box(cheese, &p->styles.small, x, ry, w, row_h, &label_view,
                         p->font, pal->on_surface_variant, CHEESE_ALIGN_START,
                         CHEESE_ALIGN_CENTER);

    cheese_draw_text_box(cheese, &p->styles.value, x + 132.0f, ry, w - 132.0f,
                         row_h, &value_view, p->font, pal->on_surface,
                         CHEESE_ALIGN_START, CHEESE_ALIGN_CENTER);
  }
}

//
//
//

/**
 * @brief Draw the now-playing detail panel over the dimmed window.
 * @details Opened by clicking the vinyl. Closes on its button, Escape or a
 * click outside the panel.
 *
 * @param cheese The frame's cheese context.
 * @param userdata The `example_player_t`.
 */
static void player_detail_draw(cheese_t *cheese, void *userdata) {
  example_player_t *p = (example_player_t *)userdata;
  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_rect_t panel = cheese_modal_rect(cheese);
  f32 px = (f32)panel.x;
  f32 py = (f32)panel.y;
  f32 pw = (f32)panel.w;
  f32 ph = (f32)panel.h;

  u32 track = cheese_state_get_u32(p->track);
  if (track >= PLAYER_SONG_COUNT)
    track = 0;
  const player_song_t *song = &player_songs[track];

  cheese_draw_bg(cheese, &p->styles.dialog, px, py, pw, ph,
                 p->styles.dialog.bg_color, 0, 1.0f);

  f32 art = 148.0f;
  f32 ax = px + 20.0f;
  f32 ay = py + 20.0f;
  cheese_style_t cover = {.corner_radius = cheese_style_radii_uniform(8.0f)};
  cheese_push_style(cheese, cover);
  cheese_image(
      cheese, null,
      (cheese_semantics_t){.name = "detail cover", .role = CHEESE_ROLE_IMAGE},
      ax, ay, art, art, p->art, CHEESE_FIT_COVER, 0);
  cheese_pop_style(cheese);

  f32 tx = ax + art + 20.0f;
  f32 tw = px + pw - 20.0f - tx;

  const cheese_style_t *title =
      song->rtl ? &p->styles.detail_title_rtl : &p->styles.detail_title;

  f32 title_h = cheese_text_line_height(cheese, title, p->font);
  string_slice title_text = HTILS_STR_SLICE(song->title);
  cheese_push_clip(cheese, tx, ay, tw, title_h + 6.0f);
  cheese_draw_text_box(cheese, title, tx, ay, tw, title_h, &title_text, p->font,
                       pal->on_surface, CHEESE_ALIGN_START, CHEESE_ALIGN_START);
  cheese_pop_clip(cheese);

  const cheese_style_t *body =
      song->rtl ? &p->styles.detail_body_rtl : &p->styles.detail_body;

  f32 body_h = cheese_text_line_height(cheese, body, p->font);
  cstr line[96];
  cstr length[16];

  snprintf(line, sizeof line, "%s - %s", song->artist, song->album);
  string_slice line_text = HTILS_STR_SLICE(line);

  cheese_push_clip(cheese, tx, ay + title_h + 4.0f, tw, body_h * 2.0f + 4.0f);
  cheese_draw_text_box(cheese, body, tx, ay + title_h + 4.0f, tw, body_h,
                       &line_text, p->font, pal->on_surface_variant,
                       CHEESE_ALIGN_START, CHEESE_ALIGN_START);

  player_time((f64)song->duration, length, sizeof length);
  string_slice length_text = HTILS_STR_SLICE(length);

  cheese_draw_text_box(cheese, body, tx, ay + title_h + 4.0f + body_h, tw,
                       body_h, &length_text, p->font, pal->on_surface_variant,
                       CHEESE_ALIGN_START, CHEESE_ALIGN_START);
  cheese_pop_clip(cheese);

  const f32 bw = 96.0f;
  const f32 bh = 34.0f;
  f32 by = py + ph - 20.0f - bh;
  cheese_push_style(cheese, p->styles.value);
  b32 close =
      cheese_button(cheese, null, (cheese_semantics_t){.name = "close detail"},
                    px + pw - 20.0f - bw, by, bw, bh, cheese_val_str("Close"),
                    p->font, 0, 0, pal->on_primary);
  cheese_pop_style(cheese);

  if (close)
    cheese_popup_dismiss(cheese, &p->detail);
  else
    cheese_popup_dismissed(cheese, &p->detail,
                           cheese_rect_from_f32(cheese_rect_f(px, py, pw, ph)));
}

//
//
//

/**
 * @brief Draw one queue row: its position, title and length.
 * @details The row is also where the drag-to-reorder pattern is armed; the
 * source row skips its fill so the ghost gap reads as the row's absence.
 *
 * @param cheese The frame's cheese context.
 * @param row The list row context.
 * @param userdata The `example_player_t`.
 */
static void player_queue_row(cheese_t *cheese, cheese_list_row_t *row,
                             void *userdata) {
  example_player_t *p = (example_player_t *)userdata;
  i32 index = row->index;
  if (index < 0 || (u32)index >= p->queue_count)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  u32 track = p->queue[index];
  b32 current = cheese_state_bind_u32(p->track) == track;
  b32 hovered = row->widget->hovered;
  cheese_rect_t rect = row->rect;
  row->name = player_songs[track].title;
  f32 x = (f32)rect.x;
  f32 y = (f32)rect.y;
  f32 w = (f32)rect.w;
  f32 h = (f32)rect.h;

  cheese_drag_reorder_row(cheese, &p->reorder, index, (i32)p->queue_count, x, y,
                          w, h);

  if (!(p->reorder.dragging && p->reorder.source == index)) {
    if (current || hovered) {
      const cheese_style_t *skin =
          current ? &p->styles.queue_current : &p->styles.queue_hover;
      cheese_corners_t round = cheese_style_get_corner_radii(skin);
      cheese_draw_rect_solid(cheese, round, x + 4.0f, y + 2.0f, w - 8.0f,
                             h - 4.0f, skin->bg_color);
      if (current)
        cheese_draw_rect_solid(cheese, round, x + 4.0f, y + 2.0f, 3.0f,
                               h - 4.0f, pal->primary);
    }
  }

  cstr number[8];
  snprintf(number, sizeof number, "%02d", index + 1);
  string_slice number_view = HTILS_STR_SLICE(number);
  cheese_table_cell(cheese, &p->styles.small, p->queue_col_x, 3, 0, x, y, h,
                    &number_view, p->font,
                    current ? pal->primary : pal->on_surface_variant,
                    CHEESE_ALIGN_START, CHEESE_ALIGN_CENTER);

  const cheese_style_t *title_style =
      player_songs[track].rtl ? &p->styles.value_rtl : &p->styles.value;

  string_slice row_title = HTILS_STR_SLICE(player_songs[track].title);
  cheese_table_cell(
      cheese, title_style, p->queue_col_x, 3, 1, x, y, h, &row_title, p->font,
      current ? pal->on_surface : pal->on_surface_variant,
      player_songs[track].rtl ? CHEESE_ALIGN_END : CHEESE_ALIGN_START,
      CHEESE_ALIGN_CENTER);

  cstr length[16];
  player_time((f64)player_songs[track].duration, length, sizeof length);
  string_slice length_view = HTILS_STR_SLICE(length);
  cheese_table_cell(cheese, &p->styles.small, p->queue_col_x, 3, 2, x, y, h,
                    &length_view, p->font, pal->on_surface_variant,
                    CHEESE_ALIGN_START, CHEESE_ALIGN_CENTER);
}

//
//
//

/**
 * @brief Fit the queue's column widths to its content and the list width.
 * @details The first call measures each column from its content and from its
 * header label, then hands the leftover width to the length column so the
 * table fills the list. Later calls only follow a change of @p list_w, which
 * widens or narrows the length column by the same amount, so a width the user
 * dragged survives a window resize.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param list_w The width the rows are drawn into.
 */
static void player_queue_sizes(cheese_t *cheese, example_player_t *p,
                               f32 list_w) {
  if (p->queue_widths[0] > 0.0f) {
    if (list_w != p->queue_fit_w) {
      p->queue_widths[1] += list_w - p->queue_fit_w;
      p->queue_fit_w = list_w;
    }

    return;
  }

  string_slice zeroes = HTILS_STR_SLICE("00");
  string_slice clock = HTILS_STR_SLICE("00:00");
  f32 number_w =
      cheese_text_measure(cheese, &p->styles.small, p->font, &zeroes);
  f32 length_w = cheese_text_measure(cheese, &p->styles.small, p->font, &clock);
  f32 title_w = 0.0f;
  cstr time[16];

  for (u32 i = 0; i < p->queue_count; i++) {
    const cstr *name = player_songs[p->queue[i]].title;
    string_slice name_view = HTILS_STR_SLICE(name);
    f32 w = cheese_text_measure(cheese, &p->styles.value, p->font, &name_view);
    if (w > title_w)
      title_w = w;

    player_time((f64)player_songs[p->queue[i]].duration, time, sizeof time);
    string_slice time_view = HTILS_STR_SLICE(time);
    w = cheese_text_measure(cheese, &p->styles.small, p->font, &time_view);
    if (w > length_w)
      length_w = w;
  }

  string_slice hash = HTILS_STR_SLICE("#");
  string_slice title_head = HTILS_STR_SLICE("Title");
  string_slice length_head = HTILS_STR_SLICE("Length");
  f32 w = cheese_text_measure(cheese, &p->styles.header, p->font, &hash);
  if (w > number_w)
    number_w = w;

  w = cheese_text_measure(cheese, &p->styles.header, p->font, &title_head);
  if (w > title_w)
    title_w = w;

  w = cheese_text_measure(cheese, &p->styles.header, p->font, &length_head);
  if (w > length_w)
    length_w = w;

  p->queue_widths[0] = number_w + PLAYER_CELL_PAD * 2.0f;
  p->queue_widths[1] = title_w + PLAYER_CELL_PAD * 2.0f;
  p->queue_widths[2] = length_w + PLAYER_CELL_PAD * 2.0f;
  f32 slack = list_w - p->queue_widths[0] - p->queue_widths[2];
  if (slack > p->queue_widths[1])
    p->queue_widths[1] = slack;
  p->queue_fit_w = list_w;
}

//
//
//

/**
 * @brief Draw the queue panel: rows, drag-to-reorder and the scrollbar.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 * @param pal The active palette.
 * @param x The panel's left edge.
 * @param y The panel's top edge.
 * @param w The panel's width.
 * @param h The panel's height.
 */
static void player_draw_queue(cheese_t *cheese, example_player_t *p,
                              const cheese_theme_t *pal, f32 x, f32 y, f32 w,
                              f32 h) {
  f32 content = (f32)p->queue_count * PLAYER_ROW_H;
  f32 max_scroll = htils_max(0.0f, content - h);

  if (cheese_state_bind_f32(p->queue_scroll) > max_scroll)
    cheese_state_set_f32(p->queue_scroll, max_scroll);

  b32 overflowing = content > h + 0.5f;
  f32 list_w = overflowing ? w - 12.0f : w;

  static const cheese_table_col_t cols[3] = {
      {.label = "#"},
      {.label = "Title"},
      {.label = "Length"},
  };

  player_queue_sizes(cheese, p, list_w);

  f32 head_h =
      cheese_table_header_height(cheese, "player-queue-head", cols, 3, p->font);
  p->queue_col_x[0] = 0.0f;
  p->queue_col_x[1] = p->queue_widths[0];
  p->queue_col_x[2] = p->queue_col_x[1] + p->queue_widths[1];
  p->queue_col_x[3] = p->queue_col_x[2] + p->queue_widths[2];

  cheese_table_header(cheese, "player-queue-head", &p->queue_header, x, y,
                      list_w, head_h, p->queue_col_x, 3, cols, p->queue_widths,
                      p->font);
  f32 rows_h = htils_max(0.0f, h - head_h);

  i32 clicked = cheese_list(
      cheese, "player-queue", (cheese_semantics_t){.name = "Queue"}, x,
      y + head_h, list_w, rows_h, cheese_val_state(p->queue_scroll),
      p->queue_count, PLAYER_ROW_H, player_queue_row, p);
  if (clicked >= 0 && (u32)clicked < p->queue_count)
    player_play(p, p->queue[clicked]);

  if (cheese_drag_reorder_frame(cheese, &p->reorder, 8.0f)) {
    u32 from = (u32)p->reorder.move_from;
    u32 to = (u32)p->reorder.move_to;
    if (from < p->queue_count && to < p->queue_count && from != to) {
      u32 moved = p->queue[from];
      if (from < to)
        memmove(&p->queue[from], &p->queue[from + 1],
                (to - from) * sizeof(u32));
      else
        memmove(&p->queue[to + 1], &p->queue[to], (from - to) * sizeof(u32));
      p->queue[to] = moved;
    }
  }

  if (p->reorder.dragging) {
    cheese_corners_t round = {6.0f, 6.0f, 6.0f, 6.0f};
    cheese_draw_rect_solid(cheese, round, p->reorder.gap_x, p->reorder.gap_y,
                           p->reorder.gap_w, 3.0f, pal->primary);
  }

  if (overflowing) {
    cheese_push_style(cheese, p->styles.scrollbar);
    cheese_scrollbar(cheese, null, (cheese_semantics_t){.name = "Queue bar"},
                     x + w - 6.0f, y, 6.0f, h,
                     cheese_val_state(p->queue_scroll), h, content,
                     CHEESE_SCROLLBAR_VERTICAL);
    cheese_pop_style(cheese);
  }
}

//
//
//

void player_init(example_player_t *p, arena_t *persistent,
                 cheese_state_store_t *store, cheese_font_t *font) {
  p->store = store;
  p->font = font;
  p->track = cheese_state_u32(store, "player/track", 0);
  p->position = cheese_state_f64(store, "player/position", 0.0);
  p->playing = cheese_state_b32(store, "player/playing", false);
  p->queue_scroll = cheese_state_f32(store, "player/queue/scroll", 0.0f);
  p->tab = cheese_state_i32(store, "player/tab", 0);

  cheese_anim_state_init(&p->anims, persistent);
  cheese_anim_marquee_init(&p->marquee, 34.0f, 48.0f);

  p->queue_count = PLAYER_SONG_COUNT;
  for (u32 i = 0; i < p->queue_count; i++)
    p->queue[i] = i;

  p->sub_track = cheese_state_subscribe(p->track, player_track_changed, p);
}

void player_tick(example_player_t *p, f32 dt) {
  u32 track = cheese_state_get_u32(p->track);
  if (track >= PLAYER_SONG_COUNT)
    track = 0;

  if (cheese_state_get_b32(p->playing)) {
    f64 pos = cheese_state_get_f64(p->position) + (f64)dt;

    if (pos >= (f64)player_songs[track].duration) {
      player_step(p, 1);
      cheese_state_set_f64(p->position, 0.0);
    } else
      cheese_state_set_f64(p->position, pos);
  }
}

void player_draw(cheese_t *cheese, example_player_t *p) {
  cheese_anim_state_begin(&p->anims);
  cheese_anim_state_tick(cheese, &p->anims, cheese_delta_time(cheese));
  if (!cheese_theme_palette(cheese)) {
    cheese_theme_t dark = cheese_theme_dark();
    cheese_theme_apply(cheese, &dark);
  }

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  f32 win_w = cheese_window_width(cheese);
  f32 win_h = cheese_window_height(cheese);

  u32 track = cheese_state_bind_u32(p->track);
  if (track >= PLAYER_SONG_COUNT)
    track = 0;

  f64 pos = cheese_state_bind_f64(p->position);
  b32 playing = cheese_state_bind_b32(p->playing);
  i32 tab = cheese_state_bind_i32(p->tab);

  if (playing)
    cheese_request_frame(cheese);

  player_styles_update(cheese, p, pal);
  player_shortcuts(cheese, p);

  cheese_draw_bg(cheese, &p->styles.page, 0.0f, 0.0f, win_w, win_h,
                 pal->background, 0, 1.0f);

  player_art_sync(cheese, p, track);

  const player_song_t *song = &player_songs[track];
  f32 left_x = PLAYER_MARGIN;
  f32 disc_cx = left_x + PLAYER_COLUMN_W * 0.5f;
  f32 disc_cy = 56.0f + PLAYER_DISC_R;
  player_draw_disc(cheese, p, pal, playing, disc_cx, disc_cy, PLAYER_DISC_R);

  f32 title_base = disc_cy + PLAYER_DISC_R + 46.0f;
  const cheese_style_t *title_style =
      song->rtl ? &p->styles.title_rtl : &p->styles.title;

  string_slice title = HTILS_STR_SLICE(song->title);
  f32 title_w = cheese_text_measure(cheese, title_style, p->font, &title);
  f32 title_h = cheese_text_line_height(cheese, title_style, p->font);
  cheese_push_style(cheese, *title_style);
  cheese_push_clip(cheese, left_x, title_base - title_h, PLAYER_COLUMN_W,
                   title_h + 6.0f);
  if (song->rtl) {
    cheese_draw_text_box(
        cheese, title_style, left_x,
        title_base - cheese_text_baseline_offset(cheese, title_style, p->font),
        PLAYER_COLUMN_W, title_h, &title, p->font, pal->on_surface,
        CHEESE_ALIGN_START, CHEESE_ALIGN_START);
  } else {
    if (p->marquee_track != track) {
      cheese_anim_marquee_init(&p->marquee, 34.0f, 48.0f);
      p->marquee_track = track;
    }

    cheese_anim_marquee_tick(cheese, &p->marquee, title_w, PLAYER_COLUMN_W);
    cheese_anim_marquee_draw(cheese, &p->marquee, left_x, title_base, &title,
                             p->font, pal->on_surface, title_w);
  }

  cheese_pop_clip(cheese);
  cheese_pop_style(cheese);

  const cheese_style_t *meta =
      song->rtl ? &p->styles.value_rtl : &p->styles.value;

  f32 meta_h = cheese_text_line_height(cheese, meta, p->font);
  cstr subtitle[128];
  snprintf(subtitle, sizeof subtitle, "%s - %s", song->artist, song->album);

  string_slice subtitle_text = HTILS_STR_SLICE(subtitle);
  cheese_push_clip(cheese, left_x, title_base + 6.0f, PLAYER_COLUMN_W, meta_h);
  cheese_draw_text_box(cheese, meta, left_x, title_base + 6.0f, PLAYER_COLUMN_W,
                       meta_h, &subtitle_text, p->font, pal->on_surface_variant,
                       CHEESE_ALIGN_START, CHEESE_ALIGN_START);
  cheese_pop_clip(cheese);

  f32 seek_y = title_base + 44.0f;
  player_seek(cheese, p, pal, left_x, seek_y, PLAYER_COLUMN_W, song->duration,
              pos);

  f32 clock_h = cheese_text_line_height(cheese, &p->styles.small, p->font);
  cstr elapsed[16];
  cstr total[16];

  player_time(pos, elapsed, sizeof elapsed);
  player_time((f64)song->duration, total, sizeof total);

  string_slice elapsed_view = HTILS_STR_SLICE(elapsed);
  string_slice total_view = HTILS_STR_SLICE(total);
  cheese_draw_text_box(cheese, &p->styles.small, left_x, seek_y + 20.0f,
                       PLAYER_COLUMN_W, clock_h, &elapsed_view, p->font,
                       pal->on_surface_variant, CHEESE_ALIGN_START,
                       CHEESE_ALIGN_START);

  cheese_draw_text_box(cheese, &p->styles.small, left_x, seek_y + 20.0f,
                       PLAYER_COLUMN_W, clock_h, &total_view, p->font,
                       pal->on_surface_variant, CHEESE_ALIGN_END,
                       CHEESE_ALIGN_START);

  f32 transport_x =
      left_x + (PLAYER_COLUMN_W - (PLAYER_TRANSPORT * 4.0f + 42.0f)) * 0.5f;
  f32 transport_y = seek_y + 54.0f;
  f32 step = PLAYER_TRANSPORT + 14.0f;
  if (player_transport_button(cheese, p, "transport/prev", "Previous",
                              transport_x, transport_y, PLAYER_TRANSPORT,
                              PLAYER_ICON_PREV, false))
    player_step(p, -1);

  if (player_transport_button(
          cheese, p, "transport/toggle", playing ? "Pause" : "Play",
          transport_x + step, transport_y, PLAYER_TRANSPORT,
          playing ? PLAYER_ICON_PAUSE : PLAYER_ICON_PLAY, true))
    player_toggle(p);

  if (player_transport_button(cheese, p, "transport/stop", "Stop",
                              transport_x + step * 2.0f, transport_y,
                              PLAYER_TRANSPORT, PLAYER_ICON_STOP, false))
    player_stop(p);

  if (player_transport_button(cheese, p, "transport/next", "Next",
                              transport_x + step * 3.0f, transport_y,
                              PLAYER_TRANSPORT, PLAYER_ICON_NEXT, false))
    player_step(p, 1);

  f32 right_x = left_x + PLAYER_COLUMN_W + PLAYER_COLUMN_GAP;
  f32 right_w = htils_max(220.0f, win_w - right_x - PLAYER_MARGIN);

  f32 panel_y = 56.0f + 52.0f;
  f32 panel_h = htils_max(120.0f, win_h - panel_y - PLAYER_MARGIN);

  static const cstr *const tab_labels[] = {"Queue", "Lyrics", "Info"};
  i32 selected = cheese_tab_bar(
      cheese, "player-tabs", (cheese_semantics_t){.name = "Player panels"},
      right_x, 56.0f, right_w, 40.0f, cheese_val_state(p->tab), tab_labels, 3,
      p->font);
  if (selected != tab)
    cheese_state_set_i32(p->tab, selected);
  tab = selected;
  cheese_draw_bg(cheese, &p->styles.surface, right_x, panel_y, right_w, panel_h,
                 p->styles.surface.bg_color, 0, 1.0f);

  f32 pad = 12.0f;
  if (tab == 0)
    player_draw_queue(cheese, p, pal, right_x + pad, panel_y + pad,
                      right_w - pad * 2.0f, panel_h - pad * 2.0f);
  else if (tab == 1)
    player_draw_lyrics(cheese, p, pal, right_x + pad * 2.0f,
                       panel_y + pad * 2.0f, right_w - pad * 4.0f, track, pos);
  else
    player_draw_info(cheese, p, pal, right_x + pad * 2.0f, panel_y + pad,
                     right_w - pad * 4.0f, track);

  if (p->detail.open) {
    f32 pw = 420.0f;
    f32 ph = 320.0f;
    f32 px = (win_w - pw) * 0.5f;
    f32 py = (win_h - ph) * 0.5f;
    cheese_overlay_modal(cheese, "player-scrim", px, py, pw, ph,
                         player_detail_draw, p);
  }
}

void *player_app_init(cheese_state_store_t *store, arena_t *persistent,
                      cheese_font_t *font) {
  example_player_t *p = arena_alloc_zeroed(persistent, example_player_t, 1);
  if (!p)
    return null;

  cheese_font_add_fallback(
      font,
      string_from_cstr(persistent, "/run/current-system/sw/share/X11/fonts/"
                                   "DejaVuSans.ttf"));
  cheese_font_add_face(
      font,
      string_from_cstr(persistent, "/run/current-system/sw/share/X11/fonts/"
                                   "DejaVuSans.ttf"),
      PLAYER_RTL_WEIGHT, false);

  player_init(p, persistent, store, font);
  return p;
}

void player_app_tick(void *state, f32 dt) {
  if (state)
    player_tick((example_player_t *)state, dt);
}

void player_app_draw(cheese_t *cheese, void *state) {
  if (state)
    player_draw(cheese, (example_player_t *)state);
}

void player_app_destroy(cheese_t *cheese, void *state) {
  example_player_t *p = (example_player_t *)state;
  if (!p)
    return;

  cheese_state_unsubscribe(p->track, p->sub_track);
  if (p->art.id != 0)
    cheese_texture_destroy(cheese, p->art);
}
