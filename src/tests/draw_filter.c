/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include <cheese/core/init.h>
#include <cheese/render/draw.h>
#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

/***********************************/

static u32 g_lines;
static f32 g_line_x1;
static f32 g_line_y1;
static f32 g_line_thickness;
static cheese_color_t g_line_color;

static u32 g_arcs;
static cheese_color_t g_arc_color;

static u32 g_triangles;
static u32 g_triangle_count;
static cheese_color_t g_triangle_color;

static u32 g_textures;
static f32 g_texture_x;
static u32 g_texture_id;
static cheese_color_t g_texture_color;

static u32 g_updates;
static u32 g_update_id;
static i32 g_update_x, g_update_y;
static u32 g_update_w, g_update_h;

static u32 g_rects;
static f32 g_rect_x;
static f32 g_rect_y;
static f32 g_rect_radius;
static cheese_color_t g_rect_color;

static u32 g_gradients;
static f32 g_gradient_x;
static f32 g_gradient_y;
static f32 g_gradient_radius;
static cheese_color_t g_gradient_top_left;

static u32 g_calls;
static cheese_primitive_kind_t g_kind;
static cheese_color_t g_seen_color;
static f32 g_seen_x;
static f32 g_seen_y;
static f32 g_seen_time;

static b32 g_handle;
static b32 g_draw_replacement;

//
//
//

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)x2;
  (void)y2;
  g_lines++;
  g_line_x1 = x1;
  g_line_y1 = y1;
  g_line_thickness = thickness;
  g_line_color = color;
}

//
//
//

static void stub_arc(void *userdata, f32 cx, f32 cy, f32 radius,
                     f32 start_angle, f32 end_angle, f32 thickness,
                     cheese_color_t color) {
  (void)userdata;
  (void)cx;
  (void)cy;
  (void)radius;
  (void)start_angle;
  (void)end_angle;
  (void)thickness;
  g_arcs++;
  g_arc_color = color;
}

//
//
//

static void stub_triangles(void *userdata, const cheese_vertex_t *vertices,
                           u32 count) {
  (void)userdata;
  g_triangles++;
  g_triangle_count = count;
  g_triangle_color = count ? vertices[0].color : 0;
}

//
//
//

static void stub_texture(void *userdata, f32 x, f32 y, f32 w, f32 h,
                         u32 texture_id, cheese_color_t color) {
  (void)userdata;
  (void)y;
  (void)w;
  (void)h;
  g_textures++;
  g_texture_x = x;
  g_texture_id = texture_id;
  g_texture_color = color;
}

//
//
//

static void stub_update_texture(void *userdata, u32 texture_id, i32 x, i32 y,
                                u32 w, u32 h, const void *data, u64 data_size) {
  (void)userdata;
  (void)data;
  (void)data_size;
  g_updates++;
  g_update_id = texture_id;
  g_update_x = x;
  g_update_y = y;
  g_update_w = w;
  g_update_h = h;
}

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)w;
  (void)h;
  g_rects++;
  g_rect_x = x;
  g_rect_y = y;
  g_rect_radius = radius.top_left;
  g_rect_color = color;
}

//
//
//

static void stub_rect_gradient(void *userdata, cheese_corners_t radius, f32 x,
                               f32 y, f32 w, f32 h, cheese_gradient_t colors) {
  (void)userdata;
  (void)w;
  (void)h;
  g_gradients++;
  g_gradient_x = x;
  g_gradient_y = y;
  g_gradient_radius = radius.top_left;
  g_gradient_top_left = colors.top_left;
}

//
//
//

static b32 filter(cheese_t *cheese, cheese_primitive_t *primitive,
                  void *userdata) {
  (void)userdata;
  g_calls++;
  g_kind = primitive->kind;
  g_seen_time = cheese->time;

  switch (primitive->kind) {
  case CHEESE_PRIMITIVE_LINE:
    g_seen_color = primitive->line.color;
    g_seen_x = primitive->line.x1;
    g_seen_y = primitive->line.y1;
    primitive->line.color = 0xFF00FF00;
    primitive->line.y1 += 5.0f;
    if (g_handle) {
      if (g_draw_replacement)
        cheese_draw_line(cheese, 100.0f, 100.0f, 110.0f, 100.0f, 1.0f,
                         0xFFFFFFFF);
      return true;
    }
    break;

  case CHEESE_PRIMITIVE_ARC:
    g_seen_color = primitive->arc.color;
    primitive->arc.color = 0xFF00FF00;
    break;

  case CHEESE_PRIMITIVE_TRIANGLES:
    if (primitive->triangles.count)
      primitive->triangles.vertices[0].color = 0xFF00FF00;
    break;

  case CHEESE_PRIMITIVE_TEXTURE:
    g_seen_x = primitive->texture.x;
    primitive->texture.color = 0xFF00FF00;
    break;
  case CHEESE_PRIMITIVE_RECT:
    g_seen_color = primitive->rect.colors.top_left;
    g_seen_x = primitive->rect.x;
    primitive->rect.x += 2.0f;
    primitive->rect.colors.top_left = 0xFF00FF00;
    if (g_handle) {
      if (g_draw_replacement)
        cheese_draw_rect(cheese, (cheese_corners_t){0}, 200.0f, 200.0f, 10.0f,
                         10.0f, cheese_gradient_solid(0xFFFFFFFF));
      return true;
    }
    break;
  }

  return false;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_triangles = stub_triangles,
    .draw_texture = stub_texture,
    .update_texture_region = stub_update_texture,
    .draw_line = stub_line,
    .draw_arc = stub_arc,
    .draw_rect = stub_rect,
    .draw_rect_gradient = stub_rect_gradient,
};

//
//
//

static void reset(void) {
  g_lines = 0;
  g_line_x1 = 0.0f;
  g_line_y1 = 0.0f;
  g_line_thickness = 0.0f;
  g_line_color = 0;

  g_arcs = 0;
  g_arc_color = 0;

  g_triangles = 0;
  g_triangle_count = 0;
  g_triangle_color = 0;

  g_textures = 0;
  g_texture_x = 0.0f;
  g_texture_id = 0;
  g_texture_color = 0;

  g_updates = 0;
  g_update_id = 0;
  g_update_x = 0;
  g_update_y = 0;
  g_update_w = 0;
  g_update_h = 0;

  g_rects = 0;
  g_rect_x = 0.0f;
  g_rect_y = 0.0f;
  g_rect_radius = 0.0f;
  g_rect_color = 0;

  g_gradients = 0;
  g_gradient_x = 0.0f;
  g_gradient_y = 0.0f;
  g_gradient_radius = 0.0f;
  g_gradient_top_left = 0;

  g_calls = 0;
  g_kind = CHEESE_PRIMITIVE_LINE;
  g_seen_color = 0;
  g_seen_x = 0.0f;
  g_seen_y = 0.0f;
  g_seen_time = 0.0f;
  g_handle = false;
  g_draw_replacement = false;
}

//
//
//

static void begin(cheese_t *cheese, arena_t *arena, f32 scale) {
  cheese_input_t input = {0};
  input.content_scale = scale;
  cheese_begin(cheese, arena, null, &g_renderer, input, 0.5f);
  reset();
}

//
//
//

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(arena);

  {
    cheese_style_t style = cheese_style_new();
    cheese_prop_t value;
    begin(&cheese, arena, 1.0f);

    assert(
        !cheese_style_prop_get(&style, cheese.core_props.draw_filter, &value) &&
        "an absent draw filter is not present");

    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    assert(
        cheese_style_prop_get(&style, cheese.core_props.draw_filter, &value) &&
        value.kind == CHEESE_PROP_PTR && "the setter stores a filter");

    cheese_style_set_draw_filter_inherit(&cheese, &style);
    assert(
        !cheese_style_prop_get(&style, cheese.core_props.draw_filter, &value) &&
        "inherit removes the filter");

    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_style_set_draw_filter(&cheese, &style, null, null);
    assert(
        !cheese_style_prop_get(&style, cheese.core_props.draw_filter, &value) &&
        "a null hook clears the filter");

    cheese_style_t src = cheese_style_new();
    cheese_style_t dest = cheese_style_new();
    cheese_style_set_draw_filter(&cheese, &src, filter, null);
    cheese_style_merge(arena, &dest, &src);
    assert(
        cheese_style_prop_get(&dest, cheese.core_props.draw_filter, &value) &&
        "merge carries the filter");

    cheese_style_t scope = cheese_style_new();
    cheese_style_set_draw_filter(&cheese, &scope, filter, null);
    cheese_push_style(&cheese, scope);
    assert(cheese_style_prop_get(cheese_current_style(&cheese),
                                 cheese.core_props.draw_filter, &value) &&
           "a pushed scope carries the filter");
    cheese_pop_style(&cheese);

    cheese_end(&cheese);
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_push_style(&cheese, style);
    cheese_draw_line(&cheese, 1.0f, 2.0f, 3.0f, 4.0f, 2.0f, 0xFF112233);
    cheese_draw_rect(&cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f,
                     30.0f, 40.0f, cheese_gradient_solid(0xFF445566));
    cheese_draw_rect(
        &cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f, 30.0f, 40.0f,
        (cheese_gradient_t){0xFF445566, 0xFF112233, 0xFF778899, 0xFFAABBCC});
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_lines == 1 && g_calls == 0 && g_line_color == 0xFF112233 &&
           g_line_x1 == 1.0f && g_line_thickness == 2.0f &&
           "an absent filter draws the primitive unchanged");
    assert(g_rects == 1 && g_rect_x == 10.0f && g_rect_radius == 3.0f &&
           g_rect_color == 0xFF445566 &&
           "an absent filter draws the solid rect unchanged");
    assert(g_gradients == 1 && g_gradient_x == 10.0f &&
           g_gradient_radius == 3.0f && g_gradient_top_left == 0xFF445566 &&
           "an absent filter draws the gradient rect unchanged");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect_solid(&cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f,
                           20.0f, 30.0f, 40.0f, 0xFF445566);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_RECT &&
           g_seen_color == 0xFF445566 && g_seen_x == 10.0f &&
           "the solid helper reaches the draw filter as a rect");
    assert(g_gradients == 1 && g_gradient_x == 12.0f &&
           g_gradient_top_left == 0xFF00FF00 &&
           "a filtered solid helper mutation reaches the renderer");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    f32 now = cheese.time;
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_line(&cheese, 1.0f, 2.0f, 3.0f, 4.0f, 2.0f, 0xFF112233);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_LINE &&
           g_seen_color == 0xFF112233 && g_seen_x == 1.0f && g_seen_y == 2.0f &&
           "the filter sees the line's logical values");
    assert(g_lines == 1 && g_line_color == 0xFF00FF00 && g_line_y1 == 7.0f &&
           g_line_thickness == 2.0f && g_line_x1 == 1.0f &&
           "the filter's mutations reach the renderer");
    assert(g_seen_time == now && "the filter can read the frame's time");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 2.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_line(&cheese, 1.0f, 2.0f, 3.0f, 4.0f, 2.0f, 0xFF112233);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_seen_x == 1.0f && g_seen_y == 2.0f &&
           "the filter sees logical coordinates");
    assert(g_line_x1 == 2.0f && g_line_y1 == 14.0f &&
           g_line_thickness == 4.0f &&
           "content_scale is applied after the filter");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect(&cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f,
                     30.0f, 40.0f, cheese_gradient_solid(0xFF445566));
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_RECT &&
           g_seen_color == 0xFF445566 && g_seen_x == 10.0f &&
           "the filter sees the rect's logical values");
    assert(g_gradients == 1 && g_gradient_x == 12.0f &&
           g_gradient_top_left == 0xFF00FF00 && g_gradient_radius == 3.0f &&
           g_rects == 0 &&
           "a mutated corner turns the solid rect into a gradient");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 2.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect(&cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f,
                     30.0f, 40.0f, cheese_gradient_solid(0xFF445566));
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_RECT &&
           g_seen_color == 0xFF445566 && g_seen_x == 10.0f &&
           "the filter sees the rect's logical values");
    assert(g_gradients == 1 && g_gradient_x == 24.0f && g_gradient_y == 40.0f &&
           g_gradient_radius == 6.0f &&
           "content_scale is applied after the rect filter");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect(
        &cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f, 30.0f, 40.0f,
        (cheese_gradient_t){0xFF445566, 0xFF112233, 0xFF778899, 0xFFAABBCC});
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_RECT &&
           g_seen_color == 0xFF445566 && g_seen_x == 10.0f &&
           "the filter sees the gradient rect's logical values");
    assert(g_gradients == 1 && g_gradient_x == 12.0f &&
           g_gradient_top_left == 0xFF00FF00 && g_gradient_radius == 3.0f &&
           "the filter's gradient-rect mutations reach the renderer");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 2.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect(
        &cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f, 30.0f, 40.0f,
        (cheese_gradient_t){0xFF445566, 0xFF112233, 0xFF778899, 0xFFAABBCC});
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_seen_x == 10.0f &&
           "the filter sees the gradient rect's logical values");
    assert(g_gradient_x == 24.0f && g_gradient_y == 40.0f &&
           g_gradient_radius == 6.0f &&
           "content_scale is applied after the gradient-rect filter");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    g_handle = true;
    g_draw_replacement = true;
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect(
        &cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f, 30.0f, 40.0f,
        (cheese_gradient_t){0xFF445566, 0xFF112233, 0xFF778899, 0xFFAABBCC});
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_rects == 1 && g_rect_x == 200.0f &&
           g_rect_color == 0xFFFFFFFF &&
           "a handled filter replaces the gradient rect without recursing");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    g_handle = true;
    g_draw_replacement = true;
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_rect(&cheese, (cheese_corners_t){3.0f, 0, 0, 0}, 10.0f, 20.0f,
                     30.0f, 40.0f, cheese_gradient_solid(0xFF445566));
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_rects == 1 && g_rect_x == 200.0f &&
           g_rect_color == 0xFFFFFFFF &&
           "a handled filter replaces the rect without recursing");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    g_handle = true;
    g_draw_replacement = true;
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_line(&cheese, 1.0f, 2.0f, 3.0f, 4.0f, 2.0f, 0xFF112233);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_lines == 1 && g_line_x1 == 100.0f &&
           g_line_color == 0xFFFFFFFF &&
           "a handled filter replaces the primitive without recursing");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    g_handle = true;
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_line(&cheese, 1.0f, 2.0f, 3.0f, 4.0f, 2.0f, 0xFF112233);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_lines == 0 &&
           "a handled filter can suppress the primitive");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_arc(&cheese, 10.0f, 20.0f, 5.0f, 0.0f, 3.14f, 2.0f, 0xFF112233);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_ARC &&
           g_seen_color == 0xFF112233 && g_arcs == 1 &&
           g_arc_color == 0xFF00FF00 && "the filter can recolor an arc");
  }

  {
    cheese_vertex_t vertices[3] = {
        {0.0f, 0.0f, 0xFF112233},
        {1.0f, 0.0f, 0xFF112233},
        {0.0f, 1.0f, 0xFF112233},
    };
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_triangles(&cheese, vertices, 3);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_TRIANGLES &&
           g_triangles == 1 && g_triangle_count == 3 &&
           g_triangle_color == 0xFF00FF00 &&
           "the filter can mutate triangle vertices in place");
  }

  {
    cheese_style_t style = cheese_style_new();
    begin(&cheese, arena, 1.0f);
    cheese_style_set_draw_filter(&cheese, &style, filter, null);
    cheese_push_style(&cheese, style);
    cheese_draw_texture(&cheese, 3.0f, 4.0f, 5.0f, 6.0f,
                        (cheese_texture_t){.id = 7}, 0xFF112233);
    cheese_pop_style(&cheese);
    cheese_end(&cheese);
    assert(g_calls == 1 && g_kind == CHEESE_PRIMITIVE_TEXTURE &&
           g_seen_x == 3.0f && g_textures == 1 && g_texture_x == 3.0f &&
           g_texture_id == 7 && g_texture_color == 0xFF00FF00 &&
           "the filter can retint a texture");
  }

  {
    static u8 pixels[16 * 8 * 4];
    cheese_texture_t texture = {.id = 7, .width = 16, .height = 8};
    begin(&cheese, arena, 1.0f);
    reset();
    cheese_update_texture_region(&cheese, texture, 4, 2, 8, 4, pixels,
                                 sizeof(pixels));
    assert(g_updates == 1 && g_update_id == 7 && g_update_x == 4 &&
           g_update_y == 2 && g_update_w == 8 && g_update_h == 4 &&
           "a valid texture update reaches the renderer");
    cheese_update_texture_region(&cheese, texture, 12, 0, 8, 4, pixels,
                                 sizeof(pixels));
    cheese_update_texture_region(&cheese, texture, 0, 0, 8, 4, pixels, 8);
    cheese_update_texture_region(&cheese, (cheese_texture_t){.id = 7}, 0, 0, 1,
                                 1, pixels, sizeof(pixels));
    assert(g_updates == 1 &&
           "out-of-bounds, short-data, and sizeless updates are rejected");
    cheese_update_texture_region(&cheese, texture, 8, 4, 8, 4, pixels,
                                 (u64)8 * 4 * 4);
    assert(g_updates == 2 && "a region ending at the edge is accepted");
    cheese_draw_texture(&cheese, 0, 0, 10, 10, (cheese_texture_t){0},
                        0xFFFFFFFF);
    assert(g_textures == 0 && "a zero texture handle draws nothing");
    cheese_end(&cheese);
  }

  arena_free(arena);
  return 0;
}
