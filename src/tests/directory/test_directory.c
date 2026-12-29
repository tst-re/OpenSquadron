/**
 * @file test_directory.c
 * @brief Unit tests of the module directory: folders, paths and drives of the disk.
 *
 * Every test that writes to the disk works in a new folder below the temporary folder of Windows, which is removed at
 * its end. Nothing outside of it is written, renamed or deleted. The current folder is put back.
 */

#include <direct.h>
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

#include "insane/directory.h"
#include "insane/filio.h"
#include "lecshare/lifecycle.h"
#include "lecshare/types.h"

#define NAME_SIZE 64
#define LIST_CAPACITY 8
#define PATH_CAPACITY 600
#define UNTOUCHED 0xCC

static struct directory_vtable *const g_directory = &directory_DirectoryVtable_635050;

/* ------------------------------------------------------------------ */
/*  Folder of a test                                                   */
/* ------------------------------------------------------------------ */

static char g_folder[MAX_PATH]; /* ends in a backslash */
static char g_home[MAX_PATH];   /* the current folder before the test */
static int g_invalid_calls;     /* calls the C runtime refused; without a handler they end the program */

static void count_invalid_call(const wchar_t *expression, const wchar_t *function, const wchar_t *file,
                               unsigned int line, uintptr_t reserved)
{
    (void)expression;
    (void)function;
    (void)file;
    (void)line;
    (void)reserved;
    ++g_invalid_calls;
}

/* The full path of a name in the folder of the test. The result is valid for the next three calls. */
static char *path_of(const char *name)
{
    static char paths[4][PATH_CAPACITY];
    static int next;
    char *path = paths[next];

    next = (next + 1) % 4;
    snprintf(path, PATH_CAPACITY, "%s%s", g_folder, name);

    return path;
}

static void add_file(const char *name)
{
    FILE *file;

    assert_int_equal(fopen_s(&file, path_of(name), "wb"), 0);
    fputs(name, file);
    fclose(file);
}

static void add_folder(const char *name)
{
    assert_int_equal(_mkdir(path_of(name)), 0);
}

/* Removes a folder with all it holds. @p folder ends in a backslash. */
static void remove_folder(const char *folder)
{
    char path[PATH_CAPACITY];
    WIN32_FIND_DATAA found;
    HANDLE search;

    snprintf(path, sizeof(path), "%s*", folder);
    search = FindFirstFileA(path, &found);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (strcmp(found.cFileName, ".") == 0 || strcmp(found.cFileName, "..") == 0)
            {
                continue;
            }

            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                snprintf(path, sizeof(path), "%s%s\\", folder, found.cFileName);
                remove_folder(path);
            }
            else
            {
                snprintf(path, sizeof(path), "%s%s", folder, found.cFileName);
                SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(path);
            }
        } while (FindNextFileA(search, &found));

        FindClose(search);
    }

    RemoveDirectoryA(folder);
}

static int make_folder(void **state)
{
    char temporary[MAX_PATH - 80];
    DWORD home_length = GetCurrentDirectoryA(sizeof(g_home), g_home);
    DWORD length = GetTempPathA(sizeof(temporary), temporary);

    (void)state;
    g_invalid_calls = 0;

    /* A length that is not below the size is that of a path that did not fit. */
    if (home_length == 0 || home_length >= sizeof(g_home) || length == 0 || length >= sizeof(temporary))
    {
        return -1;
    }

    snprintf(g_folder, sizeof(g_folder), "%stest_directory_%lu\\", temporary, GetCurrentProcessId());

    return _mkdir(g_folder);
}

static int drop_folder(void **state)
{
    (void)state;
    SetCurrentDirectoryA(g_home);
    remove_folder(g_folder);

    return GetFileAttributesA(g_folder) == INVALID_FILE_ATTRIBUTES ? 0 : -1;
}

/* Makes the folder of the test the current one as Windows does for a program it starts: without the C runtime. */
static void enter_folder(void)
{
    char variable[] = {'=', g_folder[0], ':', 0};

    assert_true(SetCurrentDirectoryA(g_folder));
    SetEnvironmentVariableA(variable, NULL);
}

/* ------------------------------------------------------------------ */
/*  Buffers and handles                                                */
/* ------------------------------------------------------------------ */

static void fill(void *buffer, size_t size)
{
    memset(buffer, UNTOUCHED, size);
}

/* Tells whether all bytes from @p start to @p end still have the value of fill. */
static bool is_untouched(const void *buffer, size_t start, size_t end)
{
    const unsigned char *bytes = (const unsigned char *)buffer;

    for (; start < end; ++start)
    {
        if (bytes[start] != UNTOUCHED)
        {
            return false;
        }
    }

    return true;
}

static DWORD count_handles(void)
{
    DWORD count = 0;

    assert_true(GetProcessHandleCount(GetCurrentProcess(), &count));

    return count;
}

/* Fails when 100 calls left handles open. Windows may open a few of its own meanwhile. */
static void expect_handles_closed(DWORD handles_before)
{
    assert_true(count_handles() < handles_before + 50);
}

/* ------------------------------------------------------------------ */
/*  FindFiles                                                          */
/* ------------------------------------------------------------------ */

static char g_names[LIST_CAPACITY][NAME_SIZE];

static int find(const char *pattern, int limit, int flags)
{
    fill(g_names, sizeof(g_names));

    return g_directory->FindFiles_520C87(g_folder, g_names, limit, pattern, (char)flags);
}

/* Tells whether one of the first @p count names is @p name. */
static bool has_name(const char *name, int count)
{
    int i;

    for (i = 0; i < count; ++i)
    {
        if (strncmp(g_names[i], name, NAME_SIZE) == 0)
        {
            return true;
        }
    }

    return false;
}

static void add_two_of_each(void)
{
    add_file("a.txt");
    add_file("b.dat");
    add_folder("c.txt");
    add_folder("d");
}

static void test_directory_find_lists_folders_before_files(void **state)
{
    (void)state;
    add_two_of_each();
    assert_int_equal(find("*", LIST_CAPACITY, 0), 4);
    assert_true(has_name("c.txt", 2));
    assert_true(has_name("d", 2));
    assert_true(has_name("a.txt", 4));
    assert_true(has_name("b.dat", 4));
    assert_true(is_untouched(g_names[4], 0, NAME_SIZE));
}

static void test_directory_find_leaves_out_what_the_flags_name(void **state)
{
    (void)state;
    add_two_of_each();
    assert_int_equal(find("*", LIST_CAPACITY, DIRECTORY_SKIP_FOLDERS), 2);
    assert_true(has_name("a.txt", 2));
    assert_true(has_name("b.dat", 2));
    assert_int_equal(find("*", LIST_CAPACITY, DIRECTORY_SKIP_FILES), 2);
    assert_true(has_name("c.txt", 2));
    assert_true(has_name("d", 2));
    assert_int_equal(find("*", LIST_CAPACITY, DIRECTORY_SKIP_FOLDERS | DIRECTORY_SKIP_FILES), 0);
}

static void test_directory_find_uses_the_pattern_for_folders_too(void **state)
{
    (void)state;
    add_two_of_each();
    assert_int_equal(find("*.txt", LIST_CAPACITY, 0), 2);
    assert_string_equal(g_names[0], "c.txt");
    assert_string_equal(g_names[1], "a.txt");
}

static void test_directory_find_leaves_out_only_folders_with_a_leading_dot(void **state)
{
    (void)state;
    add_folder(".folder");
    add_file(".file");
    assert_int_equal(find("*", LIST_CAPACITY, 0), 1);
    assert_string_equal(g_names[0], ".file");
}

static void test_directory_find_in_an_empty_or_missing_folder_finds_nothing(void **state)
{
    (void)state;
    assert_int_equal(find("*", LIST_CAPACITY, 0), 0);
    assert_int_equal(find("missing\\*", LIST_CAPACITY, 0), 0);
    assert_true(is_untouched(g_names, 0, sizeof(g_names)));
}

static void test_directory_find_stops_at_the_limit_in_each_pass(void **state)
{
    int limit;

    (void)state;
    add_two_of_each();

    for (limit = 1; limit <= 4; ++limit)
    {
        assert_int_equal(find("*", limit, 0), limit);
        assert_true(is_untouched(g_names[limit], 0, NAME_SIZE));
    }

    assert_int_equal(find("*", 1, DIRECTORY_SKIP_FOLDERS), 1);
    assert_true(is_untouched(g_names[1], 0, NAME_SIZE));
}

static void test_directory_find_with_a_limit_below_one_writes_nothing(void **state)
{
    (void)state;
    add_folder("d");
    assert_int_equal(find("d", 0, 0), 0);
    assert_true(is_untouched(g_names, 0, sizeof(g_names)));
    assert_int_equal(find("d", -1, 0), 0);
    assert_true(is_untouched(g_names, 0, sizeof(g_names)));
}

static void test_directory_find_leaves_out_names_that_do_not_fit(void **state)
{
    char name[NAME_SIZE + 1];

    (void)state;
    memset(name, 'n', NAME_SIZE);
    name[NAME_SIZE] = 0;
    add_file(name);
    name[0] = 'm';
    add_folder(name);
    name[NAME_SIZE - 1] = 0;
    add_folder(name);
    name[0] = 'n';
    add_file(name);
    assert_int_equal(find("*", LIST_CAPACITY, 0), 2);
    assert_string_equal(g_names[1], name);
    name[0] = 'm';
    assert_string_equal(g_names[0], name);
}

static void test_directory_find_refuses_a_path_that_is_too_long(void **state)
{
    char folder[400];

    (void)state;
    memset(folder, 'x', sizeof(folder) - 1);
    folder[sizeof(folder) - 1] = 0;
    fill(g_names, sizeof(g_names));
    assert_int_equal(g_directory->FindFiles_520C87(folder, g_names, LIST_CAPACITY, "*", 0), 0);
    assert_true(is_untouched(g_names, 0, sizeof(g_names)));
}

static void test_directory_find_closes_its_searches(void **state)
{
    DWORD handles;
    int i;

    (void)state;
    add_two_of_each();
    assert_int_equal(find("*", LIST_CAPACITY, 0), 4);
    handles = count_handles();

    for (i = 0; i < 100; ++i)
    {
        find("*", LIST_CAPACITY, i % 2 == 0 ? DIRECTORY_SKIP_FILES : DIRECTORY_SKIP_FOLDERS);
    }

    expect_handles_closed(handles);
}

/* ------------------------------------------------------------------ */
/*  FileExists, Rename, Delete                                         */
/* ------------------------------------------------------------------ */

static void test_directory_exists_finds_files_folders_and_patterns(void **state)
{
    (void)state;
    add_file("a.txt");
    add_folder("d");
    assert_true(g_directory->FileExists_520C39(path_of("a.txt")));
    assert_true(g_directory->FileExists_520C39(path_of("A.TXT")));
    assert_true(g_directory->FileExists_520C39(path_of("d")));
    assert_true(g_directory->FileExists_520C39(path_of("*.txt")));
    assert_true(g_directory->FileExists_520C39(path_of("?.txt")));
    assert_false(g_directory->FileExists_520C39(path_of("d\\")));
    assert_false(g_directory->FileExists_520C39(path_of("b.txt")));
    assert_false(g_directory->FileExists_520C39(path_of("*.dat")));
    assert_false(g_directory->FileExists_520C39(""));
}

static void test_directory_exists_closes_its_search(void **state)
{
    DWORD handles;
    int i;

    (void)state;
    add_file("a.txt");
    assert_true(g_directory->FileExists_520C39(path_of("a.txt")));
    handles = count_handles();

    for (i = 0; i < 100; ++i)
    {
        g_directory->FileExists_520C39(path_of("a.txt"));
    }

    expect_handles_closed(handles);
}

static void expect_file(const char *name, const char *content)
{
    char text[32] = {0};
    FILE *file;

    assert_int_equal(fopen_s(&file, path_of(name), "rb"), 0);
    fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    assert_string_equal(text, content);
}

static void test_directory_rename_moves_files_and_folders(void **state)
{
    (void)state;
    add_file("a");
    add_folder("d");
    add_file("d\\inside");
    assert_int_equal(g_directory->Rename_520C61(path_of("a"), path_of("b")), 0);
    assert_false(g_directory->FileExists_520C39(path_of("a")));
    expect_file("b", "a");
    assert_int_equal(g_directory->Rename_520C61(path_of("d"), path_of("e")), 0);
    expect_file("e\\inside", "d\\inside");
}

static void test_directory_rename_keeps_a_target_that_exists(void **state)
{
    (void)state;
    add_file("a");
    add_file("b");
    assert_int_not_equal(g_directory->Rename_520C61(path_of("a"), path_of("b")), 0);
    expect_file("a", "a");
    expect_file("b", "b");
    assert_int_not_equal(g_directory->Rename_520C61(path_of("missing"), path_of("c")), 0);
}

static void test_directory_delete_removes_only_files(void **state)
{
    (void)state;
    add_file("a");
    add_file("locked");
    add_folder("d");
    assert_int_equal(g_directory->Delete_520C76(path_of("a")), 0);
    assert_false(g_directory->FileExists_520C39(path_of("a")));
    assert_int_equal(g_directory->Delete_520C76(path_of("a")), -1);
    assert_int_equal(g_directory->Delete_520C76(path_of("d")), -1);
    assert_true(g_directory->FileExists_520C39(path_of("d")));
    assert_true(SetFileAttributesA(path_of("locked"), FILE_ATTRIBUTE_READONLY));
    assert_int_equal(g_directory->Delete_520C76(path_of("locked")), -1);
    assert_true(g_directory->FileExists_520C39(path_of("locked")));
}

/* ------------------------------------------------------------------ */
/*  GetCwd, GetParentDir                                               */
/* ------------------------------------------------------------------ */

static void test_directory_cwd_ends_in_a_backslash(void **state)
{
    char path[PATH_CAPACITY];
    char root[] = {g_folder[0], ':', '\\', 0};
    int fitting = (int)strlen(g_folder) + 1;

    (void)state;
    enter_folder();
    fill(path, sizeof(path));
    assert_false(g_directory->GetCwd_520DF7(path, fitting));
    assert_int_equal(_stricmp(path, g_folder), 0);
    assert_true(is_untouched(path, (size_t)fitting, sizeof(path)));
    assert_true(SetCurrentDirectoryA(root));
    assert_false(g_directory->GetCwd_520DF7(path, sizeof(path)));
    assert_string_equal(path, root);
}

static void test_directory_cwd_without_room_fails(void **state)
{
    char path[PATH_CAPACITY];
    int length = (int)strlen(g_folder) - 1; /* without the backslash */

    (void)state;
    enter_folder();
    fill(path, sizeof(path));
    assert_true(g_directory->GetCwd_520DF7(path, length));
    assert_true(is_untouched(path, (size_t)length, sizeof(path)));
    assert_true(g_directory->GetCwd_520DF7(path, 1));
}

static void test_directory_cwd_without_room_for_the_backslash_fails(void **state)
{
    char path[PATH_CAPACITY];
    int size = (int)strlen(g_folder); /* the folder and its 0, but no backslash */

    (void)state;
    enter_folder();
    fill(path, sizeof(path));
    assert_true(g_directory->GetCwd_520DF7(path, size));
    assert_string_equal(path, "");
    assert_true(is_untouched(path, (size_t)size, sizeof(path)));
}

static void test_directory_cwd_of_size_zero_or_less_fails(void **state)
{
    char path[8];

    (void)state;
    fill(path, sizeof(path));
    assert_true(g_directory->GetCwd_520DF7(path, 0));
    assert_true(g_directory->GetCwd_520DF7(path, -1));
    assert_true(is_untouched(path, 0, sizeof(path)));
    assert_int_equal(g_invalid_calls, 0);
}

static void expect_parent(const char *path, const char *parent)
{
    char result[32] = "unchanged";
    char same[32];

    strcpy_s(same, sizeof(same), path);
    assert_int_equal(g_directory->GetParentDir_520E7D(result, same), parent != NULL ? 0 : -1);
    assert_string_equal(result, parent != NULL ? parent : "unchanged");
    assert_string_equal(same, path);

    /* ResolvePath gives the same buffer for both. */
    assert_int_equal(g_directory->GetParentDir_520E7D(same, same), parent != NULL ? 0 : -1);
    assert_string_equal(same, parent != NULL ? parent : path);
}

static void test_directory_parent_drops_the_last_folder(void **state)
{
    (void)state;
    expect_parent("C:\\one\\two\\", "C:\\one\\");
    expect_parent("C:\\one\\", "C:\\");
    expect_parent("\\one\\", "\\");
    expect_parent("one\\", "");
}

static void test_directory_parent_of_a_root_or_without_a_backslash_fails(void **state)
{
    (void)state;
    expect_parent("C:\\", NULL);
    expect_parent("C:", NULL);
    expect_parent("", NULL);
    expect_parent("C:\\one", NULL);
    expect_parent("a\\", NULL);
    expect_parent("\\", NULL);
}

/* ------------------------------------------------------------------ */
/*  ResolvePath                                                        */
/* ------------------------------------------------------------------ */

static void expect_resolved(const char *base, const char *relative, const char *expected)
{
    char base_path[64];
    char relative_path[64];
    char result[PATH_CAPACITY];

    strcpy_s(base_path, sizeof(base_path), base);
    strcpy_s(relative_path, sizeof(relative_path), relative);
    memset(result, 0, sizeof(result));
    assert_int_equal(g_directory->ResolvePath_520F09(result, base_path, relative_path, sizeof(result)), 0);
    assert_string_equal(result, expected);
    assert_string_equal(base_path, base);

    /* The same with one buffer for the base and the result. */
    strcpy_s(result, sizeof(result), base);
    assert_int_equal(g_directory->ResolvePath_520F09(result, result, relative_path, sizeof(result)), 0);
    assert_string_equal(result, expected);
}

static void test_directory_resolve_appends_folders(void **state)
{
    (void)state;
    expect_resolved("C:\\one\\", "", "C:\\one\\");
    expect_resolved("C:\\one\\", "two", "C:\\one\\two\\");
    expect_resolved("C:\\one\\", "two\\three\\", "C:\\one\\two\\three\\");
    expect_resolved("C:\\one\\", ".", "C:\\one\\");
    expect_resolved("C:\\one\\", "two\\.\\three", "C:\\one\\two\\three\\");
}

static void test_directory_resolve_goes_up_to_the_root(void **state)
{
    (void)state;
    expect_resolved("C:\\one\\two\\", "..", "C:\\one\\");
    expect_resolved("C:\\one\\two\\", "..\\three", "C:\\one\\three\\");
    expect_resolved("C:\\one\\two\\", "..\\..\\..\\..", "C:\\");
}

static void test_directory_resolve_starts_at_the_root_after_a_backslash(void **state)
{
    (void)state;
    expect_resolved("C:\\one\\", "\\", "C:\\");
    expect_resolved("C:\\one\\", "\\two", "C:\\two\\");
    expect_resolved("C:", "\\two", "C:\\two\\");
}

/* Results of the original that a caller may not expect. */
static void test_directory_resolve_keeps_the_oddities_of_the_original(void **state)
{
    (void)state;
    expect_resolved("C:\\one", "two", "C:\\onetwo\\");
    expect_resolved("C:\\one\\", ".two", "C:\\one\\");
    expect_resolved("C:\\one\\two\\", "..three", "C:\\one\\");
    expect_resolved("C:\\one\\", "two\\\\three", "C:\\one\\two\\\\three\\");
    expect_resolved("\\\\server\\share\\", "\\two", "\\\\\\two\\");
    expect_resolved("", "\\two", "two\\");
}

static void test_directory_resolve_starts_at_the_root_of_a_drive(void **state)
{
    char relative[] = {g_folder[0], ':', '\\', 't', 'w', 'o', 0};
    char expected[] = {g_folder[0], ':', '\\', 't', 'w', 'o', '\\', 0};
    char result[PATH_CAPACITY];

    (void)state;
    assert_int_equal(g_directory->ResolvePath_520F09(result, "unused", relative, sizeof(result)), 0);
    assert_string_equal(result, expected);
}

static void test_directory_resolve_keeps_the_current_folder(void **state)
{
    char relative[] = {g_folder[0], ':', 't', 'w', 'o', 0};
    char expected[PATH_CAPACITY];
    char result[PATH_CAPACITY];
    char current[PATH_CAPACITY];

    (void)state;
    enter_folder();
    snprintf(expected, sizeof(expected), "%stwo\\", g_folder);
    assert_int_equal(g_directory->ResolvePath_520F09(result, "unused", relative, sizeof(result)), 0);
    assert_int_equal(_stricmp(result, expected), 0);
    relative[0] = (char)tolower(relative[0]);
    assert_int_equal(g_directory->ResolvePath_520F09(result, "unused", relative, sizeof(result)), 0);
    assert_int_equal(_stricmp(result, expected), 0);
    assert_false(g_directory->GetCwd_520DF7(current, sizeof(current)));
    assert_int_equal(_stricmp(current, g_folder), 0);
}

/* Every size from none to the last one that is too small gives an error and stays inside the buffer. */
static void expect_no_room(const char *base, const char *relative, int size_needed)
{
    char base_path[64];
    char relative_path[64];
    char result[PATH_CAPACITY];
    int size;

    strcpy_s(base_path, sizeof(base_path), base);
    strcpy_s(relative_path, sizeof(relative_path), relative);

    for (size = -1; size < size_needed; ++size)
    {
        fill(result, sizeof(result));
        assert_int_equal(g_directory->ResolvePath_520F09(result, base_path, relative_path, size), -1);
        assert_true(is_untouched(result, size > 0 ? (size_t)size : 0, sizeof(result)));

        if (size > 0)
        {
            assert_string_equal(result, "");
        }
    }

    fill(result, sizeof(result));
    assert_int_equal(g_directory->ResolvePath_520F09(result, base_path, relative_path, size_needed), 0);
    assert_true(is_untouched(result, (size_t)size_needed, sizeof(result)));
}

static void test_directory_resolve_without_room_fails(void **state)
{
    (void)state;
    expect_no_room("C:\\one\\", "", sizeof("C:\\one\\"));
    expect_no_room("C:\\one\\", "..", sizeof("C:\\one\\"));
    expect_no_room("C:\\", "two", sizeof("C:\\two\\"));
    expect_no_room("C:\\", "two\\three", sizeof("C:\\two\\three\\"));
    expect_no_room("C:", "\\", sizeof("C:\\"));
    expect_no_room("C:\\one\\", "\\two", sizeof("C:\\one\\"));
}

static void test_directory_resolve_with_one_buffer_and_no_room_fails(void **state)
{
    char path[16];

    (void)state;
    fill(path, sizeof(path));
    strcpy_s(path, 8, "C:\\one\\");
    fill(path + 8, sizeof(path) - 8);
    assert_int_equal(g_directory->ResolvePath_520F09(path, path, "two", 9), -1);
    assert_string_equal(path, "");
    assert_true(is_untouched(path, 9, sizeof(path)));
}

static void test_directory_resolve_refuses_what_is_no_drive(void **state)
{
    static char *const paths[] = {"1:two", "[:two", "::two", "\xE4:two", "@:two"};
    char result[PATH_CAPACITY];
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
    {
        fill(result, sizeof(result));
        assert_int_equal(g_directory->ResolvePath_520F09(result, "C:\\", paths[i], sizeof(result)), -1);
        assert_string_equal(result, "");
    }

    assert_int_equal(g_invalid_calls, 0);
}

static void test_directory_resolve_of_a_drive_without_room_fails(void **state)
{
    char relative[] = {g_folder[0], ':', 't', 'w', 'o', 0};

    (void)state;
    enter_folder();
    expect_no_room("", relative, (int)strlen(g_folder) + (int)sizeof("two\\"));
}

/* Gives the first letter of a drive that is there or not, other than that of the folder of the test; 0 without one. */
static char find_drive(bool exists)
{
    char root[] = "A:\\";

    for (; root[0] <= 'Z'; ++root[0])
    {
        UINT type = GetDriveTypeA(root);

        if (root[0] != toupper(g_folder[0]) && (exists ? type == DRIVE_FIXED : type == DRIVE_NO_ROOT_DIR))
        {
            return root[0];
        }
    }

    return 0;
}

static void test_directory_resolve_uses_the_folder_of_another_drive(void **state)
{
    char relative[] = {find_drive(true), ':', 't', 'w', 'o', 0};
    char variable[] = {'=', relative[0], ':', 0};
    char expected[] = {relative[0], ':', '\\', 't', 'w', 'o', '\\', 0};
    char result[PATH_CAPACITY];
    char current[PATH_CAPACITY];

    (void)state;

    if (relative[0] == 0)
    {
        skip();
    }

    enter_folder();
    SetEnvironmentVariableA(variable, NULL);
    assert_int_equal(g_directory->ResolvePath_520F09(result, "unused", relative, sizeof(result)), 0);
    assert_string_equal(result, expected);
    assert_false(g_directory->GetCwd_520DF7(current, sizeof(current)));
    assert_int_equal(_stricmp(current, g_folder), 0);
}

static void test_directory_resolve_refuses_a_missing_drive(void **state)
{
    char relative[] = {find_drive(false), ':', 't', 'w', 'o', 0};
    char result[PATH_CAPACITY];

    (void)state;

    if (relative[0] == 0)
    {
        skip();
    }

    fill(result, sizeof(result));
    assert_int_equal(g_directory->ResolvePath_520F09(result, "C:\\", relative, sizeof(result)), -1);
    assert_string_equal(result, "");
    assert_int_equal(g_invalid_calls, 0);
}

/* ------------------------------------------------------------------ */
/*  ListDrives                                                         */
/* ------------------------------------------------------------------ */

static void test_directory_drives_have_the_one_of_the_test(void **state)
{
    struct directory_drive_entry drives[27];
    bool is_listed = false;
    int count;
    int i;

    (void)state;
    fill(drives, sizeof(drives));
    count = g_directory->ListDrives_5210A1(drives, 26);
    assert_in_range(count, 1, 26);
    assert_true(is_untouched(&drives[count], 0, sizeof(drives[0])));

    for (i = 0; i < count; ++i)
    {
        assert_in_range(drives[i].letter, 'A', 'Z');
        assert_int_equal(drives[i].colon, ':');
        assert_string_equal(drives[i].name, "");
        is_listed = is_listed || drives[i].letter == toupper(g_folder[0]);
    }

    assert_true(is_listed);
}

static void test_directory_drives_stop_at_the_limit(void **state)
{
    struct directory_drive_entry drives[2];

    (void)state;
    fill(drives, sizeof(drives));
    assert_int_equal(g_directory->ListDrives_5210A1(drives, 1), 1);
    assert_true(is_untouched(&drives[1], 0, sizeof(drives[1])));
    fill(drives, sizeof(drives));
    assert_int_equal(g_directory->ListDrives_5210A1(drives, 0), 0);
    assert_int_equal(g_directory->ListDrives_5210A1(drives, -1), 0);
    assert_true(is_untouched(drives, 0, sizeof(drives)));
}

/* ------------------------------------------------------------------ */
/*  Start and end, with the service table of lecshare                  */
/* ------------------------------------------------------------------ */

static int g_messages;
static struct insane_filio_vtable g_file_service;
static struct insane_filio_vtable g_filio_service;

/* lecshare removes spaces from the names of services in place, so they are arrays. */
static char g_file_name[] = "FILE=test_file";
static char g_filio_name[] = "FILIO=insane_bundle";

static int count_message(const char *format, ...)
{
    (void)format;
    ++g_messages;

    return 0;
}

static int __cdecl init_filio(struct lec_share *share, int param)
{
    (void)param;

    return share->RegisterService_50BB16(g_filio_name, &g_filio_service);
}

static int __cdecl init_file(struct lec_share *share, int param)
{
    (void)param;

    return share->RegisterService_50BB16(g_file_name, &g_file_service);
}

static int __cdecl init_directory(struct lec_share *share, int param)
{
    return directory_InitDirectoryModule_520B50(share, (void *)(intptr_t)param);
}

/* The game gives the module the name of the bundle layer. It asks for a FILE service, so the name has no effect. */
static void test_directory_startup_takes_the_file_service(void **state)
{
    struct lec_module_def modules[] = {
        {init_filio, 0}, {init_directory, (int)(intptr_t)"FILIO=insane_bundle"}, {init_file, 0}, {NULL, 0}};
    struct lec_share *share;

    (void)state;
    g_messages = 0;
    share = lec_Initialize_50B720(count_message, modules, NULL, NULL);
    assert_int_equal(share->GetObjectsOfTypeCount_50C1B2("LECMODULE"), 1);
    assert_int_equal(share->GetObjectsOfTypeCount_50C1B2("DIRECTORY"), 1);
    assert_int_equal(lec_Startup_50B840(), 0);
    assert_ptr_equal(directory_FileService_6B90C8, &g_file_service);
    assert_ptr_equal(share->GetService_50BC78("DIRECTORY.app", NULL), g_directory);
    assert_int_equal(share->ReleaseService_50BDBD(g_directory), 0);
    lec_Cleanup_50B93D();
    lec_Shutdown_50B79C();
    assert_int_equal(share->GetObjectsOfTypeCount_50C1B2("LECMODULE"), 0);
    assert_int_equal(share->GetObjectsOfTypeCount_50C1B2("DIRECTORY"), 0);
    assert_int_equal(g_messages, 0);
}

static void test_directory_startup_without_a_file_service_fails(void **state)
{
    struct lec_module_def modules[] = {
        {init_filio, 0}, {init_directory, (int)(intptr_t)"FILIO=insane_bundle"}, {NULL, 0}};

    (void)state;
    g_messages = 0;
    lec_Initialize_50B720(count_message, modules, NULL, NULL);
    assert_int_equal(directory_Startup_520BB7(), -1);
    assert_int_equal(g_messages, 1);
    directory_Shutdown_520B91();
}

/* ------------------------------------------------------------------ */

#define FOLDER_TEST(function) cmocka_unit_test_setup_teardown(function, make_folder, drop_folder)

int main(void)
{
    const struct CMUnitTest directory_tests[] = {
        FOLDER_TEST(test_directory_find_lists_folders_before_files),
        FOLDER_TEST(test_directory_find_leaves_out_what_the_flags_name),
        FOLDER_TEST(test_directory_find_uses_the_pattern_for_folders_too),
        FOLDER_TEST(test_directory_find_leaves_out_only_folders_with_a_leading_dot),
        FOLDER_TEST(test_directory_find_in_an_empty_or_missing_folder_finds_nothing),
        FOLDER_TEST(test_directory_find_stops_at_the_limit_in_each_pass),
        FOLDER_TEST(test_directory_find_with_a_limit_below_one_writes_nothing),
        FOLDER_TEST(test_directory_find_leaves_out_names_that_do_not_fit),
        FOLDER_TEST(test_directory_find_refuses_a_path_that_is_too_long),
        FOLDER_TEST(test_directory_find_closes_its_searches),
        FOLDER_TEST(test_directory_exists_finds_files_folders_and_patterns),
        FOLDER_TEST(test_directory_exists_closes_its_search),
        FOLDER_TEST(test_directory_rename_moves_files_and_folders),
        FOLDER_TEST(test_directory_rename_keeps_a_target_that_exists),
        FOLDER_TEST(test_directory_delete_removes_only_files),
        FOLDER_TEST(test_directory_cwd_ends_in_a_backslash),
        FOLDER_TEST(test_directory_cwd_without_room_fails),
        FOLDER_TEST(test_directory_cwd_without_room_for_the_backslash_fails),
        FOLDER_TEST(test_directory_cwd_of_size_zero_or_less_fails),
        cmocka_unit_test(test_directory_parent_drops_the_last_folder),
        cmocka_unit_test(test_directory_parent_of_a_root_or_without_a_backslash_fails),
        cmocka_unit_test(test_directory_resolve_appends_folders),
        cmocka_unit_test(test_directory_resolve_goes_up_to_the_root),
        cmocka_unit_test(test_directory_resolve_starts_at_the_root_after_a_backslash),
        cmocka_unit_test(test_directory_resolve_keeps_the_oddities_of_the_original),
        FOLDER_TEST(test_directory_resolve_starts_at_the_root_of_a_drive),
        FOLDER_TEST(test_directory_resolve_keeps_the_current_folder),
        cmocka_unit_test(test_directory_resolve_without_room_fails),
        cmocka_unit_test(test_directory_resolve_with_one_buffer_and_no_room_fails),
        FOLDER_TEST(test_directory_resolve_refuses_what_is_no_drive),
        FOLDER_TEST(test_directory_resolve_of_a_drive_without_room_fails),
        FOLDER_TEST(test_directory_resolve_uses_the_folder_of_another_drive),
        FOLDER_TEST(test_directory_resolve_refuses_a_missing_drive),
        FOLDER_TEST(test_directory_drives_have_the_one_of_the_test),
        FOLDER_TEST(test_directory_drives_stop_at_the_limit),
        cmocka_unit_test(test_directory_startup_takes_the_file_service),
        cmocka_unit_test(test_directory_startup_without_a_file_service_fails),
    };

    _set_invalid_parameter_handler(count_invalid_call);

    return cmocka_run_group_tests(directory_tests, NULL, NULL);
}
