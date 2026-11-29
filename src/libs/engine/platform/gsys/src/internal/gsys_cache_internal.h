#pragma once

/**
 * @file gsys_cache_internal.h
 * @brief Private Cache System layouts -- not part of the public API.
 *
 * Both @c gsys_cache and @c gsys_cache_epilogue are 16 bytes with a shared
 * physical layout so that the linked-list walk can step over the epilogue
 * using plain @c gsys_cache* pointers:
 *
 * @verbatim
 *   offset 0  gsys_cache.next       <->  gsys_cache_epilogue.next (always NULL)
 *   offset 4  gsys_cache.previous   <->  gsys_cache_epilogue.previous
 *   offset 8  gsys_cache.size       <->  gsys_cache_epilogue.size (always 0)
 *   offset 12 gsys_cache.data       <->  gsys_cache_epilogue.data (always NULL)
 * @endverbatim
 *
 * An epilogue pretends to be a free block (data == NULL) whose size is 0,
 * so that merge-forward in @c gsys_CacheRelease harmlessly walks into it.
 * The @c cache / @c previous overlap lets the merge update the epilogue's
 * @em cache field (which tracks the tail) via a plain @c gsys_cache*.
 */

#include <stddef.h>
#include <stdint.h>

/** Size of the in-band allocation header. Also the minimum alignment. */
#define GSYS_CACHE_HEADER_SIZE 16

/**
 * @brief Doubly-linked-list node for one region of the cache.
 *
 * @c data == NULL means "block is free". When allocated, @c data holds the
 * address of a caller-owned pointer variable (the @em tracking pointer);
 * when the block is released, the cache writes NULL to @c *data.
 */
struct gsys_cache {
    struct gsys_cache *next;     /**< Next block in memory order (never NULL -- points at epilogue for tail). */
    struct gsys_cache *previous; /**< Previous block in memory order, NULL for head.                         */
    int                size;     /**< Block size in bytes, including the 16-byte header.                      */
    void             **data;     /**< NULL = free. Non-NULL = address of caller's tracking pointer variable.  */
};

/**
 * @brief Sentinel placed immediately after the managed cache area.
 *
 * Has the same fields as @ref gsys_cache so the walker can treat it as
 * one: @c next is NULL and ends every walk, @c data is NULL (free) and
 * @c size is 0. Its @c previous field is set to the head at init and is
 * rewritten when a block is merged into the epilogue.
 */
struct gsys_cache_epilogue {
    struct gsys_cache  *next;     /**< Always NULL -- ends every forward walk.                    */
    struct gsys_cache  *previous; /**< Head at init; set to the merged block on a forward merge.  */
    int                 size;     /**< Always 0.                                                  */
    void              **data;     /**< Always NULL (reads as a free block).                       */
};

_Static_assert(sizeof(struct gsys_cache) == 16,
               "gsys_cache size must remain 16 bytes.");
_Static_assert(offsetof(struct gsys_cache_epilogue, next) == 0 &&
               offsetof(struct gsys_cache_epilogue, previous) == 4 &&
               offsetof(struct gsys_cache_epilogue, size) == 8 &&
               offsetof(struct gsys_cache_epilogue, data) == 12,
               "gsys_cache_epilogue fields must line up with gsys_cache.");
_Static_assert(sizeof(struct gsys_cache_epilogue) == 16,
               "gsys_cache_epilogue size must match gsys_cache (16 bytes).");
