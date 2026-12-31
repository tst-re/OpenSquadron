/**
 * @file readtga.c
 * @brief READTGA -- the Truevision Targa (.TGA) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readtga lifecycle module plus the
 * @c READANIM=insane_tga service-type entry (@ref readtga_ReadanimVtable_636688),
 * which READAUTO enumerates through @c READANIM.chainto.
 *
 * READTGA decodes Truevision Targa images: an 18-byte header (no magic), an
 * optional colour map, 8/16/24/32-bit pixels, raw (image type < 9) or RLE
 * (image type >= 9) pixel data. The @c imageDescriptor bits 4-5 select the
 * composite into the caller's bitmap; multi-frame animations are
 * numerically-sequenced files resolved through the shared @c img helpers.
 *
 * Original source file: Readtga.c (F:\\btm\\INSANE\\source\\image\\Readtga.c)
 */

#include "readtga/readtga.h"

#include "img/img.h" /* img_CountSequencedFiles_53CEC0, img_NextSequencedName_53CF6F, img_ReportBadPicture */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>         /* memset, strcpy, strlen, _stricmp */


/* ------------------------------------------------------------------ */
/*  String-literal constants (Readtga.c .rdata).                        */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READTGA_6366A4[] = "LECMODULE=insane_readtga";
static char READANIM_INSANE_TGA_6366C0[]      = "READANIM=insane_tga";
static char READANIM_INSANE_TGA_6366D4[]      = "READANIM=insane_tga";
static char LECMODULE_INSANE_READTGA_6366E8[] = "LECMODULE=insane_readtga";
static char MEMORY_WORKSPACE_636704[]         = "MEMORY.workspace";
static char FILE_IO_636718[]                  = "FILE.io";
static char BITMAP_WORK_636720[]              = "BITMAP.work";

static const char READTGA_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_63672C[] =
    "ReadTga Module: Cannot allocate memory services.";
static const char READTGA_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636760[] =
    "ReadTga Module: Cannot allocate file services.";
static const char READTGA_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_636790[] =
    "ReadTga Module: Cannot allocate bitmap services.";

static char TARGA_6367C4[]                 = "Targa";
static char READS_TARGA_TGA_FILES_6367CC[] = "Reads Targa (.TGA) files.";
static char THIS_MODULE_READS_TARGA_FILES_6367E8[] =
    "This module reads 8,16,24,and 32-bit Targa files. If multiple "
    "numerically-sequenced files are available, they will be treated as "
    "as a single animation.";
static char TGA_EXTENSION_636880[] = ".TGA";
/* Extension compared (case-insensitively) against the file name tail by CanRead. */
static char TGA_EXTENSION_636888[] = ".tga";

static const char READTGA_C_636890[] = "F:\\btm\\INSANE\\source\\image\\Readtga.c";
static char       RB_6368B8[]        = "rb";
static const char READTGA_C_6368BC[] = "F:\\btm\\INSANE\\source\\image\\Readtga.c";
static const char READTGA_C_6368E4[] = "F:\\btm\\INSANE\\source\\image\\Readtga.c";
static const char IMG_READTGA_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_63690C[] =
    "img_readtga_GetFrame: Can't allocate work memory.";


/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readtga_ModuleVtable_636678 = {
    &readtga_Init_5374B0,
    &readtga_Shutdown_5374F1,
    &readtga_Startup_537517,
    (void (__cdecl *)(void))&readtga_Cleanup_5375CF,
};

/* The slots take an opaque handle; the module functions take the concrete
   readtga_handle, so those slots are cast (same cdecl ABI). CanRead takes one
   argument: the second (pass) argument pushed by the caller is never read,
   which is harmless under cdecl. */
struct insane_readanim_vtable readtga_ReadanimVtable_636688 = {
    &readtga_GetInfo_53760B,
    (int (__cdecl *)(void **, char *))&readtga_Open_53770D,
    (void (__cdecl *)(void **))&readtga_Close_537855,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *))&readtga_GetFrameInfo_5378BB,
    (int (__cdecl *)(void *, struct insane_bitmap *, struct hal_color_rgba *))&readtga_GetFrame_537992,
    &readtga_OpenAndGetFrame_538195,
    (int (__cdecl *)(char *, int))&readtga_CanRead_5376CB,
};

/* .bss: zero-filled by the loader. */
struct memory_buffers_vtable *readtga_MemoryService_6C53A8 = NULL;
struct stdfile_file_vtable   *readtga_FileService_6C53AC   = NULL;
struct insane_bitmap_vtable  *readtga_BitmapService_6C53B0 = NULL;
struct lec_share             *readtga_Share_6C53B4         = NULL;
void                         *readtga_Config_6C53B8        = NULL;

/* The reader's empty-string return slot (Readtga.c .bss @ 0x6C53BC). */
static char readtga_EmptyString_6C53BC[4];

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readtga_Init_5374B0(struct lec_share *share, void *param)
{
    readtga_Share_6C53B4 = share;
    readtga_Config_6C53B8 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READTGA_6366A4, &readtga_ModuleVtable_636678);
    readtga_Share_6C53B4->RegisterService_50BB16(READANIM_INSANE_TGA_6366C0, &readtga_ReadanimVtable_636688);
    return 0;
}

int __cdecl readtga_Shutdown_5374F1(void)
{
    readtga_Share_6C53B4->UnregisterService_50BBDE(READANIM_INSANE_TGA_6366D4);
    return readtga_Share_6C53B4->UnregisterService_50BBDE(LECMODULE_INSANE_READTGA_6366E8);
}

int __cdecl readtga_Startup_537517(void)
{
    readtga_MemoryService_6C53A8 =
        (struct memory_buffers_vtable *)readtga_Share_6C53B4->GetService_50BC78(MEMORY_WORKSPACE_636704, readtga_Config_6C53B8);
    readtga_FileService_6C53AC =
        (struct stdfile_file_vtable *)readtga_Share_6C53B4->GetService_50BC78(FILE_IO_636718, readtga_Config_6C53B8);
    readtga_BitmapService_6C53B0 =
        (struct insane_bitmap_vtable *)readtga_Share_6C53B4->GetService_50BC78(BITMAP_WORK_636720, readtga_Config_6C53B8);
    if (readtga_MemoryService_6C53A8)
    {
        if (readtga_FileService_6C53AC)
        {
            if (readtga_BitmapService_6C53B0)
            {
                return 0;
            }
            else
            {
                readtga_Share_6C53B4->Printf_50C66C(READTGA_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_636790);
                return -1;
            }
        }
        else
        {
            readtga_Share_6C53B4->Printf_50C66C(READTGA_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636760);
            return -1;
        }
    }
    else
    {
        readtga_Share_6C53B4->Printf_50C66C(READTGA_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_63672C);
        return -1;
    }
}

int __cdecl readtga_Cleanup_5375CF(void)
{
    readtga_Share_6C53B4->ReleaseService_50BDBD(readtga_MemoryService_6C53A8);
    readtga_Share_6C53B4->ReleaseService_50BDBD(readtga_FileService_6C53AC);
    return readtga_Share_6C53B4->ReleaseService_50BDBD(readtga_BitmapService_6C53B0);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readtga_GetInfo_53760B(int query)
{
    char *result;

    switch (query)
    {
        case 0:
            result = TARGA_6367C4;
            break;
        case 1:
            result = READS_TARGA_TGA_FILES_6367CC;
            break;
        case 2:
            result = THIS_MODULE_READS_TARGA_FILES_6367E8;
            break;
        case 100:
            result = TGA_EXTENSION_636880;
            break;
        default:
            result = readtga_EmptyString_6C53BC;
            break;
    }
    return result;
}

int __cdecl readtga_CanRead_5376CB(char *filename)
{
    signed int length;

    length = (signed int)strlen(filename);
    return length > 3 && !_stricmp(&filename[length - 4], TGA_EXTENSION_636888);
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

/* Port change: the reason goes to the log of the game too, not only to the messages of the INSANE library, which only
 * the debug box of the menu shows. Closes the file and gives the result for the caller. */
static int readtga_RefusePicture(struct readtga_handle *handle, const char *filename, const char *reason)
{
    img_ReportBadPicture(readtga_Share_6C53B4, "ReadTga", filename, reason);
    readtga_Close_537855(&handle);

    return READTGA_ERROR_PICTURE;
}

int __cdecl readtga_Open_53770D(struct readtga_handle **outHandle, char *filename)
{
    struct readtga_handle *handle;
    int status;

    handle = (struct readtga_handle *)readtga_MemoryService_6C53A8->Alloc_55032D(430, READTGA_C_636890, 205);
    status = (handle != NULL) - 1;
    if (handle != NULL)
    {
        handle->fileHandle = readtga_FileService_6C53AC->Open_51D360(filename, RB_6368B8);
        if (handle->fileHandle)
        {
            /* Guard: without a whole header the original works with what lies in memory. */
            if (readtga_FileService_6C53AC->Read_51D38D(handle->fileHandle, handle, 18) != 18)
            {
                return readtga_RefusePicture(handle, filename, "The file is too short");
            }

            /* Guard: the size of a larger work bitmap does not fit an int, and the pixels are written past its end.
             * Checked here, because the menu makes a bitmap of this size before it asks for the picture. */
            if (handle->header.width > READTGA_MAX_SIDE || handle->header.height > READTGA_MAX_SIDE)
            {
                return readtga_RefusePicture(handle, filename, "The picture is too large");
            }

            /* The word fields are stored back unchanged (a byte-order
               conversion that is the identity on little-endian). */
            handle->header.colorMapOrigin = handle->header.colorMapOrigin;
            handle->header.colorMapLength = handle->header.colorMapLength;
            handle->header.xOrigin = handle->header.xOrigin;
            handle->header.yOrigin = handle->header.yOrigin;
            handle->header.width = handle->header.width;
            handle->header.height = handle->header.height;
            handle->frameIndex = 0;
            handle->totalFrames = img_CountSequencedFiles_53CEC0(readtga_FileService_6C53AC, filename);
            strcpy(handle->filename, filename);
            *outHandle = handle;
            return 0;
        }
        status = -103;
        if (handle)
            readtga_MemoryService_6C53A8->Free_550477(handle, READTGA_C_6368BC, 232);
    }
    return status;
}

void __cdecl readtga_Close_537855(struct readtga_handle **handlePtr)
{
    if (handlePtr && *handlePtr)
    {
        if ((*handlePtr)->fileHandle)
            readtga_FileService_6C53AC->Close_51D378((*handlePtr)->fileHandle);
        if (*handlePtr)
            readtga_MemoryService_6C53A8->Free_550477(*handlePtr, READTGA_C_6368E4, 255);
        *handlePtr = NULL;
    }
}

int __cdecl readtga_GetFrameInfo_5378BB(
        struct readtga_handle *handle,
        int *outWidth,
        int *outHeight,
        int *outDuration,
        int *outFormat,
        int *outFrameCount)
{
    if (!handle)
        return -105;
    if (outWidth)
        *outWidth = handle->header.width;
    if (outHeight)
        *outHeight = handle->header.height;
    if (outFrameCount)
        *outFrameCount = handle->totalFrames;
    if (outDuration)
        *outDuration = 100000;
    if (outFormat)
    {
        if (handle->header.bitsPerPixel > 8)
        {
            if (handle->header.bitsPerPixel > 15)
            {
                if (handle->header.bitsPerPixel > 16)
                {
                    if (handle->header.bitsPerPixel > 24)
                        *outFormat = 6;
                    else
                        *outFormat = 4;
                }
                else
                {
                    /* 16 bpp reports format 5; GetFrame creates format 2. */
                    *outFormat = 5;
                }
            }
            else
            {
                *outFormat = 2;
            }
        }
        else
        {
            *outFormat = 0;
        }
    }
    return 0;
}

int __cdecl readtga_GetFrame_537992(struct readtga_handle *handle, struct insane_bitmap *bitmap,
                                    struct hal_color_rgba *palette)
{
    int frameIndex;
    int bppTmp;
    int bppSel;
    int entryBytesTmp;
    int entryBytesSel;
    int entryBytesTmp2;
    int entryBytesSel2;
    int i;
    int j;
    int k;
    uint8_t entry[4];
    struct readtga_handle *tga;
    int height;
    int width;
    int bytesPerPixel;
    struct insane_bitmap *tempBitmap;
    int pixelDataSize;
    bool isWhole;
    uint32_t *palette32;

    /* The original also takes EBX; EBX is never read, it only passes through
       to the blit kernels, so the blits below get 0. */
    tga = handle;
    palette32 = (uint32_t *)palette;
    frameIndex = handle->frameIndex;
    handle->frameIndex = frameIndex + 1;
    if (frameIndex)
    {
        img_NextSequencedName_53CF6F(tga->nextFilename, tga->filename, tga->frameIndex - 1);
        strcpy(tga->filename, tga->nextFilename);
        return readtga_OpenAndGetFrame_538195(bitmap, palette, tga->nextFilename);
    }
    if (palette && tga->header.colorMapType)
    {
        /* SEEK_SET to 18 + idLength skips the ID field. */
        readtga_FileService_6C53AC->Seek_51D3DA(tga->fileHandle, tga->header.idLength + 18, 0);
        /* colorMapOrigin is ignored: entry i always lands in palette[i];
           entries past 256 are read and dropped. */
        switch (tga->header.colorMapEntrySize)
        {
            case 15:
            case 16:
                for (i = 0; i < tga->header.colorMapLength; ++i)
                {
                    readtga_FileService_6C53AC->Read_51D38D(tga->fileHandle, entry, 2);
                    /* A1R5G5B5 little-endian, each channel shifted left by 3:
                       r = (hi << 1) & 0xF8, g = ((hi << 6) | (lo >> 2)) & 0xF8,
                       b = (lo << 3) & 0xF8. */
                    if (i < 256)
                        palette32[i] = (((uint32_t)entry[1] << 1) & 0xF8)
                                     | (((((uint32_t)entry[1] << 6) | ((uint32_t)entry[0] >> 2)) & 0xF8) << 8)
                                     | ((((uint32_t)entry[0] << 3) & 0xFF) << 16)
                                     | 0xFF000000;
                }
                break;
            case 24:
                for (j = 0; j < tga->header.colorMapLength; ++j)
                {
                    readtga_FileService_6C53AC->Read_51D38D(tga->fileHandle, entry, 3);
                    /* B, G, R on disk. */
                    if (j < 256)
                        palette32[j] = (uint32_t)entry[2]
                                     | ((uint32_t)entry[1] << 8)
                                     | ((uint32_t)entry[0] << 16)
                                     | 0xFF000000;
                }
                break;
            case 32:
                for (k = 0; k < tga->header.colorMapLength; ++k)
                {
                    readtga_FileService_6C53AC->Read_51D38D(tga->fileHandle, entry, 4);
                    /* B, G, R, A on disk. */
                    if (k < 256)
                        palette32[k] = (uint32_t)entry[2]
                                     | ((uint32_t)entry[1] << 8)
                                     | ((uint32_t)entry[0] << 16)
                                     | ((uint32_t)entry[3] << 24);
                }
                break;
            default:
                if (tga->header.colorMapEntrySize > 8)
                {
                    if (tga->header.colorMapEntrySize > 16)
                        entryBytesTmp2 = (tga->header.colorMapEntrySize > 24) + 3;
                    else
                        entryBytesTmp2 = 2;
                    entryBytesSel2 = entryBytesTmp2;
                }
                else
                {
                    entryBytesSel2 = 1;
                }
                readtga_FileService_6C53AC->Seek_51D3DA(tga->fileHandle, entryBytesSel2 * tga->header.colorMapLength, 1);
                break;
        }
    }
    else
    {
        if (tga->header.colorMapEntrySize > 8)
        {
            if (tga->header.colorMapEntrySize > 16)
                entryBytesTmp = (tga->header.colorMapEntrySize > 24) + 3;
            else
                entryBytesTmp = 2;
            entryBytesSel = entryBytesTmp;
        }
        else
        {
            entryBytesSel = 1;
        }
        /* SEEK_CUR from offset 18: the ID field (idLength bytes) is not
           skipped on this path. */
        readtga_FileService_6C53AC->Seek_51D3DA(tga->fileHandle, entryBytesSel * tga->header.colorMapLength, 1);
    }
    if (bitmap)
    {
        width = tga->header.width;
        height = tga->header.height;

        if (tga->header.bitsPerPixel > 8)
        {
            if (tga->header.bitsPerPixel > 16)
                bppTmp = (tga->header.bitsPerPixel > 24) + 3;
            else
                bppTmp = 2;
            bppSel = bppTmp;
        }
        else
        {
            bppSel = 1;
        }
        bytesPerPixel = bppSel;
        pixelDataSize = bppSel * height * width;
        tempBitmap = NULL;
        switch (bppSel)
        {
            case 1:
                readtga_BitmapService_6C53B0->Create_50D2C7(&tempBitmap, width, height, BITMAP_FMT_PAL8);
                break;
            case 2:
                /* 16 bpp creates format 2 although GetFrameInfo reports 5. */
                readtga_BitmapService_6C53B0->Create_50D2C7(&tempBitmap, width, height, BITMAP_FMT_RGB555);
                break;
            case 3:
                readtga_BitmapService_6C53B0->Create_50D2C7(&tempBitmap, width, height, BITMAP_FMT_RGB888);
                break;
            case 4:
                readtga_BitmapService_6C53B0->Create_50D2C7(&tempBitmap, width, height, BITMAP_FMT_ARGB8888);
                break;
            default:
                break;
        }
        if (!tempBitmap)
        {
            readtga_Share_6C53B4->Printf_50C66C(IMG_READTGA_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_63690C);
            return -101;
        }

        /* Guard: what a file that ends early leaves out is black. The original shows what lies in memory. */
        memset(tempBitmap->pixels, 0, (size_t)pixelDataSize);

        if (tga->header.imageType < 9)
        {
            isWhole = readtga_FileService_6C53AC->Read_51D38D(tga->fileHandle, tempBitmap->pixels, pixelDataSize) ==
                      pixelDataSize;
        }
        else
        {
            isWhole = readtga_DecodeRLE_537FAF(tga->fileHandle, tempBitmap->pixels, bytesPerPixel, height * width) == 0;
        }

        /* Port change: the log names a file that ends early. The menu still draws the picture, so there is no message
         * of the INSANE library, which would open the debug box. */
        if (!isWhole)
        {
            img_LogBadPicture(tga->filename, "The file ends too early, the rest of the picture is black");
        }

        switch (tga->header.imageDescriptor & 0x30)
        {
            case 0x00:
                /* Bottom-left origin: bitmap_Blit reads the source rows
                   bottom-up. */
                bitmap_Blit_533267(bitmap, NULL, 0, 0, tempBitmap, 0);
                break;
            case 0x10:
                /* Only a horizontal flip, no vertical flip. The original
                   pushes 6 arguments for this 5-parameter call (the caller
                   cleans 0x18 bytes). */
                bitmap_FlipHorizontal_532EFF(bitmap, NULL, 0, 0, tempBitmap);
                break;
            case 0x20:
                /* Top-left origin: straight top-down copy. */
                bitmap_BlitUp_52EA80(bitmap, NULL, 0, 0, tempBitmap, NULL);
                break;
            case 0x30:
                /* Flips into bitmap, then blits bitmap onto itself
                   (source == destination). */
                bitmap_FlipHorizontal_532EFF(bitmap, NULL, 0, 0, tempBitmap);
                bitmap_Blit_533267(bitmap, NULL, 0, 0, bitmap, 0);
                break;
            default:
                break;
        }
        readtga_BitmapService_6C53B0->Free_50DAE8(&tempBitmap);
    }
    return 0;
}

int __cdecl readtga_DecodeRLE_537FAF(void *fileHandle, void *outBuf, int bytesPerPixel, int pixelCount)
{
    uint8_t *out = outBuf;

    while (pixelCount > 0)
    {
        int packet = readtga_FileService_6C53AC->GetChar_51D56D(fileHandle);
        int size = (packet & 0x7F) + 1;

        if (packet == -1)
        {
            return -1;
        }

        /* Guard: the last packet ends with the picture. The original writes past the buffer. */
        if (size > pixelCount)
        {
            size = pixelCount;
        }

        pixelCount -= size;

        if ((packet & 0x80) != 0)
        {
            uint8_t pixel[4];

            /* Guard: a file that ends here ends the picture. The original repeats a pixel it did not read. */
            if (readtga_FileService_6C53AC->Read_51D38D(fileHandle, pixel, bytesPerPixel) != bytesPerPixel)
            {
                return -1;
            }

            for (int i = 0; i < size; ++i)
            {
                memcpy(out, pixel, (size_t)bytesPerPixel);
                out += bytesPerPixel;
            }
        }
        else
        {
            /* Port change: the caller learns that the file ends inside the last literals, too. */
            if (readtga_FileService_6C53AC->Read_51D38D(fileHandle, out, bytesPerPixel * size) != bytesPerPixel * size)
            {
                return -1;
            }

            out += bytesPerPixel * size;
        }
    }

    return 0;
}

int __cdecl readtga_OpenAndGetFrame_538195(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename)
{
    struct readtga_handle *outHandle;
    int status;

    status = readtga_Open_53770D(&outHandle, filename);
    if (!status)
    {
        status = readtga_GetFrame_537992(outHandle, bitmap, palette);
        readtga_Close_537855(&outHandle);
    }
    return status;
}
