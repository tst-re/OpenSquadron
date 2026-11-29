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

#include <stdint.h>
#include <string.h>     /* memset, strlen, _stricmp */

/* The standard memset stands in for the engine's memset_lib_550B60 (same
   result for a byte fill). */
#define memset_lib_550B60(dst, c, n)    (memset((dst), (c), (size_t)(n)))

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
    uint8_t magic[4];
    void *fileHandle;
    signed int length;

    length = (signed int)strlen(filename);
    if (length > 3 && !_stricmp(&filename[length - 3], BM_EXTENSION_636AD4))
        return 1;
    if (pass)
    {
        fileHandle = readbm_FileService_6C53C4->Open_51D360(filename, RB_636AD8);
        if (fileHandle)
        {
            readbm_FileService_6C53C4->Read_51D38D(fileHandle, magic, 4);
            readbm_FileService_6C53C4->Close_51D378(fileHandle);
            /* The 4 bytes are assembled big-endian and compared with 'BM  '. */
            if ((((uint32_t)magic[0] << 24) | ((uint32_t)magic[1] << 16)
                 | ((uint32_t)magic[2] << 8) | (uint32_t)magic[3]) == 0x424D2020)
                return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readbm_Open_5384DF(struct readbm_handle **outHandle, char *filename)
{
    int status;
    struct readbm_handle *handle;

    handle = (struct readbm_handle *)readbm_MemoryService_6C53C0->Alloc_55032D(144, READBM_C_636ADC, 212);
    status = (handle != NULL) - 1;
    if (handle != NULL)
    {
        handle->fileHandle = readbm_FileService_6C53C4->Open_51D360(filename, RB_636B00);
        if (handle->fileHandle)
        {
            handle->magic[0] = 0;
            readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, handle, 128);
            readbm_FileService_6C53C4->Read_51D38D(handle->fileHandle, &handle->width, 8);
            /* The header dwords are stored back unchanged (a byte-order
               conversion that is the identity on little-endian; colorModel
               at +0x20 is not touched). */
            handle->unknown_04 = handle->unknown_04;
            handle->compression = handle->compression;
            handle->paletteType = handle->paletteType;
            handle->frameCount = handle->frameCount;
            handle->unknown_14 = handle->unknown_14;
            handle->unknown_18 = handle->unknown_18;
            handle->unknown_1C = handle->unknown_1C;
            handle->bitsPerPixel = handle->bitsPerPixel;
            handle->format = handle->format;
            /* The magic is assembled bytewise big-endian: 'BM  '. */
            if ((((uint32_t)(uint8_t)handle->magic[0] << 24) | ((uint32_t)(uint8_t)handle->magic[1] << 16)
                 | ((uint32_t)(uint8_t)handle->magic[2] << 8) | (uint32_t)(uint8_t)handle->magic[3]) == 0x424D2020)
            {
                handle->frameIndex = 0;
                *outHandle = handle;
                return 0;
            }
            status = -102;
            readbm_FileService_6C53C4->Close_51D378(handle->fileHandle);
        }
        else
        {
            status = -103;
        }
        if (handle)
            readbm_MemoryService_6C53C0->Free_550477(handle, READBM_C_636B04, 263);
    }
    return status;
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

int __cdecl readbm_GetFrameInfo_538790(
        struct readbm_handle *handle,
        int *outWidth,
        int *outHeight,
        int *outDuration,
        int *outFormat,
        int *outFrameCount)
{
    if (!handle)
        return -105;
    if (outWidth)
        *outWidth = (int)handle->width;
    if (outHeight)
        *outHeight = (int)handle->height;
    if (outFrameCount)
        *outFrameCount = (int)handle->frameCount;
    if (outDuration)
        *outDuration = 100000;
    if (outFormat)
    {
        switch (handle->colorModel)
        {
            case 0u:
                *outFormat = 0;
                break;
            case 1u:
                if (handle->bitsPerPixel == 15)
                {
                    if (handle->format.bLoss)
                        *outFormat = 7;
                    else
                        *outFormat = 2;
                }
                else if (handle->bitsPerPixel == 16)
                {
                    if (handle->format.bLoss)
                        *outFormat = 8;
                    else
                        *outFormat = 3;
                }
                else if (handle->format.bLoss)
                {
                    *outFormat = 9;
                }
                else
                {
                    *outFormat = 4;
                }
                break;
            case 2u:
                if (handle->bitsPerPixel == 16)
                {
                    if (handle->format.bLoss)
                        *outFormat = 10;
                    else
                        *outFormat = 5;
                }
                else if (handle->format.bLoss)
                {
                    *outFormat = 11;
                }
                else
                {
                    *outFormat = 6;
                }
                break;
            case 3u:
            case 4u:
                *outFormat = 6;
                break;
            default:
                return 0;
        }
    }
    return 0;
}

int __cdecl readbm_GetFrame_538902(struct readbm_handle *handle, struct insane_bitmap *bitmap,
                                   struct hal_color_rgba *palette)
{
    uint32_t frameIndex;
    int compression;
    int bppTmp;
    int bppSel;
    int savedPosType3;
    int savedPosType2;
    int i;
    uint8_t rgbPalette[768];
    struct insane_bitmap_format_rgb rgbFormatModel4;
    struct insane_bitmap_format_rgb rgbFormatModel3;
    struct insane_bitmap_format rgbaFormatModel2;
    struct insane_bitmap_format_rgb rgbFormatModel1;
    struct readbm_handle *bm;
    int height;
    int width;
    int bytesPerPixel;
    struct insane_bitmap *dstBitmap;
    int pixelDataSize;

    /* The original also takes EBX; EBX is never read, it only passes through
       to the blit kernels, so the blit below gets 0. */
    bm = handle;
    dstBitmap = NULL;
    /* Unsigned frameIndex > frameCount: frameCount + 1 frames pass, and the
       extra one reads past the last frame record. */
    if (handle->frameIndex > handle->frameCount)
        return -1;
    frameIndex = bm->frameIndex;
    bm->frameIndex = frameIndex + 1;
    if (frameIndex)
        readbm_FileService_6C53C4->Read_51D38D(bm->fileHandle, &bm->width, 8);
    if (bitmap)
    {
        width = (int)bm->width;
        height = (int)bm->height;
        if (bm->bitsPerPixel > 8)
        {
            if (bm->bitsPerPixel > 16)
                bppTmp = (bm->bitsPerPixel > 24) + 3;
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
        switch (bm->colorModel)
        {
            case 0u:
                readbm_BitmapService_6C53C8->Create_50D2C7(&dstBitmap, width, height, BITMAP_FMT_PAL8);
                break;
            case 1u:
                rgbFormatModel1 = *(struct insane_bitmap_format_rgb *)&bm->format;
                readbm_BitmapService_6C53C8->CreateEx_50D91D(&dstBitmap, width, height, 1, bytesPerPixel,
                                                             (int)bm->bitsPerPixel,
                                                             (const struct insane_bitmap_format *)&rgbFormatModel1);
                break;
            case 2u:
                rgbaFormatModel2 = bm->format;
                readbm_BitmapService_6C53C8->CreateEx_50D91D(&dstBitmap, width, height, 2, bytesPerPixel,
                                                             (int)bm->bitsPerPixel, &rgbaFormatModel2);
                break;
            case 3u:
                rgbFormatModel3 = *(struct insane_bitmap_format_rgb *)&bm->format;
                readbm_BitmapService_6C53C8->CreateEx_50D91D(&dstBitmap, width, height, 3, bytesPerPixel,
                                                             (int)bm->bitsPerPixel,
                                                             (const struct insane_bitmap_format *)&rgbFormatModel3);
                break;
            case 4u:
                /* Colour model 4 creates a colour-model-5 bitmap. */
                rgbFormatModel4 = *(struct insane_bitmap_format_rgb *)&bm->format;
                readbm_BitmapService_6C53C8->CreateEx_50D91D(&dstBitmap, width, height, 5, bytesPerPixel,
                                                             (int)bm->bitsPerPixel,
                                                             (const struct insane_bitmap_format *)&rgbFormatModel4);
                break;
            default:
                break;
        }
        /* A colour model > 4 creates no work bitmap and is reported as
           "Can't allocate work memory" (-101). */
        if (!dstBitmap)
        {
            readbm_Share_6C53CC->Printf_50C66C(IMG_READBM_GETFRAME_CAN_T_ALLOCATE_WORK_MEMORY_636B4C);
            return -101;
        }
        compression = (int)bm->compression;
        if (compression)
        {
            /* DecodeRLE gets the caller bitmap's bytesPerPixel, not this BM's. */
            if (compression > 0 && compression <= 2)
                readbm_DecodeRLE_538EE3(bm->fileHandle, dstBitmap->pixels, bitmap->bytesPerPixel, height * width);
        }
        else
        {
            readbm_FileService_6C53C4->Read_51D38D(bm->fileHandle, dstBitmap->pixels, pixelDataSize);
        }
        bitmap_BlitUp_52EA80(bitmap, NULL, 0, 0, dstBitmap, NULL);
        readbm_BitmapService_6C53C8->Free_50DAE8(&dstBitmap);
    }
    if (palette)
    {
        if (bm->paletteType == 2)
        {
            /* 768 RGB bytes at the file end (SEEK_END -768), expanded to
               R | G << 8 | B << 16 | 0xFF000000. */
            savedPosType2 = readbm_FileService_6C53C4->Tell_51D3C5(bm->fileHandle);
            readbm_FileService_6C53C4->Seek_51D3DA(bm->fileHandle, -768, 2);
            readbm_FileService_6C53C4->Read_51D38D(bm->fileHandle, rgbPalette, 768);
            for (i = 0; i < 256; ++i)
                ((uint32_t *)palette)[i] = (uint32_t)rgbPalette[3 * i]
                                         | ((uint32_t)rgbPalette[3 * i + 1] << 8)
                                         | ((uint32_t)rgbPalette[3 * i + 2] << 16)
                                         | 0xFF000000;
            readbm_FileService_6C53C4->Seek_51D3DA(bm->fileHandle, savedPosType2, 0);
        }
        else if (bm->paletteType == 3)
        {
            /* 1024 RGBA bytes at the file end (SEEK_END -1024). */
            savedPosType3 = readbm_FileService_6C53C4->Tell_51D3C5(bm->fileHandle);
            readbm_FileService_6C53C4->Seek_51D3DA(bm->fileHandle, -1024, 2);
            readbm_FileService_6C53C4->Read_51D38D(bm->fileHandle, palette, 1024);
            readbm_FileService_6C53C4->Seek_51D3DA(bm->fileHandle, savedPosType3, 0);
        }
    }
    return 0;
}

int __cdecl readbm_DecodeRLE_538EE3(void *fileHandle, void *outBuf, int bytesPerPixel, int pixelCount)
{
    int sizeByte0;
    int sizeBytes01;
    int sizeBytes012;
    uint16_t *out16;
    uint32_t *out32;
    uint32_t pixel32;
    uint16_t pixel16;
    int i;
    int size;
    int packedSize;
    uint8_t pixel24Lo;

    /* The 4-byte little-endian packed size is read and never used. */
    sizeByte0 = readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
    sizeBytes01 = (readbm_FileService_6C53C4->GetChar_51D56D(fileHandle) << 8) | sizeByte0;
    sizeBytes012 = (readbm_FileService_6C53C4->GetChar_51D56D(fileHandle) << 16) | sizeBytes01;
    packedSize = (readbm_FileService_6C53C4->GetChar_51D56D(fileHandle) << 24) | sizeBytes012;
    (void)packedSize;
    /* No bound check in any case: pixelCount may go negative and the last
       packet writes past the buffer. */
    switch (bytesPerPixel)
    {
        case 1:
            while (pixelCount > 0)
            {
                size = readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
                if (size < 0)
                    break;
                if ((size & 1) != 0)
                {
                    size = (size >> 1) + 1;
                    memset_lib_550B60((char *)outBuf, (char)readbm_FileService_6C53C4->GetChar_51D56D(fileHandle), size);
                }
                else
                {
                    size = (size >> 1) + 1;
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, outBuf, size);
                }
                pixelCount -= size;
                outBuf = (char *)outBuf + size;
            }
            break;
        case 2:
            out16 = (uint16_t *)outBuf;
            while (pixelCount > 0)
            {
                size = readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
                if (size < 0)
                    break;
                if ((size & 1) != 0)
                {
                    size = (size >> 1) + 1;
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, &pixel16, 2);
                    for (i = 0; i < size; ++i)
                        *out16++ = pixel16;
                }
                else
                {
                    size = (size >> 1) + 1;
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, out16, 2 * size);
                    out16 += size;
                }
                pixelCount -= size;
            }
            break;
        case 3:
            while (pixelCount > 0)
            {
                size = readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
                if (size < 0)
                    break;
                if ((size & 1) != 0)
                {
                    size = (size >> 1) + 1;
                    pixel24Lo = (uint8_t)readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, &pixel16, 2);
                    for (i = 0; i < size; ++i)
                    {
                        *(uint8_t *)outBuf = pixel24Lo;
                        *(uint16_t *)((char *)outBuf + 1) = pixel16;
                        outBuf = (char *)outBuf + 3;
                    }
                }
                else
                {
                    size = (size >> 1) + 1;
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, outBuf, 3 * size);
                    outBuf = (char *)outBuf + 3 * size;
                }
                pixelCount -= size;
            }
            break;
        case 4:
            out32 = (uint32_t *)outBuf;
            while (pixelCount > 0)
            {
                size = readbm_FileService_6C53C4->GetChar_51D56D(fileHandle);
                if (size < 0)
                    break;
                if ((size & 1) != 0)
                {
                    size = (size >> 1) + 1;
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, &pixel32, 4);
                    for (i = 0; i < size; ++i)
                        *out32++ = pixel32;
                }
                else
                {
                    size = (size >> 1) + 1;
                    readbm_FileService_6C53C4->Read_51D38D(fileHandle, out32, 4 * size);
                    out32 += size;
                }
                pixelCount -= size;
            }
            break;
        default:
            return 0;
    }
    return 0;
}

int __cdecl readbm_OpenAndGetFrame_539294(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                          char *filename)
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
