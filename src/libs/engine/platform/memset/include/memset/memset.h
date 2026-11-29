#pragma once

/**
 * @file memset.h
 * @brief Public API for memset.lib -- the Insane block-fill routine.
 *
 * Not the CRT memset: a hand-written x86 routine that fills in blocks of
 * 20000 bytes with `rep stosd`. The wrapper returns its size argument, not the
 * destination. memset.lib has no callees and no owned globals.
 *
 * Original source file: not known (an assembly helper of the Insane library).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Fill size bytes at dst with value.
 * @param dst Destination.
 * @param value Fill byte.
 * @param size Number of bytes (a negative size becomes a huge dword count).
 * @return size.
 */
int __cdecl memset_lib_550B60(char *dst, char value, int size);

/**
 * @brief Fill routine behind memset_lib_550B60.
 * @param dst Destination.
 * @param value Fill byte.
 * @param size Number of bytes.
 */
void __cdecl memset_lib_chunked_550CE0(char *dst, char value, int size);

#ifdef __cplusplus
}
#endif
