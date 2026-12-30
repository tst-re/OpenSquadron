/**
 * @file test_gsys_source.c
 * @brief Unit tests of the gsys library: sources of files that are asked before the archive.
 *
 * The archive has two packages:
 * - "pkg" in slot 0: "text" ("abcd"), "folder/inner" ("efgh"), "large" (10000 bytes);
 * - "other" in slot 1: "text" ("ijkl"), "readme" ("mnop").
 *
 * A test source keeps a list of files in memory. It counts what its finds gave and what was released; the teardown of
 * every test compares the two. Tests that need requests under way hold the worker inside the read of a source.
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
#include "gsys/source.h"

#define TEST_LARGE_SIZE 10000
#define TEST_HUGE_SIZE (TEST_CACHE_SIZE + 1000)
#define TEST_MAX_FILES 4
#define TEST_SOURCES (GSYS_SOURCE_COUNT + 1)
#define TEST_NO_RESULT 0x55555555
#define TEST_ID_PENDING 0xFFFF
#define TEST_WAIT_MS 5000

/* A file of a test source. */
struct test_file
{
    const char *package;
    const char *path;
    const void *data;
    int size;
    bool wants_cache;
    const char *origin;
    volatile LONG in_use; /* Finds without a release. */
};

struct test_source
{
    struct gsys_source source;
    struct test_file files[TEST_MAX_FILES];
    int file_count;
    bool fail_read;
    int growth;          /* Bytes added to the size of a file after every find. */
    bool hold_read;      /* The next read waits for g_go_on. */
    DWORD read_thread;   /* Thread of the last read. */
    volatile LONG asked; /* Calls of find. */
    volatile LONG found; /* Files that find gave. */
    volatile LONG released;
    volatile LONG reads;
    volatile LONG misuses; /* Reads and releases of a file that is not in use. */
};

static struct test_source g_sources[TEST_SOURCES];
static int g_source_count;
static struct test_gsys_archive g_archive;
static uint8_t g_large[TEST_LARGE_SIZE];
static uint8_t g_huge[TEST_HUGE_SIZE];
static uint8_t g_buffer[TEST_HUGE_SIZE + 16];
static int g_cache_free_size;
static HANDLE g_worker_is_held;
static HANDLE g_go_on;

/* The messages outlive the test that sends them, so a test that fails half way leaves nothing the worker writes to. */
static struct gsys_job_message g_messages[GSYS_RESOURCE_JOB_MSG_COUNT + 1];
static int g_message_count;
static int g_replies_under_way;

/* Test source */

static bool find_file(void *context, const char *package, const char *path, struct gsys_source_file *file)
{
    struct test_source *source = context;

    InterlockedIncrement(&source->asked);

    for (int i = 0; i < source->file_count; ++i)
    {
        struct test_file *candidate = &source->files[i];

        if (strcmp(candidate->package, package) == 0 && strcmp(candidate->path, path) == 0)
        {
            file->file = candidate;
            file->size = candidate->size;
            candidate->size += source->growth;
            file->wantsCache = candidate->wants_cache;
            file->origin = candidate->origin;
            InterlockedIncrement(&candidate->in_use);
            InterlockedIncrement(&source->found);
            return true;
        }
    }

    return false;
}

static bool read_file(void *context, void *file, int offset, int size, void *buffer)
{
    struct test_source *source = context;
    const struct test_file *test_file = file;

    source->read_thread = GetCurrentThreadId();
    InterlockedIncrement(&source->reads);

    if (test_file->in_use <= 0)
    {
        InterlockedIncrement(&source->misuses);
    }

    if (source->hold_read)
    {
        source->hold_read = false;
        SetEvent(g_worker_is_held);
        WaitForSingleObject(g_go_on, INFINITE);
    }

    if (source->fail_read || offset < 0 || size < 0 || offset + size > test_file->size)
    {
        return false;
    }

    memcpy(buffer, (const uint8_t *)test_file->data + offset, (size_t)size);

    return true;
}

static void release_file(void *context, void *file)
{
    struct test_source *source = context;

    /* The value is the one find gave. */
    if (file >= (void *)&source->files[0] && file < (void *)&source->files[TEST_MAX_FILES])
    {
        InterlockedIncrement(&source->released);

        if (InterlockedDecrement(&((struct test_file *)file)->in_use) >= 0)
        {
            return;
        }
    }

    InterlockedIncrement(&source->misuses);
}

static struct test_source *new_source(void)
{
    struct test_source *source = &g_sources[g_source_count++];

    memset(source, 0, sizeof(*source));
    source->source.name = "test";
    source->source.context = source;
    source->source.find = find_file;
    source->source.read = read_file;
    source->source.release = release_file;

    return source;
}

static struct test_file *add_file(struct test_source *source, const char *package, const char *path, const void *data,
                                  int size)
{
    struct test_file *file = &source->files[source->file_count++];

    file->package = package;
    file->path = path;
    file->data = data;
    file->size = size;

    return file;
}

/* An installed source with one file. */
static struct test_source *install(int priority, const char *package, const char *path, const char *text)
{
    struct test_source *source = new_source();

    add_file(source, package, path, text, (int)strlen(text));
    assert_true(gsys_AddSource(&source->source, priority));

    return source;
}

/* Setup */

static void build_archive(void)
{
    static struct test_gsys_package package;
    static struct test_gsys_package other;
    struct gsys_resource_entry *folder;

    for (int i = 0; i < TEST_LARGE_SIZE; ++i)
    {
        g_large[i] = (uint8_t)(i * 7 + i / 251);
    }

    for (int i = 0; i < TEST_HUGE_SIZE; ++i)
    {
        g_huge[i] = (uint8_t)(i * 5 + i / 253);
    }

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "text", "abcd", 4);
    folder = test_gsys_OpenDirectory(&package, "folder");
    test_gsys_AddFile(&package, "inner", "efgh", 4);
    test_gsys_CloseDirectory(&package, folder);
    test_gsys_AddFile(&package, "large", g_large, TEST_LARGE_SIZE);

    test_gsys_InitPackage(&other);
    test_gsys_AddFile(&other, "text", "ijkl", 4);
    test_gsys_AddFile(&other, "readme", "mnop", 4);

    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "pkg", &package);
    test_gsys_AddPackage(&g_archive, "other", &other);
}

static int group_setup(void **state)
{
    (void)state;
    build_archive();
    g_worker_is_held = CreateEventA(NULL, TRUE, FALSE, NULL);
    g_go_on = CreateEventA(NULL, TRUE, FALSE, NULL);

    if (g_worker_is_held == NULL || g_go_on == NULL || !test_gsys_StartSession() ||
        !test_gsys_WriteArchive(&g_archive) || !test_gsys_StartManager())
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
    CloseHandle(g_worker_is_held);
    CloseHandle(g_go_on);

    return 0;
}

static int register_packages(void **state)
{
    (void)state;
    g_source_count = 0;
    g_message_count = 0;
    g_replies_under_way = 0;
    ResetEvent(g_worker_is_held);
    ResetEvent(g_go_on);
    memset(g_buffer, 0xEE, sizeof(g_buffer));

    if (gsys_RegisterResource_586B90("pkg") != 0 || gsys_RegisterResource_586B90("other") != 1)
    {
        return -1;
    }

    g_cache_free_size = gsys_GetCacheFreeSize_6E03D8();

    return 0;
}

static struct gsys_job_message *take_reply(void)
{
    struct gsys_job_message *message = test_gsys_TakeReply();

    g_replies_under_way -= message != NULL;

    return message;
}

/* Removes everything and checks that each file a find gave was released once. */
static int check_balance(void **state)
{
    int failures = 0;

    (void)state;
    SetEvent(g_go_on);
    gsys_SetLogSink(NULL);

    while (g_replies_under_way > 0 && take_reply() != NULL)
    {
    }

    gsys_UnregisterResource_586D40(0xFFFFFFFFu);

    for (int i = 0; i < g_source_count; ++i)
    {
        /* Those a test removed itself give false. */
        gsys_RemoveSource(&g_sources[i].source);

        if (g_sources[i].found != g_sources[i].released || g_sources[i].misuses != 0)
        {
            print_error("source %d: %ld files found, %ld released, %ld used after the release\n", i, g_sources[i].found,
                        g_sources[i].released, g_sources[i].misuses);
            ++failures;
        }
    }

    return failures;
}

/* Calls */

static int load(int package, const char *path, int16_t load_flags)
{
    return gsys_LoadResource_586E60(test_gsys_Thread(), NULL, package, path, load_flags);
}

static int get_data(int handle, int offset, int size)
{
    return gsys_GetData_587500(test_gsys_Thread(), NULL, (unsigned int)handle, offset, size, g_buffer);
}

static int unload(int handle)
{
    return gsys_UnloadResource_5872D0(test_gsys_Thread(), handle);
}

static struct gsys_job_message *new_message(void)
{
    struct gsys_job_message *message = &g_messages[g_message_count++];

    memset(message, 0, sizeof(*message));
    message->result = TEST_NO_RESULT;

    return message;
}

static int load_async(int package, const char *path, int16_t load_flags)
{
    struct gsys_job_message *message = new_message();
    int result = gsys_LoadResource_586E60(test_gsys_Thread(), message, package, path, load_flags);

    g_replies_under_way += message->id == TEST_ID_PENDING;

    return result;
}

static int get_data_async(int handle, int offset, int size)
{
    struct gsys_job_message *message = new_message();
    int result = gsys_GetData_587500(test_gsys_Thread(), message, (unsigned int)handle, offset, size, g_buffer);

    g_replies_under_way += message->id == TEST_ID_PENDING;

    return result;
}

static void assert_reply(int index, int result)
{
    assert_ptr_equal(take_reply(), &g_messages[index]);
    assert_int_equal(g_messages[index].result, result);
}

/* Reads a file whole and in parts. */
static void assert_loaded_file(int package, const char *path, int16_t load_flags, const void *data, int size)
{
    int handle = load(package, path, load_flags);

    assert_int_in_range(handle, 0, GSYS_RESOURCE_HANDLE_COUNT - 1);
    memset(g_buffer, 0xEE, sizeof(g_buffer));
    assert_int_equal(get_data(handle, 0, size), 0);
    assert_memory_equal(g_buffer, data, size);
    assert_int_equal(g_buffer[size], 0xEE);

    assert_int_equal(get_data(handle, size - 2, 2), 0);
    assert_memory_equal(g_buffer, (const uint8_t *)data + size - 2, 2);
    assert_int_equal(get_data(handle, size, 0), 0);
    assert_int_equal(get_data(handle, size, 1), 1);
    assert_int_equal(get_data(handle, -1, 1), 1);
    assert_int_equal(unload(handle), 1);
}

/* Counts the lines of the log that have a text. */

static const char *g_log_text;
static volatile LONG g_log_lines;

static void count_lines(const char *text)
{
    if (strstr(text, g_log_text) != NULL)
    {
        InterlockedIncrement(&g_log_lines);
    }
}

static void start_counting_lines(const char *text)
{
    g_log_text = text;
    g_log_lines = 0;
    gsys_SetLogSink(count_lines);
}

/* Everything a caller can learn about a file: type, both lengths and the content, read from the file and the cache. */
static void assert_file(int package, const char *path, const void *data, int size)
{
    assert_int_equal(gsys_GetResourceType_587390(package, path), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_587480(package, path), size);
    assert_int_equal(gsys_GetResourceLength_5873F0(package, path), size);
    assert_loaded_file(package, path, 0, data, size);
    assert_loaded_file(package, path, GSYS_LOAD_PRELOAD_INTO_CACHE, data, size);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
}

static void assert_text(int package, const char *path, const char *text)
{
    assert_file(package, path, text, (int)strlen(text));
}

static void assert_missing(int package, const char *path)
{
    assert_int_equal(gsys_GetResourceType_587390(package, path), GSYS_RESOURCE_TYPE_MISSING);
    assert_int_equal(gsys_GetResourceLength_587480(package, path), 0);
    assert_int_equal(load(package, path, 0), -1);
}

/* Replace and add */

static void test_gsys_source_replaces_a_file_with_a_shorter_one(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "xyz");

    (void)state;
    assert_text(0, "text", "xyz");
    assert_text(-1, "text", "xyz");

    /* The worker reads, as from the archive. */
    assert_int_not_equal(source->read_thread, GetCurrentThreadId());

    /* The other files are those of the archive. */
    assert_text(0, "folder/inner", "efgh");
    assert_text(1, "text", "ijkl");
}

static void test_gsys_source_replaces_a_file_with_a_longer_one(void **state)
{
    struct test_source *source = install(0, "pkg", "folder/inner", "a longer text");

    (void)state;

    /* More than two of the steps of 4 KB in which the worker copies from the cache. */
    add_file(source, "pkg", "text", g_large, TEST_LARGE_SIZE);
    assert_text(0, "folder/inner", "a longer text");
    assert_file(0, "text", g_large, TEST_LARGE_SIZE);
    assert_file(-1, "text", g_large, TEST_LARGE_SIZE);
}

static void test_gsys_source_adds_files(void **state)
{
    struct test_source *source = install(0, "pkg", "added", "new file");

    (void)state;
    add_file(source, "pkg", "no_folder/deeper/added", "in a folder", 11);
    add_file(source, "other", "only_other", "second", 6);

    assert_text(0, "added", "new file");
    assert_text(-1, "added", "new file");
    assert_text(0, "no_folder/deeper/added", "in a folder");
    assert_text(-1, "no_folder/deeper/added", "in a folder");
    assert_text(1, "only_other", "second");
    assert_text(-1, "only_other", "second");

    assert_missing(1, "added");
    assert_missing(0, "only_other");
}

static void test_gsys_source_name_that_differs_in_case_is_another_file(void **state)
{
    struct test_source *source = install(0, "pkg", "TEXT", "upper");

    (void)state;
    add_file(source, "PKG", "text", "upper", 5);
    assert_text(0, "text", "abcd");
    assert_text(0, "TEXT", "upper");
}

static void test_gsys_source_file_at_the_path_of_a_folder(void **state)
{
    (void)state;
    assert_missing(0, "folder");
    install(0, "pkg", "folder", "a file");
    assert_text(0, "folder", "a file");
    assert_text(0, "folder/inner", "efgh");
}

static void test_gsys_source_empty_file(void **state)
{
    struct test_source *source = new_source();
    int handle;

    (void)state;
    add_file(source, "pkg", "text", "", 0);
    assert_true(gsys_AddSource(&source->source, 0));
    assert_int_equal(gsys_GetResourceType_587390(0, "text"), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_587480(0, "text"), 0);
    handle = load(0, "text", 0);
    assert_int_equal(handle, 0);
    assert_int_equal(get_data(handle, 0, 0), 0);
    assert_int_equal(get_data(handle, 0, 1), 1);
    assert_int_equal(unload(handle), 1);
}

/* The archive refuses these before it looks for a file, so a source is not asked. */
static void test_gsys_source_is_not_asked_for_a_bad_package_or_path(void **state)
{
    struct test_source *source = install(0, "pkg", "/text", "slash");

    (void)state;
    add_file(source, "pkg", "", "empty", 5);
    assert_missing(0, "/text");
    assert_missing(-1, "/text");
    assert_missing(0, "");
    assert_missing(2, "text");
    assert_missing(GSYS_RESOURCE_PACKAGE_COUNT, "text");
    assert_missing(-2, "text");
    assert_int_equal(source->asked, 0);
}

/* gsys_FindResource_586FF0 gives an entry of the archive. */
static void test_gsys_FindResource_does_not_ask_the_sources(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "xyz");
    int index = -1;

    (void)state;
    assert_int_equal(gsys_FindResource_586FF0(&index, "text", 1)->data_size, 4);
    assert_int_equal(source->asked, 0);
}

/* Packages and priorities */

static void test_gsys_source_all_packages_before_the_archive(void **state)
{
    int handle;

    (void)state;
    install(0, "other", "text", "source");

    /* The archive has the file in the first package, too. */
    assert_text(-1, "text", "source");
    assert_text(0, "text", "abcd");

    /* The handle belongs to the package the source found the file in. */
    handle = load(-1, "text", GSYS_LOAD_PRELOAD_INTO_CACHE);
    assert_int_equal(handle, 0);
    assert_int_equal(load(0, "text", 0), 1);
    assert_int_equal(gsys_UnregisterResource_586D40(1), 1);
    assert_int_equal(get_data(handle, 0, 1), 1);
    assert_int_equal(get_data(1, 0, 4), 0);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);

    /* Without the package its files are gone. */
    assert_text(-1, "text", "abcd");
}

static void test_gsys_source_priority_counts_more_than_the_package(void **state)
{
    (void)state;
    install(1, "pkg", "text", "low");
    install(2, "other", "text", "high");
    assert_text(-1, "text", "high");
    assert_text(0, "text", "low");
}

static void test_gsys_source_priority_decides_in_every_order(void **state)
{
    static const int orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    static const char *const texts[3] = {"lowest", "middle one", "top"};
    static const int priorities[3] = {-5, 0, 7};
    struct test_source *sources[3];

    (void)state;

    for (int i = 0; i < 3; ++i)
    {
        sources[i] = new_source();
        add_file(sources[i], "pkg", "text", texts[i], (int)strlen(texts[i]));
    }

    for (int order = 0; order < 6; ++order)
    {
        for (int i = 0; i < 3; ++i)
        {
            int index = orders[order][i];

            assert_true(gsys_AddSource(&sources[index]->source, priorities[index]));
        }

        /* Each one that is removed uncovers the next. */
        for (int i = 2; i >= 0; --i)
        {
            assert_text(0, "text", texts[i]);
            assert_true(gsys_RemoveSource(&sources[i]->source));
        }

        assert_text(0, "text", "abcd");

        /* One that is not on top can be removed, too. */
        assert_true(gsys_AddSource(&sources[orders[order][0]]->source, priorities[orders[order][0]]));
        assert_true(gsys_AddSource(&sources[orders[order][1]]->source, priorities[orders[order][1]]));
        assert_true(gsys_RemoveSource(&sources[orders[order][0]]->source));
        assert_text(0, "text", texts[orders[order][1]]);
        assert_true(gsys_RemoveSource(&sources[orders[order][1]]->source));
    }
}

static void test_gsys_source_same_priority_first_one_wins(void **state)
{
    struct test_source *first = install(3, "pkg", "text", "first");

    (void)state;
    install(3, "pkg", "text", "second");
    install(3, "pkg", "text", "third");
    assert_text(0, "text", "first");
    assert_true(gsys_RemoveSource(&first->source));
    assert_text(0, "text", "second");
    assert_true(gsys_AddSource(&first->source, 3));
    assert_text(0, "text", "second");
}

/* Install and remove */

static void test_gsys_AddSource_refuses(void **state)
{
    struct test_source *source = new_source();
    struct gsys_source complete = source->source;

    (void)state;
    assert_false(gsys_AddSource(NULL, 0));
    source->source.name = NULL;
    assert_false(gsys_AddSource(&source->source, 0));
    source->source = complete;
    source->source.find = NULL;
    assert_false(gsys_AddSource(&source->source, 0));
    source->source = complete;
    source->source.read = NULL;
    assert_false(gsys_AddSource(&source->source, 0));
    source->source = complete;
    source->source.release = NULL;
    assert_false(gsys_AddSource(&source->source, 0));
    source->source = complete;
    assert_true(gsys_AddSource(&source->source, 0));
    assert_false(gsys_AddSource(&source->source, 1));
}

static void test_gsys_AddSource_has_room_for_16(void **state)
{
    struct test_source *last;

    (void)state;

    for (int i = 0; i < GSYS_SOURCE_COUNT; ++i)
    {
        install(i, "pkg", "text", i == GSYS_SOURCE_COUNT - 1 ? "top" : "below");
    }

    last = new_source();
    assert_false(gsys_AddSource(&last->source, 100));
    assert_text(0, "text", "top");
    assert_true(gsys_RemoveSource(&g_sources[0].source));
    assert_true(gsys_AddSource(&last->source, 100));
}

static void test_gsys_RemoveSource_refuses(void **state)
{
    struct test_source *source = new_source();

    (void)state;
    assert_false(gsys_RemoveSource(NULL));
    assert_false(gsys_RemoveSource(&source->source));
    assert_true(gsys_AddSource(&source->source, 0));
    assert_true(gsys_RemoveSource(&source->source));
    assert_false(gsys_RemoveSource(&source->source));
}

static void test_gsys_RemoveSource_frees_its_handles_only(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    install(1, "pkg", "added", "stays");
    assert_int_equal(load(0, "text", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    assert_int_equal(load(0, "added", 0), 1);
    assert_int_equal(load(0, "folder/inner", 0), 2);
    assert_int_equal(load(0, "text", 0), 3);
    assert_true(gsys_RemoveSource(&source->source));
    assert_int_equal(source->found, source->released);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(get_data(0, 0, 1), 1);
    assert_int_equal(get_data(3, 0, 1), 1);
    assert_int_equal(get_data(1, 0, 5), 0);
    assert_memory_equal(g_buffer, "stays", 5);
    assert_int_equal(get_data(2, 0, 4), 0);
    assert_memory_equal(g_buffer, "efgh", 4);
    assert_text(0, "text", "abcd");
}

/* A file that is loaded stays what it is when a source is added. */
static void test_gsys_AddSource_leaves_loaded_files(void **state)
{
    (void)state;
    assert_int_equal(load(0, "text", 0), 0);
    install(0, "pkg", "text", "low");
    assert_int_equal(load(0, "text", 0), 1);
    install(1, "pkg", "text", "high");
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "abcd", 4);
    assert_int_equal(get_data(1, 0, 3), 0);
    assert_memory_equal(g_buffer, "low", 3);
}

static void test_gsys_sources_end_with_the_manager(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "xyz");

    (void)state;
    assert_int_equal(load(0, "text", GSYS_LOAD_PRELOAD_INTO_CACHE), 0);
    assert_int_equal(load(0, "text", 0), 1);
    test_gsys_StopManager();
    assert_int_equal(source->found, source->released);
    assert_false(gsys_AddSource(&source->source, 0));
    assert_false(gsys_RemoveSource(&source->source));
    assert_true(test_gsys_StartManager());
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_text(0, "text", "abcd");
    assert_true(gsys_AddSource(&source->source, 0));
    assert_text(0, "text", "xyz");
}

/* Cache */

static void test_gsys_source_file_that_wants_the_cache(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "cached");

    (void)state;
    source->files[0].wants_cache = true;
    assert_int_equal(load(0, "text", 0), 0);
    assert_true(gsys_GetCacheFreeSize_6E03D8() < g_cache_free_size);
    assert_int_equal(get_data(0, 0, 6), 0);
    assert_memory_equal(g_buffer, "cached", 6);
    assert_int_equal(get_data(0, 2, 2), 0);
    assert_int_equal(source->reads, 1);
    assert_int_equal(unload(0), 1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
}

static void test_gsys_source_file_larger_than_the_cache(void **state)
{
    struct test_source *source = new_source();

    (void)state;
    add_file(source, "pkg", "text", g_huge, TEST_HUGE_SIZE);
    assert_true(gsys_AddSource(&source->source, 0));
    assert_loaded_file(0, "text", 0, g_huge, TEST_HUGE_SIZE);
    assert_int_equal(load(0, "text", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    source->files[0].wants_cache = true;
    assert_int_equal(load(0, "text", 0), -1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
}

/* Errors */

static void test_gsys_source_negative_size_asks_the_next(void **state)
{
    struct test_source *source = install(2, "pkg", "text", "xyz");

    (void)state;
    source->files[0].size = -1;
    start_counting_lines("negative size");
    assert_int_equal(gsys_GetResourceLength_587480(0, "text"), 4);
    assert_int_equal(g_log_lines, 1);
    gsys_SetLogSink(NULL);
    assert_text(0, "text", "abcd");
    assert_true(source->found > 0);
    install(1, "pkg", "text", "next one");
    assert_text(0, "text", "next one");
}

/* There is no fallback after find: the caller has the memory for the size it was told. */
static void test_gsys_source_failed_read(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    source->fail_read = true;
    assert_int_equal(load(0, "text", 0), 0);
    assert_int_equal(get_data(0, 0, 4), 1);
    assert_int_equal(get_data_async(0, 0, 4), 0);
    assert_reply(0, 1);

    /* A failed load keeps no handle and no cache. */
    for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT + 1; ++i)
    {
        assert_int_equal(load(0, "text", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    }

    assert_int_equal(load_async(0, "text", GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_reply(1, -1);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_int_equal(source->found - source->released, 1);

    /* The handle works again once the source does. */
    source->fail_read = false;
    assert_int_equal(get_data(0, 0, 4), 0);
    assert_memory_equal(g_buffer, "wxyz", 4);
}

static void test_gsys_source_load_without_a_free_handle(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;

    for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        assert_int_equal(load(0, "text", 0), i);
    }

    assert_int_equal(load(0, "text", 0), -1);
    assert_int_equal(source->found - source->released, GSYS_RESOURCE_HANDLE_COUNT);
}

static void test_gsys_source_load_from_an_unknown_thread(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    assert_int_equal(gsys_LoadResource_586E60(9999, NULL, 0, "text", 0), -1);
    assert_int_equal(gsys_LoadResource_586E60(9999, new_message(), 0, "text", 0), 0);
    assert_int_equal(source->found, 2);
    assert_int_equal(source->released, 2);
    assert_text(0, "text", "wxyz");
}

/* Log */

static void test_gsys_source_is_named_in_the_log_by_a_load_only(void **state)
{
    (void)state;

    /* Without a source the log does not know of them. */
    start_counting_lines(" source \"");
    assert_text(0, "text", "abcd");
    assert_missing(0, "nothing");
    assert_int_equal(g_log_lines, 0);

    install(0, "pkg", "text", "wxyz");
    start_counting_lines("source \"test\"");
    assert_int_equal(gsys_GetResourceType_587390(0, "text"), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_587480(0, "text"), 4);
    assert_int_equal(load(0, "folder/inner", 0), 0);
    assert_int_equal(g_log_lines, 0);
    assert_int_equal(load(0, "text", 0), 1);
    assert_int_equal(get_data(1, 0, 4), 0);
    assert_int_equal(g_log_lines, 1);
}

/* The whole line: a file without an origin leaves nothing of it. */
static void test_gsys_source_origin_is_in_the_log_line_of_a_load(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    start_counting_lines("gsys_LoadResource(): \"text\" (0) comes from source \"test\".\n");
    assert_int_equal(load(0, "text", 0), 0);
    assert_int_equal(g_log_lines, 1);

    source->files[0].origin = "a folder";
    start_counting_lines("gsys_LoadResource(): \"text\" (0) comes from source \"test\", \"a folder\".\n");
    assert_int_equal(load(0, "text", 0), 1);
    assert_int_equal(g_log_lines, 1);
}

/* Requests under way. The worker is held inside the read of a source. */

static void hold_worker(struct test_source *source, const char *path)
{
    source->hold_read = true;
    assert_int_equal(load_async(0, path, GSYS_LOAD_PRELOAD_INTO_CACHE), -1);
    assert_int_equal(WaitForSingleObject(g_worker_is_held, TEST_WAIT_MS), WAIT_OBJECT_0);
}

static void test_gsys_source_load_without_a_free_message(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    hold_worker(source, "text");

    for (int i = 1; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_int_equal(load_async(0, "text", 0), -1);
    }

    assert_int_equal(load_async(0, "text", 0), 0);
    assert_int_equal(load(0, "text", 0), -1);
    assert_int_equal(source->found - source->released, GSYS_RESOURCE_JOB_MSG_COUNT);

    /* Type and length do not wait for the worker. */
    assert_int_equal(gsys_GetResourceLength_587480(0, "text"), 4);
    SetEvent(g_go_on);

    for (int i = 0; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        assert_reply(i, i);
    }
}

/* A read is sent to a handle whose load then fails. */
static void test_gsys_source_read_behind_a_load_that_fails(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    source->fail_read = true;
    hold_worker(source, "text");
    assert_int_equal(get_data_async(0, 0, 4), 0);
    SetEvent(g_go_on);
    assert_reply(0, -1);
    assert_reply(1, 1);
    assert_int_equal(source->reads, 1);
    assert_int_equal(load(0, "folder/inner", 0), 0);
}

static DWORD WINAPI remove_source(LPVOID parameter)
{
    return gsys_RemoveSource(parameter);
}

static DWORD WINAPI unregister_package(LPVOID parameter)
{
    return (DWORD)gsys_UnregisterResource_586D40((unsigned int)(uintptr_t)parameter);
}

static DWORD WINAPI stop_manager(LPVOID parameter)
{
    (void)parameter;
    test_gsys_StopManager();
    return 1;
}

/* Runs a routine that has to wait for the requests under way, and lets the worker go on. */
static void run_while_worker_is_held(LPTHREAD_START_ROUTINE routine, void *parameter)
{
    HANDLE thread = CreateThread(NULL, 0, routine, parameter, 0, NULL);
    DWORD result = 0;

    assert_non_null(thread);
    assert_int_equal(WaitForSingleObject(thread, 50), WAIT_TIMEOUT);
    SetEvent(g_go_on);
    assert_int_equal(WaitForSingleObject(thread, TEST_WAIT_MS), WAIT_OBJECT_0);
    assert_true(GetExitCodeThread(thread, &result));
    CloseHandle(thread);
    assert_int_equal(result, 1);
}

static void test_gsys_RemoveSource_waits_for_requests_under_way(void **state)
{
    struct test_source *removed = install(1, "pkg", "text", "wxyz");
    struct test_source *other = install(0, "pkg", "added", "stays");

    (void)state;
    hold_worker(removed, "text");
    assert_int_equal(load_async(0, "added", 0), -1);
    assert_int_equal(load_async(0, "text", 0), -1);
    assert_int_equal(load_async(0, "folder/inner", 0), -1);
    assert_int_equal(get_data_async(1, 0, 5), 1);
    run_while_worker_is_held(remove_source, &removed->source);

    /* The replies come, but the handles of the source are gone. */
    assert_reply(0, 0);
    assert_reply(1, 1);
    assert_reply(2, 2);
    assert_reply(3, 3);
    assert_int_equal(removed->found, removed->released);
    assert_int_equal(other->found - other->released, 1);
    assert_int_equal(get_data(0, 0, 1), 1);
    assert_int_equal(get_data(2, 0, 1), 1);
    assert_int_equal(get_data(1, 0, 5), 0);
    assert_memory_equal(g_buffer, "stays", 5);
    assert_int_equal(get_data(3, 0, 4), 0);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), g_cache_free_size);
    assert_text(0, "text", "abcd");
}

static void test_gsys_RemoveSource_waits_for_a_read_of_another_source(void **state)
{
    struct test_source *busy = install(1, "pkg", "text", "wxyz");
    struct test_source *removed = install(0, "pkg", "added", "goes");

    (void)state;
    assert_int_equal(load(0, "added", 0), 0);
    hold_worker(busy, "text");
    assert_int_equal(get_data_async(0, 0, 4), 0);
    run_while_worker_is_held(remove_source, &removed->source);
    assert_reply(0, 1);
    assert_reply(1, 0);
    assert_memory_equal(g_buffer, "goes", 4);
    assert_int_equal(removed->found, removed->released);
    assert_int_equal(get_data(1, 0, 4), 0);
    assert_missing(0, "added");
}

static void test_gsys_UnregisterResource_waits_for_a_source(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    add_file(source, "other", "text", "second", 6);
    hold_worker(source, "text");
    assert_int_equal(load_async(1, "text", 0), -1);
    assert_int_equal(load_async(0, "text", 0), -1);
    run_while_worker_is_held(unregister_package, (void *)0);
    assert_reply(0, 0);
    assert_reply(1, 1);
    assert_reply(2, 2);
    assert_int_equal(source->found - source->released, 1);
    assert_int_equal(get_data(0, 0, 1), 1);
    assert_int_equal(get_data(1, 0, 6), 0);
    assert_memory_equal(g_buffer, "second", 6);
}

static void test_gsys_ShutdownResourceManager_waits_for_a_source(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    hold_worker(source, "text");
    assert_int_equal(load_async(0, "text", 0), -1);
    run_while_worker_is_held(stop_manager, NULL);
    assert_reply(0, 0);
    assert_reply(1, 1);
    assert_int_equal(source->found, 2);
    assert_int_equal(source->released, 2);
    assert_true(test_gsys_StartManager());
}

/* The worker is terminated inside the source. The source is not called any more, since it may never give up its lock. */
static void test_gsys_ShutdownResourceManager_ends_a_source_that_hangs(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");

    (void)state;
    assert_int_equal(load(0, "text", 0), 0);
    hold_worker(source, "text");
    assert_int_equal(load_async(0, "text", 0), -1);
    start_counting_lines("are not released");
    test_gsys_StopManager();
    assert_int_equal(g_log_lines, 1);
    g_replies_under_way = 0;
    assert_int_equal(source->found, 3);
    assert_int_equal(source->released, 0);

    /* A new start knows nothing of it. */
    assert_true(test_gsys_StartManager());
    assert_int_equal(gsys_RegisterResource_586B90("pkg"), 0);
    assert_text(0, "text", "abcd");
    assert_int_equal(source->found, 3);

    /* For the check of the teardown. */
    source->found = 0;
}

/* Finds and releases on this thread and on the worker at a time, with requests of all kinds. */
static void test_gsys_source_requests_in_every_mixture(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "wxyz");
    struct test_source *second = new_source();

    (void)state;
    add_file(source, "pkg", "added", g_large, TEST_LARGE_SIZE);
    add_file(second, "pkg", "text", "top", 3);

    for (int round = 0; round < 300; ++round)
    {
        int16_t flags = round % 2 == 0 ? GSYS_LOAD_PRELOAD_INTO_CACHE : 0;

        g_message_count = 0;
        assert_int_equal(load_async(0, "added", flags), -1);
        assert_int_equal(load_async(0, "text", flags), -1);
        assert_int_equal(load_async(0, "folder/inner", flags), -1);
        assert_int_equal(gsys_GetResourceLength_587480(0, "added"), TEST_LARGE_SIZE);

        if (round % 3 == 0)
        {
            assert_true(gsys_AddSource(&second->source, 1));
            assert_int_equal(load_async(0, "text", 0), -1);
            assert_true(gsys_RemoveSource(&second->source));
        }

        assert_reply(0, 0);
        assert_reply(1, 1);
        assert_reply(2, 2);

        if (round % 3 == 0)
        {
            assert_reply(3, 3);
        }

        assert_int_equal(get_data(0, 0, TEST_LARGE_SIZE), 0);
        assert_memory_equal(g_buffer, g_large, TEST_LARGE_SIZE);
        assert_int_equal(get_data(1, 0, 4), 0);
        assert_memory_equal(g_buffer, "wxyz", 4);
        assert_int_equal(unload(0), 1);
        assert_int_equal(unload(1), 1);
        assert_int_equal(unload(2), 1);
        assert_int_equal(source->found, source->released);
        assert_int_equal(second->found, second->released);
    }
}

/* gsys_LoadFile */

static void test_gsys_LoadFile_from_a_source(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "a longer text");
    void *data;
    int size;

    (void)state;
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "text", 0, &data, &size), GSYS_LOAD_FILE_OK);
    assert_int_equal(size, 13);
    assert_memory_equal(data, "a longer text", 13);
    gsys_free_584960(data);
    assert_int_equal(source->found, 1);
    assert_int_equal(source->released, 1);
}

static void test_gsys_LoadFile_failed_read_of_a_source(void **state)
{
    struct test_source *source = install(0, "pkg", "text", "a longer text");
    int free_memory = gsys_GetCurrentFreeMemory_584B00();
    void *data;

    (void)state;
    source->fail_read = true;
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "text", 0, &data, NULL), GSYS_LOAD_FILE_READ_FAILED);
    assert_null(data);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    assert_int_equal(source->released, 1);
}

/* The file changes after every lookup. */
static void test_gsys_LoadFile_size_and_content_are_of_one_lookup(void **state)
{
    struct test_source *source = new_source();
    void *data;
    int size;

    (void)state;
    add_file(source, "pkg", "text", g_large, 100);
    source->growth = 50;
    assert_true(gsys_AddSource(&source->source, 0));

    for (int expected = 100; expected <= 200; expected += 50)
    {
        assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "text", 0, &data, &size), GSYS_LOAD_FILE_OK);
        assert_int_equal(size, expected);
        assert_memory_equal(data, g_large, (size_t)expected);
        gsys_free_584960(data);
    }

    assert_int_equal(source->found, 3);
}

#define TEST_SOURCE(test) cmocka_unit_test_setup_teardown(test, register_packages, check_balance)

int main(void)
{
    const struct CMUnitTest tests[] = {
        TEST_SOURCE(test_gsys_LoadFile_from_a_source),
        TEST_SOURCE(test_gsys_LoadFile_failed_read_of_a_source),
        TEST_SOURCE(test_gsys_LoadFile_size_and_content_are_of_one_lookup),
        TEST_SOURCE(test_gsys_source_replaces_a_file_with_a_shorter_one),
        TEST_SOURCE(test_gsys_source_replaces_a_file_with_a_longer_one),
        TEST_SOURCE(test_gsys_source_adds_files),
        TEST_SOURCE(test_gsys_source_name_that_differs_in_case_is_another_file),
        TEST_SOURCE(test_gsys_source_file_at_the_path_of_a_folder),
        TEST_SOURCE(test_gsys_source_empty_file),
        TEST_SOURCE(test_gsys_source_is_not_asked_for_a_bad_package_or_path),
        TEST_SOURCE(test_gsys_FindResource_does_not_ask_the_sources),
        TEST_SOURCE(test_gsys_source_all_packages_before_the_archive),
        TEST_SOURCE(test_gsys_source_priority_counts_more_than_the_package),
        TEST_SOURCE(test_gsys_source_priority_decides_in_every_order),
        TEST_SOURCE(test_gsys_source_same_priority_first_one_wins),
        TEST_SOURCE(test_gsys_AddSource_refuses),
        TEST_SOURCE(test_gsys_AddSource_has_room_for_16),
        TEST_SOURCE(test_gsys_RemoveSource_refuses),
        TEST_SOURCE(test_gsys_RemoveSource_frees_its_handles_only),
        TEST_SOURCE(test_gsys_AddSource_leaves_loaded_files),
        TEST_SOURCE(test_gsys_sources_end_with_the_manager),
        TEST_SOURCE(test_gsys_source_file_that_wants_the_cache),
        TEST_SOURCE(test_gsys_source_file_larger_than_the_cache),
        TEST_SOURCE(test_gsys_source_negative_size_asks_the_next),
        TEST_SOURCE(test_gsys_source_failed_read),
        TEST_SOURCE(test_gsys_source_load_without_a_free_handle),
        TEST_SOURCE(test_gsys_source_load_from_an_unknown_thread),
        TEST_SOURCE(test_gsys_source_is_named_in_the_log_by_a_load_only),
        TEST_SOURCE(test_gsys_source_origin_is_in_the_log_line_of_a_load),
        TEST_SOURCE(test_gsys_source_load_without_a_free_message),
        TEST_SOURCE(test_gsys_source_read_behind_a_load_that_fails),
        TEST_SOURCE(test_gsys_RemoveSource_waits_for_requests_under_way),
        TEST_SOURCE(test_gsys_RemoveSource_waits_for_a_read_of_another_source),
        TEST_SOURCE(test_gsys_UnregisterResource_waits_for_a_source),
        TEST_SOURCE(test_gsys_ShutdownResourceManager_waits_for_a_source),
        TEST_SOURCE(test_gsys_ShutdownResourceManager_ends_a_source_that_hangs),
        TEST_SOURCE(test_gsys_source_requests_in_every_mixture),
    };

    return cmocka_run_group_tests_name("gsys_source", tests, group_setup, group_teardown);
}
