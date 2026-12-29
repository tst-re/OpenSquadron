/**
 * @file test_game_files.c
 * @brief Unit tests of data_LoadRawData_469060, the loader most of the game uses.
 *
 * data_resource.c is built here on its own.
 * data_LoadRawData_469060 ends the program when it fails; the tests catch the signal of abort().
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsys_test_session.h"

#include "data/data.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/source.h"

#define TEST_LARGE_SIZE 10000

extern int game_DataResourceId_7051F0;

static struct test_gsys_archive g_archive;
static uint8_t g_large[TEST_LARGE_SIZE];
static int g_free_memory;

/* The rest of the game */

int game_ThreadIndex_704FF0;

/* Setup */

static void build_archive(void)
{
    static struct test_gsys_package package;

    for (int i = 0; i < TEST_LARGE_SIZE; ++i)
    {
        g_large[i] = (uint8_t)(i * 7 + i / 251);
    }

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "text", "abcd", 4);
    test_gsys_AddFile(&package, "large", g_large, TEST_LARGE_SIZE);
    test_gsys_AddFile(&package, "empty", "", 0);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
}

static int group_setup(void **state)
{
    (void)state;

    /* Without this a Debug build shows a message box in abort() and waits for a click. */
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    build_archive();

    if (!test_gsys_StartSession() || !test_gsys_WriteArchive(&g_archive) || !test_gsys_StartManager())
    {
        test_gsys_StopSession();
        return -1;
    }

    game_ThreadIndex_704FF0 = test_gsys_Thread();
    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();
    return 0;
}

static int files_setup(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");

    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
    return game_DataResourceId_7051F0 == 0 ? 0 : -1;
}

/* data_LoadRawData_469060 */

static jmp_buf g_after_abort;

static void __cdecl catch_abort(int signal_number)
{
    (void)signal_number;
    longjmp(g_after_abort, 1);
}

static char g_report[512];

static void keep_report(const char *text)
{
    if (strncmp(text, "[assert]", 8) == 0)
    {
        snprintf(g_report, sizeof(g_report), "%s", text);
    }
}

/* Loads a file. NULL when that ends the program. */
static void *load_or_end(const char *path)
{
    char folder[MAX_PATH];
    void(__cdecl * old_handler)(int) = signal(SIGABRT, catch_abort);
    void *volatile data = NULL;

    /* The report of the failure goes to a file in the current folder. */
    GetCurrentDirectoryA(sizeof(folder), folder);
    SetCurrentDirectoryA(test_gsys_TempFolder());

#pragma warning(suppress : 4611) /* No object needs a destructor. */
    if (setjmp(g_after_abort) == 0)
    {
        data = data_LoadRawData_469060(path, 0);
    }

    signal(SIGABRT, old_handler);
    DeleteFileA("ASSERT_FAIL.LOG");
    SetCurrentDirectoryA(folder);

    return data;
}

static void test_data_file_is_loaded(void **state)
{
    char *text;
    uint8_t *large;

    (void)state;
    text = data_LoadRawData_469060("text", 0);
    large = data_LoadRawData_469060("large", 0x100);
    assert_memory_equal(text, "abcd", 4);
    assert_memory_equal(large, g_large, TEST_LARGE_SIZE);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - 4 - TEST_LARGE_SIZE);
    gsys_free_584960(text);
    gsys_free_584960(large);
}

static void test_data_flags_reach_the_memory_manager(void **state)
{
    char *kept;

    (void)state;
    kept = data_LoadRawData_469060("text", GSYS_MEM_PERSISTENT2);
    gsys_FreeSecondaryBlocks_5846C0();
    assert_memory_equal(kept, "abcd", 4);
    gsys_free_584960(kept);
}

static void test_data_failure_ends_the_program(void **state)
{
    (void)state;

    /* The engine reports only the first failure of a program. */
    gsys_SetLogSink(keep_report);
    assert_null(load_or_end("missing"));
    gsys_SetLogSink(NULL);
    assert_non_null(strstr(g_report, "\"missing\": not found"));

    assert_null(load_or_end("empty"));
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_null(load_or_end("text"));
}

/* A source whose file grows or shrinks with every lookup. */

static const char *const g_versions[] = {"first version", "2nd", "the third version is the longest"};
static int g_finds;

static bool find_version(void *context, const char *package, const char *path, struct gsys_source_file *file)
{
    (void)context;

    if (strcmp(package, "data") != 0 || strcmp(path, "changing") != 0)
    {
        return false;
    }

    file->file = (void *)g_versions[g_finds % 3];
    file->size = (int)strlen(g_versions[g_finds % 3]);
    file->wantsCache = false;
    ++g_finds;
    return true;
}

static bool read_version(void *context, void *file, int offset, int size, void *buffer)
{
    (void)context;
    memcpy(buffer, (const char *)file + offset, (size_t)size);
    return true;
}

static void release_version(void *context, void *file)
{
    (void)context;
    (void)file;
}

static void test_data_size_and_content_are_of_one_file(void **state)
{
    static const struct gsys_source source = {"changing", NULL, find_version, read_version, release_version};

    (void)state;
    assert_true(gsys_AddSource(&source, 0));

    for (g_finds = 0; g_finds < 3;)
    {
        const char *expected = g_versions[g_finds];
        int size = (int)strlen(expected);
        char *data;

        data = load_or_end("changing");
        assert_non_null(data);
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - size);
        assert_memory_equal(data, expected, (size_t)size);
        gsys_free_584960(data);
    }

    assert_true(gsys_RemoveSource(&source));
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_data_file_is_loaded, files_setup),
        cmocka_unit_test_setup(test_data_flags_reach_the_memory_manager, files_setup),
        cmocka_unit_test_setup(test_data_failure_ends_the_program, files_setup),
        cmocka_unit_test_setup(test_data_size_and_content_are_of_one_file, files_setup),
    };

    return cmocka_run_group_tests_name("game_files", tests, group_setup, group_teardown);
}
