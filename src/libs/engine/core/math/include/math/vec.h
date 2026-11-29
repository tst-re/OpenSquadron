#pragma once

/**
 * @file vec.h
 * @brief 3D vector primitives: affine transforms, length, normalization,
 *        dot product, and 2D/3D cross products.
 */

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Transform a 3D point by a 4x3 affine matrix (rotation + translation).
 * @param m    Affine transform.
 * @param src  Source point.
 * @param dst  Destination point (may alias @p src).
 */
void __fastcall math_TransformPoint_568950(const math_matrix4x3 *m,
                                           const math_vec3 *src,
                                           math_vec3 *dst);

/**
 * @brief Transform a 3D direction by the 3x3 rotation part of a 4x3 matrix.
 *
 * Translation is not applied -- use for normals and direction vectors.
 *
 * @param m    Transform whose rotation part is applied.
 * @param src  Source direction.
 * @param dst  Destination direction (may alias @p src).
 */
void __fastcall math_TransformVector_5689D0(const math_matrix4x3 *m,
                                            const math_vec3 *src,
                                            math_vec3 *dst);

/**
 * @brief Euclidean length of a 3D vector.
 * @param v  Vector.
 * @return   sqrt(x*x + y*y + z*z).
 */
long double __fastcall math_Vec3Length_568A50(const math_vec3 *v);

/**
 * @brief Normalize a 3D vector in place. Does not guard against zero length.
 * @param v  Vector, normalized in place.
 * @return   Length before normalization.
 */
long double __fastcall math_Vec3Normalize_568A80(math_vec3 *v);

/**
 * @brief Dot product of two 3D vectors.
 * @param a  First vector.
 * @param b  Second vector.
 * @return   a . b.
 */
double __fastcall math_Vec3Dot_568B00(const math_vec3 *a, const math_vec3 *b);

/**
 * @brief 2D cross product (z-component of a x b) of the xy components.
 * @param a  First vector (x, y used).
 * @param b  Second vector (x, y used).
 * @return   a.x * b.y - a.y * b.x.
 */
double __fastcall math_Vec2Cross_568BA0(const math_vec3 *a, const math_vec3 *b);

/**
 * @brief Normalize @p src into @p dst (separate buffers) and return the length of @p src.
 * @param dst Destination unit vector.
 * @param src Source vector (unchanged).
 * @return Length of @p src.
 * @details Does not guard against zero length.
 */
long double __fastcall math_Vec3NormalizeTo_568AC0(math_vec3 *dst, const math_vec3 *src);

/**
 * @brief 3D cross product: @p dst = a x b.
 * @param dst  Result vector (may alias @p a or @p b).
 * @param a    First vector.
 * @param b    Second vector.
 */
void __fastcall math_Vec3Cross_568B20(math_vec3 *dst, const math_vec3 *a, const math_vec3 *b);

/**
 * @brief Normalize a 3D vector in place, with a zero-length guard.
 *
 * Leaves @p v unchanged when its length is below 1e-4 (avoids divide-by-zero
 * on degenerate near-zero input).
 *
 * @param v  Vector normalized in place.
 */
void __cdecl math_Vec3Normalize_477A20(math_vec3 *v);

/**
 * @brief Scalar multiply: @p out = @p scalar * @p vec (per component).
 * @param out     Destination (may alias @p vec).
 * @param scalar  Multiplier.
 * @param vec     Source vector.
 */
void __cdecl math_Vec3Scale_477A6B(math_vec3 *out, float scalar, math_vec3 *vec);

/**
 * @brief Scaled add: @p out = @p base + @p scalar * @p vec (per component).
 * @param out     Destination (may alias @p base or @p vec).
 * @param base    Origin point.
 * @param scalar  Multiplier applied to @p vec.
 * @param vec     Direction / displacement.
 */
void __cdecl math_Vec3ScaledAdd_477A9B(math_vec3 *out, math_vec3 *base, float scalar, math_vec3 *vec);

#ifdef __cplusplus
}
#endif
