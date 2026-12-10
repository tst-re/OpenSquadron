/**
 * @file readflic.c
 * @brief READFLIC -- the Autodesk FLIC (.FLI / .FLC) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readflic lifecycle module plus the
 * @c READANIM=insane_flic service-type entry
 * (@ref readflic_ReadanimVtable_637228). That second registration is the chain
 * hook: READAUTO's @c GetObjectsOfTypeCount("READANIM") enumerates every
 * @c READANIM object and resolves each one's vtable through
 * @c GetService("READANIM.chainto", ...), so once READFLIC has published
 * @c READANIM=insane_flic, READAUTO can probe its @c CanRead, call its @c Open
 * and forward frame ops to it. The full playback chain therefore becomes
 * sanim -> animplay -> readauto -> readflic -> bitmap.
 *
 * READFLIC decodes 8-bit Autodesk Animator FLIC animations (.FLI type 0xAF11,
 * .FLC type 0xAF12). FLIC is a delta format: each frame's sub-chunks mutate the
 * previously decoded pixels + palette, so the handle keeps a persistent
 * 256-entry palette and the pixel chunks write directly into the caller's
 * (persistent) destination bitmap.
 *
 * Original source file: Readflic.c (F:\\btm\\INSANE\\source\\image\\Readflic.c)
 */

#include "readflic/readflic.h"

#include <stdint.h>
#include <string.h>         /* memcpy (memcpy_lib_5506D0), strlen, _stricmp */

#include "insane/bitmap.h"  /* bitmap_Fill_52EDE0, struct insane_bitmap */

/* FLIC magic words as signed 16-bit values: the type words are loaded with
   movsx and compared against 0xFFFFAF11 / 0xFFFFAF12 / 0xFFFFF1FA.
   0xAF11 = FLI (-20719), 0xAF12 = FLC (-20718), 0xF1FA = FRAME_TYPE (-3590). */
#define READFLIC_TYPE_FLI    ((int16_t)-20719)
#define READFLIC_TYPE_FLC    ((int16_t)-20718)
#define READFLIC_FRAME_TYPE  ((int16_t)-3590)

/* ------------------------------------------------------------------ */
/*  CRT helper substitutes (statically linked CRT in the original).     */
/* ------------------------------------------------------------------ */

#define memcpy_lib_5506D0(d, s, n)  ((void)memcpy((d), (s), (size_t)(n)))

/* ------------------------------------------------------------------ */
/*  String-literal constants (Readflic.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_READFLIC_637244[] = "LECMODULE=insane_readflic";
static char READANIM_INSANE_FLIC_637260[]      = "READANIM=insane_flic";
static char READANIM_INSANE_FLIC_637278[]      = "READANIM=insane_flic";
static char LECMODULE_INSANE_READFLIC_637290[] = "LECMODULE=insane_readflic";
static char FILE_IO_6372AC[]                   = "FILE.io";
static char MEMORY_WORKSPACE_6372B4[]          = "MEMORY.workspace";

static const char READFLIC_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6372C8[] =
    "ReadFlic Module: Cannot allocate file services.";
static const char READFLIC_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6372F8[] =
    "ReadFlic Module: Cannot allocate memory services.";

static char AUTODESK_FLIC_8BIT_63732C[]              = "Autodesk Flic (8-bit)";
static char READS_AUTODESK_FLC_AND_FLI_FILES_637344[] = "Reads Autodesk Flc and Fli files.";
static char THIS_MODULE_READS_AUTODESK_FLIC_FILES_637368[] =
    "This module reads Autodesk Flic files in either .FLI (old 320x200) or .FLC (new) format. ";
static char FLC_EXTENSION_6373C4[] = ".FLC";
static char FLI_EXTENSION_6373CC[] = ".FLI";
/* Extension tokens compared case-insensitively by CanRead. */
static char FLC_EXTENSION_6373D4[] = ".flc";
static char FLI_EXTENSION_6373DC[] = ".fli";

static char       RB_6373E4[]    = "rb";
static const char READFLIC_C_6373E8[] = "F:\\btm\\INSANE\\source\\image\\Readflic.c";
static char       RB_637410[]    = "rb";
static const char FLE_FLIC_OPEN_FILE_IS_NOT_A_VALID_FLIC_637414[] = "fle_flic_Open: File is not a valid FLIC.";
static const char FLE_FLIC_OPEN_CANNOT_OPEN_FILE_S_637440[]       = "fle_flic_Open: Cannot open file %s";
static const char READFLIC_C_637464[] = "F:\\btm\\INSANE\\source\\image\\Readflic.c";
static const char FLE_FLIC_OPEN_CANNOT_ALLOCATE_WORK_BUFFER_63748C[] = "fle_flic_Open: Cannot allocate work buffer";
static const char READFLIC_C_6374B8[] = "F:\\btm\\INSANE\\source\\image\\Readflic.c";
static const char BAD_FRAME_TYPE_0X_HX_AT_0X_LX_6374E0[] = "Bad frame type 0x%hx..at 0x%lx\n";
static const char FLE_FLIC_READ_FRAME_ILLEGAL_SS2_CHUNK_637500[] = "fle_flic_read_frame: Illegal SS2 chunk\n";

/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable readflic_ModuleVtable_637218 = {
    &readflic_Init_53A570,
    &readflic_Shutdown_53A5B1,
    &readflic_Startup_53A5D7,
    (void (__cdecl *)(void)) & readflic_Cleanup_53A654,
};

/* The shared slot types use opaque handles; each implementation keeps its
   concrete parameter types, so the slots are cast. */
struct insane_readanim_vtable readflic_ReadanimVtable_637228 = {
    &readflic_GetInfo_53A67D,
    (int (__cdecl *)(void **, char *)) & readflic_Open_53A82F,
    (void (__cdecl *)(void **)) & readflic_Close_53AADF,
    (int (__cdecl *)(void *, int *, int *, int *, int *, int *)) & readflic_GetFrameInfo_53AB3A,
    (int (__cdecl *)(void *, struct insane_bitmap *, struct hal_color_rgba *)) & readflic_GetFrame_53ABAA,
    &readflic_OpenAndGetFrame_53BAAF,
    &readflic_CanRead_53A749,
};

struct memory_buffers_vtable *readflic_MemoryService_6C5400 = NULL;
struct stdfile_file_vtable   *readflic_FileService_6C5404   = NULL;
struct lec_share             *readflic_Share_6C5408         = NULL;
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF. They are zero-initialised here to
 * match the shipped load image (see src/libs/roguepc/frontend/fonts/src/fonts_glyph.c).
 */
void                         *readflic_Config_6C540C        = NULL;

/* The reader's empty-string return slot (Readflic.c .bss @ 0x6C5410). */
static char readflic_EmptyString_6C5410[4];

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl readflic_Init_53A570(struct lec_share *share, void *param)
{
    readflic_Share_6C5408 = share;
    readflic_Config_6C540C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_READFLIC_637244, &readflic_ModuleVtable_637218);
    readflic_Share_6C5408->RegisterService_50BB16(READANIM_INSANE_FLIC_637260, &readflic_ReadanimVtable_637228);
    return 0;
}

int __cdecl readflic_Shutdown_53A5B1(void)
{
    readflic_Share_6C5408->UnregisterService_50BBDE(READANIM_INSANE_FLIC_637278);
    return readflic_Share_6C5408->UnregisterService_50BBDE(LECMODULE_INSANE_READFLIC_637290);
}

int __cdecl readflic_Startup_53A5D7(void)
{
    readflic_FileService_6C5404 =
        (struct stdfile_file_vtable *)readflic_Share_6C5408->GetService_50BC78(FILE_IO_6372AC, readflic_Config_6C540C);
    readflic_MemoryService_6C5400 =
        (struct memory_buffers_vtable *)readflic_Share_6C5408->GetService_50BC78(MEMORY_WORKSPACE_6372B4, readflic_Config_6C540C);
    if (readflic_FileService_6C5404)
    {
        if (readflic_MemoryService_6C5400)
        {
            return 0;
        }
        else
        {
            readflic_Share_6C5408->Printf_50C66C(READFLIC_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6372F8);
            return -1;
        }
    }
    else
    {
        readflic_Share_6C5408->Printf_50C66C(READFLIC_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6372C8);
        return -1;
    }
}

int __cdecl readflic_Cleanup_53A654(void)
{
    readflic_Share_6C5408->ReleaseService_50BDBD(readflic_MemoryService_6C5400);
    return readflic_Share_6C5408->ReleaseService_50BDBD(readflic_FileService_6C5404);
}

/* ------------------------------------------------------------------ */
/*  Codec query                                                         */
/* ------------------------------------------------------------------ */

char *__cdecl readflic_GetInfo_53A67D(int query)
{
    char *result;

    switch (query)
    {
        case 0:
            result = AUTODESK_FLIC_8BIT_63732C;
            break;
        case 1:
            result = READS_AUTODESK_FLC_AND_FLI_FILES_637344;
            break;
        case 2:
            result = THIS_MODULE_READS_AUTODESK_FLIC_FILES_637368;
            break;
        case 100:
            result = FLC_EXTENSION_6373C4;
            break;
        case 101:
            result = FLI_EXTENSION_6373CC;
            break;
        default:
            result = readflic_EmptyString_6C5410;
            break;
    }
    return result;
}

int __cdecl readflic_CanRead_53A749(char *filename, int pass)
{
    struct flic_header header;
    void *fileHandle;
    int nameLength;

    nameLength = (int)strlen(filename);
    if (nameLength > 4 && !_stricmp(&filename[nameLength - 4], FLC_EXTENSION_6373D4))
        return 1;
    if (nameLength > 4 && !_stricmp(&filename[nameLength - 4], FLI_EXTENSION_6373DC))
        return 1;
    if (pass)
    {
        fileHandle = readflic_FileService_6C5404->Open_51D360(filename, RB_6373E4);
        if (fileHandle)
        {
            readflic_FileService_6C5404->Read_51D38D(fileHandle, &header, 128);
            readflic_FileService_6C5404->Close_51D378(fileHandle);
            if (header.type == READFLIC_TYPE_FLI || header.type == READFLIC_TYPE_FLC)
                return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Stream ops                                                          */
/* ------------------------------------------------------------------ */

int __cdecl readflic_Open_53A82F(struct readflic_handle **outHandle, char *filename)
{
    int status;
    struct readflic_handle *handle;

    handle = (struct readflic_handle *)readflic_MemoryService_6C5400->Alloc_55032D(1186, READFLIC_C_6373E8, 262);
    if (handle != NULL)
    {
        handle->fileHandle = readflic_FileService_6C5404->Open_51D360(filename, RB_637410);
        if (handle->fileHandle)
        {
            /* The file size is measured and discarded. */
            readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, 0, 2);
            readflic_FileService_6C5404->Tell_51D3C5(handle->fileHandle);
            readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, 0, 0);
            readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &handle->header, 128);
            handle->frameIndex = 0;
            if (handle->header.type == READFLIC_TYPE_FLC)
            {
                readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, (int)handle->header.oframe1, 0);
                *outHandle = handle;
                return 0;
            }
            if (handle->header.type == READFLIC_TYPE_FLI)
            {
                /* FLI: the size is forced to 320x200 (header width/height
                   ignored) and the file stays at offset 128. */
                handle->header.width = 320;
                handle->header.height = 200;
                *outHandle = handle;
                return 0;
            }
            status = -102;
            readflic_Share_6C5408->Printf_50C66C(FLE_FLIC_OPEN_FILE_IS_NOT_A_VALID_FLIC_637414);
            readflic_FileService_6C5404->Close_51D378(handle->fileHandle);
        }
        else
        {
            status = -103;
            readflic_Share_6C5408->Printf_50C66C(FLE_FLIC_OPEN_CANNOT_OPEN_FILE_S_637440, filename);
        }
        if (handle)
            readflic_MemoryService_6C5400->Free_550477(handle, READFLIC_C_637464, 328);
    }
    else
    {
        status = -101;
        readflic_Share_6C5408->Printf_50C66C(FLE_FLIC_OPEN_CANNOT_ALLOCATE_WORK_BUFFER_63748C);
    }
    return status;
}

void __cdecl readflic_Close_53AADF(struct readflic_handle **handlePtr)
{
    struct readflic_handle *handle;

    handle = *handlePtr;
    if (*handlePtr)
    {
        readflic_FileService_6C5404->Close_51D378(handle->fileHandle);
        readflic_MemoryService_6C5400->Free_550477(handle, READFLIC_C_6374B8, 349);
        *handlePtr = NULL;
    }
}

int __cdecl readflic_GetFrameInfo_53AB3A(
        struct readflic_handle *handle,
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
        *outFrameCount = handle->header.frames;
    /* Original bug: the speed is read as a dword and multiplied by 1000.
       Right for FLC (milliseconds); FLI stores a 16-bit jiffy count (1/70 s)
       and the dword read also takes the reserved word at header offset 0x12. */
    if (outDuration)
        *outDuration = (int)(1000 * handle->header.speed);
    if (outFormat)
        *outFormat = 0;
    return 0;
}

int __cdecl readflic_GetFrame_53ABAA(struct readflic_handle *handle, struct insane_bitmap *bitmap,
                                     struct hal_color_rgba *palette)
{
    int filePos;
    int chunkStart;
    uint32_t chunkDataSize;
    int frameStart;
    int chunksLeft;
    uint32_t frameDataSize;

    if (handle->frameIndex >= handle->header.frames)
        return -1;
    if (!handle->frameIndex && bitmap)
        bitmap_Fill_52EDE0(bitmap, 0);
    ++handle->frameIndex;
    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &handle->frame, 16);
    frameDataSize = handle->frame.size - 16;
    frameStart = readflic_FileService_6C5404->Tell_51D3C5(handle->fileHandle);
    /* Only 0xF1FA frames are accepted; a prefix chunk (0xF100) fails with
       -106. */
    if (handle->frame.type == READFLIC_FRAME_TYPE)
    {
        chunksLeft = handle->frame.chunks;
        while (chunksLeft--)
        {
            readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &handle->chunk, 6);
            chunkDataSize = handle->chunk.size - 6;
            chunkStart = readflic_FileService_6C5404->Tell_51D3C5(handle->fileHandle);
            switch (handle->chunk.type)
            {
                case 4:
                    readflic_DecodeFLI256Color_53AE77(handle, (struct hal_color_rgba *)handle->palette);
                    break;
                case 7:
                    if (bitmap)
                        readflic_DecodeFLISS2_53B0EA(handle, bitmap);
                    break;
                case 11:
                    readflic_DecodeFLIColor_53AFA4(handle, (struct hal_color_rgba *)handle->palette);
                    break;
                case 12:
                    if (bitmap)
                        readflic_DecodeFLILC_53B4B4(handle, bitmap);
                    break;
                case 13:
                    if (bitmap)
                        readflic_DecodeFLIBlack_53B75C(handle, bitmap);
                    break;
                case 15:
                    if (bitmap)
                        readflic_DecodeFLIBRUN_53B794(handle, bitmap);
                    break;
                case 16:
                    if (bitmap)
                        readflic_DecodeFLICopy_53B9C6(handle, bitmap);
                    break;
                default:
                    /* Unknown chunks (PSTAMP 18 etc.) are skipped by size. */
                    break;
            }
            readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, (int)(chunkDataSize + (uint32_t)chunkStart), 0);
        }
        readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, (int)(frameDataSize + (uint32_t)frameStart), 0);
        /* The whole 1024-byte palette is copied after every frame. */
        if (palette)
            memcpy_lib_5506D0(palette, handle->palette, 0x400u);
        return 0;
    }
    else
    {
        filePos = readflic_FileService_6C5404->Tell_51D3C5(handle->fileHandle);
        readflic_Share_6C5408->Printf_50C66C(BAD_FRAME_TYPE_0X_HX_AT_0X_LX_6374E0, handle->frame.type, filePos);
        return -106;
    }
}

/* ------------------------------------------------------------------ */
/*  FLIC chunk decoders                                                 */
/* ------------------------------------------------------------------ */

void __cdecl readflic_DecodeFLI256Color_53AE77(struct readflic_handle *handle, struct hal_color_rgba *palette)
{
    uint8_t skip;
    uint8_t rgb[768];
    int j;
    int colorIndex;
    int count = 0;
    int packetCount = 0;
    /* Entries are written as {r,g,b,0xFF} dwords. */
    uint32_t *entries = (uint32_t *)palette;

    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &packetCount, 2);
    packetCount = (int16_t)packetCount;
    for (colorIndex = 0; packetCount--; colorIndex += count)
    {
        skip = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
        colorIndex += skip;
        count = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
        if (!count)
            count = 256;
        readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, rgb, 3 * count);
        /* Original bug: colorIndex + count is not clamped to 256, so the
           writes can run past handle->palette, the end of the 0x4A2-byte heap
           block. */
        for (j = 0; j < count; ++j)
        {
            entries[colorIndex + j] =
                ((uint32_t)rgb[3 * j + 2] << 16) | ((uint32_t)rgb[3 * j + 1] << 8) | (uint32_t)rgb[3 * j] | 0xFF000000u;
        }
    }
}

void __cdecl readflic_DecodeFLIColor_53AFA4(struct readflic_handle *handle, struct hal_color_rgba *palette)
{
    uint8_t skip;
    uint8_t rgb[768];
    int j;
    int colorIndex;
    int count = 0;
    int packetCount = 0;
    /* Entries are written as {r,g,b,0xFF} dwords. */
    uint32_t *entries = (uint32_t *)palette;

    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &packetCount, 2);
    packetCount = (int16_t)packetCount;
    for (colorIndex = 0; packetCount--; colorIndex += count)
    {
        skip = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
        colorIndex += skip;
        count = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
        if (!count)
            count = 256;
        readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, rgb, 3 * count);
        /* Original bugs: each component is stored as (v << 2) & 0xFF, so
           values above 63 wrap; colorIndex + count is not clamped to 256 (the
           writes can run past the end of the heap block). */
        for (j = 0; j < count; ++j)
        {
            entries[colorIndex + j] = ((uint32_t)(uint8_t)(4 * rgb[3 * j + 2]) << 16)
                                    | ((uint32_t)(uint8_t)(4 * rgb[3 * j + 1]) << 8)
                                    | (uint32_t)(uint8_t)(4 * rgb[3 * j]) | 0xFF000000u;
        }
    }
}

void __cdecl readflic_DecodeFLISS2_53B0EA(struct readflic_handle *handle, struct insane_bitmap *bitmap)
{
    int opWord = 0;
    uint8_t pixelPair[2] = { 0, 0 };
    uint8_t *dst;
    int packetCount;
    uint8_t *lineStart;
    int lastPixel;
    unsigned int line;
    uint8_t skip;
    unsigned int column;
    int8_t count;
    int lineCount = 0;

    /* Original behaviour: rows advance by bitmap->width, not bitmap->stride. */
    dst = (uint8_t *)bitmap->pixels;
    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &lineCount, 2);
    lineCount = (int16_t)lineCount;
    for (line = 0; lineCount--; ++line)
    {
        lastPixel = -1;
        packetCount = -1;
        /* Opcode words (bits 15..14) are read until a packet count (00). */
        while (packetCount < 0)
        {
            readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &opWord, 2);
            opWord = (int16_t)opWord;
            switch ((uint16_t)(opWord & 0xC000) >> 14)
            {
                case 0:
                    packetCount = opWord;
                    break;
                case 1:
                    /* Opcode 01 is illegal: logged, the rest of the chunk is
                       abandoned. */
                    readflic_Share_6C5408->Printf_50C66C(FLE_FLIC_READ_FRAME_ILLEGAL_SS2_CHUNK_637500);
                    return;
                case 2:
                    lastPixel = (uint8_t)opWord;
                    break;
                case 3:
                    /* Skip -opWord lines: (unsigned short)(-opWord) * width. */
                    line -= (unsigned int)opWord;
                    dst += bitmap->width * (uint16_t)-(int16_t)opWord;
                    break;
                default:
                    break;
            }
        }
        lineStart = dst;
        column = 0;
        while (packetCount--)
        {
            skip = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
            count = (int8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
            column += skip;
            dst += skip;
            if (count >= 0)
            {
                if (line >= (unsigned int)bitmap->height)
                {
                    readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, 2 * count, 1);
                }
                else if ((unsigned int)(count + count + column) > (unsigned int)bitmap->width)
                {
                    while (count--)
                    {
                        /* One 2-byte read fills both pixels of the pair. */
                        readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, pixelPair, 2);
                        if (++column <= (unsigned int)bitmap->width)
                            *dst++ = pixelPair[0];
                        if (++column <= (unsigned int)bitmap->width)
                            *dst++ = pixelPair[1];
                    }
                }
                else
                {
                    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, dst, 2 * count);
                    dst += count + count;
                    column += count + count;
                }
            }
            else
            {
                /* One 2-byte read fills both pixels of the repeated pair. */
                readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, pixelPair, 2);
                if (line < (unsigned int)bitmap->height)
                {
                    if ((unsigned int)(column - count - count) > (unsigned int)bitmap->width)
                    {
                        while (count++)
                        {
                            if (++column > (unsigned int)bitmap->width)
                                break;
                            *dst++ = pixelPair[0];
                            if (++column > (unsigned int)bitmap->width)
                                break;
                            *dst++ = pixelPair[1];
                        }
                    }
                    else
                    {
                        column += -count - count;
                        while (count++)
                        {
                            *dst++ = pixelPair[0];
                            *dst++ = pixelPair[1];
                        }
                    }
                }
            }
        }
        /* Last-pixel opcode: written at lineStart[header.width - 1] when
           header.width <= bitmap->width. */
        if (lastPixel >= 0 && (unsigned int)handle->header.width <= (unsigned int)bitmap->width)
            lineStart[handle->header.width - 1] = (uint8_t)lastPixel;
        dst = &lineStart[bitmap->width];
    }
}

void __cdecl readflic_DecodeFLILC_53B4B4(struct readflic_handle *handle, struct insane_bitmap *bitmap)
{
    uint8_t *pixels;
    uint8_t *dst;
    uint8_t packetCount;
    uint8_t *lineStart;
    unsigned int line = 0;
    uint8_t skip;
    unsigned int column;
    int lineCount = 0;
    uint8_t pixel;
    int8_t count;

    pixels = (uint8_t *)bitmap->pixels;
    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &line, 2);
    /* The first-line word is sign-extended; the same variable then counts
       lines, and a negative first line fails the unsigned clip tests. */
    line = (unsigned int)(int)(int16_t)line;
    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, &lineCount, 2);
    lineCount = (int16_t)lineCount;
    /* Original behaviour: start row = pixels + firstLine * bitmap->width and
       rows advance by bitmap->width, not bitmap->stride. */
    dst = &pixels[bitmap->width * (int)line];
    while (lineCount--)
    {
        column = 0;
        lineStart = dst;
        packetCount = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
        while (packetCount--)
        {
            skip = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
            count = (int8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
            column += skip;
            dst += skip;
            if (count >= 0)
            {
                if (line >= (unsigned int)bitmap->height)
                {
                    readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, count, 1);
                }
                else if ((unsigned int)(count + column) > (unsigned int)bitmap->width)
                {
                    while (count--)
                    {
                        pixel = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
                        if (++column <= (unsigned int)bitmap->width)
                            *dst++ = pixel;
                    }
                }
                else
                {
                    readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, dst, count);
                    dst += count;
                    column += count;
                }
            }
            else
            {
                pixel = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
                if (line < (unsigned int)bitmap->height)
                {
                    if ((unsigned int)(column - count) > (unsigned int)bitmap->width)
                    {
                        while (count++)
                        {
                            if (++column > (unsigned int)bitmap->width)
                                break;
                            *dst++ = pixel;
                        }
                    }
                    else
                    {
                        column -= count;
                        while (count++)
                            *dst++ = pixel;
                    }
                }
            }
        }
        dst = &lineStart[bitmap->width];
        ++line;
    }
}

char *__cdecl readflic_DecodeFLIBlack_53B75C(struct readflic_handle *handle, struct insane_bitmap *bitmap)
{
    readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, (int)handle->chunk.size - 6, 1);
    /* Original bug: fills the whole caller bitmap, not only the FLIC
       rectangle. */
    return bitmap_Fill_52EDE0(bitmap, 0);
}

void __cdecl readflic_DecodeFLIBRUN_53B794(struct readflic_handle *handle, struct insane_bitmap *bitmap)
{
    uint8_t *dst;
    uint8_t *lineStart;
    unsigned int line;
    int column;
    uint8_t literalPixel;
    uint8_t runPixel;
    int8_t count;

    /* Original behaviour: rows advance by bitmap->width, not bitmap->stride. */
    dst = (uint8_t *)bitmap->pixels;
    for (line = 0; (int)line < handle->header.height; ++line)
    {
        lineStart = dst;
        /* The per-line packet-count byte is skipped; the line ends when the
           column reaches header.width. */
        readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, 1, 1);
        column = 0;
        while (column < handle->header.width)
        {
            count = (int8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
            if (count >= 0)
            {
                runPixel = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
                if (line >= (unsigned int)bitmap->height)
                {
                    column += count;
                }
                else if ((unsigned int)(count + column) > (unsigned int)bitmap->width)
                {
                    while (count--)
                    {
                        if ((unsigned int)++column <= (unsigned int)bitmap->width)
                            *dst++ = runPixel;
                    }
                }
                else
                {
                    column += count;
                    while (count--)
                        *dst++ = runPixel;
                }
            }
            else if (line >= (unsigned int)bitmap->height)
            {
                readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, -count, 1);
                column -= count;
            }
            else if ((unsigned int)(column - count) > (unsigned int)bitmap->width)
            {
                while (count++)
                {
                    literalPixel = (uint8_t)readflic_FileService_6C5404->GetChar_51D56D(handle->fileHandle);
                    if ((unsigned int)++column <= (unsigned int)bitmap->width)
                        *dst++ = literalPixel;
                }
            }
            else
            {
                readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, dst, -count);
                dst -= count;
                column -= count;
            }
        }
        dst = &lineStart[bitmap->width];
    }
}

void __cdecl readflic_DecodeFLICopy_53B9C6(struct readflic_handle *handle, struct insane_bitmap *bitmap)
{
    uint8_t *dst;
    int line;

    /* Original behaviour: rows advance by bitmap->width, not bitmap->stride. */
    dst = (uint8_t *)bitmap->pixels;
    for (line = 0; line < handle->header.height; ++line)
    {
        if ((unsigned int)line >= (unsigned int)bitmap->height)
        {
            readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, handle->header.width, 1);
        }
        else if ((unsigned int)bitmap->width < (unsigned int)handle->header.width)
        {
            readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, dst, bitmap->width);
            readflic_FileService_6C5404->Seek_51D3DA(handle->fileHandle, handle->header.width - bitmap->width, 1);
        }
        else
        {
            readflic_FileService_6C5404->Read_51D38D(handle->fileHandle, dst, handle->header.width);
        }
        dst += bitmap->width;
    }
}

int __cdecl readflic_OpenAndGetFrame_53BAAF(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                            char *filename)
{
    int status;
    struct readflic_handle *outHandle;

    status = readflic_Open_53A82F(&outHandle, filename);
    if (!status)
    {
        status = readflic_GetFrame_53ABAA(outHandle, bitmap, palette);
        readflic_Close_53AADF(&outHandle);
    }
    return status;
}
