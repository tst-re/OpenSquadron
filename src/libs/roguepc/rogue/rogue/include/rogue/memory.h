#pragma once

/**
 * @file memory.h
 * @brief Rogue Memory module -- alternative @c MEMORY=rogue allocator.
 *
 * A thin wrapper over the CRT @c malloc / @c free with a 4-byte size
 * header in front of every allocation and a single live-byte counter
 * (@c rogueMemory_TotalUsage_658824) that all alloc / free / realloc paths
 * keep in sync. Three LecShare services are registered:
 *
 *   - @c LECMODULE=rogue_memory  -- module lifecycle vtable
 *   - @c MEMORY=rogue            -- allocator vtable (3 slots)
 *   - @c MEMORY=rogue_debug      -- pointer-identical to MEMORY=rogue
 *
 * Despite the @c "rogue_debug" name, no extra debug instrumentation is
 * registered. Both @c MEMORY services dispatch to the same three
 * functions; the second registration exists so a module list that asks
 * for @c MEMORY=rogue_debug receives an allocator instead of failing.
 *
 * Selection vs the INSANE variants happens via the LecShare module
 * list (see @c lec_ModuleInitTable_60D450) -- only one MEMORY variant
 * is active at a time.
 *
 * Differences vs @c MEMORY=insane_debug:
 *   - vtable shape: 3 slots (Alloc / Free / Realloc) without
 *     file/line tracking arguments. Distinct from INSANE's
 *     @c memory_buffers_vtable.
 *   - storage: @c malloc / @c free, NOT @c HeapAlloc / @c HeapFree
 *     (the previous Memory.md doc was wrong on this).
 *   - tracking: a single global byte counter, no per-allocation
 *     entry, no leak report, no guard sentinel.
 *
 * Faithful-port quirks preserved verbatim (see source for detail):
 *   - @c rogueMemory_Realloc_4EA135 dereferences NULL when @c ptr is
 *     NULL (no early-return guard).
 *   - @c rogueMemory_Realloc_4EA135 uses @c malloc + @c memcpy +
 *     @c free instead of @c realloc.
 *   - @c AllocVtable and @c DebugVtable are pointer-identical (two
 *     distinct @c .data slots, same three function pointers).
 *   - MSVC 6 literal pool: each service name appears at two distinct
 *     @c .rdata addresses (Register vs Unregister callers).
 *
 * Namespace prefix: rogueMemory_
 * Original source file: rogueMemory.c (in @c crazyBastard / videoRogue).
 */

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Service vtable                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Three-slot allocator vtable exposed via @c MEMORY=rogue
 *        and @c MEMORY=rogue_debug. 12 bytes on Win32.
 *
 * No file/line tracking arguments -- distinguishing this struct from
 * INSANE's @c memory_buffers_vtable (also 12 bytes but with extra
 * file/line params).
 *
 * Original: rogueMemory_vtable (typelib index 274).
 */
struct rogueMemory_vtable {
    void *(__cdecl *Alloc_4EA0B7)  (int size);
    void  (__cdecl *Free_4EA0FC)   (void *ptr);
    void *(__cdecl *Realloc_4EA135)(void *ptr, int newSize);
};

/* ------------------------------------------------------------------ */
/*  Global vtables (declared extern; defined in rogueMemory.c)         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under
 *        @c LECMODULE=rogue_memory.
 *
 * @c Startup and @c Cleanup slots are NULL -- the module has no
 * external state to activate.
 *
 * Original: rogueMemory_ModuleVtable (rogueMemory.c @ 0x60B370)
 */
extern struct lec_module_vtable rogueMemory_ModuleVtable_60B370;

/**
 * @brief Allocator vtable registered under @c MEMORY=rogue.
 *
 * Original: rogueMemory_AllocVtable (rogueMemory.c @ 0x60B380)
 */
extern struct rogueMemory_vtable rogueMemory_AllocVtable_60B380;

/**
 * @brief Allocator vtable registered under @c MEMORY=rogue_debug.
 *        Pointer-identical to @ref rogueMemory_AllocVtable_60B380.
 *
 * Original: rogueMemory_DebugVtable (rogueMemory.c @ 0x60B390)
 */
extern struct rogueMemory_vtable rogueMemory_DebugVtable_60B390;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare Init callback -- registers the three memory services and zeroes the live-byte
 *        counter.
 * @param share LecShare API singleton.
 * @param param Opaque module parameter (cached, never interpreted).
 * @return Always 0.
 *
 * Original: rogueMemory.c
 */
int __cdecl rogueMemory_InitMemoryModule_4EA020(struct lec_share *share, void *param);

/**
 * @brief LecShare Shutdown slot -- unregisters all three services.
 */
int rogueMemory_Shutdown_4EA080(void);

/**
 * @brief Allocator -- @c malloc(size + 4) with a 4-byte size header.
 * @param size Requested byte count.
 * @return User-data pointer, or NULL on @c malloc failure.
 * @details Returns the user-data pointer (4 bytes past the raw block start). Increments @c
 *          rogueMemory_TotalUsage_658824 by @c size + 4.
 */
void *__cdecl rogueMemory_Alloc_4EA0B7(int size);

/**
 * @brief Free -- reads the 4-byte header, decrements counter, frees.
 * @param ptr User-data pointer returned by @ref rogueMemory_Alloc_4EA0B7. Caller must not pass NULL (no
 *       guard, would crash).
 *
 * Original: rogueMemory.c
 */
void __cdecl rogueMemory_Free_4EA0FC(void *ptr);

/**
 * @brief Realloc -- @c malloc new + @c memcpy(min(old,new)) + @c free old.
 * @param ptr User-data pointer (must NOT be NULL).
 * @param newSize New byte count.
 * @return New user-data pointer, or NULL on @c malloc failure.
 */
void *__cdecl rogueMemory_Realloc_4EA135(void *ptr, int newSize);

/* ------------------------------------------------------------------ */
/*  Usage log + aligned copy                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Logs the free GSYS memory and the memory service's total usage under a running counter.
 * @param label Context text shown in both lines.
 * @details Increments the log counter and writes two lines to the application log: "<n>. *** (<label>)
 *          Free GSYS Memory = <bytes>" and "<n>. *** (<label>) Total INSANE(ANSI) Usage = <bytes>". The
 *          usage value is @c rogueMemory_TotalUsage_658824, the byte total kept by @ref
 *          rogueMemory_Alloc_4EA0B7 / Free / Realloc.
 *
 * Original: rogueMemory.c
 */
void __cdecl rogueMemory_LogMemoryUsage_4EA1E6(const char *label);

/**
 * @brief Forward memory copy that aligns the destination step by step and moves the bulk 8 bytes at a
 *        time through the x87 stack.
 * @param dst Destination buffer.
 * @param src Source buffer.
 * @param size Number of bytes to copy.
 * @details Fidelity note: each bulk 8-byte block passes through the FPU as a double, so a block that is
 *          a signaling NaN (exponent all ones, top mantissa bit clear, mantissa non-zero) is written
 *          back with that bit set (bit 3 of the byte at offset 6 of the block). Head and tail bytes are
 *          never affected.
 */
void __cdecl rogueMemory_Copy_4EA239(void *dst, const void *src, int size);

#ifdef __cplusplus
}
#endif
