#pragma once

/**
 * @file insane_zfilio_internal.h
 * @brief The layout of the types of the ZFilio layer.
 */

#include <stddef.h>

#include "insane/zfilio.h"

_Static_assert(sizeof(struct zfilio_handle) == 20, "zfilio_handle size");
_Static_assert(offsetof(struct zfilio_handle, isCompressed) == 0x04, "zfilio_handle.isCompressed offset");
_Static_assert(offsetof(struct zfilio_handle, uncompressedSize) == 0x08, "zfilio_handle.uncompressedSize offset");
_Static_assert(offsetof(struct zfilio_handle, zlibPosition) == 0x0C, "zfilio_handle.zlibPosition offset");
_Static_assert(offsetof(struct zfilio_handle, logicalPosition) == 0x10, "zfilio_handle.logicalPosition offset");
