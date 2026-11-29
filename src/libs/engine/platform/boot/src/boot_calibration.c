/**
 * @file boot_calibration.c
 * @brief CPU frequency measurement and x87 control-word setup.
 *
 * Bodies:
 *   - boot_ResetFPU_587A90                  (0x587A90)
 *   - boot_TimerCallback_587AC0             (0x587AC0, calibration timer)
 *   - boot_MeasureProcessorFrequency_587B10 (0x587B10)
 *
 * Storage:
 *   - boot_FPUControlScratch_6DF50C         -- memory operand of the
 *                                              fstcw / fldcw pair; only its
 *                                              low WORD is written by fstcw.
 *   - boot_TotalElapsedTime_6DF518          -- running sum of
 *                                              elapsed_ticks * 0.02f, scaled
 *                                              in place at the end.
 *   - boot_ProcessorTimestampCounter_6DFB8C -- TSC snapshot shared by the
 *                                              sampling loop and the callback.
 *   - boot_CalibrationEvent_6DF624          -- auto-reset event the callback
 *                                              signals once per sample.
 *
 * The float arithmetic is written so that /arch:IA32 (x87, 53-bit
 * precision control) evaluates it with the operation order and roundings
 * of the original: float constants widened to double, one rounding to
 * float at the store.
 *
 * Original source file: boot.c
 */

#include "boot/calibration.h"
#include "boot/tsc.h"

#include "gsys/log.h"      /* gsys_ReportFatalAssert */

#pragma comment(lib, "winmm.lib")

/* Original _assert(msg, file, line); it can return, so execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

static const char BOOT_C_63E384[] = "boot.c";
static const char TIMEBEGINPERIOD_1_EQ_TIMERR_NOERROR_63E360[] = "timeBeginPeriod(1)==TIMERR_NOERROR";
static const char EV_HANDLE_NEQ_NULL_63E350[] = "ev_handle!=NULL";
static const char TIME_ID_NEQ_NULL_63E340[] = "time_id!=NULL";

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

int       boot_FPUControlScratch_6DF50C;
float     boot_TotalElapsedTime_6DF518;
uint64_t  boot_ProcessorTimestampCounter_6DFB8C;
HANDLE    boot_CalibrationEvent_6DF624;

/* ------------------------------------------------------------------ */
/*  boot_ResetFPU_587A90                                               */
/* ------------------------------------------------------------------ */

void boot_ResetFPU_587A90(void) {
    /* finit leaves CW = 0x037F; fstcw stores it into the low WORD. */
    __asm {
        finit
        fstcw word ptr boot_FPUControlScratch_6DF50C
    }
    /* Clear PC (bits 8-9 -> 24-bit precision) and the ZM / OM masks
     * (bits 2-3 -> divide-by-zero and overflow exceptions unmasked).
     * Rounding control stays round-to-nearest. 0x037F -> 0x0073. */
    boot_FPUControlScratch_6DF50C &= 0xFFFFFCF3;
    __asm {
        fldcw word ptr boot_FPUControlScratch_6DF50C
    }
}

/* ------------------------------------------------------------------ */
/*  boot_TimerCallback_587AC0 -- calibration timer (LPTIMECALLBACK)    */
/* ------------------------------------------------------------------ */

/** @brief One-shot 50 ms multimedia-timer callback used by the TSC calibration. */
static void __stdcall boot_TimerCallback_587AC0(UINT uTimerID, UINT uMsg,
                                                DWORD_PTR dwUser,
                                                DWORD_PTR dw1, DWORD_PTR dw2) {
    uint32_t elapsed;

    (void)uTimerID;
    (void)uMsg;
    (void)dwUser;
    (void)dw1;
    (void)dw2;

    elapsed = (uint32_t)boot_GetElapsedTicks_573D22(&boot_ProcessorTimestampCounter_6DFB8C);
    boot_TotalElapsedTime_6DF518 =
        (float)((double)elapsed * (double)0.02f + (double)boot_TotalElapsedTime_6DF518);
    SetEvent(boot_CalibrationEvent_6DF624);
}

/* ------------------------------------------------------------------ */
/*  boot_MeasureProcessorFrequency_587B10                              */
/* ------------------------------------------------------------------ */

int boot_MeasureProcessorFrequency_587B10(void) {
    UINT timerId;
    int samplesLeft;
    double scaledTotal;
    int freqResult;

    if (timeBeginPeriod(1u) != TIMERR_NOERROR) {
        _assert(TIMEBEGINPERIOD_1_EQ_TIMERR_NOERROR_63E360, BOOT_C_63E384, 328);
    }

    boot_CalibrationEvent_6DF624 = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (boot_CalibrationEvent_6DF624 == NULL) {
        _assert(EV_HANDLE_NEQ_NULL_63E350, BOOT_C_63E384, 331);
    }

    /* boot_TotalElapsedTime is not cleared: the sum starts from its
     * current value (zero in .bss on the only call). */
    samplesLeft = 20;
    do {
        boot_ReadTSC_573D10(&boot_ProcessorTimestampCounter_6DFB8C);

        timerId = timeSetEvent(50u, 0,
                               boot_TimerCallback_587AC0,
                               (DWORD_PTR)0, TIME_ONESHOT);
        if (timerId == 0) {
            _assert(TIME_ID_NEQ_NULL_63E340, BOOT_C_63E384, 338);
        }

        WaitForSingleObject(boot_CalibrationEvent_6DF624, INFINITE);
        timeKillEvent(timerId);
        /* Redundant for an auto-reset event; kept as in the original. */
        ResetEvent(boot_CalibrationEvent_6DF624);
        --samplesLeft;
    } while (samplesLeft != 0);

    CloseHandle(boot_CalibrationEvent_6DF624);
    timeEndPeriod(1u);

    /* total *= 5.0e-5f (stored rounded to float); the unrounded product is
     * multiplied by 0.2f and truncated (ftol). MHz = 5 * trunc(...), i.e.
     * truncated to a multiple of 5. */
    scaledTotal = (double)boot_TotalElapsedTime_6DF518 * (double)5.0e-5f;
    boot_TotalElapsedTime_6DF518 = (float)scaledTotal;
    freqResult = 5 * (int)(int64_t)(scaledTotal * (double)0.2f);

    return freqResult;
}
