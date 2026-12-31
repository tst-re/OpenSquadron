/**
 * @file test_disk_prompt.c
 * @brief Unit tests of the text of the disk swap prompt: only %d and %% are replaced, and the result fits its buffer.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "internal/game_disk_prompt.h"

/* Size of the buffer of the message panel. */
#define PROMPT_SIZE 200

/* Builds the text in a block of its own, so that AddressSanitizer sees a write behind it. */
static void assert_prompt(const char *text, int diskNumber, const char *expected)
{
    char *buffer = malloc(PROMPT_SIZE);

    assert_non_null(buffer);
    memset(buffer, '#', PROMPT_SIZE);
    game_FormatDiskPrompt(buffer, PROMPT_SIZE, text, diskNumber);
    assert_non_null(memchr(buffer, '\0', PROMPT_SIZE));
    assert_string_equal(buffer, expected);
    free(buffer);
}

/* Fills a text with count times 'a' and puts an end behind it. */
static void fill_text(char *text, size_t count, const char *end)
{
    memset(text, 'a', count);
    memcpy(text + count, end, strlen(end) + 1);
}

static void test_disk_prompt_number_replaced(void **state)
{
    (void)state;
    assert_prompt("Please Insert Disk %d.\nPress any key to continue, ESC to quit.", 2,
                  "Please Insert Disk 2.\nPress any key to continue, ESC to quit.");
    assert_prompt("%d", INT32_MIN, "-2147483648");
}

static void test_disk_prompt_plain_text_unchanged(void **state)
{
    (void)state;
    assert_prompt("Insert the disk, then press a key.", 1, "Insert the disk, then press a key.");
    assert_prompt("", 1, "");
}

static void test_disk_prompt_two_numbers_replaced(void **state)
{
    (void)state;
    assert_prompt("Disk %d, again: disk %d", 3, "Disk 3, again: disk 3");
}

static void test_disk_prompt_double_percent_becomes_one(void **state)
{
    (void)state;
    assert_prompt("100%% of disk %d", 1, "100% of disk 1");
    assert_prompt("%%d %%%d", 1, "%d %1");
}

static void test_disk_prompt_other_conversions_unchanged(void **state)
{
    (void)state;
    assert_prompt("Disk %s", 1, "Disk %s");
    assert_prompt("Disk %n", 1, "Disk %n");
    assert_prompt("Disk %300d %x %*d % d", 1, "Disk %300d %x %*d % d");
}

static void test_disk_prompt_percent_at_the_end_unchanged(void **state)
{
    (void)state;
    assert_prompt("Disk %d: 100%", 1, "Disk 1: 100%");
    assert_prompt("%", 1, "%");
}

static void test_disk_prompt_longest_text_unchanged(void **state)
{
    char text[PROMPT_SIZE];

    (void)state;
    fill_text(text, PROMPT_SIZE - 1, "");
    assert_prompt(text, 1, text);
}

static void test_disk_prompt_long_text_cut(void **state)
{
    char text[1001];
    char expected[PROMPT_SIZE];

    (void)state;
    fill_text(expected, PROMPT_SIZE - 1, "");
    fill_text(text, PROMPT_SIZE, "");
    assert_prompt(text, 1, expected);
    fill_text(text, sizeof(text) - 1, "");
    assert_prompt(text, 1, expected);
}

static void test_disk_prompt_number_at_the_end_of_the_buffer(void **state)
{
    char text[PROMPT_SIZE + 8];
    char expected[PROMPT_SIZE];

    (void)state;

    /* The number takes the last two places. */
    fill_text(text, PROMPT_SIZE - 3, "%d");
    fill_text(expected, PROMPT_SIZE - 3, "12");
    assert_prompt(text, 12, expected);

    /* One place is left: the number is not cut, and nothing follows in its place. */
    fill_text(text, PROMPT_SIZE - 2, "%db");
    fill_text(expected, PROMPT_SIZE - 2, "");
    assert_prompt(text, 12, expected);

    /* One place is left for "%%". */
    fill_text(text, PROMPT_SIZE - 2, "%%b");
    fill_text(expected, PROMPT_SIZE - 2, "%");
    assert_prompt(text, 12, expected);
}

static void test_disk_prompt_smallest_buffer_terminated(void **state)
{
    char buffer[2] = {'#', '#'};

    (void)state;
    game_FormatDiskPrompt(buffer, 1, "Disk %d", 1);
    assert_int_equal(buffer[0], '\0');
    assert_int_equal(buffer[1], '#');
}

int main(void)
{
    const struct CMUnitTest disk_prompt_tests[] = {
        cmocka_unit_test(test_disk_prompt_number_replaced),
        cmocka_unit_test(test_disk_prompt_plain_text_unchanged),
        cmocka_unit_test(test_disk_prompt_two_numbers_replaced),
        cmocka_unit_test(test_disk_prompt_double_percent_becomes_one),
        cmocka_unit_test(test_disk_prompt_other_conversions_unchanged),
        cmocka_unit_test(test_disk_prompt_percent_at_the_end_unchanged),
        cmocka_unit_test(test_disk_prompt_longest_text_unchanged),
        cmocka_unit_test(test_disk_prompt_long_text_cut),
        cmocka_unit_test(test_disk_prompt_number_at_the_end_of_the_buffer),
        cmocka_unit_test(test_disk_prompt_smallest_buffer_terminated),
    };

    return cmocka_run_group_tests(disk_prompt_tests, NULL, NULL);
}
