#pragma once

/**
 * @file lifecycle.h
 * @brief Game-thread lifecycle: startup, periodic timer, quit / done
 *        handshake and shutdown.
 *
 * Producer / consumer:
 *   - WinMain calls @c boot_StartGameThread_587DB0, which creates the quit
 *     and done events (and, with a timer callback configured, the timer
 *     done event, semaphore and periodic multimedia timer) and starts the
 *     game thread.
 *   - After the message loop ends, WinMain calls @c boot_Shutdown_587F40,
 *     which sets @c boot_QuitEvent_6DF408 and waits for
 *     @c boot_DoneEvent_6DF400 (and @c boot_TimerDoneEvent_6DFA88).
 *   - The game thread polls @c boot_CheckQuitEvent_587FF0 at frame
 *     boundaries; when it returns 1 the thread calls
 *     @c boot_SignalDone_588010, which sets the done event and parks.
 *
 * Original source file: boot.c (0x587D60 / 0x587D80 / 0x587DB0 /
 * 0x587EC0 / 0x587F40 / 0x587FF0 / 0x588010).
 */

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Manual-reset event signalled by @c boot_Shutdown_587F40 to ask the
 *        game thread to exit. Original: 0x6DF408.
 *
 * Created by @c boot_StartGameThread_587DB0 (or installed by
 * @c boot_InstallEvents); NULL before that and after shutdown.
 */
extern HANDLE boot_QuitEvent_6DF408;

/**
 * @brief Manual-reset event signalled by @c boot_SignalDone_588010 when the
 *        game thread has reached its termination point. Original: 0x6DF400.
 */
extern HANDLE boot_DoneEvent_6DF400;

/** @brief Manual-reset event the timer callback signals after tearing the timer down. Original: 0x6DFA88. */
extern HANDLE boot_TimerDoneEvent_6DFA88;

/** @brief Semaphore (initial 1, max 1) serialising the user timer callback. Original: 0x6DF514. */
extern HANDLE boot_TimerSemaphore_6DF514;

/** @brief Id of the periodic multimedia timer. Original: 0x6DF404. */
extern UINT boot_TimerId_6DF404;

/** @brief gsys thread index of the game thread (gsys_CreateThread result). Original: 0x6DF51C. */
extern int boot_GameThreadId_6DF51C;

/**
 * @brief Signature of @c hal_InitDebugFont_56F650 as called from the game
 *        thread entry (thread index in ECX; the return value is unused).
 */
typedef void (__fastcall *boot_InitDebugFontFn)(int threadIndex);

/**
 * @brief Debug-font initialiser called by @c boot_GameThreadProc_587D80
 *        (application-installed seam).
 *
 * The original calls @c hal_InitDebugFont_56F650 directly between
 * @c boot_ResetFPU_587A90 and @c gsys_SetLogDebugEnabled_588FB0. hal sits
 * above boot in the library graph, so the application installs the
 * function here before @c boot_StartGameThread_587DB0; while NULL the call
 * is skipped.
 */
extern boot_InitDebugFontFn boot_InitDebugFontHook_dev;

/**
 * @brief Non-blocking quit poll.
 * @return 1 if @c boot_QuitEvent_6DF408 is signalled (@c WaitForSingleObject(..., 0) == WAIT_OBJECT_0),
 *         0 otherwise (including a NULL event).
 *
 * Original: boot.c
 */
int boot_CheckQuitEvent_587FF0(void);

/**
 * @brief Game-thread completion signal and halt.
 * @details Sets @c boot_DoneEvent_6DF400 (releasing @c boot_Shutdown_587F40's wait); a failed @c
 *          SetEvent reports the assertion "SetEvent(hal_done_event)" (boot.c line 568) and continues.
 *          Then parks the thread with @c Sleep(INFINITE); the process exit reaps it.
 *
 * Original: boot.c
 */
void boot_SignalDone_588010(void);

/**
 * @brief Seam -- install existing event handles as the quit / done events.
 *
 * Not present in the original. Lets tests hand boot.lib the events without
 * going through @c boot_StartGameThread_587DB0. Does not take ownership.
 *
 * @param quitEvent  Manual-reset event for quit notification, or NULL.
 * @param doneEvent  Manual-reset event for completion, or NULL.
 */
void boot_InstallEvents(HANDLE quitEvent, HANDLE doneEvent);

/**
 * @brief Test seam -- replace the @c Sleep call inside @c boot_SignalDone_588010.
 *
 * Not present in the original. Lets a test drive the @c SetEvent path
 * without blocking on @c Sleep(INFINITE).
 *
 * @param sleepFn  Replacement taking the milliseconds argument, or NULL to
 *                 use the real @c Sleep.
 */
void boot_test_SetSleepFn(void (WINAPI *sleepFn)(DWORD));

/**
 * @brief Start the game thread and the optional periodic timer.
 * @return The @c gsys_StartThread_5889E0 result (1 = thread resumed), or 0 when no @c gameThreadProc is
 *         configured. A NULL @c app_Settings returns 0 (seam).
 *
 * Original: boot.c
 */
char boot_StartGameThread_587DB0(void);

/**
 * @brief Game-thread entry wrapper.
 * @param lpThreadParameter The gsys thread record passed by @c gsys_CreateThread_5887D0.
 * @return Return value of gameThreadProc (0 when it is not configured -- seam).
 *
 * Original: boot.c
 */
DWORD __stdcall boot_GameThreadProc_587D80(LPVOID lpThreadParameter);

/*
 * boot_TimerCallback_587EC0 (boot.c @ 0x587EC0) is file-static in
 * boot_lifecycle.c: installed only by boot_StartGameThread_587DB0. While
 * the quit event is unsignalled it runs app_Settings->timerCallback under
 * boot_TimerSemaphore_6DF514; once quit is signalled it closes the
 * semaphore, kills the timer, calls timeEndPeriod(timerInterval) and sets
 * boot_TimerDoneEvent_6DFA88.
 */

/**
 * @brief Coordinated game-thread shutdown.
 * @details Sets @c boot_QuitEvent_6DF408 (a failed @c SetEvent reports the assertion
 *          "SetEvent(hal_quit_event)", boot.c line 545, and continues), waits for @c
 *          boot_DoneEvent_6DF400 plus @c boot_TimerDoneEvent_6DFA88 when a timer callback is
 *          configured, then closes those handles and the quit event.
 *          No-op when @c app_Settings->gameThreadProc is not configured.
 *
 * Original: boot.c
 */
void __stdcall boot_Shutdown_587F40(void);

/**
 * @brief Enumerate Glide + DirectDraw graphics devices (stub).
 * @return @c S_OK.
 */
HRESULT boot_EnumerateGraphicsDevices_587D60(void);

#ifdef __cplusplus
}
#endif
