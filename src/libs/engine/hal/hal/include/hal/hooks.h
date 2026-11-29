#pragma once

/**
 * @file hooks.h
 * @brief Periodic hook-callback registry -- up to 8 function pointers
 *        invoked by a 10 ms Win32 multimedia timer.
 *
 * Original source file: hal_hook.c (binary; specific TU clustered at
 * 0x57C700..0x57C890). Tables live in @c hal_Hooks_7907F4 (8 slots);
 * lifecycle events in @c hal_HookSemaphore_6D26EC,
 * @c hal_HookQuitEvent_6D26F0, and a private @c hal_HookDoneEvent_6D26F8.
 */

#include <windows.h>
#include <mmsystem.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Callback signature: void-return, no arguments (cdecl). */
typedef void (*hal_hook_callback)(void);

/**
 * @brief Register a periodic callback (max 8 active hooks).
 * @return 1 on success, 0 if the table is full.
 *
 * Original: hal_hook.c
 */
char __fastcall hal_RegisterHook_57C700(hal_hook_callback callback);

/**
 * @brief Remove a previously-registered callback.
 *
 * Original: hal_hook.c
 */
void __fastcall hal_UnregisterHook_57C730(hal_hook_callback callback);

/**
 * @brief Zero all 8 slots in the callback table.
 */
void __cdecl hal_ClearHooks_57C760(void);

/**
 * @brief Create the hook quit + done events + semaphore and start the 10 ms multimedia timer.
 *
 * Original: hal_hook.c
 */
void __cdecl hal_InitHookTimer_57C780(void);

/**
 * @brief Multimedia-timer ISR: on a normal tick, acquire the hook semaphore and fire every non-NULL
 *        registered hook.
 * @details If the quit event is signalled, close the semaphore, kill the timer, and set the done event.
 */
void CALLBACK hal_HookTimerCallback_57C810(UINT uTimerID, UINT uMsg,
                                           DWORD_PTR dwUser,
                                           DWORD_PTR dw1, DWORD_PTR dw2);

/**
 * @brief Signal the quit event and block until the timer callback acknowledges the shutdown via the
 *        done event.
 *
 * Original: hal_hook.c
 */
void __cdecl hal_ShutdownHookTimer_57C890(void);

/* ------------------------------------------------------------------ */
/*  Test-only API -- not in the original binary                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Test-only: directly invoke the hook callback chain without
 *        spinning up the multimedia timer. Drives the same path the
 *        ISR takes on a normal tick.
 *
 * Not present in the original binary.
 */
void hal_test_FireHooks(void);

#ifdef __cplusplus
}
#endif
