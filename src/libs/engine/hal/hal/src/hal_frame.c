/**
 * @file hal_frame.c
 * @brief Frame-timing primitives -- TSC snapshots, elapsed-seconds
 *        conversion and the per-frame running averages.
 *
 * Four independent stamp/interval pairs, all converted with
 * seconds = (uint32)ticks / (processorFreq * 1e6):
 *   - hal_DispatchTSC_6D01FC     -> hal_DispatchTimeSec_6D01F0
 *     (command dispatch of one frame, around BeginScene/EndScene)
 *   - hal_FrameWorkTSC_6D0204    -> hal_FrameWorkTimeSec_6D01F4
 *     (CPU work of one frame, flip excluded)
 *   - hal_FrameIntervalTSC_6D020C -> hal_FrameIntervalSec_6D01F8
 *     (interval between two hal_GetFrameTiming calls)
 *   - hal_RenderTSC_6D0214       -> hal_RenderTime_6D021C
 *     (flip-to-flip interval)
 *
 * The processor frequency is read from
 * app_Instance_796620.systemInfo.processorFreq (MHz). An all-ones stamp
 * means "no snapshot taken yet".
 */

#include "hal/frame.h"
#include "internal/hal_frame_internal.h"

#include "boot/app_state.h"
#include "boot/tsc.h"

/* ------------------------------------------------------------------ */
/*  Global storage                                                     */
/* ------------------------------------------------------------------ */

float    hal_AccumFrameWorkSec_6D01E0;
float    hal_AccumFrameWorkCount_6D01E4;
float    hal_AccumDispatchSec_6D01E8;
float    hal_AccumDispatchCount_6D01EC;
float    hal_DispatchTimeSec_6D01F0;
float    hal_FrameWorkTimeSec_6D01F4;
float    hal_FrameIntervalSec_6D01F8;
uint64_t hal_DispatchTSC_6D01FC;
uint64_t hal_FrameWorkTSC_6D0204;
uint64_t hal_FrameIntervalTSC_6D020C;
uint64_t hal_RenderTSC_6D0214;
float    hal_RenderTime_6D021C;

void hal_test_SetProcessorFreq(uint16_t freqMhz) {
    app_Instance_796620.systemInfo.processorFreq = freqMhz;
}

/* ------------------------------------------------------------------ */
/*  Production bodies                                                  */
/* ------------------------------------------------------------------ */

void hal_SnapshotDispatchTSC_569F10(void) {
    boot_ReadTSC_573D10(&hal_DispatchTSC_6D01FC);
}

void hal_UpdateDispatchTime_569F20(void) {
    hal_DispatchTimeSec_6D01F0 = (float)((double)(unsigned int)boot_GetElapsedTicks_573D22(&hal_DispatchTSC_6D01FC)
                                       / ((double)app_Instance_796620.systemInfo.processorFreq
                                        * 1000000.0));
}

void hal_ResetFrameWorkTimer_569F60(void) {
    boot_ReadTSC_573D10(&hal_FrameWorkTSC_6D0204);
}

void __stdcall hal_UpdateFrameWorkTime_569F70(void) {
    hal_FrameWorkTimeSec_6D01F4 = (float)((double)(unsigned int)boot_GetElapsedTicks_573D22(&hal_FrameWorkTSC_6D0204)
                                        / ((double)app_Instance_796620.systemInfo.processorFreq
                                         * 1000000.0));
}

void hal_ResetFrameIntervalTimer_569FB0(void) {
    boot_ReadTSC_573D10(&hal_FrameIntervalTSC_6D020C);
}

void hal_UpdateFrameInterval_569FC0(void) {
    hal_FrameIntervalSec_6D01F8 = (float)((double)(unsigned int)boot_GetElapsedTicks_573D22(&hal_FrameIntervalTSC_6D020C)
                                        / ((double)app_Instance_796620.systemInfo.processorFreq
                                         * 1000000.0));
}

void hal_SnapshotRenderTSC_56A000(void) {
    boot_ReadTSC_573D10(&hal_RenderTSC_6D0214);
}

void hal_UpdateRenderTime_56A010(void) {
    if (hal_RenderTSC_6D0214 == UINT64_MAX) {
        hal_RenderTime_6D021C = 0.0f;
    } else {
        hal_RenderTime_6D021C = (float)((double)(unsigned int)boot_GetElapsedTicks_573D22(&hal_RenderTSC_6D0214)
                                      / ((double)app_Instance_796620.systemInfo.processorFreq
                                       * 1000000.0));
    }
}

char __fastcall hal_GetFrameTiming_56A0F0(struct hal_frame_timing *frameTiming) {
    char result;

    if (hal_FrameIntervalTSC_6D020C == UINT64_MAX) {
        hal_FrameIntervalSec_6D01F8 = 0.0f;
        hal_ResetFrameIntervalTimer_569FB0();
    } else {
        hal_UpdateFrameInterval_569FC0();
    }

    hal_AccumFrameWorkSec_6D01E0   = hal_AccumFrameWorkSec_6D01E0 + hal_FrameWorkTimeSec_6D01F4;
    hal_AccumFrameWorkCount_6D01E4 = hal_AccumFrameWorkCount_6D01E4 + 1.0f;
    hal_AccumDispatchSec_6D01E8    = hal_AccumDispatchSec_6D01E8 + hal_DispatchTimeSec_6D01F0;
    hal_AccumDispatchCount_6D01EC  = hal_AccumDispatchCount_6D01EC + 1.0f;

    frameTiming->reserved[0]   = 0.0f;
    frameTiming->reserved[1]   = 0.0f;
    frameTiming->reserved[2]   = 0.0f;
    frameTiming->frameTime     = hal_FrameWorkTimeSec_6D01F4;
    frameTiming->frameTime2    = hal_DispatchTimeSec_6D01F0;
    frameTiming->vsyncInterval = 0.0f;
    frameTiming->rawFrameTime  = hal_FrameIntervalSec_6D01F8;
    result = 1;
    frameTiming->avgFrameTime  = hal_AccumFrameWorkSec_6D01E0 / hal_AccumFrameWorkCount_6D01E4;
    frameTiming->avgFrameTime2 = hal_AccumDispatchSec_6D01E8 / hal_AccumDispatchCount_6D01EC;
    frameTiming->renderTime    = hal_RenderTime_6D021C;
    return result;
}
