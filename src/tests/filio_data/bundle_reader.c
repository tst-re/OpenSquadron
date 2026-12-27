/**
 * @file bundle_reader.c
 * @brief Reads the BUNDLE files of the game for a test (see bundle_reader.h).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bundle_reader.h"

/* The numbers of the format are written here again, so that a change of the engine's headers does not reach them. */
#define BUNDLE_PROLOGUE_SIZE 16
#define BUNDLE_HEADER_SIZE 0x22
#define BUNDLE_DATA_HEADER_SIZE 8
#define BUNDLE_ENTRY_SIZE 252
#define BUNDLE_MAX_SLOTS 0x10000
#define BUNDLE_MAX_ENTRIES 0xFFFF

/* A BUNDLE file in memory. */
struct bundle_content
{
    const uint8_t *data;
    size_t size;
};

static uint32_t read_u32(const uint8_t *data)
{
    return data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

static uint32_t read_u32_be(const uint8_t *data)
{
    return data[3] | (uint32_t)data[2] << 8 | (uint32_t)data[1] << 16 | (uint32_t)data[0] << 24;
}

static bool fail(struct test_bundles *bundles, const char *error)
{
    bundles->error = error;
    return false;
}

static FILE *open_first(const char *const *folders, int folder_count, const char *name)
{
    char path[1024];
    FILE *file;
    int i;

    for (i = 0; i < folder_count; ++i)
    {
        snprintf(path, sizeof(path), "%s\\%s", folders[i], name);

        if (fopen_s(&file, path, "rb") == 0)
        {
            return file;
        }
    }

    return NULL;
}

/* Reads a file and keeps it in bundles. An empty or unreadable file has the size 0. */
static void read_content(struct test_bundles *bundles, FILE *file, struct bundle_content *content)
{
    uint8_t *data = NULL;
    size_t size = 0;
    long length;

    if (fseek(file, 0, SEEK_END) == 0 && (length = ftell(file)) > 0 && fseek(file, 0, SEEK_SET) == 0)
    {
        data = malloc((size_t)length);
        size = data != NULL ? fread(data, 1, (size_t)length, file) : 0;
        size = size == (size_t)length ? size : 0;
    }

    fclose(file);
    bundles->contents[bundles->content_count] = data;
    bundles->content_sizes[bundles->content_count] = size;
    ++bundles->content_count;
    content->data = data;
    content->size = size;
}

static bool is_packed(const char *path)
{
    const char *extension = strrchr(path, '.');

    return extension != NULL && (strcmp(extension, ".ZNM") == 0 || strcmp(extension, ".GZ") == 0);
}

/* Decodes the path of an entry; false when it is not a full path or has no terminator. */
static bool read_path(char *path, const uint8_t *entry, uint8_t key)
{
    int i;

    for (i = 0; i < TEST_BUNDLES_PATH_CAPACITY; ++i)
    {
        path[i] = (char)(entry[i] ^ key);

        if (path[i] == '\0')
        {
            return path[0] == '\\';
        }
    }

    return false;
}

/* False when another bundle has the path with different content: the engine then finds only one of them. */
static bool is_unambiguous(const struct test_bundles *bundles, const struct test_bundled_file *file)
{
    int i;

    for (i = 0; i < bundles->file_count; ++i)
    {
        const struct test_bundled_file *other = &bundles->files[i];

        if (strcmp(other->path, file->path) == 0 &&
            (other->size != file->size || memcmp(other->data, file->data, (size_t)file->size) != 0))
        {
            return false;
        }
    }

    return true;
}

static bool add_file(struct test_bundles *bundles, int number, const uint8_t *entry, uint8_t key,
                     const struct bundle_content *data)
{
    struct test_bundled_file *file = &bundles->files[bundles->file_count];
    uint32_t size = read_u32(entry + 200);
    uint32_t offset = read_u32(entry + 204);

    if (!read_path(file->path, entry, key))
    {
        return fail(bundles, "a path is damaged");
    }

    if (is_packed(file->path))
    {
        return fail(bundles, "a file is packed");
    }

    if ((uint64_t)offset + size > data->size)
    {
        return fail(bundles, "a file lies outside its bundle");
    }

    file->bundle = number;
    file->size = (int)size;
    file->data = data->data + offset;

    if (!is_unambiguous(bundles, file))
    {
        return fail(bundles, "a path appears twice with different content");
    }

    ++bundles->file_count;

    return true;
}

/* Checks the sizes of the directory and gives the number of entries. */
static bool read_header(const struct bundle_content *bundle, uint32_t *slot_count, uint32_t *entry_count)
{
    uint32_t length;

    if (bundle->size < BUNDLE_PROLOGUE_SIZE + BUNDLE_HEADER_SIZE || memcmp(bundle->data + 8, "BNHD", 4) != 0)
    {
        return false;
    }

    length = read_u32_be(bundle->data + 12);
    *slot_count = read_u32(bundle->data + BUNDLE_PROLOGUE_SIZE + 6);
    *entry_count = read_u32(bundle->data + BUNDLE_PROLOGUE_SIZE + 10);

    return *slot_count <= BUNDLE_MAX_SLOTS && *entry_count <= BUNDLE_MAX_ENTRIES &&
           length == BUNDLE_HEADER_SIZE + 2 * *slot_count + BUNDLE_ENTRY_SIZE * *entry_count &&
           length <= bundle->size - BUNDLE_PROLOGUE_SIZE;
}

/* Finds the data of a bundle: behind its own directory or in the bundle of the same name in DATA. */
static bool find_data(struct test_bundles *bundles, const char *const *folders, int folder_count, const char *name,
                      const struct bundle_content *bundle, struct bundle_content *data)
{
    size_t directory_end = BUNDLE_PROLOGUE_SIZE + (size_t)read_u32_be(bundle->data + 12);
    struct bundle_content source = *bundle;

    if (bundle->size == directory_end)
    {
        char path[32];
        FILE *file;

        snprintf(path, sizeof(path), "DATA\\%s", name);
        file = open_first(folders, folder_count, path);

        if (file == NULL)
        {
            return fail(bundles, "a bundle has no data");
        }

        read_content(bundles, file, &source);

        if (source.size < directory_end || memcmp(source.data + 8, bundle->data + 8, directory_end - 8) != 0)
        {
            return fail(bundles, "the bundle in DATA has another directory");
        }
    }

    if (source.size < directory_end + BUNDLE_DATA_HEADER_SIZE || memcmp(source.data + directory_end, "BNDT", 4) != 0)
    {
        return fail(bundles, "a bundle has no data");
    }

    data->data = source.data + directory_end + BUNDLE_DATA_HEADER_SIZE;
    data->size = source.size - directory_end - BUNDLE_DATA_HEADER_SIZE;

    return true;
}

static bool read_bundle(struct test_bundles *bundles, const char *const *folders, int folder_count, int number,
                        const char *name, const struct bundle_content *bundle)
{
    struct test_bundled_file *files;
    struct bundle_content data;
    const uint8_t *entries;
    uint32_t slot_count;
    uint32_t entry_count;
    uint32_t i;

    if (!read_header(bundle, &slot_count, &entry_count))
    {
        return fail(bundles, "the directory of a bundle is damaged");
    }

    if (!find_data(bundles, folders, folder_count, name, bundle, &data))
    {
        return false;
    }

    files = realloc(bundles->files, (bundles->file_count + entry_count + 1) * sizeof(*files));

    if (files == NULL)
    {
        return fail(bundles, "no memory");
    }

    bundles->files = files;
    ++bundles->bundle_count;
    entries = bundle->data + BUNDLE_PROLOGUE_SIZE + BUNDLE_HEADER_SIZE + 2 * slot_count;

    for (i = 0; i < entry_count; ++i)
    {
        uint8_t key = bundle->data[BUNDLE_PROLOGUE_SIZE + 14];

        if (!add_file(bundles, number, entries + i * BUNDLE_ENTRY_SIZE, key, &data))
        {
            return false;
        }
    }

    return true;
}

bool test_bundles_Open(struct test_bundles *bundles, const char *const *folders, int folder_count)
{
    struct bundle_content bundle;
    char name[16];
    FILE *file;
    int i;

    memset(bundles, 0, sizeof(*bundles));

    for (i = 0; i < TEST_BUNDLES_MAX; ++i)
    {
        snprintf(name, sizeof(name), "BUNDLE.%03d", i);
        file = open_first(folders, folder_count, name);

        if (file == NULL)
        {
            break;
        }

        read_content(bundles, file, &bundle);

        if (bundle.size < 4 || memcmp(bundle.data, "BUND", 4) != 0)
        {
            ++bundles->invalid_count;
        }
        else if (!read_bundle(bundles, folders, folder_count, i, name, &bundle))
        {
            return false;
        }
    }

    return bundles->bundle_count > 0 || fail(bundles, "there is no bundle");
}

void test_bundles_Close(struct test_bundles *bundles)
{
    int i;

    for (i = 0; i < bundles->content_count; ++i)
    {
        free(bundles->contents[i]);
    }

    free(bundles->files);
    memset(bundles, 0, sizeof(*bundles));
}
