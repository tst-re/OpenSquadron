#pragma once

/**
 * @file downscale.h
 * @brief Public API for the downscale module -- in-place halving of an
 *        RGB24 texture block.
 *
 * The module owns a single entry point plus one private sampler:
 *   - downscale_HalveRGB24_469130    halve a hal_tex_info's pixel
 *     buffer to (w/2, h/2) by decimation along a stepped source walk.
 *
 * Called by object_LoadModel when the HMT LOD flags request one or two
 * extra mip reductions on the embedded texture blocks.
 *
 * Original source file: downscale.c (RoguePC\src\main).
 */

#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Halve an RGB24 hal_tex_info's pixel buffer in place by decimation (stepped source walk,
 *        effectively point sampling).
 * @param ti Texture block to downsample; on success @c ti->width and @c ti->height are updated to the
 *       halved extents.
 * @return 1 when the image was halved, 0 when it was rejected.
 * @details Asserts @p ti carries a single mip level and that the width is even. Images already at 2x2
 *          or smaller in both dimensions, and images whose pixel format is not RGB24 (format word low
 *          nibble != 3), are rejected without touching the buffer.
 *
 * Original: downscale.c
 */
char __cdecl downscale_HalveRGB24_469130(struct hal_tex_info *ti);

#ifdef __cplusplus
}
#endif
