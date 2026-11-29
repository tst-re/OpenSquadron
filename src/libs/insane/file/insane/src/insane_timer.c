/**
 * @file insane_timer.c
 * @brief INSANE Timer module -- dedicated dispatch thread + 20-slot
 *        scheduler + cooperative-yield setjmp/longjmp plumbing.
 *
 * Original source file: TIMER.C (milestone 4.3).
 *
 * Faithful port: the dispatch thread's 16 ms cadence, the two-pass
 * DispatchAll split between immediate and deferred callbacks, the
 * @c ReentrantCount + @c PostDispatchGuard interlocks and the two
 * separately-addressed "Dispatching" flags are all preserved verbatim
 * from the binary. The yield-path longjmp dance sits below the public
 * API at @ref timer_PostDispatch_553101.
 */

#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>
#include <mmsystem.h>  /* timeGetTime */

#include "insane/timer.h"

#include "internal/insane_timer_internal.h"

/* winmm hosts timeGetTime(). */
#pragma comment(lib, "winmm.lib")

/* ------------------------------------------------------------------ */
/*  Cross-TU globals (defined here, declared extern in internal.h).    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *timer_MemoryService_6CF678;
int                           timer_DefaultInterval_6CF67C;
HANDLE                        timer_Event_6CF680;
jmp_buf                       timer_JmpBuf_6CF688;
jmp_buf                       timer_WaitJmpBuf_6CF6C8;
int                           timer_TotalTicks_6CF708;
struct lec_share             *timer_Share_6CF70C;
int                           timer_PrevTicks_6CF710;
int                           timer_CurrTicks_6CF714;
struct timer_slot             timer_Slots_6CF718[TIMER_SLOT_COUNT];
HANDLE                        timer_Thread_6CF998;
void                         *timer_Config_6CF99C;
HANDLE                        timer_Mutex_6CF9A0;
int                           timer_TickDelta_6CF9A4;
int                           timer_LastTickTime_6CF9A8;
int                           timer_PendingCallback_6CF9AC;
int                           timer_DispatchingMain_6CF9B0;
int                           timer_SavedPending_6CF9B4;
int                           timer_RefCount_6CF9B8;
int                           timer_Suspended_6CF9BC;
int                           timer_YieldActive_6CF9C0;
int                           timer_PostDispatchGuard_6CF9C4;
int                           timer_PendingJmp_6CF9C8;
int                           timer_DispatchingYield_6CF9CC;
int                           timer_ReentrantCount_6CF9D0;
int                           timer_dword_639B24 = -1;

/* ------------------------------------------------------------------ */
/*  Service-name literals (writable; LecShare strips whitespace) and   */
/*  log strings (const).                                               */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_TIMER[] = "LECMODULE=insane_timer";
static char TIMER_INSANE[]            = "TIMER=insane";
static char MEMORY_WORKSPACE[]        = "MEMORY.workspace";

static char TIMER_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] =
    "Timer Module: Cannot allocate memory services.";

/* ------------------------------------------------------------------ */
/*  Vtables (public API).                                              */
/* ------------------------------------------------------------------ */

/**
 * Original: timer_ModuleVtable (timer.c @ 0x639AF0).
 */
struct lec_module_vtable timer_ModuleVtable_639AF0 = {
    &timer_InitTimerModule_5528D0,
    &timer_Shutdown_552978,
    &timer_Startup_55299E,
    &timer_Cleanup_5529F8
};

/**
 * Original: timer_TimerVtable (timer.c @ 0x639B00).
 */
struct timer_vtable timer_TimerVtable_639B00 = {
    &timer_Create_552C18,
    &timer_Destroy_552CD7,
    &timer_Suspend_552BBE,
    &timer_Resume_552BE7,
    &timer_SetInterval_552CF8,
    &timer_WaitTicks_552D28,
    &timer_GetTicks_552D58,
    &timer_GetTickDelta_552D62,
    &timer_SyncTimers_552D6C
};

/* ------------------------------------------------------------------ */
/*  Module Init / lifecycle.                                           */
/* ------------------------------------------------------------------ */

int __cdecl timer_InitTimerModule_5528D0(struct lec_share *share, void *param) {
    timer_Share_6CF70C = share;
    timer_Config_6CF99C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_TIMER, &timer_ModuleVtable_639AF0);
    timer_Share_6CF70C->RegisterService_50BB16(TIMER_INSANE, &timer_TimerVtable_639B00);
    timer_DefaultInterval_6CF67C = 300;
    return 0;
}

int __cdecl timer_SetOptions_55291B(int key, ...) {
    va_list args;

    va_start(args, key);
    while (key) {
        if (key != 1) {
            va_end(args);
            return -1;
        }
        timer_DefaultInterval_6CF67C = va_arg(args, int);
        key = va_arg(args, int);
    }
    va_end(args);
    return 0;
}

int timer_Shutdown_552978(void) {
    timer_Share_6CF70C->UnregisterService_50BBDE(TIMER_INSANE);
    return timer_Share_6CF70C->UnregisterService_50BBDE(LECMODULE_INSANE_TIMER);
}

int timer_Startup_55299E(void) {
    timer_MemoryService_6CF678 = (struct memory_buffers_vtable *)
        timer_Share_6CF70C->GetService_50BC78(MEMORY_WORKSPACE, timer_Config_6CF99C);
    if (timer_MemoryService_6CF678) {
        return timer_InitInternal_552A14(TIMER_CLOCK_HZ / timer_DefaultInterval_6CF67C, 0x10000);
    }
    timer_Share_6CF70C->Printf_50C66C(TIMER_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
    return -1;
}

int timer_Cleanup_5529F8(void) {
    timer_Share_6CF70C->ReleaseService_50BDBD(timer_MemoryService_6CF678);
    return timer_DeinitInternal_552B7B();
}

/** @brief Ref-counted start: the first call creates the mutex and dispatch thread (THREAD_PRIORITY_HIGHEST), later calls bump the count.
 *  Quirk: the first parameter is overwritten with TIMER_TICK_DELTA_INIT before it is stored; the second is unused. */
int timer_InitInternal_552A14(int tickDelta, int reserved) {
    int   i;
    DWORD threadId;

    (void)reserved;

    if (timer_RefCount_6CF9B8++) {
        return 0;
    }
    for (i = 1; i < TIMER_SLOT_COUNT; ++i) {
        timer_Slots_6CF718[i].callback = NULL;
    }
    tickDelta = TIMER_TICK_DELTA_INIT;
    timer_TickDelta_6CF9A4 = tickDelta;
    timer_Mutex_6CF9A0 = CreateMutexA(NULL, FALSE, NULL);
    timer_Thread_6CF998 = CreateThread(NULL, 0, timer_ThreadProc_552ABB, NULL, 0, &threadId);
    SetThreadPriority(timer_Thread_6CF998, THREAD_PRIORITY_HIGHEST);
    timer_dword_639B24 = -1;
    return 0;
}

/** @brief Dispatch thread: while RefCount > 0, every >= 16 ms take the mutex and dispatch, then sleep 1..10 ms on the event. */
DWORD __stdcall timer_ThreadProc_552ABB(LPVOID lpThreadParameter) {
    int          waitMs;
    signed int   elapsedMs;

    (void)lpThreadParameter;

    timer_Event_6CF680 = CreateEventA(NULL, TRUE, FALSE, NULL);
    timer_LastTickTime_6CF9A8 = (int)timeGetTime();
    while (timer_RefCount_6CF9B8) {
        elapsedMs = (signed int)timeGetTime() - timer_LastTickTime_6CF9A8;
        if (elapsedMs <= 16) {
            waitMs = 16 - elapsedMs;
        } else {
            timer_LastTickTime_6CF9A8 += 16;
            WaitForSingleObject(timer_Mutex_6CF9A0, INFINITE);
            timer_DispatchTick_552DEF();
            ReleaseMutex(timer_Mutex_6CF9A0);
            waitMs = 10;
        }
        if (!waitMs) {
            waitMs = 1;
        }
        if (waitMs > 10) {
            waitMs = 10;
        }
        WaitForSingleObject(timer_Event_6CF680, (DWORD)waitMs);
    }
    return 0;
}

/** @brief Ref-counted stop: the call that drops RefCount to zero closes the three Win32 handles. */
int timer_DeinitInternal_552B7B(void) {
    int result = --timer_RefCount_6CF9B8;
    if (!timer_RefCount_6CF9B8) {
        CloseHandle(timer_Mutex_6CF9A0);
        CloseHandle(timer_Thread_6CF998);
        return (int)CloseHandle(timer_Event_6CF680);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Thread control (Suspend / Resume) -- ref-counted.                  */
/* ------------------------------------------------------------------ */

DWORD timer_Suspend_552BBE(void) {
    DWORD result = 0;
    if (!timer_Suspended_6CF9BC) {
        result = SuspendThread(timer_Thread_6CF998);
    }
    ++timer_Suspended_6CF9BC;
    return result;
}

DWORD timer_Resume_552BE7(void) {
    DWORD result = 0;
    if (timer_Suspended_6CF9BC) {
        result = (DWORD)--timer_Suspended_6CF9BC;
        if (!timer_Suspended_6CF9BC) {
            return ResumeThread(timer_Thread_6CF998);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Slot management.                                                   */
/* ------------------------------------------------------------------ */

int __cdecl timer_Create_552C18(void *callback, int interval, int mode, int userData) {
    int i;

    for (i = 1; i < TIMER_SLOT_COUNT; ++i) {
        if (!timer_Slots_6CF718[i].callback) {
            timer_Slots_6CF718[i].guard = 0;
            timer_Slots_6CF718[i].accumulator = 0;
            timer_Slots_6CF718[i].userData = userData;
            timer_Slots_6CF718[i].mode = mode;
            timer_Slots_6CF718[i].interval = interval;
            timer_Slots_6CF718[i].callback = (int (__cdecl *)(int, int))callback;
            timer_Slots_6CF718[i].running = 0;
            timer_Slots_6CF718[i].totalElapsed = 0;
            return i;
        }
    }
    return 0;
}

int __cdecl timer_Destroy_552CD7(int timerId) {
    int result = 0;
    if (timerId > 0 && timerId < TIMER_SLOT_COUNT) {
        result = 32 * timerId;
        timer_Slots_6CF718[timerId].callback = NULL;
    }
    return result;
}

int __cdecl timer_SetInterval_552CF8(int timerId, int interval) {
    int result = 0;
    if (timerId > 0 && timerId < TIMER_SLOT_COUNT) {
        result = 32 * timerId;
        timer_Slots_6CF718[timerId].interval = interval;
        timer_Slots_6CF718[timerId].accumulator = 0;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Tick counters.                                                     */
/* ------------------------------------------------------------------ */

int __cdecl timer_WaitTicks_552D28(int ticks) {
    int result;
    int start = timer_TotalTicks_6CF708;

    result = timer_TotalTicks_6CF708;
    while (timer_TotalTicks_6CF708 >= start && timer_TotalTicks_6CF708 < ticks + start) {
        result = timer_GetTicks_552D58();
    }
    return result;
}

int timer_GetTicks_552D58(void) {
    return timer_TotalTicks_6CF708;
}

int timer_GetTickDelta_552D62(void) {
    return timer_TickDelta_6CF9A4;
}

int __cdecl timer_SyncTimers_552D6C(int externalTicks) {
    int result = 0;
    int i;

    for (i = 1; i < TIMER_SLOT_COUNT; ++i) {
        if (timer_Slots_6CF718[i].callback && (timer_Slots_6CF718[i].mode & 8) != 0) {
            if (externalTicks > 0) {
                timer_Slots_6CF718[i].accumulator +=
                    externalTicks - timer_Slots_6CF718[i].totalElapsed;
            }
            timer_Slots_6CF718[i].totalElapsed = 0;
        }
        result = i + 1;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Dispatch internals.                                                */
/* ------------------------------------------------------------------ */

/** @brief Add the tick delta, then (unless suspended) fire slots 1..19: pass 1 mode&5 == 1, pass 2 mode&5 == 0 (guarded); one-shot (mode&2)
 *  clears the interval; ends with PostDispatch unless a yield dispatch is active. */
void timer_DispatchTick_552DEF(void) {
    int i;
    int j;

    timer_TotalTicks_6CF708 += timer_TickDelta_6CF9A4;
    if (!timer_Suspended_6CF9BC) {
        timer_DispatchingMain_6CF9B0 = 1;
        timer_SavedPending_6CF9B4 = timer_PendingCallback_6CF9AC;
        timer_PendingCallback_6CF9AC = 0;

        /* Pass 1: immediate slots. */
        for (i = 1; i < TIMER_SLOT_COUNT; ++i) {
            if (timer_Slots_6CF718[i].callback) {
                timer_Slots_6CF718[i].accumulator += timer_TickDelta_6CF9A4;
                timer_Slots_6CF718[i].totalElapsed += timer_TickDelta_6CF9A4;
                if ((timer_Slots_6CF718[i].mode & 5) == 1) {
                    if (timer_Slots_6CF718[i].interval) {
                        while (1) {
                            if (timer_Slots_6CF718[i].accumulator < timer_Slots_6CF718[i].interval) {
                                break;
                            }
                            timer_Slots_6CF718[i].accumulator -= timer_Slots_6CF718[i].interval;
                            if ((timer_Slots_6CF718[i].mode & 2) != 0) {
                                timer_Slots_6CF718[i].interval = 0;
                                timer_Slots_6CF718[i].callback(i, timer_Slots_6CF718[i].userData);
                                break;
                            }
                            timer_Slots_6CF718[i].callback(i, timer_Slots_6CF718[i].userData);
                        }
                    }
                }
            }
        }

        /* Pass 2: deferred slots. */
        for (j = 1; j < TIMER_SLOT_COUNT; ++j) {
            if (timer_Slots_6CF718[j].callback) {
                if ((timer_Slots_6CF718[j].mode & 5) == 0) {
                    if (timer_Slots_6CF718[j].interval) {
                        if (!timer_Slots_6CF718[j].guard) {
                            timer_Slots_6CF718[j].guard = 1;
                            while (timer_Slots_6CF718[j].accumulator >= timer_Slots_6CF718[j].interval) {
                                timer_Slots_6CF718[j].accumulator -= timer_Slots_6CF718[j].interval;
                                if ((timer_Slots_6CF718[j].mode & 2) != 0) {
                                    timer_Slots_6CF718[j].interval = 0;
                                    timer_Slots_6CF718[j].callback(j, timer_Slots_6CF718[j].userData);
                                    break;
                                }
                                timer_Slots_6CF718[j].callback(j, timer_Slots_6CF718[j].userData);
                            }
                            timer_Slots_6CF718[j].guard = 0;
                        }
                    }
                }
            }
        }
        timer_PendingCallback_6CF9AC = timer_SavedPending_6CF9B4;
        timer_DispatchingMain_6CF9B0 = 0;
        if (!timer_PostDispatchGuard_6CF9C4 && !timer_YieldActive_6CF9C0) {
            timer_PostDispatchGuard_6CF9C4 = 1;
            timer_PostDispatch_553101();
            timer_PostDispatchGuard_6CF9C4 = 0;
        }
    }
}

/** @brief Run the yield-path slots through a setjmp/longjmp round trip that clears timer_PendingCallback.
 *  Quirk: the timer_PendingJmp branch is kept but unreachable; the port uses setjmp where the binary calls _setjmp3. */
void timer_PostDispatch_553101(void) {
    if (timer_ReentrantCount_6CF9D0) {
        --timer_ReentrantCount_6CF9D0;
        if (timer_ReentrantCount_6CF9D0) {
            return;
        }
    }

    if (!setjmp(timer_JmpBuf_6CF688)) {
        if (timer_PendingJmp_6CF9C8) {
            timer_PendingJmp_6CF9C8 = 0;
            timer_DispatchingYield_6CF9CC = 1;
            longjmp(timer_WaitJmpBuf_6CF6C8, 1);
        }
        timer_PendingJmp_6CF9C8 = 0;
        timer_DispatchingYield_6CF9CC = 1;
        timer_DispatchYieldTimers_5531B1();
        timer_DispatchingYield_6CF9CC = 0;
        timer_PrevTicks_6CF710 = timer_CurrTicks_6CF714;
        longjmp(timer_JmpBuf_6CF688, 2);
    }
    timer_PendingCallback_6CF9AC = 0;
}

/** @brief Fire slots with (mode & 5) == 4; slot.running is set for the whole iteration (written, never tested here). */
void timer_DispatchYieldTimers_5531B1(void) {
    int i;

    for (i = 1; i < TIMER_SLOT_COUNT; ++i) {
        timer_Slots_6CF718[i].running = 1;
        if (timer_Slots_6CF718[i].callback
            && (timer_Slots_6CF718[i].mode & 5) == 4
            && timer_Slots_6CF718[i].interval) {
            while (timer_Slots_6CF718[i].accumulator >= timer_Slots_6CF718[i].interval) {
                timer_Slots_6CF718[i].accumulator -= timer_Slots_6CF718[i].interval;
                if ((timer_Slots_6CF718[i].mode & 2) != 0) {
                    timer_Slots_6CF718[i].interval = 0;
                    timer_Slots_6CF718[i].callback(i, timer_Slots_6CF718[i].userData);
                    break;
                }
                timer_Slots_6CF718[i].callback(i, timer_Slots_6CF718[i].userData);
            }
        }
        timer_Slots_6CF718[i].running = 0;
    }
}
