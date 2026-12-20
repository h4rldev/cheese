/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/semantics.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/theme.h>
#include <cheese/style/value.h>

#include <cheese/widgets/button.h>

/***********************************/

static cheese_color_t g_last_rect;
static cheese_color_t g_last_border;

static void stub(void *userdata) { (void)userdata; }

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
  g_last_rect = color;
}

//
//
//

static void stub_triangles(void *userdata, const cheese_vertex_t *vertices,
                           u32 count) {
  (void)userdata;
  g_last_border = count > 0 ? vertices[0].color : 0;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_triangles = stub_triangles,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {.mouse_x = 1000.0f, .mouse_y = 1000.0f};

  assert(cheese_theme_palette(&cheese) == null && "no palette before apply");

  cheese_theme_t dark = cheese_theme_dark();
  cheese_theme_t light = cheese_theme_light();
  assert(light.primary != dark.primary && "the presets differ");

  cheese_theme_apply(&cheese, &dark);
  assert(cheese_theme_palette(&cheese)->primary == dark.primary &&
         "apply stores the palette");

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  assert(cheese_theme_palette(&cheese)->surface == dark.surface &&
         "the palette persists into the frame");

  cheese_style_t button_style;
  cheese_style_resolve(&cheese, &button_style, CHEESE_CLASS_BUTTON);
  assert(button_style.bg_color == dark.primary &&
         "the built-in button class is registered");
  assert(button_style.text_color == dark.on_primary);

  cheese_style_t hovered_style;
  cheese_style_resolve(&cheese, &hovered_style, CHEESE_CLASS_BUTTON);
  cheese_style_apply_state(&cheese, &hovered_style, CHEESE_STATE_HOVERED);
  assert(hovered_style.bg_color != dark.primary &&
         "hover applies the M3 state layer");

  cheese_style_t checkbox_style;
  cheese_style_resolve(&cheese, &checkbox_style, CHEESE_CLASS_CHECKBOX);
  assert(cheese_style_get_corner_radii(&checkbox_style).top_left ==
             dark.radius_sm &&
         "the built-in checkbox class is registered");

  cheese_style_t input_style;
  cheese_style_resolve(&cheese, &input_style, CHEESE_CLASS_TEXT_INPUT);
  assert(cheese_style_prop_get_color(
             &input_style, cheese.core_props.border_color, 0) == dark.outline &&
         "the text input border comes from the token table");
  assert(cheese_style_prop_get_f32(&input_style, cheese.core_props.border_width,
                                   -1.0f) == 1.0f);

  cheese_style_t tabs_style;
  cheese_style_resolve(&cheese, &tabs_style, CHEESE_CLASS_TABS);
  assert(cheese_style_prop_get_i32(&tabs_style, cheese.core_props.text_align,
                                   -1) == CHEESE_ALIGN_CENTER &&
         "the tabs alignment comes from the token table");

  cheese_style_t dropdown_style;
  cheese_style_resolve(&cheese, &dropdown_style, CHEESE_CLASS_DROPDOWN);
  assert(cheese_style_get_cursor(&cheese, &dropdown_style) ==
             CHEESE_CURSOR_POINTER &&
         "the dropdown cursor comes from the token table");

  g_last_rect = 0;
  cheese_button(&cheese, null, (cheese_semantics_t){0}, 0.0f, 0.0f, 100.0f,
                40.0f, cheese_val_str(""), null, 0, 0, 0);
  assert(g_last_rect == dark.primary &&
         "a bare button resolves its built-in role class");

  cheese_style_t bare_role;
  cheese_style_resolve_scoped(&cheese, &bare_role, CHEESE_ROLE_BUTTON, null,
                              null);
  assert(bare_role.bg_color == dark.primary &&
         "a bare role resolves its background");
  assert(bare_role.text_color == dark.on_primary &&
         "a role default wins over inherited frame text");

  cheese_end(&cheese);

  u64 button_id = 0;
  for (u64 i = 0; i < cheese_semantics_count(&cheese); i++) {
    cheese_semantics_node_t *n = cheese_semantics_at(&cheese, i);
    if (n->role == CHEESE_ROLE_BUTTON)
      button_id = n->id;
  }
  assert(button_id != 0 && "the button emits a semantics node");

  cheese.focus_id = button_id;

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  g_last_border = 0;
  cheese_button(&cheese, null, (cheese_semantics_t){0}, 0.0f, 0.0f, 100.0f,
                40.0f, cheese_val_str(""), null, 0, 0, 0);
  cheese_end(&cheese);
  assert(g_last_border == dark.primary &&
         "a focused widget draws its focus ring");

  arena_free(frame);
  return 0;
}
