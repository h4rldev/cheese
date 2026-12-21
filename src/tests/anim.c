/***********************************/

#include <assert.h>
#include <math.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/anim.h>
#include <cheese/core/init.h>
#include <cheese/core/state.h>
#include <cheese/core/transform.h>

/***********************************/

static b32 near(f32 a, f32 b) { return fabsf(a - b) < 0.0001f; }

//
//
//

static b32 same_transform(cheese_transform_t a, cheese_transform_t b) {
  return a.a == b.a && a.b == b.b && a.c == b.c && a.d == b.d && a.e == b.e &&
         a.f == b.f;
}

//
//
//

int main(void) {
  cheese_anim_f32_t seeded = {0};
  cheese_anim_f32_init(&seeded, 3.0f, 10.0f);
  assert(seeded.current == 3.0f && seeded.target == 3.0f &&
         seeded.from == 3.0f && seeded.speed == 10.0f &&
         seeded.duration == 0.0f && seeded.elapsed == 0.0f &&
         "init sets the exponential rest state");
  cheese_anim_f32_to(&seeded, 7.0f);
  assert(cheese_anim_f32_update(&seeded, 0.016f) && seeded.current > 3.0f &&
         seeded.current < 7.0f && "a seeded animation retargets");

  cheese_anim_color_t seeded_color = {0};
  cheese_anim_color_init(&seeded_color, 0xFF112233u, 12.0f);
  assert(seeded_color.from == 0xFF112233u && seeded_color.to == 0xFF112233u &&
         seeded_color.current == 0xFF112233u &&
         seeded_color.progress.current == 1.0f &&
         seeded_color.progress.target == 1.0f &&
         seeded_color.progress.from == 1.0f &&
         seeded_color.progress.speed == 12.0f &&
         "color init sets the initial color and settled clock");
  cheese_anim_color_to(&seeded_color, 0xFFFFFFFFu);
  assert(cheese_anim_color_update(&seeded_color, 0.016f) &&
         seeded_color.current != 0xFF112233u &&
         "a seeded color animation retargets");

  cheese_transform_t seed_identity = cheese_transform_identity();
  cheese_anim_transform_t seeded_move = {0};
  cheese_anim_transform_init(&seeded_move, seed_identity, 12.0f);
  assert(same_transform(seeded_move.from, seed_identity) &&
         same_transform(seeded_move.to, seed_identity) &&
         same_transform(seeded_move.current, seed_identity) &&
         seeded_move.progress.current == 1.0f &&
         seeded_move.progress.speed == 12.0f &&
         "transform init sets the initial transform and settled clock");
  cheese_anim_transform_to(&seeded_move,
                           cheese_transform_translate(4.0f, 6.0f));
  assert(cheese_anim_transform_update(&seeded_move, 0.016f) &&
         seeded_move.current.e > 0.0f &&
         "a seeded transform animation retargets");

  cheese_anim_f32_t a = {.current = 0.0f, .target = 1.0f, .speed = 10.0f};
  assert(cheese_anim_f32_update(&a, 0.016f) && "should be moving");
  assert(a.current > 0.0f && a.current < 1.0f && "eases, does not jump");

  for (int i = 0; i < 500; i++)
    cheese_anim_f32_update(&a, 0.016f);

  assert(a.current == 1.0f && "settles exactly at the target");
  assert(!cheese_anim_f32_update(&a, 0.016f) && "settled is not moving");

  cheese_anim_f32_to(&a, 0.5f);
  assert(a.target == 0.5f && "retargeting points the animation");
  assert(cheese_anim_f32_update(&a, 0.0f) &&
         "a zero step still reports motion toward a new target");
  assert(a.current == 1.0f && "a zero step does not move");
  cheese_anim_f32_to(&a, 0.0f);

  cheese_anim_f32_t still = {.current = 2.0f, .target = 2.0f, .speed = 10.0f};
  assert(!cheese_anim_f32_update(&still, 0.016f) &&
         "an at-target animation is not moving");

  cheese_anim_f32_t frozen = {.current = 0.0f, .target = 1.0f, .speed = 0.0f};
  assert(!cheese_anim_f32_update(&frozen, 0.016f) &&
         "a zero-speed animation never moves");
  assert(frozen.current == 0.0f);

  assert(near(cheese_ease_apply(CHEESE_EASE_LINEAR, 0.25f), 0.25f));
  assert(near(cheese_ease_apply(CHEESE_EASE_IN_QUAD, 0.5f), 0.25f));
  assert(near(cheese_ease_apply(CHEESE_EASE_OUT_QUAD, 0.5f), 0.75f));
  assert(near(cheese_ease_apply(CHEESE_EASE_IN_OUT_QUAD, 0.25f), 0.125f));
  assert(near(cheese_ease_apply(CHEESE_EASE_IN_CUBIC, 0.5f), 0.125f));
  assert(near(cheese_ease_apply(CHEESE_EASE_OUT_CUBIC, 0.5f), 0.875f));
  assert(near(cheese_ease_apply(CHEESE_EASE_IN_OUT_CUBIC, 0.25f), 0.0625f));
  assert(cheese_ease_apply(CHEESE_EASE_LINEAR, -1.0f) == 0.0f);
  assert(cheese_ease_apply(CHEESE_EASE_LINEAR, 2.0f) == 1.0f);

  cheese_anim_f32_t timed = {.current = 0.0f,
                             .speed = 0.0f,
                             .duration = 1.0f,
                             .ease = CHEESE_EASE_LINEAR};
  cheese_anim_f32_transition(&timed, 10.0f, 1.0f, CHEESE_EASE_LINEAR);
  assert(cheese_anim_f32_update(&timed, 0.25f) && near(timed.current, 2.5f));
  assert(cheese_anim_f32_update(&timed, 0.25f) && near(timed.current, 5.0f));
  cheese_anim_f32_transition(&timed, 0.0f, 1.0f, CHEESE_EASE_LINEAR);
  assert(cheese_anim_f32_update(&timed, 0.5f) && near(timed.current, 2.5f));
  assert(!cheese_anim_f32_update(&timed, 0.5f) && timed.current == 0.0f);

  cheese_anim_f32_t eased = {.current = 0.0f,
                             .speed = 0.0f,
                             .duration = 1.0f,
                             .ease = CHEESE_EASE_IN_QUAD};
  cheese_anim_f32_transition(&eased, 100.0f, 1.0f, CHEESE_EASE_IN_QUAD);
  assert(cheese_anim_f32_update(&eased, 0.5f) && near(eased.current, 25.0f));
  assert(!cheese_anim_f32_update(&eased, 0.5f) && eased.current == 100.0f);

  cheese_anim_f32_t retarget = {.current = 0.0f,
                                .speed = 0.0f,
                                .duration = 1.0f,
                                .ease = CHEESE_EASE_LINEAR};
  cheese_anim_f32_to(&retarget, 10.0f);
  assert(cheese_anim_f32_update(&retarget, 0.5f) &&
         near(retarget.current, 5.0f));
  cheese_anim_f32_to(&retarget, 0.0f);
  assert(cheese_anim_f32_update(&retarget, 0.5f) &&
         near(retarget.current, 2.5f));

  cheese_anim_color_t color = {
      .from = 0xFF000000u,
      .to = 0xFF000000u,
      .current = 0xFF000000u,
      .progress = {.duration = 1.0f, .ease = CHEESE_EASE_LINEAR},
  };
  cheese_anim_color_to(&color, 0xFFFFFFFFu);
  assert(cheese_anim_color_update(&color, 0.5f));
  u8 mid_r = (u8)((color.current >> 16) & 0xFF);
  assert((mid_r == 127 || mid_r == 128) && "color midpoint");
  assert(!cheese_anim_color_update(&color, 0.5f));
  assert(color.current == 0xFFFFFFFFu && "color settles exactly");

  cheese_transform_t identity = cheese_transform_identity();
  cheese_anim_transform_t move = {
      .from = identity,
      .to = identity,
      .current = identity,
      .progress = {.duration = 1.0f, .ease = CHEESE_EASE_LINEAR},
  };
  cheese_anim_transform_to(&move, cheese_transform_translate(10.0f, 20.0f));
  assert(cheese_anim_transform_update(&move, 0.5f));
  assert(near(move.current.e, 5.0f) && near(move.current.f, 10.0f));
  assert(!cheese_anim_transform_update(&move, 0.5f));
  assert(near(move.current.e, 10.0f) && near(move.current.f, 20.0f));

  assert(!cheese_anim_color_update(null, 0.016f));
  assert(!cheese_anim_transform_update(null, 0.016f));
  cheese_anim_color_to(null, 0);
  cheese_anim_transform_to(null, identity);

  assert(!cheese_anim_f32_update(null, 0.016f) && "a null animation is safe");
  cheese_anim_f32_init(null, 0.0f, 1.0f);
  cheese_anim_color_init(null, 0, 1.0f);
  cheese_anim_transform_init(null, identity, 1.0f);
  cheese_anim_f32_to(null, 1.0f);

  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_clear_frame_needed(&cheese);

  cheese_anim_f32_t driven = {.current = 0.0f, .target = 1.0f, .speed = 10.0f};
  assert(cheese_anim_f32_tick(&cheese, &driven, 0.016f) &&
         "a moving animation ticks");
  assert(cheese_needs_frame(&cheese) && "a moving animation wakes a frame");

  cheese_clear_frame_needed(&cheese);
  for (int i = 0; i < 500; i++)
    cheese_anim_f32_tick(&cheese, &driven, 0.016f);
  assert(driven.current == 1.0f && "the tick settles");
  cheese_clear_frame_needed(&cheese);
  assert(!cheese_anim_f32_tick(&cheese, &driven, 0.016f) &&
         "a settled animation does not tick");
  assert(!cheese_needs_frame(&cheese) &&
         "a settled animation does not wake a frame");

  cheese_anim_f32_t lonely = {.current = 0.0f, .target = 1.0f, .speed = 10.0f};
  assert(cheese_anim_f32_tick(null, &lonely, 0.016f) &&
         "a null context does not stop the pure step");
  assert(!cheese_anim_f32_tick(&cheese, null, 0.016f) &&
         "a null animation is safe");

  cheese_anim_color_t live = {
      .from = 0xFF000000u,
      .to = 0xFF000000u,
      .current = 0xFF000000u,
      .progress = {.duration = 1.0f, .ease = CHEESE_EASE_LINEAR},
  };
  cheese_anim_color_to(&live, 0xFFFFFFFFu);
  cheese_clear_frame_needed(&cheese);
  assert(cheese_anim_color_tick(&cheese, &live, 0.25f) &&
         "a moving color ticks");
  assert(cheese_needs_frame(&cheese) && "a moving color wakes a frame");
  cheese_clear_frame_needed(&cheese);
  assert(!cheese_anim_color_tick(&cheese, &live, 1.0f) &&
         "a settled color does not tick");
  assert(!cheese_needs_frame(&cheese) &&
         "a settled color does not wake a frame");

  cheese_anim_transform_t live_move = {
      .from = identity,
      .to = identity,
      .current = identity,
      .progress = {.duration = 1.0f, .ease = CHEESE_EASE_LINEAR},
  };
  cheese_anim_transform_to(&live_move,
                           cheese_transform_translate(10.0f, 20.0f));
  cheese_clear_frame_needed(&cheese);
  assert(cheese_anim_transform_tick(&cheese, &live_move, 0.25f) &&
         "a moving transform ticks");
  assert(cheese_needs_frame(&cheese) && "a moving transform wakes a frame");

  arena_free(arena);

  cheese_color_t mid =
      cheese_color_lerp(cheese_color_rgba(0, 0, 0, 255),
                        cheese_color_rgba(255, 255, 255, 255), 0.5f);
  u8 r = (mid >> 16) & 0xFF;
  assert((r == 127 || r == 128) && "midpoint lerp");

  assert(cheese_color_lerp(1, 2, 0.0f) == 1);
  assert(cheese_color_lerp(1, 2, 1.0f) == 2);

  return 0;
}
