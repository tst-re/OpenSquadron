#pragma once

/**
 * @file hal_lifecycle_internal.h
 * @brief Private externs for the HAL lifecycle globals.
 *
 * Globals defined in hal_lifecycle.c:
 *   - hal_DisplayState_7907E0, hal_RenderState_790818 (state)
 *   - hal_TransformBufferPair_73D7D0, hal_VertexBufferPair_7905D0
 *
 * Globals defined in hal_surface.c: the render and flip semaphores.
 */

#include <stdint.h>
#include <windows.h>

#include "hal/lifecycle.h"
#include "hal/material.h"
#include "hal/texture.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

_Static_assert(sizeof(struct hal_device_list) == 0x460,
               "hal_device_list size changed -- regenerate layout guard.");

/* ------------------------------------------------------------------ */
/*  HAL-owned lifecycle globals                                        */
/* ------------------------------------------------------------------ */

extern struct hal_display_state hal_DisplayState_7907E0;
extern struct hal_render_state  hal_RenderState_790818;

/** @brief 6D0224 / 6D0228 -- render + flip semaphore handles (defined in
 *  hal_surface.c). */
extern HANDLE hal_RenderSemaphore_6D0224;
extern HANDLE hal_FlipSemaphore_6D0228;

/** @brief 73D7D0 / 7905D0 -- double-buffered transform (0x6000 B) and vertex
 *  (0xC000 B) buffers, indexed by hal_RenderState_790818.bufferIndex. */
extern void *hal_TransformBufferPair_73D7D0[2];
extern void *hal_VertexBufferPair_7905D0[2];

/** @brief Resets the frame timers (hal_scene.c). */
void hal_ResetRenderState_56A080(void);

#ifdef __cplusplus
}
#endif
