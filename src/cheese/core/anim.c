/***********************************/

#include <math.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/math.h>
#include <htils/string.h>

#include <cheese/types.h>

#include <cheese/core/anim.h>
#include <cheese/core/state.h>

#include <cheese/log.h>

/***********************************/

static b32 cheese_anim_transform_same(cheese_transform_t a,
                                      cheese_transform_t b) {
  return a.a == b.a && a.b == b.b && a.c == b.c && a.d == b.d && a.e == b.e &&
         a.f == b.f;
}

//
//
//

/**
 * @brief Linearly interpolate two transforms component-wise.
 *
 * @param from The start transform (@p t = 0).
 * @param to The end transform (@p t = 1).
 * @param t The interpolation factor.
 *
 * @return The interpolated transform.
 */

static cheese_transform_t cheese_anim_transform_lerp(cheese_transform_t from,
                                                     cheese_transform_t to,
                                                     f32 t) {
  return (cheese_transform_t){
      .a = f32_lerp(from.a, to.a, t),
      .b = f32_lerp(from.b, to.b, t),
      .c = f32_lerp(from.c, to.c, t),
      .d = f32_lerp(from.d, to.d, t),
      .e = f32_lerp(from.e, to.e, t),
      .f = f32_lerp(from.f, to.f, t),
  };
}

//
//
//

/**
 * @brief Whether a channel's stored name equals a C string key.
 *
 * @param name The stored string.
 * @param key The key to compare against.
 *
 * @return True when both are non-null and hold the same bytes.
 */

static b32 cheese_anim_name_eq(const string *name, const cstr *key) {
  if (!name || !key)
    return false;

  u64 len = strlen(key);
  return name->len == len && memcmp(name->base, key, len) == 0;
}

//
//
//

/**
 * @brief Find a channel by name.
 *
 * @param state The channel set.
 * @param name The channel name.
 *
 * @return The matching channel, or null.
 */

static cheese_anim_channel_t *cheese_anim_state_find(cheese_anim_state_t *state,
                                                     const cstr *name) {
  for (u32 i = 0; i < state->count; i++) {
    if (cheese_anim_name_eq(state->channels[i].name, name))
      return &state->channels[i];
  }

  return null;
}

//
//
//

/**
 * @brief Find or create an animation channel by name.
 * @details Returns an existing channel when its kind matches @p kind, logging
 * and returning null on a kind mismatch. Otherwise appends a zeroed channel with
 * an arena-copied name and records the current state epoch. @p created is set
 * true only when a new channel was added.
 *
 * @param state The channel set.
 * @param name The namespaced channel name.
 * @param kind The channel kind.
 * @param created Optional out-flag set true when a channel was created.
 *
 * @return The channel, or null on invalid input or a kind mismatch.
 */

static cheese_anim_channel_t *
cheese_anim_state_channel(cheese_anim_state_t *state, const cstr *name,
                          cheese_anim_channel_kind_t kind, b32 *created) {
  if (created)
    *created = false;
  if (!state || !state->arena || !name || !*name)
    return null;

  cheese_anim_channel_t *existing = cheese_anim_state_find(state, name);
  if (existing) {
    if (existing->kind != kind) {
      cheese_log_error("cheese_anim_state: '%s' is already a different channel",
                       name);
      return null;
    }

    existing->epoch = state->epoch;
    return existing;
  }

  if (state->count == state->capacity) {
    u32 capacity = state->capacity ? state->capacity * 2 : 8;
    cheese_anim_channel_t *grown =
        arena_alloc(state->arena, cheese_anim_channel_t, capacity);
    if (state->channels)
      memcpy(grown, state->channels,
             sizeof(cheese_anim_channel_t) * state->count);

    state->channels = grown;
    state->capacity = capacity;
  }

  cheese_anim_channel_t *channel = &state->channels[state->count++];
  *channel = (cheese_anim_channel_t){0};

  channel->name = string_from_cstr(state->arena, name);
  channel->epoch = state->epoch;
  channel->kind = kind;
  if (created)
    *created = true;

  return channel;
}

//
//
//

f32 cheese_ease_apply(cheese_ease_t ease, f32 t) {
  if (t <= 0.0f)
    return 0.0f;
  if (t >= 1.0f)
    return 1.0f;

  switch (ease) {
  case CHEESE_EASE_IN_QUAD:
    return t * t;
  case CHEESE_EASE_OUT_QUAD:
    return 1.0f - (1.0f - t) * (1.0f - t);
  case CHEESE_EASE_IN_OUT_QUAD:
    return t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
  case CHEESE_EASE_IN_CUBIC:
    return t * t * t;
  case CHEESE_EASE_OUT_CUBIC: {
    f32 u = 1.0f - t;
    return 1.0f - u * u * u;
  }
  case CHEESE_EASE_IN_OUT_CUBIC:
    return t < 0.5f ? 4.0f * t * t * t
                    : 1.0f - 4.0f * (1.0f - t) * (1.0f - t) * (1.0f - t);
  case CHEESE_EASE_LINEAR:
  default:
    return t;
  }
}

void cheese_anim_f32_init(cheese_anim_f32_t *anim, f32 current, f32 speed) {
  if (!anim)
    return;

  *anim = (cheese_anim_f32_t){
      .current = current, .target = current, .from = current, .speed = speed};
}

void cheese_anim_f32_to(cheese_anim_f32_t *anim, f32 target) {
  if (!anim || anim->target == target)
    return;

  anim->target = target;
  if (anim->duration > 0.0f) {
    anim->from = anim->current;
    anim->elapsed = 0.0f;
  }
}

void cheese_anim_f32_transition(cheese_anim_f32_t *anim, f32 target,
                                f32 duration, cheese_ease_t ease) {
  if (!anim)
    return;

  anim->duration = duration > 0.0f ? duration : 0.0f;
  anim->ease = ease;
  anim->from = anim->current;
  anim->target = target;
  anim->elapsed = 0.0f;
}

b32 cheese_anim_f32_update(cheese_anim_f32_t *anim, f32 dt) {
  if (!anim)
    return false;

  if (anim->duration > 0.0f) {
    if (anim->elapsed >= anim->duration ||
        fabsf(anim->target - anim->from) < 0.0001f) {
      anim->current = anim->target;
      return false;
    }

    anim->elapsed += dt > 0.0f ? dt : 0.0f;
    f32 t = anim->elapsed / anim->duration;
    if (t >= 1.0f) {
      anim->current = anim->target;
      return false;
    }

    anim->current =
        f32_lerp(anim->from, anim->target, cheese_ease_apply(anim->ease, t));
    return true;
  }

  if (anim->speed <= 0.0f)
    return false;

  f32 delta = anim->target - anim->current;
  if (fabsf(delta) < 0.0001f) {
    anim->current = anim->target;
    return false;
  }

  anim->current += delta * (1.0f - expf(-anim->speed * dt));

  if (fabsf(anim->target - anim->current) < 0.0001f) {
    anim->current = anim->target;
    return false;
  }
  return true;
}

b32 cheese_anim_f32_tick(cheese_t *cheese, cheese_anim_f32_t *anim, f32 dt) {
  b32 moving = cheese_anim_f32_update(anim, dt);
  if (moving && cheese)
    cheese_request_frame(cheese);

  return moving;
}

void cheese_anim_color_init(cheese_anim_color_t *anim, cheese_color_t current,
                            f32 speed) {
  if (!anim)
    return;

  *anim = (cheese_anim_color_t){
      .from = current,
      .to = current,
      .current = current,
      .progress = {.current = 1.0f,
                   .target = 1.0f,
                   .from = 1.0f,
                   .speed = speed},
  };
}

void cheese_anim_color_to(cheese_anim_color_t *anim, cheese_color_t target) {
  if (!anim || anim->to == target)
    return;

  anim->from = anim->current;
  anim->to = target;
  anim->progress.current = 0.0f;
  anim->progress.target = 1.0f;
  anim->progress.from = 0.0f;
  anim->progress.elapsed = 0.0f;
}

void cheese_anim_color_transition(cheese_anim_color_t *anim,
                                  cheese_color_t target, f32 duration,
                                  cheese_ease_t ease) {
  if (!anim)
    return;

  anim->progress.duration = duration > 0.0f ? duration : 0.0f;
  anim->progress.ease = ease;
  anim->from = anim->current;
  anim->to = target;
  anim->progress.current = 0.0f;
  anim->progress.target = 1.0f;
  anim->progress.from = 0.0f;
  anim->progress.elapsed = 0.0f;
}

b32 cheese_anim_color_update(cheese_anim_color_t *anim, f32 dt) {
  if (!anim)
    return false;

  b32 moving = cheese_anim_f32_update(&anim->progress, dt);
  anim->current =
      cheese_color_lerp(anim->from, anim->to, anim->progress.current);
  return moving;
}

b32 cheese_anim_color_tick(cheese_t *cheese, cheese_anim_color_t *anim,
                           f32 dt) {
  b32 moving = cheese_anim_color_update(anim, dt);
  if (moving && cheese)
    cheese_request_frame(cheese);

  return moving;
}

void cheese_anim_transform_init(cheese_anim_transform_t *anim,
                                cheese_transform_t current, f32 speed) {
  if (!anim)
    return;

  *anim = (cheese_anim_transform_t){
      .from = current,
      .to = current,
      .current = current,
      .progress = {.current = 1.0f,
                   .target = 1.0f,
                   .from = 1.0f,
                   .speed = speed},
  };
}

void cheese_anim_transform_to(cheese_anim_transform_t *anim,
                              cheese_transform_t target) {
  if (!anim || cheese_anim_transform_same(anim->to, target))
    return;

  anim->from = anim->current;
  anim->to = target;
  anim->progress.current = 0.0f;
  anim->progress.target = 1.0f;
  anim->progress.from = 0.0f;
  anim->progress.elapsed = 0.0f;
}

void cheese_anim_transform_transition(cheese_anim_transform_t *anim,
                                      cheese_transform_t target, f32 duration,
                                      cheese_ease_t ease) {
  if (!anim)
    return;

  anim->progress.duration = duration > 0.0f ? duration : 0.0f;
  anim->progress.ease = ease;
  anim->from = anim->current;
  anim->to = target;
  anim->progress.current = 0.0f;
  anim->progress.target = 1.0f;
  anim->progress.from = 0.0f;
  anim->progress.elapsed = 0.0f;
}

b32 cheese_anim_transform_update(cheese_anim_transform_t *anim, f32 dt) {
  if (!anim)
    return false;

  b32 moving = cheese_anim_f32_update(&anim->progress, dt);
  anim->current =
      cheese_anim_transform_lerp(anim->from, anim->to, anim->progress.current);
  return moving;
}

b32 cheese_anim_transform_tick(cheese_t *cheese, cheese_anim_transform_t *anim,
                               f32 dt) {
  b32 moving = cheese_anim_transform_update(anim, dt);
  if (moving && cheese)
    cheese_request_frame(cheese);

  return moving;
}

cheese_color_t cheese_color_lerp(cheese_color_t from, cheese_color_t to,
                                 f32 t) {
  if (t <= 0.0f)
    return from;
  if (t >= 1.0f)
    return to;

  u8 a0 = (from >> 24) & 0xFF, r0 = (from >> 16) & 0xFF,
     g0 = (from >> 8) & 0xFF, b0 = from & 0xFF;
  u8 a1 = (to >> 24) & 0xFF, r1 = (to >> 16) & 0xFF, g1 = (to >> 8) & 0xFF,
     b1 = to & 0xFF;

  u8 a = (u8)f32_lerp((f32)a0, (f32)a1, t);
  u8 r = (u8)f32_lerp((f32)r0, (f32)r1, t);
  u8 g = (u8)f32_lerp((f32)g0, (f32)g1, t);
  u8 b = (u8)f32_lerp((f32)b0, (f32)b1, t);

  return (a << 24) | (r << 16) | (g << 8) | b;
}

void cheese_anim_state_init(cheese_anim_state_t *state, arena_t *arena) {
  if (!state)
    return;

  *state = (cheese_anim_state_t){0};
  state->arena = arena;
}

cheese_anim_state_t *cheese_anim_state_new(arena_t *arena) {
  if (!arena)
    return null;

  cheese_anim_state_t *state =
      arena_alloc_zeroed(arena, cheese_anim_state_t, 1);

  cheese_anim_state_init(state, arena);
  return state;
}

void cheese_anim_state_begin(cheese_anim_state_t *state) {
  if (!state)
    return;

  state->epoch++;
  if (state->epoch <= 1)
    return;

  u64 keep = state->epoch - 1;
  u32 live = 0;
  for (u32 i = 0; i < state->count; i++)
    if (state->channels[i].epoch >= keep)
      state->channels[live++] = state->channels[i];

  state->count = live;
}

cheese_anim_f32_t *cheese_anim_state_f32(cheese_anim_state_t *state,
                                         const cstr *name) {
  cheese_anim_channel_t *channel =
      cheese_anim_state_channel(state, name, CHEESE_ANIM_CHANNEL_F32, null);

  return channel ? &channel->f32 : null;
}

cheese_anim_f32_t *cheese_anim_state_f32_init(cheese_anim_state_t *state,
                                              const cstr *name, f32 current,
                                              f32 speed) {
  b32 created = false;
  cheese_anim_channel_t *channel =
      cheese_anim_state_channel(state, name, CHEESE_ANIM_CHANNEL_F32, &created);

  if (!channel)
    return null;
  if (created)
    cheese_anim_f32_init(&channel->f32, current, speed);

  return &channel->f32;
}

cheese_anim_color_t *cheese_anim_state_color(cheese_anim_state_t *state,
                                             const cstr *name) {
  cheese_anim_channel_t *channel =
      cheese_anim_state_channel(state, name, CHEESE_ANIM_CHANNEL_COLOR, null);

  return channel ? &channel->color : null;
}

cheese_anim_color_t *cheese_anim_state_color_init(cheese_anim_state_t *state,
                                                  const cstr *name,
                                                  cheese_color_t current,
                                                  f32 speed) {
  b32 created = false;
  cheese_anim_channel_t *channel = cheese_anim_state_channel(
      state, name, CHEESE_ANIM_CHANNEL_COLOR, &created);

  if (!channel)
    return null;
  if (created)
    cheese_anim_color_init(&channel->color, current, speed);

  return &channel->color;
}

cheese_anim_transform_t *cheese_anim_state_transform(cheese_anim_state_t *state,
                                                     const cstr *name) {
  cheese_anim_channel_t *channel = cheese_anim_state_channel(
      state, name, CHEESE_ANIM_CHANNEL_TRANSFORM, null);

  return channel ? &channel->transform : null;
}

cheese_anim_transform_t *
cheese_anim_state_transform_init(cheese_anim_state_t *state, const cstr *name,
                                 cheese_transform_t current, f32 speed) {
  b32 created = false;
  cheese_anim_channel_t *channel = cheese_anim_state_channel(
      state, name, CHEESE_ANIM_CHANNEL_TRANSFORM, &created);
  if (!channel)
    return null;
  if (created)
    cheese_anim_transform_init(&channel->transform, current, speed);
  return &channel->transform;
}

void *cheese_anim_state_custom(cheese_anim_state_t *state, const cstr *name,
                               u32 size, cheese_anim_custom_update_fn update) {
  if (!state || !state->arena || !name || !*name)
    return null;

  cheese_anim_channel_t *channel = cheese_anim_state_find(state, name);
  if (channel) {
    if (channel->kind != CHEESE_ANIM_CHANNEL_CUSTOM) {
      cheese_log_error("cheese_anim_state: '%s' is already a different channel",
                       name);
      return null;
    }
  } else {
    if (size == 0 || !update)
      return null;

    channel = cheese_anim_state_channel(state, name, CHEESE_ANIM_CHANNEL_CUSTOM,
                                        null);
    if (!channel)
      return null;
  }

  channel->epoch = state->epoch;
  if (channel->custom.value)
    return channel->custom.value;

  if (size == 0 || !update)
    return null;

  channel->custom.value = arena_alloc_zeroed(state->arena, u8, size);
  channel->custom.update = update;
  return channel->custom.value;
}

b32 cheese_anim_state_tick(cheese_t *cheese, cheese_anim_state_t *state,
                           f32 dt) {
  if (!state)
    return false;

  b32 moving = false;
  for (u32 i = 0; i < state->count; i++) {
    cheese_anim_channel_t *channel = &state->channels[i];
    switch (channel->kind) {
    case CHEESE_ANIM_CHANNEL_F32:
      if (cheese_anim_f32_update(&channel->f32, dt))
        moving = true;
      break;
    case CHEESE_ANIM_CHANNEL_COLOR:
      if (cheese_anim_color_update(&channel->color, dt))
        moving = true;
      break;
    case CHEESE_ANIM_CHANNEL_TRANSFORM:
      if (cheese_anim_transform_update(&channel->transform, dt))
        moving = true;
      break;
    case CHEESE_ANIM_CHANNEL_CUSTOM:
      if (channel->custom.update &&
          channel->custom.update(cheese, channel->custom.value, dt))
        moving = true;
      break;
    }
  }

  if (moving && cheese)
    cheese_request_frame(cheese);

  return moving;
}
