/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include "examples/animations.h"

/***********************************/

static void stub(void *userdata) { (void)userdata; }

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

static cheese_anim_palette_t g_palette;

static const cheese_theme_t *tick(cheese_t *cheese, arena_t *arena, f32 dt) {
  cheese_input_t input = {.mouse_x = 0.0f, .mouse_y = 0.0f};
  cheese_begin(cheese, arena, null, &g_renderer, input, dt);
  const cheese_theme_t *theme = cheese_anim_palette_tick(cheese, &g_palette);
  cheese_end(cheese);
  return theme;
}

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  cheese_theme_t dark = cheese_theme_dark();
  cheese_theme_t light = cheese_theme_light();

  cheese_anim_palette_init(&g_palette, &dark, &light, 0.2f, CHEESE_EASE_LINEAR);
  assert(g_palette.current.background == dark.background &&
         "init starts on the dark palette");
  assert(cheese_anim_palette_at(&g_palette, true) == &g_palette.light &&
         "the light palette is reachable instantly");

  cheese_clear_frame_needed(&cheese);
  assert(tick(&cheese, arena, 0.1f)->background == dark.background &&
         "a settled palette stays dark");
  assert(!cheese_needs_frame(&cheese) && "a settled palette does not wake");

  cheese_anim_palette_set(&g_palette, true);
  assert(tick(&cheese, arena, 0.1f)->background ==
             cheese_color_lerp(dark.background, light.background, 0.5f) &&
         "halfway through the crossfade blends the palettes");
  assert(cheese_needs_frame(&cheese) && "a moving palette wakes a frame");

  cheese_anim_palette_set(&g_palette, true);
  assert(tick(&cheese, arena, 0.1f)->background == light.background &&
         "the crossfade completes on the light palette");

  cheese_clear_frame_needed(&cheese);
  assert(tick(&cheese, arena, 0.1f)->background == light.background &&
         "a settled light palette stays light");
  assert(!cheese_needs_frame(&cheese) &&
         "a settled light palette does not wake");

  cheese_anim_palette_set(&g_palette, false);
  for (u32 i = 0; i < 4; i++)
    tick(&cheese, arena, 0.1f);
  assert(tick(&cheese, arena, 0.1f)->background == dark.background &&
         "the crossfade returns to dark");

  assert(cheese_anim_palette_at(&g_palette, false) == &g_palette.dark &&
         "the dark palette is reachable instantly");
  assert(cheese_anim_palette_at(null, true) == null &&
         "a null palette has no instant theme");

  cheese_anim_palette_init(null, &dark, &light, 0.2f, CHEESE_EASE_LINEAR);
  cheese_anim_palette_set(null, true);
  assert(cheese_anim_palette_tick(null, &g_palette) == null &&
         "a null cheese has no theme");
  assert(cheese_anim_palette_tick(&cheese, null) == null &&
         "a null palette has no theme");

  return 0;
}
