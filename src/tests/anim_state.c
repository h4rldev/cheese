/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include <cheese/core/anim.h>
#include <cheese/core/init.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

/***********************************/

typedef struct {
  cheese_anim_f32_t progress;
} test_custom_anim_t;

static b32 test_custom_update(cheese_t *cheese, void *data, f32 dt) {
  (void)cheese;
  test_custom_anim_t *anim = data;
  return cheese_anim_f32_update(&anim->progress, dt);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(arena);
  cheese_anim_state_t *state = cheese_anim_state_new(arena);
  assert(state != null);

  cheese_anim_f32_t *hover = cheese_anim_state_f32(state, "button/hover");
  assert(hover != null && "a scalar channel is created");
  assert(cheese_anim_state_f32(state, "button/hover") == hover &&
         "the same name returns the same channel");

  cheese_anim_color_t *text =
      cheese_anim_state_color(state, "button/text/color");
  assert(text != null && "a color channel is created");
  cheese_anim_transform_t *transform =
      cheese_anim_state_transform(state, "button/transform");
  assert(transform != null && "a transform channel is created");

  test_custom_anim_t *custom = cheese_anim_state_custom(
      state, "button/custom", sizeof(test_custom_anim_t), test_custom_update);
  assert(custom != null && "a custom channel is created");
  assert(cheese_anim_state_custom(state, "button/custom", 0, null) == custom &&
         "an existing custom channel is returned");

  cheese_anim_f32_t *seeded =
      cheese_anim_state_f32_init(state, "button/seeded", 2.0f, 8.0f);
  assert(seeded != null && seeded->current == 2.0f && seeded->target == 2.0f &&
         seeded->speed == 8.0f && "a configured f32 channel starts seeded");
  seeded->target = 5.0f;
  cheese_anim_f32_t *again =
      cheese_anim_state_f32_init(state, "button/seeded", 99.0f, 99.0f);
  assert(again == seeded && seeded->current == 2.0f && seeded->target == 5.0f &&
         seeded->speed == 8.0f &&
         "an existing configured channel is returned unchanged");
  seeded->target = 2.0f;

  cheese_anim_color_t *seeded_color = cheese_anim_state_color_init(
      state, "button/seeded_color", 0xFF112233u, 12.0f);
  assert(seeded_color != null && seeded_color->current == 0xFF112233u &&
         seeded_color->progress.speed == 12.0f &&
         "a configured color channel starts seeded");
  seeded_color->progress.speed = 99.0f;
  cheese_anim_color_t *again_color =
      cheese_anim_state_color_init(state, "button/seeded_color", 0, 1.0f);
  assert(again_color == seeded_color && seeded_color->progress.speed == 99.0f &&
         "an existing configured color channel is returned unchanged");

  cheese_transform_t identity = cheese_transform_identity();
  cheese_anim_transform_t *seeded_transform = cheese_anim_state_transform_init(
      state, "button/seeded_transform", identity, 12.0f);
  assert(seeded_transform != null &&
         seeded_transform->current.a == identity.a &&
         seeded_transform->current.f == identity.f &&
         seeded_transform->progress.current == 1.0f &&
         seeded_transform->progress.speed == 12.0f &&
         "a configured transform channel starts seeded");

  assert(cheese_anim_state_color(state, "button/hover") == null &&
         "a kind mismatch is rejected");
  assert(cheese_anim_state_color_init(state, "button/hover", 0, 1.0f) == null &&
         "a configured kind mismatch is rejected");
  assert(cheese_anim_state_f32(state, null) == null);
  assert(cheese_anim_state_f32(state, "") == null);
  assert(cheese_anim_state_f32_init(state, null, 0.0f, 1.0f) == null);
  assert(cheese_anim_state_f32_init(state, "", 0.0f, 1.0f) == null);
  assert(cheese_anim_state_custom(state, "button/zero", 0,
                                  test_custom_update) == null);
  assert(cheese_anim_state_custom(state, "button/null",
                                  sizeof(test_custom_anim_t), null) == null);
  assert(cheese_anim_state_new(null) == null);

  cheese_anim_state_t embedded;
  cheese_anim_state_init(&embedded, arena);
  assert(cheese_anim_state_f32(&embedded, "embedded/channel") != null &&
         "an embedded state initializes");

  hover->speed = 12.0f;
  cheese_anim_f32_to(hover, 1.0f);
  text->progress.speed = 12.0f;
  cheese_anim_color_to(text, 0xFFFFFFFFu);
  transform->progress.speed = 12.0f;
  cheese_anim_transform_to(transform, cheese_transform_translate(10.0f, 20.0f));
  custom->progress.speed = 12.0f;
  cheese_anim_f32_to(&custom->progress, 1.0f);

  cheese_clear_frame_needed(&cheese);
  assert(cheese_anim_state_tick(&cheese, state, 0.016f) &&
         "the state reports movement");
  assert(hover->current > 0.0f);
  assert(text->current != 0);
  assert(transform->current.e > 0.0f);
  assert(custom->progress.current > 0.0f);
  assert(cheese_needs_frame(&cheese) && "a moving state wakes the frame");

  for (u32 i = 0; i < 500; i++)
    cheese_anim_state_tick(&cheese, state, 0.016f);

  cheese_clear_frame_needed(&cheese);
  assert(!cheese_anim_state_tick(&cheese, state, 0.016f) &&
         "a settled state stops moving");
  assert(!cheese_needs_frame(&cheese) &&
         "a settled state does not wake the frame");

  cheese_anim_f32_to(hover, 0.0f);
  assert(cheese_anim_state_tick(null, state, 0.016f) &&
         "a null context still advances the channels");

  cheese_anim_f32_to(seeded, 5.0f);
  cheese_clear_frame_needed(&cheese);
  assert(cheese_anim_state_tick(&cheese, state, 0.016f) &&
         "a seeded channel moves and wakes");
  assert(seeded->current > 2.0f && seeded->current < 5.0f);
  assert(cheese_needs_frame(&cheese));
  for (u32 i = 0; i < 500; i++)
    cheese_anim_state_tick(&cheese, state, 0.016f);

  cheese_clear_frame_needed(&cheese);
  assert(!cheese_anim_state_tick(&cheese, state, 0.016f) &&
         "a seeded channel settles");
  assert(!cheese_needs_frame(&cheese) &&
         "a settled seeded channel does not wake");

  cheese_anim_state_t pruned;
  cheese_anim_state_init(&pruned, arena);
  cheese_anim_state_begin(&pruned);
  assert(cheese_anim_state_f32(&pruned, "effect/a") != null);
  cheese_anim_state_begin(&pruned);
  assert(cheese_anim_state_f32(&pruned, "effect/a") != null &&
         "a channel requested last frame survives one begin");
  assert(pruned.count == 1);

  cheese_anim_state_begin(&pruned);
  assert(pruned.count == 1 && "one skipped frame is still a grace period");
  cheese_anim_state_begin(&pruned);
  assert(pruned.count == 0 && "a channel skipped for a frame is pruned");
  assert(cheese_anim_state_f32(&pruned, "effect/a") != null &&
         "a pruned name creates a fresh channel");

  const cstr *names[] = {"effect/a", "effect/b", "effect/c", "effect/d"};
  for (u32 i = 0; i < 200; i++) {
    cheese_anim_state_begin(&pruned);
    assert(cheese_anim_state_f32(&pruned, names[i & 3]) != null);
    assert(pruned.count <= 2 && "transient channel names stay bounded");
  }

  arena_free(arena);
  return 0;
}
