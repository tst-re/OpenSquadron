#pragma once

/**
 * @file insane_timer_internal.h
 * @brief Private INSANE Timer module state -- 20-slot table, two jmp_buf
 *        stashes used by the setjmp/longjmp cooperative yield, and the
 *        pile of flags that guard the dispatch reentrancy paths.
 *
 * Struct-layout invariants are enforced at compile time; touching the
 * layout invalidates binary-compatible round-trip assumptions and must
 * be revalidated against the decompiler export.
 */

#include <setjmp.h>

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include "insane/timer.h"
#include "insane/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Sanity checks: guard against struct-layout regressions. -- */

_Static_assert(sizeof(struct timer_slot) == 32,
               "timer_slot size changed -- binary layout regression.");
_Static_assert(sizeof(struct timer_vtable) == 36,
               "timer_vtable size changed -- binary layout regression.");

/**
 * @brief Number of timer slots. Slot 0 is reserved.
 *
 * Original: the 20-element @c timer_Slots_6CF718 array.
 */
#define TIMER_SLOT_COUNT 20

/**
 * @brief Tick delta set by @c InitInternal: 1193180 / 60, i.e. 1/60 s in
 *        clock counts of the 1193180 Hz PC timer clock.
 */
#define TIMER_TICK_DELTA_INIT 19886

/** @brief PC timer (8254) clock rate in Hz; the unit of intervals and ticks. */
#define TIMER_CLOCK_HZ 1193180

/* ------------------------------------------------------------------ */
/*  Cross-TU state.                                                     */
/* ------------------------------------------------------------------ */

extern struct memory_buffers_vtable *timer_MemoryService_6CF678;
extern int                           timer_DefaultInterval_6CF67C;
extern HANDLE                        timer_Event_6CF680;
extern jmp_buf                       timer_JmpBuf_6CF688;
extern jmp_buf                       timer_WaitJmpBuf_6CF6C8;
extern int                           timer_TotalTicks_6CF708;
extern struct lec_share             *timer_Share_6CF70C;
extern int                           timer_PrevTicks_6CF710;
extern int                           timer_CurrTicks_6CF714;
extern struct timer_slot             timer_Slots_6CF718[TIMER_SLOT_COUNT];
extern HANDLE                        timer_Thread_6CF998;
extern void                         *timer_Config_6CF99C;
extern HANDLE                        timer_Mutex_6CF9A0;
extern int                           timer_TickDelta_6CF9A4;
extern int                           timer_LastTickTime_6CF9A8;
extern int                           timer_PendingCallback_6CF9AC;
extern int                           timer_DispatchingMain_6CF9B0;   /**< set while DispatchTick runs its two passes */
extern int                           timer_SavedPending_6CF9B4;
extern int                           timer_RefCount_6CF9B8;
extern int                           timer_Suspended_6CF9BC;
extern int                           timer_YieldActive_6CF9C0;
extern int                           timer_PostDispatchGuard_6CF9C4;
extern int                           timer_PendingJmp_6CF9C8;
extern int                           timer_DispatchingYield_6CF9CC;  /**< set while the yield-path timers run */
extern int                           timer_ReentrantCount_6CF9D0;

/**
 * @brief Sentinel "no timer" value. Set to @c -1 by @c InitInternal.
 *
 * Original: timer_dword (timer.c @ 0x639B24)
 */
extern int timer_dword_639B24;

/* ------------------------------------------------------------------ */
/*  Internal helpers -- exposed for whitebox tests and cross-TU use.   */
/* ------------------------------------------------------------------ */

int timer_InitInternal_552A14(int tickDelta, int reserved);

DWORD __stdcall timer_ThreadProc_552ABB(LPVOID lpThreadParameter);

int timer_DeinitInternal_552B7B(void);

void timer_DispatchTick_552DEF(void);

void timer_PostDispatch_553101(void);

void timer_DispatchYieldTimers_5531B1(void);

#ifdef __cplusplus
}
#endif
