#pragma once

/**
 * @file memory.h
 * @brief GSYS Memory Manager -- custom heap over the Win32 Global* APIs.
 *
 * The Scoundrel engine runs its own allocator on top of GlobalAlloc/GlobalFree
 * so it can split allocations into two independent chains:
 *   - a @b persistent chain for data that lives for the whole session,
 *   - a @b secondary  chain that can be bulk-freed between levels or screens
 *     (see @ref gsys_FreeSecondaryBlocks_5846C0).
 *
 * Each chain is a linked list of @c gsys_memory_block descriptors. Every
 * block has 256 @c gsys_block_item slots (one slot = one live allocation).
 * User data is sandwiched between guard sentinels (@c 0xCDCDCDCD) so that
 * @ref gsys_free_584960 can detect double-frees and buffer overruns before
 * returning the allocation to Win32.
 *
 * Namespace prefix: gsys_
 * Original source file: gsys.c (memory manager sub-group)
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Named flags and constants (replace bare magic numbers).           */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocation flags for @ref gsys_Malloc_5846F0.
 *
 * The original code packs Win32 GMEM_* values plus GSYS-specific bits in
 * the low byte of the @c flags argument. Bits 0-1 select the underlying
 * Win32 allocation kind (at least one MUST be set; gsys_Malloc force-sets
 * GSYS_MEM_FIXED when both are clear). Bit 4 requests a debug fill. Bits
 * 5 and 7 pin the allocation to the @em persistent chain (observed callers
 * use only bit 7: renderer buffers and the gsys resource and thread setup).
 */
enum gsys_memory_flags {
    GSYS_MEM_FIXED       = 0x01,  /**< GMEM_FIXED -- no GlobalLock required. */
    GSYS_MEM_MOVEABLE    = 0x02,  /**< GMEM_MOVEABLE -- GlobalLock/Unlock used. */
    GSYS_MEM_FILL_FF     = 0x10,  /**< Fill user data with 0xFF after allocation. */
    GSYS_MEM_PERSISTENT1 = 0x20,  /**< Persistent chain on allocation; the free path ignores this bit. */
    GSYS_MEM_PERSISTENT2 = 0x80,  /**< Persistent chain on allocation and on free. */
    /** Mask of both persistent bits -- either one routes to chain 1. */
    GSYS_MEM_PERSISTENT_MASK = GSYS_MEM_PERSISTENT1 | GSYS_MEM_PERSISTENT2
};

/**
 * @brief Guard sentinel written before and after every live allocation.
 *
 * The original binary fills 16 bytes of guard data (two 4-byte dwords before
 * user data, two after) with this value. @ref gsys_free_584960 validates
 * all four dwords before releasing the slot.
 */
#define GSYS_ALLOC_GUARD  0xCDCDCDCDu

/** Debug fill byte applied to freed user data when debug-fill is enabled. */
#define GSYS_MEM_FILL_BYTE  0xCDu

/** Number of @c gsys_block_item slots in one @c gsys_memory_block. */
#define GSYS_BLOCK_ITEMS_PER_CHUNK  256

/* ------------------------------------------------------------------ */
/*  Public Memory Manager API.                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the Memory Manager.
 * @param heapBudget Maximum number of bytes the manager will hand out before @ref gsys_Malloc_5846F0
 *       starts returning NULL. The value is bookkeeping only -- Win32 still owns the real heap.
 * @return Always 1.
 * @details Sets the initial heap budget, clears both block-chain heads, and creates the manager's
 *          critical section. Must be the first GSYS call during boot (all other GSYS subsystems
 *          allocate through it).
 */
char __stdcall gsys_InitializeMemoryManager_5845B0(int heapBudget);

/**
 * @brief Shut down the Memory Manager.
 * @details Frees every live allocation (both chains), clears the initialised flag, and deletes the
 *          critical section. Safe to call exactly once after init.
 */
void __stdcall gsys_ShutdownMemoryManager_5845F0(void);

/**
 * @brief Release every allocation in the @em secondary chain.
 * @details Used between levels or screens to reclaim transient memory without touching the persistent
 *          chain. Returns 1 unconditionally.
 */
char gsys_FreeSecondaryBlocks_5846C0(void);

/**
 * @brief Allocate @p size bytes from the GSYS heap.
 * @param size Requested payload size in bytes.
 * @param flags Bitwise OR of @ref gsys_memory_flags values.
 * @return Pointer to user data (past the alloc header) or NULL.
 * @details Routing rules: - If @p size is 0 -> returns NULL. - If @p size exceeds current free budget
 *          -> returns NULL. - If neither @c GSYS_MEM_FIXED nor @c GSYS_MEM_MOVEABLE is set, @c
 *          GSYS_MEM_FIXED is forced on. - If any bit in @c GSYS_MEM_PERSISTENT_MASK is set ->
 *          persistent chain, otherwise -> secondary chain. - If @c GSYS_MEM_FILL_FF is set, user data
 *          is memset to 0xFF.
 *
 * Original: gsys.c
 */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);

/**
 * @brief Release memory previously returned by @ref gsys_Malloc_5846F0.
 * @param ptr User-data pointer returned by gsys_Malloc, or NULL.
 * @details Validates both guard sentinels (prologue and epilogue). When either guard is damaged the
 *          function logs via @ref gsys_log_588F60 and skips the free (leaking the slot is safer than
 *          risking heap corruption).
 *
 * Original: gsys.c
 */
void __stdcall gsys_free_584960(void *ptr);

/**
 * @brief Current remaining heap budget in bytes.
 * @return Number of bytes still available to @ref gsys_Malloc_5846F0.
 */
int gsys_GetCurrentFreeMemory_584B00(void);

/**
 * @brief Whether @ref gsys_InitializeMemoryManager_5845B0 has been called.
 * @return 1 if the manager is live, 0 otherwise.
 */
uint8_t gsys_GetMemoryManagerInitialized_584B10(void);

#ifdef __cplusplus
}
#endif
