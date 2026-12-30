#pragma once

/**
 * @file mods_test_folder.h
 * @brief A folder with mods for a test, below the temporary folder of Windows.
 */

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Makes an empty folder, test_mods_folder_<process id>.
 * @return false when it cannot be made or there is one already.
 */
bool test_mods_CreateFolder(void);

/**
 * @brief Deletes the folder with all it holds. Safe without a folder.
 * @return false when something is left, for example a file that is still open.
 */
bool test_mods_DeleteFolder(void);

/**
 * @brief Gives the path of the folder.
 * @return The path, empty without a folder.
 */
const char *test_mods_Folder(void);

/**
 * @brief Gives the path of a file or folder below it.
 * @param name The name, with slashes.
 * @return The path, valid until the next call.
 */
const char *test_mods_Path(const char *name);

/**
 * @brief Writes a file and makes the folders above it. Replaces a file that is there.
 * @param name The name, with slashes: mods.txt or <mod>/dat/<package>/<path>.
 * @param data The content.
 * @param size Its size in bytes.
 * @return true on success.
 */
bool test_mods_WriteFile(const char *name, const void *data, size_t size);
