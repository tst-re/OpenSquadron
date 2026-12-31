/**
 * @file test_mods.c
 * @brief Unit tests of the mods library: which files of which mods are listed, found, opened and read.
 *
 * Every test works in a new folder below the temporary folder of Windows, which is removed at its end. No thread of
 * gsys runs; the sink of its log collects the messages. A file holds the path under which the test made it, so the
 * content tells which file was opened.
 */

#include <crtdbg.h>
#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <winioctl.h>
#include <sddl.h>
#include <cmocka.h>

#include "gsys/log.h"
#include "mods/mods.h"

#define PATH_CAPACITY 1000
#define LOG_CAPACITY 262144

/* Tags of reparse points that no company has registered; the second one has the bit that marks a link. */
#define TAG_NO_LINK 0x00000123
#define TAG_LINK 0x20000123

static char g_folder[MAX_PATH]; /* without a backslash at the end */
static char g_log[LOG_CAPACITY];
static size_t g_log_length;
static CRITICAL_SECTION g_log_lock;

/* ------------------------------------------------------------------ */
/*  Log                                                                */
/* ------------------------------------------------------------------ */

static void take_message(const char *text)
{
    size_t length = strlen(text);

    EnterCriticalSection(&g_log_lock);

    if (g_log_length + length < sizeof(g_log))
    {
        memcpy(g_log + g_log_length, text, length + 1);
        g_log_length += length;
    }

    LeaveCriticalSection(&g_log_lock);
}

static void clear_log(void)
{
    g_log_length = 0;
    g_log[0] = '\0';
}

static int count_messages(const char *text)
{
    const char *found = g_log;
    int count = 0;

    while ((found = strstr(found, text)) != NULL)
    {
        ++count;
        found += strlen(text);
    }

    return count;
}

/* Fails unless the message is in the log exactly once. */
static void expect_message(const char *text)
{
    if (count_messages(text) != 1)
    {
        print_error("%d times in the log: %s\nThe log:\n%s", count_messages(text), text, g_log);
        fail();
    }
}

static void expect_lines(int count)
{
    if (count_messages("\n") != count)
    {
        print_error("%d lines expected. The log:\n%s", count, g_log);
        fail();
    }
}

/* ------------------------------------------------------------------ */
/*  Files on the disk                                                  */
/* ------------------------------------------------------------------ */

/* Full path of a name with slashes in the folder of the test, in the form without a limit of length. The result is
 * valid for the next three calls. */
static char *path_of(const char *name)
{
    static char paths[4][PATH_CAPACITY];
    static int next;
    char *path = paths[next];

    next = (next + 1) % 4;
    assert_true(snprintf(path, PATH_CAPACITY, "\\\\?\\%s\\%s", g_folder, name) < PATH_CAPACITY);

    for (char *character = path; *character != '\0'; ++character)
    {
        if (*character == '/')
        {
            *character = '\\';
        }
    }

    return path;
}

/* Makes a folder and those above it. */
static void add_folder(const char *name)
{
    char part[PATH_CAPACITY];

    for (size_t i = 1; i <= strlen(name); ++i)
    {
        if (name[i] == '/' || name[i] == '\0')
        {
            memcpy(part, name, i);
            part[i] = '\0';
            assert_true(CreateDirectoryA(path_of(part), NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
        }
    }
}

static HANDLE create_file(const char *name)
{
    char folder[PATH_CAPACITY];
    const char *end = strrchr(name, '/');
    HANDLE handle;

    if (end != NULL)
    {
        memcpy(folder, name, (size_t)(end - name));
        folder[end - name] = '\0';
        add_folder(folder);
    }

    handle =
        CreateFileA(path_of(name), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    assert_true(handle != INVALID_HANDLE_VALUE);

    return handle;
}

static void write_bytes(const char *name, const void *bytes, size_t size)
{
    HANDLE handle = create_file(name);
    DWORD written;

    assert_true(WriteFile(handle, bytes, (DWORD)size, &written, NULL));
    assert_int_equal(written, size);
    CloseHandle(handle);
}

/* Makes a file that holds its name. */
static void add_file(const char *name)
{
    write_bytes(name, name, strlen(name));
}

static void write_mods_txt(const char *text)
{
    write_bytes("mods.txt", text, strlen(text));
}

/* Takes or gives back the right to list a folder. */
static void set_access(const char *name, bool isAllowed)
{
    PSECURITY_DESCRIPTOR descriptor;

    assert_true(ConvertStringSecurityDescriptorToSecurityDescriptorA(isAllowed ? "D:(A;OICI;FA;;;WD)" : "D:P",
                                                                     SDDL_REVISION_1, &descriptor, NULL));
    assert_true(SetFileSecurityA(path_of(name), DACL_SECURITY_INFORMATION, descriptor));
    LocalFree(descriptor);
}

static void set_reparse_data(const char *name, const void *data, size_t size)
{
    HANDLE handle = CreateFileA(path_of(name), GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    DWORD returned;

    assert_true(handle != INVALID_HANDLE_VALUE);
    assert_true(DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, (void *)data, (DWORD)size, NULL, 0, &returned, NULL));
    CloseHandle(handle);
}

/* Makes a file a reparse point that no driver knows. This needs no rights, unlike a real link to a file. */
static void set_tag(const char *name, DWORD tag)
{
    REPARSE_GUID_DATA_BUFFER data = {0};

    data.ReparseTag = tag;
    data.ReparseDataLength = 1;
    data.ReparseGuid.Data1 = 1;
    set_reparse_data(name, &data, REPARSE_GUID_DATA_BUFFER_HEADER_SIZE + 1);
}

/* Makes a junction, a link to a folder that needs no rights. */
static void add_junction(const char *name, const char *target)
{
    struct
    {
        DWORD tag;
        WORD dataLength;
        WORD reserved;
        WORD targetOffset;
        WORD targetLength;
        WORD printOffset;
        WORD printLength;
        wchar_t target[PATH_CAPACITY];
    } data = {0};

    char text[PATH_CAPACITY];
    int length;

    add_folder(name);
    snprintf(text, sizeof(text), "\\??\\%s", path_of(target) + 4);
    length = MultiByteToWideChar(CP_ACP, 0, text, -1, data.target, PATH_CAPACITY - 1) - 1;
    assert_true(length > 0);
    data.tag = IO_REPARSE_TAG_MOUNT_POINT;
    data.targetLength = (WORD)(length * 2);
    data.printOffset = (WORD)(length * 2 + 2);
    data.dataLength = (WORD)(8 + length * 2 + 4);
    set_reparse_data(name, &data, 8 + (size_t)data.dataLength);
}

/* Removes a folder with all it holds. Links are removed, not followed. */
static void remove_folder(const wchar_t *folder)
{
    static wchar_t path[2 * PATH_CAPACITY];
    WIN32_FIND_DATAW found;
    HANDLE search;
    wchar_t *own = _wcsdup(folder);

    swprintf_s(path, 2 * PATH_CAPACITY, L"%s\\*", own);
    search = FindFirstFileW(path, &found);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0)
            {
                continue;
            }

            swprintf_s(path, 2 * PATH_CAPACITY, L"%s\\%s", own, found.cFileName);

            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            {
                DeleteFileW(path);
            }
            else if ((found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            {
                RemoveDirectoryW(path);
            }
            else
            {
                remove_folder(path);
            }
        } while (FindNextFileW(search, &found));

        FindClose(search);
    }

    RemoveDirectoryW(own);
    free(own);
}

static int make_folder(void **state)
{
    static int number;
    char temporary[MAX_PATH - 80];
    DWORD length = GetTempPathA(sizeof(temporary), temporary);

    (void)state;

    /* A length that is not below the size is that of a path that did not fit. */
    if (length == 0 || length >= sizeof(temporary))
    {
        return -1;
    }

    snprintf(g_folder, sizeof(g_folder), "%stest_mods_%lu_%d", temporary, GetCurrentProcessId(), ++number);
    clear_log();

    return CreateDirectoryA(g_folder, NULL) ? 0 : -1;
}

static int drop_folder(void **state)
{
    wchar_t folder[PATH_CAPACITY];

    (void)state;
    mods_Stop();
    MultiByteToWideChar(CP_ACP, 0, path_of(""), -1, folder, PATH_CAPACITY);
    folder[wcslen(folder) - 1] = L'\0';
    remove_folder(folder);

    return GetFileAttributesA(g_folder) == INVALID_FILE_ATTRIBUTES ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/*  Calls                                                              */
/* ------------------------------------------------------------------ */

static void start(const char *mods_txt)
{
    write_mods_txt(mods_txt);
    assert_true(mods_Start(g_folder));
}

/* Fails unless the open gives a file with this content. */
static void expect_content(enum mods_archive archive, const char *package, const char *path, const char *content)
{
    struct mods_file *file = mods_OpenFile(archive, package, path);
    char buffer[PATH_CAPACITY] = {0};

    if (file == NULL)
    {
        print_error("Not there: %s\nThe log:\n%s", path, g_log);
        fail();
    }

    assert_int_equal(mods_GetFileSize(file), strlen(content));
    assert_true(mods_ReadFile(file, 0, (int)strlen(content), buffer));
    assert_string_equal(buffer, content);
    mods_CloseFile(file);
}

static void expect_dat(const char *path, const char *content)
{
    expect_content(MODS_ARCHIVE_DAT, "data", path, content);
}

static void expect_no_dat(const char *package, const char *path)
{
    assert_null(mods_OpenFile(MODS_ARCHIVE_DAT, package, path));
}

static void expect_no_bundle(const char *path)
{
    assert_null(mods_OpenFile(MODS_ARCHIVE_BUNDLE, NULL, path));
}

static DWORD count_handles(void)
{
    DWORD count = 0;

    assert_true(GetProcessHandleCount(GetCurrentProcess(), &count));

    return count;
}

/* ------------------------------------------------------------------ */
/*  mods.txt                                                           */
/* ------------------------------------------------------------------ */

/* Starts without a usable mods.txt: one line in the log and no files. */
static void expect_no_mods(const char *message)
{
    clear_log();
    assert_false(mods_Start(g_folder));
    expect_message(message);
    expect_lines(1);
    expect_no_dat("data", "x");
}

static void test_no_folder_or_no_mods_txt_means_no_mods(void **state)
{
    char missing[MAX_PATH + 10];

    (void)state;
    add_file("a/dat/data/x");
    expect_no_mods("mods.txt\".\n");
    clear_log();
    snprintf(missing, sizeof(missing), "%s\\none", g_folder);
    assert_false(mods_Start(missing));
    expect_message("[mods] No mods: there is no \"");
    expect_lines(1);
}

static void test_a_mods_txt_that_cannot_be_read_means_no_mods(void **state)
{
    HANDLE handle;

    (void)state;
    add_file("a/dat/data/x");
    handle = create_file("mods.txt");
    expect_no_mods("mods.txt\" cannot be read (error 32).\n");
    CloseHandle(handle);
    write_mods_txt("a\n");
    handle = CreateFileA(path_of("mods.txt"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    assert_true(LockFile(handle, 0, 0, 1, 0));
    expect_no_mods("mods.txt\" cannot be read (error 33).\n");
    CloseHandle(handle);
    assert_true(DeleteFileA(path_of("mods.txt")));
    add_folder("mods.txt");
    expect_no_mods("mods.txt\" cannot be read (error 5).\n");
}

static void test_utf_16_means_no_mods(void **state)
{
    (void)state;
    add_file("a/dat/data/x");
    write_bytes("mods.txt", "\xFF\xFE\x61\0\n\0", 6);
    expect_no_mods("is UTF-16 or no text.");
    write_bytes("mods.txt", "\xFE\xFF\0\x61\0\n", 6);
    expect_no_mods("is UTF-16 or no text.");
    write_bytes("mods.txt", "a\0\n\0", 4);
    expect_no_mods("is UTF-16 or no text.");
    write_bytes("mods.txt", "\xFF\xFE", 2);
    expect_no_mods("is UTF-16 or no text.");
}

static void test_mods_txt_has_a_largest_size(void **state)
{
    static char text[65537];

    (void)state;
    add_file("a/dat/data/x");
    memset(text, ' ', sizeof(text));
    text[0] = 'a';
    write_bytes("mods.txt", text, 65537);
    expect_no_mods("is larger than 65536 bytes.\n");
    write_bytes("mods.txt", text, 65536);
    assert_true(mods_Start(g_folder));
    expect_dat("x", "a/dat/data/x");
}

static void test_mods_txt_can_be_written_in_many_ways(void **state)
{
    static const char *const texts[] = {
        "a b\nc\n",
        "a b\r\nc\r\n",
        "a b\nc",
        "\xEF\xBB\xBF"
        "a b\nc",
        "\n\n  a b \t\n\r\n\tc  \r\n   \n",
        "# a comment\na b\n#c\nc\n",
    };

    (void)state;
    add_file("a b/dat/data/x");
    add_file("c/dat/data/x");

    for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); ++i)
    {
        clear_log();
        start(texts[i]);
        expect_message("[mods] Mod 1 of 2: \"a b\", 1 files (1 in dat, 0 in bundle).\n");
        expect_message("[mods] Mod 2 of 2: \"c\", 1 files (1 in dat, 0 in bundle).\n");
        expect_message("[mods] dat \"data/x\": taken from \"a b\", skipped in \"c\".\n");
        expect_lines(3);
        mods_Stop();
    }
}

static void test_a_comment_starts_only_at_the_start_of_a_line(void **state)
{
    (void)state;
    add_file("#a/dat/data/x");
    add_file("b#c/dat/data/y");
    start(" #a\nb#c\n#b\n");
    expect_dat("x", "#a/dat/data/x");
    expect_dat("y", "b#c/dat/data/y");
}

static void test_a_mods_txt_without_names_means_no_mods(void **state)
{
    static const char *const texts[] = {"", "\xEF\xBB\xBF", "\n\n", "# a\n"};

    (void)state;

    for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); ++i)
    {
        write_mods_txt(texts[i]);
        expect_no_mods("[mods] No mods: none is active.\n");
    }
}

static void test_a_line_that_names_no_folder_is_skipped(void **state)
{
    char text[1000];

    (void)state;
    add_file("a/dat/data/x");
    add_file("b/a/dat/data/x");
    add_file("file");
    snprintf(text, sizeof(text),
             "none\n.\n..\nb/a\nb\\a\n.\\a\na\\\nfile\n%s\\a\nC:\nm\xF3"
             "d\na\n",
             g_folder);
    start(text);
    expect_message("mods.txt: there is no folder \"none\"; skipped.\n");
    expect_message("there is no folder \".\"; skipped.\n");
    expect_message("there is no folder \"..\"; skipped.\n");
    expect_message("there is no folder \"b/a\"; skipped.\n");
    expect_message("there is no folder \"b\\a\"; skipped.\n");
    expect_message("there is no folder \".\\a\"; skipped.\n");
    expect_message("there is no folder \"a\\\"; skipped.\n");
    expect_message("there is no folder \"file\"; skipped.\n");
    expect_message("there is no folder \"C:\"; skipped.\n");
    expect_message("mods.txt: the name \"m?d\" has characters outside ASCII; skipped.\n");
    expect_message("[mods] \"b\" is off: mods.txt does not name it.\n");
    expect_message("Mod 1 of 1: \"a\", 1 files");
    expect_lines(13);
}

static void test_the_name_of_a_mod_matches_exactly(void **state)
{
    (void)state;
    add_file("Mod/dat/data/x");
    write_mods_txt("mod\n");
    assert_false(mods_Start(g_folder));
    expect_message("[mods] mods.txt: \"mod\" differs from the folder \"Mod\" only in case; skipped.\n");
    expect_message("[mods] \"Mod\" is off: mods.txt does not name it.\n");
}

static void test_the_first_line_of_a_mod_counts(void **state)
{
    (void)state;
    add_file("a/dat/data/x");
    add_file("b/dat/data/x");
    start("a\nb\na\n");
    expect_message("[mods] mods.txt: \"a\" is there twice; the first line counts.\n");
    expect_message("Mod 1 of 2: \"a\"");
    expect_dat("x", "a/dat/data/x");
}

/* ------------------------------------------------------------------ */
/*  Listing                                                            */
/* ------------------------------------------------------------------ */

static void add_wide_file(const char *folder, const wchar_t *name)
{
    wchar_t path[PATH_CAPACITY];
    HANDLE handle;

    add_folder(folder);
    MultiByteToWideChar(CP_ACP, 0, path_of(folder), -1, path, PATH_CAPACITY);
    wcscat_s(path, PATH_CAPACITY, L"\\");
    wcscat_s(path, PATH_CAPACITY, name);
    handle = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    assert_true(handle != INVALID_HANDLE_VALUE);
    CloseHandle(handle);
}

static void test_a_name_outside_ascii_is_skipped(void **state)
{
    wchar_t path[PATH_CAPACITY];

    (void)state;
    add_file("a/dat/data/x");
    add_wide_file("a/dat/data", L"\x17C\xF3\x142w");
    add_wide_file("a/dat/data", L"\xFF59"); /* a wide y; Windows can turn it into a plain one */
    add_wide_file("a/bundle", L"\xD3");
    add_file("a/dat/data/\x7F");
    MultiByteToWideChar(CP_ACP, 0, path_of("m\xF3"), -1, path, PATH_CAPACITY);
    assert_true(CreateDirectoryW(path, NULL));
    start("a\nm?\n");
    expect_message("[mods] \"a\", dat \"data/???w\": the name has characters outside ASCII; skipped.\n");
    assert_int_equal(count_messages("[mods] \"a\", dat \"data/?\": the name has characters outside ASCII; skipped.\n"),
                     2);
    expect_message("[mods] \"a\", bundle \"\\?\": the name has characters outside ASCII; skipped.\n");
    expect_message("mods.txt: there is no folder \"m?\"; skipped.\n");
    expect_message("[mods] \"m?\" is off: the name has characters outside ASCII.\n");
    expect_message("\"a\", 1 files");
    expect_no_dat("data", "y");
}

static void test_a_link_in_a_mod_is_not_followed(void **state)
{
    (void)state;
    add_file("a/dat/data/x");
    add_file("a/dat/data/linked");
    set_tag("a/dat/data/linked", TAG_LINK);
    add_file("outside/y");
    add_junction("a/dat/data/folder", "outside");
    add_junction("a/dat/data/circle", "a/dat/data");
    add_junction("b/dat", "a/dat");
    start("a\nb\n");
    expect_message("[mods] \"a\", dat \"data/linked\": it is a link; skipped.\n");
    expect_message("[mods] \"a\", dat \"data/folder\": it is a link; skipped.\n");
    expect_message("[mods] \"a\", dat \"data/circle\": it is a link; skipped.\n");
    expect_message("[mods] \"b\": the folder \"dat\" is a link; skipped.\n");
    expect_message("\"a\", 1 files");
    expect_message("\"b\", 0 files");
    expect_no_dat("data", "folder/y");
}

static void test_a_real_link_to_a_file_is_not_followed(void **state)
{
    (void)state;
    add_file("outside");
    add_file("a/dat/data/x");

    /* 2 allows it without rights where the developer mode of Windows is on. */
    if (!CreateSymbolicLinkA(path_of("a/dat/data/y"), path_of("outside"), 2))
    {
        skip();
    }

    start("a\n");
    expect_message("[mods] \"a\", dat \"data/y\": it is a link; skipped.\n");
    expect_no_dat("data", "y");
}

static void test_a_reparse_point_that_is_no_link_is_listed(void **state)
{
    (void)state;
    add_file("a/dat/data/x");
    set_tag("a/dat/data/x", TAG_NO_LINK);
    start("a\n");
    expect_message("\"a\", 1 files");
    expect_lines(1);
    expect_no_dat("data", "x"); /* no driver knows the tag, so it cannot be opened */
    expect_message("the file cannot be opened");
}

static void test_the_folder_of_a_mod_can_be_a_link(void **state)
{
    (void)state;
    add_file("elsewhere/a/dat/data/x");
    add_junction("a", "elsewhere/a");
    start("a\n");
    expect_dat("x", "elsewhere/a/dat/data/x");
}

static void test_a_mod_whose_link_is_broken_is_off(void **state)
{
    (void)state;
    add_folder("elsewhere");
    add_junction("a", "elsewhere");
    assert_true(RemoveDirectoryA(path_of("elsewhere")));
    write_mods_txt("a\n");
    assert_false(mods_Start(g_folder));
    expect_message("[mods] \"a\" is off: its folder cannot be listed (error ");
    expect_message("[mods] No mods: none is active.\n");
}

static void add_large_file(const char *name, LONGLONG size)
{
    HANDLE handle = create_file(name);
    LARGE_INTEGER end;
    DWORD returned;

    end.QuadPart = size;
    assert_true(DeviceIoControl(handle, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &returned, NULL));
    assert_true(SetFilePointerEx(handle, end, NULL, FILE_BEGIN));
    assert_true(SetEndOfFile(handle));
    CloseHandle(handle);
}

static void test_a_file_can_have_up_to_int_max_bytes(void **state)
{
    struct mods_file *file;
    char byte = 1;

    (void)state;
    add_large_file("a/dat/data/most", INT_MAX);
    add_large_file("a/dat/data/more", (LONGLONG)INT_MAX + 1);
    add_large_file("a/dat/data/4gb", 0x100000001);
    start("a\n");
    expect_message("[mods] \"a\", dat \"data/more\": the file is larger than 2147483647 bytes; skipped.\n");
    expect_message("[mods] \"a\", dat \"data/4gb\": the file is larger than 2147483647 bytes; skipped.\n");
    expect_message("\"a\", 1 files");
    expect_no_dat("data", "more");
    file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "most");
    assert_non_null(file);
    assert_int_equal(mods_GetFileSize(file), INT_MAX);
    assert_true(mods_ReadFile(file, INT_MAX - 1, 1, &byte));
    assert_int_equal(byte, 0);
    assert_false(mods_ReadFile(file, INT_MAX, 1, &byte));
    assert_false(mods_ReadFile(file, 1, INT_MAX, &byte));
    mods_CloseFile(file);
}

static void test_an_empty_file_is_listed(void **state)
{
    (void)state;
    write_bytes("a/dat/data/x", "", 0);
    start("a\n");
    expect_dat("x", "");
}

/* The listing of Windows can still have the size from before a change under another name. */
static void test_the_size_of_a_file_with_two_names_is_right(void **state)
{
    (void)state;
    write_bytes("other", "old", 3);
    add_folder("a/dat/data");
    assert_true(CreateHardLinkA(path_of("a/dat/data/x"), path_of("other"), NULL));
    write_bytes("other", "longer", 6);
    start("a\n");
    expect_dat("x", "longer");
}

static void test_a_mod_that_cannot_be_listed_is_off(void **state)
{
    static const char *const folders[] = {"a", "a/bundle", "a/dat/data/sub"};
    static const char *const messages[] = {
        "[mods] \"a\" is off: its folder cannot be listed (error 5).\n",
        "[mods] \"a\" is off: the folder bundle \"\" cannot be listed (error 5).\n",
        "[mods] \"a\" is off: the folder dat \"data/sub\" cannot be listed (error 5).\n",
    };

    bool isStarted;

    (void)state;
    add_file("a/dat/data/x");
    add_file("a/dat/data/sub/y");
    add_file("a/dat/data/z");
    add_file("a/bundle/SCOUNDREL/DATA/X");
    add_file("b/dat/data/x");

    for (int i = 0; i < 3; ++i)
    {
        clear_log();
        write_mods_txt("a\nb\n");
        set_access(folders[i], false);
        isStarted = mods_Start(g_folder);
        set_access(folders[i], true);
        assert_true(isStarted);
        expect_message(messages[i]);
        expect_message("[mods] Mod 1 of 1: \"b\", 1 files (1 in dat, 0 in bundle).\n");
        expect_lines(2);
        expect_dat("x", "b/dat/data/x");
        expect_no_dat("data", "z");
        expect_no_bundle("\\SCOUNDREL\\DATA\\X");
        mods_Stop();
    }
}

static void test_mods_that_cannot_be_listed_leave_no_mods(void **state)
{
    bool isStarted;

    (void)state;
    add_file("a/dat/data/x");
    write_mods_txt("a\n");

    /* The file can still be opened by its name. */
    set_access("", false);
    isStarted = mods_Start(g_folder);
    set_access("", true);
    assert_false(isStarted);
    expect_message("cannot be listed (error 5).\n");
    expect_lines(1);
}

static void test_a_path_that_is_too_long_puts_the_mod_off(void **state)
{
    char longest[PATH_CAPACITY];
    char path[PATH_CAPACITY];

    (void)state;

    /* 259 characters with the package, in two names. */
    memset(longest, 'n', sizeof(longest));
    longest[100] = '/';
    longest[254] = '\0';
    snprintf(path, sizeof(path), "a/dat/data/%s", longest);
    add_file(path);
    add_file("a/dat/data/x");
    start("a\n");
    expect_dat(longest, path);
    strcat_s(longest, sizeof(longest), "n");
    expect_no_dat("data", longest);
    mods_Stop();

    strcat_s(path, sizeof(path), "n");
    add_file(path);
    clear_log();
    assert_false(mods_Start(g_folder));
    expect_message("[mods] \"a\" is off: a path in dat \"data/nnn");
    expect_message("nnn\" is longer than 259 characters.\n");
}

static void test_the_manifests_are_left_out(void **state)
{
    (void)state;
    add_file("a/dat/dat-hdr.json");
    add_file("a/dat/loose");
    add_file("a/dat/data/dat-hdr.json");
    add_file("a/bundle/bundle.json");
    add_file("a/readme.txt");
    add_file("a/pictures/x");
    add_file("b/bundle/dat-hdr.json");
    start("a\nb\n");
    expect_message("[mods] \"a\", dat \"loose\": it is in no package; skipped.\n");
    expect_message(
        "[mods] \"b\", bundle \"\\dat-hdr.json\": names in the BUNDLE files have no lower case letters; skipped.\n");
    expect_message("Mod 1 of 2: \"a\", 1 files (1 in dat, 0 in bundle).\n");
    expect_message("Mod 2 of 2: \"b\", 0 files (0 in dat, 0 in bundle).\n");
    expect_lines(4);
}

static void test_lower_case_in_a_bundle_is_skipped_at_once(void **state)
{
    (void)state;
    add_file("a/bundle/SCOUNDREL/DATA/X.TGA");
    add_file("a/bundle/SCOUNDREL/DATA/y.TGA");
    add_file("a/bundle/SCOUNDREL/Fett/Z.TGA");
    add_file("a/bundle/SCOUNDREL/Fett/W.TGA");
    start("a\n");
    expect_message("[mods] \"a\", bundle \"\\SCOUNDREL\\DATA\\y.TGA\": names in the BUNDLE files have no lower case");
    expect_message("[mods] \"a\", bundle \"\\SCOUNDREL\\Fett\": names in the BUNDLE files have no lower case");
    expect_lines(3);
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X.TGA", "a/bundle/SCOUNDREL/DATA/X.TGA");
}

static void test_a_file_outside_the_data_of_the_bundles_is_skipped_at_once(void **state)
{
    static const char *const reason = "the game asks only for files below \\SCOUNDREL\\DATA; skipped.\n";
    static const char *const names[] = {"\\FILE",         "\\FETT",           "\\SCOUNDREL2",
                                        "\\SCOUNDREL\\X", "\\SCOUNDREL\\DAT", "\\SCOUNDREL\\DATA2"};
    char message[200];

    (void)state;
    add_file("a/bundle/FILE");
    add_file("a/bundle/FETT/X.TGA");
    add_file("a/bundle/FETT/Y.TGA");
    add_file("a/bundle/SCOUNDREL2/DATA/X.TGA");
    add_file("a/bundle/SCOUNDREL/X");
    add_file("a/bundle/SCOUNDREL/DAT/X.TGA");
    add_file("a/bundle/SCOUNDREL/DATA2/X.TGA");
    add_file("a/bundle/SCOUNDREL/DATA/X.TGA");
    add_file("a/bundle/SCOUNDREL/DATA/FETT/SCOUNDREL/X.TGA");
    add_file("b/bundle/SCOUNDREL/DATA");
    add_file("c/bundle/SCOUNDREL");
    start("a\nb\nc\n");

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        snprintf(message, sizeof(message), "[mods] \"a\", bundle \"%s\": %s", names[i], reason);
        expect_message(message);
    }

    snprintf(message, sizeof(message), "[mods] \"b\", bundle \"\\SCOUNDREL\\DATA\": %s", reason);
    expect_message(message);
    snprintf(message, sizeof(message), "[mods] \"c\", bundle \"\\SCOUNDREL\": %s", reason);
    expect_message(message);
    expect_message("\"a\", 2 files (0 in dat, 2 in bundle).\n");
    expect_lines(8 + 3);
    expect_no_bundle("\\FETT\\X.TGA");
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X.TGA", "a/bundle/SCOUNDREL/DATA/X.TGA");
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\FETT\\SCOUNDREL\\X.TGA",
                   "a/bundle/SCOUNDREL/DATA/FETT/SCOUNDREL/X.TGA");
}

static void test_the_folders_of_the_archives_match_exactly(void **state)
{
    (void)state;
    add_file("a/Dat/data/x");
    add_file("a/BUNDLE/X");
    write_mods_txt("a\n");
    assert_false(mods_Start(g_folder));
    expect_message("[mods] \"a\": the folder \"Dat\" differs from \"dat\" only in case; skipped.\n");
    expect_message("[mods] \"a\": the folder \"BUNDLE\" differs from \"bundle\" only in case; skipped.\n");
    expect_message("\"a\", 0 files");
}

/* ------------------------------------------------------------------ */
/*  The string table                                                   */
/* ------------------------------------------------------------------ */

static void expect_language_table(const char *content)
{
    expect_content(MODS_ARCHIVE_NONE, NULL, "language.tab", content);
}

static void expect_no_language_table(void)
{
    assert_null(mods_OpenFile(MODS_ARCHIVE_NONE, NULL, "language.tab"));
}

static void test_a_mod_can_have_only_the_language_table(void **state)
{
    (void)state;
    add_file("a/language.tab");
    start("a\n");
    expect_message("[mods] Mod 1 of 1: \"a\", 1 files (0 in dat, 0 in bundle, language.tab).\n");
    expect_lines(1);

    for (int i = 0; i < 3; ++i)
    {
        expect_language_table("a/language.tab");
    }

    expect_message("[mods] \"a\", file \"language.tab\": opened.\n");
    expect_lines(2);
}

static void test_the_first_mod_with_a_language_table_wins(void **state)
{
    (void)state;
    add_file("a/language.tab");
    add_file("b/language.tab");
    add_file("c/dat/data/x");
    start("c\na\nb\n");
    expect_message("[mods] file \"language.tab\": taken from \"a\", skipped in \"b\".\n");
    expect_message("\"c\", 1 files (1 in dat, 0 in bundle).\n");
    expect_language_table("a/language.tab");
    mods_Stop();

    clear_log();
    start("b\na\n");
    expect_message("[mods] file \"language.tab\": taken from \"b\", skipped in \"a\".\n");
    expect_language_table("b/language.tab");
}

static void test_the_language_table_in_the_wrong_case_is_skipped_at_once(void **state)
{
    (void)state;
    add_file("a/LANGUAGE.TAB");
    add_file("b/language.tab");
    start("a\nb\n");
    expect_message("[mods] \"a\": the file \"LANGUAGE.TAB\" differs from \"language.tab\" only in case; skipped.\n");
    expect_message("\"a\", 0 files (0 in dat, 0 in bundle).\n");
    expect_lines(3);
    expect_language_table("b/language.tab");
}

/* The other rules stay as they are, and other files next to the folders of the archives are still up to the mod. */
static void test_the_language_table_in_the_wrong_place_is_not_used(void **state)
{
    (void)state;
    add_file("a/dat/language.tab");
    add_file("a/bundle/language.tab");
    add_file("b/bundle/LANGUAGE.TAB");
    add_file("b/bundle/SCOUNDREL/LANGUAGE.TAB");
    add_file("c/lngm.dat");
    add_file("c/language.txt");
    add_file("c/language.tab.bak");
    add_file("c/text/language.tab");
    add_file("d/language.tab/x");
    add_file("d/dat/data/language.tab");
    start("a\nb\nc\nd\n");
    expect_message("[mods] \"a\", dat \"language.tab\": it is in no package; skipped.\n");
    expect_message("[mods] \"a\", bundle \"\\language.tab\": names in the BUNDLE files have no lower case letters; "
                   "skipped.\n");
    expect_message("[mods] \"b\", bundle \"\\LANGUAGE.TAB\": the game asks only for files below \\SCOUNDREL\\DATA; "
                   "skipped.\n");
    expect_message("[mods] \"b\", bundle \"\\SCOUNDREL\\LANGUAGE.TAB\": the game asks only for files below "
                   "\\SCOUNDREL\\DATA; skipped.\n");
    expect_message("\"c\", 0 files (0 in dat, 0 in bundle).\n");
    expect_message("\"d\", 1 files (1 in dat, 0 in bundle).\n");
    expect_lines(4 + 4);
    expect_no_language_table();
    assert_null(mods_OpenFile(MODS_ARCHIVE_NONE, NULL, "lngm.dat"));
}

static void test_the_language_table_can_be_no_link(void **state)
{
    (void)state;
    add_file("a/language.tab");
    set_tag("a/language.tab", TAG_LINK);
    add_file("a/dat/data/x");
    start("a\n");
    expect_message("[mods] \"a\": the file \"language.tab\" is a link; skipped.\n");
    expect_message("\"a\", 1 files (1 in dat, 0 in bundle).\n");
    expect_no_language_table();
}

static void test_a_language_table_that_changed_leaves_the_next_mod(void **state)
{
    (void)state;
    add_file("a/language.tab");
    add_file("b/language.tab");
    start("a\nb\n");
    write_bytes("a/language.tab", "longer than it was before", 25);
    expect_language_table("b/language.tab");
    expect_message("[mods] \"a\", file \"language.tab\": the size has changed from 14 to 25 bytes; skipped.\n");
    expect_message("[mods] \"b\", file \"language.tab\": opened.\n");
}

/* Without the long form of the path Windows opens a device for the one and another file for the other. */
static void test_names_are_taken_as_they_are(void **state)
{
    (void)state;
    add_file("a/dat/data/NUL");
    add_file("a/dat/data/dot.");
    start("a\n");
    expect_dat("NUL", "a/dat/data/NUL");
    expect_dat("dot.", "a/dat/data/dot.");
}

/* ------------------------------------------------------------------ */
/*  Lookup                                                             */
/* ------------------------------------------------------------------ */

static void test_only_the_exact_path_is_found(void **state)
{
    static char longPath[5000];

    (void)state;
    add_file("a/dat/data/level/lv_0/dat");
    add_file("a/bundle/SCOUNDREL/DATA/X");
    start("a\n");
    clear_log();
    expect_dat("level/lv_0/dat", "a/dat/data/level/lv_0/dat");
    expect_no_dat("data", "level");
    expect_no_dat("data", "level/lv_0/");
    expect_no_dat("data", "level/lv_0/da");
    expect_no_dat("data", "level/lv_0/dat/more");
    expect_no_dat("data", "level\\lv_0\\dat");
    expect_no_dat("data", "/level/lv_0/dat");
    expect_no_dat("data", "level//lv_0/dat");
    expect_no_dat("data", "./level/lv_0/dat");
    expect_no_dat("data", "../data/level/lv_0/dat");
    expect_no_dat("data", "level/../level/lv_0/dat");
    expect_no_dat("data", "");
    expect_no_dat("data", NULL);
    expect_no_dat("data2", "level/lv_0/dat");
    expect_no_dat("data/level", "lv_0/dat");
    expect_no_dat("", "data/level/lv_0/dat");
    expect_no_dat(NULL, "data/level/lv_0/dat");
    expect_no_dat("data", path_of("a/dat/data/level/lv_0/dat"));
    expect_no_bundle("SCOUNDREL\\DATA\\X");
    expect_no_bundle("C:\\SCOUNDREL\\DATA\\X");
    expect_no_bundle("/SCOUNDREL/DATA/X");
    expect_no_bundle("\\SCOUNDREL\\DATA");
    expect_no_bundle("");
    expect_no_bundle(NULL);
    memset(longPath, 'x', sizeof(longPath) - 1);
    expect_no_dat("data", longPath);
    expect_no_dat(longPath, "x");
    expect_no_bundle(longPath);
    expect_lines(0);
}

static void test_the_archives_do_not_meet(void **state)
{
    (void)state;
    add_file("a/dat/SCOUNDREL/DATA/Y");
    add_file("b/bundle/SCOUNDREL/DATA/Y");
    start("a\nb\n");
    expect_lines(2);
    expect_content(MODS_ARCHIVE_DAT, "SCOUNDREL", "DATA/Y", "a/dat/SCOUNDREL/DATA/Y");
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\Y", "b/bundle/SCOUNDREL/DATA/Y");
    expect_no_bundle("SCOUNDREL/DATA/Y");
}

static void test_a_file_that_differs_only_in_case_is_logged_once(void **state)
{
    (void)state;
    add_file("a/dat/data/Name");
    add_file("a/dat/data/Level/x");
    add_file("a/dat/Data2/y");
    start("a\n");
    clear_log();

    for (int i = 0; i < 3; ++i)
    {
        expect_no_dat("data", "name");
        expect_no_dat("data", "level/x");
        expect_no_dat("data2", "y");
        expect_no_dat("data2", "Y");
    }

    expect_message("[mods] \"a\", dat \"data/Name\": differs from \"data/name\" only in case; skipped.\n");
    expect_message("[mods] \"a\", dat \"data/Level/x\": differs from \"data/level/x\" only in case; skipped.\n");
    expect_message("[mods] \"a\", dat \"Data2/y\": differs from \"data2/y\" only in case; skipped.\n");
    expect_lines(3);
    expect_dat("Name", "a/dat/data/Name");
}

static void test_all_files_of_a_long_list_are_found(void **state)
{
    static const char *const names[] = {"A_", "ab", "a0", "aZ", "_", "[", "z", "Z0", "a", "a.b", "a-b", "a b"};
    char name[100];
    char content[110];

    (void)state;

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        snprintf(content, sizeof(content), "a/dat/data/%s", names[i]);
        add_file(content);
    }

    for (int i = 0; i < 600; ++i)
    {
        snprintf(content, sizeof(content), "a/dat/data/%d/%c%d", i % 7, i % 2 == 0 ? 'F' : 'f', i);
        add_file(content);
    }

    start("a\n");
    expect_message("\"a\", 612 files");
    clear_log();

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        snprintf(content, sizeof(content), "a/dat/data/%s", names[i]);
        expect_dat(names[i], content);
    }

    for (int i = 0; i < 600; ++i)
    {
        snprintf(name, sizeof(name), "%d/%c%d", i % 7, i % 2 == 0 ? 'F' : 'f', i);
        snprintf(content, sizeof(content), "a/dat/data/%s", name);
        expect_dat(name, content);
    }

    expect_lines(0);
}

/* ------------------------------------------------------------------ */
/*  Several mods                                                       */
/* ------------------------------------------------------------------ */

static void test_the_first_mod_in_mods_txt_wins(void **state)
{
    (void)state;
    add_file("a/dat/data/x");
    add_file("b/dat/data/x");
    add_file("c/dat/data/x");
    add_file("c/dat/data/only");
    add_file("b/bundle/SCOUNDREL/DATA/X");
    add_file("c/bundle/SCOUNDREL/DATA/X");
    start("a\nb\nc\n");
    expect_message("[mods] dat \"data/x\": taken from \"a\", skipped in \"b\", \"c\".\n");
    expect_message("[mods] bundle \"\\SCOUNDREL\\DATA\\X\": taken from \"b\", skipped in \"c\".\n");
    expect_lines(5);
    expect_dat("x", "a/dat/data/x");
    expect_dat("only", "c/dat/data/only");
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X", "b/bundle/SCOUNDREL/DATA/X");
    mods_Stop();

    clear_log();
    start("c\nb\na\n");
    expect_message("[mods] dat \"data/x\": taken from \"c\", skipped in \"b\", \"a\".\n");
    expect_message("[mods] bundle \"\\SCOUNDREL\\DATA\\X\": taken from \"c\", skipped in \"b\".\n");
    expect_dat("x", "c/dat/data/x");
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X", "c/bundle/SCOUNDREL/DATA/X");
    mods_Stop();

    clear_log();
    start("b\na\n");
    expect_message("[mods] dat \"data/x\": taken from \"b\", skipped in \"a\".\n");
    expect_message("[mods] \"c\" is off: mods.txt does not name it.\n");
    expect_dat("x", "b/dat/data/x");
    expect_no_dat("data", "only");
}

static void test_the_wrong_case_in_a_higher_mod_leaves_the_lower_one(void **state)
{
    (void)state;
    add_file("a/dat/data/X");
    add_file("b/dat/data/x");
    add_file("c/dat/data/X");
    start("a\nb\nc\n");
    expect_message("[mods] dat \"data/X\": taken from \"a\", skipped in \"c\".\n");
    clear_log();
    expect_dat("x", "b/dat/data/x");
    expect_dat("x", "b/dat/data/x");
    expect_message("[mods] \"a\", dat \"data/X\": differs from \"data/x\" only in case; skipped.\n");
    expect_message("[mods] \"c\", dat \"data/X\": differs from \"data/x\" only in case; skipped.\n");
    expect_lines(2);
}

static void test_a_message_with_many_mods_is_cut_with_a_count(void **state)
{
    char mods_txt[4000] = "";
    char name[PATH_CAPACITY];

    (void)state;

    for (int i = 0; i < 8; ++i)
    {
        snprintf(name, sizeof(name), "%d%0200d", i, 0);
        strcat_s(mods_txt, sizeof(mods_txt), name);
        strcat_s(mods_txt, sizeof(mods_txt), "\n");
        strcat_s(name, sizeof(name), "/dat/data/x");
        add_file(name);
    }

    start(mods_txt);
    expect_message("\" and 2 more.\n");
    expect_lines(9);
}

/* ------------------------------------------------------------------ */
/*  Open                                                               */
/* ------------------------------------------------------------------ */

static void test_a_file_that_changed_leaves_the_next_mod(void **state)
{
    struct mods_file *file;
    HANDLE locked;

    (void)state;
    add_file("a/dat/data/deleted");
    add_file("a/dat/data/longer");
    add_file("a/dat/data/shorter");
    add_file("a/dat/data/locked");
    add_file("a/dat/data/alone");
    add_file("b/dat/data/deleted");
    add_file("b/dat/data/longer");
    add_file("b/dat/data/shorter");
    add_file("b/dat/data/locked");
    start("a\nb\n");
    clear_log();
    assert_true(DeleteFileA(path_of("a/dat/data/deleted")));
    assert_true(DeleteFileA(path_of("a/dat/data/alone")));
    write_bytes("a/dat/data/longer", "more than twenty bytes", 22);
    write_bytes("a/dat/data/shorter", "few", 3);
    locked = CreateFileA(path_of("a/dat/data/locked"), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_EXISTING, 0, NULL);
    assert_true(locked != INVALID_HANDLE_VALUE);

    for (int i = 0; i < 5; ++i)
    {
        expect_dat("deleted", "b/dat/data/deleted");
        expect_dat("longer", "b/dat/data/longer");
        expect_dat("shorter", "b/dat/data/shorter");
        expect_dat("locked", "b/dat/data/locked");
        expect_no_dat("data", "alone");
    }

    CloseHandle(locked);
    file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "deleted");
    assert_non_null(file);
    assert_string_equal(mods_GetFileMod(file), "b");
    mods_CloseFile(file);
    expect_message("[mods] \"a\", dat \"data/deleted\": the file cannot be opened (error 2); skipped.\n");
    expect_message("[mods] \"a\", dat \"data/alone\": the file cannot be opened (error 2); skipped.\n");
    expect_message("[mods] \"a\", dat \"data/longer\": the size has changed from 17 to 22 bytes; skipped.\n");
    expect_message("[mods] \"a\", dat \"data/shorter\": the size has changed from 18 to 3 bytes; skipped.\n");
    expect_message("[mods] \"a\", dat \"data/locked\": the file cannot be opened (error 32); skipped.\n");
    expect_lines(5);
}

/* Each mod whose file is used gets a line, and a file of DATA.DAT none. */
static void test_the_first_open_of_a_bundle_file_is_logged(void **state)
{
    HANDLE locked;

    (void)state;
    add_file("a/bundle/SCOUNDREL/DATA/X");
    add_file("b/bundle/SCOUNDREL/DATA/X");
    add_file("a/dat/data/x");
    start("a\nb\n");
    clear_log();
    expect_dat("x", "a/dat/data/x");
    expect_no_bundle("\\SCOUNDREL\\DATA\\Y");
    expect_lines(0);

    for (int i = 0; i < 3; ++i)
    {
        expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X", "a/bundle/SCOUNDREL/DATA/X");
    }

    expect_message("[mods] \"a\", bundle \"\\SCOUNDREL\\DATA\\X\": opened.\n");
    expect_lines(1);
    locked = CreateFileA(path_of("a/bundle/SCOUNDREL/DATA/X"), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_EXISTING, 0, NULL);
    assert_true(locked != INVALID_HANDLE_VALUE);
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X", "b/bundle/SCOUNDREL/DATA/X");
    expect_content(MODS_ARCHIVE_BUNDLE, NULL, "\\SCOUNDREL\\DATA\\X", "b/bundle/SCOUNDREL/DATA/X");
    CloseHandle(locked);
    expect_message("[mods] \"a\", bundle \"\\SCOUNDREL\\DATA\\X\": the file cannot be opened (error 32); skipped.\n");
    expect_message("[mods] \"b\", bundle \"\\SCOUNDREL\\DATA\\X\": opened.\n");
    expect_lines(3);
}

/* Both messages are about the same file, and each comes once. */
static void test_a_file_can_have_both_messages(void **state)
{
    (void)state;
    add_file("a/dat/data/X");
    start("a\n");
    clear_log();
    expect_no_dat("data", "x");
    assert_true(DeleteFileA(path_of("a/dat/data/X")));
    expect_no_dat("data", "X");
    expect_no_dat("data", "X");
    expect_message("differs from \"data/x\" only in case; skipped.\n");
    expect_message("the file cannot be opened (error 2); skipped.\n");
    expect_lines(2);
}

static void test_an_open_file_can_be_read_but_not_changed(void **state)
{
    struct mods_file *first;
    struct mods_file *second;
    HANDLE handle;
    char byte;

    (void)state;
    add_file("a/dat/data/x");
    start("a\n");
    first = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
    second = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
    assert_non_null(first);
    assert_non_null(second);
    assert_ptr_not_equal(first, second);
    assert_string_equal(mods_GetFileMod(first), "a");
    mods_CloseFile(first);
    assert_true(mods_ReadFile(second, 2, 1, &byte));
    assert_int_equal(byte, 'd');
    assert_false(DeleteFileA(path_of("a/dat/data/x")));
    assert_int_equal(GetLastError(), ERROR_SHARING_VIOLATION);
    assert_false(MoveFileA(path_of("a/dat/data/x"), path_of("a/dat/data/y")));
    assert_int_equal(GetLastError(), ERROR_SHARING_VIOLATION);
    handle = CreateFileA(path_of("a/dat/data/x"), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_EXISTING, 0, NULL);
    assert_true(handle == INVALID_HANDLE_VALUE);
    handle = CreateFileA(path_of("a/dat/data/x"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    assert_true(handle != INVALID_HANDLE_VALUE);
    CloseHandle(handle);
    mods_CloseFile(second);
    assert_true(DeleteFileA(path_of("a/dat/data/x")));
    mods_CloseFile(NULL);
}

static void test_a_read_gives_all_bytes_or_fails(void **state)
{
    struct mods_file *file;
    char buffer[11] = "..........";

    (void)state;
    write_bytes("a/dat/data/x", "0123456789", 10);
    start("a\n");
    clear_log();
    file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
    assert_non_null(file);
    assert_true(mods_ReadFile(file, 7, 3, buffer));
    assert_memory_equal(buffer, "789.......", 10);
    assert_true(mods_ReadFile(file, 0, 2, buffer));
    assert_memory_equal(buffer, "019.......", 10);
    assert_true(mods_ReadFile(file, 4, 3, buffer));
    assert_memory_equal(buffer, "456.......", 10);
    assert_true(mods_ReadFile(file, 0, 10, buffer));
    assert_memory_equal(buffer, "0123456789", 10);
    assert_true(mods_ReadFile(file, 0, 0, NULL));
    assert_true(mods_ReadFile(file, 10, 0, NULL));
    memset(buffer, '.', 10);
    assert_false(mods_ReadFile(file, 11, 0, buffer));
    assert_false(mods_ReadFile(file, 10, 1, buffer));
    assert_false(mods_ReadFile(file, 8, 3, buffer));
    assert_false(mods_ReadFile(file, -1, 1, buffer));
    assert_false(mods_ReadFile(file, 1, -1, buffer));
    assert_false(mods_ReadFile(file, INT_MAX, INT_MAX, buffer));
    assert_memory_equal(buffer, "..........", 10);
    expect_lines(0);
    mods_CloseFile(file);
}

static void test_a_failed_read_is_logged_once_for_each_open_file(void **state)
{
    struct mods_file *file;
    HANDLE handle;
    char buffer[10];

    (void)state;
    write_bytes("a/dat/data/x", "0123456789", 10);
    start("a\n");
    clear_log();
    file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
    assert_non_null(file);
    handle = CreateFileA(path_of("a/dat/data/x"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    assert_true(LockFile(handle, 5, 0, 1, 0));
    assert_false(mods_ReadFile(file, 0, 10, buffer));
    assert_false(mods_ReadFile(file, 5, 1, buffer));
    assert_true(mods_ReadFile(file, 0, 5, buffer));
    expect_message("[mods] \"a\", dat \"data/x\": the file cannot be read (error 33).\n");
    expect_lines(1);
    mods_CloseFile(file);

    /* Another open file has a message of its own. */
    file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
    assert_non_null(file);
    assert_false(mods_ReadFile(file, 0, 10, buffer));
    expect_lines(2);
    mods_CloseFile(file);
    CloseHandle(handle);
}

/* ------------------------------------------------------------------ */
/*  Threads                                                            */
/* ------------------------------------------------------------------ */

#define THREAD_COUNT 4
#define THREAD_FILES 50
#define SHARED_SIZE 65536

static struct mods_file *g_shared;
static HANDLE g_go;

/* Opens files that are gone and files of the bundles, and reads one file at places of its own. Returns the number of
 * wrong results. */
static DWORD WINAPI use_files(void *context)
{
    unsigned int position = (unsigned int)(uintptr_t)context * 1000;
    struct mods_file *file;
    DWORD errors = 0;
    char name[40];

    WaitForSingleObject(g_go, INFINITE);

    for (int i = 0; i < THREAD_FILES; ++i)
    {
        snprintf(name, sizeof(name), "%d", i);
        errors += mods_OpenFile(MODS_ARCHIVE_DAT, "data", name) != NULL;
        snprintf(name, sizeof(name), "CASE%d", i);
        errors += mods_OpenFile(MODS_ARCHIVE_DAT, "data", name) != NULL;
        snprintf(name, sizeof(name), "\\SCOUNDREL\\DATA\\%d", i);
        file = mods_OpenFile(MODS_ARCHIVE_BUNDLE, NULL, name);
        errors += file == NULL;
        mods_CloseFile(file);
    }

    for (int i = 0; i < 5000; ++i)
    {
        unsigned int value = 0;

        position = (position * 5 + 12) % SHARED_SIZE & ~3u;
        errors += !mods_ReadFile(g_shared, (int)position, sizeof(value), &value);
        errors += value != position;
    }

    return errors;
}

static void test_threads_share_a_file_and_the_messages(void **state)
{
    static unsigned int numbers[SHARED_SIZE / 4];
    HANDLE threads[THREAD_COUNT];
    char name[40];

    (void)state;

    for (unsigned int i = 0; i < SHARED_SIZE / 4; ++i)
    {
        numbers[i] = i * 4;
    }

    write_bytes("a/dat/data/shared", numbers, sizeof(numbers));

    for (int i = 0; i < THREAD_FILES; ++i)
    {
        snprintf(name, sizeof(name), "a/dat/data/%d", i);
        add_file(name);
        snprintf(name, sizeof(name), "a/dat/data/case%d", i);
        add_file(name);
        snprintf(name, sizeof(name), "a/bundle/SCOUNDREL/DATA/%d", i);
        add_file(name);
    }

    start("a\n");
    clear_log();

    for (int i = 0; i < THREAD_FILES; ++i)
    {
        snprintf(name, sizeof(name), "a/dat/data/%d", i);
        assert_true(DeleteFileA(path_of(name)));
    }

    g_shared = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "shared");
    assert_non_null(g_shared);
    g_go = CreateEventA(NULL, TRUE, FALSE, NULL);

    for (int i = 0; i < THREAD_COUNT; ++i)
    {
        threads[i] = CreateThread(NULL, 0, use_files, (void *)(uintptr_t)i, 0, NULL);
        assert_non_null(threads[i]);
    }

    SetEvent(g_go);
    WaitForMultipleObjects(THREAD_COUNT, threads, TRUE, INFINITE);

    for (int i = 0; i < THREAD_COUNT; ++i)
    {
        DWORD errors = 1;

        assert_true(GetExitCodeThread(threads[i], &errors));
        assert_int_equal(errors, 0);
        CloseHandle(threads[i]);
    }

    CloseHandle(g_go);
    mods_CloseFile(g_shared);
    expect_lines(3 * THREAD_FILES);
}

/* ------------------------------------------------------------------ */
/*  Start and stop                                                     */
/* ------------------------------------------------------------------ */

static void test_without_a_start_nothing_is_there(void **state)
{
    (void)state;
    mods_Stop();
    expect_no_dat("data", "x");
    expect_no_bundle("\\SCOUNDREL\\DATA\\X");
    expect_lines(0);
}

static void test_a_second_start_keeps_the_list(void **state)
{
    char other[MAX_PATH + 10];

    (void)state;
    add_file("a/dat/data/x");
    add_file("other/b/dat/data/y");
    write_bytes("other/mods.txt", "b\n", 2);
    start("a\n");
    clear_log();
    snprintf(other, sizeof(other), "%s\\other\\", g_folder);
    assert_false(mods_Start(other));
    expect_message("[mods] The mods are listed already; the list stays as it is.\n");
    expect_lines(1);
    expect_dat("x", "a/dat/data/x");
    mods_Stop();
    expect_no_dat("data", "x");
    assert_true(mods_Start(other));
    expect_dat("y", "other/b/dat/data/y");
    expect_no_dat("data", "x");
}

static void test_the_list_does_not_change(void **state)
{
    (void)state;
    add_file("a/dat/data/x");
    start("a\n");
    add_file("a/dat/data/new");
    expect_no_dat("data", "new");
}

static void test_the_current_folder_counts_only_at_the_start(void **state)
{
    char home[MAX_PATH];

    (void)state;
    add_file("mods/a/dat/data/x");
    write_bytes("mods/mods.txt", "a", 1);
    assert_true(GetCurrentDirectoryA(sizeof(home), home) < sizeof(home));
    assert_true(SetCurrentDirectoryA(g_folder));

    /* No assertion may leave the folder of the test behind as the current one. */
    bool isStarted = mods_Start("mods");

    assert_true(SetCurrentDirectoryA(home));
    assert_true(isStarted);
    expect_dat("x", "mods/a/dat/data/x");
}

static void test_an_open_file_outlives_the_stop(void **state)
{
    struct mods_file *file;
    char buffer[12];

    (void)state;
    add_file("a/dat/data/x");
    start("a\n");
    file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
    assert_non_null(file);
    mods_Stop();
    assert_true(mods_ReadFile(file, 0, 12, buffer));
    assert_memory_equal(buffer, "a/dat/data/x", 12);
    assert_string_equal(mods_GetFileMod(file), "a");
    mods_CloseFile(file);
}

static void test_no_handle_is_left(void **state)
{
    DWORD before;

    (void)state;
    add_file("a/dat/data/sub/x");
    add_file("a/dat/data/y");
    add_file("b/dat/data/y");
    start("a\nb\n");
    write_bytes("a/dat/data/y", "changed", 7);
    mods_CloseFile(mods_OpenFile(MODS_ARCHIVE_DAT, "data", "y"));
    mods_Stop();
    before = count_handles();

    for (int i = 0; i < 100; ++i)
    {
        assert_true(mods_Start(g_folder));
        write_bytes("a/dat/data/y", "changed again", i % 2 == 0 ? 13 : 7);
        mods_CloseFile(mods_OpenFile(MODS_ARCHIVE_DAT, "data", "y"));
        mods_Stop();
    }

    /* Windows may open a few of its own meanwhile. */
    assert_true(count_handles() < before + 50);
}

/* ------------------------------------------------------------------ */
/*  Memory                                                             */
/* ------------------------------------------------------------------ */

#if defined(_DEBUG) && !defined(__SANITIZE_ADDRESS__)

static int g_failing_allocation; /* number of the allocation that fails; 0: none */

static int __cdecl allocation_hook(int type, void *block, size_t size, int use, long request, const unsigned char *file,
                                   int line)
{
    (void)block;
    (void)size;
    (void)use;
    (void)request;
    (void)file;
    (void)line;

    return type == _HOOK_FREE || g_failing_allocation == 0 || --g_failing_allocation != 0;
}

static void expect_no_leak(const _CrtMemState *before)
{
    _CrtMemState after;
    _CrtMemState difference;

    _CrtMemCheckpoint(&after);
    assert_false(_CrtMemDifference(&difference, before, &after));
}

/* The debug library of the C runtime lets a test refuse memory. The last round is the one in which nothing fails. */
static void test_without_memory_there_are_no_mods(void **state)
{
    _CrtMemState before;
    bool isStarted = false;
    int rounds = 0;

    (void)state;
    add_file("a/dat/data/sub/x");
    add_file("a/bundle/SCOUNDREL/DATA/X");
    add_file("b/dat/data/sub/x");
    add_folder("c");
    write_mods_txt("a\nb\n");
    _CrtMemCheckpoint(&before);

    while (!isStarted)
    {
        ++rounds;
        assert_true(rounds < 200);
        clear_log();
        _CrtSetAllocHook(allocation_hook);
        g_failing_allocation = rounds;
        isStarted = mods_Start(g_folder);
        isStarted = isStarted && g_failing_allocation != 0;
        g_failing_allocation = 0;
        _CrtSetAllocHook(NULL);

        if (!isStarted)
        {
            assert_int_equal(count_messages("[mods] No mods: "), 1);
            expect_no_dat("data", "sub/x");
            expect_no_leak(&before);
        }
    }

    assert_true(rounds > 20);
    expect_dat("sub/x", "a/dat/data/sub/x");
    mods_Stop();
    expect_no_leak(&before);
}

static void test_without_memory_no_file_is_opened(void **state)
{
    struct mods_file *file = NULL;
    _CrtMemState before;
    DWORD handles;
    int rounds = 0;

    (void)state;
    add_file("a/dat/data/x");
    start("a\n");
    clear_log();
    _CrtMemCheckpoint(&before);
    handles = count_handles();

    while (file == NULL)
    {
        ++rounds;
        assert_true(rounds < 20);
        _CrtSetAllocHook(allocation_hook);
        g_failing_allocation = rounds;
        file = mods_OpenFile(MODS_ARCHIVE_DAT, "data", "x");
        g_failing_allocation = 0;
        _CrtSetAllocHook(NULL);

        if (file == NULL)
        {
            expect_no_leak(&before);
            assert_int_equal(count_handles(), handles);
        }
    }

    assert_int_equal(rounds, 4);
    expect_message("the file cannot be opened (error 8); skipped.\n");
    expect_lines(1);
    mods_CloseFile(file);
    expect_no_leak(&before);
}

#else

static void test_without_memory_there_are_no_mods(void **state)
{
    (void)state;
    skip();
}

static void test_without_memory_no_file_is_opened(void **state)
{
    (void)state;
    skip();
}

#endif

#define MODS_TEST(test) cmocka_unit_test_setup_teardown(test, make_folder, drop_folder)

int main(void)
{
    const struct CMUnitTest mods_tests[] = {
        MODS_TEST(test_no_folder_or_no_mods_txt_means_no_mods),
        MODS_TEST(test_a_mods_txt_that_cannot_be_read_means_no_mods),
        MODS_TEST(test_utf_16_means_no_mods),
        MODS_TEST(test_mods_txt_has_a_largest_size),
        MODS_TEST(test_mods_txt_can_be_written_in_many_ways),
        MODS_TEST(test_a_comment_starts_only_at_the_start_of_a_line),
        MODS_TEST(test_a_mods_txt_without_names_means_no_mods),
        MODS_TEST(test_a_line_that_names_no_folder_is_skipped),
        MODS_TEST(test_the_name_of_a_mod_matches_exactly),
        MODS_TEST(test_the_first_line_of_a_mod_counts),
        MODS_TEST(test_a_name_outside_ascii_is_skipped),
        MODS_TEST(test_a_link_in_a_mod_is_not_followed),
        MODS_TEST(test_a_real_link_to_a_file_is_not_followed),
        MODS_TEST(test_a_reparse_point_that_is_no_link_is_listed),
        MODS_TEST(test_the_folder_of_a_mod_can_be_a_link),
        MODS_TEST(test_a_mod_whose_link_is_broken_is_off),
        MODS_TEST(test_a_file_can_have_up_to_int_max_bytes),
        MODS_TEST(test_an_empty_file_is_listed),
        MODS_TEST(test_the_size_of_a_file_with_two_names_is_right),
        MODS_TEST(test_a_mod_that_cannot_be_listed_is_off),
        MODS_TEST(test_mods_that_cannot_be_listed_leave_no_mods),
        MODS_TEST(test_a_path_that_is_too_long_puts_the_mod_off),
        MODS_TEST(test_the_manifests_are_left_out),
        MODS_TEST(test_lower_case_in_a_bundle_is_skipped_at_once),
        MODS_TEST(test_a_file_outside_the_data_of_the_bundles_is_skipped_at_once),
        MODS_TEST(test_the_folders_of_the_archives_match_exactly),
        MODS_TEST(test_a_mod_can_have_only_the_language_table),
        MODS_TEST(test_the_first_mod_with_a_language_table_wins),
        MODS_TEST(test_the_language_table_in_the_wrong_case_is_skipped_at_once),
        MODS_TEST(test_the_language_table_in_the_wrong_place_is_not_used),
        MODS_TEST(test_the_language_table_can_be_no_link),
        MODS_TEST(test_a_language_table_that_changed_leaves_the_next_mod),
        MODS_TEST(test_names_are_taken_as_they_are),
        MODS_TEST(test_only_the_exact_path_is_found),
        MODS_TEST(test_the_archives_do_not_meet),
        MODS_TEST(test_a_file_that_differs_only_in_case_is_logged_once),
        MODS_TEST(test_all_files_of_a_long_list_are_found),
        MODS_TEST(test_the_first_mod_in_mods_txt_wins),
        MODS_TEST(test_the_wrong_case_in_a_higher_mod_leaves_the_lower_one),
        MODS_TEST(test_a_message_with_many_mods_is_cut_with_a_count),
        MODS_TEST(test_a_file_that_changed_leaves_the_next_mod),
        MODS_TEST(test_the_first_open_of_a_bundle_file_is_logged),
        MODS_TEST(test_a_file_can_have_both_messages),
        MODS_TEST(test_an_open_file_can_be_read_but_not_changed),
        MODS_TEST(test_a_read_gives_all_bytes_or_fails),
        MODS_TEST(test_a_failed_read_is_logged_once_for_each_open_file),
        MODS_TEST(test_threads_share_a_file_and_the_messages),
        MODS_TEST(test_without_a_start_nothing_is_there),
        MODS_TEST(test_a_second_start_keeps_the_list),
        MODS_TEST(test_the_list_does_not_change),
        MODS_TEST(test_the_current_folder_counts_only_at_the_start),
        MODS_TEST(test_an_open_file_outlives_the_stop),
        MODS_TEST(test_no_handle_is_left),
        MODS_TEST(test_without_memory_there_are_no_mods),
        MODS_TEST(test_without_memory_no_file_is_opened),
    };
    int result;

    InitializeCriticalSection(&g_log_lock);
    gsys_SetLogDebugEnabled_588FB0(1); /* the messages are not wanted in the output of the tests */
    gsys_SetLogSink(take_message);
    result = cmocka_run_group_tests(mods_tests, NULL, NULL);
    gsys_SetLogSink(NULL);
    DeleteCriticalSection(&g_log_lock);

    return result;
}
