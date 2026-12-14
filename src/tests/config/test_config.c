/**
 * @file test_config.c
 * @brief Unit tests of the config library: loading plain and "RCNE"-encrypted files (docs/formats/tab.md), the
 *        lookup of "\KEY\default" strings, escapes, and damaged or unusual files. The files are written to a
 *        temporary folder.
 */

/* fopen is used as in standard C; MSVC would otherwise ask for its _s variant. */
#define _CRT_SECURE_NO_WARNINGS

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include <windows.h>

#include "config/config.h"

static char g_path[MAX_PATH];

/* Writes @p size bytes to the test file; with @p encrypted, the "RCNE" signature and the bytes XOR 0xDD. */
static void write_file(const char *text, size_t size, int encrypted)
{
    FILE *file = fopen(g_path, "wb");
    size_t i;

    assert_non_null(file);
    if (encrypted)
    {
        fwrite("RCNE", 1, 4, file);
        for (i = 0; i < size; ++i)
        {
            fputc((unsigned char)text[i] ^ 0xDD, file);
        }
    }
    else
    {
        fwrite(text, 1, size, file);
    }
    fclose(file);
}

static void load_text(const char *text, int encrypted)
{
    write_file(text, strlen(text), encrypted);
    assert_int_equal(config_LoadFile_4C8210(g_path), 1);
}

/* config_FindEntry_4C8516 takes a writable key; the tests pass string literals through a copy. */
static const char *find(const char *key)
{
    static char copy[600];

    strcpy(copy, key);
    return config_FindEntry_4C8516(copy);
}

static int group_setup(void **state)
{
    char temp[MAX_PATH];

    (void)state;
    if (GetTempPathA(sizeof(temp), temp) == 0)
    {
        return -1;
    }
    snprintf(g_path, sizeof(g_path), "%stest_config_%lu.dat", temp, GetCurrentProcessId());
    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    DeleteFileA(g_path);
    return 0;
}

static int teardown(void **state)
{
    (void)state;
    config_Cleanup_4C84E2();
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Lookup                                                             */
/* ------------------------------------------------------------------ */

static void test_config_find_without_file_returns_default(void **state)
{
    (void)state;
    assert_string_equal(find("\\KEY\\default text"), "default text");
    assert_string_equal(find("\\ONLYKEY"), "");
}

static void test_config_find_passes_other_strings_through(void **state)
{
    (void)state;
    assert_null(config_FindEntry_4C8516(NULL));
    assert_string_equal(find(""), "");
    assert_string_equal(find("PLAIN TEXT"), "PLAIN TEXT");
}

static void test_config_plain_file_values_are_found(void **state)
{
    (void)state;
    load_text("KEY1\tValue one\r\nkey2\tSecond\r\n", 0);
    assert_string_equal(find("\\KEY1\\def"), "Value one");
    assert_string_equal(find("\\Key2\\def"), "Second");
    assert_string_equal(find("\\KEY3\\def"), "def");
}

static void test_config_encrypted_file_values_are_found(void **state)
{
    (void)state;
    load_text("KEY1\tValue one\r\nkey2\tSecond\r\n", 1);
    assert_string_equal(find("\\KEY1\\def"), "Value one");
    assert_string_equal(find("\\KEY2\\def"), "Second");
}

static void test_config_lines_end_at_any_run_of_cr_and_lf(void **state)
{
    (void)state;
    load_text("A\tone\n\n\rB\ttwo\rC\tthree", 0);
    assert_string_equal(find("\\A\\"), "one");
    assert_string_equal(find("\\B\\"), "two");
    assert_string_equal(find("\\C\\"), "three");
}

static void test_config_escapes_are_decoded(void **state)
{
    (void)state;
    load_text("E\tline\\nbreak\\x41\\101\\t\\\\\r\n", 0);
    assert_string_equal(find("\\E\\"), "line\nbreakAA\t\\");
}

static void test_config_line_without_tab_has_empty_value(void **state)
{
    (void)state;
    load_text("NOVALUE\r\nX\tx\r\n", 0);
    assert_string_equal(find("\\NOVALUE\\def"), "\\NOVALUE\\def");
    assert_string_equal(find("\\X\\def"), "x");
}

static void test_config_cleanup_makes_lookups_return_default(void **state)
{
    (void)state;
    load_text("KEY\tvalue\r\n", 0);
    config_Cleanup_4C84E2();
    assert_string_equal(find("\\KEY\\def"), "def");
}

static void test_config_long_key_returns_default(void **state)
{
    char key[400];

    (void)state;
    load_text("KEY\tvalue\r\n", 0);
    key[0] = '\\';
    memset(key + 1, 'K', 300);
    strcpy(key + 301, "\\def");
    assert_string_equal(find(key), "def");
}

/* ------------------------------------------------------------------ */
/*  Unusual and damaged files                                          */
/* ------------------------------------------------------------------ */

static void test_config_missing_file_returns_0(void **state)
{
    char path[MAX_PATH + 16];

    (void)state;
    snprintf(path, sizeof(path), "%s.missing", g_path);
    assert_int_equal(config_LoadFile_4C8210(path), 0);
    assert_string_equal(find("\\KEY\\def"), "def");
}

static void test_config_empty_file_has_no_entries(void **state)
{
    (void)state;
    write_file("", 0, 0);
    assert_int_equal(config_LoadFile_4C8210(g_path), 1);
    assert_string_equal(find("\\KEY\\def"), "def");
}

static void test_config_encrypted_file_with_magic_only_has_no_entries(void **state)
{
    (void)state;
    write_file("", 0, 1);
    assert_int_equal(config_LoadFile_4C8210(g_path), 1);
    assert_string_equal(find("\\KEY\\def"), "def");
}

static void test_config_file_shorter_than_magic_is_plain_text(void **state)
{
    (void)state;
    write_file("A\tb", 3, 0);
    assert_int_equal(config_LoadFile_4C8210(g_path), 1);
    assert_string_equal(find("\\A\\def"), "b");
}

static void test_config_last_line_without_line_end_ends_at_file_end(void **state)
{
    (void)state;
    load_text("A\tone\r\nLAST\tend", 0);
    assert_string_equal(find("\\LAST\\def"), "end");
}

static void test_config_octal_escape_at_file_end_stops_there(void **state)
{
    (void)state;
    load_text("A\tone\r\nB\tx\\1", 0);
    assert_string_equal(find("\\B\\def"), "x\x01");
}

int main(void)
{
    const struct CMUnitTest config_tests[] = {
        cmocka_unit_test_teardown(test_config_find_without_file_returns_default, teardown),
        cmocka_unit_test_teardown(test_config_find_passes_other_strings_through, teardown),
        cmocka_unit_test_teardown(test_config_plain_file_values_are_found, teardown),
        cmocka_unit_test_teardown(test_config_encrypted_file_values_are_found, teardown),
        cmocka_unit_test_teardown(test_config_lines_end_at_any_run_of_cr_and_lf, teardown),
        cmocka_unit_test_teardown(test_config_escapes_are_decoded, teardown),
        cmocka_unit_test_teardown(test_config_line_without_tab_has_empty_value, teardown),
        cmocka_unit_test_teardown(test_config_cleanup_makes_lookups_return_default, teardown),
        cmocka_unit_test_teardown(test_config_long_key_returns_default, teardown),
        cmocka_unit_test_teardown(test_config_missing_file_returns_0, teardown),
        cmocka_unit_test_teardown(test_config_empty_file_has_no_entries, teardown),
        cmocka_unit_test_teardown(test_config_encrypted_file_with_magic_only_has_no_entries, teardown),
        cmocka_unit_test_teardown(test_config_file_shorter_than_magic_is_plain_text, teardown),
        cmocka_unit_test_teardown(test_config_last_line_without_line_end_ends_at_file_end, teardown),
        cmocka_unit_test_teardown(test_config_octal_escape_at_file_end_stops_there, teardown),
    };

    return cmocka_run_group_tests(config_tests, group_setup, group_teardown);
}
