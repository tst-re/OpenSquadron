#pragma once

/**
 * @file mods.h
 * @brief Files of mods that take the place of files in `DATA.DAT` and in the BUNDLE files, or add new ones, and the
 *        string table of the menu.
 *
 * Namespace prefix: mods_
 *
 * @ref mods_Start reads the file `mods.txt`, which names the active mods, and lists their files once. After that
 * @ref mods_OpenFile tells which file of which mod stands for a path of an archive. The list does not change until
 * @ref mods_Stop. A path that is asked for is only compared with the list and never made into the name of a file.
 *
 * Threads: start and stop run while no other thread uses the module. All other functions can be called from any thread
 * and take no locks. One open file can be read from several threads; it is closed when none of them uses it any more.
 *
 * The rules for the folders and the messages are in docs/architecture/engine/mods.md.
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief The archive that a path belongs to. */
enum mods_archive
{
    MODS_ARCHIVE_DAT,    /**< `DATA.DAT`: package and path with slashes, `level/lv_0/dat`. */
    MODS_ARCHIVE_BUNDLE, /**< The BUNDLE files: path with a backslash at the start, in upper case. */
    MODS_ARCHIVE_NONE    /**< No archive: a file in the folder of the game. Only @ref MODS_LANGUAGE_TABLE. */
};

/** @brief The string table of the menu, the only file that a mod can have for @ref MODS_ARCHIVE_NONE. */
#define MODS_LANGUAGE_TABLE "language.tab"

/** @brief An open file of a mod. */
struct mods_file;

/**
 * @brief Read `mods.txt` and list the files of the active mods.
 * @param folder The folder that holds `mods.txt` and the folders of the mods, in the ANSI code page. A relative path
 *        counts from the current folder at the time of the call.
 * @return true when at least one mod file is in the list. false when there is none; then nothing has to be stopped.
 *         Also false (logged) when a list is there already: it stays as it is.
 * @details Everything that is left out is logged. Without memory for the whole list no mod is used.
 */
bool mods_Start(const char *folder);

/**
 * @brief Forget all mods.
 * @details Without a list it does nothing. Files that are open stay usable and have to be closed as before.
 */
void mods_Stop(void);

/**
 * @brief Open the file that stands for a path of an archive.
 * @param archive The archive.
 * @param package Name of the package for @ref MODS_ARCHIVE_DAT, one name without a slash. The function joins it with
 *        the path. Not used for the others.
 * @param path The path as the archive spells it. Names match exactly, case included.
 * @return The file, for @ref mods_CloseFile. NULL when no active mod has it, and before the start and after the stop.
 *         Also NULL for a path that is NULL or has more than 259 characters with the package, and for a package that is
 *         NULL, empty or has a slash.
 * @details Asks the mods in their order. A file that cannot be opened or no longer has the size from the start is
 *          skipped, and the next mod is asked. This and a file that differs from the path only in case are logged once
 *          for each file, and so is the first time a file is opened that is not for `DATA.DAT`. While the file is open,
 *          other programs can read it but not write, rename or delete it.
 */
struct mods_file *mods_OpenFile(enum mods_archive archive, const char *package, const char *path);

/**
 * @brief Size of an open file.
 * @param file The file.
 * @return Size in bytes, 0 or more. It does not change while the file is open.
 */
int mods_GetFileSize(const struct mods_file *file);

/**
 * @brief Name of the mod that an open file belongs to.
 * @param file The file.
 * @return The name of its folder, valid until the file is closed.
 */
const char *mods_GetFileMod(const struct mods_file *file);

/**
 * @brief Read a part of an open file.
 * @param file The file.
 * @param offset First byte, from the start of the file.
 * @param size Number of bytes.
 * @param [out] buffer Receives @p size bytes. It can be NULL when @p size is 0.
 * @return true when all bytes were read. false when the range is not inside the file or the disk reports an error.
 *         Only the error is logged, once for each open file. The buffer may then be filled in part.
 */
bool mods_ReadFile(struct mods_file *file, int offset, int size, void *buffer);

/**
 * @brief Close a file.
 * @param file The file, or NULL.
 */
void mods_CloseFile(struct mods_file *file);

#ifdef __cplusplus
}
#endif
