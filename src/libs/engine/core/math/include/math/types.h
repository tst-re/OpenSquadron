#pragma once

/**
 * @file types.h
 * @brief Core math types: 4x3 / 4x4 matrices, 3- and 4-component vectors,
 *        quaternion, and the position + two-axis pose.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 4x3 affine transform -- 12 floats, row-major.
 *
 * Element layout (dot-product order):
 *   m[0..2]   row 0 (rotation row 0)
 *   m[3..5]   row 1 (rotation row 1)
 *   m[6..8]   row 2 (rotation row 2)
 *   m[9..11]  translation (tx, ty, tz)
 */
typedef struct math_matrix4x3 {
    float m[12];
} math_matrix4x3;
/* Tells headers that carry a guarded copy of this type (snd/snd_3d.h) that
 * the canonical definition is already visible. */
#define MATH_MATRIX4X3_DEFINED

/**
 * @brief 4x4 projection matrix -- 16 floats, row-major.
 */
typedef struct math_matrix4x4 {
    float m[16];
} math_matrix4x4;

/**
 * @brief 3-component vector (position or direction).
 */
typedef struct math_vec3 {
    float x;
    float y;
    float z;
} math_vec3;
#define MATH_VEC3_DEFINED

/**
 * @brief 4-component vector (homogeneous position or RGBA).
 */
typedef struct math_vec4 {
    float x;
    float y;
    float z;
    float w;
} math_vec4;

/**
 * @brief Unit quaternion -- 4 floats. The scalar @c w is stored FIRST
 *        (offset 0), then the imaginary axis component (x, y, z), matching
 *        the binary's layout (decompiler @c math_quat: w, x, y, z).
 *
 * Hamilton convention (ijk = -1), half-angle encoding of rotations. The
 * identity rotation is @c w = 1, @c x = y = z = 0. All code accesses the
 * components by name, so field order is layout-only.
 */
typedef struct math_quat {
    float w;
    float x;
    float y;
    float z;
} math_quat;

/**
 * @brief Pose: position, two orthonormal basis axes and a velocity
 *        (4 x math_vec3 = 48 bytes).
 *
 * @c axisX is the forward direction (the image of local +Z) and @c axisY the
 * up axis (the image of local +Y). The third axis is reconstructed on demand
 * as axisY x axisX, so only two axes are stored. The trailing @c velocity is the
 * owner's velocity in world units per second (integrated into @c position by
 * the movers, read for 3D-sound Doppler and target lead); the matrix builders
 * ignore it.
 */
typedef struct math_pose {
    math_vec3 position;
    math_vec3 axisX;
    math_vec3 axisY;
    math_vec3 velocity;
} math_pose;

_Static_assert(sizeof(math_matrix4x3) == 48, "math_matrix4x3 must be 48 bytes");
_Static_assert(sizeof(math_matrix4x4) == 64, "math_matrix4x4 must be 64 bytes");
_Static_assert(sizeof(math_vec3) == 12, "math_vec3 must be 12 bytes");
_Static_assert(sizeof(math_vec4) == 16, "math_vec4 must be 16 bytes");
_Static_assert(sizeof(math_quat) == 16, "math_quat must be 16 bytes");
_Static_assert(offsetof(math_quat, w) == 0 && offsetof(math_quat, x) == 4 &&
               offsetof(math_quat, y) == 8 && offsetof(math_quat, z) == 12,
               "math_quat layout is w, x, y, z");
_Static_assert(sizeof(math_pose) == 48, "math_pose must be 48 bytes");
_Static_assert(offsetof(math_pose, position) == 0 && offsetof(math_pose, axisX) == 12 &&
               offsetof(math_pose, axisY) == 24 && offsetof(math_pose, velocity) == 36,
               "math_pose layout is position, axisX, axisY, velocity");

#ifdef __cplusplus
}
#endif
