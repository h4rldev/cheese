/***********************************/

#include <assert.h>
#include <malloc.h>
#include <stdio.h>

#include <SDL3/SDL.h>

#include <htils/arena.h>
#include <htils/atomic_types.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include <renderers/sdl3.h>

/***********************************/

static atomic_size_t sdl_live;

/***********************************/

/** @brief Allocate a block and add it to the SDL live total. */
static void *count_malloc(size_t n) {
  void *p = malloc(n);
  if (p)
    atomic_fetch_add(&sdl_live, malloc_usable_size(p));
  return p;
}

//
//
//

/** @brief Allocate a zeroed block and add it to the SDL live total. */
static void *count_calloc(size_t n, size_t size) {
  void *p = calloc(n, size);
  if (p)
    atomic_fetch_add(&sdl_live, malloc_usable_size(p));
  return p;
}

//
//
//

/** @brief Resize a block and keep the SDL live total in step. */
static void *count_realloc(void *old, size_t n) {
  if (old)
    atomic_fetch_sub(&sdl_live, malloc_usable_size(old));
  void *p = realloc(old, n);
  if (p)
    atomic_fetch_add(&sdl_live, malloc_usable_size(p));
  return p;
}

//
//
//

/** @brief Free a block and drop it from the SDL live total. */
static void count_free(void *p) {
  if (p)
    atomic_fetch_sub(&sdl_live, malloc_usable_size(p));
  free(p);
}

//
//
//

/**
 * @brief Draw one frame that pushes a plain and a rounded clip at the same
 * depth, alternating by frame parity.
 *
 * @details The SDL backends cache one rounded-clip render target per clip
 * depth and destroy it only when the output size changes. A plain clip push
 * must not drop that cache handle: alternating the clip kind at one depth makes
 * a backend that does so allocate a fresh full-output target every two frames.
 *
 * @param cheese The cheese context.
 * @param frame_arena The frame arena, cleared at the end of the frame.
 * @param renderer The SDL3 renderer vtable.
 * @param frame The frame index; its low bit selects the clip kind.
 */
static void draw_frame(cheese_t *cheese, arena_t *frame_arena,
                       cheese_renderer_t *renderer, u32 frame) {
  cheese_input_t input = {
      .window_w = 800.0f, .window_h = 600.0f, .content_scale = 1.0f};
  cheese_corners_t radius = {
      .top_left = 8, .top_right = 8, .bottom_left = 8, .bottom_right = 8};

  cheese_begin(cheese, frame_arena, null, renderer, input, 0.016f);

  cheese_push_clip(cheese, 0, 0, 800, 600);
  if (frame & 1u) {
    cheese_push_clip_rounded(cheese, 40, 40, 320, 240, radius);
  } else {
    cheese_push_clip(cheese, 40, 40, 320, 240);
  }
  cheese_draw_rect(cheese, (cheese_corners_t){0}, 50, 50, 100, 100,
                   cheese_gradient_solid(0xFF335577u));
  cheese_pop_clip(cheese);
  cheese_pop_clip(cheese);

  cheese_end(cheese);
  arena_clear(frame_arena);
}

/***********************************/

int main(void) {
  SDL_SetMemoryFunctions(count_malloc, count_calloc, count_realloc, count_free);
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  assert(SDL_Init(SDL_INIT_VIDEO));

  SDL_Surface *surface = SDL_CreateSurface(800, 600, SDL_PIXELFORMAT_ARGB8888);
  assert(surface);
  SDL_Renderer *sdl = SDL_CreateSoftwareRenderer(surface);
  assert(sdl);

  arena_t *arena = arena_new(MiB(64), MiB(1));
  arena_t *frame_arena = arena_new(MiB(64), MiB(1));
  cheese_t cheese = cheese_default(arena);
  cheese_renderer_t renderer = cheese_create_sdl3_renderer(sdl, arena);

  for (u32 frame = 0; frame < 64; frame++) {
    draw_frame(&cheese, frame_arena, &renderer, frame);
  }

  size_t warm = atomic_load(&sdl_live);
  assert(warm >= 800u * 600u * 4u &&
         "a rounded clip allocates a full-output target");

  for (u32 frame = 64; frame < 264; frame++) {
    draw_frame(&cheese, frame_arena, &renderer, frame);
  }

  size_t after = atomic_load(&sdl_live);
  printf("sdl live: warm %zu KiB, after 200 frames %zu KiB\n", warm / 1024,
         after / 1024);
  assert(after - warm < 64u * 1024u &&
         "settled: no SDL allocation per rendered frame");

  return 0;
}
