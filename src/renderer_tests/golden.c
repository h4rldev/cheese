/***********************************/

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese.h>

#include <renderers/sdl3.h>

#include "../examples/apps/app.h"

/***********************************/

#define GOLDEN_RECORD "golden.txt"
#define GOLDEN_FONT                                                            \
  "/run/current-system/sw/share/X11/fonts/MapleMono-CN-Regular.ttf"
#define GOLDEN_FRAMES 3
#define GOLDEN_MOUSE (-1000.0f)

typedef void (*golden_custom_fn)(cheese_t *cheese, cheese_font_t *font);

typedef struct {
  const cstr *name;
  i32 width;
  i32 height;
  const cstr *app; /**< Registered app to drive, or null for @c custom. */
  golden_custom_fn custom; /**< Custom scene, used when @c app is null. */
} golden_scene_t;

//
//
//

/**
 * @brief Build a path to a file that sits next to this source file.
 *
 * @details conjure compiles with the absolute source path, so the harness does
 * not depend on the test runner's working directory.
 *
 * @param out Receives the joined path.
 * @param size Capacity of @p out.
 * @param leaf The file name beside this source.
 */
static void golden_path(cstr *out, u64 size, const cstr *leaf) {
  snprintf(out, size, "%s", __FILE__);
  cstr *slash = strrchr(out, '/');
  if (slash) {
    slash[1] = '\0';
  } else {
    snprintf(out, size, ".");
    strncat(out, "/", size - strlen(out) - 1);
  }
  strncat(out, leaf, size - strlen(out) - 1);
}

//
//
//

/**
 * @brief Draw a frame that exercises renderer paths the gallery does not:
 * gradients, shadows, dashed borders, a focus ring, a rounded clip, and a
 * transform.
 *
 * @param cheese The cheese context.
 * @param font The font passed.
 */
static void golden_primitives(cheese_t *cheese, cheese_font_t *font) {
  cheese_draw_rect(cheese, (cheese_corners_t){0}, 0, 0, 320, 260,
                   cheese_gradient_solid(cheese_color_hex(0xFF12121A)));

  cheese_style_t style = cheese_style_new();
  cheese_style_set_bg_color(&style, cheese_color_hex(0xFF2B2930));
  cheese_style_set_corner_radius_uniform(&style, 10.0f);
  cheese_style_set_shadow_color(cheese, &style, cheese_color_hex(0xB0000000));
  cheese_style_set_shadow_blur(cheese, &style, 6.0f);
  cheese_style_set_shadow_offset(cheese, &style, 0.0f, 3.0f);
  cheese_draw_bg(cheese, &style, 16, 16, 130, 80, cheese_color_hex(0xFF2B2930),
                 0, 1.0f);

  cheese_gradient_t gradient = {
      cheese_color_hex(0xFFFF6AC1), cheese_color_hex(0xFF66D9EF),
      cheese_color_hex(0xFFA6E22E), cheese_color_hex(0xFFFD971F)};
  cheese_corners_t radius = {
      .top_left = 18, .top_right = 0, .bottom_left = 0, .bottom_right = 18};
  cheese_draw_rect(cheese, radius, 164, 16, 140, 62, gradient);

  cheese_style_t dashed = cheese_style_new();
  cheese_style_set_bg_color(&dashed, cheese_color_hex(0xFF2B2930));
  cheese_style_set_corner_radius_uniform(&dashed, 6.0f);
  cheese_style_prop_set_f32(cheese, &dashed, cheese->core_props.border_width,
                            2.0f);
  cheese_style_prop_set_color(cheese, &dashed, cheese->core_props.border_color,
                              cheese_color_hex(0xFFD0BCFF));
  cheese_style_prop_set_f32(cheese, &dashed, cheese->core_props.border_dash,
                            6.0f);
  cheese_style_prop_set_f32(cheese, &dashed, cheese->core_props.border_gap,
                            4.0f);
  cheese_draw_bg(cheese, &dashed, 16, 110, 130, 60,
                 cheese_color_hex(0xFF2B2930), 0, 1.0f);
  cheese_draw_border(cheese, &dashed, 16, 110, 130, 60);

  cheese_style_t ring = cheese_style_new();
  cheese_style_set_corner_radius_uniform(&ring, 8.0f);
  cheese_style_prop_set_f32(cheese, &ring, cheese->core_props.focus_ring_width,
                            3.0f);
  cheese_style_prop_set_f32(cheese, &ring, cheese->core_props.focus_ring_offset,
                            3.0f);
  cheese_style_prop_set_color(cheese, &ring,
                              cheese->core_props.focus_ring_color,
                              cheese_color_hex(0xFF66D9EF));
  cheese_draw_bg(cheese, &ring, 164, 110, 140, 60, cheese_color_hex(0xFF3A3A4A),
                 0, 1.0f);
  cheese_draw_focus_ring(cheese, &ring, 164, 110, 140, 60);

  cheese_push_clip_rounded(cheese, 16, 190, 200, 34,
                           (cheese_corners_t){.top_left = 17,
                                              .top_right = 17,
                                              .bottom_left = 17,
                                              .bottom_right = 17});
  cheese_draw_rect(cheese, (cheese_corners_t){0}, 0, 175, 250, 45,
                   cheese_gradient_solid(cheese_color_hex(0xFFF92672)));
  cheese_draw_rect(cheese, (cheese_corners_t){0}, 40, 195, 250, 45,
                   cheese_gradient_solid(cheese_color_hex(0xFFA6E22E)));
  cheese_pop_clip(cheese);

  cheese_push_transform(cheese, cheese_transform_translate(240, 200));
  cheese_push_transform(cheese, cheese_transform_rotate(0.4f));
  cheese_draw_rect(cheese, (cheese_corners_t){0}, 0, 0, 60, 24,
                   cheese_gradient_solid(cheese_color_hex(0xFFFD971F)));
  cheese_pop_transform(cheese);
  cheese_pop_transform(cheese);

  if (font)
    cheese_draw_text(cheese, 16, 240,
                     string_from_cstr(cheese->frame_arena, "golden"), font,
                     cheese_color_hex(0xFFE0E0E0), 1.0f);
}

//
//
//

/** @brief The scenes the harness renders, in golden-file order. */
static const golden_scene_t scenes[] = {
    {"gallery_wide", 1000, 700, "gallery", null},
    {"player", 1000, 700, "player", null},
    {"gallery_narrow", 533, 400, "gallery", null},
    {"clicker", 640, 480, "clicker", null},
    {"notes", 640, 480, "notes", null},
    {"files", 1000, 700, "files", null},
    {"settings", 720, 560, "settings", null},
    {"dashboard", 1000, 700, "dashboard", null},
    {"primitives", 320, 260, null, golden_primitives},
};

//
//
//

/**
 * @brief Hash a surface row by row, quantising each channel to four bits.
 *
 * @details Alpha is included. Quantising absorbs minor anti-aliasing and
 * rasteriser drift while a layout, color or clip change still moves the hash.
 *
 * @param surface The rendered surface.
 *
 * @return The FNV-1a 64 hash of the quantised pixels.
 */
static u64 golden_hash(const SDL_Surface *surface) {
  const u8 *pixels = surface->pixels;
  u64 hash = 1469598103934665603ull;
  for (i32 y = 0; y < surface->h; y++)
    for (i32 x = 0; x < surface->w * 4; x++) {
      hash ^= (u64)(pixels[y * surface->pitch + x] & 0xF0u);
      hash *= 1099511628211ull;
    }
  return hash;
}

//
//
//

/**
 * @brief Look up a scene's recorded hash.
 *
 * @param name The scene name.
 * @param out The recorded hash, untouched when the scene is absent.
 *
 * @return True when the scene has a recorded hash.
 */
static b32 golden_lookup(const cstr *name, u64 *out) {
  cstr path[1024];
  golden_path(path, sizeof(path), GOLDEN_RECORD);
  FILE *file = fopen(path, "r");
  if (!file)
    return false;

  cstr line[256];
  b32 found = false;
  while (fgets(line, sizeof(line), file)) {
    char scene[128];
    unsigned long long hash = 0;
    if (sscanf(line, "%127s 0x%llx", scene, &hash) == 2 &&
        strcmp(scene, name) == 0) {
      *out = (u64)hash;
      found = true;
      break;
    }
  }
  fclose(file);
  return found;
}

//
//
//

/**
 * @brief Render every scene and compare (or record) its hash.
 *
 * @details Set `CHEESE_GOLDEN_UPDATE=1` to rewrite the golden file. A mismatch
 * saves the rendered frame beside the source as
 * `golden_<scene>_actual.png` and makes the run fail.
 *
 * @return 0 when every scene matches, 1 otherwise.
 */
static i32 golden_run(cheese_renderer_t *renderer) {
  b32 update = getenv("CHEESE_GOLDEN_UPDATE") != null;
  cstr record_path[1024];
  golden_path(record_path, sizeof(record_path), GOLDEN_RECORD);
  FILE *record = update ? fopen(record_path, "w") : null;
  if (update && !record) {
    perror(record_path);
    return 1;
  }

  i32 failures = 0;
  for (u32 i = 0; i < (u32)(sizeof(scenes) / sizeof(scenes[0])); i++) {
    const golden_scene_t *scene = &scenes[i];
    const example_app_t *app = scene->app ? example_app_find(scene->app) : null;
    if (scene->app && strcmp(app->name, scene->app) != 0) {
      printf("golden: %s needs app '%s', which is not registered\n",
             scene->name, scene->app);
      failures++;
      continue;
    }
    SDL_Surface *surface = SDL_CreateSurface(scene->width, scene->height,
                                             SDL_PIXELFORMAT_ARGB8888);
    assert(surface);
    SDL_Renderer *sdl = SDL_CreateSoftwareRenderer(surface);
    assert(sdl);

    arena_t *scene_arena = arena_new(MiB(64), MiB(1));
    arena_t *frame_arena = arena_new(MiB(64), MiB(1));
    cheese_t cheese = cheese_default(scene_arena);
    *renderer = cheese_create_sdl3_renderer(sdl, scene_arena);

    cheese_font_t *font = cheese_load_font(
        renderer, scene_arena, string_from_cstr(scene_arena, GOLDEN_FONT), 20);
    assert(font);

    void *app_state = app ? app->init(cheese.store, scene_arena, font) : null;
    assert(app_state || !app);
    for (u32 frame = 0; frame < GOLDEN_FRAMES; frame++) {
      cheese_input_t input = {
          .window_w = (f32)scene->width,
          .window_h = (f32)scene->height,
          .content_scale = 1.0f,
          .mouse_x = GOLDEN_MOUSE,
          .mouse_y = GOLDEN_MOUSE,
      };
      cheese_begin(&cheese, frame_arena, font, renderer, input, 0.016f);
      if (app) {
        if (app->tick)
          app->tick(app_state, 0.016f);
        app->draw(&cheese, app_state);
      } else {
        scene->custom(&cheese, font);
      }
      cheese_end(&cheese);
      arena_clear(frame_arena);
    }

    arena_clear(frame_arena);

    SDL_Surface *rendered = SDL_RenderReadPixels(sdl, null);
    assert(rendered);
    u64 hash = golden_hash(rendered);

    if (app && app->destroy)
      app->destroy(&cheese, app_state);

    cheese_font_destroy(renderer, font);
    arena_free(frame_arena);
    arena_free(scene_arena);

    if (update) {
      fprintf(record, "%s 0x%016llx\n", scene->name, (unsigned long long)hash);
      printf("golden: %s 0x%016llx (recorded)\n", scene->name,
             (unsigned long long)hash);
    } else {
      u64 expected = 0;
      if (!golden_lookup(scene->name, &expected)) {
        printf("golden: %s missing from %s (record with "
               "CHEESE_GOLDEN_UPDATE=1)\n",
               scene->name, record_path);
        failures++;
      } else if (expected != hash) {
        cstr path[1024];
        cstr leaf[128];
        cstr slug[96] = {0};
        for (u32 c = 0; c < sizeof(slug) - 1 && scene->name[c]; c++)
          slug[c] = scene->name[c] == '/' ? '_' : scene->name[c];
        snprintf(leaf, sizeof(leaf), "golden_%s_actual.png", slug);
        golden_path(path, sizeof(path), leaf);
        SDL_SavePNG(rendered, path);
        printf("golden: %s 0x%016llx != 0x%016llx (wrote %s)\n", scene->name,
               (unsigned long long)hash, (unsigned long long)expected, path);
        failures++;
      } else {
        printf("golden: %s 0x%016llx ok\n", scene->name,
               (unsigned long long)hash);
      }
    }

    SDL_DestroySurface(rendered);
    SDL_DestroyRenderer(sdl);
    SDL_DestroySurface(surface);
  }

  if (record)
    fclose(record);
  return failures == 0 ? 0 : 1;
}

/***********************************/

int main(void) {
  if (access(GOLDEN_FONT, R_OK) != 0) {
    printf("golden: skipped, font missing (%s)\n", GOLDEN_FONT);
    return 0;
  }
  if (!cheese_font_system_init())
    return 1;

  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  assert(SDL_Init(SDL_INIT_VIDEO));

  cheese_renderer_t renderer = {0};
  i32 status = golden_run(&renderer);

  SDL_Quit();

  cheese_font_system_destroy();
  printf("golden: %s\n", status == 0 ? "ok" : "failed");
  return status;
}
