/**
 * @file test_gsys.c
 * @brief Unit tests of the gsys library: registering packages and looking up paths in synthetic packages.
 *
 * The packages of the archive:
 * - "pkg": a file at the top level, nested directories, entries with every kind of size;
 * - "other": a file with the same path as one of "pkg", with another length;
 * - "damaged", "empty", "large", "outside" and those of add_damaged_packages: they cannot be registered;
 * - "sizes": files that cannot be loaded, and one that ends with the archive.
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

#include "gsys/memory.h"

#define TEST_PACKAGE_NAME "pkg"

static struct test_gsys_archive g_archive;
static int g_package_index = -1;

/* Synthetic packages */

static void add_main_package(void)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *outer;
    struct gsys_resource_entry *inner;
    struct gsys_resource_entry *entry;

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "readme", "abcd", 4);

    outer = test_gsys_OpenDirectory(&package, "dir");
    test_gsys_AddFile(&package, "inner", "wxyz", 4);
    inner = test_gsys_OpenDirectory(&package, "deep");
    test_gsys_AddFile(&package, "file", "12345", 5);
    test_gsys_CloseDirectory(&package, inner);
    test_gsys_AddFile(&package, "behind", "123456", 6);
    test_gsys_CloseDirectory(&package, outer);

    test_gsys_AddFile(&package, "last", "1234567", 7);
    test_gsys_AddFile(&package, "sixteen_letters_", "12345678", 8);

    entry = test_gsys_AddFile(&package, "second_size", "123456789", 9);
    entry->flags = GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE;
    entry->uncompressed_size = 3;

    entry = test_gsys_AddFile(&package, "packed", "123456789", 9);
    entry->uncompressed_size = 3;

    entry = test_gsys_AddFile(&package, "packed_cached", "123456789", 9);
    entry->flags = GSYS_ENTRY_FLAG_ALWAYS_CACHE;
    entry->uncompressed_size = 3;

    test_gsys_AddPackage(&g_archive, TEST_PACKAGE_NAME, &package);
}

/* A package with one directory of 2 files and a file behind it: 4 entries. The caller damages it. */
static struct gsys_resource_entry *init_tree_package(struct test_gsys_package *package)
{
    struct gsys_resource_entry *directory;

    test_gsys_InitPackage(package);
    directory = test_gsys_OpenDirectory(package, "dir");
    test_gsys_AddFile(package, "inner", "abcd", 4);
    test_gsys_AddFile(package, "second", "abcd", 4);
    test_gsys_CloseDirectory(package, directory);
    test_gsys_AddFile(package, "behind", "abcd", 4);

    return directory;
}

static void add_damaged_packages(void)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *directory;

    init_tree_package(&package)->subtree_bytes = 0;
    test_gsys_AddPackage(&g_archive, "span_zero", &package);

    init_tree_package(&package)->subtree_bytes += 1;
    test_gsys_AddPackage(&g_archive, "span_part", &package);

    init_tree_package(&package)->subtree_bytes = 5 * GSYS_RESOURCE_ENTRY_SIZE;
    test_gsys_AddPackage(&g_archive, "span_array", &package);

    /* The inner directory takes the entry behind its parent. */
    test_gsys_InitPackage(&package);
    directory = test_gsys_OpenDirectory(&package, "dir");
    test_gsys_OpenDirectory(&package, "deep")->subtree_bytes = 2 * GSYS_RESOURCE_ENTRY_SIZE;
    test_gsys_CloseDirectory(&package, directory);
    test_gsys_AddFile(&package, "behind", "abcd", 4);
    test_gsys_AddPackage(&g_archive, "span_parent", &package);

    init_tree_package(&package);
    package.directory_size = 4 * GSYS_RESOURCE_ENTRY_SIZE + 7;
    test_gsys_AddPackage(&g_archive, "size_part", &package);

    /* The directory lies before the package, in the bytes of another one. */
    init_tree_package(&package);
    package.data_start = -4 * GSYS_RESOURCE_ENTRY_SIZE;
    test_gsys_AddPackage(&g_archive, "before", &package);

    /* A name without NUL. The field behind it is 0, so it looks like a name that ends there. */
    init_tree_package(&package);
    test_gsys_AddPackage(&g_archive, "sixteen_letters_", &package);
}

/* Must be the last package: a file of it ends with the archive. */
static void add_sizes_package(void)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *to_the_end;
    struct gsys_resource_entry *past_the_end;
    struct gsys_resource_entry *entry;

    test_gsys_InitPackage(&package);
    to_the_end = test_gsys_AddFile(&package, "to_the_end", NULL, 0);
    past_the_end = test_gsys_AddFile(&package, "past_the_end", NULL, 0);
    test_gsys_AddFile(&package, "negative", "abcd", 4)->data_size = -5;
    test_gsys_AddFile(&package, "very_large", "abcd", 4)->data_size = 0x7FFFFFFF;
    test_gsys_AddFile(&package, "before", "abcd", 4)->data_offset = -16;

    entry = test_gsys_AddFile(&package, "second_negative", "abcd", 4);
    entry->flags = GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE;
    entry->uncompressed_size = -1;

    to_the_end->data_offset = 0;
    to_the_end->data_size =
        TEST_PACKAGE_HEADER_SIZE + package.payload_size + package.entry_count * GSYS_RESOURCE_ENTRY_SIZE;
    past_the_end->data_offset = 0;
    past_the_end->data_size = to_the_end->data_size + 1;
    test_gsys_AddPackage(&g_archive, "sizes", &package);
}

static void build_archive(void)
{
    static struct test_gsys_package package;

    test_gsys_InitArchive(&g_archive);
    add_main_package();

    /* The top bit of the directory size has no known meaning; the engine ignores it. */
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "readme", "0123456789", 10);
    package.directory_size = (int)(0x80000000u | GSYS_RESOURCE_ENTRY_SIZE);
    test_gsys_AddPackage(&g_archive, "other", &package);

    /* The directory lies behind the end of the archive. */
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "readme", "abcd", 4);
    package.data_start = TEST_MAX_ARCHIVE;
    test_gsys_AddPackage(&g_archive, "damaged", &package);

    test_gsys_InitPackage(&package);
    test_gsys_AddPackage(&g_archive, "empty", &package);

    /* The directory is larger than the archive, and than the memory of the engine. */
    test_gsys_InitPackage(&package);
    package.directory_size = 0x7FFFFFE0;
    test_gsys_AddPackage(&g_archive, "large", &package);

    /* The package itself lies behind the end of the archive. */
    test_gsys_InitPackage(&package);
    test_gsys_AddPackage(&g_archive, "outside", &package);
    g_archive.dictionary[g_archive.package_count - 1].data_offset = TEST_MAX_ARCHIVE;

    add_damaged_packages();
    add_sizes_package();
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

/* Every test starts with "pkg" as the only package. */
static int register_package(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    g_package_index = gsys_RegisterResource_586B90(TEST_PACKAGE_NAME);
    return g_package_index == 0 ? 0 : -1;
}

/* For tests of the start: the files are there, the manager is not running. */
static int stop_manager(void **state)
{
    (void)state;
    test_gsys_StopManager();
    return 0;
}

static int start_manager(void **state)
{
    (void)state;
    test_gsys_StopManager();
    return test_gsys_WriteArchive(&g_archive) && test_gsys_StartManager() ? 0 : -1;
}

/* Type layout */

static void test_gsys_resource_entry_layout_matches_the_file(void **state)
{
    (void)state;
    assert_int_equal(sizeof(struct gsys_resource_entry), 32);
    assert_int_equal(offsetof(struct gsys_resource_entry, data_offset), 0x00);
    assert_int_equal(offsetof(struct gsys_resource_entry, data_size), 0x04);
    assert_int_equal(offsetof(struct gsys_resource_entry, uncompressed_size), 0x08);
    assert_int_equal(offsetof(struct gsys_resource_entry, flags), 0x0C);
    assert_int_equal(offsetof(struct gsys_resource_entry, reserved_D), 0x0D);
    assert_int_equal(offsetof(struct gsys_resource_entry, subtree_bytes), 0x0E);
    assert_int_equal(offsetof(struct gsys_resource_entry, name), 0x10);
}

static void test_gsys_resource_dictionary_layout_matches_the_file(void **state)
{
    (void)state;
    assert_int_equal(sizeof(struct gsys_resource_dictionary), 32);
    assert_int_equal(offsetof(struct gsys_resource_dictionary, name), 0x00);
    assert_int_equal(offsetof(struct gsys_resource_dictionary, reserved_10), 0x10);
    assert_int_equal(offsetof(struct gsys_resource_dictionary, reserved_14), 0x14);
    assert_int_equal(offsetof(struct gsys_resource_dictionary, reserved_18), 0x18);
    assert_int_equal(offsetof(struct gsys_resource_dictionary, data_offset), 0x1C);
}

static void test_gsys_resource_handle_layout_is_24_bytes(void **state)
{
    (void)state;
    assert_int_equal(sizeof(struct gsys_resource_handle), 24);
    assert_int_equal(offsetof(struct gsys_resource_handle, status), 0x00);
    assert_int_equal(offsetof(struct gsys_resource_handle, reserved_1), 0x01);
    assert_int_equal(offsetof(struct gsys_resource_handle, resource), 0x04);
    assert_int_equal(offsetof(struct gsys_resource_handle, alloc), 0x08);
    assert_int_equal(offsetof(struct gsys_resource_handle, load_flags), 0x0C);
    assert_int_equal(offsetof(struct gsys_resource_handle, reserved_E), 0x0E);
    assert_int_equal(offsetof(struct gsys_resource_handle, resource_index), 0x10);
    assert_int_equal(offsetof(struct gsys_resource_handle, cache_data), 0x14);
}

/* gsys_GetResourceType_587390 */

static void test_gsys_GetResourceType_top_level_file_is_file(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "readme"), GSYS_RESOURCE_TYPE_FILE);
}

static void test_gsys_GetResourceType_file_in_directory_is_file(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "dir/inner"), GSYS_RESOURCE_TYPE_FILE);
}

static void test_gsys_GetResourceType_all_packages_finds_file(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceType_587390(-1, "dir/inner"), GSYS_RESOURCE_TYPE_FILE);
}

static void test_gsys_GetResourceType_directory_path_is_missing(void **state)
{
    (void)state;
    /* As in the original: the lookup descends into a matching directory only when another path segment
     * follows, so a path naming a directory is not found. */
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "dir"), GSYS_RESOURCE_TYPE_MISSING);
}

static void test_gsys_GetResourceType_unknown_name_is_missing(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "nothing"), GSYS_RESOURCE_TYPE_MISSING);
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "dir/nothing"), GSYS_RESOURCE_TYPE_MISSING);
}

static void test_gsys_GetResourceType_file_outside_its_directory_is_missing(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "inner"), GSYS_RESOURCE_TYPE_MISSING);
}

/* gsys_GetResourceLength_587480 */

static void test_gsys_GetResourceLength_file_returns_data_size(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceLength_587480(g_package_index, "dir/inner"), 4);
}

/* gsys_GetResourceLength_587480 and gsys_GetResourceLength_5873F0 */

static void test_gsys_GetResourceLength_uses_second_size_with_flag(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceLength_587480(g_package_index, "second_size"), 3);
    assert_int_equal(gsys_GetResourceLength_5873F0(g_package_index, "second_size"), 3);
}

static void test_gsys_GetResourceLength_missing_and_directory_are_0(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceLength_587480(g_package_index, "nothing"), 0);
    assert_int_equal(gsys_GetResourceLength_587480(g_package_index, "dir"), 0);
    assert_int_equal(gsys_GetResourceLength_5873F0(g_package_index, "nothing"), 0);
    assert_int_equal(gsys_GetResourceLength_5873F0(g_package_index, "dir"), 0);
}

/* A file that has a stored size next to its size is in the compressed form, unless its flag says otherwise. */
static void test_gsys_GetResourceLength_packed_file_is_0(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "packed"), GSYS_RESOURCE_TYPE_FILE);
    assert_int_equal(gsys_GetResourceLength_5873F0(g_package_index, "packed"), 0);
    assert_int_equal(gsys_GetResourceLength_587480(g_package_index, "packed"), 0);
    assert_int_equal(gsys_GetResourceLength_5873F0(g_package_index, "packed_cached"), 0);
    assert_int_equal(gsys_GetResourceLength_587480(g_package_index, "packed_cached"), 0);
}

/* Length by both functions; -1 = they differ. */
static int length_in_sizes(const char *path)
{
    int length = gsys_GetResourceLength_587480(1, path);

    return gsys_GetResourceLength_5873F0(1, path) == length ? length : -1;
}

static void test_gsys_GetResourceLength_negative_size_is_0(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("sizes"), 1);
    assert_int_equal(length_in_sizes("negative"), 0);
}

static void test_gsys_GetResourceLength_negative_second_size_is_0(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("sizes"), 1);
    assert_int_equal(length_in_sizes("second_negative"), 0);
}

static void test_gsys_GetResourceLength_negative_offset_is_0(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("sizes"), 1);
    assert_int_equal(length_in_sizes("before"), 0);
}

static void test_gsys_GetResourceLength_past_the_archive_is_0(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("sizes"), 1);
    assert_true(length_in_sizes("to_the_end") > 0);
    assert_int_equal(length_in_sizes("past_the_end"), 0);
    assert_int_equal(length_in_sizes("very_large"), 0);
}

/* gsys_FindResource_586FF0 and gsys_FindResource_587060 */

/* Length of the file a lookup in "pkg" finds, -1 = not found. The files have different lengths. */
static int found_length(const char *path)
{
    struct gsys_resource_entry *entry = gsys_FindResource_587060((unsigned int)g_package_index, path, 1);

    return entry != NULL ? entry->data_size : -1;
}

static void test_gsys_FindResource_finds_files_in_and_behind_directories(void **state)
{
    (void)state;
    assert_int_equal(found_length("readme"), 4);
    assert_int_equal(found_length("dir/deep/file"), 5);
    assert_int_equal(found_length("dir/behind"), 6);
    assert_int_equal(found_length("last"), 7);
}

static void test_gsys_FindResource_does_not_leave_the_directory(void **state)
{
    (void)state;
    assert_int_equal(found_length("dir/last"), -1);
    assert_int_equal(found_length("dir/deep/behind"), -1);
    assert_int_equal(found_length("dir/file"), -1);
}

static void test_gsys_FindResource_compares_case(void **state)
{
    (void)state;
    assert_int_equal(found_length("README"), -1);
    assert_int_equal(found_length("Dir/inner"), -1);
}

static void test_gsys_FindResource_compares_16_characters(void **state)
{
    (void)state;
    assert_int_equal(found_length("sixteen_letters_"), 8);
    assert_int_equal(found_length("sixteen_letters_and_more"), 8);
    assert_int_equal(found_length("sixteen_letters"), -1);
}

static void test_gsys_FindResource_ignores_segments_after_a_file(void **state)
{
    (void)state;
    assert_int_equal(found_length("readme/more"), 4);
    assert_int_equal(found_length("readme/"), 4);
}

static void test_gsys_FindResource_rejects_leading_slash_and_empty_path(void **state)
{
    (void)state;
    assert_int_equal(found_length("/readme"), -1);
    assert_int_equal(found_length(""), -1);
}

static void test_gsys_FindResource_cuts_a_long_path(void **state)
{
    char path[400];

    (void)state;
    memset(path, 'x', sizeof(path));
    path[sizeof(path) - 1] = '\0';
    memcpy(path, "dir/", 4);
    assert_int_equal(found_length(path), -1);

    memcpy(path, "readme/", 7);
    assert_int_equal(found_length(path), 4);
}

static void test_gsys_FindResource_long_path_without_slash_is_missing(void **state)
{
    char path[400];

    (void)state;
    memset(path, 'x', sizeof(path));
    path[sizeof(path) - 1] = '\0';
    assert_int_equal(found_length(path), -1);

    /* The longest path that keeps its slash. */
    path[254] = '\0';
    assert_int_equal(found_length(path), -1);
}

static void test_gsys_FindResource_unused_and_illegal_package_find_nothing(void **state)
{
    (void)state;
    assert_null(gsys_FindResource_587060(1, "readme", 1));
    assert_null(gsys_FindResource_587060(GSYS_RESOURCE_PACKAGE_COUNT, "readme", 1));
}

static void test_gsys_FindResource_all_packages_gives_the_package(void **state)
{
    int index = -1;

    (void)state;

    /* "last" is only in "pkg", which is in the second slot here. */
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    assert_int_equal(gsys_RegisterResource_586B90("other"), 0);
    assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), 1);
    assert_non_null(gsys_FindResource_586FF0(&index, "last", 1));
    assert_int_equal(index, 1);

    index = -1;
    assert_null(gsys_FindResource_586FF0(&index, "nothing", 1));
    assert_int_equal(index, -1);
}

static void test_gsys_FindResource_all_packages_takes_the_lowest_slot(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
    assert_int_equal(gsys_GetResourceLength_587480(-1, "readme"), 4);
    assert_int_equal(gsys_GetResourceLength_587480(1, "readme"), 10);

    /* The slot decides, not the order in the archive. */
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    assert_int_equal(gsys_RegisterResource_586B90("other"), 0);
    assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), 1);
    assert_int_equal(gsys_GetResourceLength_587480(-1, "readme"), 10);
}

/* gsys_RegisterResource_586B90 and gsys_UnregisterResource_586D40 */

static void test_gsys_RegisterResource_dictionary_holds_every_package(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetResourceDictionaryCount_6DF2B0(), g_archive.package_count);
}

static void test_gsys_RegisterResource_unknown_name_fails(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("nothing"), -1);
    assert_int_equal(gsys_RegisterResource_586B90("PKG"), -1);
}

static void test_gsys_RegisterResource_has_4_slots(void **state)
{
    int slot;

    (void)state;

    /* The same package may take more than one slot. */
    for (slot = 1; slot < GSYS_RESOURCE_PACKAGE_COUNT; ++slot)
    {
        assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), slot);
    }

    assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), -1);

    /* A free slot is used again. */
    assert_int_equal(gsys_UnregisterResource_586D40(2), 1);
    assert_int_equal(gsys_RegisterResource_586B90("other"), 2);
    assert_int_equal(gsys_GetResourceLength_587480(2, "readme"), 10);
}

static void test_gsys_RegisterResource_without_directory_takes_no_slot(void **state)
{
    static const char *const names[] = {"empty", "large", "outside"};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        assert_int_equal(gsys_RegisterResource_586B90(names[i]), -1);
    }

    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
}

/* A package that is refused takes no slot and no memory. */
static void assert_refused(const char *name)
{
    int free_memory = gsys_GetCurrentFreeMemory_584B00();

    assert_int_equal(gsys_RegisterResource_586B90(name), -1);
    assert_int_equal(gsys_UnregisterResource_586D40(1), 0);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
}

static void test_gsys_RegisterResource_directory_outside_is_refused(void **state)
{
    (void)state;
    assert_refused("damaged");
}

static void test_gsys_RegisterResource_directory_before_the_package_is_refused(void **state)
{
    (void)state;
    assert_refused("before");
}

static void test_gsys_RegisterResource_directory_size_with_a_part_entry_is_refused(void **state)
{
    (void)state;
    assert_refused("size_part");
}

static void test_gsys_RegisterResource_span_0_is_refused(void **state)
{
    (void)state;
    assert_refused("span_zero");
}

static void test_gsys_RegisterResource_span_with_a_part_entry_is_refused(void **state)
{
    (void)state;
    assert_refused("span_part");
}

static void test_gsys_RegisterResource_span_past_the_directory_is_refused(void **state)
{
    (void)state;
    assert_refused("span_array");
}

static void test_gsys_RegisterResource_span_past_the_parent_is_refused(void **state)
{
    (void)state;
    assert_refused("span_parent");
}

static void test_gsys_RegisterResource_name_without_nul_is_not_found(void **state)
{
    (void)state;
    assert_refused("sixteen_letters_");
}

static void test_gsys_RegisterResource_unreadable_directory_takes_no_slot(void **state)
{
    int position;

    (void)state;

    /* "other" is the second package. */
    memcpy(&position, g_archive.data + g_archive.dictionary[1].data_offset, sizeof(position));
    position += g_archive.dictionary[1].data_offset;
    assert_true(test_gsys_LockData(position, GSYS_RESOURCE_ENTRY_SIZE));
    assert_refused("other");

    test_gsys_UnlockData();
    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
}

static void test_gsys_UnregisterResource_removes_one_package(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
    assert_int_equal(gsys_UnregisterResource_586D40((unsigned int)g_package_index), 1);
    assert_int_equal(gsys_GetResourceType_587390(g_package_index, "readme"), GSYS_RESOURCE_TYPE_MISSING);
    assert_int_equal(gsys_GetResourceLength_587480(-1, "readme"), 10);
}

static void test_gsys_UnregisterResource_all_packages(void **state)
{
    (void)state;
    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
    assert_int_equal(gsys_UnregisterResource_586D40(0xFFFFFFFFu), 1);
    assert_int_equal(gsys_GetResourceType_587390(-1, "readme"), GSYS_RESOURCE_TYPE_MISSING);

    /* It succeeds without a package too. */
    assert_int_equal(gsys_UnregisterResource_586D40(0xFFFFFFFFu), 1);
}

static void test_gsys_UnregisterResource_unused_and_illegal_package_fail(void **state)
{
    (void)state;
    assert_int_equal(gsys_UnregisterResource_586D40(1), 0);
    assert_int_equal(gsys_UnregisterResource_586D40(GSYS_RESOURCE_PACKAGE_COUNT), 0);
}

/* gsys_SetupPCResourceManager_586A00 */

static void test_gsys_SetupPCResourceManager_missing_dictionary_fails(void **state)
{
    (void)state;
    assert_true(test_gsys_DeleteFile("data.hdr"));
    assert_false(test_gsys_StartManager());
}

static void test_gsys_SetupPCResourceManager_missing_data_fails(void **state)
{
    (void)state;
    assert_true(test_gsys_DeleteFile("data.dat"));
    assert_false(test_gsys_StartManager());
}

static void test_gsys_SetupPCResourceManager_cut_dictionary_fails(void **state)
{
    char path[300];
    FILE *file = NULL;

    (void)state;
    snprintf(path, sizeof(path), "%s\\data.hdr", test_gsys_TempFolder());
    assert_int_equal(fopen_s(&file, path, "ab"), 0);
    assert_int_equal(fwrite("abc", 1, 3, file), 3);
    fclose(file);
    assert_false(test_gsys_StartManager());
}

/* A start that fails, then a start of the manager alone: it must not have a dictionary. */
static void assert_no_dictionary_without(const char *file_name)
{
    int count;

    assert_true(test_gsys_DeleteFile(file_name));
    assert_false(test_gsys_StartManager());
    assert_int_equal(gsys_SetupResourceManager_586230(TEST_CACHE_SIZE, 0), 1);
    count = gsys_GetResourceDictionaryCount_6DF2B0();
    gsys_ShutdownResourceManager_586B50();
    assert_int_equal(count, 0);
}

/* The dictionary was read and freed. */
static void test_gsys_SetupPCResourceManager_missing_data_leaves_no_dictionary(void **state)
{
    (void)state;
    assert_no_dictionary_without("data.dat");
}

/* The dictionary is that of the start before. */
static void test_gsys_SetupPCResourceManager_missing_dictionary_leaves_none(void **state)
{
    (void)state;
    assert_no_dictionary_without("data.hdr");
}

/* gsys_ShutdownResourceManager_586B50 */

/* A start works after each stop, and nothing stays allocated. */
static void test_gsys_ShutdownResourceManager_allows_another_start(void **state)
{
    int free_memory = gsys_GetCurrentFreeMemory_584B00();
    int i;

    (void)state;

    for (i = 0; i < 3; ++i)
    {
        char data[4];

        assert_true(test_gsys_StartManager());
        assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), 0);
        assert_true(test_gsys_ReadFile(0, "readme", GSYS_LOAD_PRELOAD_INTO_CACHE, data, sizeof(data)));
        assert_memory_equal(data, "abcd", sizeof(data));
        test_gsys_StopManager();
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    }
}

/* The thread, its semaphores and the event of each start are gone. */
static void test_gsys_ShutdownResourceManager_keeps_no_handles(void **state)
{
    DWORD before = 0;
    DWORD after = 0;
    int i;

    (void)state;
    assert_true(test_gsys_StartManager());
    test_gsys_StopManager();
    assert_true(GetProcessHandleCount(GetCurrentProcess(), &before));

    for (i = 0; i < 200; ++i)
    {
        char data[4];

        assert_true(test_gsys_StartManager());
        assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), 0);
        assert_true(test_gsys_ReadFile(0, "readme", 0, data, sizeof(data)));
        test_gsys_StopManager();
    }

    assert_true(GetProcessHandleCount(GetCurrentProcess(), &after));
    assert_int_equal(after, before);
}

static void test_gsys_ShutdownResourceManager_without_start_fails(void **state)
{
    (void)state;
    assert_int_equal(gsys_ShutdownResourceManager_586B50(), 0);
    assert_true(test_gsys_StartManager());
}

/* The manager goes on as if nothing had happened. */
static void test_gsys_SetupPCResourceManager_second_start_fails(void **state)
{
    static char directory_file[] = "data.hdr";
    static char resource_file[] = "data.dat";
    int handle;
    char data[4];

    (void)state;
    handle = gsys_LoadResource_586E60(test_gsys_Thread(), NULL, 0, "readme", 0);
    assert_int_equal(handle, 0);
    assert_int_equal(gsys_SetupPCResourceManager_586A00(TEST_CACHE_SIZE, 0, directory_file, resource_file), 0);
    assert_int_equal(gsys_SetupResourceManager_586230(TEST_CACHE_SIZE, 0), 0);
    assert_int_equal(gsys_GetData_587500(test_gsys_Thread(), NULL, 0, 0, sizeof(data), data), 0);
    assert_memory_equal(data, "abcd", sizeof(data));
    assert_int_equal(gsys_RegisterResource_586B90("other"), 1);
}

/* A start that fails after the archive was opened */

/* The failed start keeps no memory and no file, so the next one works. */
static void assert_start_fails_and_keeps_nothing(unsigned int cache_size)
{
    int free_memory = gsys_GetCurrentFreeMemory_584B00();

    assert_false(test_gsys_StartManagerWithCache(cache_size));
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    assert_true(test_gsys_StartManager());
    assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), 0);
}

static void test_gsys_SetupPCResourceManager_no_memory_for_the_cache_fails(void **state)
{
    (void)state;
    assert_start_fails_and_keeps_nothing(0x7FFFFFFF);
}

static void test_gsys_SetupPCResourceManager_cache_without_room_for_a_block_fails(void **state)
{
    (void)state;
    assert_start_fails_and_keeps_nothing(31);
}

/* Another object has the name of the semaphore the worker needs, so the worker cannot be created. */
static void test_gsys_SetupPCResourceManager_without_worker_fails(void **state)
{
    int thread = gsys_CreateThread_5887D0(1, 0x2000, GSYS_THREAD_PRIORITY_NORMAL, NULL);
    int free_memory;
    bool started;
    char name[16];
    HANDLE mutex;

    (void)state;
    assert_int_not_equal(thread, 0);
    gsys_DeleteThread_588A70(thread);

    /* Threads are numbered in order. */
    snprintf(name, sizeof(name), "SA%08x", (unsigned int)thread + 1);
    mutex = CreateMutexA(NULL, FALSE, name);
    assert_non_null(mutex);
    free_memory = gsys_GetCurrentFreeMemory_584B00();
    started = test_gsys_StartManager();
    CloseHandle(mutex);

    assert_false(started);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    assert_true(test_gsys_StartManager());
}

/* Files are read from the archive, and a load that needs the cache fails. */
static void test_gsys_SetupPCResourceManager_size_0_is_no_cache(void **state)
{
    char data[4];

    (void)state;
    assert_true(test_gsys_StartManagerWithCache(0));
    assert_int_equal(gsys_RegisterResource_586B90(TEST_PACKAGE_NAME), 0);
    assert_true(test_gsys_ReadFile(0, "readme", 0, data, sizeof(data)));
    assert_false(test_gsys_ReadFile(0, "readme", GSYS_LOAD_PRELOAD_INTO_CACHE, data, sizeof(data)));
}

int main(void)
{
    const struct CMUnitTest gsys_tests[] = {
        cmocka_unit_test(test_gsys_resource_entry_layout_matches_the_file),
        cmocka_unit_test(test_gsys_resource_dictionary_layout_matches_the_file),
        cmocka_unit_test(test_gsys_resource_handle_layout_is_24_bytes),
        cmocka_unit_test_setup(test_gsys_GetResourceType_top_level_file_is_file, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceType_file_in_directory_is_file, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceType_all_packages_finds_file, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceType_directory_path_is_missing, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceType_unknown_name_is_missing, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceType_file_outside_its_directory_is_missing, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_file_returns_data_size, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_uses_second_size_with_flag, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_missing_and_directory_are_0, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_packed_file_is_0, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_negative_size_is_0, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_negative_second_size_is_0, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_negative_offset_is_0, register_package),
        cmocka_unit_test_setup(test_gsys_GetResourceLength_past_the_archive_is_0, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_finds_files_in_and_behind_directories, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_does_not_leave_the_directory, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_compares_case, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_compares_16_characters, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_ignores_segments_after_a_file, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_rejects_leading_slash_and_empty_path, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_cuts_a_long_path, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_long_path_without_slash_is_missing, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_unused_and_illegal_package_find_nothing, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_all_packages_gives_the_package, register_package),
        cmocka_unit_test_setup(test_gsys_FindResource_all_packages_takes_the_lowest_slot, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_dictionary_holds_every_package, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_unknown_name_fails, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_has_4_slots, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_without_directory_takes_no_slot, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_directory_outside_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_directory_before_the_package_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_directory_size_with_a_part_entry_is_refused,
                               register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_span_0_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_span_with_a_part_entry_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_span_past_the_directory_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_span_past_the_parent_is_refused, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_name_without_nul_is_not_found, register_package),
        cmocka_unit_test_setup(test_gsys_RegisterResource_unreadable_directory_takes_no_slot, register_package),
        cmocka_unit_test_setup(test_gsys_UnregisterResource_removes_one_package, register_package),
        cmocka_unit_test_setup(test_gsys_UnregisterResource_all_packages, register_package),
        cmocka_unit_test_setup(test_gsys_UnregisterResource_unused_and_illegal_package_fail, register_package),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_missing_dictionary_fails, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_missing_data_fails, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_cut_dictionary_fails, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_missing_data_leaves_no_dictionary,
                                        stop_manager, start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_missing_dictionary_leaves_none, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_ShutdownResourceManager_allows_another_start, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_ShutdownResourceManager_keeps_no_handles, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_ShutdownResourceManager_without_start_fails, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup(test_gsys_SetupPCResourceManager_second_start_fails, register_package),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_no_memory_for_the_cache_fails, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_cache_without_room_for_a_block_fails,
                                        stop_manager, start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_without_worker_fails, stop_manager,
                                        start_manager),
        cmocka_unit_test_setup_teardown(test_gsys_SetupPCResourceManager_size_0_is_no_cache, stop_manager,
                                        start_manager),
    };

    return cmocka_run_group_tests(gsys_tests, group_setup, group_teardown);
}
