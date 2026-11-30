/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include <cheese/core/init.h>
#include <cheese/core/input.h>
#include <cheese/widgets/widget.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

//
//
//

static void begin(cheese_t *cheese, arena_t *arena, cheese_input_t input,
                  f32 dt) {
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_widget_t w;

  cheese_interaction_t none = cheese_interaction(null);
  assert(none.id == 0 && none.role == CHEESE_ROLE_NONE &&
         "a null context has no interaction");

  begin(&cheese, arena, (cheese_input_t){0}, 0.0f);
  none = cheese_interaction(&cheese);
  assert(none.id == 0 && !none.hovered && !none.focused && !none.pressed &&
         !none.held && none.role == CHEESE_ROLE_NONE &&
         "a frame with no widget is zeroed");

  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 10.0f, 20.0f, 30.0f, 40.0f, &w);
  assert(w.id != 0 && "the widget gets an identity");

  cheese_interaction_t in = cheese_interaction(&cheese);
  assert(in.id == w.id && in.x == 10.0f && in.y == 20.0f && in.w == 30.0f &&
         in.h == 40.0f && in.role == CHEESE_ROLE_BUTTON &&
         "the snapshot carries the widget identity and rect");
  assert(!in.hovered && !in.focused && !in.pressed && !in.held &&
         in.state == 0 && "an untouched widget reports no interaction");
  assert(cheese.time == 0.0f && "time starts at zero");
  cheese_end(&cheese);

  begin(&cheese, arena, (cheese_input_t){.mouse_x = 15.0f, .mouse_y = 25.0f},
        0.25f);
  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 10.0f, 20.0f, 30.0f, 40.0f, &w);
  in = cheese_interaction(&cheese);
  assert(in.hovered && in.state == CHEESE_STATE_HOVERED &&
         "a pointer inside the rect hovers");
  assert(!in.focused && !in.pressed && !in.held);
  assert(cheese.time == 0.25f && "time accumulates");
  cheese_end(&cheese);

  begin(&cheese, arena,
        (cheese_input_t){.mouse_x = 15.0f,
                         .mouse_y = 25.0f,
                         .mouse_buttons = CHEESE_MOUSE_LEFT},
        0.0f);
  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 10.0f, 20.0f, 30.0f, 40.0f, &w);
  in = cheese_interaction(&cheese);
  assert(in.hovered && in.pressed && !in.held &&
         "a hovered primary press reports pressed");
  cheese_end(&cheese);

  begin(&cheese, arena,
        (cheese_input_t){.mouse_x = 15.0f,
                         .mouse_y = 25.0f,
                         .mouse_buttons = CHEESE_MOUSE_LEFT},
        0.0f);
  cheese_capture(&cheese, w.id);
  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 10.0f, 20.0f, 30.0f, 40.0f, &w);
  in = cheese_interaction(&cheese);
  assert(in.held && in.pressed && "a captured widget reports held");
  cheese_end(&cheese);

  cheese.focus_id = w.id;
  begin(&cheese, arena, (cheese_input_t){0}, 0.5f);
  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "w"},
                      CHEESE_ROLE_BUTTON, 10.0f, 20.0f, 30.0f, 40.0f, &w);
  in = cheese_interaction(&cheese);
  assert(in.focused && in.state == CHEESE_STATE_FOCUSED &&
         "the focused widget reports focus");
  assert(!in.hovered && !in.pressed && !in.held);
  assert(cheese.time == 0.75f && "time accumulates across frames");

  cheese_widget_begin(&cheese, (cheese_semantics_t){.key = "other"},
                      CHEESE_ROLE_NONE, 50.0f, 60.0f, 10.0f, 10.0f, &w);
  in = cheese_interaction(&cheese);
  assert(in.x == 50.0f && in.y == 60.0f && in.role == CHEESE_ROLE_NONE &&
         !in.focused && "a later widget replaces the snapshot");
  cheese_end(&cheese);

  begin(&cheese, arena, (cheese_input_t){0}, -0.5f);
  assert(cheese.time == 0.75f && "negative dt does not rewind time");
  cheese_end(&cheese);

  arena_free(arena);
  return 0;
}
