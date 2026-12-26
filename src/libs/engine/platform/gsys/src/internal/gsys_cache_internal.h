#pragma once

/**
 * @file gsys_cache_internal.h
 * @brief Private layouts and functions of the Cache System, not part of the public API.
 *
 * @c gsys_cache and @c gsys_cache_epilogue have the same layout, so the list is walked with @c gsys_cache pointers to
 * its end. The epilogue looks like a free block of size 0; its @c next, always NULL, tells it from a block.
 */

#include <stddef.h>
#include <stdint.h>

/** Size of the header of a block, and the unit its size is rounded to. */
#define GSYS_CACHE_HEADER_SIZE 16

/**
 * @brief Header of one block of the cache.
 */
struct gsys_cache
{
    struct gsys_cache *next;     /**< Next block in memory order, the epilogue behind the last one.     */
    struct gsys_cache *previous; /**< Previous block in memory order, NULL for the first.               */
    int size;                    /**< Size in bytes, this header included.                              */
    void **data;                 /**< NULL = free, else the address of the caller's pointer to the data. */
};

/**
 * @brief The header behind the last block, which ends the list.
 */
struct gsys_cache_epilogue
{
    struct gsys_cache *next;     /**< Always NULL.                 */
    struct gsys_cache *previous; /**< The last block.              */
    int size;                    /**< Always 0.                    */
    void **data;                 /**< Always NULL, as when free.   */
};

_Static_assert(sizeof(struct gsys_cache) == 16, "gsys_cache size must remain 16 bytes.");
_Static_assert(offsetof(struct gsys_cache_epilogue, next) == 0 && offsetof(struct gsys_cache_epilogue, previous) == 4 &&
                   offsetof(struct gsys_cache_epilogue, size) == 8 && offsetof(struct gsys_cache_epilogue, data) == 12,
               "gsys_cache_epilogue fields must line up with gsys_cache.");
_Static_assert(sizeof(struct gsys_cache_epilogue) == 16, "gsys_cache_epilogue size must match gsys_cache (16 bytes).");

/**
 * @brief Lay out the region as one free block and the epilogue.
 * @param cacheMem The region, not NULL.
 * @param usableSize Size of the region without the 16 bytes of the epilogue, at least 16.
 */
void __cdecl gsys_InitCacheBlock_588FF0(struct gsys_cache *cacheMem, int usableSize);

/**
 * @brief @ref gsys_CacheAlloc_589070 for a cache that is not disabled.
 * @param size Size of the data in bytes.
 * @param trackingPtr Address of the caller's pointer to the block, not NULL.
 * @return The data of the block, or NULL.
 */
void *__cdecl gsys_CacheFindFree_589090(int size, void **trackingPtr);

/**
 * @brief Free a block and join it with its free neighbours. @ref gsys_CacheFree_589110 calls it.
 * @param cachePtr The data of the block, or NULL, which does nothing.
 */
void __cdecl gsys_CacheRelease_589130(void *cachePtr);
