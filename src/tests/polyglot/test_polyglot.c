/**
 * @file test_polyglot.c
 * @brief Unit tests of the Polyglot string table: loading plain and "RCNE"-encrypted language tables
 *        (docs/formats/tab.md), the "/KEY/fallback" lookup and its modes, and damaged or unusual files.
 *
 * The module reaches files and memory through the FILE.io and MEMORY.workspace services. The tests set its
 * service pointers to a file service that serves one file from memory and a memory service on malloc that can
 * be told to fail.
 */

/* strcpy is used as in standard C; MSVC would otherwise ask for its _s variant. */
#define _CRT_SECURE_NO_WARNINGS

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "polyglot/polyglot.h"

/* ------------------------------------------------------------------ */
/*  In-memory file service                                             */
/* ------------------------------------------------------------------ */

#define FILE_NAME "language.tab"
#define FILE_MAX 1024

static unsigned char g_file[FILE_MAX];
static int g_file_size;
static int g_file_exists;
static int g_position;
static int g_open_files;

static void *__cdecl file_open(const char *path, const char *mode)
{
    (void)mode;
    if (!g_file_exists || strcmp(path, FILE_NAME) != 0)
    {
        return NULL;
    }
    g_position = 0;
    ++g_open_files;
    return &g_position;
}

static int __cdecl file_close(void *handle)
{
    (void)handle;
    --g_open_files;
    return 0;
}

static int __cdecl file_read(void *handle, void *buffer, int size)
{
    int count = g_file_size - g_position;

    (void)handle;
    if (count > size)
    {
        count = size;
    }
    if (count < 0)
    {
        count = 0;
    }
    memcpy(buffer, g_file + g_position, (size_t)count);
    g_position += count;
    return count;
}

static int __cdecl file_write(void *handle, void *data, unsigned int size)
{
    (void)handle;
    (void)data;
    (void)size;
    return -1;
}

static int __cdecl file_tell(void *handle)
{
    (void)handle;
    return g_position;
}

static int __cdecl file_seek(void *handle, int offset, int origin)
{
    (void)handle;
    g_position = origin == 2 ? g_file_size + offset : offset;
    return 0;
}

static int __cdecl file_get_size(void *handle)
{
    (void)handle;
    return g_file_size;
}

static struct insane_filio_vtable g_file_service = {
    file_open, file_close, file_read, file_write, file_tell, file_seek, file_get_size,
};

/* ------------------------------------------------------------------ */
/*  Memory service                                                     */
/* ------------------------------------------------------------------ */

static int g_blocks;
static int g_fail_alloc; /* 0: none fails; n: the n-th allocation from now fails */

static void *__cdecl mem_alloc(int size, const char *file, int line)
{
    (void)file;
    (void)line;
    if (g_fail_alloc > 0 && --g_fail_alloc == 0)
    {
        return NULL;
    }
    ++g_blocks;
    return malloc((size_t)size);
}

static void __cdecl mem_free(void *userPtr, const char *file, int line)
{
    (void)file;
    (void)line;
    --g_blocks;
    free(userPtr);
}

static void *__cdecl mem_realloc(void *userPtr, int size, const char *file, int line)
{
    (void)file;
    (void)line;
    return realloc(userPtr, (size_t)size);
}

static struct memory_buffers_vtable g_memory_service = {mem_alloc, mem_free, mem_realloc};

/* ------------------------------------------------------------------ */
/*  Helpers                                                            */
/* ------------------------------------------------------------------ */

/* Sets the file to @p size bytes of @p text; with @p encrypted, the "RCNE" signature and the bytes XOR 0xDD. */
static void set_file(const char *text, int size, int encrypted)
{
    int i;

    g_file_exists = 1;
    if (encrypted)
    {
        memcpy(g_file, "RCNE", 4);
        for (i = 0; i < size; ++i)
        {
            g_file[4 + i] = (unsigned char)(text[i] ^ 0xDD);
        }
        g_file_size = size + 4;
    }
    else
    {
        memcpy(g_file, text, (size_t)size);
        g_file_size = size;
    }
}

static struct polyglot_handle *load_text(const char *text, int encrypted)
{
    struct polyglot_handle *handle = NULL;

    set_file(text, (int)strlen(text), encrypted);
    assert_int_equal(polyglot_Load_550E4D(&handle, FILE_NAME), 0);
    assert_non_null(handle);
    return handle;
}

static int setup(void **state)
{
    (void)state;
    polyglot_MemoryService_6CF62C = &g_memory_service;
    polyglot_FileService_6CF630 = &g_file_service;
    polyglot_DefaultHandle_6CF634 = NULL;
    g_file_exists = 0;
    g_file_size = 0;
    g_open_files = 0;
    g_blocks = 0;
    g_fail_alloc = 0;
    return 0;
}

/* Frees the handle in @p state and checks that every file was closed and every block freed. */
static int teardown(void **state)
{
    struct polyglot_handle *handle = *state;

    polyglot_Free_55113D(&handle);
    assert_null(handle);
    assert_int_equal(g_open_files, 0);
    assert_int_equal(g_blocks, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Lookup                                                             */
/* ------------------------------------------------------------------ */

static void test_polyglot_plain_table_values_are_found(void **state)
{
    struct polyglot_handle *handle = load_text("Key1\tValue one\r\nkey2\tSecond\r\n", 0);

    *state = handle;
    assert_int_equal(handle->stringCount, 2);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/KEY1/def"), "Value one");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/Key2/def"), "Second");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/KEY3/def"), "def");
}

static void test_polyglot_encrypted_table_values_are_found(void **state)
{
    struct polyglot_handle *handle = load_text("Key1\tValue one\r\nkey2\tSecond\r\n", 1);

    *state = handle;
    assert_string_equal(polyglot_GetString_5511FD(handle, "/KEY1/def"), "Value one");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/KEY2/def"), "Second");
}

static void test_polyglot_default_handle_is_used_for_null(void **state)
{
    *state = NULL;
    set_file("Key\tvalue\r\n", 11, 0);
    assert_int_equal(polyglot_Load_550E4D(NULL, FILE_NAME), 0);
    assert_string_equal(polyglot_GetString_5511FD(NULL, "/KEY/def"), "value");
    polyglot_Free_55113D(NULL);
    assert_null(polyglot_DefaultHandle_6CF634);
}

static void test_polyglot_vertical_tab_in_value_becomes_line_feed(void **state)
{
    struct polyglot_handle *handle = load_text("K\tone\vtwo\vthree\r\n", 0);

    *state = handle;
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "one\ntwo\nthree");
}

static void test_polyglot_empty_value_returns_key_path(void **state)
{
    struct polyglot_handle *handle = load_text("K\t\r\nL\tl\r\n", 0);

    *state = handle;
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "/K/def");
}

static void test_polyglot_other_strings_pass_through(void **state)
{
    struct polyglot_handle *handle = load_text("K\tv\r\n", 0);

    *state = handle;
    assert_null(polyglot_GetString_5511FD(handle, NULL));
    assert_string_equal(polyglot_GetString_5511FD(handle, ""), "");
    assert_string_equal(polyglot_GetString_5511FD(handle, "PLAIN"), "PLAIN");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/X"), "/X");
}

static void test_polyglot_modes_return_key_path_or_fallback(void **state)
{
    struct polyglot_handle *handle = load_text("K\tv\r\n", 0);

    *state = handle;
    assert_int_equal(polyglot_SetMode_551354(handle, 1, 1), 0);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "/K/def");
    assert_int_equal(polyglot_SetMode_551354(handle, 1, 2), 0);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "def");
    assert_int_equal(polyglot_SetMode_551354(handle, 2, 0), -1);
    assert_int_equal(polyglot_SetMode_551354(handle, 1, 0), 0);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "v");
}

static void test_polyglot_without_table_returns_fallback(void **state)
{
    *state = NULL;
    assert_string_equal(polyglot_GetString_5511FD(NULL, "/K/def"), "def");
    assert_int_equal(polyglot_SetMode_551354(NULL, 1, 1), -1);
}

static void test_polyglot_long_key_returns_fallback(void **state)
{
    char key[300];
    struct polyglot_handle *handle = load_text("K\tv\r\n", 0);

    *state = handle;
    key[0] = '/';
    memset(key + 1, 'K', 200);
    strcpy(key + 201, "/def");
    assert_string_equal(polyglot_GetString_5511FD(handle, key), "def");
}

/* ------------------------------------------------------------------ */
/*  Unusual and damaged files                                          */
/* ------------------------------------------------------------------ */

static void test_polyglot_missing_file_gives_empty_table(void **state)
{
    struct polyglot_handle *handle = NULL;

    assert_int_equal(polyglot_Load_550E4D(&handle, FILE_NAME), 1);
    *state = handle;
    assert_non_null(handle);
    assert_null(handle->rawData);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "def");
}

static void test_polyglot_empty_file_has_no_entries(void **state)
{
    struct polyglot_handle *handle = load_text("", 0);

    *state = handle;
    assert_int_equal(handle->stringCount, 0);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "def");
}

static void test_polyglot_encrypted_file_with_magic_only_has_no_entries(void **state)
{
    struct polyglot_handle *handle = load_text("", 1);

    *state = handle;
    assert_int_equal(handle->stringCount, 0);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "def");
}

static void test_polyglot_file_shorter_than_magic_is_plain_text(void **state)
{
    struct polyglot_handle *handle = load_text("A\tb", 0);

    *state = handle;
    assert_string_equal(polyglot_GetString_5511FD(handle, "/A/def"), "b");
}

static void test_polyglot_last_line_without_cr_lf_ends_at_file_end(void **state)
{
    struct polyglot_handle *handle = load_text("A\tone\r\nLAST\tend", 0);

    *state = handle;
    assert_int_equal(handle->stringCount, 2);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/A/def"), "one");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/LAST/def"), "end");
}

static void test_polyglot_line_without_tab_has_empty_value(void **state)
{
    struct polyglot_handle *handle = load_text("NOTAB\r\nB\tb\r\nLASTNOTAB", 0);

    *state = handle;
    assert_int_equal(handle->stringCount, 3);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/NOTAB/def"), "/NOTAB/def");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/B/def"), "b");
    assert_string_equal(polyglot_GetString_5511FD(handle, "/LASTNOTAB/def"), "/LASTNOTAB/def");
}

static void test_polyglot_failed_buffer_allocation_gives_empty_table(void **state)
{
    struct polyglot_handle *handle = NULL;

    set_file("K\tv\r\n", 5, 0);
    g_fail_alloc = 2;
    assert_int_equal(polyglot_Load_550E4D(&handle, FILE_NAME), 1);
    *state = handle;
    assert_null(handle->rawData);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "def");
}

static void test_polyglot_failed_key_table_allocation_gives_empty_table(void **state)
{
    struct polyglot_handle *handle = NULL;

    set_file("K\tv\r\n", 5, 0);
    g_fail_alloc = 3;
    assert_int_equal(polyglot_Load_550E4D(&handle, FILE_NAME), 1);
    *state = handle;
    assert_null(handle->rawData);
    assert_null(handle->strings);
    assert_string_equal(polyglot_GetString_5511FD(handle, "/K/def"), "def");
}

static void test_polyglot_failed_handle_allocation_gives_no_handle(void **state)
{
    struct polyglot_handle *handle = (struct polyglot_handle *)&handle;

    set_file("K\tv\r\n", 5, 0);
    g_fail_alloc = 1;
    assert_int_equal(polyglot_Load_550E4D(&handle, FILE_NAME), 1);
    assert_null(handle);
    *state = NULL;
}

int main(void)
{
    const struct CMUnitTest polyglot_tests[] = {
        cmocka_unit_test_setup_teardown(test_polyglot_plain_table_values_are_found, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_encrypted_table_values_are_found, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_default_handle_is_used_for_null, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_vertical_tab_in_value_becomes_line_feed, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_empty_value_returns_key_path, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_other_strings_pass_through, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_modes_return_key_path_or_fallback, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_without_table_returns_fallback, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_long_key_returns_fallback, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_missing_file_gives_empty_table, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_empty_file_has_no_entries, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_encrypted_file_with_magic_only_has_no_entries, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_file_shorter_than_magic_is_plain_text, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_last_line_without_cr_lf_ends_at_file_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_line_without_tab_has_empty_value, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_failed_buffer_allocation_gives_empty_table, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_failed_key_table_allocation_gives_empty_table, setup, teardown),
        cmocka_unit_test_setup_teardown(test_polyglot_failed_handle_allocation_gives_no_handle, setup, teardown),
    };

    return cmocka_run_group_tests(polyglot_tests, NULL, NULL);
}
