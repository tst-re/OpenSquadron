#pragma once

/**
 * @file insane_zlib_internal.h
 * @brief The layout of the types of the gzip reader.
 */

#include <stddef.h>

#include "insane/zlib_gz.h"

_Static_assert(sizeof(z_stream) == 56, "z_stream size");
_Static_assert(sizeof(struct gz_stream) == 100, "gz_stream size");
_Static_assert(offsetof(struct gz_stream, z_err) == 0x38, "gz_stream.z_err offset");
_Static_assert(offsetof(struct gz_stream, z_eof) == 0x3C, "gz_stream.z_eof offset");
_Static_assert(offsetof(struct gz_stream, file) == 0x40, "gz_stream.file offset");
_Static_assert(offsetof(struct gz_stream, inbuf) == 0x44, "gz_stream.inbuf offset");
_Static_assert(offsetof(struct gz_stream, outbuf) == 0x48, "gz_stream.outbuf offset");
_Static_assert(offsetof(struct gz_stream, crc) == 0x4C, "gz_stream.crc offset");
_Static_assert(offsetof(struct gz_stream, msg) == 0x50, "gz_stream.msg offset");
_Static_assert(offsetof(struct gz_stream, path) == 0x54, "gz_stream.path offset");
_Static_assert(offsetof(struct gz_stream, transparent) == 0x58, "gz_stream.transparent offset");
_Static_assert(offsetof(struct gz_stream, mode) == 0x5C, "gz_stream.mode offset");
_Static_assert(offsetof(struct gz_stream, startpos) == 0x60, "gz_stream.startpos offset");
