/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/core/state.h>

/***********************************/

static void stub_flush(void *userdata) { (void)userdata; }

//
//
//

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = {0};
  cheese.store = cheese_state_store_new(frame);
  cheese_renderer_t renderer = {
      .flush_deferred = stub_flush,
      .flush_draws = stub_flush,
  };

  cheese_input_t input = {0};
  input.key_event_count = 2;
  input.key_events[0].key = CHEESE_KEY_TAB;
  input.key_events[0].mods = CHEESE_MOD_SHIFT;
  input.key_events[1].key = CHEESE_KEY_ENTER;
  input.key_events[1].repeat = true;
  input.key_mods = CHEESE_MOD_CTRL;

  cheese_begin(&cheese, frame, null, &renderer, input, 0.016f);

  cheese_clear_frame_needed(&cheese);
  cheese_input_t a = {.mouse_x = 1.0f};
  cheese_input(&cheese, a);
  assert(cheese_needs_frame(&cheese) && "the first input wakes a frame");

  cheese_clear_frame_needed(&cheese);
  cheese_input(&cheese, a);
  assert(!cheese_needs_frame(&cheese) && "unchanged input is silent");

  cheese_input_t b = {.mouse_x = 2.0f};
  cheese_input(&cheese, b);
  assert(cheese_needs_frame(&cheese) && "motion wakes a frame");

  cheese_capture(&cheese, 42);
  assert(cheese_captured(&cheese, 42) && "capture is claimed");
  assert(!cheese_captured(&cheese, 7) && "capture is exclusive");

  cheese_input_t press = {.mouse_buttons = CHEESE_MOUSE_LEFT};
  cheese_begin(&cheese, frame, null, &renderer, press, 0.016f);
  cheese_capture(&cheese, 42);
  assert(cheese_captured(&cheese, 42) && "held while the button is down");

  cheese_begin(&cheese, frame, null, &renderer, input, 0.016f);
  assert(!cheese_captured(&cheese, 42) && "released when the button comes up");

  assert(cheese_key_pressed(&cheese, CHEESE_KEY_TAB));
  assert(!cheese_key_pressed(&cheese, CHEESE_KEY_ENTER) &&
         "a repeat must not count as a fresh press");
  assert(cheese_key_event_count(&cheese) == 2 && "the event count is reported");
  assert(cheese_key_event_at(&cheese, 1) != null);
  assert(cheese_key_event_at(&cheese, 2) == null);
  assert(cheese_key_event_at(&cheese, 0)->mods == CHEESE_MOD_SHIFT &&
         "per-event modifiers carry through");
  assert(cheese.key_mods == CHEESE_MOD_CTRL &&
         "the frame's modifier mask carries through");

  cheese_clear_frame_needed(&cheese);
  cheese_input_t key_a = {0};
  key_a.key_event_count = 1;
  key_a.key_events[0].key = CHEESE_KEY_TAB;
  cheese_input(&cheese, key_a);
  assert(cheese_needs_frame(&cheese) && "a key event wakes a frame");

  cheese_clear_frame_needed(&cheese);
  cheese_input_t key_b = key_a;
  key_b.key_events[0].key = CHEESE_KEY_ESCAPE;
  cheese_input(&cheese, key_b);
  assert(cheese_needs_frame(&cheese) &&
         "a different key with the same count wakes a frame");

  cheese_clear_frame_needed(&cheese);
  cheese_input(&cheese, key_b);
  assert(!cheese_needs_frame(&cheese) && "the same key event is silent");

  cheese_clear_frame_needed(&cheese);
  cheese_input_t key_c = key_b;
  key_c.key_events[0].codepoint = 'a';
  cheese_input(&cheese, key_c);
  assert(cheese_needs_frame(&cheese) &&
         "a changed key codepoint wakes a frame");

  assert(cheese_value_b32(cheese_val_b32(true)) == true &&
         "a literal b32 value reads back");
  assert(cheese_value_i32(cheese_val_i32(-7)) == -7 &&
         "a literal i32 value reads back");
  assert(cheese_value_u32(cheese_val_u32(7u)) == 7u &&
         "a literal u32 value reads back");
  assert(cheese_value_f64(cheese_val_f64(1.5)) == 1.5 &&
         "a literal f64 value reads back");
  assert(strcmp(cheese_value_str(cheese_val_str("hi")), "hi") == 0 &&
         "a literal string value reads back");

  cheese_state_t *n = cheese_state_u32(cheese.store, "count", 0);
  cheese_value_set_u32(cheese_val_state(n), 9u);
  assert(cheese_state_get_u32(n) == 9u && "a u32 binding writes its state");

  cheese_state_t *d = cheese_state_f64(cheese.store, "ratio", 0.0);
  cheese_value_set_f64(cheese_val_state(d), 2.5);
  assert(cheese_state_get_f64(d) == 2.5 && "an f64 binding writes its state");

  cheese_end(&cheese);

  cheese_input_t sized = {0};
  sized.window_w = 800.0f;
  sized.window_h = 400.0f;
  sized.content_scale = 2.0f;
  sized.mouse_x = 12.0f;
  sized.mouse_y = 34.0f;
  sized.mouse_buttons = CHEESE_MOUSE_LEFT;
  sized.key_mods = CHEESE_MOD_SHIFT;
  f32 before_time = cheese_time(&cheese);

  cheese_begin(&cheese, frame, null, &renderer, sized, 0.25f);
  assert(cheese_window_width(&cheese) == 400.0f &&
         "logical width divides by content scale");
  assert(cheese_window_height(&cheese) == 200.0f &&
         "logical height divides by content scale");
  assert(cheese_content_scale(&cheese) == 2.0f);
  assert(cheese_delta_time(&cheese) == 0.25f);
  assert(cheese_time(&cheese) > before_time && "time advances monotonically");
  assert(cheese_key_mods(&cheese) == CHEESE_MOD_SHIFT);

  f32 mx = 0.0f, my = 0.0f;
  cheese_mouse_position(&cheese, &mx, &my);
  assert(mx == 12.0f && my == 34.0f && "root pointer accessor");
  cheese_mouse_raw_position(&cheese, &mx, &my);
  assert(mx == 12.0f && my == 34.0f && "raw pointer accessor");
  assert(cheese_mouse_buttons(&cheese) == CHEESE_MOUSE_LEFT);
  assert(cheese_mouse_down(&cheese, CHEESE_MOUSE_LEFT));
  assert(cheese_mouse_pressed(&cheese, CHEESE_MOUSE_LEFT) &&
         "down edge is reported");
  assert(!cheese_mouse_released(&cheese, CHEESE_MOUSE_LEFT));
  assert(cheese_mouse_pressed_buttons(&cheese) == CHEESE_MOUSE_LEFT);
  assert(cheese_mouse_released_buttons(&cheese) == 0);

  cheese_focus_request(&cheese, 11);
  assert(cheese_focus_id(&cheese) == 11);
  cheese_edit_request(&cheese, 22);
  assert(cheese_edit_id(&cheese) == 22);
  assert(cheese_focus_id(&cheese) == 11 && "edit request leaves focus alone");
  cheese_edit_end(&cheese);
  assert(cheese_edit_id(&cheese) == 0 && cheese_focus_id(&cheese) == 11);
  cheese_edit_request(&cheese, 22);
  cheese_focus_clear(&cheese);
  assert(cheese_focus_id(&cheese) == 0 && cheese_edit_id(&cheese) == 0 &&
         "focus clear also ends editing");
  cheese_end(&cheese);

  sized.mouse_buttons = 0;
  cheese_begin(&cheese, frame, null, &renderer, sized, 0.016f);
  assert(!cheese_mouse_down(&cheese, CHEESE_MOUSE_LEFT));
  assert(!cheese_mouse_pressed(&cheese, CHEESE_MOUSE_LEFT));
  assert(cheese_mouse_released(&cheese, CHEESE_MOUSE_LEFT) &&
         "up edge is reported");
  assert(cheese_mouse_pressed_buttons(&cheese) == 0);
  assert(cheese_mouse_released_buttons(&cheese) == CHEESE_MOUSE_LEFT);
  cheese_end(&cheese);

  assert(!cheese_edit_active(&cheese));
  u32 edit_len = 7;
  u32 edit_cursor = 7;
  u32 edit_anchor = 7;
  assert(cheese_edit_text(&cheese, &edit_len, &edit_cursor, &edit_anchor) ==
             null &&
         "edit text is null when not editing");
  assert(edit_len == 0 && edit_cursor == 0 && edit_anchor == 0);
  cheese.edit_active = true;
  cheese.edit_text = "hi";
  cheese.edit_text_len = 2;
  cheese.edit_cursor = 1;
  cheese.edit_anchor = 0;
  const cstr *edit_text =
      cheese_edit_text(&cheese, &edit_len, &edit_cursor, &edit_anchor);
  assert(cheese_edit_active(&cheese));
  assert(edit_text && strcmp(edit_text, "hi") == 0);
  assert(edit_len == 2 && edit_cursor == 1 && edit_anchor == 0);
  cheese.edit_active = false;

  arena_free(frame);
  return 0;
}
