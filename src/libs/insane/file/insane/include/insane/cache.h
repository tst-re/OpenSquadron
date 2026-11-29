#pragma once

/**
 * @file cache.h
 * @brief INSANE Cache module -- in-memory read cache wrapping a lower
 *        FILIO layer. Registers @c FILIO=insane_cache, lazy-populates
 *        2048-byte pages on demand, evicts on LRU policy when the
 *        total cache size exceeds @ref cache_MaxCacheSize_634C80.
 *
 * Dependencies:
 *   - @c FILIO.chainto    -- lower FILIO layer (config-driven alias)
 *   - @c MEMORY.buffers   -- buffer-pool allocator
 *   - @c VIRTHERC.debug   -- optional debug print
 *
 * Namespace prefix: cache_ (module functions), insane_ (Init entry)
 * Original source file: CACHE.C (alloc-site literal confirms)
 */

#include <stddef.h>

#include "lecshare/types.h"
#include "insane/filio.h"
#include "insane/memory.h"
#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations for types defined in insane_memory_internal.h;
 * the full struct is private to the Memory module but Cache keeps
 * two track lists as module-scope storage. Consumers of cache.h that
 * need to access the list contents must also pull in the internal
 * header. */
struct list_head;
struct cache_file_entry;

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-open handle. Allocated by @ref cache_Open_51FE07; links
 *        to a shared @ref cache_file_entry when the file is cached.
 *
 * Original: cache_data_entry (typelib index 790). 24 bytes.
 */
struct cache_data_entry {
    struct list_node         node;           /**< +0x00 list node (prev/next) */
    int                      readOnly;       /**< +0x08 cached iff read-only */
    struct cache_file_entry *cacheEntry;     /**< +0x0C -> shared file cache (or NULL) */
    int                      seekPos;        /**< +0x10 tracked position for cached reads */
    int                      fileHandle;     /**< +0x14 lower FILIO handle (non-cached) */
};

/**
 * @brief Shared per-file cache record. Allocated as a single block
 *        of size @c (header + pageCount + fileSize + 300) -- the
 *        @c pageFlags array lives at the flex-array tail and the
 *        cached data buffer sits after it (@c dataPtr points there).
 *
 * Original: cache_file_entry (typelib index 272). 300-byte header
 * + pageCount bytes + fileSize bytes of cached data.
 */
struct cache_file_entry {
    struct list_node         node;           /**< +0x00 list node (prev/next) */
    char                     path[264];      /**< +0x08 absolute path */
    int                      fileSize;       /**< +0x110 total file size in bytes */
    int                      pageCount;      /**< +0x114 number of 2048 B pages */
    void                    *dataPtr;        /**< +0x118 -> cached data buffer tail */
    int                      fileHandle;     /**< +0x11C lower FILIO handle (shared) */
    int                      refCount;       /**< +0x120 open-count */
    int                      dirtyFlag;      /**< +0x124 set by $CACHE_PRE_DISK_SWAP$ */
    unsigned char            pageFlags[1];   /**< +0x128 flex tail: pageCount bytes */
};
/* No sizeof guard: pageFlags is a trailing array modelled as [1] while the decompiler
 * declares a true flexible array, so sizeof is one element larger. The record is
 * always heap-allocated as header + pageCount + fileSize, so the [1] is inert.
 * Guard the header extent instead. */
_Static_assert(offsetof(struct cache_file_entry, pageFlags) == 0x128,
               "cache_file_entry.pageFlags must start at +0x128");

/**
 * @brief 3-slot debug vtable published as @c DEBUG=insane_cache.
 *
 * Original: cache_debug_vtable (typelib index 271).
 */
struct cache_debug_vtable {
    char *(__cdecl *GetInfo_52089A)(int infoType);
    int   (__cdecl *SetFlags_5208D6)(int flags);
    int   (__cdecl *GetFlags_5208E3)(void);
};

/* VIRTHERC.debug service (struct virtherc_vtable, insane/services.h); only the
 * pointer type is needed here. */
struct virtherc_vtable;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the INSANE cache module.
 * @param share LecShare interface used for all service calls.
 * @param param Module configuration handle (kept in cache_Config_6B90B4 and passed to every GetService
 *       call).
 * @return Always 0.
 * @details Stores the share and the module parameter, then registers the LECMODULE (lifecycle), DEBUG
 *          and FILIO (cached file I/O) services, in that order. The cache wraps a lower FILIO provider
 *          with an in-memory file cache.
 */
int __cdecl cache_InitCacheModule_51FBE0(struct lec_share *share, void *param);

/**
 * @brief Set cache options from (key, value) pairs ended by a key of 0.
 * @param key First option key, followed by its value and further pairs.
 * @return 0 on success, -1 on an unknown key (pairs before it have already been applied). No caller
 *         exists in the binary.
 * @details Key 1 = maximum total cache size (@ref cache_MaxCacheSize_634C80), key 2 = maximum size of
 *          one cached file (@ref cache_MaxFileSize_634C84).
 *
 * Original: CACHE.C
 */
int __cdecl cache_Configure_51FC36(int key, ...);

/**
 * @brief Unregister all three services.
 */
int __cdecl cache_Shutdown_51FCB0(void);

/**
 * @brief Resolve @c FILIO.chainto, @c MEMORY.buffers, and (optional) @c VIRTHERC.debug; initialise both
 *        track lists.
 * @return 0 on success, -1 if FILIO or MEMORY unavailable.
 */
int __cdecl cache_Startup_51FCE7(void);

/**
 * @brief Walk both lists, close+free everything, release services.
 */
int __cdecl cache_Cleanup_51FDA4(void);

/**
 * @brief Open a file through the cache.
 * @param path File path, or "$CACHE_PRE_DISK_SWAP$".
 * @param mode fopen-style mode string.
 * @return Handle, or NULL when the lower layer cannot open the file, a write open hits a file in use,
 *         the handle cannot be allocated, or for the disk-swap request.
 * @details Path "$CACHE_PRE_DISK_SWAP$" does not open anything: it closes every cached file that is not
 *          in use (from the tail of cache_OpenFileList_6B90A0) and sets dirtyFlag on the others, so
 *          they are freed at their last close; it returns 0.
 *
 * Original: CACHE.C
 */
struct cache_data_entry *__cdecl cache_Open_51FE07(char *path, char *mode);

/**
 * @brief Close a handle opened by cache_Open_51FE07 and free it.
 * @param entry Handle to close.
 * @details Uncached handle: the lower-layer handle is closed. Cached handle: the file's refCount drops;
 *          at zero its lower-layer handle is closed and cleared, then either the file is freed
 *          (dirtyFlag set, cache_CloseFile_5207F6) or it is unlinked and linked again in
 *          cache_OpenFileList in front of the first file that is not in use (refCount == 0), so the
 *          unused files stay ordered newest first and eviction takes the tail. The handle itself is
 *          always freed (cache_FreeData_5207BE), the cache state is dumped (cache_DebugDump_5208ED)
 *          and, with debug flag 0x80000, the close is logged.
 */
void __cdecl cache_Close_5202F1(struct cache_data_entry *entry);

/**
 * @brief Read from a handle.
 * @param entry Open handle.
 * @param buffer Destination.
 * @param size Number of bytes requested.
 * @return Bytes delivered, or 0 when nothing is left, no file handle is available or the lower layer
 *         fails.
 */
size_t __cdecl cache_Read_52043F(struct cache_data_entry *entry, void *buffer, size_t size);

/**
 * @brief Write through to the lower layer.
 * @param entry Open handle.
 * @param data Bytes to write.
 * @param size Number of bytes.
 * @return Result of the lower layer, or 0.
 * @details Calls filio->Write only when entry->fileHandle is set, otherwise returns 0 (a cached handle
 *          has no file handle).
 */
int __cdecl cache_Write_520678(struct cache_data_entry *entry, void *data, int size);

/**
 * @brief Return the current position of a handle.
 * @param entry Open handle.
 * @return Position in bytes.
 * @details Cached handle: seekPos. Uncached handle with a file handle: filio->Tell(fileHandle).
 *          Otherwise 0.
 */
int __cdecl cache_Tell_5206AD(struct cache_data_entry *entry);

/**
 * @brief Seek within a handle.
 * @param entry Open handle.
 * @param offset Seek offset.
 * @param origin 0 = start, 1 = current position, 2 = end.
 * @return The new position (cached) or the result of the lower layer.
 * @details Cached handle: origin 0 sets seekPos to offset, 1 adds offset to it, 2 sets it to offset +
 *          fileSize; any other origin leaves it unchanged. The result is clamped to [0, fileSize] and
 *          stored in seekPos. Uncached handle: filio->Seek(fileHandle, offset, origin).
 */
int __cdecl cache_Seek_5206EB(struct cache_data_entry *entry, int offset, int origin);

/**
 * @brief Flush a handle (vtable slot 6; the generic FILIO vtable names it GetSize).
 * @param entry Open handle.
 * @return See above.
 */
int __cdecl cache_Flush_52079C(struct cache_data_entry *entry);

/**
 * @brief Unlink a cache_data_entry from its list and free it.
 * @param dataEntry Handle to free.
 * @details The block is released through the memory service (allocation site CACHE.C line 659).
 *
 * Original: CACHE.C
 */
void __cdecl cache_FreeData_5207BE(struct cache_data_entry *dataEntry);

/**
 * @brief Close a cached file.
 * @param fileEntry File to close.
 * @details Every open handle that points at the file loses its cacheEntry, the lower-layer handle is
 *          closed, the file size is subtracted from cache_TotalCached_6B907C, and the entry is unlinked
 *          and freed (CACHE.C line 692).
 *
 * Original: CACHE.C
 */
void __cdecl cache_CloseFile_5207F6(struct cache_file_entry *fileEntry);

/**
 * @brief Return a descriptive string for the cache module (debug vtable slot 0).
 * @param infoType 0 = name, 1 = short description, 2 = long description.
 * @return The string, or an empty string for any other value.
 */
char *__cdecl cache_DebugGetInfo_52089A(int infoType);

/**
 * @brief Store the cache debug flags (debug vtable slot 1).
 * @param flags New debug flags.
 * @return The value just stored (EAX still holds it).
 *
 * Original: CACHE.C
 */
int __cdecl cache_DebugSetFlags_5208D6(int flags);

/**
 * @brief Debug vtable: read cache debug flags.
 */
int __cdecl cache_DebugGetFlags_5208E3(void);

/**
 * @brief Dump cache contents via @c VIRTHERC.debug when the high two bits of @c cache_DebugFlags are
 *        set.
 *
 * Original: CACHE.C
 */
void __cdecl cache_DebugDump_5208ED(void);

/* ------------------------------------------------------------------ */
/*  Module-level data (declared extern; defined in insane_cache.c)     */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable         cache_ModuleVtable_634C88;
extern struct insane_filio_vtable       cache_FilioVtable_634C98;
extern struct cache_debug_vtable        cache_DebugVtable_634CB8;

extern struct memory_buffers_vtable    *cache_MemoryService_6B9078;
extern struct lec_share                *cache_Share_6B9080;
extern struct insane_filio_vtable      *cache_FilioService_6B9098;
extern struct virtherc_vtable    *cache_DebugService_6B90B0;
extern void                            *cache_Config_6B90B4;

/* cache_CachedDataList_6B9088 and cache_OpenFileList_6B90A0 are
 * declared in insane_cache_internal.h (full track-list type needed). */

/** @brief Running total of bytes currently cached.
 *  Original: cache_dword (CACHE.C @ 0x6B907C) */
extern int cache_TotalCached_6B907C;

/** @brief Debug flag word (bit 19: trace Open/Close; bits 30-31: dump).
 *  Original: cache_DebugFlags (CACHE.C @ 0x6B90B8) */
extern int cache_DebugFlags_6B90B8;

/** @brief Per-file cache cap (2 MB). Original: 0x634C84 = 2000000. */
extern int cache_MaxFileSize_634C84;

/** @brief Total cache-size budget (5 MB). Original: 0x634C80 = 5000000. */
extern int cache_MaxCacheSize_634C80;

#ifdef __cplusplus
}
#endif
