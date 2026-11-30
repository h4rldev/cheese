/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/widgets/text.h>

/***********************************/

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese.frame_arena = frame;
  cheese.delta_time = 0.016f;

  cheese_text_input_t state = {0};
  state.undo_arena = arena_new(MiB(1), KiB(16));

  {
    char buf[16];
    memcpy(buf, "ab", 3);
    u32 len = 2;
    cheese.commit = "XY";
    cheese.commit_len = 2;
    state.caret = 1;
    state.select.anchor = 1;
    state.select.focus = 1;
    state.select.active = true;
    b32 changed = cheese_text_edit(&cheese, &state, buf, sizeof buf, &len,
                                   false, null, 0.0f, 0);
    assert(changed);
    assert(strcmp(buf, "aXYb") == 0);
    assert(len == 4);
    assert(state.caret == 3 && state.select.anchor == 3 &&
           state.select.focus == 3);
  }

  {
    char buf[16];
    memcpy(buf, "a", 2);
    u32 len = 1;
    cheese.commit = null;
    cheese.commit_len = 0;
    cheese.preedit = "n";
    cheese.preedit_len = 1;
    cheese.key_events[0] =
        (cheese_key_event_t){CHEESE_KEY_UNKNOWN, 'z', 0, false};
    cheese.key_event_count = 1;
    state.caret = 1;
    state.select.anchor = 1;
    state.select.focus = 1;
    state.select.active = true;
    b32 changed = cheese_text_edit(&cheese, &state, buf, sizeof buf, &len,
                                   false, null, 0.0f, 0);
    assert(!changed);
    assert(strcmp(buf, "a") == 0);
  }

  {
    cheese_input_t input = {0};
    input.window_w = 800.0f;
    input.window_h = 600.0f;
    input.content_scale = 1.0f;
    input.preedit = "\xE3\x81\x82";
    input.preedit_len = 3;

    cheese_input(&cheese, input);
    cheese.input_frame_needed = false;
    cheese_input(&cheese, input);
    assert(!cheese.input_frame_needed);

    input.preedit = "\xE3\x81\x84";
    cheese_input(&cheese, input);
    assert(cheese.input_frame_needed);
  }

  cheese_ime_request(&cheese, 10.0f, 20.0f, 2.0f, 30.0f);
  assert(cheese_ime_active(&cheese));
  cheese_rect_t ime = cheese_ime_rect(&cheese);
  assert(ime.x == 10.0f && ime.y == 20.0f && ime.w == 2.0f && ime.h == 30.0f);

  arena_free(state.undo_arena);
  arena_free(frame);
  return 0;
}
