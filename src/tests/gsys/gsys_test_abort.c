/**
 * @file gsys_test_abort.c
 * @brief Catches the signal of abort() and goes on with the test.
 */

#include <windows.h>

#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsys_test_abort.h"
#include "gsys_test_session.h"

static jmp_buf g_after_abort;
static char g_report[512];

static void __cdecl catch_abort(int signal_number)
{
    (void)signal_number;
    longjmp(g_after_abort, 1);
}

bool test_gsys_EndsTheProgram(void (*load)(void))
{
    char folder[MAX_PATH];
    void(__cdecl * old_handler)(int) = signal(SIGABRT, catch_abort);
    volatile bool ended = true;

    /* The report of the failure goes to a file in the current folder. */
    GetCurrentDirectoryA(sizeof(folder), folder);
    SetCurrentDirectoryA(test_gsys_TempFolder());

#pragma warning(suppress : 4611) /* No object needs a destructor. */
    if (setjmp(g_after_abort) == 0)
    {
        load();
        ended = false;
    }

    signal(SIGABRT, old_handler);
    DeleteFileA("ASSERT_FAIL.LOG");
    SetCurrentDirectoryA(folder);
    return ended;
}

const char *test_gsys_Report(void)
{
    return g_report;
}

void test_gsys_KeepReport(const char *text)
{
    if (strncmp(text, "[assert]", 8) == 0)
    {
        snprintf(g_report, sizeof(g_report), "%s", text);
    }
}

void test_gsys_QuietAbort(void)
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
}
