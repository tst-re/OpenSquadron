#pragma once

/**
 * @file misc.h
 * @brief Miscellaneous math helpers: smoothstep, pose orthonormalization and
 *        Euler-angle conversion, pose <-> matrix conversion, and heading /
 *        pitch / roll transform builders.
 */

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Smoothstep of @p t, clamped to [0, 1].
 *
 * t <= 0.5: 2*t*t; t > 0.5: 1 - 2*(1-t)*(1-t).
 *
 * @param t  Input.
 * @return   Smoothed value in [0, 1].
 */
float __cdecl math_SmoothStep_43D9C4(float t);

/**
 * @brief Re-orthonormalize the two axes of a pose in place.
 *
 * axisX = normalize(axisX); third = normalize(axisY x axisX);
 * axisY = axisX x third. The position is not touched. There is no zero guard:
 * a degenerate pair (axisY parallel to axisX, or zero) produces NaN.
 *
 * @param pose  Pose whose axes are fixed in place.
 */
void __cdecl math_MatrixOrthonormalize_46F4C8(math_pose *pose);

/**
 * @brief Orthonormalize @p pose then snap near-zero axis components
 *        (|x| < 1e-7) exactly to zero.
 *
 * @param pose  Pose to orthonormalize and clean.
 */
void __cdecl math_MatrixOrthonormalizeClean_46F513(math_pose *pose);

/**
 * @brief Set the axes of a pose from Euler angles (degrees).
 *
 * Builds rot = Rz(rotZ) * Ry(rotY) * Rx(rotX) and copies its column 2 into
 * axisX (forward) and its column 1 into axisY (up). The position and aux
 * members are not written.
 *
 * @param pose  Pose whose axes are written.
 * @param rotX  X-axis rotation, degrees.
 * @param rotY  Y-axis rotation, degrees.
 * @param rotZ  Z-axis rotation, degrees.
 */
void __cdecl math_SetRotationAxesFromAngles_46F626(math_pose *pose,
                                                   float rotX, float rotY, float rotZ);

/**
 * @brief Extract pitch, yaw and an upside-down flag (degrees) from a pose.
 *
 * @p v->x is pitch, @p v->y is yaw, @p v->z is 180 when the up axis is flipped
 * (pitch and yaw are then negated) and 0 otherwise.
 *
 * @param pose  Input pose (axisX and axisY are read).
 * @param v     Output Euler angles in degrees {pitch, yaw, flip}.
 */
void __cdecl math_ExtractPitchYawAndFlip_46F68A(math_pose *pose,
                                                math_vec3 *v);

/**
 * @brief Build a 4x3 matrix from a pose, with a uniform scale.
 *
 * The 3x3 columns are col 0 = (axisY x axisX) * scale, col 1 = axisY * scale,
 * col 2 = axisX * scale; the translation row is the pose position, unscaled.
 *
 * @param out    Destination matrix (fully written).
 * @param xform  Pose (position + axisX + axisY).
 * @param scale  Uniform scale applied to the rotation block only.
 * @return       @p out (read by one caller).
 */
math_matrix4x3 *__cdecl math_BuildMatrix4x3FromPose_46F260(math_matrix4x3 *out,
                                                           const math_pose *xform,
                                                           float scale);

/**
 * @brief Build a 4x3 matrix from a pose, with a per-axis scale.
 *
 * Identical to @ref math_BuildMatrix4x3FromPose_46F260 except column i of the
 * rotation block is scaled by component i of @p scaleXYZ (col 0 by x, col 1 by
 * y, col 2 by z).
 *
 * @param out       Destination matrix (fully written).
 * @param xform     Pose (position + axisX + axisY).
 * @param scaleXYZ  Per-column scale.
 */
void __cdecl math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(math_matrix4x3 *out,
                                                         const math_pose *xform,
                                                         const math_vec3 *scaleXYZ);

/**
 * @brief Extract a pose (position + two orthonormal axes) from a full 4x3
 *        matrix; inverse of @ref math_BuildMatrix4x3FromPose_46F260.
 *
 * position = src translation, axisX = src column 2, axisY = src column 1, then
 * the axes are re-orthonormalized. The aux slot is left untouched.
 *
 * @param out  Destination pose.
 * @param src  Source 4x3 transform to decompose.
 */
void __cdecl math_BuildPoseFromMatrix4x3_46F44C(math_pose *out, math_matrix4x3 *src);

/**
 * @brief Decompose a 4x3 transform into position + HPR Euler triple (degrees).
 *
 * Inverse of @ref math_BuildTransform_477ED2 (the angles reproduce the input
 * of @ref math_BuildRotationFromHpr_477D7B). A gimbal-lock branch handles a
 * near-vertical forward axis (XZ projection shorter than 1e-3).
 *
 * @param matrix  Source transform (rotation + translation read).
 * @param outPos  Destination world position (the matrix translation row).
 * @param outHpr  Destination Euler triple {heading, pitch, roll} in degrees.
 */
void __cdecl math_DecomposeTransform_477ADC(math_matrix4x3 *matrix, math_vec3 *outPos, math_vec3 *outHpr);

/**
 * @brief Write the 3x3 rotation block of a 4x3 matrix from HPR Euler angles.
 *
 * The block equals Ry(-heading) * Rx(-pitch) * Rz(-roll) built from the
 * engine's own rotation routines, i.e. the angles are the negatives of the
 * arguments of math_SetRotationMatrixY_568820 and its siblings. The
 * translation row is left intact.
 *
 * @param out      Destination matrix (m[0..8] overwritten).
 * @param heading  Heading, degrees.
 * @param pitch    Pitch, degrees.
 * @param roll     Roll, degrees.
 */
void __cdecl math_BuildRotationFromHpr_477D7B(math_matrix4x3 *out, float heading, float pitch, float roll);

/**
 * @brief Build a pure-rotation transform (rotation block + zero translation)
 *        from HPR Euler angles.
 *
 * @param out      Destination matrix (entire 48 bytes written).
 * @param heading  Heading, degrees.
 * @param pitch    Pitch, degrees.
 * @param roll     Roll, degrees.
 */
void __cdecl math_BuildPureRotation_477E97(math_matrix4x3 *out, float heading, float pitch, float roll);

/**
 * @brief Build a full 4x3 transform from a position and an HPR Euler triple.
 * @param out  Destination matrix.
 * @param pos  Translation.
 * @param hpr  Heading/pitch/roll (degrees).
 */
void __cdecl math_BuildTransform_477ED2(math_matrix4x3 *out, math_vec3 *pos, math_vec3 *hpr);

/**
 * @brief Per-axis shortest-arc interpolation of an HPR Euler triple (degrees).
 *
 * Each component is blended via @ref math_LerpAngleDeg_477F7C.
 *
 * @param hprA    Source Euler triple (degrees).
 * @param hprB    Destination Euler triple (degrees).
 * @param t       Blend factor in [0, 1].
 * @param outHpr  Output Euler triple (may alias @p hprA or @p hprB).
 */
void __cdecl math_LerpHpr_477F1A(math_vec3 *hprA, math_vec3 *hprB, float t, math_vec3 *outHpr);

#ifdef __cplusplus
}
#endif
