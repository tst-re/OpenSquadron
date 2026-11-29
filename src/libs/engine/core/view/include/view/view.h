#pragma once

/**
 * @file view.h
 * @brief Public interface for the @c view module: camera-space spline
 *        evaluation used by the frontend hangar/mission dioramas and by AI
 *        spline-follow movement.
 *
 * Original module: view (RoguePC engine camera/path math).
 */

#include <stdbool.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Camera definition consumed by the frustum test and render
 *        traversal. Forward-declared here; the full layout is owned by the
 *        view module (src/internal/view_internal.h). Render modules mirror
 *        the same layout under their own local names (@c hal_scene_view,
 *        @c hal_scene_view).
 */
struct hal_scene_view;

/**
 * @brief Test whether a point or bounding sphere is visible in a camera frustum.
 * @param camera Camera whose viewport/FOV/clip planes define the frustum.
 * @param viewMatrix Optional view-matrix override (NULL uses the camera's).
 * @param point World-space point to test.
 * @param radius Bounding-sphere radius (0 for a pure point test).
 * @param outDepth Optional [out] view-space Z depth of @p point.
 * @return true if visible.
 * @details Transforms @p point into view space using @p viewMatrix (or the camera's own matrix when @p
 *          viewMatrix is NULL), then either clips the projected point against the normalized screen box
 *          (@p radius == 0) or tests the projected bounding disc against the screen rectangle (@p
 *          radius > 0).
 *
 * Original: view.c
 */
bool __fastcall view_IsVisibleInFrustum_569100(struct hal_scene_view *camera,
                                               math_matrix4x3 *viewMatrix,
                                               math_vec3 *point,
                                               float radius,
                                               float *outDepth);

/**
 * @brief Cubic path spline: the node count plus the control-point and knot
 *        arrays.
 *
 * Layout matches the binary's @c math_spline (12 bytes). @c field_0 is the
 * node count (stored by aiMovement_BeginSplineFollowImpl_403C9B; the view functions
 * do not read it), @c controlPoints holds nodeCount (x, y, z) float triples
 * and @c knots the nodeCount knot values, which the AI code places right
 * behind the points (knots = &controlPoints[3 * nodeCount]).
 */
typedef struct math_spline {
    int    field_0;
    float *controlPoints;
    float *knots;
} math_spline;

/**
 * @brief Evaluate a spline at a given parameter value.
 * @param spline Spline definition.
 * @param result [out] Interpolated 3D point.
 * @param param Parameter in knot units; must satisfy knots[0] <= param < knots[last] (no range check,
 *       the knot scan has no upper bound).
 * @return Pointer to @p result.
 * @details Searches the knot array for the segment containing @p param, computes the local segment
 *          parameter, and delegates to view_SplineInterpolateSegment_569510.
 */
math_vec3 *__fastcall view_SplineEvaluate_5694B0(math_spline *spline, math_vec3 *result, float param);

/**
 * @brief Interpolate a single cubic spline segment.
 * @param spline Spline definition.
 * @param segment Index of the last of the four control points P[segment-3] .. P[segment]; the curve
 *       runs from P[segment-2] to P[segment-1].
 * @param t Local parameter in [0, 1].
 * @param result [out] Interpolated 3D point.
 * @return Pointer to @p result.
 * @details Builds T = [t^3, t^2, t, 1], multiplies by the Catmull-Rom-style basis matrix, then by the 4
 *          control points of the segment.
 *
 * Original: view.c
 */
math_vec3 *__fastcall view_SplineInterpolateSegment_569510(math_spline *spline, int segment, float t, math_vec3 *result);

#ifdef __cplusplus
}
#endif
