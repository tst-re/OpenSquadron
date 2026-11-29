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
 * This header re-exports every sub-system header that has landed so far.
 * Milestone 4 introduces the four core modules in sub-milestones:
 *
 *   4.1 Registry           (this milestone)
 *   4.2 Memory
 *   4.3 Timer
 *   4.4 Bitmap             -- deferred to a later session
 *
 * Namespace prefix: insane_
 * Original source file group: insane.c (various)
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Placeholder umbrella init consumed by the milestone-1
 *        (removed) insane_wrapper ping shim. Returns 0. Will be removed once
 *        the app layer (milestone 11) drives the engine through
 *        @c lec_Initialize_50B720 instead.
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
