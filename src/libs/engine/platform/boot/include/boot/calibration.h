#pragma once

/**
 * @file calibration.h
 * @brief CPU frequency measurement and x87 control-word setup.
 *
 *   - @c boot_ResetFPU_587A90                  -- @c finit, then loads
 *                                                  control word 0x0073.
 *   - @c boot_MeasureProcessorFrequency_587B10 -- 20 x 50 ms TSC samples
 *                                                  -> MHz, via a one-shot
 *                                                  multimedia timer and the
 *                                                  file-static callback
 *                                                  @c boot_TimerCallback_587AC0.
 *
 * The frequency is stored into
 * @c app_Instance_796620.systemInfo.processorFreq by the caller
 * (@c app_GetSystemInfo_587C20). Total measurement time: about 1 second.
 *
 * Original source file: boot.c (0x587A90 / 0x587AC0 / 0x587B10).
 */

#include <stdint.h>

#include <windows.h>
#include <mmsystem.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief fstcw / fldcw memory operand of boot_ResetFPU (low WORD used). Original: 0x6DF50C. */
extern int boot_FPUControlScratch_6DF50C;

/** @brief Calibration accumulator (sum of elapsed_ticks * 0.02f, then scaled by 5.0e-5f). Original: 0x6DF518. */
extern float boot_TotalElapsedTime_6DF518;

/** @brief TSC snapshot written by the sampling loop and advanced by the calibration callback. Original: 0x6DFB8C. */
extern uint64_t boot_ProcessorTimestampCounter_6DFB8C;

/** @brief Auto-reset event the calibration callback signals once per sample. Original: 0x6DF624. */
extern HANDLE boot_CalibrationEvent_6DF624;

/**
 * @brief Re-initialise the x87 FPU and load the engine's control word.
 * @details Executes @c finit (CW = 0x037F), stores the control word into @c
 *          boot_FPUControlScratch_6DF50C, masks it with @c 0xFFFFFCF3 and loads it back. The resulting
 *          CW is 0x0073: - precision control 00 = 24-bit (single precision), - rounding control 00 =
 *          round to nearest, - divide-by-zero (ZM) and overflow (OM) exceptions unmasked; invalid,
 *          denormal, underflow and precision stay masked. Called once at the top of the game thread.
 *          SSE state (MXCSR) is not touched.
 *
 * Original: boot.c
 */
void boot_ResetFPU_587A90(void);

/**
 * @brief Estimate the CPU clock frequency via RDTSC and a 50 ms multimedia timer.
 * @return Estimated processor frequency in MHz (multiple of 5).
 *
 * Original: boot.c
 */
int boot_MeasureProcessorFrequency_587B10(void);

#ifdef __cplusplus
}
#endif
