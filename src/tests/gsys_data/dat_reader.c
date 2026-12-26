/**
 * @file dat_reader.c
 * @brief Reads DATA.HDR and DATA.DAT for a test (see dat_reader.h).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dat_reader.h"

/* The numbers of the format are written here again, so that a change of the engine's headers does not reach them. */
#define DAT_ENTRY_SIZE 32
#define DAT_NAME_SIZE 16
#define DAT_FLAG_SECOND_SIZE 0x04
#define DAT_FLAG_DIRECTORY 0x80
#define DAT_NO_SECOND_SIZE 0xFFFFFFFFu

/* A package while its directory is read. */
struct dat_package
{
    int index;
    uint32_t offset;
    const uint8_t *directory;
};

static uint32_t read_u32(const uint8_t *data)
{
    return data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

static bool fail(struct test_dat_archive *archive, const char *error)
{
    archive->error = error;
    return false;
}

static uint8_t *read_file(const char *folder, const char *name, size_t *size)
{
    char path[1024];
    FILE *file;
    uint8_t *data = NULL;
    long length;

    snprintf(path, sizeof(path), "%s\\%s", folder, name);

    if (fopen_s(&file, path, "rb") != 0)
    {
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) == 0 && (length = ftell(file)) > 0 && fseek(file, 0, SEEK_SET) == 0)
    {
        data = malloc((size_t)length);
        *size = (size_t)length;
    }

    if (data != NULL && fread(data, 1, *size, file) != *size)
    {
        free(data);
        data = NULL;
    }

    fclose(file);

    return data;
}

/* The bytes at an offset of a package, or NULL when they are not all in the archive. */
static const uint8_t *package_data(const struct test_dat_archive *archive, uint32_t package_offset, uint32_t offset,
                                   uint32_t size)
{
    uint64_t start = (uint64_t)package_offset + offset;

    return start + size <= archive->data_size ? archive->data + start : NULL;
}

/* A name of at most 16 bytes; a full field has no terminator. */
static bool copy_name(char *name, const uint8_t *field)
{
    memcpy(name, field, DAT_NAME_SIZE);
    name[DAT_NAME_SIZE] = '\0';

    return name[0] != '\0' && strchr(name, '/') == NULL;
}

static bool add_file(struct test_dat_archive *archive, const struct dat_package *package, const uint8_t *entry,
                     const char *path)
{
    struct test_dat_file *file = &archive->files[archive->file_count];
    uint32_t second_size = read_u32(entry + 8);
    uint32_t size = read_u32(entry + 4);

    if ((entry[12] & DAT_FLAG_SECOND_SIZE) != 0)
    {
        size = second_size;
    }
    else if (second_size != DAT_NO_SECOND_SIZE)
    {
        return fail(archive, "a file is packed");
    }

    file->data = package_data(archive, package->offset, read_u32(entry), size);

    if (file->data == NULL)
    {
        return fail(archive, "a file lies outside the archive");
    }

    file->package = package->index;
    file->size = (int)size;
    snprintf(file->path, sizeof(file->path), "%s", path);
    ++archive->file_count;

    return true;
}

/* Lists the entries from first to end, the content of one directory. The folder ends with a slash or is empty. */
static bool read_level(struct test_dat_archive *archive, const struct dat_package *package, uint32_t first,
                       uint32_t end, const char *folder)
{
    char name[DAT_NAME_SIZE + 1];
    char path[TEST_DAT_PATH_CAPACITY];

    while (first < end)
    {
        const uint8_t *entry = package->directory + first * DAT_ENTRY_SIZE;
        bool is_directory = (entry[12] & DAT_FLAG_DIRECTORY) != 0;
        uint32_t span = 1;
        int length;

        if (!copy_name(name, entry + 16))
        {
            return fail(archive, "a name is empty or has a slash");
        }

        length = snprintf(path, sizeof(path), "%s%s%s", folder, name, is_directory ? "/" : "");

        if (length < 0 || length >= (int)sizeof(path))
        {
            return fail(archive, "a path is too long");
        }

        if (is_directory)
        {
            uint32_t subtree_bytes = entry[14] | (uint32_t)entry[15] << 8;

            span = subtree_bytes / DAT_ENTRY_SIZE;

            if (span == 0 || subtree_bytes % DAT_ENTRY_SIZE != 0 || span > end - first)
            {
                return fail(archive, "a directory has a wrong size");
            }

            if (!read_level(archive, package, first + 1, first + span, path))
            {
                return false;
            }
        }
        else if (!add_file(archive, package, entry, path))
        {
            return false;
        }

        first += span;
    }

    return true;
}

static bool read_package(struct test_dat_archive *archive, const uint8_t *dictionary_entry)
{
    struct dat_package package;
    struct test_dat_file *files;
    const uint8_t *header;
    uint32_t directory_size;
    uint32_t entry_count;

    package.index = archive->package_count;
    package.offset = read_u32(dictionary_entry + 28);

    if (!copy_name(archive->packages[package.index], dictionary_entry))
    {
        return fail(archive, "a package has no name");
    }

    header = package_data(archive, package.offset, 0, 8);

    if (header == NULL)
    {
        return fail(archive, "a package lies outside the archive");
    }

    directory_size = read_u32(header + 4) & 0x7FFFFFFF;
    package.directory = package_data(archive, package.offset, read_u32(header), directory_size);

    if (package.directory == NULL || directory_size % DAT_ENTRY_SIZE != 0)
    {
        return fail(archive, "the directory of a package has a wrong size or place");
    }

    entry_count = directory_size / DAT_ENTRY_SIZE;

    if (entry_count >= SIZE_MAX / sizeof(*files) - (size_t)archive->file_count)
    {
        return fail(archive, "no memory");
    }

    files = realloc(archive->files, (archive->file_count + entry_count + 1) * sizeof(*files));

    if (files == NULL)
    {
        return fail(archive, "no memory");
    }

    archive->files = files;
    ++archive->package_count;

    return read_level(archive, &package, 0, entry_count, "");
}

static bool has_repeated_path(const struct test_dat_archive *archive)
{
    int i;
    int j;

    for (i = 1; i < archive->file_count; ++i)
    {
        for (j = 0; j < i; ++j)
        {
            if (strcmp(archive->files[i].path, archive->files[j].path) == 0)
            {
                return true;
            }
        }
    }

    return false;
}

static bool read_archive(struct test_dat_archive *archive)
{
    size_t offset;

    if (archive->dictionary_size % DAT_ENTRY_SIZE != 0)
    {
        return fail(archive, "data.hdr has a wrong size");
    }

    if (archive->dictionary_size / DAT_ENTRY_SIZE > TEST_DAT_MAX_PACKAGES)
    {
        return fail(archive, "there are more packages than the engine can hold");
    }

    for (offset = 0; offset < archive->dictionary_size; offset += DAT_ENTRY_SIZE)
    {
        if (!read_package(archive, archive->dictionary + offset))
        {
            return false;
        }
    }

    /* The engine finds only the first of two equal paths. */
    if (has_repeated_path(archive))
    {
        return fail(archive, "a path appears twice");
    }

    return true;
}

static uint8_t *copy_bytes(const void *data, size_t size)
{
    uint8_t *copy = size > 0 ? malloc(size) : NULL;

    if (copy != NULL)
    {
        memcpy(copy, data, size);
    }

    return copy;
}

bool test_dat_Parse(struct test_dat_archive *archive, const void *dictionary, size_t dictionary_size, const void *data,
                    size_t data_size)
{
    memset(archive, 0, sizeof(*archive));
    archive->dictionary = copy_bytes(dictionary, dictionary_size);
    archive->dictionary_size = dictionary_size;
    archive->data = copy_bytes(data, data_size);
    archive->data_size = data_size;

    if (archive->dictionary == NULL || archive->data == NULL)
    {
        return fail(archive, "data.hdr or data.dat is empty");
    }

    return read_archive(archive);
}

bool test_dat_Open(struct test_dat_archive *archive, const char *folder)
{
    memset(archive, 0, sizeof(*archive));
    archive->dictionary = read_file(folder, "data.hdr", &archive->dictionary_size);
    archive->data = read_file(folder, "data.dat", &archive->data_size);

    if (archive->dictionary == NULL || archive->data == NULL)
    {
        return fail(archive, "data.hdr or data.dat cannot be read");
    }

    return read_archive(archive);
}

void test_dat_Close(struct test_dat_archive *archive)
{
    free(archive->dictionary);
    free(archive->data);
    free(archive->files);
    memset(archive, 0, sizeof(*archive));
}
