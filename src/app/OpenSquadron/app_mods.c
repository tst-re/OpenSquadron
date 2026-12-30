/**
 * @file app_mods.c
 * @brief Source of the resource manager (gsys/source.h) that gives the files of mods.
 *
 * One source stands for all mods: the mods library knows their order. It also opens and reads the files, so each
 * function here passes one call on. The library takes no locks and never calls the resource manager, as the contract of
 * a source asks. Two finds of a path give two different files only when a file was locked or changed in between.
 */

#include <stdbool.h>
#include <stddef.h>

#include "app_mods.h"
#include "gsys/log.h"
#include "gsys/source.h"
#include "mods/mods.h"

static bool app_mods_find(void *context, const char *package, const char *path, struct gsys_source_file *file)
{
    struct mods_file *modFile = mods_OpenFile(MODS_ARCHIVE_DAT, package, path);

    (void)context;

    if (modFile == NULL)
    {
        return false;
    }

    /* wantsCache stays false: a file can be larger than the cache, and its load would then fail. */
    file->file = modFile;
    file->size = mods_GetFileSize(modFile);
    file->origin = mods_GetFileMod(modFile);

    return true;
}

static bool app_mods_read(void *context, void *file, int offset, int size, void *buffer)
{
    (void)context;

    return mods_ReadFile(file, offset, size, buffer);
}

static void app_mods_release(void *context, void *file)
{
    (void)context;
    mods_CloseFile(file);
}

static const struct gsys_source app_ModsSource = {
    .name = "mods",
    .find = app_mods_find,
    .read = app_mods_read,
    .release = app_mods_release,
};

bool app_StartMods(const char *folder)
{
    if (!mods_Start(folder))
    {
        return false;
    }

    if (!gsys_AddSource(&app_ModsSource, 0))
    {
        gsys_log_588F60("[mods] No mods: the resource manager does not take their files.\n");
        mods_Stop();
        return false;
    }

    return true;
}

void app_StopMods(void)
{
    /* The source first: it asks the library. */
    gsys_RemoveSource(&app_ModsSource);
    mods_Stop();
}
