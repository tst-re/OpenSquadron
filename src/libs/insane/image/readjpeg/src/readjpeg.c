/**
 * @file readjpeg.c
 * @brief READJPEG -- the JPEG (.JPG) READANIM sub-reader.
 *
 * @c Init registers the @c LECMODULE=insane_readjpeg lifecycle module and the
 * @c READANIM=insane_jpeg reader (@ref readjpeg_ReadanimVtable_6363C8), which
 * READAUTO reaches through @c READANIM.chainto.
 *
 * Decoding drives the engine libjpeg glue (@c ijg.lib over IJG v6b
 * @c libjpeg.lib): @ref readjpeg_Open_536FED creates the decompression object
 * and reads the header; @ref readjpeg_GetFrame_53721C decodes scanlines into a
 * format-9 work bitmap and blits it top-down into the caller's bitmap.
 * There is no setjmp anywhere: a fatal libjpeg error ends the process in the
 * error manager's @c error_exit (@c exit(1)).
 *
 * Original source file: readjpeg.c (F:\btm\INSANE\source\image\readjpeg.c)
 */

#include "readjpeg/readjpeg.h"

#include "ijg/ijg.h"        /* jpeg_* engine entry points, ijg_* lifecycle wrappers */
#include "img/img.h"        /* img_CountSequencedFiles, img_NextSequencedName */

#include <stdint.h>
#include <string.h>         /* memcpy, strcpy, strlen, _stricmp */

/* ------------------------------------------------------------------ */
/*  String-literal constants (readjpeg.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READJPEG_6363E4[] = "LECMODULE=insane_readjpeg";
static char READANIM_INSANE_JPEG_636400[]      = "READANIM=insane_jpeg";
static char READANIM_INSANE_JPEG_636418[]      = "READANIM=insane_jpeg";
static char LECMODULE_INSANE_READJPEG_636430[] = "LECMODULE=insane_readjpeg";
static char MEMORY_WORKSPACE_63644C[]          = "MEMORY.workspace";
static char FILE_IO_636460[]                   = "FILE.io";
static char BITMAP_WORK_636468[]               = "BITMAP.work";

static const char READJPEG_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_636474[] =
    "ReadJpeg Module: Cannot allocate memory services.";
static const char READJPEG_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6364A8[] =
    "ReadJpeg Module: Cannot allocate file services.";
static const char READJPEG_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_6364D8[] =
    "ReadJpeg Module: Cannot allocate bitmap services.";

static char JPEG_63650C[]                     = "Jpeg";
static char READS_JPEG_JPG_FILES_636514[]     = "Reads Jpeg (.JPG) files.";
static char THIS_MODULE_READS_JPEG_FILES_636530[] =
    "This module reads JPEG files. If multiple numerically-sequenced files are "
    "available, they will be treated as as a single animation.";
static char JPG_EXTENSION_6365B4[] = ".JPG";
/* Extension compared by CanRead (bytes 2E 6A 70 67 00 at 0x6365BC). */
static char JPG_EXTENSION_6365BC[] = ".jpg";

static const char READJPEG_C_6365C4[] = "F:\\btm\\INSANE\\source\\image\\readjpeg.c";
static char       RB_6365EC[]         = "rb";
static const char READJPEG_C_6365F0[] = "F:\\btm\\INSANE\\source\\image\\readjpeg.c";
static const char READJPEG_C_636618[] = "F:\\btm\\INSANE\\source\\image\\readjpeg.c";
static const char IMG_READJPEG_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_636640[] =
    "img_readjpeg_GetFrame: Can't allocate work memory.";

/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readjpeg_ModuleVtable_6363B8 = {
    &readjpeg_Init_536D90,
    &readjpeg_Shutdown_536DD1,
    &readjpeg_Startup_536DF7,
    (void (__cdecl *)(void)) & readjpeg_Cleanup_536EAF,
};

/* The slots take opaque handles; the implementations take the typed handle. */
struct insane_readanim_vtable readjpeg_ReadanimVtable_6363C8 = {
    &readjpeg_GetInfo_536EEB,
    (int  (__cdecl *)(void **, char *))&readjpeg_Open_536FED,
    (void (__cdecl *)(void **))&readjpeg_Close_53713F,
    (int  (__cdecl *)(void *, int *, int *, int *, int *, int *))&readjpeg_GetFrameInfo_5371AB,
    (int  (__cdecl *)(void *, struct insane_bitmap *, hal_color_rgba *))&readjpeg_GetFrame_53721C,
    &readjpeg_OpenAndGetFrame_537455,
    /* CanRead reads only the filename; the caller's pass argument is left on
       the stack unread (cdecl, the caller cleans up). */
    (int  (__cdecl *)(char *, int))&readjpeg_CanRead_536FAB,
};

struct memory_buffers_vtable *readjpeg_MemoryService_6C52C8 = NULL;
struct stdfile_file_vtable   *readjpeg_FileService_6C5394   = NULL;
struct insane_bitmap_vtable  *readjpeg_BitmapService_6C5398 = NULL;
struct lec_share             *readjpeg_Share_6C539C         = NULL;
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF; they are zero-initialised here to
 * match the shipped load image.
 */
void                         *readjpeg_Config_6C53A0        = NULL;

/* The reader's empty-string return slot (readjpeg.c .bss @ 0x6C53A4). */
static char readjpeg_EmptyString_6C53A4[4];

/* Error-manager storage shared by every handle (readjpeg.c .bss @ 0x6C52D0,
   196 bytes). Only the jpeg_error_mgr part is used; the trailing jmp_buf is
   never set. */
ijg_error_mgr readjpeg_ErrorMgr_6C52D0;

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readjpeg_Init_536D90(struct lec_share *share, void *param)
{
    readjpeg_Share_6C539C = share;
    readjpeg_Config_6C53A0 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READJPEG_6363E4, &readjpeg_ModuleVtable_6363B8);
    readjpeg_Share_6C539C->RegisterService_50BB16(READANIM_INSANE_JPEG_636400, &readjpeg_ReadanimVtable_6363C8);
    return 0;
}

int __cdecl readjpeg_Shutdown_536DD1(void)
{
    readjpeg_Share_6C539C->UnregisterService_50BBDE(READANIM_INSANE_JPEG_636418);
    return readjpeg_Share_6C539C->UnregisterService_50BBDE(LECMODULE_INSANE_READJPEG_636430);
}

int __cdecl readjpeg_Startup_536DF7(void)
{
    readjpeg_MemoryService_6C52C8 =
        (struct memory_buffers_vtable *)readjpeg_Share_6C539C->GetService_50BC78(MEMORY_WORKSPACE_63644C, readjpeg_Config_6C53A0);
    readjpeg_FileService_6C5394 =
        (struct stdfile_file_vtable *)readjpeg_Share_6C539C->GetService_50BC78(FILE_IO_636460, readjpeg_Config_6C53A0);
    readjpeg_BitmapService_6C5398 =
        (struct insane_bitmap_vtable *)readjpeg_Share_6C539C->GetService_50BC78(BITMAP_WORK_636468, readjpeg_Config_6C53A0);
    if (readjpeg_MemoryService_6C52C8)
    {
        if (readjpeg_FileService_6C5394)
        {
            if (readjpeg_BitmapService_6C5398)
            {
                return 0;
            }
            else
            {
                readjpeg_Share_6C539C->Printf_50C66C(READJPEG_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_6364D8);
                return -1;
            }
        }
        else
        {
            readjpeg_Share_6C539C->Printf_50C66C(READJPEG_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6364A8);
            return -1;
        }
    }
    else
    {
        readjpeg_Share_6C539C->Printf_50C66C(READJPEG_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_636474);
        return -1;
    }
}

int __cdecl readjpeg_Cleanup_536EAF(void)
{
    readjpeg_Share_6C539C->ReleaseService_50BDBD(readjpeg_MemoryService_6C52C8);
    readjpeg_Share_6C539C->ReleaseService_50BDBD(readjpeg_FileService_6C5394);
    return readjpeg_Share_6C539C->ReleaseService_50BDBD(readjpeg_BitmapService_6C5398);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readjpeg_GetInfo_536EEB(int query)
{
    char *result;

    switch (query)
    {
        case 0:     /* READANIM_INFO_NAME */
            result = JPEG_63650C;
            break;
        case 1:     /* READANIM_INFO_SHORT_DESC */
            result = READS_JPEG_JPG_FILES_636514;
            break;
        case 2:     /* READANIM_INFO_LONG_DESC */
            result = THIS_MODULE_READS_JPEG_FILES_636530;
            break;
        case 100:   /* READANIM_INFO_EXTENSION_BASE */
            result = JPG_EXTENSION_6365B4;
            break;
        default:
            result = readjpeg_EmptyString_6C53A4;
            break;
    }
    return result;
}

int __cdecl readjpeg_CanRead_536FAB(char *filename)
{
    signed int len;

    len = (signed int)strlen(filename);
    return len > 3 && !_stricmp(&filename[len - 4], JPG_EXTENSION_6365BC);
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readjpeg_Open_536FED(struct readjpeg_handle **outHandle, char *filename)
{
    struct readjpeg_handle *handle;
    int status;

    handle = (struct readjpeg_handle *)readjpeg_MemoryService_6C52C8->Alloc_55032D(880, READJPEG_C_6365C4, 211);
    status = (handle != 0) - 1;
    if (handle != 0)
    {
        handle->fileHandle = readjpeg_FileService_6C5394->Open_51D360(filename, RB_6365EC);
        if (handle->fileHandle)
        {
            jpeg_SetMemoryService_53DDA0((ijg_memory_service *)readjpeg_MemoryService_6C52C8);
            jpeg_SetFileService_53D900((ijg_file_service *)readjpeg_FileService_6C5394);
            /* No setjmp: the error manager's error_exit ends the process. */
            handle->cinfo.err = jpeg_InitErrorMgr_53DAF0(&readjpeg_ErrorMgr_6C52D0.pub);
            /* 0x53D0F0 = libjpeg jpeg_CreateDecompress (version 62, structsize 0x1D0). */
            jpeg_CreateDecompress(&handle->cinfo, 62, 464);
            jpeg_StdioSrc_53D90D(&handle->cinfo, handle->fileHandle);
            ijg_jpeg_read_header_53D28C(&handle->cinfo, TRUE);
            handle->frameIndex = 0;
            handle->totalFrames = img_CountSequencedFiles_53CEC0(readjpeg_FileService_6C5394, filename);
            strcpy(handle->filename, filename);
            *outHandle = handle;
            return 0;
        }
        status = -103;
        if (handle)
            readjpeg_MemoryService_6C52C8->Free_550477(handle, READJPEG_C_6365F0, 241);
    }
    return status;
}

void __cdecl readjpeg_Close_53713F(struct readjpeg_handle **handlePtr)
{
    /* The decompression object is not destroyed here: unless GetFrame decoded
       frame 0, the object and its libjpeg pools leak. */
    if (handlePtr && *handlePtr)
    {
        if ((*handlePtr)->fileHandle)
            readjpeg_FileService_6C5394->Close_51D378((*handlePtr)->fileHandle);
        if (*handlePtr)
            readjpeg_MemoryService_6C52C8->Free_550477(*handlePtr, READJPEG_C_636618, 264);
        *handlePtr = 0;
    }
}

int __cdecl readjpeg_GetFrameInfo_5371AB(
        struct readjpeg_handle *handle,
        int *outWidth,
        int *outHeight,
        int *outDuration,
        int *outFormat,
        int *outFrameCount)
{
    if (!handle)
        return -105;
    if (outWidth)
        *outWidth = (int)handle->cinfo.image_width;
    if (outHeight)
        *outHeight = (int)handle->cinfo.image_height;
    if (outFrameCount)
        *outFrameCount = handle->totalFrames;
    if (outDuration)
        *outDuration = 100000;
    /* Reports BITMAP_FMT_RGB888 (4); GetFrame decodes into BITMAP_FMT_BGR888 (9). */
    if (outFormat)
        *outFormat = 4;
    return 0;
}

int __cdecl readjpeg_GetFrame_53721C(
        struct readjpeg_handle *handle,
        struct insane_bitmap *bitmap,
        hal_color_rgba *palette)
{
    int frameIndex;
    uint8_t *src;
    uint8_t *dst;
    uint8_t *dstNext;
    int sample;
    JSAMPARRAY scanlines;
    JDIMENSION height;
    uint8_t *dstRow;
    JDIMENSION width;
    struct insane_bitmap *workBitmap;
    int rowSamples;

    frameIndex = handle->frameIndex;
    handle->frameIndex = frameIndex + 1;
    if (frameIndex)
    {
        /* The img_NextSequencedName result is ignored. */
        img_NextSequencedName_53CF6F(handle->nextFilename, handle->filename, handle->frameIndex - 1);
        strcpy(handle->filename, handle->nextFilename);
        return readjpeg_OpenAndGetFrame_537455(bitmap, palette, handle->nextFilename);
    }
    /* A NULL bitmap skips the decode; the decompression object is then never
       destroyed. */
    if (bitmap)
    {
        width = handle->cinfo.image_width;
        height = handle->cinfo.image_height;
        workBitmap = 0;
        readjpeg_BitmapService_6C5398->Create_50D2C7(&workBitmap, (int)width, (int)height, BITMAP_FMT_BGR888);
        if (!workBitmap)
        {
            readjpeg_Share_6C539C->Printf_50C66C(IMG_READJPEG_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_636640);
            return -101;
        }
        dstRow = (uint8_t *)workBitmap->pixels;
        ijg_jpeg_start_decompress_53DE80(&handle->cinfo);
        rowSamples = handle->cinfo.output_components * (int)handle->cinfo.output_width;
        scanlines = (*handle->cinfo.mem->alloc_sarray)((j_common_ptr)&handle->cinfo, JPOOL_IMAGE,
                                                       (JDIMENSION)rowSamples, 1);
        while (handle->cinfo.output_scanline < handle->cinfo.output_height)
        {
            ijg_jpeg_read_scanlines_53E10F(&handle->cinfo, scanlines, 1);
            if (handle->cinfo.jpeg_color_space == JCS_YCbCr)
            {
                memcpy(dstRow, scanlines[0], (size_t)rowSamples);
            }
            else
            {
                /* 1 -> 3 expansion, meant for greyscale (1 component). For a
                   3-component JCS_RGB or a 4-component CMYK / YCCK image it
                   writes 3 * rowSamples bytes into a 3 * width row: heap
                   overflow of the work bitmap and garbage pixels. */
                src = (uint8_t *)scanlines[0];
                dst = dstRow;
                for (sample = 0; sample < rowSamples; ++sample)
                {
                    *dst = *src;
                    dstNext = dst + 1;
                    *dstNext++ = *src;
                    *dstNext = *src;
                    dst = dstNext + 1;
                    ++src;
                }
            }
            dstRow += workBitmap->stride;
        }
        ijg_jpeg_finish_decompress_53D7E9(&handle->cinfo);
        ijg_jpeg_destroy_decompress_53D26A(&handle->cinfo);
        bitmap_BlitUp_52EA80(bitmap, 0, 0, 0, workBitmap, 0);
        readjpeg_BitmapService_6C5398->Free_50DAE8(&workBitmap);
    }
    return 0;
}

int __cdecl readjpeg_OpenAndGetFrame_537455(
        struct insane_bitmap *bitmap,
        hal_color_rgba *palette,
        char *filename)
{
    struct readjpeg_handle *handle;
    int status;

    status = readjpeg_Open_536FED(&handle, filename);
    if (!status)
    {
        status = readjpeg_GetFrame_53721C(handle, bitmap, palette);
        readjpeg_Close_53713F(&handle);
    }
    return status;
}
