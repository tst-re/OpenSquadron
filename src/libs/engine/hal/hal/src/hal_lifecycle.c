/**
 * @file hal_lifecycle.c
 * @brief HAL lifecycle -- init / set-display-mode / release+restore /
 *        shutdown (hal.c @ 0x56EB10..0x56EF20).
 *
 * The backend calls go through hal_backend_vtable in place of the original's
 * branch on the rendererType argument (0 Glide, 1 D3D, other: success is the
 * low byte of extraHeight). No Glide backend is built (docs/DEFERRED.md, D1);
 * without an installed backend the init and display-mode calls fail.
 *
 * boot_HalInitialized_6DF520 is read by app_MainWndProc and written only by
 * WinMain; nothing in this file writes it.
 */

#include <string.h>

#include "hal/backend.h"
#include "hal/command.h"
#include "hal/frame.h"
#include "hal/hooks.h"
#include "hal/lifecycle.h"
#include "hal/material.h"
#include "hal/state.h"
#include "hal/surface.h"
#include "hal/texture.h"

#include "boot/app_state.h"
#include "boot/log.h"

#include "gsys/memory.h"

#include "internal/hal_frame_internal.h"
#include "internal/hal_lifecycle_internal.h"
#include "internal/hal_state_internal.h"

/* ------------------------------------------------------------------ */
/*  Strings                                                            */
/* ------------------------------------------------------------------ */

static const char LOGIC_LEVEL_COULD_NOT_BE_INITIALIZED_OUT_OF_MEMORY_63B0E4[] =
    "*** Logic level could not be initialized (Out of memory?).";
static const char GFX_DRIVER_LEVEL_COULD_NOT_BE_INITIALIZED_63B120[] =
    "*** Gfx driver level could not be initialized.";

/* ------------------------------------------------------------------ */
/*  Lifecycle-owned globals                                            */
/* ------------------------------------------------------------------ */

struct hal_display_state hal_DisplayState_7907E0;
struct hal_render_state  hal_RenderState_790818;

/** Double-buffered transform buffers (0x6000 B each), index = bufferIndex. */
void *hal_TransformBufferPair_73D7D0[2];
/** Double-buffered vertex buffers (0xC000 B each), index = bufferIndex. */
void *hal_VertexBufferPair_7905D0[2];

/* ------------------------------------------------------------------ */
/*  hal_InitRenderer_56EB10                                            */
/* ------------------------------------------------------------------ */

char __fastcall hal_InitRenderer_56EB10(int16_t width, int16_t height,
                                        int bpp,
                                        int16_t backHeight, int16_t extraHeight,
                                        int reserved,
                                        int vsync,
                                        uint8_t rendererType,
                                        char flags,
                                        int boardIndex) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    char inited = 0;

    (void)reserved;
    (void)vsync;

    if (backend && backend->InitRenderer) {
        inited = backend->InitRenderer(width, height, bpp,
                                       backHeight, extraHeight,
                                       flags, boardIndex);
    }

    if (inited) {
        if (hal_InitState_56EC00(width, height, (int16_t)bpp,
                                 backHeight, extraHeight, rendererType)) {
            hal_ClearHooks_57C760();
            hal_InitHookTimer_57C780();
            hal_CreateFlipSemaphore_56EF50();
            hal_CreateRenderSemaphore_56EBD0();
            return 1;
        }
        app_LogMessage_587A10(LOGIC_LEVEL_COULD_NOT_BE_INITIALIZED_OUT_OF_MEMORY_63B0E4);
        return 0;
    }

    app_LogMessage_587A10(GFX_DRIVER_LEVEL_COULD_NOT_BE_INITIALIZED_63B120);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  hal_InitState_56EC00                                               */
/* ------------------------------------------------------------------ */

char __fastcall hal_InitState_56EC00(int16_t width, int16_t height,
                                     int16_t bpp,
                                     int16_t backHeight, int16_t extraHeight,
                                     uint8_t rendererType) {
    struct hal_material  material;
    int                  slot;

    hal_DisplayState_7907E0.height      = height;
    hal_DisplayState_7907E0.backHeight  = backHeight;
    hal_DisplayState_7907E0.width       = width;
    hal_DisplayState_7907E0.bpp         = bpp;
    hal_DisplayState_7907E0.totalHeight = (int16_t)(extraHeight + backHeight + height);
    hal_DisplayState_7907E0.aspectRatio = 1.3333334f;
    app_RendererState_790830.rendererType = rendererType;
    hal_RenderState_790818.bufferIndex = 0;
    app_RendererState_790830.dirtyFlag = 0;
    hal_VertexBuffers_743168[0] = 0;
    hal_VertexBuffers_743168[1] = 0;
    for (slot = 0; slot < HAL_MATERIAL_COUNT; ++slot) {
        hal_Materials_79AE80[slot].type = 0;
    }

    memset(&material, 0, sizeof(material));
    strcpy(material.name, "mat_default");
    material.type = 2;
    if (hal_CreateMaterial_5698B0(&material, NULL, 1) != -1) {
        hal_TransformBufferPair_73D7D0[0] = gsys_Malloc_5846F0(0x6000u, 0);
        if (hal_TransformBufferPair_73D7D0[0]) {
            hal_TransformBufferPair_73D7D0[1] = gsys_Malloc_5846F0(0x6000u, 0);
            if (hal_TransformBufferPair_73D7D0[1]) {
                hal_VertexBufferPair_7905D0[0] = gsys_Malloc_5846F0(0xC000u, 0);
                if (hal_VertexBufferPair_7905D0[0]) {
                    hal_VertexBufferPair_7905D0[1] = gsys_Malloc_5846F0(0xC000u, 0);
                    if (hal_VertexBufferPair_7905D0[1]) {
                        hal_InitTextures_5696A0();
                        hal_ResetBucketTables_56A2F0();
                        hal_SetDefaultFog_56EDB0();
                        hal_SetFogEnabled_56EA60(0);
                        hal_SetClearColor_56EA70(0, 0, 0x3C);
                        hal_SetClearEnabled_56EA90(1u);
                        hal_SetClearDepthEnabled_56EAA0(1);
                        hal_SetClearColorEnabled_56EAB0(1);
                        hal_SetClipRegionList_56DF70(0);
                        hal_CurrentFrameId_790814 = 1;
                        hal_DisplayState_7907E0.ditherMode = 2;
                        hal_RenderState_790818.alphaTestSupported =
                            (uint8_t)hal_GetAlphaTestSupported_56B490();
                        hal_ResetBorderClear_56E320();
                        hal_ResetRenderState_56A080();
                        return 1;
                    }
                    gsys_free_584960(hal_VertexBufferPair_7905D0[0]);
                }
                gsys_free_584960(hal_TransformBufferPair_73D7D0[1]);
            }
            gsys_free_584960(hal_TransformBufferPair_73D7D0[0]);
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Shutdown                                                           */
/* ------------------------------------------------------------------ */

void hal_Shutdown_56EED0(void) {
    hal_FreeLinkedList_569EE0(hal_VertexBuffers_743168[0]);
    hal_FreeLinkedList_569EE0(hal_VertexBuffers_743168[1]);
    hal_FreeAllMaterials_569850();
    hal_ClearFrameState_56A1C0();
}

char hal_RenderShutdown_56EE50(void) {
    const struct hal_backend_vtable *backend;

    hal_ShutdownHookTimer_57C890();
    hal_CloseFlipSemaphore_56EF70();
    hal_FreeLinkedList_569EE0(hal_VertexBuffers_743168[0]);
    hal_FreeLinkedList_569EE0(hal_VertexBuffers_743168[1]);
    if (hal_TransformBufferPair_73D7D0[0]) {
        gsys_free_584960(hal_TransformBufferPair_73D7D0[0]);
    }
    if (hal_TransformBufferPair_73D7D0[1]) {
        gsys_free_584960(hal_TransformBufferPair_73D7D0[1]);
    }
    hal_FreeAllTextures_5696C0();
    backend = hal_active_backend;
    if (backend && backend->ShutdownRenderer) {
        backend->ShutdownRenderer();
    }
    hal_CloseRenderSemaphore_56EEC0();
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Display-mode lifecycle                                             */
/* ------------------------------------------------------------------ */

char __fastcall hal_SetDisplayMode_56EDD0(int16_t width, int16_t height,
                                          int bpp,
                                          int16_t backHeight, int16_t extraHeight,
                                          int reserved, int vsync,
                                          uint8_t rendererType,
                                          char flags) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    char result = 0;

    (void)reserved;
    (void)vsync;

    if (backend && backend->SetDisplayMode) {
        result = backend->SetDisplayMode(width, height, bpp,
                                         backHeight, extraHeight, flags);
    }
    if (result) {
        return hal_InitState_56EC00(width, height, (int16_t)bpp,
                                    backHeight, extraHeight, rendererType);
    }
    return result;
}

int hal_ReleaseDisplayMode_56EF00(void) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->ReleaseDisplayMode) {
        return (int)backend->ReleaseDisplayMode();
    }
    return 0;
}

int hal_RestoreDisplayMode_56EF20(void) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    app_RendererState_790830.dirtyFlag = 1;
    if (backend && backend->RestoreDisplayMode) {
        return (int)backend->RestoreDisplayMode();
    }
    return 0;
}
