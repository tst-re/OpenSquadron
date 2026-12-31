#pragma once

/**
 * @file mods_internal.h
 * @brief What the files of the library share: the text of `mods.txt`, the list of files and names on the disk.
 */

#include <stdbool.h>
#include <stddef.h>

#include "mods/mods.h"

/** Size of a buffer for a path in an archive, with its end. For `DATA.DAT` the package is part of the path. */
#define MODS_PATH_SIZE 260

/** Size of a buffer for one name of a file or folder, with its end. */
#define MODS_NAME_SIZE 260

/** @brief Messages about a file that were logged already, as bits. */
enum mods_report
{
    MODS_REPORT_CASE = 0x01, /**< It differs from a path that was asked for only in case. */
    MODS_REPORT_OPEN = 0x02, /**< It could not be opened or has another size. */
    MODS_REPORT_USED = 0x04  /**< It was opened. Not used for files of `DATA.DAT`. */
};

/** @brief A file of a mod. */
struct mods_entry
{
    char *path; /**< As the archive spells it; for `DATA.DAT` with the package in front. */
    enum mods_archive archive;
    int mod; /**< Index in the names of the mods. */
    int size;
    volatile long reports; /**< Bits of @ref mods_report. The only field that changes after the start. */
};

/** @brief All files of the active mods. */
struct mods_list
{
    wchar_t *root; /**< Full path of the folder with the mods, without a backslash at the end. */
    char **mods;   /**< Names of the active mods; the first has the highest priority. */
    int modCount;
    struct mods_entry *entries;
    int entryCount;
    int entryCapacity;
};

/* ------------------------------------------------------------------ */
/*  mods_text.c                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Read `mods.txt`.
 * @param root Full path of the folder with the mods.
 * @param folder The same folder as the caller named it, for the log.
 * @return The text, for free. NULL (logged) when there is no usable file.
 */
char *mods_LoadText(const wchar_t *root, const char *folder);

/**
 * @brief Take the next name from the text of `mods.txt`.
 * @param [in,out] cursor Rest of the text. The text is changed.
 * @return The name without the spaces around it, or NULL at the end. Comments and empty lines are left out.
 */
char *mods_NextName(char **cursor);

/* ------------------------------------------------------------------ */
/*  mods_list.c                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Build the list and log it.
 * @param [out] list The list. All fields are 0 before the call.
 * @param folder The folder with the mods.
 * @return false when there are no mods (logged). The list has to be freed in both cases.
 */
bool mods_BuildList(struct mods_list *list, const char *folder);

/**
 * @brief Free all memory of a list and set its fields to 0.
 * @param list The list. One without memory is allowed.
 */
void mods_FreeList(struct mods_list *list);

/**
 * @brief Look for a path without regard to case.
 * @param list The list.
 * @param archive The archive.
 * @param path Path in the archive; for `DATA.DAT` with the package in front.
 * @return Index of the first file with this path. Without one the place where it would be, up to the number of files.
 */
int mods_FindEntry(const struct mods_list *list, enum mods_archive archive, const char *path);

/**
 * @brief Tell whether a file has a path, without regard to case.
 * @param entry The file.
 * @param archive The archive.
 * @param path Path in the archive; for `DATA.DAT` with the package in front.
 * @return true when archive and path are the same.
 */
bool mods_IsSamePath(const struct mods_entry *entry, enum mods_archive archive, const char *path);

/* ------------------------------------------------------------------ */
/*  mods_disk.c                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Name of an archive in the messages.
 * @param archive The archive.
 * @return `dat` or `bundle`, which are also the names of the folders in a mod; `file` for @ref MODS_ARCHIVE_NONE, which
 *         has no folder.
 */
const char *mods_ArchiveName(enum mods_archive archive);

/**
 * @brief Full path of a folder in the form that makes Windows take all names as they are.
 * @param folder The folder, in the ANSI code page.
 * @return The path without a backslash at the end, for free. NULL without memory or for a path Windows refuses.
 */
wchar_t *mods_GetFullPath(const char *folder);

/**
 * @brief Join two parts of a path on the disk with a backslash.
 * @param base Full path of a folder.
 * @param name What comes behind it, in ASCII. Slashes become backslashes.
 * @return The path, for free. NULL without memory.
 */
wchar_t *mods_JoinDiskPath(const wchar_t *base, const char *name);

/**
 * @brief Path on the disk of a file or folder of a mod.
 * @param root Full path of the folder with the mods.
 * @param mod Name of the mod.
 * @param archive The archive.
 * @param path Path in the archive; empty for the folder of the archive. Never empty for @ref MODS_ARCHIVE_NONE.
 * @return The path, for free. NULL without memory.
 */
wchar_t *mods_GetDiskPath(const wchar_t *root, const char *mod, enum mods_archive archive, const char *path);
