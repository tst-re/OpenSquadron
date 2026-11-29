/**
 * @file scoundrel_api_math.h
 * @brief scoundrel_api math group (float arrays: 4x3 matrix = float[12], 4x4 = float[16], vec3 = float[3], quat = float[4]).
 * Included by scoundrel_api.h.
 */
#ifndef SCOUNDREL_API_MATH_H
#define SCOUNDREL_API_MATH_H

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Writes the 4x3 identity into @p m (float[12]). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetIdentity(float *m);

/** @brief out = a o b (apply b first, then a). All float[12]. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_MultiplyMatrix4x3(const float *a, const float *b, float *out);

/** @brief result = inverse(matrix). Both float[12]. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_InvertMatrix4x3(float *result, const float *matrix);

/** @brief Adds (dx,dy,dz) to the translation row of @p m (float[12]). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_TranslateMatrix(float *m, float dx, float dy, float dz);

/** @brief Sets @p m to identity rotation with translation (x,y,z). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetIdentityWithTranslation(float *m, float x, float y, float z);

/** @brief Right-multiplies @p m by a diagonal scale matrix. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_ScaleMatrix(float *m, float sx, float sy, float sz);

/** @brief Overwrites @p m with a pure diagonal scale matrix. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetScaleMatrix(float *m, float sx, float sy, float sz);

/** @brief Right-multiplies @p m by a rotation about X (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_RotateMatrixX(float *m, float degrees);

/** @brief Right-multiplies @p m by a rotation about Y (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_RotateMatrixY(float *m, float degrees);

/** @brief Right-multiplies @p m by a rotation about Z (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_RotateMatrixZ(float *m, float degrees);

/** @brief Overwrites @p m with a rotation about X (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetRotationMatrixX(float *m, float degrees);

/** @brief Overwrites @p m with a rotation about Y (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetRotationMatrixY(float *m, float degrees);

/** @brief Overwrites @p m with a rotation about Z (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetRotationMatrixZ(float *m, float degrees);

/** @brief Builds a 4x4 projection matrix into @p m (float[16]). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_BuildProjectionMatrix(float *m, float fov, float aspect, float nearClip, float farClip);

/** @brief dst(16) = src(16) combined with a 4x3 transform(12). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_MultiplyMatrix4x4by4x3(const float *src, const float *transform, float *dst);

/** @brief dst(4) = mat(16) * vec(4). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_MultiplyMatrix4x4Vec4(float *dst, const float *mat, const float *vec);

/** @brief dst(3) = m(12) applied to point src(3) (includes translation). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_TransformPoint(const float *m, const float *src, float *dst);

/** @brief dst(3) = m(12) applied to direction src(3) (no translation). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_TransformVector(const float *m, const float *src, float *dst);

/** @brief Returns |v| for a vec3. */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Vec3Length(const float *v);

/** @brief Normalizes @p v in place; returns the original length. */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Vec3Normalize(float *v);

SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Vec3NormalizeTo(float *dst, const float *src);

/** @brief Returns the dot product of two vec3s. */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Vec3Dot(const float *a, const float *b);

/** @brief dst(3) = a(3) x b(3). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_Vec3Cross(float *dst, const float *a, const float *b);

/** @brief Returns the 2D cross (z of a x b) of two vec2s. */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Vec2Cross(const float *a, const float *b);

/** @brief Builds q(4) from a signed unit axis index (0..5) and angle. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatFromAxisIndex(float *q, int axisIndex, float degrees);

/** @brief Builds q(4) from an arbitrary axis(3) and angle (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatFromAxisAngle(float *q, const float *axis, float degrees);

/** @brief Builds q(4) from a pre-normalized axis(3) and angle (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatFromUnitAxisAngle(float *q, const float *axis, float degrees);

/** @brief dst(4) = a(4) * b(4). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatMultiply(const float *a, const float *b, float *dst);

/** @brief dst(3) = q(4) applied to src(3). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatRotateVector(const float *q, const float *src, float *dst);

/** @brief Converts q(4) into a 4x3 rotation matrix m(12). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatToMatrix(const float *q, float *m);

/** @brief dst(4) = slerp(a(4), b(4), t). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_QuatSlerp(const float *a, const float *b, float t, float *dst);

/** @brief Right-multiplies m(12) by the rotation encoded in q(4), in place. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_RotateMatrixByQuat(float *m, const float *q);

/** @brief Domain-clamped arcsine (polynomial approximation). */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Asin(float x);

SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Acos(float x);

/** @brief Quadrant-resolved atan2 of (x, y) in [0, 2*pi). */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_Atan2(float x, float y);

/** @brief Smoothstep with clamp to [0, 1]. */
SCOUNDREL_API_EXPORT double __cdecl scoundrel_math_SmoothStep(float t);

/** @brief Orthonormalizes the axis rows of m(12) in place. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_MatrixOrthonormalize(float *m);

/** @brief Orthonormalizes m(12) and snaps near-zero axis components to 0. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_MatrixOrthonormalizeClean(float *m);

/** @brief Writes axis rows of m(12) from Euler angles (degrees). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_SetRotationAxesFromAngles(float *m, float rotX, float rotY, float rotZ);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_math_ExtractPitchYawAndFlip(const float *m, float *v);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_MATH_H */
