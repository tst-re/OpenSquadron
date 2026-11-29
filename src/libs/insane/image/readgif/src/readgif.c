/**
 * @file readgif.c
 * @brief CompuServe GIF (.GIF) sub-reader for the READANIM chain, and the GIF
 *        LZW codec object.
 *
 * Registers two services: the @c LECMODULE=insane_readgif lifecycle module and
 * the @c READANIM=insane_gif sub-reader (@ref readgif_ReadanimVtable_636B90).
 * READAUTO enumerates every @c READANIM object, probes @c CanRead, calls
 * @c Open and forwards the frame operations.
 *
 * The LZW codec keeps its state in module globals. The decoder reaches the
 * prefix and suffix tables only through the two pointer globals
 * @ref readgif_LzwPrefixTablePtr_63901C and @ref readgif_LzwSuffixTablePtr_639020.
 * The encoder (never called by the game) uses the same storage directly: the
 * suffix storage is its 5003-entry hash table and the prefix storage its code
 * table.
 *
 * Original sources: Readgif.c (namespace img_readgif_) and the LZW codec object
 * (0x53E470..0x53F03B, no strings, file name unknown).
 */

#include "readgif/readgif.h"

#include "img/img.h"        /* img_CountSequencedFiles_53CEC0, img_NextSequencedName_53CF6F */
#include "insane/bitmap.h"  /* bitmap_CopyRect_5307C0 */

#include <stdint.h>
#include <string.h>         /* strlen, _stricmp, strcpy, memcmp, memset */

/* ------------------------------------------------------------------ */
/*  String literals                                                    */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READGIF_636BD0[] = "LECMODULE=insane_readgif";
static char READANIM_INSANE_GIF_636BEC[]      = "READANIM=insane_gif";
static char READANIM_INSANE_GIF_636C00[]      = "READANIM=insane_gif";
static char LECMODULE_INSANE_READGIF_636C14[] = "LECMODULE=insane_readgif";
static char MEMORY_WORKSPACE_636C30[]         = "MEMORY.workspace";
static char FILE_IO_636C44[]                  = "FILE.io";

static const char READGIF_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_636C4C[] =
    "ReadGif Module: Cannot allocate memory services.";
static const char READGIF_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636C80[] =
    "ReadGif Module: Cannot allocate file services.";

static char COMPUSERVE_GIF_8BIT_636CB0[]             = "Compuserve Gif (8-bit)";
static char READS_COMPUSERVE_8BIT_GIF_FILES_636CC8[] = "Reads Compuserve 8-bit Gif files.";
static char THIS_MODULE_READS_GIF_FILES_636CEC[] =
    "This module reads 8-bit Gif files with either a GIF87a or GIF89a "
    "signature. If multiple numerically-sequenced files are available, they "
    "will be treated as as a single animation.";
static char GIF_EXTENSION_636DA0[] = ".GIF";
static char GIF_EXTENSION_636DA8[] = ".gif";

static char       RB_636DB0[]        = "rb";
static const char GIF87A_636DB4[]    = "GIF87a";
static const char GIF89A_636DBC[]    = "GIF89a";
static const char READGIF_C_636DC4[] = "F:\\btm\\INSANE\\source\\image\\Readgif.c";
static char       RB_636DEC[]        = "rb";
static const char GIF87A_636DF0[]    = "GIF87a";
static const char GIF89A_636DF8[]    = "GIF89a";
static const char READGIF_C_636E00[] = "F:\\btm\\INSANE\\source\\image\\Readgif.c";
static const char IMG_READGIF_OPEN_CANNOT_ALLOC_WORK_BUFFER_636E28[] =
    "img_readgif_Open: Cannot alloc work buffer";
static const char READGIF_C_636E54[] = "F:\\btm\\INSANE\\source\\image\\Readgif.c";
static const char READGIF_FILE_IMAGE_IS_MANGLED_636E7C[] = "ReadGif: File Image is mangled";
static const char READGIF_C_636E9C[] = "F:\\btm\\INSANE\\source\\image\\Readgif.c";
static const char READGIF_C_636EC4[] = "F:\\btm\\INSANE\\source\\image\\Readgif.c";

/* ------------------------------------------------------------------ */
/*  Service vtables and resolved services                              */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readgif_ModuleVtable_636B80 = {
    &readgif_Init_5392F0,
    &readgif_Shutdown_539331,
    &readgif_Startup_539357,
    (void (__cdecl *)(void))&readgif_Cleanup_5393D4,
};

/* The slot types are the generic READANIM shapes (void * handles); the module
   functions keep their concrete types, so every slot is cast. */
struct insane_readanim_vtable readgif_ReadanimVtable_636B90 = {
    (char *(__cdecl *)(int))&readgif_GetInfo_5393FD,
    (int (__cdecl *)(void **, char *))&readgif_Open_539582,
    (void (__cdecl *)(void **))&readgif_Close_539709,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *))&readgif_GetFrameInfo_53976F,
    (int (__cdecl *)(void *, struct insane_bitmap *, struct hal_color_rgba *))&readgif_GetFrame_5397DE,
    (int (__cdecl *)(struct insane_bitmap *, struct hal_color_rgba *, char *))&readgif_OpenAndGetFrame_539D30,
    (int (__cdecl *)(char *, int))&readgif_CanRead_5394BD,
};

/* Entries [0..3] are the original table. Entry [4] stands in for the bytes of
   LECMODULE_INSANE_READGIF_636BD0 that follow the table in the original image:
   the pass advance after the last row reads [4], and the value is never used
   because the row loop ends on that iteration. */
struct gif_interlace_pass readgif_InterlaceStart_636BB0[5] = {
    { 0, 8 }, { 4, 8 }, { 2, 4 }, { 1, 2 },
    { 0, 0 },
};

/* The globals from here on lie past the raw end of .data and are zero at
   load time. */
struct memory_buffers_vtable *readgif_MemoryService_6C53D8 = NULL;
struct stdfile_file_vtable   *readgif_FileService_6C53DC   = NULL;
struct lec_share             *readgif_Share_6C53E0         = NULL;
void                         *readgif_Config_6C53E4        = NULL;

/* Empty string returned by GetInfo for an unknown query. */
static char readgif_EmptyString_6C53E8[4];

/* ------------------------------------------------------------------ */
/*  LZW codec globals                                                  */
/* ------------------------------------------------------------------ */

int16_t readgif_LzwMaxTableSize_638FF8 = 0x1000;

/* Encoder bit packer: bits at or above bit N, indexed by the bit offset in the
   current byte. */
uint8_t readgif_LzwHighBitMask_639000[8] = {
    0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80,
};

/* Low N bits, N = 0..8; entries 9..11 are padding. */
uint8_t readgif_LowBitMask_639010[12] = {
    0x00, 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F,
    0xFF, 0x00, 0x00, 0x00,
};

int16_t  readgif_LzwOldCode_6C5C20;
int16_t  readgif_LzwInitCodeBits_6C5C24;
uint8_t  readgif_LzwCurByte_6C5C28;
int      readgif_LzwFirstFree_6C5C2C;
int16_t  readgif_LzwNextFree_6C5C30;
int16_t  readgif_LzwFirstByteFlag_6C5C34;
uint8_t  readgif_LzwBlockBuf_6C5C38[256];

/* 0x4E2C bytes with two overlaid views. The encoder uses it as int[5003], the
   hash table of (byte << 12) + prefix keys (negative = empty; filled with 0xFF
   by EncodeInit / ClearBlock). The decoder uses the first 4096 bytes as the
   per-code suffix byte table through readgif_LzwSuffixTablePtr_639020. Encoder
   and decoder never run at the same time. */
int32_t  readgif_LzwSuffix_6C5D38[5003];

struct stdfile_file_vtable *readgif_LzwFileVtable_6CAB64;
int16_t  readgif_LzwHashShift_6CAB68;
uint16_t readgif_LzwCurPrefix_6CAB6C;
int16_t  readgif_LzwBlockPos_6CAB70;
int      readgif_LzwClearCode_6CAB74;
uint8_t  readgif_LzwStack_6CAB78[5004];
int      readgif_LzwHashKey_6CBF04;
int      readgif_LzwEndCode_6CBF08;
uint8_t *readgif_LzwStackPtr_6CBF0C;
int16_t  readgif_LzwCodeBits_6CBF10;
int16_t  readgif_LzwFirstByte_6CBF14;
int      readgif_LzwResetFlag_6CBF18;
int16_t  readgif_LzwBitPos_6CBF1C;

/* Decoder: prefix code of each table entry (through
   readgif_LzwPrefixTablePtr_63901C). Encoder: code stored in each hash slot. */
int16_t  readgif_LzwPrefix_6CBF20[5004];

int16_t  readgif_LzwBlockLen_6CE638;
int16_t  readgif_LzwMaxCode_6CE63C;
int      readgif_LzwWriteErrors_6CE640;

int16_t *readgif_LzwPrefixTablePtr_63901C = readgif_LzwPrefix_6CBF20;
uint8_t *readgif_LzwSuffixTablePtr_639020 = (uint8_t *)readgif_LzwSuffix_6C5D38;

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readgif_Init_5392F0(struct lec_share *share, void *param)
{
    readgif_Share_6C53E0 = share;
    readgif_Config_6C53E4 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READGIF_636BD0, &readgif_ModuleVtable_636B80);
    readgif_Share_6C53E0->RegisterService_50BB16(READANIM_INSANE_GIF_636BEC, &readgif_ReadanimVtable_636B90);
    return 0;
}

int __cdecl readgif_Shutdown_539331(void)
{
    readgif_Share_6C53E0->UnregisterService_50BBDE(READANIM_INSANE_GIF_636C00);
    return readgif_Share_6C53E0->UnregisterService_50BBDE(LECMODULE_INSANE_READGIF_636C14);
}

int __cdecl readgif_Startup_539357(void)
{
    readgif_MemoryService_6C53D8 = (struct memory_buffers_vtable *)readgif_Share_6C53E0->GetService_50BC78(
        MEMORY_WORKSPACE_636C30, readgif_Config_6C53E4);
    readgif_FileService_6C53DC = (struct stdfile_file_vtable *)readgif_Share_6C53E0->GetService_50BC78(
        FILE_IO_636C44, readgif_Config_6C53E4);
    if (readgif_MemoryService_6C53D8)
    {
        if (readgif_FileService_6C53DC)
        {
            return 0;
        }
        else
        {
            readgif_Share_6C53E0->Printf_50C66C(READGIF_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_636C80);
            return -1;
        }
    }
    else
    {
        readgif_Share_6C53E0->Printf_50C66C(READGIF_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_636C4C);
        return -1;
    }
}

int __cdecl readgif_Cleanup_5393D4(void)
{
    readgif_Share_6C53E0->ReleaseService_50BDBD(readgif_MemoryService_6C53D8);
    return readgif_Share_6C53E0->ReleaseService_50BDBD(readgif_FileService_6C53DC);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                        */
/* ------------------------------------------------------------------ */

char *__cdecl readgif_GetInfo_5393FD(enum readanim_info_query query)
{
    char *result;

    switch (query)
    {
        case READANIM_INFO_NAME:
            result = COMPUSERVE_GIF_8BIT_636CB0;
            break;
        case READANIM_INFO_SHORT_DESC:
            result = READS_COMPUSERVE_8BIT_GIF_FILES_636CC8;
            break;
        case READANIM_INFO_LONG_DESC:
            result = THIS_MODULE_READS_GIF_FILES_636CEC;
            break;
        case READANIM_INFO_EXTENSION_BASE:
            result = GIF_EXTENSION_636DA0;
            break;
        default:
            result = readgif_EmptyString_6C53E8;
            break;
    }
    return result;
}

int __cdecl readgif_CanRead_5394BD(char *filename, int pass)
{
    void *fileHandle;
    char  magic[8];
    int   nameLength;

    nameLength = (int)strlen(filename);
    if (nameLength > 4 && !_stricmp(&filename[nameLength - 4], GIF_EXTENSION_636DA8))
        return 1;
    if (!pass)
        return 0;
    fileHandle = readgif_FileService_6C53DC->Open_51D360(filename, RB_636DB0);
    if (!fileHandle)
        return 0;
    /* The read count is not checked: a file shorter than 6 bytes compares
       uninitialised stack bytes. */
    readgif_FileService_6C53DC->Read_51D38D(fileHandle, magic, 6);
    readgif_FileService_6C53DC->Close_51D378(fileHandle);
    if (memcmp(magic, GIF87A_636DB4, 6u))
    {
        if (memcmp(magic, GIF89A_636DBC, 6u))
            return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Stream operations                                                  */
/* ------------------------------------------------------------------ */

int __cdecl readgif_Open_539582(struct readgif_handle **outHandle, char *filename)
{
    char magic[8];
    int  status;
    struct readgif_handle *handle;

    status = 0;
    handle = (struct readgif_handle *)readgif_MemoryService_6C53D8->Alloc_55032D(432, READGIF_C_636DC4, 253);
    /* handle ? 0 : -1 (neg/sbb/neg/dec): an allocation failure returns -1. */
    status = (handle != 0) - 1;
    if (handle != 0)
    {
        handle->fileHandle = readgif_FileService_6C53DC->Open_51D360(filename, RB_636DEC);
        if (handle->fileHandle)
        {
            /* The 6-byte magic read count is not checked. */
            readgif_FileService_6C53DC->Read_51D38D(handle->fileHandle, magic, 6);
            if (memcmp(magic, GIF87A_636DF0, 6u) && memcmp(magic, GIF89A_636DF8, 6u))
            {
                status = -102;
            }
            else if (readgif_FileService_6C53DC->Read_51D38D(handle->fileHandle, handle, 7) == 7)
            {
                handle->dataStartPos = readgif_FileService_6C53DC->Tell_51D3C5(handle->fileHandle);
                handle->frameIndex = 0;
                handle->totalFrames = img_CountSequencedFiles_53CEC0(readgif_FileService_6C53DC, filename);
                /* strcpy into the 200-byte name field, no length check. */
                strcpy(handle->filename, filename);
                *outHandle = handle;
                return 0;
            }
            /* A short logical screen descriptor read lands here with status
               still 0: the file is closed and the handle freed, but 0 is
               returned and *outHandle is not written. */
            readgif_FileService_6C53DC->Close_51D378(handle->fileHandle);
        }
        else
        {
            status = -103;
        }
        if (handle)
            readgif_MemoryService_6C53D8->Free_550477(handle, READGIF_C_636E00, 287);
        handle = 0;
    }
    else
    {
        readgif_Share_6C53E0->Printf_50C66C(IMG_READGIF_OPEN_CANNOT_ALLOC_WORK_BUFFER_636E28);
    }
    return status;
}

void __cdecl readgif_Close_539709(struct readgif_handle **handlePtr)
{
    if (handlePtr && *handlePtr)
    {
        if ((*handlePtr)->fileHandle)
            readgif_FileService_6C53DC->Close_51D378((*handlePtr)->fileHandle);
        if (*handlePtr)
            readgif_MemoryService_6C53D8->Free_550477(*handlePtr, READGIF_C_636E54, 310);
        *handlePtr = 0;
    }
}

int __cdecl readgif_GetFrameInfo_53976F(struct readgif_handle *handle, int *outWidth, int *outHeight,
                                        int *outDuration, int *outFormat, int *outFrameCount)
{
    if (!handle)
        return -105;
    if (outWidth)
        *outWidth = handle->screenWidth;
    if (outHeight)
        *outHeight = handle->screenHeight;
    if (outFrameCount)
        *outFrameCount = handle->totalFrames;
    if (outDuration)
        *outDuration = 100000;
    if (outFormat)
        *outFormat = 0;
    return 0;
}

int __cdecl readgif_GetFrame_5397DE(struct readgif_handle *handle, struct insane_bitmap *bitmap,
                                    struct hal_color_rgba *palette)
{
    int      frameIndex;
    uint8_t  lenByte;
    int      height;
    int      width;
    int      lctCount;
    int      gctCount;
    int      j;
    int      lctEntriesRead;
    int      lctSize;
    int      i;
    int      gctEntriesRead;
    int      gctSize;
    uint8_t *imageBuffer;
    uint8_t *rowPtr;
    int      row;
    int      step;
    int      x;
    uint8_t  subBlockLen;
    uint8_t  separator;
    uint8_t  minCodeSize;
    int      rowsDone;
    int      pass;

    frameIndex = handle->frameIndex;
    handle->frameIndex = frameIndex + 1;
    if (frameIndex)
    {
        /* Later frames come from the next sequenced file name; strcpy into the
           200-byte name field, no length check. */
        img_NextSequencedName_53CF6F(handle->nextFilename, handle->filename, handle->frameIndex - 1);
        strcpy(handle->filename, handle->nextFilename);
        return readgif_OpenAndGetFrame_539D30(bitmap, palette, handle->nextFilename);
    }
    else if (handle->dataStartPos == readgif_FileService_6C53DC->Tell_51D3C5(handle->fileHandle))
    {
        if ((handle->packed & 0x80) != 0)
        {
            /* The size mask is &0x0F, not &7: with the sort bit (0x08) set the
               table size becomes 2^(n+9), only 256 entries are read and the
               seek skips far past the table. */
            gctSize = 1 << ((handle->packed & 0xF) + 1);
            gctEntriesRead = 0;
            if (palette)
            {
                if (gctSize <= 256)
                    gctCount = 1 << ((handle->packed & 0xF) + 1);
                else
                    gctCount = 256;
                gctEntriesRead = gctCount;
                for (i = 0; i < gctCount; ++i)
                {
                    /* r, g, b are read as 3 bytes, then the entry is rewritten
                       as one dword with a = 0xFF. */
                    readgif_FileService_6C53DC->Read_51D38D(handle->fileHandle, (uint32_t *)palette + i, 3);
                    ((uint32_t *)palette)[i] = (((uint32_t *)palette)[i] & 0xFFFFFF) | 0xFF000000;
                }
            }
            readgif_FileService_6C53DC->Seek_51D3DA(handle->fileHandle, 3 * (gctSize - gctEntriesRead), 1);
        }
        do
        {
            separator = (uint8_t)readgif_FileService_6C53DC->GetChar_51D56D(handle->fileHandle);
            switch (separator)
            {
                case '!':
                    readgif_FileService_6C53DC->GetChar_51D56D(handle->fileHandle);
                    do
                    {
                        lenByte = (uint8_t)readgif_FileService_6C53DC->GetChar_51D56D(handle->fileHandle);
                        subBlockLen = lenByte;
                        if (lenByte)
                            readgif_FileService_6C53DC->Seek_51D3DA(handle->fileHandle, lenByte, 1);
                    } while (subBlockLen);
                    break;
                case ',':
                    break;
                case ';':
                    /* Trailer before any image: returns 0 with bitmap and
                       palette untouched. */
                    return 0;
                default:
                    readgif_Share_6C53E0->Printf_50C66C(READGIF_FILE_IMAGE_IS_MANGLED_636E7C);
                    return -106;
            }
        } while (separator != ',');
        if (readgif_FileService_6C53DC->Read_51D38D(handle->fileHandle, &handle->imageDesc, 9) == 9)
        {
            if ((handle->imageDesc.packed & 0x80) != 0)
            {
                /* Same &0x0F size mask as the global colour table. */
                lctSize = 1 << ((handle->imageDesc.packed & 0xF) + 1);
                lctEntriesRead = 0;
                if (palette)
                {
                    if (lctSize <= 256)
                        lctCount = 1 << ((handle->imageDesc.packed & 0xF) + 1);
                    else
                        lctCount = 256;
                    lctEntriesRead = lctCount;
                    for (j = 0; j < lctCount; ++j)
                    {
                        readgif_FileService_6C53DC->Read_51D38D(handle->fileHandle, (uint32_t *)palette + j, 3);
                        ((uint32_t *)palette)[j] = (((uint32_t *)palette)[j] & 0xFFFFFF) | 0xFF000000;
                    }
                }
                /* Skips 3*N - entriesRead (the GCT path skips 3*(N - entriesRead)):
                   with a palette the stream ends up 2*entriesRead bytes short. */
                readgif_FileService_6C53DC->Seek_51D3DA(handle->fileHandle, 3 * lctSize - lctEntriesRead, 1);
            }
            imageBuffer = (uint8_t *)readgif_MemoryService_6C53D8->Alloc_55032D(
                handle->imageDesc.height * handle->imageDesc.width, READGIF_C_636E9C, 444);
            /* An allocation failure returns 0 without decoding. */
            if (imageBuffer != 0)
            {
                minCodeSize = (uint8_t)readgif_FileService_6C53DC->GetChar_51D56D(handle->fileHandle);
                /* LzwInit implies no clear code: a stream without a leading
                   clear code links its first entry to a stale old code. */
                readgif_LzwInit_53EA08(readgif_FileService_6C53DC, minCodeSize);
                pass = 0;
                if ((handle->imageDesc.packed & 0x40) != 0)
                    step = 8;
                else
                    step = 1;
                row = 0;
                for (rowsDone = 0; rowsDone < handle->imageDesc.height; ++rowsDone)
                {
                    rowPtr = &imageBuffer[handle->imageDesc.width * row];
                    /* A GetPixel result of -1 (end code / end of data) is stored
                       as 0xFF. */
                    for (x = 0; x < handle->imageDesc.width; ++x)
                        *rowPtr++ = (uint8_t)readgif_LzwGetPixel_53EAFF(handle->fileHandle);
                    row += step;
                    /* One pass advance per overrun, no re-check: interlaced
                       heights 2..4 write rows past the buffer (pass 1 starts at
                       row 4). After the last row the advance reads entry [4]
                       (value unused). */
                    if (row >= handle->imageDesc.height)
                    {
                        row = readgif_InterlaceStart_636BB0[++pass].start;
                        step = readgif_InterlaceStart_636BB0[pass].step;
                    }
                }
                /* Only one byte after the pixel data is consumed (the block
                   terminator); further sub-blocks are not skipped. */
                readgif_FileService_6C53DC->GetChar_51D56D(handle->fileHandle);
                if (bitmap)
                {
                    /* Unsigned compares (jnb at 0x539C8B / 0x539CAF). */
                    if ((unsigned int)handle->imageDesc.height >= (unsigned int)bitmap->height)
                        height = bitmap->height;
                    else
                        height = handle->imageDesc.height;
                    if ((unsigned int)handle->imageDesc.width >= (unsigned int)bitmap->width)
                        width = bitmap->width;
                    else
                        width = handle->imageDesc.width;
                    /* CopyRect writes its first argument (bitmap->pixels). The
                       size is clamped to the bitmap size only, while left/top
                       are applied as the destination offset, so a nonzero
                       left/top writes past the right/bottom edge. */
                    bitmap_CopyRect_5307C0(bitmap->pixels, imageBuffer,
                                           handle->imageDesc.left, handle->imageDesc.top,
                                           0, 0,
                                           (unsigned int)width, height,
                                           bitmap->width, handle->imageDesc.width);
                }
                if (imageBuffer)
                    readgif_MemoryService_6C53D8->Free_550477(imageBuffer, READGIF_C_636EC4, 484);
                imageBuffer = 0;
            }
            return 0;
        }
        else
        {
            return -107;
        }
    }
    else
    {
        return -107;
    }
}

int __cdecl readgif_OpenAndGetFrame_539D30(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename)
{
    int status;
    struct readgif_handle *outHandle;

    status = readgif_Open_539582(&outHandle, filename);
    if (!status)
    {
        /* A short descriptor read in Open also returns 0 without a handle;
           outHandle is then uninitialised here, as in the original. */
        status = readgif_GetFrame_5397DE(outHandle, bitmap, palette);
        readgif_Close_539709(&outHandle);
    }
    return status;
}

/* ------------------------------------------------------------------ */
/*  LZW codec object                                                   */
/* ------------------------------------------------------------------ */

int16_t __cdecl readgif_LzwEncodeInit_53E470(struct stdfile_file_vtable *fileVtable, void *fileHandle,
                                             int minCodeSize)
{
    uint8_t minCodeByte;

    readgif_LzwFileVtable_6CAB64 = fileVtable;
    readgif_LzwWriteErrors_6CE640 = 0;
    readgif_LzwBitPos_6CBF1C = 0;
    readgif_LzwResetFlag_6CBF18 = 0;
    readgif_LzwInitCodeBits_6C5C24 = (int16_t)(minCodeSize + 1);
    readgif_LzwClearCode_6CAB74 = 1 << minCodeSize;
    readgif_LzwEndCode_6CBF08 = readgif_LzwClearCode_6CAB74 + 1;
    readgif_LzwFirstFree_6C5C2C = readgif_LzwEndCode_6CBF08 + 1;
    readgif_LzwCodeBits_6CBF10 = readgif_LzwInitCodeBits_6C5C24;
    readgif_LzwMaxCode_6CE63C = (int16_t)((1 << readgif_LzwCodeBits_6CBF10) - 1);
    readgif_LzwNextFree_6C5C30 = (int16_t)readgif_LzwFirstFree_6C5C2C;
    memset(readgif_LzwSuffix_6C5D38, 0xFF, 0x4E2Cu);
    readgif_LzwCodeBits_6CBF10 = readgif_LzwInitCodeBits_6C5C24;
    readgif_LzwFirstByteFlag_6C5C34 = 1;
    minCodeByte = (uint8_t)minCodeSize;
    if (readgif_LzwFileVtable_6CAB64->Write_51D3A9(fileHandle, &minCodeByte, 1u) != 1)
        return 1;
    readgif_LzwPutCode_53E577((int16_t)readgif_LzwClearCode_6CAB74, fileHandle);
    return (int16_t)readgif_LzwWriteErrors_6CE640;
}

void __cdecl readgif_LzwPutCode_53E577(int16_t code, void *fileHandle)
{
    int16_t bitOffset;
    int16_t bytePos;
    int16_t bitsLeft;

    bitOffset = readgif_LzwBitPos_6CBF1C;
    bitsLeft = readgif_LzwCodeBits_6CBF10;
    bytePos = (int16_t)((bitOffset >> 3) + 1);
    bitOffset = (int16_t)(bitOffset & 7);
    readgif_LzwBitPos_6CBF1C = (int16_t)(readgif_LzwBitPos_6CBF1C + readgif_LzwCodeBits_6CBF10);
    readgif_LzwBlockBuf_6C5C38[bytePos] =
        (uint8_t)((readgif_LzwBlockBuf_6C5C38[bytePos] & readgif_LowBitMask_639010[bitOffset])
                  | (((int)code << bitOffset) & readgif_LzwHighBitMask_639000[bitOffset]));
    bytePos = (int16_t)(bytePos + 1);
    bitsLeft = (int16_t)(bitsLeft - (8 - bitOffset));
    code = (int16_t)(code >> (8 - bitOffset));
    if (bitsLeft >= 8)
    {
        readgif_LzwBlockBuf_6C5C38[bytePos] = (uint8_t)code;
        bytePos = (int16_t)(bytePos + 1);
        code = (int16_t)(code >> 8);
        bitsLeft = (int16_t)(bitsLeft - 8);
    }
    if (bytePos == 256)
    {
        /* Byte 256 reached: flush 255 data bytes. */
        readgif_LzwFlushPacket_53EFF9(255, fileHandle);
        readgif_LzwBitPos_6CBF1C = (int16_t)(readgif_LzwBitPos_6CBF1C - 2040);
        bytePos = 1;
    }
    if (bitsLeft > 0)
    {
        if (bytePos == 255)
        {
            /* Bits remain at byte 255: flush 254 data bytes, the rest goes to
               buf[1]. */
            readgif_LzwFlushPacket_53EFF9(254, fileHandle);
            bytePos = 1;
            readgif_LzwBitPos_6CBF1C = (int16_t)(readgif_LzwBitPos_6CBF1C - 2032);
        }
        readgif_LzwBlockBuf_6C5C38[bytePos] = (uint8_t)code;
    }
    if (readgif_LzwBitPos_6CBF1C == 2032)
    {
        /* Bit position 2032 (254 bytes): flush 254 data bytes. */
        readgif_LzwFlushPacket_53EFF9(254, fileHandle);
        readgif_LzwBitPos_6CBF1C = 0;
    }
    if (readgif_LzwNextFree_6C5C30 > readgif_LzwMaxCode_6CE63C || readgif_LzwResetFlag_6CBF18 > 0)
    {
        if (readgif_LzwResetFlag_6CBF18)
        {
            readgif_LzwCodeBits_6CBF10 = readgif_LzwInitCodeBits_6C5C24;
            readgif_LzwMaxCode_6CE63C = (int16_t)((1 << readgif_LzwCodeBits_6CBF10) - 1);
            readgif_LzwResetFlag_6CBF18 = 0;
        }
        else if (++readgif_LzwCodeBits_6CBF10 == 12)
        {
            readgif_LzwMaxCode_6CE63C = readgif_LzwMaxTableSize_638FF8;
        }
        else
        {
            readgif_LzwMaxCode_6CE63C = (int16_t)((1 << readgif_LzwCodeBits_6CBF10) - 1);
        }
    }
}

int16_t __cdecl readgif_LzwEncodeByte_53E7BA(void *fileHandle, uint8_t value)
{
    int16_t hashIndex;
    int16_t probeStep;

    readgif_LzwWriteErrors_6CE640 = 0;
    if (readgif_LzwFirstByteFlag_6C5C34)
    {
        readgif_LzwCurPrefix_6CAB6C = value;
        readgif_LzwHashShift_6CAB68 = 0;
        for (readgif_LzwHashKey_6CBF04 = 5003; readgif_LzwHashKey_6CBF04 < 0x10000; readgif_LzwHashKey_6CBF04 *= 2)
            readgif_LzwHashShift_6CAB68 = (int16_t)(readgif_LzwHashShift_6CAB68 + 1);
        readgif_LzwHashShift_6CAB68 = (int16_t)(8 - readgif_LzwHashShift_6CAB68);
        readgif_LzwFirstByteFlag_6C5C34 = 0;
        return (int16_t)readgif_LzwWriteErrors_6CE640;
    }

    readgif_LzwHashKey_6CBF04 = (value << 12) + readgif_LzwCurPrefix_6CAB6C;
    hashIndex = (int16_t)((value << readgif_LzwHashShift_6CAB68) ^ readgif_LzwCurPrefix_6CAB6C);
    if (readgif_LzwSuffix_6C5D38[hashIndex] == readgif_LzwHashKey_6CBF04)
    {
        readgif_LzwCurPrefix_6CAB6C = (uint16_t)readgif_LzwPrefix_6CBF20[hashIndex];
        return (int16_t)readgif_LzwWriteErrors_6CE640;
    }
    /* First probe: a negative key is an empty slot. */
    if (readgif_LzwSuffix_6C5D38[hashIndex] >= 0)
    {
        probeStep = (int16_t)(5003 - hashIndex);
        if (!hashIndex)
            probeStep = 1;
        for (;;)
        {
            hashIndex = (int16_t)(hashIndex - probeStep);
            if (hashIndex < 0)
                hashIndex = (int16_t)(hashIndex + 5003);
            if (readgif_LzwSuffix_6C5D38[hashIndex] == readgif_LzwHashKey_6CBF04)
            {
                readgif_LzwCurPrefix_6CAB6C = (uint16_t)readgif_LzwPrefix_6CBF20[hashIndex];
                return (int16_t)readgif_LzwWriteErrors_6CE640;
            }
            /* Later probes: a key <= 0 is an empty slot (a key of 0 also ends
               the probe chain). */
            if (readgif_LzwSuffix_6C5D38[hashIndex] <= 0)
                break;
        }
    }
    readgif_LzwPutCode_53E577((int16_t)readgif_LzwCurPrefix_6CAB6C, fileHandle);
    readgif_LzwCurPrefix_6CAB6C = value;
    /* Table full (4096 codes): clear instead of inserting. */
    if (readgif_LzwNextFree_6C5C30 >= readgif_LzwMaxTableSize_638FF8)
    {
        readgif_LzwClearBlock_53E9C2(fileHandle);
    }
    else
    {
        readgif_LzwPrefix_6CBF20[hashIndex] = readgif_LzwNextFree_6C5C30;
        readgif_LzwNextFree_6C5C30 = (int16_t)(readgif_LzwNextFree_6C5C30 + 1);
        readgif_LzwSuffix_6C5D38[hashIndex] = readgif_LzwHashKey_6CBF04;
    }
    return (int16_t)readgif_LzwWriteErrors_6CE640;
}

void __cdecl readgif_LzwClearBlock_53E9C2(void *fileHandle)
{
    memset(readgif_LzwSuffix_6C5D38, 0xFF, 0x4E2Cu);
    readgif_LzwNextFree_6C5C30 = (int16_t)readgif_LzwFirstFree_6C5C2C;
    readgif_LzwResetFlag_6CBF18 = 1;
    readgif_LzwPutCode_53E577((int16_t)readgif_LzwClearCode_6CAB74, fileHandle);
}

int __cdecl readgif_LzwInit_53EA08(struct stdfile_file_vtable *fileVtable, int minCodeSize)
{
    int16_t entry;

    readgif_LzwFileVtable_6CAB64 = fileVtable;
    readgif_LzwInitCodeBits_6C5C24 = (int16_t)(minCodeSize + 1);
    readgif_LzwClearCode_6CAB74 = 1 << minCodeSize;
    readgif_LzwEndCode_6CBF08 = readgif_LzwClearCode_6CAB74 + 1;
    readgif_LzwFirstFree_6C5C2C = readgif_LzwEndCode_6CBF08 + 1;
    readgif_LzwCodeBits_6CBF10 = readgif_LzwInitCodeBits_6C5C24;
    readgif_LzwResetFlag_6CBF18 = 0;
    readgif_LzwCodeBits_6CBF10 = readgif_LzwInitCodeBits_6C5C24;
    readgif_LzwMaxCode_6CE63C = (int16_t)((1 << readgif_LzwCodeBits_6CBF10) - 1);
    /* Clears 0x400 bytes = only the first 512 prefix entries. The old code
       (readgif_LzwOldCode_6C5C20) is not reset. */
    memset(readgif_LzwPrefixTablePtr_63901C, 0, 0x400u);
    for (entry = 255; entry >= 0; --entry)
        readgif_LzwSuffixTablePtr_639020[entry] = (uint8_t)entry;
    readgif_LzwNextFree_6C5C30 = (int16_t)readgif_LzwFirstFree_6C5C2C;
    readgif_LzwStackPtr_6CBF0C = readgif_LzwStack_6CAB78;
    /* BlockPos = BlockLen forces a new sub-block read on the first GetByte. */
    readgif_LzwBlockPos_6CAB70 = readgif_LzwBlockLen_6CE638;
    readgif_LzwBitPos_6CBF1C = 0;
    return 0;
}

int __cdecl readgif_LzwGetPixel_53EAFF(void *fileHandle)
{
    int16_t code;
    int16_t nextFree;
    int16_t inCode;

    if (readgif_LzwStackPtr_6CBF0C == readgif_LzwStack_6CAB78)
    {
        code = readgif_LzwGetCode_53ECD3(fileHandle);
        /* In the original GetCode never returns a negative value, so this exit
           is dead there; in the port it is taken at the end of the data. */
        if (code <= -1)
            return -1;
        if (code == readgif_LzwClearCode_6CAB74)
        {
            /* Clears only the first 512 prefix entries. NextFree = FirstFree - 1:
               the entry added for the next code lands in the end-code slot. */
            memset(readgif_LzwPrefixTablePtr_63901C, 0, 0x400u);
            readgif_LzwResetFlag_6CBF18 = 1;
            readgif_LzwNextFree_6C5C30 = (int16_t)(readgif_LzwFirstFree_6C5C2C - 1);
            code = readgif_LzwGetCode_53ECD3(fileHandle);
            if (code == -1)
                return -1;
        }
        if (code == readgif_LzwEndCode_6CBF08)
            return -1;
        inCode = code;
        if (code >= readgif_LzwNextFree_6C5C30)
        {
            /* KwKwK: the code is not yet in the table. */
            *readgif_LzwStackPtr_6CBF0C++ = (uint8_t)readgif_LzwFirstByte_6CBF14;
            code = readgif_LzwOldCode_6C5C20;
        }
        /* No stack overflow check. */
        while (code >= readgif_LzwEndCode_6CBF08)
        {
            *readgif_LzwStackPtr_6CBF0C++ = readgif_LzwSuffixTablePtr_639020[code];
            code = readgif_LzwPrefixTablePtr_63901C[code];
        }
        readgif_LzwFirstByte_6CBF14 = readgif_LzwSuffixTablePtr_639020[code];
        *readgif_LzwStackPtr_6CBF0C++ = (uint8_t)readgif_LzwFirstByte_6CBF14;
        nextFree = readgif_LzwNextFree_6C5C30;
        if (nextFree < readgif_LzwMaxTableSize_638FF8)
        {
            readgif_LzwPrefixTablePtr_63901C[nextFree] = readgif_LzwOldCode_6C5C20;
            readgif_LzwSuffixTablePtr_639020[nextFree] = (uint8_t)readgif_LzwFirstByte_6CBF14;
            readgif_LzwNextFree_6C5C30 = (int16_t)(nextFree + 1);
        }
        readgif_LzwOldCode_6C5C20 = inCode;
    }
    return *--readgif_LzwStackPtr_6CBF0C;
}

int16_t __cdecl readgif_LzwGetCode_53ECD3(void *fileHandle)
{
    int16_t shift;
    int16_t byteRead;
    int16_t code;
    int16_t nextByte;
    int16_t lastByte;
    int16_t bitsLeft;

    if (readgif_LzwNextFree_6C5C30 > readgif_LzwMaxCode_6CE63C)
    {
        if (++readgif_LzwCodeBits_6CBF10 == 12)
            readgif_LzwMaxCode_6CE63C = readgif_LzwMaxTableSize_638FF8;
        else
            readgif_LzwMaxCode_6CE63C = (int16_t)((1 << readgif_LzwCodeBits_6CBF10) - 1);
    }
    if (readgif_LzwResetFlag_6CBF18 > 0)
    {
        readgif_LzwCodeBits_6CBF10 = readgif_LzwInitCodeBits_6C5C24;
        readgif_LzwMaxCode_6CE63C = (int16_t)((1 << readgif_LzwCodeBits_6CBF10) - 1);
        readgif_LzwResetFlag_6CBF18 = 0;
    }
    if (!readgif_LzwBitPos_6CBF1C)
    {
        byteRead = readgif_LzwGetByte_53EEFF(fileHandle);
        /* Port deviation (decision 4): the original test is
           `movsx edx, word; cmp edx, 0FFFFh` (0x53ED83), which never matches the
           sign-extended -1, so a short read is used as the byte 0xFF and the
           decoder keeps reading past the 256-byte block buffer. The port takes
           the -1 exit. */
        if (byteRead == -1)
            return -1;
        readgif_LzwCurByte_6C5C28 = (uint8_t)byteRead;
    }
    shift = (int16_t)(readgif_LzwBitPos_6CBF1C & 7);
    code = (int16_t)((unsigned int)readgif_LzwCurByte_6C5C28 >> shift);
    bitsLeft = (int16_t)(readgif_LzwCodeBits_6CBF10 - (8 - shift));
    shift = (int16_t)(8 - shift);
    if (bitsLeft >= 8)
    {
        nextByte = readgif_LzwGetByte_53EEFF(fileHandle);
        /* Port deviation (decision 4): dead test in the original
           (`movsx ecx, word; cmp ecx, 0FFFFh` at 0x53EE16). */
        if (nextByte == -1)
            return -1;
        readgif_LzwCurByte_6C5C28 = (uint8_t)nextByte;
        code = (int16_t)(code | ((unsigned int)readgif_LzwCurByte_6C5C28 << shift));
        shift = (int16_t)(shift + 8);
        bitsLeft = (int16_t)(bitsLeft - 8);
    }
    if (bitsLeft > 0)
    {
        lastByte = readgif_LzwGetByte_53EEFF(fileHandle);
        /* Port deviation (decision 4): dead test in the original
           (`movsx eax, word; cmp eax, 0FFFFh` at 0x53EE7E). */
        if (lastByte == -1)
            return -1;
        readgif_LzwCurByte_6C5C28 = (uint8_t)lastByte;
        code = (int16_t)(code | ((lastByte & readgif_LowBitMask_639010[bitsLeft]) << shift));
    }
    readgif_LzwBitPos_6CBF1C = (int16_t)(readgif_LzwBitPos_6CBF1C + readgif_LzwCodeBits_6CBF10);
    readgif_LzwBitPos_6CBF1C = (int16_t)(readgif_LzwBitPos_6CBF1C & 7);
    return (int16_t)(code & ((1 << readgif_LzwCodeBits_6CBF10) - 1));
}

int16_t __cdecl readgif_LzwGetByte_53EEFF(void *fileHandle)
{
    if (readgif_LzwBlockPos_6CAB70 == readgif_LzwBlockLen_6CE638)
    {
        /* The 1-byte count is read into the low byte of the 16-bit BlockLen,
           zeroed first. */
        readgif_LzwBlockLen_6CE638 = 0;
        if (readgif_LzwFileVtable_6CAB64->Read_51D38D(fileHandle, &readgif_LzwBlockLen_6CE638, 1) != 1)
        {
            /* Port deviation (decision 4): the original leaves BlockPos as it
               is, so the following calls return stale bytes and run past the
               end of the 256-byte buffer. The port resets BlockPos so the next
               call reads a count again. */
            readgif_LzwBlockPos_6CAB70 = 0;
            return -1;
        }
        if (readgif_LzwFileVtable_6CAB64->Read_51D38D(fileHandle, readgif_LzwBlockBuf_6C5C38,
                                                      readgif_LzwBlockLen_6CE638) != readgif_LzwBlockLen_6CE638)
        {
            /* Port deviation (decision 4): as above. */
            readgif_LzwBlockLen_6CE638 = 0;
            readgif_LzwBlockPos_6CAB70 = 0;
            return -1;
        }
        readgif_LzwBlockPos_6CAB70 = 0;
        /* Port deviation (decision 4): after a zero-length sub-block (the block
           terminator) the original returns the stale buf[0], and BlockPos
           (1, 2, ...) never equals BlockLen (0) again, so later calls run past
           the end of the 256-byte buffer. The port returns -1 and leaves
           BlockPos == BlockLen. */
        if (readgif_LzwBlockLen_6CE638 == 0)
            return -1;
    }
    return readgif_LzwBlockBuf_6C5C38[readgif_LzwBlockPos_6CAB70++];
}

int16_t __cdecl readgif_LzwEncodeFinish_53EF97(void *fileHandle)
{
    readgif_LzwWriteErrors_6CE640 = 0;
    readgif_LzwPutCode_53E577((int16_t)readgif_LzwCurPrefix_6CAB6C, fileHandle);
    readgif_LzwPutCode_53E577((int16_t)readgif_LzwEndCode_6CBF08, fileHandle);
    /* Flush unless BitPos == 1. BitPos == 0 writes a lone 0x00 (a zero-length
       packet = block terminator); otherwise no terminator is written, and with
       BitPos == 1 the last partial byte is lost. */
    if (readgif_LzwBitPos_6CBF1C != 1)
        readgif_LzwFlushPacket_53EFF9((int16_t)((readgif_LzwBitPos_6CBF1C + 7) >> 3), fileHandle);
    return (int16_t)readgif_LzwWriteErrors_6CE640;
}

void __cdecl readgif_LzwFlushPacket_53EFF9(int16_t count, void *fileHandle)
{
    readgif_LzwBlockBuf_6C5C38[0] = (uint8_t)count;
    if (readgif_LzwFileVtable_6CAB64->Write_51D3A9(fileHandle, readgif_LzwBlockBuf_6C5C38, (unsigned int)(count + 1))
        != count + 1)
        ++readgif_LzwWriteErrors_6CE640;
}
