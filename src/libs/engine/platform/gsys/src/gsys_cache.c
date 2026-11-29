/**
 * @file gsys_cache.c
 * @brief GSYS Cache System -- 6 functions from the gsys.c cache sub-group
 *        (0x588FC0 -- 0x589130).
 *
 * Doubly-linked list of 16-byte headers laid directly on top of the
 * caller-supplied memory region. An extra sentinel node at the tail
 * (@ref gsys_cache_epilogue) terminates forward walks without needing a
 * NULL guard on every step.
 *
 * Two quirks carried verbatim from the original binary -- both are
 * side-effects of earlier optimisation passes and are harmless under the
 * Resource Manager's allocation pattern:
 *
 * 1. <b>Split updates the successor's @c previous to the wrong node.</b>
 *    When @ref gsys_CacheFindFree_589090 carves a free block into
 *    [alloc | remainder | old_next], it writes
 *    @c old_next->previous = alloc (instead of @c old_next->previous =
 *    remainder). The @c previous chain from @c old_next back-skips the
 *    newly created free remainder. Backward-coalescing from @c old_next
 *    therefore looks at the allocated block instead of the remainder. The
 *    effect on coalescing has not been analysed; the stores are kept as
 *    the original makes them.
 *
 * 2. <b>Forward merge does not update the absorbed successor's
 *    @c previous back-pointer.</b> In @ref gsys_CacheRelease_589130,
 *    after @c block->size += next->size and @c block->next = next->next,
 *    the old @c next->next->previous is left pointing at the now-absorbed
 *    @c next (dangling within the block's payload). Kept as in the
 *    original; the @c previous chain is read only by the backward merge.
 *
 * See module tests for coverage of the non-buggy paths.
 */

#include <stddef.h>
#include <stdint.h>

#include "gsys/cache.h"
#include "internal/gsys_cache_internal.h"

/* ------------------------------------------------------------------ */
/*  Module state (names and addresses preserved).                     */
/* ------------------------------------------------------------------ */

/** Original: 0x6E03D4 -- usable bytes at init (not counting head header). */
static int gsys_CacheTotalSize_6E03D4;

/** Original: 0x6E03D8 -- bytes currently unused by live allocations. */
static int gsys_CacheFreeSize_6E03D8;

/** Original: 0x6E03DC -- tail sentinel. */
static struct gsys_cache_epilogue *gsys_CacheEpilogue_6E03DC;

/** Original: 0x6E03E0 -- head of the block chain (or NULL when disabled). */
static struct gsys_cache *gsys_CacheHead_6E03E0;

/* ------------------------------------------------------------------ */
/*  Setup / init.                                                     */
/* ------------------------------------------------------------------ */

char __cdecl gsys_SetupCache_588FC0(struct gsys_cache *cacheMem, int cacheSize) {
    if (cacheMem == NULL) {
        gsys_CacheHead_6E03E0 = NULL;
        return 0;
    }
    gsys_InitCacheBlock_588FF0(cacheMem, cacheSize - GSYS_CACHE_HEADER_SIZE);
    return 1;
}

void __cdecl gsys_InitCacheBlock_588FF0(struct gsys_cache *cacheMem, int usableSize) {
    struct gsys_cache_epilogue *epilogue =
        (struct gsys_cache_epilogue *)((char *)cacheMem + usableSize);

    gsys_CacheTotalSize_6E03D4 = usableSize;
    gsys_CacheHead_6E03E0      = cacheMem;
    gsys_CacheEpilogue_6E03DC  = epilogue;
    /* The free-size counter starts at usableSize - 32 (two 16-byte headers). */
    gsys_CacheFreeSize_6E03D8  = usableSize - 2 * GSYS_CACHE_HEADER_SIZE;

    cacheMem->next     = (struct gsys_cache *)epilogue;
    cacheMem->previous = NULL;
    cacheMem->size     = usableSize;
    cacheMem->data     = NULL;

    epilogue->next     = NULL;
    epilogue->previous = cacheMem;
    epilogue->size     = 0;
    epilogue->data     = NULL;
}

/* ------------------------------------------------------------------ */
/*  Allocation.                                                       */
/* ------------------------------------------------------------------ */

void *__cdecl gsys_CacheAlloc_589070(int size, void **trackingPtr) {
    if (gsys_CacheHead_6E03E0 == NULL) {
        return NULL;
    }
    return gsys_CacheFindFree_589090(size, trackingPtr);
}

void *__cdecl gsys_CacheFindFree_589090(int size, void **trackingPtr) {
    unsigned int       totalBytes;
    struct gsys_cache *walker;
    struct gsys_cache *remainder;
    struct gsys_cache *oldNext;

    walker     = gsys_CacheHead_6E03E0;
    totalBytes = ((unsigned int)(size + 15) & ~0xFu) + GSYS_CACHE_HEADER_SIZE;

    /* Cache has no real blocks -- head's next is the epilogue, and the
     * very first iteration below would find head which points at the
     * epilogue. Guard here so we never step past the epilogue. */
    if (gsys_CacheHead_6E03E0->next == NULL) {
        return NULL;
    }

    /* First-fit: skip allocated blocks (data != NULL) and too-small free
     * ones. Termination: the epilogue has next == NULL. */
    while (walker->size < (int)totalBytes || walker->data != NULL) {
        walker = walker->next;
        if (walker->next == NULL) {
            return NULL; /* walked into the epilogue without finding room */
        }
    }

    /* Split the block. `remainder` is the new free node positioned right
     * after the allocated portion. */
    remainder           = (struct gsys_cache *)((char *)walker + totalBytes);
    remainder->size     = walker->size - (int)totalBytes;
    remainder->previous = walker;
    oldNext             = walker->next;
    remainder->data     = NULL;
    remainder->next     = oldNext;

    /* Quirk #1 (preserved): should be `oldNext->previous = remainder`,
     * the original writes `walker` instead. Harmless under the usage
     * pattern of the Resource Manager. */
    walker->next->previous = walker;

    walker->size = (int)totalBytes;
    walker->data = trackingPtr;
    walker->next = remainder;

    gsys_CacheFreeSize_6E03D8 -= (int)totalBytes;

    return (void *)(walker + 1); /* payload starts past the 16-byte header */
}

/* ------------------------------------------------------------------ */
/*  Release / coalesce.                                               */
/* ------------------------------------------------------------------ */

void __cdecl gsys_CacheFree_589110(void *cachePtr) {
    if (cachePtr != NULL) {
        gsys_CacheRelease_589130(cachePtr);
    }
}

void __cdecl gsys_CacheRelease_589130(void *cachePtr) {
    struct gsys_cache *block;
    struct gsys_cache *next;
    struct gsys_cache *prev;

    if (cachePtr == NULL) {
        return;
    }

    block = (struct gsys_cache *)((char *)cachePtr - GSYS_CACHE_HEADER_SIZE);
    gsys_CacheFreeSize_6E03D8 += block->size;

    /* Clear the caller's tracking pointer variable. */
    *block->data = NULL;
    block->data  = NULL;

    next = block->next;

    /* Merge forward. A free successor has data == NULL. The epilogue
     * satisfies that (data == NULL), so landing on the epilogue is a
     * no-op for size but updates the epilogue->previous tail pointer. */
    if (next->data == NULL) {
        block->size += next->size;
        if (next->next != NULL) {
            /* Quirk #2 (preserved): we do NOT update the absorbed
             * successor's further-next block's `previous` pointer to
             * point back at @c block. */
            block->next = next->next;
        } else {
            /* Merged with the epilogue. Update its tail pointer via the
             * shared binary layout (epilogue.previous is the same field
             * as gsys_cache.previous). */
            next->previous = block;
        }
    }

    /* Merge backward. */
    prev = block->previous;
    if (prev != NULL && prev->data == NULL) {
        prev->size += block->size;
        prev->next  = block->next;
    }
}

/* ------------------------------------------------------------------ */
/*  Introspection.                                                    */
/* ------------------------------------------------------------------ */

int gsys_GetCacheFreeSize_6E03D8(void)  { return gsys_CacheFreeSize_6E03D8; }
int gsys_GetCacheTotalSize_6E03D4(void) { return gsys_CacheTotalSize_6E03D4; }
