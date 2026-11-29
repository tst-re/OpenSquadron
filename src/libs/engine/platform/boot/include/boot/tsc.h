#pragma once

/**
 * @file tsc.h
 * @brief CPU Time Stamp Counter (RDTSC) primitives.
 *
 * Two faithful-port helpers over the x86 @c RDTSC instruction. Consumed
 * by the HAL frame-timing path (@c hal_ResetFrameWorkTimer_569F60 /
 * @c hal_UpdateFrameWorkTime_569F70 and their duplicates) to measure
 * per-frame CPU ticks with sub-microsecond resolution.
 *
 * Original source file: boot.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Reads the CPU timestamp counter (RDTSC).
 * @param counter Pointer to receive the current TSC value.
 * @details Stores the current value of the processor's 64-bit Time Stamp Counter into @c counter. Used
 *          for high-resolution timing -- the counter increments once per CPU clock cycle.
 */
void __cdecl boot_ReadTSC_573D10(uint64_t *counter);

/**
 * @brief Measures elapsed TSC ticks since last call.
 * @param timeStamp Pointer to running timestamp -- updated to the current TSC on return.
 * @return Elapsed ticks (low 32 bits) since last stored value.
 * @details Reads current TSC, computes delta from the stored timestamp, then updates the timestamp to
 *          current. Returns the low 32 bits of the delta (sufficient for short intervals at any
 *          realistic CPU clock).
 */
int __cdecl boot_GetElapsedTicks_573D22(uint64_t *timeStamp);

/**
 * @brief Test-only: install a deterministic TSC source.
 *
 * When installed, @ref boot_ReadTSC_573D10 returns the value of the
 * mock counter (post-incremented by the step, 1 by default, on every
 * read; see @ref boot_test_SetMockTSCStep) and
 * @ref boot_GetElapsedTicks_573D22 uses the same source for the
 * current read. Pass NULL to revert to the real @c RDTSC intrinsic.
 *
 * Not present in the original binary -- a test-instrumentation hook
 * so frame-timing and calibration tests can assert exact tick math
 * without racing against the real CPU clock.
 *
 * @param mockTsc  Pointer to a caller-owned 64-bit tick counter that
 *                 the boot layer reads (and post-increments by the step
 *                 on every call), or NULL to clear.
 */
void boot_test_SetMockTSC(uint64_t *mockTsc);

/**
 * @brief Test-only: set the per-read increment of the mock TSC source.
 *
 * Every read through the source installed by @ref boot_test_SetMockTSC
 * returns the counter and then advances it by @p step (default 1). A
 * ReadTSC / GetElapsedTicks pair therefore measures exactly @p step
 * ticks, which lets calibration tests drive the 50 ms timer callback
 * with a chosen tick delta. No effect while no mock source is installed.
 *
 * Not present in the original binary.
 *
 * @param step  Ticks added to the mock counter after each read.
 */
void boot_test_SetMockTSCStep(uint64_t step);

#ifdef __cplusplus
}
#endif
