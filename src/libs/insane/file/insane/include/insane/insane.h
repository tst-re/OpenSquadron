#pragma once

/**
 * @file insane.h
 * @brief Umbrella header for the INSANE portable engine layer.
 *
 * INSANE -- Interactive Streaming ANimation Engine -- sits on top of
 * LecShare and provides the four foundational services (Memory, Timer,
 * Bitmap, Registry) plus the streaming file I/O stack, the scripting
 * engine, GUI, the animation pipeline and the image-codec suite.
 *
 * This header re-exports the four core module headers (Registry,
 * Memory, Timer, Bitmap) and the base FILIO / stdio file-layer headers.
 *
 * Namespace prefix: insane_
 * Original source file group: insane.c (various)
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Placeholder umbrella init; returns 0. Has no callers: the
 *        engine is brought up through @c lec_Initialize_50B720.
 */
int insane_Init(void);

#ifdef __cplusplus
}
#endif

#include "insane/registry.h"
#include "insane/memory.h"
#include "insane/timer.h"
#include "insane/bitmap.h"
#include "insane/filio.h"
#include "insane/stdio.h"
#include "insane/streamer.h"
#include "insane/cache.h"
#include "insane/bundle.h"
#include "insane/zfilio.h"
#include "insane/stdfile.h"
#include "insane/directory.h"
