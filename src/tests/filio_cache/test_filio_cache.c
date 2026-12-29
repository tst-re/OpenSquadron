/**
 * @file test_filio_cache.c
 * @brief Unit tests of the cache layer of FILIO on synthetic files.
 *
 * The cache reads from a layer of the test that counts the opens and reads and passes them to the layer in memory
 * (filio_test_layers.h).
 */

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <cmocka.h>

#include "filio_test_layers.h"
#include "insane/cache.h"

#define PAGE 2048
#define MAX_SIZE (5 * PAGE)

static struct insane_filio_vtable *const g_cache = &cache_FilioVtable_634C98;

/* ------------------------------------------------------------------ */
/*  Layer below the cache                                              */
/* ------------------------------------------------------------------ */

static int g_opens;
static int g_bytes_read;

static void *__cdecl lower_Open(const char *path, const char *mode)
{
    ++g_opens;

    return test_filio_Memory.Open(path, mode);
}

static int __cdecl lower_Close(void *handle)
{
    return test_filio_Memory.Close(handle);
}

static int __cdecl lower_Read(void *handle, void *buffer, int size)
{
    int length = test_filio_Memory.Read(handle, buffer, size);

    g_bytes_read += length;

    return length;
}

static int __cdecl lower_Write(void *handle, void *data, unsigned int size)
{
    return test_filio_Memory.Write(handle, data, size);
}

static int __cdecl lower_Tell(void *handle)
{
    return test_filio_Memory.Tell(handle);
}

static int __cdecl lower_Seek(void *handle, int offset, int origin)
{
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

    for (i = 0; i < MAX_SIZE; ++i)
    {
        g_content[i] = (unsigned char)(i * 7 + i / 256);
    }

    return 0;
}

/* A file that stays open below the cache, or a block that is not freed, fails the test. */
static int teardown(void **state)
{
    int open_handles;
    int allocations;

    (void)state;
    test_filio_StopLayers();
    open_handles = test_filio_OpenHandles;
    allocations = test_filio_Allocations;
    test_filio_Reset();
    assert_int_equal(open_handles, 0);
    assert_int_equal(allocations, 0);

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
    static const char *const modes[] = {"wb", "ab", "rb+", "rt"};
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
    };

    return cmocka_run_group_tests(filio_cache_tests, NULL, NULL);
}
