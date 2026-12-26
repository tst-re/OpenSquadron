/**
 * @file gsys_cache.c
 * @brief GSYS Cache System: first-fit allocator over one region of memory.
 *
 * The region is a list of blocks in memory order, without gaps. Every block starts with a 16-byte header
 * (@ref gsys_cache), and the epilogue, a header of size 0, ends the list. Two rules hold between the calls:
 * @c next and @c previous of neighbours point to each other, the epilogue included, and no two free blocks are
 * neighbours.
 */

#include <stddef.h>
#include <stdint.h>

#include "gsys/cache.h"
#include "internal/gsys_cache_internal.h"

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/** Size of the region without the epilogue. */
static int gsys_CacheTotalSize_6E03D4;

/** Bytes not taken by allocated blocks, less 32 (see gsys_GetCacheFreeSize_6E03D8). */
static int gsys_CacheFreeSize_6E03D8;

/** The header that ends the list. */
static struct gsys_cache_epilogue *gsys_CacheEpilogue_6E03DC;

/** First block of the list, NULL when the cache is disabled. */
static struct gsys_cache *gsys_CacheHead_6E03E0;

/* ------------------------------------------------------------------ */
/*  Setup / init.                                                     */
/* ------------------------------------------------------------------ */

char __cdecl gsys_SetupCache_588FC0(struct gsys_cache *cacheMem, int cacheSize)
{
    /* Guard: a region without room for a block and the epilogue is refused. Their headers would overlap or lie outside
     * the region. */
    if (cacheMem == NULL || cacheSize < 2 * GSYS_CACHE_HEADER_SIZE)
    {
        gsys_CacheHead_6E03E0 = NULL;
        return 0;
    }

    gsys_InitCacheBlock_588FF0(cacheMem, cacheSize - GSYS_CACHE_HEADER_SIZE);

    return 1;
}

void __cdecl gsys_InitCacheBlock_588FF0(struct gsys_cache *cacheMem, int usableSize)
{
    struct gsys_cache_epilogue *epilogue = (struct gsys_cache_epilogue *)((char *)cacheMem + usableSize);

    gsys_CacheTotalSize_6E03D4 = usableSize;
    gsys_CacheHead_6E03E0 = cacheMem;
    gsys_CacheEpilogue_6E03DC = epilogue;
    gsys_CacheFreeSize_6E03D8 = usableSize - 2 * GSYS_CACHE_HEADER_SIZE;

    cacheMem->next = (struct gsys_cache *)epilogue;
    cacheMem->previous = NULL;
    cacheMem->size = usableSize;
    cacheMem->data = NULL;

    epilogue->next = NULL;
    epilogue->previous = cacheMem;
    epilogue->size = 0;
    epilogue->data = NULL;
}

/* ------------------------------------------------------------------ */
/*  Allocation.                                                       */
/* ------------------------------------------------------------------ */

void *__cdecl gsys_CacheAlloc_589070(int size, void **trackingPtr)
{
    if (gsys_CacheHead_6E03E0 == NULL)
    {
        return NULL;
    }

    return gsys_CacheFindFree_589090(size, trackingPtr);
}

void *__cdecl gsys_CacheFindFree_589090(int size, void **trackingPtr)
{
    struct gsys_cache *block = gsys_CacheHead_6E03E0;
    unsigned int totalSize;

    /* Guard: a negative size would become a block without room for its own header. */
    if (size < 0)
    {
        return NULL;
    }

    /* Unsigned, also in the comparison below: a size close to INT_MAX is then larger than any block. */
    totalSize = (((unsigned int)size + 15) & ~0xFu) + GSYS_CACHE_HEADER_SIZE;

    while (block->data != NULL || (unsigned int)block->size < totalSize)
    {
        block = block->next;

        if (block->next == NULL)
        {
            return NULL;
        }
    }

    if ((unsigned int)block->size - totalSize < GSYS_CACHE_HEADER_SIZE)
    {
        /* Guard: a remainder too small for a header stays part of the block. Its header would overwrite the one of the
         * next block. */
        totalSize = (unsigned int)block->size;
    }
    else
    {
        struct gsys_cache *newBlock = (struct gsys_cache *)((char *)block + totalSize);

        newBlock->next = block->next;
        newBlock->previous = block;
        newBlock->size = block->size - (int)totalSize;
        newBlock->data = NULL;

        /* Guard: the block behind the remainder points back to it, so that the two are joined later. */
        block->next->previous = newBlock;
        block->next = newBlock;
    }

    block->size = (int)totalSize;
    block->data = trackingPtr;
    gsys_CacheFreeSize_6E03D8 -= (int)totalSize;

    return block + 1;
}

/* ------------------------------------------------------------------ */
/*  Release.                                                          */
/* ------------------------------------------------------------------ */

void __cdecl gsys_CacheFree_589110(void *cachePtr)
{
    if (cachePtr != NULL)
    {
        gsys_CacheRelease_589130(cachePtr);
    }
}

void __cdecl gsys_CacheRelease_589130(void *cachePtr)
{
    struct gsys_cache *block;
    struct gsys_cache *nextBlock;
    struct gsys_cache *prevBlock;

    if (cachePtr == NULL)
    {
        return;
    }

    block = (struct gsys_cache *)cachePtr - 1;
    gsys_CacheFreeSize_6E03D8 += block->size;

    /* The caller's pointer to the block becomes NULL. */
    *block->data = NULL;
    block->data = NULL;

    /* The epilogue counts as free but is never joined. */
    nextBlock = block->next;

    if (nextBlock->data == NULL && nextBlock->next != NULL)
    {
        block->size += nextBlock->size;
        block->next = nextBlock->next;
    }

    prevBlock = block->previous;

    if (prevBlock != NULL && prevBlock->data == NULL)
    {
        prevBlock->size += block->size;
        prevBlock->next = block->next;
        block = prevBlock;
    }

    /* Guard: the block behind the joined one points back to it, not to a header that is gone. */
    block->next->previous = block;
}

/* ------------------------------------------------------------------ */
/*  Introspection.                                                    */
/* ------------------------------------------------------------------ */

int gsys_GetCacheFreeSize_6E03D8(void)
{
    return gsys_CacheFreeSize_6E03D8;
}

int gsys_GetCacheTotalSize_6E03D4(void)
{
    return gsys_CacheTotalSize_6E03D4;
}
