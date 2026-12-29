/**
 * @file test_gsys_load.c
 * @brief Unit tests of the gsys library: loading, reading and unloading files, synchronously and asynchronously.
 *
 * The files of the package "pkg":
 * - "large": 10000 bytes, more than two of the 4 KB steps in which the worker copies from the cache;
 * - "small" and "next": 4 bytes each, one behind the other in the archive;
 * - "cached": the entry asks for the cache;
 * - "second_size": the entry uses its second size field, 3 of its 8 bytes;
 * - "packed", "packed_large", "outside", "negative": the archive refuses them;
 * - "empty": 0 bytes.
 * The package "other" has one file, "readme".
 *
 * Tests that need several requests under way hold the worker inside a log message, send, and let it go on.
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "gsys_test_session.h"

#include "gsys/cache.h"
#include "gsys/log.h"
#include "gsys/memory.h"

#define TEST_LARGE_SIZE 10000
#define TEST_CHUNK_SIZE 4096

/* A result the worker never writes. */
#define TEST_NO_RESULT 0x55555555

/* The engine writes this id into the message of an asynchronous request. */
#define TEST_ID_PENDING 0xFFFF

static struct test_gsys_archive g_archive;
static uint8_t g_large[TEST_LARGE_SIZE];
static uint8_t g_buffer[TEST_LARGE_SIZE + 16];
static int g_package_index = -1;
static int g_cache_free_size;

/* The messages outlive the test that sends them, so a test that fails half way leaves nothing the worker writes to. */
static struct gsys_job_message g_messages[GSYS_RESOURCE_JOB_MSG_COUNT];
static int g_message_count;
static int g_replies_under_way;

/* Setup */

static void build_archive(void)
{
    static struct test_gsys_package package;
    static struct test_gsys_package other;
    struct gsys_resource_entry *entry;
    int i;

    for (i = 0; i < TEST_LARGE_SIZE; ++i)
    {
        g_large[i] = (uint8_t)(i * 7 + i / 251);
    }

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "large", g_large, TEST_LARGE_SIZE);
    test_gsys_AddFile(&package, "small", "abcd", 4);
    test_gsys_AddFile(&package, "next", "wxyz", 4);

    entry = test_gsys_AddFile(&package, "cached", "efgh", 4);
    entry->flags = GSYS_ENTRY_FLAG_ALWAYS_CACHE;

    entry = test_gsys_AddFile(&package, "second_size", "ijklmnop", 8);
    entry->flags = GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE;
    entry->uncompressed_size = 3;

    entry = test_gsys_AddFile(&package, "packed", "ijklmnop", 8);
    entry->uncompressed_size = 4;

    /* The stored data would be larger than the block for the file. */
    entry = test_gsys_AddFile(&package, "packed_large", "ijklmnop", 8);
    entry->uncompressed_size = 40000;

    test_gsys_AddFile(&package, "negative", "abcd", 4)->data_size = -5;

    entry = test_gsys_AddFile(&package, "outside", NULL, 4);
    entry->data_offset = TEST_MAX_ARCHIVE;

    test_gsys_AddFile(&package, "empty", "", 0);

    test_gsys_InitPackage(&other);
    test_gsys_AddFile(&other, "readme", "1234", 4);

    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "pkg", &package);
    test_gsys_AddPackage(&g_archive, "other", &other);
}

static int group_setup(void **state)
{
    (void)state;

    build_archive();

    if (!test_gsys_StartSession() || !test_gsys_WriteArchive(&g_archive) || !test_gsys_StartManager())
    {
        test_gsys_StopSession();
        return -1;
    }

    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();
    return 0;
}

static struct gsys_job_message *take_reply(void)
{
    struct gsys_job_message *message = test_gsys_TakeReply();

    g_replies_under_way -= message != NULL;

    return message;
}

/* Registering the package again also frees every handle and the cache. */
static int register_package(void **state)
{
    (void)state;

    /* A test that failed may have left replies, which the next test would take for its own. */
    while (g_replies_under_way > 0)
    {
        if (take_reply() == NULL)
        {
            return -1;
        }
    }

    g_message_count = 0;
    test_gsys_UnlockData();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    g_package_index = gsys_RegisterResource_586B90("pkg");
    g_cache_free_size = gsys_GetCacheFreeSize_6E03D8();
    memset(g_buffer, 0xEE, sizeof(g_buffer));
    return g_package_index == 0 ? 0 : -1;
}

/* Calls of the engine from the thread of the test */

static int load(const char *path, int16_t load_flags)
{
    return gsys_LoadResource_586E60(test_gsys_Thread(), NULL, g_package_index, path, load_flags);
}

static int get_data(int handle, int offset, int size)
{
    return gsys_GetData_587500(test_gsys_Thread(), NULL, (unsigned int)handle, offset, size, g_buffer);
}

static int unload(int handle)
{
    return gsys_UnloadResource_5872D0(test_gsys_Thread(), handle);
}

/* The engine can open data.dat but not read it. */
static void lock_archive(void)
{
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
}

/* Loads "large" into the cache until it does not fit. Gives the number of handles used. */
static int fill_cache(void)
{
    int count = 0;

    while (gsys_GetCacheFreeSize_6E03D8() > TEST_LARGE_SIZE + 32)
    {
        assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), count);
        ++count;
    }

    return count;
}

/* The bytes that were read are those of "large", and nothing behind them was written. */
static void assert_large_data(int offset, int size)
{
    assert_memory_equal(g_buffer, g_large + offset, (size_t)size);
    assert_int_equal(g_buffer[size], 0xEE);
}

/* gsys_LoadResource_586E60 */

static void test_gsys_LoadResource_gives_handles_in_order(void **state)
{
    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(load("next", 0), 1);
    assert_int_equal(load("small", 0), 2);
    assert_int_equal(unload(1), 1);
    assert_int_equal(load("large", 0), 1);
}

static void test_gsys_LoadResource_finds_the_file_in_all_packages(void **state)
{
    (void)state;
    assert_int_equal(gsys_LoadResource_586E60(test_gsys_Thread(), NULL, -1, "small", 0), 0);
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "abcd", 4);
}

static void test_gsys_LoadResource_uses_the_cache_on_request(void **state)
{
    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), 1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size - 32);
}

static void test_gsys_LoadResource_uses_the_cache_when_the_entry_asks(void **state)
{
    (void)state;
    assert_int_equal(load("cached", 0), 0);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size - 32);
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "efgh", 4);
}

static void test_gsys_LoadResource_without_cache_does_not_read(void **state)
{
    (void)state;
    lock_archive();
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(load("large", 0), 1);
}

static void test_gsys_LoadResource_into_the_cache_fails(void **state)
{
    (void)state;
    lock_archive();
    assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    test_gsys_UnlockData();

    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_true(fill_cache() > 1);
    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
}

/* A file the archive refuses is not loaded, whether it goes into the cache or not, and takes no handle and no cache. */
static void assert_load_refused(const char *path)
{
    assert_int_equal(load(path, GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_int_equal(load(path, 0), -1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(load("small", 0), 0);
}

static void test_gsys_LoadResource_file_outside_is_refused(void **state)
{
    (void)state;
    assert_load_refused("outside");
}

static void test_gsys_LoadResource_negative_size_is_refused(void **state)
{
    (void)state;
    assert_load_refused("negative");
}

static void test_gsys_LoadResource_packed_file_is_refused(void **state)
{
    (void)state;
    assert_load_refused("packed");
}

static void test_gsys_LoadResource_packed_file_larger_than_its_block_is_refused(void **state)
{
    (void)state;
    assert_load_refused("packed_large");
}

static void test_gsys_LoadResource_has_16_handles(void **state)
{
    int i;

    (void)state;

    for (i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        assert_int_equal(load("small", 0), i);
    }

    assert_int_equal(load("small", 0), -1);
    assert_int_equal(unload(5), 1);
    assert_int_equal(load("small", 0), 5);
}

static void test_gsys_LoadResource_missing_file_returns_minus_1(void **state)
{
    (void)state;
    assert_int_equal(load("nothing", 0), -1);
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(load("nothing", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
}

/* More failed loads than there are handles. */
static void assert_failed_loads_keep_nothing(const char *path)
{
    int free_size = gsys_GetCacheFreeSize_6E03D8();
    int i;

    for (i = 0; i < 2 * GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        assert_int_equal(load(path, GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
        assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
    }
}

static void test_gsys_LoadResource_read_error_gives_back_handle_and_cache(void **state)
{
    (void)state;
    lock_archive();
    assert_failed_loads_keep_nothing("small");
    test_gsys_UnlockData();
    assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
}

static void test_gsys_LoadResource_full_cache_gives_back_handle(void **state)
{
    int count = fill_cache();

    (void)state;
    assert_failed_loads_keep_nothing("large");
    assert_int_equal(load("small", 0), count);
}

/* gsys_GetData_587500 */

static void check_reads(int16_t load_flags)
{
    static const int sizes[] = {
        0, 1, TEST_CHUNK_SIZE - 1, TEST_CHUNK_SIZE, TEST_CHUNK_SIZE + 1, 2 * TEST_CHUNK_SIZE, TEST_LARGE_SIZE};
    size_t i;

    assert_int_equal(load("large", load_flags), 0);

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        int offset = (TEST_LARGE_SIZE - sizes[i]) / 2;

        memset(g_buffer, 0xEE, sizeof(g_buffer));
        assert_int_equal(get_data(0, offset, sizes[i]), 0);
        assert_large_data(offset, sizes[i]);
    }
}

static void test_gsys_GetData_reads_parts_from_the_file(void **state)
{
    (void)state;
    check_reads(0);
}

static void test_gsys_GetData_reads_parts_from_the_cache(void **state)
{
    (void)state;
    check_reads(GSYS_LOAD_PRELOAD_INTO_CACHE);
}

static void test_gsys_GetData_handles_do_not_mix(void **state)
{
    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(load("next", GSYS_LOAD_PRELOAD_INTO_CACHE), 1);
    assert_int_equal(load("second_size", GSYS_LOAD_PRELOAD_INTO_CACHE), 2);
    assert_int_equal(get_data(1, 0, 4), 0);
    assert_memory_equal(g_buffer, "wxyz", 4);
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "abcd", 4);
    assert_int_equal(get_data(2, 0, 3), 0);
    assert_memory_equal(g_buffer, "ijk", 3);
}

static void test_gsys_GetData_unreadable_archive_fails(void **state)
{
    (void)state;
    assert_int_equal(load("small", 0), 0);
    lock_archive();
    assert_int_equal(get_data(0, 0, 4), 1);
    test_gsys_UnlockData();
    assert_int_equal(get_data(0, 0, 4), 0);
}

static void test_gsys_GetData_bad_handle_fails(void **state)
{
    (void)state;
    assert_int_equal(get_data(0, 0, 4), 1);
    assert_int_equal(get_data(GSYS_RESOURCE_HANDLE_COUNT, 0, 4), 1);
    assert_int_equal(get_data(-1, 0, 4), 1);
    assert_int_equal(g_buffer[0], 0xEE);
}

/* "small" has 4 bytes, and "next" follows it in the archive. A range that leaves the file reads nothing. */
static void check_ranges(int16_t load_flags)
{
    static const struct
    {
        int offset;
        int size;
        int result;
    } ranges[] = {
        {0, 4, 0},  {3, 1, 0},  {4, 0, 0},         {0, 5, 1},         {3, 2, 1},         {4, 1, 1},
        {5, 0, 1},  {16, 4, 1}, {-1, 1, 1},        {-4, 0, 1},        {0, -1, 1},        {4, -4, 1},
        {0, 16, 1}, {-1, 5, 1}, {INT32_MAX, 1, 1}, {1, INT32_MAX, 1}, {INT32_MIN, 0, 1}, {0, INT32_MIN, 1},
    };

    size_t i;

    assert_int_equal(load("small", load_flags), 0);

    for (i = 0; i < sizeof(ranges) / sizeof(ranges[0]); ++i)
    {
        memset(g_buffer, 0xEE, sizeof(g_buffer));
        assert_int_equal(get_data(0, ranges[i].offset, ranges[i].size), ranges[i].result);
        assert_int_equal(g_buffer[ranges[i].result == 0 ? ranges[i].size : 0], 0xEE);
    }
}

static void test_gsys_GetData_range_outside_the_file_fails(void **state)
{
    (void)state;
    check_ranges(0);
}

static void test_gsys_GetData_range_outside_the_cached_file_fails(void **state)
{
    (void)state;
    check_ranges(GSYS_LOAD_PRELOAD_INTO_CACHE);
}

/* gsys_UnloadResource_5872D0 */

static void test_gsys_UnloadResource_frees_the_handle_and_the_cache(void **state)
{
    (void)state;
    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    assert_true(gsys_GetCacheFreeSize_6E03D8() < g_cache_free_size);
    assert_int_equal(unload(0), 1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(load("small", 0), 0);
}

static void test_gsys_UnloadResource_bad_handle_fails(void **state)
{
    (void)state;
    assert_int_equal(unload(0), 0);
    assert_int_equal(unload(GSYS_RESOURCE_HANDLE_COUNT), 0);
    assert_int_equal(unload(-1), 0);
}

/* A thread that does not exist gets no reply, so its requests are refused. They take no message: there are more of them
 * than messages. */
static void test_gsys_calls_from_an_unknown_thread_fail(void **state)
{
    int thread = test_gsys_Thread() + 1000;
    int i;

    (void)state;
    assert_int_equal(load("small", 0), 0);

    for (i = 0; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_int_equal(gsys_LoadResource_586E60(thread, NULL, g_package_index, "small", 0), -1);
        assert_int_equal(gsys_GetData_587500(thread, NULL, 0, 0, 4, g_buffer), 1);
        assert_int_equal(gsys_UnloadResource_5872D0(thread, 0), 0);
    }

    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "abcd", 4);
    assert_int_equal(load("small", 0), 1);
}

/* gsys_LoadFile */

static void *g_file_data;
static int g_file_size;

/* Loads a whole file. After a failure there is no data, and all handles, the cache and the memory are free. */
static enum gsys_load_file_result load_file(int thread, int package, const char *path)
{
    int free_memory = gsys_GetCurrentFreeMemory_584B00();
    enum gsys_load_file_result result;

    g_file_data = g_buffer;
    g_file_size = TEST_NO_RESULT;
    result = gsys_LoadFile(thread, package, path, 0, &g_file_data, &g_file_size);

    if (result != GSYS_LOAD_FILE_OK)
    {
        assert_null(g_file_data);
        assert_int_equal(g_file_size, 0);
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    }

    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(unload(0), 1);

    return result;
}

static void assert_file_is_loaded(int package, const char *path, const void *content, int size)
{
    int free_memory = gsys_GetCurrentFreeMemory_584B00();

    assert_int_equal(load_file(test_gsys_Thread(), package, path), GSYS_LOAD_FILE_OK);
    assert_int_equal(g_file_size, size);
    assert_memory_equal(g_file_data, content, (size_t)size);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory - size);
    gsys_free_584960(g_file_data);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
}

static void test_gsys_LoadFile_loads_the_whole_file(void **state)
{
    (void)state;
    assert_file_is_loaded(g_package_index, "small", "abcd", 4);
    assert_file_is_loaded(g_package_index, "large", g_large, TEST_LARGE_SIZE);
    assert_file_is_loaded(g_package_index, "cached", "efgh", 4);
    assert_file_is_loaded(g_package_index, "second_size", "ijk", 3);
}

static void test_gsys_LoadFile_finds_the_file_in_all_packages(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
    assert_file_is_loaded(-1, "readme", "1234", 4);
    assert_int_equal(load_file(test_gsys_Thread(), 0, "readme"), GSYS_LOAD_FILE_NOT_FOUND);
}

static void test_gsys_LoadFile_size_may_be_left_out(void **state)
{
    void *data;

    (void)state;
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "small", 0, &data, NULL), GSYS_LOAD_FILE_OK);
    assert_memory_equal(data, "abcd", 4);
    gsys_free_584960(data);
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "missing", 0, &data, NULL), GSYS_LOAD_FILE_NOT_FOUND);
    assert_null(data);
}

static void test_gsys_LoadFile_passes_the_flags_on(void **state)
{
    void *data;

    (void)state;
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "small", GSYS_MEM_PERSISTENT2, &data, NULL),
                     GSYS_LOAD_FILE_OK);
    gsys_FreeSecondaryBlocks_5846C0();
    assert_memory_equal(data, "abcd", 4);
    gsys_free_584960(data);
}

static void test_gsys_LoadFile_tells_why_it_failed(void **state)
{
    static const char *const refused[] = {"packed", "packed_large", "outside", "negative"};

    (void)state;
    assert_int_equal(load_file(test_gsys_Thread(), 0, "missing"), GSYS_LOAD_FILE_NOT_FOUND);
    assert_int_equal(load_file(test_gsys_Thread(), 3, "small"), GSYS_LOAD_FILE_NOT_FOUND);
    assert_int_equal(load_file(test_gsys_Thread(), 0, "empty"), GSYS_LOAD_FILE_EMPTY);

    for (int i = 0; i < 4; ++i)
    {
        assert_int_equal(load_file(test_gsys_Thread(), 0, refused[i]), GSYS_LOAD_FILE_READ_FAILED);
    }

    assert_int_equal(load_file(test_gsys_Thread() + 1000, 0, "small"), GSYS_LOAD_FILE_READ_FAILED);
}

static void test_gsys_LoadFile_read_error_keeps_nothing(void **state)
{
    void *data;

    (void)state;

    /* More often than there are handles. */
    for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT + 1; ++i)
    {
        int free_memory = gsys_GetCurrentFreeMemory_584B00();

        lock_archive();
        assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, i % 2 ? "large" : "cached", 0, &data, NULL),
                         GSYS_LOAD_FILE_READ_FAILED);
        test_gsys_UnlockData();
        assert_null(data);
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
        assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    }

    assert_file_is_loaded(0, "large", g_large, TEST_LARGE_SIZE);
}

static void test_gsys_LoadFile_without_memory(void **state)
{
    void *block = gsys_Malloc_5846F0((unsigned int)(gsys_GetCurrentFreeMemory_584B00() - (TEST_LARGE_SIZE - 1)), 0);

    (void)state;
    assert_non_null(block);
    assert_int_equal(load_file(test_gsys_Thread(), 0, "large"), GSYS_LOAD_FILE_NO_MEMORY);
    assert_file_is_loaded(0, "small", "abcd", 4);
    gsys_free_584960(block);
    assert_file_is_loaded(0, "large", g_large, TEST_LARGE_SIZE);
}

static void test_gsys_LoadFile_without_a_free_handle(void **state)
{
    void *data;

    (void)state;

    for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        assert_int_equal(load("next", 0), i);
    }

    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "small", 0, &data, NULL), GSYS_LOAD_FILE_READ_FAILED);
    assert_null(data);
    assert_int_equal(unload(7), 1);
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "small", 0, &data, NULL), GSYS_LOAD_FILE_OK);
    gsys_free_584960(data);
}

static void test_gsys_LoadFile_reasons_have_a_text(void **state)
{
    (void)state;
    assert_string_equal(gsys_GetLoadFileResultText(GSYS_LOAD_FILE_OK), "loaded");
    assert_string_equal(gsys_GetLoadFileResultText(GSYS_LOAD_FILE_NOT_FOUND), "not found");
    assert_string_equal(gsys_GetLoadFileResultText(GSYS_LOAD_FILE_EMPTY), "empty");
    assert_string_equal(gsys_GetLoadFileResultText(GSYS_LOAD_FILE_NO_MEMORY), "no memory");
    assert_string_equal(gsys_GetLoadFileResultText(GSYS_LOAD_FILE_READ_FAILED), "cannot be read");
}

static void test_gsys_UnregisterResource_frees_handles_and_cache(void **state)
{
    (void)state;
    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    assert_int_equal(load("small", 0), 1);
    assert_int_equal(gsys_UnregisterResource_586D40((unsigned int)g_package_index), 1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_int_equal(load("small", 0), 0);
}

static void test_gsys_ReadFile_reads_as_the_game_does(void **state)
{
    (void)state;
    assert_true(test_gsys_ReadFile(-1, "large", 0, g_buffer, TEST_LARGE_SIZE));
    assert_large_data(0, TEST_LARGE_SIZE);
    assert_true(test_gsys_ReadFile(g_package_index, "small", GSYS_LOAD_PRELOAD_INTO_CACHE, g_buffer, 4));
    assert_memory_equal(g_buffer, "abcd", 4);
    assert_false(test_gsys_ReadFile(-1, "nothing", 0, g_buffer, 4));
    assert_int_equal(load("small", 0), 0);
}

/* Asynchronous requests. The reply is the message the caller passed, with the result in it. */

static struct gsys_job_message *new_message(void)
{
    struct gsys_job_message *message = &g_messages[g_message_count++];

    memset(message, 0, sizeof(*message));
    message->result = TEST_NO_RESULT;

    return message;
}

static int load_async(struct gsys_job_message *message, const char *path, int16_t load_flags)
{
    int result = gsys_LoadResource_586E60(test_gsys_Thread(), message, g_package_index, path, load_flags);

    /* The engine sets the id only when it sends the request. */
    g_replies_under_way += message->id == TEST_ID_PENDING;

    return result;
}

static int get_data_async(struct gsys_job_message *message, int handle, int offset, int size)
{
    int result = gsys_GetData_587500(test_gsys_Thread(), message, (unsigned int)handle, offset, size, g_buffer);

    g_replies_under_way += message->id == TEST_ID_PENDING;

    return result;
}

static void test_gsys_LoadResource_async_replies_with_the_handle(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(load_async(message, "large", 0), -1);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(gsys_GetJobMessageResult_588F40(message), 1);

    /* The id does not tell that the request is done. */
    assert_int_equal(message->id, TEST_ID_PENDING);
}

static void test_gsys_LoadResource_async_into_the_cache(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    assert_int_equal(load_async(message, "small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(message->result, 0);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size - 32);
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "abcd", 4);
}

static void test_gsys_LoadResource_async_failed_load_replies_with_minus_1(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    lock_archive();
    assert_int_equal(load_async(message, "small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(message->result, -1);
}

static void test_gsys_LoadResource_async_refused_file_replies_with_minus_1(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    assert_int_equal(load_async(message, "outside", 0), -1);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(message->result, -1);
}

static void test_gsys_LoadResource_async_missing_file_sends_nothing(void **state)
{
    struct gsys_job_message *message = new_message();
    struct gsys_job_message *next = new_message();

    (void)state;
    assert_int_equal(load_async(message, "nothing", 0), 0);
    assert_int_equal(message->id, 0);

    /* The next reply belongs to the next request. */
    assert_int_equal(load_async(next, "small", 0), -1);
    assert_ptr_equal(take_reply(), next);
    assert_int_equal(message->result, TEST_NO_RESULT);
}

static void test_gsys_GetData_async_reads_from_the_file(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    assert_int_equal(load("large", 0), 0);
    assert_int_equal(get_data_async(message, 0, 100, 5000), 0);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(message->result, 0);
    assert_int_equal(message->id, TEST_ID_PENDING);
    assert_large_data(100, 5000);
}

static void test_gsys_GetData_async_copies_from_the_cache_in_steps(void **state)
{
    static const int sizes[] = {TEST_CHUNK_SIZE, TEST_CHUNK_SIZE + 1, TEST_LARGE_SIZE};
    size_t i;

    (void)state;
    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        struct gsys_job_message *message;

        g_message_count = 0;
        message = new_message();
        memset(g_buffer, 0xEE, sizeof(g_buffer));
        assert_int_equal(get_data_async(message, 0, 0, sizes[i]), 0);
        assert_ptr_equal(take_reply(), message);
        assert_int_equal(message->result, 0);
        assert_large_data(0, sizes[i]);
    }
}

static void test_gsys_GetData_async_failed_read_replies_with_1(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    assert_int_equal(load("small", 0), 0);
    lock_archive();
    assert_int_equal(get_data_async(message, 0, 0, 4), 0);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(message->result, 1);
}

static void test_gsys_async_replies_stay_in_the_queue_in_order(void **state)
{
    struct gsys_job_message *first = new_message();
    struct gsys_job_message *second = new_message();

    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(get_data_async(first, 0, 0, 4), 0);
    assert_true(test_gsys_WaitReplies(1));
    assert_int_equal(load_async(second, "next", 0), -1);
    assert_true(test_gsys_WaitReplies(2));
    assert_ptr_equal(take_reply(), first);
    assert_ptr_equal(take_reply(), second);
}

/* More requests than the 8 jobs, 8 messages and 8 places in the queues, so each of them is used again. */
static void test_gsys_async_and_synchronous_calls_take_turns(void **state)
{
    int i;

    (void)state;

    for (i = 0; i < 3 * GSYS_RESOURCE_JOB_COUNT; ++i)
    {
        struct gsys_job_message *message;

        g_message_count = 0;
        message = new_message();
        assert_int_equal(load_async(message, "small", (int16_t)(i & 1)), -1);
        assert_ptr_equal(take_reply(), message);
        assert_int_equal(message->result, 0);
        assert_int_equal(get_data(0, 0, 4), 0);
        assert_memory_equal(g_buffer, "abcd", 4);
        assert_int_equal(unload(0), 1);
    }
}

/* A request that is not sent gets no reply, so the call itself tells it, and the message stays as it is. */
static void test_gsys_async_request_that_is_not_sent_fails(void **state)
{
    struct gsys_job_message *message = new_message();
    int thread = test_gsys_Thread() + 1000;

    (void)state;
    assert_int_equal(get_data_async(message, 0, 0, 4), 1);
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(gsys_LoadResource_586E60(thread, message, g_package_index, "small", 0), 0);
    assert_int_equal(gsys_GetData_587500(thread, message, 0, 0, 4, g_buffer), 1);
    assert_int_equal(message->id, 0);
    assert_int_equal(message->result, TEST_NO_RESULT);
}

static void test_gsys_GetData_async_range_outside_the_file_replies_with_1(void **state)
{
    struct gsys_job_message *message = new_message();

    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(get_data_async(message, 0, 0, 5), 0);
    assert_ptr_equal(take_reply(), message);
    assert_int_equal(message->result, 1);
    assert_int_equal(g_buffer[0], 0xEE);
}

/* Several requests under way. The worker is held inside its first log message, so that no request gets done until the
 * test lets it go on. */

static DWORD g_test_thread;
static HANDLE g_worker_is_held;
static HANDLE g_go_on;

static void hold_worker(const char *text)
{
    (void)text;

    if (GetCurrentThreadId() != g_test_thread)
    {
        SetEvent(g_worker_is_held);
        WaitForSingleObject(g_go_on, INFINITE);
    }
}

static int setup_held_worker(void **state)
{
    g_test_thread = GetCurrentThreadId();
    g_worker_is_held = CreateEventA(NULL, TRUE, FALSE, NULL);
    g_go_on = CreateEventA(NULL, TRUE, FALSE, NULL);

    return g_worker_is_held != NULL && g_go_on != NULL ? register_package(state) : -1;
}

/* The request that held the worker fails, the others can read again. */
static void let_worker_go_on(void)
{
    test_gsys_UnlockData();
    SetEvent(g_go_on);
}

static int restart_manager(void **state)
{
    (void)state;
    let_worker_go_on();
    test_gsys_StopManager();
    gsys_SetLogSink(NULL);
    CloseHandle(g_worker_is_held);
    CloseHandle(g_go_on);

    while (gsys_GetMsg_588D30(test_gsys_Thread()) != NULL)
    {
    }

    g_replies_under_way = 0;

    return test_gsys_StartManager() ? 0 : -1;
}

/* The load cannot read the archive, so the worker logs an error. Its message is the first one of the test. */
static void send_request_that_holds_the_worker(void)
{
    lock_archive();
    gsys_SetLogSink(hold_worker);
    assert_int_equal(load_async(new_message(), "small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_int_equal(WaitForSingleObject(g_worker_is_held, 5000), WAIT_OBJECT_0);
}

static void assert_reply(int index, int result)
{
    assert_ptr_equal(take_reply(), &g_messages[index]);
    assert_int_equal(g_messages[index].result, result);
}

static void test_gsys_several_requests_under_way_are_all_done(void **state)
{
    (void)state;
    assert_int_equal(load("large", 0), 0);
    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), 1);
    send_request_that_holds_the_worker();
    assert_int_equal(get_data_async(new_message(), 0, 0, 5000), 0);
    assert_int_equal(load_async(new_message(), "small", 0), -1);
    assert_int_equal(gsys_GetData_587500(test_gsys_Thread(), new_message(), 1, 5000, 5000, g_buffer + 5000), 0);
    assert_int_equal(load_async(new_message(), "outside", 0), -1);
    assert_int_equal(get_data_async(new_message(), 0, 0, TEST_LARGE_SIZE + 1), 0);
    assert_int_equal(load_async(new_message(), "next", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    let_worker_go_on();

    /* In the order they were sent. */
    assert_reply(0, -1);
    assert_reply(1, 0);
    assert_reply(2, 2);
    assert_reply(3, 0);
    assert_reply(4, -1);
    assert_reply(5, 1);
    assert_reply(6, 3);
    assert_large_data(0, TEST_LARGE_SIZE);

    /* The worker is in order afterwards. */
    assert_int_equal(get_data(3, 0, 4), 0);
    assert_memory_equal(g_buffer, "wxyz", 4);
}

static DWORD WINAPI load_small(LPVOID parameter)
{
    *(int *)parameter = load("small", 0);
    return 0;
}

/* A synchronous call waits behind the requests that were sent before it, and leaves their replies in the queue. */
static void test_gsys_synchronous_call_waits_for_requests_under_way(void **state)
{
    HANDLE caller;
    int handle = -1;

    (void)state;
    send_request_that_holds_the_worker();
    assert_int_equal(load_async(new_message(), "next", 0), -1);
    caller = CreateThread(NULL, 0, load_small, &handle, 0, NULL);
    assert_non_null(caller);
    assert_int_equal(WaitForSingleObject(caller, 50), WAIT_TIMEOUT);
    let_worker_go_on();
    assert_int_equal(WaitForSingleObject(caller, 5000), WAIT_OBJECT_0);
    CloseHandle(caller);
    assert_int_equal(handle, 1);
    assert_reply(0, -1);
    assert_reply(1, 0);
}

static void test_gsys_full_job_queue_fails(void **state)
{
    struct gsys_job_message rest = {0};
    int i;

    (void)state;
    assert_int_equal(load("small", 0), 0);
    send_request_that_holds_the_worker();

    for (i = 1; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_int_equal(load_async(new_message(), "small", 0), -1);
    }

    assert_int_equal(load("small", 0), -1);
    assert_int_equal(get_data(0, 0, 4), 1);
    assert_int_equal(unload(0), 0);
    assert_int_equal(load_async(&rest, "small", 0), 0);
    assert_int_equal(get_data_async(&rest, 0, 0, 4), 1);
    assert_int_equal(rest.id, 0);

    /* The places in the queue of the caller are kept for the 8 replies. */
    assert_int_equal(gsys_SendMsg_588B90(test_gsys_Thread(), test_gsys_Thread(), &rest, 0), 0);
    let_worker_go_on();
    assert_reply(0, -1);

    for (i = 1; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_reply(i, i);
    }
}

/* The queue of the caller has 8 places. Replies nobody takes do not stop synchronous calls. */
static void test_gsys_replies_not_taken_fill_the_queue(void **state)
{
    struct gsys_job_message rest = {0};
    int i;

    (void)state;
    assert_int_equal(load("small", 0), 0);

    for (i = 0; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_int_equal(get_data_async(new_message(), 0, 0, 4), 0);
        assert_true(test_gsys_WaitReplies(i + 1));
    }

    assert_int_equal(load("next", 0), 1);
    assert_int_equal(get_data(1, 0, 4), 0);
    assert_memory_equal(g_buffer, "wxyz", 4);

    /* There is no room for another reply. */
    assert_int_equal(load_async(&rest, "small", 0), 0);
    assert_int_equal(get_data_async(&rest, 0, 0, 4), 1);
    assert_int_equal(rest.id, 0);

    assert_reply(0, 0);
    assert_int_equal(get_data_async(&rest, 0, 0, 4), 0);

    for (i = 1; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_reply(i, 0);
    }

    assert_ptr_equal(take_reply(), &rest);
}

/* Many mixtures of asynchronous and synchronous calls, without holding the worker. */
static void test_gsys_requests_in_every_mixture(void **state)
{
    static struct gsys_job_message messages[GSYS_RESOURCE_JOB_MSG_COUNT];
    static uint8_t buffers[GSYS_RESOURCE_JOB_MSG_COUNT][TEST_LARGE_SIZE];

    (void)state;
    assert_int_equal(load("large", 0), 0);
    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), 1);

    for (int round = 0; round < 2000; ++round)
    {
        int count = 1 + round % (GSYS_RESOURCE_JOB_MSG_COUNT - 1);
        int size = 1 + (round * 37) % 6000;

        for (int i = 0; i < count; ++i)
        {
            int offset = (round * 13 + i * 500) % (TEST_LARGE_SIZE - size);

            messages[i].data_size = offset;
            assert_int_equal(gsys_GetData_587500(test_gsys_Thread(), &messages[i], (unsigned int)(i + round) % 2,
                                                 offset, size, buffers[i]),
                             0);

            if ((round + i) % 3 == 0)
            {
                assert_int_equal(load("small", (int16_t)(i & 1)), 2);
                assert_int_equal(get_data(2, 0, 4), 0);
                assert_memory_equal(g_buffer, "abcd", 4);
                assert_int_equal(unload(2), 1);
            }
        }

        for (int i = 0; i < count; ++i)
        {
            assert_ptr_equal(take_reply(), &messages[i]);
            assert_int_equal(messages[i].result, 0);
            assert_memory_equal(buffers[i], g_large + messages[i].data_size, (size_t)size);
        }
    }
}

/* The worker drops a message that is no request, and goes on. */
static void test_gsys_message_that_is_no_request_is_dropped(void **state)
{
    static const uint16_t ids[] = {0, 0x1234, 0x7FFF, 0x8005, 0x80FF, 0x8100, 0xFFFF};
    static struct gsys_job_message messages[sizeof(ids) / sizeof(ids[0])];
    int worker = 0;

    (void)state;

    /* The worker is the last thread that was created. */
    for (int i = 1; i < 200; ++i)
    {
        char name[16];
        HANDLE semaphore;

        snprintf(name, sizeof(name), "SM%08x", (unsigned int)(test_gsys_Thread() + i));
        semaphore = OpenSemaphoreA(SYNCHRONIZE, FALSE, name);

        if (semaphore != NULL)
        {
            worker = test_gsys_Thread() + i;
            CloseHandle(semaphore);
        }
    }

    assert_int_not_equal(worker, 0);

    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
    {
        messages[i].id = ids[i];
        assert_int_equal(gsys_SendMsg_588B90(test_gsys_Thread(), worker, &messages[i], 0), 1);
        assert_int_equal(load("small", 0), 0);
        assert_int_equal(get_data(0, 0, 4), 0);
        assert_int_equal(unload(0), 1);
    }
}

/* Registering a package reads the same file as the worker. */
static void test_gsys_RegisterResource_does_not_disturb_a_read(void **state)
{
    static struct gsys_job_message message;
    int wrong = 0;

    (void)state;
    assert_int_equal(load("large", 0), 0);

    for (int i = 0; i < 20000; ++i)
    {
        int package;

        memset(g_buffer, 0, TEST_LARGE_SIZE);
        assert_int_equal(get_data_async(&message, 0, 0, TEST_LARGE_SIZE), 0);
        package = gsys_RegisterResource_586B90("other");
        assert_int_equal(package, 1);
        assert_ptr_equal(take_reply(), &message);
        wrong += message.result != 0 || memcmp(g_buffer, g_large, TEST_LARGE_SIZE) != 0;
        assert_int_equal(gsys_UnregisterResource_586D40((unsigned int)package), 1);
    }

    assert_int_equal(wrong, 0);
}

static DWORD WINAPI unregister_all(LPVOID parameter)
{
    (void)parameter;
    return (DWORD)gsys_UnregisterResource_586D40(0xFFFFFFFFu);
}

static DWORD WINAPI stop_manager(LPVOID parameter)
{
    (void)parameter;
    test_gsys_StopManager();
    return 1;
}

/* Starts @p routine while requests are under way. It waits for them, and their replies come. */
static void check_end_with_requests_under_way(LPTHREAD_START_ROUTINE routine)
{
    HANDLE thread;
    DWORD result = 0;

    assert_int_equal(load("large", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    send_request_that_holds_the_worker();
    assert_int_equal(load_async(new_message(), "small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_int_equal(get_data_async(new_message(), 0, 0, TEST_LARGE_SIZE), 0);
    thread = CreateThread(NULL, 0, routine, NULL, 0, NULL);
    assert_non_null(thread);
    assert_int_equal(WaitForSingleObject(thread, 50), WAIT_TIMEOUT);
    let_worker_go_on();
    assert_int_equal(WaitForSingleObject(thread, 4000), WAIT_OBJECT_0);
    assert_true(GetExitCodeThread(thread, &result));
    CloseHandle(thread);
    assert_int_equal(result, 1);
    assert_reply(0, -1);
    assert_reply(1, 1);
    assert_reply(2, 0);
    assert_large_data(0, TEST_LARGE_SIZE);
}

static void test_gsys_UnregisterResource_waits_for_requests_under_way(void **state)
{
    (void)state;
    check_end_with_requests_under_way(unregister_all);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(get_data(1, 0, 4), 1);
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_int_equal(load("small", 0), 0);
}

static void test_gsys_ShutdownResourceManager_finishes_requests_under_way(void **state)
{
    (void)state;
    check_end_with_requests_under_way(stop_manager);
    assert_true(test_gsys_StartManager());
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_int_equal(load("small", 0), 0);
}

/* Raises the message semaphore of the worker as far as it goes, so that the engine cannot raise it for a message. */
static void raise_worker_semaphore(void)
{
    HANDLE semaphore = NULL;
    int i;

    /* The worker is the only thread created after that of the test. Every start gives it another number. */
    for (i = 1; i < 200 && semaphore == NULL; ++i)
    {
        char name[16];

        snprintf(name, sizeof(name), "SM%08x", (unsigned int)(test_gsys_Thread() + i));
        semaphore = OpenSemaphoreA(SEMAPHORE_MODIFY_STATE, FALSE, name);
    }

    assert_non_null(semaphore);

    while (ReleaseSemaphore(semaphore, 1, NULL))
    {
    }

    CloseHandle(semaphore);
}

static DWORD WINAPI let_worker_go_on_later(LPVOID parameter)
{
    (void)parameter;
    Sleep(200);
    let_worker_go_on();
    return 0;
}

/* The stop message does not get into the queue at first. The shutdown tries again and does not terminate the worker, so
 * the request under way gets its reply. */
static void test_gsys_ShutdownResourceManager_repeats_its_message(void **state)
{
    HANDLE thread;

    (void)state;
    send_request_that_holds_the_worker();
    raise_worker_semaphore();
    thread = CreateThread(NULL, 0, let_worker_go_on_later, NULL, 0, NULL);
    assert_non_null(thread);
    test_gsys_StopManager();
    assert_int_equal(WaitForSingleObject(thread, 5000), WAIT_OBJECT_0);
    CloseHandle(thread);
    assert_reply(0, -1);
}

/* The worker does not go on, so the shutdown terminates it after 5 seconds. */
static void test_gsys_ShutdownResourceManager_ends_a_worker_that_hangs(void **state)
{
    (void)state;
    send_request_that_holds_the_worker();
    assert_int_equal(load_async(new_message(), "small", 0), -1);
    test_gsys_StopManager();
    test_gsys_UnlockData();
    gsys_SetLogSink(NULL);
    assert_true(test_gsys_StartManager());
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "abcd", 4);

    /* The places kept for the lost replies are free again. */
    for (int i = 0; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        g_message_count = i;
        assert_int_equal(get_data_async(new_message(), 0, 0, 4), 0);
        assert_true(test_gsys_WaitReplies(i + 1));
    }

    for (int i = 0; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_reply(i, 0);
    }
}

/* A request the worker is not told about is not sent. */
static void test_gsys_request_without_signal_fails(void **state)
{
    struct gsys_job_message rest = {0};

    (void)state;
    assert_int_equal(load("small", 0), 0);
    send_request_that_holds_the_worker();
    raise_worker_semaphore();

    /* More often than there are messages: each is free again. */
    for (int i = 0; i < 2 * GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_int_equal(load_async(&rest, "small", 0), 0);
        assert_int_equal(get_data_async(&rest, 0, 0, 4), 1);
        assert_int_equal(load("small", 0), -1);
    }

    assert_int_equal(rest.id, 0);
    let_worker_go_on();
    assert_reply(0, -1);
}

#define TEST_HELD_WORKER(test) cmocka_unit_test_setup_teardown(test, setup_held_worker, restart_manager)

int main(void)
{
    const struct CMUnitTest gsys_load_tests[] = {
        cmocka_unit_test_setup(test_gsys_LoadResource_gives_handles_in_order, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_finds_the_file_in_all_packages, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_uses_the_cache_on_request, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_uses_the_cache_when_the_entry_asks, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_without_cache_does_not_read, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_into_the_cache_fails, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_file_outside_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_negative_size_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_packed_file_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_packed_file_larger_than_its_block_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_has_16_handles, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_missing_file_returns_minus_1, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_read_error_gives_back_handle_and_cache, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_full_cache_gives_back_handle, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_reads_parts_from_the_file, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_reads_parts_from_the_cache, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_handles_do_not_mix, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_unreadable_archive_fails, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_bad_handle_fails, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_range_outside_the_file_fails, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_range_outside_the_cached_file_fails, register_package),
        cmocka_unit_test_setup(test_gsys_UnloadResource_frees_the_handle_and_the_cache, register_package),
        cmocka_unit_test_setup(test_gsys_UnloadResource_bad_handle_fails, register_package),
        cmocka_unit_test_setup(test_gsys_calls_from_an_unknown_thread_fail, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_loads_the_whole_file, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_finds_the_file_in_all_packages, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_size_may_be_left_out, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_passes_the_flags_on, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_tells_why_it_failed, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_read_error_keeps_nothing, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_without_memory, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_without_a_free_handle, register_package),
        cmocka_unit_test_setup(test_gsys_LoadFile_reasons_have_a_text, register_package),
        cmocka_unit_test_setup(test_gsys_UnregisterResource_frees_handles_and_cache, register_package),
        cmocka_unit_test_setup(test_gsys_ReadFile_reads_as_the_game_does, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_async_replies_with_the_handle, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_async_into_the_cache, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_async_failed_load_replies_with_minus_1, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_async_refused_file_replies_with_minus_1, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_async_missing_file_sends_nothing, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_async_reads_from_the_file, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_async_copies_from_the_cache_in_steps, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_async_failed_read_replies_with_1, register_package),
        cmocka_unit_test_setup(test_gsys_async_replies_stay_in_the_queue_in_order, register_package),
        cmocka_unit_test_setup(test_gsys_async_and_synchronous_calls_take_turns, register_package),
        cmocka_unit_test_setup(test_gsys_async_request_that_is_not_sent_fails, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_async_range_outside_the_file_replies_with_1, register_package),
        cmocka_unit_test_setup(test_gsys_replies_not_taken_fill_the_queue, register_package),
        cmocka_unit_test_setup(test_gsys_requests_in_every_mixture, register_package),
        cmocka_unit_test_setup(test_gsys_message_that_is_no_request_is_dropped, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_does_not_disturb_a_read, register_package),
        TEST_HELD_WORKER(test_gsys_several_requests_under_way_are_all_done),
        TEST_HELD_WORKER(test_gsys_synchronous_call_waits_for_requests_under_way),
        TEST_HELD_WORKER(test_gsys_full_job_queue_fails),
        TEST_HELD_WORKER(test_gsys_UnregisterResource_waits_for_requests_under_way),
        TEST_HELD_WORKER(test_gsys_ShutdownResourceManager_finishes_requests_under_way),
        TEST_HELD_WORKER(test_gsys_ShutdownResourceManager_repeats_its_message),
        TEST_HELD_WORKER(test_gsys_ShutdownResourceManager_ends_a_worker_that_hangs),
        TEST_HELD_WORKER(test_gsys_request_without_signal_fails),
    };

    return cmocka_run_group_tests(gsys_load_tests, group_setup, group_teardown);
}
