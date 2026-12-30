#pragma once

/**
 * @file gsys_test_abort.h
 * @brief Catches the end of the program in a test: a load that calls gsys_ReportFatalAssert.
 */

#include <stdbool.h>

/**
 * @brief Runs a function and tells whether it ended the program.
 * @param load The function.
 * @return true when it called abort().
 * @details The memory the function took stays taken. The report goes to ASSERT_FAIL.LOG in the temporary folder of the
 *          session and is deleted. The engine reports only the first failure of a program.
 */
bool test_gsys_EndsTheProgram(void (*load)(void));

/**
 * @brief Gives the last report of gsys_ReportFatalAssert or gsys_ReportAssert, as it went to the log.
 * @return The text, empty when there was none. Only for a program that has installed @ref test_gsys_KeepReport.
 */
const char *test_gsys_Report(void);

/** @brief Sink for gsys_SetLogSink that keeps the reports and drops all other text. */
void test_gsys_KeepReport(const char *text);

/** @brief Keeps abort() from showing a message box in Debug. Call it before the first test. */
void test_gsys_QuietAbort(void);
