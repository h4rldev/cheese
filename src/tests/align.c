/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/style/align.h>
#include <cheese/style/prop.h>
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

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  u32 id = cheese_style_prop_register(&cheese, CHEESE_PROP_TEXT_ALIGN,
                                      CHEESE_PROP_I32);
  assert(id != 0 && "text/align registers");
  assert(id == cheese.core_props.text_align &&
         "the core id and the name agree");

  assert(cheese_text_align_x(CHEESE_ALIGN_START, 10.0f, 100.0f, 20.0f) ==
         10.0f);
  assert(cheese_text_align_x(CHEESE_ALIGN_FILL, 10.0f, 100.0f, 20.0f) == 10.0f);
  assert(cheese_text_align_x(CHEESE_ALIGN_CENTER, 10.0f, 100.0f, 20.0f) ==
         50.0f);
  assert(cheese_text_align_x(CHEESE_ALIGN_END, 10.0f, 100.0f, 20.0f) == 90.0f);

  cheese_style_t role = cheese_style_new();
  cheese_style_prop_set_i32(&cheese, &role, id, CHEESE_ALIGN_START);
  cheese_style_role_register(&cheese, CHEESE_ROLE_TAB, role);

  cheese_style_t scope = cheese_style_new();
  cheese_style_prop_set_i32(&cheese, &scope, id, CHEESE_ALIGN_END);
  cheese_push_style(&cheese, scope);

  cheese_style_t out;
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_TAB, null, null);
  assert(cheese_style_prop_get_i32(&out, id, -1) == CHEESE_ALIGN_END &&
         "an inherited text/align reaches a descendant scope");

  cheese_style_t explicit = cheese_style_new();
  cheese_style_prop_set_i32(&cheese, &explicit, id, CHEESE_ALIGN_CENTER);
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_TAB, null, &explicit);
  assert(cheese_style_prop_get_i32(&out, id, -1) == CHEESE_ALIGN_CENTER &&
         "explicit beats the inherited scope");

  cheese_style_t empty = cheese_style_new();
  assert(cheese_style_prop_get_i32(&empty, id, 7) == 7 &&
         "an absent property returns the fallback");

  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
