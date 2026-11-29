/**
 * @file boot_log.c
 * @brief Real bodies for @c app_LogMessage_587A10, @c app_LogPrintf_587A50,
 *        @c app_LogApplicationStart_587970, @c app_WriteLogToFile_5879D0.
 *
 * Pre-M11.1 each was a per-lib @c _stub in @c hal_scope_stubs.c (HAL) or
 * @c d3d_log.c (D3D), forwarding to @c stderr with a @c [hal] / @c [d3d]
 * prefix. M11.1 promotes them to canonical bodies that mirror the
 * binary:
 *
 *   - File-backed log to @c app_LogFileName_6DFA8C (typically
 *     "SCOUNDREL.LOG" in the reimpl, "ROGUE SQUADRON.LOG" in the
 *     original).
 *   - On-screen mirror through @c appDebug_Print_589E50 when
 *     @c app_Instance_796620.debugWindowEnabled is set.
 *   - All log writes gated by @c app_Instance_796620.logEnabled.
 *
 * The on-screen mirror goes through @c boot_DebugPrintHook_dev, which the
 * application points at @c appDebug_Print_589E50 (appDebug sits above boot in
 * the library graph, so boot cannot call it directly). The branch runs only
 * when @c debugWindowEnabled is set and a hook is installed.
 *
 * Original sources: app.c (binary; 0x587970 / 0x5879D0 / 0x587A10 /
 *                   0x587A50).
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "boot/app_state.h"
#include "boot/log.h"

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

/** @brief Log-file path. Original: 0x6DFA8C (256 B static).
 *
 *  Set by @c app_LogApplicationStart_587970; read by every
 *  @c app_WriteLogToFile_5879D0 call. */
static char app_LogFileName_6DFA8C[256];

/** @brief Vsprintf scratch buffer. Original: 0x6DF40C (256 B static).
 *
 *  Used exclusively by @c app_LogPrintf_587A50. No bounds check --
 *  faithful to the binary; engine callers never produce > 255 bytes
 *  per call. */
static char app_LogBuffer_6DF40C[256];

/** @brief Sink for the debug-console mirror; see boot/log.h. */
boot_DebugPrintFn boot_DebugPrintHook_dev;

/* Constants the binary stores as named log-message string literals. */
static const char NL_63E33C[]      = "\n";
static const char W_63E330[]       = "w";
static const char A_63E338[]       = "a";
static const char LOG_STARTS_HERE_63E30C[] = "Log starts here:\n-----------------\n";

/* ------------------------------------------------------------------ */
/*  Real bodies                                                        */
/* ------------------------------------------------------------------ */

void app_LogApplicationStart_587970(const char *logFileName) {
    FILE *fp;

    /* strcpy with no length check; WinMain feeds GetWindowName + ".LOG". */
    strcpy(app_LogFileName_6DFA8C, logFileName);

    fp = fopen(app_LogFileName_6DFA8C, W_63E330);
    if (fp != NULL) {
        fprintf(fp, LOG_STARTS_HERE_63E30C);
        fclose(fp);
    }
}

void __fastcall app_WriteLogToFile_5879D0(const char *message) {
    FILE *fp;

    if (!app_Instance_796620.logEnabled) {
        return;
    }

    fp = fopen(app_LogFileName_6DFA8C, A_63E338);
    if (fp != NULL) {
        fprintf(fp, "%s", message);
        fclose(fp);
    }
}

void app_LogMessage_587A10(const char *message) {
    /* The original calls appDebug_Print_589E50 for the message and for NL. */
    if (app_Instance_796620.debugWindowEnabled && boot_DebugPrintHook_dev) {
        boot_DebugPrintHook_dev(app_Instance_796620.debugWindow, (char *)message);
        boot_DebugPrintHook_dev(app_Instance_796620.debugWindow, (char *)NL_63E33C);
    }

    app_WriteLogToFile_5879D0(message);
    app_WriteLogToFile_5879D0(NL_63E33C);
}

void app_LogPrintf_587A50(const char *format, ...) {
    va_list args;

    va_start(args, format);
    vsprintf(app_LogBuffer_6DF40C, format, args);
    va_end(args);

    if (app_Instance_796620.debugWindowEnabled && boot_DebugPrintHook_dev) {
        boot_DebugPrintHook_dev(app_Instance_796620.debugWindow, app_LogBuffer_6DF40C);
    }

    app_WriteLogToFile_5879D0(app_LogBuffer_6DF40C);
}
