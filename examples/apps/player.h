#ifndef EXAMPLES_APPS_PLAYER_H
#define EXAMPLES_APPS_PLAYER_H

/***********************************/

#include <cheese.h>

#include "../animations.h"

/***********************************/

/** @brief How many catalogue ids the queue can hold at once. */
#define PLAYER_TRACK_MAX 16

//
//
//

/** @brief Named styles for the player app, refreshed once per frame. */
typedef struct {
  cheese_style_t page;             /**< Window background. */
  cheese_style_t surface;          /**< Right-hand panel surface. */
  cheese_style_t dialog;           /**< Now-playing detail panel surface. */
  cheese_style_t header;           /**< Queue header measurement style. */
  cheese_style_t small;            /**< 13 px metadata text. */
  cheese_style_t value;            /**< 15 px values and controls. */
  cheese_style_t value_rtl;        /**< 15 px value in RTL reading order. */
  cheese_style_t lyric;            /**< 20 px lyric line. */
  cheese_style_t lyric_rtl;        /**< 20 px lyric line in RTL order. */
  cheese_style_t detail_title;     /**< 22 px detail title. */
  cheese_style_t detail_title_rtl; /**< 22 px detail title in RTL order. */
  cheese_style_t title;            /**< 24 px main title. */
  cheese_style_t title_rtl;        /**< 24 px main title in RTL order. */
  cheese_style_t body;             /**< 16 px lyrics placeholder. */
  cheese_style_t detail_body;      /**< 14 px detail body. */
  cheese_style_t detail_body_rtl;  /**< 14 px detail body in RTL order. */
  cheese_style_t underline; /**< Underline decoration for the current lyric. */
  cheese_style_t progress;  /**< Seek bar skin. */
  cheese_style_t scrollbar; /**< Queue scrollbar skin. */
  cheese_style_t queue_current; /**< Playing queue row fill. */
  cheese_style_t queue_hover;   /**< Hovered queue row fill. */
  cheese_style_t tip;           /**< Tooltip surface class. */
  cheese_style_t scrim;         /**< Detail modal scrim class. */
  cheese_style_t tabs;          /**< Tab bar class. */
  cheese_style_t queue_list;    /**< Queue list class. */
  cheese_style_t queue_head;    /**< Queue header divider class. */
} example_player_styles_t;

//
//
//

/**
 * @brief Caller-owned state of the player example app.
 * @details Playback is simulated: the position advances while `playing` is set
 * and a track ends when it reaches its catalogue duration. There is no audio
 * device, no decoder, and no file access, so the app exercises the UI half of a
 * media player: selection, transport, seeking, queue reordering, and the
 * now-playing detail.
 *
 * The playing track is a catalogue id held in `player/track`, while the queue
 * is a mutable array of those ids, so reordering the queue never changes which
 * song plays.
 */
typedef struct {
  cheese_state_store_t *store;   /**< The frame's value store. */
  cheese_font_t *font;           /**< The window font. */
  cheese_state_t *track;         /**< `player/track`, the catalogue id. */
  cheese_state_t *position;      /**< `player/position`, seconds elapsed. */
  cheese_state_t *playing;       /**< `player/playing`, the transport latch. */
  cheese_state_t *queue_scroll;  /**< `player/queue/scroll`, queue offset. */
  cheese_state_t *tab;           /**< `player/tab`, the selected panel. */
  cheese_anim_state_t anims;     /**< Transport hover channels. */
  cheese_anim_marquee_t marquee; /**< The now-playing title scroller. */
  cheese_texture_t art;          /**< The current track's cover. */
  u32 art_track;                 /**< The catalogue id the cover belongs to. */
  b32 art_ready;                 /**< A cover has been uploaded. */
  f32 disc_angle;                /**< The vinyl's rotation, radians. */
  u32 marquee_track;             /**< The track the marquee was reset for. */
  u32 queue[PLAYER_TRACK_MAX];   /**< Catalogue ids, in play order. */
  u32 queue_count;               /**< Number of ids in the queue. */
  cheese_drag_reorder_t reorder; /**< The queue's drag-to-reorder state. */
  cheese_table_t queue_header;   /**< The playlist header's press state. */
  f32 queue_col_x[4];            /**< Playlist column offsets, 0 .. width. */
  f32 queue_widths[3];           /**< Playlist widths the header drag edits. */
  f32 queue_fit_w;       /**< Playlist width the columns were fitted to. */
  cheese_tooltip_t tip;  /**< The transport tooltip. */
  cheese_popup_t detail; /**< The now-playing detail popup. */
  u64 sub_track;         /**< The `player/track` subscription. */
  example_player_styles_t styles; /**< App-local style table. */
} example_player_t;

//
//
//

/**
 * @brief Initialise the player's state, catalogue queue and value store
 * bindings.
 * @details Creates the bound values, fills the queue with the whole catalogue
 * and subscribes to `player/track` so selecting a song restarts the position
 * and starts playback.
 *
 * @param p The state to initialise.
 * @param persistent The app's persistent arena, which owns the animation
 * channels.
 * @param store The frame's value store.
 * @param font The window font.
 */
void player_init(example_player_t *p, arena_t *persistent,
                 cheese_state_store_t *store, cheese_font_t *font);

//
//
//

/**
 * @brief Advance the simulated playback by one frame.
 * @details Moves the position by @p dt while playing, advances to the next
 * queue entry at the end of a track. The host dispatches the store's
 * subscriptions before ticking, so a track change is observed on the next tick.
 *
 * @param p The player state.
 * @param dt The frame's delta time in seconds.
 */
void player_tick(example_player_t *p, f32 dt);

//
//
//

/**
 * @brief Draw one frame of the player.
 * @details The left column carries the spinning vinyl, cover, title, seek bar
 * and transport; the right column switches between the queue, the lyrics, and
 * the track's metadata. Clicking the vinyl opens the now-playing detail.
 *
 * @param cheese The frame's cheese context.
 * @param p The player state.
 */
void player_draw(cheese_t *cheese, example_player_t *p);

//
//
//

/**
 * @brief Create the player app's state for the example harness.
 *
 * @param store The frame's value store.
 * @param persistent The app's persistent arena.
 * @param font The window font.
 *
 * @return The new state, or null when the arena is exhausted.
 */
void *player_app_init(cheese_state_store_t *store, arena_t *persistent,
                      cheese_font_t *font);

//
//
//

/**
 * @brief Advance the player app by one frame.
 *
 * @param state The `example_player_t` returned by @ref player_app_init.
 * @param dt The frame's delta time in seconds.
 */
void player_app_tick(void *state, f32 dt);

//
//
//

/**
 * @brief Draw the player app's frame.
 *
 * @param cheese The frame's cheese context.
 * @param state The `example_player_t` returned by @ref player_app_init.
 */
void player_app_draw(cheese_t *cheese, void *state);

//
//
//

/**
 * @brief Release the player's cover texture.
 *
 * @param cheese The frame's cheese context.
 * @param state The `example_player_t` returned by @ref player_app_init.
 */
void player_app_destroy(cheese_t *cheese, void *state);

#endif // !EXAMPLES_APPS_PLAYER_H
