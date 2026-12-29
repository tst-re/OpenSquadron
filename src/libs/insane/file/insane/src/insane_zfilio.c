/**
 * @file insane_zfilio.c
 * @brief ZFilio layer of FILIO: unpacks gzip files while they are read.
 *
 * insane_zlib.c reads the gzip files. A seek only stores the position; the next read moves the gzip stream there.
 *
 * Source file of the original: zfilio.c.
 */

#include <limits.h>
#include <stdarg.h>
#include <string.h>

#include "insane/services.h"
#include "insane/zfilio.h"
#include "insane/zlib_gz.h"
#include "internal/insane_zfilio_internal.h"

/* ------------------------------------------------------------------ */
/*  Texts                                                              */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_ZFILIO[] = "LECMODULE=insane_zfilio";
static char FILIO_INSANE_ZFILIO[] = "FILIO=insane_zfilio";

static char FILIO_CHAINTO[] = "FILIO.chainto";
static char MEMORY_BUFFERS[] = "MEMORY.buffers";
static char VIRTHERC_DEBUG[] = "VIRTHERC.debug";

static char GZ_EXTENSION[] = ".gz";

/* Port change: a packed file is opened in this mode, also for "rt" and "R". The original passes the mode of the caller.
 * In text mode the C runtime then changes the packed data, and "R" is refused by the gzip reader, so the caller got the
 * packed bytes. */
static const char PACKED_FILE_MODE[] = "rb";

static char TOO_MANY_ZFILIO_EXTENSION_SET[] = "Too many zfilio extension set";
static const char ZFILE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] = "Zfile Module: Cannot allocate filio services.";
static const char ZFILE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] = "Zfile Module: Cannot allocate memory services.";
static char ZFILE_MEMORY_ALLOC_FAIL[] = "Zfile Memory Alloc fail";

/* Source file and line numbers of the original, for the memory service. */
static const char ZFILIO_C[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\zfilio\\zfilio.c";

/* ------------------------------------------------------------------ */
/*  State                                                              */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *zfilio_MemoryService_6B89AC;
struct lec_share *zfilio_Share_6B89B0;
struct virtherc_vtable *zfilio_DebugService_6B89B4;
void *zfilio_Config_6B89B8;
struct insane_filio_vtable *zfilio_FilioService_708690;

int zfilio_ExtensionCount_634498 = 1;
int zfilio_DebugFlags_634568 = 1;
char *zfilio_CompressedExtensions_6344A0[ZFILIO_MAX_EXTENSIONS] = {GZ_EXTENSION};

/* ------------------------------------------------------------------ */
/*  Tables                                                             */
/* ------------------------------------------------------------------ */

struct lec_module_vtable zfilio_ModuleVtable_634570 = {
    &zfilio_InitZFilioModule_51E020,
    &zfilio_Shutdown_51E0F6,
    &zfilio_Startup_51E11C,
    &zfilio_Cleanup_51E1B5,
};

struct insane_filio_vtable zfilio_FilioVtable_634580 = {
    (void *(__cdecl *)(const char *, const char *)) & zfilio_Open_51E1FA,
    (int(__cdecl *)(void *)) & zfilio_Close_51E3F9,
    (int(__cdecl *)(void *, void *, int)) & zfilio_Read_51E460,
    (int(__cdecl *)(void *, void *, unsigned int)) & zfilio_Write_51E515,
    (int(__cdecl *)(void *)) & zfilio_Tell_51E596,
    (int(__cdecl *)(void *, int, int)) & zfilio_Seek_51E5E1,
    (int(__cdecl *)(void *)) & zfilio_Flush_51E665,
};

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

int __cdecl zfilio_InitZFilioModule_51E020(struct lec_share *share, void *param)
{
    zfilio_Share_6B89B0 = share;
    zfilio_Config_6B89B8 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_ZFILIO, &zfilio_ModuleVtable_634570);
    zfilio_Share_6B89B0->RegisterService_50BB16(FILIO_INSANE_ZFILIO, &zfilio_FilioVtable_634580);

    return 0;
}

int __cdecl zfilio_Configure_51E061(int command, ...)
{
    va_list args;
    char *extension;

    va_start(args, command);

    while (command)
    {
        if (command != 1)
        {
            va_end(args);
            return -1;
        }

        /* Guard: taken also when the list is full. The original then read the value as the next command. */
        extension = va_arg(args, char *);

        if (zfilio_ExtensionCount_634498 < ZFILIO_MAX_EXTENSIONS)
        {
            zfilio_CompressedExtensions_6344A0[zfilio_ExtensionCount_634498++] = extension;
        }
        else if (zfilio_DebugService_6B89B4)
        {
            zfilio_DebugService_6B89B4->Printf_5B8A7E(TOO_MANY_ZFILIO_EXTENSION_SET);
        }

        command = va_arg(args, int);
    }

    va_end(args);

    return 0;
}

int __cdecl zfilio_Shutdown_51E0F6(void)
{
    zfilio_Share_6B89B0->UnregisterService_50BBDE(FILIO_INSANE_ZFILIO);

    return zfilio_Share_6B89B0->UnregisterService_50BBDE(LECMODULE_INSANE_ZFILIO);
}

int __cdecl zfilio_Startup_51E11C(void)
{
    zfilio_FilioService_708690 =
        (struct insane_filio_vtable *)zfilio_Share_6B89B0->GetService_50BC78(FILIO_CHAINTO, zfilio_Config_6B89B8);
    zfilio_MemoryService_6B89AC =
        (struct memory_buffers_vtable *)zfilio_Share_6B89B0->GetService_50BC78(MEMORY_BUFFERS, zfilio_Config_6B89B8);
    zfilio_DebugService_6B89B4 =
        (struct virtherc_vtable *)zfilio_Share_6B89B0->GetService_50BC78(VIRTHERC_DEBUG, zfilio_Config_6B89B8);

    if (!zfilio_FilioService_708690)
    {
        zfilio_Share_6B89B0->Printf_50C66C(ZFILE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
        return -1;
    }

    if (!zfilio_MemoryService_6B89AC)
    {
        zfilio_Share_6B89B0->Printf_50C66C(ZFILE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
        return -1;
    }

    return 0;
}

void __cdecl zfilio_Cleanup_51E1B5(void)
{
    zfilio_Share_6B89B0->ReleaseService_50BDBD(zfilio_FilioService_708690);
    zfilio_Share_6B89B0->ReleaseService_50BDBD(zfilio_MemoryService_6B89AC);

    if (zfilio_DebugService_6B89B4)
    {
        zfilio_Share_6B89B0->ReleaseService_50BDBD(zfilio_DebugService_6B89B4);

        /* Guard: zfilio_Configure_51E061 can run before the next start and would still use it. */
        zfilio_DebugService_6B89B4 = NULL;
    }
}

/* ------------------------------------------------------------------ */
/*  Open and Close                                                     */
/* ------------------------------------------------------------------ */

/* Port change: a "+", "w" or "a" at any place of the mode means writing. The original finds a "+" only as the second or
 * third character. It opens "rw" for packing, which cannot work on a handle of the next layer. */
static int zfilio_IsReadMode(const char *mode)
{
    return (*mode == 'r' || *mode == 'R') && !strpbrk(mode, "+wa");
}

/* Tells whether the text from the last dot of the path on is an extension of packed files. */
static int zfilio_HasCompressedExtension(const char *path)
{
    const char *ext = strrchr(path, '.');
    int i;

    for (i = 0; ext && i < zfilio_ExtensionCount_634498; ++i)
    {
        if (!_stricmp(ext, zfilio_CompressedExtensions_6344A0[i]))
        {
            return 1;
        }
    }

    return 0;
}

/* Guard: the size is 0 when the file cannot be opened again or read at its end, and when it is above INT_MAX.
 * Reads the size of the unpacked data from the last 4 bytes of the file, with a handle of its own. */
static int zfilio_ReadUncompressedSize(const char *path)
{
    void *footerHandle = zfilio_FilioService_708690->Open(path, PACKED_FILE_MODE);
    unsigned char footer[4];
    unsigned int size = 0;

    if (!footerHandle)
    {
        return 0;
    }

    if (zfilio_FilioService_708690->Seek(footerHandle, -4, 2) >= 0 &&
        zfilio_FilioService_708690->Read(footerHandle, footer, 4) == 4)
    {
        size = footer[0] | (unsigned int)footer[1] << 8 | (unsigned int)footer[2] << 16 | (unsigned int)footer[3] << 24;
    }

    zfilio_FilioService_708690->Close(footerHandle);

    return size <= INT_MAX ? (int)size : 0;
}

struct zfilio_handle *__cdecl zfilio_Open_51E1FA(char *path, char *mode)
{
    struct zfilio_handle *handle = (struct zfilio_handle *)zfilio_MemoryService_6B89AC->Alloc_55032D(
        (int)sizeof(struct zfilio_handle), ZFILIO_C, 211);

    if (!handle)
    {
        if (zfilio_DebugService_6B89B4 && (zfilio_DebugFlags_634568 & 1) != 0)
        {
            zfilio_DebugService_6B89B4->Printf_5B8A7E(ZFILE_MEMORY_ALLOC_FAIL);
        }

        return NULL;
    }

    memset(handle, 0, sizeof(*handle));

    if (zfilio_IsReadMode(mode) && zfilio_HasCompressedExtension(path))
    {
        handle->fileHandle = zlib_OpenFile_5211E4(path, PACKED_FILE_MODE);

        if (handle->fileHandle)
        {
            handle->isCompressed = 1;
            handle->uncompressedSize = zfilio_ReadUncompressedSize(path);

            return handle;
        }
    }

    /* Also a file with such an extension that is not packed. */
    handle->fileHandle = zfilio_FilioService_708690->Open(path, mode);

    if (!handle->fileHandle)
    {
        zfilio_MemoryService_6B89AC->Free_550477(handle, ZFILIO_C, 266);

        return NULL;
    }

    return handle;
}

void __cdecl zfilio_Close_51E3F9(struct zfilio_handle *handle)
{
    /* Guard: the original compares the handle with NULL only after it has used it. */
    if (!handle)
    {
        return;
    }

    if (handle->isCompressed)
    {
        zlib_Close_5224A2((gz_stream *)handle->fileHandle);
    }
    else
    {
        zfilio_FilioService_708690->Close(handle->fileHandle);
    }

    zfilio_MemoryService_6B89AC->Free_550477(handle, ZFILIO_C, 292);
}

/* ------------------------------------------------------------------ */
/*  Reading and writing                                                */
/* ------------------------------------------------------------------ */

int __cdecl zfilio_Read_51E460(struct zfilio_handle *handle, void *buffer, int size)
{
    gz_stream *gz;
    int bytesRead;

    if (!handle->isCompressed)
    {
        return zfilio_FilioService_708690->Read(handle->fileHandle, buffer, size);
    }

    /* Guard: the position does not pass INT_MAX. */
    if (size > INT_MAX - handle->logicalPosition)
    {
        size = INT_MAX - handle->logicalPosition;
    }

    /* Guard: a negative size reads nothing. The original takes it for a huge one. */
    if (size <= 0)
    {
        return 0;
    }

    gz = (gz_stream *)handle->fileHandle;

    if (handle->zlibPosition != handle->logicalPosition)
    {
        /* Guard: when the seek fails, nothing is read, and the next read seeks again. */
        if (zlib_Seek_522148(gz, handle->logicalPosition, 0) < 0)
        {
            handle->zlibPosition = -1;
            return 0;
        }

        handle->zlibPosition = handle->logicalPosition;
    }

    bytesRead = zlib_Read_521A4B(gz, buffer, (unsigned int)size);

    /* Guard: an error reads nothing. */
    if (bytesRead < 0)
    {
        bytesRead = 0;
    }

    /* Guard: the position moves by the bytes read. The original moves it by the requested size. */
    handle->zlibPosition += bytesRead;
    handle->logicalPosition += bytesRead;

    return bytesRead;
}

int __cdecl zfilio_Write_51E515(struct zfilio_handle *handle, void *data, unsigned int size)
{
    if (!handle->isCompressed)
    {
        return zfilio_FilioService_708690->Write(handle->fileHandle, data, size);
    }

    /* Port change: a packed file is read only. The original returns an error of zlib and moves the position. */
    return 0;
}

int __cdecl zfilio_Tell_51E596(struct zfilio_handle *handle)
{
    if (!handle->isCompressed)
    {
        return zfilio_FilioService_708690->Tell(handle->fileHandle);
    }

    return handle->logicalPosition;
}

int __cdecl zfilio_Seek_51E5E1(struct zfilio_handle *handle, int offset, int origin)
{
    int base;

    if (!handle->isCompressed)
    {
        return zfilio_FilioService_708690->Seek(handle->fileHandle, offset, origin);
    }

    switch (origin)
    {
        case 0:
            base = 0;
            break;
        case 1:
            base = handle->logicalPosition;
            break;
        case 2:
            base = handle->uncompressedSize;
            break;
        default:
            base = handle->logicalPosition;
            offset = 0;
            break;
    }

    /* Guard: the position stays between 0 and INT_MAX. It may be behind the end, as the size can be wrong. */
    if (offset > INT_MAX - base)
    {
        handle->logicalPosition = INT_MAX;
    }
    else if (offset < -base)
    {
        handle->logicalPosition = 0;
    }
    else
    {
        handle->logicalPosition = base + offset;
    }

    /* Port change: the original returns a pointer value or the origin. */
    return 0;
}

int __cdecl zfilio_Flush_51E665(struct zfilio_handle *handle)
{
    if (!handle->isCompressed)
    {
        return zfilio_FilioService_708690->Flush(handle->fileHandle);
    }

    /* Port change: a packed file is read only. The original returns an error of zlib. */
    return 0;
}
