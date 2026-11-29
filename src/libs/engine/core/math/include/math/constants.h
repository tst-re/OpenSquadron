#pragma once

/**
 * @file constants.h
 * @brief Shared scalar constants for the math module.
 *
 * Each value is the exact literal the binary uses; they are intentionally not
 * folded together (e.g. MATH_PI * MATH_RCP_360 is not pre-multiplied) so the
 * floating-point results stay bit-for-bit identical.
 */

#define MATH_PI             3.1415927     /* pi */
#define MATH_HALF_PI        1.5707964     /* pi / 2 */
#define MATH_THREE_HALF_PI  4.712389      /* 3 * pi / 2 */
#define MATH_TWO_PI         6.2831855     /* 2 * pi (distinct literal; not 2 * MATH_PI) */
#define MATH_DEG2RAD        0.017453292f  /* pi / 180 (degrees -> radians) */
#define MATH_RAD2DEG        57.29578      /* 180 / pi (radians -> degrees) */
#define MATH_RCP_360        0.0027777778  /* 1 / 360 */
