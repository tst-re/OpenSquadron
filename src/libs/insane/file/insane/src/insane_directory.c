/**
 * @file insane_directory.c
 * @brief INSANE Directory module -- virtual directory operations
 *        over Win32 / CRT primitives. Closes out milestone 5.
 *
 * Original source file: directory.c.
 *
 * Registers @c LECMODULE=insane_directory +
 * @c DIRECTORY=insane_directory. Startup resolves @c FILE.io (the
 * top-level FILE service from 5.6 StdFile via config alias).
 *
 * Faithful-port quirks preserved verbatim:
 *   - @c FileExists and @c FindFiles leak Win32 @c HANDLE (never
 *     call @c FindClose). Observable only at very high call
 *     frequency.
 *   - Vtable slot 7 @c Delete_520C76 is the module function
 *     @c directory_Delete_520C76, a wrapper over the CRT @c remove.
 *   - Slot 8 of @c directory_vtable is a NULL reserved slot.
 *   - @c SetDrive writes @c 1 into @c *outResult unconditionally
 *     (before calling @c _chdrive). Preserved verbatim.
 *   - @c insane_Directory_708604 starts as @c NULL (zero-initialised
 *     storage past the raw end of .data) until LecShare BatchSubscribe
 *     binds it.
 *   - MSVC 6 per-function literal pool: 2x
 *     "LECMODULE=insane_directory" (0x635074, 0x6350C8), 2x
 *     "DIRECTORY=insane_directory" (0x635090, 0x6350AC); 2x
 *     single-backslash path separator (0x635128, 0x63512C -- the decompiler
 *     D2 applied during 5.7 recon corrected both from empty string
 *     to "\\"). Folded.
 *   - @c ResolvePath's path-separator literal @c asc_63512C was
 *     declared @c char[] = "" in the pre-5.7 decompiler export. D2 retype
 *     to @c char[2] = "\\" applied during 5.7 recon; port mirrors.
 */

/* WIN32_LEAN_AND_MEAN supplied via project-level defines. */
#include <windows.h>

#include <direct.h>   /* _chdrive, _getdrive, _getcwd */
#include <stdio.h>    /* rename, remove, sprintf */
#include <string.h>

#include "insane/directory.h"
#include "internal/insane_directory_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_DIRECTORY[]  = "LECMODULE=insane_directory";
static char DIRECTORY_INSANE_DIRECTORY[]  = "DIRECTORY=insane_directory";

static char FILE_IO[]                     = "FILE.io";

static const char DIRECTORY_MODULE_CANNOT_ALLOCATE_FILE_SERVICES[] =
    "Directory Module: Cannot allocate file services.";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct insane_filio_vtable *directory_FileService_6B90C8;
struct lec_share           *directory_Share_6B90CC;
void                       *directory_Config_6B90D0;

/** Backslash path separator. The decompiler recovered as empty string pre-5.7;
 *  D2 applied. */
char directory_asc_635128[2] = "\\";
char directory_asc_63512C[2] = "\\";

/** Canonical app-wide DIRECTORY service pointer; NULL until LecShare
 *  BatchSubscribe binds it at runtime. */
struct directory_vtable *insane_Directory_708604 = NULL;

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/** Original: directory_ModuleVtable (directory.c @ 0x635040). */
struct lec_module_vtable directory_ModuleVtable_635040 = {
    &directory_InitDirectoryModule_520B50,
    &directory_Shutdown_520B91,
    &directory_Startup_520BB7,
    (void (__cdecl *)(void))&directory_Cleanup_520BF9
};

/** Original: directory_DirectoryVtable (directory.c @ 0x635050).
 *  9 slots; slot 7 is directory_Delete_520C76, slot 8 NULL. */
struct directory_vtable directory_DirectoryVtable_635050 = {
    &directory_FindFiles_520C87,
    &directory_GetCwd_520DF7,
    &directory_GetParentDir_520E7D,
    &directory_ResolvePath_520F09,
    &directory_ListDrives_5210A1,
    &directory_FileExists_520C39,
    &directory_Rename_520C61,
    &directory_Delete_520C76,
    NULL
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl directory_InitDirectoryModule_520B50(struct lec_share *share, void *param) {
    directory_Share_6B90CC = share;
    directory_Config_6B90D0 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_DIRECTORY, &directory_ModuleVtable_635040);
    directory_Share_6B90CC->RegisterService_50BB16(DIRECTORY_INSANE_DIRECTORY,
                                                   &directory_DirectoryVtable_635050);
    return 0;
}

int directory_Shutdown_520B91(void) {
    directory_Share_6B90CC->UnregisterService_50BBDE(DIRECTORY_INSANE_DIRECTORY);
    return directory_Share_6B90CC->UnregisterService_50BBDE(LECMODULE_INSANE_DIRECTORY);
}

int directory_Startup_520BB7(void) {
    directory_FileService_6B90C8 = (struct insane_filio_vtable *)
        directory_Share_6B90CC->GetService_50BC78(FILE_IO, directory_Config_6B90D0);
    if (directory_FileService_6B90C8) {
        return 0;
    }
    directory_Share_6B90CC->Printf_50C66C(DIRECTORY_MODULE_CANNOT_ALLOCATE_FILE_SERVICES);
    return -1;
}

int directory_Cleanup_520BF9(void) {
    return directory_Share_6B90CC->ReleaseService_50BDBD(directory_FileService_6B90C8);
}

/* ------------------------------------------------------------------ */
/*  Drive helpers (internal).                                          */
/* ------------------------------------------------------------------ */

int __cdecl directory_SetDrive_520C10(int drive, int *outResult) {
    int result = _chdrive(drive);
    *outResult = 1;   /* stored whatever _chdrive returned */
    return result;
}

int __cdecl directory_GetDrive_520C2A(int *outDrive) {
    int result = _getdrive();
    *outDrive = result;
    return result;
}

/* ------------------------------------------------------------------ */
/*  FileExists / Rename.                                               */
/* ------------------------------------------------------------------ */

BOOL __cdecl directory_FileExists_520C39(LPCSTR path) {
    WIN32_FIND_DATAA findData;
    /* No FindClose -- leak preserved from binary. */
    return (char *)FindFirstFileA(path, &findData) + 1 != 0;
}

int __cdecl directory_Rename_520C61(char *oldFilename, char *newFilename) {
    return rename(oldFilename, newFilename);
}

int __cdecl directory_Delete_520C76(const char *path) {
    return remove(path);
}

/* ------------------------------------------------------------------ */
/*  FindFiles -- 2-pass enumeration.                                   */
/* ------------------------------------------------------------------ */

int __cdecl directory_FindFiles_520C87(const char *basePath, void *outList, int maxEntries,
                                        const char *pattern, char flags) {
    CHAR             searchPath[268];
    HANDLE           hFind;
    WIN32_FIND_DATAA findData;
    int              count = 0;
    char            *dst;

    sprintf(searchPath, "%s%s", basePath, pattern);

    if ((flags & 1) == 0) {
        hFind = FindFirstFileA(searchPath, &findData);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if ((findData.dwFileAttributes & 0x10) != 0
                    && findData.cFileName[0] != '.') {
                    dst = (char *)outList + 64 * count++;
                    strncpy(dst, findData.cFileName, 0x40u);
                }
            } while (FindNextFileA(hFind, &findData) && count < maxEntries);
            /* No FindClose -- leak preserved. */
        }
    }
    if ((flags & 2) == 0 && count < maxEntries) {
        hFind = FindFirstFileA(searchPath, &findData);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if ((findData.dwFileAttributes & 0x10) == 0) {
                    dst = (char *)outList + 64 * count++;
                    strncpy(dst, findData.cFileName, 0x40u);
                }
            } while (FindNextFileA(hFind, &findData) && count < maxEntries);
            /* No FindClose -- leak preserved. */
        }
    }
    return count;
}

/* ------------------------------------------------------------------ */
/*  Path manipulation.                                                 */
/* ------------------------------------------------------------------ */

BOOL __cdecl directory_GetCwd_520DF7(char *buffer, int bufSize) {
    char   *cwd = _getcwd(buffer, bufSize);
    BOOL    failed = cwd == NULL;
    int     len;

    if (cwd) {
        len = (int)strlen(buffer);
        if (len) {
            if (len < bufSize
                && buffer[len - 1] != ':'
                && buffer[len - 1] != '\\'
                && buffer[len - 1] != '/') {
                strcat(buffer, directory_asc_635128);
            }
        }
    }
    return failed;
}

int __cdecl directory_GetParentDir_520E7D(char *outBuffer, char *path) {
    int len = (int)strlen(path);
    if (len < 3 || path[len - 2] == ':' || path[len - 1] != '\\') {
        return -1;
    }
    do {
        --len;
    } while (len && path[len - 1] != '\\' && path[len - 1] != ':');
    strncpy(outBuffer, path, (size_t)len);
    outBuffer[len] = 0;
    return 0;
}

int __cdecl directory_ResolvePath_520F09(char *outPath, char *basePath, char *relativePath, int bufSize) {
    int   driveLetter;
    int   savedDrive;
    int   outResult;
    char *nameEnd;

    if (strlen(relativePath) >= 2 && relativePath[1] == ':') {
        directory_GetDrive_520C2A(&savedDrive);
        /* Uppercase the drive letter then subtract 'A' - 1 for the
         * 1-based drive number expected by _chdrive. */
        if (relativePath[0] < 'a' || relativePath[0] > 'z') {
            driveLetter = relativePath[0];
        } else {
            driveLetter = relativePath[0] - 32;
        }
        directory_SetDrive_520C10(driveLetter - 'A' + 1, &outResult);
        directory_GetCwd_520DF7(outPath, bufSize);
        directory_SetDrive_520C10(savedDrive, &outResult);
        relativePath += 2;
    } else if (outPath != basePath) {
        strcpy(outPath, basePath);
    }

    if (*relativePath == '\\' && relativePath[1] != '\\') {
        outPath[2] = '\\';
        outPath[3] = 0;
        ++relativePath;
    }

    while (*relativePath) {
        for (nameEnd = relativePath;
             *nameEnd && *nameEnd != '\\';
             ++nameEnd) {
            ;
        }
        if (*relativePath == '.' && relativePath[1] == '.') {
            directory_GetParentDir_520E7D(outPath, outPath);
        } else if (*relativePath != '.') {
            strncat(outPath, relativePath, (size_t)(nameEnd - relativePath));
            strcat(outPath, directory_asc_63512C);
        }
        if (!*nameEnd) {
            break;
        }
        relativePath = nameEnd + 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Drive enumeration.                                                 */
/* ------------------------------------------------------------------ */

int __cdecl directory_ListDrives_5210A1(struct directory_drive_entry *outList, int maxEntries) {
    UINT  driveType;
    int   count = 0;
    int   letter;
    CHAR  rootPath[4];

    for (letter = 'A'; letter <= 'Z'; ++letter) {
        sprintf(rootPath, "%c:\\", letter);
        driveType = GetDriveTypeA(rootPath);
        if ((driveType == DRIVE_FIXED
             || driveType == DRIVE_REMOTE
             || driveType == DRIVE_CDROM
             || driveType == DRIVE_REMOVABLE)
            && count < maxEntries) {
            outList[count].letter = (char)letter;
            outList[count].colon  = ':';
            outList[count].name[0] = 0;
            ++count;
        }
    }
    return count;
}
