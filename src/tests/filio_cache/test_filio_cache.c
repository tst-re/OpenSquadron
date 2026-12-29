/**
 * @file test_filio_cache.c
 * @brief Unit tests of the cache layer of FILIO on synthetic files.
 *
 * The cache reads from a layer of the test that counts the opens and reads and passes them to the layer in memory
 * (filio_test_layers.h). The layer can also fail.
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
#include "insane/cache.h"
#include "insane/services.h"

#define PAGE 2048
#define MAX_SIZE (5 * PAGE)

static struct insane_filio_vtable *const g_cache = &cache_FilioVtable_634C98;

/* ------------------------------------------------------------------ */
/*  Layer below the cache                                              */
/* ------------------------------------------------------------------ */

static int g_opens;
static int g_bytes_read;

/* What the layer does wrong. */
static bool g_open_fails;
static bool g_seek_fails;
static bool g_tell_fails;
static int g_read_limit; /* most bytes of one read; negative: the read fails with this result */

static void *__cdecl lower_Open(const char *path, const char *mode)
{
    if (g_open_fails)
    {
        return NULL;
    }

    ++g_opens;

    return test_filio_Memory.Open(path, mode);
}

static int __cdecl lower_Close(void *handle)
{
    return test_filio_Memory.Close(handle);
}

static int __cdecl lower_Read(void *handle, void *buffer, int size)
{
    int length;

    if (g_read_limit < 0)
    {
        return g_read_limit;
    }

    length = test_filio_Memory.Read(handle, buffer, size < g_read_limit ? size : g_read_limit);
    g_bytes_read += length;

    return length;
}

static int __cdecl lower_Write(void *handle, void *data, unsigned int size)
{
    return test_filio_Memory.Write(handle, data, size);
}

static int __cdecl lower_Tell(void *handle)
{
    return g_tell_fails ? -1 : test_filio_Memory.Tell(handle);
}

static int __cdecl lower_Seek(void *handle, int offset, int origin)
{
    return g_seek_fails ? -1 : test_filio_Memory.Seek(handle, offset, origin);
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

static unsigned char g_content[MAX_SIZE];

/* Every file holds the first bytes of g_content. */
static void add_file(const char *path, int size)
{
    assert_true(size <= MAX_SIZE);
    test_filio_AddFile(path, g_content, size);
}

static void start_cache(int total_limit, int file_limit)
{
    test_filio_StartCache(&g_lower, total_limit, file_limit);
}

static void start_cache_as_in_the_game(void)
{
    start_cache(TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
}

static void *open_file(const char *path)
{
    void *handle = g_cache->Open(path, "rb");

    assert_non_null(handle);

    return handle;
}

static void expect_read(void *handle, int position, int size)
{
    unsigned char buffer[MAX_SIZE];

    g_cache->Seek(handle, position, SEEK_SET);
    assert_int_equal(g_cache->Read(handle, buffer, size), size);
    assert_memory_equal(buffer, g_content + position, (size_t)size);
    assert_int_equal(g_cache->Tell(handle), position + size);
}

/* Reads as expect_read, and checks how many bytes the cache takes from the layer below. */
static void expect_load(void *handle, int position, int size, int loaded)
{
    int before = g_bytes_read;

    expect_read(handle, position, size);
    assert_int_equal(g_bytes_read - before, loaded);
}

/* Opens the file, reads all of it and closes it. */
static void read_file(const char *path, int size)
{
    void *handle = open_file(path);

    expect_read(handle, 0, size);
    g_cache->Close(handle);
}

/* A file that was read whole and is still kept does not reach the layer below. */
static void expect_kept(const char *path, int size)
{
    int opens = g_opens;

    read_file(path, size);
    assert_int_equal(g_opens, opens);
}

static void expect_not_kept(const char *path, int size)
{
    int opens = g_opens;

    read_file(path, size);
    assert_int_equal(g_opens, opens + 1);
}

static int setup(void **state)
{
    int i;

    (void)state;
    test_filio_Reset();
    g_opens = 0;
    g_bytes_read = 0;
    g_open_fails = false;
    g_seek_fails = false;
    g_tell_fails = false;
    g_read_limit = INT_MAX;

    for (i = 0; i < MAX_SIZE; ++i)
    {
        g_content[i] = (unsigned char)(i * 7 + i / 256);
    }

    return 0;
}

/* Fails the test when a file is open below the cache, a block is not freed, or a service is not released. */
static int teardown(void **state)
{
    int open_handles;
    int allocations;
    int services;

    (void)state;
    test_filio_StopLayers();
    open_handles = test_filio_OpenHandles;
    allocations = test_filio_Allocations;
    services = test_filio_Services;
    test_filio_Reset();
    assert_int_equal(open_handles, 0);
    assert_int_equal(allocations, 0);
    assert_int_equal(services, 0);

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Pages                                                              */
/* ------------------------------------------------------------------ */

static void test_a_page_is_loaded_once(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");
    assert_int_equal(g_bytes_read, 0); /* the open reads nothing */

    expect_load(handle, 10, 100, PAGE);
    expect_load(handle, 0, PAGE, 0);
    expect_load(handle, 0, 5000, 5000 - PAGE);
    expect_load(handle, 0, 5000, 0);
    g_cache->Close(handle);
}

static void test_a_read_across_pages_loads_them_all(void **state)
{
    void *handle;

    (void)state;
    add_file("A", MAX_SIZE);
    start_cache_as_in_the_game();
    handle = open_file("A");

    expect_load(handle, PAGE - 1, PAGE + 2, 3 * PAGE);
    expect_load(handle, 0, 3 * PAGE, 0);
    g_cache->Close(handle);
}

static void test_a_loaded_page_between_others_is_loaded_again(void **state)
{
    void *handle;

    (void)state;
    add_file("A", MAX_SIZE);
    start_cache_as_in_the_game();
    handle = open_file("A");

    expect_load(handle, 2 * PAGE, PAGE, PAGE);
    expect_load(handle, 0, MAX_SIZE, MAX_SIZE);
    g_cache->Close(handle);
}

static void test_files_that_end_at_a_page(void **state)
{
    static const int sizes[] = {0, 1, PAGE - 1, PAGE, PAGE + 1, 2 * PAGE};
    unsigned char byte;
    char path[8];
    void *handle;
    int i;

    (void)state;
    start_cache_as_in_the_game();

    for (i = 0; i < (int)(sizeof(sizes) / sizeof(sizes[0])); ++i)
    {
        snprintf(path, sizeof(path), "FILE%d", i);
        add_file(path, sizes[i]);
        handle = open_file(path);
        expect_load(handle, 0, sizes[i], sizes[i]);
        assert_int_equal(g_cache->Read(handle, &byte, 1), 0);
        g_cache->Close(handle);
        expect_kept(path, sizes[i]);
    }
}

static void test_a_position_stays_inside_the_file(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");

    g_cache->Seek(handle, 5001, SEEK_SET);
    assert_int_equal(g_cache->Tell(handle), 5000);
    g_cache->Seek(handle, -5001, SEEK_CUR);
    assert_int_equal(g_cache->Tell(handle), 0);
    g_cache->Seek(handle, 1, SEEK_END);
    assert_int_equal(g_cache->Tell(handle), 5000);
    g_cache->Close(handle);
}

/* ------------------------------------------------------------------ */
/*  Files                                                              */
/* ------------------------------------------------------------------ */

static void test_handles_of_a_file_share_its_pages(void **state)
{
    void *first;
    void *second;

    (void)state;
    add_file("DIR\\A", 5000);
    start_cache_as_in_the_game();
    first = open_file("DIR\\A");
    second = open_file("dir\\a"); /* the case does not count */
    assert_int_equal(g_opens, 1);

    expect_load(first, 0, 100, PAGE);
    expect_load(second, 50, 100, 0);
    assert_int_equal(g_cache->Tell(first), 100);

    g_cache->Close(first);
    expect_load(second, 0, 5000, 5000 - PAGE);
    g_cache->Close(second);
    expect_kept("Dir\\A", 5000);
}

static void test_a_closed_file_keeps_its_pages(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");
    expect_load(handle, 0, 100, PAGE);
    g_cache->Close(handle);
    assert_int_equal(test_filio_OpenHandles, 0);

    handle = open_file("A"); /* two pages are missing */
    assert_int_equal(g_opens, 2);
    expect_load(handle, 0, 5000, 5000 - PAGE);
    g_cache->Close(handle);
    assert_int_equal(test_filio_OpenHandles, 0);
    expect_kept("A", 5000);
}

static void test_a_file_of_the_limit_is_not_kept(void **state)
{
    (void)state;
    add_file("BELOW", 2999);
    add_file("LIMIT", 3000);
    start_cache(TEST_CACHE_TOTAL_LIMIT, 3000);

    read_file("BELOW", 2999);
    expect_kept("BELOW", 2999);
    read_file("LIMIT", 3000);
    expect_not_kept("LIMIT", 3000);
    assert_int_equal(cache_TotalCached_6B907C, 2999);
}

static void test_the_file_closed_first_goes_first(void **state)
{
    (void)state;
    add_file("A", 1000);
    add_file("B", 1000);
    add_file("C", 1000);
    add_file("D", 1000);
    start_cache(3000, 3000);

    read_file("A", 1000);
    read_file("B", 1000);
    read_file("C", 1000);
    assert_int_equal(cache_TotalCached_6B907C, 3000); /* the total may reach the limit */
    expect_kept("A", 1000);

    read_file("D", 1000);
    assert_int_equal(cache_TotalCached_6B907C, 3000);
    expect_kept("C", 1000);
    expect_kept("A", 1000);
    expect_kept("D", 1000);
    expect_not_kept("B", 1000);
}

static void test_a_file_in_use_does_not_go(void **state)
{
    void *used;

    (void)state;
    add_file("USED", 1000);
    add_file("UNUSED", 1000);
    add_file("FITS", 2000);
    add_file("LARGE", 2500);
    start_cache(3000, 3000);

    used = open_file("USED");
    expect_load(used, 0, 1000, 1000);
    read_file("UNUSED", 1000);
    read_file("FITS", 2000);
    expect_kept("FITS", 2000);
    assert_int_equal(cache_TotalCached_6B907C, 3000);

    /* It would fit only without the file in use. The unused file has gone by then. */
    read_file("LARGE", 2500);
    expect_not_kept("LARGE", 2500);
    assert_int_equal(cache_TotalCached_6B907C, 1000);
    expect_load(used, 0, 1000, 0);
    g_cache->Close(used);
    expect_kept("USED", 1000);
}

static void test_a_disk_swap_drops_the_files(void **state)
{
    void *first;
    void *second;

    (void)state;
    add_file("USED", 5000);
    add_file("UNUSED", 1000);
    start_cache_as_in_the_game();
    first = open_file("USED");
    second = open_file("USED");
    expect_load(first, 0, 100, PAGE);
    read_file("UNUSED", 1000);
    assert_int_equal(cache_TotalCached_6B907C, 6000);

    assert_null(g_cache->Open("$CACHE_PRE_DISK_SWAP$", "rb"));
    assert_int_equal(cache_TotalCached_6B907C, 5000);
    assert_int_equal(g_opens, 2); /* the command does not go down */

    /* A file in use stays until its last close. */
    expect_load(first, 0, 5000, 5000 - PAGE);
    g_cache->Close(first);
    expect_load(second, 0, 5000, 0);
    g_cache->Close(second);
    assert_int_equal(cache_TotalCached_6B907C, 0);
    expect_not_kept("USED", 5000);
    expect_not_kept("UNUSED", 1000);
}

/* ------------------------------------------------------------------ */
/*  Opens the cache does not serve                                     */
/* ------------------------------------------------------------------ */

static void test_an_open_for_writing_drops_the_unused_file(void **state)
{
    void *handle;
    char buffer[8];

    (void)state;
    add_file("A", 1000);
    start_cache_as_in_the_game();
    read_file("A", 1000);

    handle = g_cache->Open("a", "wb");
    assert_non_null(handle);
    assert_int_equal(cache_TotalCached_6B907C, 0);
    assert_int_equal(g_cache->Write(handle, "new", 3), 3);
    g_cache->Close(handle);

    handle = open_file("A");
    assert_int_equal(g_cache->Read(handle, buffer, sizeof(buffer)), 3);
    assert_memory_equal(buffer, "new", 3);
    g_cache->Close(handle);
}

static void test_a_file_in_use_opens_only_for_reading_in_binary_mode(void **state)
{
    static const char *const modes[] = {"wb", "ab", "r+", "r+b", "rb+", "rt"};
    void *used;
    int i;

    (void)state;
    add_file("A", 1000);
    start_cache_as_in_the_game();
    used = open_file("A");

    for (i = 0; i < (int)(sizeof(modes) / sizeof(modes[0])); ++i)
    {
        assert_null(g_cache->Open("a", modes[i]));
    }

    assert_int_equal(g_opens, 1);
    expect_read(used, 0, 1000);
    g_cache->Close(used);
}

static void test_text_mode_is_not_kept(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 1000);
    start_cache_as_in_the_game();
    read_file("A", 1000);
    handle = g_cache->Open("A", "rt");
    assert_non_null(handle);
    assert_int_equal(cache_TotalCached_6B907C, 0);
    expect_load(handle, 0, 1000, 1000);
    expect_load(handle, 0, 1000, 1000);
    g_cache->Close(handle);
}

static void test_a_missing_file_leaves_nothing(void **state)
{
    (void)state;
    start_cache_as_in_the_game();
    assert_null(g_cache->Open("NONE", "rb"));
    assert_int_equal(test_filio_Allocations, 0);
}

static void test_a_file_is_not_kept_while_one_is_written(void **state)
{
    void *writer;

    (void)state;
    add_file("A", 1000);
    start_cache_as_in_the_game();
    writer = g_cache->Open("NEW", "wb");
    assert_non_null(writer);
    assert_int_equal(g_cache->Write(writer, g_content, 100), 100);
    read_file("NEW", 100);
    read_file("A", 1000);
    assert_int_equal(cache_TotalCached_6B907C, 0);
    assert_int_equal(g_cache->Write(writer, g_content + 100, 100), 100);
    g_cache->Close(writer);

    read_file("NEW", 200);
    expect_kept("NEW", 200);
}

static void test_a_file_open_in_text_mode_does_not_stop_the_cache(void **state)
{
    void *text;

    (void)state;
    add_file("TEXT", 1000);
    add_file("A", 1000);
    start_cache_as_in_the_game();
    text = g_cache->Open("TEXT", "rt");
    assert_non_null(text);
    read_file("A", 1000);
    expect_kept("A", 1000);
    g_cache->Close(text);
}

static void test_a_path_that_is_too_long_is_not_kept(void **state)
{
    char path[CACHE_PATH_SIZE + 1];

    (void)state;
    start_cache_as_in_the_game();
    memset(path, 'x', sizeof(path));
    path[CACHE_PATH_SIZE] = 0;
    add_file(path, 1000);
    read_file(path, 1000);
    expect_not_kept(path, 1000);
    assert_int_equal(cache_TotalCached_6B907C, 0);

    path[CACHE_PATH_SIZE - 1] = 0;
    add_file(path, 1000);
    read_file(path, 1000);
    expect_kept(path, 1000);
}

/* ------------------------------------------------------------------ */
/*  Sizes and positions near INT_MAX                                   */
/* ------------------------------------------------------------------ */

static void test_a_large_size_reads_to_the_end(void **state)
{
    unsigned char buffer[MAX_SIZE];
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");
    expect_read(handle, 0, 100);
    assert_int_equal(g_cache->Read(handle, buffer, INT_MAX), 4900);
    assert_memory_equal(buffer, g_content + 100, 4900);
    g_cache->Close(handle);
}

static void test_a_large_offset_stops_at_the_end(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");
    g_cache->Seek(handle, 100, SEEK_SET);
    g_cache->Seek(handle, INT_MAX, SEEK_CUR);
    assert_int_equal(g_cache->Tell(handle), 5000);
    g_cache->Seek(handle, INT_MAX, SEEK_END);
    assert_int_equal(g_cache->Tell(handle), 5000);
    g_cache->Seek(handle, INT_MIN, SEEK_CUR);
    assert_int_equal(g_cache->Tell(handle), 0);
    g_cache->Close(handle);
}

/* ------------------------------------------------------------------ */
/*  Errors of the next layer                                           */
/* ------------------------------------------------------------------ */

/* Reads at the position. Only @p expected bytes may arrive, and the position moves by as many. */
static void expect_short_read(void *handle, int size, int expected)
{
    unsigned char buffer[MAX_SIZE];
    int position = g_cache->Tell(handle);

    memset(buffer, 0xEE, sizeof(buffer));
    assert_int_equal(g_cache->Read(handle, buffer, size), expected);
    assert_memory_equal(buffer, g_content + position, (size_t)expected);
    assert_int_equal(buffer[expected], 0xEE);
    assert_int_equal(g_cache->Tell(handle), position + expected);
}

static void test_a_short_read_gives_what_arrived(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");

    g_read_limit = PAGE + 100;
    expect_short_read(handle, 4500, PAGE + 100);

    /* The page that is complete stays. The others are read again. */
    g_read_limit = INT_MAX;
    expect_load(handle, 0, PAGE, 0);
    expect_load(handle, 0, 5000, 5000 - PAGE);
    g_cache->Close(handle);
    expect_kept("A", 5000);
}

static void test_a_failed_read_gives_the_loaded_pages(void **state)
{
    static const int results[] = {0, -1};
    void *handle;
    int i;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");
    expect_load(handle, 0, 100, PAGE);

    for (i = 0; i < 2; ++i)
    {
        g_cache->Seek(handle, 100, SEEK_SET);
        g_read_limit = results[i];
        expect_short_read(handle, 4000, PAGE - 100);
        expect_short_read(handle, 100, 0);
    }

    g_read_limit = INT_MAX;
    expect_load(handle, 0, 5000, 5000 - PAGE);
    g_cache->Close(handle);
}

static void test_a_failed_seek_reads_nothing(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();
    handle = open_file("A");
    g_cache->Seek(handle, PAGE, SEEK_SET);
    g_seek_fails = true;
    expect_short_read(handle, 100, 0);
    g_seek_fails = false;
    expect_load(handle, PAGE, 100, PAGE);
    g_cache->Close(handle);
}

static void test_a_file_of_unknown_length_is_not_kept(void **state)
{
    bool *const failures[] = {&g_tell_fails, &g_seek_fails};
    void *handle;
    int i;

    (void)state;
    add_file("A", 5000);
    start_cache_as_in_the_game();

    for (i = 0; i < 2; ++i)
    {
        *failures[i] = true;
        handle = open_file("A");
        *failures[i] = false;
        assert_int_equal(cache_TotalCached_6B907C, 0);
        expect_read(handle, 0, 5000);
        g_cache->Close(handle);
    }
}

static void test_a_file_that_cannot_be_opened_again_stays_unused(void **state)
{
    void *used;

    (void)state;
    add_file("OLD", 1000);
    add_file("USED", 1000);
    add_file("NEW", 2000);
    start_cache(3000, 3000);
    g_cache->Close(open_file("OLD")); /* no page is loaded */
    used = open_file("USED");

    g_open_fails = true;
    assert_null(g_cache->Open("OLD", "rb"));
    g_open_fails = false;

    /* The unused file gives its space to the new one. */
    read_file("NEW", 2000);
    expect_kept("NEW", 2000);
    assert_int_equal(cache_TotalCached_6B907C, 3000);
    g_cache->Close(used);
}

/* ------------------------------------------------------------------ */
/*  Cleanup and debug service                                          */
/* ------------------------------------------------------------------ */

static int g_debug_lines;

static int __cdecl debug_Printf(char *format, ...)
{
    (void)format;
    ++g_debug_lines;

    return 0;
}

static void __cdecl debug_SetCursor(int x, int y)
{
    (void)x;
    (void)y;
}

static int __cdecl debug_DrawBox(int x, int y, int width, int height, char fill)
{
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)fill;

    return 0;
}

static int __cdecl debug_GetHeight(void)
{
    return 9; /* room for two files */
}

static int __cdecl debug_GetWidth(void)
{
    return 80;
}

static struct virtherc_vtable g_debug = {
    .SetCursor_5B89A6 = debug_SetCursor,
    .Printf_5B8A7E = debug_Printf,
    .DrawBox_5B8BE8 = debug_DrawBox,
    .GetHeight_5B8C13 = debug_GetHeight,
    .GetWidth_5B8C20 = debug_GetWidth,
};

/* The teardown checks what is left. */
static void test_the_cleanup_closes_all_files(void **state)
{
    (void)state;
    add_file("KEPT", 1000);
    add_file("LARGE", 3000);
    test_filio_DebugService = &g_debug;
    start_cache(3000, 3000);
    open_file("KEPT");
    open_file("LARGE");
    assert_non_null(g_cache->Open("NEW", "wb"));
    assert_int_equal(test_filio_OpenHandles, 3);
}

static void test_the_debug_service_shows_the_files(void **state)
{
    void *handle;

    (void)state;
    add_file("A", 1000);
    add_file("B", 1000);
    add_file("C", 1000);
    test_filio_DebugService = &g_debug;
    start_cache_as_in_the_game();
    read_file("A", 1000);
    read_file("B", 1000);
    g_debug_lines = 0;

    cache_DebugVtable_634CB8.SetFlags_5208D6((int)0xC0080000);
    handle = open_file("C");
    cache_DebugVtable_634CB8.SetFlags_5208D6(0);
    assert_int_equal(g_debug_lines, 1 + 2 + 1 + 3 + 1); /* title, two files, "...", limits, the open */
    g_cache->Close(handle);
    assert_int_equal(g_debug_lines, 8);
}

#define CACHE_TEST(test) cmocka_unit_test_setup_teardown(test, setup, teardown)

int main(void)
{
    const struct CMUnitTest filio_cache_tests[] = {
        CACHE_TEST(test_a_page_is_loaded_once),
        CACHE_TEST(test_a_read_across_pages_loads_them_all),
        CACHE_TEST(test_a_loaded_page_between_others_is_loaded_again),
        CACHE_TEST(test_files_that_end_at_a_page),
        CACHE_TEST(test_a_position_stays_inside_the_file),
        CACHE_TEST(test_handles_of_a_file_share_its_pages),
        CACHE_TEST(test_a_closed_file_keeps_its_pages),
        CACHE_TEST(test_a_file_of_the_limit_is_not_kept),
        CACHE_TEST(test_the_file_closed_first_goes_first),
        CACHE_TEST(test_a_file_in_use_does_not_go),
        CACHE_TEST(test_a_disk_swap_drops_the_files),
        CACHE_TEST(test_an_open_for_writing_drops_the_unused_file),
        CACHE_TEST(test_a_file_in_use_opens_only_for_reading_in_binary_mode),
        CACHE_TEST(test_text_mode_is_not_kept),
        CACHE_TEST(test_a_missing_file_leaves_nothing),
        CACHE_TEST(test_a_file_is_not_kept_while_one_is_written),
        CACHE_TEST(test_a_file_open_in_text_mode_does_not_stop_the_cache),
        CACHE_TEST(test_a_path_that_is_too_long_is_not_kept),
        CACHE_TEST(test_a_large_size_reads_to_the_end),
        CACHE_TEST(test_a_large_offset_stops_at_the_end),
        CACHE_TEST(test_a_short_read_gives_what_arrived),
        CACHE_TEST(test_a_failed_read_gives_the_loaded_pages),
        CACHE_TEST(test_a_failed_seek_reads_nothing),
        CACHE_TEST(test_a_file_of_unknown_length_is_not_kept),
        CACHE_TEST(test_a_file_that_cannot_be_opened_again_stays_unused),
        CACHE_TEST(test_the_cleanup_closes_all_files),
        CACHE_TEST(test_the_debug_service_shows_the_files),
    };

    return cmocka_run_group_tests(filio_cache_tests, NULL, NULL);
}
