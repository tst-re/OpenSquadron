#pragma once

/**
 * @file log.h
 * @brief GSYS log sink -- the lowest-level logging primitive in the engine.
 *
 * Higher layers (LecShare, INSANE, Rogue, Scoundrel) call @ref gsys_log_588F60
 * to emit messages. By default output is routed to the C runtime stdout via
 * printf. When the debug flag is set (see @ref gsys_SetLogDebugEnabled_588FB0)
 * output is routed to the Win32 debug-output channel so messages appear in
 * the IDE's Output window.
 *
 * In the original binary, the debug-flag branch forwarded to
 * app_LogPrintf_587A50 (a circular-buffer log in the app/Scoundrel layer).
 * That upward dependency cannot exist from gsys.lib, so the Windows
 * debug-output channel is used as a temporary equivalent. The app-layer
 * sink will be re-wired through a runtime callback once the app layer is
 * ported (milestone 11).
 *
 * Namespace prefix: gsys_
 * Original source file: gsys.c
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Formatted log emission -- printf-style.
 * @param format printf-style format string.
 * @param ... Format arguments.
 * @return Number of characters written to the scratch buffer.
 * @details Formats @p format and varargs into a 2 KB scratch buffer and dispatches the result to the
 *          currently-selected sink (see header comment).
 */
int gsys_log_588F60(const char *format, ...);

/**
 * @brief Toggles the debug-output sink.
 * @param enabled Non-zero to enable debug routing, 0 to disable.
 */
void __stdcall gsys_SetLogDebugEnabled_588FB0(int enabled);

/**
 * @brief Sink for formatted gsys log text.
 *
 * Receives the message already formatted, so no varargs cross the layer
 * boundary and gsys still calls nothing above itself.
 */
typedef void (*gsys_log_sink_fn)(const char *text);

/**
 * @brief Install (or clear, with NULL) the sink gsys log messages are routed to.
 *
 * Reimplementation-only. The binary dispatched straight to the app's circular
 * log; gsys sits below the app here, so the app installs this during start-up
 * instead. Without a sink the messages only reach printf, which a windowed
 * build discards -- and that silently swallows the allocator's guard-damage
 * reports.
 */
void gsys_SetLogSink(gsys_log_sink_fn sink);

/** @brief Currently installed sink, or NULL. */
extern gsys_log_sink_fn gsys_LogSink;

/**
 * @brief Report a failed engine invariant and stop, in every configuration.
 *
 * The original ships its own `_assert` (0x59DCF0, unported) live in retail:
 * it pops a MB_ABORTRETRYIGNORE box and can `raise(SIGABRT)` / `exit(3)`.
 * The port routed those sites through the CRT `assert()`, which `NDEBUG`
 * removes from Release -- so an exhausted pool stopped announcing itself and
 * fell through into an out-of-bounds access instead. That is the opposite of
 * what the original does, and it hides exactly the failures worth seeing.
 *
 * This reporter is deliberately NOT compiled out. It writes the message,
 * file and line through the log sink (so it lands in OPENSQUADRON.LOG) and
 * into ASSERT_FAIL.LOG, then aborts.
 *
 * @param expr Failed condition, as text.
 * @param file Source file of the check.
 * @param line Line of the check.
 */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/**
 * @brief Report a failed check and continue, like the Ignore choice of the
 *        original `_assert` (0x59DCF0).
 *
 * For sites whose original code goes on after `_assert` (the statements that
 * follow the check are part of the behaviour, e.g. a skipped mip level or a
 * 0xFFFF "not found" store). Writes the message, file and line through the
 * log sink and appends them to ASSERT_FAIL.LOG, then returns.
 *
 * @param expr Failed condition, as text.
 * @param file Source file of the check.
 * @param line Line of the check.
 */
void gsys_ReportAssert(const char *expr, const char *file, unsigned line);

/**
 * @brief Engine invariant that survives Release, unlike CRT `assert`.
 *
 * Use at sites where the original's own `_assert` would have fired -- pool
 * exhaustion above all. Everything else may keep using `assert`.
 */
#define GSYS_REQUIRE(cond, msg)                                               \
    do {                                                                      \
        if (!(cond))                                                          \
            gsys_ReportFatalAssert((msg), __FILE__, (unsigned)__LINE__);      \
    } while (0)

#ifdef __cplusplus
}
#endif
