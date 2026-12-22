/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/theme.h>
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

//
//
//

static void frame_begin(cheese_t *cheese, arena_t *frame) {
  cheese_begin(cheese, frame, null, &g_renderer, (cheese_input_t){0}, 0.016f);
}

//
//
//

int main(void) {
  arena_t *persistent = arena_new(MiB(16), MiB(1));
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(persistent);

  u32 prop =
      cheese_style_prop_register(&cheese, "persist/test", CHEESE_PROP_F32);
  assert(prop != 0);

  frame_begin(&cheese, frame);

  cheese_gradient_t grad = {0xFF010203, 0xFF040506, 0xFF070809,
                            0xFF0A0B0C};
  cheese_style_t stored = cheese_style_new();
  stored.bg_color = 0xFF123456;
  stored.font_size = 17;
  cheese_style_prop_set_f32(&cheese, &stored, prop, 1.5f);
  cheese_style_prop_set_gradient(&cheese, &stored,
                                 cheese.core_props.bg_gradient, grad);

  cheese_style_persist(cheese.arena, &stored);

  cheese_style_t clone = cheese_style_new();
  cheese_style_merge(cheese.arena, &clone, &stored);
  cheese_style_override(cheese.arena, &clone, &stored);
  assert(clone.bg_color == 0xFF123456);
  assert(clone.font_size == 17);
  assert(cheese_style_prop_get_f32(&clone, prop, -1.0f) == 1.5f);
  cheese_gradient_t got = cheese_style_prop_get_gradient(
      &clone, cheese.core_props.bg_gradient, (cheese_gradient_t){0});
  assert(memcmp(&got, &grad, sizeof(grad)) == 0);

  cheese_style_t stack_gradient = cheese_style_new();
  cheese_gradient_t arena_grad = grad;
  arena_grad.top_left = 0xFF102030;
  cheese_style_prop_set_arena(
      persistent, &stack_gradient, cheese.core_props.bg_gradient,
      (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = &arena_grad});
  arena_grad.top_left = 0xFF999999;
  got = cheese_style_prop_get_gradient(
      &stack_gradient, cheese.core_props.bg_gradient, (cheese_gradient_t){0});
  assert(got.top_left == 0xFF102030 &&
         "set_arena deep copies the pointer payload");

  cheese_style_prop_set_f32(&cheese, &stored, prop, 2.5f);
  assert(cheese_style_prop_get_f32(&stored, prop, -1.0f) == 2.5f);
  cheese_style_prop_set_arena(persistent, &stored, prop,
                              (cheese_prop_t){.kind = CHEESE_PROP_F32,
                                              .f32 = 3.5f});
  assert(cheese_style_prop_get_f32(&stored, prop, -1.0f) == 3.5f);
  cheese_style_prop_remove_arena(persistent, &stored, prop);
  assert(!cheese_style_prop_get(&stored, prop, null));

  cheese_style_class_register_persistent(&cheese, "persist-class", clone);
  cheese_style_role_register_persistent(&cheese, CHEESE_ROLE_BUTTON, clone);
  cheese_end(&cheese);

  arena_clear(frame);
  frame_begin(&cheese, frame);

  cheese_style_t out;
  cheese_style_resolve(&cheese, &out, "persist-class");
  assert(out.bg_color == 0xFF123456);
  assert(out.font_size == 17);
  assert(cheese_style_prop_get_f32(&out, prop, -1.0f) == 1.5f);
  got = cheese_style_prop_get_gradient(
      &out, cheese.core_props.bg_gradient, (cheese_gradient_t){0});
  assert(memcmp(&got, &grad, sizeof(grad)) == 0 &&
         "persistent class survives clearing the frame arena");

  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0xFF123456 &&
         "persistent role survives clearing the frame arena");

  cheese_style_t frame_override = cheese_style_new();
  frame_override.bg_color = 0xFFABCDEF;
  cheese_style_class_register(&cheese, "persist-class", frame_override);
  cheese_style_role_register(&cheese, CHEESE_ROLE_BUTTON, frame_override);
  cheese_style_resolve(&cheese, &out, "persist-class");
  assert(out.bg_color == 0xFFABCDEF && "frame class overrides persistent");
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0xFFABCDEF && "frame role overrides persistent");
  cheese_end(&cheese);

  frame_begin(&cheese, frame);
  cheese_style_resolve(&cheese, &out, "persist-class");
  assert(out.bg_color == 0xFF123456 && "frame override is cleared next frame");
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0xFF123456 && "frame role clears next frame");
  cheese_end(&cheese);

  cheese_style_t replacement = cheese_style_new();
  replacement.bg_color = 0xFF654321;
  cheese_style_class_register_persistent(&cheese, "persist-class", replacement);
  cheese_style_role_register_persistent(&cheese, CHEESE_ROLE_BUTTON,
                                        replacement);
  frame_begin(&cheese, frame);
  cheese_style_resolve(&cheese, &out, "persist-class");
  assert(out.bg_color == 0xFF654321 && "persistent class replacement wins");
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0xFF654321 && "persistent role replacement wins");
  cheese_end(&cheese);

  assert(cheese_style_class_unregister_persistent(&cheese, "persist-class"));
  assert(cheese_style_role_unregister_persistent(&cheese, CHEESE_ROLE_BUTTON));
  frame_begin(&cheese, frame);
  cheese_style_resolve(&cheese, &out, "persist-class");
  assert(out.bg_color == 0 && "unregistered persistent class is absent");
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0 && "unregistered persistent role is absent");
  cheese_end(&cheese);

  cheese_style_class_register_persistent(&cheese, "persist-class", clone);
  cheese_style_role_register_persistent(&cheese, CHEESE_ROLE_BUTTON, clone);
  cheese_style_persistent_clear(&cheese);
  frame_begin(&cheese, frame);
  cheese_style_resolve(&cheese, &out, "persist-class");
  assert(out.bg_color == 0 && "persistent clear removes classes");
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0 && "persistent clear removes roles");
  cheese_end(&cheese);

  cheese_theme_apply(&cheese, &(cheese_theme_t){0});
  cheese_theme_t dark = cheese_theme_dark();
  cheese_theme_apply(&cheese, &dark);
  frame_begin(&cheese, frame);
  assert(cheese.theme_arena != null && cheese.theme_built);
  u64 used = arena_get_stats(cheese.theme_arena).used;
  cheese_end(&cheese);
  frame_begin(&cheese, frame);
  assert(arena_get_stats(cheese.theme_arena).used == used &&
         "an unchanged palette is not rebuilt per frame");
  cheese_end(&cheese);

  cheese_style_t theme_override = cheese_style_new();
  theme_override.bg_color = 0xFF0F0E0D;
  cheese_style_class_register_persistent(&cheese, CHEESE_CLASS_BUTTON,
                                         theme_override);
  cheese_style_role_register_persistent(&cheese, CHEESE_ROLE_BUTTON,
                                        theme_override);
  frame_begin(&cheese, frame);
  cheese_style_resolve(&cheese, &out, CHEESE_CLASS_BUTTON);
  assert(out.bg_color == 0xFF0F0E0D &&
         "persistent class overrides the built-in theme class");
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_BUTTON, null, null);
  assert(out.bg_color == 0xFF0F0E0D &&
         "persistent role overrides the built-in theme role");
  cheese_end(&cheese);

  cheese_destroy(&cheese);

  arena_t *persistent2 = arena_new(MiB(16), MiB(1));
  arena_t *frame2 = arena_new(MiB(16), MiB(1));
  cheese_t cheese2 = cheese_default(persistent2);
  cheese_style_t other = cheese_style_new();
  other.bg_color = 0xFF111111;
  cheese_style_class_register_persistent(&cheese2, "shared-class", other);

  cheese_style_class_register_persistent(&cheese, "shared-class", replacement);
  frame_begin(&cheese, frame);
  frame_begin(&cheese2, frame2);
  cheese_style_resolve(&cheese, &out, "shared-class");
  cheese_style_t out2;
  cheese_style_resolve(&cheese2, &out2, "shared-class");
  assert(out.bg_color == 0xFF654321 && out2.bg_color == 0xFF111111 &&
         "multiple contexts keep independent persistent registries");
  cheese_end(&cheese);
  cheese_end(&cheese2);

  cheese_destroy(&cheese2);
  arena_free(frame2);
  arena_free(persistent2);
  arena_free(frame);
  arena_free(persistent);
  return 0;
}
