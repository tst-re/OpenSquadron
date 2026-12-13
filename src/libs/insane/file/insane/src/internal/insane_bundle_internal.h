#pragma once

/**
 * @file insane_bundle_internal.h
 * @brief Private INSANE Bundle module state + struct-layout guards.
 */

#include <stddef.h>

#include "insane/bundle.h"
#include "insane_memory_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Struct layout guards                                                */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct bundle_entry) == 252,
               "bundle_entry size changed -- binary layout regression.");_Static_assert(offsetof(struct bundle_entry, encryptedName) == 0,   "bundle_entry.encryptedName offset");
_Static_assert(offsetof(struct bundle_entry, dataLength)    == 200, "bundle_entry.dataLength offset");
_Static_assert(offsetof(struct bundle_entry, dataOffset)    == 204, "bundle_entry.dataOffset offset");
_Static_assert(offsetof(struct bundle_entry, reserved_D0) == 208, "bundle_entry.reserved_D0 offset");

_Static_assert(sizeof(struct bundle_header) == 102,
               "bundle_header size changed -- binary layout regression.");
_Static_assert(offsetof(struct bundle_header, node.prev)           == 0x00, "bundle_header.prev offset");
_Static_assert(offsetof(struct bundle_header, node.next)           == 0x04, "bundle_header.next offset");
_Static_assert(offsetof(struct bundle_header, filename)            == 0x08, "bundle_header.filename offset");
_Static_assert(offsetof(struct bundle_header, bundleIndex)         == 0x48, "bundle_header.bundleIndex offset");
_Static_assert(offsetof(struct bundle_header, headerData)          == 0x4C, "bundle_header.headerData offset");
_Static_assert(offsetof(struct bundle_header, entryHashTable)      == 0x50, "bundle_header.entryHashTable offset");
_Static_assert(offsetof(struct bundle_header, entries)             == 0x54, "bundle_header.entries offset");
_Static_assert(offsetof(struct bundle_header, baseOffset)          == 0x58, "bundle_header.baseOffset offset");
_Static_assert(offsetof(struct bundle_header, hashMask)            == 0x5C, "bundle_header.hashMask offset");
_Static_assert(offsetof(struct bundle_header, openFileHandle)      == 0x5E, "bundle_header.openFileHandle offset");
_Static_assert(offsetof(struct bundle_header, currentFilePosition) == 0x62, "bundle_header.currentFilePosition offset");

_Static_assert(sizeof(struct bundle_file_handle) == 16,
               "bundle_file_handle size changed -- binary layout regression.");
_Static_assert(offsetof(struct bundle_file_handle, chainHandle)  == 0x00, "bundle_file_handle.chainHandle offset");
_Static_assert(offsetof(struct bundle_file_handle, readPosition) == 0x04, "bundle_file_handle.readPosition offset");
_Static_assert(offsetof(struct bundle_file_handle, bundleHeader) == 0x08, "bundle_file_handle.bundleHeader offset");
_Static_assert(offsetof(struct bundle_file_handle, entryData)    == 0x0C, "bundle_file_handle.entryData offset");

_Static_assert(sizeof(struct bundle_debug_vtable) == 12,
               "bundle_debug_vtable size changed -- binary layout regression.");

/* ------------------------------------------------------------------ */
/*  Private module state                                                */
/* ------------------------------------------------------------------ */

/** @brief Track list of every loaded bundle header.
 *  Original: bundle_List (BUNDLE.C @ 0x6B8DB8). */
extern struct list_head bundle_List_6B8DB8;

#ifdef __cplusplus
}
#endif
