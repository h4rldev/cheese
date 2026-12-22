/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/render/draw.h>

#include <cheese/widgets/image.h>

/***********************************/

static u32 g_last_id;
static f32 g_dx, g_dy, g_dw, g_dh;
static u32 g_draws;
static u32 g_clips;
static u32 g_destroyed;
static u32 g_filter_id;
static cheese_texture_filter_t g_filter;
static b32 g_mipmaps;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static b32 approx(f32 a, f32 b) {
  f32 d = a - b;
  return (d < 0.0f ? -d : d) < 0.01f;
}

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}

//
//
//

static void stub_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                         u32 texture_id, cheese_color_t color) {
  (void)userdata;
  (void)color;
  g_last_id = texture_id;
  g_dx = x;
  g_dy = y;
  g_dw = w;
  g_dh = h;
  g_draws++;
}

//
//
//

static i32 stub_create(void *userdata, u32 width, u32 height,
                       cheese_texture_format_t format, const u8 *data,
                       b32 mipmaps) {
  (void)userdata;
  (void)width;
  (void)height;
  (void)format;
  (void)data;
  g_mipmaps = mipmaps;
  return 7;
}

//
//
//

static void stub_destroy(void *userdata, u32 texture_id) {
  (void)userdata;
  g_destroyed = texture_id;
}

//
//
//

static void stub_filter(void *userdata, u32 texture_id,
                        cheese_texture_filter_t filter) {
  (void)userdata;
  g_filter_id = texture_id;
  g_filter = filter;
}

//
//
//

static void stub_push_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  g_clips++;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_texture = stub_texture,
    .push_clip = stub_push_clip,
    .pop_clip = stub,
    .create_texture = stub_create,
    .set_texture_filter = stub_filter,
    .delete_texture = stub_destroy,
};

static void begin(cheese_t *cheese, arena_t *arena) {
  cheese_begin(cheese, arena, null, &g_renderer, (cheese_input_t){0}, 0.016f);
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  u8 pixels[4] = {0};

  begin(&cheese, arena);
  cheese_texture_filter_t point = cheese_texture_filter_point();
  assert(point.min_filter == CHEESE_TEXTURE_FILTER_POINT &&
         point.mag_filter == CHEESE_TEXTURE_FILTER_POINT &&
         point.mip_filter == CHEESE_TEXTURE_MIP_NONE &&
         point.anisotropy == 0 &&
         "the point filter requests no mips or anisotropy");
  assert(cheese_texture_filter_linear().mip_filter == CHEESE_TEXTURE_MIP_NONE &&
         "the linear filter requests no mip chain");
  cheese_texture_filter_t trilinear = cheese_texture_filter_trilinear();
  assert(trilinear.min_filter == CHEESE_TEXTURE_FILTER_LINEAR &&
         trilinear.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR &&
         trilinear.mip_filter == CHEESE_TEXTURE_MIP_LINEAR &&
         "the trilinear filter selects linear mip blending");

  cheese_texture_t texture =
      cheese_texture_upload(&cheese, 100, 50, pixels, point);
  assert(texture.id == 7 && texture.width == 100 && texture.height == 50 &&
         "upload wraps create_texture");
  assert(!g_mipmaps && "upload without mips asks for no chain");
  assert(g_filter_id == 7 && g_filter.min_filter == point.min_filter &&
         g_filter.mip_filter == point.mip_filter &&
         "upload installs the initial filter");
  cheese_texture_upload(&cheese, 10, 10, pixels, trilinear);
  assert(g_mipmaps && "upload forwards the mip request");
  assert(g_filter.mip_filter == CHEESE_TEXTURE_MIP_LINEAR &&
         "upload installs the mip filter");
  cheese_texture_filter_t anisotropic = cheese_texture_filter_linear();
  anisotropic.anisotropy = 8;
  cheese_texture_upload(&cheese, 4, 4, pixels, anisotropic);
  assert(!g_mipmaps && "anisotropy alone asks for no mip chain");
  assert(g_filter.anisotropy == 8 && "upload forwards anisotropy");

  cheese_texture_filter_t linear = cheese_texture_filter_linear();
  cheese_texture_set_filter(&cheese, texture, linear);
  assert(g_filter_id == 7 &&
         g_filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR &&
         g_filter.mag_filter == CHEESE_TEXTURE_FILTER_LINEAR &&
         "set_filter wraps the renderer slot");
  cheese_texture_set_filter(&cheese, (cheese_texture_t){0}, point);
  assert(g_filter.min_filter == CHEESE_TEXTURE_FILTER_LINEAR &&
         "an id of 0 does not reach the renderer");

  cheese_image(&cheese, null, (cheese_semantics_t){.key = "img"}, 0.0f, 0.0f,
               100.0f, 80.0f, texture, CHEESE_FIT_STRETCH, 0);
  assert(g_draws == 1 && g_last_id == 7 && "stretch draws the texture");
  assert(approx(g_dx, 0.0f) && approx(g_dy, 0.0f) && approx(g_dw, 100.0f) &&
         approx(g_dh, 80.0f) && "stretch fills the box");
  cheese_end(&cheese);

  begin(&cheese, arena);
  g_draws = 0;
  g_clips = 0;
  cheese_image(&cheese, null, (cheese_semantics_t){.key = "img"}, 0.0f, 0.0f,
               100.0f, 100.0f, texture, CHEESE_FIT_CONTAIN, 0);
  assert(approx(g_dw, 100.0f) && approx(g_dh, 50.0f) && approx(g_dx, 0.0f) &&
         approx(g_dy, 25.0f) && "contain letterboxes");
  assert(g_clips == 0 && "contain needs no clip");
  cheese_end(&cheese);

  begin(&cheese, arena);
  g_draws = 0;
  g_clips = 0;
  cheese_image(&cheese, null, (cheese_semantics_t){.key = "img"}, 0.0f, 0.0f,
               50.0f, 100.0f, texture, CHEESE_FIT_COVER, 0);
  assert(approx(g_dw, 200.0f) && approx(g_dh, 100.0f) && approx(g_dx, -75.0f) &&
         approx(g_dy, 0.0f) && "cover scales to fill");
  assert(g_clips == 1 && "cover clips to the box");
  cheese_end(&cheese);

  begin(&cheese, arena);
  g_draws = 0;
  g_clips = 0;
  cheese_style_t fit_style = cheese_style_new();
  cheese_image_set_fit(&cheese, &fit_style, CHEESE_FIT_COVER);
  cheese_push_style(&cheese, fit_style);
  cheese_image(&cheese, null, (cheese_semantics_t){.key = "img"}, 0.0f, 0.0f,
               50.0f, 100.0f, texture, CHEESE_FIT_STRETCH, 0);
  cheese_pop_style(&cheese);
  assert(approx(g_dw, 200.0f) && approx(g_dh, 100.0f) &&
         "the image/fit property overrides the argument");
  assert(g_clips == 1 && "the cover property clips to the box");
  cheese_end(&cheese);

  begin(&cheese, arena);
  g_draws = 0;
  g_clips = 0;
  cheese_style_t rounded = cheese_style_new();
  cheese_style_set_corner_radius_uniform(&rounded, 6.0f);
  cheese_push_style(&cheese, rounded);
  cheese_image(&cheese, null, (cheese_semantics_t){.key = "img"}, 0.0f, 0.0f,
               100.0f, 80.0f, texture, CHEESE_FIT_STRETCH, 0);
  cheese_pop_style(&cheese);
  assert(g_draws == 1 && g_clips == 1 &&
         "corner radius clips the image through the rounded clip seam");
  assert(approx(g_dw, 100.0f) && approx(g_dh, 80.0f) &&
         "rounded clipping keeps stretch geometry");
  cheese_end(&cheese);

  begin(&cheese, arena);
  g_draws = 0;
  cheese_image(&cheese, null, (cheese_semantics_t){.key = "img"}, 0.0f, 0.0f,
               50.0f, 50.0f, (cheese_texture_t){0}, CHEESE_FIT_STRETCH, 0);
  assert(g_draws == 0 && "no texture draws no quad");
  cheese_texture_destroy(&cheese, texture);
  cheese_end(&cheese);
  assert(g_destroyed == 7 && "destroy wraps delete_texture");

  arena_free(arena);
  return 0;
}
