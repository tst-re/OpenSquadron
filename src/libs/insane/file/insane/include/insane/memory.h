#pragma once

/**
 * @file memory.h
 * @brief INSANE Memory module -- debug allocator with leak / overflow /
 *        double-free tracking, plus the plain CRT-backed allocator used
 *        by production builds.
 *
 * The module registers three LecShare services:
 *   - @c LECMODULE=insane_memory       -- lifecycle vtable
 *   - @c MEMORY=insane                 -- plain allocator (malloc / free
 *                                         / realloc directly from the CRT)
 *   - @c MEMORY=insane_debug           -- tracking allocator (DebugAlloc /
 *                                         DebugFree / DebugRealloc) that
 *                                         wraps a 4-byte size header plus
 *                                         a trailing "self-pointer" guard
 *                                         around each allocation and
 *                                         records a file/line entry in a
 *                                         bi-sentinel linked list.
 *
 * Leaks (and double-free / overflow) are reported at module shutdown via
 * plain @c printf -- stdout is captured into the game log in the original
 * binary.
 *
 * Namespace prefix: insane_
 * Original source file: MEMORY.C (inside the insane library)
 */

#include <stddef.h>

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Service vtables                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Four-slot plain-allocator vtable exposed via @c MEMORY=insane.
 *
 * The three live slots forward directly to the CRT; the fourth slot is
 * reserved (NULL) in the original binary.
 */
struct memory_vtable {
    void *(__cdecl *Alloc)(size_t size);
    void  (__cdecl *Free)(void *ptr);
    void *(__cdecl *Realloc)(void *ptr, size_t size);
    void  *reserved;
};
_Static_assert(sizeof(struct memory_vtable) == 16, "memory_vtable must be 16 bytes");

/**
 * @brief Three-slot tracking-allocator vtable exposed via
 *        @c MEMORY=insane_debug.
 *
 * Every call takes extra @c file / @c line metadata that is logged at
 * allocation / free / realloc time. The tracking list is scanned at
 * module shutdown; unfreed entries produce a leak report.
 */
struct memory_buffers_vtable {
    void *(__cdecl *Alloc_55032D)(int size, const char *file, int line);
    void  (__cdecl *Free_550477)(void *userPtr, const char *file, int line);
    void *(__cdecl *Realloc_5505F7)(void *userPtr, int size, const char *file, int line);
};
_Static_assert(sizeof(struct memory_buffers_vtable) == 12, "memory_buffers_vtable must be 12 bytes");

/* ------------------------------------------------------------------ */
/*  Global vtables (declared extern; defined in insane_memory.c)       */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under
 *        @c LECMODULE=insane_memory.
 *
 * @c Startup and @c Cleanup slots are NULL in the original -- the
 * memory module has no external state to activate.
 *
 * Original: memory_ModuleVtable (insane.c @ 0x639038)
 */
extern struct lec_module_vtable memory_ModuleVtable_639038;

/**
 * @brief Plain allocator vtable registered under @c MEMORY=insane.
 *
 * Original: memory_AllocVtable (insane.c @ 0x639048)
 */
extern struct memory_vtable memory_AllocVtable_639048;

/**
 * @brief Tracking allocator vtable registered under @c MEMORY=insane_debug.
 *
 * Original: memory_DebugVtable (insane.c @ 0x639058)
 */
extern struct memory_buffers_vtable memory_DebugVtable_639058;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare Init callback -- registers the three memory services and primes the track-list
 *        sentinels.
 * @param share LecShare API singleton.
 * @param param Opaque module parameter (cached, never interpreted).
 * @return Always 0.
 */
int __cdecl memory_InitMemoryModule_5501C0(struct lec_share *share, void *param);

/**
 * @brief LecShare Shutdown slot -- unregisters the three services and prints the allocation report.
 * @details Unregisters first, then, if the track list is not empty, prints the peak usage and drains
 *          the list: one line per entry EVER tracked (entries are never removed while the module runs,
 *          so freed blocks are listed too) with status @c "Unfreed" (> 0), @c "Freed" (0) or @c "Freed
 *          Twice" (< 0), newest first. Only the 28-byte entries are freed, never leaked user blocks.
 */
void memory_Shutdown_55022D(void);

/**
 * @brief Debug allocator -- @c malloc of size + 8 (4-byte size header, 4-byte tail guard) + tracking.
 * @param size Requested byte count.
 * @param file Source file name -- kept by reference, not copied.
 * @param line Source line number.
 * @return User-data pointer, or NULL on @c malloc failure.
 * @details Returns the user-data pointer, which is 4 bytes past the raw block's start. The raw block
 *          layout is: raw[0..3] uint32 size (the header DebugAlloc stores) raw[4..4+size-1] user data
 *          raw[4+size..] uint32 guard (== raw, written by TrackAlloc)
 */
void *__cdecl memory_DebugAlloc_55032D(int size, const char *file, int line);

/**
 * @brief Debug free -- lowers TotalUsage, validates through TrackFree, frees the raw block.
 * @param userPtr User-data pointer returned by DebugAlloc.
 * @param file Source file name.
 * @param line Source line number.
 * @details TotalUsage is lowered by size + 4 BEFORE the check, so a failed (double) free lowers it too.
 *          The raw block is freed only when TrackFree returns 0; the tracking entry is kept.
 */
void __cdecl memory_DebugFree_550477(void *userPtr, const char *file, int line);

/**
 * @brief Debug realloc -- TrackFree old, @c realloc raw block, TrackAlloc new.
 * @param userPtr Previous user-data pointer (non-NULL).
 * @param size Requested byte count.
 * @param file Source file name.
 * @param line Source line number.
 * @return New user-data pointer, or NULL on @c realloc failure.
 */
void *__cdecl memory_DebugRealloc_5505F7(void *userPtr, int size, const char *file, int line);

/**
 * @brief Insert a tracking record for an allocation.
 * @param block Raw block pointer (header included).
 * @param size User-visible size.
 * @param file Source file name.
 * @param line Source line number.
 * @param label Log label (@c "Alloc" / @c "Re-Alloc" / @c "Re-UnAlloc").
 * @return 0. (Return value unused by callers.)
 * @details Writes the trailing guard pointer past the user payload, samples PeakUsage (with the
 *          TotalUsage from before this allocation), prints the log line and either revives the entry of
 *          a known address (status++) or inserts a new entry at the FRONT of the list (untracked if its
 *          malloc fails).
 *
 * Original: insane.c
 */
int __cdecl memory_TrackAlloc_55038E(void *block, int size, const char *file, int line, const char *label);

/**
 * @brief Validate + unlink a tracking record.
 * @param block Raw block pointer (header included).
 * @param size User-visible size (for guard calculation).
 * @param file Source file name (for log).
 * @param line Source line number.
 * @param label Log label (@c "Free" / @c "Re-Free").
 * @return 0 on success, -1 on double-free, -2 on unknown block.
 * @details Reads the trailing guard pointer (BEFORE the search; a corrupt guard only prints @c
 *          "OVERWRITTEN!!" and does not stop the free), scans the track list by block address and
 *          decrements the entry's @c status. The entry is NOT removed; status < 0 means freed twice.
 */
int __cdecl memory_TrackFree_5504D3(void *block, int size, const char *file, int line, const char *label);

#ifdef __cplusplus
}
#endif
