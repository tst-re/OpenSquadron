#pragma once

/**
 * @file cache.h
 * @brief GSYS Cache System: first-fit allocator over a region of memory the caller owns.
 *
 * The Resource Manager keeps files it loads ahead in the cache. A block has a header of 16 bytes and a size that is a
 * multiple of 16; the last one also takes what is left at the end of the region. A block stays until it is freed: the
 * cache never drops one to make room.
 *
 * The cache remembers the address of the caller's pointer to each block (the @em tracking pointer) and sets that
 * pointer to NULL when the block is freed.
 *
 * @note The cache has no lock. Only one thread at a time may call it.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

struct gsys_cache;

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Start the cache on a region of memory.
 * @param cacheMem The region, aligned to at least 4 bytes, or NULL. It stays the caller's and must exist as long as the
 *        cache is used. What it holds is overwritten.
 * @param cacheSize Size of the region in bytes, at least 32.
 * @return 1 on success. 0 when @p cacheMem is NULL or @p cacheSize is below 32; the cache is then disabled, and
 *         @ref gsys_CacheAlloc_589070 returns NULL.
 */
char __cdecl gsys_SetupCache_588FC0(struct gsys_cache *cacheMem, int cacheSize);

/* ------------------------------------------------------------------ */
/*  Allocation.                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate a block, the first free one that is large enough.
 * @param size Size of the data in bytes. It is rounded up to a multiple of 16; the header takes 16 bytes more.
 * @param trackingPtr Address of the caller's pointer to the block, not NULL. It must stay valid until the block is
 *        freed, when the cache writes NULL there. The function does not store the new block in it.
 * @return The data of the block. NULL when the cache is disabled, @p size is negative or no free block is large enough;
 *         nothing has changed then.
 */
void *__cdecl gsys_CacheAlloc_589070(int size, void **trackingPtr);

/**
 * @brief Free a block and join it with the free blocks next to it.
 * @param cachePtr What @ref gsys_CacheAlloc_589070 returned, or NULL, which does nothing. A block may be freed only
 *        once, and only before the next @ref gsys_SetupCache_588FC0.
 */
void __cdecl gsys_CacheFree_589110(void *cachePtr);

/* ------------------------------------------------------------------ */
/*  Introspection (for tests and diagnostics).                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Bytes not taken by allocated blocks and their headers, less 32.
 * @return The size of the region less 48 bytes when the cache is empty, -32 when one block takes everything. The free
 *         bytes may lie in several blocks. After a refused @ref gsys_SetupCache_588FC0 the value is an old one.
 */
int gsys_GetCacheFreeSize_6E03D8(void);

/**
 * @brief Give the size of the region without the 16 bytes at its end that the cache keeps.
 * @return The size in bytes. After a refused @ref gsys_SetupCache_588FC0 the value is an old one.
 */
int gsys_GetCacheTotalSize_6E03D4(void);

#ifdef __cplusplus
}
#endif
