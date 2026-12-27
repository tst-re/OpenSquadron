/**
 * @file gsys_file.c
 * @brief GSYS File System: up to 8 open files, read synchronously through Win32.
 *
 * Every call that opens or uses a file holds one lock. It sets the status to @c GSYS_FILE_STATUS_OK first and to the
 * reason when it fails. Start and the functions that only return the status or the flag take no lock.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gsys/file.h"
#include "internal/gsys_file_internal.h"

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/** Held by every call that opens or uses a file, and by the shutdown. */
static CRITICAL_SECTION gsys_FileSystemCriticalSection_6E03F0;

/** Status of the last call. */
static enum gsys_file_status gsys_ReadDataHeaderStatus_6E03E8;

/** Base path without the backslash at its end, except when it is only a backslash. */
static char gsys_Path_6E0408[GSYS_FILE_PATH_CAPACITY];

/** The slots of the open files. */
static struct gsys_data_header gsys_FileDescriptors_6E0510[GSYS_FILE_DESCRIPTOR_COUNT];

/** 1 between start and shutdown. */
static char gsys_FileSystemInitialized_6E0D90;

/* ------------------------------------------------------------------ */
/*  Layout sanity.                                                    */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof(struct gsys_data_header) == 0x110, "gsys_data_header size must remain 272 bytes.");

/* ------------------------------------------------------------------ */
/*  Private helpers.                                                  */
/* ------------------------------------------------------------------ */

/** @p header when it is one of the slots, else NULL. */
static struct gsys_data_header *gsys_file_find_slot(struct gsys_data_header *header)
{
    for (int i = 0; i < GSYS_FILE_DESCRIPTOR_COUNT; ++i)
    {
        if (&gsys_FileDescriptors_6E0510[i] == header)
        {
            return &gsys_FileDescriptors_6E0510[i];
        }
    }

    return NULL;
}

/** The status for an error of CreateFileA. */
static enum gsys_file_status gsys_file_translate_win32_error(DWORD lastError)
{
    switch (lastError)
    {
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
        case ERROR_INVALID_DRIVE:
            return GSYS_FILE_STATUS_PATH_NOT_FOUND;

        case ERROR_TOO_MANY_OPEN_FILES:
        case ERROR_NO_MORE_FILES:
            return GSYS_FILE_STATUS_NO_SLOT;

        case ERROR_WRITE_FAULT:
            return GSYS_FILE_STATUS_WRITE_ERROR;

        case ERROR_SECTOR_NOT_FOUND:
        case ERROR_READ_FAULT:
        case ERROR_FILE_INVALID:
        case ERROR_FILE_CORRUPT:
            return GSYS_FILE_STATUS_READ_ERROR;

        default:
            return GSYS_FILE_STATUS_UNKNOWN;
    }
}

/**
 * Takes the lock and clears the status for a call on an open file. Returns the slot, and the caller releases the lock.
 * When @p header is not an open file, sets the status, releases the lock and returns NULL.
 */
static struct gsys_data_header *gsys_file_lock_open(struct gsys_data_header *header)
{
    struct gsys_data_header *slot;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;
    slot = gsys_file_find_slot(header);

    if (slot != NULL && slot->is_open)
    {
        return slot;
    }

    gsys_ReadDataHeaderStatus_6E03E8 = slot == NULL ? GSYS_FILE_STATUS_INVALID_HANDLE : GSYS_FILE_STATUS_NOT_OPEN;
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return NULL;
}

/** Puts base path and file name together. False when the name does not fit a slot or the path does not fit. */
static bool gsys_file_build_path(char *fullPath, size_t capacity, const char *fileName)
{
    size_t pathLength = strlen(gsys_Path_6E0408);
    const char *separator = "\\";
    int length;

    /* Guard: an empty base path is the current folder. With a backslash it would be the root of the drive. */
    if (pathLength == 0 || gsys_Path_6E0408[pathLength - 1] == '\\')
    {
        separator = "";
    }

    length = snprintf(fullPath, capacity, "%s%s%s", gsys_Path_6E0408, separator, fileName);

    return length >= 0 && (size_t)length < capacity && strlen(fileName) < GSYS_FILE_NAME_CAPACITY;
}

/** Sets the mode of a slot. False when the mode string is not valid. */
static bool gsys_file_parse_mode(struct gsys_data_header *slot, const char *mode)
{
    for (; *mode != '\0'; ++mode)
    {
        switch (*mode)
        {
            case 'r':
                slot->mode_read = 1;
                break;
            case 'w':
                slot->mode_write = 1;
                break;
            case '+':
                slot->mode_read = 1;
                slot->mode_write = 1;
                break;
            case 'b':
                slot->mode_binary = 1;
                break;
            case 'v':
                slot->mode_verbose = 1;
                break;
            default:
                return false;
        }
    }

    /* Guard: a mode that neither reads nor writes is refused. It would create a missing file. */
    return slot->mode_binary && (slot->mode_read || slot->mode_write);
}

/** @ref gsys_OpenFile_589280 with the lock held. */
static struct gsys_data_header *gsys_file_open_locked(const char *fileName, const char *mode)
{
    struct gsys_data_header *slot;
    char fullPath[MAX_PATH];
    DWORD desiredAccess;
    DWORD creationDisposition;
    HANDLE hFile;

    if (gsys_FindOpenFile_5895B0(fileName) != NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_ALREADY_OPEN;
        return NULL;
    }

    /* Guard: a path or name that is too long is refused. It would be written past its buffer. */
    if (!gsys_file_build_path(fullPath, sizeof(fullPath), fileName))
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_PATH_NOT_FOUND;
        return NULL;
    }

    slot = gsys_AllocDataHeader_589610(fileName);

    if (slot == NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_NO_SLOT;
        return NULL;
    }

    if (!gsys_file_parse_mode(slot, mode))
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_BAD_MODE;
        gsys_ClearDataHeader_589670(slot);
        return NULL;
    }

    if (slot->mode_read && slot->mode_write)
    {
        desiredAccess = GENERIC_READ | GENERIC_WRITE;
        creationDisposition = OPEN_ALWAYS;
    }
    else if (slot->mode_write)
    {
        desiredAccess = GENERIC_WRITE;
        creationDisposition = CREATE_ALWAYS;
    }
    else
    {
        desiredAccess = GENERIC_READ;
        creationDisposition = OPEN_EXISTING;
    }

    hFile = CreateFileA(fullPath, desiredAccess, FILE_SHARE_READ, NULL, creationDisposition,
                        FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_NORMAL, NULL);

    if (hFile == INVALID_HANDLE_VALUE)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = gsys_file_translate_win32_error(GetLastError());
        gsys_ClearDataHeader_589670(slot);
        return NULL;
    }

    slot->file_handle = hFile;
    slot->is_open = 1;

    return slot;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

char __stdcall gsys_InitializeFileSystem_5891A0(const char *basePath)
{
    size_t pathLength = strlen(basePath);

    /* A path that is only a backslash stays: it is the root of the current drive. */
    if (pathLength > 1 && basePath[pathLength - 1] == '\\')
    {
        --pathLength;
    }

    /* Guard: a base path that is too long is refused. It would be written past its buffer. */
    if (pathLength >= sizeof(gsys_Path_6E0408))
    {
        return 0;
    }

    InitializeCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    memset(gsys_FileDescriptors_6E0510, 0, sizeof(gsys_FileDescriptors_6E0510));
    memcpy(gsys_Path_6E0408, basePath, pathLength);
    gsys_Path_6E0408[pathLength] = '\0';
    gsys_FileSystemInitialized_6E0D90 = 1;

    return 1;
}

char gsys_ShutdownFileSystem_589220(void)
{
    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    for (int i = 0; i < GSYS_FILE_DESCRIPTOR_COUNT; ++i)
    {
        struct gsys_data_header *slot = &gsys_FileDescriptors_6E0510[i];

        if (slot->allocated == 1 && slot->is_open == 1)
        {
            CloseHandle(slot->file_handle);
        }
    }

    gsys_FileSystemInitialized_6E0D90 = 0;
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    DeleteCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return 1;
}

char gsys_GetFileSystemInitialized_589A30(void)
{
    return gsys_FileSystemInitialized_6E0D90;
}

int gsys_GetReadDataHeaderStatus_6E03E8(void)
{
    return gsys_ReadDataHeaderStatus_6E03E8;
}

/* ------------------------------------------------------------------ */
/*  Slots.                                                            */
/* ------------------------------------------------------------------ */

void __cdecl gsys_ClearDataHeader_589670(struct gsys_data_header *header)
{
    memset(header, 0, sizeof(*header));
}

struct gsys_data_header *__cdecl gsys_AllocDataHeader_589610(const char *header_name)
{
    for (int i = 0; i < GSYS_FILE_DESCRIPTOR_COUNT; ++i)
    {
        struct gsys_data_header *slot = &gsys_FileDescriptors_6E0510[i];

        if (slot->allocated == 0)
        {
            slot->allocated = 1;

            /* Guard: a longer name is cut instead of written past the slot. gsys_OpenFile_589280 refuses it before. */
            snprintf(slot->name, sizeof(slot->name), "%s", header_name);

            return slot;
        }
    }

    return NULL;
}

struct gsys_data_header *__cdecl gsys_FindOpenFile_5895B0(const char *fileName)
{
    for (int i = 0; i < GSYS_FILE_DESCRIPTOR_COUNT; ++i)
    {
        struct gsys_data_header *slot = &gsys_FileDescriptors_6E0510[i];

        if (slot->allocated == 1 && _strcmpi(slot->name, fileName) == 0)
        {
            return slot;
        }
    }

    return NULL;
}

/* ------------------------------------------------------------------ */
/*  Files.                                                            */
/* ------------------------------------------------------------------ */

struct gsys_data_header *__stdcall gsys_OpenFile_589280(char *fileName, const char *mode)
{
    struct gsys_data_header *slot;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;
    slot = gsys_file_open_locked(fileName, mode);
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return slot;
}

char __stdcall gsys_CloseFile_589680(struct gsys_data_header *header)
{
    struct gsys_data_header *slot = gsys_file_lock_open(header);

    if (slot == NULL)
    {
        return 0;
    }

    CloseHandle(slot->file_handle);
    gsys_ClearDataHeader_589670(slot);
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return 1;
}

char __stdcall gsys_SeekFile_589740(struct gsys_data_header *header, LONG offset, int origin)
{
    struct gsys_data_header *slot = gsys_file_lock_open(header);
    DWORD moveMethod;
    DWORD newFilePos;

    if (slot == NULL)
    {
        return 0;
    }

    switch (origin)
    {
        case GSYS_SEEK_BEGIN:
            moveMethod = FILE_BEGIN;
            break;
        case GSYS_SEEK_END:
            moveMethod = FILE_END;
            break;
        case GSYS_SEEK_CURRENT:
            moveMethod = FILE_CURRENT;
            break;
        default:
            gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_INVALID_HANDLE;
            LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
            return 0;
    }

    newFilePos = SetFilePointer(slot->file_handle, offset, NULL, moveMethod);
    slot->file_position = newFilePos;

    if (newFilePos == INVALID_SET_FILE_POINTER)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_SEEK_FAILED;
    }

    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return newFilePos != INVALID_SET_FILE_POINTER;
}

DWORD __stdcall gsys_ReadFile_589840(LPVOID buffer, int size, int count, struct gsys_data_header *header)
{
    struct gsys_data_header *slot = gsys_file_lock_open(header);
    DWORD numberOfBytesRead = 0;

    if (slot == NULL)
    {
        return 0;
    }

    if (size < 0 || count < 0 || (size > 0 && count > INT_MAX / size))
    {
        /* Guard: a negative length, or one that does not fit an int, is refused. */
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_READ_ERROR;
    }
    else if (ReadFile(slot->file_handle, buffer, (DWORD)(size * count), &numberOfBytesRead, NULL))
    {
        if (numberOfBytesRead != (DWORD)(size * count))
        {
            gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_PARTIAL_OR_EOF;
        }
    }
    else
    {
        /* Guard: also a read that fails without giving any data is an error, not the end of the file. */
        gsys_ReadDataHeaderStatus_6E03E8 =
            GetLastError() == ERROR_HANDLE_EOF ? GSYS_FILE_STATUS_PARTIAL_OR_EOF : GSYS_FILE_STATUS_READ_ERROR;
    }

    slot->file_position += numberOfBytesRead;
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    /* Guard: elements of size 0 give 0, as with fread, instead of a division by zero. */
    return size > 0 ? numberOfBytesRead / (DWORD)size : 0;
}

bool gsys_IsFileSystemFree(void)
{
    if (!TryEnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0))
    {
        return false;
    }

    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return true;
}

enum gsys_file_status gsys_ReadFileAt(struct gsys_data_header *header, LONG position, void *buffer, int size)
{
    enum gsys_file_status result = GSYS_FILE_STATUS_OK;

    /* The calls below take the lock again, which its owner may do. */
    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    if (!gsys_SeekFile_589740(header, position, GSYS_SEEK_BEGIN))
    {
        result = GSYS_FILE_STATUS_SEEK_FAILED;
    }
    else if ((int)gsys_ReadFile_589840(buffer, 1, size, header) != size)
    {
        result = GSYS_FILE_STATUS_READ_ERROR;
    }

    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return result;
}

DWORD __stdcall gsys_GetFileSize_589980(struct gsys_data_header *header)
{
    struct gsys_data_header *slot = gsys_file_lock_open(header);
    DWORD fileSize;

    if (slot == NULL)
    {
        return 0;
    }

    fileSize = GetFileSize(slot->file_handle, NULL);

    /* Guard: an error of Windows is reported, not returned as a size. */
    if (fileSize == INVALID_FILE_SIZE)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_READ_ERROR;
        fileSize = 0;
    }

    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    return fileSize;
}
