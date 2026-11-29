/**
 * @file hal_hook.c
 * @brief Periodic hook-callback registry and the 10 ms Win32 multimedia
 *        timer that fires it (hal_hook.c @ 0x57C700..0x57C890).
 *
 * Eight callback slots (hal_Hooks_7907F4) are called in order on every timer
 * tick, under hal_HookSemaphore_6D26EC. The tick callback tests
 * hal_HookQuitEvent_6D26F0 with a zero wait: unsignalled is a normal tick,
 * signalled starts the teardown (close semaphore, kill timer, end period, set
 * hal_HookDoneEvent_6D26F8). Register / Unregister / Clear do not take the
 * semaphore. The two events are never closed.
 *
 * Test-only: hal_test_FireHooks runs the normal-tick loop synchronously.
 */

#include <string.h>

#include "gsys/log.h"          /* gsys_ReportAssert */
#include "hal/hooks.h"
#include "internal/hal_hooks_internal.h"

#pragma comment(lib, "winmm.lib")

/** Assert that reports and returns; execution continues after it. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Assertion-string constants                                         */
/* ------------------------------------------------------------------ */

static const char HAL_HOOKQUIT_EVENT_NEQ_NULL_63D764[]   = "hal_hookquit_event!=NULL";
static const char HAL_HOOKDONE_EVENT_NEQ_NULL_63D748[]   = "hal_hookdone_event!=NULL";
static const char HAL_HOOK_C_63D780[]                    = "hal_hook.c";
static const char SETEVENT_HAL_HOOKQUIT_EVENT_63D78C[]   = "SetEvent(hal_hookquit_event)";

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

hal_hook_callback hal_Hooks_7907F4[8];
HANDLE            hal_HookSemaphore_6D26EC;
HANDLE            hal_HookQuitEvent_6D26F0;
UINT              hal_HookTimerId_6D26F4;
HANDLE            hal_HookDoneEvent_6D26F8;

/* ------------------------------------------------------------------ */
/*  Registry                                                           */
/* ------------------------------------------------------------------ */

char __fastcall hal_RegisterHook_57C700(hal_hook_callback callback) {
    int slot = 0;
    hal_hook_callback *cursor = hal_Hooks_7907F4;

    while (*cursor) {
        ++cursor;
        ++slot;
        if (cursor >= hal_Hooks_7907F4 + 8) {
            return 0;
        }
    }
    hal_Hooks_7907F4[slot] = callback;
    return 1;
}

void __fastcall hal_UnregisterHook_57C730(hal_hook_callback callback) {
    int slot = 0;
    hal_hook_callback *cursor = hal_Hooks_7907F4;

    while (*cursor != callback) {
        ++cursor;
        ++slot;
        if (cursor >= hal_Hooks_7907F4 + 8) {
            return;
        }
    }
    hal_Hooks_7907F4[slot] = 0;
}

void __cdecl hal_ClearHooks_57C760(void) {
    memset(hal_Hooks_7907F4, 0, sizeof(hal_Hooks_7907F4));
}

/* ------------------------------------------------------------------ */
/*  Timer callback + lifecycle                                         */
/* ------------------------------------------------------------------ */

void __cdecl hal_InitHookTimer_57C780(void) {
    hal_HookQuitEvent_6D26F0 = CreateEventA(0, TRUE, FALSE, 0);
    if (!hal_HookQuitEvent_6D26F0) {
        _assert(HAL_HOOKQUIT_EVENT_NEQ_NULL_63D764, HAL_HOOK_C_63D780, 108);
    }
    hal_HookDoneEvent_6D26F8 = CreateEventA(0, TRUE, FALSE, 0);
    if (!hal_HookDoneEvent_6D26F8) {
        _assert(HAL_HOOKDONE_EVENT_NEQ_NULL_63D748, HAL_HOOK_C_63D780, 111);
    }
    hal_HookSemaphore_6D26EC = CreateSemaphoreA(0, 1, 1, 0);
    timeBeginPeriod(10u);
    hal_HookTimerId_6D26F4 = timeSetEvent(10u, 0, hal_HookTimerCallback_57C810, 0, 1u);
}

void CALLBACK hal_HookTimerCallback_57C810(UINT uTimerID, UINT uMsg,
                                           DWORD_PTR dwUser,
                                           DWORD_PTR dw1, DWORD_PTR dw2) {
    hal_hook_callback *hook;
    hal_hook_callback  callback;

    (void)uTimerID;
    (void)uMsg;
    (void)dwUser;
    (void)dw1;
    (void)dw2;

    if (WaitForSingleObject(hal_HookQuitEvent_6D26F0, 0)) {
        WaitForSingleObject(hal_HookSemaphore_6D26EC, 0xFFFFFFFFu);
        hook = hal_Hooks_7907F4;
        do {
            callback = *hook;
            if (callback) {
                callback();
            }
            ++hook;
        } while (hook < hal_Hooks_7907F4 + 8);
        ReleaseSemaphore(hal_HookSemaphore_6D26EC, 1, 0);
    } else {
        /* Teardown order: semaphore, timer, period, done event. */
        CloseHandle(hal_HookSemaphore_6D26EC);
        timeKillEvent(hal_HookTimerId_6D26F4);
        timeEndPeriod(10u);
        SetEvent(hal_HookDoneEvent_6D26F8);
    }
}

void __cdecl hal_ShutdownHookTimer_57C890(void) {
    if (!SetEvent(hal_HookQuitEvent_6D26F0)) {
        _assert(SETEVENT_HAL_HOOKQUIT_EVENT_63D78C, HAL_HOOK_C_63D780, 122);
    }
    WaitForSingleObject(hal_HookDoneEvent_6D26F8, 0xFFFFFFFFu);
}

/* ------------------------------------------------------------------ */
/*  Test-only API                                                      */
/* ------------------------------------------------------------------ */

void hal_test_FireHooks(void) {
    for (int i = 0; i < 8; ++i) {
        if (hal_Hooks_7907F4[i] != 0) {
            hal_Hooks_7907F4[i]();
        }
    }
}
