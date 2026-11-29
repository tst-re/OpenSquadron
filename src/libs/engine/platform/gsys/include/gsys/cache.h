#pragma once

/**
 * @file cache.h
 * @brief GSYS Cache System -- first-fit allocator over a caller-owned region.
 *
 * Namespace prefix: gsys_
 * Original source file group: gsys.c (cache sub-group, 0x588FC0 -- 0x589130)
 *
 * The Cache System allocates blocks out of a fixed memory region given at
 * @ref gsys_SetupCache_588FC0 time. Blocks are variable size, 16-byte
 * aligned, and carry a 16-byte in-band header. Release is explicit and
 * automatically coalesces with adjacent free neighbours.
 *
 * The distinguishing feature vs. a plain allocator is the @em tracking
 * pointer. Each allocation is handed a @c void** pointing at a pointer
 * variable owned by the caller. The cache records that address alongside
 * the block. The original binary uses this to support eviction-by-notice:
 * the callback can be triggered to NULL out the caller's pointer so they
 * know the block is gone. The Resource Manager leans on this heavily.
 *
 * This implementation is a @em faithful port of the original allocator and
 * preserves two documented quirks (see implementation module header) --
 * they do not bite as long as the cache is used in the Resource Manager's
 * access pattern (alloc/free pairs strictly nested or pairwise).
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct gsys_cache;

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the cache with @p cacheMem as the backing region.
 * @param cacheMem Backing store, aligned at least on 4 bytes, or NULL.
 * @param cacheSize Total size of @p cacheMem in bytes.
 * @return 1 on success (cache enabled), 0 if @p cacheMem was NULL.
 * @details The caller retains ownership of @p cacheMem. If @p cacheMem is NULL the cache is disabled --
 *          @ref gsys_CacheAlloc_589070 returns NULL until a subsequent Setup call.
 */
char __cdecl gsys_SetupCache_588FC0(struct gsys_cache *cacheMem, int cacheSize);

/**
 * @brief Low-level initialiser -- lay down a single free block + epilogue.
 * @details Takes the block address with the 16-byte header already subtracted (see @ref gsys_SetupCache_588FC0).
 *
 * Original: gsys.c
 */
void __cdecl gsys_InitCacheBlock_588FF0(struct gsys_cache *cacheMem, int usableSize);

/* ------------------------------------------------------------------ */
/*  Allocation.                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate @p size bytes from the cache.
 * @param size Requested payload size in bytes.
 * @param trackingPtr Address of the caller's pointer variable. The cache stores this address; on
 *       eviction/release the cache writes NULL via @c *trackingPtr so the caller sees the allocation
 *       vanish. May @b not be NULL.
 * @return Pointer to the payload area (past the 16-byte header), or NULL on failure.
 * @details Returns NULL when the cache is disabled or has no block large enough. Total bytes consumed
 *          from the cache are at least @c ((size + 15) & ~15) + 16 (aligned payload plus the 16-byte
 *          header).
 */
void *__cdecl gsys_CacheAlloc_589070(int size, void **trackingPtr);

/**
 * @brief First-fit walk that @ref gsys_CacheAlloc_589070 delegates to.
 *
 * Original: gsys.c
 */
void *__cdecl gsys_CacheFindFree_589090(int size, void **trackingPtr);

/**
 * @brief Free a previously-allocated block.
 * @param cachePtr Payload pointer returned by @ref gsys_CacheAlloc_589070.
 * @details NULL is a no-op. Coalesces forward and backward with adjacent free neighbours before
 *          returning.
 */
void __cdecl gsys_CacheFree_589110(void *cachePtr);

/**
 * @brief Core release routine -- not usually called directly.
 * @details Same semantics as @ref gsys_CacheFree_589110 without the NULL guard.
 *
 * Original: gsys.c
 */
void __cdecl gsys_CacheRelease_589130(void *cachePtr);

/* ------------------------------------------------------------------ */
/*  Introspection (not in the original; useful for tests / diagnostics). */
/* ------------------------------------------------------------------ */

/**
 * @brief Bytes currently unused by live allocations.
 *
 * The @em headers of free blocks do not count as free. A block's header
 * contributes to "free bytes" only while its data slot is NULL and before
 * coalescing folds its header into a neighbour.
 */
int gsys_GetCacheFreeSize_6E03D8(void);

/**
 * @brief Total bytes the cache was initialised with (payload area, i.e.
 *        the Setup @c cacheSize minus the 16-byte head-block header).
 */
int gsys_GetCacheTotalSize_6E03D4(void);

#ifdef __cplusplus
}
#endif
