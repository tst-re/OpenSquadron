/**
 * @file gsys_memory.c
 * @brief GSYS Memory Manager -- full port of 12 functions from gsys.c.
 *
 * Original source file: gsys.c (memory manager sub-group, 0x584570-0x584B10).
 *
 * Layout of one allocation, produced by @ref gsys_Alloc_584790:
 * @verbatim
 *   +-- Win32 GlobalAlloc base
 *   v
 *   [ gsys_memory_block *block ]  <-- prologue, 16 bytes
 *   [ gsys_block_item    *item ]
 *   [ guard_pre   0xCDCDCDCD   ]
 *   [ guard_post  0xCDCDCDCD   ]
 *   [ user payload, `size` bytes ]  <-- pointer returned to caller
 *   [ padding up to 16-byte alignment ]
 *   [ guard_post2 0xCDCDCDCD ]  <-- trailing 8-byte guard region
 *   [ guard_post3 0xCDCDCDCD ]
 * @endverbatim
 *
 * Win32 GMEM flags used (direct constants preserved from the original):
 *   - 0x30  = GMEM_NOCOMPACT | GMEM_NODISCARD  -- for FIXED allocations
 *   - 0x02  = GMEM_MOVEABLE                    -- for MOVEABLE allocations
 *   - 0x70  = GMEM_NOCOMPACT | GMEM_NODISCARD | GMEM_ZEROINIT
 *                                              -- for block descriptors
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <intrin.h>     /* _ReturnAddress */
#include <stddef.h>
#include <string.h>

#include "gsys/memory.h"
#include "gsys/log.h"
#include "internal/gsys_memory_internal.h"

/* ------------------------------------------------------------------ */
/*  Module state (names and addresses preserved from the original).   */
/* ------------------------------------------------------------------ */

/** Head of the persistent block chain (flags 0x80 / 0x20); survives
 *  gsys_FreeSecondaryBlocks_5846C0. Original: 0x6DE598. */
static struct gsys_memory_block *gsys_PersistentBlocks_6DE598;

/** Head of the secondary block chain (default allocations); freed by
 *  gsys_FreeSecondaryBlocks_5846C0. Original: 0x6DE5A0. */
static struct gsys_memory_block *gsys_SecondaryBlocks_6DE5A0;

/** Original: 0x6DE590 -- cumulative free-bytes counter (never resets to budget). */
static int gsys_TotalFreeMemory_6DE590;

/** Original: 0x6DE594 -- current remaining heap budget. */
static int gsys_CurrentFreeMemory_6DE594;

/** Original: 0x6DE59C -- initial budget as passed to the initializer. */
static int gsys_InitialHeapSize_6DE59C;

/** Original: 0x6DE5A4 -- non-zero once the manager is ready. */
static uint8_t gsys_MemoryManagerInitialized_6DE5A4;

/** Original: 0x6DE5A8 -- if non-zero, free overwrites payload with 0xCD. */
static char gsys_DebugFillOnFree_6DE5A8;

/** Original: 0x6DE578 -- protects both chains. */
static CRITICAL_SECTION gsys_CriticalSection_6DE578;

/* ------------------------------------------------------------------ */
/*  Private helpers (forward declarations).                           */
/* ------------------------------------------------------------------ */

static void __cdecl gsys_FreeBlockChain_584640(struct gsys_memory_block **blockChain);
static void *__cdecl gsys_Alloc_584790(
    struct gsys_memory_block **blockChain, int size, int flags, int retaddr);
static struct gsys_memory_block *__stdcall gsys_AllocBlockDescriptor_584910(void);
static void __cdecl gsys_FreeAllocation_5849E0(struct gsys_alloc_header *header);

/**
 * @brief Round @p size up to a 16-byte boundary and add the 8-byte trailer.
 *
 * Matches the original `((size + 15) & 0xFFFFFFF0) + 24` arithmetic. Used
 * for the Win32 allocation size: 16 byte prologue + aligned payload + 8
 * byte trailing guard.
 */
static inline size_t gsys_padded_alloc_size(size_t size) {
    return ((size + 15u) & ~(size_t)0xFu) + 24u;
}

/* ------------------------------------------------------------------ */
/*  Public API.                                                       */
/* ------------------------------------------------------------------ */

char __stdcall gsys_InitializeMemoryManager_5845B0(int heapBudget) {
    gsys_TotalFreeMemory_6DE590   = heapBudget;
    gsys_CurrentFreeMemory_6DE594 = heapBudget;
    gsys_InitialHeapSize_6DE59C   = heapBudget;
    gsys_SecondaryBlocks_6DE5A0      = NULL;
    gsys_PersistentBlocks_6DE598      = NULL;
    InitializeCriticalSection(&gsys_CriticalSection_6DE578);
    gsys_MemoryManagerInitialized_6DE5A4 = 1;
    return 1;
}

void __stdcall gsys_ShutdownMemoryManager_5845F0(void) {
    EnterCriticalSection(&gsys_CriticalSection_6DE578);
    gsys_FreeBlockChain_584640(&gsys_SecondaryBlocks_6DE5A0);
    gsys_FreeBlockChain_584640(&gsys_PersistentBlocks_6DE598);
    gsys_MemoryManagerInitialized_6DE5A4 = 0;
    LeaveCriticalSection(&gsys_CriticalSection_6DE578);
    DeleteCriticalSection(&gsys_CriticalSection_6DE578);
}

char gsys_FreeSecondaryBlocks_5846C0(void) {
    EnterCriticalSection(&gsys_CriticalSection_6DE578);
    gsys_FreeBlockChain_584640(&gsys_SecondaryBlocks_6DE5A0);
    LeaveCriticalSection(&gsys_CriticalSection_6DE578);
    return 1;
}

void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags) {
    struct gsys_memory_block **targetChain;
    void                      *user;
    int resolvedFlags;
    int retaddr;

    if (size == 0) {
        return NULL;
    }
    if (size > (unsigned int)gsys_CurrentFreeMemory_6DE594) {
        return NULL;
    }

    EnterCriticalSection(&gsys_CriticalSection_6DE578);

    /* Force GSYS_MEM_FIXED on when neither memory-kind bit is supplied. */
    resolvedFlags = flags;
    if ((flags & (GSYS_MEM_FIXED | GSYS_MEM_MOVEABLE)) == 0) {
        resolvedFlags = flags | GSYS_MEM_FIXED;
    }

    /* Pick the persistent chain if either PERSISTENT* bit is set,
     * otherwise the secondary chain. */
    targetChain = (resolvedFlags & GSYS_MEM_PERSISTENT_MASK) != 0
                      ? &gsys_PersistentBlocks_6DE598
                      : &gsys_SecondaryBlocks_6DE5A0;

    retaddr = (int)(intptr_t)_ReturnAddress();
    user = gsys_Alloc_584790(targetChain, (int)size, resolvedFlags, retaddr);

    /* The original memsets without checking for NULL (it would crash on a
     * failed allocation); the NULL test below is a deliberate guard. */
    if ((resolvedFlags & GSYS_MEM_FILL_FF) != 0 && user != NULL) {
        memset(user, 0xFF, size);
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DE578);
    return user;
}

void __stdcall gsys_free_584960(void *ptr) {
    struct gsys_alloc_header *header;
    uint32_t *trailing;
    size_t alignedSize;

    if (ptr == NULL) {
        return;
    }

    header = (struct gsys_alloc_header *)((char *)ptr - 16);

    /* Leading guard: both guard_pre and guard_post must hold GSYS_ALLOC_GUARD. */
    if (header->guard_pre != GSYS_ALLOC_GUARD || header->guard_post != GSYS_ALLOC_GUARD) {
        gsys_log_588F60(
            "gsys_free(): Memory prologue has been damaged at address 0x%08x!\n",
            ptr);
        return;
    }

    /* Trailing guard region starts at payload + aligned_size. */
    alignedSize = ((size_t)header->item->alloc_size + 15u) & ~(size_t)0xFu;
    trailing = (uint32_t *)((char *)ptr + alignedSize);

    if (trailing[0] != GSYS_ALLOC_GUARD || trailing[1] != GSYS_ALLOC_GUARD) {
        gsys_log_588F60(
            "gsys_free(): Memory epilogue has been damaged at address 0x%08x!\n",
            ptr);
        return;
    }

    EnterCriticalSection(&gsys_CriticalSection_6DE578);
    gsys_FreeAllocation_5849E0(header);
    LeaveCriticalSection(&gsys_CriticalSection_6DE578);
}

int gsys_GetCurrentFreeMemory_584B00(void) {
    return gsys_CurrentFreeMemory_6DE594;
}

uint8_t gsys_GetMemoryManagerInitialized_584B10(void) {
    return gsys_MemoryManagerInitialized_6DE5A4;
}

/* ------------------------------------------------------------------ */
/*  Private helpers (implementation).                                 */
/* ------------------------------------------------------------------ */

/** @brief Walks a block chain and frees every live allocation, then frees each block descriptor.
 *  Original: gsys.c */
static void __cdecl gsys_FreeBlockChain_584640(struct gsys_memory_block **blockChain) {
    struct gsys_memory_block *block = *blockChain;

    while (block != NULL) {
        struct gsys_memory_block *next = block->next;
        int i;

        for (i = 0; i < GSYS_BLOCK_ITEMS_PER_CHUNK; ++i) {
            struct gsys_block_item *item = &block->items[i];

            if (item->alloc_size != 0) {
                gsys_CurrentFreeMemory_6DE594 += item->alloc_size;
                gsys_TotalFreeMemory_6DE590   += item->alloc_size;
                if ((item->flags & GSYS_MEM_FIXED) == 0) {
                    /* MOVEABLE: unlock before freeing the handle. */
                    GlobalUnlock(item->alloc_handle);
                }
                GlobalFree(item->alloc_handle);
            }
        }

        GlobalFree(block);
        block = next;
    }

    *blockChain = NULL;
}

/** @brief Core allocator.
 *  Original: gsys.c */
static void *__cdecl gsys_Alloc_584790(
    struct gsys_memory_block **blockChain,
    int size,
    int flags,
    int retaddr) {

    struct gsys_memory_block *block;
    struct gsys_block_item   *item;
    char  *winHandle;
    char  *payloadBase;
    size_t paddedSize;
    uint16_t nextFree;
    uint16_t prevFree;

    paddedSize = gsys_padded_alloc_size((size_t)size);

    /* Walk the chain for a block with at least one free slot. */
    block = *blockChain;
    while (block != NULL && block->free_count == 0) {
        block = block->next;
    }

    /* None found -- allocate a fresh block descriptor and push it on front. */
    if (block == NULL) {
        block = gsys_AllocBlockDescriptor_584910();
        if (block == NULL) {
            return NULL;
        }
        block->next = *blockChain;
        if (*blockChain != NULL) {
            (*blockChain)->prev = block;
        }
        *blockChain = block;
    }

    /* Ask Win32 for the memory. FIXED -> direct pointer; MOVEABLE -> handle+lock. */
    if ((flags & GSYS_MEM_FIXED) != 0) {
        winHandle   = (char *)GlobalAlloc(0x30u, paddedSize);
        payloadBase = winHandle;
    } else {
        winHandle = (char *)GlobalAlloc(0x02u, paddedSize);
        if (winHandle != NULL) {
            payloadBase = (char *)GlobalLock(winHandle);
        } else {
            payloadBase = NULL;
        }
    }
    if (winHandle == NULL) {
        return NULL;
    }

    /* Unlink the first free slot from the block's free list. */
    item = &block->items[block->first_free];
    prevFree = item->prev_free;
    nextFree = item->next_free;
    if (prevFree != 0xFFFFu) {
        block->items[prevFree].next_free = nextFree;
    }
    if (nextFree != 0xFFFFu) {
        block->items[nextFree].prev_free = prevFree;
    }
    block->first_free = nextFree;
    item->prev_free = 0xFFFFu;
    item->next_free = 0xFFFFu;
    --block->free_count;

    /* Populate the slot. */
    item->retaddr      = retaddr;
    item->alloc_handle = winHandle;
    item->flags        = (int16_t)flags;
    item->alloc_size   = size;
    item->locked_ptr   = payloadBase;

    /* Write the 16-byte prologue. */
    {
        struct gsys_alloc_header *header = (struct gsys_alloc_header *)payloadBase;
        header->block      = block;
        header->item       = item;
        header->guard_pre  = GSYS_ALLOC_GUARD;
        header->guard_post = GSYS_ALLOC_GUARD;
    }

    /* Fill everything after user data (the aligned tail + 8-byte trailing
     * guard region) with 0xCD. This both installs the trailing guard and
     * pre-fills any alignment padding. */
    memset(payloadBase + 16 + size,
           GSYS_MEM_FILL_BYTE,
           paddedSize - (size_t)size - 16u);

    gsys_TotalFreeMemory_6DE590   -= size;
    gsys_CurrentFreeMemory_6DE594 -= size;

    /* User-facing pointer skips the 16-byte prologue. */
    return payloadBase + 16;
}

/** @brief Allocate a 6156-byte block descriptor (256 slots) chained into a doubly-linked free list.
 *  Original: gsys.c */
static struct gsys_memory_block *__stdcall gsys_AllocBlockDescriptor_584910(void) {
    struct gsys_memory_block *block;
    int i;

    block = (struct gsys_memory_block *)GlobalAlloc(0x70u, sizeof(*block));
    if (block == NULL) {
        return NULL;
    }

    /* Every slot gets its own index + links to neighbours. */
    for (i = 0; i < GSYS_BLOCK_ITEMS_PER_CHUNK; ++i) {
        block->items[i].self_index = (uint16_t)i;
        block->items[i].next_free  = (uint16_t)(i + 1);
        block->items[i].prev_free  = (uint16_t)(i - 1);
    }
    block->items[0].prev_free = 0xFFFFu;
    block->items[GSYS_BLOCK_ITEMS_PER_CHUNK - 1].next_free = 0xFFFFu;

    block->free_count = (int16_t)GSYS_BLOCK_ITEMS_PER_CHUNK;
    block->first_free = 0;
    /* next/prev remain NULL from GlobalAlloc's GMEM_ZEROINIT (0x70 & 0x40). */
    return block;
}

/** @brief Tears down a single allocation: optional debug-fill, Win32 free, return the slot to the
 *  block's free list, and (when the block empties) unlink and free the block descriptor itself.
 *  Original: gsys.c */
static void __cdecl gsys_FreeAllocation_5849E0(struct gsys_alloc_header *header) {
    struct gsys_block_item    *item  = header->item;
    struct gsys_memory_block  *block = header->block;
    struct gsys_memory_block **chain;
    uint16_t oldFirstFree;

    /* Chain selection mirrors the original SLOBYTE test: we free to the
     * persistent chain only when the high bit of flags (0x80) is set; the
     * 0x20 bit is not re-checked here. This matches the original binary. */
    chain = ((item->flags & (int16_t)GSYS_MEM_PERSISTENT2) != 0)
                ? &gsys_PersistentBlocks_6DE598
                : &gsys_SecondaryBlocks_6DE5A0;

    if (gsys_DebugFillOnFree_6DE5A8) {
        size_t aligned = ((size_t)item->alloc_size + 15u) & ~(size_t)0xFu;
        memset((char *)item->locked_ptr + 16, GSYS_MEM_FILL_BYTE, aligned);
    }

    /* The original unlocks only when the whole flags word is 0, which
     * gsys_Malloc never produces (it forces bit 0 or bit 1), so a moveable
     * block is passed to GlobalFree still locked. GlobalFree releases it
     * regardless. gsys_FreeBlockChain_584640 tests bit 0 instead. */
    if (item->flags == 0) {
        GlobalUnlock(item->alloc_handle);
    }
    GlobalFree(item->alloc_handle);

    gsys_CurrentFreeMemory_6DE594 += item->alloc_size;
    gsys_TotalFreeMemory_6DE590   += item->alloc_size;

    /* Push the slot to the head of the block's free list. */
    oldFirstFree = block->first_free;
    if (oldFirstFree != 0xFFFFu) {
        block->items[oldFirstFree].prev_free = item->self_index;
        block->items[item->self_index].next_free = oldFirstFree;
    }
    block->first_free = item->self_index;
    item->alloc_size  = 0;

    /* Did the block just become completely free? If so, unlink + free. */
    if (++block->free_count == GSYS_BLOCK_ITEMS_PER_CHUNK) {
        if (block->prev != NULL) {
            block->prev->next = block->next;
        }
        if (block->next != NULL) {
            block->next->prev = block->prev;
        }
        if (*chain == block) {
            *chain = block->next;
        }
        GlobalFree(block);
    }
}
