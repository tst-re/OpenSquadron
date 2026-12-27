/**
 * @file filio_replacing_layer.c
 * @brief A FILIO layer that puts files before those of the bundles (see filio_replacing_layer.h).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "filio_replacing_layer.h"
#include "filio_test_layers.h"
#include "insane/bundle.h"

/* An open file: the layer that serves it and its handle there. */
struct replacing_handle
{
    struct insane_filio_vtable *layer;
    void *file;
};

/* Opens the file that replaces @p path; NULL when there is none. */
static void *open_replacement(const char *path, const char *mode)
{
    char full_path[BUNDLE_FULL_PATH_SIZE];
    char name[BUNDLE_FULL_PATH_SIZE + sizeof(TEST_REPLACING_FOLDER)];
    const struct test_filio_file *file;

    if (mode[0] != 'r' || strchr(mode, '+') != NULL || !bundle_GetFullPath(path, full_path))
    {
        return NULL;
    }

    snprintf(name, sizeof(name), "%s%s", TEST_REPLACING_FOLDER, full_path);
    file = test_filio_FindFile(name);

    if (file == NULL || strcmp(file->name, name) != 0)
    {
        return NULL;
    }

    return test_filio_Memory.Open(name, mode);
}

static void *__cdecl replacing_Open(const char *path, const char *mode)
{
    struct replacing_handle opened = {&test_filio_Memory, open_replacement(path, mode)};
    struct replacing_handle *handle;

    if (opened.file == NULL)
    {
        opened.layer = &bundle_FilioVtable_634850;
        opened.file = opened.layer->Open(path, mode);
    }

    if (opened.file == NULL)
    {
        return NULL;
    }

    handle = (struct replacing_handle *)malloc(sizeof(*handle));

    if (handle == NULL)
    {
        opened.layer->Close(opened.file);
        return NULL;
    }

    *handle = opened;

    return handle;
}

static int __cdecl replacing_Close(void *handle)
{
    struct replacing_handle *opened = (struct replacing_handle *)handle;

    opened->layer->Close(opened->file);
    free(opened);

    return 0;
}

static int __cdecl replacing_Read(void *handle, void *buffer, int size)
{
    struct replacing_handle *opened = (struct replacing_handle *)handle;

    return opened->layer->Read(opened->file, buffer, size);
}

static int __cdecl replacing_Write(void *handle, void *data, unsigned int size)
{
    struct replacing_handle *opened = (struct replacing_handle *)handle;

    return opened->layer->Write(opened->file, data, size);
}

static int __cdecl replacing_Tell(void *handle)
{
    struct replacing_handle *opened = (struct replacing_handle *)handle;

    return opened->layer->Tell(opened->file);
}

static int __cdecl replacing_Seek(void *handle, int offset, int origin)
{
    struct replacing_handle *opened = (struct replacing_handle *)handle;

    return opened->layer->Seek(opened->file, offset, origin);
}

static int __cdecl replacing_Flush(void *handle)
{
    struct replacing_handle *opened = (struct replacing_handle *)handle;

    return opened->layer->Flush(opened->file);
}

struct insane_filio_vtable test_replacing_Filio = {
    replacing_Open, replacing_Close, replacing_Read, replacing_Write, replacing_Tell, replacing_Seek, replacing_Flush,
};
