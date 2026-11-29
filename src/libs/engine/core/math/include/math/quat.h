#pragma once

/**
 * @file quat.h
 * @brief Quaternion algebra (Hamilton convention, ijk = -1): construction from
 *        axis + angle, Hamilton product, vector rotation, slerp, and 4x3 matrix
 *        conversion. Half-angle factor degrees * 0.0087266462 (pi/360).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Build a quaternion from an axis index + angle in degrees.
 * @param q          Output quaternion.
 * @param axisIndex  0=+X, 1=+Y, 2=+Z, 3=-X, 4=-Y, 5=-Z. Any other value
 *                   yields a zero axis (w = cos(a/2), xyz = 0).
 * @param degrees    Rotation angle.
 */
void __fastcall math_QuatFromAxisIndex_568BB0(math_quat *q,
                                              uint8_t axisIndex,
                                              float degrees);

/**
 * @brief Build a quaternion from an arbitrary axis + angle (in degrees).
 *
 * Normalizes the axis internally. Returns the identity quaternion when
 * @p degrees is zero or the axis has zero length.
 *
 * @param q        Output quaternion.
 * @param axis     Rotation axis (need not be unit length).
 * @param degrees  Rotation angle.
 */
void __fastcall math_QuatFromAxisAngle_568C50(math_quat *q,
                                              const math_vec3 *axis,
                                              float degrees);

/**
 * @brief Build a quaternion from a unit axis + angle (in degrees).
 *
 * @p axis must be pre-normalized; no validation is performed.
 *
 * @param q        Output quaternion.
 * @param axis     Unit rotation axis.
 * @param degrees  Rotation angle.
 */
void __fastcall math_QuatFromUnitAxisAngle_568CE0(math_quat *q,
                                                  const math_vec3 *axis,
                                                  float degrees);

/**
 * @brief Hamilton product: @p dst = a * b.
 * @param a    Left quaternion.
 * @param b    Right quaternion.
 * @param dst  Result quaternion (must not alias @p a or @p b).
 */
void __fastcall math_QuatMultiply_568D10(const math_quat *a,
                                         const math_quat *b,
                                         math_quat *dst);

/**
 * @brief Rotate a 3-vector by a unit quaternion: @p dst = q * src * q^-1.
 * @param q    Unit quaternion.
 * @param src  Input vector.
 * @param dst  Output rotated vector.
 * @return     @p dst.
 */
math_vec3 *__fastcall math_QuatRotateVector_568D90(const math_quat *q,
                                                   const math_vec3 *src,
                                                   math_vec3 *dst);

/**
 * @brief Convert a quaternion to a 4x3 rotation matrix.
 *
 * The translation row (m[9..11]) is zeroed. Uses the 2/(q.q) scaling so the
 * quaternion need not be pre-normalized.
 *
 * @param q  Input quaternion.
 * @param m  Output 4x3 matrix.
 */
void __fastcall math_QuatToMatrix_568E40(const math_quat *q,
                                         math_matrix4x3 *m);

/**
 * @brief Spherical linear interpolation.
 *
 * Not the textbook formula: the weights are sin((1-t)*theta / sinTheta) and
 * sin(t*theta / sinTheta) (the division is inside sin()). Nearly opposite
 * quaternions (dot(a,b) + 1 <= 1e-5) use a perpendicular quaternion built from
 * @p a and blend only x, y and z (dst.w keeps the perpendicular value a.z);
 * nearly equal ones (1 - dot <= 1e-5) use the linear weights (1-t) and t. The
 * result is not renormalized and there is no sign flip for dot < 0.
 *
 * @param a    Start quaternion.
 * @param b    End quaternion.
 * @param t    Interpolation factor in [0, 1].
 * @param dst  Output interpolated quaternion (must not alias @p a).
 */
void __fastcall math_QuatSlerp_568F60(const math_quat *a,
                                      const math_quat *b,
                                      float t,
                                      math_quat *dst);

/**
 * @brief Pre-multiply a 4x3 matrix by a quaternion rotation: @p m = qMat * m.
 * @param m  Matrix to rotate, updated in place.
 * @param q  Rotation quaternion.
 */
void __fastcall math_RotateMatrixByQuat_5690D0(math_matrix4x3 *m,
                                               const math_quat *q);

#ifdef __cplusplus
}
#endif
