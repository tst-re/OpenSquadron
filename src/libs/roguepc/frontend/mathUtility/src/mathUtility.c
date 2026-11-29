/**
 * @file mathUtility.c
 * @brief Vector-utility helpers for the @c mathUtility module.
 *
 * Original source: math_utility.c
 * (D:\Scoundrel\Code\RoguePC\src\frontend\math_utility.c).
 */

#include <assert.h>

#include "mathUtility/mathUtility.h"
#include "gsys/log.h"

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* Assertion message constants (.data), reproduced from the EXE image. */
char MATH_UTILITY_C_5F1298[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\math_utility.c";
char T_GTEQ_ZERO_AND_T_LTEQ_ONE_5F12D0[] = "t >= 0.0f && t <= 1.0f";

void __cdecl mathUtility_Vec3Lerp_43E04E(math_vec3 *dst, math_vec3 *start, math_vec3 *end, float t)
{
    float oneMinusT;

    oneMinusT = 1.0f - t;
    if ( !(t >= 0.0f && t <= 1.0f) )
        _assert(T_GTEQ_ZERO_AND_T_LTEQ_ONE_5F12D0, MATH_UTILITY_C_5F1298, 191);
    dst->x = start->x * oneMinusT + end->x * t;
    dst->y = start->y * oneMinusT + end->y * t;
    dst->z = start->z * oneMinusT + end->z * t;
}
