/***********************************/

#include <assert.h>
#include <math.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/layout.h>
#include <cheese/core/transform.h>

#include <cheese/widgets/container.h>

/***********************************/

static u32 g_clips = 0;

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
  (void)color;
}

//
//
//

static void count_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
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
    .push_clip = count_clip,
    .pop_clip = stub,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));

  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  assert(cheese_size_resolve(cheese_fill(), 200.0f, 0.0f) == 200.0f);
  assert(cheese_size_resolve(cheese_pct(0.5f), 200.0f, 0.0f) == 100.0f);
  assert(cheese_size_resolve(cheese_px(30.0f), 200.0f, 0.0f) == 30.0f);
  assert(cheese_size_resolve(cheese_fit(), 200.0f, 42.0f) == 42.0f);

  cheese_size_t clamped = cheese_pct(0.9f);
  clamped.max = 50.0f;
  assert(cheese_size_resolve(clamped, 200.0f, 0.0f) == 50.0f && "max clamps");

  cheese_rect_t rounded =
      cheese_rect_from_f32(cheese_rect_f(10.4f, 20.6f, 30.2f, 40.1f));
  assert(rounded.x == 10 && rounded.y == 20 && rounded.w == 31 &&
         rounded.h == 41 && "rect conversion floors origin and ceils extent");
  cheese_rect_f_t expanded = cheese_rect_to_f32((cheese_rect_t){3, 4, 5, 6});
  assert(expanded.x == 3.0f && expanded.y == 4.0f && expanded.w == 5.0f &&
         expanded.h == 6.0f && "rect conversion preserves integer bounds");

  cheese_transform_t shift = cheese_transform_translate(0.4f, 0.6f);
  f32 tx, ty, tw, th;
  cheese_transform_aabb(shift, 10.0f, 20.0f, 30.0f, 40.0f, &tx, &ty, &tw, &th);
  assert(fabsf(tx - 10.4f) < 0.001f && fabsf(ty - 20.6f) < 0.001f &&
         fabsf(tw - 30.0f) < 0.001f && fabsf(th - 40.0f) < 0.001f &&
         "transformed bounds keep fractional logical positions");
  rounded = cheese_rect_from_f32(cheese_rect_f(tx, ty, tw, th));
  assert(rounded.x == 10 && rounded.y == 20 && rounded.w == 31 &&
         rounded.h == 41 && "transformed bounds round at the integer boundary");

  cheese_layout_t preset_row = cheese_layout_row(7.0f);
  assert(preset_row.horizontal && preset_row.spacing == 7.0f &&
         preset_row.cross_mode == CHEESE_SIZE_FIT &&
         "row preset sets horizontal flow and spacing");
  cheese_layout_t preset_col = cheese_layout_column(9.0f);
  assert(!preset_col.horizontal && preset_col.spacing == 9.0f &&
         preset_col.cross_mode == CHEESE_SIZE_FIT &&
         "column preset sets vertical flow and spacing");
  cheese_layout_t preset_row_fill = cheese_layout_row_fill(5.0f);
  assert(preset_row_fill.horizontal && preset_row_fill.spacing == 5.0f &&
         preset_row_fill.cross_mode == CHEESE_SIZE_FILL &&
         preset_row_fill.cross_size == 0.0f &&
         "row fill preset fills the cross axis");
  cheese_layout_t preset_col_fill = cheese_layout_column_fill(6.0f);
  assert(!preset_col_fill.horizontal && preset_col_fill.spacing == 6.0f &&
         preset_col_fill.cross_mode == CHEESE_SIZE_FILL &&
         preset_col_fill.cross_size == 0.0f &&
         "column fill preset fills the cross axis");

  cheese_layout_t source = cheese_layout_default();
  source.x = 10.0f;
  source.y = 20.0f;
  source.width = 300.0f;
  source.height = 120.0f;
  source.origin_x = 10.0f;
  source.origin_y = 20.0f;
  source.align_x = CHEESE_ALIGN_CENTER;
  source.align_y = CHEESE_ALIGN_END;
  source.wrap = true;
  source.columns = 2;
  source.anchor = CHEESE_ANCHOR_BOTTOM_RIGHT;
  source.anchor_dx = 3.0f;
  source.anchor_dy = 4.0f;

  cheese_layout_t boxed = cheese_layout_box(&source, 5.0f, 6.0f, 70.0f, 80.0f);
  assert(boxed.x == 5.0f && boxed.y == 6.0f && boxed.width == 70.0f &&
         boxed.height == 80.0f && boxed.origin_x == 5.0f &&
         boxed.origin_y == 6.0f && boxed.line_cross == 0.0f &&
         boxed.horizontal && boxed.wrap && boxed.columns == 2 &&
         boxed.align_x == CHEESE_ALIGN_CENTER &&
         boxed.align_y == CHEESE_ALIGN_END &&
         boxed.anchor == CHEESE_ANCHOR_FLOW && boxed.anchor_dx == 0.0f &&
         boxed.anchor_dy == 0.0f && "layout box resets geometry and anchor");
  cheese_layout_t boxed_empty = cheese_layout_box(null, 1.0f, 2.0f, 3.0f, 4.0f);
  assert(boxed_empty.width == 3.0f && boxed_empty.height == 4.0f &&
         boxed_empty.spacing == 4.0f && "null base starts from defaults");

  cheese_layout_t derived_row = cheese_layout_row_from(&source, 8.0f);
  assert(derived_row.horizontal && derived_row.spacing == 8.0f &&
         derived_row.cross_mode == CHEESE_SIZE_FIT &&
         derived_row.cross_size == 0.0f && "row derivation resets flow fields");
  assert(derived_row.x == 10.0f && derived_row.y == 20.0f &&
         derived_row.width == 300.0f && derived_row.height == 120.0f &&
         derived_row.origin_x == 10.0f && derived_row.origin_y == 20.0f &&
         derived_row.align_x == CHEESE_ALIGN_CENTER &&
         derived_row.align_y == CHEESE_ALIGN_END && derived_row.wrap &&
         derived_row.columns == 2 &&
         derived_row.anchor == CHEESE_ANCHOR_BOTTOM_RIGHT &&
         derived_row.anchor_dx == 3.0f && derived_row.anchor_dy == 4.0f &&
         "row derivation preserves the box, origin, and settings");

  cheese_layout_t derived_col = cheese_layout_column_from(&source, 11.0f);
  assert(!derived_col.horizontal && derived_col.spacing == 11.0f &&
         derived_col.cross_mode == CHEESE_SIZE_FIT &&
         derived_col.cross_size == 0.0f && derived_col.x == 10.0f &&
         derived_col.width == 300.0f &&
         "column derivation preserves the box and resets flow fields");

  cheese_layout_t null_base = cheese_layout_row_from(null, 13.0f);
  assert(null_base.horizontal && null_base.spacing == 13.0f &&
         null_base.width == 0.0f && "a null base starts from defaults");

  cheese_layout_t overridden = preset_row_fill;
  overridden.horizontal = false;
  overridden.spacing = 2.0f;
  overridden.cross_mode = CHEESE_SIZE_FIXED;
  overridden.cross_size = 25.0f;
  cheese_layout_set_align_y(&overridden, CHEESE_ALIGN_CENTER);
  assert(!overridden.horizontal && overridden.spacing == 2.0f &&
         overridden.cross_mode == CHEESE_SIZE_FIXED &&
         overridden.cross_size == 25.0f &&
         overridden.align_y == CHEESE_ALIGN_CENTER &&
         "preset fields remain explicit and overridable");

  cheese_layout_t row = cheese_layout_default();
  row.x = 0.0f;
  row.y = 0.0f;
  row.width = 100.0f;
  row.height = 100.0f;
  row.origin_x = 0.0f;
  row.origin_y = 0.0f;
  row.spacing = 0.0f;
  cheese_push_layout(&cheese, row);

  f32 w = 40.0f;
  f32 h = 10.0f;
  f32 x, y;

  cheese_layout_place(&cheese, &w, &h, &x, &y);
  assert(x == 0.0f && y == 0.0f);
  cheese_layout_place(&cheese, &w, &h, &x, &y);
  assert(x == 40.0f);
  cheese_layout_place(&cheese, &w, &h, &x, &y);
  assert(x == 80.0f);

  cheese_layout_set_wrap(cheese_current_layout(&cheese), true);
  cheese_layout_place(&cheese, &w, &h, &x, &y);
  assert(x == 0.0f && y == 10.0f && "overflows onto the next line");

  cheese_layout_t sized = cheese_layout_default();
  sized.x = 0.0f;
  sized.y = 0.0f;
  sized.width = 200.0f;
  sized.height = 100.0f;
  sized.origin_x = 0.0f;
  sized.origin_y = 0.0f;
  sized.spacing = 0.0f;
  cheese_push_layout(&cheese, sized);

  f32 sw, sh, sx, sy;
  cheese_layout_place_size(&cheese, cheese_fit(), cheese_px(20.0f), 30.0f,
                           99.0f, &sw, &sh, &sx, &sy);
  assert(sw == 30.0f && sh == 20.0f && sx == 0.0f && sy == 0.0f &&
         "placed FIT uses intrinsic extents");
  cheese_layout_place_size(&cheese, cheese_pct(0.5f), cheese_px(15.0f), 0.0f,
                           0.0f, &sw, &sh, &sx, &sy);
  assert(sw == 100.0f && sh == 15.0f && sx == 30.0f && sy == 0.0f &&
         "placed PERCENT resolves against the layout extent");
  cheese_layout_place_size(&cheese, cheese_px(40.0f), cheese_fill(), 0.0f, 0.0f,
                           &sw, &sh, &sx, &sy);
  assert(sw == 40.0f && sh == 100.0f && sx == 130.0f && sy == 0.0f &&
         "placed FIXED and FILL resolve");
  cheese_pop_layout(&cheese);

  cheese_layout_t fill_box = cheese_layout_default();
  fill_box.width = 200.0f;
  fill_box.height = 100.0f;
  fill_box.x = 0.0f;
  fill_box.y = 0.0f;
  fill_box.origin_x = 0.0f;
  fill_box.origin_y = 0.0f;
  cheese_push_layout(&cheese, fill_box);
  cheese_layout_place_size(&cheese, cheese_fill(), cheese_pct(0.5f), 0.0f, 0.0f,
                           &sw, &sh, &sx, &sy);
  assert(sw == 200.0f && sh == 50.0f && sx == 0.0f && sy == 0.0f &&
         "FILL spans the layout width");
  cheese_pop_layout(&cheese);

  cheese_layout_t col = cheese_layout_default();
  col.horizontal = false;
  col.width = 100.0f;
  col.height = 200.0f;
  col.origin_x = 0.0f;
  col.origin_y = 0.0f;
  cheese_push_layout(&cheese, col);
  cheese_layout_set_cross(cheese_current_layout(&cheese), CHEESE_SIZE_FILL,
                          0.0f);

  f32 cw = 10.0f;
  f32 ch = 10.0f;
  cheese_layout_place(&cheese, &cw, &ch, &x, &y);
  assert(cw == 100.0f && "fill stretches the cross axis");
  assert(y == 0.0f);

  cheese_layout_t grid = cheese_layout_default();
  grid.width = 100.0f;
  grid.height = 100.0f;
  grid.origin_x = 0.0f;
  grid.origin_y = 0.0f;
  grid.spacing = 0.0f;
  cheese_push_layout(&cheese, grid);
  cheese_layout_set_columns(cheese_current_layout(&cheese), 2);

  f32 gw = 40.0f;
  f32 gh = 10.0f;
  f32 gx, gy;

  cheese_layout_place(&cheese, &gw, &gh, &gx, &gy);
  assert(gw == 50.0f && "a grid forces the cell width");
  assert(gx == 0.0f);
  cheese_layout_place(&cheese, &gw, &gh, &gx, &gy);
  assert(gx == 50.0f);
  cheese_layout_place(&cheese, &gw, &gh, &gx, &gy);
  assert(gx == 0.0f && gy == 10.0f && "wraps after the columns");

  cheese_layout_t drift = cheese_layout_default();
  drift.width = 1210.0f;
  drift.height = 100.0f;
  drift.x = 231.0f;
  drift.origin_x = 231.0f;
  drift.spacing = 12.0f;
  cheese_push_layout(&cheese, drift);
  cheese_layout_set_columns(cheese_current_layout(&cheese), 3);

  f32 dw = 30.0f;
  f32 dh = 10.0f;
  f32 dx, dy;
  cheese_layout_place(&cheese, &dw, &dh, &dx, &dy);
  cheese_layout_place(&cheese, &dw, &dh, &dx, &dy);
  cheese_layout_place(&cheese, &dw, &dh, &dx, &dy);
  assert(dy == 0.0f && "float drift does not wrap a filled row");
  assert(dx > 1035.0f && dx < 1055.0f &&
         "the last cell sits on the first line");

  cheese_layout_place(&cheese, &dw, &dh, &dx, &dy);
  assert(dx == 231.0f && dy == 10.0f + 12.0f && "a real overflow still wraps");

  cheese_layout_t cross_box = cheese_layout_default();
  cross_box.horizontal = false;
  cross_box.x = 10.0f;
  cross_box.y = 20.0f;
  cross_box.width = 100.0f;
  cross_box.height = 200.0f;
  cross_box.origin_x = 10.0f;
  cross_box.origin_y = 20.0f;
  cross_box.spacing = 0.0f;
  cheese_push_layout(&cheese, cross_box);

  f32 vw = 40.0f, vh = 10.0f, vx, vy;
  cheese_layout_set_align_x(cheese_current_layout(&cheese), CHEESE_ALIGN_START);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 10.0f && vy == 20.0f && "cross start");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_x(cheese_current_layout(&cheese),
                            CHEESE_ALIGN_CENTER);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 40.0f && vy == 30.0f && "cross center");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_x(cheese_current_layout(&cheese), CHEESE_ALIGN_END);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 70.0f && vy == 40.0f && "cross end");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_x(cheese_current_layout(&cheese), CHEESE_ALIGN_FILL);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 10.0f && vw == 100.0f && vy == 50.0f && "cross fill");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_x(cheese_current_layout(&cheese), CHEESE_ALIGN_START);
  cheese_layout_set_align_y(cheese_current_layout(&cheese), CHEESE_ALIGN_END);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 10.0f && vy == 60.0f && "flow keeps the main axis");
  cheese_pop_layout(&cheese);

  cheese_layout_t row_box = cheese_layout_default();
  row_box.x = 10.0f;
  row_box.y = 20.0f;
  row_box.width = 200.0f;
  row_box.height = 60.0f;
  row_box.origin_x = 10.0f;
  row_box.origin_y = 20.0f;
  row_box.spacing = 0.0f;
  cheese_push_layout(&cheese, row_box);

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_y(cheese_current_layout(&cheese), CHEESE_ALIGN_START);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 10.0f && vy == 20.0f && "row start");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_y(cheese_current_layout(&cheese),
                            CHEESE_ALIGN_CENTER);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 50.0f && vy == 45.0f && "row center");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_y(cheese_current_layout(&cheese), CHEESE_ALIGN_END);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 90.0f && vy == 70.0f && "row end");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_y(cheese_current_layout(&cheese), CHEESE_ALIGN_FILL);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 130.0f && vy == 20.0f && vh == 60.0f && "row fill");

  vw = 40.0f;
  vh = 10.0f;
  cheese_layout_set_align_x(cheese_current_layout(&cheese),
                            CHEESE_ALIGN_CENTER);
  cheese_layout_set_align_y(cheese_current_layout(&cheese), CHEESE_ALIGN_START);
  cheese_layout_place(&cheese, &vw, &vh, &vx, &vy);
  assert(vx == 170.0f && vy == 20.0f && "row flow ignores align_x");
  cheese_pop_layout(&cheese);

  cheese_layout_t align_box = cheese_layout_default();
  align_box.x = 10.0f;
  align_box.y = 20.0f;
  align_box.width = 100.0f;
  align_box.height = 60.0f;
  cheese_layout_set_align_x(&align_box, CHEESE_ALIGN_CENTER);
  cheese_layout_set_align_y(&align_box, CHEESE_ALIGN_END);
  f32 bw = 40.0f, bh = 10.0f, bx, by;
  cheese_layout_get_aligned_pos(&align_box, &bw, &bh, &bx, &by);
  assert(bx == 40.0f && by == 70.0f && "aligned box extents");

  cheese_layout_set_align_x(&align_box, CHEESE_ALIGN_FILL);
  cheese_layout_set_align_y(&align_box, CHEESE_ALIGN_FILL);
  bw = 40.0f;
  bh = 10.0f;
  cheese_layout_get_aligned_pos(&align_box, &bw, &bh, &bx, &by);
  assert(bx == 10.0f && by == 20.0f && bw == 100.0f && bh == 60.0f &&
         "aligned box fill");

  cheese_begin_scroll(&cheese, null, (cheese_semantics_t){0}, 10.0f, 10.0f,
                      100.0f, 100.0f, cheese_val_f32(20.0f),
                      cheese_val_f32(30.0f));
  cheese_layout_t *scroll = cheese_current_layout(&cheese);
  assert(scroll->x == -10.0f && scroll->y == -20.0f &&
         "children are offset by -scroll");
  cheese_end_scroll(&cheese);
  assert(g_clips > 0 && "the viewport clips");

  cheese_layout_t anchor_box = cheese_layout_default();
  anchor_box.width = 100.0f;
  anchor_box.height = 100.0f;
  anchor_box.origin_x = 0.0f;
  anchor_box.origin_y = 0.0f;
  cheese_push_layout(&cheese, anchor_box);

  f32 aw = 20.0f, ah = 10.0f, ax, ay;
  cheese_push_anchor(&cheese, CHEESE_ANCHOR_BOTTOM_RIGHT, 5.0f, 5.0f);
  cheese_layout_place(&cheese, &aw, &ah, &ax, &ay);
  assert(ax == 75.0f && ay == 85.0f && "bottom-right anchor insets");
  cheese_pop_anchor(&cheese);

  cheese_push_anchor(&cheese, CHEESE_ANCHOR_CENTER, 0.0f, 0.0f);
  aw = 20.0f;
  ah = 10.0f;
  cheese_layout_place(&cheese, &aw, &ah, &ax, &ay);
  assert(ax == 40.0f && ay == 45.0f && "center anchor");
  cheese_pop_anchor(&cheese);

  f32 fw = 20.0f, fh = 10.0f, fx, fy;
  cheese_push_anchor(&cheese, CHEESE_ANCHOR_TOP_RIGHT, 0.0f, 0.0f);
  cheese_layout_place(&cheese, &fw, &fh, &fx, &fy);
  cheese_pop_anchor(&cheese);
  assert(fx == 80.0f && fy == 0.0f && "anchor leaves the flow cursor alone");

  cheese_pop_layout(&cheese);

  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
