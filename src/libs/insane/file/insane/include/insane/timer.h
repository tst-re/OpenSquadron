#pragma once

/**
 * @file timer.h
 * @brief INSANE Timer module -- 20-slot tick scheduler backed by a
 *        dedicated Win32 thread that fires at roughly 62.5 Hz (16 ms).
 *
 * The module registers two LecShare services:
 *   - @c LECMODULE=insane_timer -- lifecycle vtable
 *   - @c TIMER=insane           -- the 9-slot @ref timer_vtable that
 *                                  game code uses to Create / Destroy /
 *                                  Suspend / Resume timers, read the
 *                                  tick counter, and sync external
 *                                  time sources.
 *
 * Depends on the @c MEMORY=workspace service at @c Startup time;
 * without it the timer module refuses to initialise.
 *
 * Slot zero of the @c timer_Slots_6CF718 array is unused -- every
 * public API takes a timer ID in [1..19]. A zero return from
 * @ref timer_Create_552C18 means "no free slot".
 *
 * Namespace prefix: timer_
 * Original source file: TIMER.C (inside the insane library)
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A single timer slot (32 bytes, 4-byte aligned).
 *
 * Slot index 0 is reserved and never allocated by @ref timer_Create_552C18.
 * Slots 1..19 are filled as timers are created.
 *
 * Mode bits, from the dispatch loops:
 *   (mode & 5) == 1 -- fired directly by the tick
 *   (mode & 5) == 0 -- fired by the tick under the per-slot guard
 *   (mode & 5) == 4 -- fired from the yield path (PostDispatch)
 *   (mode & 5) == 5 -- never fired
 *   bit 1 (0x2)     -- one-shot (clear interval before the first call)
 *   bit 3 (0x8)     -- takes part in @ref timer_SyncTimers_552D6C
 */
struct timer_slot {
    int (__cdecl *callback)(int timerId, int userData); /**< +0x00, 0 = slot free */
    int interval;                                       /**< +0x04 */
    int mode;                                           /**< +0x08 */
    int userData;                                       /**< +0x0C */
    int guard;                                          /**< +0x10, deferred-dispatch re-entrancy lock */
    int accumulator;                                    /**< +0x14 */
    int running;                                        /**< +0x18, set while callback is live */
    int totalElapsed;                                   /**< +0x1C, since last SyncTimers */
};

/**
 * @brief 9-slot service vtable exposed via @c TIMER=insane.
 *
 * Slot order is binary-significant.
 */
struct timer_vtable {
    int   (__cdecl *Create_552C18)(void *callback, int interval, int mode, int userData);
    int   (__cdecl *Destroy_552CD7)(int timerId);
    DWORD (__cdecl *Suspend_552BBE)(void);
    DWORD (__cdecl *Resume_552BE7)(void);
    int   (__cdecl *SetInterval_552CF8)(int timerId, int interval);
    int   (__cdecl *WaitTicks_552D28)(int ticks);
    int   (__cdecl *GetTicks_552D58)(void);
    int   (__cdecl *GetTickDelta_552D62)(void);
    int   (__cdecl *SyncTimers_552D6C)(int externalTicks);
};

/* ------------------------------------------------------------------ */
/*  Global vtables (defined in insane_timer.c)                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Lifecycle vtable registered under @c LECMODULE=insane_timer.
 *
 * Original: timer_ModuleVtable (timer.c @ 0x639AF0)
 */
extern struct lec_module_vtable timer_ModuleVtable_639AF0;

/**
 * @brief Service vtable registered under @c TIMER=insane.
 *
 * Original: timer_TimerVtable (timer.c @ 0x639B00)
 */
extern struct timer_vtable timer_TimerVtable_639B00;

/* ------------------------------------------------------------------ */
/*  Public API                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare Init callback -- registers LECMODULE + TIMER services and primes @c
 *        timer_DefaultInterval_6CF67C to 300.
 * @param share LecShare API singleton.
 * @param param Opaque module parameter (cached, never interpreted).
 * @return Always 0.
 */
int __cdecl timer_InitTimerModule_5528D0(struct lec_share *share, void *param);

/**
 * @brief Option setter: walks a (key, value) list terminated by key 0.
 * @param key First key; the value and further pairs are variadic.
 * @return 0 at the terminating key 0, -1 on an unknown key.
 * @details Key 1 stores the value as the default rate (Hz) that Startup divides the 1193180 Hz clock
 *          by; any other key returns -1. Not referenced by any other code.
 */
int __cdecl timer_SetOptions_55291B(int key, ...);

/**
 * @brief LecShare Shutdown slot -- unregisters both services.
 * @return Undefined; forwards the return code of the last @c UnregisterService call.
 */
int timer_Shutdown_552978(void);

/**
 * @brief LecShare Startup slot -- acquires @c MEMORY=workspace service and boots the timer thread.
 * @return 0 on success, -1 when the memory service is missing.
 * @details If @c MEMORY=workspace cannot be resolved the function logs through the share's Printf slot
 *          and returns @c -1; the module is unusable afterwards.
 */
int timer_Startup_55299E(void);

/**
 * @brief LecShare Cleanup slot -- releases the memory service and shuts down the dispatch thread.
 * @return Forwards the return of @ref timer_DeinitInternal.
 */
int timer_Cleanup_5529F8(void);

/**
 * @brief Register a timer callback in the first free slot.
 * @param callback Function pointer called on the dispatch thread as int __cdecl callback(int timerId,
 *       int userData); typed void* here because existing callers pass differently typed callbacks.
 * @param interval Interval in clock counts (1193180 per second).
 * @param mode Bitmask of mode flags; see @ref timer_slot.
 * @param userData Opaque value passed back to the callback.
 * @return Slot ID in [1..19], or 0 if no free slot.
 * @details Slot indices start at 1 (slot 0 is reserved).
 */
int __cdecl timer_Create_552C18(void *callback, int interval, int mode, int userData);

/**
 * @brief Clear a timer slot.
 * @param timerId Slot index in [1..19]; out-of-range values no-op.
 * @details Safe to call on an already-free slot (return value is undefined in that case but nothing is
 *          written).
 */
int __cdecl timer_Destroy_552CD7(int timerId);

/**
 * @brief Change a slot's interval and reset its accumulator.
 * @param timerId Slot index in [1..19]; out-of-range no-op.
 * @param interval New interval value.
 */
int __cdecl timer_SetInterval_552CF8(int timerId, int interval);

/**
 * @brief Busy-wait until @c timer_TotalTicks advances by @p ticks.
 * @param ticks Number of ticks to wait.
 * @return Current tick count at exit.
 *
 * Quirk: pure busy loop. The dispatch thread still runs; this spins the calling thread. Preserved
 *        verbatim.
 */
int __cdecl timer_WaitTicks_552D28(int ticks);

/**
 * @brief Current total tick count.
 * @return @c timer_TotalTicks_6CF708.
 *
 * Original: timer.c
 */
int timer_GetTicks_552D58(void);

/**
 * @brief Ticks added per dispatch cycle.
 * @return @c timer_TickDelta_6CF9A4 (initialised to 19886 by @ref timer_InitInternal).
 */
int timer_GetTickDelta_552D62(void);

/**
 * @brief Re-align @c mode.bit3 timers to an external clock.
 * @param externalTicks Tick count from the caller's clock; values @c <= 0 suppress the accumulator
 *       shift but still reset @c totalElapsed.
 * @details For every timer with @c (mode & 8) != 0: - If @p externalTicks > 0 the accumulator is
 *          shifted by @c (externalTicks - totalElapsed). - @c totalElapsed is reset to 0 regardless.
 */
int __cdecl timer_SyncTimers_552D6C(int externalTicks);

/**
 * @brief Suspend the dispatch thread (ref-counted).
 * @return Previous suspend count from @c SuspendThread, or an undefined value on subsequent calls.
 * @details Only the first call actually calls @c SuspendThread; subsequent calls increment a counter.
 *          @ref timer_Resume_552BE7 must be called the same number of times to re-start.
 */
DWORD timer_Suspend_552BBE(void);

/**
 * @brief Pair to @ref timer_Suspend_552BBE -- decrements the counter, only the call that drops it to
 *        zero resumes the thread.
 * @return @c ResumeThread's return on the thread-resuming call, or the pre-decrement counter value
 *         otherwise.
 */
DWORD timer_Resume_552BE7(void);

#ifdef __cplusplus
}
#endif
