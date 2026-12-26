/**
 * @file gsys_file.c
 * @brief GSYS File System -- 11 functions from the gsys.c file sub-group
 *        (0x5891A0 -- 0x589A30).
 *
 * The File System owns a fixed pool of 8 @c gsys_data_header slots plus
 * a base-path buffer. All I/O is synchronous; the async streaming sits
 * one layer up in the Resource Manager's data-retrieval thread.
 *
 * Binary mode is mandatory. Seek origins differ from stdio -- see
 * @ref gsys_seek_origin.
 *
 * Error reporting uses a module-local status variable
 * (@ref gsys_ReadDataHeaderStatus_6E03E8). Every entry point resets it
 * to 0 at the top and writes the appropriate @ref gsys_file_status value
 * before returning a failure.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gsys/file.h"
#include "internal/gsys_file_internal.h"

/* ------------------------------------------------------------------ */
/*  Module state (names and addresses preserved).                     */
/* ------------------------------------------------------------------ */

/** Original: 0x6E03F0 -- serialises pool access. */
static CRITICAL_SECTION gsys_FileSystemCriticalSection_6E03F0;

/** Original: 0x6E03E8 -- status code set by every operation. */
static enum gsys_file_status gsys_ReadDataHeaderStatus_6E03E8;

/** Original: 0x6E0408 -- base directory path (trailing backslash stripped). */
static char gsys_Path_6E0408[GSYS_FILE_PATH_CAPACITY];

/** Original: 0x6E0510 -- the 8-slot descriptor pool. */
static struct gsys_data_header gsys_FileDescriptors_6E0510[GSYS_FILE_DESCRIPTOR_COUNT];

/** Original: 0x6E0D90 -- init flag. */
static char gsys_FileSystemInitialized_6E0D90;

/* ------------------------------------------------------------------ */
/*  Layout sanity.                                                    */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof(struct gsys_data_header) == 0x110, "gsys_data_header size must remain 272 bytes.");

/* ------------------------------------------------------------------ */
/*  Private helpers.                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Walk the pool looking for @p header. Returns @p header when it
 *        is a valid pool slot, NULL otherwise.
 *
 * Matches the linear-scan idiom used by every accessor in the original.
 */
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

/**
 * @brief Map a Win32 @c GetLastError() return into a @ref gsys_file_status.
 *
 * The original pseudocode uses a nested if-tree; the compiler likely
 * produced it from a switch statement in C source. Restored to a switch
 * here for readability -- behaviour preserved case-for-case.
 */
static int gsys_file_translate_win32_error(DWORD lastError)
{
    switch (lastError)
    {
        case ERROR_FILE_NOT_FOUND: /* 2    */
        case ERROR_PATH_NOT_FOUND: /* 3    */
        case ERROR_INVALID_DRIVE:  /* 15   */
            return GSYS_FILE_STATUS_PATH_NOT_FOUND;

        case ERROR_TOO_MANY_OPEN_FILES: /* 4    */
        case ERROR_NO_MORE_FILES:       /* 18   */
            return GSYS_FILE_STATUS_NO_SLOT;

        case ERROR_WRITE_FAULT: /* 29   */
            return GSYS_FILE_STATUS_WRITE_ERROR;

        case ERROR_SECTOR_NOT_FOUND: /* 27   */
        case ERROR_READ_FAULT:       /* 30   */
        case ERROR_FILE_INVALID:     /* 1006 */
        case ERROR_FILE_CORRUPT:     /* 1392 */
            return GSYS_FILE_STATUS_READ_ERROR;

        default:
            return GSYS_FILE_STATUS_UNKNOWN;
    }
}

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

char __stdcall gsys_InitializeFileSystem_5891A0(const char *basePath)
{
    size_t pathLen;

    InitializeCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    memset(gsys_FileDescriptors_6E0510, 0, sizeof(gsys_FileDescriptors_6E0510));

    /* Bounded copy; the original copies with an unbounded strcpy. */
    strncpy(gsys_Path_6E0408, basePath, GSYS_FILE_PATH_CAPACITY - 1);
    gsys_Path_6E0408[GSYS_FILE_PATH_CAPACITY - 1] = '\0';

    pathLen = strlen(gsys_Path_6E0408);
    if (pathLen > 0 && gsys_Path_6E0408[pathLen - 1] == '\\')
    {
        gsys_Path_6E0408[pathLen - 1] = '\0';
    }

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
/*  Pool housekeeping.                                                */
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
            /* Bounded copy; the original uses an unbounded strcpy. */
            strncpy(slot->name, header_name, sizeof(slot->name) - 1);
            slot->name[sizeof(slot->name) - 1] = '\0';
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
/*  I/O operations.                                                   */
/* ------------------------------------------------------------------ */

struct gsys_data_header *__stdcall gsys_OpenFile_589280(char *fileName, const char *mode)
{
    struct gsys_data_header *slot;
    char fullPath[MAX_PATH];
    DWORD access;
    DWORD creation;
    HANDLE handle;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;

    /* Duplicate-open check. */
    if (gsys_FindOpenFile_5895B0(fileName) != NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_ALREADY_OPEN;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return NULL;
    }

    slot = gsys_AllocDataHeader_589610(fileName);
    if (slot == NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_NO_SLOT;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return NULL;
    }

    /* Parse mode string. Any unrecognised character fails with BAD_MODE. */
    slot->mode_verbose = 0;
    slot->mode_binary = 0;
    slot->mode_write = 0;
    slot->mode_read = 0;
    for (size_t i = 0, modeLen = strlen(mode); i < modeLen; ++i)
    {
        switch (mode[i])
        {
            case 'r':
                slot->mode_read = 1;
                break;
            case 'w':
                slot->mode_write = 1;
                break;
            case 'b':
                slot->mode_binary = 1;
                break;
            case 'v':
                slot->mode_verbose = 1;
                break;
            case '+':
                slot->mode_read = 1;
                slot->mode_write = 1;
                break;
            default:
                gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_BAD_MODE;
                gsys_ClearDataHeader_589670(slot);
                LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
                return NULL;
        }
    }
    if (slot->mode_binary == 0)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_BAD_MODE;
        gsys_ClearDataHeader_589670(slot);
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return NULL;
    }

    /* Unbounded, as in the original: a long path or name overflows the
     * 260-byte buffer. */
    sprintf(fullPath, "%s\\%s", gsys_Path_6E0408, fileName);

    /* Access flags: read+write is GENERIC_READ|GENERIC_WRITE (0xC0000000),
     * write-only is GENERIC_WRITE, anything else (pure read) is GENERIC_READ. */
    if (slot->mode_read && slot->mode_write)
    {
        access = GENERIC_READ | GENERIC_WRITE;
    }
    else if (slot->mode_write)
    {
        access = GENERIC_WRITE;
    }
    else
    {
        access = GENERIC_READ;
    }

    /* Creation disposition -- preserves the original branching exactly:
     *   pure write        -> CREATE_ALWAYS
     *   pure read         -> OPEN_EXISTING
     *   read+write / else -> OPEN_ALWAYS
     */
    if (slot->mode_write == 1 && slot->mode_read == 0)
    {
        creation = CREATE_ALWAYS;
    }
    else if (slot->mode_write == 0 && slot->mode_read == 1)
    {
        creation = OPEN_EXISTING;
    }
    else
    {
        creation = OPEN_ALWAYS;
    }

    handle = CreateFileA(fullPath, access, FILE_SHARE_READ, NULL, creation,
                         FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_NORMAL, NULL);

    slot->file_handle = handle;
    if (handle == INVALID_HANDLE_VALUE)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = gsys_file_translate_win32_error(GetLastError());
        gsys_ClearDataHeader_589670(slot);
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return NULL;
    }

    slot->is_open = 1;
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    return slot;
}

char __stdcall gsys_CloseFile_589680(struct gsys_data_header *header)
{
    struct gsys_data_header *slot;
    char result = 0;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;

    slot = gsys_file_find_slot(header);
    if (slot == NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_INVALID_HANDLE;
    }
    else if (!slot->is_open)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_NOT_OPEN;
    }
    else
    {
        CloseHandle(slot->file_handle);
        gsys_ClearDataHeader_589670(slot);
        result = 1;
    }

    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    return result;
}

char __stdcall gsys_SeekFile_589740(struct gsys_data_header *header, LONG offset, int origin)
{
    struct gsys_data_header *slot;
    DWORD moveMethod;
    DWORD newPosition;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;

    slot = gsys_file_find_slot(header);
    if (slot == NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_INVALID_HANDLE;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }
    if (!slot->is_open)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_NOT_OPEN;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }

    /* Map gsys_seek_origin -> Win32 move method. Note: END and CURRENT
     * are swapped relative to stdio. */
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

    newPosition = SetFilePointer(slot->file_handle, offset, NULL, moveMethod);
    slot->file_position = newPosition;

    if (newPosition == INVALID_SET_FILE_POINTER)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_SEEK_FAILED;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }

    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    return 1;
}

DWORD __stdcall gsys_ReadFile_589840(LPVOID buffer, int size, int count, struct gsys_data_header *header)
{
    struct gsys_data_header *slot;
    DWORD bytesRead;
    BOOL ok;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;

    slot = gsys_file_find_slot(header);
    if (slot == NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_INVALID_HANDLE;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }
    if (!slot->is_open)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_NOT_OPEN;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }

    bytesRead = 0;
    ok = ReadFile(slot->file_handle, buffer, (DWORD)(size * count), &bytesRead, NULL);
    if (ok)
    {
        if (bytesRead != (DWORD)(size * count))
        {
            gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_PARTIAL_OR_EOF;
        }
    }
    else
    {
        if (bytesRead == 0)
        {
            gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_PARTIAL_OR_EOF;
            LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
            return 0;
        }
        /* Original: "(GetLastError() != 38) + 8" -- ERROR_HANDLE_EOF is 38,
         * so error 38 stays at PARTIAL_OR_EOF (8), anything else escalates
         * to READ_ERROR (9). */
        gsys_ReadDataHeaderStatus_6E03E8 =
            (GetLastError() != ERROR_HANDLE_EOF) ? GSYS_FILE_STATUS_READ_ERROR : GSYS_FILE_STATUS_PARTIAL_OR_EOF;
    }

    slot->file_position += bytesRead;
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);

    /* fread contract: return bytesRead / size = number of whole elements. */
    return bytesRead / (DWORD)size;
}

DWORD __stdcall gsys_GetFileSize_589980(struct gsys_data_header *header)
{
    struct gsys_data_header *slot;
    DWORD size;

    EnterCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_OK;

    slot = gsys_file_find_slot(header);
    if (slot == NULL)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_INVALID_HANDLE;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }
    if (!slot->is_open)
    {
        gsys_ReadDataHeaderStatus_6E03E8 = GSYS_FILE_STATUS_NOT_OPEN;
        LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
        return 0;
    }

    size = GetFileSize(slot->file_handle, NULL);
    LeaveCriticalSection(&gsys_FileSystemCriticalSection_6E03F0);
    return size;
}
