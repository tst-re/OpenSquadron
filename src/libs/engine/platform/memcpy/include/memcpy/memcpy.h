#pragma once

/**
 * @file memcpy.h
 * @brief Public API for memcpy.lib -- the Insane block-copy routine.
 *
 * Not the CRT memcpy: a hand-written x86 routine that copies forward with
 * `rep movsb` / `rep movsd` and does not handle overlapping ranges.
 * memcpy.lib has no callees and no owned globals.
 *
 * Original source file: not known (an assembly helper of the Insane library).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Copy size bytes from src to dst.
 * @param dst Destination.
 * @param src Source.
 * @param size Number of bytes.
 */
void __cdecl memcpy_lib_5506D0(char *dst, char *src, unsigned int size);

/**
 * @brief Forward copy: size & 3 bytes first (rep movsb), then size >> 2 dwords (rep movsd).
 * @param dst Destination.
 * @param src Source.
 * @param size Number of bytes.
 * @details Does not handle overlapping ranges. Saves and restores all registers.
 */
void __cdecl memcpy_lib_aligned_550CB0(char *dst, char *src, unsigned int size);

#ifdef __cplusplus
}
#endif
