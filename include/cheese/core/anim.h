#ifndef CHEESE_CORE_ANIM_H
#define CHEESE_CORE_ANIM_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Apply an easing curve to a normalized time.
 * @details Clamps @c t to `0..1` before evaluating the curve. The linear curve
 * is the identity; the quad/cubic curves ease in, out, or both.
 *
 * @param ease The easing curve.
 * @param t Normalized time.
 *
 * @return The eased value in `0..1`.
 */
f32 cheese_ease_apply(cheese_ease_t ease, f32 t);

//
//
//

/**
 * @brief Initialise a scalar animation in exponential mode.
 * @details Sets @c current, @c target, and @c from to @p current and stores
 * @p speed. The timed fields are cleared. Use @ref cheese_anim_f32_to to move
 * toward another target, or @ref cheese_anim_f32_transition to switch to a
 * timed transition.
 *
 * @param anim The animation to initialise.
 * @param current The initial value; also the initial target.
 * @param speed Exponential approach rate in 1/s; <= 0 disables motion.
 */
void cheese_anim_f32_init(cheese_anim_f32_t *anim, f32 current, f32 speed);

//
//
//

/**
 * @brief Point an f32 animation at a new target.
 * @details A call with the existing target is a no-op. With @c duration > 0 a
 * target change restarts the timed transition from @c current; otherwise it
 * retargets the exponential approach.
 *
 * @param anim The animation.
 * @param target The value to approach.
 */
void cheese_anim_f32_to(cheese_anim_f32_t *anim, f32 target);

//
//
//

/**
 * @brief Start a timed f32 transition.
 * @details Configures the duration and easing and always starts from
 * @c current, even when @c target is unchanged. A non-positive @c duration
 * falls back to the exponential @c speed mode.
 *
 * @param anim The animation.
 * @param target The value to approach.
 * @param duration Seconds for the transition; <= 0 uses exponential mode.
 * @param ease The easing curve.
 */
void cheese_anim_f32_transition(cheese_anim_f32_t *anim, f32 target,
                                f32 duration, cheese_ease_t ease);

//
//
//

/**
 * @brief Advance an f32 animation.
 * @details Uses the timed `from..target` transition when @c duration > 0,
 * otherwise the exponential approach at @c speed. Snaps exactly on arrival.
 *
 * @param anim The animation.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled or invalid.
 */
b32 cheese_anim_f32_update(cheese_anim_f32_t *anim, f32 dt);

//
//
//

/**
 * @brief Advance an f32 animation and keep the frame loop awake while it runs.
 * @details Calls @ref cheese_anim_f32_update and, while the animation is still
 * moving, calls @ref cheese_request_frame so an immediate-mode host keeps
 * presenting frames without an input event. A settled animation does not wake
 * a frame.
 *
 * @param cheese The cheese context (for the frame request).
 * @param anim The animation.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled.
 *
 * @see cheese_anim_f32_update
 * @see cheese_request_frame
 */
b32 cheese_anim_f32_tick(cheese_t *cheese, cheese_anim_f32_t *anim, f32 dt);

//
//
//

/**
 * @brief Initialise a color animation in exponential mode.
 * @details Sets @c from, @c to, and @c current to @p current and starts the
 * progress clock settled at 1 with @p speed. Use @ref cheese_anim_color_to to
 * move toward another color, or @ref cheese_anim_color_transition to switch to
 * a timed transition.
 *
 * @param anim The animation to initialise.
 * @param current The initial color; also the initial target.
 * @param speed Exponential approach rate in 1/s; <= 0 disables motion.
 */
void cheese_anim_color_init(cheese_anim_color_t *anim, cheese_color_t current,
                            f32 speed);

//
//
//

/**
 * @brief Point a color animation at a new target.
 * @details A call with the existing target is a no-op. The transition uses the
 * @c progress clock's configured duration/ease (or its exponential speed when
 * @c progress.duration is <= 0).
 *
 * @param anim The animation.
 * @param target The color to approach.
 */
void cheese_anim_color_to(cheese_anim_color_t *anim, cheese_color_t target);

//
//
//

/**
 * @brief Start a timed color transition.
 * @details Configures the progress clock's duration/ease and always starts
 * from @c current, even when @c target is unchanged.
 *
 * @param anim The animation.
 * @param target The color to approach.
 * @param duration Seconds for the transition; <= 0 uses exponential mode.
 * @param ease The easing curve.
 */
void cheese_anim_color_transition(cheese_anim_color_t *anim,
                                  cheese_color_t target, f32 duration,
                                  cheese_ease_t ease);

//
//
//

/**
 * @brief Advance a color animation.
 *
 * @param anim The animation.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled or invalid.
 */
b32 cheese_anim_color_update(cheese_anim_color_t *anim, f32 dt);

//
//
//

/**
 * @brief Advance a color animation and keep the frame loop awake while it
 * runs.
 *
 * @param cheese The cheese context (for the frame request).
 * @param anim The animation.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled.
 */
b32 cheese_anim_color_tick(cheese_t *cheese, cheese_anim_color_t *anim, f32 dt);

//
//
//

/**
 * @brief Initialise a transform animation in exponential mode.
 * @details Sets @c from, @c to, and @c current to @p current and starts the
 * progress clock settled at 1 with @p speed. Use @ref cheese_anim_transform_to
 * to move toward another transform, or @ref cheese_anim_transform_transition
 * to switch to a timed transition.
 *
 * @param anim The animation to initialise.
 * @param current The initial transform; also the initial target.
 * @param speed Exponential approach rate in 1/s; <= 0 disables motion.
 */
void cheese_anim_transform_init(cheese_anim_transform_t *anim,
                                cheese_transform_t current, f32 speed);

//
//
//

/**
 * @brief Point a transform animation at a new target.
 * @details A call with the existing target is a no-op. The six affine
 * components are interpolated by the @c progress clock.
 *
 * @param anim The animation.
 * @param target The transform to approach.
 */
void cheese_anim_transform_to(cheese_anim_transform_t *anim,
                              cheese_transform_t target);

//
//
//

/**
 * @brief Start a timed transform transition.
 * @details Configures the progress clock's duration/ease and always starts
 * from @c current, even when @c target is unchanged.
 *
 * @param anim The animation.
 * @param target The transform to approach.
 * @param duration Seconds for the transition; <= 0 uses exponential mode.
 * @param ease The easing curve.
 */
void cheese_anim_transform_transition(cheese_anim_transform_t *anim,
                                      cheese_transform_t target, f32 duration,
                                      cheese_ease_t ease);

//
//
//

/**
 * @brief Advance a transform animation.
 *
 * @param anim The animation.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled or invalid.
 */
b32 cheese_anim_transform_update(cheese_anim_transform_t *anim, f32 dt);

//
//
//

/**
 * @brief Advance a transform animation and keep the frame loop awake while it
 * runs.
 *
 * @param cheese The cheese context (for the frame request).
 * @param anim The animation.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled.
 */
b32 cheese_anim_transform_tick(cheese_t *cheese, cheese_anim_transform_t *anim,
                               f32 dt);

//
//
//

/**
 * @brief Linearly interpolate between two colors, alpha included.
 *
 * @param from The color at @c t <= 0.
 * @param to The color at @c t >= 1.
 * @param t The interpolation factor, clamped to `0..1`.
 *
 * @return The interpolated color.
 */
cheese_color_t cheese_color_lerp(cheese_color_t from, cheese_color_t to, f32 t);

//
//
//

/**
 * @brief Initialize a caller-owned animation state.
 * @details The state starts empty. All channels, names and custom payloads are
 * allocated from @c arena, which must outlive the state.
 *
 * @param state The state to initialize.
 * @param arena The persistent arena used for channel storage.
 */
void cheese_anim_state_init(cheese_anim_state_t *state, arena_t *arena);

//
//
//

/**
 * @brief Allocate and initialize an animation state from @c arena.
 *
 * @param arena The persistent arena used for the state and its channels.
 *
 * @return The new state, or null when @c arena is null.
 */
cheese_anim_state_t *cheese_anim_state_new(arena_t *arena);

//
//
//

/**
 * @brief Begin an animation-state fram and prune channels not requested in the
 * previous frame.
 * @details Call once per frame before requesting channels. The first call only
 * advances the epoch. Later calls drop every channel whose epoch is older than
 * the previous frame, so a state whose channel names come from transient
 * effects stays bounded. A channel requested during the previous frame is kept
 * even when it is not requested yet this frame; skip the call to keep every
 * channel forever.
 *
 * Every get-or-create call stamps the returned channel with the current epoch.
 * Pruning reuses the channel slots; the arena still owns the old names and
 * custom payloads, so a pruned name creates a fresh animator when requested
 * again.
 *
 * @param state The animation state.
 *
 * @see cheese_anim_state_f32
 * @see cheese_anim_state_custom
 */
void cheese_anim_state_begin(cheese_anim_state_t *state);

//
//
//

/**
 * @brief Get or create a scalar animation channel.
 * @details Names are namespaced (`"button/hover"`). Requesting an existing
 * channel with a different kind logs an error and returns null.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 *
 * @return The channel animator, or null on invalid input or kind mismatch.
 */
cheese_anim_f32_t *cheese_anim_state_f32(cheese_anim_state_t *state,
                                         const cstr *name);

//
//
//

/**
 * @brief Get or create a configured scalar animation channel.
 * @details On first creation the channel is initialised with
 * @ref cheese_anim_f32_init at @p current and @p speed. An existing channel is
 * returned unchanged, so this is safe to call every frame. Names are namespaced
 * (`"button/hover"`); requesting an existing channel with a different kind
 * logs an error and returns null.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 * @param current The initial value; also the initial target.
 * @param speed Exponential approach rate in 1/s; <= 0 disables motion.
 *
 * @return The channel animator, or null on invalid input or kind mismatch.
 */
cheese_anim_f32_t *cheese_anim_state_f32_init(cheese_anim_state_t *state,
                                              const cstr *name, f32 current,
                                              f32 speed);

//
//
//

/**
 * @brief Get or create a color animation channel.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 *
 * @return The channel animator, or null on invalid input or kind mismatch.
 */
cheese_anim_color_t *cheese_anim_state_color(cheese_anim_state_t *state,
                                             const cstr *name);

//
//
//

/**
 * @brief Get or create a configured color animation channel.
 * @details On first creation the channel is initialised with
 * @ref cheese_anim_color_init at @p current and @p speed. An existing channel
 * is returned unchanged, so this is safe to call every frame. Names are
 * namespaced and kind mismatches log an error and return null.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 * @param current The initial color; also the initial target.
 * @param speed Exponential approach rate in 1/s; <= 0 disables motion.
 *
 * @return The channel animator, or null on invalid input or kind mismatch.
 */
cheese_anim_color_t *cheese_anim_state_color_init(cheese_anim_state_t *state,
                                                  const cstr *name,
                                                  cheese_color_t current,
                                                  f32 speed);

//
//
//

/**
 * @brief Get or create a transform animation channel.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 *
 * @return The channel animator, or null on invalid input or kind mismatch.
 */
cheese_anim_transform_t *cheese_anim_state_transform(cheese_anim_state_t *state,
                                                     const cstr *name);

//
//
//

/**
 * @brief Get or create a configured transform animation channel.
 * @details On first creation the channel is initialised with
 * @ref cheese_anim_transform_init at @p current and @p speed. An existing
 * channel is returned unchanged, so this is safe to call every frame. Names
 * are namespaced and kind mismatches log an error and return null.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 * @param current The initial transform; also the initial target.
 * @param speed Exponential approach rate in 1/s; <= 0 disables motion.
 *
 * @return The channel animator, or null on invalid input or kind mismatch.
 */
cheese_anim_transform_t *
cheese_anim_state_transform_init(cheese_anim_state_t *state, const cstr *name,
                                 cheese_transform_t current, f32 speed);

//
//
//

/**
 * @brief Get or create a custom animation channel.
 * @details On first creation, @c size bytes are allocated zeroed from the
 * state's arena. The callback is stored with the channel and called by
 * @ref cheese_anim_state_tick. Subsequent calls return the same payload and
 * ignore @c size and @c update.
 *
 * @param state The animation state.
 * @param name The namespaced channel name.
 * @param size The custom payload size in bytes; must be greater than 0.
 * @param update The custom update callback; must not be null.
 *
 * @return The custom payload, or null on invalid input or kind mismatch.
 */
void *cheese_anim_state_custom(cheese_anim_state_t *state, const cstr *name,
                               u32 size, cheese_anim_custom_update_fn update);

//
//
//

/**
 * @brief Advance every channel in an animation state.
 * @details Calls the matching @c _update function for each channel; when any
 * channel is still moving, requests one frame from @c cheese. Call once per
 * frame after setting targets.
 *
 * @param cheese The cheese context (for the frame request), or null for
 * pure math.
 * @param state The animation state.
 * @param dt Seconds since the last update.
 *
 * @return True while any channel is still moving.
 */
b32 cheese_anim_state_tick(cheese_t *cheese, cheese_anim_state_t *state,
                           f32 dt);

#endif // !CHEESE_CORE_ANIM_H
