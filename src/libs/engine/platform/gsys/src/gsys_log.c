/**
 * @file gsys_log.c
 * @brief GSYS log sink.
 *
 * Original source file: gsys.c (log sub-group, 0x588F60 / 0x588FB0).
 *
 * The original binary formatted the message in a 2 KB buffer, then dispatched to either @c app_LogPrintf_587A50
 * (circular log in the app layer) or plain @c printf. gsys cannot call @c app_
 * directly in this layering, so the debug-sink branch is routed to
 * @c OutputDebugStringA, and the app layer installs a runtime sink
 * (@c gsys_SetLogSink).
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "gsys/log.h"

/** Size of the buffer for a formatted message, as in the original. */
#define GSYS_LOG_BUFFER_SIZE 2048

/**
 * @brief Installed sink for formatted gsys messages, or NULL for none.
 *
 * Takes the already-formatted text so no varargs cross the layer boundary.
 * gsys never calls upward on its own; the app installs this during start-up.
 */
gsys_log_sink_fn gsys_LogSink = NULL;

void gsys_SetLogSink(gsys_log_sink_fn sink) {
    gsys_LogSink = sink;
}

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Non-zero while the debug sink (OutputDebugStringA) is active.
 *
 * Original: gsys_LogDebugEnabled (gsys.c @ 0x6E03D0).
 */
static int gsys_LogDebugEnabled_6E03D0;

/* ------------------------------------------------------------------ */
/*  Public API.                                                       */
/* ------------------------------------------------------------------ */

int gsys_log_588F60(const char *format, ...)
{
    /* Port change: every call has a buffer of its own. The original uses one for all threads, so a message of the data
     * retrieval thread could mix with one of its caller. */
    char buffer[GSYS_LOG_BUFFER_SIZE];
    va_list args;
    int written;

    /* Guard: a longer message is cut. The original writes past its buffer. */
    va_start(args, format);
    written = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    if (gsys_LogDebugEnabled_6E03D0)
    {
        OutputDebugStringA(buffer);
    }
    else
    {
        /* A windowed application has no console, so this output is normally lost. It reaches a console when one is
         * attached. */
        printf("%s", buffer);
    }

    /* Port change: the sink gets every message. boot_Initialize switches the debug output on at the start, and without
     * the sink the messages after it, such as damaged memory, would reach only a debugger. */
    if (gsys_LogSink != NULL)
    {
        gsys_LogSink(buffer);
    }

    return written;
}

void __stdcall gsys_SetLogDebugEnabled_588FB0(int enabled) {
    gsys_LogDebugEnabled_6E03D0 = enabled;
}

/* ------------------------------------------------------------------ */
/*  Engine invariants that survive Release                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Report a failed engine invariant and stop. See gsys/log.h.
 *
 * Deliberately not compiled out by NDEBUG. The original's own `_assert`
 * (0x59DCF0) is live in retail; a CRT `assert()` would vanish from Release
 * and turn pool exhaustion from a visible stop into a silent out-of-bounds
 * access.
 */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line)
{
    static int reentered;
    FILE *f;

    if (expr == NULL)
        expr = "(null)";
    if (file == NULL)
        file = "(null)";

    /* A failing invariant inside the log path must not recurse forever. */
    if (!reentered) {
        reentered = 1;
        gsys_log_588F60("[assert] %s\n          at %s:%u\n", expr, file, line);
        f = fopen("ASSERT_FAIL.LOG", "w");
        if (f != NULL) {
            fprintf(f, "engine invariant failed\n  %s\n  at %s:%u\n",
                    expr, file, line);
            fflush(f);
            fclose(f);
        }
    }

    abort();
}

/**
 * @brief Report a failed check and continue. See gsys/log.h.
 *
 * Same report as gsys_ReportFatalAssert (log sink + ASSERT_FAIL.LOG, here
 * appended), without stopping: the caller goes on as the original does after
 * its `_assert` returns.
 */
void gsys_ReportAssert(const char *expr, const char *file, unsigned line)
{
    static int reporting;
    FILE *f;

    if (expr == NULL)
        expr = "(null)";
    if (file == NULL)
        file = "(null)";

    /* A failing check inside the log path must not recurse forever. */
    if (reporting)
        return;
    reporting = 1;
    gsys_log_588F60("[assert] %s\n          at %s:%u\n", expr, file, line);
    f = fopen("ASSERT_FAIL.LOG", "a");
    if (f != NULL) {
        fprintf(f, "check failed (continuing)\n  %s\n  at %s:%u\n",
                expr, file, line);
        fflush(f);
        fclose(f);
    }
    reporting = 0;
}
