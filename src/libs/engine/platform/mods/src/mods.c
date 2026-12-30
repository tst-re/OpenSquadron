/**
 * @file mods.c
 * @brief Start, stop, and the open files.
 */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "gsys/log.h"
#include "internal/mods_internal.h"

/** It needs nothing of the list, so it stays usable after the stop. */
struct mods_file
{
    HANDLE handle;
    int size;
    enum mods_archive archive;
    volatile long isReported; /**< A failed read was logged. */
    const char *path;         /**< Behind the name of the mod, in the same block. */
    char mod[1];              /**< The name goes on behind the struct. */
};

/** The list; without entries when there are no mods. */
static struct mods_list mods_List;

/* ------------------------------------------------------------------ */
/*  Start and stop.                                                   */
/* ------------------------------------------------------------------ */

bool mods_Start(const char *folder)
{
    if (mods_List.entryCount != 0)
    {
        gsys_log_588F60("[mods] The mods are listed already; the list stays as it is.\n");
        return false;
    }

    if (!mods_BuildList(&mods_List, folder))
    {
        mods_FreeList(&mods_List);
        return false;
    }

    return true;
}

void mods_Stop(void)
{
    mods_FreeList(&mods_List);
}

/* ------------------------------------------------------------------ */
/*  Open.                                                             */
/* ------------------------------------------------------------------ */

/** Tells whether a message about a file is due, and remembers it. Two threads never both get true. */
static bool mods_TakeReport(struct mods_entry *entry, enum mods_report report)
{
    return (InterlockedOr(&entry->reports, report) & report) == 0;
}

/**
 * Writes the path under which the list holds a file.
 * @return false when it is longer than any path in the list, or the package is missing or no single name.
 */
static bool mods_GetListPath(enum mods_archive archive, const char *package, const char *path,
                             char listPath[MODS_PATH_SIZE])
{
    int length;

    if (path == NULL)
    {
        return false;
    }

    if (archive == MODS_ARCHIVE_DAT)
    {
        if (package == NULL || package[0] == '\0' || strchr(package, '/') != NULL)
        {
            return false;
        }

        length = snprintf(listPath, MODS_PATH_SIZE, "%s/%s", package, path);
    }
    else
    {
        length = snprintf(listPath, MODS_PATH_SIZE, "%s", path);
    }

    return length >= 0 && length < MODS_PATH_SIZE;
}

/** Makes the open file for a handle. NULL without memory. */
static struct mods_file *mods_NewFile(HANDLE handle, const struct mods_entry *entry, const char *mod)
{
    size_t modSize = strlen(mod) + 1;
    size_t pathSize = strlen(entry->path) + 1;
    struct mods_file *file = (struct mods_file *)malloc(offsetof(struct mods_file, mod) + modSize + pathSize);

    if (file != NULL)
    {
        file->handle = handle;
        file->size = entry->size;
        file->archive = entry->archive;
        file->isReported = 0;
        file->path = file->mod + modSize;
        memcpy(file->mod, mod, modSize);
        memcpy(file->mod + modSize, entry->path, pathSize);
    }

    return file;
}

/**
 * Logs a file of the BUNDLE files when it is opened for the first time. Files of `DATA.DAT` are left out: the resource
 * manager names the mod at each load.
 */
static void mods_LogUsed(struct mods_entry *entry)
{
    if (entry->archive == MODS_ARCHIVE_BUNDLE && mods_TakeReport(entry, MODS_REPORT_USED))
    {
        gsys_log_588F60("[mods] \"%s\", %s \"%s\": opened.\n", mods_List.mods[entry->mod],
                        mods_ArchiveFolder(entry->archive), entry->path);
    }
}

/** Opens a file of the list. NULL (logged once) when that fails or its size is not that of the list. */
static struct mods_file *mods_OpenEntry(struct mods_entry *entry)
{
    const char *mod = mods_List.mods[entry->mod];
    wchar_t *diskPath = mods_GetDiskPath(mods_List.root, mod, entry->archive, entry->path);
    HANDLE handle = INVALID_HANDLE_VALUE;
    DWORD error = ERROR_NOT_ENOUGH_MEMORY;
    struct mods_file *file = NULL;
    LARGE_INTEGER size;

    if (diskPath != NULL)
    {
        handle = CreateFileW(diskPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        error = GetLastError();
        free(diskPath);
    }

    if (handle != INVALID_HANDLE_VALUE)
    {
        if (!GetFileSizeEx(handle, &size))
        {
            error = GetLastError();
        }
        else if (size.QuadPart != entry->size)
        {
            CloseHandle(handle);

            if (mods_TakeReport(entry, MODS_REPORT_OPEN))
            {
                gsys_log_588F60("[mods] \"%s\", %s \"%s\": the size has changed from %d to %lld bytes; skipped.\n", mod,
                                mods_ArchiveFolder(entry->archive), entry->path, entry->size, size.QuadPart);
            }

            return NULL;
        }
        else
        {
            file = mods_NewFile(handle, entry, mod);
            error = ERROR_NOT_ENOUGH_MEMORY;
        }

        if (file == NULL)
        {
            CloseHandle(handle);
        }
    }

    if (file == NULL && mods_TakeReport(entry, MODS_REPORT_OPEN))
    {
        gsys_log_588F60("[mods] \"%s\", %s \"%s\": the file cannot be opened (error %lu); skipped.\n", mod,
                        mods_ArchiveFolder(entry->archive), entry->path, error);
    }

    if (file != NULL)
    {
        mods_LogUsed(entry);
    }

    return file;
}

struct mods_file *mods_OpenFile(enum mods_archive archive, const char *package, const char *path)
{
    char listPath[MODS_PATH_SIZE];
    struct mods_file *file = NULL;

    if (mods_List.entryCount == 0 || !mods_GetListPath(archive, package, path, listPath))
    {
        return NULL;
    }

    /* Files with the same exact path are in the order of the mods. The others are only looked at for the log. */
    for (int i = mods_FindEntry(&mods_List, archive, listPath);
         i < mods_List.entryCount && mods_IsSamePath(&mods_List.entries[i], archive, listPath); ++i)
    {
        struct mods_entry *entry = &mods_List.entries[i];

        if (strcmp(entry->path, listPath) == 0)
        {
            if (file == NULL)
            {
                file = mods_OpenEntry(entry);
            }
        }
        else if (mods_TakeReport(entry, MODS_REPORT_CASE))
        {
            gsys_log_588F60("[mods] \"%s\", %s \"%s\": differs from \"%s\" only in case; skipped.\n",
                            mods_List.mods[entry->mod], mods_ArchiveFolder(archive), entry->path, listPath);
        }
    }

    return file;
}

/* ------------------------------------------------------------------ */
/*  Open files.                                                       */
/* ------------------------------------------------------------------ */

int mods_GetFileSize(const struct mods_file *file)
{
    return file->size;
}

const char *mods_GetFileMod(const struct mods_file *file)
{
    return file->mod;
}

bool mods_ReadFile(struct mods_file *file, int offset, int size, void *buffer)
{
    OVERLAPPED position = {0};
    DWORD read = 0;
    DWORD error = ERROR_HANDLE_EOF;

    if (offset < 0 || size < 0 || offset > file->size || size > file->size - offset)
    {
        return false;
    }

    if (size == 0)
    {
        return true;
    }

    /* With a position of its own a read does not depend on the one of the handle, which all threads share. */
    position.Offset = (DWORD)offset;

    if (!ReadFile(file->handle, buffer, (DWORD)size, &read, &position))
    {
        error = GetLastError();
    }
    else if (read == (DWORD)size)
    {
        return true;
    }

    if (InterlockedExchange(&file->isReported, 1) == 0)
    {
        gsys_log_588F60("[mods] \"%s\", %s \"%s\": the file cannot be read (error %lu).\n", file->mod,
                        mods_ArchiveFolder(file->archive), file->path, error);
    }

    return false;
}

void mods_CloseFile(struct mods_file *file)
{
    if (file != NULL)
    {
        CloseHandle(file->handle);
        free(file);
    }
}
