#pragma once

/**
 * @file lifecycle.h
 * @brief HAL lifecycle -- initialise renderer / set display mode /
 *        restore on Alt-Tab recovery / shut down.
 *
 * Entry points:
 *
 *   - @ref hal_InitRenderer_56EB10      -- full stack init (WinMain)
 *   - @ref hal_InitState_56EC00         -- display/render state init
 *                                          (called from InitRenderer
 *                                          and SetDisplayMode)
 *   - @ref hal_SetDisplayMode_56EDD0    -- change resolution
 *   - @ref hal_ReleaseDisplayMode_56EF00 -- Alt-Tab teardown
 *   - @ref hal_RestoreDisplayMode_56EF20 -- Alt-Tab restore
 *   - @ref hal_Shutdown_56EED0          -- free chains and materials
 *   - @ref hal_RenderShutdown_56EE50    -- full renderer teardown (WinMain)
 *
 * Backend-specific work (Glide / Direct3D) goes through
 * @ref hal_backend_vtable; the original branches on
 * @c app_RendererState_790830.rendererType.
 *
 * Also owns the HAL-global state structs (@c hal_DisplayState_7907E0,
 * @c hal_RenderState_790818) and the transform / vertex buffer pairs.
 *
 * Original source file: hal.c (binary).
 */

#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the renderer.
 * @param width Screen width.
 * @param height Screen height.
 * @param bpp Bits per pixel.
 * @param backHeight Back-buffer height.
 * @param extraHeight Extra height.
 * @param reserved Not read.
 * @param vsync Not read.
 * @param rendererType 0 Glide, 1 D3D (latched by hal_InitState).
 * @param flags Backend render flags.
 * @param boardIndex Hardware device index.
 * @return 1 on success, 0 on failure.
 * @details Calls the backend's @c InitRenderer slot; on success runs hal_InitState, ClearHooks,
 *          InitHookTimer and creates the flip and render semaphores. Logs "*** Gfx driver level could
 *          not be initialized." when the backend fails and "*** Logic level could not be initialized
 *          (Out of memory?)." when hal_InitState fails.
 */
char __fastcall hal_InitRenderer_56EB10(int16_t width, int16_t height,
                                        int bpp,
                                        int16_t backHeight, int16_t extraHeight,
                                        int reserved,
                                        int vsync,
                                        uint8_t rendererType,
                                        char flags,
                                        int boardIndex);

/**
 * @brief Populate the HAL-global display / render state.
 */
char __fastcall hal_InitState_56EC00(int16_t width, int16_t height,
                                     int16_t bpp,
                                     int16_t backHeight, int16_t extraHeight,
                                     uint8_t rendererType);

/**
 * @brief Free both vertex chains and all materials, clear the frame state.
 */
void hal_Shutdown_56EED0(void);

/**
 * @brief Full renderer teardown: stop hook timer, close the flip semaphore, free chains, transform
 *        buffers and textures, run backend shutdown, close the render semaphore.
 */
char hal_RenderShutdown_56EE50(void);

/**
 * @brief Change resolution by calling the backend's @c SetDisplayMode slot, then hal_InitState on
 *        success.
 */
char __fastcall hal_SetDisplayMode_56EDD0(int16_t width, int16_t height,
                                          int bpp,
                                          int16_t backHeight, int16_t extraHeight,
                                          int reserved, int vsync,
                                          uint8_t rendererType,
                                          char flags);

/**
 * @brief Release the display mode on Alt-Tab / app deactivation.
 */
int hal_ReleaseDisplayMode_56EF00(void);

/**
 * @brief Restore the display mode on Alt-Tab recovery.
 */
int hal_RestoreDisplayMode_56EF20(void);

#ifdef __cplusplus
}
#endif
