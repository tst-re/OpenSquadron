/**
 * @file polyglot.c
 * @brief POLYGLOT localization string table (contracts are documented in polyglot.h).
 *
 * Original: Polyglot.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdlib.h>  /* qsort, bsearch */
#include <string.h>  /* strchr, strcmp, strncpy, strlen, _strupr */

#include "polyglot/polyglot.h"

/* ------------------------------------------------------------------ */
/*  String-literal constants (Polyglot.c .rdata).                      */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_POLYGLOT_6392C8[] = "LECMODULE=insane_polyglot";
static char POLYGLOT_INSANE_POLYGLOT_6392E4[]  = "POLYGLOT=insane_polyglot";
static char       POLYGLOT_INSANE_POLYGLOT_639300[]  = "POLYGLOT=insane_polyglot"; /* writable: UnregisterService strips in place */
static char       LECMODULE_INSANE_POLYGLOT_63931C[] = "LECMODULE=insane_polyglot"; /* writable: UnregisterService strips in place */
static const char MEMORY_WORKSPACE_639338[] = "MEMORY.workspace";
static const char FILE_IO_63934C[]          = "FILE.io";
static const char POLYGLOT_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_639354[] = "Polyglot Module: Cannot allocate memory services.";
static const char POLYGLOT_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_639388[]   = "Polyglot Module: Cannot allocate file services.";
static const char POLYGLOT_C[] = "F:\\btm\\insane\\source\\resource\\Polyglot.c";
static char RB_6393E4[] = "rb";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *polyglot_MemoryService_6CF62C;
struct insane_filio_vtable   *polyglot_FileService_6CF630;
struct polyglot_handle       *polyglot_DefaultHandle_6CF634;
struct lec_share             *polyglot_Share_6CF638;
void                         *polyglot_Config_6CF63C;

struct lec_module_vtable polyglot_ModuleVtable_6392A8 = {
    &polyglot_InitPolyglotModule_550D40,
    &polyglot_Shutdown_550D81,
    &polyglot_Startup_550DA7,
    (void (__cdecl *)(void)) & polyglot_Cleanup_550E24,
};

struct polyglot_vtable polyglot_PolyglotVtable_6392B8 = {
    &polyglot_Load_550E4D,
    &polyglot_Free_55113D,
    &polyglot_GetString_5511FD,
    &polyglot_SetMode_551354,
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl polyglot_InitPolyglotModule_550D40(struct lec_share *share, void *param)
{
    polyglot_Share_6CF638 = share;
    polyglot_Config_6CF63C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_POLYGLOT_6392C8, &polyglot_ModuleVtable_6392A8);
    polyglot_Share_6CF638->RegisterService_50BB16(POLYGLOT_INSANE_POLYGLOT_6392E4, &polyglot_PolyglotVtable_6392B8);
    return 0;
}

int polyglot_Shutdown_550D81(void)
{
    polyglot_Share_6CF638->UnregisterService_50BBDE(POLYGLOT_INSANE_POLYGLOT_639300);
    return polyglot_Share_6CF638->UnregisterService_50BBDE(LECMODULE_INSANE_POLYGLOT_63931C);
}

int polyglot_Startup_550DA7(void)
{
    polyglot_MemoryService_6CF62C =
        (struct memory_buffers_vtable *)polyglot_Share_6CF638->GetService_50BC78(MEMORY_WORKSPACE_639338, polyglot_Config_6CF63C);
    polyglot_FileService_6CF630 =
        (struct insane_filio_vtable *)polyglot_Share_6CF638->GetService_50BC78(FILE_IO_63934C, polyglot_Config_6CF63C);
    if (polyglot_MemoryService_6CF62C)
    {
        if (polyglot_FileService_6CF630)
        {
            return 0;
        }
        else
        {
            polyglot_Share_6CF638->Printf_50C66C(POLYGLOT_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_639388);
            return -1;
        }
    }
    else
    {
        polyglot_Share_6CF638->Printf_50C66C(POLYGLOT_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_639354);
        return -1;
    }
}

int polyglot_Cleanup_550E24(void)
{
    polyglot_Share_6CF638->ReleaseService_50BDBD(polyglot_MemoryService_6CF62C);
    return polyglot_Share_6CF638->ReleaseService_50BDBD(polyglot_FileService_6CF630);
}

/* ------------------------------------------------------------------ */
/*  Table load / free.                                                 */
/* ------------------------------------------------------------------ */

/* Guard: the first CR at or after @p line, or @p end
 * when the text has no more. The original searches with
 * polyglot_FindChar_5510EE, which stops at a NUL and returns NULL. */
static const char *polyglot_FindLineEnd(const char *line, const char *end)
{
    while (line < end && *line != 13)
    {
        ++line;
    }
    return line;
}

int __cdecl polyglot_Load_550E4D(struct polyglot_handle **outHandle, const char *path)
{
    struct polyglot_handle *handle;
    void *file;
    char *valuePos;
    int i;
    char *tab;
    const char *crPos;
    int magic;
    int size;
    char *cursor;
    int index;

    if (!outHandle)
        outHandle = &polyglot_DefaultHandle_6CF634;
    handle = (struct polyglot_handle *)polyglot_MemoryService_6CF62C->Alloc_55032D(16, POLYGLOT_C, 199);
    if (handle != 0)
    {
        *outHandle = handle;
        handle->mode = 0;
        /* Guard: an empty table until the file is read, so a missing file
         * gives the fallback in polyglot_GetString_5511FD. The original
         * leaves these fields uninitialised and works only on a zeroed heap. */
        handle->rawData = 0;
        handle->strings = 0;
        handle->stringCount = 0;
        file = polyglot_FileService_6CF630->Open((char *)path, RB_6393E4);
        if (file)
        {
            /* Guard: a file shorter than 4 bytes leaves
             * magic as 0 instead of stack garbage. */
            magic = 0;
            polyglot_FileService_6CF630->Read(file, &magic, 4);
            polyglot_FileService_6CF630->Seek(file, 0, 2);
            size = polyglot_FileService_6CF630->Tell(file);
            polyglot_FileService_6CF630->Seek(file, 0, 0);
            /* Guard: a size the file service cannot
             * report loads nothing. */
            if (size < 0)
            {
                polyglot_FileService_6CF630->Close(file);
                return 1;
            }
            /* Guard: two bytes more for two NULs after
             * the text, so the last line ends inside the buffer even without
             * CR LF; and an allocation failure loads nothing. */
            handle->rawData = (char *)polyglot_MemoryService_6CF62C->Alloc_55032D(size + 2, POLYGLOT_C, 220);
            if (!handle->rawData)
            {
                polyglot_FileService_6CF630->Close(file);
                return 1;
            }
            polyglot_FileService_6CF630->Read(file, handle->rawData, size);
            polyglot_FileService_6CF630->Close(file);
            if (size >= 4 && magic == 'ENCR')
            {
                size -= 4;
                for (i = 0; i < size; ++i)
                    handle->rawData[i] = handle->rawData[i + 4] ^ 0xDD;
            }
            handle->rawData[size] = 0;
            handle->rawData[size + 1] = 0;
            /* Guard: an empty text has no lines; the
             * original counts one and reads before the buffer. */
            if (size == 0)
            {
                return 0;
            }
            /* A line ends at CR; the next starts two bytes later, after the LF.
             * Guard: a line without CR ends at the end of
             * the text; the original continues from NULL + 2. */
            handle->stringCount = 0;
            cursor = handle->rawData;
            do
            {
                cursor = (char *)polyglot_FindLineEnd(cursor, &handle->rawData[size]) + 2;
                ++handle->stringCount;
            } while (cursor < &handle->rawData[size - 1]);
            handle->strings = (char **)polyglot_MemoryService_6CF62C->Alloc_55032D(4 * handle->stringCount, POLYGLOT_C, 240);
            /* Guard: without the key table nothing is
             * loaded. */
            if (!handle->strings)
            {
                polyglot_MemoryService_6CF62C->Free_550477(handle->rawData, POLYGLOT_C, 298);
                handle->rawData = 0;
                handle->stringCount = 0;
                return 1;
            }
            cursor = handle->rawData;
            index = 0;
            do
            {
                crPos = polyglot_FindLineEnd(cursor, &handle->rawData[size]);
                *(char *)crPos = 0;
                tab = strchr(cursor, 9);
                if (tab)
                {
                    *tab = 0;
                    for (valuePos = tab + 1;; *valuePos = 10)
                    {
                        valuePos = (char *)polyglot_FindChar_5510EE(valuePos, 11);
                        if (!valuePos)
                        {
                            break;
                        }
                    }
                }
                else
                {
                    /* Guard: a line without TAB is a key
                     * with an empty value (the LF after it becomes a NUL); the
                     * original reads from NULL + 1. */
                    *(char *)(crPos + 1) = 0;
                }
                _strupr(cursor);
                handle->strings[index++] = cursor;
                cursor = (char *)(crPos + 2);
            } while (crPos + 2 < &handle->rawData[size - 1]);
            qsort(handle->strings, handle->stringCount, 4u, polyglot_CompareKeys_551124);
            return 0;
        }
        else
        {
            return 1;
        }
    }
    else
    {
        *outHandle = 0;
        return 1;
    }
}

const char *__cdecl polyglot_FindChar_5510EE(const char *str, char c)
{
    while (*str && *str != c)
        ++str;
    if (*str)
        return str;
    else
        return 0;
}

int __cdecl polyglot_CompareKeys_551124(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

struct polyglot_handle **__cdecl polyglot_Free_55113D(struct polyglot_handle **handlePtr)
{
    struct polyglot_handle **result;
    struct polyglot_handle *table;

    if (!handlePtr)
        handlePtr = &polyglot_DefaultHandle_6CF634;
    result = handlePtr;
    table = *handlePtr;
    if (*handlePtr)
    {
        if (table->rawData)
        {
            polyglot_MemoryService_6CF62C->Free_550477(table->rawData, POLYGLOT_C, 298);
            table->rawData = 0;
        }
        if (table->strings)
        {
            polyglot_MemoryService_6CF62C->Free_550477(table->strings, POLYGLOT_C, 299);
            table->strings = 0;
        }
        if (*handlePtr)
            polyglot_MemoryService_6CF62C->Free_550477(*handlePtr, POLYGLOT_C, 300);
        result = handlePtr;
        *handlePtr = 0;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Lookup.                                                             */
/* ------------------------------------------------------------------ */

const char *__cdecl polyglot_GetString_5511FD(struct polyglot_handle *handle, const char *keyPath)
{
    char *secondSlash;
    size_t keyLen;
    struct polyglot_handle *table;
    char *keyPtr;
    char keyBuf[100];
    const char **hit;
    char *cut;
    const char *fallback;

    table = handle;
    keyPtr = keyBuf;
    if (!handle)
        table = polyglot_DefaultHandle_6CF634;
    if (!keyPath)
        return 0;
    if (!*keyPath)
        return keyPath;
    if (*keyPath != 47)
        return keyPath;
    secondSlash = strchr(keyPath + 1, 47);
    fallback = secondSlash + 1;
    if (!secondSlash)
        fallback = keyPath;
    if (!table)
        return fallback;
    if (table->mode == 1)
        return keyPath;
    if (table->mode == 2)
        return fallback;
    if (!table->rawData)
        return fallback;
    strncpy(keyBuf, keyPath + 1, 0x63u);
    keyBuf[0x63] = 0; /* guard: strncpy leaves a key of 99 or more bytes unterminated */
    cut = strchr(keyBuf, 47);
    if (cut)
        *cut = 0;
    _strupr(keyBuf);
    hit = (const char **)bsearch(&keyPtr, table->strings, table->stringCount, 4u, polyglot_CompareKeys_551124);
    if (!hit)
        return fallback;
    keyLen = strlen(*hit);
    if ((*hit)[keyLen + 1])
        return &(*hit)[keyLen + 1];
    else
        return keyPath;
}

int __cdecl polyglot_SetMode_551354(struct polyglot_handle *handle, int param, int mode)
{
    struct polyglot_handle *table;

    table = handle;
    if (!handle)
        table = polyglot_DefaultHandle_6CF634;
    if (!table || param != 1)
        return -1;
    table->mode = mode;
    return 0;
}
