/**
 * @file readjpeg.c
 * @brief READJPEG -- the JPEG (.JPG) READANIM sub-reader.
 *
 * @c Init registers the @c LECMODULE=insane_readjpeg lifecycle module and the
 * @c READANIM=insane_jpeg reader (@ref readjpeg_ReadanimVtable_6363C8), which
 * READAUTO reaches through @c READANIM.chainto.
 *
 * Decoding drives the engine libjpeg glue (@c ijg.lib over
 * @c libjpeg.lib): @ref readjpeg_Open_536FED creates the decompression object
 * and reads the header; @ref readjpeg_GetFrame_53721C decodes scanlines into a
 * format-9 work bitmap and blits it top-down into the caller's bitmap.
 * An error of the library comes back as a result of the glue's functions.
 *
 * Original source file: readjpeg.c (F:\btm\INSANE\source\image\readjpeg.c)
 */

#include "readjpeg/readjpeg.h"

#include "ijg/ijg.h"        /* jpeg_* engine entry points, ijg_* lifecycle wrappers */
#include "img/img.h"        /* img_CountSequencedFiles, img_NextSequencedName, img_ReportBadPicture */

#include <stdbool.h>
#include <stdint.h>
#include <string.h> /* strcpy, strlen, _stricmp */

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

/* Port change: the reason goes to the log of the game too, not only to the messages of the INSANE library, which only
 * the debug box of the menu shows. Gives the result for the caller. */
static int readjpeg_RefusePicture(const char *filename, const char *reason)
{
    img_ReportBadPicture(readjpeg_Share_6C539C, "ReadJpeg", filename, reason);
    return READJPEG_ERROR_PICTURE;
}

/* Creates the decompressor, reads the header and checks that this reader can decode the picture. */
static int readjpeg_ReadHeader(struct readjpeg_handle *handle, const char *filename)
{
    struct jpeg_decompress_struct *cinfo = &handle->cinfo;

    if (!ijg_jpeg_CreateDecompress_53D0F0(cinfo) || !jpeg_StdioSrc_53D90D(cinfo, handle->fileHandle) ||
        !ijg_jpeg_read_header_53D28C(cinfo, TRUE))
    {
        return readjpeg_RefusePicture(filename, handle->errorMgr.message);
    }

    /* Guard: a larger picture would not fit a work bitmap whose size is an int. */
    if (cinfo->image_width > READJPEG_MAX_SIDE || cinfo->image_height > READJPEG_MAX_SIDE)
    {
        return readjpeg_RefusePicture(filename, "The picture is too large");
    }

    /* Guard: the original handles only YCbCr and grey and writes all others past the end of the work bitmap. */
    if (cinfo->jpeg_color_space != JCS_YCbCr && cinfo->jpeg_color_space != JCS_RGB &&
        cinfo->jpeg_color_space != JCS_GRAYSCALE)
    {
        return readjpeg_RefusePicture(filename, "Only pictures in color (YCbCr or RGB) or grey are supported");
    }

    /* Guard: the library converts grey and RGB too, so every row has 3 bytes for each pixel. */
    cinfo->out_color_space = JCS_RGB;

    return 0;
}

int __cdecl readjpeg_Open_536FED(struct readjpeg_handle **outHandle, char *filename)
{
    struct readjpeg_handle *handle;
    int status;

    /* Guard: the handle and the search for numbered files copy the path into buffers of this size. */
    if (strlen(filename) >= sizeof(handle->filename))
    {
        return -103;
    }

    handle = (struct readjpeg_handle *)readjpeg_MemoryService_6C52C8->Alloc_55032D((int)sizeof(*handle),
                                                                                   READJPEG_C_6365C4, 211);

    if (!handle)
    {
        return -1;
    }

    handle->fileHandle = readjpeg_FileService_6C5394->Open_51D360(filename, RB_6365EC);

    if (!handle->fileHandle)
    {
        readjpeg_MemoryService_6C52C8->Free_550477(handle, READJPEG_C_6365F0, 241);
        return -103;
    }

    jpeg_SetMemoryService_53DDA0((ijg_memory_service *)readjpeg_MemoryService_6C52C8);
    jpeg_SetFileService_53D900((ijg_file_service *)readjpeg_FileService_6C5394);
    handle->cinfo.err = jpeg_InitErrorMgr_53DAF0(&handle->errorMgr);
    status = readjpeg_ReadHeader(handle, filename);

    if (status)
    {
        readjpeg_Close_53713F(&handle);
        return status;
    }

    handle->frameIndex = 0;
    handle->totalFrames = img_CountSequencedFiles_53CEC0(readjpeg_FileService_6C5394, filename);
    strcpy(handle->filename, filename);
    *outHandle = handle;

    return 0;
}

void __cdecl readjpeg_Close_53713F(struct readjpeg_handle **handlePtr)
{
    if (handlePtr && *handlePtr)
    {
        /* Port change: the original destroys the object only after GetFrame decoded it. */
        ijg_jpeg_destroy_decompress_53D26A(&(*handlePtr)->cinfo);

        if ((*handlePtr)->fileHandle)
        {
            readjpeg_FileService_6C5394->Close_51D378((*handlePtr)->fileHandle);
        }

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

/* Decodes the picture into the rows of the work bitmap, 3 bytes for each pixel. */
static bool readjpeg_DecodeRows(struct readjpeg_handle *handle, struct insane_bitmap *workBitmap)
{
    JSAMPROW row = (JSAMPROW)workBitmap->pixels;

    if (!ijg_jpeg_start_decompress_53DE80(&handle->cinfo))
    {
        return false;
    }

    while (handle->cinfo.output_scanline < handle->cinfo.output_height)
    {
        if (!ijg_jpeg_read_scanlines_53E10F(&handle->cinfo, &row, 1))
        {
            return false;
        }

        row += workBitmap->stride;
    }

    return ijg_jpeg_finish_decompress_53D7E9(&handle->cinfo) != 0;
}

int __cdecl readjpeg_GetFrame_53721C(struct readjpeg_handle *handle, struct insane_bitmap *bitmap,
                                     hal_color_rgba *palette)
{
    struct insane_bitmap *workBitmap;
    int frameIndex;
    int status;

    frameIndex = handle->frameIndex;
    handle->frameIndex = frameIndex + 1;

    if (frameIndex)
    {
        /* The img_NextSequencedName result is ignored. */
        img_NextSequencedName_53CF6F(handle->nextFilename, handle->filename, handle->frameIndex - 1);
        strcpy(handle->filename, handle->nextFilename);
        return readjpeg_OpenAndGetFrame_537455(bitmap, palette, handle->nextFilename);
    }

    if (!bitmap)
    {
        return 0;
    }

    workBitmap = 0;
    readjpeg_BitmapService_6C5398->Create_50D2C7(&workBitmap, (int)handle->cinfo.image_width,
                                                 (int)handle->cinfo.image_height, BITMAP_FMT_BGR888);

    if (!workBitmap)
    {
        readjpeg_Share_6C539C->Printf_50C66C(IMG_READJPEG_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_636640);
        return -101;
    }

    status = 0;

    if (readjpeg_DecodeRows(handle, workBitmap))
    {
        bitmap_BlitUp_52EA80(bitmap, 0, 0, 0, workBitmap, 0);
    }
    else
    {
        status = readjpeg_RefusePicture(handle->filename, handle->errorMgr.message);
    }

    /* The object is not used again: further frames are files of their own. */
    ijg_jpeg_destroy_decompress_53D26A(&handle->cinfo);
    readjpeg_BitmapService_6C5398->Free_50DAE8(&workBitmap);

    return status;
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
