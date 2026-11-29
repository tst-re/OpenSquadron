/**
 * @file gsys_log.c
 * @brief GSYS log sink.
 *
 * Original source file: gsys.c (log sub-group, 0x588F60 / 0x588FB0).
 *
 * The original binary buffered the formatted message in a 2 KB static
 * buffer, then dispatched to either @c app_LogPrintf_587A50 (circular
 * log in the app layer) or plain @c printf. gsys cannot call @c app_
 * directly in our layering, so the debug-sink branch is routed to
 * @c OutputDebugStringA for now; milestone 11 (app layer) will install
 * a runtime callback.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "gsys/log.h"

/** Scratch buffer for vsprintf. Matches the size of the original global. */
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
 * @brief Formatted-message scratch area.
 *
 * Original: gsys_LogBuffer (gsys.c @ 0x6DFBD0).
 */
static char gsys_LogBuffer_6DFBD0[GSYS_LOG_BUFFER_SIZE];

/**
 * @brief Non-zero while the debug sink (OutputDebugStringA) is active.
 *
 * Original: gsys_LogDebugEnabled (gsys.c @ 0x6E03D0).
 */
static int gsys_LogDebugEnabled_6E03D0;

/* ------------------------------------------------------------------ */
/*  Public API.                                                       */
/* ------------------------------------------------------------------ */

int gsys_log_588F60(const char *format, ...) {
    va_list args;
    int written;

    va_start(args, format);
    /* vsprintf was the original choice; we keep it for behaviour parity.
     * The buffer is 2 KB and every caller in the engine stays under that,
     * so the unsafe variant is acceptable (and silenced via the project's
     * _CRT_SECURE_NO_WARNINGS define). */
    written = vsprintf(gsys_LogBuffer_6DFBD0, format, args);
    va_end(args);

    if (gsys_LogDebugEnabled_6E03D0) {
        OutputDebugStringA(gsys_LogBuffer_6DFBD0);
    } else {
        /* printf alone was a dead end: this is a windowed application with no
         * console, so everything gsys logged was discarded. printf is kept as
         * well -- it costs nothing and reaches a console when one is attached. */
        printf("%s", gsys_LogBuffer_6DFBD0);
    }

    /* The sink runs on BOTH branches, which the binary's two-way choice did
     * not do. boot_Initialize enables the debug branch during start-up
     * (faithful: boot.c @ 0x573BC0 calls gsys_SetLogDebugEnabled(1)), so
     * everything gsys logs after boot went to OutputDebugStringA alone --
     * invisible without a debugger attached. That silently swallowed the
     * allocator's "memory prologue/epilogue has been damaged" reports, the
     * engine's only warning before a heap overrun surfaces as a crash
     * somewhere unrelated. The sink is a reimplementation-only addition and
     * writes to the log file, so making it unconditional costs no fidelity. */
    if (gsys_LogSink != NULL) {
        gsys_LogSink(gsys_LogBuffer_6DFBD0);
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
 * (0x59DCF0, unported) is live in retail; routing those sites through the
 * CRT `assert()` removed them from Release, which turned pool exhaustion
 * from a visible stop into a silent out-of-bounds access.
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
