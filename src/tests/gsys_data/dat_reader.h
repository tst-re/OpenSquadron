#pragma once

/**
 * @file dat_reader.h
 * @brief Reads DATA.HDR and DATA.DAT for a test, without the code and the types of gsys.
 *
 * The reader follows docs/formats/dat-hdr.md. It lists the files of the archive, where the engine looks one up by its
 * path. An error in the engine therefore does not repeat here.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Number of packages the engine can hold at a time. */
#define TEST_DAT_MAX_PACKAGES 4

/** Room for a path with its terminator; the engine takes no longer one. */
#define TEST_DAT_PATH_CAPACITY 255

/** A file of the archive. */
struct test_dat_file
{
    int package;                       /**< Index into test_dat_archive.packages. */
    int size;                          /**< Size in bytes. */
    const uint8_t *data;               /**< Content, inside test_dat_archive.data. */
    char path[TEST_DAT_PATH_CAPACITY]; /**< Path in the package, with slashes. */
};

/** An archive in memory. */
struct test_dat_archive
{
    uint8_t *dictionary; /**< Content of DATA.HDR. */
    size_t dictionary_size;
    uint8_t *data; /**< Content of DATA.DAT. */
    size_t data_size;
    int package_count;
    char packages[TEST_DAT_MAX_PACKAGES][17]; /**< Names, in the order of DATA.HDR. */
    int file_count;
    struct test_dat_file *files; /**< All files, package by package in the order of the directory. */
    const char *error;           /**< Why the archive was refused. */
};

/**
 * @brief Lists the files of an archive in memory.
 * @param archive Receives the archive; free it with test_dat_Close, also after a failure.
 * @param dictionary Content of DATA.HDR; it is copied.
 * @param dictionary_size Size in bytes.
 * @param data Content of DATA.DAT; it is copied.
 * @param data_size Size in bytes.
 * @return false when the archive is empty or damaged, a file is packed, a path appears twice or there are more packages
 *         than the engine can hold; archive->error then says why.
 */
bool test_dat_Parse(struct test_dat_archive *archive, const void *dictionary, size_t dictionary_size, const void *data,
                    size_t data_size);

/**
 * @brief Reads an archive from its files and lists the files in it.
 * @param archive Receives the archive; free it with test_dat_Close, also after a failure.
 * @param folder The folder of data.hdr and data.dat.
 * @return false when a file cannot be read, and as test_dat_Parse; archive->error then says why.
 */
bool test_dat_Open(struct test_dat_archive *archive, const char *folder);

/**
 * @brief Frees an archive.
 * @param archive The archive, filled by test_dat_Parse or test_dat_Open, or zeroed.
 */
void test_dat_Close(struct test_dat_archive *archive);
