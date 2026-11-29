#pragma once

/**
 * @file trig.h
 * @brief Domain-clamped trig helpers: arcsine (polynomial approximation),
 *        arccosine, and a quadrant-resolved atan2.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Arcsine, clamped to [-1, 1], via a polynomial approximation with
 *        range reduction (sqrt(1 - x^2)) for |x| >= sqrt(2)/2.
 *
 * Values past +/-0.99999899 return exactly +/-pi/2.
 *
 * @param x  Input value (clamped internally).
 * @return   Arcsine in radians, range [-pi/2, pi/2].
 */
double __stdcall math_Asin_568020(float x);

/**
 * @brief Arccosine: acos(x) = pi/2 - asin(x).
 * @param x  Input value (clamped internally).
 * @return   Arccosine in radians, range [0, pi].
 */
double __stdcall math_Acos_568110(float x);

/**
 * @brief Angle of vector (x, y) in radians, range [0, 2*pi).
 *
 * Measured from the +y axis towards the +x axis (the standard atan2(x, y)),
 * quadrant-resolved around the polynomial arcsine. Returns 0 for a
 * zero-length vector.
 *
 * @param x  X component.
 * @param y  Y component.
 * @return   Angle in radians, range [0, 2*pi).
 */
double __stdcall math_Atan2_568130(float x, float y);

/**
 * @brief Sine and cosine of an angle in degrees.
 * @param angleDeg  Angle in degrees.
 * @param outSin    Receives sin(angleDeg).
 * @param outCos    Receives cos(angleDeg).
 */
void __cdecl math_SinCosDeg_477E5A(float angleDeg, float *outSin, float *outCos);

/**
 * @brief Shortest-arc angular interpolation in degrees.
 *
 * Same-sign endpoints blend linearly; endpoints of strictly opposite signs take
 * the shorter of the direct arc and the +/-180 wrap-around arc.
 *
 * @param a  Start angle (degrees).
 * @param b  End angle (degrees).
 * @param t  Blend factor in [0, 1].
 * @return   Interpolated angle (degrees).
 */
float __cdecl math_LerpAngleDeg_477F7C(float a, float b, float t);

#ifdef __cplusplus
}
#endif
