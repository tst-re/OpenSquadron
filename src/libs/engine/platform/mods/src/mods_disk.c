/**
 * @file mods_disk.c
 * @brief Paths on the disk.
 *
 * All paths start with `\\?\`. Windows then takes names as they are: it opens no device for a file named `NUL`, does
 * not drop a dot at the end of a name, and allows paths of more than 260 characters.
 */

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <windows.h>

#include "internal/mods_internal.h"

static const wchar_t mods_PathPrefix[] = L"\\\\?\\";
static const wchar_t mods_NetworkPrefix[] = L"\\\\?\\UNC\\";

const char *mods_ArchiveName(enum mods_archive archive)
{
    switch (archive)
    {
        case MODS_ARCHIVE_DAT:
            return "dat";
        case MODS_ARCHIVE_BUNDLE:
            return "bundle";
        default:
            return "file";
    }
}

/** A text of the ANSI code page in UTF-16, for free. NULL without memory. */
static wchar_t *mods_ToWide(const char *text)
{
    int size = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    wchar_t *wide;

    if (size <= 0)
    {
        return NULL;
    }

    wide = (wchar_t *)malloc((size_t)size * sizeof(*wide));

    if (wide != NULL && MultiByteToWideChar(CP_ACP, 0, text, -1, wide, size) == 0)
    {
        free(wide);
        wide = NULL;
    }

    return wide;
}

/** Puts the prefix in front of a full path. The result is for free; NULL without memory. */
static wchar_t *mods_AddPrefix(const wchar_t *path)
{
    const wchar_t *prefix = mods_PathPrefix;
    size_t size;
    wchar_t *result;

    if (wcsncmp(path, L"\\\\?\\", 4) == 0 || wcsncmp(path, L"\\\\.\\", 4) == 0)
    {
        prefix = L"";
    }
    else if (wcsncmp(path, L"\\\\", 2) == 0)
    {
        prefix = mods_NetworkPrefix;
        path += 2;
    }

    size = wcslen(prefix) + wcslen(path) + 1;
    result = (wchar_t *)malloc(size * sizeof(*result));

    if (result != NULL)
    {
        wcscpy_s(result, size, prefix);
        wcscat_s(result, size, path);
    }

    return result;
}

wchar_t *mods_GetFullPath(const char *folder)
{
    wchar_t *wide = mods_ToWide(folder);
    wchar_t *full = NULL;
    wchar_t *result = NULL;
    DWORD size = 0;
    DWORD length = 0;

    if (wide != NULL)
    {
        size = GetFullPathNameW(wide, 0, NULL, NULL);
    }

    if (size != 0)
    {
        full = (wchar_t *)malloc(size * sizeof(*full));
    }

    if (full != NULL)
    {
        length = GetFullPathNameW(wide, size, full, NULL);
    }

    if (length != 0 && length < size)
    {
        while (length > 0 && full[length - 1] == L'\\')
        {
            full[--length] = L'\0';
        }

        result = mods_AddPrefix(full);
    }

    free(full);
    free(wide);

    return result;
}

wchar_t *mods_JoinDiskPath(const wchar_t *base, const char *name)
{
    size_t length = wcslen(base);
    size_t size = length + strlen(name) + 2;
    wchar_t *path = (wchar_t *)malloc(size * sizeof(*path));
    wchar_t *end;

    if (path == NULL)
    {
        return NULL;
    }

    wcscpy_s(path, size, base);
    end = path + length;
    *end++ = L'\\';

    for (; *name != '\0'; ++name)
    {
        *end++ = *name == '/' ? L'\\' : (wchar_t)*name;
    }

    *end = L'\0';

    return path;
}

wchar_t *mods_GetDiskPath(const wchar_t *root, const char *mod, enum mods_archive archive, const char *path)
{
    bool hasFolder = archive != MODS_ARCHIVE_NONE;
    const char *folder = hasFolder ? mods_ArchiveName(archive) : "";
    const char *separator = !hasFolder || path[0] == '\0' || path[0] == '\\' ? "" : "/";
    size_t size = strlen(mod) + strlen(folder) + strlen(path) + 3;
    char *name = (char *)malloc(size);
    wchar_t *result;

    if (name == NULL)
    {
        return NULL;
    }

    strcpy_s(name, size, mod);
    strcat_s(name, size, "/");
    strcat_s(name, size, folder);
    strcat_s(name, size, separator);
    strcat_s(name, size, path);
    result = mods_JoinDiskPath(root, name);
    free(name);

    return result;
}
