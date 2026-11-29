#pragma once

/**
 * @file scene.h
 * @brief HAL frame-loop orchestrators (BeginFrame / PresentFrame).
 *
 * Two entries of the frame loop. The bodies live in @c hal_scene.c. Public so app-layer callers (WinMain
 * game thread) can drive the per-frame pipeline.
 *
 * The @c struct @c hal_scene_view layout lives in the sibling header
 * @c hal/view.h -- consumers that need the full struct (e.g.
 * backdrop.lib) include it directly. This file keeps the legacy
 * forward-only surface so unrelated consumers do not pull in
 * @c math/types.h transitively.
 *
 * Original source: hal.c (binary, 0x56A210 + 0x56E7E0).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decl -- full definition in hal/view.h. */
struct hal_scene_view;

/**
 * @brief Per-frame begin orchestrator.
 * @return 1 on success, 0 if HAL is in shutdown.
 * @details Resets bucket tables + per-frame counters + active-buffer cursors, sets up frame state for
 *          the upcoming command-buffer build pass.
 *
 * Original: hal.c
 */
char hal_BeginFrame_56A210(void);

/**
 * @brief Per-frame present orchestrator.
 * @return 1 on success, 0 on backend failure.
 * @details Acquires the render semaphore, dispatches the backend's @c PresentFrame slot (flip / swap),
 *          updates render-time tracking, frees old command blocks, toggles the buffer index, dispatches
 *          the backend's @c ExecuteCommandList slot, releases the semaphore.
 *          Spins on @c app_Instance.isActive == 0 -- the window-loss-of-focus pause path -- with the
 *          semaphore released; resumes on activation.
 *
 * Original: hal.c
 */
char hal_PresentFrame_56E7E0(void);

#ifdef __cplusplus
}
#endif
