/**
 * @file boot_tsc.c
 * @brief RDTSC helpers of the boot layer.
 *
 * Bodies of boot_ReadTSC (0x573D10) and boot_GetElapsedTicks (0x573D22).
 * Both read the 64-bit time stamp counter with a single @c RDTSC
 * (the MSVC @c __rdtsc() intrinsic).
 *
 * A replacement TSC source (not in the original) sits on top of the
 * faithful path and is inert by default: @ref boot_test_SetMockTSC /
 * @ref boot_test_SetMockTSCStep replace @c RDTSC with a caller-owned
 * counter.
 *
 * Original source file: boot.c
 */

#include <intrin.h>

#include "boot/tsc.h"

/* ------------------------------------------------------------------ */
/*  Replacement TSC source (not in the original)                       */
/* ------------------------------------------------------------------ */

static uint64_t *boot_mock_tsc = 0;
static uint64_t  boot_mock_tsc_step = 1;

void boot_test_SetMockTSC(uint64_t *mockTsc) {
    boot_mock_tsc = mockTsc;
}

void boot_test_SetMockTSCStep(uint64_t step) {
    boot_mock_tsc_step = step;
}

static uint64_t boot_ReadTSC_internal(void) {
    if (boot_mock_tsc) {   /* replacement source installed */
        uint64_t value = *boot_mock_tsc;
        *boot_mock_tsc = value + boot_mock_tsc_step;
        return value;
    }
    return (uint64_t)__rdtsc();
}

/* ------------------------------------------------------------------ */
/*  Bodies                                                             */
/* ------------------------------------------------------------------ */

void __cdecl boot_ReadTSC_573D10(uint64_t *counter) {
    *counter = boot_ReadTSC_internal();
}

int __cdecl boot_GetElapsedTicks_573D22(uint64_t *timeStamp) {
    uint64_t now, delta;
    now = boot_ReadTSC_internal();
    delta = now - *timeStamp;
    *timeStamp = now;
    /* sub/sbb computes the full 64-bit delta; only eax (low 32 bits) is returned. */
    return (int)(uint32_t)delta;
}
