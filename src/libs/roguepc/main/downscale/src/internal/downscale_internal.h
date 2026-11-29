#pragma once

/**
 * @file downscale_internal.h
 * @brief Internal declarations for the downscale module -- the private
 *        box-filter sampler plus the module's assertion string
 *        constants.
 *
 * Original source file: downscale.c (RoguePC\src\main).
 */

#include <assert.h>
#include <stdint.h>
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  CRT assert                                                        */
/* ------------------------------------------------------------------ */

/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ------------------------------------------------------------------ */
/*  downscale.c assert string constants (owned here; ASCII messages)   */
/* ------------------------------------------------------------------ */

extern char DOWNSCALE_C_5F8378[];
extern char TI_LEVEL_EQ_ONE_5F83A8[];
extern char DOWNSCALE_C_5F83B8[];
extern char W_AND_1_EQ_ZERO_5F83E8[];
extern char DOWNSCALE_C_5F83F4[];
extern char DEST_NEQ_NULL_5F8424[];
extern char DOWNSCALE_C_5F8430[];
extern char FALSE_5F8460[];

/* ------------------------------------------------------------------ */
/*  Module-private sampler                                            */
/* ------------------------------------------------------------------ */

/** @brief Four-tap sample of a packed RGB24 image at sub-pixel coordinates (a point sample for integral
 *  coordinates). */
void __cdecl downscale_SampleBox2x2_46996D(uint16_t *outRGB,
                                           const uint8_t *src,
                                           int       srcWidth,
                                           float     srcX,
                                           float     srcY);

#ifdef __cplusplus
}
#endif
