/**
 * @file test_filio.c
 * @brief Unit tests of the bundle layer of FILIO on synthetic files.
 *
 * The layers read from a layer that keeps the files in memory (filio_test_layers.h). The bundles are built in
 * memory too (filio_test_files.h).
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "filio_test_files.h"
#include "filio_test_layers.h"
#include "insane/bundle.h"
#include "insane/filio.h"
#include "lecshare/config.h"

static const struct test_filio_entry g_files_abc[] = {
    {"\\DIR\\A.TXT", "alpha", 5},
    {"\\DIR\\B.TXT", "bravo-bravo", 11},
    {"\\DIR\\SUB\\C.TXT", "charlie", 7},
};

/* ------------------------------------------------------------------ */
/*  Layer setup                                                        */
/* ------------------------------------------------------------------ */

static void start_bundle(void)
{
    test_filio_StartBundle(&test_filio_Memory);
}

static int setup(void **state)
{
    (void)state;
    test_filio_Reset();

    return 0;
}

static int teardown(void **state)
{
    (void)state;
    test_filio_StopLayers();
    test_filio_Reset();

    return 0;
}

/* Opens @p path in the bundle layer and reads it whole into @p out; returns the length read or -1. */
static int read_bundled(const char *path, char *out, int size)
{
    struct bundle_file_handle *handle = bundle_Open_51ED88((char *)path, "rb");
    int length;

    if (!handle)
    {
        return -1;
    }
    length = bundle_Read_51F725(handle, out, size);
    bundle_CloseHandle_51F6D7(handle);
    return length;
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: valid files                                          */
/* ------------------------------------------------------------------ */

static void test_bundle_open_finds_every_file(void **state)
{
    char buffer[32];
    int i;

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();

    for (i = 0; i < 3; ++i)
    {
        int length = read_bundled(g_files_abc[i].name, buffer, sizeof(buffer));
        assert_int_equal(length, g_files_abc[i].size);
        assert_memory_equal(buffer, g_files_abc[i].data, (size_t)length);
    }
    assert_int_equal(test_filio_Messages, 0);
}

static void test_bundle_open_ignores_case(void **state)
{
    char buffer[32];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();

    assert_int_equal(read_bundled("\\dir\\sub\\c.txt", buffer, sizeof(buffer)), 7);
    assert_memory_equal(buffer, "charlie", 7);
}

static void test_bundle_open_prefixes_relative_path_with_data_path(void **state)
{
    char buffer[32];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\dir\\", 0), 0);

    assert_int_equal(read_bundled("b.txt", buffer, sizeof(buffer)), 11);
    assert_memory_equal(buffer, "bravo-bravo", 11);
}

static void test_bundle_seek_and_tell_stay_inside_the_file(void **state)
{
    struct bundle_file_handle *handle;
    char buffer[32];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();

    handle = bundle_Open_51ED88("\\DIR\\B.TXT", "rb");
    assert_non_null(handle);
    bundle_Seek_51F8CF(handle, 6, 0);
    assert_int_equal(bundle_Tell_51F89F(handle), 6);
    assert_int_equal(bundle_Read_51F725(handle, buffer, sizeof(buffer)), 5);
    assert_memory_equal(buffer, "bravo", 5);
    bundle_Seek_51F8CF(handle, -3, 2);
    assert_int_equal(bundle_Read_51F725(handle, buffer, 2), 2);
    assert_memory_equal(buffer, "av", 2);
    bundle_Seek_51F8CF(handle, 100, 0);
    assert_int_equal(bundle_Tell_51F89F(handle), 11);
    bundle_Seek_51F8CF(handle, -100, 1);
    assert_int_equal(bundle_Tell_51F89F(handle), 0);
    bundle_CloseHandle_51F6D7(handle);
}

static void test_bundle_open_passes_missing_file_to_next_layer(void **state)
{
    char buffer[32];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    test_filio_AddFile("\\DIR\\LOOSE.TXT", "loose", 5);
    start_bundle();

    assert_int_equal(read_bundled("\\DIR\\LOOSE.TXT", buffer, sizeof(buffer)), 5);
    assert_memory_equal(buffer, "loose", 5);
    assert_null(bundle_Open_51ED88("\\DIR\\NONE.TXT", "rb"));
}

static void test_bundle_open_for_writing_skips_bundles(void **state)
{
    struct bundle_file_handle *handle;

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();

    handle = bundle_Open_51ED88("\\DIR\\A.TXT", "wb");
    assert_non_null(handle);
    assert_non_null(handle->chainHandle); /* a new file in the next layer */
    bundle_CloseHandle_51F6D7(handle);
}

static void test_bundle_directory_only_reads_data_from_prefix(void **state)
{
    char buffer[32];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 0));
    test_filio_AddBundle("SOURCE\\BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_ADD_CONFIG_STRING, "SOURCE\\", 0), 0);

    assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 5);
    assert_memory_equal(buffer, "alpha", 5);
}

static void test_bundle_startup_skips_a_file_that_is_not_a_bundle(void **state)
{
    char buffer[32];

    (void)state;
    test_filio_AddFile("BUNDLE.000", "ifpr-not-a-bundle", 17);
    test_filio_AddBundle("BUNDLE.001", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();

    assert_int_equal(test_filio_Messages, 1);
    assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 5);
}

static void test_bundle_cleanup_closes_the_archive(void **state)
{
    char buffer[32];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 5);
    assert_int_equal(test_filio_OpenHandles, 1);

    test_filio_StopLayers();
    assert_int_equal(test_filio_OpenHandles, 0);
    assert_int_equal(test_filio_Allocations, 0);
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: full path                                            */
/* ------------------------------------------------------------------ */

static void test_bundle_full_path_is_the_name_in_the_bundles(void **state)
{
    static const struct
    {
        const char *path;
        const char *full_path;
    } cases[] = {
        {"Menu\\a.txt", "\\data\\Menu\\a.txt"},     /* the data path in front, the case kept */
        {"\\Menu\\a.txt", "\\Menu\\a.txt"},         /* absolute */
        {"C:\\Menu\\a.txt", "\\Menu\\a.txt"},       /* drive */
        {"\\\\Menu\\\\\\\\a.txt", "\\Menu\\a.txt"}, /* repeated backslashes */
        {"a", "\\data\\a"},
    };

    char full_path[BUNDLE_FULL_PATH_SIZE];
    size_t i;

    (void)state;
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\data\\", 0), 0);

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        assert_int_equal(bundle_GetFullPath(cases[i].path, full_path), 1);
        assert_string_equal(full_path, cases[i].full_path);
    }

    /* The drive of the data path is cut off too. */
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "D:\\data\\", 0), 0);
    assert_int_equal(bundle_GetFullPath("a", full_path), 1);
    assert_string_equal(full_path, "\\data\\a");
}

static void test_bundle_full_path_refuses_what_does_not_fit(void **state)
{
    char path[BUNDLE_FULL_PATH_SIZE + 1];
    char full_path[BUNDLE_FULL_PATH_SIZE];

    (void)state;
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\data\\", 0), 0);

    assert_int_equal(bundle_GetFullPath("", full_path), 0);
    assert_string_equal(full_path, "");

    memset(path, 'x', sizeof(path));
    path[BUNDLE_FULL_PATH_SIZE - 1 - 6] = 0; /* with the 6 characters of the data path it fills the buffer */
    assert_int_equal(bundle_GetFullPath(path, full_path), 1);
    assert_int_equal(strlen(full_path), BUNDLE_FULL_PATH_SIZE - 1);

    path[BUNDLE_FULL_PATH_SIZE - 1 - 6] = 'x';
    path[BUNDLE_FULL_PATH_SIZE - 6] = 0;
    assert_int_equal(bundle_GetFullPath(path, full_path), 0);
    assert_string_equal(full_path, "");
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: extra path                                           */
/* ------------------------------------------------------------------ */

static void set_extra_path(const char *path)
{
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_EXTRA_PATH, path, 0), 0);
}

/* Opens @p path and checks that it holds @p text. */
static void expect_text(const char *path, const char *text)
{
    char buffer[32];
    int length = read_bundled(path, buffer, sizeof(buffer));

    assert_int_equal(length, (int)strlen(text));
    assert_memory_equal(buffer, text, (size_t)length);
}

static void test_bundle_extra_path_comes_before_the_bundles(void **state)
{
    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    test_filio_AddFile("EXTRA\\DIR\\A.TXT", "extra", 5);
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\dir\\", 0), 0);
    set_extra_path("EXTRA");

    expect_text("\\DIR\\A.TXT", "extra");
    expect_text("a.txt", "extra");            /* the data path in front */
    expect_text("\\\\DIR\\\\A.TXT", "extra"); /* pairs of backslashes */
    expect_text("C:\\DIR\\A.TXT", "extra");   /* the drive is cut off */
}

static void test_bundle_extra_path_falls_back_to_the_bundles_and_the_disk(void **state)
{
    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    test_filio_AddFile("\\DIR\\LOOSE.TXT", "loose", 5);
    start_bundle();
    set_extra_path("EXTRA");

    expect_text("\\DIR\\A.TXT", "alpha");
    expect_text("\\DIR\\LOOSE.TXT", "loose");
    assert_null(bundle_Open_51ED88("\\DIR\\NONE.TXT", "rb"));
}

static void test_bundle_extra_path_takes_files_opened_for_writing(void **state)
{
    struct bundle_file_handle *handle;

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();
    set_extra_path("EXTRA");

    handle = bundle_Open_51ED88("\\DIR\\A.TXT", "wb");
    assert_non_null(handle);
    assert_int_equal(bundle_Write_51F86C(handle, "new", 3), 3);
    bundle_CloseHandle_51F6D7(handle);

    assert_null(test_filio_FindFile("\\DIR\\A.TXT"));
    assert_non_null(test_filio_FindFile("EXTRA\\DIR\\A.TXT"));
    expect_text("\\DIR\\A.TXT", "new");
}

static void test_bundle_extra_path_is_skipped_when_the_path_does_not_fit(void **state)
{
    char name[210];
    char extra_name[210 + 8];
    int name_length;

    (void)state;
    start_bundle();
    set_extra_path("EXTRA");

    /* 199 characters with the extra path fit its buffer of 200 bytes, 200 do not. */
    for (name_length = 194; name_length <= 195; ++name_length)
    {
        name[0] = '\\';
        memset(name + 1, 'n', (size_t)name_length - 1);
        name[name_length] = 0;
        snprintf(extra_name, sizeof(extra_name), "EXTRA%s", name);
        test_filio_AddFile(name, "disk", 4);
        test_filio_AddFile(extra_name, "extra", 5);

        expect_text(name, name_length == 194 ? "extra" : "disk");
    }
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: one path in two bundles                              */
/* ------------------------------------------------------------------ */

static const struct test_filio_entry g_first_copy[] = {{"\\SAME.TXT", "first", 5}, {"\\ONE.TXT", "one", 3}};
static const struct test_filio_entry g_second_copy[] = {{"\\SAME.TXT", "second", 6}, {"\\TWO.TXT", "two", 3}};

/* Adds 100 bytes of data to a bundle, so that it counts as one with data. */
static void enlarge_data(const char *name)
{
    unsigned char grown[2048] = {0};
    const struct test_filio_file *file = test_filio_FindFile(name);
    int size = file->size + 100;

    assert_true(size <= (int)sizeof(grown));
    memcpy(grown, file->data, (size_t)file->size);
    test_filio_PutBe32(grown + 4, (uint32_t)(size - 8));
    test_filio_AddFile(name, grown, size);
}

static void test_bundle_same_path_comes_from_the_open_bundle(void **state)
{
    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_first_copy, 2, 1));
    test_filio_AddBundle("BUNDLE.001", test_filio_BuildBundle(g_second_copy, 2, 1));
    start_bundle();

    /* A read leaves the bundle open. */
    expect_text("\\ONE.TXT", "one");
    expect_text("\\SAME.TXT", "first");
    expect_text("\\TWO.TXT", "two");
    expect_text("\\SAME.TXT", "second");
}

static void test_bundle_same_path_comes_from_the_main_data_bundle(void **state)
{
    (void)state;
    /* The last bundle with data is the main one: number 1, as number 2 is directory-only. */
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_first_copy, 2, 1));
    test_filio_AddBundle("BUNDLE.001", test_filio_BuildBundle(g_second_copy, 2, 1));
    test_filio_AddBundle("BUNDLE.002", test_filio_BuildBundle(g_first_copy, 2, 0));
    enlarge_data("BUNDLE.000");
    enlarge_data("BUNDLE.001");
    start_bundle();
    assert_int_equal(bundle_FindLastDataBundle_51EC8A(), 1);

    expect_text("\\SAME.TXT", "second");
}

static void test_bundle_same_path_comes_from_the_first_loaded_bundle(void **state)
{
    (void)state;
    /* Bundles with less than 100 bytes of data: none is the main one. */
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_first_copy, 2, 1));
    test_filio_AddBundle("BUNDLE.001", test_filio_BuildBundle(g_second_copy, 2, 1));
    start_bundle();
    assert_int_equal(bundle_FindLastDataBundle_51EC8A(), -1);

    expect_text("\\SAME.TXT", "first");
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: damaged files                                        */
/* ------------------------------------------------------------------ */

/* Starts the layer on a damaged BUNDLE.000 and checks it is skipped as invalid (nothing found, no crash). */
static void expect_invalid_bundle(const unsigned char *bytes, int size)
{
    test_filio_AddFile("BUNDLE.000", bytes, size);
    start_bundle();
    assert_int_equal(test_filio_Messages, 1);
    assert_null(bundle_Open_51ED88("\\DIR\\A.TXT", "rb"));
    assert_int_equal(test_filio_Allocations, 0); /* no directory was kept */
}

static void test_bundle_truncated_prologue_is_invalid(void **state)
{
    struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);

    (void)state;
    expect_invalid_bundle(bundle.bytes, 10);
    free(bundle.bytes);
}

static void test_bundle_bad_magic_is_invalid(void **state)
{
    struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);

    (void)state;
    memcpy(bundle.bytes, "BUNX", 4);
    expect_invalid_bundle(bundle.bytes, bundle.size);
    free(bundle.bytes);
}

static void test_bundle_huge_directory_length_is_invalid(void **state)
{
    struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);

    (void)state;
    test_filio_PutBe32(bundle.bytes + 12, 0x7FFFFFFF);
    expect_invalid_bundle(bundle.bytes, bundle.size);
    free(bundle.bytes);
}

static void test_bundle_truncated_directory_is_invalid(void **state)
{
    struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);

    (void)state;
    expect_invalid_bundle(bundle.bytes, 16 + bundle.bnhd_length - 1);
    free(bundle.bytes);
}

static void test_bundle_bad_slot_count_is_invalid(void **state)
{
    static const uint32_t slot_counts[] = {0, 3, 0x20000, 0x80000000u};
    int i;

    (void)state;
    for (i = 0; i < 4; ++i)
    {
        struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);
        test_filio_PutLe32(bundle.bytes + 16 + 0x06, slot_counts[i]);
        expect_invalid_bundle(bundle.bytes, bundle.size);
        free(bundle.bytes);
        teardown(NULL);
        setup(NULL);
    }
}

static void test_bundle_entry_count_past_directory_is_invalid(void **state)
{
    static const uint32_t entry_counts[] = {4, 0xFFFF, 0x7FFFFFFF, 0xFFFFFFFFu};
    int i;

    (void)state;
    for (i = 0; i < 4; ++i)
    {
        struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);
        test_filio_PutLe32(bundle.bytes + 16 + 0x0A, entry_counts[i]);
        expect_invalid_bundle(bundle.bytes, bundle.size);
        free(bundle.bytes);
        teardown(NULL);
        setup(NULL);
    }
}

static void test_bundle_name_without_terminator_matches_nothing(void **state)
{
    static const struct test_filio_entry one[] = {{"\\A", "x", 1}};
    struct test_filio_bundle bundle = test_filio_BuildBundle(one, 1, 1);
    char path[260];
    int i;

    (void)state;
    /* Fill the whole 200-byte name field with an encoded 'A' run and no terminator, and point every hash slot
     * at it, so the lookup compares the names. */
    for (i = 0; i < 200; ++i)
    {
        bundle.bytes[test_filio_GetEntryOffset(0) + i] = (unsigned char)('A' ^ TEST_BUNDLE_KEY);
    }
    memset(bundle.bytes + 16 + TEST_BUNDLE_HEADER_SIZE, 0, 2 * TEST_BUNDLE_SLOTS);
    test_filio_AddBundle("BUNDLE.000", bundle);
    start_bundle();

    memset(path, 'A', 201);
    path[201] = 0;
    assert_null(bundle_Open_51ED88(path, "rb"));
}

static void test_bundle_entry_outside_the_data_reads_nothing(void **state)
{
    static const struct
    {
        int offset;
        int length;
    } cases[] = {
        {1000, 5},          /* past the end of the file */
        {-8, 5},            /* negative offset */
        {0, -5},            /* negative length */
        {0x7FFFFFF0, 0x40}, /* offset + length overflows */
    };

    char buffer[32];
    int i;

    (void)state;
    for (i = 0; i < 4; ++i)
    {
        struct test_filio_bundle bundle = test_filio_BuildBundle(g_files_abc, 3, 1);
        int entry;
        for (entry = 0; entry < 3; ++entry)
        {
            test_filio_PutLe32(bundle.bytes + test_filio_GetEntryOffset(entry) + 200, (uint32_t)cases[i].length);
            test_filio_PutLe32(bundle.bytes + test_filio_GetEntryOffset(entry) + 204, (uint32_t)cases[i].offset);
        }
        test_filio_AddBundle("BUNDLE.000", bundle);
        start_bundle();
        assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 0);
        teardown(NULL);
        setup(NULL);
    }
}

static void test_bundle_overlong_path_goes_to_next_layer(void **state)
{
    char path[400];

    (void)state;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\data\\", 0), 0);

    memset(path, 'x', sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    assert_null(bundle_Open_51ED88(path, "rb"));
    memset(path, 'x', 200);
    path[200] = 0;
    assert_null(bundle_Open_51ED88(path, "rb")); /* fits alone, not with the data path */
}

int main(void)
{
    const struct CMUnitTest filio_tests[] = {
        cmocka_unit_test_setup_teardown(test_bundle_open_finds_every_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_ignores_case, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_prefixes_relative_path_with_data_path, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_seek_and_tell_stay_inside_the_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_passes_missing_file_to_next_layer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_for_writing_skips_bundles, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_directory_only_reads_data_from_prefix, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_startup_skips_a_file_that_is_not_a_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_cleanup_closes_the_archive, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_full_path_is_the_name_in_the_bundles, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_full_path_refuses_what_does_not_fit, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_extra_path_comes_before_the_bundles, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_extra_path_falls_back_to_the_bundles_and_the_disk, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_extra_path_takes_files_opened_for_writing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_extra_path_is_skipped_when_the_path_does_not_fit, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_same_path_comes_from_the_open_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_same_path_comes_from_the_main_data_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_same_path_comes_from_the_first_loaded_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_truncated_prologue_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_bad_magic_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_huge_directory_length_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_truncated_directory_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_bad_slot_count_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_entry_count_past_directory_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_name_without_terminator_matches_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_entry_outside_the_data_reads_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_overlong_path_goes_to_next_layer, setup, teardown),
    };

    return cmocka_run_group_tests(filio_tests, NULL, NULL);
}
