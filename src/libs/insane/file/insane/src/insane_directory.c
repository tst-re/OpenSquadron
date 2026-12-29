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

BOOL __cdecl directory_FileExists_520C39(LPCSTR path)
{
    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA(path, &findData);

    if (hFind == INVALID_HANDLE_VALUE)
    {
        return FALSE;
    }

    /* Guard: the search is closed. */
    FindClose(hFind);

    return TRUE;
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

/* Bytes for a folder and a pattern together. */
#define SEARCH_PATH_SIZE 268

/* Appends the names of the folders, or of the files, that match a path. Returns the new number of names. */
static int directory_AppendMatches(const char *searchPath, bool wantsFolders, char (*names)[DIRECTORY_NAME_SIZE],
                                   int count, int maxEntries)
{
    WIN32_FIND_DATAA findData;
    HANDLE hFind;

    /* Guard: with a limit of 0 the first match is not written. */
    if (count >= maxEntries)
    {
        return count;
    }

    hFind = FindFirstFileA(searchPath, &findData);

    if (hFind == INVALID_HANDLE_VALUE)
    {
        return count;
    }

    do
    {
        bool isFolder = (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        size_t length = strlen(findData.cFileName);

        /* Folders with a leading dot are left out, not only "." and "..". */
        if (isFolder != wantsFolders || (isFolder && findData.cFileName[0] == '.'))
        {
            continue;
        }

        /* Guard: a name that does not fit is left out. A cut one would open no file. */
        if (length < DIRECTORY_NAME_SIZE)
        {
            memcpy(names[count], findData.cFileName, length + 1);
            ++count;
        }
    } while (FindNextFileA(hFind, &findData) && count < maxEntries);

    /* Guard: the search is closed. */
    FindClose(hFind);

    return count;
}

int __cdecl directory_FindFiles_520C87(const char *basePath, void *outList, int maxEntries, const char *pattern,
                                       char flags)
{
    char(*names)[DIRECTORY_NAME_SIZE] = (char(*)[DIRECTORY_NAME_SIZE])outList;
    char searchPath[SEARCH_PATH_SIZE];
    int count = 0;

    /* Guard: a path that is too long finds nothing. */
    if (strlen(basePath) + strlen(pattern) >= sizeof(searchPath))
    {
        return 0;
    }

    snprintf(searchPath, sizeof(searchPath), "%s%s", basePath, pattern);

    if ((flags & DIRECTORY_SKIP_FOLDERS) == 0)
    {
        count = directory_AppendMatches(searchPath, true, names, count, maxEntries);
    }

    if ((flags & DIRECTORY_SKIP_FILES) == 0)
    {
        count = directory_AppendMatches(searchPath, false, names, count, maxEntries);
    }

    return count;
}

/* ------------------------------------------------------------------ */
/*  Path manipulation.                                                 */
/* ------------------------------------------------------------------ */

/* Appends @p length characters to a path in a buffer of @p size bytes. Returns false, and appends nothing, when they do
 * not fit. */
static bool directory_AppendText(char *path, int size, const char *text, int length)
{
    int pathLength = (int)strlen(path);

    if (length >= size - pathLength)
    {
        return false;
    }

    memcpy(path + pathLength, text, (size_t)length);
    path[pathLength + length] = 0;

    return true;
}

/* Lets a path end in a backslash, unless it ends in a separator or is empty. Returns false when there is no room. */
static bool directory_EndWithSeparator(char *path, int size)
{
    size_t length = strlen(path);

    if (length == 0 || path[length - 1] == ':' || path[length - 1] == '\\' || path[length - 1] == '/')
    {
        return true;
    }

    return directory_AppendText(path, size, "\\", 1);
}

BOOL __cdecl directory_GetCwd_520DF7(char *buffer, int bufSize)
{
    /* Guard: the C runtime ends the program for such a size. */
    if (bufSize < 1)
    {
        return TRUE;
    }

    /* Guard: without room for the backslash the call fails. */
    if (_getcwd(buffer, bufSize) == NULL || !directory_EndWithSeparator(buffer, bufSize))
    {
        buffer[0] = 0;

        return TRUE;
    }

    return FALSE;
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

/* Gives the current folder of a drive. Returns false when the letter is none or the folder does not fit. */
static bool directory_GetDriveFolder(char letter, char *buffer, int bufSize)
{
    int savedDrive;
    int outResult;
    BOOL failed;

    if (letter >= 'a' && letter <= 'z')
    {
        letter = (char)(letter - 'a' + 'A');
    }

    /* Guard: the C runtime ends the program for a drive that is no letter. */
    if (letter < 'A' || letter > 'Z')
    {
        return false;
    }

    directory_GetDrive_520C2A(&savedDrive);
    directory_SetDrive_520C10(letter - 'A' + 1, &outResult);
    failed = directory_GetCwd_520DF7(buffer, bufSize);
    directory_SetDrive_520C10(savedDrive, &outResult);

    return !failed;
}

/* Puts the folder a path starts from into outPath and moves relativePath behind its drive and its leading backslash.
 * Returns false when there is no such drive or no room. */
static bool directory_StartPath(char *outPath, const char *basePath, const char **relativePath, int bufSize)
{
    const char *rest = *relativePath;

    if (rest[0] != 0 && rest[1] == ':')
    {
        if (!directory_GetDriveFolder(rest[0], outPath, bufSize))
        {
            return false;
        }

        rest += 2;
    }
    else
    {
        size_t length = strlen(basePath);

        if (length >= (size_t)bufSize)
        {
            return false;
        }

        memmove(outPath, basePath, length + 1);
    }

    /* The path goes on at the root. The original expects a drive at its start and puts the backslash behind it. */
    if (rest[0] == '\\' && rest[1] != '\\')
    {
        if (bufSize < 4)
        {
            return false;
        }

        outPath[2] = '\\';
        outPath[3] = 0;
        ++rest;
    }

    *relativePath = rest;

    return true;
}

/* Applies the folders of a path to outPath one after the other. Returns false when there is no room. */
static bool directory_ApplyFolders(char *outPath, const char *relativePath, int bufSize)
{
    const char *nameEnd;

    while (*relativePath != 0)
    {
        nameEnd = relativePath + strcspn(relativePath, "\\");

        if (relativePath[0] == '.' && relativePath[1] == '.')
        {
            directory_GetParentDir_520E7D(outPath, outPath);
        }
        else if (relativePath[0] != '.')
        {
            if (!directory_AppendText(outPath, bufSize, relativePath, (int)(nameEnd - relativePath)) ||
                !directory_AppendText(outPath, bufSize, "\\", 1))
            {
                return false;
            }
        }

        if (*nameEnd == 0)
        {
            break;
        }

        relativePath = nameEnd + 1;
    }

    return true;
}

int __cdecl directory_ResolvePath_520F09(char *outPath, char *basePath, char *relativePath, int bufSize)
{
    const char *rest = relativePath;

    /* Guard: the buffer has no room for a path. */
    if (bufSize < 1)
    {
        return -1;
    }

    /* Guard: without room or without the drive the call fails and gives an empty path. */
    if (!directory_StartPath(outPath, basePath, &rest, bufSize) || !directory_ApplyFolders(outPath, rest, bufSize))
    {
        outPath[0] = 0;

        return -1;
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
