/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/overlay.h>
#include <cheese/core/semantics.h>
#include <cheese/core/state.h>

/***********************************/

static void stub_flush(void *userdata) { (void)userdata; }

//
//
//

static void draw_two_buttons(cheese_t *cheese) {
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "a"},
                        CHEESE_ROLE_BUTTON, "A", null, 0,
                        (cheese_rect_t){0, 0, 10, 10});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "b"},
                        CHEESE_ROLE_BUTTON, "B", null, 0,
                        (cheese_rect_t){0, 0, 10, 10});
}

//
//
//

/**
 * @brief Draw enabled and disabled nodes for the disabled-focus checks.
 *
 * @param cheese The cheese context.
 */
static void draw_disabled_nodes(cheese_t *cheese) {
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "a"},
                        CHEESE_ROLE_BUTTON, "A", null, 0,
                        (cheese_rect_t){0, 0, 10, 10});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "d"},
                        CHEESE_ROLE_BUTTON, "D", null, CHEESE_STATE_DISABLED,
                        (cheese_rect_t){20, 0, 10, 10});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "e"},
                        CHEESE_ROLE_CHECKBOX, "E", null, CHEESE_STATE_DISABLED,
                        (cheese_rect_t){40, 0, 10, 10});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "b"},
                        CHEESE_ROLE_BUTTON, "B", null, 0,
                        (cheese_rect_t){60, 0, 10, 10});
}

//
//
//

/**
 * @brief Draw background nodes for the modal focus checks.
 *
 * @param cheese The cheese context.
 */
static void draw_modal_background(cheese_t *cheese) {
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "bg1"},
                        CHEESE_ROLE_BUTTON, "BG1", null, 0,
                        (cheese_rect_t){300, 100, 40, 30});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "bg2"},
                        CHEESE_ROLE_BUTTON, "BG2", null, 0,
                        (cheese_rect_t){150, 0, 40, 30});
}

//
//
//

/**
 * @brief Draw the modal's focal nodes.
 *
 * @param cheese The cheese context.
 * @param userdata Ignored.
 */
static void draw_modal_nodes(cheese_t *cheese, void *userdata) {
  (void)userdata;
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "m1"},
                        CHEESE_ROLE_BUTTON, "M1", null, 0,
                        (cheese_rect_t){100, 100, 40, 30});
  cheese_semantics_emit(cheese, (cheese_semantics_t){.key = "m2"},
                        CHEESE_ROLE_BUTTON, "M2", null, 0,
                        (cheese_rect_t){200, 100, 40, 30});
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub_flush,
    .flush_draws = stub_flush,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = {0};

  cheese_input_t tab = {0};
  cheese_input_t none = {0};
  tab.key_event_count = 1;
  tab.key_events[0].key = CHEESE_KEY_TAB;

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_two_buttons(&cheese);
  u64 a_id = cheese_semantics_find(&cheese, "a")->id;
  u64 b_id = cheese_semantics_find(&cheese, "b")->id;
  cheese_end(&cheese);
  assert(cheese.focus_id == a_id && "first Tab focuses the first node");

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_two_buttons(&cheese);
  assert((cheese_semantics_find(&cheese, "a")->state & CHEESE_STATE_FOCUSED) &&
         "the focused node reports CHEESE_STATE_FOCUSED");
  cheese_end(&cheese);
  assert(cheese.focus_id == b_id);

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_two_buttons(&cheese);
  cheese_end(&cheese);
  assert(cheese.focus_id == a_id && "focus wraps forward");

  cheese_input_t back = tab;
  back.key_mods = CHEESE_MOD_SHIFT;
  cheese_begin(&cheese, frame, null, &g_renderer, back, 0.016f);
  draw_two_buttons(&cheese);
  cheese_end(&cheese);
  assert(cheese.focus_id == b_id && "Shift+Tab wraps backward");

  cheese.focus_id = 0;
  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_disabled_nodes(&cheese);
  u64 a2 = cheese_semantics_find(&cheese, "a")->id;
  u64 b2 = cheese_semantics_find(&cheese, "b")->id;
  cheese_end(&cheese);
  assert(cheese.focus_id == a2 && "disabled controls are skipped");

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_disabled_nodes(&cheese);
  cheese_end(&cheese);
  assert(cheese.focus_id == b2 && "both disabled roles are skipped");

  cheese_begin(&cheese, frame, null, &g_renderer, back, 0.016f);
  draw_disabled_nodes(&cheese);
  cheese_end(&cheese);
  assert(cheese.focus_id == a2 && "backward traversal skips disabled too");

  cheese_set_arrow_nav(&cheese, true);
  cheese_clear_frame_needed(&cheese);

  cheese_begin(&cheese, frame, null, &g_renderer, none, 0.016f);
  draw_modal_background(&cheese);
  u64 bg1 = cheese_semantics_find(&cheese, "bg1")->id;
  cheese_overlay_modal(&cheese, null, 90.0f, 90.0f, 200.0f, 100.0f,
                       draw_modal_nodes, null);
  cheese_end(&cheese);
  assert(cheese.focus_id == 0 && "opening a modal clears background focus");

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_modal_background(&cheese);
  cheese_overlay_modal(&cheese, null, 90.0f, 90.0f, 200.0f, 100.0f,
                       draw_modal_nodes, null);
  cheese_end(&cheese);
  u64 m1 = cheese_semantics_find(&cheese, "m1")->id;
  u64 m2 = cheese_semantics_find(&cheese, "m2")->id;
  assert(cheese.focus_id == m1 && "Tab enters the modal, not the background");

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_modal_background(&cheese);
  cheese_overlay_modal(&cheese, null, 90.0f, 90.0f, 200.0f, 100.0f,
                       draw_modal_nodes, null);
  cheese_end(&cheese);
  assert(cheese.focus_id == m2 && "Tab stays inside the modal");

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_modal_background(&cheese);
  cheese_overlay_modal(&cheese, null, 90.0f, 90.0f, 200.0f, 100.0f,
                       draw_modal_nodes, null);
  cheese_end(&cheese);
  assert(cheese.focus_id == m1 && "Tab wraps within the modal only");

  cheese_input_t right_key = {0};
  right_key.key_event_count = 1;
  right_key.key_events[0].key = CHEESE_KEY_RIGHT;
  cheese_begin(&cheese, frame, null, &g_renderer, right_key, 0.016f);
  draw_modal_background(&cheese);
  cheese_overlay_modal(&cheese, null, 90.0f, 90.0f, 200.0f, 100.0f,
                       draw_modal_nodes, null);
  cheese_end(&cheese);
  assert(cheese.focus_id == m2 && "arrow focus stays inside the modal");

  cheese_begin(&cheese, frame, null, &g_renderer, right_key, 0.016f);
  draw_modal_background(&cheese);
  cheese_overlay_modal(&cheese, null, 90.0f, 90.0f, 200.0f, 100.0f,
                       draw_modal_nodes, null);
  cheese_end(&cheese);
  assert(cheese.focus_id == m2 &&
         "arrow focus cannot escape the modal to a background node");

  cheese_begin(&cheese, frame, null, &g_renderer, tab, 0.016f);
  draw_modal_background(&cheese);
  cheese_end(&cheese);
  assert(cheese.focus_id == bg1 &&
         "closing the modal restores background traversal");

  arena_free(frame);
  return 0;
}
