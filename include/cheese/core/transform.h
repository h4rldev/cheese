#ifndef CHEESE_CORE_TRANSFORM_H
#define CHEESE_CORE_TRANSFORM_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief The identity transform.
 * @details Leaves every point unchanged: @c (x, y) maps to @c (x, y).
 *
 * @return The identity matrix.
 */
cheese_transform_t cheese_transform_identity(void);

//
//
//

/**
 * @brief A pure translation.
 *
 * @param x The horizontal offset.
 * @param y The vertical offset.
 *
 * @return A matrix that adds @c (x, y) to every point.
 */
cheese_transform_t cheese_transform_translate(f32 x, f32 y);

//
//
//

/**
 * @brief A pure scale around the origin.
 *
 * @param sx The horizontal scale factor.
 * @param sy The vertical scale factor.
 *
 * @return A matrix that multiplies @c x by @c sx and @c y by @c sy.
 */
cheese_transform_t cheese_transform_scale(f32 sx, f32 sy);

//
//
//

/**
 * @brief A rotation around the origin.
 * @details Positive angles rotate from the @c +x axis toward @c +y, which is
 * clockwise on a y-down screen.
 *
 * @param radians The rotation angle in radians.
 *
 * @return The rotation matrix.
 */
cheese_transform_t cheese_transform_rotate(f32 radians);

//
//
//

/**
 * @brief Apply a transform around a pivot.
 * @details Composes @c translate(pivot) * transform * translate(-pivot), so
 * the pivot itself stays fixed.
 *
 * @param transform The transform to apply.
 * @param pivot_x The pivot's horizontal position.
 * @param pivot_y The pivot's vertical position.
 *
 * @return The pivoted transform.
 */
cheese_transform_t cheese_transform_around(cheese_transform_t transform,
                                           f32 pivot_x, f32 pivot_y);

//
//
//

/**
 * @brief Compose two transforms.
 * @details Applies @c inner first, then @c outer, so a point in the inner
 * space is mapped through @c inner and then @c outer.
 *
 * @param outer The transform applied second.
 * @param inner The transform applied first.
 *
 * @return The composed matrix.
 */
cheese_transform_t cheese_transform_mul(cheese_transform_t outer,
                                        cheese_transform_t inner);

//
//
//

/**
 * @brief Invert a transform.
 *
 * @param transform The matrix to invert.
 *
 * @return The inverse, or the identity when the matrix is singular.
 */
cheese_transform_t cheese_transform_inverse(cheese_transform_t transform);

//
//
//

/**
 * @brief Map a point through a transform.
 *
 * @param transform The matrix to apply.
 * @param x The input x.
 * @param y The input y.
 * @param out_x Optional output for the transformed x.
 * @param out_y Optional output for the transformed y.
 */
void cheese_transform_point(cheese_transform_t transform, f32 x, f32 y,
                            f32 *out_x, f32 *out_y);

//
//
//

/**
 * @brief The axis-aligned bounds of a transformed rectangle.
 * @details Transforms the rectangle's four corners and returns their
 * bounding box. A rotation therefore returns a larger box than the original.
 *
 * @param transform The matrix to apply.
 * @param x The rectangle's left edge.
 * @param y The rectangle's top edge.
 * @param w The rectangle's width.
 * @param h The rectangle's height.
 * @param out_x Output for the bounds' left edge.
 * @param out_y Output for the bounds' top edge.
 * @param out_w Output for the bounds' width.
 * @param out_h Output for the bounds' height.
 */
void cheese_transform_aabb(cheese_transform_t transform, f32 x, f32 y, f32 w,
                           f32 h, f32 *out_x, f32 *out_y, f32 *out_w,
                           f32 *out_h);

//
//
//

/**
 * @brief Push a transform onto the context's stack.
 * @details Saves the current transform, composes @c transform into it, and
 * publishes the result to the renderer. Each push must be paired with a
 * @ref cheese_pop_transform.
 *
 * @param cheese The cheese context.
 * @param transform The transform to apply in the current space.
 */
void cheese_push_transform(cheese_t *cheese, cheese_transform_t transform);

//
//
//

/**
 * @brief Pop the transform pushed last.
 * @details Restores the transform that was current before the matching
 * @ref cheese_push_transform and publishes it to the renderer.
 *
 * @param cheese The cheese context.
 */
void cheese_pop_transform(cheese_t *cheese);

//
//
//

/**
 * @brief The context's current transform.
 *
 * @param cheese The cheese context.
 *
 * @return The composed logical-space transform, or the identity when
 * @c cheese is null.
 */
cheese_transform_t cheese_current_transform(const cheese_t *cheese);

//
//
//

/**
 * @brief Map the frame's mouse position into the current local space.
 * @details Widgets use this instead of reading the root pointer directly so
 * hit testing stays correct under a transform. When no transform is pushed,
 * the output equals the root-space pointer from @ref cheese_mouse_position.
 *
 * @param cheese The cheese context.
 * @param out_x Output for the local x.
 * @param out_y Output for the local y.
 */
void cheese_mouse_local(const cheese_t *cheese, f32 *out_x, f32 *out_y);

#endif // !CHEESE_CORE_TRANSFORM_H
