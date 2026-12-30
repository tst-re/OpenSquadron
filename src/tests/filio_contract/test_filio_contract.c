/**
 * @file test_filio_contract.c
 * @brief Checks the layers of the FILIO chain against their contract, and a layer that replaces files of the bundles.
 *
 * stdio works on files in the temporary folder of Windows. The other layers read from a layer in memory.
 */

#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <cmocka.h>

#include "filio_contract.h"
#include "filio_modfilio.h"
#include "filio_replacing_layer.h"
#include "filio_test_files.h"
#include "filio_test_layers.h"
#include "insane/bundle.h"
#include "insane/cache.h"
#include "insane/stdfile.h"
#include "insane/stdio.h"
#include "insane/zfilio.h"
#include "modfilio/modfilio.h"
#include "mods/mods.h"
#include "mods_test_folder.h"

/* Layer in memory */

static void start_memory(const unsigned char *content)
{
    test_filio_Reset();
    test_filio_AddFile("\\DIR\\FILE.BIN", content, TEST_CONTRACT_SIZE);
}

/* Stops all layers. A layer that leaves a file open or keeps memory fails the test. */
static void stop_layers(void)
{
    int open_handles;
    int allocations;

    test_filio_StopLayers();
    open_handles = test_filio_OpenHandles;
    allocations = test_filio_Allocations;
    test_filio_Reset();
    assert_int_equal(open_handles, 0);
    assert_int_equal(allocations, 0);
}

/* stdio */

static char g_disk_path[MAX_PATH];
static char g_new_disk_path[MAX_PATH];

static int find_temporary_folder(void **state)
{
    char folder[MAX_PATH - 64];

    (void)state;

    if (GetTempPathA(sizeof(folder), folder) == 0)
    {
        return -1;
    }

    snprintf(g_disk_path, sizeof(g_disk_path), "%stest_filio_contract_%lu.bin", folder, GetCurrentProcessId());
    snprintf(g_new_disk_path, sizeof(g_new_disk_path), "%stest_filio_contract_%lu_new.bin", folder,
             GetCurrentProcessId());

    return 0;
}

static void start_stdio(const unsigned char *content)
{
    FILE *file;

    assert_int_equal(fopen_s(&file, g_disk_path, "wb"), 0);
    assert_int_equal(fwrite(content, 1, TEST_CONTRACT_SIZE, file), TEST_CONTRACT_SIZE);
    assert_int_equal(fclose(file), 0);
}

/* Windows deletes no file that is open, so this also finds a handle that was not closed. */
static void stop_stdio(void)
{
    assert_true(DeleteFileA(g_disk_path));
    assert_true(DeleteFileA(g_new_disk_path) || GetLastError() == ERROR_FILE_NOT_FOUND);
}

/* bundle */

static void start_bundle_with(const char *name, const void *data, int size)
{
    struct test_filio_entry entry = {name, data, size};

    test_filio_Reset();
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(&entry, 1, 1));
    test_filio_StartBundle(&test_filio_Memory);
}

static void start_bundle(const unsigned char *content)
{
    start_bundle_with("\\DIR\\FILE.BIN", content, TEST_CONTRACT_SIZE);
}

static void start_bundle_with_loose_file(const unsigned char *content)
{
    start_bundle_with("\\DIR\\OTHER.BIN", "other", 5);
    test_filio_AddFile("\\DIR\\FILE.BIN", content, TEST_CONTRACT_SIZE);
}

/* ZFilio */

static unsigned char g_gzip[TEST_GZIP_CAPACITY(TEST_CONTRACT_SIZE)];

static void start_zfilio(const unsigned char *content)
{
    start_bundle(content);
    test_filio_StartZfilio(&bundle_FilioVtable_634850);
}

static void start_zfilio_with_packed_file(const unsigned char *content)
{
    start_bundle_with("\\DIR\\FILE.ZNM", g_gzip, test_filio_BuildGzip(content, TEST_CONTRACT_SIZE, g_gzip));
    test_filio_StartZfilio(&bundle_FilioVtable_634850);
}

/* cache */

static void start_cache(const unsigned char *content)
{
    start_bundle(content);
    test_filio_StartCache(&bundle_FilioVtable_634850, TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
}

/* No file is small enough to be kept. */
static void start_cache_that_keeps_nothing(const unsigned char *content)
{
    start_bundle(content);
    test_filio_StartCache(&bundle_FilioVtable_634850, TEST_CACHE_TOTAL_LIMIT, 0);
}

/* stdfile */

static void start_stdfile(const unsigned char *content)
{
    start_cache(content);
    test_filio_StartStdfile(&cache_FilioVtable_634C98);
}

/* Replacing layer */

static void start_replacing_with_replaced_file(const unsigned char *content)
{
    start_bundle_with("\\DIR\\FILE.BIN", "original", 8);
    test_filio_AddFile(TEST_REPLACING_FOLDER "\\DIR\\FILE.BIN", content, TEST_CONTRACT_SIZE);
}

/* The layer for files of mods */

#define TEST_MOD_PATH "\\SCOUNDREL\\DATA\\FILE.BIN"
#define TEST_MOD_NEW_PATH "\\SCOUNDREL\\DATA\\NEW.BIN"

/* Starts the layer with a mod that has one file. */
static void start_modfilio_with(const char *file, const void *data, size_t size)
{
    assert_true(test_mods_CreateFolder());
    assert_true(test_mods_WriteFile("mods.txt", "mod", 3));
    assert_true(test_mods_WriteFile(file, data, size));
    assert_true(mods_Start(test_mods_Folder()));
    test_filio_StartModfilio(&bundle_FilioVtable_634850);
}

static void start_modfilio(const unsigned char *content)
{
    start_bundle_with(TEST_MOD_PATH, "original", 8);
    start_modfilio_with("mod/bundle/SCOUNDREL/DATA/FILE.BIN", content, TEST_CONTRACT_SIZE);
}

static void start_modfilio_without_the_file(const unsigned char *content)
{
    start_bundle_with(TEST_MOD_PATH, content, TEST_CONTRACT_SIZE);
    start_modfilio_with("mod/bundle/SCOUNDREL/DATA/OTHER.BIN", "other", 5);
}

/* Windows deletes no file that is open, so this also finds a file of the mod that was not closed. */
static void stop_modfilio(void)
{
    bool is_deleted;

    test_filio_StopLayers();
    test_filio_StopModfilio();
    mods_Stop();
    is_deleted = test_mods_DeleteFolder();
    stop_layers();
    assert_true(is_deleted);
}

static const struct test_contract_layer g_layers[] = {
    {"memory", &test_filio_Memory, start_memory, stop_layers, "\\DIR\\FILE.BIN", "\\DIR\\NEW.BIN"},
    {"stdio", &stdio_FilioVtable_634FC8, start_stdio, stop_stdio, g_disk_path, g_new_disk_path},
    {"bundle, bundled file", &bundle_FilioVtable_634850, start_bundle, stop_layers, "\\DIR\\FILE.BIN",
     "\\DIR\\NEW.BIN"},
    {"bundle, loose file", &bundle_FilioVtable_634850, start_bundle_with_loose_file, stop_layers, "\\DIR\\FILE.BIN",
     "\\DIR\\NEW.BIN"},
    {"ZFilio, plain file", &zfilio_FilioVtable_634580, start_zfilio, stop_layers, "\\DIR\\FILE.BIN", "\\DIR\\NEW.BIN"},
    {"ZFilio, packed file", &zfilio_FilioVtable_634580, start_zfilio_with_packed_file, stop_layers, "\\DIR\\FILE.ZNM",
     "\\DIR\\NEW.ZNM"},
    {"cache, file kept", &cache_FilioVtable_634C98, start_cache, stop_layers, "\\DIR\\FILE.BIN", "\\DIR\\NEW.BIN"},
    {"cache, file too large", &cache_FilioVtable_634C98, start_cache_that_keeps_nothing, stop_layers, "\\DIR\\FILE.BIN",
     "\\DIR\\NEW.BIN"},
    /* The table of stdfile starts with the seven functions of a layer. */
    {"stdfile", (struct insane_filio_vtable *)&stdfile_FileVtable_634178, start_stdfile, stop_layers, "\\DIR\\FILE.BIN",
     "\\DIR\\NEW.BIN"},
    {"replacing layer, replaced file", &test_replacing_Filio, start_replacing_with_replaced_file, stop_layers,
     "\\DIR\\FILE.BIN", "\\DIR\\NEW.BIN"},
    {"replacing layer, file passed on", &test_replacing_Filio, start_bundle, stop_layers, "\\DIR\\FILE.BIN",
     "\\DIR\\NEW.BIN"},
    {"modfilio, file of a mod", &modfilio_FilioVtable, start_modfilio, stop_modfilio, TEST_MOD_PATH, TEST_MOD_NEW_PATH},
    {"modfilio, file passed on", &modfilio_FilioVtable, start_modfilio_without_the_file, stop_modfilio, TEST_MOD_PATH,
     TEST_MOD_NEW_PATH},
};

#define LAYER_COUNT (sizeof(g_layers) / sizeof(g_layers[0]))

/* stdio: what the contract leaves open */

static int start_stdio_file(void **state)
{
    static const unsigned char content[TEST_CONTRACT_SIZE] = {0};

    (void)state;
    start_stdio(content);

    return 0;
}

static int stop_stdio_file(void **state)
{
    (void)state;
    stop_stdio();

    return 0;
}

static void test_stdio_keeps_a_position_past_the_end(void **state)
{
    void *handle;
    char byte;

    (void)state;
    handle = stdio_Open_520A93(g_disk_path, "rb");
    assert_non_null(handle);
    assert_int_equal(stdio_Seek_520B17(handle, TEST_CONTRACT_SIZE + 10, SEEK_SET), 0);
    assert_int_equal(stdio_Tell_520B06(handle), TEST_CONTRACT_SIZE + 10);
    assert_int_equal(stdio_Read_520AD0(handle, &byte, 1), 0);
    assert_int_equal(stdio_Close_520ABF(handle), 0);
}

/* A layer that replaces files, between ZFilio and bundle */

static const struct test_filio_entry g_bundled[] = {
    {"\\DIR\\A.TXT", "bundled a", 9},
    {"\\DIR\\B.TXT", "bundled b", 9},
    {"\\DIR\\MOVIE.ZNM", "plain movie", 11},
};

static int start_chain(void **state)
{
    (void)state;
    test_filio_Reset();
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_bundled, 3, 1));
    test_filio_StartBundle(&test_filio_Memory);
    test_filio_StartZfilio(&test_replacing_Filio);

    return 0;
}

static int stop_chain(void **state)
{
    (void)state;
    stop_layers();

    return 0;
}

static void add_replacement(const char *path, const void *data, int size)
{
    char name[300];

    snprintf(name, sizeof(name), "%s%s", TEST_REPLACING_FOLDER, path);
    test_filio_AddFile(name, data, size);
}

/* Reads @p path through @p layer, measures its size first, and compares it with @p text. */
static void expect_text_from(struct insane_filio_vtable *layer, const char *path, const char *text)
{
    char buffer[64];
    void *handle = layer->Open(path, "rb");
    int size;

    assert_non_null(handle);
    layer->Seek(handle, 0, SEEK_END);
    size = layer->Tell(handle);
    layer->Seek(handle, 0, SEEK_SET);
    assert_int_equal(size, (int)strlen(text));
    assert_int_equal(layer->Read(handle, buffer, size), size);
    assert_memory_equal(buffer, text, (size_t)size);
    layer->Close(handle);
}

static void expect_text(const char *path, const char *text)
{
    expect_text_from(&zfilio_FilioVtable_634580, path, text);
}

static void test_replacing_layer_replaces_and_adds_files(void **state)
{
    (void)state;
    add_replacement("\\DIR\\A.TXT", "new a", 5);
    add_replacement("\\DIR\\C.TXT", "added c", 7);

    expect_text("\\DIR\\A.TXT", "new a");
    expect_text("C:\\DIR\\\\A.TXT", "new a"); /* the same full path */
    expect_text("\\DIR\\C.TXT", "added c");
    expect_text("\\DIR\\B.TXT", "bundled b");
    assert_null(zfilio_FilioVtable_634580.Open("\\DIR\\NONE.TXT", "rb"));
}

static void test_replacing_layer_compares_the_case(void **state)
{
    (void)state;
    add_replacement("\\DIR\\a.txt", "new a", 5);

    expect_text("\\DIR\\A.TXT", "bundled a");
    expect_text("\\DIR\\a.txt", "new a");
}

static void test_replacing_layer_passes_writes_on(void **state)
{
    void *handle;

    (void)state;
    add_replacement("\\DIR\\A.TXT", "new a", 5);

    handle = zfilio_FilioVtable_634580.Open("\\DIR\\A.TXT", "wb");
    assert_non_null(handle);
    assert_int_equal(zfilio_FilioVtable_634580.Write(handle, "written", 7), 7);
    zfilio_FilioVtable_634580.Close(handle);

    assert_int_equal(test_filio_FindFile("\\DIR\\A.TXT")->size, 7);
    expect_text("\\DIR\\A.TXT", "new a");
}

static void test_replacing_layer_passes_the_disk_swap_on(void **state)
{
    (void)state;
    expect_text("\\DIR\\B.TXT", "bundled b");
    assert_int_equal(test_filio_OpenHandles, 1); /* the archive */
    assert_null(zfilio_FilioVtable_634580.Open("$PRE_DISK_SWAP$", "rb"));
    assert_int_equal(test_filio_OpenHandles, 0);
    expect_text("\\DIR\\B.TXT", "bundled b");
}

static void test_replacing_layer_replaces_a_znm_file_with_a_packed_one(void **state)
{
    static const char text[] = "packed movie";
    unsigned char gzip[TEST_GZIP_CAPACITY(sizeof(text))];
    int size = test_filio_BuildGzip((const unsigned char *)text, (int)strlen(text), gzip);

    (void)state;
    add_replacement("\\DIR\\MOVIE.ZNM", gzip, size);

    expect_text("\\DIR\\MOVIE.ZNM", text);
}

static void test_replacing_layer_replaces_a_znm_file_with_a_plain_one(void **state)
{
    (void)state;
    expect_text("\\DIR\\MOVIE.ZNM", "plain movie");
    add_replacement("\\DIR\\MOVIE.ZNM", "another movie", 13);

    expect_text("\\DIR\\MOVIE.ZNM", "another movie");
}

/* Without this the two rows of the cache could test the same way through it. */
static void test_the_rows_of_the_cache_differ(void **state)
{
    static const unsigned char content[TEST_CONTRACT_SIZE] = {0};
    struct insane_filio_vtable *cache = &cache_FilioVtable_634C98;

    (void)state;
    start_cache(content);
    cache->Close(cache->Open("\\DIR\\FILE.BIN", "rb"));
    assert_int_equal(cache_TotalCached_6B907C, TEST_CONTRACT_SIZE);
    stop_layers();

    start_cache_that_keeps_nothing(content);
    cache->Close(cache->Open("\\DIR\\FILE.BIN", "rb"));
    assert_int_equal(cache_TotalCached_6B907C, 0);
    stop_layers();
}

static void test_cache_keeps_a_file_until_the_disk_swap(void **state)
{
    struct insane_filio_vtable *cache = &cache_FilioVtable_634C98;

    (void)state;
    test_filio_StartCache(&test_replacing_Filio, TEST_CACHE_TOTAL_LIMIT, TEST_CACHE_FILE_LIMIT);
    add_replacement("\\DIR\\A.TXT", "new a", 5);

    expect_text_from(cache, "\\DIR\\A.TXT", "new a");
    expect_text_from(cache, "\\DIR\\B.TXT", "bundled b");
    add_replacement("\\DIR\\B.TXT", "new b", 5);
    expect_text_from(cache, "\\DIR\\B.TXT", "bundled b");

    assert_null(cache->Open("$CACHE_PRE_DISK_SWAP$", "rb"));
    expect_text_from(cache, "\\DIR\\B.TXT", "new b");
}

int main(void)
{
    static struct CMUnitTest contract_tests[LAYER_COUNT * TEST_CONTRACT_TESTS];
    const struct CMUnitTest layer_tests[] = {
        cmocka_unit_test_setup_teardown(test_stdio_keeps_a_position_past_the_end, start_stdio_file, stop_stdio_file),
        cmocka_unit_test_setup_teardown(test_replacing_layer_replaces_and_adds_files, start_chain, stop_chain),
        cmocka_unit_test_setup_teardown(test_replacing_layer_compares_the_case, start_chain, stop_chain),
        cmocka_unit_test_setup_teardown(test_replacing_layer_passes_writes_on, start_chain, stop_chain),
        cmocka_unit_test_setup_teardown(test_replacing_layer_passes_the_disk_swap_on, start_chain, stop_chain),
        cmocka_unit_test_setup_teardown(test_replacing_layer_replaces_a_znm_file_with_a_packed_one, start_chain,
                                        stop_chain),
        cmocka_unit_test_setup_teardown(test_replacing_layer_replaces_a_znm_file_with_a_plain_one, start_chain,
                                        stop_chain),
        cmocka_unit_test(test_the_rows_of_the_cache_differ),
        cmocka_unit_test_setup_teardown(test_cache_keeps_a_file_until_the_disk_swap, start_chain, stop_chain),
    };

    size_t i;
    int failures;

    for (i = 0; i < LAYER_COUNT; ++i)
    {
        test_contract_AddTests(&g_layers[i], &contract_tests[i * TEST_CONTRACT_TESTS]);
    }

    failures = cmocka_run_group_tests(contract_tests, find_temporary_folder, NULL);
    failures += cmocka_run_group_tests(layer_tests, find_temporary_folder, NULL);

    return failures;
}
