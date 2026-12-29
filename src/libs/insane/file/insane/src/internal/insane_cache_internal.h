#pragma once

/**
 * @file insane_cache_internal.h
 * @brief Private state of the cache layer and the layout of its types.
 */

#include <stddef.h>

#include "insane/cache.h"
#include "insane_memory_internal.h"

#ifdef __cplusplus
extern "C"
{
#endif

_Static_assert(sizeof(struct cache_handle) == 24, "cache_handle size");
_Static_assert(offsetof(struct cache_handle, readOnly) == 0x08, "cache_handle.readOnly offset");
_Static_assert(offsetof(struct cache_handle, cacheEntry) == 0x0C, "cache_handle.cacheEntry offset");
_Static_assert(offsetof(struct cache_handle, seekPos) == 0x10, "cache_handle.seekPos offset");
_Static_assert(offsetof(struct cache_handle, fileHandle) == 0x14, "cache_handle.fileHandle offset");

_Static_assert(sizeof(struct cache_file_entry) == 300, "cache_file_entry size");
_Static_assert(offsetof(struct cache_file_entry, path) == 0x008, "cache_file_entry.path offset");
_Static_assert(offsetof(struct cache_file_entry, fileSize) == 0x110, "cache_file_entry.fileSize offset");
_Static_assert(offsetof(struct cache_file_entry, pageCount) == 0x114, "cache_file_entry.pageCount offset");
_Static_assert(offsetof(struct cache_file_entry, dataPtr) == 0x118, "cache_file_entry.dataPtr offset");
_Static_assert(offsetof(struct cache_file_entry, fileHandle) == 0x11C, "cache_file_entry.fileHandle offset");
_Static_assert(offsetof(struct cache_file_entry, refCount) == 0x120, "cache_file_entry.refCount offset");
_Static_assert(offsetof(struct cache_file_entry, dirtyFlag) == 0x124, "cache_file_entry.dirtyFlag offset");
_Static_assert(offsetof(struct cache_file_entry, pageFlags) == 0x128, "cache_file_entry.pageFlags offset");

_Static_assert(sizeof(struct cache_debug_vtable) == 12, "cache_debug_vtable size");

/** The open handles (struct cache_handle). */
extern struct list_head cache_HandleList_6B9088;

/** The files in memory (struct cache_file_entry): those in use first, then the unused ones, newest first. */
extern struct list_head cache_FileList_6B90A0;

/** Text of cache_DebugGetInfo_52089A for an unknown value: empty. */
extern char cache_EmptyString_6B90BC[4];

#ifdef __cplusplus
}
#endif
