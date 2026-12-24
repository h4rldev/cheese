/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>

#include <cheese/style/prop.h>
#include <cheese/style/resolve.h>
#include <cheese/style/theme.h>
#include <cheese/style/value.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_painter(cheese_t *cheese, const cheese_style_t *style,
                         const cheese_border_ring_t *ring, f32 x, f32 y, f32 w,
                         f32 h, void *userdata) {
  (void)cheese;
  (void)style;
  (void)ring;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)userdata;
}

//
//
//

static b32 stub_mark(cheese_t *cheese, const cheese_mark_ctx_t *ctx,
                     void *userdata) {
  (void)cheese;
  (void)ctx;
  (void)userdata;
  return true;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {.mouse_x = 1000.0f, .mouse_y = 1000.0f};

  cheese_theme_t dark = cheese_theme_dark();
  cheese_theme_apply(&cheese, &dark);
  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t got;

  cheese_style_t button = cheese_style_new();
  cheese_style_set_bg_color(&button, 0xFF123456);
  cheese_theme_rule_t rows[] = {
      {.class_name = CHEESE_CLASS_BUTTON, .style = button},
  };
  cheese_theme_apply_rules(&cheese, rows, 1);
  cheese_style_resolve(&cheese, &got, CHEESE_CLASS_BUTTON);
  assert(got.bg_color == 0xFF123456 &&
         "a consumer class row overrides the built-in row");

  cheese_style_t role = cheese_style_new();
  cheese_style_set_bg_color(&role, 0xFF654321);
  cheese_theme_rule_t role_rows[] = {
      {.class_name = "consumer/button",
       .role = CHEESE_ROLE_BUTTON,
       .style = role},
  };
  cheese_theme_apply_rules(&cheese, role_rows, 1);
  cheese_style_resolve_scoped(&cheese, &got, CHEESE_ROLE_BUTTON, null, null);
  assert(got.bg_color == 0xFF654321 &&
         "a consumer role row reaches a bare widget");

  cheese_style_t base = cheese_style_new();
  cheese_style_set_text_color(&base, 0xFFABCDEF);
  cheese_theme_rule_t base_rows[] = {
      {.class_name = null, .style = base},
  };
  cheese_theme_apply_rules(&cheese, base_rows, 1);
  cheese_style_resolve(&cheese, &got, null);
  assert(got.text_color == 0xFFABCDEF &&
         "a null-class row replaces the base style");

  cheese_style_t first = cheese_style_new();
  cheese_style_set_bg_color(&first, 0xFF111111);
  cheese_style_t second = cheese_style_new();
  cheese_style_set_bg_color(&second, 0xFF222222);
  cheese_theme_rule_t dup_rows[] = {
      {.class_name = CHEESE_CLASS_TABS, .style = first},
      {.class_name = CHEESE_CLASS_TABS, .style = second},
  };
  cheese_theme_apply_rules(&cheese, dup_rows, 2);
  cheese_style_resolve(&cheese, &got, CHEESE_CLASS_TABS);
  assert(got.bg_color == 0xFF222222 && "the later row for a class wins");

  cheese_style_t rejected = cheese_style_new();
  cheese_style_set_bg_color(&rejected, 0xFF000001);
  cheese_style_prop_set_border_painter(
      &cheese, &rejected,
      (cheese_border_painter_t){.draw = stub_painter, .userdata = null});
  cheese_theme_rule_t rejected_rows[] = {
      {.class_name = CHEESE_CLASS_CHECKBOX, .style = rejected},
  };
  cheese_theme_apply_rules(&cheese, rejected_rows, 1);
  cheese_style_resolve(&cheese, &got, CHEESE_CLASS_CHECKBOX);
  assert(got.bg_color == dark.surface_variant &&
         "a rule carrying a border painter is rejected");

  cheese_style_t mark_style = cheese_style_new();
  cheese_style_set_bg_color(&mark_style, 0xFF000002);
  u32 mark_prop = cheese_style_prop_register(
      &cheese, CHEESE_PROP_CHECKBOX_CHECK, CHEESE_PROP_CALLBACK);
  cheese_style_prop_set_mark(
      &cheese, &mark_style, mark_prop,
      (cheese_mark_painter_t){.draw = stub_mark, .userdata = null});
  cheese_theme_rule_t mark_rows[] = {
      {.class_name = CHEESE_CLASS_CHECKBOX, .style = mark_style},
  };
  cheese_theme_apply_rules(&cheese, mark_rows, 1);
  cheese_style_resolve(&cheese, &got, CHEESE_CLASS_CHECKBOX);
  assert(got.bg_color == dark.surface_variant &&
         !cheese_style_prop_get(&got, mark_prop, null) &&
         "a rule carrying a widget mark painter is rejected");

  cheese_style_t chevron_style = cheese_style_new();
  cheese_style_set_bg_color(&chevron_style, 0xFF000003);
  u32 chevron_prop = cheese_style_prop_register(
      &cheese, CHEESE_PROP_DROPDOWN_CHEVRON, CHEESE_PROP_CALLBACK);
  cheese_style_prop_set_mark(
      &cheese, &chevron_style, chevron_prop,
      (cheese_mark_painter_t){.draw = stub_mark, .userdata = null});
  cheese_theme_rule_t chevron_rows[] = {
      {.class_name = "test-dropdown", .style = chevron_style},
  };
  cheese_theme_apply_rules(&cheese, chevron_rows, 1);
  cheese_style_resolve(&cheese, &got, "test-dropdown");
  assert(got.bg_color == 0 &&
         !cheese_style_prop_get(&got, chevron_prop, null) &&
         "a rule carrying a dropdown chevron painter is rejected");

  cheese_style_t tabs_painter_style = cheese_style_new();
  cheese_style_set_bg_color(&tabs_painter_style, 0xFF000004);
  u32 tabs_painter_prop = cheese_style_prop_register(
      &cheese, CHEESE_PROP_TABS_INDICATOR_PAINTER, CHEESE_PROP_CALLBACK);
  cheese_style_prop_set_mark(
      &cheese, &tabs_painter_style, tabs_painter_prop,
      (cheese_mark_painter_t){.draw = stub_mark, .userdata = null});
  cheese_theme_rule_t tabs_painter_rows[] = {
      {.class_name = "test-tabs", .style = tabs_painter_style},
  };
  cheese_theme_apply_rules(&cheese, tabs_painter_rows, 1);
  cheese_style_resolve(&cheese, &got, "test-tabs");
  assert(got.bg_color == 0 &&
         !cheese_style_prop_get(&got, tabs_painter_prop, null) &&
         "a rule carrying a tabs indicator painter is rejected");

  u32 plugin_cb = cheese_style_prop_register(&cheese, "test/plugin/callback",
                                             CHEESE_PROP_CALLBACK);
  assert(cheese_style_prop_is_callback(plugin_cb) &&
         !cheese_style_prop_is_callback(cheese.core_props.bg_gradient) &&
         "callback metadata is generic");

  u32 lookup_id = 0;
  cheese_prop_kind_t lookup_kind = CHEESE_PROP_COLOR;
  assert(cheese_style_prop_lookup(CHEESE_PROP_BORDER_WIDTH, &lookup_id,
                                  &lookup_kind) &&
         lookup_id == cheese.core_props.border_width &&
         lookup_kind == CHEESE_PROP_F32 &&
         "lookup returns a core property's id and kind");
  assert(cheese_style_prop_lookup("test/plugin/callback", &lookup_id,
                                  &lookup_kind) &&
         lookup_id == plugin_cb && lookup_kind == CHEESE_PROP_CALLBACK &&
         "lookup returns a registered callback kind");
  assert(!cheese_style_prop_lookup("test/missing/property", null, null) &&
         "lookup rejects an unknown property name");

  cheese_style_t plugin = cheese_style_new();
  cheese_style_set_bg_color(&plugin, 0xFF000005);
  void *payload = &cheese;
  cheese_style_prop_set(
      &cheese, &plugin, plugin_cb,
      (cheese_prop_t){.kind = CHEESE_PROP_PTR, .ptr = &payload});
  cheese_theme_rule_t plugin_rows[] = {
      {.class_name = "test-plugin", .style = plugin},
  };
  cheese_theme_apply_rules(&cheese, plugin_rows, 1);
  cheese_style_resolve(&cheese, &got, "test-plugin");
  assert(got.bg_color == 0 && !cheese_style_prop_get(&got, plugin_cb, null) &&
         "a rule carrying any callback property is rejected");

  cheese_style_t custom = cheese_style_new();
  cheese_style_prop_set_paint(
      &cheese, &custom, cheese.core_props.bg_paint,
      (cheese_paint_t){.kind = CHEESE_PAINT_CUSTOM, .custom = null});
  cheese_theme_rule_t custom_rows[] = {
      {.class_name = CHEESE_CLASS_LIST, .style = custom},
  };
  cheese_theme_apply_rules(&cheese, custom_rows, 1);
  cheese_style_resolve(&cheese, &got, CHEESE_CLASS_LIST);
  assert(!cheese_style_prop_get(&got, cheese.core_props.bg_paint, null) &&
         "a rule carrying a custom paint is rejected");

  cheese_style_t gradient = cheese_style_new();
  cheese_style_prop_set_gradient(&cheese, &gradient,
                                 cheese.core_props.bg_gradient,
                                 cheese_gradient_solid(0xFF010203));
  cheese_theme_rule_t gradient_rows[] = {
      {.class_name = CHEESE_CLASS_LIST, .style = gradient},
  };
  cheese_theme_apply_rules(&cheese, gradient_rows, 1);
  cheese_style_resolve(&cheese, &got, CHEESE_CLASS_LIST);
  assert(cheese_style_prop_get_gradient(&got, cheese.core_props.bg_gradient,
                                        cheese_gradient_solid(0))
                 .top_left == 0xFF010203 &&
         "a data-shaped pointer property is allowed in a rule");

  cheese_end(&cheese);

  arena_free(frame);
  return 0;
}
