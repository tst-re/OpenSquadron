#pragma once

/**
 * @file insane_cache_internal.h
 * @brief Private INSANE Cache module state + struct-layout guards.
 */

#include <stddef.h>

#include "insane/cache.h"
#include "insane_memory_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Struct layout guards                                                */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct cache_data_entry) == 24,
               "cache_data_entry size changed -- binary layout regression.");
_Static_assert(offsetof(struct cache_data_entry, node.prev)       == 0x00, "cache_data_entry.prev offset");
_Static_assert(offsetof(struct cache_data_entry, node.next)       == 0x04, "cache_data_entry.next offset");
_Static_assert(offsetof(struct cache_data_entry, readOnly)   == 0x08, "cache_data_entry.readOnly offset");
_Static_assert(offsetof(struct cache_data_entry, cacheEntry) == 0x0C, "cache_data_entry.cacheEntry offset");
_Static_assert(offsetof(struct cache_data_entry, seekPos)    == 0x10, "cache_data_entry.seekPos offset");
_Static_assert(offsetof(struct cache_data_entry, fileHandle) == 0x14, "cache_data_entry.fileHandle offset");

_Static_assert(offsetof(struct cache_file_entry, node.prev)       == 0x000, "cache_file_entry.prev offset");
_Static_assert(offsetof(struct cache_file_entry, node.next)       == 0x004, "cache_file_entry.next offset");
_Static_assert(offsetof(struct cache_file_entry, path)       == 0x008, "cache_file_entry.path offset");
_Static_assert(offsetof(struct cache_file_entry, fileSize)   == 0x110, "cache_file_entry.fileSize offset");
_Static_assert(offsetof(struct cache_file_entry, pageCount)  == 0x114, "cache_file_entry.pageCount offset");
_Static_assert(offsetof(struct cache_file_entry, dataPtr)    == 0x118, "cache_file_entry.dataPtr offset");
_Static_assert(offsetof(struct cache_file_entry, fileHandle) == 0x11C, "cache_file_entry.fileHandle offset");
_Static_assert(offsetof(struct cache_file_entry, refCount)   == 0x120, "cache_file_entry.refCount offset");
_Static_assert(offsetof(struct cache_file_entry, dirtyFlag)  == 0x124, "cache_file_entry.dirtyFlag offset");
_Static_assert(offsetof(struct cache_file_entry, pageFlags)  == 0x128, "cache_file_entry.pageFlags offset");

_Static_assert(sizeof(struct cache_debug_vtable) == 12,
               "cache_debug_vtable size changed -- binary layout regression.");

/* ------------------------------------------------------------------ */
/*  Private module state                                                */
/* ------------------------------------------------------------------ */

/** @brief Cached-data handle list. Entries are @ref cache_data_entry.
 *  Original: cache_CachedDataList (CACHE.C @ 0x6B9088). */
extern struct list_head cache_CachedDataList_6B9088;

/** @brief Open-file cache entry list. Entries are @ref cache_file_entry.
 *  Original: cache_OpenFileList (CACHE.C @ 0x6B90A0). */
extern struct list_head cache_OpenFileList_6B90A0;

/** @brief 4-byte all-zero buffer returned as the default DebugGetInfo
 *  fallback for unrecognised @c infoType values.
 *  Original: cache_EmptyString (CACHE.C @ 0x6B90BC). */
extern char cache_EmptyString_6B90BC[4];

#ifdef __cplusplus
}
#endif
