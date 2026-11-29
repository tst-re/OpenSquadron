/**
 * @file readauto.c
 * @brief READAUTO -- the auto-detecting image reader (publisher of
 *        @c READANIM=insane_auto / @ref insane_ReadAnim_708624). The whole
 *        module: lifecycle (Init / Shutdown / Startup / Cleanup), the query
 *        path (GetInfo / CanRead / OpenAndGetFrame) and the stream path
 *        (Open / Close / GetFrameInfo / GetFrame).
 *
 * READAUTO decodes nothing itself. Open walks every other module
 * registered under the @c READANIM service type (the format readers
 * ilbm, flic, pcx, gif, bm, tga, jpeg) in two CanRead passes and binds the
 * first reader that claims the file; the stream operations are forwarded
 * to that reader. The MEMORY workspace and FILE.io services are acquired
 * at Startup; only MEMORY is used here (the 8-byte wrapper).
 *
 * Original source file: Readauto.c (F:\btm\INSANE\source\image\Readauto.c)
 */

#include "readauto/readauto.h"

/* ------------------------------------------------------------------ */
/*  String-literal constants (Readauto.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READAUTO_63792C[] = "LECMODULE=insane_readauto";
static char READANIM_INSANE_AUTO_637948[]      = "READANIM=insane_auto";
static char READANIM_INSANE_AUTO_637960[]      = "READANIM=insane_auto";
static char LECMODULE_INSANE_READAUTO_637978[] = "LECMODULE=insane_readauto";
static char MEMORY_WORKSPACE_637994[]          = "MEMORY.workspace";
static char FILE_IO_6379A8[]                   = "FILE.io";

static const char READAUTO_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6379B0[] =
    "ReadAuto Module: Cannot allocate memory services.";
static const char READAUTO_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6379E4[] =
    "ReadAuto Module: Cannot allocate file services.";

static char AUTO_READER_637A14[] = "Auto Reader";
static char READS_AN_ANIMATION_FILE_AUTOMATICALLY_USING_PUBLISHED_MODULES_637A20[] =
    "Reads an animation file automatically using published modules.";
static char THIS_MODULE_SEARCHES_THE_SYSTEM_FOR_ALL_PUBLISHED_READANIM_637A60[] =
    "This module searches the system for all published READANIM modules and queries them "
    "in sequence from earliest to latest to see if any of them are compatible with a given "
    "file.  The check is first done using filenames only.  If none are found to match, "
    "data-level comparisons are done.";

static char READANIM_637B80[]         = "READANIM";
static char READANIM_637B8C[]         = "READANIM";
static char READANIM_CHAINTO_637B98[] = "READANIM.chainto";
static char READAOUT_C_637BAC[]       = "F:\\btm\\INSANE\\source\\image\\Readauto.c";
static char READANIM_637BD4[]         = "READANIM";
static char READANIM_637BE0[]         = "READANIM";
static char READANIM_CHAINTO_637BEC[] = "READANIM.chainto";
static const char READAUTO_MODULE_CANNOT_RECOGNIZE_FILE_TYPE_637C00[] =
    "ReadAuto Module: Cannot Recognize File Type";
static char READAOUT_C_637C2C[] = "F:\\btm\\INSANE\\source\\image\\Readauto.c";
static char READAOUT_C_637C54[] = "F:\\btm\\INSANE\\source\\image\\Readauto.c";
static char READAOUT_C_637C7C[] = "F:\\btm\\INSANE\\source\\image\\Readauto.c";

/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readauto_ModuleVtable_637900 = {
    &readauto_Init_53C9A0,
    &readauto_Shutdown_53C9E1,
    &readauto_Startup_53CA07,
    &readauto_Cleanup_53CA84,
};

/* Slot 6 is a 0-argument function: the (filename, pass) arguments of the
   vtable call stay on the stack unread (__cdecl, caller cleans up). */
struct insane_readanim_vtable readauto_ReadAnimVtable_637910 = {
    &readauto_GetInfo_53CAAD,
    (int (__cdecl *)(void **, char *))&readauto_Open_53CC53,
    (void (__cdecl *)(void **))&readauto_Close_53CE03,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *))&readauto_GetFrameInfo_53CE64,
    (int (__cdecl *)(void *, struct insane_bitmap *, hal_color_rgba *))&readauto_GetFrame_53CE98,
    &readauto_OpenAndGetFrame_53CC05,
    (int (__cdecl *)(char *, int))&readauto_CanRead_53CBFE,
};

struct memory_buffers_vtable *readauto_MemoryService_6C5C00;
struct stdfile_file_vtable   *readauto_FileService_6C5C04;
struct lec_share             *readauto_Share_6C5C08;
void                         *readauto_Config_6C5C0C;

/* The auto-reader's empty-string return slot (Readauto.c .bss @ 0x6C5C10). */
static char readauto_EmptyString_6C5C10[4];

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readauto_Init_53C9A0(struct lec_share *share, void *param)
{
    readauto_Share_6C5C08 = share;
    readauto_Config_6C5C0C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READAUTO_63792C, &readauto_ModuleVtable_637900);
    readauto_Share_6C5C08->RegisterService_50BB16(READANIM_INSANE_AUTO_637948, &readauto_ReadAnimVtable_637910);
    return 0;
}

int __cdecl readauto_Shutdown_53C9E1(void)
{
    readauto_Share_6C5C08->UnregisterService_50BBDE(READANIM_INSANE_AUTO_637960);
    return readauto_Share_6C5C08->UnregisterService_50BBDE(LECMODULE_INSANE_READAUTO_637978);
}

int __cdecl readauto_Startup_53CA07(void)
{
    readauto_MemoryService_6C5C00 =
        readauto_Share_6C5C08->GetService_50BC78(MEMORY_WORKSPACE_637994, readauto_Config_6C5C0C);
    readauto_FileService_6C5C04 =
        readauto_Share_6C5C08->GetService_50BC78(FILE_IO_6379A8, readauto_Config_6C5C0C);
    if (readauto_MemoryService_6C5C00)
    {
        if (readauto_FileService_6C5C04)
        {
            return 0;
        }
        else
        {
            readauto_Share_6C5C08->Printf_50C66C(READAUTO_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6379E4);
            return -1;
        }
    }
    else
    {
        readauto_Share_6C5C08->Printf_50C66C(READAUTO_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6379B0);
        return -1;
    }
}

void __cdecl readauto_Cleanup_53CA84(void)
{
    readauto_Share_6C5C08->ReleaseService_50BDBD(readauto_MemoryService_6C5C00);
    readauto_Share_6C5C08->ReleaseService_50BDBD(readauto_FileService_6C5C04);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readauto_GetInfo_53CAAD(int query)
{
    int subQuery;
    int readerIndex;
    char *service;
    char *extension = 0;   /* only returned after the loop assigned it */
    int readerCount;
    struct insane_readanim_vtable *reader;

    switch (query)
    {
        case 0:
            return AUTO_READER_637A14;
        case 1:
            return READS_AN_ANIMATION_FILE_AUTOMATICALLY_USING_PUBLISHED_MODULES_637A20;
        case 2:
            return THIS_MODULE_SEARCHES_THE_SYSTEM_FOR_ALL_PUBLISHED_READANIM_637A60;
    }
    if (query < 100 || query >= 120)
        return readauto_EmptyString_6C5C10;
    readerCount = readauto_Share_6C5C08->GetObjectsOfTypeCount_50C1B2(READANIM_637B80);
    for (readerIndex = 0; readerIndex < readerCount && query >= 100; ++readerIndex)
    {
        service = readauto_Share_6C5C08->FindService_50BFB8(READANIM_637B8C, readerIndex);
        if (service)
        {
            reader = readauto_Share_6C5C08->GetService_50BC78(READANIM_CHAINTO_637B98, service);
            if (reader)
            {
                if (reader != &readauto_ReadAnimVtable_637910)
                {
                    subQuery = 0;
                    do
                    {
                        extension = reader->GetInfo(subQuery + 100);
                        ++subQuery;
                        if (extension && *extension)
                            --query;
                    }
                    while (extension && *extension && query >= 100);
                }
                readauto_Share_6C5C08->ReleaseService_50BDBD(reader);
            }
        }
    }
    if (query >= 100)
        return readauto_EmptyString_6C5C10;
    return extension;
}

int __cdecl readauto_CanRead_53CBFE(void)
{
    return 0;
}

int __cdecl readauto_OpenAndGetFrame_53CC05(struct insane_bitmap *bitmap, hal_color_rgba *palette,
                                            char *filename)
{
    struct readauto_wrapper *outHandle;   /* written by Open only on success */
    int status;

    status = readauto_Open_53CC53(&outHandle, filename);
    if (!status)
    {
        status = readauto_GetFrame_53CE98(outHandle, bitmap, palette);
        readauto_Close_53CE03(&outHandle);
    }
    return status;
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readauto_Open_53CC53(struct readauto_wrapper **outHandle, char *filename)
{
    int openResult;
    int pass;
    int readerIndex;
    char *service;
    struct readauto_wrapper *wrapper;
    int readerCount;

    wrapper = readauto_MemoryService_6C5C00->Alloc_55032D(8, READAOUT_C_637BAC, 251);
    if (wrapper == 0)
        return (wrapper != 0) - 1;
    readerCount = readauto_Share_6C5C08->GetObjectsOfTypeCount_50C1B2(READANIM_637BD4);
    pass = 0;
LABEL_4:
    if (pass < 2)
    {
        for (readerIndex = 0;; ++readerIndex)
        {
            if (readerIndex >= readerCount)
            {
                ++pass;
                goto LABEL_4;
            }
            service = readauto_Share_6C5C08->FindService_50BFB8(READANIM_637BE0, readerIndex);
            if (service)
            {
                wrapper->reader = readauto_Share_6C5C08->GetService_50BC78(READANIM_CHAINTO_637BEC, service);
                if (wrapper->reader)
                {
                    if (wrapper->reader != &readauto_ReadAnimVtable_637910
                        && wrapper->reader->CanRead(filename, pass))
                    {
                        openResult = wrapper->reader->Open(&wrapper->subHandle, filename);
                        if (openResult)
                        {
                            /* A failing Open ends the search: no other reader is tried. */
                            readauto_Share_6C5C08->ReleaseService_50BDBD(wrapper->reader);
                            if (wrapper)
                                readauto_MemoryService_6C5C00->Free_550477(wrapper, READAOUT_C_637C54, 290);
                            return openResult;
                        }
                        else
                        {
                            *outHandle = wrapper;
                            return 0;
                        }
                    }
                    readauto_Share_6C5C08->ReleaseService_50BDBD(wrapper->reader);
                }
            }
        }
    }
    readauto_Share_6C5C08->Printf_50C66C(READAUTO_MODULE_CANNOT_RECOGNIZE_FILE_TYPE_637C00);
    if (wrapper)
        readauto_MemoryService_6C5C00->Free_550477(wrapper, READAOUT_C_637C2C, 280);
    return -1;
}

void __cdecl readauto_Close_53CE03(struct readauto_wrapper **handlePtr)
{
    struct readauto_wrapper *wrapper;

    wrapper = *handlePtr;
    (*handlePtr)->reader->Close(&(*handlePtr)->subHandle);
    readauto_Share_6C5C08->ReleaseService_50BDBD(wrapper->reader);
    if (*handlePtr)
        readauto_MemoryService_6C5C00->Free_550477(*handlePtr, READAOUT_C_637C7C, 310);
    *handlePtr = 0;
}

int __cdecl readauto_GetFrameInfo_53CE64(struct readauto_wrapper *wrapper, int *outWidth, int *outHeight,
                                         int *outDuration, int *outFormat, int *outFrameCount)
{
    return wrapper->reader->GetFrameInfo(wrapper->subHandle, outWidth, outHeight, outDuration, outFormat,
                                         outFrameCount);
}

int __cdecl readauto_GetFrame_53CE98(struct readauto_wrapper *wrapper, struct insane_bitmap *bitmap,
                                     hal_color_rgba *palette)
{
    return wrapper->reader->GetFrame(wrapper->subHandle, bitmap, palette);
}
