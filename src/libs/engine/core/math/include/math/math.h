#pragma once

/**
 * @file math.h
 * @brief Umbrella header for the linear-algebra primitives: matrix and vector
 *        types, matrix builders/operations, vector transforms, quaternions,
 *        trig helpers, and miscellaneous math.
 *
 * Sub-headers:
 *   - @ref types.h      Matrix / vector / quaternion types
 *   - @ref constants.h  Shared scalar constants
 *   - @ref matrix.h     Identity / translate / scale / rotate / multiply /
 *                       invert / projection
 *   - @ref vec.h        Transform / length / normalize / dot / cross
 *   - @ref quat.h       Quaternion construction / multiply / rotate / slerp
 *   - @ref trig.h       Asin / Acos / Atan2
 *   - @ref misc.h       Smoothstep / orthonormalize / Euler extraction
 */

#include "math/constants.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/types.h"
#include "math/vec.h"
