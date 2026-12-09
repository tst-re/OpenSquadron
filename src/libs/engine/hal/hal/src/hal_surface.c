/**
 * @file hal_surface.c
 * @brief HAL surface lock, semaphores, dirty latch, quit handshake and
 *        screenshot capture (hal.c @ 0x56E7C0..0x56F060, 0x56EBD0, 0x56EF50).
 *
 * hal_LockSurface_56EF80 takes the render and flip semaphores, then (1) with
 * a mock surface installed (hal_test_SetMockSurface) copies its descriptor,
 * (2) otherwise dispatches through the backend LockSurface slot, (3) without
 * a backend returns 0. The mock-surface bypass is not in the original.
 */

#include <string.h>

#include "hal/backend.h"
#include "hal/surface.h"
#include "internal/hal_surface_internal.h"
#include "internal/hal_lifecycle_internal.h" /* hal_DisplayState_7907E0 */
#include "boot/app_state.h" /* app_RendererState_790830 / app_Instance_796620 */
#include "boot/lifecycle.h" /* boot_QuitEvent_6DF408 / boot_SignalDone_588010 */
#include "gsys/log.h"       /* gsys_ReportAssert */
#include "gsys/memory.h"    /* gsys_Malloc_5846F0 */

/** Assert that reports and returns; execution continues after it. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Assertion constants                                                */
/* ------------------------------------------------------------------ */

static const char HAL_RENDER_SEMAPHORE_CREATESEMAPHORE_NULL_1_1_NULL_NEQ_NULL_63B150[] =
    "(hal_render_semaphore=CreateSemaphore(NULL,1,1,NULL))!=NULL";
static const char HAL_C_63B04C[] = "hal.c";

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

struct hal_lock_info hal_mock_surface;
int                  hal_mock_surface_active;

HANDLE hal_RenderSemaphore_6D0224;
HANDLE hal_FlipSemaphore_6D0228;

/* ------------------------------------------------------------------ */
/*  Semaphore creation                                                 */
/* ------------------------------------------------------------------ */

void hal_CreateRenderSemaphore_56EBD0(void) {
    hal_RenderSemaphore_6D0224 = CreateSemaphoreA(0, 1, 1, 0);
    if (!hal_RenderSemaphore_6D0224) {
        _assert(HAL_RENDER_SEMAPHORE_CREATESEMAPHORE_NULL_1_1_NULL_NEQ_NULL_63B150,
                HAL_C_63B04C, 2576);
    }
}

HANDLE hal_CreateFlipSemaphore_56EF50(void) {
    HANDLE result = CreateSemaphoreA(0, 1, 1, 0);
    hal_FlipSemaphore_6D0228 = result;
    return result;
}

void __cdecl hal_CloseRenderSemaphore_56EEC0(void) {
    CloseHandle(hal_RenderSemaphore_6D0224);
}

void __cdecl hal_CloseFlipSemaphore_56EF70(void) {
    CloseHandle(hal_FlipSemaphore_6D0228);
}

/* ------------------------------------------------------------------ */
/*  Semaphore primitives                                               */
/* ------------------------------------------------------------------ */

DWORD hal_Lock_56E930(void) {
    return WaitForSingleObject(hal_RenderSemaphore_6D0224, 0xFFFFFFFFu);
}

BOOL hal_Unlock_56E940(void) {
    return ReleaseSemaphore(hal_RenderSemaphore_6D0224, 1, 0);
}

DWORD hal_LockFlip_56EFC0(void) {
    return WaitForSingleObject(hal_FlipSemaphore_6D0228, 0xFFFFFFFFu);
}

BOOL hal_UnlockFlip_56F020(void) {
    return ReleaseSemaphore(hal_FlipSemaphore_6D0228, 1, 0);
}

void hal_WaitForIdle_56E7C0(void) {
}

/* ------------------------------------------------------------------ */
/*  Surface lock / unlock                                              */
/* ------------------------------------------------------------------ */

char __fastcall hal_LockSurface_56EF80(char useBackBuffer, struct hal_lock_info *lockInfo) {
    (void)hal_Lock_56E930();
    (void)hal_LockFlip_56EFC0();

    /* Mock surface installed: copy its descriptor without touching the backend. */
    if (hal_mock_surface_active) {
        if (!lockInfo) {
            return 0;
        }
        *lockInfo = hal_mock_surface;
        return 1;
    }

    {
        const struct hal_backend_vtable *backend = hal_active_backend;
        if (backend && backend->LockSurface) {
            return backend->LockSurface(useBackBuffer, lockInfo);
        }
    }

    return 0;
}

char hal_UnlockSurface_56EFD0(void) {
    char result = 0;

    if (hal_mock_surface_active) {
        result = 1;
    } else {
        const struct hal_backend_vtable *backend = hal_active_backend;
        if (backend && backend->UnlockSurface) {
            result = backend->UnlockSurface();
        }
    }

    (void)hal_UnlockFlip_56F020();
    (void)hal_Unlock_56E940();
    return result;
}

/* ------------------------------------------------------------------ */
/*  Mock-surface test hooks (not in the original)                      */
/* ------------------------------------------------------------------ */

void hal_test_SetMockSurface(const struct hal_lock_info *info) {
    if (!info) {
        hal_test_ClearMockSurface();
        return;
    }
    hal_mock_surface = *info;
    hal_mock_surface_active = 1;
}

void hal_test_ClearMockSurface(void) {
    memset(&hal_mock_surface, 0, sizeof(hal_mock_surface));
    hal_mock_surface_active = 0;
}

/** @brief Returns app_RendererState_790830.dirtyFlag and clears it. */
char hal_ConsumeDirtyFlag_56EAC0(void)
{
    char result = (char)app_RendererState_790830.dirtyFlag;
    app_RendererState_790830.dirtyFlag = 0;
    return result;
}

/** @brief Render-thread side of the quit handshake (wait for idle, post the quit, wait for the acknowledgement). */
void __cdecl hal_PostQuitAndWait_56EEF0(void) {
    hal_WaitForIdle_56E7C0();
    SendMessageA(app_Instance_796620.handle, WM_DESTROY, 0, 0);
    WaitForSingleObject(boot_QuitEvent_6DF408, 0xFFFFFFFFu);
    boot_SignalDone_588010();
}

/* ------------------------------------------------------------------ */
/*  Screenshot capture                                                 */
/* ------------------------------------------------------------------ */

char __fastcall hal_CaptureScreenshot_56F060(void     **outBuffer,
                                             uint16_t  *outWidth,
                                             uint16_t  *outHeight,
                                             uint8_t   *outBpp) {
    void         *buffer;
    uint16_t      height;
    uint8_t       rBits;
    uint8_t      *dst;
    uint32_t     *rowStart;
    uint32_t      pixel;
    uint32_t      col;
    uint8_t      *dstChannel;
    int           moreRows;
    uint8_t       rMask;
    uint8_t       gMask;
    uint8_t       bMask;
    uint8_t       gRight, bRight, rRight;
    uint8_t       rLeft, gLeft, bLeft;
    uint32_t     *src;
    uint32_t     *rowStartSaved;
    int           row;
    struct hal_lock_info lockInfo;

    if (!app_Instance_796620.isActive || !hal_LockSurface_56EF80((uint8_t)0x80, &lockInfo)) {
        return 0;
    }
    buffer = gsys_Malloc_5846F0(
        3u * (unsigned int)hal_DisplayState_7907E0.width
           * (unsigned int)hal_DisplayState_7907E0.totalHeight, 0);
    *outBuffer = buffer;
    if (!buffer) {
        hal_UnlockSurface_56EFD0();
        return 0;
    }
    *outWidth  = lockInfo.width;
    height     = lockInfo.height;
    rBits      = lockInfo.rBits;
    *outHeight = lockInfo.height;
    *outBpp    = 24;
    dst = (uint8_t *)*outBuffer;
    row = 0;

    rMask    = (uint8_t)((1 << rBits) - 1);
    gMask    = (uint8_t)((1 << lockInfo.gBits) - 1);
    rLeft    = (uint8_t)(8 - rBits);
    bMask    = (uint8_t)((1 << lockInfo.bBits) - 1);
    gLeft    = (uint8_t)(8 - lockInfo.gBits);
    rRight   = (uint8_t)(rBits - (8 - rBits));
    rowStart = (uint32_t *)lockInfo.pixels;
    bLeft    = (uint8_t)(8 - lockInfo.bBits);
    gRight   = (uint8_t)(lockInfo.gBits - (8 - lockInfo.gBits));
    bRight   = (uint8_t)(lockInfo.bBits - (8 - lockInfo.bBits));
    rowStartSaved = (uint32_t *)lockInfo.pixels;
    if (height) {
        pixel = ((uint32_t)(uintptr_t)outHeight & ~0xFFu) | rMask;
        do {
            col = 0;
            src = rowStart;
            if (lockInfo.width) {
                do {
                    switch (lockInfo.bitsPerPixel) {
                    case 15:
                    case 16:
                        pixel = *(uint16_t *)src;
                        src = (uint32_t *)((char *)src + 2);
                        break;
                    case 24:
                        pixel = *src;
                        src = (uint32_t *)((char *)src + 3);
                        break;
                    case 32:
                        pixel = *src;
                        src = src + 1;
                        break;
                    default:
                        break;
                    }
                    *dst = (uint8_t)(((uint8_t)(rMask & (pixel >> lockInfo.rShift)) >> rRight)
                                   | ((rMask & (uint8_t)(pixel >> lockInfo.rShift)) << rLeft));
                    dstChannel = dst + 1;
                    *dstChannel++ = (uint8_t)(((uint8_t)(gMask & (pixel >> lockInfo.gShift)) >> gRight)
                                            | ((gMask & (uint8_t)(pixel >> lockInfo.gShift)) << gLeft));
                    *dstChannel = (uint8_t)(((uint8_t)(bMask & (pixel >> lockInfo.bShift)) >> bRight)
                                          | ((bMask & (uint8_t)(pixel >> lockInfo.bShift)) << bLeft));
                    dst = dstChannel + 1;
                    ++col;
                } while (col < lockInfo.width);
                rowStart = rowStartSaved;
            }
            rowStart = (uint32_t *)((char *)rowStart + lockInfo.stride);
            moreRows = (unsigned int)(row + 1) < (unsigned int)lockInfo.height;
            rowStartSaved = rowStart;
            ++row;
        } while (moreRows);
    }
    hal_UnlockSurface_56EFD0();
    hal_UnlockFlip_56F020();
    hal_Unlock_56E940();
    return 1;
}
