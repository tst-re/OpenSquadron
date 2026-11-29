#pragma once

/**
 * @file insane_zfilio_internal.h
 * @brief Private INSANE ZFilio struct-layout guards.
 */

#include <stddef.h>

#include "insane/zfilio.h"

#ifdef __cplusplus
extern "C" {
#endif

_Static_assert(sizeof(struct zfilio_handle) == 20,
               "zfilio_handle size changed -- binary layout regression.");
_Static_assert(offsetof(struct zfilio_handle, fileHandle)       == 0x00, "zfilio_handle.fileHandle offset");
_Static_assert(offsetof(struct zfilio_handle, isCompressed)     == 0x04, "zfilio_handle.isCompressed offset");
_Static_assert(offsetof(struct zfilio_handle, uncompressedSize) == 0x08, "zfilio_handle.uncompressedSize offset");
_Static_assert(offsetof(struct zfilio_handle, zlibPosition)     == 0x0C, "zfilio_handle.zlibPosition offset");
_Static_assert(offsetof(struct zfilio_handle, logicalPosition)  == 0x10, "zfilio_handle.logicalPosition offset");

#ifdef __cplusplus
}
#endif
