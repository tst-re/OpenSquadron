/**
 * @file hal_scene.c
 * @brief Frame-loop orchestrators.
 *
 * Ports:
 *   - hal_SetActiveBuffers_56A2C0 (0x56A2C0)
 *   - hal_ResetRenderState_56A080 (0x56A080)
 *   - hal_BeginFrame_56A210 (0x56A210)
 *   - hal_PresentFrame_56E7E0 (0x56E7E0)
 *
 * Frame lifecycle:
 *   BeginFrame
 *     -> SetActiveBuffers           (reset per-frame cursors)
 *     -> ClearFrameState            (reset per-frame counters)
 *     -> (game code builds commands via Build* / Emit*)
 *   PresentFrame
 *     -> hal_UpdateFrameWorkTime
 *     -> wait render semaphore (pause while inactive, quit handshake)
 *     -> Backend.PresentFrame       (flip; result ignored)
 *     -> hal_UpdateRenderTime + snapshot
 *     -> hal_ResetFrameWorkTimer
 *     -> hal_FreeOldCommandBlocks
 *     -> toggle buffer index
 *     -> Backend.ExecuteCommandList (dispatch the chain)
 *     -> release render semaphore
 *
 * The original branches on app_RendererState_790830.rendererType; here the
 * branches go through the hal_backend_vtable slots PresentFrame and
 * ExecuteCommandList. No Glide backend is built (docs/DEFERRED.md, D1).
 */

#include <stdint.h>
#include <windows.h>

#include "boot/app_state.h"
#include "boot/lifecycle.h"
#include "boot/tsc.h"

#include "hal/backend.h"
#include "hal/command.h"
#include "hal/frame.h"
#include "hal/surface.h"
#include "hal/types.h"
#include "internal/hal_command_internal.h"
#include "internal/hal_frame_internal.h"
#include "internal/hal_lifecycle_internal.h"

/* ------------------------------------------------------------------ */
/*  hal_SetActiveBuffers_56A2C0                                        */
/* ------------------------------------------------------------------ */

/** @brief Resets the per-frame-chain cursors after a per-object Build temporarily aimed them at the
 *  object's cachedBlocks/cachedDrawList cells. */
void __stdcall hal_SetActiveBuffers_56A2C0(void) {
    hal_LastBlockCellPtr_743160 = &hal_LastBlockCell_73D7D8;
    hal_FirstBlockCellPtr_741D40 =
        &hal_VertexBuffers_743168[hal_RenderState_790818.bufferIndex];
}

/* ------------------------------------------------------------------ */
/*  hal_ResetRenderState_56A080                                        */
/* ------------------------------------------------------------------ */

/** @brief Zeroes the accumulators and times, sets the render and frame-interval stamps to the all-ones
 *  "not taken" value, then takes the frame-work stamp. */
void hal_ResetRenderState_56A080(void) {
    hal_AccumFrameWorkSec_6D01E0   = 0.0f;
    hal_AccumFrameWorkCount_6D01E4 = 0.0f;
    hal_AccumDispatchSec_6D01E8    = 0.0f;
    hal_AccumDispatchCount_6D01EC  = 0.0f;
    hal_DispatchTimeSec_6D01F0     = 0.0f;
    hal_FrameWorkTimeSec_6D01F4    = 0.0f;
    hal_RenderTime_6D021C          = 0.0f;
    hal_RenderTSC_6D0214           = UINT64_MAX;
    hal_FrameIntervalTSC_6D020C    = UINT64_MAX;
    hal_ResetFrameWorkTimer_569F60();
}

/* ------------------------------------------------------------------ */
/*  hal_BeginFrame_56A210                                              */
/* ------------------------------------------------------------------ */

char hal_BeginFrame_56A210(void) {
    struct hal_command_block  *oldList;
    struct hal_transform_pair *transformPair;

    hal_ObjectCount_73D7B0        = 0;
    hal_HeightmapTileCount_73D7B8 = 0;
    oldList = hal_VertexBuffers_743168[hal_RenderState_790818.bufferIndex];
    hal_TriangleCount_73D7B4      = 0;
    hal_FreeLinkedList_569EE0(oldList);
    hal_LastBlockCell_73D7D8 = 0;
    hal_VertexBuffers_743168[hal_RenderState_790818.bufferIndex] = 0;
    hal_SetActiveBuffers_56A2C0();
    hal_OldBlockListCount_73D7C0 = 0;
    hal_DrawListTail_73DBE0      = 0;
    hal_VertexCount_797E68       = 0;
    transformPair = hal_TransformBufferPair_73D7D0[hal_RenderState_790818.bufferIndex];
    hal_NeedsBorderClear_6D0220  = hal_BorderClearFlag_79082E;
    hal_TransformCursor_73D7C4   = transformPair;
    hal_ClearFrameState_56A1C0();
    return 1;
}

/* ------------------------------------------------------------------ */
/*  hal_PresentFrame_56E7E0                                            */
/* ------------------------------------------------------------------ */

char hal_PresentFrame_56E7E0(void) {
    char presentResult;
    const struct hal_backend_vtable *backend;

    hal_UpdateFrameWorkTime_569F70();
    WaitForSingleObject(hal_RenderSemaphore_6D0224, INFINITE);
    if (app_Instance_796620.isActive) {
        if (boot_CheckQuitEvent_587FF0()) {
            ReleaseSemaphore(hal_RenderSemaphore_6D0224, 1, 0);
            boot_SignalDone_588010();
        }
    } else {
        ReleaseSemaphore(hal_RenderSemaphore_6D0224, 1, 0);
        do {
            if (boot_CheckQuitEvent_587FF0()) {
                boot_SignalDone_588010();
            }
            Sleep(50u);
        } while (!app_Instance_796620.isActive);
        WaitForSingleObject(hal_RenderSemaphore_6D0224, INFINITE);
    }

    presentResult = 0;
    backend = hal_active_backend;
    if (backend && backend->PresentFrame) {
        (void)backend->PresentFrame();
        hal_UpdateRenderTime_56A010();
        hal_SnapshotRenderTSC_56A000();
        hal_ResetFrameWorkTimer_569F60();
        hal_FreeOldCommandBlocks_56E900();
        hal_RenderState_790818.bufferIndex ^= 1u;
        if (backend->ExecuteCommandList) {
            presentResult = backend->ExecuteCommandList(
                (struct hal_command_block *)hal_RenderCmdPtr_73D7C8);
        }
    }
    ReleaseSemaphore(hal_RenderSemaphore_6D0224, 1, 0);
    return presentResult;
}
