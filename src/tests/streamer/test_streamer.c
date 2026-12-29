/**
 * @file test_streamer.c
 * @brief Unit tests of the streamer on synthetic files.
 *
 * The streamer reads from a layer of the test, which passes the calls to the layer in memory (filio_test_layers.h) and
 * can fail. Apart from errorCallback the tests do not touch the fields of a stream. A test of a stream that
 * could wait without end gives up * after TEST_MAX_FILLS calls of FillBuffer.
 */

#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cmocka.h>

#include "filio_test_files.h"
#include "filio_test_layers.h"
#include "insane/streamer.h"
#include "insane/zfilio.h"

#define TEST_RING 16384
#define TEST_PART 4096
#define TEST_MAX_FILLS 1000

static struct streamer_vtable *const g_streamer = &streamer_StreamVtable_634260;

/* ------------------------------------------------------------------ */
/*  Layer below the streamer                                           */
/* ------------------------------------------------------------------ */

static int g_reads;        /* calls of Read */
static int g_null_calls;   /* calls of Seek without a file */
static int g_failing_open; /* the call of Open that fails, counted down; 0: none */
static int g_failing_seek; /* the same for Seek */
static int g_damaged_from; /* a read gives no byte from this position on */
static bool g_reads_fail;  /* a read that meets the damage gives -1 */
static int g_claimed_size; /* the size the layer tells; -1: the real one */
static bool g_tell_fails;  /* Tell gives -1 */
static bool g_is_at_end;   /* the last seek went to the end */

static bool is_failing_call(int *calls)
{
    return *calls > 0 && --*calls == 0;
}

static void *__cdecl lower_Open(const char *path, const char *mode)
{
    assert_string_equal(mode, "rb");

    return is_failing_call(&g_failing_open) ? NULL : test_filio_Memory.Open(path, mode);
}

static int __cdecl lower_Close(void *handle)
{
    return test_filio_Memory.Close(handle);
}

static int __cdecl lower_Read(void *handle, void *buffer, int size)
{
    int left = g_damaged_from - test_filio_Memory.Tell(handle);

    ++g_reads;
    assert_true(size > 0);

    if (size > left)
    {
        if (g_reads_fail)
        {
            return -1;
        }

        size = left > 0 ? left : 0;
    }

    return test_filio_Memory.Read(handle, buffer, size);
}

static int __cdecl lower_Write(void *handle, void *data, unsigned int size)
{
    (void)handle;
    (void)data;
    assert_true(size == 0); /* the streamer never writes */

    return 0;
}

static int __cdecl lower_Tell(void *handle)
{
    if (g_tell_fails)
    {
        return -1;
    }

    return g_is_at_end && g_claimed_size >= 0 ? g_claimed_size : test_filio_Memory.Tell(handle);
}

static int __cdecl lower_Seek(void *handle, int offset, int origin)
{
    if (handle == NULL)
    {
        ++g_null_calls;

        return -1;
    }

    if (is_failing_call(&g_failing_seek))
    {
        return -1;
    }

    g_is_at_end = origin == SEEK_END;

    return test_filio_Memory.Seek(handle, offset, origin);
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

static struct streamer_handle *g_stream; /* closed by teardown */
static uint8_t *g_data;                  /* content of the file of make_file, freed by teardown */

/* The bytes repeat only after 251 * 256, so bytes of another place in the ring are noticed. */
static uint8_t get_byte(int position)
{
    return (uint8_t)(position % 251 + position / 251);
}

/* Adds the file "FILM" with @p size bytes. */
static void make_file(int size)
{
    int i;

    free(g_data);
    g_data = (uint8_t *)malloc((size_t)size + 1);
    assert_non_null(g_data);

    for (i = 0; i < size; ++i)
    {
        g_data[i] = get_byte(i);
    }

    test_filio_AddFile("FILM", g_data, size);
}

/* Opens a stream without a source. */
static void open_stream(int ring_size, int part_size)
{
    assert_int_equal(g_streamer->Open_51D6FD(&g_stream, ring_size, part_size), 0);
    assert_non_null(g_stream);
    g_streamer->Reset_51D8AF(g_stream);
}

/* Opens a stream of the usual size on "FILM", from @p start on. */
static void open_film(int start)
{
    open_stream(TEST_RING, TEST_PART);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", start), 0);
}

static int fill_and_get(int size)
{
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);

    return g_streamer->GetChunk_51DD4F(g_stream, size);
}

static bool is_part(int result)
{
    return result != 0 && result != -1 && result != -2;
}

static void expect_part(int result, const uint8_t *expected, int size)
{
    assert_true(is_part(result));
    assert_memory_equal((const void *)(intptr_t)result, expected, (size_t)size);
}

/* Asks for a part until it comes or the stream gives a code but -1; -1 when that does not happen. */
static int wait_for_part(int size)
{
    int result = -1;
    int fills;

    for (fills = 0; fills < TEST_MAX_FILLS && result == -1; ++fills)
    {
        result = fill_and_get(size);
    }

    return result;
}

/* Takes parts of the given sizes in turn until @p size bytes of @p expected have come, and compares them. */
static void expect_parts(const uint8_t *expected, int size, const int *sizes, int count)
{
    int position = 0;
    int i;

    for (i = 0; position < size; ++i)
    {
        int part = sizes[i % count] < size - position ? sizes[i % count] : size - position;

        expect_part(wait_for_part(part), expected + position, part);
        position += part;
    }
}

/* Begins the new source and compares all of its bytes, from @p start to @p size, in small parts. */
static void expect_film(const uint8_t *data, int start, int size)
{
    static const int sizes[] = {8, 1000, 6, 2222};

    assert_int_equal(wait_for_part(8), 0);
    expect_parts(data + start, size - start, sizes, 4);
}

/* Begins the new source and compares single bytes from @p start on until one never comes; gives its position. */
static int read_until_end(const uint8_t *data, int start, int size)
{
    int position = start;
    int part;

    assert_int_equal(wait_for_part(8), 0);

    while (is_part(part = wait_for_part(1)))
    {
        assert_true(position < size);
        assert_int_equal(*(const uint8_t *)(intptr_t)part, data[position]);
        ++position;
    }

    assert_int_equal(part, -2);

    return position;
}

/* Nothing more comes, and the caller learns it at once. */
static void expect_end(void)
{
    assert_int_equal(fill_and_get(1), -2);
    assert_int_equal(fill_and_get(1), -2);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 100);
}

static int setup(void **state)
{
    (void)state;
    test_filio_Reset();
    g_reads = 0;
    g_null_calls = 0;
    g_failing_open = 0;
    g_failing_seek = 0;
    g_damaged_from = INT_MAX;
    g_reads_fail = false;
    g_claimed_size = -1;
    g_tell_fails = false;
    g_is_at_end = false;
    g_stream = NULL;
    test_filio_StartStreamer(&g_lower);

    return 0;
}

static int teardown(void **state)
{
    (void)state;

    if (g_stream != NULL)
    {
        g_streamer->Close_51D815(&g_stream);
        assert_null(g_stream);
    }

    test_filio_StopLayers();
    assert_int_equal(test_filio_OpenHandles, 0);
    assert_int_equal(test_filio_Allocations, 0);
    assert_int_equal(test_filio_Services, 0);
    assert_int_equal(g_null_calls, 0);
    test_filio_Reset();
    free(g_data);
    g_data = NULL;

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Start and stop of the module                                       */
/* ------------------------------------------------------------------ */

static void *g_registered_module;
static void *g_registered_streamer;
static const char *g_missing_service;
static int g_messages;

static void **registered_service(const char *name)
{
    if (strcmp(name, "LECMODULE=insane_streamer") == 0)
    {
        return &g_registered_module;
    }

    assert_string_equal(name, "STREAMER=insane_streamer");

    return &g_registered_streamer;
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

static void *__cdecl share_GetService(const char *name, const void *config)
{
    assert_string_equal(config, "FILIO=next");

    return strcmp(name, g_missing_service) == 0 ? NULL : &g_lower;
}

static int share_Printf(const char *format, ...)
{
    (void)format;
    ++g_messages;

    return 0;
}

static struct lec_share g_share = {
    share_Register, share_Unregister, share_GetService, NULL, NULL, NULL, NULL, NULL, share_Printf,
};

static void test_streamer_init_registers_and_shutdown_unregisters_both_services(void **state)
{
    static char config[] = "FILIO=next";

    (void)state;
    assert_int_equal(streamer_InitStreamerModule_51D5F0(&g_share, config), 0);
    assert_ptr_equal(g_registered_module, &streamer_ModuleVtable_634250);
    assert_ptr_equal(g_registered_streamer, &streamer_StreamVtable_634260);

    streamer_Shutdown_51D631();
    assert_null(g_registered_module);
    assert_null(g_registered_streamer);
}

static void test_streamer_startup_without_a_service_fails(void **state)
{
    static const char *const names[] = {"MEMORY.workspace", "FILIO.io"};
    static char config[] = "FILIO=next";
    int i;

    (void)state;
    assert_int_equal(streamer_InitStreamerModule_51D5F0(&g_share, config), 0);

    for (i = 0; i < 2; ++i)
    {
        g_missing_service = names[i];
        g_messages = 0;
        assert_int_equal(streamer_Startup_51D657(), -1);
        assert_int_equal(g_messages, 1);
    }

    streamer_Shutdown_51D631();
}

/* ------------------------------------------------------------------ */
/*  Reading                                                            */
/* ------------------------------------------------------------------ */

static void test_streamer_gives_every_byte_of_files_of_any_size(void **state)
{
    static const int file_sizes[] = {1,         100,           2048,          5000,  TEST_RING - 1,
                                     TEST_RING, TEST_RING + 1, 2 * TEST_RING, 100000};
    static const int part_sizes[] = {8, 1234, 1, TEST_PART, 0, 3001, 2048};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(file_sizes) / sizeof(file_sizes[0]); ++i)
    {
        make_file(file_sizes[i]);
        open_film(0);
        assert_int_equal(wait_for_part(8), 0);
        expect_parts(g_data, file_sizes[i], part_sizes, 7);
        g_streamer->Close_51D815(&g_stream);
        assert_int_equal(test_filio_OpenHandles, 0);
    }
}

static void test_streamer_gives_every_byte_with_any_limit_of_a_fill(void **state)
{
    static const int limits[] = {1, 100, 2047, 2048, 5000, TEST_RING, INT_MAX};
    size_t i;

    (void)state;
    make_file(40000);

    for (i = 0; i < sizeof(limits) / sizeof(limits[0]); ++i)
    {
        int position = 0;
        int fills;

        open_film(0);
        g_streamer->FillBuffer_51D92B(g_stream, limits[i]);
        assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), 0);

        for (fills = 0; fills < 50000 && position < 40000; ++fills)
        {
            int part;

            g_streamer->FillBuffer_51D92B(g_stream, limits[i]);
            part = g_streamer->GetChunk_51DD4F(g_stream, 1000);

            if (part != -1)
            {
                expect_part(part, g_data + position, 1000);
                position += 1000;
            }
        }

        assert_int_equal(position, 40000);
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_starts_at_any_position(void **state)
{
    static const int starts[] = {1, 8, 2047, 2048, 2049, 5000, 29999};
    size_t i;

    (void)state;
    make_file(30000);

    for (i = 0; i < sizeof(starts) / sizeof(starts[0]); ++i)
    {
        open_film(starts[i]);
        expect_film(g_data, starts[i], 30000);
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_part_stays_until_the_next_one_is_asked_for(void **state)
{
    int part;
    int i;

    (void)state;
    make_file(100000);
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    part = wait_for_part(TEST_PART);

    for (i = 0; i < 100; ++i)
    {
        g_streamer->FillBuffer_51D92B(g_stream, TEST_RING);
    }

    expect_part(part, g_data, TEST_PART);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data + TEST_PART, TEST_PART);
}

/* ------------------------------------------------------------------ */
/*  Results                                                            */
/* ------------------------------------------------------------------ */

static void test_streamer_get_chunk_tells_what_it_gives(void **state)
{
    (void)state;
    make_file(100000);
    open_film(0);

    /* Nothing is read yet. */
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), -1);

    /* The source begins; then its parts come, as far as they are there. */
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), 0);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 3000), g_data, 3000);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 3000), -1);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 3000), -1);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 1096), g_data + 3000, 1096);

    /* A part above the largest size is refused with a message, and the stream goes on. */
    assert_int_equal(test_filio_Messages, 0);
    assert_int_equal(fill_and_get(TEST_PART + 1), -2);
    assert_int_equal(test_filio_Messages, 1);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data + 4096, TEST_PART);
}

static void test_streamer_negative_size_drops_the_part_and_a_new_source(void **state)
{
    (void)state;
    make_file(100000);
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    expect_part(wait_for_part(1000), g_data, 1000);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, -1), -1);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 1000), g_data + 1000, 1000);

    /* With a new source the rest of the old one is dropped, and the new one still begins. */
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 50000), 0);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, -1), -1);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 1);
    expect_film(g_data, 50000, 100000);
}

static void test_streamer_is_ready_from_the_first_data_to_the_begin(void **state)
{
    (void)state;
    make_file(100000);
    open_stream(TEST_RING, TEST_PART);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);

    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 1);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), 0);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
}

static void test_streamer_fill_percent_follows_the_ring(void **state)
{
    int i;

    (void)state;
    make_file(100000);
    open_film(0);

    /* 100 without a file. */
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 100);
    g_streamer->FillBuffer_51D92B(g_stream, 1);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 25);
    g_streamer->FillBuffer_51D92B(g_stream, 8192);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 75);

    /* 2048 bytes stay free. */
    for (i = 0; i < 10; ++i)
    {
        g_streamer->FillBuffer_51D92B(g_stream, 8192);
    }

    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 87);

    /* A part counts until the next one is asked for. Then the data goes over the end of the ring. */
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), 0);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data, TEST_PART);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 87);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data + TEST_PART, TEST_PART);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 62);
    g_streamer->FillBuffer_51D92B(g_stream, 8192);
    g_streamer->FillBuffer_51D92B(g_stream, 8192);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 87);
}

static void test_streamer_fill_percent_is_100_near_the_end_of_the_file(void **state)
{
    (void)state;
    make_file(10000);
    open_film(0);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 25);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 100);
}

/* ------------------------------------------------------------------ */
/*  Sources                                                            */
/* ------------------------------------------------------------------ */

static void test_streamer_new_source_ends_the_first_one(void **state)
{
    uint8_t other[9000];

    (void)state;
    memset(other, 'x', sizeof(other));
    test_filio_AddFile("OTHER", other, sizeof(other));
    make_file(100000);
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    expect_part(wait_for_part(1000), g_data, 1000);

    /* The first source goes on until the second one is opened. */
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "OTHER", 0), 0);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 1000), g_data + 1000, 1000);
    assert_int_equal(test_filio_OpenHandles, 1);
    expect_film(other, 0, sizeof(other));
    assert_int_equal(test_filio_OpenHandles, 1);
}

static void test_streamer_source_without_a_path_starts_the_file_again(void **state)
{
    (void)state;
    make_file(30000);
    open_film(8);
    expect_film(g_data, 8, 30000);

    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, 5000), 0);
    expect_film(g_data, 5000, 30000);
    assert_int_equal(test_filio_OpenHandles, 1);
}

static void test_streamer_missing_file_leaves_the_stream(void **state)
{
    (void)state;
    make_file(30000);
    open_film(0);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "MISSING", 5000), -1);
    assert_int_equal(wait_for_part(8), 0);
    expect_part(wait_for_part(1000), g_data, 1000);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "MISSING", 5000), -1);
    expect_part(wait_for_part(1000), g_data + 1000, 1000);
}

/* The file is there for SetSource, but not for the open that follows. */
static void test_streamer_keeps_the_file_when_the_new_one_cannot_be_opened(void **state)
{
    static const int sizes[] = {1000};

    (void)state;
    make_file(30000);
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    expect_part(wait_for_part(1000), g_data, 1000);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    g_failing_open = 1;
    expect_parts(g_data + 1000, 29000, sizes, 1);
}

static int g_callback_calls;
static int g_callback_kind;

/* Asks for one more try. */
static int __cdecl count_error(int kind, char *path)
{
    ++g_callback_calls;
    g_callback_kind = kind;
    assert_true(kind != 1 || strcmp(path, "FILM") == 0);

    return 0;
}

static void test_streamer_error_callback_can_repeat_an_open(void **state)
{
    (void)state;
    make_file(5000);
    open_film(0);
    g_callback_calls = 0;
    g_stream->errorCallback = count_error;
    g_failing_open = 1;
    expect_film(g_data, 0, 5000);
    assert_int_equal(g_callback_calls, 1);
    assert_int_equal(g_callback_kind, 1);
}

/* Asks for no other try. */
static int __cdecl refuse_retry(int kind, char *path)
{
    count_error(kind, path);

    return 1;
}

static void test_streamer_error_callback_can_end_an_open(void **state)
{
    (void)state;
    make_file(5000);
    open_film(0);
    g_callback_calls = 0;
    g_stream->errorCallback = refuse_retry;
    g_failing_open = 1;
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_callback_calls, 1);
    assert_int_equal(test_filio_OpenHandles, 0);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
}

/* ------------------------------------------------------------------ */
/*  Open, Reset and Close                                              */
/* ------------------------------------------------------------------ */

static void test_streamer_open_without_memory_keeps_nothing(void **state)
{
    int request;

    (void)state;

    for (request = 1; request <= 2; ++request)
    {
        struct streamer_handle *stream = NULL;

        test_filio_FailingAllocation = request;
        assert_int_equal(g_streamer->Open_51D6FD(&stream, TEST_RING, TEST_PART), -1);
        assert_null(stream);
        assert_int_equal(test_filio_Allocations, 0);
    }
}

#define TEST_STATES 7

/* Opens a stream and goes on to one of its states: without a source, with one that waits, opened, begun, with a part in
   use, waiting for a part, and with a second source that waits. */
static void open_film_in_state(int state)
{
    open_stream(TEST_RING, TEST_PART);

    if (state >= 1)
    {
        assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    }

    if (state >= 2)
    {
        g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    }

    if (state >= 3)
    {
        assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), 0);
    }

    if (state >= 4)
    {
        expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data, TEST_PART);
    }

    if (state >= 5)
    {
        assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), -1);
    }

    if (state >= 6)
    {
        assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 8), 0);
    }
}

static void test_streamer_reset_works_in_every_state(void **state)
{
    int stream_state;

    (void)state;
    make_file(5000);

    for (stream_state = 0; stream_state < TEST_STATES; ++stream_state)
    {
        open_film_in_state(stream_state);
        g_streamer->Reset_51D8AF(g_stream);
        assert_int_equal(test_filio_OpenHandles, 0);
        assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
        assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 100);

        /* It starts again after a reset. */
        assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
        expect_film(g_data, 0, 5000);
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_close_works_in_every_state(void **state)
{
    int stream_state;

    (void)state;
    make_file(5000);

    for (stream_state = 0; stream_state < TEST_STATES; ++stream_state)
    {
        open_film_in_state(stream_state);
        g_streamer->Close_51D815(&g_stream);
        assert_null(g_stream);
        assert_int_equal(test_filio_OpenHandles, 0);
        assert_int_equal(test_filio_Allocations, 0);
    }

    g_streamer->Close_51D815(NULL);
}

/* ------------------------------------------------------------------ */
/*  End of the data                                                    */
/* ------------------------------------------------------------------ */

static void test_streamer_ends_at_the_end_of_the_file(void **state)
{
    static const int sizes[] = {1, 5000, TEST_RING, 50001};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        make_file(sizes[i]);
        open_film(0);
        expect_film(g_data, 0, sizes[i]);
        expect_end();
        g_streamer->Close_51D815(&g_stream);
    }
}

/* A part that is cut by the end of the file does not come with old bytes behind it. */
static void test_streamer_gives_no_bytes_behind_the_end(void **state)
{
    static const int sizes[] = {4000};

    (void)state;
    make_file(50000);
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    expect_parts(g_data, 48000, sizes, 1);
    assert_int_equal(wait_for_part(4000), -2);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 2000), g_data + 48000, 2000);
    expect_end();
}

static void test_streamer_ends_when_the_size_is_too_large(void **state)
{
    static const int claimed[] = {5001, 60000, INT_MAX};
    size_t i;

    (void)state;
    make_file(5000);

    for (i = 0; i < sizeof(claimed) / sizeof(claimed[0]); ++i)
    {
        g_claimed_size = claimed[i];
        g_reads = 0;
        open_film(0);
        expect_film(g_data, 0, 5000);
        expect_end();
        assert_true(g_reads < 10);
        g_streamer->Close_51D815(&g_stream);
    }
}

/* The film is cut: the streamer asks for nothing behind the size. */
static void test_streamer_ends_at_a_size_that_is_too_small(void **state)
{
    (void)state;
    make_file(5000);
    g_claimed_size = 3000;
    open_film(0);
    expect_film(g_data, 0, 3000);
    expect_end();
}

static void test_streamer_ends_where_a_read_gives_less(void **state)
{
    static const int damages[] = {0, 1, 4096, 20000};
    size_t i;

    (void)state;
    make_file(50000);

    for (i = 0; i < sizeof(damages) / sizeof(damages[0]); ++i)
    {
        g_damaged_from = damages[i];
        open_film(0);
        g_callback_calls = 0;
        g_stream->errorCallback = count_error;
        expect_film(g_data, 0, damages[i]);
        expect_end();
        assert_int_equal(g_callback_calls, 1);
        assert_int_equal(g_callback_kind, 0);
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_ends_when_a_read_fails(void **state)
{
    int end;

    (void)state;
    make_file(50000);
    g_damaged_from = 20000;
    g_reads_fail = true;
    open_film(0);

    /* The read that meets the damage gives nothing, also not the bytes before it. */
    end = read_until_end(g_data, 0, 50000);
    assert_int_in_range(end, 20000 - TEST_PART, 20000);
    expect_end();
}

/* The file is measured again, so an error that passes does not cut it for good. */
static void test_streamer_reads_the_whole_file_when_it_starts_again_after_an_error(void **state)
{
    (void)state;
    make_file(50000);
    g_damaged_from = 20000;
    open_film(0);
    expect_film(g_data, 0, 20000);
    expect_end();

    g_damaged_from = INT_MAX;
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, 0), 0);
    expect_film(g_data, 0, 50000);
    expect_end();
}

/* An empty source is ready as well: a caller that waits for the next source gets to its end. */
static void test_streamer_source_without_data_begins_and_ends(void **state)
{
    static const int starts[] = {0, 8, 5000};
    size_t i;

    (void)state;
    make_file(0);

    for (i = 0; i < sizeof(starts) / sizeof(starts[0]); ++i)
    {
        open_film(starts[i]);
        g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
        assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 1);
        assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), 0);
        expect_end();
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_start_behind_the_end_gives_no_data(void **state)
{
    static const int starts[] = {5000, 5001, 7000, 2000000000};
    size_t i;

    (void)state;
    make_file(5000);

    for (i = 0; i < sizeof(starts) / sizeof(starts[0]); ++i)
    {
        open_film(starts[i]);
        assert_int_equal(wait_for_part(8), 0);
        expect_end();
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_source_that_cannot_be_measured_has_no_data(void **state)
{
    int failure;

    (void)state;
    make_file(5000);

    /* The seek to the end, the seek to the start, and the position of the end. */
    for (failure = 1; failure <= 3; ++failure)
    {
        open_film(0);
        g_failing_seek = failure < 3 ? failure : 0;
        g_tell_fails = failure == 3;
        assert_int_equal(wait_for_part(8), 0);
        expect_end();
        g_streamer->Close_51D815(&g_stream);
    }
}

static void test_streamer_ends_when_the_file_cannot_be_opened_again(void **state)
{
    (void)state;
    make_file(5000);
    open_film(0);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), -1);
    g_failing_open = 1;
    assert_int_equal(wait_for_part(8), -2);
    expect_end();
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, -1), -1);

    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    expect_film(g_data, 0, 5000);
}

static void test_streamer_waits_for_a_source_that_is_not_opened_yet(void **state)
{
    (void)state;
    make_file(5000);
    open_film(0);
    expect_film(g_data, 0, 5000);
    expect_end();
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, 0), 0);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 8), -1);
    expect_film(g_data, 0, 5000);
}

/* A part can need more room than the ring has: how much there is depends on where the part begins. */
static void test_streamer_refuses_a_part_that_never_fits_the_ring(void **state)
{
    int begin;

    (void)state;
    make_file(100000);

    for (begin = 1; begin < TEST_RING; begin += 1000)
    {
        int size = TEST_RING - 4095;
        int part;

        open_stream(TEST_RING, TEST_RING);
        assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
        assert_int_equal(wait_for_part(8), 0);

        /* Two steps, as the first one is a part as well. */
        expect_part(wait_for_part(begin / 2), g_data, begin / 2);
        expect_part(wait_for_part(begin - begin / 2), g_data + begin / 2, begin - begin / 2);
        test_filio_Messages = 0;
        part = wait_for_part(TEST_RING);
        assert_int_equal(part, -2);
        assert_int_equal(test_filio_Messages, 1);

        /* The stream goes on, and a part of this size fits everywhere. */
        expect_part(wait_for_part(size), g_data + begin, size);
        g_streamer->Close_51D815(&g_stream);
    }
}

/* Opens a stream whose next source begins 1 byte before the end of the ring. */
static void open_film_at_the_ring_end(void)
{
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data, TEST_PART);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 1), g_data + TEST_PART, 1);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_RING - 2 * TEST_PART - 1);
}

/* All but the first byte of the part are copied behind the ring. */
static void test_streamer_largest_part_goes_over_the_ring_end(void **state)
{
    (void)state;
    make_file(100000);
    open_film_at_the_ring_end();
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    assert_int_equal(wait_for_part(TEST_PART), 0);
    expect_part(wait_for_part(TEST_PART), g_data, TEST_PART);
    expect_part(wait_for_part(TEST_PART), g_data + TEST_PART, TEST_PART);
}

/* The sector of the source begins 1 byte before the end of the ring. The original copied the bytes before the start and
   the part behind the ring, which is more than fits. */
static void test_streamer_start_inside_a_sector_copies_only_the_part(void **state)
{
    (void)state;
    make_file(100000);
    open_film_at_the_ring_end();
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 2047), 0);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, TEST_PART), g_data + TEST_PART + 1, TEST_PART);
    assert_int_equal(wait_for_part(TEST_PART), 0);
    expect_part(wait_for_part(TEST_PART), g_data + 2047, TEST_PART);
    expect_part(wait_for_part(TEST_PART), g_data + 2047 + TEST_PART, TEST_PART);
}

/* A film of a mod may be packed. */
static void test_streamer_reads_packed_files_and_ends_at_damage(void **state)
{
    uint8_t *packed = (uint8_t *)malloc(TEST_GZIP_CAPACITY(50000));
    int size;

    (void)state;
    assert_non_null(packed);
    test_filio_StopLayers();
    test_filio_StartZfilio(&test_filio_Memory);
    test_filio_StartStreamer(&zfilio_FilioVtable_634580);
    make_file(50000);
    size = test_filio_BuildGzip(g_data, 50000, packed);

    test_filio_AddFile("FILM.ZNM", packed, size);
    open_stream(TEST_RING, TEST_PART);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM.ZNM", 8), 0);
    expect_film(g_data, 8, 50000);
    expect_end();

    /* The size in the last 4 bytes is wrong. */
    test_filio_PutLe32(packed + size - 4, 1000000);
    test_filio_AddFile("FILM.ZNM", packed, size);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM.ZNM", 8), 0);
    expect_film(g_data, 8, 50000);
    expect_end();

    /* ZFilio gives the size 0 for one above INT_MAX, so there is no data. */
    test_filio_PutLe32(packed + size - 4, 0x80000000);
    test_filio_AddFile("FILM.ZNM", packed, size);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM.ZNM", 8), 0);
    assert_int_equal(wait_for_part(8), 0);
    expect_end();

    /* The right size, and the header of the block after 21000 bytes is damaged. zlib unpacks ahead and
       notices it before it has given all bytes in front of it. */
    test_filio_PutLe32(packed + size - 4, 50000);
    packed[10 + 7 * 3005 + 1] ^= 0xFF;
    test_filio_AddFile("FILM.ZNM", packed, size);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM.ZNM", 8), 0);
    assert_int_in_range(read_until_end(g_data, 8, 50000), TEST_PART, 21000);
    expect_end();

    g_streamer->Close_51D815(&g_stream);
    free(packed);
}

/* ------------------------------------------------------------------ */
/*  Wrong arguments, and several streams                               */
/* ------------------------------------------------------------------ */

static void test_streamer_streams_do_not_disturb_each_other(void **state)
{
    struct streamer_handle *first;
    int position;

    (void)state;
    make_file(50000);
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);
    first = g_stream;
    open_film(0);
    assert_int_equal(wait_for_part(8), 0);

    /* The first stream has no data while the second one runs. */
    expect_part(g_streamer->GetChunk_51DD4F(first, TEST_PART), g_data, TEST_PART);

    for (position = 0; position < 48000; position += 1000)
    {
        assert_int_equal(g_streamer->GetChunk_51DD4F(first, TEST_PART), -1);
        expect_part(wait_for_part(1000), g_data + position, 1000);
    }

    g_streamer->FillBuffer_51D92B(first, TEST_PART);
    expect_part(g_streamer->GetChunk_51DD4F(first, TEST_PART), g_data + TEST_PART, TEST_PART);
    g_streamer->Close_51D815(&first);
}

static void test_streamer_refuses_a_path_that_does_not_fit(void **state)
{
    char path[300];

    (void)state;
    make_file(5000);
    memset(path, 'P', sizeof(path));
    path[299] = '\0';
    test_filio_AddFile(path, g_data, 5000);
    path[200] = '\0';
    test_filio_AddFile(path, g_data, 5000);
    path[199] = '\0';
    test_filio_AddFile(path, g_data, 5000);

    /* 199 characters fit. */
    open_film(8);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, path, 0), 0);
    expect_film(g_data, 0, 5000);

    /* A refused path leaves the source that waits. */
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 8), 0);
    path[199] = 'P';
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, path, 0), -1);
    path[200] = 'P';
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, path, 0), -1);
    expect_film(g_data, 8, 5000);
}

static void test_streamer_refuses_a_source_it_cannot_start(void **state)
{
    (void)state;
    make_file(5000);
    open_stream(TEST_RING, TEST_PART);

    /* No path and no file, also when a path waits for its open. */
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, 0), -1);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "", 0), -1);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 8), 0);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, 0), -1);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", -1), -1);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", INT_MIN), -1);
    expect_film(g_data, 8, 5000);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, -1), -1);
}

static void test_streamer_reset_drops_the_source(void **state)
{
    (void)state;
    make_file(5000);
    open_film(0);
    g_streamer->Reset_51D8AF(g_stream);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(test_filio_OpenHandles, 0);

    /* A source without a path would need the file the reset closes. */
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    expect_film(g_data, 0, 5000);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, NULL, 0), 0);
    g_streamer->Reset_51D8AF(g_stream);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_null_calls, 0);
}

static void test_streamer_open_refuses_sizes_it_cannot_serve(void **state)
{
    static const int sizes[][2] = {{0, TEST_PART},     {-1, TEST_PART},      {2048, TEST_PART},    {4095, TEST_PART},
                                   {TEST_RING, 0},     {TEST_RING, -1},      {INT_MAX, TEST_PART}, {TEST_RING, INT_MAX},
                                   {INT_MAX, INT_MAX}, {INT_MIN, TEST_PART}, {TEST_RING, INT_MIN}};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        assert_int_equal(g_streamer->Open_51D6FD(&g_stream, sizes[i][0], sizes[i][1]), -1);
        assert_null(g_stream);
        assert_int_equal(test_filio_Allocations, 0);
    }
}

static void test_streamer_smallest_ring_gives_every_byte(void **state)
{
    static const int part_sizes[] = {1};

    (void)state;
    make_file(20001);
    open_stream(4096, 1);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    assert_int_equal(wait_for_part(1), 0);
    expect_parts(g_data, 20001, part_sizes, 1);
}

/* The new source begins 1 byte before the end of the ring, where a read takes only this byte, less than there is to
   skip. */
static void test_streamer_smallest_ring_starts_inside_a_sector(void **state)
{
    static const int part_sizes[] = {1};

    (void)state;
    make_file(9000);
    open_stream(4096, 1);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    g_streamer->FillBuffer_51D92B(g_stream, 1);
    g_streamer->FillBuffer_51D92B(g_stream, 2000);
    assert_int_equal(g_streamer->GetChunk_51DD4F(g_stream, 1), 0);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 1), g_data, 1);
    expect_part(g_streamer->GetChunk_51DD4F(g_stream, 1), g_data + 1, 1);
    g_streamer->FillBuffer_51D92B(g_stream, 4095 - 2001);

    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 2047), 0);
    assert_int_equal(wait_for_part(1), 0);
    expect_parts(g_data + 2047, 9000 - 2047, part_sizes, 1);
}

/* The memory of the tests is not cleared, so a field that is not set shows in Debug. */
static void test_streamer_works_after_open_without_a_reset(void **state)
{
    (void)state;
    make_file(5000);
    assert_int_equal(g_streamer->Open_51D6FD(&g_stream, TEST_RING, TEST_PART), 0);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 0);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 100);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    expect_film(g_data, 0, 5000);
}

static void test_streamer_close_of_no_stream_does_nothing(void **state)
{
    struct streamer_handle *stream = NULL;

    (void)state;
    g_streamer->Close_51D815(&stream);
    assert_null(stream);
}

static void test_streamer_fill_percent_of_a_large_ring(void **state)
{
    (void)state;
    make_file(40000000);
    open_stream(30000000, 27000000);
    assert_int_equal(g_streamer->SetSource_51DB06(g_stream, "FILM", 0), 0);
    g_streamer->FillBuffer_51D92B(g_stream, TEST_PART);
    assert_int_equal(g_streamer->GetFillPercent_51DF9F(g_stream), 90);
}

static void test_streamer_fill_without_a_limit_above_zero_only_opens(void **state)
{
    static const int limits[] = {0, -1, INT_MIN};
    size_t i;

    (void)state;
    make_file(30000);
    open_film(0);

    /* The first fill of a source reads up to the largest part, whatever the limit is. */
    g_streamer->FillBuffer_51D92B(g_stream, -1);
    assert_int_equal(g_streamer->IsReady_51DD1A(g_stream), 1);
    assert_int_equal(g_reads, 1);

    for (i = 0; i < sizeof(limits) / sizeof(limits[0]); ++i)
    {
        g_streamer->FillBuffer_51D92B(g_stream, limits[i]);
    }

    assert_int_equal(g_reads, 1);
    expect_film(g_data, 0, 30000);
}

#define STREAM_TEST(function) cmocka_unit_test_setup_teardown(function, setup, teardown)

int main(void)
{
    const struct CMUnitTest streamer_tests[] = {
        cmocka_unit_test(test_streamer_init_registers_and_shutdown_unregisters_both_services),
        cmocka_unit_test(test_streamer_startup_without_a_service_fails),
        STREAM_TEST(test_streamer_gives_every_byte_of_files_of_any_size),
        STREAM_TEST(test_streamer_gives_every_byte_with_any_limit_of_a_fill),
        STREAM_TEST(test_streamer_starts_at_any_position),
        STREAM_TEST(test_streamer_part_stays_until_the_next_one_is_asked_for),
        STREAM_TEST(test_streamer_get_chunk_tells_what_it_gives),
        STREAM_TEST(test_streamer_negative_size_drops_the_part_and_a_new_source),
        STREAM_TEST(test_streamer_is_ready_from_the_first_data_to_the_begin),
        STREAM_TEST(test_streamer_fill_percent_follows_the_ring),
        STREAM_TEST(test_streamer_fill_percent_is_100_near_the_end_of_the_file),
        STREAM_TEST(test_streamer_new_source_ends_the_first_one),
        STREAM_TEST(test_streamer_source_without_a_path_starts_the_file_again),
        STREAM_TEST(test_streamer_missing_file_leaves_the_stream),
        STREAM_TEST(test_streamer_keeps_the_file_when_the_new_one_cannot_be_opened),
        STREAM_TEST(test_streamer_error_callback_can_repeat_an_open),
        STREAM_TEST(test_streamer_error_callback_can_end_an_open),
        STREAM_TEST(test_streamer_open_without_memory_keeps_nothing),
        STREAM_TEST(test_streamer_reset_works_in_every_state),
        STREAM_TEST(test_streamer_close_works_in_every_state),
        STREAM_TEST(test_streamer_ends_at_the_end_of_the_file),
        STREAM_TEST(test_streamer_gives_no_bytes_behind_the_end),
        STREAM_TEST(test_streamer_ends_when_the_size_is_too_large),
        STREAM_TEST(test_streamer_ends_at_a_size_that_is_too_small),
        STREAM_TEST(test_streamer_ends_where_a_read_gives_less),
        STREAM_TEST(test_streamer_ends_when_a_read_fails),
        STREAM_TEST(test_streamer_reads_the_whole_file_when_it_starts_again_after_an_error),
        STREAM_TEST(test_streamer_source_without_data_begins_and_ends),
        STREAM_TEST(test_streamer_start_behind_the_end_gives_no_data),
        STREAM_TEST(test_streamer_source_that_cannot_be_measured_has_no_data),
        STREAM_TEST(test_streamer_ends_when_the_file_cannot_be_opened_again),
        STREAM_TEST(test_streamer_waits_for_a_source_that_is_not_opened_yet),
        STREAM_TEST(test_streamer_refuses_a_part_that_never_fits_the_ring),
        STREAM_TEST(test_streamer_largest_part_goes_over_the_ring_end),
        STREAM_TEST(test_streamer_start_inside_a_sector_copies_only_the_part),
        STREAM_TEST(test_streamer_reads_packed_files_and_ends_at_damage),
        STREAM_TEST(test_streamer_streams_do_not_disturb_each_other),
        STREAM_TEST(test_streamer_refuses_a_path_that_does_not_fit),
        STREAM_TEST(test_streamer_refuses_a_source_it_cannot_start),
        STREAM_TEST(test_streamer_reset_drops_the_source),
        STREAM_TEST(test_streamer_open_refuses_sizes_it_cannot_serve),
        STREAM_TEST(test_streamer_smallest_ring_gives_every_byte),
        STREAM_TEST(test_streamer_smallest_ring_starts_inside_a_sector),
        STREAM_TEST(test_streamer_works_after_open_without_a_reset),
        STREAM_TEST(test_streamer_close_of_no_stream_does_nothing),
        STREAM_TEST(test_streamer_fill_percent_of_a_large_ring),
        STREAM_TEST(test_streamer_fill_without_a_limit_above_zero_only_opens),
    };

    return cmocka_run_group_tests(streamer_tests, NULL, NULL);
}
