#pragma once

/**
 * @file registry.h
 * @brief LecShare service registry core -- six functions that maintain the
 *        flat 512-slot service table.
 *
 * All six operate on @c lec_StateBlock_6B2FF0 (state block defined in
 * @c src/internal/lecshare_registry_internal.h). The table is append-or-
 * reuse: Register scans backwards for a freed slot and only grows the
 * high-water count when the table has no holes. Every mutation clears
 * the find-cache (@c lec_StateBlock_6B2FF0.findCache) -- the iterator
 * optimisation assumes the table was stable between consecutive
 * @ref lec_FindService_50BFB8 calls.
 *
 * Thread safety: none of these functions take a lock. The original
 * binary relies on higher-layer critical sections for serialisation.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary) -- registry group
 */

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Capacity of the service table (original: 0x200 = 512 slots).
 */
#define LEC_SERVICE_TABLE_SIZE  512

/**
 * @brief Register a named service / vtable pair.
 * @param name Service name; must stay alive and writable (stored as is).
 * @param func Opaque function / vtable pointer stored in the slot.
 * @return 0 on success, 1 if the table is full.
 * @details Scans the service table from the high-water mark downward for a free slot (@c name == NULL)
 *          and reuses the first match. If no free slot is found and the table has room, appends a new
 *          slot and increments the high-water mark. Strips whitespace from @p name in place before
 *          storing it. The pointer is stored, not copied, and there is no duplicate check. Resets the
 *          find-cache.
 */
int __cdecl lec_RegisterService_50BB16(char *name, void *func);

/**
 * @brief Unregister a service by name.
 * @param name Service name (modified in place by whitespace stripper).
 * @return Old refCount on success, 1 when not found.
 * @details Searches the table in reverse order, zeroes the matching slot, and returns the slot's last
 *          @c refCount. If the name is not found, returns 1 (so a refCount of 1 looks the same as "not
 *          found"). Strips whitespace from @p name in place before comparison. The match is on the
 *          whole name, case-insensitive. @c serviceCount is not lowered. Resets the find-cache.
 */
int __cdecl lec_UnregisterService_50BBDE(const char *name);

/**
 * @brief Look up a service-table slot by full name.
 * @param name NUL-terminated full service name (e.g. "VIDEO=rogue").
 * @return Pointer to the slot or NULL.
 * @details Reverse linear scan, case-insensitive match via @c lec_CompareNames. Used internally by @c
 *          lec_GetService_50BC78 after the implementation variant has been resolved.
 */
struct lec_service_entry *__cdecl lec_FindServiceEntry_50C256(char *name);

/**
 * @brief Decrement the refCount of the slot whose @c vtable matches @p func.
 * @param func Opaque pointer previously returned by @ref lec_GetService_50BC78.
 * @return 0 on success, 1 on miss.
 * @details Reverse linear scan. Returns 0 on success, 1 if no slot matches. Resets the find-cache.
 */
int __cdecl lec_ReleaseService_50BDBD(void *func);

/**
 * @brief Count services whose @em type prefix matches @p typeName.
 * @param typeName Type prefix to match, or NULL for "any".
 * @return Number of matches.
 * @details Type prefix is the portion of a service name before '.' or '=' (see @ref
 *          lec_GetNameLength_50C5C2). A NULL @p typeName counts every live slot. Matches are
 *          case-insensitive.
 */
int __cdecl lec_GetObjectsOfTypeCount_50C1B2(const char *typeName);

/**
 * @brief Return the name of the @p index -th service matching @p typeName.
 * @param typeName Type prefix to filter on, or NULL for "any".
 * @param index Zero-based match index.
 * @return Service name (pointer into the table) or NULL.
 * @details Uses a two-global cache (@c lec_FindCacheName_6B0F88 + the state block's @c findCache
 *          pointer + @c lec_FindCacheIndex_6B4808) so that sequential iterations stay O(1) amortised
 *          when the table is stable. Forward / backward iteration is selected based on whether @p index
 *          is greater than or less than the cached index.
 */
char *__cdecl lec_FindService_50BFB8(const char *typeName, int index);

#ifdef __cplusplus
}
#endif
