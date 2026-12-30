#pragma once

/**
 * @file halHelper_internal.h
 * @brief Internal declarations for the halHelper module -- CRT wrappers
 *        forwarding to the real MSVC runtime.
 *
 * Original source file: hal_helper.c (RoguePC\src\main).
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Resource chunk layout                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief One texture resource chunk: a size word followed by the texture
 *        info record and the pixel data that trails it.
 */
struct halHelper_tex_chunk {
    uint32_t            chunkSize;
    struct hal_tex_info texInfo;
};

_Static_assert(sizeof(struct halHelper_tex_chunk) == 0x38, "halHelper_tex_chunk size");
_Static_assert(offsetof(struct halHelper_tex_chunk, texInfo) == 4, "halHelper_tex_chunk.texInfo");

/** @brief Distance to the next chunk: the size word, then @p chunkSize rounded up to 4 bytes. */
#define HALHELPER_CHUNK_STEP(chunkSize) (((chunkSize) + 7u) & ~3u)

/* ------------------------------------------------------------------ */
/*  CRT wrappers -> real MSVC runtime.                                */
/* ------------------------------------------------------------------ */


#ifdef __cplusplus
}
#endif
