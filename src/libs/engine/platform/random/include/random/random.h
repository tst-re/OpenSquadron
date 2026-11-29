#pragma once

/**
 * @file random.h
 * @brief Engine-wide pseudo-random number generator (one function, two globals).
 *
 * A 32-bit linear congruential generator of which only 16 bits take part in
 * each result. Used by the script builtin @c Random and by the sprite-graphics
 * animation player (random frame selection).
 *
 * BUILD-DEPENDENT SEED: the first call seeds the generator from the address of
 * @ref random_Range_550A30 itself (plus, in the original, an uninitialised
 * stack word). The sequence therefore depends on where the function was linked:
 * the retail executable (0x550A30) and any rebuilt or relocated binary draw
 * different sequences. See the function documentation.
 *
 * Namespace prefix: random_
 * Original source file: not known (the executable holds no assertion string
 * for it); the function sits at 0x550A30.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief One-shot seed gate. 1 in the retail .data, so the very first
 *        @ref random_Range_550A30 call seeds the generator and clears it.
 *
 * Original: random_NeedsSeed (0x6392A0, .data = 1).
 */
extern int random_NeedsSeed_6392A0;

/**
 * @brief 32-bit LCG state (zero in BSS until the first call seeds it).
 *
 * Original: random_Seed (0x6CF618).
 */
extern int random_Seed_6CF618;

/**
 * @brief Pseudo-random integer in [0, range).
 * @param range Exclusive upper bound (must be > 0).
 * @return Value in [0, range - 1].
 * @details One LCG step on the 32-bit state: seed = seed * 352516259 (0x1502F8A3) + 53827343
 *          (0x0335570F). The result is (range * ((seed >> 3) & 0xFFFF)) >> 16, so only 16 bits of the
 *          state take part, so for a large range the result takes at most 65536 distinct values.
 */
unsigned int __cdecl random_Range_550A30(int range);

#ifdef __cplusplus
}
#endif
