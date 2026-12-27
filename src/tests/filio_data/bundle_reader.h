#pragma once

/**
 * @file bundle_reader.h
 * @brief Reads the BUNDLE files of the game for a test, without the code and the types of the engine.
 *
 * The reader follows docs/formats/bundle.md. It lists the files of all bundles, where the engine looks one up by its
 * path. An error in the engine therefore does not repeat here.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Number of bundles the engine looks for. */
#define TEST_BUNDLES_MAX 50

/** Room for a path with its terminator: the name field of an entry. */
#define TEST_BUNDLES_PATH_CAPACITY 200

/** A file in a bundle. */
struct test_bundled_file
{
    int bundle;                            /**< Number of the bundle: 1 for BUNDLE.001. */
    int size;                              /**< Size in bytes. */
    const uint8_t *data;                   /**< Content, inside test_bundles.contents. */
    char path[TEST_BUNDLES_PATH_CAPACITY]; /**< Path as stored: full and in upper case. */
};

/** All bundles of a game, in memory. */
struct test_bundles
{
    int content_count;
    uint8_t *contents[2 * TEST_BUNDLES_MAX]; /**< The BUNDLE files that were read. */
    size_t content_sizes[2 * TEST_BUNDLES_MAX];
    int bundle_count;  /**< Number of bundles, without the files that are none. */
    int invalid_count; /**< Files with the name of a bundle that are no bundle; the engine skips them. */
    int file_count;
    struct test_bundled_file *files; /**< All files, bundle by bundle in the order of the directory. */
    const char *error;               /**< Why the bundles were refused. */
};

/**
 * @brief Reads BUNDLE.000, BUNDLE.001 and so on until one is missing, and lists the files in them.
 *
 * A bundle with a directory only gets its data from the bundle of the same name in the folder DATA.
 *
 * @param bundles Receives the bundles; free them with test_bundles_Close, also after a failure.
 * @param folders Folders to look for each file in, the first one that has it counts.
 * @param folder_count Number of folders.
 * @return false when there is no bundle, one is damaged or has no data, a file is packed, or a path appears twice with
 *         different content; bundles->error then says why.
 */
bool test_bundles_Open(struct test_bundles *bundles, const char *const *folders, int folder_count);

/**
 * @brief Frees the bundles.
 * @param bundles The bundles, filled by test_bundles_Open, or zeroed.
 */
void test_bundles_Close(struct test_bundles *bundles);
