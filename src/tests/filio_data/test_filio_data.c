/**
 * @file test_filio_data.c
 * @brief Data-level test of the FILIO chain: reads every file of the player's BUNDLE files through the engine.
 *
 * Every file is read through the cache and through ZFilio, the two ways of the game, and compared with an independent
 * read (bundle_reader.h). The films are read through the streamer as well, part by part as the player does. The
 * OsqGameExe environment variable names the game executable; without it that test is skipped.
 * OsqFilioLanguage names a folder whose BUNDLE files are used instead of those of the game. The other tests
 * check the reader and the session on synthetic bundles.
 *
 * All files are read twice: from the bundles, and from a mod in the temporary folder that holds the same files.
 *
 * The variable OsqFilioReference names a file with the checksums of an earlier run to compare with. When OsqFilioSave
 * is set too, the test writes that file. docs/testing/filio.md describes the comparison and the file.
 */

/* fopen and getenv are used as in standard C; MSVC would otherwise ask for its _s variants. */
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bundle_reader.h"
#include "filio_session.h"
#include "gsys/log.h"
#include "insane/bundle.h"
#include "insane/cache.h"
#include "insane/filio.h"
#include "insane/streamer.h"
#include "insane/zfilio.h"
#include "mods/mods.h"
#include "mods_test_folder.h"

#define TEST_REFERENCE_TITLE "filio checksums 1"

/* Bytes behind the buffer of a read, which must stay as they are. */
#define TEST_GUARD_SIZE 16
#define TEST_FILL 0xEE

/* Size of the reads in pieces: not a multiple of the pages of the cache (2048). */
#define TEST_PIECE_SIZE 30001

#define TEST_MAX_MESSAGES 20

/* Room for one line of the reference: the path, the name of the bundle and the numbers. */
#define TEST_LINE_CAPACITY (TEST_BUNDLES_PATH_CAPACITY + 64)

/* The game opens files with a path below this folder. */
#define TEST_DATA_PATH "\\SCOUNDREL\\DATA\\FETT\\"

static struct test_bundles g_bundles;
static int g_differences;
static char *g_checksums; /* The text of a reference file, made from what the engine read. */
static char *g_reference;
static bool g_is_mod;                /* The files have to come from the mod. */
static int g_mod_opens;              /* Messages about a file of the mod that was opened for the first time. */
static int g_mod_faults;             /* Other messages about a file of the mod. */
static char g_temp_folder[MAX_PATH]; /* The game of the synthetic tests; "" without one. */
static char g_language_folder[MAX_PATH + 16];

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

/* Synthetic bundles */

#define TEST_KEY 0xAA
#define TEST_SLOTS 4
#define TEST_MAX_BUNDLE_SIZE 8192
#define TEST_DIRECTORY_END(count) (16 + 0x22 + 2 * TEST_SLOTS + 252 * (count))
#define TEST_ENTRY(index) (TEST_DIRECTORY_END(index))

struct synthetic_file
{
    const char *path;
    const char *data;
};

struct synthetic_bundle
{
    uint8_t bytes[TEST_MAX_BUNDLE_SIZE];
    int size;
};

static const struct synthetic_file g_first_files[] = {
    {"\\SCOUNDREL\\DATA\\FETT\\A.TXT", "alpha"},
    {"\\SCOUNDREL\\DATA\\FETT\\SUB\\B.TXT", "bravo-bravo"},
    {"\\SCOUNDREL\\DATA\\OTHER\\EMPTY.TXT", ""},
};

static const struct synthetic_file g_second_files[] = {
    {"\\SCOUNDREL\\DATA\\FETT\\C.TXT", "charlie"},
    {"\\SCOUNDREL\\DATA\\FETT\\A.TXT", "alpha"},
};

static struct synthetic_bundle g_bundle;

static void put_u32(uint8_t *target, uint32_t value)
{
    target[0] = (uint8_t)value;
    target[1] = (uint8_t)(value >> 8);
    target[2] = (uint8_t)(value >> 16);
    target[3] = (uint8_t)(value >> 24);
}

static void put_u32_be(uint8_t *target, uint32_t value)
{
    target[0] = (uint8_t)(value >> 24);
    target[1] = (uint8_t)(value >> 16);
    target[2] = (uint8_t)(value >> 8);
    target[3] = (uint8_t)value;
}

/* Builds g_bundle. The slots stay 0, so the engine compares a path with all entries. */
static void build_bundle(const struct synthetic_file *files, int count)
{
    int directory_end = TEST_DIRECTORY_END(count);
    uint8_t *bytes = g_bundle.bytes;
    int data_size = 0;
    int i;
    size_t j;

    memset(&g_bundle, 0, sizeof(g_bundle));

    for (i = 0; i < count; ++i)
    {
        uint8_t *entry = bytes + TEST_ENTRY(i);
        int length = (int)strlen(files[i].data);

        for (j = 0; j <= strlen(files[i].path); ++j)
        {
            entry[j] = (uint8_t)files[i].path[j] ^ TEST_KEY;
        }

        put_u32(entry + 200, (uint32_t)length);
        put_u32(entry + 204, (uint32_t)data_size);
        memcpy(bytes + directory_end + 8 + data_size, files[i].data, (size_t)length);
        data_size += length;
    }

    g_bundle.size = directory_end + 8 + data_size;
    memcpy(bytes, "BUND", 4);
    put_u32_be(bytes + 4, (uint32_t)g_bundle.size - 8);
    memcpy(bytes + 8, "BNHD", 4);
    put_u32_be(bytes + 12, (uint32_t)directory_end - 16);
    put_u32(bytes + 16 + 6, TEST_SLOTS);
    put_u32(bytes + 16 + 10, (uint32_t)count);
    bytes[16 + 14] = TEST_KEY;
    memcpy(bytes + directory_end, "BNDT", 4);
    put_u32_be(bytes + directory_end + 4, (uint32_t)data_size);
}

static void write_file(const char *folder, const char *name, const void *data, int size)
{
    char path[MAX_PATH + 32];
    FILE *file;

    snprintf(path, sizeof(path), "%s\\%s", folder, name);
    file = fopen(path, "wb");
    assert_non_null(file);
    assert_int_equal(fwrite(data, 1, (size_t)size, file), size);
    assert_int_equal(fclose(file), 0);
}

static void delete_file(const char *folder, const char *name)
{
    char path[MAX_PATH + 32];

    snprintf(path, sizeof(path), "%s\\%s", folder, name);
    DeleteFileA(path);
}

/* The numbers of a game with a bundle, one with its data in DATA, and a file that is no bundle. */
static void write_game(void)
{
    char folder[MAX_PATH + 16];

    build_bundle(g_first_files, 3);
    write_file(g_temp_folder, "BUNDLE.000", g_bundle.bytes, g_bundle.size);

    build_bundle(g_second_files, 2);
    snprintf(folder, sizeof(folder), "%s\\DATA", g_temp_folder);
    write_file(folder, "BUNDLE.001", g_bundle.bytes, g_bundle.size);
    write_file(g_temp_folder, "BUNDLE.001", g_bundle.bytes, TEST_DIRECTORY_END(2));

    write_file(g_temp_folder, "BUNDLE.002", "not a bundle", 12);
}

static int setup_game(void **state)
{
    char folder[MAX_PATH];
    char path[MAX_PATH + 16];

    (void)state;

    if (GetTempPathA(sizeof(folder), folder) == 0)
    {
        return -1;
    }

    snprintf(g_temp_folder, sizeof(g_temp_folder), "%stest_filio_%lu", folder, GetCurrentProcessId());
    snprintf(g_language_folder, sizeof(g_language_folder), "%s\\LANGUAGE", g_temp_folder);
    snprintf(path, sizeof(path), "%s\\DATA", g_temp_folder);

    if (!CreateDirectoryA(g_temp_folder, NULL) || !CreateDirectoryA(path, NULL) ||
        !CreateDirectoryA(g_language_folder, NULL))
    {
        return -1;
    }

    write_game();

    return 0;
}

/* Ends the use of the mod and deletes its files, which fails while one is open. */
static bool drop_mod(void)
{
    mods_Stop();
    gsys_SetLogSink(NULL);
    g_is_mod = false;

    return test_mods_DeleteFolder();
}

static int teardown(void **state)
{
    bool is_deleted;

    (void)state;
    test_filio_StopSession();
    is_deleted = drop_mod();
    test_bundles_Close(&g_bundles);
    free(g_checksums);
    free(g_reference);
    g_checksums = NULL;
    g_reference = NULL;

    return is_deleted ? 0 : -1;
}

static int teardown_game(void **state)
{
    static const char *const names[] = {"BUNDLE.000", "BUNDLE.001", "BUNDLE.002", "DATA\\BUNDLE.001",
                                        "LANGUAGE\\BUNDLE.000"};
    char path[MAX_PATH + 16];
    int result = teardown(state);
    size_t i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        delete_file(g_temp_folder, names[i]);
    }

    RemoveDirectoryA(g_language_folder);
    snprintf(path, sizeof(path), "%s\\DATA", g_temp_folder);
    RemoveDirectoryA(path);

    return RemoveDirectoryA(g_temp_folder) ? result : -1;
}

static bool open_synthetic(void)
{
    const char *folders[] = {g_temp_folder};

    test_bundles_Close(&g_bundles);

    return test_bundles_Open(&g_bundles, folders, 1);
}

static void assert_file(int index, int bundle, const struct synthetic_file *expected)
{
    const struct test_bundled_file *file = &g_bundles.files[index];

    assert_int_equal(file->bundle, bundle);
    assert_string_equal(file->path, expected->path);
    assert_int_equal(file->size, strlen(expected->data));
    assert_memory_equal(file->data, expected->data, strlen(expected->data));
}

static void test_filio_data_reader_lists_every_file(void **state)
{
    (void)state;
    assert_true(open_synthetic());

    assert_int_equal(g_bundles.bundle_count, 2);
    assert_int_equal(g_bundles.invalid_count, 1);
    assert_int_equal(g_bundles.file_count, 5);
    assert_file(0, 0, &g_first_files[0]);
    assert_file(1, 0, &g_first_files[1]);
    assert_file(2, 0, &g_first_files[2]);
    assert_file(3, 1, &g_second_files[0]);
    assert_file(4, 1, &g_second_files[1]);
}

/* Expects the error for the changed g_bundle as BUNDLE.000, and builds a new one for the next change. */
static void assert_damaged(const char *error)
{
    write_file(g_temp_folder, "BUNDLE.000", g_bundle.bytes, g_bundle.size);
    assert_false(open_synthetic());
    assert_string_equal(g_bundles.error, error);
    build_bundle(g_first_files, 3);
}

static void test_filio_data_reader_refuses_damaged_bundles(void **state)
{
    static const struct synthetic_file packed[] = {{"\\A.ZNM", "a"}};
    static const struct synthetic_file changed[] = {{"\\SCOUNDREL\\DATA\\FETT\\C.TXT", "chArlie"}};

    (void)state;
    build_bundle(g_first_files, 3);

    g_bundle.size = 40;
    assert_damaged("the directory of a bundle is damaged");

    g_bundle.bytes[8] = 'X';
    assert_damaged("the directory of a bundle is damaged");

    put_u32(g_bundle.bytes + 16 + 10, 4);
    assert_damaged("the directory of a bundle is damaged");

    put_u32(g_bundle.bytes + 16 + 10, 0x80000003);
    assert_damaged("the directory of a bundle is damaged");

    g_bundle.size = TEST_DIRECTORY_END(3) - 1;
    assert_damaged("the directory of a bundle is damaged");

    g_bundle.size = TEST_DIRECTORY_END(3);
    assert_damaged("a bundle has no data");

    g_bundle.size = TEST_DIRECTORY_END(3) + 7;
    assert_damaged("a bundle has no data");

    memset(g_bundle.bytes + TEST_ENTRY(1), 'A', TEST_BUNDLES_PATH_CAPACITY);
    assert_damaged("a path is damaged");

    g_bundle.bytes[TEST_ENTRY(1)] = 'A' ^ TEST_KEY;
    assert_damaged("a path is damaged");

    put_u32(g_bundle.bytes + TEST_ENTRY(1) + 200, 12);
    assert_damaged("a file lies outside its bundle");

    put_u32(g_bundle.bytes + TEST_ENTRY(0) + 204, 0xFFFFFFFF);
    assert_damaged("a file lies outside its bundle");

    build_bundle(packed, 1);
    assert_damaged("a file is packed");

    build_bundle(changed, 1);
    assert_damaged("a path appears twice with different content");
}

static void test_filio_data_reader_refuses_missing_bundles(void **state)
{
    (void)state;

    write_file(g_temp_folder, "DATA\\BUNDLE.001", "BUND", 4);
    assert_false(open_synthetic());
    assert_string_equal(g_bundles.error, "the bundle in DATA has another directory");

    delete_file(g_temp_folder, "DATA\\BUNDLE.001");
    assert_false(open_synthetic());
    assert_string_equal(g_bundles.error, "a bundle has no data");

    delete_file(g_temp_folder, "BUNDLE.000");
    assert_false(open_synthetic());
    assert_string_equal(g_bundles.error, "there is no bundle");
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

/* Reads at most size bytes in pieces; gives the number of bytes the layer says it read. */
static int read_pieces(const struct insane_filio_vtable *layer, void *handle, uint8_t *buffer, int size, int piece_size)
{
    int position = 0;

    while (position < size)
    {
        int piece = size - position < piece_size ? size - position : piece_size;
        int count = layer->Read(handle, buffer + position, piece);

        position += count;

        if (count != piece || layer->Tell(handle) != position)
        {
            break;
        }
    }

    return position;
}

/* Reads a file through a layer and compares it. The buffer is filled first, so an earlier read does not count. */
static void compare_read(const struct insane_filio_vtable *layer, const char *path, const char *mode,
                         const struct test_bundled_file *file, int piece_size, uint8_t *buffer)
{
    void *handle = layer->Open(path, mode);
    uint8_t end[TEST_GUARD_SIZE];
    int i;

    memset(buffer, TEST_FILL, (size_t)file->size + TEST_GUARD_SIZE);

    if (handle == NULL)
    {
        report(file->path, "is not found");
        return;
    }

    layer->Seek(handle, 0, SEEK_END);

    if (layer->Tell(handle) != file->size)
    {
        report(file->path, "wrong length");
    }

    layer->Seek(handle, 0, SEEK_SET);

    if (read_pieces(layer, handle, buffer, file->size, piece_size) != file->size)
    {
        report(file->path, "cannot be read");
    }
    else if (memcmp(buffer, file->data, (size_t)file->size) != 0)
    {
        report(file->path, "wrong data");
    }

    if (layer->Read(handle, end, sizeof(end)) != 0)
    {
        report(file->path, "has data behind its end");
    }

    layer->Close(handle);

    for (i = 0; i < TEST_GUARD_SIZE; ++i)
    {
        if (buffer[file->size + i] != TEST_FILL)
        {
            report(file->path, "the read wrote behind the buffer");
            break;
        }
    }
}

/* The path as the game writes most of them: below the folder of the data, and in lower case. */
static void make_game_path(char *target, const char *path)
{
    size_t length = strlen(TEST_DATA_PATH);

    path += strncmp(path, TEST_DATA_PATH, length) == 0 ? length : 0;

    do
    {
        *target++ = (char)tolower((unsigned char)*path);
    } while (*path++ != '\0');
}

static void compare_file(const struct test_bundled_file *file, uint8_t *buffer)
{
    char game_path[TEST_BUNDLES_PATH_CAPACITY];
    int first_reads = test_filio_Events.reads;
    int reads;

    make_game_path(game_path, file->path);

    /* The first read fills the cache, the second one comes from it. */
    compare_read(&cache_FilioVtable_634C98, game_path, "rb", file, TEST_PIECE_SIZE, buffer);
    reads = test_filio_Events.reads;
    compare_read(&cache_FilioVtable_634C98, game_path, "rb", file, INT_MAX, buffer);

    if (file->size < cache_MaxFileSize_634C84 && test_filio_Events.reads != reads)
    {
        report(file->path, "is not kept in the cache");
    }

    /* The cache passes a file in text mode on to the bundle, which gives its bytes unchanged. */
    compare_read(&cache_FilioVtable_634C98, game_path, "rt", file, INT_MAX, buffer);

    /* The last read stays in the buffer for the checksum. */
    compare_read(&zfilio_FilioVtable_634580, file->path, "rb", file, TEST_PIECE_SIZE, buffer);
    compare_read(&zfilio_FilioVtable_634580, file->path, "rb", file, INT_MAX, buffer);

    /* An equal file could come from its bundle as well. */
    if (g_is_mod && test_filio_Events.reads != first_reads)
    {
        report(file->path, "does not come from the mod");
    }
}

/* The menu screens ask for a ring of this size and for parts up to it; the second one is for the film with larger
   parts. */
static const int g_film_buffers[] = {512000, 705600};

/* A film starts with a header of 8 bytes; its chunks follow, each with a header of 8 bytes. */
#define TEST_FILM_HEADER 8

/* The size of a chunk after its header: big-endian in the file, and rounded up to even by the player. */
static int get_chunk_size(const uint8_t *header)
{
    uint32_t size =
        (uint32_t)header[4] << 24 | (uint32_t)header[5] << 16 | (uint32_t)header[6] << 8 | (uint32_t)header[7];

    return size < INT_MAX ? (int)((size + 1) & ~1U) : INT_MAX;
}

/* The largest part of a film; 0 when its chunks do not end with the file. */
static int get_largest_part(const struct test_bundled_file *file)
{
    int position = TEST_FILM_HEADER;
    int largest = TEST_FILM_HEADER;

    while (position < file->size)
    {
        int size;

        if (file->size - position < TEST_FILM_HEADER)
        {
            return 0;
        }

        size = get_chunk_size(file->data + position);
        position += TEST_FILM_HEADER;

        if (size > file->size - position)
        {
            return 0;
        }

        position += size;
        largest = size > largest ? size : largest;
    }

    return largest;
}

/* Reads the parts of a film as the player does: the header of a chunk, then its data, and before each some more of the
   file. */
static void compare_parts(struct streamer_handle *stream, const struct test_bundled_file *file)
{
    int position = TEST_FILM_HEADER;
    int size = TEST_FILM_HEADER;
    bool is_header = true;
    int sectors = 8;
    int fills = 0;

    while (position < file->size && ++fills < 10000)
    {
        int percent = streamer_GetFillPercent_51DF9F(stream);
        int part;

        sectors += percent < 60 && sectors < 12 ? 1 : percent > 60 && sectors > 4 ? -1 : 0;
        streamer_FillBuffer_51D92B(stream, sectors * 2048);
        part = streamer_GetChunk_51DD4F(stream, size);

        if (part == 0 || part == -1)
        {
            continue; /* the start of the film, or the part is not there yet */
        }

        if (part == -2 || memcmp((const void *)(intptr_t)part, file->data + position, (size_t)size) != 0)
        {
            break;
        }

        position += size;
        size = is_header ? get_chunk_size(file->data + position - TEST_FILM_HEADER) : TEST_FILM_HEADER;
        is_header = !is_header;
    }

    if (position != file->size)
    {
        report(file->path, "wrong data from the streamer");
    }
}

/* Reads the films through the streamer; gives their number. */
static int compare_films(void)
{
    int count = 0;
    int i;
    size_t j;

    for (i = 0; i < g_bundles.file_count; ++i)
    {
        const struct test_bundled_file *file = &g_bundles.files[i];
        const char *extension = strrchr(file->path, '.');
        int largest;

        if (extension == NULL || strcmp(extension, ".SNM") != 0)
        {
            continue;
        }

        ++count;
        largest = get_largest_part(file);

        if (largest == 0 || largest > g_film_buffers[1])
        {
            report(file->path, "is no film the test can read");
            continue;
        }

        for (j = 0; j < sizeof(g_film_buffers) / sizeof(g_film_buffers[0]); ++j)
        {
            struct streamer_handle *stream = NULL;
            char path[TEST_BUNDLES_PATH_CAPACITY];

            if (largest > g_film_buffers[j])
            {
                continue;
            }

            snprintf(path, sizeof(path), "%s", file->path);
            assert_int_equal(streamer_Open_51D6FD(&stream, g_film_buffers[j], g_film_buffers[j]), 0);
            streamer_Reset_51D8AF(stream);
            assert_int_equal(streamer_SetSource_51DB06(stream, path, TEST_FILM_HEADER), 0);
            compare_parts(stream, file);
            streamer_Close_51D815(&stream);
        }
    }

    return count;
}

static void count_mod_message(const char *text)
{
    if (strncmp(text, "[mods] \"all\", bundle ", 21) == 0)
    {
        bool is_open = strstr(text, "\": opened.\n") != NULL;

        g_mod_opens += is_open;
        g_mod_faults += !is_open;
    }
}

static void open_game(const char *const *folders, int folder_count)
{
    if (!test_bundles_Open(&g_bundles, folders, folder_count))
    {
        fail_msg("%s: %s", folders[0], g_bundles.error);
    }

    assert_true(test_filio_StartSession(folders, folder_count));
    assert_int_equal(test_filio_Events.invalid_bundles, g_bundles.invalid_count);
    assert_int_equal(test_filio_Events.refused_opens, 0);
}

/* Makes a mod with the files of the bundles from index @p first on, and starts it. Call before open_game. */
static void unpack_into_a_mod(const char *const *folders, int folder_count, int first)
{
    char name[TEST_BUNDLES_PATH_CAPACITY + 16];
    int i;

    if (!test_bundles_Open(&g_bundles, folders, folder_count))
    {
        fail_msg("%s: %s", folders[0], g_bundles.error);
    }

    assert_true(test_mods_CreateFolder());
    assert_true(test_mods_WriteFile("mods.txt", "all", 3));

    /* A path that two bundles have is written twice, with the same content. */
    for (i = first; i < g_bundles.file_count; ++i)
    {
        snprintf(name, sizeof(name), "all/bundle%s", g_bundles.files[i].path);
        assert_true(test_mods_WriteFile(name, g_bundles.files[i].data, (size_t)g_bundles.files[i].size));
    }

    test_bundles_Close(&g_bundles);
    g_mod_opens = 0;
    g_mod_faults = 0;
    gsys_SetLogSink(count_mod_message);
    assert_true(mods_Start(test_mods_Folder()));
    g_is_mod = true;
}

static int count_paths(void)
{
    int count = 0;
    int i;
    int j;

    for (i = 0; i < g_bundles.file_count; ++i)
    {
        for (j = 0; j < i && strcmp(g_bundles.files[i].path, g_bundles.files[j].path) != 0; ++j)
        {
            ;
        }

        count += j == i;
    }

    return count;
}

static uint32_t get_bundles_checksum(void)
{
    uint32_t checksum = get_checksum(NULL, 0);
    int i;

    for (i = 0; i < g_bundles.content_count; ++i)
    {
        checksum = add_to_checksum(checksum, g_bundles.contents[i], g_bundles.content_sizes[i]);
    }

    return checksum;
}

/* Reads every file, and writes the text of a reference file. */
static void compare_bundles(void)
{
    size_t capacity = ((size_t)g_bundles.file_count + 1) * TEST_LINE_CAPACITY;
    size_t length;
    int not_cached = 0;
    int first_reads = test_filio_Events.reads;
    int films;
    int i;

    g_differences = 0;
    g_checksums = malloc(capacity);
    assert_non_null(g_checksums);
    length = (size_t)snprintf(g_checksums, capacity, "%s %d %08x\n", TEST_REFERENCE_TITLE, g_bundles.file_count,
                              get_bundles_checksum());

    for (i = 0; i < g_bundles.file_count; ++i)
    {
        const struct test_bundled_file *file = &g_bundles.files[i];
        uint8_t *buffer = malloc((size_t)file->size + TEST_GUARD_SIZE);

        assert_non_null(buffer);
        compare_file(file, buffer);
        not_cached += file->size >= cache_MaxFileSize_634C84;
        length += (size_t)snprintf(g_checksums + length, capacity - length, "BUNDLE.%03d %d %08x %s\n", file->bundle,
                                   file->size, get_checksum(buffer, (size_t)file->size), file->path);
        free(buffer);
    }

    films = compare_films();
    print_message("Compared %d files in %d bundles, %d of them too large for the cache, %d of them films%s.\n",
                  g_bundles.file_count, g_bundles.bundle_count, not_cached, films, g_is_mod ? ", all from a mod" : "");

    if (g_is_mod)
    {
        /* The films come from the mod as well, and the log names each file once. */
        assert_true(test_filio_Events.reads == first_reads || g_differences > 0);
        assert_true(g_mod_opens == count_paths() || g_differences > 0);
        assert_int_equal(g_mod_faults, 0);
    }

    assert_int_equal(test_filio_Events.disk_requests, 0);
    assert_int_equal(test_filio_Events.refused_opens, 0);

    test_filio_StopSession();
    assert_int_equal(test_filio_Events.open_files, 0);
    assert_int_equal(test_filio_Events.blocks, 0);
}

/* The session on synthetic bundles */

static void test_filio_data_session_reads_every_file(void **state)
{
    const char *folders[] = {g_temp_folder};

    (void)state;
    open_game(folders, 1);
    compare_bundles();
    assert_int_equal(g_differences, 0);
}

static void test_filio_data_session_reads_every_file_from_a_mod(void **state)
{
    const char *folders[] = {g_temp_folder};

    (void)state;
    unpack_into_a_mod(folders, 1, 0);
    open_game(folders, 1);
    compare_bundles();
    assert_int_equal(g_differences, 0);
}

/* The content is the same, so only the check of the origin can notice it. */
static void test_filio_data_session_notices_a_file_that_is_not_from_the_mod(void **state)
{
    const char *folders[] = {g_temp_folder};

    (void)state;
    unpack_into_a_mod(folders, 1, 2);
    open_game(folders, 1);
    print_message("One message about B.TXT is expected.\n");
    compare_bundles();
    assert_int_equal(g_differences, 1);
}

static void test_filio_data_session_takes_the_first_folder(void **state)
{
    static const struct synthetic_file translated[] = {{"\\SCOUNDREL\\DATA\\FETT\\A.TXT", "alpha"},
                                                       {"\\SCOUNDREL\\DATA\\FETT\\SUB\\B.TXT", "bruno"}};
    const char *folders[] = {g_language_folder, g_temp_folder};

    (void)state;
    build_bundle(translated, 2);
    write_file(g_language_folder, "BUNDLE.000", g_bundle.bytes, g_bundle.size);

    open_game(folders, 2);
    assert_int_equal(g_bundles.file_count, 4);
    assert_file(1, 0, &translated[1]);
    compare_bundles();
    assert_int_equal(g_differences, 0);
}

static void test_filio_data_session_without_the_data_does_not_wait_for_a_disk(void **state)
{
    const char *folders[] = {g_temp_folder};
    char buffer[16];
    void *handle;

    (void)state;
    delete_file(g_temp_folder, "DATA\\BUNDLE.001");
    assert_true(test_filio_StartSession(folders, 1));

    handle = cache_FilioVtable_634C98.Open("c.txt", "rb");
    assert_non_null(handle);
    assert_int_equal(cache_FilioVtable_634C98.Read(handle, buffer, sizeof(buffer)), 0);
    assert_int_equal(test_filio_Events.disk_requests, 1);
    cache_FilioVtable_634C98.Close(handle);
}

static void test_filio_data_session_opens_only_bundles_for_reading(void **state)
{
    const char *folders[] = {g_temp_folder};

    (void)state;
    assert_true(test_filio_StartSession(folders, 1));

    assert_null(bundle_FilioVtable_634850.Open("BUNDLE.000", "wb"));
    assert_null(bundle_FilioVtable_634850.Open("BUNDLE.000", "r+b"));
    assert_null(bundle_FilioVtable_634850.Open("BUNDLE.000", "ab"));
    assert_null(bundle_FilioVtable_634850.Open("LANGUAGE\\..\\BUNDLE.000", "rb"));
    assert_int_equal(test_filio_Events.refused_opens, 4);
    test_filio_StopSession();

    /* The files are still there, with the same content. */
    open_game(folders, 1);
    compare_bundles();
    assert_int_equal(g_differences, 0);
}

/* The player's game */

static const char *get_variable(const char *name)
{
    const char *value = getenv(name);

    return value != NULL && value[0] != '\0' ? value : NULL;
}

/* Mode "x": a file that exists is never replaced, so a wrong path cannot cost a file of the player. */
static void save_reference(const char *path)
{
    size_t length = strlen(g_checksums);
    FILE *file = fopen(path, "wbx");
    bool written;

    if (file == NULL)
    {
        fail_msg("%s cannot be written, or it exists: delete an old reference first.", path);
    }

    written = fwrite(g_checksums, 1, length, file) == length;
    written = fclose(file) == 0 && written;

    if (!written)
    {
        remove(path);
        fail_msg("%s was not saved.", path);
    }

    print_message("Saved %d checksums to %s\n", g_bundles.file_count, path);
}

static void load_reference(const char *path)
{
    FILE *file = fopen(path, "rb");
    long length;

    if (file == NULL)
    {
        fail_msg("%s cannot be read. Set OsqFilioSave to write it, on the code before the change.", path);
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

/* Both texts list the files in the order of the bundles. */
static void compare_with_reference(const char *path)
{
    char *expected = g_reference;
    char *found = g_checksums;
    char *expected_line = next_line(&expected);
    char *found_line = next_line(&found);
    int i;

    if (expected_line == NULL || strcmp(expected_line, found_line) != 0)
    {
        fail_msg("%s is not a reference of these bundles. Each language has its own.", path);
    }

    for (i = 0; i < g_bundles.file_count; ++i)
    {
        expected_line = next_line(&expected);
        found_line = next_line(&found);

        if (expected_line == NULL || strcmp(expected_line, found_line) != 0)
        {
            report(g_bundles.files[i].path, "different from the reference");
        }
    }

    if (*expected != '\0')
    {
        report(path, "has more lines than the bundles have files");
    }

    print_message("Compared with %s\n", path);
}

/* A wrong folder would compare the files of the game instead. */
static bool has_bundle(const char *folder)
{
    char pattern[MAX_PATH + 16];
    WIN32_FIND_DATAA found;
    HANDLE search;

    snprintf(pattern, sizeof(pattern), "%s\\BUNDLE.*", folder);
    search = FindFirstFileA(pattern, &found);

    if (search == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    FindClose(search);

    return true;
}

/* Reads the files of the game from the bundles or from a mod with the same files. Only the first saves references. */
static void compare_game(bool from_mod)
{
    const char *game_exe = get_variable("OsqGameExe");
    const char *language = get_variable("OsqFilioLanguage");
    const char *reference = get_variable("OsqFilioReference");
    bool save = get_variable("OsqFilioSave") != NULL;
    const char *folders[2];
    int folder_count = 0;
    char folder[MAX_PATH];
    char *slash;

    if (game_exe == NULL)
    {
        skip();
        return;
    }

    if (save && reference == NULL)
    {
        fail_msg("OsqFilioSave needs OsqFilioReference, the file to write.");
    }

    if (reference != NULL && !save)
    {
        load_reference(reference);
    }

    assert_true(strlen(game_exe) < sizeof(folder));
    snprintf(folder, sizeof(folder), "%s", game_exe);
    slash = strrchr(folder, '\\');
    slash = slash != NULL ? slash : strrchr(folder, '/');
    assert_non_null(slash);
    *slash = '\0';

    if (language != NULL)
    {
        if (!has_bundle(language))
        {
            fail_msg("%s has no BUNDLE files.", language);
        }

        folders[folder_count++] = language;
    }

    folders[folder_count++] = folder;

    if (from_mod)
    {
        unpack_into_a_mod(folders, folder_count, 0);
    }

    open_game(folders, folder_count);
    compare_bundles();

    if (g_reference != NULL)
    {
        compare_with_reference(reference);
    }

    assert_int_equal(g_differences, 0);

    if (save && !from_mod)
    {
        save_reference(reference);
    }
}

static void test_filio_data_files_equal_an_independent_read(void **state)
{
    (void)state;
    compare_game(false);
}

static void test_filio_data_files_from_a_mod_equal_an_independent_read(void **state)
{
    (void)state;
    compare_game(true);
}

int main(void)
{
    const struct CMUnitTest filio_data_tests[] = {
        cmocka_unit_test_setup_teardown(test_filio_data_reader_lists_every_file, setup_game, teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_reader_refuses_damaged_bundles, setup_game, teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_reader_refuses_missing_bundles, setup_game, teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_session_reads_every_file, setup_game, teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_session_reads_every_file_from_a_mod, setup_game, teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_session_notices_a_file_that_is_not_from_the_mod, setup_game,
                                        teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_session_takes_the_first_folder, setup_game, teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_session_without_the_data_does_not_wait_for_a_disk, setup_game,
                                        teardown_game),
        cmocka_unit_test_setup_teardown(test_filio_data_session_opens_only_bundles_for_reading, setup_game,
                                        teardown_game),
        cmocka_unit_test_teardown(test_filio_data_files_equal_an_independent_read, teardown),
        cmocka_unit_test_teardown(test_filio_data_files_from_a_mod_equal_an_independent_read, teardown),
    };

    return cmocka_run_group_tests(filio_data_tests, NULL, NULL);
}
