/**
 * @file random.c
 * @brief Engine-wide 16-bit-window linear congruential generator.
 *
 * Faithful port of the single function at 0x550A30 and its two globals. See
 * @c random/random.h for the contract and the build-dependent seed.
 *
 * Original source file: not known (no assertion string in the executable).
 */

#include <stdint.h>

#include "random/random.h"

/**
 * @brief One-shot seed gate. Initialised to 1 in the retail .data
 *        (0x6392A0 = 1). A previous port initialised it to 0 by mistake
 *        (treating it as BSS-zero), which left the seed pinned at 0 forever and
 *        produced a sequence that does not match the original at all.
 *
 * Original: random_NeedsSeed (0x6392A0).
 */
int random_NeedsSeed_6392A0 = 1;

/**
 * @brief 32-bit LCG state. BSS-zero until the first call seeds it.
 *
 * Original: random_Seed (0x6CF618).
 */
int random_Seed_6CF618;

//----- (00550A30) --------------------------------------------------------
unsigned int __cdecl random_Range_550A30(int range)
{
    if (random_NeedsSeed_6392A0) {
        random_NeedsSeed_6392A0 = 0;
        /*
         * Seed: the retail body computes `&random_Range + callerStackWord`
         * where callerStackWord is an uninitialised stack word (the dword at
         * ebp+0x88, inside some caller's frame): effectively the function's
         * link address plus a stable-in-practice stack term. This port uses the
         * function address alone, so the sequence depends on where THIS binary
         * linked the function (BUILD DEPENDENT -- see random/random.h).
         */
        random_Seed_6CF618 = (int)(intptr_t)&random_Range_550A30;
    }
    random_Seed_6CF618 = 352516259 * random_Seed_6CF618 + 53827343;
    return ((unsigned int)range
            * (unsigned int)(unsigned short)((unsigned int)random_Seed_6CF618 >> 3))
           >> 16;
}
