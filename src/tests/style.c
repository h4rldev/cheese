/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/anim.h>
#include <cheese/core/init.h>

#include <cheese/render/draw.h>

#include <cheese/style.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static u32 g_paint_calls;

//
//
//

static b32 stub_paint(cheese_t *cheese, const cheese_paint_ctx_t *ctx,
                      void *userdata) {
  (void)cheese;
  (void)ctx;
  (void)userdata;
  g_paint_calls++;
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
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_style_t base = cheese_style_new();
  cheese_style_set_bg_color(&base, 1);
  cheese_style_set_hover_color(&base, 2);
  cheese_style_set_pressed_color(&base, 3);
  cheese_style_set_disabled_color(&base, 4);
  cheese_style_set_focus_color(&base, 5);
  cheese_push_style(&cheese, base);

  cheese_style_t style;
  cheese_style_resolve(&cheese, &style, null);
  assert(style.bg_color == 1);

  cheese_style_apply_state(&cheese, &style, CHEESE_STATE_HOVERED);
  assert(style.bg_color == 2);
  cheese_style_apply_state(&cheese, &style, CHEESE_STATE_PRESSED);
  assert(style.bg_color == 3);
  cheese_style_apply_state(&cheese, &style,
                           CHEESE_STATE_HOVERED | CHEESE_STATE_PRESSED);
  assert(style.bg_color == 3 && "pressed outranks hover");
  cheese_style_apply_state(&cheese, &style,
                           CHEESE_STATE_DISABLED | CHEESE_STATE_PRESSED);
  assert(style.bg_color == 4 && "disabled outranks pressed");

  cheese_style_t layered = cheese_style_new();
  cheese_style_set_bg_color(&layered, cheese_color_rgb(0, 0, 0));
  cheese_style_set_state_layer_color(&layered, cheese_color_rgb(255, 255, 255));

  cheese_style_apply_state(&cheese, &layered, CHEESE_STATE_HOVERED);
  assert(layered.bg_color == cheese_color_rgb(20, 20, 20) &&
         "hover blends the state layer at 8%");

  cheese_style_t pressed = cheese_style_new();
  cheese_style_set_bg_color(&pressed, cheese_color_rgb(0, 0, 0));
  cheese_style_set_state_layer_color(&pressed, cheese_color_rgb(255, 255, 255));
  cheese_style_apply_state(&cheese, &pressed, CHEESE_STATE_PRESSED);
  assert(pressed.bg_color == cheese_color_rgb(30, 30, 30) &&
         "pressed blends the state layer at 12%");

  cheese_style_t explicit = cheese_style_new();
  cheese_style_set_bg_color(&explicit, cheese_color_rgb(0, 0, 0));
  cheese_style_set_hover_color(&explicit, cheese_color_rgb(9, 9, 9));
  cheese_style_set_state_layer_color(&explicit,
                                     cheese_color_rgb(255, 255, 255));
  cheese_style_apply_state(&cheese, &explicit, CHEESE_STATE_HOVERED);
  assert(explicit.bg_color == cheese_color_rgb(9, 9, 9) &&
         "an explicit state color wins over the layer");

  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_HOVERED) == 0.08f &&
         "hover defaults to 8%");
  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_FOCUSED) == 0.10f &&
         "focus defaults to 10%");
  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_PRESSED) == 0.12f &&
         "pressed defaults to 12%");
  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_DISABLED) == 0.12f &&
         "disabled defaults to 12%");
  assert(cheese_style_state_layer_alpha(&cheese, &layered, 0) == 0.0f &&
         "no state has no layer");

  cheese_style_set_state_alpha(&cheese, &layered, CHEESE_STATE_HOVERED, 0.0f);
  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_HOVERED) == 0.0f &&
         "a set alpha of 0 is real, not inherit");
  cheese_style_set_state_alpha(&cheese, &layered, CHEESE_STATE_PRESSED, 0.5f);
  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_PRESSED) == 0.5f &&
         "a set alpha overrides the default");
  cheese_style_set_state_alpha_inherit(&cheese, &layered, CHEESE_STATE_PRESSED);
  assert(cheese_style_state_layer_alpha(&cheese, &layered,
                                        CHEESE_STATE_PRESSED) == 0.12f &&
         "inherit restores the default");

  cheese_style_t flat = cheese_style_new();
  cheese_style_set_bg_color(&flat, 0x000000FF);
  cheese_style_set_state_layer_color(&flat, cheese_color_rgb(255, 255, 255));
  cheese_style_set_state_alpha(&cheese, &flat, CHEESE_STATE_HOVERED, 0.0f);
  cheese_style_apply_state(&cheese, &flat, CHEESE_STATE_HOVERED);
  assert(flat.bg_color == 0x000000FF &&
         "a 0 hover alpha leaves the flat bg (win98 look)");
  cheese_style_apply_state(&cheese, &flat, CHEESE_STATE_PRESSED);
  assert(flat.bg_color == cheese_color_lerp(0x000000FF,
                                            cheese_color_rgb(255, 255, 255),
                                            0.12f) &&
         "the other states keep the default alpha");

  cheese_style_t first = cheese_style_new();
  cheese_style_set_bg_color(&first, 0x22);
  cheese_style_class_register(&cheese, "first", first);

  cheese_style_t second = cheese_style_new();
  cheese_style_set_bg_color(&second, 0x33);
  cheese_style_class_register(&cheese, "second", second);

  cheese_style_t ab;
  cheese_style_resolve(&cheese, &ab, "first second");
  assert(ab.bg_color == 0x33 && "a later class wins (ordered merge)");

  cheese_style_t ba;
  cheese_style_resolve(&cheese, &ba, "second first");
  assert(ba.bg_color == 0x22 && "class order decides");

  cheese_style_t none;
  cheese_style_resolve(&cheese, &none, "missing");
  assert(none.bg_color == 1 && "the style stack still shows through");
  u32 thumb_color = cheese_style_prop_register(&cheese, "test/thumb/color",
                                               CHEESE_PROP_COLOR);
  u32 thumb_radius =
      cheese_style_prop_register(&cheese, "test/thumb/radius", CHEESE_PROP_F32);
  u32 thumb_sides =
      cheese_style_prop_register(&cheese, "test/thumb/sides", CHEESE_PROP_U32);
  assert(thumb_color != 0 && thumb_radius != 0 && thumb_color != thumb_radius);
  assert(cheese_style_prop_register(&cheese, "test/thumb/color",
                                    CHEESE_PROP_COLOR) == thumb_color &&
         "property ids are stable");

  cheese_style_t props = cheese_style_new();
  cheese_style_prop_set_color(&cheese, &props, thumb_color,
                              cheese_color_rgb(10, 10, 10));
  cheese_style_prop_set_f32(&cheese, &props, thumb_radius, 4.0f);
  cheese_style_prop_set_u32(&cheese, &props, thumb_sides, 5);
  cheese_push_style(&cheese, props);

  cheese_style_t resolved;
  cheese_style_resolve(&cheese, &resolved, null);

  assert(cheese_style_prop_get_color(&resolved, thumb_color, 0) ==
             cheese_color_rgb(10, 10, 10) &&
         "a pushed property merges into resolve");
  assert(cheese_style_prop_get_f32(&resolved, thumb_radius, -1.0f) == 4.0f);
  assert(cheese_style_prop_get_u32(&resolved, thumb_sides, 0) == 5 &&
         "a u32 property round-trips");
  assert(cheese_style_prop_get_u32(&resolved, thumb_radius, 99) == 99 &&
         "an f32 property does not answer a u32 read");
  assert(cheese_style_prop_get_f32(&resolved, thumb_color, -1.0f) == -1.0f &&
         "a color property does not answer an f32 read");

  cheese_prop_t absent;
  assert(!cheese_style_prop_get(&resolved, 9999, &absent) &&
         "an unknown property is absent");

  cheese_style_t transparent = cheese_style_new();
  cheese_style_prop_set_color(&cheese, &transparent, thumb_color, 0);
  assert(cheese_style_prop_get_color(&transparent, thumb_color, 0x12345678) ==
             0 &&
         "a transparent property value is representable");

  cheese_style_t copy = props;
  cheese_style_prop_remove(&cheese, &copy, thumb_radius);
  assert(cheese_style_prop_get_f32(&copy, thumb_radius, -1.0f) == -1.0f &&
         "removal drops the property from the copy");
  assert(cheese_style_prop_get_f32(&props, thumb_radius, -1.0f) == 4.0f &&
         "removal leaves the style it was copied from unchanged");

  cheese_style_t cls = cheese_style_new();
  cheese_style_prop_set_color(&cheese, &cls, thumb_color,
                              cheese_color_rgb(20, 20, 20));
  cheese_style_class_register(&cheese, "prop-test", cls);

  cheese_style_t overridden;
  cheese_style_resolve(&cheese, &overridden, "prop-test");
  assert(cheese_style_prop_get_color(&overridden, thumb_color, 0) ==
             cheese_color_rgb(20, 20, 20) &&
         "class override recurses into properties");
  assert(cheese_style_prop_get_f32(&overridden, thumb_radius, -1.0f) == 4.0f &&
         "the pushed property survives the class override");

  cheese_style_t boxed = cheese_style_new();
  cheese_style_set_padding(&boxed, 1.0f, 2.0f, 3.0f, 4.0f);
  cheese_style_set_margin(&boxed, 5.0f, 6.0f, 7.0f, 8.0f);
  assert(cheese_style_get_pad_left(&boxed) == 1.0f &&
         cheese_style_get_pad_bottom(&boxed) == 2.0f &&
         cheese_style_get_pad_top(&boxed) == 3.0f &&
         cheese_style_get_pad_right(&boxed) == 4.0f &&
         "padding getters read back the four-edge setter");
  assert(cheese_style_get_margin_left(&boxed) == 5.0f &&
         cheese_style_get_margin_bottom(&boxed) == 6.0f &&
         cheese_style_get_margin_top(&boxed) == 7.0f &&
         cheese_style_get_margin_right(&boxed) == 8.0f &&
         "margin getters read back the four-edge setter");
  assert(cheese_style_get_margin_width(&boxed) == 13.0f &&
         cheese_style_get_margin_height(&boxed) == 13.0f &&
         "margin width/height sum the opposing edges");

  cheese_style_t cursor_style = cheese_style_new();
  cheese_style_set_cursor(&cheese, &cursor_style, CHEESE_CURSOR_HAND);
  assert(cheese_style_get_cursor(&cheese, &cursor_style) ==
             CHEESE_CURSOR_HAND &&
         "cursor round-trips through the property bag");
  cheese_style_set_cursor_inherit(&cheese, &cursor_style);
  assert(cheese_style_get_cursor(&cheese, &cursor_style) == -1 &&
         "an inherited cursor is absent");

  cheese_style_t cursor_scope = cheese_style_new();
  cheese_style_set_cursor(&cheese, &cursor_scope, CHEESE_CURSOR_HAND);
  cheese_push_style(&cheese, cursor_scope);
  cheese_style_t cursor_resolved;
  cheese_style_resolve(&cheese, &cursor_resolved, null);
  assert(cheese_style_get_cursor(&cheese, &cursor_resolved) ==
             CHEESE_CURSOR_HAND &&
         "a cursor property inherits through resolve");
  cheese_pop_style(&cheese);

  cheese_style_t selectable_style = cheese_style_new();
  assert(!cheese_style_get_selectable(&cheese, &selectable_style));
  cheese_style_set_selectable(&cheese, &selectable_style, true);
  assert(cheese_style_get_selectable(&cheese, &selectable_style));
  cheese_style_set_selectable_inherit(&cheese, &selectable_style);
  assert(!cheese_style_get_selectable(&cheese, &selectable_style) &&
         "an inherited selectable is absent");

  cheese_style_t disabled_style = cheese_style_new();
  assert(!cheese_style_get_disabled(&cheese, &disabled_style));
  cheese_style_set_disabled(&cheese, &disabled_style, true);
  assert(cheese_style_get_disabled(&cheese, &disabled_style));
  cheese_push_style(&cheese, disabled_style);
  cheese_style_t disabled_resolved;
  cheese_style_resolve(&cheese, &disabled_resolved, null);
  assert(cheese_style_get_disabled(&cheese, &disabled_resolved) &&
         "a disabled property inherits through resolve");
  cheese_pop_style(&cheese);
  cheese_style_set_disabled_inherit(&cheese, &disabled_style);
  assert(!cheese_style_get_disabled(&cheese, &disabled_style) &&
         "an inherited disabled is absent");

  cheese_style_t alpha_scope = cheese_style_new();
  cheese_style_set_state_alpha(&cheese, &alpha_scope, CHEESE_STATE_HOVERED,
                               0.25f);
  cheese_push_style(&cheese, alpha_scope);
  cheese_style_t alpha_resolved;
  cheese_style_resolve(&cheese, &alpha_resolved, null);
  assert(cheese_style_state_layer_alpha(&cheese, &alpha_resolved,
                                        CHEESE_STATE_HOVERED) == 0.25f &&
         "a state alpha inherits through resolve");
  cheese_pop_style(&cheese);

  cheese_style_t zero = {0};
  cheese_corners_t zero_radius = cheese_style_get_corner_radii(&zero);
  assert(zero_radius.top_left == -1.0f && zero_radius.top_right == -1.0f &&
         zero_radius.bottom_left == -1.0f &&
         zero_radius.bottom_right == -1.0f &&
         "a zero-initialized style leaves every corner unset");
  assert(cheese_style_get_pad_left(&zero) == -1.0f &&
         cheese_style_get_pad_bottom(&zero) == -1.0f &&
         cheese_style_get_pad_top(&zero) == -1.0f &&
         cheese_style_get_pad_right(&zero) == -1.0f &&
         "a zero-initialized style leaves padding unset");
  assert(cheese_style_get_margin_left(&zero) == -1.0f &&
         cheese_style_get_margin_bottom(&zero) == -1.0f &&
         cheese_style_get_margin_top(&zero) == -1.0f &&
         cheese_style_get_margin_right(&zero) == -1.0f &&
         "a zero-initialized style leaves margin unset");
  assert(zero.bg_color == 0 && zero.font_size == 0 && zero.props == null &&
         zero.prop_count == 0 &&
         "a zero-initialized style is a sparse all-inherit style");
  assert(cheese_style_len_or((cheese_style_len_t){0}, -1.0f) == -1.0f &&
         "an absent length uses the fallback");
  assert(cheese_style_len_or(cheese_style_px(0.0f), -1.0f) == 0.0f &&
         "an explicit zero length is present");

  cheese_style_t direct = {
      .bg_color = cheese_color_rgb(1, 2, 3),
      .text_color = cheese_color_rgb(4, 5, 6),
      .font_size = 15,
      .corner_radius = cheese_style_radii(1.0f, 2.0f, 3.0f, 4.0f),
      .padding = cheese_style_edges(1.0f, 2.0f, 3.0f, 4.0f),
      .margin = cheese_style_edges_uniform(5.0f),
  };
  cheese_corners_t direct_corners = cheese_style_get_corner_radii(&direct);
  assert(direct.bg_color == cheese_color_rgb(1, 2, 3) &&
         direct.text_color == cheese_color_rgb(4, 5, 6) &&
         direct.font_size == 15 &&
         "a designated initializer builds a style without cheese_style_new");
  assert(direct_corners.top_left == 1.0f && direct_corners.top_right == 2.0f &&
         direct_corners.bottom_left == 3.0f &&
         direct_corners.bottom_right == 4.0f &&
         "radii sets each corner in order");
  assert(cheese_style_get_pad_left(&direct) == 1.0f &&
         cheese_style_get_pad_right(&direct) == 2.0f &&
         cheese_style_get_pad_top(&direct) == 3.0f &&
         cheese_style_get_pad_bottom(&direct) == 4.0f &&
         "edges follows the concrete left, right, top, bottom order");
  assert(cheese_style_get_margin_left(&direct) == 5.0f &&
         cheese_style_get_margin_right(&direct) == 5.0f &&
         cheese_style_get_margin_top(&direct) == 5.0f &&
         cheese_style_get_margin_bottom(&direct) == 5.0f &&
         "edges_uniform sets every edge");

  cheese_style_t outer = {
      .corner_radius = cheese_style_radii(1.0f, 2.0f, 3.0f, 4.0f),
      .padding = cheese_style_edges(1.0f, 2.0f, 3.0f, 4.0f),
      .margin = cheese_style_edges_uniform(5.0f),
  };
  cheese_style_t sparse_inner = {0};
  sparse_inner.corner_radius.top_left = cheese_style_px(0.0f);
  sparse_inner.corner_radius.bottom_right = cheese_style_px(0.0f);
  sparse_inner.padding.left = cheese_style_px(0.0f);
  sparse_inner.padding.top = cheese_style_px(0.0f);
  sparse_inner.margin.bottom = cheese_style_px(0.0f);

  cheese_corners_t sparse_corners =
      cheese_style_corners_value(&sparse_inner.corner_radius, -1.0f);
  assert(sparse_corners.top_left == 0.0f && sparse_corners.top_right == -1.0f &&
         sparse_corners.bottom_left == -1.0f &&
         sparse_corners.bottom_right == 0.0f &&
         "corners_value keeps explicit zero and falls back for absent");
  cheese_edges_t sparse_edges =
      cheese_style_edges_value(&sparse_inner.padding, -1.0f);
  assert(sparse_edges.left == 0.0f && sparse_edges.right == -1.0f &&
         sparse_edges.top == 0.0f && sparse_edges.bottom == -1.0f &&
         "edges_value keeps explicit zero and falls back for absent");

  cheese_style_t merged_zero = sparse_inner;
  cheese_style_merge(frame, &merged_zero, &outer);
  cheese_corners_t merged_corners = cheese_style_get_corner_radii(&merged_zero);
  assert(merged_corners.top_left == 0.0f && merged_corners.top_right == 2.0f &&
         merged_corners.bottom_left == 3.0f &&
         merged_corners.bottom_right == 0.0f &&
         "merge keeps explicit zero corners and fills absent ones");
  assert(cheese_style_get_pad_left(&merged_zero) == 0.0f &&
         cheese_style_get_pad_right(&merged_zero) == 2.0f &&
         cheese_style_get_pad_top(&merged_zero) == 0.0f &&
         cheese_style_get_pad_bottom(&merged_zero) == 4.0f &&
         "merge keeps explicit zero padding edges and fills absent ones");
  assert(cheese_style_get_margin_left(&merged_zero) == 5.0f &&
         cheese_style_get_margin_right(&merged_zero) == 5.0f &&
         cheese_style_get_margin_top(&merged_zero) == 5.0f &&
         cheese_style_get_margin_bottom(&merged_zero) == 0.0f &&
         "merge keeps an explicit zero margin edge and fills absent ones");

  cheese_style_t overridden_zero = outer;
  cheese_style_override(frame, &overridden_zero, &sparse_inner);
  cheese_corners_t overridden_corners =
      cheese_style_get_corner_radii(&overridden_zero);
  assert(overridden_corners.top_left == 0.0f &&
         overridden_corners.top_right == 2.0f &&
         overridden_corners.bottom_left == 3.0f &&
         overridden_corners.bottom_right == 0.0f &&
         "override writes explicit zero corners and leaves absent ones");
  assert(cheese_style_get_pad_left(&overridden_zero) == 0.0f &&
         cheese_style_get_pad_right(&overridden_zero) == 2.0f &&
         cheese_style_get_pad_top(&overridden_zero) == 0.0f &&
         cheese_style_get_pad_bottom(&overridden_zero) == 4.0f &&
         "override writes explicit zero padding edges and leaves absent ones");
  assert(cheese_style_get_margin_left(&overridden_zero) == 5.0f &&
         cheese_style_get_margin_right(&overridden_zero) == 5.0f &&
         cheese_style_get_margin_top(&overridden_zero) == 5.0f &&
         cheese_style_get_margin_bottom(&overridden_zero) == 0.0f &&
         "override writes an explicit zero margin edge and leaves absent ones");

  cheese_push_style(&cheese, outer);
  cheese_push_style(&cheese, sparse_inner);
  cheese_style_t resolved_zero;
  cheese_style_resolve_scoped(&cheese, &resolved_zero, CHEESE_ROLE_NONE, null,
                              null);
  cheese_corners_t resolved_corners =
      cheese_style_get_corner_radii(&resolved_zero);
  assert(resolved_corners.top_left == 0.0f &&
         resolved_corners.top_right == 2.0f &&
         resolved_corners.bottom_left == 3.0f &&
         resolved_corners.bottom_right == 0.0f &&
         "scope resolution keeps explicit zero corners over an outer scope");
  assert(cheese_style_get_pad_left(&resolved_zero) == 0.0f &&
         cheese_style_get_pad_right(&resolved_zero) == 2.0f &&
         cheese_style_get_pad_top(&resolved_zero) == 0.0f &&
         cheese_style_get_pad_bottom(&resolved_zero) == 4.0f &&
         "scope resolution keeps explicit zero padding edges");
  assert(cheese_style_get_margin_left(&resolved_zero) == 5.0f &&
         cheese_style_get_margin_right(&resolved_zero) == 5.0f &&
         cheese_style_get_margin_top(&resolved_zero) == 5.0f &&
         cheese_style_get_margin_bottom(&resolved_zero) == 0.0f &&
         "scope resolution keeps an explicit zero margin edge");
  cheese_pop_style(&cheese);
  cheese_pop_style(&cheese);

  cheese_style_t neg = cheese_style_new();
  cheese_style_set_corner_radii(&neg, 1.0f, 2.0f, 3.0f, 4.0f);
  cheese_style_set_corner_radii(&neg, -1.0f, 2.0f, -1.0f, 6.0f);
  assert(!neg.corner_radius.top_left.set && neg.corner_radius.top_right.set &&
         neg.corner_radius.top_right.value == 2.0f &&
         !neg.corner_radius.bottom_left.set &&
         neg.corner_radius.bottom_right.set &&
         neg.corner_radius.bottom_right.value == 6.0f &&
         "a negative corner clears presence while non-negative corners set");
  cheese_style_set_padding_uniform(&neg, -1.0f);
  assert(!neg.padding.left.set && !neg.padding.right.set &&
         !neg.padding.top.set && !neg.padding.bottom.set &&
         "a negative uniform padding clears every edge to inherit");
  cheese_style_set_margin(&neg, 1.0f, -1.0f, 3.0f, 4.0f);
  assert(neg.margin.left.set && neg.margin.left.value == 1.0f &&
         !neg.margin.bottom.set && neg.margin.top.set &&
         neg.margin.top.value == 3.0f && neg.margin.right.set &&
         neg.margin.right.value == 4.0f &&
         "a mixed margin setter clears only the negative edge");

  cheese_style_t opacity = {0};
  assert(cheese_style_get_opacity(&cheese, &opacity) == 1.0f &&
         "opacity defaults to 1 when absent");
  cheese_style_prop_set_f32(&cheese, &opacity, cheese.core_props.opacity, 0.0f);
  assert(cheese_style_get_opacity(&cheese, &opacity) == 0.0f &&
         "an explicit opacity of 0 is a real value");
  cheese_style_prop_remove(&cheese, &opacity, cheese.core_props.opacity);
  assert(cheese_style_get_opacity(&cheese, &opacity) == 1.0f &&
         "removal makes opacity inherit again");
  assert(cheese_style_get_opacity(null, &opacity) == 1.0f &&
         "a missing context falls back to opaque");

  cheese_style_t paint_style = {0};
  cheese_style_set_paint(&cheese, &paint_style,
                         cheese_paint_custom(stub_paint, null));
  cheese_style_t paint_copy = paint_style;
  cheese_style_prop_remove(&cheese, &paint_copy, cheese.core_props.bg_paint);
  assert(cheese_style_prop_get_paint(&paint_copy, cheese.core_props.bg_paint,
                                     (cheese_paint_t){0})
                 .kind == CHEESE_PAINT_NONE &&
         "removing a callback prop from a copy drops it there");
  assert(cheese_style_prop_get_paint(&paint_style, cheese.core_props.bg_paint,
                                     (cheese_paint_t){0})
                 .custom == stub_paint &&
         "removing a callback prop from a copy leaves the original intact");
  cheese_style_t paint_merged = {0};
  cheese_style_merge(frame, &paint_merged, &paint_style);
  g_paint_calls = 0;
  cheese_draw_bg(&cheese, &paint_merged, 0.0f, 0.0f, 10.0f, 10.0f,
                 cheese_color_rgb(1, 2, 3), 0, 1.0f);
  assert(g_paint_calls == 1 &&
         "a callback prop survives merge and still fires");

  cheese_style_t decoration = {0};
  cheese_style_set_border_color(&cheese, &decoration,
                                cheese_color_rgb(10, 20, 30));
  cheese_style_set_border_width(&cheese, &decoration, 2.0f);
  cheese_style_set_focus_ring_color(&cheese, &decoration,
                                    cheese_color_rgb(40, 50, 60));
  cheese_style_set_focus_ring_width(&cheese, &decoration, 3.0f);
  cheese_style_set_focus_ring_offset(&cheese, &decoration, 1.5f);
  assert(cheese_style_prop_get_color(&decoration,
                                     cheese.core_props.border_color,
                                     0) == cheese_color_rgb(10, 20, 30) &&
         "the border color setter writes the core property");
  assert(cheese_style_prop_get_f32(&decoration, cheese.core_props.border_width,
                                   -1.0f) == 2.0f &&
         "the border width setter writes the f32 property");
  assert(cheese_style_prop_get_color(&decoration,
                                     cheese.core_props.focus_ring_color,
                                     0) == cheese_color_rgb(40, 50, 60) &&
         "the focus-ring color setter writes the core property");
  assert(cheese_style_prop_get_f32(
             &decoration, cheese.core_props.focus_ring_width, -1.0f) == 3.0f &&
         "the focus-ring width setter writes the f32 property");
  assert(cheese_style_prop_get_f32(
             &decoration, cheese.core_props.focus_ring_offset, -1.0f) == 1.5f &&
         "the focus-ring offset setter writes the f32 property");

  cheese_style_set_border_width(&cheese, &decoration, 0.0f);
  assert(cheese_style_prop_get_f32(&decoration, cheese.core_props.border_width,
                                   -1.0f) == 0.0f &&
         "an explicit zero border width stays present");
  cheese_style_set_border_inherit(&cheese, &decoration);
  cheese_prop_t border_prop;
  assert(!cheese_style_prop_get(&decoration, cheese.core_props.border_color,
                                &border_prop) &&
         !cheese_style_prop_get(&decoration, cheese.core_props.border_width,
                                &border_prop) &&
         "border inherit removes border color and width");
  assert(cheese_style_prop_get_color(&decoration,
                                     cheese.core_props.focus_ring_color,
                                     0) == cheese_color_rgb(40, 50, 60) &&
         "border inherit leaves the focus ring intact");

  cheese_style_set_focus_ring_inherit(&cheese, &decoration);
  assert(!cheese_style_prop_get(&decoration, cheese.core_props.focus_ring_color,
                                &border_prop) &&
         !cheese_style_prop_get(&decoration, cheese.core_props.focus_ring_width,
                                &border_prop) &&
         !cheese_style_prop_get(
             &decoration, cheese.core_props.focus_ring_offset, &border_prop) &&
         "focus-ring inherit removes every focus-ring property");

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
