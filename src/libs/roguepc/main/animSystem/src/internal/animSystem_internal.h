#pragma once

/**
 * @file animSystem_internal.h
 * @brief Internal declarations of animSystem.lib: the _assert mapping and the
 *        assertion string constants defined in animSystem_globals.c.
 *
 * Original source file: AnimSystem.c
 */

#include "gsys/log.h"     /* gsys_ReportFatalAssert */

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* Assertion source-file names (one copy per _assert site in the EXE). */
extern const char ANIM_SYSTEM_C_5F4D80[];
extern const char ANIM_SYSTEM_C_5F4DC4[];
extern const char ANIM_SYSTEM_C_5F4DFC[];

/* Assertion expressions. */
extern const char STRLEN_NAME_LT_32_5F4DB0[];
extern const char J_NEQ_MINUS_ONE_5F4DF4[];
extern const char ANIM_HANDLES_J_ASYS_HANDLE_NEQ_NULL_5F4E2C[];

#ifdef __cplusplus
}
#endif
