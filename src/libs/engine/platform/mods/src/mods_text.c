/**
 * @file mods_text.c
 * @brief The file `mods.txt`: one name of a mod in each line.
 */

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "gsys/log.h"
#include "internal/mods_internal.h"

/** Largest size of `mods.txt` in bytes. */
#define MODS_TEXT_LIMIT 65536

/** Tells whether the text is one of bytes: no mark of UTF-16 and no zero, which every ASCII character has there. */
static bool mods_IsByteText(const char *text, size_t size)
{
    return memchr(text, '\0', size) == NULL && strncmp(text, "\xFF\xFE", 2) != 0 && strncmp(text, "\xFE\xFF", 2) != 0;
}

/** Reads an open file as text, for free. NULL (logged) when it is not usable. */
static char *mods_ReadText(HANDLE handle, const char *folder)
{
    LARGE_INTEGER size;
    DWORD read = 0;
    char *text;

    if (!GetFileSizeEx(handle, &size))
    {
        gsys_log_588F60("[mods] No mods: \"%s\\mods.txt\" cannot be read (error %lu).\n", folder, GetLastError());
        return NULL;
    }

    if (size.QuadPart > MODS_TEXT_LIMIT)
    {
        gsys_log_588F60("[mods] No mods: \"%s\\mods.txt\" is larger than %d bytes.\n", folder, MODS_TEXT_LIMIT);
        return NULL;
    }

    text = (char *)malloc((size_t)size.QuadPart + 1);

    if (text == NULL)
    {
        gsys_log_588F60("[mods] No mods: out of memory.\n");
        return NULL;
    }

    if (!ReadFile(handle, text, (DWORD)size.QuadPart, &read, NULL))
    {
        gsys_log_588F60("[mods] No mods: \"%s\\mods.txt\" cannot be read (error %lu).\n", folder, GetLastError());
        free(text);
        return NULL;
    }

    text[read] = '\0';

    if (!mods_IsByteText(text, read))
    {
        gsys_log_588F60("[mods] No mods: \"%s\\mods.txt\" is UTF-16 or no text. Save it as UTF-8 or ANSI.\n", folder);
        free(text);
        return NULL;
    }

    /* The mark of UTF-8 is no part of the first name. */
    if (strncmp(text, "\xEF\xBB\xBF", 3) == 0)
    {
        memmove(text, text + 3, read - 2);
    }

    return text;
}

char *mods_LoadText(const wchar_t *root, const char *folder)
{
    wchar_t *path = mods_JoinDiskPath(root, "mods.txt");
    HANDLE handle;
    DWORD error;
    char *text;

    if (path == NULL)
    {
        gsys_log_588F60("[mods] No mods: out of memory.\n");
        return NULL;
    }

    handle = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    free(path);

    if (handle == INVALID_HANDLE_VALUE)
    {
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        {
            gsys_log_588F60("[mods] No mods: there is no \"%s\\mods.txt\".\n", folder);
        }
        else
        {
            gsys_log_588F60("[mods] No mods: \"%s\\mods.txt\" cannot be read (error %lu).\n", folder, error);
        }

        return NULL;
    }

    text = mods_ReadText(handle, folder);
    CloseHandle(handle);

    return text;
}

/** Tells whether a character around a name is left out. */
static bool mods_IsSpace(char character)
{
    return character == ' ' || character == '\t' || character == '\r';
}

char *mods_NextName(char **cursor)
{
    while (**cursor != '\0')
    {
        char *name = *cursor;
        char *end = name + strcspn(name, "\n");
        bool isComment = name[0] == '#';

        *cursor = *end == '\0' ? end : end + 1;

        while (end > name && mods_IsSpace(end[-1]))
        {
            --end;
        }

        *end = '\0';

        while (mods_IsSpace(*name))
        {
            ++name;
        }

        if (!isComment && *name != '\0')
        {
            return name;
        }
    }

    return NULL;
}
