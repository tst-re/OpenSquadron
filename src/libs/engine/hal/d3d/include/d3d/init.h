#pragma once

/**
 * @file d3d/init.h
 * @brief Public DirectDraw + Direct3D bring-up entry points the
 *        app-layer WinMain calls directly.
 *
 * @c d3d_Init publishes the backend vtable (idempotent install
 * seam). @c dd_Initialize_5812C0 brings up the DirectDraw subsystem
 * for the selected renderer type -- it is called from WinMain
 * between @c boot_EnumerateGraphicsDevices and @c hal_InitRenderer.
 *
 * The cooperative-level constant the body uses (3089) decodes to
 * @c DDSCL_FPUSETUP | @c DDSCL_MULTITHREADED | @c DDSCL_EXCLUSIVE |
 * @c DDSCL_FULLSCREEN.
 *
 * Original: dd_Initialize @ 0x5812C0.
 */

#include <stdint.h>

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Bring up the DirectDraw subsystem for the selected renderer.
 * @param rendererType 0 = Glide (no-op), 1 = D3D.
 * @param ignoredFlag Real second argument (passed in EDX); the body never reads it.
 * @param boardIndex DDraw device index to select.
 * @return 1 on success, 0 on failure.
 * @details Renderer type 0 (Glide legacy): clears DD pointers and succeeds without any DDraw calls.
 *          Renderer type 1 (D3D): enumerates DDraw devices, matches @p boardIndex, creates an @c
 *          IDirectDraw and QIs up to @c IDirectDraw4, queries caps, sets exclusive fullscreen
 *          cooperative level.
 */
char __fastcall dd_Initialize_5812C0(uint8_t rendererType,
                                     uint8_t ignoredFlag,
                                     uint8_t boardIndex);

struct hal_device_list;

/**
 * @brief Enumerate the DirectDraw devices into @p deviceList.
 * @param deviceList Device list to append to (ECX).
 * @return HRESULT of DirectDrawEnumerateExA.
 * @details Zeroes d3d_DDState_6D26E8.ddDeviceCount, then runs
 *          DirectDrawEnumerateExA(d3d_EnumDevicesCallback_57B8E0, deviceList,
 *          DDENUM_NONDISPLAYDEVICES); each 3D-capable device with usable 16-bit (or, failing that, any)
 *          display modes is appended to @p deviceList. The D3D part of
 *          boot_EnumerateGraphicsDevices_587D60, which passes &boot_DeviceList_6DF628.
 */
HRESULT __fastcall d3d_EnumerateDevices_57B8C0(struct hal_device_list *deviceList);

/* ------------------------------------------------------------------ */
/*  Reimplementation-only dev extension: windowed mode                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Reimpl-only flag: 1 = swap @c DDSCL_FULLSCREEN | @c DDSCL_EXCLUSIVE
 *        for @c DDSCL_NORMAL in @c dd_Initialize_5812C0 and skip
 *        @c IDirectDraw4::SetDisplayMode in @c d3d_SetDisplayMode_57BBF0
 *        in favour of a plain primary + clipper + offscreen-back chain.
 *
 * Default 0: the original exclusive fullscreen path, like the binary.
 * Windowed mode is a forced mode: set the @c OPENSQUADRON_WINDOWED=1
 * environment variable (read in @c WinMain); @c OPENSQUADRON_WINDOWED=0
 * keeps fullscreen explicitly. The client size follows the render
 * resolution (@c -w / @c -h).
 *
 * NOT part of the original binary's behaviour. Marked @b dev so the
 * faithful-port story stays intact when the flag is left at zero.
 *
 * Inspired by the equivalent extension in the prior reimpl attempt
 * (now archived under @c src_old/), referenced as a one-time
 * comparison during M14.3 follow-up debugging. The two affected
 * function bodies in this lib (dd_Initialize_5812C0 and
 * d3d_SetDisplayMode_57BBF0) gain conditional windowed branches;
 * surrounding code paths are untouched.
 */
extern int d3d_WindowedMode_dev;

/**
 * @brief [WINDOWED-DEV] Windowing-layer per-frame present for the windowed dev build.
 *
 * No-op when @c d3d_WindowedMode_dev is 0 (faithful fullscreen): the primary surface
 * IS the visible front buffer, so 2D writes appear immediately and no flip is needed.
 * When windowed, the offscreen back buffer reaches the window only via a
 * @c d3d_FlipSurface_578C10 Blt; this hook performs that flip once per frame, guarded
 * by the HAL render semaphore (@c hal_Lock_56E930 / @c hal_Unlock_56E940) so it
 * serializes against any async surface access.
 *
 * Called once per frame from the game (frame-loop) thread by @c FettMain_FruteLoop,
 * replacing the previous in-loop windowed flip branch so the frame loop runs the
 * faithful present block in both modes. NOT part of the original binary's behaviour.
 */
void d3d_PresentWindowed_dev(void);

/**
 * @brief Releases the DirectDraw object and its surfaces; safe to call when none exist.
 */
void dd_ShutdownDirectDraw_5814E0(void);

#ifdef __cplusplus
}
#endif
