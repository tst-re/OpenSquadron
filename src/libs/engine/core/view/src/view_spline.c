/**
 * @file view_spline.c
 * @brief Cubic path-spline evaluation for the @c view module.
 *
 * Ports view_SplineEvaluate_5694B0 + view_SplineInterpolateSegment_569510
 * (view.c), the shared spline sampler used by the frontend hangar/mission
 * dioramas (selectCraft, selectLevel), the title fly-by, and AI spline-follow
 * movement (ai, aiMovement, scroller via game_ComputeSpline* wrappers).
 *
 * Original source: view.c (RoguePC engine).
 */

#include <stdbool.h>

#include "view/view.h"
#include "math/matrix.h"

/**
 * @brief Catmull-Rom basis matrix (0x63AF6C, .rdata const).
 *
 * Column-major 4x4 applied to T = [t^3, t^2, t, 1] to yield the blend
 * weights of the four control points (math_MultiplyMatrix4x4Vec4 computes
 * dst = sum(vec[c] * column c)): w0 = -0.5t^3 + t^2 - 0.5t,
 * w1 = 1.5t^3 - 2.5t^2 + 1, w2 = -1.5t^3 + 2t^2 + 0.5t, w3 = 0.5t^3 - 0.5t^2.
 */
static const math_matrix4x4 view_splineBasisMatrix_63AF6C = {
    { -0.5f,  1.5f, -1.5f,  0.5f,
       1.0f, -2.5f,  2.0f, -0.5f,
      -0.5f,  0.0f,  0.5f,  0.0f,
       0.0f,  1.0f,  0.0f,  0.0f }
};

math_vec3 *__fastcall view_SplineEvaluate_5694B0(math_spline *spline, math_vec3 *result, float param)
{
    float *knots;
    int    knotIdx;
    float *knotCursor;
    bool   belowNextKnot;
    float  t;

    knots = spline->knots;
    knotIdx = 0;
    if ( param >= *knots )
    {
        knotCursor = spline->knots;
        do
        {
            belowNextKnot = param < knotCursor[1];
            ++knotCursor;
            ++knotIdx;
        }
        while ( !belowNextKnot );
    }
    t = (param - knots[knotIdx - 1]) / (knots[knotIdx] - knots[knotIdx - 1]);
    return view_SplineInterpolateSegment_569510(spline, knotIdx + 2, t, result);
}

math_vec3 *__fastcall view_SplineInterpolateSegment_569510(math_spline *spline, int segment, float t, math_vec3 *result)
{
    float     *controlPoints;
    float     *lastPoint;
    float      v6;
    double     tSquared;
    float      v8;
    math_vec3 *v9;
    float      y;
    float      z;
    math_vec4  tPowers;
    math_vec4  blended;
    math_vec4  weights;
    math_matrix4x4 pointMatrix;

    controlPoints = spline->controlPoints;
    pointMatrix.m[0] = controlPoints[3 * segment - 9];
    lastPoint = &controlPoints[3 * segment];
    pointMatrix.m[1] = *(lastPoint - 8);
    v6 = *(lastPoint - 7);
    pointMatrix.m[3] = 0.0f;
    pointMatrix.m[2] = v6;
    pointMatrix.m[4] = controlPoints[3 * segment - 6];
    pointMatrix.m[5] = *(lastPoint - 5);
    tSquared = t * t;
    pointMatrix.m[6] = *(lastPoint - 4);
    pointMatrix.m[7] = 0.0f;
    pointMatrix.m[8] = *(lastPoint - 3);
    pointMatrix.m[9] = *(lastPoint - 2);
    pointMatrix.m[10] = *(lastPoint - 1);
    pointMatrix.m[11] = 0.0f;
    pointMatrix.m[12] = *lastPoint;
    pointMatrix.m[13] = lastPoint[1];
    v8 = lastPoint[2];
    tPowers.x = (float)(tSquared * t);
    pointMatrix.m[14] = v8;
    tPowers.y = (float)tSquared;
    pointMatrix.m[15] = 0.0f;
    tPowers.z = t;
    tPowers.w = 1.0f;
    math_MultiplyMatrix4x4Vec4_569610(&weights, &view_splineBasisMatrix_63AF6C, &tPowers);
    math_MultiplyMatrix4x4Vec4_569610(&blended, &pointMatrix, &weights);
    v9 = result;
    y = blended.y;
    z = blended.z;
    result->x = blended.x;
    result->y = y;
    result->z = z;
    return v9;
}
