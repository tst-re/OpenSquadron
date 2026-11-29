#pragma once

/**
 * @file log.h
 * @brief Boot-layer log entry points (@c app_LogMessage / @c app_LogPrintf).
 *
 * Two functions that the boot library owns post-M11.1. Pre-M11.1 they
 * lived as @c _stub forwarders to @c stderr in @c hal_scope_stubs.c
 * + @c d3d_log.c.
 *
 * Behaviour mirrors the binary:
 *   - Both append to the open log file at @c app_LogFileName_6DFA8C
 *     (named via @c app_LogApplicationStart_587970 from WinMain),
 *     gated by @c app_Instance_796620.logEnabled.
 *   - When @c app_Instance_796620.debugWindowEnabled is set, both also
 *     route to @c appDebug_Print_589E50 against the active debug
 *     console index in @c app_Instance_796620.debugWindow.
 *
 * Original sources: app.c (binary, 0x587A10 / 0x587A50).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Write a null-terminated message to the log file + debug window.
 * @param message Null-terminated message. Must not be NULL.
 * @details Tail-equivalent: when @c debugWindowEnabled, two @c appDebug_Print calls (message + newline)
 *          drive the on-screen console; followed by two @c app_WriteLogToFile calls to flush the same
 *          content to disk.
 */
void app_LogMessage_587A10(const char *message);

/**
 * @brief Variadic formatted-log entry.
 * @param format printf-style format string.
 * @param ... printf args.
 *
 * Original: app.c
 */
void app_LogPrintf_587A50(const char *format, ...);

/**
 * @brief Open the log file (truncate to fresh) and write the header "Log starts
 *        here:\n-----------------\n".
 * @param logFileName Full path or filename (e.g. "ROGUE SQUADRON.LOG" in the binary, "SCOUNDREL.LOG" in
 *       the reimpl).
 * @details Stores @p logFileName into @c app_LogFileName_6DFA8C for subsequent append-mode opens by @c
 *          app_WriteLogToFile_5879D0. Caller (WinMain) must have already set @c
 *          app_Instance_796620.logEnabled prior to any actual log writes.
 *
 * Original: app.c
 */
void app_LogApplicationStart_587970(const char *logFileName);

/**
 * @brief Append @p message to the log file (no newline added).
 * @param message Null-terminated message (or any byte sequence; the underlying @c fprintf uses the @c
 *       "%s" specifier).
 */
void __fastcall app_WriteLogToFile_5879D0(const char *message);

/**
 * @brief Signature of @c appDebug_Print_589E50 (console slot in ECX, text in EDX).
 */
typedef void (__fastcall *boot_DebugPrintFn)(unsigned short index, char *text);

/**
 * @brief Sink for the on-screen mirror of the log (reimplementation only).
 *
 * The original calls @c appDebug_Print_589E50 directly from
 * @c app_LogMessage / @c app_LogPrintf. The appDebug library sits above boot
 * in the library graph, so the application installs the function here
 * instead; with the pointer unset the mirror does nothing.
 */
extern boot_DebugPrintFn boot_DebugPrintHook_dev;

#ifdef __cplusplus
}
#endif
