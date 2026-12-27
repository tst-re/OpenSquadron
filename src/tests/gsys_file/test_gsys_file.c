/**
 * @file test_gsys_file.c
 * @brief Unit tests of the file layer of the gsys library, on files in a temporary folder.
 *
 * The file layer uses no threads of gsys, so this program may run next to others that use gsys.
 */

#include <windows.h>

#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "gsys/file.h"
#include "internal/gsys_file_internal.h"

/* "digits" holds these 10 bytes. */
#define TEST_CONTENT "0123456789"
#define TEST_CONTENT_SIZE 10

static char g_folder[MAX_PATH];
static char g_start_folder[MAX_PATH];

/* Helpers */

static void path_of(char *path, const char *name)
{
    snprintf(path, MAX_PATH, "%s\\%s", g_folder, name);
}

static bool write_file(const char *name, const char *content)
{
    char path[MAX_PATH];
    FILE *file;
    bool written;

    path_of(path, name);

    if (fopen_s(&file, path, "wb") != 0)
    {
        return false;
    }

    written = fwrite(content, 1, strlen(content), file) == strlen(content);

    return fclose(file) == 0 && written;
}

/* The size of a file as Windows gives it, -1 when there is no such file. */
static int size_on_disk(const char *name)
{
    char path[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA data;

    path_of(path, name);

    return GetFileAttributesExA(path, GetFileExInfoStandard, &data) ? (int)data.nFileSizeLow : -1;
}

static void delete_files(void)
{
    char path[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;

    path_of(path, "*");
    search = FindFirstFileA(path, &found);

    if (search == INVALID_HANDLE_VALUE)
    {
        return;
    }

    do
    {
        path_of(path, found.cFileName);
        DeleteFileA(path);
    } while (FindNextFileA(search, &found));

    FindClose(search);
}

/* The engine takes the name as a pointer to char, so it gets a copy. */
static struct gsys_data_header *open_file(const char *name, const char *mode)
{
    char copy[600];

    snprintf(copy, sizeof(copy), "%s", name);

    return gsys_OpenFile_589280(copy, mode);
}

static void restart_with_base(const char *base)
{
    gsys_ShutdownFileSystem_589220();
    assert_int_equal(gsys_InitializeFileSystem_5891A0(base), 1);
}

#define assert_status(expected) assert_int_equal(gsys_GetReadDataHeaderStatus_6E03E8(), expected)

/* Setup */

static int group_setup(void **state)
{
    char temp[MAX_PATH];

    (void)state;

    if (GetTempPathA(sizeof(temp), temp) == 0 || GetCurrentDirectoryA(sizeof(g_start_folder), g_start_folder) == 0)
    {
        return -1;
    }

    snprintf(g_folder, sizeof(g_folder), "%stest_gsys_file_%lu", temp, GetCurrentProcessId());

    return CreateDirectoryA(g_folder, NULL) || GetLastError() == ERROR_ALREADY_EXISTS ? 0 : -1;
}

static int group_teardown(void **state)
{
    (void)state;
    delete_files();

    return RemoveDirectoryA(g_folder) ? 0 : -1;
}

static int start_file_system(void **state)
{
    (void)state;

    return write_file("digits", TEST_CONTENT) && SetCurrentDirectoryA(g_folder) &&
                   gsys_InitializeFileSystem_5891A0(g_folder) == 1
               ? 0
               : -1;
}

static int stop_file_system(void **state)
{
    (void)state;

    if (gsys_GetFileSystemInitialized_589A30())
    {
        gsys_ShutdownFileSystem_589220();
    }

    delete_files();

    return SetCurrentDirectoryA(g_start_folder) ? 0 : -1;
}

/* Start and base path */

static void test_gsys_file_start_and_shutdown_set_the_flag(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetFileSystemInitialized_589A30(), 1);
    assert_int_equal(gsys_ShutdownFileSystem_589220(), 1);
    assert_int_equal(gsys_GetFileSystemInitialized_589A30(), 0);
}

static void test_gsys_file_shutdown_closes_open_files(void **state)
{
    char path[MAX_PATH];

    (void)state;
    path_of(path, "digits");
    assert_non_null(open_file("digits", "rb"));
    assert_false(DeleteFileA(path));
    gsys_ShutdownFileSystem_589220();
    assert_true(DeleteFileA(path));
}

static void test_gsys_file_base_path_may_end_with_a_backslash(void **state)
{
    char base[MAX_PATH];

    (void)state;
    path_of(base, "");
    restart_with_base(base);
    assert_non_null(open_file("digits", "rb"));
}

static void test_gsys_file_base_path_may_be_the_root_of_a_drive(void **state)
{
    char drive[4] = {g_folder[0], ':', '\\', '\0'};
    char name[MAX_PATH];

    (void)state;
    snprintf(name, sizeof(name), "%s\\digits", g_folder + 3);
    restart_with_base(drive);
    assert_non_null(open_file(name, "rb"));

    /* A single backslash is the root of the current drive. */
    restart_with_base("\\");
    assert_non_null(open_file(name, "rb"));
}

static void test_gsys_file_empty_base_path_is_the_current_folder(void **state)
{
    (void)state;
    restart_with_base("");
    assert_non_null(open_file("digits", "rb"));
}

static void test_gsys_file_too_long_base_path_does_not_start(void **state)
{
    char base[GSYS_FILE_PATH_CAPACITY + 2];

    (void)state;
    gsys_ShutdownFileSystem_589220();
    memset(base, 'a', sizeof(base));
    base[GSYS_FILE_PATH_CAPACITY] = '\0';
    assert_int_equal(gsys_InitializeFileSystem_5891A0(base), 0);
    assert_int_equal(gsys_GetFileSystemInitialized_589A30(), 0);

    /* The backslash at the end is dropped, so it does not count. */
    base[GSYS_FILE_PATH_CAPACITY - 1] = '\\';
    assert_int_equal(gsys_InitializeFileSystem_5891A0(base), 1);
}

/* Opening */

static void test_gsys_file_read_mode_opens_a_file(void **state)
{
    char buffer[TEST_CONTENT_SIZE];
    struct gsys_data_header *file = open_file("digits", "rb");

    (void)state;
    assert_non_null(file);
    assert_status(GSYS_FILE_STATUS_OK);
    assert_int_equal(gsys_GetFileSize_589980(file), TEST_CONTENT_SIZE);
    assert_status(GSYS_FILE_STATUS_OK);
    assert_int_equal(gsys_ReadFile_589840(buffer, 1, TEST_CONTENT_SIZE, file), TEST_CONTENT_SIZE);
    assert_status(GSYS_FILE_STATUS_OK);
    assert_memory_equal(buffer, TEST_CONTENT, TEST_CONTENT_SIZE);
    assert_int_equal(gsys_CloseFile_589680(file), 1);
    assert_status(GSYS_FILE_STATUS_OK);
}

static void test_gsys_file_read_mode_does_not_create_a_file(void **state)
{
    (void)state;
    assert_null(open_file("missing", "rb"));
    assert_status(GSYS_FILE_STATUS_PATH_NOT_FOUND);
    assert_int_equal(size_on_disk("missing"), -1);
    assert_null(open_file("no_folder\\digits", "rb"));
    assert_status(GSYS_FILE_STATUS_PATH_NOT_FOUND);
}

static void test_gsys_file_write_mode_creates_or_empties_a_file(void **state)
{
    (void)state;
    assert_non_null(open_file("new", "wb"));
    assert_int_equal(size_on_disk("new"), 0);
    assert_non_null(open_file("digits", "wb"));
    assert_int_equal(size_on_disk("digits"), 0);
}

/* Unlike with fopen: "r+" creates a missing file, and "w+" keeps what is in the file. */
static void test_gsys_file_read_and_write_mode_creates_but_does_not_empty(void **state)
{
    static const char *const modes[] = {"r+b", "w+b", "+b", "rwb"};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        struct gsys_data_header *file = open_file("digits", modes[i]);

        assert_non_null(file);
        assert_int_equal(gsys_GetFileSize_589980(file), TEST_CONTENT_SIZE);
        gsys_CloseFile_589680(file);

        file = open_file("new", modes[i]);
        assert_non_null(file);
        assert_int_equal(size_on_disk("new"), 0);
        gsys_CloseFile_589680(file);
        delete_files();
        assert_true(write_file("digits", TEST_CONTENT));
    }
}

static void test_gsys_file_bad_mode_is_refused_and_takes_no_slot(void **state)
{
    static const char *const modes[] = {"", "r", "w", "r+", "rv", "rbx", "rb ", "RB", "ab"};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        assert_null(open_file("digits", modes[i]));
        assert_status(GSYS_FILE_STATUS_BAD_MODE);
    }

    assert_int_equal(size_on_disk("digits"), TEST_CONTENT_SIZE);
    assert_non_null(open_file("digits", "rbv"));
}

static void test_gsys_file_same_name_opens_only_once(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");

    (void)state;
    assert_non_null(file);
    assert_null(open_file("digits", "rb"));
    assert_status(GSYS_FILE_STATUS_ALREADY_OPEN);
    assert_null(open_file("DIGITS", "rb"));
    assert_status(GSYS_FILE_STATUS_ALREADY_OPEN);

    gsys_CloseFile_589680(file);
    assert_non_null(open_file("digits", "rb"));
    assert_status(GSYS_FILE_STATUS_OK);
}

static void test_gsys_file_eight_files_open_at_a_time(void **state)
{
    struct gsys_data_header *files[GSYS_FILE_DESCRIPTOR_COUNT];
    char name[16];
    int i;

    (void)state;

    for (i = 0; i < GSYS_FILE_DESCRIPTOR_COUNT; ++i)
    {
        snprintf(name, sizeof(name), "file%d", i);
        files[i] = open_file(name, "wb");
        assert_non_null(files[i]);
    }

    assert_null(open_file("digits", "rb"));
    assert_status(GSYS_FILE_STATUS_NO_SLOT);
    gsys_CloseFile_589680(files[3]);
    assert_ptr_equal(open_file("digits", "rb"), files[3]);
}

static void test_gsys_file_other_errors_of_windows_are_unknown(void **state)
{
    char path[MAX_PATH];
    HANDLE other;

    (void)state;
    path_of(path, "digits");
    other = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    assert_ptr_not_equal(other, INVALID_HANDLE_VALUE);
    assert_null(open_file("digits", "rb"));
    assert_status(GSYS_FILE_STATUS_UNKNOWN);
    CloseHandle(other);
    assert_non_null(open_file("digits", "rb"));
}

static void test_gsys_file_mode_without_read_or_write_is_refused(void **state)
{
    (void)state;
    assert_null(open_file("new", "b"));
    assert_status(GSYS_FILE_STATUS_BAD_MODE);
    assert_null(open_file("new", "vb"));
    assert_status(GSYS_FILE_STATUS_BAD_MODE);
    assert_int_equal(size_on_disk("new"), -1);
    assert_null(open_file("digits", "b"));
    assert_status(GSYS_FILE_STATUS_BAD_MODE);
}

/* Another name of the given length for the same file: ".\.\...<name>", with a second backslash when it is needed. */
static void make_long_name(char *long_name, size_t length, const char *name)
{
    size_t start = length - strlen(name);
    size_t i;

    for (i = 0; i < start; ++i)
    {
        long_name[i] = i % 2 == 0 && i + 1 < start ? '.' : '\\';
    }

    memcpy(long_name + start, name, strlen(name) + 1);
}

static void test_gsys_file_longest_path_opens_and_a_longer_one_is_refused(void **state)
{
    char name[2 * MAX_PATH];
    size_t longest = MAX_PATH - 1 - strlen(g_folder) - 1;
    struct gsys_data_header *file;

    (void)state;
    make_long_name(name, longest, "digits");
    file = open_file(name, "rb");
    assert_non_null(file);
    gsys_CloseFile_589680(file);

    make_long_name(name, longest + 1, "digits");
    assert_null(open_file(name, "rb"));
    assert_status(GSYS_FILE_STATUS_PATH_NOT_FOUND);
    make_long_name(name, 500, "digits");
    assert_null(open_file(name, "rb"));
    assert_status(GSYS_FILE_STATUS_PATH_NOT_FOUND);

    /* No slot is taken. */
    assert_ptr_equal(open_file("digits", "rb"), file);
}

/* With the root of a drive as base path, a path that fits can have a name that does not fit its slot. */
static void test_gsys_file_name_longer_than_its_slot_is_refused(void **state)
{
    char drive[4] = {g_folder[0], ':', '\\', '\0'};
    char name[MAX_PATH];
    char long_name[MAX_PATH];

    (void)state;
    snprintf(name, sizeof(name), "%s\\digits", g_folder + 3);
    restart_with_base(drive);
    make_long_name(long_name, GSYS_FILE_NAME_CAPACITY, name);
    assert_null(open_file(long_name, "rb"));
    assert_status(GSYS_FILE_STATUS_PATH_NOT_FOUND);
    make_long_name(long_name, GSYS_FILE_NAME_CAPACITY - 1, name);
    assert_non_null(open_file(long_name, "rb"));
}

/* Seeking and reading */

static void test_gsys_file_seek_from_the_three_origins(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char byte = 0;

    (void)state;
    assert_int_equal(gsys_SeekFile_589740(file, 4, GSYS_SEEK_BEGIN), 1);
    assert_status(GSYS_FILE_STATUS_OK);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 1);
    assert_int_equal(byte, '4');

    assert_int_equal(gsys_SeekFile_589740(file, 2, GSYS_SEEK_CURRENT), 1);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 1);
    assert_int_equal(byte, '7');

    assert_int_equal(gsys_SeekFile_589740(file, -3, GSYS_SEEK_CURRENT), 1);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 1);
    assert_int_equal(byte, '5');

    assert_int_equal(gsys_SeekFile_589740(file, -1, GSYS_SEEK_END), 1);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 1);
    assert_int_equal(byte, '9');
}

static void test_gsys_file_failed_seek_keeps_the_position(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char byte = 0;

    (void)state;
    assert_int_equal(gsys_SeekFile_589740(file, 4, GSYS_SEEK_BEGIN), 1);
    assert_int_equal(gsys_SeekFile_589740(file, -1, GSYS_SEEK_BEGIN), 0);
    assert_status(GSYS_FILE_STATUS_SEEK_FAILED);
    assert_int_equal(gsys_SeekFile_589740(file, 0, 3), 0);
    assert_status(GSYS_FILE_STATUS_INVALID_HANDLE);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 1);
    assert_int_equal(byte, '4');
}

static void test_gsys_file_read_past_the_end_gives_whole_elements(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char buffer[13];

    (void)state;
    memset(buffer, '-', sizeof(buffer));
    assert_int_equal(gsys_ReadFile_589840(buffer, 4, 3, file), 2);
    assert_status(GSYS_FILE_STATUS_PARTIAL_OR_EOF);
    assert_memory_equal(buffer, TEST_CONTENT "---", sizeof(buffer));

    assert_int_equal(gsys_ReadFile_589840(buffer, 1, 1, file), 0);
    assert_status(GSYS_FILE_STATUS_PARTIAL_OR_EOF);

    /* A position behind the end is allowed; only the read there fails. */
    assert_int_equal(gsys_SeekFile_589740(file, 100, GSYS_SEEK_BEGIN), 1);
    assert_int_equal(gsys_ReadFile_589840(buffer, 1, 1, file), 0);
    assert_status(GSYS_FILE_STATUS_PARTIAL_OR_EOF);
}

static void test_gsys_file_read_of_no_elements_succeeds(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char byte = '-';

    (void)state;
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 0, file), 0);
    assert_status(GSYS_FILE_STATUS_OK);
    assert_int_equal(byte, '-');
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 1);
    assert_int_equal(byte, '0');
}

static void test_gsys_file_read_of_elements_without_size_gives_0(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char byte = '-';

    (void)state;
    assert_int_equal(gsys_ReadFile_589840(&byte, 0, 5, file), 0);
    assert_status(GSYS_FILE_STATUS_OK);
    assert_int_equal(byte, '-');
}

static void test_gsys_file_read_of_an_invalid_length_is_refused(void **state)
{
    static const int lengths[][2] = {{1, -1}, {-1, 1}, {-1, -1}, {0, -1}, {65536, 65536}, {65536, 32768}, {INT_MIN, 2}};
    struct gsys_data_header *file = open_file("digits", "rb");
    char buffer[TEST_CONTENT_SIZE];
    size_t i;

    (void)state;
    memset(buffer, '-', sizeof(buffer));

    for (i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i)
    {
        assert_int_equal(gsys_ReadFile_589840(buffer, lengths[i][0], lengths[i][1], file), 0);
        assert_status(GSYS_FILE_STATUS_READ_ERROR);
    }

    assert_memory_equal(buffer, "----------", sizeof(buffer));
    assert_int_equal(gsys_ReadFile_589840(buffer, 1, 1, file), 1);
    assert_int_equal(buffer[0], '0');
}

/* A file open only for writing cannot be read. */
static void test_gsys_file_failed_read_is_a_read_error(void **state)
{
    struct gsys_data_header *file = open_file("new", "wb");
    char byte = '-';

    (void)state;
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 0);
    assert_status(GSYS_FILE_STATUS_READ_ERROR);
}

/* Closing the file behind the back of the engine makes Windows refuse the call. */
static void test_gsys_file_failed_size_is_a_read_error(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");

    (void)state;
    assert_true(CloseHandle(file->file_handle));
    assert_int_equal(gsys_GetFileSize_589980(file), 0);
    assert_status(GSYS_FILE_STATUS_READ_ERROR);
    file->is_open = 0;
}

static void test_gsys_file_open_files_have_their_own_positions(void **state)
{
    struct gsys_data_header *first;
    struct gsys_data_header *second;
    char byte = 0;

    (void)state;
    assert_true(write_file("letters", "abcdef"));
    first = open_file("digits", "rb");
    second = open_file("letters", "rb");
    assert_int_equal(gsys_SeekFile_589740(first, 5, GSYS_SEEK_BEGIN), 1);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, second), 1);
    assert_int_equal(byte, 'a');
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, first), 1);
    assert_int_equal(byte, '5');
    assert_int_equal(gsys_GetFileSize_589980(second), 6);
}

/* gsys_ReadFileAt */

static void test_gsys_file_read_at_a_position(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char buffer[TEST_CONTENT_SIZE + 1] = {0};

    (void)state;
    assert_int_equal(gsys_ReadFileAt(file, 6, buffer, 3), GSYS_FILE_STATUS_OK);
    assert_string_equal(buffer, "678");
    assert_int_equal(gsys_ReadFileAt(file, 0, buffer, 3), GSYS_FILE_STATUS_OK);
    assert_string_equal(buffer, "012");
    assert_int_equal(gsys_ReadFileAt(file, TEST_CONTENT_SIZE, buffer, 0), GSYS_FILE_STATUS_OK);
}

static void test_gsys_file_read_at_a_bad_position_fails(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    char buffer[4];

    (void)state;
    assert_int_equal(gsys_ReadFileAt(file, -1, buffer, 1), GSYS_FILE_STATUS_SEEK_FAILED);
    assert_int_equal(gsys_ReadFileAt(file, 8, buffer, 3), GSYS_FILE_STATUS_READ_ERROR);
    assert_int_equal(gsys_ReadFileAt(file, 0, buffer, -1), GSYS_FILE_STATUS_READ_ERROR);
    assert_int_equal(gsys_CloseFile_589680(file), 1);
    assert_int_equal(gsys_ReadFileAt(file, 0, buffer, 1), GSYS_FILE_STATUS_SEEK_FAILED);
}

#define TEST_READS 20000

static DWORD WINAPI read_first_digit(LPVOID parameter)
{
    for (int i = 0; i < TEST_READS; ++i)
    {
        char byte = 0;

        if (gsys_ReadFileAt(parameter, 1, &byte, 1) != GSYS_FILE_STATUS_OK || byte != '1')
        {
            return 1;
        }
    }

    return 0;
}

/* Two threads read from different positions of one file. */
static void test_gsys_file_reads_at_a_time_do_not_mix(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    HANDLE thread = CreateThread(NULL, 0, read_first_digit, file, 0, NULL);
    DWORD failed = 1;
    int wrong = 0;

    (void)state;
    assert_non_null(thread);

    for (int i = 0; i < TEST_READS; ++i)
    {
        char byte = 0;

        wrong += gsys_ReadFileAt(file, 8, &byte, 1) != GSYS_FILE_STATUS_OK || byte != '8';
    }

    WaitForSingleObject(thread, INFINITE);
    assert_true(GetExitCodeThread(thread, &failed));
    CloseHandle(thread);
    assert_int_equal(failed, 0);
    assert_int_equal(wrong, 0);
}

/* Handles */

static void assert_every_call_fails(struct gsys_data_header *file, int status)
{
    char byte = '-';

    assert_int_equal(gsys_SeekFile_589740(file, 0, GSYS_SEEK_BEGIN), 0);
    assert_status(status);
    assert_int_equal(gsys_ReadFile_589840(&byte, 1, 1, file), 0);
    assert_status(status);
    assert_int_equal(byte, '-');
    assert_int_equal(gsys_GetFileSize_589980(file), 0);
    assert_status(status);
    assert_int_equal(gsys_CloseFile_589680(file), 0);
    assert_status(status);
}

static void test_gsys_file_closed_handle_is_refused(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");

    (void)state;
    assert_int_equal(gsys_CloseFile_589680(file), 1);
    assert_every_call_fails(file, GSYS_FILE_STATUS_NOT_OPEN);
}

static void test_gsys_file_foreign_handle_is_refused(void **state)
{
    struct gsys_data_header *file = open_file("digits", "rb");
    struct gsys_data_header copy = *file;

    (void)state;
    assert_every_call_fails(&copy, GSYS_FILE_STATUS_INVALID_HANDLE);
    assert_every_call_fails(NULL, GSYS_FILE_STATUS_INVALID_HANDLE);
    assert_every_call_fails((struct gsys_data_header *)((char *)file + 1), GSYS_FILE_STATUS_INVALID_HANDLE);

    /* The next call that succeeds clears the status. */
    assert_int_equal(gsys_GetFileSize_589980(file), TEST_CONTENT_SIZE);
    assert_status(GSYS_FILE_STATUS_OK);
}

#define file_test(function) cmocka_unit_test_setup_teardown(function, start_file_system, stop_file_system)

int main(void)
{
    const struct CMUnitTest gsys_file_tests[] = {
        file_test(test_gsys_file_start_and_shutdown_set_the_flag),
        file_test(test_gsys_file_shutdown_closes_open_files),
        file_test(test_gsys_file_base_path_may_end_with_a_backslash),
        file_test(test_gsys_file_base_path_may_be_the_root_of_a_drive),
        file_test(test_gsys_file_empty_base_path_is_the_current_folder),
        file_test(test_gsys_file_too_long_base_path_does_not_start),
        file_test(test_gsys_file_read_mode_opens_a_file),
        file_test(test_gsys_file_read_mode_does_not_create_a_file),
        file_test(test_gsys_file_write_mode_creates_or_empties_a_file),
        file_test(test_gsys_file_read_and_write_mode_creates_but_does_not_empty),
        file_test(test_gsys_file_bad_mode_is_refused_and_takes_no_slot),
        file_test(test_gsys_file_same_name_opens_only_once),
        file_test(test_gsys_file_eight_files_open_at_a_time),
        file_test(test_gsys_file_other_errors_of_windows_are_unknown),
        file_test(test_gsys_file_mode_without_read_or_write_is_refused),
        file_test(test_gsys_file_longest_path_opens_and_a_longer_one_is_refused),
        file_test(test_gsys_file_name_longer_than_its_slot_is_refused),
        file_test(test_gsys_file_seek_from_the_three_origins),
        file_test(test_gsys_file_failed_seek_keeps_the_position),
        file_test(test_gsys_file_read_past_the_end_gives_whole_elements),
        file_test(test_gsys_file_read_of_no_elements_succeeds),
        file_test(test_gsys_file_read_of_elements_without_size_gives_0),
        file_test(test_gsys_file_read_of_an_invalid_length_is_refused),
        file_test(test_gsys_file_failed_read_is_a_read_error),
        file_test(test_gsys_file_failed_size_is_a_read_error),
        file_test(test_gsys_file_open_files_have_their_own_positions),
        file_test(test_gsys_file_read_at_a_position),
        file_test(test_gsys_file_read_at_a_bad_position_fails),
        file_test(test_gsys_file_reads_at_a_time_do_not_mix),
        file_test(test_gsys_file_closed_handle_is_refused),
        file_test(test_gsys_file_foreign_handle_is_refused),
    };

    return cmocka_run_group_tests(gsys_file_tests, group_setup, group_teardown);
}
