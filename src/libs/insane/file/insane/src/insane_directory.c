/**
 * @file insane_directory.c
 * @brief The module directory: lists folders and drives, resolves paths, and renames and deletes files on the disk.
 */

#include <direct.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "insane/directory.h"
#include "internal/insane_directory_internal.h"

/* ------------------------------------------------------------------ */
/*  Names of the services.                                             */
/* ------------------------------------------------------------------ */

/* lecshare removes spaces from the names of services in place, so they are arrays. */
static char LECMODULE_INSANE_DIRECTORY[] = "LECMODULE=insane_directory";
static char DIRECTORY_INSANE_DIRECTORY[] = "DIRECTORY=insane_directory";

static const char FILE_IO[] = "FILE.io";
static const char DIRECTORY_MODULE_CANNOT_ALLOCATE_FILE_SERVICES[] = "Directory Module: Cannot allocate file services.";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct insane_filio_vtable *directory_FileService_6B90C8;
struct lec_share *directory_Share_6B90CC;
void *directory_Config_6B90D0;

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

struct lec_module_vtable directory_ModuleVtable_635040 = {
    &directory_InitDirectoryModule_520B50,
    &directory_Shutdown_520B91,
    &directory_Startup_520BB7,
    (void(__cdecl *)(void)) & directory_Cleanup_520BF9,
};

struct directory_vtable directory_DirectoryVtable_635050 = {
    &directory_FindFiles_520C87,   &directory_GetCwd_520DF7,     &directory_GetParentDir_520E7D,
    &directory_ResolvePath_520F09, &directory_ListDrives_5210A1, &directory_FileExists_520C39,
    &directory_Rename_520C61,      &directory_Delete_520C76,     NULL,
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
/*  Drive helpers.                                                     */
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
/*  FileExists, Rename, Delete.                                        */
/* ------------------------------------------------------------------ */

BOOL __cdecl directory_FileExists_520C39(LPCSTR path) {
    WIN32_FIND_DATAA findData;
    return (char *)FindFirstFileA(path, &findData) + 1 != 0;
}

int __cdecl directory_Rename_520C61(char *oldFilename, char *newFilename) {
    return rename(oldFilename, newFilename);
}

int __cdecl directory_Delete_520C76(const char *path) {
    return remove(path);
}

/* ------------------------------------------------------------------ */
/*  FindFiles.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl directory_FindFiles_520C87(const char *basePath, void *outList, int maxEntries,
                                        const char *pattern, char flags) {
    CHAR             searchPath[268];
    HANDLE           hFind;
    WIN32_FIND_DATAA findData;
    int              count = 0;
    char            *dst;

    sprintf(searchPath, "%s%s", basePath, pattern);

    if ((flags & DIRECTORY_SKIP_FOLDERS) == 0)
    {
        hFind = FindFirstFileA(searchPath, &findData);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && findData.cFileName[0] != '.')
                {
                    dst = (char *)outList + DIRECTORY_NAME_SIZE * count++;
                    strncpy(dst, findData.cFileName, DIRECTORY_NAME_SIZE);
                }
            } while (FindNextFileA(hFind, &findData) && count < maxEntries);
        }
    }
    if ((flags & DIRECTORY_SKIP_FILES) == 0 && count < maxEntries)
    {
        hFind = FindFirstFileA(searchPath, &findData);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
                {
                    dst = (char *)outList + DIRECTORY_NAME_SIZE * count++;
                    strncpy(dst, findData.cFileName, DIRECTORY_NAME_SIZE);
                }
            } while (FindNextFileA(hFind, &findData) && count < maxEntries);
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
                strcat(buffer, "\\");
            }
        }
    }
    return failed;
}

int __cdecl directory_GetParentDir_520E7D(char *outBuffer, char *path)
{
    int len = (int)strlen(path);

    if (len < 3 || path[len - 2] == ':' || path[len - 1] != '\\')
    {
        return -1;
    }

    do
    {
        --len;
    } while (len != 0 && path[len - 1] != '\\' && path[len - 1] != ':');

    /* Both may be the same buffer. */
    memmove(outBuffer, path, (size_t)len);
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
            strcat(outPath, "\\");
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
