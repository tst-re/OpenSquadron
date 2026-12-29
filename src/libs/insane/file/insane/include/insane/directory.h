#pragma once

/**
 * @file directory.h
 * @brief The module directory: lists folders and drives, resolves paths, and renames and deletes files on the disk.
 *
 * It publishes the service @c DIRECTORY=insane_directory. All functions work on the disk; files in the bundles are not
 * seen. The paths are ANSI strings.
 *
 * @see docs/architecture/insane/filio.md
 */

#include "insane/filio.h"
#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#include <windef.h> /* BOOL, LPCSTR */

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/** Bytes of a name in the list of @ref directory_FindFiles_520C87, with its 0. */
#define DIRECTORY_NAME_SIZE 64

/** @brief What @ref directory_FindFiles_520C87 leaves out. */
enum directory_find_flag
{
    DIRECTORY_SKIP_FOLDERS = 1,
    DIRECTORY_SKIP_FILES = 2,
};

/** @brief A drive in the list of @ref directory_ListDrives_5210A1. */
struct directory_drive_entry
{
    char letter;   /**< 'A' to 'Z'. */
    char colon;    /**< Always ':'. */
    char name[28]; /**< Always an empty string. */
};

/** @brief The functions of the service @c DIRECTORY. They are described at their declarations below. */
struct directory_vtable
{
    int(__cdecl *FindFiles_520C87)(const char *basePath, void *outList, int maxEntries, const char *pattern,
                                   char flags);
    BOOL(__cdecl *GetCwd_520DF7)(char *buffer, int bufSize);
    int(__cdecl *GetParentDir_520E7D)(char *outBuffer, char *path);
    int(__cdecl *ResolvePath_520F09)(char *outPath, char *basePath, char *relativePath, int bufSize);
    int(__cdecl *ListDrives_5210A1)(struct directory_drive_entry *outList, int maxEntries);
    BOOL(__cdecl *FileExists_520C39)(LPCSTR path);
    int(__cdecl *Rename_520C61)(char *oldFilename, char *newFilename);
    int(__cdecl *Delete_520C76)(const char *path);
    void *reserved; /**< Always NULL. */
};

/* ------------------------------------------------------------------ */
/*  Functions                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the module and its service.
 * @param share The service table; kept.
 * @param param Configuration for the lookup of the FILE service; kept. The one of the game has no effect.
 * @return 0.
 */
int __cdecl directory_InitDirectoryModule_520B50(struct lec_share *share, void *param);

/**
 * @brief Unregisters the module and its service.
 * @return The result of the last call of the service table.
 */
int directory_Shutdown_520B91(void);

/**
 * @brief Looks up the FILE service. No function of the module uses it.
 * @return 0, or -1 when there is none.
 */
int directory_Startup_520BB7(void);

/**
 * @brief Releases the FILE service.
 * @return The result of the service table.
 */
int directory_Cleanup_520BF9(void);

/**
 * @brief Makes a drive the current one.
 * @param drive 1 for A, 2 for B and so on.
 * @param outResult Receives 1, also on an error.
 * @return 0, or -1 on an error.
 */
int __cdecl directory_SetDrive_520C10(int drive, int *outResult);

/**
 * @brief Gives the current drive.
 * @param outDrive Receives 1 for A, 2 for B and so on.
 * @return The same number.
 */
int __cdecl directory_GetDrive_520C2A(int *outDrive);

/**
 * @brief Tells whether something matches a path: a file, a folder, or a pattern with * or ?.
 * @param path Path without a backslash at its end.
 * @return TRUE or FALSE.
 */
BOOL __cdecl directory_FileExists_520C39(LPCSTR path);

/**
 * @brief Renames or moves a file or a folder.
 * @param oldFilename Its path.
 * @param newFilename The new path. Nothing may exist there.
 * @return 0, or another value on an error.
 */
int __cdecl directory_Rename_520C61(char *oldFilename, char *newFilename);

/**
 * @brief Deletes a file. Folders and files that are read only stay.
 * @param path Path of the file.
 * @return 0, or -1 on an error.
 */
int __cdecl directory_Delete_520C76(const char *path);

/**
 * @brief Lists the folders and files that match a pattern.
 *
 * The folders come first. Those whose name starts with a dot are left out. Names of @ref DIRECTORY_NAME_SIZE
 * characters or more are left out as well.
 *
 * @param basePath The folder, with its backslash.
 * @param outList Receives the names, @ref DIRECTORY_NAME_SIZE bytes each.
 * @param maxEntries Names that fit in @p outList.
 * @param pattern Names to list, with * and ?. It holds for folders too.
 * @param flags Values of @ref directory_find_flag.
 * @return Number of names; 0 also when folder and pattern together have 268 characters or more.
 */
int __cdecl directory_FindFiles_520C87(const char *basePath, void *outList, int maxEntries, const char *pattern,
                                       char flags);

/**
 * @brief Gives the current folder with a backslash at its end.
 * @param buffer Receives the path; empty on an error, unchanged for a size below 1.
 * @param bufSize Its size in bytes.
 * @return 0, or 1 on an error, as when the buffer is too small.
 */
BOOL __cdecl directory_GetCwd_520DF7(char *buffer, int bufSize);

/**
 * @brief Drops the last folder of a path.
 * @param outBuffer Receives the path with a backslash at its end; as large as @p path. It may be the same buffer.
 * @param path A path with a backslash at its end.
 * @return 0, or -1 when the path is the root of a drive, has no backslash at its end, or is shorter than 3 characters.
 *         @p outBuffer is unchanged then.
 */
int __cdecl directory_GetParentDir_520E7D(char *outBuffer, char *path);

/**
 * @brief Applies a path to a folder.
 *
 * Each part of @p relativePath is a folder; ".." goes up, but not above the root of a drive. A backslash at its start
 * means the root of the drive. A drive at its start means the current folder of that drive, and @p basePath is not used.
 *
 * Parts that start with a dot are left out, and those that start with two dots count as "..". A backslash at the start
 * gives no valid path when @p basePath has no drive.
 *
 * @param outPath Receives the path with a backslash at its end;
 *                empty on an error, unchanged for a size below 1. It may be the buffer of @p basePath.
 * @param basePath The folder, with its backslash.
 * @param relativePath The path to apply.
 * @param bufSize Size of @p outPath in bytes.
 * @return 0, or -1 when the folder it starts from or the path does not fit, or when the drive is no letter.
 */
int __cdecl directory_ResolvePath_520F09(char *outPath, char *basePath, char *relativePath, int bufSize);

/**
 * @brief Lists the drives: disks, network, CD and removable drives.
 * @param outList Receives the drives in the order of their letters.
 * @param maxEntries Drives that fit in @p outList.
 * @return Number of drives.
 */
int __cdecl directory_ListDrives_5210A1(struct directory_drive_entry *outList, int maxEntries);

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable directory_ModuleVtable_635040;
extern struct directory_vtable directory_DirectoryVtable_635050;

/** @brief The FILE service. Not used. */
extern struct insane_filio_vtable *directory_FileService_6B90C8;
extern struct lec_share *directory_Share_6B90CC;
extern void *directory_Config_6B90D0;

#ifdef __cplusplus
}
#endif
