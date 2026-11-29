#pragma once

/**
 * @file matrix.h
 * @brief 4x3 / 4x4 matrix operations: identity, translation, scale and
 *        rotation builders, multiplication, inversion, perspective projection,
 *        and matrix-vector transform.
 */

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief The 4x3 identity transform (identity rotation, zero translation).
 *
 * A shared read-only constant used by callers that need an identity basis
 * without building one on the stack.
 */
extern math_matrix4x3 math_IdentityMatrix_5F8468;

/**
 * @brief Build a perspective projection matrix (4x4, row-major).
 *
 * The matrix is zeroed first, then:
 *   yScale  = 1 / (tan(fov * pi/360) * near)
 *   out[0]  = yScale / aspect
 *   out[5]  = yScale
 *   out[10] = 1 / (far - near)
 *   out[11] = -near / (far - near)
 *   out[14] = 1 / near
 *
 * @param matrix    Output 4x4 matrix (overwritten).
 * @param fov       Vertical field of view in degrees.
 * @param aspect    Aspect ratio (width / height).
 * @param nearClip  Near clipping plane distance.
 * @param farClip   Far clipping plane distance.
 */
void __fastcall math_BuildProjectionMatrix_568270(math_matrix4x4 *matrix,
                                                  float fov,
                                                  float aspect,
                                                  float nearClip,
                                                  float farClip);

/**
 * @brief Concatenate two 4x3 affine matrices: @p m = a * b.
 *
 * The 3x3 block is the matrix product; the translation row is
 * @c a_rotation * b_translation + a_translation. @p m may alias @p a or @p b.
 *
 * @param a  Left matrix.
 * @param b  Right matrix.
 * @param m  Output (may alias @p a or @p b).
 */
void __fastcall math_MultiplyMatrix4x3_5682E0(const math_matrix4x3 *a,
                                              const math_matrix4x3 *b,
                                              math_matrix4x3 *m);

/**
 * @brief Invert a 4x3 affine matrix: @p result = matrix^-1.
 *
 * Does not check for singular input. @p result must not alias @p matrix.
 *
 * @param result  Output inverse matrix.
 * @param matrix  Input matrix to invert.
 */
void __fastcall math_InvertMatrix4x3_568400(math_matrix4x3 *result,
                                            const math_matrix4x3 *matrix);

/**
 * @brief Set a 4x3 matrix to identity (diagonal 1, zero translation).
 * @param m  Output matrix.
 */
void __fastcall math_SetIdentity_568550(math_matrix4x3 *m);

/**
 * @brief Combine a 4x4 matrix with a 4x3 transform: @p dst = src * transform.
 *
 * @p dst must not alias @p src.
 *
 * @param src        Source 4x4 matrix.
 * @param transform  4x3 transform.
 * @param dst        Destination 4x4 matrix.
 */
void __fastcall math_MultiplyMatrix4x4by4x3_568390(const math_matrix4x4 *src,
                                                   const math_matrix4x3 *transform,
                                                   math_matrix4x4 *dst);

/**
 * @brief In-place translate: @p m.translation += (dx, dy, dz).
 * @param m   Matrix updated in place.
 * @param dx  X offset.
 * @param dy  Y offset.
 * @param dz  Z offset.
 */
void __fastcall math_TranslateMatrix_568580(math_matrix4x3 *m,
                                            float dx, float dy, float dz);

/**
 * @brief Set @p m to identity with the given translation.
 * @param m  Output matrix.
 * @param x  Translation X.
 * @param y  Translation Y.
 * @param z  Translation Z.
 */
void __fastcall math_SetIdentityWithTranslation_5685B0(math_matrix4x3 *m,
                                                       float x, float y, float z);

/**
 * @brief Right-multiply @p m by a diagonal scale, in place: m = diag(sx,sy,sz) * m.
 * @param m   Matrix updated in place.
 * @param sx  Scale X.
 * @param sy  Scale Y.
 * @param sz  Scale Z.
 */
void __fastcall math_ScaleMatrix_5685F0(math_matrix4x3 *m,
                                        float sx, float sy, float sz);

/**
 * @brief Overwrite @p m with diag(sx, sy, sz) and zero translation.
 * @param m   Output matrix.
 * @param sx  Scale X.
 * @param sy  Scale Y.
 * @param sz  Scale Z.
 */
void __fastcall math_SetScaleMatrix_568670(math_matrix4x3 *m,
                                           float sx, float sy, float sz);

/** @brief Right-multiply @p m by an X-axis rotation, in place (degrees). */
void __fastcall math_RotateMatrixX_5686B0(math_matrix4x3 *m, float degrees);

/** @brief Overwrite @p m with an X-axis rotation (degrees). */
void __fastcall math_SetRotationMatrixX_568740(math_matrix4x3 *m, float degrees);

/** @brief Right-multiply @p m by a Y-axis rotation, in place (degrees). */
void __fastcall math_RotateMatrixY_568790(math_matrix4x3 *m, float degrees);

/** @brief Overwrite @p m with a Y-axis rotation (degrees). */
void __fastcall math_SetRotationMatrixY_568820(math_matrix4x3 *m, float degrees);

/** @brief Right-multiply @p m by a Z-axis rotation, in place (degrees). */
void __fastcall math_RotateMatrixZ_568870(math_matrix4x3 *m, float degrees);

/** @brief Overwrite @p m with a Z-axis rotation (degrees). */
void __fastcall math_SetRotationMatrixZ_568900(math_matrix4x3 *m, float degrees);

/**
 * @brief Transform a homogeneous 4-vector by a 4x4 matrix: @p dst = mat * vec.
 *
 * @p dst must not alias @p vec.
 *
 * @param dst  Output 4-vector.
 * @param mat  4x4 matrix.
 * @param vec  Input 4-vector.
 */
void __fastcall math_MultiplyMatrix4x4Vec4_569610(math_vec4 *dst,
                                                  const math_matrix4x4 *mat,
                                                  const math_vec4 *vec);

#ifdef __cplusplus
}
#endif
