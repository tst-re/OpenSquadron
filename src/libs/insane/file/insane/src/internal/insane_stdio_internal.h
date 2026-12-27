#pragma once

/**
 * @file insane_stdio_internal.h
 * @brief Private INSANE Stdio module layout checks.
 *
 * The module has no private state beyond the two module-scope globals
 * already declared in the public header, so this file only carries the
 * struct-layout guards.
 */

#include "insane/filio.h"
#include "insane/stdio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Sanity checks: guard against struct-layout regressions. -- */

/* 7 function pointers x 4 bytes (Win32) == 28 bytes. */
_Static_assert(sizeof(struct insane_filio_vtable) == 28,
               "insane_filio_vtable size changed -- FILIO ABI regression.");

#ifdef __cplusplus
}
#endif
