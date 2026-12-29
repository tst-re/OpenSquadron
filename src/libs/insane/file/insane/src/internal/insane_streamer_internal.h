#pragma once

/**
 * @file insane_streamer_internal.h
 * @brief Checks of the layout of the types in streamer.h.
 */

#include <stddef.h>

#include "insane/streamer.h"

#ifdef __cplusplus
extern "C"
{
#endif

_Static_assert(sizeof(struct streamer_handle) == 272, "streamer_handle size changed");

_Static_assert(offsetof(struct streamer_handle, dataBuffer) == 0x00, "streamer_handle.dataBuffer offset");
_Static_assert(offsetof(struct streamer_handle, ringEnd) == 0x04, "streamer_handle.ringEnd offset");
_Static_assert(offsetof(struct streamer_handle, ringSize) == 0x08, "streamer_handle.ringSize offset");
_Static_assert(offsetof(struct streamer_handle, maxPartSize) == 0x0C, "streamer_handle.maxPartSize offset");
_Static_assert(offsetof(struct streamer_handle, lockCount) == 0x10, "streamer_handle.lockCount offset");
_Static_assert(offsetof(struct streamer_handle, newSource) == 0x14, "streamer_handle.newSource offset");
_Static_assert(offsetof(struct streamer_handle, ready) == 0x18, "streamer_handle.ready offset");
_Static_assert(offsetof(struct streamer_handle, sourceCursor) == 0x1C, "streamer_handle.sourceCursor offset");
_Static_assert(offsetof(struct streamer_handle, skipBytes) == 0x20, "streamer_handle.skipBytes offset");
_Static_assert(offsetof(struct streamer_handle, writeCursor) == 0x24, "streamer_handle.writeCursor offset");
_Static_assert(offsetof(struct streamer_handle, readCursor) == 0x28, "streamer_handle.readCursor offset");
_Static_assert(offsetof(struct streamer_handle, partSize) == 0x2C, "streamer_handle.partSize offset");
_Static_assert(offsetof(struct streamer_handle, fileHandle) == 0x30, "streamer_handle.fileHandle offset");
_Static_assert(offsetof(struct streamer_handle, filePosition) == 0x34, "streamer_handle.filePosition offset");
_Static_assert(offsetof(struct streamer_handle, fileSize) == 0x38, "streamer_handle.fileSize offset");
_Static_assert(offsetof(struct streamer_handle, filename) == 0x3C, "streamer_handle.filename offset");
_Static_assert(offsetof(struct streamer_handle, startOffset) == 0x104, "streamer_handle.startOffset offset");
_Static_assert(offsetof(struct streamer_handle, pending) == 0x108, "streamer_handle.pending offset");
_Static_assert(offsetof(struct streamer_handle, errorCallback) == 0x10C, "streamer_handle.errorCallback offset");

_Static_assert(offsetof(struct streamer_vtable, GetChunk_51DD4F) == 0x14, "streamer_vtable.GetChunk_51DD4F offset");
_Static_assert(offsetof(struct streamer_vtable, Reset_51D8AF) == 0x18, "streamer_vtable.Reset_51D8AF offset");

_Static_assert(sizeof(struct streamer_vtable) == 32, "streamer_vtable size changed");

#ifdef __cplusplus
}
#endif
