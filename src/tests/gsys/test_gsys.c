/**
 * @file test_gsys.c
 * @brief Unit tests of the gsys library: resource path lookup on a synthetic resource package.
 *
 * The group setup writes a small @c data.hdr / @c data.dat pair into a temporary folder, starts the
 * memory, thread, file and resource managers on it and registers the package. The package holds a
 * file at the top level and a directory with one file in it.
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "gsys/file.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "gsys/thread.h"

#define TEST_HEAP_BUDGET (1024 * 1024)
#define TEST_CACHE_SIZE (64 * 1024)
#define TEST_PACKAGE_NAME "pkg"

/* The package starts after some unrelated bytes, so offsets relative to it are exercised. */
#define TEST_PACKAGE_OFFSET 16

static char g_test_dir[MAX_PATH];
static int g_package_index = -1;

/* Synthetic package */

struct test_package
{
    int data_start;     /* Offset of the directory, relative to the package. */
    int directory_size; /* Byte size of the directory. */
    char padding[8];
    char payload[8];
    struct gsys_resource_entry directory[3];
};

static void set_name(char name[16], const char *text)
{
    memset(name, 0, 16);
    memcpy(name, text, strlen(text));
}

static void build_package(struct test_package *package)
{
    const uint8_t directory_flag = GSYS_ENTRY_FLAG_DIRECTORY;

    memset(package, 0, sizeof(*package));
    package->data_start = (int)offsetof(struct test_package, directory);
    package->directory_size = (int)sizeof(package->directory);
    memcpy(package->payload, "abcdwxyz", sizeof(package->payload));

    /* "readme": a file at the top level. */
    package->directory[0].data_offset = (int)offsetof(struct test_package, payload);
    package->directory[0].data_size = 4;
    package->directory[0].uncompressed_size = -1;
    package->directory[0].flags = GSYS_ENTRY_FLAG_UNKNOWN_02;
    set_name(package->directory[0].name, "readme");

    /* "dir": a directory; its subtree is itself and the one entry that follows. */
    package->directory[1].uncompressed_size = -1;
    package->directory[1].flags = (char)directory_flag;
    package->directory[1].subtree_bytes = 2 * GSYS_RESOURCE_ENTRY_SIZE;
    set_name(package->directory[1].name, "dir");

    /* "dir/inner": a file inside the directory. */
    package->directory[2].data_offset = (int)offsetof(struct test_package, payload) + 4;
    package->directory[2].data_size = 4;
    package->directory[2].uncompressed_size = -1;
    package->directory[2].flags = GSYS_ENTRY_FLAG_UNKNOWN_02;
    set_name(package->directory[2].name, "inner");
}

static int write_file(const char *name, const void *data, size_t size)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written = 0;
    BOOL ok;

    snprintf(path, sizeof(path), "%s\\%s", g_test_dir, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }

    ok = WriteFile(file, data, (DWORD)size, &written, NULL) && written == size;
    ok = CloseHandle(file) && ok;
    return ok;
}

static int write_test_files(void)
{
    struct gsys_resource_dictionary dictionary;
    struct test_package package;
    char dat[TEST_PACKAGE_OFFSET + sizeof(struct test_package)];

    memset(&dictionary, 0, sizeof(dictionary));
    set_name(dictionary.name, TEST_PACKAGE_NAME);
    dictionary.data_offset = TEST_PACKAGE_OFFSET;

    build_package(&package);
    memset(dat, 0x5A, TEST_PACKAGE_OFFSET);
    memcpy(dat + TEST_PACKAGE_OFFSET, &package, sizeof(package));

    return write_file("data.hdr", &dictionary, sizeof(dictionary)) && write_file("data.dat", dat, sizeof(dat));
}

static void delete_test_files(void)
{
    char path[MAX_PATH];

    snprintf(path, sizeof(path), "%s\\data.hdr", g_test_dir);
    DeleteFileA(path);
    snprintf(path, sizeof(path), "%s\\data.dat", g_test_dir);
    DeleteFileA(path);
    RemoveDirectoryA(g_test_dir);
}

static int group_setup(void **state)
{
    char temp[MAX_PATH];

    (void)state;

    if (GetTempPathA(sizeof(temp), temp) == 0)
    {
        return -1;
    }
    snprintf(g_test_dir, sizeof(g_test_dir), "%stest_gsys_%lu", temp, GetCurrentProcessId());
    if (!CreateDirectoryA(g_test_dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        return -1;
    }
    if (!write_test_files())
    {
        return -1;
    }

    gsys_InitializeMemoryManager_5845B0(TEST_HEAP_BUDGET);
    gsys_InitializeThreadManager_588760();
    gsys_InitializeFileSystem_5891A0(g_test_dir);
    if (!gsys_SetupPCResourceManager_586A00(TEST_CACHE_SIZE, 0, "data.hdr", "data.dat"))
    {
        return -1;
    }

    g_package_index = gsys_RegisterResource_586B90(TEST_PACKAGE_NAME);
    return g_package_index >= 0 ? 0 : -1;
}

static int group_teardown(void **state)
{
    (void)state;

    gsys_ShutdownResourceManager_586B50();
    gsys_ShutdownThreadManager_5887A0();
    gsys_ShutdownFileSystem_589220();
    gsys_ShutdownMemoryManager_5845F0();
    delete_test_files();
    return 0;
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

int main(void)
{
    const struct CMUnitTest gsys_tests[] = {
        cmocka_unit_test(test_gsys_resource_entry_layout_matches_the_file),
        cmocka_unit_test(test_gsys_resource_dictionary_layout_matches_the_file),
        cmocka_unit_test(test_gsys_resource_handle_layout_is_24_bytes),
        cmocka_unit_test(test_gsys_GetResourceType_top_level_file_is_file),
        cmocka_unit_test(test_gsys_GetResourceType_file_in_directory_is_file),
        cmocka_unit_test(test_gsys_GetResourceType_all_packages_finds_file),
        cmocka_unit_test(test_gsys_GetResourceType_directory_path_is_missing),
        cmocka_unit_test(test_gsys_GetResourceType_unknown_name_is_missing),
        cmocka_unit_test(test_gsys_GetResourceType_file_outside_its_directory_is_missing),
        cmocka_unit_test(test_gsys_GetResourceLength_file_returns_data_size),
    };

    return cmocka_run_group_tests(gsys_tests, group_setup, group_teardown);
}
