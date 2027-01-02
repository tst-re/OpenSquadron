/**
 * @file readbm.c
 * @brief READBM -- the "Std (Jedi Knight) BM" READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readbm lifecycle module plus the
 * @c READANIM=insane_bm service-type entry (@ref readbm_ReadanimVtable_636950),
 * which READAUTO enumerates through @c READANIM.chainto.
 *
 * READBM decodes the LucasArts / Factor 5 "Std BM" container (4-byte @c "BM  "
 * magic, not the Windows .BMP format). The 128-byte header carries the colour
 * model, bits per pixel, channel layout, palette type, frame count and
 * compression; pixel data is raw or RLE (@ref readbm_DecodeRLE_538EE3); an
 * optional palette sits at the end of the file.
 *
 * Original source file: Readbm.c (F:\\btm\\INSANE\\source\\image\\Readbm.c)
 */

#include "readbm/readbm.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>  /* snprintf, SEEK_SET, SEEK_END */
#include <string.h> /* memcmp, memcpy, strlen, _stricmp */

#include "hal/types.h" /* struct hal_color_rgba */
#include "img/img.h"   /* img_ReportBadPicture, img_LogBadPicture */

/** First bytes of a BM file. */
#define READBM_MAGIC "BM  "

/** Bytes of the header, and of the width and height in front of each frame. */
#define READBM_HEADER_SIZE 128
#define READBM_SIZE_RECORD 8

/** Entries of a palette. */
#define READBM_COLORS 256

/** Reason in the log for pixels or a palette that are not all there. */
#define READBM_CUT_SHORT "The file ends too early"

/* ------------------------------------------------------------------ */
/*  String-literal constants (Readbm.c .rdata).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READBM_63696C[] = "LECMODULE=insane_readbm";
static char READANIM_INSANE_BM_636984[]      = "READANIM=insane_bm";
static char READANIM_INSANE_BM_636998[]      = "READANIM=insane_bm";
static char LECMODULE_INSANE_READBM_6369AC[] = "LECMODULE=insane_readbm";
static char MEMORY_WORKSPACE_6369C4[]        = "MEMORY.workspace";
static char FILE_IO_6369D8[]                 = "FILE.io";
static char BITMAP_WORKSPACE_6369E0[]        = "BITMAP.workspace";

static const char READBM_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6369F4[] =
    "ReadBm Module: Cannot allocate memory services.";
static const char READBM_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636A24[] =
    "ReadBm Module: Cannot allocate file services.";
static const char READBM_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_636A54[] =
    "ReadBm Module: Cannot allocate bitmap services.";

static char STD_BM_636A84[]                                = "Std BM";
static char READS_STD_BM_FILES_636A8C[]                    = "Reads Std BM files.";
static char THIS_MODULE_READS_STD_JEDI_KNIGHT_BM_FILES_636AA0[] =
    "This module reads Std (Jedi Knight) BM files. ";
static char BM_EXTENSION_636AD0[]                          = ".BM";
static char BM_EXTENSION_636AD4[]                          = ".bm";
static char RB_636AD8[]                                    = "rb";

static const char READBM_C_636ADC[] = "F:\\btm\\INSANE\\source\\image\\Readbm.c";
static char       RB_636B00[]       = "rb";
static const char READBM_C_636B04[] = "F:\\btm\\INSANE\\source\\image\\Readbm.c";
static const char READBM_C_636B28[] = "F:\\btm\\INSANE\\source\\image\\Readbm.c";
static const char IMG_READBM_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_636B4C[] =
    "img_readbm_GetFrame: Can't allocate work memory.";


/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readbm_ModuleVtable_636940 = {
    &readbm_Init_5381F0,
    &readbm_Shutdown_538231,
    &readbm_Startup_538257,
    (void (__cdecl *)(void))&readbm_Cleanup_53830F,
};

/* The slots take an opaque handle; the module functions take the concrete
   readbm_handle, so those slots are cast (same cdecl ABI). */
struct insane_readanim_vtable readbm_ReadanimVtable_636950 = {
    &readbm_GetInfo_53834B,
    (int (__cdecl *)(void **, char *))&readbm_Open_5384DF,
    (void (__cdecl *)(void **))&readbm_Close_538724,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *))&readbm_GetFrameInfo_538790,
    (int (__cdecl *)(void *, struct insane_bitmap *, struct hal_color_rgba *))&readbm_GetFrame_538902,
    &readbm_OpenAndGetFrame_539294,
    &readbm_CanRead_53840B,
};

/* .bss: zero-filled by the loader. */
struct memory_buffers_vtable *readbm_MemoryService_6C53C0 = NULL;
struct stdfile_file_vtable   *readbm_FileService_6C53C4   = NULL;
struct insane_bitmap_vtable  *readbm_BitmapService_6C53C8 = NULL;
struct lec_share             *readbm_Share_6C53CC         = NULL;
void                         *readbm_Config_6C53D0        = NULL;

/* The reader's empty-string return slot (Readbm.c .bss @ 0x6C53D4). */
static char readbm_EmptyString_6C53D4[4];

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readbm_Init_5381F0(struct lec_share *share, void *param)
{
    readbm_Share_6C53CC = share;
    readbm_Config_6C53D0 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READBM_63696C, &readbm_ModuleVtable_636940);
    readbm_Share_6C53CC->RegisterService_50BB16(READANIM_INSANE_BM_636984, &readbm_ReadanimVtable_636950);
    return 0;
}

int __cdecl readbm_Shutdown_538231(void)
{
    readbm_Share_6C53CC->UnregisterService_50BBDE(READANIM_INSANE_BM_636998);
    return readbm_Share_6C53CC->UnregisterService_50BBDE(LECMODULE_INSANE_READBM_6369AC);
}

int __cdecl readbm_Startup_538257(void)
{
    readbm_MemoryService_6C53C0 =
        (struct memory_buffers_vtable *)readbm_Share_6C53CC->GetService_50BC78(MEMORY_WORKSPACE_6369C4, readbm_Config_6C53D0);
    readbm_FileService_6C53C4 =
        (struct stdfile_file_vtable *)readbm_Share_6C53CC->GetService_50BC78(FILE_IO_6369D8, readbm_Config_6C53D0);
    readbm_BitmapService_6C53C8 =
        (struct insane_bitmap_vtable *)readbm_Share_6C53CC->GetService_50BC78(BITMAP_WORKSPACE_6369E0, readbm_Config_6C53D0);
    if (readbm_MemoryService_6C53C0)
    {
        if (readbm_FileService_6C53C4)
        {
            if (readbm_BitmapService_6C53C8)
            {
                return 0;
            }
            else
            {
                readbm_Share_6C53CC->Printf_50C66C(READBM_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_636A54);
                return -1;
            }
        }
        else
        {
            readbm_Share_6C53CC->Printf_50C66C(READBM_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636A24);
            return -1;
        }
    }
    else
    {
        readbm_Share_6C53CC->Printf_50C66C(READBM_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6369F4);
        return -1;
    }
}

int __cdecl readbm_Cleanup_53830F(void)
{
    readbm_Share_6C53CC->ReleaseService_50BDBD(readbm_MemoryService_6C53C0);
    readbm_Share_6C53CC->ReleaseService_50BDBD(readbm_FileService_6C53C4);
    return readbm_Share_6C53CC->ReleaseService_50BDBD(readbm_BitmapService_6C53C8);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readbm_GetInfo_53834B(int query)
{
    char *result;

    switch (query)
    {
        case 0:
            result = STD_BM_636A84;
            break;
        case 1:
            result = READS_STD_BM_FILES_636A8C;
            break;
        case 2:
            result = THIS_MODULE_READS_STD_JEDI_KNIGHT_BM_FILES_636AA0;
            break;
        case 100:
            result = BM_EXTENSION_636AD0;
            break;
        default:
            result = readbm_EmptyString_6C53D4;
            break;
    }
    return result;
}

int __cdecl readbm_CanRead_53840B(char *filename, int pass)
{
    /* Guard: a file shorter than the magic is no BM file. The original compares memory it never filled. */
    char magic[4] = {0};
    void *fileHandle;
    signed int length;

    length = (signed int)strlen(filename);

    if (length > 3 && !_stricmp(&filename[length - 3], BM_EXTENSION_636AD4))
    {
        return 1;
    }

    if (pass)
    {
        fileHandle = readbm_FileService_6C53C4->Open_51D360(filename, RB_636AD8);

        if (fileHandle)
        {
            readbm_FileService_6C53C4->Read_51D38D(fileHandle, magic, 4);
            readbm_FileService_6C53C4->Close_51D378(fileHandle);

            if (memcmp(magic, READBM_MAGIC, sizeof(magic)) == 0)
            {
                return 1;
            }
        }
    }

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Checks                                                              */
/* ------------------------------------------------------------------ */

/* Bits, shift and loss of a channel. The converters take a mask from a table with the bits. */
static bool readbm_IsChannelValid(int bits, int shift, int loss)
{
    return bits >= 0 && bits <= 8 && shift >= 0 && shift < 32 && loss >= 0 && loss <= 8;
}

static bool readbm_IsColorValid(const struct readbm_handle *handle)
{
    const struct insane_bitmap_format *format = &handle->format;

    if (handle->colorModel == READBM_COLOR_INDEXED)
    {
        return handle->bitsPerPixel <= 8;
    }

    /* The color models 3 and 4 of the original have no converter: it leaves the bitmap of the caller unfilled. */
    if (handle->colorModel != READBM_COLOR_RGB && handle->colorModel != READBM_COLOR_RGBA)
    {
        return false;
    }

    if (handle->bitsPerPixel <= 8 || handle->bitsPerPixel > 32)
    {
        return false;
    }

    if (!readbm_IsChannelValid(format->rBits, format->rShift, format->rLoss) ||
        !readbm_IsChannelValid(format->gBits, format->gShift, format->gLoss) ||
        !readbm_IsChannelValid(format->bBits, format->bShift, format->bLoss))
    {
        return false;
    }

    return handle->colorModel == READBM_COLOR_RGB ||
           readbm_IsChannelValid(format->aBits, format->aShift, format->aLoss);
}

/* Guard: returns what is wrong with the size of the current frame, or NULL. The original does not check it: the size of
 * the work bitmap of a large frame does not fit an int, and the pixels are written past its end. */
static const char *readbm_FindSizeProblem(const struct readbm_handle *handle)
{
    if (handle->width == 0 || handle->height == 0)
    {
        return "The picture has no pixels";
    }

    if (handle->width > READBM_MAX_SIDE || handle->height > READBM_MAX_SIDE)
    {
        return "The picture is too large";
    }

    return NULL;
}

/* Guard: returns what is wrong with the header, or NULL. The original checks only the magic. With another color or
 * compression it writes past the work bitmap, or shows what lies in memory. */
static const char *readbm_FindHeaderProblem(const struct readbm_handle *handle)
{
    if (!readbm_IsColorValid(handle))
    {
        return "Its kind of color is not supported";
    }

    if (handle->compression > READBM_COMPRESSION_RLE_2)
    {
        return "Its kind of compression is not supported";
    }

    if (handle->frameCount == 0 || handle->frameCount > READBM_MAX_FRAMES)
    {
        return "Its number of frames is wrong";
    }

    return readbm_FindSizeProblem(handle);
}

/* Port change: the log names a damaged file with the reason. The original says nothing. */
static int readbm_ReportPicture(const struct readbm_handle *handle, const char *reason)
{
    img_ReportBadPicture(readbm_Share_6C53CC, "ReadBm", handle->filename, reason);

    return READBM_ERROR_PICTURE;
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readbm_Open_5384DF(struct readbm_handle **outHandle, char *filename)
{
    struct readbm_handle *handle;
    const char *problem;
    int status;

    handle = (struct readbm_handle *)readbm_MemoryService_6C53C0->Alloc_55032D(sizeof(*handle), READBM_C_636ADC, 212);

    if (!handle)
    {
        return -1;
    }

    snprintf(handle->filename, sizeof(handle->filename), "%s", filename);
    handle->frameIndex = 0;
    handle->fileHandle = readbm_FileService_6C53C4->Open_51D360(filename, RB_636B00);

    if (!handle->fileHandle)
    {
        readbm_MemoryService_6C53C0->Free_550477(handle, READBM_C_636B04, 263);
        return -103;
    }

    /* Guard: without a whole header and size the original works with what lies in memory. */
    if (readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, handle, READBM_HEADER_SIZE) != READBM_HEADER_SIZE ||
        readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, &handle->width, READBM_SIZE_RECORD) !=
            READBM_SIZE_RECORD)
    {
        status = readbm_ReportPicture(handle, "The file is too short");
    }
    else if (memcmp(handle->magic, READBM_MAGIC, sizeof(handle->magic)) != 0)
    {
        readbm_ReportPicture(handle, "Not a BM file");
        status = -102;
    }
    else
    {
        problem = readbm_FindHeaderProblem(handle);
        status = problem ? readbm_ReportPicture(handle, problem) : 0;
    }

    if (status)
    {
        readbm_Close_538724(&handle);
        return status;
    }

    *outHandle = handle;

    return 0;
}

void __cdecl readbm_Close_538724(struct readbm_handle **handlePtr)
{
    if (handlePtr && *handlePtr)
    {
        if ((*handlePtr)->fileHandle)
            readbm_FileService_6C53C4->Close_51D378((*handlePtr)->fileHandle);
        if (*handlePtr)
            readbm_MemoryService_6C53C0->Free_550477(*handlePtr, READBM_C_636B28, 286);
        *handlePtr = NULL;
    }
}

int __cdecl readbm_GetFrameInfo_538790(struct readbm_handle *handle, int *outWidth, int *outHeight, int *outDuration,
                                       int *outFormat, int *outFrameCount)
{
    if (!handle)
    {
        return -105;
    }

    if (outWidth)
    {
        *outWidth = (int)handle->width;
    }

    if (outHeight)
    {
        *outHeight = (int)handle->height;
    }

    if (outFrameCount)
    {
        *outFrameCount = (int)handle->frameCount;
    }

    if (outDuration)
    {
        *outDuration = 100000;
    }

    if (outFormat)
    {
        /* A blue channel with less than 8 bits gives a BGR format, whatever its place. GetFrame converts the pixels, so
         * the colors stay right. */
        bool isBgr = handle->format.bLoss != 0;

        if (handle->colorModel == READBM_COLOR_INDEXED)
        {
            *outFormat = BITMAP_FMT_PAL8;
        }
        else if (handle->colorModel == READBM_COLOR_RGB)
        {
            if (handle->bitsPerPixel == 15)
            {
                *outFormat = isBgr ? BITMAP_FMT_BGR555 : BITMAP_FMT_RGB555;
            }
            else if (handle->bitsPerPixel == 16)
            {
                *outFormat = isBgr ? BITMAP_FMT_BGR565 : BITMAP_FMT_RGB565;
            }
            else
            {
                *outFormat = isBgr ? BITMAP_FMT_BGR888 : BITMAP_FMT_RGB888;
            }
        }
        else if (handle->bitsPerPixel == 16)
        {
            *outFormat = isBgr ? BITMAP_FMT_ABGR1555 : BITMAP_FMT_ARGB1555;
        }
        else
        {
            *outFormat = isBgr ? BITMAP_FMT_ABGR8888 : BITMAP_FMT_ARGB8888;
        }
    }

    return 0;
}

/* Decodes the pixels at the current position into a work bitmap and copies them to the bitmap of the caller. */
static int readbm_ReadPixels(struct readbm_handle *handle, struct insane_bitmap *bitmap)
{
    struct insane_bitmap *dstBitmap = NULL;
    int width = (int)handle->width;
    int height = (int)handle->height;
    int bytesPerPixel = handle->bitsPerPixel > 8 ? (int)(handle->bitsPerPixel + 7) / 8 : 1;
    int pixelDataSize = bytesPerPixel * height * width;
    bool isWhole;

    if (handle->colorModel == READBM_COLOR_INDEXED)
    {
        readbm_BitmapService_6C53C8->Create_50D2C7(&dstBitmap, width, height, BITMAP_FMT_PAL8);
    }
    else
    {
        readbm_BitmapService_6C53C8->CreateEx_50D91D(&dstBitmap, width, height, (int)handle->colorModel, bytesPerPixel,
                                                     (int)handle->bitsPerPixel, &handle->format);
    }

    if (!dstBitmap)
    {
        readbm_Share_6C53CC->Printf_50C66C(IMG_READBM_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_636B4C);
        return -101;
    }

    if (handle->compression == READBM_COMPRESSION_NONE)
    {
        isWhole = readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, dstBitmap->pixels, pixelDataSize) ==
                  pixelDataSize;
    }
    else
    {
        /* Guard: the packets have the pixel size of the file. The original takes the one of the caller's bitmap, which
         * can be larger, and writes past the work bitmap. */
        isWhole = readbm_DecodeRLE_538EE3(handle->fileHandle, dstBitmap->pixels, bytesPerPixel, height * width) == 0;
    }

    if (isWhole)
    {
        bitmap_BlitUp_52EA80(bitmap, NULL, 0, 0, dstBitmap, NULL);
    }

    readbm_BitmapService_6C53C8->Free_50DAE8(&dstBitmap);

    /* Guard: the original shows what lies in memory. Unlike a TGA file, a BM file that is cut short has lost the
     * palette at its end too, so nothing of it is used. */
    return isWhole ? 0 : readbm_ReportPicture(handle, READBM_CUT_SHORT);
}

/* Reads the palette from the end of the file and returns to the current position. */
static int readbm_ReadPalette(struct readbm_handle *handle, struct hal_color_rgba *palette)
{
    uint8_t rgbPalette[3 * READBM_COLORS];
    bool isRgb = handle->paletteType == READBM_PALETTE_RGB;
    int size = isRgb ? (int)sizeof(rgbPalette) : 4 * READBM_COLORS;
    int pixelEnd;
    bool isWhole;

    if (!isRgb && handle->paletteType != READBM_PALETTE_RGBA)
    {
        /* Guard: the original leaves the palette as it is, so the colors are what lies in memory. */
        if (handle->colorModel == READBM_COLOR_INDEXED)
        {
            for (int i = 0; i < READBM_COLORS; ++i)
            {
                palette[i] = (struct hal_color_rgba){.a = 0xFF};
            }

            img_LogBadPicture(handle->filename, "The picture has no palette, it is black");
        }

        return 0;
    }

    pixelEnd = readbm_FileService_6C53C4->Tell_51D3C5(handle->fileHandle);
    readbm_FileService_6C53C4->Seek_51D3DA(handle->fileHandle, -size, SEEK_END);

    /* Guard: the palette of a file that is cut short would begin inside its pixels. */
    isWhole =
        readbm_FileService_6C53C4->Tell_51D3C5(handle->fileHandle) >= pixelEnd &&
        readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, isRgb ? (void *)rgbPalette : palette, size) == size;
    readbm_FileService_6C53C4->Seek_51D3DA(handle->fileHandle, pixelEnd, SEEK_SET);

    if (!isWhole)
    {
        return readbm_ReportPicture(handle, READBM_CUT_SHORT);
    }

    if (isRgb)
    {
        for (int i = 0; i < READBM_COLORS; ++i)
        {
            palette[i] = (struct hal_color_rgba){
                .r = rgbPalette[3 * i], .g = rgbPalette[3 * i + 1], .b = rgbPalette[3 * i + 2], .a = 0xFF};
        }
    }

    return 0;
}

int __cdecl readbm_GetFrame_538902(struct readbm_handle *handle, struct insane_bitmap *bitmap,
                                   struct hal_color_rgba *palette)
{
    int status = 0;

    /* Guard: the original lets one frame more pass and reads it from what follows the last one. */
    if (handle->frameIndex >= handle->frameCount)
    {
        return -1;
    }

    if (handle->frameIndex++ > 0)
    {
        const char *problem = READBM_CUT_SHORT;

        /* Guard: the original does not check the size of a later frame either. */
        if (readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, &handle->width, READBM_SIZE_RECORD) ==
            READBM_SIZE_RECORD)
        {
            problem = readbm_FindSizeProblem(handle);
        }

        if (problem)
        {
            return readbm_ReportPicture(handle, problem);
        }
    }

    if (bitmap)
    {
        status = readbm_ReadPixels(handle, bitmap);
    }

    if (!status && palette)
    {
        status = readbm_ReadPalette(handle, palette);
    }

    return status;
}

/* ------------------------------------------------------------------ */
/*  RLE                                                                 */
/* ------------------------------------------------------------------ */

int __cdecl readbm_DecodeRLE_538EE3(void *fileHandle, void *outBuf, int bytesPerPixel, int pixelCount)
{
    uint8_t *out = outBuf;
    uint8_t packedSize[4];

    /* The size of the packets in bytes is read and never used. */
    if (readbm_FileService_6C53C4->Read_51D38D(fileHandle, packedSize, sizeof(packedSize)) != sizeof(packedSize))
    {
        return -1;
    }

    while (pixelCount > 0)
    {
        int packet = readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
        int size = (packet >> 1) + 1;

        if (packet < 0)
        {
            return -1;
        }

        /* Guard: the last packet ends with the picture. The original writes past the buffer. */
        if (size > pixelCount)
        {
            size = pixelCount;
        }

        pixelCount -= size;

        if ((packet & 1) != 0)
        {
            uint8_t pixel[4];

            if (readbm_FileService_6C53C4->Read_51D38D(fileHandle, pixel, bytesPerPixel) != bytesPerPixel)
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
            if (readbm_FileService_6C53C4->Read_51D38D(fileHandle, out, bytesPerPixel * size) != bytesPerPixel * size)
            {
                return -1;
            }

            out += bytesPerPixel * size;
        }
    }

    return 0;
}

int __cdecl readbm_OpenAndGetFrame_539294(struct insane_bitmap *bitmap, struct hal_color_rgba *palette, char *filename)
{
    int status;
    struct readbm_handle *outHandle;

    status = readbm_Open_5384DF(&outHandle, filename);
    if (!status)
    {
        status = readbm_GetFrame_538902(outHandle, bitmap, palette);
        readbm_Close_538724(&outHandle);
    }
    return status;
}
