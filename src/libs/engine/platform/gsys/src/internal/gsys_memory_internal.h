#pragma once

/**
 * @file gsys_memory_internal.h
 * @brief Private Memory Manager types -- not part of the public API.
 *
 * These structs are only used inside gsys_memory.c. Layouts and sizes
 * exactly match the original Win32 build (verified against the decompiler):
 *
 *   sizeof(gsys_block_item)      == 0x18  (24 bytes)
 *   sizeof(gsys_memory_block)    == 0x180C (6156 bytes, 256 items + tail)
 *   sizeof(gsys_alloc_header)    == 0x14  (20 bytes, 16 live + 4 user word)
 *
 * Keep them here (not in the public header) so that higher layers cannot
 * accidentally depend on internal representation.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>
#include <stdint.h>

/**
 * @brief One slot inside a @ref gsys_memory_block -- tracks a single live
 *        Win32 allocation.
 */
struct gsys_block_item {
    int      retaddr;        /**< Caller return address (debug tracking).   */
    HGLOBAL  alloc_handle;   /**< Win32 handle (GlobalAlloc).                */
    void    *locked_ptr;     /**< Locked pointer (==handle for FIXED).       */
    int      alloc_size;     /**< Requested payload size; 0 when slot free.  */
    int16_t  flags;          /**< Copy of @c gsys_memory_flags.              */
    uint16_t self_index;     /**< Slot index inside parent block.            */
    uint16_t next_free;      /**< Free-list next slot (0xFFFF = end).        */
    uint16_t prev_free;      /**< Free-list prev slot (0xFFFF = end).        */
};

/**
 * @brief A chunk of up to 256 allocation slots plus a linked-list tail.
 *
 * Block descriptors are themselves obtained from Win32 via GlobalAlloc and
 * are freed once all their slots return to the free list.
 */
struct gsys_memory_block {
    struct gsys_block_item items[256];       /**< Slot table.              */
    int16_t                 free_count;      /**< Number of free slots.    */
    uint16_t                first_free;      /**< Head of the free list.   */
    struct gsys_memory_block *next;          /**< Next block in chain.     */
    struct gsys_memory_block *prev;          /**< Previous block in chain. */
};

/**
 * @brief 16-byte prologue placed immediately before every user payload.
 *
 * @c block and @c item let gsys_free locate the parent slot from just the
 * user pointer. @c guard_pre and @c guard_post are the two leading sentinel
 * words; the trailing two sentinel words are written past the payload.
 */
struct gsys_alloc_header {
    struct gsys_memory_block *block;        /**< Parent block descriptor.  */
    struct gsys_block_item   *item;         /**< Parent slot.              */
    uint32_t                  guard_pre;    /**< @c GSYS_ALLOC_GUARD.      */
    uint32_t                  guard_post;   /**< @c GSYS_ALLOC_GUARD.      */
    int                       user_data;    /**< Start of user payload.    */
};
_Static_assert(sizeof(struct gsys_alloc_header) == 20, "gsys_alloc_header must be 20 bytes");

/* -- Sanity checks: guard against struct-layout regressions. --
 *
 * gsys_alloc_header's tail is only 16 bytes live (the user_data field is
 * a marker, not storage). Win32 GlobalAlloc pointers are 4-aligned, so we
 * only care that the first four fields sum to exactly 16 bytes. */
_Static_assert(sizeof(struct gsys_block_item)   == 0x18,
               "gsys_block_item size changed -- binary layout regression.");
_Static_assert(sizeof(struct gsys_memory_block) == 0x180C,
               "gsys_memory_block size changed -- binary layout regression.");
_Static_assert(offsetof(struct gsys_alloc_header, user_data) == 16,
               "gsys_alloc_header prologue must be exactly 16 bytes.");
