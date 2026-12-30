/**
 * @file mods_test_folder.c
 * @brief A folder with mods for a test.
 */

#include <windows.h>

#include <stdio.h>
#include <string.h>

#include "mods_test_folder.h"

#define TEST_PATH_CAPACITY 1024

static char test_ModsFolder[MAX_PATH];

bool test_mods_CreateFolder(void)
{
    char temp[MAX_PATH - 40];
    DWORD length = GetTempPathA(sizeof(temp), temp);

    if (test_ModsFolder[0] != '\0' || length == 0 || length >= sizeof(temp))
    {
        return false;
    }

    snprintf(test_ModsFolder, sizeof(test_ModsFolder), "%stest_mods_folder_%lu", temp, GetCurrentProcessId());

    if (!CreateDirectoryA(test_ModsFolder, NULL))
    {
        test_ModsFolder[0] = '\0';
        return false;
    }

    return true;
}

/* Deletes what is in a folder, and the folder. The path has room for the names below it. */
static bool test_DeleteTree(char *path)
{
    size_t length = strlen(path);
    WIN32_FIND_DATAA found;
    HANDLE search;
    bool is_deleted = true;

    snprintf(path + length, TEST_PATH_CAPACITY - length, "\\*");
    search = FindFirstFileA(path, &found);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (strcmp(found.cFileName, ".") == 0 || strcmp(found.cFileName, "..") == 0)
            {
                continue;
            }

            snprintf(path + length, TEST_PATH_CAPACITY - length, "\\%s", found.cFileName);

            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                is_deleted = test_DeleteTree(path) && is_deleted;
            }
            else
            {
                is_deleted = DeleteFileA(path) && is_deleted;
            }
        } while (FindNextFileA(search, &found));

        FindClose(search);
    }

    path[length] = '\0';

    return RemoveDirectoryA(path) && is_deleted;
}

bool test_mods_DeleteFolder(void)
{
    char path[TEST_PATH_CAPACITY];

    if (test_ModsFolder[0] == '\0')
    {
        return true;
    }

    snprintf(path, sizeof(path), "%s", test_ModsFolder);
    test_ModsFolder[0] = '\0';

    return test_DeleteTree(path);
}

const char *test_mods_Folder(void)
{
    return test_ModsFolder;
}

const char *test_mods_Path(const char *name)
{
    static char path[TEST_PATH_CAPACITY];

    snprintf(path, sizeof(path), "%s\\%s", test_ModsFolder, name);

    for (char *character = path; *character != '\0'; ++character)
    {
        if (*character == '/')
        {
            *character = '\\';
        }
    }

    return path;
}

bool test_mods_WriteFile(const char *name, const void *data, size_t size)
{
    char path[TEST_PATH_CAPACITY];
    FILE *file;
    bool is_written;

    if (test_ModsFolder[0] == '\0')
    {
        return false;
    }

    snprintf(path, sizeof(path), "%s", test_mods_Path(name));

    /* A folder that is there already gives an error that does not matter: the file shows whether all is well. */
    for (char *end = strchr(path + strlen(test_ModsFolder) + 1, '\\'); end != NULL; end = strchr(end + 1, '\\'))
    {
        *end = '\0';
        CreateDirectoryA(path, NULL);
        *end = '\\';
    }

    if (fopen_s(&file, path, "wb") != 0)
    {
        return false;
    }

    is_written = fwrite(data, 1, size, file) == size;

    return fclose(file) == 0 && is_written;
}
