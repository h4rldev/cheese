/***********************************/

#include <assert.h>
#include <stdio.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/semantics.h>
#include <cheese/core/shortcut.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

/***********************************/

/**
 * @brief Start one frame carrying a single key event.
 * @details A shortcut lives for one frame and is queried in that frame, so
 * every assertion pairs a frame with the key event it reacts to.
 *
 * @param cheese The cheese context.
 * @param frame The frame arena.
 * @param key The frame's key, or @ref CHEESE_KEY_UNKNOWN for no event.
 * @param mods The event's modifier bits.
 * @param repeat Whether the event is an auto-repeat.
 */
static void begin_frame(cheese_t *cheese, arena_t *frame, cheese_key_t key,
                        u32 mods, b32 repeat) {
  cheese_input_t input = {.window_w = 400.0f, .window_h = 400.0f};
  if (key != CHEESE_KEY_UNKNOWN) {
    input.key_event_count = 1;
    input.key_events[0] =
        (cheese_key_event_t){.key = key, .mods = mods, .repeat = repeat};
  }
  cheese_begin(cheese, frame, null, &g_renderer, input, 0.016f);
}

//
//
//

/**
 * @brief End a frame and clear its arena, dropping its bindings.
 *
 * @param cheese The cheese context.
 * @param frame The frame arena.
 */
static void end_frame(cheese_t *cheese, arena_t *frame) {
  cheese_end(cheese);
  arena_clear(frame);
}

//
//
//

/**
 * @brief Emit two focusable buttons side by side.
 *
 * @param cheese The cheese context.
 */
static void draw_pair(cheese_t *cheese) {
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "a"},
                        CHEESE_ROLE_BUTTON, "A", null, 0,
                        (cheese_rect_t){0, 0, 10, 10});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "b"},
                        CHEESE_ROLE_BUTTON, "B", null, 0,
                        (cheese_rect_t){20, 0, 10, 10});
}

/***********************************/

int main(void) {
  arena_t *arena = arena_new(MiB(32), MiB(1));
  arena_t *frame = arena_new(MiB(32), MiB(1));
  cheese_t cheese = cheese_default(arena);

  begin_frame(&cheese, frame, CHEESE_KEY_Q, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/quit", CHEESE_KEY_Q, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/quit") &&
         "the bound chord fires in the frame that declares it");
  assert(!cheese_shortcut(&cheese, "app/other") &&
         "a different action does not fire");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_S, 0, false);
  cheese_shortcut_bind(&cheese, "app/save", CHEESE_KEY_S, CHEESE_MOD_CTRL);
  assert(!cheese_shortcut(&cheese, "app/save") &&
         "a bare key does not match a modified chord");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_S, CHEESE_MOD_CTRL | CHEESE_MOD_SHIFT,
              false);
  cheese_shortcut_bind(&cheese, "app/save", CHEESE_KEY_S, CHEESE_MOD_CTRL);
  assert(!cheese_shortcut(&cheese, "app/save") &&
         "modifiers must match exactly");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_S, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/save", CHEESE_KEY_S, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/save") && "the exact chord fires");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_O, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/outer", CHEESE_KEY_O, CHEESE_MOD_CTRL);
  cheese_push_scope(&cheese, cheese_style_new(), null);
  cheese_shortcut_bind(&cheese, "app/inner", CHEESE_KEY_O, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/inner") &&
         "a binding in a deeper scope wins the chord");
  assert(!cheese_shortcut(&cheese, "app/outer") &&
         "the shadowed outer binding does not fire");
  cheese_pop_scope(&cheese);
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_J, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/outer", CHEESE_KEY_J, CHEESE_MOD_CTRL);
  cheese_push_scope(&cheese, cheese_style_new(), null);
  cheese_shortcut_bind(&cheese, "app/inner", CHEESE_KEY_O, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/outer") &&
         "an inner scope keeps the outer bindings of other chords");
  cheese_pop_scope(&cheese);
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_O, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/outer", CHEESE_KEY_O, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/outer") &&
         "the outer chord fires again");
  assert(!cheese_shortcut(&cheese, "app/inner") &&
         "the popped scope's binding is gone");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_1, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/first", CHEESE_KEY_1, CHEESE_MOD_CTRL);
  cheese_shortcut_bind(&cheese, "app/last", CHEESE_KEY_1, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/last") &&
         "a later binding shadows an earlier one at the same depth");
  assert(!cheese_shortcut(&cheese, "app/first"));
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_R, CHEESE_MOD_CTRL, true);
  cheese_shortcut_bind(&cheese, "app/repeat", CHEESE_KEY_R, CHEESE_MOD_CTRL);
  assert(!cheese_shortcut(&cheese, "app/repeat") &&
         "auto-repeat is ignored by default");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_R, CHEESE_MOD_CTRL, true);
  cheese_shortcut_bind_repeat(&cheese, "app/repeat", CHEESE_KEY_R,
                              CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/repeat") &&
         "a repeat binding accepts auto-repeat");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_R, CHEESE_MOD_CTRL, false);
  cheese_shortcut_bind(&cheese, "app/once", CHEESE_KEY_R, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/once") &&
         "a fresh press fires a plain binding");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_ESCAPE, 0, false);
  cheese.edit_id = 7;
  cheese_shortcut_bind(&cheese, "app/cancel", CHEESE_KEY_ESCAPE, 0);
  assert(!cheese_shortcut(&cheese, "app/cancel") &&
         "a text field keeps the bare keys");
  assert(!cheese_shortcut_claimed_key(&cheese, CHEESE_KEY_ESCAPE) &&
         "an editing field claims no bare key");
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_S, CHEESE_MOD_CTRL, false);
  cheese.edit_id = 7;
  cheese_shortcut_bind(&cheese, "app/save", CHEESE_KEY_S, CHEESE_MOD_CTRL);
  assert(cheese_shortcut(&cheese, "app/save") &&
         "modified chords still fire while editing");
  cheese.edit_id = 0;
  end_frame(&cheese, frame);

  begin_frame(&cheese, frame, CHEESE_KEY_LEFT, 0, false);
  draw_pair(&cheese);
  u64 a_id = cheese_semantics_find(&cheese, "a")->id;
  u64 b_id = cheese_semantics_find(&cheese, "b")->id;
  cheese.focus_id = b_id;
  cheese_shortcut_bind(&cheese, "app/left", CHEESE_KEY_LEFT, 0);
  end_frame(&cheese, frame);
  assert(cheese.focus_id == b_id &&
         "a shortcut takes the arrow key from focus nav");

  begin_frame(&cheese, frame, CHEESE_KEY_LEFT, 0, false);
  draw_pair(&cheese);
  cheese.focus_id = b_id;
  end_frame(&cheese, frame);
  assert(cheese.focus_id == a_id && "without a binding the arrow moves focus");

  begin_frame(&cheese, frame, CHEESE_KEY_TAB, 0, false);
  draw_pair(&cheese);
  cheese_shortcut_bind(&cheese, "app/tab", CHEESE_KEY_TAB, 0);
  assert(cheese_shortcut_claimed_key(&cheese, CHEESE_KEY_TAB));
  assert(!cheese_shortcut_claimed_key(&cheese, CHEESE_KEY_ENTER));
  end_frame(&cheese, frame);
  assert(cheese.focus_id == a_id &&
         "a Tab binding suppresses focus navigation");

  begin_frame(&cheese, frame, CHEESE_KEY_TAB, 0, false);
  draw_pair(&cheese);
  end_frame(&cheese, frame);
  assert(cheese.focus_id == b_id && "an unbound Tab still moves focus");

  assert(!cheese_shortcut(null, "app/quit") && "a null context fires nothing");
  assert(!cheese_shortcut_claimed_key(null, CHEESE_KEY_TAB) &&
         "a null context claims nothing");
  cheese_shortcut_bind(null, "app/quit", CHEESE_KEY_Q, CHEESE_MOD_CTRL);
  cheese_shortcut_bind(&cheese, null, CHEESE_KEY_Q, CHEESE_MOD_CTRL);

  arena_free(frame);
  arena_free(arena);
  printf("shortcut: ok\n");
  return 0;
}
