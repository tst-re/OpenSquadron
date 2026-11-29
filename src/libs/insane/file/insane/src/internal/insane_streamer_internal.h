#pragma once

/**
 * @file insane_streamer_internal.h
 * @brief Private INSANE Streamer module layout checks.
 */

#include <stddef.h>

#include "insane/streamer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Sanity checks: guard against struct-layout regressions. -- */

/* 272 bytes (0x110) matches the Alloc size in streamer_Open_51D6FD. */
_Static_assert(sizeof(struct streamer_handle) == 272,
               "streamer_handle size changed -- binary layout regression.");

_Static_assert(offsetof(struct streamer_handle, dataBuffer)        == 0x00, "streamer_handle.dataBuffer offset");
_Static_assert(offsetof(struct streamer_handle, readBufferStart)   == 0x04, "streamer_handle.readBufferStart offset");
_Static_assert(offsetof(struct streamer_handle, alignedBufferSize) == 0x08, "streamer_handle.alignedBufferSize offset");
_Static_assert(offsetof(struct streamer_handle, extraSize)         == 0x0C, "streamer_handle.extraSize offset");
_Static_assert(offsetof(struct streamer_handle, lockCount)         == 0x10, "streamer_handle.lockCount offset");
_Static_assert(offsetof(struct streamer_handle, dataAvailable)     == 0x14, "streamer_handle.dataAvailable offset");
_Static_assert(offsetof(struct streamer_handle, ready)             == 0x18, "streamer_handle.ready offset");
_Static_assert(offsetof(struct streamer_handle, savedWriteCursor)  == 0x1C, "streamer_handle.savedWriteCursor offset");
_Static_assert(offsetof(struct streamer_handle, offsetRemainder)   == 0x20, "streamer_handle.offsetRemainder offset");
_Static_assert(offsetof(struct streamer_handle, writeCursor)       == 0x24, "streamer_handle.writeCursor offset");
_Static_assert(offsetof(struct streamer_handle, readCursor)        == 0x28, "streamer_handle.readCursor offset");
_Static_assert(offsetof(struct streamer_handle, readSize)          == 0x2C, "streamer_handle.readSize offset");
_Static_assert(offsetof(struct streamer_handle, fileHandle)        == 0x30, "streamer_handle.fileHandle offset");
_Static_assert(offsetof(struct streamer_handle, bytesRead)         == 0x34, "streamer_handle.bytesRead offset");
_Static_assert(offsetof(struct streamer_handle, fileSize)          == 0x38, "streamer_handle.fileSize offset");
_Static_assert(offsetof(struct streamer_handle, filename)          == 0x3C, "streamer_handle.filename offset");
_Static_assert(offsetof(struct streamer_handle, startOffset)       == 0x104, "streamer_handle.startOffset offset");
_Static_assert(offsetof(struct streamer_handle, pending)           == 0x108, "streamer_handle.pending offset");
_Static_assert(offsetof(struct streamer_handle, errorCallback)     == 0x10C, "streamer_handle.errorCallback offset");

_Static_assert(offsetof(struct streamer_vtable, GetChunk_51DD4F) == 0x14, "streamer_vtable.GetChunk_51DD4F offset");
_Static_assert(offsetof(struct streamer_vtable, Reset_51D8AF)    == 0x18, "streamer_vtable.Reset_51D8AF offset");

/* 8 function pointers x 4 bytes (Win32) == 32 bytes. */
_Static_assert(sizeof(struct streamer_vtable) == 32,
               "streamer_vtable size changed -- binary layout regression.");

#ifdef __cplusplus
}
#endif
