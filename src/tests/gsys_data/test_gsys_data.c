/**
 * @file test_gsys_data.c
 * @brief Data-level test of the gsys library: reads every file of the player's DATA.DAT through the engine.
 *
 * Every file is read twice, from the archive and through the cache, and compared with an independent read
 * (dat_reader.h). A second test unpacks the archive into a mod and reads every file from there. The OsqGameExe
 * environment variable names the game executable; without it these two tests are skipped. The other tests check the
 * reader and the start of the engine on synthetic archives.
 *
 * The variable OsqGsysReference names a file with the checksums of an earlier run to compare with. When OsqGsysSave is
 * set too, the test writes that file. docs/testing/gsys.md describes the comparison and the file.
 */

/* fopen and getenv are used as in standard C; MSVC would otherwise ask for its _s variants. */
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_mods.h"
#include "dat_reader.h"
#include "gsys/log.h"
#include "gsys_test_session.h"
#include "mods_test_folder.h"

#define TEST_REFERENCE_TITLE "gsys checksums 1"

/* Bytes behind the buffer of a read, which must stay as they are. */
#define TEST_GUARD_SIZE 16
#define TEST_FILL 0xEE

/* The cache needs a little more than the file: a header, the rounding of the size and the block at its end. */
#define TEST_CACHE_OVERHEAD 64

#define TEST_MAX_MESSAGES 20

/* Room for one line of the reference: the path, the name of the package and the numbers. */
#define TEST_LINE_CAPACITY (TEST_DAT_PATH_CAPACITY + 64)

/* The mod that holds the whole archive. */
#define TEST_MOD "whole archive"

static struct test_gsys_archive g_archive;
static struct test_dat_archive g_dat;
static int g_packages[TEST_DAT_MAX_PACKAGES];
static int g_differences;
static char *g_checksums; /* The text of a reference file, made from what the engine read. */
static char *g_reference;
static char g_folder[MAX_PATH]; /* A copy of the synthetic archive, which the session does not own. */

/* The reads of the archive as a mod. The log tells where each file came from. */
static bool g_is_mod;
static char g_expected_message[TEST_LINE_CAPACITY + 64];
static volatile LONG g_expected_count; /* Messages equal to g_expected_message. */
static volatile LONG g_mods_count;     /* Messages of the mods library. */

static int teardown(void **state)
{
    (void)state;

    if (g_is_mod)
    {
        app_StopMods();
        g_is_mod = false;
    }

    gsys_SetLogSink(NULL);
    test_gsys_StopSession();
    test_dat_Close(&g_dat);
    free(g_checksums);
    free(g_reference);
    g_checksums = NULL;
    g_reference = NULL;

    if (!test_mods_DeleteFolder())
    {
        print_error("The folder of the mod was not deleted.\n");
        return -1;
    }

    return 0;
}

static void report(const char *path, const char *difference)
{
    if (g_differences < TEST_MAX_MESSAGES)
    {
        print_error("%s: %s\n", path, difference);
    }
    else if (g_differences == TEST_MAX_MESSAGES)
    {
        print_error("More differences are not shown.\n");
    }

    ++g_differences;
}

/* Synthetic archives */

/* Package "first": a, dir/b, dir/deep/c, d, 16_characters_xx. Package "second": e. */
static void build_archive(void)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *outer;
    struct gsys_resource_entry *inner;
    struct gsys_resource_entry *entry;

    test_gsys_InitArchive(&g_archive);

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "a", "0123456789", 10);
    outer = test_gsys_OpenDirectory(&package, "dir");
    test_gsys_AddFile(&package, "b", "bcd", 3);
    inner = test_gsys_OpenDirectory(&package, "deep");
    test_gsys_AddFile(&package, "c", "cdefg", 5);
    test_gsys_CloseDirectory(&package, inner);
    test_gsys_CloseDirectory(&package, outer);
    entry = test_gsys_AddFile(&package, "d", "defghijk", 8);
    entry->flags = GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE;
    entry->uncompressed_size = 6;
    test_gsys_AddFile(&package, "16_characters_xx", "xx", 2);
    test_gsys_AddPackage(&g_archive, "first", &package);

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "e", "efgh", 4);
    test_gsys_AddPackage(&g_archive, "second", &package);
}

/* The entry of the first package with this index, in the bytes of data.dat. */
static struct gsys_resource_entry *archive_entry(int index)
{
    uint8_t *package = g_archive.data + g_archive.dictionary[0].data_offset;
    int data_start;

    memcpy(&data_start, package, sizeof(data_start));

    return (struct gsys_resource_entry *)(package + data_start) + index;
}

static bool parse_archive(size_t dictionary_size, size_t data_size)
{
    test_dat_Close(&g_dat);

    return test_dat_Parse(&g_dat, g_archive.dictionary, dictionary_size, g_archive.data, data_size);
}

static bool parse_whole_archive(void)
{
    return parse_archive((size_t)g_archive.package_count * GSYS_RESOURCE_ENTRY_SIZE, (size_t)g_archive.data_size);
}

static void assert_file(int index, int package, const char *path, const char *data)
{
    const struct test_dat_file *file = &g_dat.files[index];

    assert_int_equal(file->package, package);
    assert_string_equal(file->path, path);
    assert_int_equal(file->size, strlen(data));
    assert_memory_equal(file->data, data, strlen(data));
}

static void test_gsys_data_reader_lists_every_file(void **state)
{
    (void)state;
    build_archive();
    assert_true(parse_whole_archive());

    assert_int_equal(g_dat.package_count, 2);
    assert_string_equal(g_dat.packages[0], "first");
    assert_string_equal(g_dat.packages[1], "second");
    assert_int_equal(g_dat.file_count, 6);
    assert_file(0, 0, "a", "0123456789");
    assert_file(1, 0, "dir/b", "bcd");
    assert_file(2, 0, "dir/deep/c", "cdefg");
    assert_file(3, 0, "d", "defghi");
    assert_file(4, 0, "16_characters_xx", "xx");
    assert_file(5, 1, "e", "efgh");
}

/* Expects the error for the changed archive, and builds a new one for the next change. */
static void assert_damaged(const char *error)
{
    assert_false(parse_whole_archive());
    assert_string_equal(g_dat.error, error);
    build_archive();
}

static void test_gsys_data_reader_refuses_damaged_entries(void **state)
{
    (void)state;
    build_archive();

    archive_entry(0)->data_offset = TEST_MAX_ARCHIVE;
    assert_damaged("a file lies outside the archive");

    archive_entry(0)->data_offset = -1;
    assert_damaged("a file lies outside the archive");

    archive_entry(0)->data_size = -1;
    assert_damaged("a file lies outside the archive");

    archive_entry(0)->uncompressed_size = 20;
    assert_damaged("a file is packed");

    archive_entry(1)->subtree_bytes = 0;
    assert_damaged("a directory has a wrong size");

    archive_entry(1)->subtree_bytes = GSYS_RESOURCE_ENTRY_SIZE + 1;
    assert_damaged("a directory has a wrong size");

    archive_entry(1)->subtree_bytes = 100 * GSYS_RESOURCE_ENTRY_SIZE;
    assert_damaged("a directory has a wrong size");

    archive_entry(3)->subtree_bytes = 3 * GSYS_RESOURCE_ENTRY_SIZE;
    assert_damaged("a directory has a wrong size");

    archive_entry(5)->name[0] = 'a';
    assert_damaged("a path appears twice");

    archive_entry(5)->name[0] = '\0';
    assert_damaged("a name is empty or has a slash");

    archive_entry(6)->name[2] = '/';
    assert_damaged("a name is empty or has a slash");
}

static void test_gsys_data_reader_refuses_damaged_packages(void **state)
{
    int directory_size = 7 * GSYS_RESOURCE_ENTRY_SIZE + 1;

    (void)state;
    build_archive();

    g_archive.data_size -= GSYS_RESOURCE_ENTRY_SIZE;
    assert_damaged("the directory of a package has a wrong size or place");

    memcpy(g_archive.data + g_archive.dictionary[0].data_offset + 4, &directory_size, sizeof(directory_size));
    assert_damaged("the directory of a package has a wrong size or place");

    g_archive.dictionary[1].data_offset = g_archive.data_size - 4;
    assert_damaged("a package lies outside the archive");

    g_archive.dictionary[1].name[0] = '\0';
    assert_damaged("a package has no name");

    g_archive.package_count = 5;
    assert_damaged("there are more packages than the engine can hold");

    assert_false(parse_archive(2 * GSYS_RESOURCE_ENTRY_SIZE - 1, (size_t)g_archive.data_size));
    assert_string_equal(g_dat.error, "data.hdr has a wrong size");
    assert_false(parse_archive(0, (size_t)g_archive.data_size));
    assert_string_equal(g_dat.error, "data.hdr or data.dat is empty");
    assert_false(parse_archive(2 * GSYS_RESOURCE_ENTRY_SIZE, 0));
    assert_string_equal(g_dat.error, "data.hdr or data.dat is empty");

    test_dat_Close(&g_dat);
    assert_false(test_dat_Open(&g_dat, "no_such_folder"));
    assert_string_equal(g_dat.error, "data.hdr or data.dat cannot be read");
}

static void test_gsys_data_reader_refuses_a_long_path(void **state)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *directories[TEST_MAX_ENTRIES];
    int i;

    (void)state;
    test_gsys_InitPackage(&package);

    for (i = 0; i < TEST_MAX_ENTRIES; ++i)
    {
        directories[i] = test_gsys_OpenDirectory(&package, "16_characters_xx");
    }

    for (i = 0; i < TEST_MAX_ENTRIES; ++i)
    {
        test_gsys_CloseDirectory(&package, directories[i]);
    }

    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "deep", &package);
    assert_false(parse_whole_archive());
    assert_string_equal(g_dat.error, "a path is too long");
}

/* Comparison of the engine with the independent read */

static uint32_t add_to_checksum(uint32_t checksum, const uint8_t *data, size_t size)
{
    size_t i;

    for (i = 0; i < size; ++i)
    {
        checksum = (checksum ^ data[i]) * 0x01000193;
    }

    return checksum;
}

/* FNV-1a */
static uint32_t get_checksum(const uint8_t *data, size_t size)
{
    return add_to_checksum(0x811C9DC5, data, size);
}

static void take_message(const char *text)
{
    if (strcmp(text, g_expected_message) == 0)
    {
        InterlockedIncrement(&g_expected_count);
    }

    if (strncmp(text, "[mods]", 6) == 0)
    {
        InterlockedIncrement(&g_mods_count);
    }
}

/* Expects a message from now on. */
static void expect_message(const char *text)
{
    snprintf(g_expected_message, sizeof(g_expected_message), "%s", text);
    g_expected_count = 0;
}

/* Reads a file through the engine and compares it. The buffer is filled first, so an earlier read does not count. */
static void compare_read(const struct test_dat_file *file, int package, int16_t load_flags, uint8_t *buffer)
{
    const char *way = load_flags != 0 ? "through the cache" : "from the file";
    char difference[64];
    char message[sizeof(g_expected_message)];
    int i;

    /* The engine names the package that has the file, also after a lookup in all of them. */
    snprintf(message, sizeof(message),
             "gsys_LoadResource(): \"%s\" (%d) comes from source \"mods\", \"" TEST_MOD "\".\n", file->path,
             g_packages[file->package]);
    expect_message(message);
    memset(buffer, TEST_FILL, (size_t)file->size + TEST_GUARD_SIZE);

    if (!test_gsys_ReadFile(package, file->path, load_flags, buffer, file->size))
    {
        snprintf(difference, sizeof(difference), "cannot be read %s", way);
        report(file->path, difference);
        return;
    }

    if (memcmp(buffer, file->data, (size_t)file->size) != 0)
    {
        snprintf(difference, sizeof(difference), "wrong data %s", way);
        report(file->path, difference);
    }

    if (g_expected_count != (g_is_mod ? 1 : 0))
    {
        report(file->path, g_is_mod ? "does not come from the mod" : "comes from a mod");
    }

    for (i = 0; i < TEST_GUARD_SIZE; ++i)
    {
        if (buffer[file->size + i] != TEST_FILL)
        {
            report(file->path, "the read wrote behind the buffer");
            break;
        }
    }
}

static void compare_file(const struct test_dat_file *file, uint8_t *buffer)
{
    int package = g_packages[file->package];

    if (gsys_GetResourceLength_587480(package, file->path) != file->size ||
        gsys_GetResourceLength_5873F0(package, file->path) != file->size)
    {
        report(file->path, "wrong length");
        return;
    }

    if (file->size <= TEST_GAME_CACHE_SIZE - TEST_CACHE_OVERHEAD)
    {
        compare_read(file, -1, GSYS_LOAD_PRELOAD_INTO_CACHE, buffer);
    }

    /* The last read stays in the buffer for the checksum. */
    compare_read(file, package, 0, buffer);
}

/* Writes every file of the archive into the folder of a mod. */
static void unpack_archive(void)
{
    char name[TEST_LINE_CAPACITY + 64];
    int i;

    assert_true(test_mods_CreateFolder());

    for (i = 0; i < g_dat.file_count; ++i)
    {
        const struct test_dat_file *file = &g_dat.files[i];

        snprintf(name, sizeof(name), TEST_MOD "/dat/%s/%s", g_dat.packages[file->package], file->path);

        if (!test_mods_WriteFile(name, file->data, (size_t)file->size))
        {
            fail_msg("%s cannot be written.", name);
        }
    }

    assert_true(test_mods_WriteFile("mods.txt", TEST_MOD, strlen(TEST_MOD)));
}

/* The library lists every file and has nothing to say about any of them. */
static void start_mod(void)
{
    char message[sizeof(g_expected_message)];

    snprintf(message, sizeof(message), "[mods] Mod 1 of 1: \"" TEST_MOD "\", %d files (%d in dat, 0 in bundle).\n",
             g_dat.file_count, g_dat.file_count);
    expect_message(message);
    g_is_mod = app_StartMods(test_mods_Folder());
    assert_true(g_is_mod);
    assert_int_equal(g_expected_count, 1);
    assert_int_equal(g_mods_count, 1);
}

static void open_game(const char *folder, bool as_mod)
{
    int i;

    if (!test_dat_Open(&g_dat, folder))
    {
        fail_msg("%s: %s", folder, g_dat.error);
    }

    /* Before the session, which has a limit of time. */
    if (as_mod)
    {
        unpack_archive();
    }

    g_mods_count = 0;
    gsys_SetLogSink(take_message);
    assert_true(test_gsys_StartGameSession(folder));
    assert_true(test_gsys_StartManager());

    if (as_mod)
    {
        start_mod();
    }

    for (i = 0; i < g_dat.package_count; ++i)
    {
        g_packages[i] = gsys_RegisterResource_586B90(g_dat.packages[i]);
        assert_true(g_packages[i] >= 0);
    }
}

/* Reads every file, and writes the text of a reference file. */
static void compare_archive(void)
{
    uint32_t archive_checksum =
        add_to_checksum(get_checksum(g_dat.dictionary, g_dat.dictionary_size), g_dat.data, g_dat.data_size);
    size_t capacity = ((size_t)g_dat.file_count + 1) * TEST_LINE_CAPACITY;
    size_t length;
    int not_cached = 0;
    int i;

    g_differences = 0;
    g_checksums = malloc(capacity);
    assert_non_null(g_checksums);
    length = (size_t)snprintf(g_checksums, capacity, "%s %u %08x\n", TEST_REFERENCE_TITLE,
                              (unsigned int)g_dat.data_size, archive_checksum);

    for (i = 0; i < g_dat.file_count; ++i)
    {
        const struct test_dat_file *file = &g_dat.files[i];
        uint8_t *buffer = malloc((size_t)file->size + TEST_GUARD_SIZE);

        assert_non_null(buffer);
        memset(buffer, TEST_FILL, (size_t)file->size + TEST_GUARD_SIZE);
        compare_file(file, buffer);
        not_cached += file->size > TEST_GAME_CACHE_SIZE - TEST_CACHE_OVERHEAD;
        length +=
            (size_t)snprintf(g_checksums + length, capacity - length, "%s %d %08x %s\n", g_dat.packages[file->package],
                             file->size, get_checksum(buffer, (size_t)file->size), file->path);
        free(buffer);
    }

    /* With a mod there is the one message of its start. */
    if (g_mods_count != (g_is_mod ? 1 : 0))
    {
        report(TEST_MOD, "the log has a message about a file");
    }

    print_message("Compared %d files in %d packages%s, %d of them too large for the cache.\n", g_dat.file_count,
                  g_dat.package_count, g_is_mod ? ", all from a mod" : "", not_cached);
}

/* Game sessions on a folder that is not theirs */

static int remove_copy(void **state)
{
    char path[MAX_PATH + 16];
    int result = teardown(state);

    if (g_folder[0] == '\0')
    {
        return result;
    }

    snprintf(path, sizeof(path), "%s\\data.hdr", g_folder);
    DeleteFileA(path);
    snprintf(path, sizeof(path), "%s\\data.dat", g_folder);
    DeleteFileA(path);
    RemoveDirectoryA(g_folder);

    return result;
}

static void copy_from_session(const char *name)
{
    char source[MAX_PATH + 16];
    char target[MAX_PATH + 16];

    snprintf(source, sizeof(source), "%s\\%s", test_gsys_TempFolder(), name);
    snprintf(target, sizeof(target), "%s\\%s", g_folder, name);
    assert_true(CopyFileA(source, target, FALSE));
}

/* Makes a folder with the synthetic archive that stays when the session ends. */
static void make_copy(void)
{
    build_archive();
    assert_true(test_gsys_StartSession());
    assert_true(test_gsys_WriteArchive(&g_archive));
    snprintf(g_folder, sizeof(g_folder), "%s_copy", test_gsys_TempFolder());
    assert_true(CreateDirectoryA(g_folder, NULL));
    copy_from_session("data.hdr");
    copy_from_session("data.dat");
    test_gsys_StopSession();
}

static void test_gsys_data_archive_as_a_mod(void **state)
{
    (void)state;
    make_copy();
    open_game(g_folder, true);
    compare_archive();
    assert_int_equal(g_differences, 0);
}

static void test_gsys_data_game_session_reads_and_keeps_the_files(void **state)
{
    (void)state;
    make_copy();
    open_game(g_folder, false);
    compare_archive();
    assert_int_equal(g_differences, 0);

    assert_string_equal(test_gsys_TempFolder(), "");
    g_archive.data_size = 0;
    assert_false(test_gsys_WriteArchive(&g_archive));
    test_gsys_StopManager();

    /* No file is open now, so only the session protects them. */
    assert_false(test_gsys_DeleteFile("data.hdr"));
    assert_false(test_gsys_DeleteFile("data.dat"));
    test_gsys_StopSession();

    /* The files are still there, with the same content. */
    build_archive();
    test_dat_Close(&g_dat);
    assert_true(test_dat_Open(&g_dat, g_folder));
    assert_int_equal(g_dat.data_size, g_archive.data_size);
    assert_memory_equal(g_dat.data, g_archive.data, g_dat.data_size);
}

/* The player's game */

static const char *get_variable(const char *name)
{
    const char *value = getenv(name);

    return value != NULL && value[0] != '\0' ? value : NULL;
}

/* A wrong path must not cost a file of the player, so only a reference is replaced. */
static bool is_replaceable(const char *path)
{
    char title[sizeof(TEST_REFERENCE_TITLE)] = "";
    FILE *file = fopen(path, "rb");

    if (file == NULL)
    {
        return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES;
    }

    fread(title, 1, sizeof(title) - 1, file);
    fclose(file);

    return strcmp(title, TEST_REFERENCE_TITLE) == 0;
}

/* The new file replaces the old one only when it is complete. */
static void save_reference(const char *path)
{
    char new_path[MAX_PATH + 8];
    size_t length = strlen(g_checksums);
    FILE *file;
    bool written;

    snprintf(new_path, sizeof(new_path), "%s.new", path);
    file = fopen(new_path, "wb");

    if (file == NULL)
    {
        fail_msg("%s cannot be written.", new_path);
    }

    written = fwrite(g_checksums, 1, length, file) == length;
    written = fclose(file) == 0 && written;

    if (!written || !MoveFileExA(new_path, path, MOVEFILE_REPLACE_EXISTING))
    {
        DeleteFileA(new_path);
        fail_msg("%s was not saved.", path);
    }

    print_message("Saved %d checksums to %s\n", g_dat.file_count, path);
}

static void load_reference(const char *path)
{
    FILE *file = fopen(path, "rb");
    long length;

    if (file == NULL)
    {
        fail_msg("%s cannot be read. Set OsqGsysSave to write it, on the code before the change.", path);
    }

    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, 0, SEEK_SET);
    g_reference = calloc(1, (size_t)length + 1);
    assert_non_null(g_reference);
    assert_int_equal(fread(g_reference, 1, (size_t)length, file), length);
    fclose(file);
}

/* Cuts the next line off the text; NULL at the end. */
static char *next_line(char **text)
{
    char *line = *text;
    char *end = strchr(line, '\n');

    if (end == NULL)
    {
        return NULL;
    }

    *end = '\0';
    *text = end + 1;

    return line;
}

/* Both texts list the files in the order of the archive. */
static void compare_with_reference(const char *path)
{
    char *expected = g_reference;
    char *found = g_checksums;
    char *expected_line = next_line(&expected);
    char *found_line = next_line(&found);
    int i;

    if (expected_line == NULL || strcmp(expected_line, found_line) != 0)
    {
        fail_msg("%s is not a reference of this archive. Each language has its own, except those with the same files.",
                 path);
    }

    for (i = 0; i < g_dat.file_count; ++i)
    {
        expected_line = next_line(&expected);
        found_line = next_line(&found);

        if (expected_line == NULL || strcmp(expected_line, found_line) != 0)
        {
            report(g_dat.files[i].path, "different from the reference");
        }
    }

    if (*expected != '\0')
    {
        report(path, "has more lines than the archive has files");
    }

    print_message("Compared with %s\n", path);
}

/* The folder of DATA.DAT next to the game executable. */
static void get_game_folder(const char *game_exe, char *folder, size_t capacity)
{
    char *slash;

    assert_true(strlen(game_exe) + sizeof("DATA\\OUT") < capacity);
    snprintf(folder, capacity, "%s", game_exe);
    slash = strrchr(folder, '\\');
    slash = slash != NULL ? slash : strrchr(folder, '/');
    assert_non_null(slash);
    snprintf(slash + 1, capacity - (size_t)(slash + 1 - folder), "DATA\\OUT");
}

static void test_gsys_data_files_equal_an_independent_read(void **state)
{
    const char *game_exe = get_variable("OsqGameExe");
    const char *reference = get_variable("OsqGsysReference");
    bool save = get_variable("OsqGsysSave") != NULL;
    char folder[MAX_PATH];

    (void)state;

    if (game_exe == NULL)
    {
        skip();
        return;
    }

    if (save && reference == NULL)
    {
        fail_msg("OsqGsysSave needs OsqGsysReference, the file to write.");
    }

    if (save && (strlen(reference) >= MAX_PATH || !is_replaceable(reference)))
    {
        fail_msg("%s is not a reference file and is not replaced.", reference);
    }

    if (reference != NULL && !save)
    {
        load_reference(reference);
    }

    get_game_folder(game_exe, folder, sizeof(folder));
    open_game(folder, false);
    compare_archive();

    if (g_reference != NULL)
    {
        compare_with_reference(reference);
    }

    assert_int_equal(g_differences, 0);

    if (save)
    {
        save_reference(reference);
    }
}

/* The reference is the one of the archive: the test above has just written it when OsqGsysSave is set. */
static void test_gsys_data_files_from_a_mod_equal_the_archive(void **state)
{
    const char *game_exe = get_variable("OsqGameExe");
    const char *reference = get_variable("OsqGsysReference");
    char folder[MAX_PATH];

    (void)state;

    if (game_exe == NULL)
    {
        skip();
        return;
    }

    if (reference != NULL)
    {
        load_reference(reference);
    }

    get_game_folder(game_exe, folder, sizeof(folder));
    open_game(folder, true);
    compare_archive();

    if (g_reference != NULL)
    {
        compare_with_reference(reference);
    }

    assert_int_equal(g_differences, 0);
}

int main(void)
{
    const struct CMUnitTest gsys_data_tests[] = {
        cmocka_unit_test_teardown(test_gsys_data_reader_lists_every_file, teardown),
        cmocka_unit_test_teardown(test_gsys_data_reader_refuses_damaged_entries, teardown),
        cmocka_unit_test_teardown(test_gsys_data_reader_refuses_damaged_packages, teardown),
        cmocka_unit_test_teardown(test_gsys_data_reader_refuses_a_long_path, teardown),
        cmocka_unit_test_teardown(test_gsys_data_game_session_reads_and_keeps_the_files, remove_copy),
        cmocka_unit_test_teardown(test_gsys_data_archive_as_a_mod, remove_copy),
        cmocka_unit_test_teardown(test_gsys_data_files_equal_an_independent_read, teardown),
        cmocka_unit_test_teardown(test_gsys_data_files_from_a_mod_equal_the_archive, teardown),
    };

    return cmocka_run_group_tests(gsys_data_tests, NULL, NULL);
}
