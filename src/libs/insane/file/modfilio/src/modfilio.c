/**
 * @file modfilio.c
 * @brief FILIO layer that gives the files of mods in place of those in the BUNDLE files (see modfilio/modfilio.h).
 *
 * The mods library opens and reads the files. It has no position, so the handle keeps it. A handle on a file of a mod
 * never changes to the original file, also when a read fails.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "insane/bundle.h"
#include "insane/memory.h"
#include "modfilio/modfilio.h"
#include "mods/mods.h"

/* lecshare removes spaces from the names of services in place, so they are arrays. */
static char modfilio_ModuleName[] = "LECMODULE=modfilio";
static char modfilio_FilioName[] = "FILIO=modfilio";

/** For the memory service, which records who asks. */
static const char modfilio_FileName[] = "modfilio.c";

/** Commands to the layers. They look like names of files but open nothing. */
static const char *const modfilio_Commands[] = {"$PRE_DISK_SWAP$", "$CACHE_PRE_DISK_SWAP$"};

/**
 * The string table of the menu, as the game asks for it. It lies next to the archives and not below the data path. This
 * is the only path outside the data of the BUNDLE files that a mod answers for.
 */
static const char modfilio_LanguageTablePath[] = ".\\" MODS_LANGUAGE_TABLE;

/** An open file: one of a mod, or a handle of the next layer. */
struct modfilio_handle
{
    struct mods_file *file; /**< The file of a mod; NULL for one of the next layer. */
    int position;           /**< Position in the file of a mod, from 0 to its size. */
    void *next;             /**< Handle of the next layer. */
};

static struct lec_share *modfilio_Share;
static void *modfilio_Config;
static struct insane_filio_vtable *modfilio_Next;
static struct memory_buffers_vtable *modfilio_Memory;

/* ------------------------------------------------------------------ */
/*  Open and Close                                                     */
/* ------------------------------------------------------------------ */

static bool modfilio_IsCommand(const char *path)
{
    for (size_t i = 0; i < sizeof(modfilio_Commands) / sizeof(modfilio_Commands[0]); ++i)
    {
        if (strcmp(path, modfilio_Commands[i]) == 0)
        {
            return true;
        }
    }

    return false;
}

/** Tells whether bundle would look for a file in its archives in this mode. */
static bool modfilio_IsReadMode(const char *mode)
{
    return (mode[0] == 'r' || mode[0] == 'R') && mode[1] != '+' && (mode[1] == '\0' || mode[2] != '+');
}

/** Opens the file of a mod for a path; NULL when there is none. */
static struct mods_file *modfilio_OpenModFile(const char *path, const char *mode)
{
    char fullPath[BUNDLE_FULL_PATH_SIZE];

    if (!modfilio_IsReadMode(mode))
    {
        return NULL;
    }

    if (strcmp(path, modfilio_LanguageTablePath) == 0)
    {
        return mods_OpenFile(MODS_ARCHIVE_NONE, NULL, MODS_LANGUAGE_TABLE);
    }

    if (!bundle_GetFullPath(path, fullPath))
    {
        return NULL;
    }

    /* The names in the bundles are upper case, and the mods library compares the case. */
    for (char *character = fullPath; *character != '\0'; ++character)
    {
        if (*character >= 'a' && *character <= 'z')
        {
            *character = (char)(*character - 'a' + 'A');
        }
    }

    return mods_OpenFile(MODS_ARCHIVE_BUNDLE, NULL, fullPath);
}

/** Passes a command on. By the contract it gives no file. */
static void *modfilio_RunCommand(const char *path, const char *mode)
{
    void *next = modfilio_Next->Open(path, mode);

    if (next != NULL)
    {
        modfilio_Next->Close(next);
    }

    return NULL;
}

static void *__cdecl modfilio_Open(const char *path, const char *mode)
{
    struct modfilio_handle *handle;

    if (modfilio_IsCommand(path))
    {
        return modfilio_RunCommand(path, mode);
    }

    /* The handle comes first: without memory for it no file of a mod is opened and logged. */
    handle = (struct modfilio_handle *)modfilio_Memory->Alloc_55032D((int)sizeof(*handle), modfilio_FileName, __LINE__);

    if (handle == NULL)
    {
        return NULL;
    }

    handle->file = modfilio_OpenModFile(path, mode);
    handle->position = 0;
    handle->next = handle->file == NULL ? modfilio_Next->Open(path, mode) : NULL;

    if (handle->file == NULL && handle->next == NULL)
    {
        modfilio_Memory->Free_550477(handle, modfilio_FileName, __LINE__);
        return NULL;
    }

    return handle;
}

static int __cdecl modfilio_Close(void *handle)
{
    struct modfilio_handle *opened = (struct modfilio_handle *)handle;

    if (opened->file != NULL)
    {
        mods_CloseFile(opened->file);
    }
    else
    {
        modfilio_Next->Close(opened->next);
    }

    modfilio_Memory->Free_550477(opened, modfilio_FileName, __LINE__);

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Reading, writing and the position                                  */
/* ------------------------------------------------------------------ */

static int __cdecl modfilio_Read(void *handle, void *buffer, int size)
{
    struct modfilio_handle *opened = (struct modfilio_handle *)handle;
    int rest;

    if (opened->file == NULL)
    {
        return modfilio_Next->Read(opened->next, buffer, size);
    }

    rest = mods_GetFileSize(opened->file) - opened->position;

    if (size > rest)
    {
        size = rest;
    }

    if (size <= 0 || !mods_ReadFile(opened->file, opened->position, size, buffer))
    {
        return 0;
    }

    opened->position += size;

    return size;
}

static int __cdecl modfilio_Write(void *handle, void *data, unsigned int size)
{
    struct modfilio_handle *opened = (struct modfilio_handle *)handle;

    return opened->file == NULL ? modfilio_Next->Write(opened->next, data, size) : 0;
}

static int __cdecl modfilio_Tell(void *handle)
{
    struct modfilio_handle *opened = (struct modfilio_handle *)handle;

    return opened->file == NULL ? modfilio_Next->Tell(opened->next) : opened->position;
}

/** The position in a file of a mod stays between 0 and its size, as in a file of a bundle. */
static int __cdecl modfilio_Seek(void *handle, int offset, int origin)
{
    struct modfilio_handle *opened = (struct modfilio_handle *)handle;
    int64_t position;
    int size;

    if (opened->file == NULL)
    {
        return modfilio_Next->Seek(opened->next, offset, origin);
    }

    size = mods_GetFileSize(opened->file);

    switch (origin)
    {
        case 0:
            position = offset;
            break;
        case 1:
            position = (int64_t)opened->position + offset;
            break;
        case 2:
            position = (int64_t)size + offset;
            break;
        default:
            position = opened->position;
            break;
    }

    if (position < 0)
    {
        position = 0;
    }
    else if (position > size)
    {
        position = size;
    }

    opened->position = (int)position;

    return 0;
}

static int __cdecl modfilio_Flush(void *handle)
{
    struct modfilio_handle *opened = (struct modfilio_handle *)handle;

    return opened->file == NULL ? modfilio_Next->Flush(opened->next) : 0;
}

struct insane_filio_vtable modfilio_FilioVtable = {
    modfilio_Open, modfilio_Close, modfilio_Read, modfilio_Write, modfilio_Tell, modfilio_Seek, modfilio_Flush,
};

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

static struct lec_module_vtable modfilio_ModuleVtable = {
    modfilio_Init,
    modfilio_Shutdown,
    modfilio_Startup,
    modfilio_Cleanup,
};

int __cdecl modfilio_Init(struct lec_share *share, void *param)
{
    modfilio_Share = share;
    modfilio_Config = param;
    share->RegisterService_50BB16(modfilio_ModuleName, &modfilio_ModuleVtable);
    share->RegisterService_50BB16(modfilio_FilioName, &modfilio_FilioVtable);

    return 0;
}

int __cdecl modfilio_Shutdown(void)
{
    modfilio_Share->UnregisterService_50BBDE(modfilio_FilioName);

    return modfilio_Share->UnregisterService_50BBDE(modfilio_ModuleName);
}

int __cdecl modfilio_Startup(void)
{
    modfilio_Next = (struct insane_filio_vtable *)modfilio_Share->GetService_50BC78("FILIO.chainto", modfilio_Config);
    modfilio_Memory =
        (struct memory_buffers_vtable *)modfilio_Share->GetService_50BC78("MEMORY.buffers", modfilio_Config);

    if (modfilio_Next != NULL && modfilio_Memory != NULL)
    {
        return 0;
    }

    /* A module that does not start gets no cleanup. */
    modfilio_Share->Printf_50C66C("Modfilio Module: Cannot allocate %s services.",
                                  modfilio_Next == NULL ? "filio" : "memory");
    modfilio_Cleanup();

    return -1;
}

void __cdecl modfilio_Cleanup(void)
{
    if (modfilio_Next != NULL)
    {
        modfilio_Share->ReleaseService_50BDBD(modfilio_Next);
        modfilio_Next = NULL;
    }

    if (modfilio_Memory != NULL)
    {
        modfilio_Share->ReleaseService_50BDBD(modfilio_Memory);
        modfilio_Memory = NULL;
    }
}
