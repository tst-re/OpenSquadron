/**
 * @file test_app_mods.c
 * @brief Unit tests of app_mods.c: files of mods in place of files in DATA.DAT, as a caller of gsys gets them.
 *
 * The archive has two packages:
 * - "data" in slot 0: "text" ("abcd"), "folder/inner" ("efgh"), "table_TXT" (no text resource);
 * - "data2" in slot 1: "text" ("ijkl").
 *
 * Every test makes its mods in a new folder and starts them before the packages are registered, as the game does. The
 * teardown deletes that folder, which fails while a file is open. So every test also checks that all files are closed.
 */

#include <windows.h>

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "app_mods.h"
#include "game/level_state.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/source.h"
#include "gsys_test_abort.h"
#include "gsys_test_session.h"
#include "mods/mods.h"
#include "mods_test_folder.h"
#include "text/resource.h"

#define TEST_LOG_CAPACITY 65536
#define TEST_BUFFER_SIZE 256
#define TEST_HEADER_SIZE 28

/* Globals that the text loader expects from the game. */
struct game_level_state game_LevelState_704220;
int game_ThreadIndex_704FF0;
int game_DataResourceId_7051F0;
int game_ForceOption_64C724;

static struct test_gsys_archive g_archive;
static uint8_t g_buffer[TEST_BUFFER_SIZE];
static char g_log[TEST_LOG_CAPACITY];
static size_t g_log_length;
static CRITICAL_SECTION g_log_lock;
static HANDLE g_lock = INVALID_HANDLE_VALUE; /* A file of a mod that nobody else can open. */
static const char *g_unlocks;                /* The lock ends with the first message that has this text. */

/* ------------------------------------------------------------------ */
/*  Log                                                                */
/* ------------------------------------------------------------------ */

static void unlock_file(void)
{
    if (g_lock != INVALID_HANDLE_VALUE)
    {
        CloseHandle(g_lock);
        g_lock = INVALID_HANDLE_VALUE;
    }
}

static void take_message(const char *text)
{
    size_t length = strlen(text);

    /* The worker logs, too. */
    EnterCriticalSection(&g_log_lock);

    if (g_log_length + length < sizeof(g_log))
    {
        memcpy(g_log + g_log_length, text, length + 1);
        g_log_length += length;
    }

    if (g_unlocks != NULL && strstr(text, g_unlocks) != NULL)
    {
        unlock_file();
    }

    LeaveCriticalSection(&g_log_lock);
}

static int count_messages(const char *text)
{
    int count = 0;

    for (const char *found = strstr(g_log, text); found != NULL; found = strstr(found + 1, text))
    {
        ++count;
    }

    return count;
}

static void expect_messages(const char *text, int count)
{
    if (count_messages(text) != count)
    {
        print_error("%d times in the log, not %d: %s\nThe log:\n%s", count_messages(text), count, text, g_log);
        fail();
    }
}

/* ------------------------------------------------------------------ */
/*  Setup                                                              */
/* ------------------------------------------------------------------ */

static int group_setup(void **state)
{
    static struct test_gsys_package data;
    static struct test_gsys_package data2;
    struct gsys_resource_entry *folder;

    (void)state;
    InitializeCriticalSection(&g_log_lock);

    test_gsys_InitPackage(&data);
    test_gsys_AddFile(&data, "text", "abcd", 4);
    folder = test_gsys_OpenDirectory(&data, "folder");
    test_gsys_AddFile(&data, "inner", "efgh", 4);
    test_gsys_CloseDirectory(&data, folder);
    test_gsys_AddFile(&data, "table_TXT", "none", 4);

    test_gsys_InitPackage(&data2);
    test_gsys_AddFile(&data2, "text", "ijkl", 4);

    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &data);
    test_gsys_AddPackage(&g_archive, "data2", &data2);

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
    DeleteCriticalSection(&g_log_lock);

    return 0;
}

static int setup(void **state)
{
    (void)state;
    g_log_length = 0;
    g_log[0] = '\0';
    g_unlocks = NULL;
    memset(&game_LevelState_704220, 0, sizeof(game_LevelState_704220));
    gsys_SetLogSink(take_message);

    return test_mods_CreateFolder() ? 0 : -1;
}

static int teardown(void **state)
{
    (void)state;
    unlock_file();
    text_Shutdown_48CE2C();
    app_StopMods();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    gsys_SetLogSink(NULL);

    if (!test_mods_DeleteFolder())
    {
        print_error("A file of a mod is still open.\n");
        return -1;
    }

    return 0;
}

static void register_packages(void)
{
    assert_int_equal(gsys_RegisterResource_586B90("data"), 0);
    assert_int_equal(gsys_RegisterResource_586B90("data2"), 1);
}

static void write_bytes(const char *name, const void *data, size_t size)
{
    assert_true(test_mods_WriteFile(name, data, size));
}

static void write_text(const char *name, const char *text)
{
    write_bytes(name, text, strlen(text));
}

/* Starts the mods named in mods_txt, then registers the packages. */
static void start_mods(const char *mods_txt)
{
    write_text("mods.txt", mods_txt);
    assert_true(app_StartMods(test_mods_Folder()));
    register_packages();
}

static void lock_file(const char *name)
{
    g_lock = CreateFileA(test_mods_Path(name), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    assert_true(g_lock != INVALID_HANDLE_VALUE);
}

/* ------------------------------------------------------------------ */
/*  Calls                                                              */
/* ------------------------------------------------------------------ */

static int load(int package, const char *path)
{
    return gsys_LoadResource_586E60(test_gsys_Thread(), NULL, package, path, 0);
}

static int get_data(int handle, int offset, int size)
{
    return gsys_GetData_587500(test_gsys_Thread(), NULL, (unsigned int)handle, offset, size, g_buffer);
}

/* Type, both lengths and the content, read from the file and through the cache, are those of one file. */
static void expect_file(int package, const char *path, const char *content)
{
    static const int16_t load_flags[] = {0, GSYS_LOAD_PRELOAD_INTO_CACHE};
    int size = (int)strlen(content);

    assert_int_equal(gsys_GetResourceType_587390(package, path), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_587480(package, path), size);
    assert_int_equal(gsys_GetResourceLength_5873F0(package, path), size);

    for (int i = 0; i < 2; ++i)
    {
        memset(g_buffer, 0xEE, sizeof(g_buffer));
        assert_true(test_gsys_ReadFile(package, path, load_flags[i], g_buffer, size));
        assert_memory_equal(g_buffer, content, size);
        assert_int_equal(g_buffer[size], 0xEE);
    }
}

static void expect_missing(int package, const char *path)
{
    assert_int_equal(gsys_GetResourceType_587390(package, path), GSYS_RESOURCE_TYPE_MISSING);
    assert_int_equal(gsys_GetResourceLength_587480(package, path), 0);
    assert_int_equal(load(package, path), -1);
}

/* ------------------------------------------------------------------ */
/*  Which file                                                         */
/* ------------------------------------------------------------------ */

static void test_app_mods_replaces_and_adds_files(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "longer than before");
    write_text("one/dat/data/folder/inner", "x");
    write_text("one/dat/data/folder/new", "added");
    write_text("one/dat/data/new_folder/a_name_longer_than_16_characters", "long name");
    start_mods("one\n");

    expect_file(0, "text", "longer than before");
    expect_file(0, "folder/inner", "x");
    expect_file(0, "folder/new", "added");
    expect_file(0, "new_folder/a_name_longer_than_16_characters", "long name");
    expect_file(0, "table_TXT", "none");
    expect_missing(0, "nothing");
    expect_missing(0, "new_folder");
}

static void test_app_mods_file_larger_than_the_cache(void **state)
{
    static uint8_t large[TEST_CACHE_SIZE + 1000];
    void *data = NULL;
    int size = -1;

    (void)state;
    memset(large, 'x', sizeof(large));
    write_bytes("one/dat/data/text", large, sizeof(large));
    start_mods("one\n");

    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "text", 0, &data, &size), GSYS_LOAD_FILE_OK);
    assert_int_equal(size, sizeof(large));
    assert_memory_equal(data, large, sizeof(large));
    gsys_free_584960(data);
}

static void test_app_mods_empty_file(void **state)
{
    void *data = NULL;
    int size = -1;

    (void)state;
    write_text("one/dat/data/text", "");
    start_mods("one\n");

    assert_int_equal(gsys_GetResourceType_587390(0, "text"), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_587480(0, "text"), 0);
    assert_int_equal(gsys_LoadFile(test_gsys_Thread(), 0, "text", 0, &data, &size), GSYS_LOAD_FILE_EMPTY);
}

static void test_app_mods_same_path_in_two_packages(void **state)
{
    (void)state;
    write_text("one/dat/data2/text", "second");
    start_mods("one\n");
    expect_file(0, "text", "abcd");
    expect_file(1, "text", "second");
    app_StopMods();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);

    write_text("one/dat/data/text", "first");
    start_mods("one\n");
    expect_file(0, "text", "first");
    expect_file(1, "text", "second");
}

static void test_app_mods_first_line_wins(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    write_text("two/dat/data/text", "from two");
    write_text("two/dat/data/folder/inner", "only two");

    start_mods("one\ntwo\n");
    expect_file(0, "text", "from one");
    expect_file(0, "folder/inner", "only two");
    app_StopMods();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);

    start_mods("two\none\n");
    expect_file(0, "text", "from two");
}

static void test_app_mods_wrong_case_gives_the_archive(void **state)
{
    (void)state;
    write_text("one/dat/data/Text", "wrong case");
    start_mods("one\n");

    expect_file(0, "text", "abcd");
    expect_messages("[mods] \"one\", dat \"data/Text\": differs from \"data/text\" only in case; skipped.\n", 1);
}

static void test_app_mods_files_of_the_bundles_are_not_asked_for(void **state)
{
    (void)state;
    write_text("one/bundle/SCOUNDREL/DATA/TEXT", "bundle");
    start_mods("one\n");

    expect_file(0, "text", "abcd");
    expect_missing(0, "TEXT");
    expect_missing(0, "\\SCOUNDREL\\DATA\\TEXT");
}

/* ------------------------------------------------------------------ */
/*  Files that cannot be used                                          */
/* ------------------------------------------------------------------ */

static void test_app_mods_locked_file_gives_the_next_mod(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    write_text("two/dat/data/text", "from two");
    start_mods("one\ntwo\n");

    lock_file("one/dat/data/text");
    expect_file(0, "text", "from two");
    expect_messages("[mods] \"one\", dat \"data/text\": the file cannot be opened", 1);
    unlock_file();
    expect_file(0, "text", "from one");
}

static void test_app_mods_changed_file_gives_the_next_mod_then_the_archive(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    write_text("two/dat/data/text", "from two");
    start_mods("one\ntwo\n");

    write_text("one/dat/data/text", "one is longer now");
    expect_file(0, "text", "from two");
    write_text("two/dat/data/text", "short");
    expect_file(0, "text", "abcd");
    expect_messages("the size has changed from 8 to 17 bytes; skipped.\n", 1);
    expect_messages("the size has changed from 8 to 5 bytes; skipped.\n", 1);
}

/* A lock on a part of the file lets the open succeed and the read fail. */
static void test_app_mods_failed_read_does_not_ask_the_archive(void **state)
{
    void *data = NULL;
    int size = -1;
    HANDLE file;
    int handle;

    (void)state;
    write_text("one/dat/data/text", "wxyz");
    start_mods("one\n");
    file = CreateFileA(test_mods_Path("one/dat/data/text"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    assert_true(file != INVALID_HANDLE_VALUE);
    assert_true(LockFile(file, 0, 0, 4, 0));

    handle = load(0, "text");
    memset(g_buffer, 0xEE, sizeof(g_buffer));

    /* The checks come after the file is closed: the teardown deletes it. */
    {
        int result = get_data(handle, 0, 4);
        enum gsys_load_file_result whole = gsys_LoadFile(test_gsys_Thread(), 0, "text", 0, &data, &size);
        char unloaded = gsys_UnloadResource_5872D0(test_gsys_Thread(), handle);

        CloseHandle(file);
        assert_int_equal(result, 1);
        assert_int_equal(whole, GSYS_LOAD_FILE_READ_FAILED);
        assert_int_equal(unloaded, 1);
    }

    assert_memory_not_equal(g_buffer, "abcd", 4);
    expect_messages("[mods] \"one\", dat \"data/text\": the file cannot be read", 2);
}

/* ------------------------------------------------------------------ */
/*  Log                                                                */
/* ------------------------------------------------------------------ */

static void test_app_mods_load_names_the_mod(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    write_text("two/dat/data/folder/inner", "from two");
    start_mods("one\ntwo\n");

    assert_int_equal(gsys_GetResourceType_587390(0, "text"), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_587480(0, "text"), 8);
    expect_messages("comes from", 0);

    assert_true(test_gsys_ReadFile(0, "text", 0, g_buffer, 8));
    assert_true(test_gsys_ReadFile(0, "folder/inner", 0, g_buffer, 8));
    assert_true(test_gsys_ReadFile(1, "text", 0, g_buffer, 4));
    expect_messages("gsys_LoadResource(): \"text\" (0) comes from source \"mods\", \"one\".\n", 1);
    expect_messages("gsys_LoadResource(): \"folder/inner\" (0) comes from source \"mods\", \"two\".\n", 1);
    expect_messages("comes from", 2);
}

/* ------------------------------------------------------------------ */
/*  Text resource: load, header, length, one language                  */
/* ------------------------------------------------------------------ */

/* Writes one language with one string, encrypted: every byte is combined with the encrypted byte before it. */
static int build_text(uint8_t *resource, const char *text)
{
    int text_size = (int)strlen(text) + 1;
    int size = TEST_HEADER_SIZE + 2 + text_size;
    uint8_t key = 0xF5;

    memset(resource, 0, TEST_BUFFER_SIZE);
    resource[0] = 1; /* languages */
    resource[2] = 1; /* strings */
    resource[4] = TEST_HEADER_SIZE;
    resource[8] = (uint8_t)size;
    resource[TEST_HEADER_SIZE] = 2; /* offset of the string in the block */

    for (int i = 0; i < text_size; ++i)
    {
        key ^= (uint8_t)text[i];
        resource[TEST_HEADER_SIZE + 2 + i] = key;
    }

    return size;
}

static int g_text_result;

static void load_text(void)
{
    g_text_result = text_LoadResource_48CA90("table_TXT", 0);
}

/* The load can report a failed check, which goes to a file in the current folder. */
static void expect_text(const char *text)
{
    assert_false(test_gsys_EndsTheProgram(load_text));

    if (text != NULL)
    {
        assert_int_equal(g_text_result, 1);
        assert_string_equal(text_GetString_48CD2A(0), text);
    }
    else
    {
        assert_int_equal(g_text_result, 0);
        assert_null(text_GetString_48CD2A(0));
    }
}

static void test_app_mods_text_resource(void **state)
{
    uint8_t resource[TEST_BUFFER_SIZE];
    int size = build_text(resource, "FROM A MOD");

    (void)state;
    write_bytes("one/dat/data/table_TXT", resource, (size_t)size);
    start_mods("one\n");
    expect_text("FROM A MOD");
    expect_messages("[assert]", 0);
}

static void test_app_mods_text_resource_cut_in_the_header(void **state)
{
    uint8_t resource[TEST_BUFFER_SIZE];

    (void)state;
    build_text(resource, "FROM A MOD");
    write_bytes("one/dat/data/table_TXT", resource, 10);
    start_mods("one\n");
    expect_text(NULL);
    expect_messages("text_LoadResource(): \"table_TXT\" has a damaged header\n", 1);
}

static void test_app_mods_text_resource_cut_in_the_text(void **state)
{
    uint8_t resource[TEST_BUFFER_SIZE];
    int size = build_text(resource, "FROM A MOD");

    (void)state;
    write_bytes("one/dat/data/table_TXT", resource, (size_t)size - 3);
    start_mods("one\n");
    expect_text(NULL);
    expect_messages("text_LoadResource(): \"table_TXT\" has a damaged header\n", 1);
}

/* The file of the first mod is locked at the load and free at the length: header and text come from the second mod,
 * the length from the first. */
static void test_app_mods_text_resource_with_the_length_of_another_mod(void **state)
{
    uint8_t resource[TEST_BUFFER_SIZE];
    int size = build_text(resource, "FROM A MOD");

    (void)state;
    g_unlocks = "comes from source \"mods\", \"two\"";
    write_bytes("two/dat/data/table_TXT", resource, (size_t)size);

    write_bytes("one/dat/data/table_TXT", resource, TEST_BUFFER_SIZE);
    start_mods("one\ntwo\n");
    lock_file("one/dat/data/table_TXT");
    expect_text("FROM A MOD");
    assert_true(g_lock == INVALID_HANDLE_VALUE);
    app_StopMods();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);

    write_bytes("one/dat/data/table_TXT", resource, (size_t)size - 1);
    start_mods("one\ntwo\n");
    lock_file("one/dat/data/table_TXT");
    expect_text(NULL);
    assert_true(g_lock == INVALID_HANDLE_VALUE);
}

/* ------------------------------------------------------------------ */
/*  Asynchronous requests                                              */
/* ------------------------------------------------------------------ */

static void test_app_mods_asynchronous_load_and_read(void **state)
{
    /* Static: a test that fails leaves nothing that the worker writes to. */
    static struct gsys_job_message load_message;
    static struct gsys_job_message read_message;

    (void)state;
    write_text("one/dat/data/text", "from one");
    start_mods("one\n");
    memset(&load_message, 0, sizeof(load_message));
    memset(&read_message, 0, sizeof(read_message));

    assert_int_equal(gsys_LoadResource_586E60(test_gsys_Thread(), &load_message, 0, "text", 0), -1);
    assert_ptr_equal(test_gsys_TakeReply(), &load_message);
    assert_int_equal(load_message.result, 0);

    assert_int_equal(gsys_GetData_587500(test_gsys_Thread(), &read_message, 0, 5, 3, g_buffer), 0);
    assert_ptr_equal(test_gsys_TakeReply(), &read_message);
    assert_int_equal(read_message.result, 0);
    assert_memory_equal(g_buffer, "one", 3);
    assert_int_equal(gsys_UnloadResource_5872D0(test_gsys_Thread(), 0), 1);
}

/* ------------------------------------------------------------------ */
/*  Start and stop                                                     */
/* ------------------------------------------------------------------ */

static void test_app_mods_without_mods_txt(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    assert_false(app_StartMods(test_mods_Folder()));
    register_packages();

    expect_file(0, "text", "abcd");
    expect_messages("[mods]", 1);
    expect_messages("[mods] No mods: there is no \"", 1);
    expect_messages("comes from", 0);
}

static void test_app_mods_without_files(void **state)
{
    (void)state;
    write_text("one/readme.txt", "nothing for the game");
    write_text("mods.txt", "one\n");
    assert_false(app_StartMods(test_mods_Folder()));
    register_packages();
    expect_file(0, "text", "abcd");
    expect_messages("[mods] Mod 1 of 1: \"one\", 0 files (0 in dat, 0 in bundle).\n", 1);
    expect_messages("comes from", 0);
}

static void test_app_mods_second_start_changes_nothing(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    start_mods("one\n");
    write_text("one/dat/data/folder/inner", "too late");

    assert_false(app_StartMods(test_mods_Folder()));
    expect_file(0, "text", "from one");
    expect_file(0, "folder/inner", "efgh");
}

static bool find_nothing(void *context, const char *package, const char *path, struct gsys_source_file *file)
{
    (void)context;
    (void)package;
    (void)path;
    (void)file;
    return false;
}

static bool read_nothing(void *context, void *file, int offset, int size, void *buffer)
{
    (void)context;
    (void)file;
    (void)offset;
    (void)size;
    (void)buffer;
    return false;
}

static void release_nothing(void *context, void *file)
{
    (void)context;
    (void)file;
}

static void test_app_mods_without_room_for_the_source(void **state)
{
    static struct gsys_source sources[GSYS_SOURCE_COUNT];
    bool is_started;

    (void)state;
    write_text("one/dat/data/text", "from one");
    write_text("mods.txt", "one\n");

    for (int i = 0; i < GSYS_SOURCE_COUNT; ++i)
    {
        sources[i].name = "nothing";
        sources[i].find = find_nothing;
        sources[i].read = read_nothing;
        sources[i].release = release_nothing;
        assert_true(gsys_AddSource(&sources[i], 0));
    }

    is_started = app_StartMods(test_mods_Folder());

    for (int i = 0; i < GSYS_SOURCE_COUNT; ++i)
    {
        assert_true(gsys_RemoveSource(&sources[i]));
    }

    assert_false(is_started);
    expect_messages("[mods] No mods: the resource manager does not take their files.\n", 1);

    /* The library has given up its list, so it can start again. */
    assert_null(mods_OpenFile(MODS_ARCHIVE_DAT, "data", "text"));
    start_mods("one\n");
    expect_file(0, "text", "from one");
}

static void test_app_mods_stop_frees_a_loaded_file(void **state)
{
    int handle;

    (void)state;
    write_text("one/dat/data/text", "from one");
    start_mods("one\n");
    handle = load(0, "text");
    assert_int_equal(handle, 0);
    assert_false(DeleteFileA(test_mods_Path("one/dat/data/text")));

    app_StopMods();
    assert_int_equal(gsys_UnloadResource_5872D0(test_gsys_Thread(), handle), 0);
    assert_true(DeleteFileA(test_mods_Path("one/dat/data/text")));
    expect_file(0, "text", "abcd");
}

static void test_app_mods_starts_again_after_the_stop(void **state)
{
    (void)state;
    write_text("one/dat/data/text", "from one");
    start_mods("one\n");
    app_StopMods();
    app_StopMods();
    expect_file(0, "text", "abcd");

    write_text("one/dat/data/text", "one again");
    assert_true(app_StartMods(test_mods_Folder()));
    expect_file(0, "text", "one again");
}

#define TEST_APP_MODS(test) cmocka_unit_test_setup_teardown(test, setup, teardown)

int main(void)
{
    const struct CMUnitTest tests[] = {
        TEST_APP_MODS(test_app_mods_replaces_and_adds_files),
        TEST_APP_MODS(test_app_mods_file_larger_than_the_cache),
        TEST_APP_MODS(test_app_mods_empty_file),
        TEST_APP_MODS(test_app_mods_same_path_in_two_packages),
        TEST_APP_MODS(test_app_mods_first_line_wins),
        TEST_APP_MODS(test_app_mods_wrong_case_gives_the_archive),
        TEST_APP_MODS(test_app_mods_files_of_the_bundles_are_not_asked_for),
        TEST_APP_MODS(test_app_mods_locked_file_gives_the_next_mod),
        TEST_APP_MODS(test_app_mods_changed_file_gives_the_next_mod_then_the_archive),
        TEST_APP_MODS(test_app_mods_failed_read_does_not_ask_the_archive),
        TEST_APP_MODS(test_app_mods_load_names_the_mod),
        TEST_APP_MODS(test_app_mods_text_resource),
        TEST_APP_MODS(test_app_mods_text_resource_cut_in_the_header),
        TEST_APP_MODS(test_app_mods_text_resource_cut_in_the_text),
        TEST_APP_MODS(test_app_mods_text_resource_with_the_length_of_another_mod),
        TEST_APP_MODS(test_app_mods_asynchronous_load_and_read),
        TEST_APP_MODS(test_app_mods_without_mods_txt),
        TEST_APP_MODS(test_app_mods_without_files),
        TEST_APP_MODS(test_app_mods_second_start_changes_nothing),
        TEST_APP_MODS(test_app_mods_without_room_for_the_source),
        TEST_APP_MODS(test_app_mods_stop_frees_a_loaded_file),
        TEST_APP_MODS(test_app_mods_starts_again_after_the_stop),
    };

    test_gsys_QuietAbort();

    return cmocka_run_group_tests_name("app_mods", tests, group_setup, group_teardown);
}
