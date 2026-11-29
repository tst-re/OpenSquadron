#pragma once

/**
 * @file frame.h
 * @brief HAL frame-timing primitives -- TSC snapshots, elapsed-seconds
 *        conversion, per-frame accumulators, and the @ref hal_frame_timing
 *        getter consumed by the renderer's debug overlay.
 *
 * Four stamp/interval channels, each converted to seconds with
 * (uint32)ticks / (processorFreq MHz * 1e6):
 *   - hal_DispatchTSC_6D01FC      + hal_DispatchTimeSec_6D01F0  (command dispatch)
 *   - hal_FrameWorkTSC_6D0204     + hal_FrameWorkTimeSec_6D01F4 (CPU work of a frame)
 *   - hal_FrameIntervalTSC_6D020C + hal_FrameIntervalSec_6D01F8 (between two getter calls)
 *   - hal_RenderTSC_6D0214        + hal_RenderTime_6D021C       (flip to flip)
 *
 * The processor frequency is app_Instance_796620.systemInfo.processorFreq.
 *
 * Original source file: hal.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-frame timing report returned by @ref hal_GetFrameTiming_56A0F0.
 *
 * 40-byte layout (10 x float). The @c reserved slots are always written 0.
 *
 * Original: hal_frame_timing.
 */
struct hal_frame_timing {
    float reserved[3];     /**< +0x00..+0x08: always 0.                       */
    float frameTime;       /**< +0x0C: hal_FrameWorkTimeSec (seconds).        */
    float frameTime2;      /**< +0x10: hal_DispatchTimeSec (seconds).         */
    float avgFrameTime;    /**< +0x14: running average of frameTime.          */
    float avgFrameTime2;   /**< +0x18: running average of frameTime2.         */
    float vsyncInterval;   /**< +0x1C: always 0.                              */
    float renderTime;      /**< +0x20: hal_RenderTime (seconds).              */
    float rawFrameTime;    /**< +0x24: hal_FrameIntervalSec (seconds).        */
};
_Static_assert(sizeof(struct hal_frame_timing) == 40, "hal_frame_timing must be 40 bytes");

/* ------------------------------------------------------------------ */
/*  Production API                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Snapshot the TSC into hal_DispatchTSC_6D01FC (start of command dispatch).
 */
void hal_SnapshotDispatchTSC_569F10(void);

/**
 * @brief hal_DispatchTimeSec = seconds since hal_DispatchTSC.
 */
void hal_UpdateDispatchTime_569F20(void);

/**
 * @brief Snapshot the TSC into hal_FrameWorkTSC_6D0204.
 */
void hal_ResetFrameWorkTimer_569F60(void);

/**
 * @brief hal_FrameWorkTimeSec = seconds since hal_FrameWorkTSC.
 */
void __stdcall hal_UpdateFrameWorkTime_569F70(void);

/**
 * @brief Snapshot the TSC into hal_FrameIntervalTSC_6D020C.
 */
void hal_ResetFrameIntervalTimer_569FB0(void);

/**
 * @brief hal_FrameIntervalSec = seconds since hal_FrameIntervalTSC.
 */
void hal_UpdateFrameInterval_569FC0(void);

/**
 * @brief Snapshot the TSC into hal_RenderTSC_6D0214.
 */
void hal_SnapshotRenderTSC_56A000(void);

/**
 * @brief hal_RenderTime = seconds since hal_RenderTSC, or 0 while the stamp still holds the all-ones
 *        "not taken" value.
 */
void hal_UpdateRenderTime_56A010(void);

/**
 * @brief Fill a @ref hal_frame_timing from the HAL timer state.
 * @param frameTiming Output descriptor.
 * @return Always 1.
 * @details While hal_FrameIntervalTSC is still the all-ones value the interval is set to 0 and the
 *          stamp is taken; otherwise the interval is updated. Always adds the last frame-work and
 *          dispatch times to the running averages.
 */
char __fastcall hal_GetFrameTiming_56A0F0(struct hal_frame_timing *frameTiming);

/* ------------------------------------------------------------------ */
/*  Test-only API -- not in the original binary                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Test-only: set app_Instance_796620.systemInfo.processorFreq (MHz),
 *        the divisor of every elapsed-ticks conversion.
 *
 * @param freqMhz  Processor frequency in MHz.
 */
void hal_test_SetProcessorFreq(uint16_t freqMhz);

#ifdef __cplusplus
}
#endif
