#pragma once

/**
 * @file mathUtility.h
 * @brief Public interface for the @c mathUtility module.
 *
 * Original module: mathUtility (math_utility.c, RoguePC engine).
 */

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Path spline (12 bytes); full definition in view/view.h. */
struct math_spline;

/**
 * @brief Evaluate the spline start point (t == 0) and add a world offset.
 * @param spline Path spline.
 * @param positionOffset World offset added to the evaluated position.
 * @param outPosition [out] Spline position at t == 0 plus @p positionOffset.
 */
void __cdecl mathUtility_EvalSplineStartPoint_43D5B0(struct math_spline *spline, math_vec3 *positionOffset, math_vec3 *outPosition);

/**
 * @brief Compute spline-follow position and orientation with no banking.
 * @param spline Path spline to follow.
 * @param positionOffset World offset added to the evaluated spline position.
 * @param outPosition [out] Spline position plus @p positionOffset.
 * @param outEulerAngles [in,out] Orientation in degrees (x=pitch, y=yaw, z=0).
 * @param t Spline parameter in [0, 1].
 * @details Calls mathUtility_ComputeSplineFollowOrientation_43D62A with bankGain = 1.0f and unused =
 *          1.0f, then stores 0 into the roll component.
 */
void __cdecl mathUtility_ComputeSplineOrientationNoBank_43D5F5(struct math_spline *spline, math_vec3 *positionOffset, math_vec3 *outPosition, math_vec3 *outEulerAngles, float t);

/**
 * @brief Compute the follow position and Euler orientation for a point moving along a spline.
 * @param spline Path spline to follow.
 * @param positionOffset World offset added to both spline samples.
 * @param outPosition [out] Spline position plus @p positionOffset.
 * @param outEulerAngles [in,out] Orientation in degrees (x=pitch, y=yaw, z=roll/bank); prior y and z
 *       are read.
 * @param bankGain Scales the yaw delta added to roll.
 * @param unused Not read. Callers pass 1.0 (NoBank, aiMovement) or an object scale (selectCraft,
 *       scroller).
 * @param t Spline parameter in [0, 1].
 * @details Yaw/pitch face the direction of travel (finite difference between t' and t' - 0.0009f, t' =
 *          t * 0.999f + 0.001f); roll accumulates the wrapped yaw delta times @p bankGain and is damped
 *          by 0.9375f.
 *
 * Original: math_utility.c
 */
void __cdecl mathUtility_ComputeSplineFollowOrientation_43D62A(struct math_spline *spline, math_vec3 *positionOffset, math_vec3 *outPosition, math_vec3 *outEulerAngles, float bankGain, float unused, float t);

/**
 * @brief Linearly interpolate between two 3D vectors.
 * @param dst [out] Receives the interpolated vector.
 * @param start Endpoint returned when @p t == 0.
 * @param end Endpoint returned when @p t == 1.
 * @param t Interpolation factor, expected in [0, 1].
 * @details Computes @c dst = start*(1-t) + end*t component-wise. @p t must lie within [0, 1]: it is
 *          checked with the CRT assertion handler (a value outside the range and a NaN both fail the
 *          check). Each component is written after both inputs of that component were read, so @p dst
 *          may be the same vector as @p start or @p end.
 *
 * Original: math_utility.c
 */
void __cdecl mathUtility_Vec3Lerp_43E04E(math_vec3 *dst, math_vec3 *start, math_vec3 *end, float t);

#ifdef __cplusplus
}
#endif
