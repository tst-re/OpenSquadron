#pragma once

/**
 * @file hal_frame_internal.h
 * @brief Layout guard + frame-timing global-storage externs.
 *
 * The globals are declared here so that @c hal_scene.c (which resets them
 * via @c hal_ResetRenderState_56A080) and @c hal_frame.c share the storage.
 */

#include <stdint.h>

#include "hal/frame.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Layout guards ---------------------------------------------------- */

_Static_assert(sizeof(struct hal_frame_timing) == 40,
               "hal_frame_timing size changed -- binary layout regression.");

/* -- Storage externs (defined in hal_frame.c) ------------------------- */

/** @brief 6D01E0..6D01EC: running-average accumulators (frame-work seconds
 *  and count, dispatch seconds and count). */
extern float hal_AccumFrameWorkSec_6D01E0;
extern float hal_AccumFrameWorkCount_6D01E4;
extern float hal_AccumDispatchSec_6D01E8;
extern float hal_AccumDispatchCount_6D01EC;

/** @brief 6D01F0: seconds spent in the command dispatcher of the last frame. */
extern float hal_DispatchTimeSec_6D01F0;

/** @brief 6D01F4: seconds of CPU work of the last frame (flip excluded). */
extern float hal_FrameWorkTimeSec_6D01F4;

/** @brief 6D01F8: seconds between the last two hal_GetFrameTiming calls. */
extern float hal_FrameIntervalSec_6D01F8;

/** @brief TSC stamps; all-ones means "not taken yet". */
extern uint64_t hal_DispatchTSC_6D01FC;
extern uint64_t hal_FrameWorkTSC_6D0204;
extern uint64_t hal_FrameIntervalTSC_6D020C;
extern uint64_t hal_RenderTSC_6D0214;

/** @brief 6D021C: flip-to-flip interval in seconds. */
extern float hal_RenderTime_6D021C;

#ifdef __cplusplus
}
#endif
