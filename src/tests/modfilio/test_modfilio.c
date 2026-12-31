/**
 * @file test_modfilio.c
 * @brief Unit tests of the FILIO layer that gives the files of mods.
 *
 * The bundles are synthetic and in memory (filio_test_files.h), the mods are files in a temporary folder
 * (mods_test_folder.h). Each test starts the bundle layer and the layer for mods, as the game does; some add the layers
 * above. At the end no file may be open, no memory in use and no service held.
 */

#include <windows.h>

#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <cmocka.h>

#include "filio_modfilio.h"
#include "filio_test_files.h"
#include "filio_test_layers.h"
#include "gsys/log.h"
#include "insane/bundle.h"
#include "insane/cache.h"
#include "insane/stdfile.h"
#include "insane/streamer.h"
#include "insane/zfilio.h"
#include "modfilio/modfilio.h"
#include "mods/mods.h"
#include "mods_test_folder.h"
#include "polyglot/polyglot.h"

/** Folder of the data of the game, as a mod and as a bundle have it. */
#define MOD_DATA "/bundle/SCOUNDREL/DATA/FETT/"
#define DATA "\\SCOUNDREL\\DATA\\FETT\\"

static struct insane_filio_vtable *const g_layer = &modfilio_FilioVtable;

/* ------------------------------------------------------------------ */
/*  Log                                                                */
/* ------------------------------------------------------------------ */

static char g_log[20000];

static void take_message(const char *text)
{
    strcat_s(g_log, sizeof(g_log), text);
}

static int count_messages(const char *text)
{
    int count = 0;

    for (const char *found = g_log; (found = strstr(found, text)) != NULL; found += strlen(text))
    {
        ++count;
    }

    return count;
}

/* ------------------------------------------------------------------ */
/*  Start and stop                                                     */
/* ------------------------------------------------------------------ */

static const struct test_filio_entry g_first[] = {
    {DATA "A.TXT", "bundled a", 9},
    {DATA "B.TXT", "bundled b", 9},
    {DATA "TWICE.TXT", "twice", 5},
    {DATA "MOVIE.ZNM", "plain movie", 11},
    {"\\SCOUNDREL\\DATA\\SMUSHDATA\\FILM.SNM", "bundled film", 12},
};

static const struct test_filio_entry g_second[] = {
    {DATA "TWICE.TXT", "twice", 5},
    {DATA "C.TXT", "bundled c", 9},
};

static HANDLE g_lock = INVALID_HANDLE_VALUE;

static void unlock_file(void)
{
    if (g_lock != INVALID_HANDLE_VALUE)
    {
        CloseHandle(g_lock);
        g_lock = INVALID_HANDLE_VALUE;
    }
}

static int setup(void **state)
{
    (void)state;
    test_filio_Reset();
    g_log[0] = '\0';
    gsys_SetLogSink(take_message);
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_first, 5, 1));
    test_filio_AddBundle("BUNDLE.001", test_filio_BuildBundle(g_second, 2, 1));
    test_filio_StartBundle(&test_filio_Memory);
    bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\scoundrel\\data\\fett\\", 0);
    test_filio_StartModfilio(&bundle_FilioVtable_634850);

    return test_mods_CreateFolder() ? 0 : -1;
}

static int teardown(void **state)
{
    bool is_deleted;
    bool is_clean;

    (void)state;
    unlock_file();
    test_filio_StopLayers();
    test_filio_StopModfilio();
    mods_Stop();
    gsys_SetLogSink(NULL);
    is_deleted = test_mods_DeleteFolder();
    is_clean = test_filio_OpenHandles == 0 && test_filio_Allocations == 0 && test_filio_Services == 0;

    if (!is_deleted || !is_clean)
    {
        print_error("Deleted: %d, open files: %d, blocks: %d, services: %d\n", is_deleted, test_filio_OpenHandles,
                    test_filio_Allocations, test_filio_Services);
    }

    test_filio_Reset();

    return is_deleted && is_clean ? 0 : -1;
}

static void add_bytes(const char *name, const void *data, int size)
{
    assert_true(test_mods_WriteFile(name, data, (size_t)size));
}

static void add_text(const char *name, const char *text)
{
    add_bytes(name, text, (int)strlen(text));
}

static void start_mods(const char *mods_txt)
{
    add_text("mods.txt", mods_txt);
    assert_true(mods_Start(test_mods_Folder()));
}

/* ------------------------------------------------------------------ */
/*  Calls                                                              */
/* ------------------------------------------------------------------ */

/* Reads a file through a layer, measures its size first, and compares it with the text. */
static void expect_from(struct insane_filio_vtable *layer, const char *path, const char *mode, const char *text)
{
    char buffer[64] = {0};
    void *handle = layer->Open(path, mode);
    int size;

    if (handle == NULL)
    {
        print_error("Not there: %s\nThe log:\n%s", path, g_log);
        fail();
    }

    assert_int_equal(layer->Tell(handle), 0);
    assert_int_equal(layer->Seek(handle, 0, SEEK_END), 0);
    size = layer->Tell(handle);
    assert_int_equal(layer->Seek(handle, 0, SEEK_SET), 0);
    assert_int_equal(size, strlen(text));
    assert_int_equal(layer->Read(handle, buffer, sizeof(buffer) - 1), size);
    assert_string_equal(buffer, text);
    layer->Close(handle);
}

static void expect_text(const char *path, const char *text)
{
    expect_from(g_layer, path, "rb", text);
}

/* Lets nobody else open a file of a mod until unlock_file. */
static void lock_file(const char *name)
{
    g_lock = CreateFileA(test_mods_Path(name), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    assert_true(g_lock != INVALID_HANDLE_VALUE);
}

/* ------------------------------------------------------------------ */
/*  Which file is given                                                */
/* ------------------------------------------------------------------ */

static void test_modfilio_replaces_and_adds_files(void **state)
{
    (void)state;
    add_text("one" MOD_DATA "A.TXT", "new a");
    add_text("one" MOD_DATA "C.TXT", "a file that is longer");
    add_text("one" MOD_DATA "TWICE.TXT", "once");
    add_text("one" MOD_DATA "SUB/ADDED.TXT", "added");
    start_mods("one");

    expect_text(DATA "A.TXT", "new a");
    expect_text(DATA "C.TXT", "a file that is longer");
    expect_text(DATA "TWICE.TXT", "once");
    expect_text(DATA "SUB\\ADDED.TXT", "added");
    expect_text(DATA "B.TXT", "bundled b");
    assert_null(g_layer->Open(DATA "NONE.TXT", "rb"));
}

static void test_modfilio_an_empty_file_is_empty(void **state)
{
    char byte;
    void *handle;

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "");
    start_mods("one");

    expect_text(DATA "A.TXT", "");
    handle = g_layer->Open(DATA "A.TXT", "rb");
    assert_int_equal(g_layer->Read(handle, &byte, 1), 0);
    assert_int_equal(g_layer->Seek(handle, -1, SEEK_END), 0);
    assert_int_equal(g_layer->Tell(handle), 0);
    g_layer->Close(handle);
}

static void test_modfilio_the_first_mod_wins(void **state)
{
    (void)state;
    add_text("one" MOD_DATA "A.TXT", "from one");
    add_text("two" MOD_DATA "A.TXT", "from two");
    add_text("two" MOD_DATA "B.TXT", "only two");
    start_mods("one\ntwo\n");
    expect_text(DATA "A.TXT", "from one");
    expect_text(DATA "B.TXT", "only two");
    mods_Stop();

    start_mods("two\none\n");
    expect_text(DATA "A.TXT", "from two");
}

static void test_modfilio_finds_every_spelling_the_bundles_know(void **state)
{
    static const char *const paths[] = {
        "a.txt",
        "A.Txt",
        "\\scoundrel\\data\\fett\\a.txt",
        "D:\\Scoundrel\\Data\\Fett\\a.txt",
        "\\\\scoundrel\\\\data\\\\\\fett\\a.txt",
    };
    char longPath[BUNDLE_FULL_PATH_SIZE + 10];

    (void)state;

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
    {
        expect_text(paths[i], "bundled a");
    }

    add_text("one" MOD_DATA "A.TXT", "new a");
    start_mods("one");

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
    {
        expect_text(paths[i], "new a");
    }

    /* Bundle does not find these either. */
    assert_null(g_layer->Open(".\\a.txt", "rb"));
    assert_null(g_layer->Open("..\\fett\\a.txt", "rb"));
    assert_null(g_layer->Open("/scoundrel/data/fett/a.txt", "rb"));
    assert_null(g_layer->Open("", "rb"));
    memset(longPath, 'x', sizeof(longPath) - 1);
    longPath[sizeof(longPath) - 1] = '\0';
    assert_null(g_layer->Open(longPath, "rb"));
}

static void test_modfilio_the_longest_path_is_found(void **state)
{
    char name[800];
    char path[BUNDLE_FULL_PATH_SIZE + 1];
    size_t length = strlen(DATA);
    DWORD written;

    (void)state;
    memset(path, 'N', sizeof(path));
    memcpy(path, DATA, length);
    path[BUNDLE_FULL_PATH_SIZE - 1] = '\0';

    /* With the prefix Windows takes a path of more than 260 characters. */
    add_text("one" MOD_DATA "A.TXT", "new a");
    snprintf(name, sizeof(name), "\\\\?\\%s%s", test_mods_Path("one" MOD_DATA), path + length);
    g_lock = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    assert_true(g_lock != INVALID_HANDLE_VALUE);
    assert_true(WriteFile(g_lock, "long", 4, &written, NULL));
    unlock_file();
    start_mods("one");

    expect_text(path, "long");
    path[BUNDLE_FULL_PATH_SIZE - 1] = 'N';
    path[BUNDLE_FULL_PATH_SIZE] = '\0';
    assert_null(g_layer->Open(path, "rb"));
    assert_true(DeleteFileA(name));
}

/* ------------------------------------------------------------------ */
/*  Files that cannot be used                                          */
/* ------------------------------------------------------------------ */

static void test_modfilio_a_locked_file_gives_the_next_one(void **state)
{
    (void)state;
    add_text("one" MOD_DATA "A.TXT", "from one");
    add_text("one" MOD_DATA "B.TXT", "from one");
    add_text("two" MOD_DATA "A.TXT", "from two");
    start_mods("one\ntwo\n");

    lock_file("one" MOD_DATA "A.TXT");
    expect_text(DATA "A.TXT", "from two");
    unlock_file();
    lock_file("one" MOD_DATA "B.TXT");
    expect_text(DATA "B.TXT", "bundled b");
    unlock_file();
    expect_text(DATA "A.TXT", "from one");
}

static void test_modfilio_a_changed_file_gives_the_next_one(void **state)
{
    (void)state;
    add_text("one" MOD_DATA "A.TXT", "from one");
    add_text("one" MOD_DATA "B.TXT", "from one");
    add_text("two" MOD_DATA "A.TXT", "from two");
    start_mods("one\ntwo\n");
    add_text("one" MOD_DATA "A.TXT", "longer than before");
    add_text("one" MOD_DATA "B.TXT", "short");

    expect_text(DATA "A.TXT", "from two");
    expect_text(DATA "B.TXT", "bundled b");
}

static void test_modfilio_a_failed_read_gives_nothing_and_stays(void **state)
{
    char buffer[10];
    void *handle;

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "0123456789");
    start_mods("one");
    handle = g_layer->Open(DATA "A.TXT", "rb");
    assert_non_null(handle);
    assert_int_equal(g_layer->Read(handle, buffer, 2), 2);

    /* A lock on one byte makes each read over it fail. */
    g_lock = CreateFileA(test_mods_Path("one" MOD_DATA "A.TXT"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0,
                         NULL);
    assert_true(LockFile(g_lock, 5, 0, 1, 0));
    assert_int_equal(g_layer->Read(handle, buffer, 8), 0);
    assert_int_equal(g_layer->Tell(handle), 2);
    unlock_file();
    assert_int_equal(g_layer->Read(handle, buffer, 8), 8);
    assert_memory_equal(buffer, "23456789", 8);
    g_layer->Close(handle);
}

/* ------------------------------------------------------------------ */
/*  The string table                                                   */
/* ------------------------------------------------------------------ */

/** The path under which the game loads the string table. */
#define TABLE ".\\language.tab"

static void add_table_of_the_game(void)
{
    test_filio_AddFile(TABLE, "A\tgame a\r\nB\tgame b\r\n", 20);
}

/* Loads the table as the game does, through the cache and stdfile, and compares the texts of the keys A and B. */
static void expect_texts(const char *text_a, const char *text_b)
{
    struct polyglot_handle *table = NULL;

    test_filio_StartCache(g_layer, TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
    test_filio_StartStdfile(&cache_FilioVtable_634C98);
    assert_int_equal(polyglot_InitPolyglotModule_550D40(&test_filio_Share, &stdfile_FileVtable_634178), 0);
    assert_int_equal(polyglot_Startup_550DA7(), 0);

    polyglot_Load_550E4D(&table, TABLE);
    assert_string_equal(polyglot_GetString_5511FD(table, "/A/fallback a"), text_a);
    assert_string_equal(polyglot_GetString_5511FD(table, "/B/fallback b"), text_b);
    polyglot_Free_55113D(&table);

    polyglot_Cleanup_550E24();
    polyglot_Shutdown_550D81();
}

static void test_modfilio_the_language_table_comes_from_a_mod(void **state)
{
    (void)state;
    add_text("one/language.tab", "a\tmod a\r\nb\tmod b\r\n");
    start_mods("one");
    expect_texts("mod a", "mod b");
    assert_int_equal(count_messages("[mods] \"one\", file \"language.tab\": opened.\n"), 1);
}

/* The whole table of the game is replaced: a key that the mod does not have gives the fallback. */
static void test_modfilio_the_language_table_of_a_mod_replaces_that_of_the_game(void **state)
{
    (void)state;
    add_table_of_the_game();
    add_text("one/language.tab", "A\tmod a\r\n");
    start_mods("one");
    expect_texts("mod a", "fallback b");
}

static void test_modfilio_without_one_in_a_mod_the_language_table_is_that_of_the_game(void **state)
{
    (void)state;
    add_table_of_the_game();
    add_text("one/LANGUAGE.TAB", "A\tmod a\r\n");
    add_text("one" MOD_DATA "LANGUAGE.TAB", "A\tmod a\r\n");
    start_mods("one");
    expect_texts("game a", "game b");
    assert_int_equal(count_messages("opened."), 0);
}

static void test_modfilio_without_any_language_table_the_fallbacks_count(void **state)
{
    (void)state;
    expect_texts("fallback a", "fallback b");
}

static void test_modfilio_an_empty_language_table_has_no_way_back(void **state)
{
    (void)state;
    add_table_of_the_game();
    add_text("one/language.tab", "");
    start_mods("one");
    expect_texts("fallback a", "fallback b");
}

static void test_modfilio_a_locked_language_table_gives_the_next_one(void **state)
{
    (void)state;
    add_table_of_the_game();
    add_text("one/language.tab", "from one");
    add_text("two/language.tab", "from two");
    start_mods("one\ntwo\n");
    lock_file("one/language.tab");
    expect_text(TABLE, "from two");
    unlock_file();
    expect_text(TABLE, "from one");
    mods_Stop();

    start_mods("one\n");
    lock_file("one/language.tab");
    expect_text(TABLE, "A\tgame a\r\nB\tgame b\r\n");
    unlock_file();
}

/* No other path, and no other file next to it, reaches the folder of the mod. */
static void test_modfilio_only_the_path_of_the_game_finds_the_language_table(void **state)
{
    static const char *const paths[] = {
        "language.tab",
        ".\\LANGUAGE.TAB",
        "./language.tab",
        ".\\.\\language.tab",
        "..\\one\\language.tab",
        "\\language.tab",
        ".\\lngm.dat",
        ".\\mods\\one\\language.tab",
        "lngm.dat",
        ".\\language.tab.backup",
    };
    void *handle;

    (void)state;
    add_text("one/language.tab", "from one");
    add_text("one/lngm.dat", "from one");
    start_mods("one");

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
    {
        assert_null(g_layer->Open(paths[i], "rb"));
    }

    /* Writing goes to the disk. */
    handle = g_layer->Open(TABLE, "wb");
    assert_non_null(handle);
    assert_int_equal(g_layer->Write(handle, "written", 7), 7);
    g_layer->Close(handle);
    assert_int_equal(test_filio_FindFile(TABLE)->size, 7);
    expect_text(TABLE, "from one");
}

/* ------------------------------------------------------------------ */
/*  Modes, writing and commands                                        */
/* ------------------------------------------------------------------ */

static void test_modfilio_every_reading_mode_gives_the_same_bytes(void **state)
{
    static const char *const modes[] = {"r", "rb", "rt", "R", "Rb"};
    static const char text[] = "a\r\nb\x1A\nc\r\n";

    (void)state;
    add_text("one" MOD_DATA "A.TXT", text);
    start_mods("one");

    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        expect_from(g_layer, DATA "A.TXT", modes[i], text);
    }
}

static void test_modfilio_writing_goes_to_the_disk(void **state)
{
    static const char *const modes[] = {"r+", "r+b", "rb+"};
    void *handle;

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "new a");
    start_mods("one");

    handle = g_layer->Open(DATA "A.TXT", "wb");
    assert_non_null(handle);
    assert_int_equal(g_layer->Write(handle, "written", 7), 7);
    assert_int_equal(g_layer->Flush(handle), 0);
    g_layer->Close(handle);
    assert_int_equal(test_filio_FindFile(DATA "A.TXT")->size, 7);

    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        expect_from(g_layer, DATA "A.TXT", modes[i], "written");
    }

    expect_text(DATA "A.TXT", "new a");
    handle = g_layer->Open(DATA "A.TXT", "rb");
    assert_int_equal(g_layer->Write(handle, "x", 1), 0);
    assert_int_equal(g_layer->Tell(handle), 0);
    g_layer->Close(handle);
    expect_text(DATA "A.TXT", "new a");
}

/* A mod can have files with the names of the commands. They are never opened by them. */
static void test_modfilio_commands_are_no_files(void **state)
{
    void *of_mod;
    void *of_bundle;
    char byte;

    (void)state;
    add_text("one" MOD_DATA "$PRE_DISK_SWAP$", "no file");
    add_text("one" MOD_DATA "$CACHE_PRE_DISK_SWAP$", "no file");
    add_text("one" MOD_DATA "A.TXT", "new a");
    start_mods("one");
    of_mod = g_layer->Open(DATA "A.TXT", "rb");
    of_bundle = g_layer->Open(DATA "B.TXT", "rb");
    assert_int_equal(g_layer->Read(of_mod, &byte, 1), 1);
    assert_int_equal(g_layer->Read(of_bundle, &byte, 1), 1);
    assert_int_equal(test_filio_OpenHandles, 1); /* the archive */

    assert_null(g_layer->Open("$CACHE_PRE_DISK_SWAP$", "rb"));
    assert_int_equal(test_filio_OpenHandles, 1);
    test_filio_FailingAllocation = 1; /* a command needs no memory */
    assert_null(g_layer->Open("$PRE_DISK_SWAP$", "rb"));
    test_filio_FailingAllocation = 0;
    assert_int_equal(test_filio_OpenHandles, 0);

    assert_int_equal(g_layer->Read(of_mod, &byte, 1), 1);
    assert_int_equal(byte, 'e');
    assert_int_equal(g_layer->Read(of_bundle, &byte, 1), 1);
    assert_int_equal(byte, 'u');
    g_layer->Close(of_mod);
    g_layer->Close(of_bundle);
    assert_int_equal(count_messages("SWAP$"), 0);
}

/* The loose file has the name of a command. */
static void test_modfilio_a_command_closes_what_it_opened(void **state)
{
    (void)state;
    test_filio_AddFile("$CACHE_PRE_DISK_SWAP$", "loose", 5);
    assert_null(g_layer->Open("$CACHE_PRE_DISK_SWAP$", "rb"));
    assert_int_equal(test_filio_OpenHandles, 0);
}

/* ------------------------------------------------------------------ */
/*  Position                                                           */
/* ------------------------------------------------------------------ */

static void test_modfilio_the_position_is_that_of_a_bundled_file(void **state)
{
    static const struct
    {
        int offset;
        int origin;
        int position;
    } seeks[] = {
        {5, SEEK_SET, 5}, {-1, SEEK_SET, 0},      {INT_MIN, SEEK_SET, 0}, {INT_MAX, SEEK_SET, 9},
        {3, SEEK_SET, 3}, {INT_MIN, SEEK_CUR, 0}, {4, SEEK_CUR, 4},       {-1, SEEK_CUR, 3},
        {5, 7, 3},        {0, SEEK_END, 9},       {-2, SEEK_END, 7},      {INT_MIN, SEEK_END, 0},
        {1, SEEK_END, 9}, {9, SEEK_SET, 9},       {-9, SEEK_CUR, 0},      {10, SEEK_CUR, 9},
    };

    void *handles[2];

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "of a mod!");
    start_mods("one");
    handles[0] = g_layer->Open(DATA "A.TXT", "rb");
    handles[1] = g_layer->Open(DATA "B.TXT", "rb");

    for (size_t i = 0; i < sizeof(seeks) / sizeof(seeks[0]); ++i)
    {
        for (int j = 0; j < 2; ++j)
        {
            assert_int_equal(g_layer->Seek(handles[j], seeks[i].offset, seeks[i].origin), 0);
            assert_int_equal(g_layer->Tell(handles[j]), seeks[i].position);
        }
    }

    /* Bundle adds in 32 bits, so the sums above INT_MAX are only for the file of the mod. */
    assert_int_equal(g_layer->Seek(handles[0], INT_MAX, SEEK_CUR), 0);
    assert_int_equal(g_layer->Tell(handles[0]), 9);
    assert_int_equal(g_layer->Seek(handles[0], INT_MAX, SEEK_END), 0);
    assert_int_equal(g_layer->Tell(handles[0]), 9);
    g_layer->Close(handles[0]);
    g_layer->Close(handles[1]);
}

static void test_modfilio_a_read_ends_with_the_file(void **state)
{
    char buffer[17] = "................";
    void *handle;

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "0123456789");
    start_mods("one");
    handle = g_layer->Open(DATA "A.TXT", "rb");
    assert_int_equal(g_layer->Seek(handle, 6, SEEK_SET), 0);
    assert_int_equal(g_layer->Read(handle, buffer, INT_MAX), 4);
    assert_memory_equal(buffer, "6789............", 16);
    assert_int_equal(g_layer->Tell(handle), 10);
    assert_int_equal(g_layer->Read(handle, buffer, 1), 0);
    g_layer->Close(handle);
}

/* ------------------------------------------------------------------ */
/*  Layers above                                                       */
/* ------------------------------------------------------------------ */

static void test_modfilio_the_cache_keeps_a_file_of_a_mod(void **state)
{
    static char large[5000];
    static char buffer[5001];
    struct insane_filio_vtable *cache = &cache_FilioVtable_634C98;
    void *handle;

    (void)state;
    memset(large, 'L', sizeof(large));
    add_text("one" MOD_DATA "A.TXT", "new a");
    add_bytes("one" MOD_DATA "LARGE.TXT", large, sizeof(large));
    start_mods("one");
    test_filio_StartCache(g_layer, TEST_CACHE_TOTAL_LIMIT, sizeof(large));

    /* Read from memory, the file can be locked. The one that is too large cannot. */
    expect_from(cache, "a.txt", "rb", "new a");
    assert_int_equal(cache_TotalCached_6B907C, 5);
    lock_file("one" MOD_DATA "A.TXT");
    expect_from(cache, "a.txt", "rb", "new a");
    unlock_file();
    expect_from(cache, "a.txt", "rt", "new a");

    handle = cache->Open("large.txt", "rb");
    assert_non_null(handle);
    assert_int_equal(cache->Read(handle, buffer, sizeof(buffer)), sizeof(large));
    assert_memory_equal(buffer, large, sizeof(large));
    cache->Close(handle);
    assert_true(cache_TotalCached_6B907C < (int)sizeof(large));
    lock_file("one" MOD_DATA "LARGE.TXT");
    assert_null(cache->Open("large.txt", "rb"));
}

/* The game sends both commands through the FILE service, so through the cache. */
static void test_modfilio_open_files_outlive_a_disk_swap(void **state)
{
    struct insane_filio_vtable *cache = &cache_FilioVtable_634C98;
    static char of_mod[5000];
    char buffer[4] = "";
    void *handles[3];

    (void)state;
    memset(of_mod, 'M', sizeof(of_mod));
    add_bytes("one" MOD_DATA "LONG.TXT", of_mod, sizeof(of_mod));
    start_mods("one");
    test_filio_StartCache(g_layer, TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
    handles[0] = cache->Open("long.txt", "rb");
    handles[1] = cache->Open("b.txt", "rb");
    handles[2] = cache->Open("long.txt", "rb");

    for (int i = 0; i < 3; ++i)
    {
        assert_non_null(handles[i]);
        assert_int_equal(cache->Read(handles[i], buffer, 1), 1);
        assert_int_equal(buffer[0], i == 1 ? 'b' : 'M');
    }

    assert_int_equal(test_filio_OpenHandles, 1); /* the archive */
    assert_null(cache->Open("$PRE_DISK_SWAP$", "rb"));
    assert_int_equal(test_filio_OpenHandles, 0);
    assert_null(cache->Open("$CACHE_PRE_DISK_SWAP$", "rb"));

    /* The second page of the long file is not in memory yet. */
    assert_int_equal(cache->Seek(handles[0], 4000, SEEK_SET), 0);
    assert_int_equal(cache->Read(handles[0], buffer, 1), 1);
    assert_int_equal(buffer[0], 'M');
    assert_int_equal(cache->Read(handles[1], buffer, 1), 1);
    assert_int_equal(buffer[0], 'u');

    for (int i = 0; i < 3; ++i)
    {
        cache->Close(handles[i]);
    }

    assert_int_equal(cache_TotalCached_6B907C, 0);
}

/* Not wanted, but how it is: see the section modfilio of docs/architecture/insane/filio.md. */
static void test_modfilio_a_file_locked_between_two_opens_mixes_pages(void **state)
{
    struct insane_filio_vtable *cache = &cache_FilioVtable_634C98;
    static char content[5000];
    char byte;
    void *handle;

    (void)state;
    memset(content, '1', sizeof(content));
    add_bytes("one" MOD_DATA "LONG.TXT", content, sizeof(content));
    memset(content, '2', sizeof(content));
    add_bytes("two" MOD_DATA "LONG.TXT", content, sizeof(content));
    start_mods("one\ntwo\n");
    test_filio_StartCache(g_layer, TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
    handle = cache->Open("long.txt", "rb");
    assert_int_equal(cache->Read(handle, &byte, 1), 1);
    assert_int_equal(byte, '1');
    cache->Close(handle);

    lock_file("one" MOD_DATA "LONG.TXT");
    handle = cache->Open("long.txt", "rb");
    assert_non_null(handle);
    assert_int_equal(cache->Read(handle, &byte, 1), 1);
    assert_int_equal(byte, '1');
    assert_int_equal(cache->Seek(handle, 4000, SEEK_SET), 0);
    assert_int_equal(cache->Read(handle, &byte, 1), 1);
    assert_int_equal(byte, '2');
    cache->Close(handle);
}

static void test_modfilio_zfilio_unpacks_a_file_of_a_mod(void **state)
{
    static const char text[] = "packed movie";
    unsigned char gzip[TEST_GZIP_CAPACITY(sizeof(text))];
    int size = test_filio_BuildGzip((const unsigned char *)text, (int)strlen(text), gzip);

    (void)state;
    add_bytes("one" MOD_DATA "MOVIE.ZNM", gzip, size);
    add_text("one" MOD_DATA "PLAIN.ZNM", "not packed");
    start_mods("one");
    test_filio_StartZfilio(g_layer);

    expect_from(&zfilio_FilioVtable_634580, "movie.znm", "rb", text);
    expect_from(&zfilio_FilioVtable_634580, "plain.znm", "rb", "not packed");
    expect_from(&zfilio_FilioVtable_634580, "a.txt", "rb", "bundled a");
    assert_int_equal(count_messages("MOVIE.ZNM\": opened.\n"), 1);
}

static void test_modfilio_the_streamer_plays_a_film_of_a_mod(void **state)
{
    static unsigned char film[30000];
    static char path[] = "D:\\Scoundrel\\Data\\SmushData\\film.snm";
    struct streamer_handle *stream = NULL;
    int position = 0;

    (void)state;

    for (int i = 0; i < (int)sizeof(film); ++i)
    {
        film[i] = (unsigned char)(i * 7 + i / 256);
    }

    add_bytes("one/bundle/SCOUNDREL/DATA/SMUSHDATA/FILM.SNM", film, sizeof(film));
    start_mods("one");
    test_filio_StartZfilio(g_layer);
    test_filio_StartStreamer(&zfilio_FilioVtable_634580);
    assert_int_equal(streamer_Open_51D6FD(&stream, 16384, 4096), 0);
    streamer_Reset_51D8AF(stream);
    assert_int_equal(streamer_SetSource_51DB06(stream, path, 0), 0);

    for (int fills = 0; position < (int)sizeof(film) && fills < 1000; ++fills)
    {
        int part;

        streamer_FillBuffer_51D92B(stream, 4096);
        part = streamer_GetChunk_51DD4F(stream, 1000);
        assert_int_not_equal(part, -2);

        if (part != 0 && part != -1)
        {
            assert_memory_equal((const void *)(intptr_t)part, film + position, 1000);
            position += 1000;
        }
    }

    assert_int_equal(position, sizeof(film));
    streamer_Close_51D815(&stream);
}

/* The cache closes its files when it stops. The layer still runs then, as its row comes before that of the cache. */
static void test_modfilio_the_stop_closes_open_files(void **state)
{
    char byte;
    void *of_mod;
    void *of_bundle;

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "new a");
    start_mods("one");
    test_filio_StartCache(g_layer, TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
    of_mod = cache_FilioVtable_634C98.Open("a.txt", "rb");
    of_bundle = cache_FilioVtable_634C98.Open("b.txt", "rb");
    assert_non_null(of_mod);
    assert_non_null(of_bundle);
    assert_non_null(cache_FilioVtable_634C98.Open("a.txt", "rb"));
    assert_int_equal(cache_FilioVtable_634C98.Read(of_mod, &byte, 1), 1);
    /* The teardown fails when something is left. */
}

/* ------------------------------------------------------------------ */
/*  Log                                                                */
/* ------------------------------------------------------------------ */

static void test_modfilio_each_file_of_a_mod_is_logged_once(void **state)
{
    (void)state;
    add_text("one" MOD_DATA "A.TXT", "new a");
    add_text("two" MOD_DATA "A.TXT", "from two");
    add_text("two" MOD_DATA "C.TXT", "from two");
    start_mods("one\ntwo\n");
    g_log[0] = '\0';

    for (int i = 0; i < 3; ++i)
    {
        expect_text("a.txt", "new a");
        expect_text("c.txt", "from two");
        expect_text("b.txt", "bundled b");
        assert_null(g_layer->Open("none.txt", "rb"));
    }

    assert_string_equal(g_log, "[mods] \"one\", bundle \"" DATA "A.TXT\": opened.\n"
                               "[mods] \"two\", bundle \"" DATA "C.TXT\": opened.\n");
}

/* ------------------------------------------------------------------ */
/*  Memory                                                             */
/* ------------------------------------------------------------------ */

static void test_modfilio_without_memory_nothing_stays_open(void **state)
{
    int blocks = test_filio_Allocations;

    (void)state;
    add_text("one" MOD_DATA "A.TXT", "new a");
    start_mods("one");
    g_log[0] = '\0';

    test_filio_FailingAllocation = 1;
    assert_null(g_layer->Open(DATA "A.TXT", "rb"));
    assert_string_equal(g_log, "");

    /* The second request is that of bundle. */
    test_filio_FailingAllocation = 2;
    assert_null(g_layer->Open(DATA "B.TXT", "rb"));
    assert_int_equal(test_filio_FailingAllocation, 0);
    assert_int_equal(test_filio_Allocations, blocks);
    expect_text(DATA "A.TXT", "new a");
}

/* ------------------------------------------------------------------ */
/*  What the next layer gets                                           */
/* ------------------------------------------------------------------ */

static char g_calls[1000];
static int g_file; /* its address is the handle of the next layer */
static int g_result;

static void note_call(const char *format, ...)
{
    size_t length = strlen(g_calls);
    va_list args;

    va_start(args, format);
    vsnprintf(g_calls + length, sizeof(g_calls) - length, format, args);
    va_end(args);
}

static void *__cdecl next_Open(const char *path, const char *mode)
{
    note_call("open %p %p;", (const void *)path, (const void *)mode);

    return g_result == 0 ? NULL : &g_file;
}

static int __cdecl next_Close(void *handle)
{
    note_call("close %d;", handle == &g_file);

    return g_result;
}

static int __cdecl next_Read(void *handle, void *buffer, int size)
{
    note_call("read %d %p %d;", handle == &g_file, buffer, size);

    return g_result;
}

static int __cdecl next_Write(void *handle, void *data, unsigned int size)
{
    note_call("write %d %p %u;", handle == &g_file, data, size);

    return g_result;
}

static int __cdecl next_Tell(void *handle)
{
    note_call("tell %d;", handle == &g_file);

    return g_result;
}

static int __cdecl next_Seek(void *handle, int offset, int origin)
{
    note_call("seek %d %d %d;", handle == &g_file, offset, origin);

    return g_result;
}

static int __cdecl next_Flush(void *handle)
{
    note_call("flush %d;", handle == &g_file);

    return g_result;
}

static struct insane_filio_vtable g_next = {
    next_Open, next_Close, next_Read, next_Write, next_Tell, next_Seek, next_Flush,
};

/* Each call and each result go through as they are. */
static void test_modfilio_without_mods_every_call_goes_on_unchanged(void **state)
{
    static const char *const modes[] = {"rb", "rt", "wb", "r+b"};
    static const char path[] = "d:\\Some//path\\\\file.TXT";
    char buffer[4];
    char expected[200];

    (void)state;
    test_filio_StopLayers();
    test_filio_StopModfilio();
    test_filio_StartModfilio(&g_next);
    g_calls[0] = '\0';

    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        void *handle;

        g_result = 0;
        assert_null(g_layer->Open(path, modes[i]));
        g_result = -7;
        handle = g_layer->Open(path, modes[i]);
        assert_non_null(handle);
        snprintf(expected, sizeof(expected), "open %p %p;open %p %p;", (const void *)path, (const void *)modes[i],
                 (const void *)path, (const void *)modes[i]);
        assert_string_equal(g_calls, expected);
        g_calls[0] = '\0';

        assert_int_equal(g_layer->Read(handle, buffer, -3), -7);
        assert_int_equal(g_layer->Write(handle, buffer, 0xFFFFFFFF), -7);
        assert_int_equal(g_layer->Tell(handle), -7);
        assert_int_equal(g_layer->Seek(handle, INT_MIN, 9), -7);
        assert_int_equal(g_layer->Flush(handle), -7);
        g_layer->Close(handle);
        snprintf(expected, sizeof(expected),
                 "read 1 %p -3;write 1 %p 4294967295;tell 1;seek 1 -2147483648 9;flush 1;close 1;", (void *)buffer,
                 (void *)buffer);
        assert_string_equal(g_calls, expected);
        g_calls[0] = '\0';
    }

    assert_string_equal(g_log, "");
}

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

static void test_modfilio_does_not_start_without_the_next_layer(void **state)
{
    (void)state;
    test_filio_StopLayers();
    test_filio_StopModfilio();
    assert_int_equal(test_filio_Services, 0);
    test_filio_Messages = 0;

    assert_int_equal(modfilio_Init(&test_filio_Share, NULL), 0);
    assert_int_equal(modfilio_Startup(), -1);
    assert_int_equal(test_filio_Messages, 1);
    assert_int_equal(test_filio_Services, 0);
    modfilio_Shutdown();
}

#define TEST_MODFILIO(test) cmocka_unit_test_setup_teardown(test, setup, teardown)

int main(void)
{
    const struct CMUnitTest modfilio_tests[] = {
        TEST_MODFILIO(test_modfilio_replaces_and_adds_files),
        TEST_MODFILIO(test_modfilio_an_empty_file_is_empty),
        TEST_MODFILIO(test_modfilio_the_first_mod_wins),
        TEST_MODFILIO(test_modfilio_finds_every_spelling_the_bundles_know),
        TEST_MODFILIO(test_modfilio_the_longest_path_is_found),
        TEST_MODFILIO(test_modfilio_a_locked_file_gives_the_next_one),
        TEST_MODFILIO(test_modfilio_a_changed_file_gives_the_next_one),
        TEST_MODFILIO(test_modfilio_a_failed_read_gives_nothing_and_stays),
        TEST_MODFILIO(test_modfilio_the_language_table_comes_from_a_mod),
        TEST_MODFILIO(test_modfilio_the_language_table_of_a_mod_replaces_that_of_the_game),
        TEST_MODFILIO(test_modfilio_without_one_in_a_mod_the_language_table_is_that_of_the_game),
        TEST_MODFILIO(test_modfilio_without_any_language_table_the_fallbacks_count),
        TEST_MODFILIO(test_modfilio_an_empty_language_table_has_no_way_back),
        TEST_MODFILIO(test_modfilio_a_locked_language_table_gives_the_next_one),
        TEST_MODFILIO(test_modfilio_only_the_path_of_the_game_finds_the_language_table),
        TEST_MODFILIO(test_modfilio_every_reading_mode_gives_the_same_bytes),
        TEST_MODFILIO(test_modfilio_writing_goes_to_the_disk),
        TEST_MODFILIO(test_modfilio_commands_are_no_files),
        TEST_MODFILIO(test_modfilio_a_command_closes_what_it_opened),
        TEST_MODFILIO(test_modfilio_the_position_is_that_of_a_bundled_file),
        TEST_MODFILIO(test_modfilio_a_read_ends_with_the_file),
        TEST_MODFILIO(test_modfilio_the_cache_keeps_a_file_of_a_mod),
        TEST_MODFILIO(test_modfilio_open_files_outlive_a_disk_swap),
        TEST_MODFILIO(test_modfilio_a_file_locked_between_two_opens_mixes_pages),
        TEST_MODFILIO(test_modfilio_zfilio_unpacks_a_file_of_a_mod),
        TEST_MODFILIO(test_modfilio_the_streamer_plays_a_film_of_a_mod),
        TEST_MODFILIO(test_modfilio_the_stop_closes_open_files),
        TEST_MODFILIO(test_modfilio_each_file_of_a_mod_is_logged_once),
        TEST_MODFILIO(test_modfilio_without_memory_nothing_stays_open),
        TEST_MODFILIO(test_modfilio_without_mods_every_call_goes_on_unchanged),
        TEST_MODFILIO(test_modfilio_does_not_start_without_the_next_layer),
    };

    return cmocka_run_group_tests(modfilio_tests, NULL, NULL);
}
