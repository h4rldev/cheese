#ifndef CHEESE_TYPES_H
#define CHEESE_TYPES_H

/***********************************/

#include <htils/arena.h>
#include <htils/atomic_types.h>
#include <htils/basictypes.h>
#include <htils/string.h>
#include <htils/stringmap.h>
#include <htils/thread.h>

/***********************************/

/** @brief An RGB(A) color, packed as `0xAARRGGBB`. */
typedef u32 cheese_color_t;

//
//
//

/**
 * @brief Pack an RGBA color.
 *
 * @param r Red channel, `0..255`.
 * @param g Green channel, `0..255`.
 * @param b Blue channel, `0..255`.
 * @param a Alpha channel, `0..255`, where `0` is transparent.
 *
 * @return The packed `0xAARRGGBB` value.
 */
#define cheese_color_rgba(r, g, b, a)                                          \
  ((cheese_color_t)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))
#define cheese_color_rgb(r, g, b) cheese_color_rgba(r, g, b, 255)
#define cheese_color_hex(hex) ((cheese_color_t)(hex))

//
//
//

/** @brief A linear (four-corner) color field for a rectangle fill. */
typedef struct {
  cheese_color_t top_left, top_right, bottom_right, bottom_left;
} cheese_gradient_t;

//
//
//

/**
 * @brief Build a solid four-corner fill from one color.
 *
 * @param color The fill color.
 *
 * @return A gradient with all four corners equal to @p color.
 */
static inline cheese_gradient_t cheese_gradient_solid(cheese_color_t color) {
  return (cheese_gradient_t){color, color, color, color};
}

//
//
//

/** @brief One vertex of a two-dimensional triangle list. */
typedef struct {
  f32 x, y;
  cheese_color_t color;
} cheese_vertex_t;

//
//
//

/** @brief Log severity. */
typedef enum {
  CHEESE_LOG_DEBUG,
  CHEESE_LOG_INFO,
  CHEESE_LOG_WARNING,
  CHEESE_LOG_ERROR,
  CHEESE_LOG_FATAL,
} cheese_log_level_t;

//
//
//

typedef struct cheese cheese_t;
typedef struct cheese_renderer cheese_renderer_t;
typedef struct cheese_font cheese_font_t;
typedef struct cheese_font_size_variant cheese_font_size_variant_t;
typedef struct cheese_state cheese_state_t;
typedef struct cheese_state_store cheese_state_store_t;

//
//
//

/** @brief Four per-corner radii, ordered top-left, top-right, bottom-right,
 * bottom-left. */
typedef struct {
  f32 top_left,     /**< Top-left radius. */
      top_right,    /**< Top-right radius. */
      bottom_right, /**< Bottom-right radius. */
      bottom_left;  /**< Bottom-left radius. */
} cheese_corners_t;

//
//
//

/**
 * @brief Build a concrete per-corner radius value.
 * @details Corner order is clockwise from the top-left: top-left,
 * top-right, bottom-right, bottom-left.
 *
 * @param top_left The top-left radius.
 * @param top_right The top-right radius.
 * @param bottom_right The bottom-right radius.
 * @param bottom_left The bottom-left radius.
 *
 * @return The four-corner value.
 */
static inline cheese_corners_t
cheese_corners(f32 top_left, f32 top_right, f32 bottom_right, f32 bottom_left) {
  return (cheese_corners_t){top_left, top_right, bottom_right, bottom_left};
}

//
//
//

/**
 * @brief A 2D affine transform.
 * @details Maps @c (x, y) to @c (a*x + c*y + e, b*x + d*y + f). The six
 * values are the row-major 2x3 matrix @c [a c e; b d f]. Construct one with
 * @ref cheese_transform_translate, @ref cheese_transform_scale,
 * @ref cheese_transform_rotate or @ref cheese_transform_identity, and compose
 * with @ref cheese_transform_mul.
 */
typedef struct {
  f32 a; /**< Row 1, column 1. */
  f32 b; /**< Row 2, column 1. */
  f32 c; /**< Row 1, column 2. */
  f32 d; /**< Row 2, column 2. */
  f32 e; /**< Row 1 translation. */
  f32 f; /**< Row 2 translation. */
} cheese_transform_t;

//
//
//

/** @brief An integer screen rectangle. */
typedef struct {
  i32 x, y;
  u32 w, h;
} cheese_rect_t;

//
//
//

/** @brief A logical floating-point rectangle. */
typedef struct {
  f32 x, /**< The left edge. */
      y, /**< The top edge. */
      w, /**< The width. */
      h; /**< The height. */
} cheese_rect_f_t;

//
//
//

/**
 * @brief Build a logical floating-point rectangle.
 *
 * @param x,y The top-left position.
 * @param w,h The width and height.
 *
 * @return The rect value.
 */
static inline cheese_rect_f_t cheese_rect_f(f32 x, f32 y, f32 w, f32 h) {
  return (cheese_rect_f_t){x, y, w, h};
}

//
//
//

/** @brief Four edge values (left, top, right, bottom). */
typedef struct {
  f32 left,   /**< The left edge. */
      top,    /**< The top edge. */
      right,  /**< The right edge. */
      bottom; /**< The bottom edge. */
} cheese_edges_t;

//
//
//

/**
 * @brief Build a concrete four-edge value.
 * @details Edge order is left, top, right, bottom, the same as the border
 * side order.
 *
 * @param left The left edge.
 * @param top The top edge.
 * @param right The right edge.
 * @param bottom The bottom edge.
 *
 * @return The four-edge value.
 */
static inline cheese_edges_t cheese_edges(f32 left, f32 top, f32 right,
                                          f32 bottom) {
  return (cheese_edges_t){left, top, right, bottom};
}

//
//
//

/**
 * @brief An optional logical length with explicit presence.
 * @details A zero-initialized wrapper inherits from an outer scope. When
 * @c set is True, @c value is the real length even when it is `0`, so an
 * explicit zero geometry component is distinct from an absent one.
 */
typedef struct {
  f32 value; /**< The length in logical pixels when set. */
  b32 set;   /**< True when present; False when inherited. */
} cheese_style_len_t;

//
//
//

/** @brief Four optional per-corner radii, ordered top-left, top-right,
 * bottom-right, bottom-left. */
typedef struct {
  cheese_style_len_t top_left;
  cheese_style_len_t top_right;
  cheese_style_len_t bottom_right;
  cheese_style_len_t bottom_left;
} cheese_style_corners_t;

//
//
//

/** @brief Four optional per-edge lengths (left, top, right, bottom). */
typedef struct {
  cheese_style_len_t left;
  cheese_style_len_t top;
  cheese_style_len_t right;
  cheese_style_len_t bottom;
} cheese_style_edges_t;

//
//
//

/** @brief Cross-axis alignment. */
typedef enum {
  CHEESE_ALIGN_START,
  CHEESE_ALIGN_CENTER,
  CHEESE_ALIGN_END,
  CHEESE_ALIGN_FILL,
  CHEESE_ALIGN_MAX,
} cheese_alignment_t;

//
//
//

/**
 * @brief An optional horizontal alignment with explicit presence.
 * @details A zero-initialized value follows the inherited `"text/align"` (for
 * a table column, the header's resolved alignment). When @c set is True,
 * @c value is the alignment even when it is @ref CHEESE_ALIGN_START, so an
 * explicit START is distinct from an absent override.
 */
typedef struct {
  cheese_alignment_t value; /**< The alignment when set. */
  b32 set;                  /**< True when present; False when inherited. */
} cheese_align_opt_t;

//
//
//

/**
 * @brief Mark a horizontal alignment as present.
 * @details Stores @p align with @c set True, so an explicit
 * @ref CHEESE_ALIGN_START is distinct from an absent override.
 *
 * @param align The alignment to store.
 *
 * @return The present optional alignment.
 */
static inline cheese_align_opt_t cheese_align(cheese_alignment_t align) {
  return (cheese_align_opt_t){.value = align, .set = true};
}

//
//
//

/** @brief How a size spec resolves. */
typedef enum {
  CHEESE_SIZE_FIT,     // intrinsic content size
  CHEESE_SIZE_FILL,    // the container's extent
  CHEESE_SIZE_FIXED,   // exact pixels (value)
  CHEESE_SIZE_PERCENT, // value (0..1) of the container's extent
  CHEESE_SIZE_MAX,
} cheese_size_mode_t;

//
//
//

/** @brief A size relative to the available extent, with optional clamps. */
typedef struct {
  cheese_size_mode_t mode;
  f32 value; // FIXED: pixels; PERCENT: fraction (0..1)
  f32 min;   // 0 = none
  f32 max;   // 0 = none
} cheese_size_t;

//
//
//

/** @brief How an image fits its box. */
typedef enum {
  CHEESE_FIT_STRETCH, // ignore aspect ratio, fill the box
  CHEESE_FIT_CONTAIN, // fit inside, preserving aspect (letterbox)
  CHEESE_FIT_COVER,   // fill, preserving aspect (crop)
} cheese_fit_t;

//
//
//

/**
 * @brief Where a widget sits within its layout's content box.
 * @details @ref CHEESE_ANCHOR_FLOW is the default (normal cursor placement).
 * The rest place the next widget at that position of the content box and do
 * not advance the cursor, so it leaves the flow untouched. Push one with
 * @ref cheese_push_anchor.
 */
typedef enum {
  CHEESE_ANCHOR_FLOW,
  CHEESE_ANCHOR_TOP_LEFT,
  CHEESE_ANCHOR_TOP_CENTER,
  CHEESE_ANCHOR_TOP_RIGHT,
  CHEESE_ANCHOR_CENTER_LEFT,
  CHEESE_ANCHOR_CENTER,
  CHEESE_ANCHOR_CENTER_RIGHT,
  CHEESE_ANCHOR_BOTTOM_LEFT,
  CHEESE_ANCHOR_BOTTOM_CENTER,
  CHEESE_ANCHOR_BOTTOM_RIGHT,
} cheese_anchor_t;

//
//
//

/** @brief The flow/anchor state of a container's children. */
typedef struct {
  f32 x, y;
  f32 width;
  f32 height;
  f32 origin_x, origin_y; // inner origin (wrapping resets to this)
  b32 horizontal;
  f32 spacing;
  cheese_alignment_t align_x;
  cheese_alignment_t align_y;
  b32 wrap;
  u32 columns; // 0 = off; otherwise a grid of this many columns
  cheese_size_mode_t cross_mode; // FIT | FILL | FIXED
  f32 cross_size;
  f32 line_cross;
  cheese_anchor_t anchor;   // FLOW = normal cursor placement
  f32 anchor_dx, anchor_dy; // inset from the anchored edges
} cheese_layout_t;

//
//
//

/** @brief Pixel format of an uploaded texture. */
typedef enum {
  CHEESE_TEXTURE_RGBA8,
  CHEESE_TEXTURE_R8,
} cheese_texture_format_t;

//
//
//

/** @brief Filtering applied within one texture image when sampling. */
typedef enum {
  CHEESE_TEXTURE_FILTER_POINT,
  CHEESE_TEXTURE_FILTER_LINEAR,
} cheese_texture_filter_mode_t;

//
//
//

/** @brief How mip levels are selected and blended when sampling. */
typedef enum {
  CHEESE_TEXTURE_MIP_NONE,
  CHEESE_TEXTURE_MIP_POINT,
  CHEESE_TEXTURE_MIP_LINEAR,
} cheese_texture_mip_mode_t;

//
//
//

/** @brief Sampling configuration for a texture. */
typedef struct {
  cheese_texture_filter_mode_t min_filter; /**< Filtering when minifying. */
  cheese_texture_filter_mode_t mag_filter; /**< Filtering when magnifying. */
  cheese_texture_mip_mode_t mip_filter; /**< Mip level selection and blend. */
  u32 anisotropy; /**< Maximum anisotropy factor; 0 or 1 disables it. */
} cheese_texture_filter_t;

//
//
//

/** @brief A renderer texture handle plus its pixel size (0 id = none). */
typedef struct {
  u32 id;
  u32 width, height;
} cheese_texture_t;

//
//
//

/** @brief Sides of a rounded-rect border ring (a bitmask). */
typedef enum {
  CHEESE_SIDE_NONE = 0,
  CHEESE_SIDE_LEFT = (1 << 0),
  CHEESE_SIDE_TOP = (1 << 1),
  CHEESE_SIDE_RIGHT = (1 << 2),
  CHEESE_SIDE_BOTTOM = (1 << 3),
  CHEESE_SIDE_ALL = CHEESE_SIDE_LEFT | CHEESE_SIDE_TOP | CHEESE_SIDE_RIGHT |
                    CHEESE_SIDE_BOTTOM,
} cheese_side_t;

//
//
//

/**
 * @brief A resolved rounded-rect border ring.
 *
 * @details Per-side widths and colors are ordered left, top, right, and bottom;
 * per-corner colors are ordered top-left, top-right, bottom-right,
 * bottom-left. A zero corner color blends the two adjacent side colors along
 * an arc (see @ref cheese_border_run_t). This is plain data: build it by hand
 * for a fully custom border, or let @ref cheese_border_ring_resolve fill it
 * from a style's border properties.
 */
typedef struct {
  f32 width[4];            /**< Per-side thickness, left/top/right/bottom. */
  cheese_color_t color[4]; /**< Per-side color, left/top/right/bottom. */
  cheese_color_t corner_color[4]; /**< Corner colors, TL/TR/BR/BL; 0 = blend. */
  cheese_corners_t radius;        /**< Outer corner radii. */
  u32 sides; /**< @ref cheese_side_t mask of enabled sides. */
} cheese_border_ring_t;

//
//
//

/**
 * @brief One chord of a border ring's stroked path.
 *
 * @details The ring is a closed band between an outer and an inner edge.
 * A run is the quad swept between two consecutive path stations: the outer
 * edge from `(outer_x0, outer_y0)` to `(outer_x1, outer_y1)` and the inner
 * edge from `(inner_x0, inner_y0)` to `(inner_x1, inner_y1)`, all in logical
 * (unscaled) coordinates. `s0`/`s1` are the cumulative arc lengths along the
 * outer edge, so stroke code can place dashes continuously around the whole
 * perimeter. `part` groups consecutive runs: the default ring puts every side
 * and every corner in its own part, and a dash pattern restarts at each part
 * so straight edges and corners stay visually consistent. `color` is the run's
 * fill color.
 */
typedef struct {
  f32 outer_x0, outer_y0; /**< Outer edge start. */
  f32 outer_x1, outer_y1; /**< Outer edge end. */
  f32 inner_x0, inner_y0; /**< Inner edge start. */
  f32 inner_x1, inner_y1; /**< Inner edge end. */
  f32 s0, s1;             /**< Arc-length span along the outer edge. */
  cheese_color_t color;   /**< Run fill color. */
  u32 part;               /**< Part id; the dash pattern restarts per part. */
} cheese_border_run_t;

//
//
//

/**
 * @brief How a style's shadow is painted relative to its box.
 * @details @ref CHEESE_SHADOW_OUTER draws the shadow behind the box and outside
 * its silhouette: @ref CHEESE_SHADOW_INSET draws the shadow inside the box
 * after the fill, clipped to the rounded box.
 */
typedef enum {
  CHEESE_SHADOW_OUTER,
  CHEESE_SHADOW_INSET,
} cheese_shadow_mode_t;

//
//
//

/**
 * @brief Renderer post-processing effect hooks.
 * @details Optional per-backend effects that read the frame's color
 * attachment, grouped off the main draw vtable. A backend leaves any slot it
 * does not implement null; The draw layer then falls back to its plain fill.
 */
typedef struct {
  void (*backdrop_blur)(void *userdata, f32 x, f32 y, f32 w, f32 h,
                        cheese_corners_t radius,
                        f32 blur); /** < Blur the backdrop behind a rect, so its
                                      fill composites over frosted glass. */
  void (*draw_shadow)(
      void *userdata, f32 x, f32 y, f32 w, f32 h, cheese_corners_t radius,
      cheese_color_t color, f32 blur, f32 spread, f32 offset_x, f32 offset_y,
      cheese_shadow_mode_t mode); /** < Draw a soft shadow behind a rect as one
                                     pass; see @ref cheese_shadow_mode_t */

  /**
   * @brief Optional analytic stroke of a uniform rounded-rect border.
   * @details Draws one anti-aliased ring of @p width inside the rounded box,
   * with no tessellation, so a border's outer and inner edges are exact. A
   * backend without the slot leaves it null and the draw layer falls back to
   * stroke runs and triangles.
   *
   * @param userdata The backend's own state.
   * @param x The box's left edge, in device pixels.
   * @param y The box's top edge, in device pixels.
   * @param w The box's width, in device pixels.
   * @param h The box's height, in device pixels.
   * @param radius The outer corner radii, in device pixels.
   * @param width The border thickness, in device pixels.
   * @param color The border color.
   *
   * @pre @p w and @p h are positive and @p width is positive.
   */
  void (*draw_rect_stroke)(void *userdata, f32 x, f32 y, f32 w, f32 h,
                           cheese_corners_t radius, f32 width,
                           cheese_color_t color);
} cheese_renderer_effects_t;

//
//
//

/**
 * @brief The renderer plugin boundary.
 * @details The only backend-specific seam in cheese: the consumer fills
 * this with the functions its renderer (butter, SDL, Sokol, ...)
 * implements.
 */
struct cheese_renderer {
  void *userdata;
  b32 sdf_text;
  void (*draw_rect)(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                    f32 w, f32 h, cheese_color_t color);
  void (*draw_rect_gradient)(void *userdata, cheese_corners_t radius, f32 x,
                             f32 y, f32 w, f32 h, cheese_gradient_t colors);
  void (*draw_triangles)(void *userdata, const cheese_vertex_t *vertices,
                         u32 count);
  void (*draw_texture)(void *userdata, f32 x, f32 y, f32 w, f32 h,
                       u32 texture_id, cheese_color_t color);
  void (*draw_line)(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                    f32 thickness, cheese_color_t color);
  void (*draw_arc)(void *userdata, f32 cx, f32 cy, f32 radius, f32 start_angle,
                   f32 end_angle, f32 thickness, cheese_color_t color);
  void (*draw_text)(void *userdata, f32 x, f32 y, const string *text,
                    cheese_font_t *font, cheese_color_t color, f32 scale);
  void (*set_transform)(
      void *userdata,
      cheese_transform_t transform); /**< Apply a device-space transform to
                                        later draws (optional). */
  void (*push_clip)(void *userdata, f32 x, f32 y, f32 w, f32 h);
  void (*push_clip_rounded)(void *userdata, f32 x, f32 y, f32 w, f32 h,
                            cheese_corners_t radius); /**< Optional; null falls
                                                         back to push_clip. */
  void (*pop_clip)(void *userdata);

  i32 (*create_texture)(void *userdata, u32 width, u32 height,
                        cheese_texture_format_t format, const u8 *data,
                        b32 mipmaps); /**< True requests a full mip chain. */
  void (*set_texture_filter)(
      void *userdata, u32 texture_id,
      cheese_texture_filter_t
          filter); /**< Optional; null keeps the backend's default. */
  void (*delete_texture)(void *userdata, u32 texture_id);
  void (*update_texture_region)(void *userdata, u32 texture_id, i32 x, i32 y,
                                u32 w, u32 h, const void *data, u64 data_size);

  void (*flush_deferred)(void *userdata);
  void (*flush_draws)(void *userdata);
  cheese_renderer_effects_t effects;
};

// E
//
//

/** @brief The value type a state slot holds. */
typedef enum {
  CHEESE_STATE_BOOL,
  CHEESE_STATE_I32,
  CHEESE_STATE_U32,
  CHEESE_STATE_F32,
  CHEESE_STATE_F64,
  CHEESE_STATE_STR,
  CHEESE_STATE_COUNT,
} cheese_state_type_t;

//
//
//

/**
 * @brief Callback invoked when a subscribed state value changes.
 *
 * @param state The state value that changed.
 * @param userdata The userdata passed at subscription time.
 */
typedef void (*cheese_state_handler_t)(cheese_state_t *state, void *userdata);

//
//
//

/** @brief One subscription to a state value's changes. */
typedef struct {
  u64 id;
  cheese_state_handler_t handler;
  void *userdata;
  u64 last_version;
  u64 created_epoch; /**< Dispatch epoch the subscription was created in. */
} cheese_state_subscription_t;

//
//
//

/** @brief A standalone, thread-safe store of typed values. */
struct cheese_state_store {
  arena_t *arena;
  htils_mutex_t mtx;
  cheese_state_t **states; // Dynamic array.
  atomic_u32 batch_depth;
  atomic_b32 frame_needed;
  atomic_b32 batch_pending;
  atomic_u64 generation;
  u64 dispatch_epoch; /**< Incremented at the start of every dispatch. */
};

//
//
//

/** @brief One typed, named value in a store. */
struct cheese_state {
  cheese_state_store_t *store;
  const cstr *name;
  cheese_state_type_t type;
  atomic_u64 version;
  atomic_b32
      bound; /**< Frame-scoped: cleared in cheese_begin, set by bind_*. */
  union {
    atomic_b32 as_b32;
    atomic_i32 as_i32;
    atomic_u32 as_u32;
    atomic_f32 as_f32;
    atomic_f64 as_f64;
    _Atomic(cstr *) as_str;
  } value;

  arena_t *str_arenas[2]; /**< Alternating storage for a string value; the
                               stale slot is cleared when it is replaced. */
  u32 str_next;           /**< Next @ref str_arenas slot to write (0 or 1). */

  u64 next_sub_id;
  cheese_state_subscription_t *subs; // Dynamic array.
};

//
//
//

/**
 * @brief A widget data value: either a state binding or a literal.
 * @details When @c state is non-null the value is read from, and written to,
 * that state; otherwise @c literal is used directly.
 */
typedef struct {
  cheese_state_t *state;
  union {
    b32 b32;
    i32 i32;
    u32 u32;
    f32 f32;
    f64 f64;
    const cstr *str;
  } literal;
} cheese_value_t;

/**
 * @brief Build a literal @ref cheese_value_t.
 * @details The value is copied into the value itself, so no state is bound and
 * no frame wake follows a change.
 *
 * @param v The literal value.
 *
 * @return A value carrying @p v.
 */
#define cheese_val_b32(v) ((cheese_value_t){.literal.b32 = (v)})
#define cheese_val_i32(v) ((cheese_value_t){.literal.i32 = (v)})
#define cheese_val_u32(v) ((cheese_value_t){.literal.u32 = (v)})
#define cheese_val_f32(v) ((cheese_value_t){.literal.f32 = (v)})
#define cheese_val_f64(v) ((cheese_value_t){.literal.f64 = (v)})
#define cheese_val_str(v) ((cheese_value_t){.literal.str = (v)})

/**
 * @brief Build a state-bound @ref cheese_value_t.
 * @details A widget that reads a bound value registers a dependency, so a
 * change to @p s wakes a frame.
 *
 * @param s The state value to bind.
 *
 * @return A value bound to @p s.
 */
#define cheese_val_state(s) ((cheese_value_t){.state = (s)})

//
//
//

/** @brief The role a semantics node plays. */
typedef enum {
  CHEESE_ROLE_NONE,
  CHEESE_ROLE_ROOT,
  CHEESE_ROLE_CONTAINER,
  CHEESE_ROLE_BUTTON,
  CHEESE_ROLE_CHECKBOX,
  CHEESE_ROLE_RADIO,
  CHEESE_ROLE_SLIDER,
  CHEESE_ROLE_SCROLLBAR,
  CHEESE_ROLE_PROGRESS_BAR,
  CHEESE_ROLE_TAB,
  CHEESE_ROLE_TEXT_INPUT,
  CHEESE_ROLE_LABEL,
  CHEESE_ROLE_IMAGE,
  CHEESE_ROLE_DROPDOWN,
  CHEESE_ROLE_LIST,
  CHEESE_ROLE_LIST_ITEM,
  CHEESE_ROLE_MENU_ITEM,
  CHEESE_ROLE_SCROLL,
  CHEESE_ROLE_MAX,
} cheese_role_t;

//
//
//

/** @brief Interaction-state bits reported on a semantics node. */
typedef enum {
  CHEESE_STATE_FOCUSED = 1 << 0,
  CHEESE_STATE_HOVERED = 1 << 1,
  CHEESE_STATE_PRESSED = 1 << 2,
  CHEESE_STATE_DISABLED = 1 << 3,
  CHEESE_STATE_CHECKED = 1 << 4,
  CHEESE_STATE_ACTIVE = 1 << 5,
} cheese_semantics_state_t;

//
//
//

/**
 * @brief A widget's accessibility/inspection descriptor.
 * @details Optional; zero-init for pure defaults. @c key gives a stable
 * identity (wins over the derived id), @c name is the a11y name (falls back to
 * the label binding), and @c role overrides the widget's default role.
 */
typedef struct {
  const cstr *key;
  const cstr *name;
  cheese_role_t role;
  const cstr *description;
} cheese_semantics_t;

//
//
//

/**
 * @brief One node of the per-frame semantics tree.
 * @details A flat array linked by indices (@c parent, @c first_child /
 * @c last_child, @c next_sibling). Rebuilt every frame. @c bounds are logical
 * units; a consumer publishing them to the OS must multiply them by the frame's
 * @c content scale.
 */
typedef struct {
  u64 id;
  cheese_role_t role;
  u32 state; // cheese_semantics_state_t bits

  i32 parent;
  i32 first_child;
  i32 last_child;
  i32 next_sibling;

  cheese_rect_t bounds;

  const cstr *key;
  const cstr *name;
  const cstr *value;
  const cstr *description;
} cheese_semantics_node_t;

//
//
//

/** @brief A read-only view of a captured semantics tree. */
typedef struct {
  const cheese_semantics_node_t *nodes;
  u64 count;
} cheese_semantics_snapshot_t;

//
//
//

/**
 * @brief One shaped glyph: its destination quad and atlas coordinates.
 * @details Produced by @ref cheese_font_shape_run so a renderer backend only
 * has to draw a textured quad, without linking HarfBuzz itself.
 */
typedef struct {
  f32 x, y;             // destination top-left
  f32 w, h;             // destination size
  f32 u0, v0, u1, v1;   // atlas texture coordinates
  u32 texture_id;       // the glyph atlas texture
  cheese_color_t color; // tint
} cheese_glyph_quad_t;

//
//
//

/**
 * @brief Receives one shaped glyph quad.
 *
 * @param userdata The userdata passed to @ref cheese_font_shape_run.
 * @param quad The glyph's destination quad and atlas coordinates.
 */
typedef void (*cheese_glyph_emit_fn)(void *userdata,
                                     const cheese_glyph_quad_t *quad);

//
//
//

/**
 * @brief A per-glyph draw hook.
 * @details Called for every shaped glyph of a run drawn through
 * @ref cheese_draw_text when the resolved style carries the inherited
 * `"text/glyph"` property. The hook may mutate the quad's position, size,
 * color, or atlas rectangle before the backend draws it, which is enough for
 * per-character effects (wave, rainbow, per-glyph jitter) on any widget's text.
 * It is draw-only: mutating @c quad never changes layout, measurement, hit
 * testing or semantics. A time-driven filter must call
 * @ref cheese_request_frame itself while it is moving; the frame loop does not
 * schedule frames for a hook.
 *
 * @param cheese The active frame (read @c cheese->time for periodic effects).
 * @param quad The glyph's destination quad and atlas coordinates, in device
 * pixels.
 * @param index Zero-based index of this glyph within the run.
 * @param count Number of glyphs in the run.
 * @param userdata The value supplied alongside the hook.
 */
typedef void (*cheese_glyph_filter_fn)(cheese_t *cheese,
                                       cheese_glyph_quad_t *quad, u32 index,
                                       u32 count, void *userdata);

//
//
//

/**
 * @brief A per-glyph draw hook and its userdata.
 * @details Stored as the `"text/glyph"` core property (copied into the frame
 * arena by @ref cheese_style_set_text_glyph), so any style can filter the
 * glyphs of every descendant text run. An absent filter draws normally.
 */
typedef struct {
  cheese_glyph_filter_fn fn; /**< The hook, or null for no filtering. */
  void *userdata;            /**< Passed to @ref fn unchanged. */
} cheese_glyph_filter_t;

//
//
//

/**
 * @brief Direction one text run is shaped in.
 * @details @ref CHEESE_TEXT_DIRECTION_AUTO leaves the direction to the
 * surrounding layout, so a run keeps the left-to-right shaping every
 * measurement path uses; an explicit direction overrides it.
 */
typedef enum {
  CHEESE_TEXT_DIRECTION_AUTO,
  CHEESE_TEXT_DIRECTION_LTR,
  CHEESE_TEXT_DIRECTION_RTL,
} cheese_text_direction_t;

//
//
//

/** @brief Cursor shapes cheese can request from the window layer. */
typedef enum {
  CHEESE_CURSOR_DEFAULT,
  CHEESE_CURSOR_POINTER,
  CHEESE_CURSOR_HAND,
  CHEESE_CURSOR_GRABBING,
  CHEESE_CURSOR_TEXT,
  CHEESE_CURSOR_MOVE,
  CHEESE_CURSOR_RESIZE_EW,
  CHEESE_CURSOR_RESIZE_NS,
  CHEESE_CURSOR_RESIZE_NESW,
  CHEESE_CURSOR_RESIZE_NWSE,
  CHEESE_CURSOR_NOT_ALLOWED,
  CHEESE_CURSOR_WAIT,
  CHEESE_CURSOR_MAX,
} cheese_cursor_t;

//
//
//

/** @brief Named keyboard keys. Text arrives separately as codepoints. */
typedef enum {
  CHEESE_KEY_UNKNOWN,

  CHEESE_KEY_TAB,
  CHEESE_KEY_ENTER,
  CHEESE_KEY_SPACE,
  CHEESE_KEY_ESCAPE,
  CHEESE_KEY_BACKSPACE,
  CHEESE_KEY_DELETE,

  CHEESE_KEY_LEFT,
  CHEESE_KEY_RIGHT,
  CHEESE_KEY_UP,
  CHEESE_KEY_DOWN,
  CHEESE_KEY_HOME,
  CHEESE_KEY_END,
  CHEESE_KEY_PAGE_UP,
  CHEESE_KEY_PAGE_DOWN,

  CHEESE_KEY_A,
  CHEESE_KEY_B,
  CHEESE_KEY_C,
  CHEESE_KEY_D,
  CHEESE_KEY_E,
  CHEESE_KEY_F,
  CHEESE_KEY_G,
  CHEESE_KEY_H,
  CHEESE_KEY_I,
  CHEESE_KEY_J,
  CHEESE_KEY_K,
  CHEESE_KEY_L,
  CHEESE_KEY_M,
  CHEESE_KEY_N,
  CHEESE_KEY_O,
  CHEESE_KEY_P,
  CHEESE_KEY_Q,
  CHEESE_KEY_R,
  CHEESE_KEY_S,
  CHEESE_KEY_T,
  CHEESE_KEY_U,
  CHEESE_KEY_V,
  CHEESE_KEY_W,
  CHEESE_KEY_X,
  CHEESE_KEY_Y,
  CHEESE_KEY_Z,

  CHEESE_KEY_0,
  CHEESE_KEY_1,
  CHEESE_KEY_2,
  CHEESE_KEY_3,
  CHEESE_KEY_4,
  CHEESE_KEY_5,
  CHEESE_KEY_6,
  CHEESE_KEY_7,
  CHEESE_KEY_8,
  CHEESE_KEY_9,

  CHEESE_KEY_MAX,
} cheese_key_t;

//
//
//

/** @brief One key event for a frame. */
typedef struct {
  cheese_key_t key; // named key, or UNKNOWN for pure text
  u32 codepoint;    // produced text (0 if none)
  u32 mods;         // cheese_mod_key_t bits at event time
  b32 repeat;
} cheese_key_event_t;

//
//
//

/** @brief Maximum key events carried per frame. */
#define CHEESE_MAX_KEY_EVENTS 16

//
//
//

/** @brief Mouse button bits. */
typedef enum {
  CHEESE_MOUSE_LEFT = (1 << 0),
  CHEESE_MOUSE_RIGHT = (1 << 1),
  CHEESE_MOUSE_MIDDLE = (1 << 2),
  CHEESE_MOUSE_BACK = (1 << 3),
  CHEESE_MOUSE_FORWARD = (1 << 4),
} cheese_mouse_button_t;

//
//
//

/** @brief Which mouse buttons a widget responds to on click. */
typedef enum {
  CHEESE_BUTTON_CLICK_LEFT = (1 << 0),
  CHEESE_BUTTON_CLICK_RIGHT = (1 << 1),
  CHEESE_BUTTON_CLICK_MIDDLE = (1 << 2),
  CHEESE_BUTTON_CLICK_BACK = (1 << 3),
  CHEESE_BUTTON_CLICK_FORWARD = (1 << 4),
} cheese_button_click_t;

//
//
//

/** @brief Keyboard modifier bits. */
typedef enum {
  CHEESE_MOD_SHIFT = (1 << 0),
  CHEESE_MOD_CTRL = (1 << 1),
  CHEESE_MOD_ALT = (1 << 2),
  CHEESE_MOD_SUPER = (1 << 3),
} cheese_mod_key_t;

//
//
//

/** @brief A spatial focus direction (see @ref cheese_focus_move_dir). */
typedef enum {
  CHEESE_FOCUS_LEFT = 0,
  CHEESE_FOCUS_RIGHT,
  CHEESE_FOCUS_UP,
  CHEESE_FOCUS_DOWN,
} cheese_focus_dir_t;

//
//
//

/**
 * @brief Windowing input for a frame.
 * @details Filled by whatever owns the window (bread, SDL, ...) and passed to
 * @ref cheese_begin. Read-only from cheese's side; the only output back to the
 * window is the cursor via @ref cheese_set_cursor_callback.
 *
 * Pointer positions and every layout coordinate are logical (content) units;
 * @c window_w / @c window_h are physical draw pixels. @ref cheese_begin derives
 * the logical root size as @c window_w / @c content_scale and scales all draws
 * by @c content_scale, so the window layer must supply the pointer in the same
 * logical units as the drawable size divided by the scale.
 */
typedef struct {
  f32 mouse_x, mouse_y; /**< Pointer position in logical units. */
  u32 mouse_buttons;
  f32 scroll_x,           /**< Horizontal wheel delta in notches. Fractional,
                              high-resolution, and multi-notch values are preserved;
                              positive scrolls toward the content start. */
      scroll_y;           /**< Vertical wheel delta in notches. Fractional,
                             high-resolution, and multi-notch values are preserved;
                             positive scrolls toward the content start. */
  f32 window_w, window_h; /**< Draw target size in physical pixels. */
  f32 content_scale; /**< Drawable pixels per logical pixel; <= 0 means 1. */

  const cstr *preedit;      // IME composition text (UTF-8), or null.
  u32 preedit_len;          // preedit length in bytes.
  u32 preedit_cursor_begin; // selection start byte offset within preedit.
  u32 preedit_cursor_end;   // selection end byte offset within preedit.

  const cstr *commit; // IME committed text this frame, or null.
  u32 commit_len;     // commit length in bytes.

  u32 delete_before; // IME delete-surrounding bytes before the caret.
  u32 delete_after;  // IME delete-surrounding bytes after the caret.

  u32 key_mods;
  u32 key_event_count;
  cheese_key_event_t key_events[CHEESE_MAX_KEY_EVENTS];
} cheese_input_t;

//
//
//

/**
 * @brief The representation a property value uses.
 * @details @c CHEESE_PROP_CALLBACK is a pointer payload containing one or more
 * callbacks; it is stored with value kind @c CHEESE_PROP_PTR, and themes reject
 * any property registered with this kind.
 */
typedef enum {
  CHEESE_PROP_COLOR,
  CHEESE_PROP_F32,
  CHEESE_PROP_U32,
  CHEESE_PROP_I32,
  CHEESE_PROP_PTR,
  CHEESE_PROP_CALLBACK,
  CHEESE_PROP_KIND_COUNT,
} cheese_prop_kind_t;

//
//
//

/**
 * @brief One widget-owned style property.
 * @details Ids are interned (@ref cheese_style_prop_register) and namespaced by
 * convention (`"gauge/needle/angle"`). An entry's presence *is* its value:
 * unlike the body style's inherit sentinels there is no `set` bit, so `0` and
 * transparent are real values. @c kind selects the active union member.
 */
typedef struct {
  u32 id;
  u8 kind;
  union {
    cheese_color_t color;
    f32 f32;
    i32 i32;
    u32 u32;
    const void *ptr;
  };
} cheese_prop_t;

//
//
//

/**
 * @brief The resolved visual style of a widget (see `core/style.h`).
 * @details The named fields are the universal vocabulary every widget shares.
 * Anything component-specific - including the border and focus ring - is an
 * ordinary property in the @ref props bag, addressed by an interned id (@ref
 * cheese_style_prop_register), so styling can reach any component of any widget
 * without growing this struct. The core's own properties are declared in
 * @ref cheese_core_style_props_t. Colors and @c font_size keep `0` as inherit;
 * geometry uses @ref cheese_style_len_t presence wrappers, so a
 * zero-initialized style is a valid sparse all-inherit value and explicit zero
 * geometry is a real value. Construct geometry with @ref cheese_style_px,
 * @ref cheese_style_radii_uniform, @ref cheese_style_radii,
 * @ref cheese_style_edges_uniform and @ref cheese_style_edges.
 */
typedef struct {
  cheese_color_t bg_color;
  cheese_color_t hover_color;
  cheese_color_t pressed_color;
  cheese_color_t disabled_color;
  cheese_color_t focus_color;
  cheese_color_t text_color;
  cheese_color_t state_layer_color; // 0 = inherit; overlay for interactions

  cheese_style_corners_t corner_radius;

  cheese_style_edges_t padding;
  cheese_style_edges_t margin;

  u32 font_size;

  cheese_prop_t *props;
  u32 prop_count;
} cheese_style_t;

//
//
//

/** @brief How a @ref cheese_paint_t fills a rectangle. */
typedef enum {
  CHEESE_PAINT_NONE,
  CHEESE_PAINT_SOLID,
  CHEESE_PAINT_GRADIENT,
  CHEESE_PAINT_CUSTOM,
} cheese_paint_kind_t;

//
//
//

/**
 * @brief Everything a custom paint callback may inspect.
 * @details @c flat is already opacity-scaled exactly like the default flat
 * fill; @c gradient is already state-layer tinted and opacity-scaled exactly
 * like the default gradient fill. A callback may use them, ignore them, or
 * draw entirely new geometry with the public draw helpers. All coordinates are
 * logical (unscaled); the helpers apply @c cheese->content_scale.
 */
typedef struct {
  f32 x, y, w, h;              /**< The rect being filled. */
  cheese_corners_t radius;     /**< The rect's resolved corner radii. */
  cheese_color_t flat;         /**< Ready-to-draw flat color. */
  cheese_gradient_t gradient;  /**< Ready-to-draw four-corner gradient. */
  const cheese_style_t *style; /**< The resolved style. */
  u32 state;                   /**< Interaction-state bits. */
  f32 alpha;                   /**< The fill opacity. */
} cheese_paint_ctx_t;

//
//
//

/**
 * @brief A custom fill callback.
 * @details Called by @ref cheese_draw_bg / @ref cheese_draw_fill when the
 * resolved style carries a @ref CHEESE_PAINT_CUSTOM paint. Return True when
 * the callback drew the fill; return False to fall back to the default
 * flat/gradient fill. The callback owns compositing. A time-driven paint must
 * call @ref cheese_request_frame itself while it is moving; the frame loop does
 * not schedule frames for a hook.
 *
 * @param cheese The active frame.
 * @param ctx The rect, ready-to-draw colors and resolved style.
 * @param userdata The value supplied alongside the callback.
 *
 * @return True when the fill was drawn, False to use the default fill.
 */
typedef b32 (*cheese_paint_fn)(cheese_t *cheese, const cheese_paint_ctx_t *ctx,
                               void *userdata);

//
//
//

/**
 * @brief A fill recipe stored as the inherited `"bg/paint"` property.
 * @details A flat struct: @c kind selects which field is meaningful, so the
 * whole value is inspectable and trivially copied into the frame arena. Absent
 * (`CHEESE_PAINT_NONE`) keeps the widget's normal flat/gradient fill.
 */
typedef struct {
  cheese_paint_kind_t kind;   /**< Which paint to apply. */
  cheese_color_t solid;       /**< CHEESE_PAINT_SOLID's color. */
  cheese_gradient_t gradient; /**< CHEESE_PAINT_GRADIENT's four corners. */
  cheese_paint_fn custom;     /**< CHEESE_PAINT_CUSTOM's callback. */
  void *userdata;             /**< Passed to @ref custom unchanged. */
} cheese_paint_t;

//
//
//

/**
 * @brief Draws a fully custom border in place of the default ring stroke.
 *
 * @details Called by @ref cheese_draw_border (and @ref cheese_draw_focus_ring)
 * when the resolved style carries a @ref cheese_border_painter_t. The painter
 * owns the drawing: it may stroke the supplied ring with
 * @ref cheese_border_stroke / @ref cheese_border_stroke_band, emit raw
 * triangles through @ref cheese_draw_triangles, or ignore the ring entirely.
 * Everything is in logical (unscaled) coordinates; the painter applies
 * @c cheese->content_scale the same way the built-in helpers do.
 *
 * @param cheese The active frame.
 * @param style The resolved style, so the painter can read its own properties.
 * @param ring The resolved ring (widths, colors, radii, sides).
 * @param x Left edge of the decorated rectangle.
 * @param y Top edge of the decorated rectangle.
 * @param w Width of the decorated rectangle.
 * @param h Height of the decorated rectangle.
 * @param userdata The value supplied alongside the callback.
 */
typedef void (*cheese_border_painter_fn)(cheese_t *cheese,
                                         const cheese_style_t *style,
                                         const cheese_border_ring_t *ring,
                                         f32 x, f32 y, f32 w, f32 h,
                                         void *userdata);

//
//
//

/**
 * @brief A custom border painter and its userdata.
 * @details Stored as the `"border/painter"` property
 * (@ref cheese_style_prop_set_border_painter copies it into the frame arena),
 * so any style can replace the default border stroke. @see
 * cheese_border_painter_fn.
 */
typedef struct {
  cheese_border_painter_fn draw; /**< The painter callback, or null. */
  void *userdata;                /**< Passed to @ref draw unchanged. */
} cheese_border_painter_t;

//
//
//

/**
 * @brief Everything a mark painter callback may inspect.
 * @details @c color is the resolved ink color the built-in mark would use;
 * @c style is the state-applied style and @c state includes
 * @c CHEESE_STATE_CHECKED when the mark is active. Coordinates are logical
 * (unscaled); the built-in helpers apply @c cheese->content_scale.
 */
typedef struct {
  f32 x, y, w, h;              /**< The mark's rect. */
  cheese_color_t color;        /**< The resolved ink color. */
  const cheese_style_t *style; /**< The resolved style. */
  u32 state;                   /**< Effective CHEESE_STATE_* bits. */
  b32 active;                  /**< True when checked, selected, or open. */
} cheese_mark_ctx_t;

//
//
//

/**
 * @brief A custom mark painter callback.
 * @details Called by a widget that draws a fixed indicator mark (a checkbox
 * check, a radio dot, a dropdown chevron) when its mark property carries a
 * callback. Return True when the callback drew the mark; return False to keep
 * the widget's built-in mark. A time-driven mark must call
 * @ref cheese_request_frame itself while it is moving.
 *
 * @param cheese The active frame.
 * @param ctx The mark's rect, ink color, style, state, and active flag.
 * @param userdata The value supplied alongside the callback.
 *
 * @return True when the mark was drawn, False to use the built-in mark.
 */
typedef b32 (*cheese_mark_fn)(cheese_t *cheese, const cheese_mark_ctx_t *ctx,
                              void *userdata);

//
//
//

/**
 * @brief A custom mark painter and its userdata.
 * @details Stored as a widget-owned PTR property such as `"checkbox/check"`
 * or `"radio/dot"` (copied into the frame arena by
 * @ref cheese_style_prop_set_mark). A null @c draw keeps the built-in mark.
 */
typedef struct {
  cheese_mark_fn draw; /**< The painter callback, or null. */
  void *userdata;      /**< Passed to @ref draw unchanged. */
} cheese_mark_painter_t;

//
//
//

/**
 * @brief Which non-text draw primitive a filter receives.
 * @details A tagged descriptor; @c kind selects the live union member of
 * @ref cheese_primitive_t. All coordinates are logical (unscaled); the draw
 * helper applies @c cheese->content_scale after the filter returns.
 */
typedef enum {
  CHEESE_PRIMITIVE_LINE,
  CHEESE_PRIMITIVE_ARC,
  CHEESE_PRIMITIVE_TRIANGLES,
  CHEESE_PRIMITIVE_TEXTURE,
  CHEESE_PRIMITIVE_RECT,
} cheese_primitive_kind_t;

//
//
//

/**
 * @brief One non-text draw primitive, as seen by a draw filter.
 * @details The helpers fill the member selected by @c kind with logical
 * (unscaled) values before calling the filter. A filter may mutate them in
 * place; the helper draws the mutated values. For @c TRIANGLES, mutate the
 * entries of @c vertices but do not replace the array or its count. For
 * @c RECT, four equal corners take the solid fast path; differing corners take
 * the gradient path.
 */
typedef struct {
  cheese_primitive_kind_t kind; /**< Active union member. */
  union {
    struct {
      f32 x1, y1;           /**< Start point. */
      f32 x2, y2;           /**< End point. */
      f32 thickness;        /**< Stroke width. */
      cheese_color_t color; /**< Stroke color. */
    } line;
    struct {
      f32 cx, cy;                 /**< Centre. */
      f32 radius;                 /**< Radius. */
      f32 start_angle, end_angle; /**< Start/end angle in radians. */
      f32 thickness;              /**< Stroke width. */
      cheese_color_t color;       /**< Stroke color. */
    } arc;
    struct {
      cheese_vertex_t *vertices; /**< Mutable vertex array. */
      u32 count;                 /**< Vertex count. */
    } triangles;
    struct {
      f32 x, y;                 /**< Destination top-left. */
      f32 w, h;                 /**< Destination size. */
      cheese_texture_t texture; /**< The texture handle. */
      cheese_color_t color;     /**< Tint. */
    } texture;
    struct {
      cheese_corners_t radius;  /**< Per-corner radius. */
      f32 x, y;                 /**< Destination top-left. */
      f32 w, h;                 /**< Destination size. */
      cheese_gradient_t colors; /**< Four corners; equal = solid. */
    } rect;
  };
} cheese_primitive_t;

//
//
//

/**
 * @brief A non-text draw filter.
 * @details Called by @ref cheese_draw_rect, @ref cheese_draw_rect_gradient,
 * @ref cheese_draw_line, @ref cheese_draw_arc, @ref cheese_draw_triangles, and
 * @ref cheese_draw_texture when the resolved style carries the inherited
 * `"draw/filter"` property. The hook may inspect the primitive, mutate its
 * fields in place (move it, recolor it, thicken it, reshape a rect, retint a
 * texture, jitter triangle vertices), or return True to replace or suppress
 * it: a replacement draws whatever it wants with the public draw helpers.
 * Draw calls made from inside the hook bypass the filter, so a replacement
 * cannot recurse. It is draw-only: it never changes layout, hit testing or
 * semantics. A time-driven filter must call @ref cheese_request_frame itself
 * while it is moving; the frame loop does not schedule frames for a hook.
 *
 * @param cheese The active frame (read @c cheese->time for periodic effects).
 * @param primitive The primitive, in logical (unscaled) coordinates.
 * @param userdata The value supplied alongside the hook.
 *
 * @return True when the hook handled (replaced or suppressed) the primitive,
 * False to let the helper draw the (possibly mutated) primitive normally.
 */
typedef b32 (*cheese_primitive_filter_fn)(cheese_t *cheese,
                                          cheese_primitive_t *primitive,
                                          void *userdata);

//
//
//

/**
 * @brief A non-text draw filter and its userdata.
 * @details Stored as the inherited `"draw/filter"` core property (copied into
 * the frame arena by @ref cheese_style_set_draw_filter), so any style can
 * filter the primitives of every descendant draw. An absent filter draws
 * normally.
 */
typedef struct {
  cheese_primitive_filter_fn fn; /**< The hook, or null for no filtering. */
  void *userdata;                /**< Passed to @ref fn unchanged. */
} cheese_primitive_filter_t;

//
//
//

/**
 * @brief One lexical style scope.
 * @details A scope pairs inherited style values with the classes that apply
 * in that scope. Outer scopes are resolved before inner scopes.
 */
typedef struct {
  cheese_style_t style; // inherited values for this scope
  const cstr *classes;  // space-separated class names, or null
} cheese_style_scope_t;

//
//
//

/**
 * @brief Interned ids of the core's own style properties.
 * @details Registered once by @ref cheese_default, so the core draw helpers
 * (@ref cheese_draw_border, @ref cheese_draw_focus_ring) read the property bag
 * without a name lookup per draw. A consumer gets the same ids by registering
 * the same names (the @c CHEESE_PROP_BORDER_* and @c CHEESE_PROP_FOCUS_RING_*
 * macros), so core and third-party styling share one schema. A `0` id (context
 * not created through @ref cheese_default) simply makes the property absent.
 * Per-side entries use `border/{left,top,right,bottom}/{width,color}`;
 * per-corner entries use
 * `border/{top_left,top_right,bottom_right,bottom_left}/color`.
 */
typedef struct {
  u32 border_color; /**< `"border/color"` - default ring color. */
  u32 border_width; /**< `"border/width"` - default ring thickness. */
  u32 border_sides; /**< `"border/sides"` - `CHEESE_SIDE_*` mask (0 = all). */
  u32 focus_ring_color;  /**< `"focus_ring/color"`. */
  u32 focus_ring_width;  /**< `"focus_ring/width"`. */
  u32 focus_ring_offset; /**< `"focus_ring/offset"` - pixels outside the bounds.
                          */
  u32 bg_gradient;       /**< `"bg/gradient"`. */
  u32 bg_blur;           /**< `"bg/blur"` - backdrop blur radius in pixels. */
  u32 bg_paint;          /**< `"bg/paint"` - @ref cheese_paint_t. */
  u32 opacity;           /**< `"opacity"`. */
  u32 draw_filter;     /**< `"draw/filter"` - @ref cheese_primitive_filter_t. */
  u32 text_align;      /**< `"text/align"` - `cheese_alignment_t` as i32. */
  u32 text_decoration; /**< `"text/decoration"` - `cheese_text_decoration_t`
                          bitmask. */
  u32 text_line_height;    /**< `"text/line_height"` - line-height multiplier;
                              absent or <= 0 = natural. */
  u32 text_letter_spacing; /**< `"text/letter_spacing"` - extra logical px after
                              each cluster. */
  u32 text_weight;         /**< `"text/weight"` - numeric weight, 100..900. */
  u32 text_style;          /**< `"text/style"` - `cheese_text_style_t`. */
  u32 text_direction; /**< `"text/direction"` - `cheese_text_direction_t`. */
  u32 text_glyph;     /**< `"text/glyph"` - @ref cheese_glyph_filter_t. */

  u32 cursor;     /**< `"cursor"` - `cheese_cursor_t` as i32. */
  u32 selectable; /**< `"selectable"` - 1 = selectable, absent = inherit. */
  u32 disabled;   /**< `"disabled"` - 1 = widget ignores input, absent = off. */

  u32 state_hover_alpha;   /**< `"state/hover_alpha"` - hover overlay alpha;
                              absent = 0.08. */
  u32 state_focus_alpha;   /**< `"state/focus_alpha"` - focus overlay alpha;
                              absent = 0.10. */
  u32 state_pressed_alpha; /**< `"state/pressed_alpha"` - pressed overlay alpha;
                              absent = 0.12. */
  u32 state_disabled_alpha; /**< `"state/disabled_alpha"` - disabled overlay
                               alpha; absent = 0.12. */

  u32 shadow_color;    /**< `"shadow/color"`. */
  u32 shadow_blur;     /**< `"shadow/blur"` - softness in pixels. */
  u32 shadow_spread;   /**< `"shadow/spread"` - growth of the box in pixels. */
  u32 shadow_offset_x; /**< `"shadow/offset_x"` - horizontal offset. */
  u32 shadow_offset_y; /**< `"shadow/offset_y"` - vertical offset. */
  u32 shadow_inset;    /**< `"shadow/inset"` - 1 = inset, absent = outer. */

  u32 border_side_width[4];   /**< Per-side width overrides, `L,T,R,B`. */
  u32 border_side_color[4];   /**< Per-side color overrides, `L,T,R,B`. */
  u32 border_corner_color[4]; /**< Per-corner arc color overrides,
                                 `TL,TR,BR,BL`. */
  u32 border_dash;            /**< `"border/dash"` - dash length (0 = solid). */
  u32 border_gap; /**< `"border/gap"` - gap length (falls back to dash). */
  u32 border_dash_offset; /**< `"border/dash_offset"` - pattern phase. */
  u32 border_painter; /**< `"border/painter"` - @ref cheese_border_painter_t. */
} cheese_core_style_props_t;

//
//
//

/**
 * @brief A semantic color + metric palette.
 * @details Applied for every frame with @ref cheese_theme_apply; widgets then
 * resolve their built-in role classes (see the `CHEESE_CLASS_*` names) from it,
 * so bare widgets are themed without per-widget color code. Colors are
 * `0xAARRGGBB` (@ref cheese_color_rgba).
 */
typedef struct {
  cheese_color_t background;
  cheese_color_t surface;
  cheese_color_t surface_variant;
  cheese_color_t on_surface;
  cheese_color_t on_surface_variant;
  cheese_color_t outline;

  cheese_color_t primary;
  cheese_color_t on_primary;
  cheese_color_t primary_container;
  cheese_color_t on_primary_container;

  cheese_color_t error;
  cheese_color_t on_error;
  cheese_color_t success;
  cheese_color_t warning;

  f32 radius_sm, radius_md, radius_lg;
  f32 space_xs, space_sm, space_md, space_lg;
} cheese_theme_t;

//
//
//

/**
 * @brief One consumer theme row: a class, a role, or the base style.
 * @details Values only: the fields are the same style vocabulary a widget
 * resolves, plus the class and role names to register. A @c null class name
 * replaces the root/base scope style (the one the built-in base row sets);
 * otherwise the row registers its class and, when @c role is not
 * @ref CHEESE_ROLE_NONE, that role default as well. A row carrying one of the
 * four callback properties (`bg/paint` CUSTOM, `border/painter`, `text/glyph`,
 * `draw/filter`) is rejected by @ref cheese_theme_apply_rules, because a
 * callback is a plugin, not a theme.
 */
typedef struct {
  const cstr *class_name; /**< Class to register, or null for the base style. */
  cheese_role_t role;     /**< Role default, or CHEESE_ROLE_NONE for none. */
  cheese_style_t style;   /**< The values to register. */
} cheese_theme_rule_t;

//
//
//

/** @brief Easing curve for a timed animation. */
typedef enum {
  CHEESE_EASE_LINEAR,
  CHEESE_EASE_IN_QUAD,
  CHEESE_EASE_OUT_QUAD,
  CHEESE_EASE_IN_OUT_QUAD,
  CHEESE_EASE_IN_CUBIC,
  CHEESE_EASE_OUT_CUBIC,
  CHEESE_EASE_IN_OUT_CUBIC,
} cheese_ease_t;

//
//
//

/**
 * @brief A scalar animation.
 * @details With @c duration > 0 the value eases from @c from to @c target over
 * that many seconds; otherwise it approaches @c target exponentially at
 * @c speed. @c current is the value to read.
 */
typedef struct {
  f32 current;        /**< Current value. */
  f32 target;         /**< Value to approach. */
  f32 speed;          /**< Exponential approach rate in 1/s; 0 disables. */
  f32 from;           /**< Timed transition start value. */
  f32 duration;       /**< Timed duration in seconds; <= 0 is exponential. */
  f32 elapsed;        /**< Timed elapsed seconds. */
  cheese_ease_t ease; /**< Timed easing curve. */
} cheese_anim_f32_t;

//
//
//

/**
 * @brief A color animation.
 * @details @c current is interpolated between @c from and @c to by the
 * @c progress clock; call @ref cheese_anim_color_to to retarget it.
 */
typedef struct {
  cheese_color_t from;        /**< Start color. */
  cheese_color_t to;          /**< End color. */
  cheese_color_t current;     /**< Current color. */
  cheese_anim_f32_t progress; /**< 0..1 progress clock. */
} cheese_anim_color_t;

//
//
//

/**
 * @brief A 2x3 transform animation.
 * @details @c current interpolates the six affine components between @c from
 * and @c to by the @c progress clock; call @ref cheese_anim_transform_to to
 * retarget it.
 */
typedef struct {
  cheese_transform_t from;    /**< Start transform. */
  cheese_transform_t to;      /**< End transform. */
  cheese_transform_t current; /**< Current transform. */
  cheese_anim_f32_t progress; /**< 0..1 progress clock. */
} cheese_anim_transform_t;

//
//
//

/** @brief The payload kind stored by an animation channel. */
typedef enum {
  CHEESE_ANIM_CHANNEL_F32,
  CHEESE_ANIM_CHANNEL_COLOR,
  CHEESE_ANIM_CHANNEL_TRANSFORM,
  CHEESE_ANIM_CHANNEL_CUSTOM,
} cheese_anim_channel_kind_t;

//
//
//

/**
 * @brief Advance a custom animation channel by @c dt.
 * @details The callback owns the payload's interpolation. Return True while
 * the value is still moving; @ref cheese_anim_state_tick then keeps the frame
 * loop awake.
 *
 * @param cheese The cheese context, or null when ticking for pure math.
 * @param value The channel's caller-owned payload.
 * @param dt Seconds since the last update.
 *
 * @return True while still moving, False once settled.
 */
typedef b32 (*cheese_anim_custom_update_fn)(cheese_t *cheese, void *value,
                                            f32 dt);

//
//
//

/**
 * @brief One typed animation channel in a @ref cheese_anim_state_t.
 * @details Channels are keyed by a namespaced name such as
 * `"button/hover"`; the name is allocated from the state's arena. The
 * @c kind selects which union member is live.
 */
typedef struct {
  string *name; /**< Namespaced channel name. */
  u64 epoch;    /**< Last state epoch this channel was requested. */
  cheese_anim_channel_kind_t kind; /**< Active payload kind. */
  union {
    cheese_anim_f32_t f32;             /**< Scalar animation. */
    cheese_anim_color_t color;         /**< Color animation. */
    cheese_anim_transform_t transform; /**< Transform animation. */
    struct {
      void *value;                         /**< Custom payload (arena-owned). */
      cheese_anim_custom_update_fn update; /**< Custom update callback. */
    } custom;
  };
} cheese_anim_channel_t;

//
//
//

/**
 * @brief A caller-owned set of typed animation channels for one widget.
 * @details Allocate it from a persistent arena and keep it with the widget's
 * other state. Channels are created lazily by name; the same name always
 * returns the same channel. This is the extensible animation seam: third-party
 * widgets add their own channels without a core edit.
 */
typedef struct {
  arena_t *arena; /**< Arena owning names, channels and payloads. */
  cheese_anim_channel_t *channels; /**< Channel array. */
  u32 count;                       /**< Number of live channels. */
  u32 capacity;                    /**< Allocated channel capacity. */
  u64 epoch;                       /**< Current epoch, advanced by @ref
                                      cheese_anim_state_begin. */
} cheese_anim_state_t;

//
//
//

/**
 * @brief The shared interaction scope of a widget (@ref cheese_widget_begin).
 * @details Identity, bounds and the per-frame interaction facts a widget
 * computes before drawing, so hover/focus/press handling lives in one place and
 * leaves read it instead of re-deriving it. @c state holds the base
 * @c CHEESE_STATE_HOVERED / @c CHEESE_STATE_FOCUSED bits and
 * @c CHEESE_STATE_PRESSED when @c pressed or @c active is true; a leaf ORs in
 * the rest (e.g. @c CHEESE_STATE_CHECKED).
 */
typedef struct {
  u64 id;
  f32 x, y, w, h;
  b32 hovered;
  b32 focused;
  b32 pressed; // hovered with the primary button down
  b32 active;  // the pointer is captured by this widget
  u32 state;   // CHEESE_STATE_HOVERED | FOCUSED | PRESSED
} cheese_widget_t;

//
//
//

/**
 * @brief A consumer-readable snapshot of the most recent widget scope.
 * @details Published by @ref cheese_widget_begin so paint callbacks, glyph
 * effects and other draw-level hooks can react to the widget currently being
 * drawn without the widget handing them its internals. @c state carries the
 * base @c CHEESE_STATE_HOVERED / @c CHEESE_STATE_FOCUSED bits and
 * @c CHEESE_STATE_PRESSED when @c pressed or @c held is true. Read it with
 * @ref cheese_interaction. A zeroed value means no widget has begun yet this
 * frame.
 */
typedef struct {
  u64 id;             /**< Stable widget identity for this frame. */
  f32 x, y, w, h;     /**< The widget's rect in local logical space. */
  b32 hovered;        /**< The pointer is over the widget. */
  b32 focused;        /**< The widget owns keyboard focus. */
  b32 pressed;        /**< Hovered with the primary button down. */
  b32 held;           /**< The widget captures the pointer. */
  cheese_role_t role; /**< The widget's default role. */
  u32 state; /**< Base CHEESE_STATE_* bits, including PRESSED when pressed or
                held. */
} cheese_interaction_t;

//
//
//

/**
 * @brief Shared state of a toggle-style widget.
 * @details Filled by @ref cheese_toggle_begin and consumed by
 * @ref cheese_toggle_emit and @ref cheese_toggle_label.
 */
typedef struct {
  f32 x, y;             /**< Widget top-left. */
  f32 total_w, total_h; /**< Widget hit box size. */
  f32 indicator;        /**< Indicator edge length. */
  f32 indicator_y;      /**< Indicator top edge, centered in the hit box. */
  f32 line_height;      /**< Label line height. */
  f32 baseline_offset;  /**< Label baseline from its line box top. */
  f32 label_w;          /**< Measured label width. */
  f32 gap;              /**< Indicator/label gap. */
  b32 hovered, focused;
  b32 activated;        /**< Click / Enter / Space on this widget. */
  u32 state;            /**< Effective CHEESE_STATE_* mask. */
  cheese_style_t style; /**< Resolved, state-applied style. */
  const cstr *label;    /**< Label text. */
  string label_str;     /**< Borrowed label view valid for the frame. */
} cheese_toggle_t;

//
//
//

/** @brief Maximum number of undo snapshots a text input keeps. */
#define CHEESE_TEXT_UNDO_MAX 32

/** @brief Maximum bytes a text input records into its undo arena. */
#ifndef CHEESE_TEXT_UNDO_BYTES
#define CHEESE_TEXT_UNDO_BYTES (64u * 1024u)
#endif

//
//
//

/**
 * @brief One undo snapshot of a text input.
 * @details Stored by @ref cheese_text_edit in the caller-owned @ref
 * cheese_text_input_t.undo_arena, so the text outlives the frame it was
 * recorded in. An entry's presence is its value; the ring is bounded by @ref
 * CHEESE_TEXT_UNDO_MAX and @ref CHEESE_TEXT_UNDO_BYTES.
 */
typedef struct {
  const char
      *text;  /**< Borrowed pointer to the snapshot text in the undo arena. */
  u32 len;    /**< Snapshot length in bytes. */
  i32 caret;  /**< Caret position at the snapshot, in codepoints. */
  i32 anchor; /**< Anchor position at the snapshot, in codepoints. */
} cheese_text_undo_entry_t;

//
//
//

/**
 * @brief One visual run of a laid-out line.
 * @details A byte range of the source string that is drawn as one shaped run,
 * with its resolved bidi level and its packed position on the line. Visuals
 * are stored in display order, left to right, so a caller walks them to draw.
 */
typedef struct {
  u32 start; /**< First byte of the run. */
  u32 end;   /**< One past the last byte of the run. */
  u8 level;  /**< Resolved bidi embedding level; odd is right-to-left. */
  f32 x;     /**< Left edge on the line, in logical pixels. */
  f32 width; /**< Drawn width of the run, in logical pixels. */
} cheese_text_visual_t;

//
//
//

/**
 * @brief A laid-out line of text.
 * @details A byte range of the source string; the end excludes the trailing
 * newline, so an empty line has `start == end`. The visual fields select the
 * line's runs in a @ref cheese_text_layout_t and record the line's packed
 * width; a line built by a caller without a layout leaves them zero.
 */
typedef struct {
  u32 start;        /**< First byte of the line. */
  u32 end;          /**< One past the last byte of the line. */
  u32 visual_start; /**< Index of the line's first visual in the layout. */
  u32 visual_count; /**< Number of visuals on the line. */
  f32 width;        /**< Packed width of the line, in logical pixels. */
  cheese_text_direction_t base; /**< Resolved base direction of the line. */
} cheese_text_line_t;

//
//
//

/**
 * @brief A laid-out string: its lines and their visual runs.
 * @details Built by @ref cheese_text_layout from the frame arena, so it lives
 * for the frame. It always holds at least one line. A string without bidi
 * characters has one visual per line at level 0.
 */
typedef struct {
  cheese_text_line_t *lines;     /**< The lines, in logical order. */
  u32 line_count;                /**< Number of lines; at least 1. */
  cheese_text_visual_t *visuals; /**< The visuals, in display order. */
  u32 visual_count;              /**< Number of visuals across all lines. */
  cheese_text_direction_t base;  /**< Base direction of the first paragraph. */
  f32 width;                     /**< Width of the widest line. */
  cheese_font_t *font;           /**< Font the layout was measured with. */
  const cstr *text;              /**< The laid-out bytes. */
  u32 len;                       /**< Length of @ref text, in bytes. */
  const f32 *advances; /**< Direction-independent cumulative advance at every
                          byte offset, or null. */
} cheese_text_layout_t;

//
//
//

/**
 * @brief One immutable snapshot of the text properties a run draws with.
 * @details Resolved once from a context style, font and optional explicit
 * direction, then shared by measurement, layout, drawing and selection so the
 * same size, weight, italic, spacing, scale and direction are used everywhere.
 */
typedef struct {
  u32 font_size;         /**< Logical pixel size. */
  f32 weight;            /**< Requested numeric weight. */
  b32 italic;            /**< Requested slant. */
  f32 letter_spacing;    /**< Extra logical px after each glyph cluster. */
  f32 line_height_scale; /**< Multiplier from `"text/line_height"`. */
  f32 scale;             /**< SDF logical scale, or `1` for raster fonts. */
  cheese_text_direction_t direction; /**< Resolved paragraph direction. */
} cheese_text_style_snapshot_t;

//
//
//

/**
 * @brief Geometry of one line placed inside a box or label rect.
 * @details Returned by the text box and label helpers so callers can draw
 * decorations, hit boxes or highlights without re-measuring the text.
 */
typedef struct {
  f32 x;           /**< Left edge of the placed text run. */
  f32 top;         /**< Top of the placed line box. */
  f32 baseline;    /**< Baseline y of the placed text. */
  f32 width;       /**< Measured text width. */
  f32 line_height; /**< Resolved line height. */
} cheese_text_geometry_t;

//
//
//

/** @brief The unit a text selection moves by. */
typedef enum {
  CHEESE_TEXT_CHAR, /**< One codepoint. */
  CHEESE_TEXT_WORD, /**< One word boundary. */
  CHEESE_TEXT_LINE, /**< The start or end of a visual line. */
} cheese_text_unit_t;

//
//
//

/**
 * @brief Callbacks describing a text layout to the selection helpers.
 * @details A caller-owned description of one editable layout in local screen
 * coordinates. The selection core never touches the text buffer, caret,
 * clipboard or undo ring: it asks the model where things are and reports
 * gestures as byte offsets into the committed text. Every callback may assume
 * an offset in `[0, len]`.
 */
typedef struct {
  void *userdata; /**< Passed to every callback unchanged. */
  u32 len;        /**< Length of the text, in bytes. */

  u32 (*line_of)(void *ud, f32 y); /**< Line index containing local y. */

  /**
   * @brief Byte offset nearest local x on a line.
   *
   * @param ud The model's userdata.
   * @param line The line index.
   * @param x The local x to map.
   *
   * @return The byte offset in the model's text.
   */
  u32 (*caret_from_x)(void *ud, u32 line, f32 x);

  /**
   * @brief Move a byte offset by one unit, clamped to the text.
   *
   * @param ud The model's userdata.
   * @param offset The byte offset to move from.
   * @param direction Negative to move back, positive to move forward.
   * @param unit The unit to step by.
   *
   * @return The resulting byte offset.
   */
  u32 (*caret_move)(void *ud, u32 offset, i32 direction,
                    cheese_text_unit_t unit);

  /**
   * @brief Caret-cell rect at a byte offset, in local coordinates.
   *
   * @param ud The model's userdata.
   * @param offset The byte offset.
   * @param out Receives the caret's rect.
   */
  void (*caret_rect)(void *ud, u32 offset, cheese_rect_t *out);

  /**
   * @brief Byte range of a line.
   *
   * @param ud The model's userdata.
   * @param line The line index.
   * @param start Receives the line's first byte.
   * @param end Receives one past the line's last byte, excluding its trailing
   * newline.
   */
  void (*line_range)(void *ud, u32 line, u32 *start, u32 *end);

  void (*line_rect)(
      void *userdata, u32 line,
      cheese_rect_t *out); /**< The line's full box in screen space, or null. */
} cheese_text_model_t;

//
//
//

/**
 * @brief Caller-owned selection span and pointer-gesture state.
 * @details Byte offsets into the committed text: @ref anchor is where the
 * selection began and @ref focus is where it last moved, so `anchor > focus`
 * describes a backwards selection. Equal endpoints are an active but empty
 * selection (a placed caret). The remaining fields are gesture bookkeeping;
 * leave them zero-initialised.
 */
typedef struct {
  u32 anchor;           /**< Byte offset where the selection began. */
  u32 focus;            /**< Byte offset the gesture last moved to. */
  b32 active;           /**< A gesture has set the endpoints. */
  b32 dragging;         /**< The pointer is down and extending. */
  u32 click_count;      /**< Consecutive clicks: 2 word, 3 line. */
  f32 click_timer;      /**< Seconds left in the multi-click window. */
  f32 click_x, click_y; /**< Last press position, to detect a moved pointer. */
} cheese_text_select_t;

//
//
//

/** @brief Persistent editing state of a text input (caller-owned). */
typedef struct {
  i32 caret;                   /** < caret position, in codepoints. */
  cheese_text_select_t select; /** < selection span and pointer gestures. */
  f32 scroll_x;                /** < horizontal scroll offset, in pixels. */
  i32 last_caret;    /** < caret the viewport last followed (internal). */
  b32 h_scrolled;    /** < set while the wheel owns the horizontal offset; the
                        caret follow resumes when the caret moves. */
  f32 last_scroll_x; /** < horizontal offset this field last published
                        (internal). */
  f32 content_h;     /** < out: the wrapped text height, in pixels. */
  f32 viewport_h;    /** < out: the field's inner (clip) height, in pixels. */
  f32 content_w;     /** < out: the widest line width, in pixels. */
  f32 viewport_w;    /** < out: the field's inner (clip) width, in pixels. */

  arena_t
      *undo_arena; /** < caller-owned snapshot storage (null disables undo). */
  u32 undo_count;  /** < snapshots stored (past and future). */
  u32 undo_pos;    /** < index of the current snapshot. */
  u32 undo_bytes;  /** < bytes allocated from undo_arena so far. */
  f32 undo_timer;  /** < seconds left in the coalescing window. */
  cheese_text_undo_entry_t undo[CHEESE_TEXT_UNDO_MAX]; /** < snapshot ring. */

  const cstr
      *placeholder; /** < hint drawn while the field is empty (null = none). */
  b32 readonly;     /**< Selectable and copyable, but not editable; no IME. */
  b32 masked; /**< Draw one mask character per codepoint (password fields); no
                 IME. */
  b32 ime_disabled; /**< Never request the IME and ignore IME preedit/commit/
                         delete input (e.g. passwords). Zero keeps the IME
                         enabled; masked fields are treated as disabled too. */
  f32 caret_time;   /**< caret blink phase, in seconds. */
} cheese_text_input_t;

//
//
//

/** @brief Text input variants. */
typedef enum {
  CHEESE_TEXT_INPUT_LINE,      /** < single line; Enter is ignored. */
  CHEESE_TEXT_INPUT_MULTILINE, /** < Enter inserts a newline; Up/Down move
                                  lines. */
  CHEESE_TEXT_INPUT_WRAP, /** < multiline + soft-wrap; no horizontal scroll. */
} cheese_text_input_variant_t;

//
//
//

/** @brief Caret shapes a text input can draw (see @ref
 * CHEESE_PROP_CARET_STYLE). */
typedef enum {
  CHEESE_TEXT_CARET_BAR = 0,   /** < a vertical bar at the caret. */
  CHEESE_TEXT_CARET_BLOCK,     /** < a filled cell behind the glyph. */
  CHEESE_TEXT_CARET_UNDERLINE, /** < an underline below the glyph. */
} cheese_text_caret_style_t;

//
//
//

/** @brief Text decoration flags (see @ref CHEESE_PROP_TEXT_DECORATION). */
typedef enum {
  CHEESE_TEXT_DECORATION_NONE,
  CHEESE_TEXT_DECORATION_UNDERLINE = 1 << 0,
  CHEESE_TEXT_DECORATION_STRIKETHROUGH = 1 << 1,
} cheese_text_decoration_t;

//
//
//

/** @brief Text slant selection (see @ref CHEESE_PROP_TEXT_STYLE). */
typedef enum {
  CHEESE_TEXT_STYLE_NORMAL,
  CHEESE_TEXT_STYLE_ITALIC,
} cheese_text_style_t;

//
//
//

/** @brief Which way a scrollbar (and its motion) runs. */
typedef enum {
  CHEESE_SCROLLBAR_VERTICAL = 0,
  CHEESE_SCROLLBAR_HORIZONTAL,
} cheese_scrollbar_axis_t;

//
//
//

/**
 * @brief Which way a splitter divides its two panes.
 */
typedef enum {
  CHEESE_SPLITTER_EW, /**< Panes side by side; the divider moves horizontally.
                       */
  CHEESE_SPLITTER_NS  /**< Panes stacked; the divider moves vertically. */
} cheese_splitter_axis_t;

//
//
//

/**
 * @brief Caller-owned state of one splitter's drag.
 * @details Zero-initialize once and keep it next to the pane layout. The
 * widget owns the drag maths only: it writes the first pane's size into the
 * caller's bound value, and the caller lays both panes out from it, so either
 * pane may hold anything. There is no registry; two splitters simply keep two
 * structs.
 */
typedef struct {
  b32 dragging;     /**< A press is dragging the divider. */
  f32 press_x;      /**< Pointer x when the press landed. */
  f32 press_y;      /**< Pointer y when the press landed. */
  f32 press_offset; /**< Offset value when the press landed. */
} cheese_splitter_t;

//
//
//

/** @brief One dropdown item descriptor (label, flags, and optional row draw).
 */
typedef struct cheese_dropdown_item cheese_dropdown_item_t;

/**
 * @brief Custom dropdown row content callback.
 * @details Receives the row's inner content rect (the box the default label
 * would use) and the row's effective state. Return True when the callback drew
 * the row content; return False to keep the default label (unless the row is a
 * separator).
 *
 * @param cheese The active frame.
 * @param item The row descriptor being drawn.
 * @param row The row's inner content rect in logical pixels.
 * @param state The effective CHEESE_STATE_* bits for the row.
 * @param userdata Copied from @c item->userdata.
 *
 * @return True when the callback drew the row content.
 */
typedef b32 (*cheese_dropdown_item_fn)(cheese_t *cheese,
                                       const cheese_dropdown_item_t *item,
                                       cheese_rect_t row, u32 state,
                                       void *userdata);

struct cheese_dropdown_item {
  const cstr *label; /**< Display label and semantics name; null acts as "". */
  cheese_dropdown_item_fn draw; /**< Optional custom row content painter. */
  void *userdata;               /**< Passed to @ref draw unchanged. */
  b32 disabled;                 /**< The row is shown but cannot be chosen. */
  b32 separator; /**< The row draws as a divider and cannot be chosen. */
};

//
//
//

/** @brief One tab descriptor (label and optional custom content painter). */
typedef struct cheese_tab_item cheese_tab_item_t;

/**
 * @brief Custom tab content callback.
 * @details Receives the tab's inner content rect (the box the default label
 * would use, inset by the resolved left and right padding) and the tab's
 * effective state. Return True when the callback drew the content; return
 * False to keep the default label.
 *
 * @param cheese The active frame.
 * @param item The tab descriptor being drawn.
 * @param content The tab's inner content rect in logical pixels.
 * @param state The effective CHEESE_STATE_* bits for the tab.
 * @param userdata Copied from @c item->userdata.
 *
 * @return True when the callback drew the content.
 */
typedef b32 (*cheese_tab_item_fn)(cheese_t *cheese,
                                  const cheese_tab_item_t *item,
                                  cheese_rect_t content, u32 state,
                                  void *userdata);

struct cheese_tab_item {
  const cstr *label; /**< Display label and semantics name; null acts as "". */
  cheese_tab_item_fn draw; /**< Optional custom content painter. */
  void *userdata;          /**< Passed to @ref draw unchanged. */
};

//
//
//

/** @brief Persistent open/close state shared by popovers (caller-owned). */
typedef struct {
  b32 open;
  u64 opened_frame; /**< internal: the frame the popup opened on. */
  f32 scroll;       /**< Vertical body scroll offset for scrolling popups. */
} cheese_popup_t;

//
//
//

/** @brief One context-menu item descriptor (label, flags, custom content). */
typedef struct cheese_context_menu_item_t cheese_context_menu_item_t;

/**
 * @brief Custom context-menu row content callback.
 * @details Receives the row's inner content rect (the box the default label
 * would use, inset by the panel padding) and the row's effective state. Return
 * True when the callback drew the content; return False to keep the default
 * label.
 *
 * @param cheese The active frame.
 * @param item The row descriptor being drawn.
 * @param content The row's inner content rect in logical pixels.
 * @param state The effective CHEESE_STATE_* bits for the row.
 * @param userdata Copied from @c item->userdata.
 *
 * @return True when the callback drew the row content.
 */
typedef b32 (*cheese_context_menu_item_fn)(
    cheese_t *cheese, const cheese_context_menu_item_t *item,
    cheese_rect_t content, u32 state, void *userdata);

struct cheese_context_menu_item_t {
  const cstr *label; /**< Display label and semantics name; null acts as "". */
  cheese_context_menu_item_fn draw; /**< Optional custom row content painter. */
  void *userdata;                   /**< Passed to @ref draw unchanged. */
  b32 disabled;  /**< The row is shown but cannot be chosen. */
  b32 separator; /**< The row draws as a divider and cannot be chosen. */
};

//
//
//

/**
 * @brief Caller-owned state for one context menu.
 * @details Zero-initialise one struct per menu and call
 * @ref cheese_context_menu for it every frame while its target is drawn. The
 * struct holds the open/close state, the click point and the chosen index; two
 * independent menus simply keep two structs.
 *
 * The panel itself is a regular blocking overlay: it swallows the pointer, so
 * the widget beneath it is not hovered while the menu is open.
 */
typedef struct {
  cheese_popup_t popup; /**< Open/close state and the frame it opened on. */
  u32 picked; /**< Chosen item index plus one, so zero means "nothing". */
  f32 x;      /**< Open point x, in the caller's space. */
  f32 y;      /**< Open point y, in the caller's space. */
  i32 active; /**< Keyboard-active row index, or -1 when none. */
} cheese_context_menu_t;

//
//
//

/**
 * @brief Caller-owned state that turns a press-drag-release over rows into one
 * index move.
 * @details The pattern owns the pointer maths only: the row geometry is fed in
 * every frame, and the ghost and insertion indicator are drawn by the caller
 * from the geometry published here, so any row content (a label, a thumbnail,
 * or a whole widget) can be dragged. There is no registry and no capture id,
 * so two independent lists simply keep two structs.
 *
 * Zero-initialise once, then each frame call @ref cheese_drag_reorder_row for
 * every visible row in draw order and @ref cheese_drag_reorder_frame once after
 * the rows. A press on a row arms it; moving further than the threshold starts
 * the drag; releasing over a different gap returns True with @c move_from /
 * @c move_to holding the move to apply to the caller's items. Escape cancels
 * without a move.
 */
typedef struct {
  i32 source;     /**< Row index the press landed on; -1 when idle. */
  i32 target;     /**< Gap index the pointer points at, 0..count. */
  b32 down;       /**< A press is held on a row. */
  b32 dragging;   /**< The press moved past the threshold. */
  b32 dropped;    /**< A move was dropped on this frame (one-frame pulse). */
  i32 move_from;  /**< Source index of the dropped move. */
  i32 move_to;    /**< Destination index of the dropped move, after removal. */
  f32 press_x;    /**< Pointer x when the press landed. */
  f32 press_y;    /**< Pointer y when the press landed. */
  f32 grab_x;     /**< Press offset x inside the source row. */
  f32 grab_y;     /**< Press offset y inside the source row. */
  f32 row_x;      /**< Source row's left, recorded at press time. */
  f32 row_y;      /**< Source row's top, recorded at press time. */
  f32 row_w;      /**< Source row's width, recorded at press time. */
  f32 row_h;      /**< Source row's height, recorded at press time. */
  f32 ghost_x;    /**< Dragged row's left while dragging. */
  f32 ghost_y;    /**< Dragged row's top while dragging. */
  f32 ghost_w;    /**< Dragged row's width while dragging. */
  f32 ghost_h;    /**< Dragged row's height while dragging. */
  f32 gap_x;      /**< Insertion gap line's left, on the source row's axis. */
  f32 gap_y;      /**< Insertion gap line's top. */
  f32 gap_w;      /**< Insertion gap line's width. */
  i32 count;      /**< Row count seen this frame. */
  i32 base_index; /**< First row index seen this frame. */
  f32 base_y; /**< Top of the first row seen this frame, for the gap maths. */
  const f32 *offsets; /**< Optional content-space row offsets (count + 1). */
  i32 offsets_count; /**< Row count matching @c offsets, or zero for uniform. */
  u64 frame;         /**< Frame the base row was recorded on. */
} cheese_drag_reorder_t;

//
//
//

/**
 * @brief Caller-owned state for one table header.
 * @details Zero-initialise one struct per table and pass it to @ref
 * cheese_table_header every frame. The struct holds the pressed column so the
 * header can paint it and so a drag-to-resize can pick the press up; a header
 * that is drawn but never interacted with writes nothing but the cleared value.
 *
 * While a resize drag is held, @c pressed is the column left of the dragged
 * boundary (not a button press) and @c press_x, @c press_w and @c dragging
 * describe the drag. The drag ends on the frame the left button is released.
 */
typedef struct {
  i32 pressed;  /**< Pressed column, or the resized column while dragging; `-1`
                   when none. */
  f32 press_x;  /**< Pointer x where a resize drag started. */
  f32 press_w;  /**< Resized column width when the drag started. */
  b32 dragging; /**< Whether a resize drag is in progress. */
  u32 frame;    /**< Frame the press landed on. */
} cheese_table_t;

//
//
//

/**
 * @brief Custom header cell content callback.
 * @details Called instead of the default header label drawing for a column
 * whose @ref cheese_table_col_t::content is set. The rect is the column's
 * inner cell rect (already inset by `"table/pad_x"`), and @p state carries the
 * cell's effective interaction state (including @ref CHEESE_STATE_DISABLED)
 * for a pressable column, or 0 for an inert one. The hook owns whatever it
 * draws in the rect; the header still emits the column semantics and handles
 * activation, resizing and focus.
 *
 * @param cheese The cheese context.
 * @param style The resolved cell style.
 * @param label The column label, or null.
 * @param x,y,w,h The inner cell rect.
 * @param state The effective cell state bits, or 0.
 * @param userdata The column's @c userdata pointer.
 */
typedef void (*cheese_table_header_cell_fn)(cheese_t *cheese,
                                            const cheese_style_t *style,
                                            const cstr *label, f32 x, f32 y,
                                            f32 w, f32 h, u32 state,
                                            void *userdata);

//
//
//

/**
 * @brief Caller-owned description of one table column.
 * @details One array entry per column, in the same order as the `col_x`
 * offsets. The entry carries what the header needs to draw and hit-test a
 * column without parallel arrays: its label, an optional font and size, and
 * whether the column behaves as a button or as inert text. A column may also
 * override the header's `"text/align"` with its own horizontal alignment.
 *
 * A pressable column is a button drawn by the pattern: click, hover, focus and
 * Enter/Space all work through the normal widget seam, and its label is not
 * selectable. A non-pressable column is inert text: the pattern draws the label
 * (selectable through the usual `"selectable"` style property) and nothing
 * else, so the caller can draw its own control inside the same rect.
 */
typedef struct {
  const cstr *label;   /**< Cell text, or null for no text. */
  cheese_font_t *font; /**< Font override, or null for the header font. */
  u32 font_size; /**< Size override in px, or 0 for the resolved style size. */
  cheese_align_opt_t align_x; /**< Horizontal alignment override; absent
                                   follows the header's `"text/align"`. */
  b32 pressable;              /**< Whether the cell behaves as a button. */
  cheese_table_header_cell_fn content; /**< Custom header cell draw, or null
                                             for the default label. */
  void *userdata;                      /**< Passed to @c content. */
} cheese_table_col_t;

//
//
//

/**
 * @brief Maximum copied toast text length, including the null terminator.
 * @details Longer messages are truncated on @ref cheese_toast_push, so a
 * stack's text memory is bounded by its capacity.
 */
#define CHEESE_TOAST_TEXT_MAX 256

/**
 * @brief Stack growth axis.
 */
typedef enum {
  CHEESE_TOAST_VERTICAL,
  CHEESE_TOAST_HORIZONTAL,
} cheese_toast_axis_t;

/**
 * @brief Consumer placement for a toast stack.
 * @details @c x/@c y anchor the whole stack in logical pixels.
 * @c align_x/@c align_y select the point of the stack placed on the anchor
 * (0 = left/top, 0.5 = centre, 1 = right/bottom). The stack grows along
 * @c axis; @c reverse flips growth. @c gap < 0 uses the `toast/gap` style
 * property. Pass null to @ref cheese_toast_draw_ex for the default top-right
 * vertical stack.
 */
typedef struct {
  f32 x;                    /**< Anchor x in logical pixels. */
  f32 y;                    /**< Anchor y in logical pixels. */
  f32 align_x;              /**< Stack horizontal alignment, 0..1. */
  f32 align_y;              /**< Stack vertical alignment, 0..1. */
  cheese_toast_axis_t axis; /**< Growth axis. */
  b32 reverse;              /**< Reverse growth along @c axis. */
  f32 gap;                  /**< Gap in pixels; `< 0` uses `toast/gap`. */
} cheese_toast_layout_t;

/**
 * @brief Consumer content hook for one toast panel.
 * @details Runs inside the toast overlay, clipped to the panel, with a fresh
 * layout anchored at the panel. Normal widgets are usable and interactive.
 * The hook replaces the default text drawing and owns its semantics. The text
 * pointer is a frame-arena copy valid for this call only.
 *
 * @param cheese The cheese context.
 * @param id Stable toast identity.
 * @param text Copied message text.
 * @param x Panel left edge in logical pixels.
 * @param y Panel top edge in logical pixels.
 * @param w Panel width in logical pixels.
 * @param h Panel height in logical pixels.
 * @param style Resolved toast style, with fade applied as core opacity.
 * @param userdata The descriptor's userdata.
 */
typedef void (*cheese_toast_content_fn)(cheese_t *cheese, u64 id,
                                        const cstr *text, f32 x, f32 y, f32 w,
                                        f32 h, const cheese_style_t *style,
                                        void *userdata);

/**
 * @brief Description of one toast to push.
 * @details @c width/@c height of 0 request automatic sizing. @c content null
 * uses the built-in centred text; otherwise the hook draws the panel content.
 * @c userdata is caller-owned and never freed by the pattern.
 */
typedef struct {
  const cstr *text;                /**< Message; copied on push. */
  f32 duration;                    /**< Lifetime in seconds. */
  f32 width;                       /**< Requested width; 0 = auto. */
  f32 height;                      /**< Requested height; 0 = default. */
  cheese_toast_content_fn content; /**< Content hook, or null for text. */
  void *userdata;                  /**< Passed to @c content. */
} cheese_toast_desc_t;

/**
 * @brief One queued toast.
 * @details @c text is a fixed buffer holding a copy of the pushed message,
 * truncated to @ref CHEESE_TOAST_TEXT_MAX - 1 bytes; @c remaining counts
 * down in seconds. @c id is stable across stack compaction.
 */
typedef struct {
  cstr text[CHEESE_TOAST_TEXT_MAX]; /**< Copied message. */
  f32 remaining;                    /**< Lifetime left, in seconds. */
  f32 duration;                     /**< Lifetime it was pushed with. */
  f32 width;                        /**< Requested width; 0 = auto. */
  f32 height;                       /**< Requested height; 0 = default. */
  u64 id;                           /**< Stable identity assigned on push. */
  cheese_toast_content_fn content;  /**< Content hook, or null for text. */
  void *content_userdata;           /**< Passed to @c content. */
} cheese_toast_t;

/**
 * @brief A bounded stack of toasts (caller-owned).
 * @details A pattern/composite, not a core widget: built on @ref cheese_overlay
 * (+ @ref cheese_anim_transform_t if you want motion) and @ref cheese_style_t.
 * The caller pushes, ticks with the frame's delta time, and draws once per
 * frame. Live slots are bounded; when they are full, new toasts wait in a
 * bounded pending queue rather than dropping the oldest immediately.
 */
typedef struct {
  cheese_toast_t *items;   /**< Live slots, arena-owned. */
  u32 count;               /**< Live toasts. */
  u32 capacity;            /**< Live slots. */
  cheese_toast_t *pending; /**< Toasts waiting for a live slot. */
  u32 pending_count;       /**< Queued toasts. */
  u32 pending_capacity;    /**< Pending slots. */
  arena_t *arena;          /**< Owner of @c items and @c pending. */
  u64 next_id;             /**< Next stable toast id; starts at 1. */
  f32 fade;                /**< Last resolved fade window, seconds. */
} cheese_toast_stack_t;

/**
 * @brief Consumer hook returning a transform for one toast panel.
 * @details The pattern pushes the returned transform around the panel overlay,
 * so the panel and its clip move together. Animation is consumer-owned: drive
 * the returned transform with the universal animator types.
 *
 * @param cheese The cheese context.
 * @param toast The toast being drawn.
 * @param x Target left edge in logical pixels.
 * @param y Target top edge in logical pixels.
 * @param w Target width in logical pixels.
 * @param h Target height in logical pixels.
 * @param alpha Fade alpha in 0..1.
 * @param userdata The caller's state.
 *
 * @return The transform to apply to this toast's overlay.
 */
typedef cheese_transform_t (*cheese_toast_transform_fn)(
    cheese_t *cheese, const cheese_toast_t *toast, f32 x, f32 y, f32 w, f32 h,
    f32 alpha, void *userdata);

//
//
//

/**
 * @brief Where a tooltip panel is placed relative to its anchor.
 * @details `AUTO` places the panel below the anchor and flips it above when it
 * would leave the window; `BELOW` and `ABOVE` force the side, then clamp the
 * panel inside the window margin.
 */
typedef enum {
  CHEESE_TOOLTIP_AUTO,  /**< Below, flipping above when it would not fit. */
  CHEESE_TOOLTIP_BELOW, /**< Always below the anchor, clamped to the window. */
  CHEESE_TOOLTIP_ABOVE, /**< Always above the anchor, clamped to the window. */
} cheese_tooltip_placement_t;

/**
 * @brief Consumer content hook for one tooltip panel.
 * @details Runs inside the tooltip overlay, clipped to the panel, with the
 * tooltip style pushed. The hook replaces the default text drawing and owns
 * its semantics. The text pointer is a frame-arena copy valid for this call
 * only.
 *
 * @param cheese The cheese context.
 * @param text Copied label text.
 * @param x Panel left edge in logical pixels.
 * @param y Panel top edge in logical pixels.
 * @param w Panel width in logical pixels.
 * @param h Panel height in logical pixels.
 * @param style Resolved tooltip style.
 * @param userdata The descriptor's userdata.
 */
typedef void (*cheese_tooltip_content_fn)(cheese_t *cheese, const cstr *text,
                                          f32 x, f32 y, f32 w, f32 h,
                                          const cheese_style_t *style,
                                          void *userdata);

/**
 * @brief Description of one tooltip call.
 * @details @c width/@c height of 0 auto-size from the measured text plus
 * padding. @c content null uses the built-in label; otherwise the hook draws
 * the panel content. @c userdata is caller-owned and never freed.
 */
typedef struct {
  const cstr *text;                  /**< Label; empty disarms the tooltip. */
  cheese_font_t *font;               /**< Font, or null for panel only. */
  f32 width;                         /**< Requested width; 0 = auto. */
  f32 height;                        /**< Requested height; 0 = auto. */
  cheese_tooltip_content_fn content; /**< Content hook, or null for text. */
  void *userdata;                    /**< Passed to @c content. */
} cheese_tooltip_desc_t;

/**
 * @brief Caller-owned hover state for one tooltip.
 * @details Zero-initialise one struct per tooltip target (a button, an icon, a
 * row) and call @ref cheese_tooltip for it every frame while the target is
 * drawn. The struct holds the hover timer and the anchor the timer was armed
 * on, so two different targets never share a countdown; there is no registry
 * and no id.
 *
 * The pattern owns only the arming, the delay and the placement: the panel is
 * queued as a non-blocking overlay, so the pointer keeps reaching the widget
 * beneath it.
 */
typedef struct {
  cheese_rect_t anchor; /**< Anchor rect the delay was armed on. */
  f32 start;            /**< @ref cheese_t::time when the hover was armed. */
  b32 armed;            /**< The pointer is hovering the anchor. */
  b32 shown;            /**< The delay elapsed and the panel is drawn. */
} cheese_tooltip_t;

//
//
//

/**
 * @brief Deferred draw callback for an overlay, run at @ref cheese_end.
 *
 * @param cheese The frame's cheese context.
 * @param userdata The pointer given when the overlay was queued.
 */
typedef void (*cheese_overlay_draw_fn)(cheese_t *cheese, void *userdata);

//
//
//

/** @brief One queued overlay draw. */
typedef struct {
  f32 x, y, w, h;
  cheese_transform_t
      transform; /**< Transform active when the overlay queued. */
  cheese_overlay_draw_fn draw;
  void *userdata;
  b32 blocks;               /**< Whether this overlay blocks pointer input. */
  cheese_rect_t block_rect; /**< Published bounds when it blocks. */
  b32 modal;                /**< Whether this entry is a modal overlay. */
  cheese_rect_t panel;      /**< Modal panel rect when @c modal is true. */
} cheese_overlay_entry_t;

//
//
//

/**
 * @brief Callback invoked when the cursor a hovered widget wants changes.
 *
 * @param userdata The pointer given to @ref cheese_cursor_request.
 * @param cursor The cursor the frame asked for.
 */
typedef void (*cheese_cursor_callback_t)(void *userdata,
                                         cheese_cursor_t cursor);

//
//
//

/**
 * @brief Return the clipboard's current text, or null.
 * @details Borrowed by the caller for the frame; the platform owns it.
 *
 * @param userdata The pointer given when the hook was installed.
 *
 * @return The clipboard text, or null when it is empty.
 */
typedef const cstr *(*cheese_clipboard_get_fn)(void *userdata);

//
//
//

/**
 * @brief Replace the clipboard's text; the platform copies it.
 *
 * @param userdata The pointer given when the hook was installed.
 * @param text The text to store, or null to clear the clipboard.
 */
typedef void (*cheese_clipboard_set_fn)(void *userdata, const cstr *text);

//
//
//

/**
 * @brief Consumer-owned scroll motion.
 * @details Called by @ref cheese_scroll_apply instead of storing the offset
 * directly, so momentum, snapping, or a tween can drive every view at once. The
 * hook returns the offset to display now; returning @p current holds the view
 * in place, and such a hook must wake a frame from its own tick. Direct 1:1
 * manipulation (a scrollbar drag) writes the binding itself and never passes
 * through the hook.
 *
 * @param cheese The cheese context.
 * @param offset The binding being driven, so the hook can keep per-view state.
 * @param current The offset the view displays.
 * @param desired The clamped offset the input asked for.
 * @param max The largest offset the content allows.
 * @param userdata The hook's own state.
 *
 * @return The offset to store in the binding.
 */
typedef f32 (*cheese_scroll_physics_fn)(cheese_t *cheese, cheese_value_t offset,
                                        f32 current, f32 desired, f32 max,
                                        void *userdata);

//
//
//

/**
 * @brief One visible list row handed to a list draw callback.
 * @details Carries the row's index and screen rect, the row's widget scope
 * (hover/focus/press/active/state/id), and the row's semantics name. The list
 * initializes @c name to its own semantics name; the callback may replace it
 * so each row emits a distinct accessible name. Geometry and widget pointers
 * are owned by the list for the duration of the callback only.
 */
typedef struct {
  i32 index;                     /**< Row index. */
  cheese_rect_t rect;            /**< Row screen rect. */
  const cstr *name;              /**< Row semantics name; may be replaced. */
  const cheese_widget_t *widget; /**< Row widget scope. */
} cheese_list_row_t;

//
//
//

/**
 * @brief Draws one visible row of a virtualized list.
 *
 * @param cheese The cheese context.
 * @param row The row context (index, rect, semantics name, widget scope).
 * @param userdata The userdata passed to @ref cheese_list.
 */
typedef void (*cheese_list_item_fn)(cheese_t *cheese, cheese_list_row_t *row,
                                    void *userdata);

//
//
//

/**
 * @brief One selectable text run recorded during a frame.
 * @details Appended by @ref cheese_draw_text when the style in effect is
 * selectable. Runs are frame-scoped: @ref cheese_begin resets the list, so the
 * text pointer only lives for the frame that recorded it. A bidirectional run
 * keeps the layout it was drawn with, whose first line carries the visual runs
 * the highlight and caret geometry are mapped through; the text itself stays
 * the logical string, so copy order never changes.
 */
typedef struct {
  const string *text;  /**< Borrowed pointer to the drawn text. */
  cheese_font_t *font; /**< Font the run was drawn with. */
  f32 x;               /**< Pen origin x of the run. */
  f32 baseline;        /**< Baseline y of the run. */
  f32 top;             /**< Top of the run box. */
  f32 bottom;          /**< Bottom of the run box. */
  f32 width;           /**< Measured width of the whole run. */
  const cheese_text_layout_t
      *layout; /**< The run's bidirectional layout, or null. */
  cheese_text_direction_t direction; /**< Direction the run was drawn with. */
  f32 letter_spacing; /**< Logical letter spacing used to measure the run. */
  cheese_text_style_snapshot_t
      text_style; /**< Immutable text style snapshot used at record time. */
  cheese_transform_t
      transform;  /**< Local-to-global transform at record time. */
  u32 flat_start; /**< Start of the run's bytes in the frame's flat run buffer.
                   */
} cheese_text_run_t;

//
//
//

/**
 * @brief One keyboard shortcut binding, live for the frame that declares it.
 * @details Created by @ref cheese_shortcut_bind or @ref
 * cheese_shortcut_bind_repeat. Bindings are frame-scoped and reset in @ref
 * cheese_begin, so a binding exists exactly while the code that declared it
 * draws. @c depth is the style-scope depth at bind time: a deeper binding
 * shadows a shallower one on the same chord, and a later binding shadows an
 * earlier one at the same depth.
 */
typedef struct {
  const cstr *action; /**< Action name the chord reports, e.g. "app/quit". */
  cheese_key_t key;   /**< Keyboard key, exact match. */
  u32 mods;           /**< Required modifiers, exact match. */
  u32 depth;          /**< Style-scope depth at bind time. */
  b32 repeat;         /**< Accept auto-repeat events. */
} cheese_shortcut_binding_t;

//
//
//

#ifndef CHEESE_STACK_MAX_DEPTH
#define CHEESE_STACK_MAX_DEPTH 64
#endif

//
//
//

/**
 * @brief The per-frame cheese context (see `core/init.h`).
 * @details Fields are internal frame state; consumers use the accessors in
 * `core/input.h` and the draw, layout, style, and state APIs.
 */
struct cheese {
  cheese_renderer_t *renderer;
  arena_t *frame_arena;
  arena_t *arena; // persistent arena
  cheese_state_store_t *store;

  cheese_core_style_props_t core_props; // interned ids of the core properties
  cheese_semantics_node_t *semantics_nodes; // per-frame darray
  u64 semantics_order;
  i32 semantics_current_parent;

  cheese_semantics_node_t *semantics_snapshot; // last captred tree copy
  u64 semantics_snapshot_count;
  arena_t *semantics_snapshot_arena; // caller-provided; null = disabled
  htils_mutex_t semantics_snapshot_mtx;
  b32 semantics_snapshot_init; // mutex initialised (on enable)
  b32 semantics_snapshot_held; // held between begin and end

  b32 arrow_nav; // arrow keys move focus spatially (default on)
  u64 focus_id;  // persistent semantics id of the keyboard-focused widget
  u64 edit_id;   // semantics id currently owning the keyboard (0 = nav mode)
  u64 active_id; // persistent semantics id owning the pointer (drag)
  f32 press_x, press_y; // cursor position when the pointer was captured

  cheese_text_run_t *text_runs; // per-frame selectable runs (frame arena)
  u32 text_run_count;
  u32 text_run_cap;
  cheese_text_select_t selection; // current text selection

  u32 key_event_count;
  cheese_key_event_t key_events[CHEESE_MAX_KEY_EVENTS];
  cheese_shortcut_binding_t *shortcuts; // per-frame darray of bindings.

  cheese_input_t last_input; // for cheese_input()'s diff (app thread only)
  u64 input_ime_hash;        // IME text hash from the last cheese_input().
  b32 input_seen;
  b32 input_frame_needed;

  f32 mouse_x, mouse_y;
  f32 scroll_x, scroll_y; /**< This frame's wheel deltas in notches. */

  u32 mouse_buttons;
  u32 mouse_prev_buttons;
  u32 key_mods;

  u64 frame_count;
  f32 delta_time;

  cheese_interaction_t interaction; // Last begun widget scope.
  f32 time;                         // Monotonic seconds since first frame.

  u32 draw_filter_depth; // Non-zero while a draw filter runs.

  cheese_layout_t layout_stack[CHEESE_STACK_MAX_DEPTH];
  u32 layout_stack_depth;

  cheese_transform_t transform; // current logical-space transform.
  cheese_transform_t transform_stack[CHEESE_STACK_MAX_DEPTH];
  u32 transform_depth;

  cheese_value_t scroll_stack_x[CHEESE_STACK_MAX_DEPTH];
  cheese_value_t scroll_stack_y[CHEESE_STACK_MAX_DEPTH];
  cheese_rect_f_t
      scroll_view[CHEESE_STACK_MAX_DEPTH]; /**< Viewport, screen space. */
  cheese_rect_f_t scroll_reveal[CHEESE_STACK_MAX_DEPTH]; /**< Reveal request;
                                                              width 0 = none. */
  u32 scroll_stack_depth;
  b32 wheel_consumed; /**< A widget already handled this frame's wheel input. */

  f32 overscroll_x; /**< Wheel distance a horizontal clamp blocked this frame,
                     logical px, positive past the end. */
  f32 overscroll_y; /**< Wheel distance a vertical clamp blocked this frame,
                       logical px, positive past the end. */
  cheese_state_t *overscroll_state_x; /**< Binding the horizontal blocked
                                       distance belongs to. */
  cheese_state_t *overscroll_state_y; /**< Binding the vertical blocked distance
                                         belongs to. */

  cheese_scroll_physics_fn
      scroll_physics; /**< Consumer-owned scroll motion; null = none. */
  void *scroll_physics_userdata; /**< State handed to @c scroll_physics. */

  stringmap_t *class_styles;            // per-frame class overrides.
  stringmap_t *persistent_class_styles; // consumer classes in @c arena.
  stringmap_t *theme_class_styles;      // built-in theme classes.

  cheese_style_scope_t scope_stack[CHEESE_STACK_MAX_DEPTH];
  u32 scope_depth;

  cheese_theme_t theme_palette; // active palette (persists across frames).
  cheese_theme_t
      theme_built_palette;         // palette the built-in cache was built for.
  b32 theme_applied;               // cheese_theme_apply has been called.
  b32 theme_built;                 // built-in theme cache is populated.
  arena_t *theme_arena;            // owns the built-in theme styles.
  cheese_style_t theme_root_style; // classless built-in root style.

  b32 style_dirty;
  cheese_style_t resolved_style;

  cheese_style_t role_styles[CHEESE_ROLE_MAX]; // per-frame role defaults.
  b32 role_set[CHEESE_ROLE_MAX];               // which are registered.
  cheese_style_t persistent_role_styles[CHEESE_ROLE_MAX]; // persistent roles.
  b32 persistent_role_set[CHEESE_ROLE_MAX];
  cheese_style_t theme_role_styles[CHEESE_ROLE_MAX]; // built-in theme roles.
  b32 theme_role_set[CHEESE_ROLE_MAX];

  cheese_cursor_callback_t cursor_callback;
  void *cursor_callback_userdata;

  cheese_clipboard_get_fn clipboard_get;
  cheese_clipboard_set_fn clipboard_set;
  void *clipboard_userdata;

  cheese_cursor_t cursor_request; // this frame's requested cursor.
  b32 cursor_requested;           // a widget asked this frame,
  i32 cursor_last;                // last emitted cursor (-1 = none yet).

  b32 ime_active;         // a text widget requested IME this frame.
  cheese_rect_t ime_rect; // IME candidate anchor (logical coords).

  cheese_overlay_entry_t *overlays;       // per-frame darray, drawn last (top).
  cheese_overlay_entry_t *overlay_active; // overlay running in flush.
  cheese_rect_t overlay_rect;      // union of this frame's blocking bounds.
  cheese_rect_t prev_overlay_rect; // last frame's blocking union.
  b32 overlay_blocked;             // pointer under a popover: mouse is muted.
  b32 modal_active;                // a modal overlay is active this frame.
  cheese_rect_t modal_rect;        // topmost modal panel rect.
  u64 modal_node_begin;            // first semantics node from the modal.
  u64 modal_node_end;              // one past its last semantics node.
  f32 raw_mouse_x, raw_mouse_y;    // true pointer, for overlay hit-testing.
  f32 content_scale;               // drawable px per logical px this frame.

  const cstr *preedit;      // IME composition text (UTF-8), or null.
  u32 preedit_len;          // preedit length in bytes.
  u32 preedit_cursor_begin; // selection start byte offset within preedit.
  u32 preedit_cursor_end;   // selection end byte offset within preedit.

  const cstr *commit; // IME committed text this frame.
  u32 commit_len;     // commit length in bytes.

  u32 delete_before; // IME delete-surrounding bytes before the caret.
  u32 delete_after;  // IME delete-surrounding bytes after the caret.

  b32 edit_active;       // a text widget is editing this frame.
  const cstr *edit_text; // the editing buffer (excludes preedit), frame-valid.
  u32 edit_text_len;     // edit_text length in bytes.
  u32 edit_cursor;       // caret byte offset into edit_text.
  u32 edit_anchor;       // selection anchor byte offset into edit_text.
};

//
//
//

/** @brief Outcome of an app callback. */
typedef enum {
  CHEESE_CONTINUE,
  CHEESE_SUCCESS,
  CHEESE_FAILURE,
} cheese_app_result_t;

//
//
//

/**
 * @brief Optional app callbacks.
 * @details A thin, optional convenience over the raw API. The consumer owns
 * `main()`, the window, events, and the frame pump; it calls these pumps from
 * its own loop. Skipping the harness and calling the raw API is equally
 * valid.
 */
typedef struct {
  void *userdata;
  cheese_app_result_t (*start)(cheese_t *cheese, void *userdata);
  cheese_app_result_t (*update)(cheese_t *cheese, f32 dt, void *userdata);
  void (*render)(cheese_t *cheese, void *userdata);
  void (*stop)(cheese_t *cheese, void *userdata);
} cheese_app_t;

#endif // !CHEESE_TYPES_H
