/**
 * @file test_img.c
 * @brief Tests of the messages about damaged pictures in the img library.
 *
 * The library remembers the pictures of the whole run, so each test has names of its own, and the test that fills the
 * list comes last.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdio.h>
#include <string.h>

#include "gsys/log.h"
#include "img/img.h"
#include "lecshare/types.h"

/* Limits of the library */
#define TEST_MAX_REPORTED 128
#define TEST_MAX_MESSAGE 199

static char g_log[1024]; /* last line of the log of the game */
static int g_log_lines;
static char g_message[1024]; /* last message of the INSANE library */
static int g_messages;

static void test_Sink(const char *text)
{
    strcpy_s(g_log, sizeof(g_log), text);
    ++g_log_lines;
}

static int test_Printf(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    vsnprintf(g_message, sizeof(g_message), format, arguments);
    va_end(arguments);
    ++g_messages;

    return 0;
}

static const struct lec_share g_share = {.Printf_50C66C = test_Printf};

static int test_setup(void **state)
{
    (void)state;
    gsys_SetLogSink(test_Sink);
    g_log[0] = 0;
    g_log_lines = 0;
    g_message[0] = 0;
    g_messages = 0;

    return 0;
}

static void test_img_refused_picture_is_in_both(void **state)
{
    (void)state;
    img_ReportBadPicture(&g_share, "ReadTga", "both.tga", "The file is too short");
    assert_string_equal(g_log, "[pictures] \"both.tga\": The file is too short.\n");
    assert_string_equal(g_message, "ReadTga Module: \"both.tga\": The file is too short.");
}

static void test_img_picture_is_logged_once(void **state)
{
    (void)state;
    img_ReportBadPicture(&g_share, "ReadTga", "D:\\Again.tga", "first");
    img_ReportBadPicture(&g_share, "ReadTga", "D:\\Again.tga", "second");
    img_LogBadPicture("d:\\AGAIN.TGA", "third");
    assert_int_equal(g_log_lines, 1);
    assert_string_equal(g_log, "[pictures] \"D:\\Again.tga\": first.\n");

    /* The INSANE library gets every message, as before. */
    assert_int_equal(g_messages, 2);
    img_LogBadPicture("D:\\Again2.tga", "other");
    assert_int_equal(g_log_lines, 2);
}

/* A name or a reason with a percent sign is text, not a format. */
static void test_img_percent_sign_is_text(void **state)
{
    (void)state;
    img_ReportBadPicture(&g_share, "ReadTga", "100%s.tga", "50%n");
    assert_string_equal(g_log, "[pictures] \"100%s.tga\": 50%n.\n");
    assert_string_equal(g_message, "ReadTga Module: \"100%s.tga\": 50%n.");
}

static void test_img_long_message_is_cut(void **state)
{
    char path[400];

    (void)state;
    memset(path, 'a', sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    img_ReportBadPicture(&g_share, "ReadTga", path, "reason");
    assert_int_equal(strlen(g_message), TEST_MAX_MESSAGE);
    assert_non_null(strstr(g_log, path));
    assert_non_null(strstr(g_log, "reason"));
    img_ReportBadPicture(&g_share, "ReadTga", path, "reason");
    assert_int_equal(g_log_lines, 1);
}

static void test_img_full_list_is_said_once(void **state)
{
    char expected[128];

    (void)state;

    for (int i = 0; i < 2 * TEST_MAX_REPORTED; ++i)
    {
        char path[32];

        sprintf_s(path, sizeof(path), "many%d.tga", i);
        img_LogBadPicture(path, "reason");
    }

    sprintf_s(expected, sizeof(expected), "[pictures] More than %d pictures are damaged; the others are not named.\n",
              TEST_MAX_REPORTED);
    assert_string_equal(g_log, expected);
    /* The tests before this one took some of the places. */
    assert_in_range(g_log_lines, 2, TEST_MAX_REPORTED + 1);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_img_refused_picture_is_in_both, test_setup),
        cmocka_unit_test_setup(test_img_picture_is_logged_once, test_setup),
        cmocka_unit_test_setup(test_img_percent_sign_is_text, test_setup),
        cmocka_unit_test_setup(test_img_long_message_is_cut, test_setup),
        cmocka_unit_test_setup(test_img_full_list_is_said_once, test_setup),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
