/**
 * @file math.c
 * @brief scoundrel_api math group: flat __cdecl entry points over math.lib.
 *
 * Matrices and vectors cross the boundary as raw float arrays (4x3 matrix = float[12], 4x4 = float[16],
 * vec3 = float[3], quaternion = float[4]); the engine's __fastcall convention stays hidden behind the
 * __cdecl exports. Ported 1:1 from the obsolete math_wrapper.c (entry points renamed, Ping dropped).
 * Declarations: scoundrel_api_math.h.
 */

#include <stdint.h>

#include "scoundrel_api.h"
#include "math/math.h"

/* ----------------------------------------------------------------- */
/* 4x3 matrix construction / combination                             */
/* ----------------------------------------------------------------- */

/** @brief Writes the 4x3 identity into @p m (float[12]). */
SCOUNDREL_API_EXPORT void scoundrel_math_SetIdentity(float *m) {
    math_SetIdentity_568550((struct math_matrix4x3 *)m);
}

/** @brief out = a o b (apply b first, then a). All float[12]. */
SCOUNDREL_API_EXPORT void scoundrel_math_MultiplyMatrix4x3(const float *a,
                                                          const float *b,
                                                          float *out) {
    math_MultiplyMatrix4x3_5682E0((struct math_matrix4x3 *)a,
                                  (struct math_matrix4x3 *)b,
                                  (struct math_matrix4x3 *)out);
}

/** @brief result = inverse(matrix). Both float[12]. */
SCOUNDREL_API_EXPORT void scoundrel_math_InvertMatrix4x3(float *result,
                                                        const float *matrix) {
    math_InvertMatrix4x3_568400((struct math_matrix4x3 *)result,
                                (struct math_matrix4x3 *)matrix);
}

/** @brief Adds (dx,dy,dz) to the translation row of @p m (float[12]). */
SCOUNDREL_API_EXPORT void scoundrel_math_TranslateMatrix(float *m,
                                                        float dx, float dy, float dz) {
    math_TranslateMatrix_568580((struct math_matrix4x3 *)m, dx, dy, dz);
}

/** @brief Sets @p m to identity rotation with translation (x,y,z). */
SCOUNDREL_API_EXPORT void scoundrel_math_SetIdentityWithTranslation(float *m,
                                                                   float x, float y, float z) {
    math_SetIdentityWithTranslation_5685B0((struct math_matrix4x3 *)m, x, y, z);
}

/** @brief Right-multiplies @p m by a diagonal scale matrix. */
SCOUNDREL_API_EXPORT void scoundrel_math_ScaleMatrix(float *m,
                                                    float sx, float sy, float sz) {
    math_ScaleMatrix_5685F0((struct math_matrix4x3 *)m, sx, sy, sz);
}

/** @brief Overwrites @p m with a pure diagonal scale matrix. */
SCOUNDREL_API_EXPORT void scoundrel_math_SetScaleMatrix(float *m,
                                                       float sx, float sy, float sz) {
    math_SetScaleMatrix_568670((struct math_matrix4x3 *)m, sx, sy, sz);
}

/* ----------------------------------------------------------------- */
/* Rotation matrices (degrees)                                       */
/* ----------------------------------------------------------------- */

/** @brief Right-multiplies @p m by a rotation about X (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_RotateMatrixX(float *m, float degrees) {
    math_RotateMatrixX_5686B0((struct math_matrix4x3 *)m, degrees);
}

/** @brief Right-multiplies @p m by a rotation about Y (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_RotateMatrixY(float *m, float degrees) {
    math_RotateMatrixY_568790((struct math_matrix4x3 *)m, degrees);
}

/** @brief Right-multiplies @p m by a rotation about Z (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_RotateMatrixZ(float *m, float degrees) {
    math_RotateMatrixZ_568870((struct math_matrix4x3 *)m, degrees);
}

/** @brief Overwrites @p m with a rotation about X (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_SetRotationMatrixX(float *m, float degrees) {
    math_SetRotationMatrixX_568740((struct math_matrix4x3 *)m, degrees);
}

/** @brief Overwrites @p m with a rotation about Y (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_SetRotationMatrixY(float *m, float degrees) {
    math_SetRotationMatrixY_568820((struct math_matrix4x3 *)m, degrees);
}

/** @brief Overwrites @p m with a rotation about Z (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_SetRotationMatrixZ(float *m, float degrees) {
    math_SetRotationMatrixZ_568900((struct math_matrix4x3 *)m, degrees);
}

/* ----------------------------------------------------------------- */
/* 4x4 matrix paths                                                  */
/* ----------------------------------------------------------------- */

/** @brief Builds a 4x4 projection matrix into @p m (float[16]). */
SCOUNDREL_API_EXPORT void scoundrel_math_BuildProjectionMatrix(float *m,
                                                              float fov, float aspect,
                                                              float nearClip, float farClip) {
    math_BuildProjectionMatrix_568270((struct math_matrix4x4 *)m,
                                      fov, aspect, nearClip, farClip);
}

/** @brief dst(16) = src(16) combined with a 4x3 transform(12). */
SCOUNDREL_API_EXPORT void scoundrel_math_MultiplyMatrix4x4by4x3(const float *src,
                                                               const float *transform,
                                                               float *dst) {
    math_MultiplyMatrix4x4by4x3_568390((struct math_matrix4x4 *)src,
                                       (struct math_matrix4x3 *)transform,
                                       (struct math_matrix4x4 *)dst);
}

/** @brief dst(4) = mat(16) * vec(4). */
SCOUNDREL_API_EXPORT void scoundrel_math_MultiplyMatrix4x4Vec4(float *dst,
                                                              const float *mat,
                                                              const float *vec) {
    math_MultiplyMatrix4x4Vec4_569610((struct math_vec4 *)dst,
                                      (struct math_matrix4x4 *)mat,
                                      (struct math_vec4 *)vec);
}

/* ----------------------------------------------------------------- */
/* Vector transforms                                                 */
/* ----------------------------------------------------------------- */

/** @brief dst(3) = m(12) applied to point src(3) (includes translation). */
SCOUNDREL_API_EXPORT void scoundrel_math_TransformPoint(const float *m,
                                                       const float *src,
                                                       float *dst) {
    math_TransformPoint_568950((struct math_matrix4x3 *)m,
                               (struct math_vec3 *)src,
                               (struct math_vec3 *)dst);
}

/** @brief dst(3) = m(12) applied to direction src(3) (no translation). */
SCOUNDREL_API_EXPORT void scoundrel_math_TransformVector(const float *m,
                                                        const float *src,
                                                        float *dst) {
    math_TransformVector_5689D0((struct math_matrix4x3 *)m,
                                (struct math_vec3 *)src,
                                (struct math_vec3 *)dst);
}

/* ----------------------------------------------------------------- */
/* Scalar vector primitives                                          */
/* ----------------------------------------------------------------- */

/** @brief Returns |v| for a vec3. */
SCOUNDREL_API_EXPORT double scoundrel_math_Vec3Length(const float *v) {
    return (double)math_Vec3Length_568A50((math_vec3 *)v);
}

/** @brief Normalizes @p v in place; returns the original length. */
SCOUNDREL_API_EXPORT double scoundrel_math_Vec3Normalize(float *v) {
    return (double)math_Vec3Normalize_568A80((math_vec3 *)v);
}

/** @brief dst(3) = src(3)/|src|; returns the original length. */
SCOUNDREL_API_EXPORT double scoundrel_math_Vec3NormalizeTo(float *dst,
                                                          const float *src) {
    return (double)math_Vec3NormalizeTo_568AC0((math_vec3 *)dst, (math_vec3 *)src);
}

/** @brief Returns the dot product of two vec3s. */
SCOUNDREL_API_EXPORT double scoundrel_math_Vec3Dot(const float *a, const float *b) {
    return math_Vec3Dot_568B00((math_vec3 *)a, (math_vec3 *)b);
}

/** @brief dst(3) = a(3) x b(3). */
SCOUNDREL_API_EXPORT void scoundrel_math_Vec3Cross(float *dst,
                                                  const float *a, const float *b) {
    math_Vec3Cross_568B20((math_vec3 *)dst, (math_vec3 *)a, (math_vec3 *)b);
}

/** @brief Returns the 2D cross (z of a x b) of two vec2s. */
SCOUNDREL_API_EXPORT double scoundrel_math_Vec2Cross(const float *a, const float *b) {
    return math_Vec2Cross_568BA0((math_vec3 *)a, (math_vec3 *)b);
}

/* ----------------------------------------------------------------- */
/* Quaternions (float[4] = x, y, z, w; Hamilton convention)          */
/* ----------------------------------------------------------------- */

/** @brief Builds q(4) from a signed unit axis index (0..5) and angle. */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatFromAxisIndex(float *q,
                                                          int axisIndex, float degrees) {
    math_QuatFromAxisIndex_568BB0((struct math_quat *)q, (uint8_t)axisIndex, degrees);
}

/** @brief Builds q(4) from an arbitrary axis(3) and angle (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatFromAxisAngle(float *q,
                                                          const float *axis, float degrees) {
    math_QuatFromAxisAngle_568C50((struct math_quat *)q, (struct math_vec3 *)axis, degrees);
}

/** @brief Builds q(4) from a pre-normalized axis(3) and angle (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatFromUnitAxisAngle(float *q,
                                                              const float *axis, float degrees) {
    math_QuatFromUnitAxisAngle_568CE0((struct math_quat *)q, (struct math_vec3 *)axis, degrees);
}

/** @brief dst(4) = a(4) * b(4). */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatMultiply(const float *a,
                                                     const float *b, float *dst) {
    math_QuatMultiply_568D10((struct math_quat *)a, (struct math_quat *)b,
                             (struct math_quat *)dst);
}

/** @brief dst(3) = q(4) applied to src(3). */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatRotateVector(const float *q,
                                                         const float *src, float *dst) {
    math_QuatRotateVector_568D90((struct math_quat *)q, (struct math_vec3 *)src,
                                 (struct math_vec3 *)dst);
}

/** @brief Converts q(4) into a 4x3 rotation matrix m(12). */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatToMatrix(const float *q, float *m) {
    math_QuatToMatrix_568E40((struct math_quat *)q, (struct math_matrix4x3 *)m);
}

/** @brief dst(4) = slerp(a(4), b(4), t). */
SCOUNDREL_API_EXPORT void scoundrel_math_QuatSlerp(const float *a, const float *b,
                                                  float t, float *dst) {
    math_QuatSlerp_568F60((struct math_quat *)a, (struct math_quat *)b, t,
                          (struct math_quat *)dst);
}

/** @brief Right-multiplies m(12) by the rotation encoded in q(4), in place. */
SCOUNDREL_API_EXPORT void scoundrel_math_RotateMatrixByQuat(float *m, const float *q) {
    math_RotateMatrixByQuat_5690D0((struct math_matrix4x3 *)m, (struct math_quat *)q);
}

/* ----------------------------------------------------------------- */
/* Trig helpers (game's own approximations, radians out)             */
/* ----------------------------------------------------------------- */

/** @brief Domain-clamped arcsine (polynomial approximation). */
SCOUNDREL_API_EXPORT double scoundrel_math_Asin(float x) {
    return math_Asin_568020(x);
}

/** @brief Domain-clamped arccosine (pi/2 - Asin). */
SCOUNDREL_API_EXPORT double scoundrel_math_Acos(float x) {
    return math_Acos_568110(x);
}

/** @brief Quadrant-resolved atan2 of (x, y) in [0, 2*pi). */
SCOUNDREL_API_EXPORT double scoundrel_math_Atan2(float x, float y) {
    return math_Atan2_568130(x, y);
}

/* ----------------------------------------------------------------- */
/* Misc helpers                                                      */
/* ----------------------------------------------------------------- */

/** @brief Smoothstep with clamp to [0, 1]. */
SCOUNDREL_API_EXPORT double scoundrel_math_SmoothStep(float t) {
    return math_SmoothStep_43D9C4(t);
}

/** @brief Orthonormalizes the axis rows of m(12) in place. */
SCOUNDREL_API_EXPORT void scoundrel_math_MatrixOrthonormalize(float *m) {
    math_MatrixOrthonormalize_46F4C8((struct math_pose *)m);
}

/** @brief Orthonormalizes m(12) and snaps near-zero axis components to 0. */
SCOUNDREL_API_EXPORT void scoundrel_math_MatrixOrthonormalizeClean(float *m) {
    math_MatrixOrthonormalizeClean_46F513((struct math_pose *)m);
}

/** @brief Writes axis rows of m(12) from Euler angles (degrees). */
SCOUNDREL_API_EXPORT void scoundrel_math_SetRotationAxesFromAngles(float *m,
                                                                  float rotX, float rotY, float rotZ) {
    math_SetRotationAxesFromAngles_46F626((struct math_pose *)m, rotX, rotY, rotZ);
}

/** @brief Extracts pitch/yaw/flip (degrees) from m(12) into v(3). */
SCOUNDREL_API_EXPORT void scoundrel_math_ExtractPitchYawAndFlip(const float *m, float *v) {
    math_ExtractPitchYawAndFlip_46F68A((struct math_pose *)m, (struct math_vec3 *)v);
}

