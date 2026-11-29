/**
 * @file writeauto.c
 * @brief WRITEAUTO module (WRITEANIM=insane_auto) -- the auto-format
 *        writer that delegates to the published WRITEANIM writers.
 *
 * See writeauto.h. Unlike readauto, Open makes a single pass over the
 * writers (CanWrite takes only the filename), and the first sub-writer Open
 * failure ends the search.
 *
 * Namespace prefix: writeauto_
 * Original source file: Writauto.c (F:\\btm\\INSANE\\source\\image\\Writauto.c)
 */

#include "writeauto/writeauto.h"

#include <stddef.h>

/* ------------------------------------------------------------------ */
/*  String-literal constants (Writauto.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_WRITEAUTO_63606C[] = "LECMODULE=insane_writeauto";
static char WRITEANIM_INSANE_AUTO_636088[]      = "WRITEANIM=insane_auto";
static char WRITEANIM_INSANE_AUTO_6360A0[]      = "WRITEANIM=insane_auto";
static char LECMODULE_INSANE_WRITEAUTO_6360B8[] = "LECMODULE=insane_writeauto";

static char MEMORY_WORKSPACE_6360D4[] = "MEMORY.workspace";
static char FILE_IO_6360E8[]          = "FILE.io";

static const char WRITE_AUTO_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6360F0[] =
    "WriteAuto Module: Cannot allocate memory services.";
static const char WRITE_AUTO_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636124[] =
    "WriteAuto Module: Cannot allocate file services.";

static char AUTO_WRITER_636158[] = "Auto Writer";
static char WRITES_AN_ANIMATION_FILE_AUTOMATICALLY_USING_PUBLISHED_MODULES_636164[] =
    "Writes an animation file automatically using published modules.";
static char THIS_MODULE_SEARCHES_THE_SYSTEM_FOR_ALL_PUBLISHED_WRITEANIM_6361A4[] =
    "This module searches the system for all published WRITEANIM modules "
    "and queries them in sequence from earliest to latest to see if any of "
    "them are compatible with a given filename. If found, that format is "
    "used to save the file. ";

static char WRITEANIM_63628C[]          = "WRITEANIM";
static char WRITEANIM_636298[]          = "WRITEANIM";
static char WRITEANIM_CHAINTO_6362A4[]  = "WRITEANIM.chainto";
static const char WRITAUTO_C_6362B8[]   = "F:\\btm\\INSANE\\source\\image\\Writauto.c";
static char WRITEANIM_6362E0[]          = "WRITEANIM";
static char WRITEANIM_6362EC[]          = "WRITEANIM";
static char WRITEANIM_CHAINTO_6362F8[]  = "WRITEANIM.chainto";
static const char WRITE_AUTO_MODULE_CANNOT_RECOGNIZE_FILE_TYPE_63630C[] =
    "WriteAuto Module: Cannot Recognize File Type";
static const char WRITAUTO_C_63633C[]   = "F:\\btm\\INSANE\\source\\image\\Writauto.c";
static const char WRITAUTO_C_636364[]   = "F:\\btm\\INSANE\\source\\image\\Writauto.c";
static const char WRITAUTO_C_63638C[]   = "F:\\btm\\INSANE\\source\\image\\Writauto.c";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                     */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *writeauto_MemoryService_6C52B4;
struct stdfile_file_vtable   *writeauto_FileService_6C52B8;
struct lec_share             *writeauto_Share_6C52BC;
void                         *writeauto_Config_6C52C0;

/* Empty string returned by GetInfo for unknown queries (.bss @ 0x6C52C4). */
static char writeauto_EmptyString_6C52C4[4];

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                 */
/* ------------------------------------------------------------------ */

struct lec_module_vtable writeauto_ModuleVtable_636038 =
{
    &writeauto_Init_536830,
    &writeauto_Shutdown_536871,
    &writeauto_Startup_536897,
    &writeauto_Cleanup_536914
};

/* The slot types use opaque handles; each implementation keeps its own
   typed signature and is cast to the slot type. */
struct insane_writeanim_vtable writeauto_WriteanimVtable_636048 =
{
    &writeauto_GetInfo_53693D,
    (int  (__cdecl *)(void **, char *))&writeauto_Open_536A95,
    (void (__cdecl *)(void **))&writeauto_Close_536C18,
    (int  (__cdecl *)(void *, int, int, int))&writeauto_PassThrough3_536C79,
    (int  (__cdecl *)(void *, struct insane_bitmap *, hal_color_rgba *))&writeauto_WriteFrame_536CA5,
    &writeauto_OpenWriteClose_536CCD,
    (int  (__cdecl *)(char *))&writeauto_CanWrite_536A8E,
    (int  (__cdecl *)(void *, int, int, int, int, int))&writeauto_PassThrough7_536D1B,
    (int  (__cdecl *)(void *, int, int, int, int, int))&writeauto_PassThrough8_536D4F
};

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl writeauto_Init_536830(struct lec_share *share, void *param)
{
    writeauto_Share_6C52BC = share;
    writeauto_Config_6C52C0 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_WRITEAUTO_63606C, &writeauto_ModuleVtable_636038);
    writeauto_Share_6C52BC->RegisterService_50BB16(WRITEANIM_INSANE_AUTO_636088, &writeauto_WriteanimVtable_636048);
    return 0;
}

int __cdecl writeauto_Shutdown_536871(void)
{
    writeauto_Share_6C52BC->UnregisterService_50BBDE(WRITEANIM_INSANE_AUTO_6360A0);
    return writeauto_Share_6C52BC->UnregisterService_50BBDE(LECMODULE_INSANE_WRITEAUTO_6360B8);
}

int __cdecl writeauto_Startup_536897(void)
{
    writeauto_MemoryService_6C52B4 = (struct memory_buffers_vtable *)
        writeauto_Share_6C52BC->GetService_50BC78(MEMORY_WORKSPACE_6360D4, writeauto_Config_6C52C0);
    writeauto_FileService_6C52B8 = (struct stdfile_file_vtable *)
        writeauto_Share_6C52BC->GetService_50BC78(FILE_IO_6360E8, writeauto_Config_6C52C0);
    if (writeauto_MemoryService_6C52B4)
    {
        if (writeauto_FileService_6C52B8)
        {
            return 0;
        }
        else
        {
            writeauto_Share_6C52BC->Printf_50C66C(WRITE_AUTO_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636124);
            return -1;
        }
    }
    else
    {
        writeauto_Share_6C52BC->Printf_50C66C(WRITE_AUTO_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6360F0);
        return -1;
    }
}

void __cdecl writeauto_Cleanup_536914(void)
{
    writeauto_Share_6C52BC->ReleaseService_50BDBD(writeauto_MemoryService_6C52B4);
    writeauto_Share_6C52BC->ReleaseService_50BDBD(writeauto_FileService_6C52B8);
}

/* ------------------------------------------------------------------ */
/*  WRITEANIM slots                                                     */
/* ------------------------------------------------------------------ */

char *__cdecl writeauto_GetInfo_53693D(int query)
{
    int subQuery;
    int readerIndex;
    char *service;
    char *extension;
    int readerCount;
    struct insane_writeanim_vtable *reader;

    switch (query)
    {
        case 0:
            return AUTO_WRITER_636158;
        case 1:
            return WRITES_AN_ANIMATION_FILE_AUTOMATICALLY_USING_PUBLISHED_MODULES_636164;
        case 2:
            return THIS_MODULE_SEARCHES_THE_SYSTEM_FOR_ALL_PUBLISHED_WRITEANIM_6361A4;
    }
    if (query < 100 || query >= 120)
        return writeauto_EmptyString_6C52C4;
    /* extension is returned only after the loop has stored a string that took
       query below 100; the NULL start value is never returned. */
    extension = NULL;
    readerCount = writeauto_Share_6C52BC->GetObjectsOfTypeCount_50C1B2(WRITEANIM_63628C);
    for (readerIndex = 0; readerIndex < readerCount && query >= 100; ++readerIndex)
    {
        service = (char *)writeauto_Share_6C52BC->FindService_50BFB8(WRITEANIM_636298, readerIndex);
        if (service)
        {
            reader = (struct insane_writeanim_vtable *)
                writeauto_Share_6C52BC->GetService_50BC78(WRITEANIM_CHAINTO_6362A4, service);
            if (reader)
            {
                if (reader != &writeauto_WriteanimVtable_636048)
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
                writeauto_Share_6C52BC->ReleaseService_50BDBD(reader);
            }
        }
    }
    if (query >= 100)
        return writeauto_EmptyString_6C52C4;
    return extension;
}

int __cdecl writeauto_CanWrite_536A8E(void)
{
    return 0;
}

int __cdecl writeauto_Open_536A95(struct writeauto_wrapper **outHandle, char *filename)
{
    int openResult;
    int readerIndex;
    char *service;
    struct writeauto_wrapper *wrapper;
    int readerCount;

    wrapper = (struct writeauto_wrapper *)writeauto_MemoryService_6C52B4->Alloc_55032D(8, WRITAUTO_C_6362B8, 228);
    if (wrapper == NULL)
        return (wrapper != NULL) - 1;
    readerCount = writeauto_Share_6C52BC->GetObjectsOfTypeCount_50C1B2(WRITEANIM_6362E0);
    for (readerIndex = 0; readerIndex < readerCount; ++readerIndex)
    {
        service = (char *)writeauto_Share_6C52BC->FindService_50BFB8(WRITEANIM_6362EC, readerIndex);
        if (service)
        {
            wrapper->writer = (struct insane_writeanim_vtable *)
                writeauto_Share_6C52BC->GetService_50BC78(WRITEANIM_CHAINTO_6362F8, service);
            if (wrapper->writer)
            {
                if (wrapper->writer != &writeauto_WriteanimVtable_636048 && wrapper->writer->CanWrite(filename))
                {
                    openResult = wrapper->writer->Open(&wrapper->subHandle, filename);
                    if (openResult)
                    {
                        writeauto_Share_6C52BC->ReleaseService_50BDBD(wrapper->writer);
                        if (wrapper)
                            writeauto_MemoryService_6C52B4->Free_550477(wrapper, WRITAUTO_C_636364, 261);
                        return openResult;
                    }
                    else
                    {
                        *outHandle = wrapper;
                        return 0;
                    }
                }
                writeauto_Share_6C52BC->ReleaseService_50BDBD(wrapper->writer);
            }
        }
    }
    writeauto_Share_6C52BC->Printf_50C66C(WRITE_AUTO_MODULE_CANNOT_RECOGNIZE_FILE_TYPE_63630C);
    if (wrapper)
        writeauto_MemoryService_6C52B4->Free_550477(wrapper, WRITAUTO_C_63633C, 253);
    return -1;
}

void __cdecl writeauto_Close_536C18(struct writeauto_wrapper **handlePtr)
{
    struct writeauto_wrapper *wrapper;

    wrapper = *handlePtr;
    (*handlePtr)->writer->Close(&(*handlePtr)->subHandle);
    writeauto_Share_6C52BC->ReleaseService_50BDBD(wrapper->writer);
    if (*handlePtr)
        writeauto_MemoryService_6C52B4->Free_550477(*handlePtr, WRITAUTO_C_63638C, 281);
    *handlePtr = NULL;
}

int __cdecl writeauto_PassThrough3_536C79(struct writeauto_wrapper *wrapper, int a2, int a3, int a4)
{
    return wrapper->writer->sub_0C(wrapper->subHandle, a2, a3, a4);
}

int __cdecl writeauto_WriteFrame_536CA5(struct writeauto_wrapper *wrapper, struct insane_bitmap *bitmap,
                                        struct hal_color_rgba *palette)
{
    return wrapper->writer->WriteFrame(wrapper->subHandle, bitmap, palette);
}

int __cdecl writeauto_OpenWriteClose_536CCD(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                            char *filename)
{
    struct writeauto_wrapper *outHandle;
    int status;

    status = writeauto_Open_536A95(&outHandle, filename);
    if (!status)
    {
        status = writeauto_WriteFrame_536CA5(outHandle, bitmap, palette);
        writeauto_Close_536C18(&outHandle);
    }
    return status;
}

int __cdecl writeauto_PassThrough7_536D1B(struct writeauto_wrapper *wrapper, int a2, int a3, int a4,
                                          int a5, int a6)
{
    return wrapper->writer->sub_1C(wrapper->subHandle, a2, a3, a4, a5, a6);
}

int __cdecl writeauto_PassThrough8_536D4F(struct writeauto_wrapper *wrapper, int a2, int a3, int a4,
                                          int a5, int a6)
{
    return wrapper->writer->sub_20(wrapper->subHandle, a2, a3, a4, a5, a6);
}
