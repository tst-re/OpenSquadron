/**
 * @file test_stdfile.c
 * @brief Unit tests of the FILE service: the functions stdfile adds to those of a FILIO layer, and its start.
 *
 * stdfile lies on a layer of the test, which passes the calls to the layer in memory (filio_test_layers.h) and can
 * fail. The functions stdfile only passes on are checked by test_filio_contract.
 */

#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <cmocka.h>

#include "filio_test_layers.h"
#include "insane/stdfile.h"

#define TEXT_CAPACITY 6000

static struct stdfile_file_vtable *const g_file = &stdfile_FileVtable_634178;

/* ------------------------------------------------------------------ */
/*  Layer below stdfile                                                */
/* ------------------------------------------------------------------ */

static bool g_goes_past_end;       /* the layer keeps positions past the end, as stdio does */
static int g_position;             /* the position then */
static int g_failing_reads;        /* so many reads give -1 */
static bool g_write_fails;         /* a write gives -1 */
static int g_calls_to_failed_tell; /* the call of Tell that fails, counted from 1; 0: none */
static int g_calls_to_failed_seek; /* the same for Seek */

/* Counts down to the call that fails. */
static bool is_failing_call(int *calls)
{
    return *calls > 0 && --*calls == 0;
}

static void *__cdecl lower_Open(const char *path, const char *mode)
{
    return test_filio_Memory.Open(path, mode);
}

static int __cdecl lower_Close(void *handle)
{
    return test_filio_Memory.Close(handle);
}

static int __cdecl lower_Read(void *handle, void *buffer, int size)
{
    if (g_failing_reads > 0)
    {
        --g_failing_reads;

        return -1;
    }

    return test_filio_Memory.Read(handle, buffer, size);
}

static int __cdecl lower_Write(void *handle, void *data, unsigned int size)
{
    return g_write_fails ? -1 : test_filio_Memory.Write(handle, data, size);
}

static int __cdecl lower_Tell(void *handle)
{
    if (is_failing_call(&g_calls_to_failed_tell))
    {
        return -1;
    }

    return g_goes_past_end ? g_position : test_filio_Memory.Tell(handle);
}

static int __cdecl lower_Seek(void *handle, int offset, int origin)
{
    int result;

    if (is_failing_call(&g_calls_to_failed_seek))
    {
        return -1;
    }

    result = test_filio_Memory.Seek(handle, offset, origin);
    g_position = origin == SEEK_SET ? offset : test_filio_Memory.Tell(handle);

    return result;
}

static int __cdecl lower_Flush(void *handle)
{
    return test_filio_Memory.Flush(handle);
}

static struct insane_filio_vtable g_lower = {
    lower_Open, lower_Close, lower_Read, lower_Write, lower_Tell, lower_Seek, lower_Flush,
};

/* ------------------------------------------------------------------ */
/*  Files and checks                                                   */
/* ------------------------------------------------------------------ */

/* Opens a file for reading that holds @p size bytes of @p data. */
static void *open_data(const void *data, int size)
{
    void *handle;

    test_filio_AddFile("FILE", data, size);
    handle = g_file->Open_51D360("FILE", "rb");
    assert_non_null(handle);

    return handle;
}

static void *open_text(const char *text)
{
    return open_data(text, (int)strlen(text));
}

static void *open_new_file(void)
{
    void *handle = g_file->Open_51D360("NEW", "wb");

    assert_non_null(handle);

    return handle;
}

/* Closes the file of open_new_file and checks what was written to it. */
static void expect_written(void *handle, const void *data, int size)
{
    struct test_filio_file *file;

    g_file->Close_51D378(handle);
    file = test_filio_FindFile("NEW");
    assert_non_null(file);
    assert_int_equal(file->size, size);
    assert_memory_equal(file->data, data, (size_t)size);
}

static void expect_line(void *handle, char *buffer, int capacity, const char *text)
{
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, capacity), (int)(intptr_t)buffer);
    assert_string_equal(buffer, text);
}

static int setup(void **state)
{
    (void)state;
    test_filio_Reset();
    g_goes_past_end = false;
    g_position = 0;
    g_failing_reads = 0;
    g_write_fails = false;
    g_calls_to_failed_tell = 0;
    g_calls_to_failed_seek = 0;
    test_filio_StartStdfile(&g_lower);

    return 0;
}

static int teardown(void **state)
{
    (void)state;
    test_filio_StopLayers();
    assert_int_equal(test_filio_OpenHandles, 0);
    assert_int_equal(test_filio_Services, 0);
    test_filio_Reset();

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Start and stop                                                     */
/* ------------------------------------------------------------------ */

static void *g_registered_module;
static void *g_registered_file;
static const void *g_looked_up_config;
static int g_messages;

static void **registered_service(const char *name)
{
    if (strcmp(name, "LECMODULE=insane_stdfile") == 0)
    {
        return &g_registered_module;
    }

    assert_string_equal(name, "FILE=insane_stdfile");

    return &g_registered_file;
}

static int __cdecl share_Register(char *name, void *service)
{
    *registered_service(name) = service;

    return 0;
}

static int __cdecl share_Unregister(const char *name)
{
    assert_non_null(*registered_service(name));
    *registered_service(name) = NULL;

    return 0;
}

static void *__cdecl share_GetNoService(const char *name, const void *config)
{
    assert_string_equal(name, "FILIO.chainto");
    g_looked_up_config = config;

    return NULL;
}

static int share_Printf(const char *format, ...)
{
    (void)format;
    ++g_messages;

    return 0;
}

static struct lec_share g_share = {
    share_Register, share_Unregister, share_GetNoService, NULL, NULL, NULL, NULL, NULL, share_Printf,
};

static void test_stdfile_init_registers_and_shutdown_unregisters_both_services(void **state)
{
    static char config[] = "FILIO=next";

    (void)state;
    assert_int_equal(stdfile_InitStdfileModule_51D2A0(&g_share, config), 0);
    assert_ptr_equal(g_registered_module, &stdfile_ModuleVtable_634168);
    assert_ptr_equal(g_registered_file, &stdfile_FileVtable_634178);

    stdfile_Shutdown_51D2E1();
    assert_null(g_registered_module);
    assert_null(g_registered_file);
}

static void test_stdfile_startup_without_a_next_layer_fails(void **state)
{
    static char config[] = "FILIO=next";

    (void)state;
    g_messages = 0;
    assert_int_equal(stdfile_InitStdfileModule_51D2A0(&g_share, config), 0);
    assert_int_equal(stdfile_Startup_51D307(), -1);
    assert_ptr_equal(g_looked_up_config, config);
    assert_int_equal(g_messages, 1);
    stdfile_Shutdown_51D2E1();
}

/* ------------------------------------------------------------------ */
/*  Size and end                                                       */
/* ------------------------------------------------------------------ */

static void test_stdfile_size_leaves_the_position(void **state)
{
    static const int positions[] = {0, 4, 10};
    void *handle = open_text("0123456789");
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(positions) / sizeof(positions[0]); ++i)
    {
        g_file->Seek_51D3DA(handle, positions[i], SEEK_SET);
        assert_int_equal(g_file->GetSizeViaTell_51D40B(handle), 10);
        assert_int_equal(g_file->Tell_51D3C5(handle), positions[i]);
    }

    g_file->Close_51D378(handle);
}

static void test_stdfile_size_of_an_empty_file_is_zero(void **state)
{
    void *handle = open_text("");

    (void)state;
    assert_int_equal(g_file->GetSizeViaTell_51D40B(handle), 0);
    assert_int_equal(g_file->Eof_51D4E2(handle), 1);
    g_file->Close_51D378(handle);
}

static void test_stdfile_eof_is_set_after_the_last_byte(void **state)
{
    void *handle = open_text("ab");

    (void)state;
    assert_int_equal(g_file->Eof_51D4E2(handle), 0);
    assert_int_equal(g_file->GetChar_51D56D(handle), 'a');
    assert_int_equal(g_file->Eof_51D4E2(handle), 0);
    assert_int_equal(g_file->GetChar_51D56D(handle), 'b');
    assert_int_equal(g_file->Eof_51D4E2(handle), 1);
    assert_int_equal(g_file->Tell_51D3C5(handle), 2);
    g_file->Close_51D378(handle);
}

static void test_stdfile_eof_is_set_past_the_end(void **state)
{
    void *handle = open_text("ab");

    (void)state;
    g_goes_past_end = true;
    g_file->Seek_51D3DA(handle, 5, SEEK_SET);
    assert_int_equal(g_file->Tell_51D3C5(handle), 5);
    assert_int_equal(g_file->Eof_51D4E2(handle), 1);
    assert_int_equal(g_file->Tell_51D3C5(handle), 5);
    g_file->Close_51D378(handle);
}

static void test_stdfile_size_is_zero_when_a_tell_fails(void **state)
{
    void *handle = open_text("0123456789");
    int call;

    (void)state;

    /* The position before, and the position at the end. */
    for (call = 1; call <= 2; ++call)
    {
        g_file->Seek_51D3DA(handle, 4, SEEK_SET);
        g_calls_to_failed_tell = call;
        assert_int_equal(g_file->GetSizeViaTell_51D40B(handle), 0);
        assert_int_equal(g_calls_to_failed_tell, 0);
        assert_int_equal(g_file->Tell_51D3C5(handle), 4);
    }

    g_file->Close_51D378(handle);
}

static void test_stdfile_size_is_zero_when_a_seek_fails(void **state)
{
    void *handle = open_text("0123456789");
    int call;

    (void)state;

    /* The seek to the end, and the one back. */
    for (call = 1; call <= 2; ++call)
    {
        g_file->Seek_51D3DA(handle, 4, SEEK_SET);
        g_calls_to_failed_seek = call;
        assert_int_equal(g_file->GetSizeViaTell_51D40B(handle), 0);
        assert_int_equal(g_calls_to_failed_seek, 0);
    }

    g_file->Close_51D378(handle);
}

static void test_stdfile_eof_is_set_when_the_position_is_unknown(void **state)
{
    void *handle = open_text("ab");

    (void)state;
    g_calls_to_failed_tell = 1;
    assert_int_equal(g_file->Eof_51D4E2(handle), 1);
    assert_int_equal(g_file->Eof_51D4E2(handle), 0);
    g_file->Close_51D378(handle);
}

/* ------------------------------------------------------------------ */
/*  Characters                                                         */
/* ------------------------------------------------------------------ */

static void test_stdfile_get_char_gives_every_byte_and_the_end(void **state)
{
    static const unsigned char data[] = {0, 255, 'a'};
    void *handle = open_data(data, sizeof(data));

    (void)state;
    assert_int_equal(g_file->GetChar_51D56D(handle), 0);
    assert_int_equal(g_file->GetChar_51D56D(handle), 255);
    assert_int_equal(g_file->GetChar_51D56D(handle), 'a');
    assert_int_equal(g_file->GetChar_51D56D(handle), -1);
    assert_int_equal(g_file->GetChar_51D56D(handle), -1);
    g_file->Close_51D378(handle);
}

static void test_stdfile_put_char_writes_every_byte(void **state)
{
    static const unsigned char data[] = {0, 255, 'a'};
    void *handle = open_new_file();

    (void)state;
    assert_int_equal(g_file->PutChar_51D5AD(handle, 0), 0);
    assert_int_equal(g_file->PutChar_51D5AD(handle, 255), 255);
    assert_int_equal(g_file->PutChar_51D5AD(handle, 'a'), 'a');
    expect_written(handle, data, sizeof(data));
}

static void test_stdfile_put_char_to_a_file_open_for_reading_fails(void **state)
{
    void *handle = open_text("ab");

    (void)state;
    assert_int_equal(g_file->PutChar_51D5AD(handle, 'c'), -1);
    g_file->Close_51D378(handle);
}

static void test_stdfile_get_char_takes_a_negative_result_as_the_end(void **state)
{
    void *handle = open_text("ab");

    (void)state;
    g_failing_reads = 1;
    assert_int_equal(g_file->GetChar_51D56D(handle), -1);
    assert_int_equal(g_file->GetChar_51D56D(handle), 'a');
    g_file->Close_51D378(handle);
}

static void test_stdfile_put_char_takes_a_negative_result_as_a_failure(void **state)
{
    void *handle = open_new_file();

    (void)state;
    g_write_fails = true;
    assert_int_equal(g_file->PutChar_51D5AD(handle, 'a'), -1);
    expect_written(handle, "", 0);
}

/* ------------------------------------------------------------------ */
/*  Formatted text                                                     */
/* ------------------------------------------------------------------ */

/* Prints a text of @p length characters after a short one, and checks the file. */
static void expect_printed(int length)
{
    static char text[TEXT_CAPACITY];
    void *handle = open_new_file();
    int i;

    assert_true(length < TEXT_CAPACITY - 1);
    text[0] = '>';

    for (i = 0; i < length; ++i)
    {
        text[1 + i] = (char)('a' + i % 26);
    }

    text[1 + length] = 0;
    assert_int_equal(g_file->Printf_51D50C(handle, ">"), 1);
    assert_int_equal(g_file->Printf_51D50C(handle, "%s", text + 1), length);
    expect_written(handle, text, 1 + length);
}

static void test_stdfile_printf_formats_its_arguments(void **state)
{
    static const char text[] = "\t12 abc ff\r\n";
    void *handle = open_new_file();

    (void)state;
    assert_int_equal(g_file->Printf_51D50C(handle, "%s%d %s %lx\r\n", "\t", 12, "abc", 255L), (int)strlen(text));
    expect_written(handle, text, (int)strlen(text));
}

static void test_stdfile_printf_writes_no_empty_text(void **state)
{
    (void)state;
    expect_printed(0);
}

static void test_stdfile_printf_writes_499_characters(void **state)
{
    (void)state;
    expect_printed(499);
}

static void test_stdfile_printf_writes_500_characters(void **state)
{
    (void)state;
    expect_printed(500);
}

static void test_stdfile_printf_writes_501_characters(void **state)
{
    (void)state;
    expect_printed(501);
}

static void test_stdfile_printf_writes_a_long_text(void **state)
{
    (void)state;
    expect_printed(5000);
}

/* No block of this size fits the 2 GB of the process. */
static void test_stdfile_printf_without_memory_writes_nothing(void **state)
{
#ifdef __SANITIZE_ADDRESS__
    (void)state;
    skip(); /* AddressSanitizer ends the program when an allocation is too large. */
#else
    void *handle = open_new_file();

    (void)state;
    assert_int_equal(g_file->Printf_51D50C(handle, "%*d", 2000000000, 1), 0);
    expect_written(handle, "", 0);
#endif
}

static void test_stdfile_printf_that_cannot_be_formatted_writes_nothing(void **state)
{
    void *handle = open_new_file();

    (void)state;
    assert_int_equal(g_file->Printf_51D50C(handle, "text %ls", L"\x4E00"), 0); /* not in the C locale */
    expect_written(handle, "", 0);
}

static void test_stdfile_printf_ends_at_a_zero_byte(void **state)
{
    void *handle = open_new_file();

    (void)state;
    assert_int_equal(g_file->Printf_51D50C(handle, "ab%ccd", 0), 2);
    expect_written(handle, "ab", 2);
}

static void test_stdfile_printf_to_a_file_open_for_reading_writes_nothing(void **state)
{
    void *handle = open_text("ab");

    (void)state;
    assert_int_equal(g_file->Printf_51D50C(handle, "text"), 0);
    g_file->Close_51D378(handle);
}

/* ------------------------------------------------------------------ */
/*  Lines                                                              */
/* ------------------------------------------------------------------ */

static void test_stdfile_read_line_keeps_the_line_feed(void **state)
{
    char buffer[16];
    void *handle = open_text("abc\r\n\ndef");

    (void)state;
    expect_line(handle, buffer, 16, "abc\r\n");
    expect_line(handle, buffer, 16, "\n");
    expect_line(handle, buffer, 16, "def");
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, 16), 0);
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_cuts_a_long_line_and_drops_the_rest(void **state)
{
    char buffer[9];
    void *handle = open_text("0123456789ABCDEF\nnext\n");

    (void)state;
    memset(buffer, 'x', sizeof(buffer));
    expect_line(handle, buffer, 8, "0123456");
    assert_int_equal(buffer[8], 'x');
    expect_line(handle, buffer, 8, "next\n");
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_drops_a_line_feed_in_the_last_position(void **state)
{
    char buffer[4];
    void *handle = open_text("abc\nd");

    (void)state;
    expect_line(handle, buffer, 4, "abc");
    expect_line(handle, buffer, 4, "d");
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_cuts_a_long_last_line(void **state)
{
    char buffer[4];
    void *handle = open_text("abcdefgh");

    (void)state;
    expect_line(handle, buffer, 4, "abc");
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, 4), 0);
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_of_size_one_reads_empty_lines(void **state)
{
    char buffer[1] = {'x'};
    void *handle = open_text("ab\nc");

    (void)state;
    expect_line(handle, buffer, 1, "");
    expect_line(handle, buffer, 1, "");
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, 1), 0);
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_of_size_zero_does_nothing(void **state)
{
    char buffer[1] = {'x'};
    void *handle = open_text("ab\n");

    (void)state;
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, 0), (int)(intptr_t)buffer);
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, -1), (int)(intptr_t)buffer);
    assert_int_equal(buffer[0], 'x');
    assert_int_equal(g_file->Tell_51D3C5(handle), 0);
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_keeps_a_zero_byte(void **state)
{
    char buffer[8];
    void *handle = open_data("a\0b\nc", 5);

    (void)state;
    assert_int_not_equal(g_file->ReadLine_51D467(handle, buffer, 8), 0);
    assert_memory_equal(buffer, "a\0b\n", 5);
    expect_line(handle, buffer, 8, "c");
    g_file->Close_51D378(handle);
}

static void test_stdfile_read_line_of_an_empty_file_leaves_the_buffer(void **state)
{
    char buffer[8] = "keep";
    void *handle = open_text("");

    (void)state;
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, 8), 0);
    assert_string_equal(buffer, "keep");
    g_file->Close_51D378(handle);
}

/* The reads fail a limited number of times, so that a function that does not stop still ends. */
static void test_stdfile_read_line_ends_at_a_read_that_fails(void **state)
{
    char buffer[8] = "keep";
    void *handle = open_text("ab\n");

    (void)state;
    g_failing_reads = 100;
    assert_int_equal(g_file->ReadLine_51D467(handle, buffer, 8), 0);
    assert_int_equal(g_failing_reads, 99);
    assert_string_equal(buffer, "keep");
    g_file->Close_51D378(handle);
}

#define FILE_TEST(function) cmocka_unit_test_setup_teardown(function, setup, teardown)

int main(void)
{
    const struct CMUnitTest stdfile_tests[] = {
        cmocka_unit_test(test_stdfile_init_registers_and_shutdown_unregisters_both_services),
        cmocka_unit_test(test_stdfile_startup_without_a_next_layer_fails),
        FILE_TEST(test_stdfile_size_leaves_the_position),
        FILE_TEST(test_stdfile_size_of_an_empty_file_is_zero),
        FILE_TEST(test_stdfile_eof_is_set_after_the_last_byte),
        FILE_TEST(test_stdfile_eof_is_set_past_the_end),
        FILE_TEST(test_stdfile_size_is_zero_when_a_tell_fails),
        FILE_TEST(test_stdfile_size_is_zero_when_a_seek_fails),
        FILE_TEST(test_stdfile_eof_is_set_when_the_position_is_unknown),
        FILE_TEST(test_stdfile_get_char_gives_every_byte_and_the_end),
        FILE_TEST(test_stdfile_put_char_writes_every_byte),
        FILE_TEST(test_stdfile_put_char_to_a_file_open_for_reading_fails),
        FILE_TEST(test_stdfile_get_char_takes_a_negative_result_as_the_end),
        FILE_TEST(test_stdfile_put_char_takes_a_negative_result_as_a_failure),
        FILE_TEST(test_stdfile_printf_formats_its_arguments),
        FILE_TEST(test_stdfile_printf_writes_no_empty_text),
        FILE_TEST(test_stdfile_printf_writes_499_characters),
        FILE_TEST(test_stdfile_printf_writes_500_characters),
        FILE_TEST(test_stdfile_printf_writes_501_characters),
        FILE_TEST(test_stdfile_printf_writes_a_long_text),
        FILE_TEST(test_stdfile_printf_without_memory_writes_nothing),
        FILE_TEST(test_stdfile_printf_that_cannot_be_formatted_writes_nothing),
        FILE_TEST(test_stdfile_printf_ends_at_a_zero_byte),
        FILE_TEST(test_stdfile_printf_to_a_file_open_for_reading_writes_nothing),
        FILE_TEST(test_stdfile_read_line_keeps_the_line_feed),
        FILE_TEST(test_stdfile_read_line_cuts_a_long_line_and_drops_the_rest),
        FILE_TEST(test_stdfile_read_line_drops_a_line_feed_in_the_last_position),
        FILE_TEST(test_stdfile_read_line_cuts_a_long_last_line),
        FILE_TEST(test_stdfile_read_line_of_size_one_reads_empty_lines),
        FILE_TEST(test_stdfile_read_line_of_size_zero_does_nothing),
        FILE_TEST(test_stdfile_read_line_keeps_a_zero_byte),
        FILE_TEST(test_stdfile_read_line_of_an_empty_file_leaves_the_buffer),
        FILE_TEST(test_stdfile_read_line_ends_at_a_read_that_fails),
    };

    return cmocka_run_group_tests(stdfile_tests, NULL, NULL);
}
