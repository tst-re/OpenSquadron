/**
 * @file readpcx.c
 * @brief READPCX -- the ZSoft PCX (.PCX) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readpcx lifecycle module plus the
 * @c READANIM=insane_pcx service-type entry (@ref readpcx_ReadanimVtable_636F00),
 * which READAUTO enumerates through @c READANIM.chainto.
 *
 * READPCX decodes 8-bit (256-colour) ZSoft PCX images with the simple PCX
 * run-length scheme: a byte whose top two bits are set encodes a run of
 * @c (b & 0x3F) copies of the next byte, otherwise the byte is a literal pixel.
 * After the pixel data comes a 0x0C marker byte and a 256-entry RGB VGA
 * palette, which GetFrame expands into the caller's RGBA palette.
 *
 * Original source file: Readpcx.c (F:\\btm\\INSANE\\source\\image\\Readpcx.c)
 */

#include "readpcx/readpcx.h"

#include "img/img.h"        /* img_CountSequencedFiles_53CEC0, img_NextSequencedName_53CF6F */

#include <stdint.h>
#include <string.h>         /* strcpy, strlen, _stricmp */

/* ------------------------------------------------------------------ */
/*  String-literal constants (Readpcx.c .rdata).                        */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READPCX_636F1C[] = "LECMODULE=insane_readpcx";
static char READANIM_INSANE_PCX_636F38[]      = "READANIM=insane_pcx";
static char READANIM_INSANE_PCX_636F4C[]      = "READANIM=insane_pcx";
static char LECMODULE_INSANE_READPCX_636F60[] = "LECMODULE=insane_readpcx";
static char MEMORY_WORKSPACE_636F7C[]         = "MEMORY.workspace";
static char FILE_IO_636F90[]                  = "FILE.io";

static const char READPCX_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_636F98[] =
    "ReadPcx Module: Cannot allocate memory services.";
static const char READPCX_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636FCC[] =
    "ReadPcx Module: Cannot allocate file services.";

static char PCX_8BIT_636FFC[]                = "PCX (8-Bit)";
static char READS_8BIT_PCX_FILES_637008[]    = "Reads 8-Bit PCX files.";
static char THIS_MODULE_READS_PCX_FILES_637020[] =
    "This module reads 8-Bit PCX files. If multiple numerically-sequenced "
    "files are available, they will be treated as as a single animation.";
static char PCX_EXTENSION_6370AC[] = ".PCX";
/* Extension compared (case-insensitively) against the file name tail by CanRead. */
static char PCX_EXTENSION_6370B4[] = ".pcx";

static char       RB_6370BC[]        = "rb";
static const char READPCX_C_6370C0[] = "F:\\btm\\INSANE\\source\\image\\Readpcx.c";
static char       RB_6370E8[]        = "rb";
static const char IMG_READPCX_OPEN_FILE_S_IS_MANGLED_6370EC[] = "img_readpcx_Open: File %s is mangled";
static const char READPCX_C_637114[] = "F:\\btm\\INSANE\\source\\image\\Readpcx.c";
static const char IMG_READPCX_OPEN_CANNOT_ALLOC_WORK_BUFFER_63713C[] =
    "img_readpcx_Open: Cannot alloc work buffer";
static const char READPCX_C_637168[] = "F:\\btm\\INSANE\\source\\image\\Readpcx.c";
static const char READPCX_C_637190[] = "F:\\btm\\INSANE\\source\\image\\Readpcx.c";
static const char READPCX_C_6371B8[] = "F:\\btm\\INSANE\\source\\image\\Readpcx.c";
static const char IMG_READPCX_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_6371E0[] =
    "img_readpcx_GetFrame: Can't allocate work memory";

/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readpcx_ModuleVtable_636EF0 = {
    &readpcx_Init_539D80,
    &readpcx_Shutdown_539DC1,
    &readpcx_Startup_539DE7,
    (void (__cdecl *)(void))&readpcx_Cleanup_539E64,
};

/* The slots take an opaque handle; the module functions take the concrete
   readpcx_handle, so those slots are cast (same cdecl ABI). */
struct insane_readanim_vtable readpcx_ReadanimVtable_636F00 = {
    &readpcx_GetInfo_539E8D,
    (int (__cdecl *)(void **, char *))&readpcx_Open_539FFB,
    (void (__cdecl *)(void **))&readpcx_Close_53A156,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *))&readpcx_GetFrameInfo_53A1C2,
    (int (__cdecl *)(void *, struct insane_bitmap *, struct hal_color_rgba *))&readpcx_GetFrame_53A23B,
    &readpcx_OpenAndGetFrame_53A51C,
    &readpcx_CanRead_539F4D,
};

/* .bss: zero-filled by the loader. */
struct memory_buffers_vtable *readpcx_MemoryService_6C53EC = NULL;
struct stdfile_file_vtable   *readpcx_FileService_6C53F0   = NULL;
struct lec_share             *readpcx_Share_6C53F4         = NULL;
void                         *readpcx_Config_6C53F8        = NULL;

/* The reader's empty-string return slot (Readpcx.c .bss @ 0x6C53FC). */
static char readpcx_EmptyString_6C53FC[4];

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readpcx_Init_539D80(struct lec_share *share, void *param)
{
    readpcx_Share_6C53F4 = share;
    readpcx_Config_6C53F8 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READPCX_636F1C, &readpcx_ModuleVtable_636EF0);
    readpcx_Share_6C53F4->RegisterService_50BB16(READANIM_INSANE_PCX_636F38, &readpcx_ReadanimVtable_636F00);
    return 0;
}

int __cdecl readpcx_Shutdown_539DC1(void)
{
    readpcx_Share_6C53F4->UnregisterService_50BBDE(READANIM_INSANE_PCX_636F4C);
    return readpcx_Share_6C53F4->UnregisterService_50BBDE(LECMODULE_INSANE_READPCX_636F60);
}

int __cdecl readpcx_Startup_539DE7(void)
{
    readpcx_MemoryService_6C53EC =
        (struct memory_buffers_vtable *)readpcx_Share_6C53F4->GetService_50BC78(MEMORY_WORKSPACE_636F7C, readpcx_Config_6C53F8);
    readpcx_FileService_6C53F0 =
        (struct stdfile_file_vtable *)readpcx_Share_6C53F4->GetService_50BC78(FILE_IO_636F90, readpcx_Config_6C53F8);
    if (readpcx_MemoryService_6C53EC)
    {
        if (readpcx_FileService_6C53F0)
        {
            return 0;
        }
        else
        {
            readpcx_Share_6C53F4->Printf_50C66C(READPCX_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636FCC);
            return -1;
        }
    }
    else
    {
        readpcx_Share_6C53F4->Printf_50C66C(READPCX_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_636F98);
        return -1;
    }
}

int __cdecl readpcx_Cleanup_539E64(void)
{
    readpcx_Share_6C53F4->ReleaseService_50BDBD(readpcx_MemoryService_6C53EC);
    return readpcx_Share_6C53F4->ReleaseService_50BDBD(readpcx_FileService_6C53F0);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readpcx_GetInfo_539E8D(int query)
{
    char *result;

    switch (query)
    {
        case 0:
            result = PCX_8BIT_636FFC;
            break;
        case 1:
            result = READS_8BIT_PCX_FILES_637008;
            break;
        case 2:
            result = THIS_MODULE_READS_PCX_FILES_637020;
            break;
        case 100:
            result = PCX_EXTENSION_6370AC;
            break;
        default:
            result = readpcx_EmptyString_6C53FC;
            break;
    }
    return result;
}

int __cdecl readpcx_CanRead_539F4D(char *filename, int pass)
{
    struct readpcx_header header;
    void *fileHandle;
    signed int length;

    length = (signed int)strlen(filename);
    if (length > 4 && !_stricmp(&filename[length - 4], PCX_EXTENSION_6370B4))
        return 1;
    if (pass)
    {
        fileHandle = readpcx_FileService_6C53F0->Open_51D360(filename, RB_6370BC);
        if (fileHandle)
        {
            readpcx_FileService_6C53F0->Read_51D38D(fileHandle, &header, 128);
            readpcx_FileService_6C53F0->Close_51D378(fileHandle);
            /* Pass 1 claims any file whose first byte is 0x0A (no version or
               encoding check). */
            if (header.manufacturer == 10)
                return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readpcx_Open_539FFB(struct readpcx_handle **outHandle, char *filename)
{
    int status;
    struct readpcx_handle *handle;

    handle = (struct readpcx_handle *)readpcx_MemoryService_6C53EC->Alloc_55032D(540, READPCX_C_6370C0, 233);
    status = (handle != NULL) - 1;
    if (handle != NULL)
    {
        handle->fileHandle = readpcx_FileService_6C53F0->Open_51D360(filename, RB_6370E8);
        if (handle->fileHandle)
        {
            readpcx_FileService_6C53F0->Read_51D38D(handle->fileHandle, handle, 128);
            if (handle->header.manufacturer == 10)
            {
                handle->frameIndex = 0;
                handle->totalFrames = img_CountSequencedFiles_53CEC0(readpcx_FileService_6C53F0, filename);
                strcpy(handle->filename, filename);
                *outHandle = handle;
                return 0;
            }
            status = -102;
            readpcx_Share_6C53F4->Printf_50C66C(IMG_READPCX_OPEN_FILE_S_IS_MANGLED_6370EC, filename);
            readpcx_FileService_6C53F0->Close_51D378(handle->fileHandle);
        }
        else
        {
            status = -103;
        }
        if (handle)
            readpcx_MemoryService_6C53EC->Free_550477(handle, READPCX_C_637114, 257);
    }
    else
    {
        readpcx_Share_6C53F4->Printf_50C66C(IMG_READPCX_OPEN_CANNOT_ALLOC_WORK_BUFFER_63713C);
    }
    return status;
}

void __cdecl readpcx_Close_53A156(struct readpcx_handle **handlePtr)
{
    if (handlePtr && *handlePtr)
    {
        if ((*handlePtr)->fileHandle)
            readpcx_FileService_6C53F0->Close_51D378((*handlePtr)->fileHandle);
        if (*handlePtr)
            readpcx_MemoryService_6C53EC->Free_550477(*handlePtr, READPCX_C_637168, 280);
        *handlePtr = NULL;
    }
}

int __cdecl readpcx_GetFrameInfo_53A1C2(
        struct readpcx_handle *handle,
        int *outWidth,
        int *outHeight,
        int *outDuration,
        int *outFormat,
        int *outFrameCount)
{
    if (!handle)
        return -105;
    /* Width/height are the sign-extended xMax/yMax + 1; xMin/yMin are ignored. */
    if (outWidth)
        *outWidth = handle->header.xMax + 1;
    if (outHeight)
        *outHeight = handle->header.yMax + 1;
    if (outFrameCount)
        *outFrameCount = handle->totalFrames;
    if (outDuration)
        *outDuration = 100000;
    if (outFormat)
        *outFormat = 0;
    return 0;
}

int __cdecl readpcx_GetFrame_53A23B(struct readpcx_handle *handle, struct insane_bitmap *bitmap,
                                    struct hal_color_rgba *palette)
{
    int frameIndex;
    int copyWidth;
    int copyHeight;
    int i;
    uint8_t runCount;
    unsigned int srcHeight;
    unsigned int srcWidth;
    uint8_t *out;
    uint8_t code;
    uint8_t runValue;
    uint8_t *workBuffer;

    frameIndex = handle->frameIndex;
    handle->frameIndex = frameIndex + 1;
    if (frameIndex)
    {
        img_NextSequencedName_53CF6F(handle->nextFilename, handle->filename, handle->frameIndex - 1);
        strcpy(handle->filename, handle->nextFilename);
        return readpcx_OpenAndGetFrame_53A51C(bitmap, palette, handle->nextFilename);
    }

    /* bitmap->pixels is loaded before any NULL test and the value is then
       overwritten by the Alloc result: a NULL bitmap faults here. The volatile
       read keeps the load in the generated code. */
    workBuffer = (uint8_t *)*(void *volatile *)&bitmap->pixels;

    /* Only xMax/yMax are used (sign-extended + 1); xMin, yMin, bytesPerLine,
       nPlanes, bitsPerPixel and encoding are ignored. */
    srcWidth = (unsigned int)(handle->header.xMax + 1);
    srcHeight = (unsigned int)(handle->header.yMax + 1);
    workBuffer = (uint8_t *)readpcx_MemoryService_6C53EC->Alloc_55032D((int)(srcHeight * srcWidth), READPCX_C_637190, 343);
    if (workBuffer != NULL)
    {
        out = workBuffer;
        /* The end is tested only before each code byte: a run near the end
           writes up to 62 bytes past the work buffer. */
        while (out < &workBuffer[srcHeight * srcWidth])
        {
            /* At EOF GetChar returns -1, which becomes 0xFF: a run of 63
               copies of the next (also 0xFF) byte. */
            code = (uint8_t)readpcx_FileService_6C53F0->GetChar_51D56D(handle->fileHandle);
            if ((code & 0xC0) == 0xC0)
            {
                runCount = code & 0x3F;
                runValue = (uint8_t)readpcx_FileService_6C53F0->GetChar_51D56D(handle->fileHandle);
                while (runCount--)
                    *out++ = runValue;
            }
            else
            {
                *out++ = code;
            }
        }
        if (bitmap)
        {
            if (srcHeight >= (unsigned int)bitmap->height)
                copyHeight = bitmap->height;
            else
                copyHeight = (int)srcHeight;
            if (srcWidth >= (unsigned int)bitmap->width)
                copyWidth = bitmap->width;
            else
                copyWidth = (int)srcWidth;
            /* The destination stride is bitmap->width, not bitmap->stride. */
            bitmap_CopyRect_5307C0(bitmap->pixels, workBuffer, 0, 0, 0, 0,
                                   (unsigned int)copyWidth, copyHeight, bitmap->width, (int)srcWidth);
        }
        if (workBuffer)
            readpcx_MemoryService_6C53EC->Free_550477(workBuffer, READPCX_C_6371B8, 369);

        /* Skips the 0x0C palette marker without checking it; the palette is
           then read sequentially from here (no seek to EOF - 769). */
        readpcx_FileService_6C53F0->GetChar_51D56D(handle->fileHandle);
        if (palette)
        {
            for (i = 0; i < 256; ++i)
            {
                /* Three bytes R, G, B into the entry, then the entry dword is
                   R | G << 8 | B << 16 | 0xFF000000. */
                readpcx_FileService_6C53F0->Read_51D38D(handle->fileHandle, (uint32_t *)palette + i, 3);
                ((uint32_t *)palette)[i] = (((uint32_t *)palette)[i] & 0xFFFFFF) | 0xFF000000;
            }
        }
        else
        {
            readpcx_FileService_6C53F0->Seek_51D3DA(handle->fileHandle, 768, 1);
        }
        return 0;
    }
    else
    {
        readpcx_Share_6C53F4->Printf_50C66C(IMG_READPCX_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_6371E0);
        return -101;
    }
}

int __cdecl readpcx_OpenAndGetFrame_53A51C(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename)
{
    int status;
    struct readpcx_handle *outHandle;

    status = readpcx_Open_539FFB(&outHandle, filename);
    if (!status)
    {
        status = readpcx_GetFrame_53A23B(outHandle, bitmap, palette);
        readpcx_Close_53A156(&outHandle);
    }
    return status;
}
