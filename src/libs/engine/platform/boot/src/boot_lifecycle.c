/**
 * @file boot_lifecycle.c
 * @brief Game-thread lifecycle: startup, periodic timer, quit / done
 *        handshake and shutdown.
 *
 *   - @c boot_GameThreadProc_587D80   (game-thread entry wrapper)
 *   - @c boot_StartGameThread_587DB0  (events + timer + gsys thread)
 *   - @c boot_TimerCallback_587EC0    (periodic game tick)
 *   - @c boot_Shutdown_587F40         (signal quit, wait, close)
 *   - @c boot_CheckQuitEvent_587FF0   (non-blocking quit poll)
 *   - @c boot_SignalDone_588010       (done signal + park)
 *
 * Seams that deviate from the original are marked "seam" at each site:
 * NULL guards on app_Settings / the callbacks / the quit event, handle
 * zeroing after close, the bounded shutdown wait, the pluggable sleep in
 * boot_SignalDone and the debug-font hook in boot_GameThreadProc.
 *
 * Original source file: boot.c (0x587D60 / 0x587D80 / 0x587DB0 /
 * 0x587EC0 / 0x587F40 / 0x587FF0 / 0x588010).
 */

#include "boot/app_state.h"
#include "boot/calibration.h"
#include "boot/lifecycle.h"
#include "boot/log.h"          /* app_LogMessage_587A10 (shutdown-timeout note) */

#include "gsys/log.h"          /* gsys_SetLogDebugEnabled_588FB0, gsys_ReportFatalAssert */
#include "gsys/thread.h"

#pragma comment(lib, "winmm.lib")

/* Original _assert(msg, file, line); it can return, so execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

static const char BOOT_C_63E384[] = "boot.c";
static const char HAL_TIMERDONE_EVENT_NEQ_NULL_63E3BC[] = "hal_timerdone_event!=NULL";
static const char HAL_QUIT_EVENT_NEQ_NULL_63E3A4[] = "hal_quit_event!=NULL";
static const char HAL_DONE_EVENT_NEQ_NULL_63E38C[] = "hal_done_event!=NULL";
static const char SETEVENT_HAL_QUIT_EVENT_63E3D8[] = "SetEvent(hal_quit_event)";
static const char SETEVENT_HAL_DONE_EVENT_63E3F4[] = "SetEvent(hal_done_event)";

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

HANDLE boot_QuitEvent_6DF408 = NULL;
HANDLE boot_DoneEvent_6DF400 = NULL;

HANDLE boot_TimerDoneEvent_6DFA88 = NULL;
HANDLE boot_TimerSemaphore_6DF514 = NULL;
UINT   boot_TimerId_6DF404        = 0;
int    boot_GameThreadId_6DF51C   = 0;

boot_InitDebugFontFn boot_InitDebugFontHook_dev = NULL;

/* Test seam: replacement for Sleep(INFINITE) in boot_SignalDone.
 * NULL = real Sleep. */
static void (WINAPI *s_sleepFn)(DWORD) = NULL;

/* Forward decl -- periodic timer callback installed by boot_StartGameThread. */
static void __stdcall boot_TimerCallback_587EC0(UINT uTimerID, UINT uMsg,
                                                DWORD_PTR dwUser,
                                                DWORD_PTR dw1, DWORD_PTR dw2);

/* ------------------------------------------------------------------ */
/*  Quit / done handshake                                              */
/* ------------------------------------------------------------------ */

int boot_CheckQuitEvent_587FF0(void) {
    if (boot_QuitEvent_6DF408 == NULL) {
        /* Seam: explicit NULL guard. Same result as the original, where
         * WaitForSingleObject(NULL) fails with WAIT_FAILED -> 0. */
        return 0;
    }
    return WaitForSingleObject(boot_QuitEvent_6DF408, 0) == WAIT_OBJECT_0;
}

void boot_SignalDone_588010(void) {
    if (!SetEvent(boot_DoneEvent_6DF400)) {
        _assert(SETEVENT_HAL_DONE_EVENT_63E3F4, BOOT_C_63E384, 568);
    }
    if (s_sleepFn != NULL) {   /* test seam */
        s_sleepFn(INFINITE);
    } else {
        Sleep(INFINITE);
    }
}

/* ------------------------------------------------------------------ */
/*  Seam helpers (not in the original)                                 */
/* ------------------------------------------------------------------ */

void boot_InstallEvents(HANDLE quitEvent, HANDLE doneEvent) {
    boot_QuitEvent_6DF408 = quitEvent;
    boot_DoneEvent_6DF400 = doneEvent;
}

void boot_test_SetSleepFn(void (WINAPI *sleepFn)(DWORD)) {
    s_sleepFn = sleepFn;
}

/* ------------------------------------------------------------------ */
/*  Game-thread lifecycle                                              */
/* ------------------------------------------------------------------ */

DWORD __stdcall boot_GameThreadProc_587D80(LPVOID lpThreadParameter) {
    boot_ResetFPU_587A90();

    /* Seam: the original calls hal_InitDebugFont_56F650 directly. hal sits
     * above boot in the library graph, so the application installs it
     * through boot_InitDebugFontHook_dev; unset -> no call. */
    if (boot_InitDebugFontHook_dev != NULL) {
        boot_InitDebugFontHook_dev(*(int *)lpThreadParameter);
    }

    gsys_SetLogDebugEnabled_588FB0(1);

    if (app_Settings_7905C8 == NULL || app_Settings_7905C8->gameThreadProc == NULL) {
        return 0;   /* seam: NULL guard */
    }
    return (DWORD)app_Settings_7905C8->gameThreadProc(lpThreadParameter);
}

/** @brief Periodic multimedia-timer callback; stops once QuitEvent is signalled. */
static void __stdcall boot_TimerCallback_587EC0(UINT uTimerID, UINT uMsg,
                                                DWORD_PTR dwUser,
                                                DWORD_PTR dw1, DWORD_PTR dw2) {
    (void)uTimerID;
    (void)uMsg;
    (void)dwUser;
    (void)dw1;
    (void)dw2;

    if (WaitForSingleObject(boot_QuitEvent_6DF408, 0) != WAIT_OBJECT_0) {
        /* Quit not signalled -- run the user callback under the semaphore. */
        WaitForSingleObject(boot_TimerSemaphore_6DF514, INFINITE);
        if (app_Settings_7905C8 != NULL && app_Settings_7905C8->timerCallback != NULL) {   /* seam: NULL guard */
            app_Settings_7905C8->timerCallback();
        }
        ReleaseSemaphore(boot_TimerSemaphore_6DF514, 1, NULL);
    } else {
        /* Quit signalled -- tear the timer down. */
        CloseHandle(boot_TimerSemaphore_6DF514);
        boot_TimerSemaphore_6DF514 = NULL;   /* seam: zero after close */
        timeKillEvent(boot_TimerId_6DF404);
        boot_TimerId_6DF404 = 0;             /* seam: zero after kill */
        if (app_Settings_7905C8 != NULL) {   /* seam: NULL guard */
            timeEndPeriod((UINT)app_Settings_7905C8->timerInterval);
        }
        SetEvent(boot_TimerDoneEvent_6DFA88);
    }
}

char boot_StartGameThread_587DB0(void) {
    int (__stdcall *gameThreadProc)(LPVOID);

    app_Instance_796620.isActive = 1;

    if (app_Settings_7905C8 == NULL) {
        return 0;   /* seam: NULL guard */
    }

    /* Optional periodic timer: manual-reset done event, 1/1 semaphore,
     * timer resolution = interval, periodic timer. */
    if (app_Settings_7905C8->timerCallback != NULL) {
        boot_TimerDoneEvent_6DFA88 = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (boot_TimerDoneEvent_6DFA88 == NULL) {
            _assert(HAL_TIMERDONE_EVENT_NEQ_NULL_63E3BC, BOOT_C_63E384, 510);
        }
        boot_TimerSemaphore_6DF514 = CreateSemaphoreA(NULL, 1, 1, NULL);
        timeBeginPeriod((UINT)app_Settings_7905C8->timerInterval);
        boot_TimerId_6DF404 = timeSetEvent(
            (UINT)app_Settings_7905C8->timerInterval, 0,
            boot_TimerCallback_587EC0,
            (DWORD_PTR)0, TIME_PERIODIC);
    }

    /* Game thread proper. */
    gameThreadProc = app_Settings_7905C8->gameThreadProc;
    if (gameThreadProc == NULL) {
        return 0;
    }

    boot_QuitEvent_6DF408 = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (boot_QuitEvent_6DF408 == NULL) {
        _assert(HAL_QUIT_EVENT_NEQ_NULL_63E3A4, BOOT_C_63E384, 521);
    }
    boot_DoneEvent_6DF400 = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (boot_DoneEvent_6DF400 == NULL) {
        _assert(HAL_DONE_EVENT_NEQ_NULL_63E38C, BOOT_C_63E384, 523);
    }

    boot_GameThreadId_6DF51C = gsys_CreateThread_5887D0(
        8u,                                             /* queueCapacity */
        0x2000,                                         /* stackSize */
        10,                                             /* priority */
        boot_GameThreadProc_587D80);
    /* StartThread runs even when CreateThread returned 0; its result is
     * the return value. */
    return gsys_StartThread_5889E0(boot_GameThreadId_6DF51C);
}

void __stdcall boot_Shutdown_587F40(void) {
    HANDLE handles[2];
    DWORD  handleCount;

    if (app_Settings_7905C8 == NULL) {
        return;   /* seam: NULL guard */
    }
    if (app_Settings_7905C8->gameThreadProc == NULL) {
        return;
    }

    handleCount = 1;
    handles[0] = boot_DoneEvent_6DF400;
    if (app_Settings_7905C8->timerCallback != NULL) {
        handleCount = 2;
        handles[1] = boot_TimerDoneEvent_6DFA88;
    }

    if (!SetEvent(boot_QuitEvent_6DF408)) {
        _assert(SETEVENT_HAL_QUIT_EVENT_63E3D8, BOOT_C_63E384, 545);
    }
    /* Seam [WINDOWED-DEV]: the original waits INFINITE for the game and
     * timer threads to signal done. In the dev build the game thread is
     * not always parked in a loop that polls boot_CheckQuitEvent (roster,
     * sub-screens, intro), and the timer may already be torn down, so a
     * done event can stay unset and WinMain would never return; the process
     * would linger and keep the DirectX + gsys resource locks, breaking the
     * next launch. The wait is bounded instead; once WinMain returns, the
     * CRT's ExitProcess terminates any thread still parked. A regular
     * shutdown completes well inside this budget. */
    if (WaitForMultipleObjects(handleCount, handles, TRUE, 4000) == WAIT_TIMEOUT) {
        app_LogMessage_587A10(
            "[boot] shutdown wait timed out -- forcing process exit (dev)");
    }

    CloseHandle(boot_DoneEvent_6DF400);
    boot_DoneEvent_6DF400 = NULL;        /* seam: zero after close */
    CloseHandle(boot_QuitEvent_6DF408);
    boot_QuitEvent_6DF408 = NULL;        /* seam: zero after close */
    if (app_Settings_7905C8->timerCallback != NULL) {
        CloseHandle(boot_TimerDoneEvent_6DFA88);
        boot_TimerDoneEvent_6DFA88 = NULL;   /* seam: zero after close */
    }
}

HRESULT boot_EnumerateGraphicsDevices_587D60(void) {
    /* STUB */
    return S_OK;
}
