/**
 * @file readilbm.c
 * @brief READILBM -- the Electronic Arts IFF ILBM / PBM (.LBM) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readilbm lifecycle module plus the
 * @c READANIM=insane_ilbm service-type entry (@ref readilbm_ReadanimVtable_637538).
 * That second registration is the chain hook: READAUTO's
 * @c GetObjectsOfTypeCount("READANIM") enumerates every @c READANIM object and
 * resolves each one's vtable through @c GetService("READANIM.chainto", ...),
 * so once READILBM has published @c READANIM=insane_ilbm, READAUTO can probe its
 * @c CanRead, call its @c Open and forward frame ops to it.
 *
 * READILBM decodes 8-bit Electronic Arts (Deluxe Paint) IFF images. The IFF
 * container is big-endian: ReadChunkHeader reads each 8-byte chunk header
 * (4CC tag + 32-bit size) MSB-first by shifting four consecutive GetChar reads,
 * Open reads the FORM type 4CC the same way, and ParseBMHD byte-swaps the
 * 16-bit BMHD fields after a flat 20-byte read.
 *
 * Both the planar ILBM BODY (DecodeILBM -> PlanarToChunky) and the chunky PBM
 * BODY (DecodePBM) support ByteRun1 (PackBits) RLE via UnpackLine, plus an
 * uncompressed encoding.
 *
 * Original source file: Readilbm.c (F:\btm\INSANE\source\image\Readilbm.c)
 */

#include "readilbm/readilbm.h"

#include "img/img.h"        /* img_CountSequencedFiles_53CEC0, img_NextSequencedName_53CF6F */

#include <stdint.h>
#include <stdlib.h>         /* _byteswap_ushort */
#include <string.h>         /* memcpy (memcpy_lib_5506D0), strcpy, strlen, _stricmp, memcmp */

/* ------------------------------------------------------------------ */
/*  CRT helper substitutes (statically linked CRT in the original).     */
/* ------------------------------------------------------------------ */

#define memcpy_lib_5506D0(d, s, n)  ((void)memcpy((d), (s), (size_t)(n)))

/* ------------------------------------------------------------------ */
/*  String-literal constants (Readilbm.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READILBM_637560[] = "LECMODULE=insane_readilbm";
static char READANIM_INSANE_ILBM_63757C[]      = "READANIM=insane_ilbm";
static char READANIM_INSANE_ILBM_637594[]      = "READANIM=insane_ilbm";
static char LECMODULE_INSANE_READILBM_6375AC[] = "LECMODULE=insane_readilbm";
static char MEMORY_WORKSPACE_6375C8[]          = "MEMORY.workspace";
static char FILE_IO_6375DC[]                   = "FILE.io";

static const char READILBM_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6375E4[] =
    "ReadILBM Module: Cannot allocate memory services.";
static const char READILBM_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_637618[] =
    "ReadILBM Module: Cannot allocate file services.";

static char EA_ILBM_8BIT_637648[] = "EA Ilbm (8-bit)";
static char READS_ELECTRONIC_ARTS_8BIT_IFF_ILBM_CHUNKY_OR_PLANAR_FILES_637658[] =
    "Reads Electronic Arts 8-bit IFF-ILBM chunky or planar files.";
static char THIS_MODULE_READS_ELECTRONIC_ARTS_ILBM_FILES_637698[] =
    "This module reads Electronic Arts 8-bit (Deluxe Paint) ILBM files. It "
    "supports reading either chunky (PC) or planar (Amiga) formats, but "
    "currently does not support 24-bit (IFF24) or HAM file formats. If multiple "
    "numerically-sequenced files are available, they will be treated as as a "
    "single animation.";
static char LBM_EXTENSION_6377C8[] = ".LBM";
/* Extension token compared case-insensitively by CanRead. */
static char LBM_EXTENSION_6377D0[] = ".lbm";

static char       RB_6377D8[]        = "rb";
static const char FORM_6377DC[]      = "FORM";
static const char ILBM_6377E4[]      = "ILBM";
static const char READILBM_C_6377EC[] = "F:\\btm\\INSANE\\source\\image\\Readilbm.c";
static char       RB_637814[]        = "rb";
static const char IMG_READILBM_OPEN_FILE_DOES_NOT_CONTAIN_A_BMHD_CHUNK_637818[] =
    "img_readilbm_Open: File does not contain a BMHD chunk.";
static const char IMG_READILBM_OPEN_FILE_IS_NOT_AN_ILBM_OR_PBM_637850[] =
    "img_readilbm_Open: File is not an ILBM or PBM.";
static const char READILBM_C_637880[] = "F:\\btm\\INSANE\\source\\image\\Readilbm.c";
static const char IMG_READILBM_OPEN_CANNOT_ALLOCATE_WORK_BUFFER_6378A8[] =
    "img_readilbm_Open: Cannot allocate work buffer";
static const char READILBM_C_6378D8[] = "F:\\btm\\INSANE\\source\\image\\Readilbm.c";

/* ------------------------------------------------------------------ */
/*  IFF FORM sub-type / chunk 4CC big-endian constants.                 */
/*                                                                      */
/*  ReadChunkHeader / Open assemble the 4CC by shifting four GetChar    */
/*  reads (byte 0 << 24 ... byte 3), so the constants below are the      */
/*  big-endian packings of the ASCII tags.                              */
/* ------------------------------------------------------------------ */

#define IFF_TAG_ILBM 1229734477   /* 'ILBM' = 0x494C424D */
#define IFF_TAG_PBM  1346522400   /* 'PBM ' = 0x50424D20 */
#define IFF_TAG_BMHD 1112361028   /* 'BMHD' = 0x424D4844 */
#define IFF_TAG_BODY 1112491097   /* 'BODY' = 0x424F4459 */
#define IFF_TAG_CMAP 1129136464   /* 'CMAP' = 0x434D4150 */

/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readilbm_ModuleVtable_637528 = {
    &readilbm_Init_53BB00,
    &readilbm_Shutdown_53BB41,
    &readilbm_Startup_53BB67,
    (void (__cdecl *)(void)) & readilbm_Cleanup_53BBE4,
};

/* The shared slot types use opaque handles; each implementation keeps its
   concrete parameter types, so the slots are cast. */
struct insane_readanim_vtable readilbm_ReadanimVtable_637538 = {
    &readilbm_GetInfo_53BC0D,
    (int (__cdecl *)(void **, char *)) & readilbm_Open_53BD92,
    (void (__cdecl *)(void **)) & readilbm_Close_53C02E,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *)) & readilbm_GetFrameInfo_53C086,
    (int (__cdecl *)(void *, struct insane_bitmap *, struct hal_color_rgba *)) & readilbm_GetFrame_53C0ED,
    &readilbm_OpenAndGetFrame_53C32A,
    &readilbm_CanRead_53BCCD,
};

/* 0x637558: bit masks for the planar -> chunky gather, MSB (leftmost pixel)
   first. */
static const uint8_t readilbm_BitMasks_637558[8] = {
    0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01,
};

struct memory_buffers_vtable *readilbm_MemoryService_6C5418 = NULL;
struct stdfile_file_vtable   *readilbm_FileService_6C541C   = NULL;
struct lec_share             *readilbm_Share_6C5420         = NULL;

/* 0x6C5428: shared 2000-byte row scratch buffer. In the original it is
   followed directly by readilbm_Config_6C5BF8, which an overrun clobbers. */
static uint8_t readilbm_LineBuffer_6C5428[2000];

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF. They are zero-initialised here to
 * match the shipped load image (see src/libs/roguepc/frontend/fonts/src/fonts_glyph.c).
 */
void                         *readilbm_Config_6C5BF8        = NULL;

/* The reader's empty-string return slot (Readilbm.c .bss @ 0x6C5BFC). */
static char readilbm_EmptyString_6C5BFC[4];

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readilbm_Init_53BB00(struct lec_share *share, void *param)
{
    readilbm_Share_6C5420 = share;
    readilbm_Config_6C5BF8 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READILBM_637560, &readilbm_ModuleVtable_637528);
    readilbm_Share_6C5420->RegisterService_50BB16(READANIM_INSANE_ILBM_63757C, &readilbm_ReadanimVtable_637538);
    return 0;
}

int __cdecl readilbm_Shutdown_53BB41(void)
{
    readilbm_Share_6C5420->UnregisterService_50BBDE(READANIM_INSANE_ILBM_637594);
    return readilbm_Share_6C5420->UnregisterService_50BBDE(LECMODULE_INSANE_READILBM_6375AC);
}

int __cdecl readilbm_Startup_53BB67(void)
{
    readilbm_MemoryService_6C5418 =
        (struct memory_buffers_vtable *)readilbm_Share_6C5420->GetService_50BC78(MEMORY_WORKSPACE_6375C8, readilbm_Config_6C5BF8);
    readilbm_FileService_6C541C =
        (struct stdfile_file_vtable *)readilbm_Share_6C5420->GetService_50BC78(FILE_IO_6375DC, readilbm_Config_6C5BF8);
    if (readilbm_MemoryService_6C5418)
    {
        if (readilbm_FileService_6C541C)
        {
            return 0;
        }
        else
        {
            readilbm_Share_6C5420->Printf_50C66C(READILBM_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_637618);
            return -1;
        }
    }
    else
    {
        readilbm_Share_6C5420->Printf_50C66C(READILBM_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6375E4);
        return -1;
    }
}

int __cdecl readilbm_Cleanup_53BBE4(void)
{
    readilbm_Share_6C5420->ReleaseService_50BDBD(readilbm_MemoryService_6C5418);
    return readilbm_Share_6C5420->ReleaseService_50BDBD(readilbm_FileService_6C541C);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readilbm_GetInfo_53BC0D(int query)
{
    char *result;

    switch (query)
    {
        case 0:
            result = EA_ILBM_8BIT_637648;
            break;
        case 1:
            result = READS_ELECTRONIC_ARTS_8BIT_IFF_ILBM_CHUNKY_OR_PLANAR_FILES_637658;
            break;
        case 2:
            result = THIS_MODULE_READS_ELECTRONIC_ARTS_ILBM_FILES_637698;
            break;
        case 100:
            result = LBM_EXTENSION_6377C8;
            break;
        default:
            result = readilbm_EmptyString_6C5BFC;
            break;
    }
    return result;
}

int __cdecl readilbm_CanRead_53BCCD(char *filename, int pass)
{
    char header[12];
    void *fileHandle;
    int nameLength;

    nameLength = (int)strlen(filename);
    if (nameLength > 4 && !_stricmp(&filename[nameLength - 4], LBM_EXTENSION_6377D0))
        return 1;
    if (!pass)
        return 0;
    fileHandle = readilbm_FileService_6C541C->Open_51D360(filename, RB_6377D8);
    if (!fileHandle)
        return 0;
    readilbm_FileService_6C541C->Read_51D38D(fileHandle, header, 12);
    readilbm_FileService_6C541C->Close_51D378(fileHandle);
    /* Pass 1 accepts FORM....ILBM only; a PBM file is recognised only by its
       .lbm extension although Open and GetFrame decode PBM. */
    return !memcmp(header, FORM_6377DC, 4u) && !memcmp(&header[8], ILBM_6377E4, 4u);
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readilbm_Open_53BD92(struct readilbm_handle **outHandle, char *filename)
{
    int typePartial1;
    int typePartial2;
    int typePartial3;
    int status;
    struct readilbm_handle *handle;
    int fileSize;

    handle = (struct readilbm_handle *)readilbm_MemoryService_6C5418->Alloc_55032D(448, READILBM_C_6377EC, 242);
    if (handle != NULL)
    {
        handle->fileHandle = readilbm_FileService_6C541C->Open_51D360(filename, RB_637814);
        if (handle->fileHandle)
        {
            readilbm_FileService_6C541C->Seek_51D3DA(handle->fileHandle, 0, 2);
            fileSize = readilbm_FileService_6C541C->Tell_51D3C5(handle->fileHandle);
            /* Original behaviour: only the form type at offset 8 is read; the
               FORM tag at offset 0 is never checked. */
            readilbm_FileService_6C541C->Seek_51D3DA(handle->fileHandle, 8, 0);
            typePartial1 = readilbm_FileService_6C541C->GetChar_51D56D(handle->fileHandle) << 24;
            typePartial2 = (readilbm_FileService_6C541C->GetChar_51D56D(handle->fileHandle) << 16) | typePartial1;
            typePartial3 = (readilbm_FileService_6C541C->GetChar_51D56D(handle->fileHandle) << 8) | typePartial2;
            handle->iffType = readilbm_FileService_6C541C->GetChar_51D56D(handle->fileHandle) | typePartial3;
            if (handle->iffType == IFF_TAG_ILBM || handle->iffType == IFF_TAG_PBM)
            {
                do
                {
                    readilbm_ReadChunkHeader_53C378(handle->fileHandle, &handle->chunk);
                    if (handle->chunk.tag == IFF_TAG_BMHD)
                    {
                        readilbm_ParseBMHD_53C8B7(handle->fileHandle, &handle->bmhd);
                        handle->frameIndex = 0;
                        handle->totalFrames = img_CountSequencedFiles_53CEC0(readilbm_FileService_6C541C, filename);
                        /* No length check: the name buffer holds 200 bytes. */
                        strcpy(handle->filename, filename);
                        *outHandle = handle;
                        return 0;
                    }
                    readilbm_FileService_6C541C->Seek_51D3DA(handle->fileHandle, handle->chunk.size, 1);
                    if ((handle->chunk.size & 1) != 0)
                        readilbm_FileService_6C541C->GetChar_51D56D(handle->fileHandle);
                } while (readilbm_FileService_6C541C->Tell_51D3C5(handle->fileHandle) < fileSize - 1);
                readilbm_Share_6C5420->Printf_50C66C(IMG_READILBM_OPEN_FILE_DOES_NOT_CONTAIN_A_BMHD_CHUNK_637818);
                status = -106;
            }
            else
            {
                status = -102;
                readilbm_Share_6C5420->Printf_50C66C(IMG_READILBM_OPEN_FILE_IS_NOT_AN_ILBM_OR_PBM_637850);
            }
            readilbm_FileService_6C541C->Close_51D378(handle->fileHandle);
        }
        else
        {
            status = -103;
        }
        if (handle)
            readilbm_MemoryService_6C5418->Free_550477(handle, READILBM_C_637880, 298);
    }
    else
    {
        status = -101;
        readilbm_Share_6C5420->Printf_50C66C(IMG_READILBM_OPEN_CANNOT_ALLOCATE_WORK_BUFFER_6378A8);
    }
    return status;
}

void __cdecl readilbm_Close_53C02E(struct readilbm_handle **handlePtr)
{
    struct readilbm_handle *handle;

    handle = *handlePtr;
    if (*handlePtr)
    {
        readilbm_FileService_6C541C->Close_51D378(handle->fileHandle);
        readilbm_MemoryService_6C5418->Free_550477(handle, READILBM_C_6378D8, 319);
        *handlePtr = NULL;
    }
}

int __cdecl readilbm_GetFrameInfo_53C086(
        struct readilbm_handle *handle,
        int *outWidth,
        int *outHeight,
        int *outDuration,
        int *outFormat,
        int *outFrameCount)
{
    if (!handle)
        return -105;
    if (outWidth)
        *outWidth = handle->bmhd.w;
    if (outHeight)
        *outHeight = handle->bmhd.h;
    if (outFrameCount)
        *outFrameCount = handle->totalFrames;
    if (outDuration)
        *outDuration = 100000;
    if (outFormat)
        *outFormat = 0;
    return 0;
}

int __cdecl readilbm_GetFrame_53C0ED(struct readilbm_handle *handle, struct insane_bitmap *bitmap,
                                     struct hal_color_rgba *palette)
{
    int frameIndex;
    int iffType;
    int tag;
    int startPos;
    int chunkDataPos;
    int status;
    int fileSize;

    status = -107;
    frameIndex = handle->frameIndex;
    handle->frameIndex = frameIndex + 1;
    if (frameIndex)
    {
        /* The frame index is not checked against totalFrames. */
        img_NextSequencedName_53CF6F(handle->nextFilename, handle->filename, handle->frameIndex - 1);
        strcpy(handle->filename, handle->nextFilename);
        return readilbm_OpenAndGetFrame_53C32A(bitmap, palette, handle->nextFilename);
    }
    else
    {
        startPos = readilbm_FileService_6C541C->Tell_51D3C5(handle->fileHandle);
        readilbm_FileService_6C541C->Seek_51D3DA(handle->fileHandle, 0, 2);
        fileSize = readilbm_FileService_6C541C->Tell_51D3C5(handle->fileHandle);
        readilbm_FileService_6C541C->Seek_51D3DA(handle->fileHandle, startPos, 0);
        do
        {
            readilbm_ReadChunkHeader_53C378(handle->fileHandle, &handle->chunk);
            chunkDataPos = readilbm_FileService_6C541C->Tell_51D3C5(handle->fileHandle);
            tag = handle->chunk.tag;
            if (tag == IFF_TAG_BODY)
            {
                status = 0;
                if (bitmap)
                {
                    /* Original behaviour: bitmap->width is passed as the
                       row stride. */
                    iffType = handle->iffType;
                    if (iffType == IFF_TAG_ILBM)
                    {
                        readilbm_DecodeILBM_53C64F(handle->fileHandle, &handle->bmhd, (uint8_t *)bitmap->pixels,
                                                   bitmap->width, bitmap->height);
                    }
                    else if (iffType == IFF_TAG_PBM)
                    {
                        readilbm_DecodePBM_53C42A(handle->fileHandle, &handle->bmhd, (uint8_t *)bitmap->pixels,
                                                  bitmap->width, bitmap->height);
                    }
                }
            }
            else if (tag == IFF_TAG_CMAP && palette)
            {
                /* 768 source bytes fill the 1024-byte palette (RGB plus the
                   inserted alpha byte). */
                readilbm_ReadCMAP_53C832(handle->fileHandle, &handle->chunk, (uint8_t *)palette, 768);
            }
            readilbm_FileService_6C541C->Seek_51D3DA(handle->fileHandle, handle->chunk.size + chunkDataPos, 0);
            if ((handle->chunk.size & 1) != 0)
                readilbm_FileService_6C541C->GetChar_51D56D(handle->fileHandle);
        } while (readilbm_FileService_6C541C->Tell_51D3C5(handle->fileHandle) < fileSize - 1);
        return status;
    }
}

int __cdecl readilbm_OpenAndGetFrame_53C32A(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                            char *filename)
{
    int status;
    struct readilbm_handle *outHandle;

    status = readilbm_Open_53BD92(&outHandle, filename);
    if (!status)
    {
        status = readilbm_GetFrame_53C0ED(outHandle, bitmap, palette);
        readilbm_Close_53C02E(&outHandle);
    }
    return status;
}

/* ------------------------------------------------------------------ */
/*  IFF / ILBM machinery.                                              */
/* ------------------------------------------------------------------ */

void __cdecl readilbm_ReadChunkHeader_53C378(void *fileHandle, struct iff_chunk_header *outHeader)
{
    int tagPartial1;
    int tagPartial2;
    int tagPartial3;
    int sizePartial1;
    int sizePartial2;
    int sizePartial3;

    tagPartial1 = readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) << 24;
    tagPartial2 = (readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) << 16) | tagPartial1;
    tagPartial3 = (readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) << 8) | tagPartial2;
    outHeader->tag = readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) | tagPartial3;
    sizePartial1 = readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) << 24;
    sizePartial2 = (readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) << 16) | sizePartial1;
    sizePartial3 = (readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) << 8) | sizePartial2;
    outHeader->size = readilbm_FileService_6C541C->GetChar_51D56D(fileHandle) | sizePartial3;
}

void __cdecl readilbm_DecodePBM_53C42A(void *fileHandle, struct ilbm_bmhd *bmhd, uint8_t *pixels, int stride,
                                       int height)
{
    uint8_t compression;
    uint8_t *dstRow;
    uint8_t *dst;
    int row;
    int line;
    int column;

    compression = bmhd->compression;
    if (compression)
    {
        /* Original bug: compression > 1 returns without decoding; GetFrame
           still reports 0. */
        if (compression == 1)
        {
            for (line = 0; line < bmhd->h; ++line)
            {
                readilbm_UnpackLine_53C57D(fileHandle, bmhd->w, readilbm_LineBuffer_6C5428);
                if (line < height)
                {
                    dst = &pixels[stride * line];
                    if (bmhd->w >= stride)
                        memcpy_lib_5506D0(dst, readilbm_LineBuffer_6C5428, stride);
                    else
                        memcpy_lib_5506D0(dst, readilbm_LineBuffer_6C5428, bmhd->w);
                }
            }
        }
    }
    else
    {
        for (row = 0; row < bmhd->h; ++row)
        {
            /* Original bug: no bound on bmhd.w; uncompressed rows wider than
               2000 bytes overflow readilbm_LineBuffer_6C5428 (into
               readilbm_Config_6C5BF8 and the following globals). */
            for (column = 0; column < bmhd->w; ++column)
                readilbm_LineBuffer_6C5428[column] = (uint8_t)readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
            if (row < height)
            {
                dstRow = &pixels[stride * row];
                if (bmhd->w >= stride)
                    memcpy_lib_5506D0(dstRow, readilbm_LineBuffer_6C5428, stride);
                else
                    memcpy_lib_5506D0(dstRow, readilbm_LineBuffer_6C5428, bmhd->w);
            }
        }
    }
}

void __cdecl readilbm_UnpackLine_53C57D(void *fileHandle, int lineWidth, uint8_t *outBuf)
{
    int literalCount;
    int runCount;
    int written;
    int control;
    uint8_t runValue;

    /* The row is clamped to 1870 bytes; whole packets are written, so up to
       1998 bytes land in the 2000-byte line buffer. */
    if (lineWidth > 1870)
        lineWidth = 1870;
    written = 0;
    do
    {
        control = readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
        if (control >= 128)
        {
            /* Original bug: control 128 gives 129 copies; ByteRun1 defines
               -128 as a no-op. */
            runCount = 256 - control;
            runValue = (uint8_t)readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
            do
            {
                *outBuf++ = runValue;
                ++written;
            } while (runCount--);
        }
        else
        {
            /* Original bug: at end of file GetChar returns -1, the literal
               count becomes 0 and the do/while decrements it to -1, so about
               4G bytes are written past the buffer. */
            literalCount = control + 1;
            do
            {
                *outBuf++ = (uint8_t)readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
                ++written;
                --literalCount;
            } while (literalCount);
        }
    } while (written < lineWidth);
}

void __cdecl readilbm_DecodeILBM_53C64F(void *fileHandle, struct ilbm_bmhd *bmhd, uint8_t *pixels, int stride,
                                        int height)
{
    uint8_t compression;
    int byteIndex;
    int row;
    int planeRowBytes;
    char compressed;

    /* Original bug: the plane row bytes come from the destination stride, not
       bmhd.w; with bmhd.w != stride the planes are split at the wrong
       offsets. */
    planeRowBytes = 2 * ((stride + 15) >> 4);
    compressed = 1;
    /* Original bug: bmhd.masking is ignored; a mask plane (masking 1) is not
       read and desynchronises the rows. */
    compression = bmhd->compression;
    if (compression)
    {
        /* Original bug: compression > 1 returns without decoding; GetFrame
           still reports 0. */
        if (compression != 1)
            return;
    }
    else
    {
        compressed = 0;
    }
    for (row = 0; row < bmhd->h; ++row)
    {
        if (compressed)
        {
            readilbm_UnpackLine_53C57D(fileHandle, bmhd->nPlanes * planeRowBytes, readilbm_LineBuffer_6C5428);
        }
        else
        {
            /* Original bug: no bound on nPlanes * planeRowBytes; uncompressed
               rows wider than 2000 bytes overflow readilbm_LineBuffer_6C5428. */
            for (byteIndex = 0; byteIndex < bmhd->nPlanes * planeRowBytes; ++byteIndex)
                readilbm_LineBuffer_6C5428[byteIndex] = (uint8_t)readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
        }
        if (row < height)
        {
            if (stride >= bmhd->w)
                readilbm_PlanarToChunky_53C769(readilbm_LineBuffer_6C5428, &pixels[row * stride], bmhd->nPlanes, bmhd->w);
            else
                readilbm_PlanarToChunky_53C769(readilbm_LineBuffer_6C5428, &pixels[row * stride], bmhd->nPlanes, stride);
        }
    }
}

void __cdecl readilbm_PlanarToChunky_53C769(uint8_t *planes, uint8_t *chunky, int nPlanes, int width)
{
    int plane;
    char bit;
    int byteIndex;
    int bitIndex;
    uint8_t pixel;
    int planeRowBytes;

    /* Original bug: the width is rounded up to 16 pixels, so up to 15 pixels
       are written past the destination row. */
    planeRowBytes = 2 * ((width + 15) / 16);
    for (byteIndex = 0; byteIndex < planeRowBytes; ++byteIndex)
    {
        for (bitIndex = 0; bitIndex < 8; ++bitIndex)
        {
            pixel = 0;
            bit = 1;
            for (plane = 0; plane < nPlanes; ++plane)
            {
                if ((readilbm_BitMasks_637558[bitIndex] & planes[plane * planeRowBytes + byteIndex]) != 0)
                    pixel += (uint8_t)bit;
                bit = (char)(bit * 2);
            }
            *chunky++ = pixel;
        }
    }
}

void __cdecl readilbm_ReadCMAP_53C832(void *fileHandle, struct iff_chunk_header *chunkHeader, uint8_t *palette,
                                      int maxBytes)
{
    int byteIndex;

    for (byteIndex = 0; byteIndex < chunkHeader->size; ++byteIndex)
    {
        if (byteIndex >= maxBytes)
        {
            readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
        }
        else
        {
            *palette++ = (uint8_t)readilbm_FileService_6C541C->GetChar_51D56D(fileHandle);
            /* An 0xFF alpha byte is inserted after every third byte: 4 output
               bytes per CMAP entry. */
            if (byteIndex % 3 == 2)
                *palette++ = 0xFF;
        }
    }
}

void __cdecl readilbm_ParseBMHD_53C8B7(void *fileHandle, struct ilbm_bmhd *bmhd)
{
    readilbm_FileService_6C541C->Read_51D38D(fileHandle, bmhd, 20);
    bmhd->w = (int16_t)_byteswap_ushort((uint16_t)bmhd->w);
    bmhd->h = (int16_t)_byteswap_ushort((uint16_t)bmhd->h);
    bmhd->x = (int16_t)_byteswap_ushort((uint16_t)bmhd->x);
    bmhd->y = (int16_t)_byteswap_ushort((uint16_t)bmhd->y);
    bmhd->transparentColor = (int16_t)_byteswap_ushort((uint16_t)bmhd->transparentColor);
    bmhd->pageWidth = (int16_t)_byteswap_ushort((uint16_t)bmhd->pageWidth);
    bmhd->pageHeight = (int16_t)_byteswap_ushort((uint16_t)bmhd->pageHeight);
}
