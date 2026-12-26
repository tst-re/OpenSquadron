/**
 * @file test_gsys_load.c
 * @brief Unit tests of the gsys library: loading, reading and unloading files, synchronously and asynchronously.
 *
 * The files of the package "pkg":
 * - "large": 10000 bytes, more than two of the 4 KB steps in which the worker copies from the cache;
 * - "small" and "next": 4 bytes each, one behind the other in the archive;
 * - "cached": the entry asks for the cache;
 * - "second_size": the entry uses its second size field, 3 of its 8 bytes;
 * - "packed", "packed_large", "outside", "negative": the archive refuses them.
 *
 * A test whose name ends in _known_fault pins down a fault of the engine, so that a change of it is noticed.
 *
 * Asynchronous requests go one at a time: with two under way the worker takes a message from an empty queue.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "gsys_test_session.h"

#include "gsys/cache.h"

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
static struct gsys_job_message g_messages[2];
static int g_message_count;
static int g_replies_under_way;

/* Setup */

static void build_archive(void)
{
    static struct test_gsys_package package;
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

    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "pkg", &package);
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

    /* A test that failed may have left replies, which the next synchronous call would take for its own. */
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

/* Known fault: 0 is also the first handle, so the caller cannot see that the file is missing. */
static void test_gsys_LoadResource_missing_file_returns_0_known_fault(void **state)
{
    (void)state;
    assert_int_equal(load("nothing", 0), 0);
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(load("nothing", 0), 0);
}

/* Known fault: a load that fails keeps its handle, and its cache block when it has one. */
static void test_gsys_LoadResource_failed_load_keeps_the_handle_known_fault(void **state)
{
    int i;

    (void)state;
    lock_archive();
    assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size - 32);
    assert_int_equal(load("small", 0), 1);

    for (i = 2; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    }

    /* No handle is left for a file that can be loaded. */
    test_gsys_UnlockData();
    assert_int_equal(load("small", 0), -1);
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

/* Known fault: an illegal or unused handle gives 0, the result of a successful read. */
static void test_gsys_GetData_bad_handle_returns_success_known_fault(void **state)
{
    (void)state;
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_int_equal(get_data(GSYS_RESOURCE_HANDLE_COUNT, 0, 4), 0);
    assert_int_equal(get_data(-1, 0, 4), 0);
    assert_int_equal(g_buffer[0], 0xEE);
}

/* Known fault: the length of the file is not checked. The read goes on into the next file of the archive. */
static void test_gsys_GetData_past_the_file_reads_the_next_known_fault(void **state)
{
    (void)state;
    assert_int_equal(load("small", 0), 0);
    assert_int_equal(get_data(0, 0, 20), 0);
    assert_memory_equal(g_buffer, "abcd\0\0\0\0\0\0\0\0\0\0\0\0wxyz", 20);
    assert_int_equal(get_data(0, 16, 4), 0);
    assert_memory_equal(g_buffer, "wxyz", 4);
}

/* Known fault: the same for a file in the cache. The read stays inside the 16 bytes of the block; what is behind the
 * file there is not set. */
static void test_gsys_GetData_past_the_cached_file_succeeds_known_fault(void **state)
{
    (void)state;
    assert_int_equal(load("small", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    assert_int_equal(get_data(0, 0, 16), 0);
    assert_memory_equal(g_buffer, "abcd", 4);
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

/* Known fault: an illegal or unused handle gives 1, the result of a successful unload. */
static void test_gsys_UnloadResource_bad_handle_returns_success_known_fault(void **state)
{
    (void)state;
    assert_int_equal(unload(0), 1);
    assert_int_equal(unload(GSYS_RESOURCE_HANDLE_COUNT), 1);
    assert_int_equal(unload(-1), 1);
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

/* The worker writes a result behind the 2 bytes the parameter points to, so it gets a whole message. */
static int load_async(struct gsys_job_message *message, const char *path, int16_t load_flags)
{
    int result = gsys_LoadResource_586E60(test_gsys_Thread(), &message->id, g_package_index, path, load_flags);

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
        cmocka_unit_test_setup(test_gsys_LoadResource_missing_file_returns_0_known_fault, register_package),
        cmocka_unit_test_setup(test_gsys_LoadResource_failed_load_keeps_the_handle_known_fault, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_reads_parts_from_the_file, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_reads_parts_from_the_cache, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_handles_do_not_mix, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_unreadable_archive_fails, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_bad_handle_returns_success_known_fault, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_past_the_file_reads_the_next_known_fault, register_package),
        cmocka_unit_test_setup(test_gsys_GetData_past_the_cached_file_succeeds_known_fault, register_package),
        cmocka_unit_test_setup(test_gsys_UnloadResource_frees_the_handle_and_the_cache, register_package),
        cmocka_unit_test_setup(test_gsys_UnloadResource_bad_handle_returns_success_known_fault, register_package),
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
    };

    return cmocka_run_group_tests(gsys_load_tests, group_setup, group_teardown);
}
