#pragma once

/**
 * @file hal_hooks_internal.h
 * @brief Hook-registry private state: storage for the 8-slot callback
 *        table, event/semaphore handles, and the multimedia timer id.
 */

#include <windows.h>

#include "hal/hooks.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 7907F4 -- 8-slot callback table. NULL slot == empty. */
extern hal_hook_callback hal_Hooks_7907F4[8];

/** @brief 6D26EC -- binary semaphore guarding the hook-fire critical
 *  section. Non-NULL after @c hal_InitHookTimer_57C780. */
extern HANDLE hal_HookSemaphore_6D26EC;

/** @brief 6D26F0 -- manual-reset event signalled by
 *  @c hal_ShutdownHookTimer_57C890 to request teardown. */
extern HANDLE hal_HookQuitEvent_6D26F0;

/** @brief 6D26F4 -- multimedia-timer id returned by @c timeSetEvent. */
extern UINT hal_HookTimerId_6D26F4;

/** @brief 6D26F8 -- manual-reset event set by the timer callback on shutdown. */
extern HANDLE hal_HookDoneEvent_6D26F8;

#ifdef __cplusplus
}
#endif
