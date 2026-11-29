/**
 * @file blocky16.c
 * @brief BLOCKY16 -- Factor 5's "Block16-Tile" motion-compensated block
 *        video codec. The whole module: the LecShare service registration,
 *        the lifecycle path (Init / Shutdown / Startup / Cleanup), the
 *        FLOBDEC codec service vtable functions (GetInfo / GetCodecId /
 *        GetFlags / Reset / Setup / Decode / GetFrameInfo / Configure), the
 *        triple-buffer decode-state allocator (AllocState / FreeState), the
 *        table builders (InitTables / BuildMotionTables / BuildColorLut), the
 *        frame decoder with its block-type decoders, and the register-pinned
 *        motion-tile kernels DecodeTile / DecodeTile4x4 / DecodeTile2x2.
 *
 * Original source file: D_bloc16.c (F:\\btm\\INSANE\\source\\FLOBJECT)
 */

#include <stdarg.h>     /* va_list (faithful equivalent of the raw stack walk). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>     /* memset (substitutes memset_lib_550B60). */

#include "blocky16/blocky16.h"
#include "insane/bitmap.h"  /* bitmap_BlitRow_52F592 / FillScanline / BlitDefault. */
#include "pageres/rle.h"     /* rle_DecodeBytes_550B80 (codec type 5), rle_Init/ReadByte/Finish (codec type 8). */

/* ------------------------------------------------------------------ */
/*  String-literal constants (D_bloc16.c .rdata).                      */
/* ------------------------------------------------------------------ */

static char       LECMODULE_INSANE_BLOCKY16_FLOBDEC_635A34[] = "LECMODULE=insane_blocky16_flobdec";
static char       FLOBDEC_INSANE_BLOCKY16_635A58[]           = "FLOBDEC=insane_blocky16";
static char       FLOBDEC_INSANE_BLOCKY16_635A70[]           = "FLOBDEC=insane_blocky16";
static char       LECMODULE_INSANE_BLOCKY16_FLOBDEC_635A88[] = "LECMODULE=insane_blocky16_flobdec"; /* writable: UnregisterService strips in place */
static const char BITMAP_CLEAR_635AAC[]                      = "BITMAP.clear";
static const char MEMORY_WORKSPACE_635ABC[]                  = "MEMORY.workspace";
static const char FLOBDEC_BLOCKY16_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_635AD0[] =
    "FlobDec-Blocky16 Module: Cannot allocate bitmap services.";
static const char FLOBDEC_BLOCKY16_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_635B0C[] =
    "FlobDec-Blocky16 Module: Cannot allocate memory services.";
static char BLOCKY16_TILE_635B48[]                          = "Blocky16-Tile";
static char DECOMPRESSES_A_BLOCK16_TILE_VIDEO_FRAME_635B58[] =
    "Decompresses a block16-tile video frame.";
static char THIS_MODULE_DECOMPRESSES_THE_BLOCK16_TILE_635B84[] =
    "This module decompresses the block16-tile compressed animations used in Outlaws, "
    "Monkey Island III, and Shadows of the Empire PC. Images are deltad, so they must be "
    "decompressed sequentially from frame 0.";
static const char D_BLOC16_C_635C54[] = "F:\\btm\\INSANE\\source\\FLOBJECT\\D_bloc16.c";
static const char D_BLOC16_C_635C80[] = "F:\\btm\\INSANE\\source\\FLOBJECT\\D_bloc16.c";

/* ------------------------------------------------------------------ */
/*  Forward declarations (internal functions).                         */
/* ------------------------------------------------------------------ */

static int blocky16_Stub_52CAAA(void);

/* Frame decoder + motion-tile frame driver. */
static int blocky16_DecodeFrame_52D756(struct insane_bitmap *dstBitmap,
                                       struct rect_xywh *clipRect, int x, int y,
                                       unsigned short *blitPalette,
                                       struct blocky16_frame_header *frameHeader, char flags);
void  __cdecl blocky16_DecodeType2_52E351(uint32_t *dst, uint8_t *src, int prevFrameOfs,
                                          int olderFrameOfs, int width, int16_t *motionTable,
                                          int16_t *solidColors, int height, int unusedRowSkip,
                                          uint8_t *tableSmall, struct blocky16_big_entry *tableBig,
                                          int16_t *palette);

/* Register-pinned tile kernels.
 *
 * The original (__usercall) threads three machine registers across the
 * whole tile recursion --
 *   - ebp = @c pitch, the per-pixel-row byte stride (2 * width);
 *   - edi = @c dst,   the destination byte cursor (the binary advances it in
 *           bytes: +16 per 8x8-tile column, +NextLine per tile row);
 *   - esi = @c psrc,  the compressed opcode-byte cursor. It is SHARED and
 *           continuously advanced: every opcode consumes a per-opcode,
 *           per-tile-level number of bytes (esi += N in the disassembly), and
 *           the 0xFF subdivide threads the same esi down through its children.
 * `dst` is therefore a plain byte pointer (two packed 16bpp pixels per dword),
 * and `psrc` is a pointer-to-cursor so each kernel can advance the shared
 * source position exactly as the register-threaded original does. The
 * @c @<al> return is never consumed; the kernels return void. */
static void blocky16_DecodeTile_52E40E(int pitch, uint8_t *dst, uint8_t **psrc);
static void blocky16_DecodeTile4x4_52E7A3(int pitch, uint8_t *dst, uint8_t **psrc);
static void blocky16_DecodeTile2x2_52E967(int pitch, uint8_t *dst, uint8_t **psrc);

/* ------------------------------------------------------------------ */
/*  Module vtables.                                                    */
/* ------------------------------------------------------------------ */

/** Original: blocky16_ModuleVtable (D_bloc16.c @ 0x635500). */
struct lec_module_vtable blocky16_ModuleVtable_635500 = {
    &blocky16_Init_52C5A0,
    &blocky16_Shutdown_52C68E,
    &blocky16_Startup_52C6B4,
    &blocky16_Cleanup_52C731,
};

/** Original: blocky16_FlobdecVtable (D_bloc16.c @ 0x635510). */
struct blocky16_flobdec_vtable blocky16_FlobdecVtable_635510 = {
    &blocky16_GetInfo_52C75F,
    &blocky16_GetCodecId_52C79B,
    &blocky16_GetFlags_52C7A5,
    &blocky16_Reset_52C7AC,
    &blocky16_Setup_52C7B6,
    &blocky16_Decode_52CA81,
    &blocky16_Stub_52CAAA,
    &blocky16_GetFrameInfo_52CAB2,
};

/* ------------------------------------------------------------------ */
/*  Motion-vector codebook: 255 (dx,dy) pairs (0x3FC bytes, ends at    */
/*  0x63592C). Pair 0 and pairs 252..254 are (0,0).                    */
/* ------------------------------------------------------------------ */

/** Original: blocky16_MotionVectors (D_bloc16.c @ 0x635530). */
int16_t blocky16_MotionVectors_635530[255][2] = {
    {  0,   0}, { -1, -43}, {  6, -43}, { -9, -42}, { 13, -41}, {-16, -40},
    { 19, -39}, {-23, -36}, { 26, -34}, { -2, -33}, {  4, -33}, {-29, -32},
    { -9, -32}, { 11, -31}, {-16, -29}, { 32, -29}, { 18, -28}, {-34, -26},
    {-22, -25}, { -1, -25}, {  3, -25}, { -7, -24}, {  8, -24}, { 24, -23},
    { 36, -23}, {-12, -22}, { 13, -21}, {-38, -20}, {  0, -20}, {-27, -19},
    { -4, -19}, {  4, -19}, {-17, -18}, { -8, -17}, {  8, -17}, { 18, -17},
    { 28, -17}, { 39, -17}, {-12, -15}, { 12, -15}, {-21, -14}, { -1, -14},
    {  1, -14}, {-41, -13}, { -5, -13}, {  5, -13}, { 21, -13}, {-31, -12},
    {-15, -11}, { -8, -11}, {  8, -11}, { 15, -11}, { -2, -10}, {  1, -10},
    { 31, -10}, {-23,  -9}, {-11,  -9}, { -5,  -9}, {  4,  -9}, { 11,  -9},
    { 42,  -9}, {  6,  -8}, { 24,  -8}, {-18,  -7}, { -7,  -7}, { -3,  -7},
    { -1,  -7}, {  2,  -7}, { 18,  -7}, {-43,  -6}, {-13,  -6}, { -4,  -6},
    {  4,  -6}, {  8,  -6}, {-33,  -5}, { -9,  -5}, { -2,  -5}, {  0,  -5},
    {  2,  -5}, {  5,  -5}, { 13,  -5}, {-25,  -4}, { -6,  -4}, { -3,  -4},
    {  3,  -4}, {  9,  -4}, {-19,  -3}, { -7,  -3}, { -4,  -3}, { -2,  -3},
    { -1,  -3}, {  0,  -3}, {  1,  -3}, {  2,  -3}, {  4,  -3}, {  6,  -3},
    { 33,  -3}, {-14,  -2}, {-10,  -2}, { -5,  -2}, { -3,  -2}, { -2,  -2},
    { -1,  -2}, {  0,  -2}, {  1,  -2}, {  2,  -2}, {  3,  -2}, {  5,  -2},
    {  7,  -2}, { 14,  -2}, { 19,  -2}, { 25,  -2}, { 43,  -2}, { -7,  -1},
    { -3,  -1}, { -2,  -1}, { -1,  -1}, {  0,  -1}, {  1,  -1}, {  2,  -1},
    {  3,  -1}, { 10,  -1}, { -5,   0}, { -3,   0}, { -2,   0}, { -1,   0},
    {  1,   0}, {  2,   0}, {  3,   0}, {  5,   0}, {  7,   0}, {-10,   1},
    { -7,   1}, { -3,   1}, { -2,   1}, { -1,   1}, {  0,   1}, {  1,   1},
    {  2,   1}, {  3,   1}, {-43,   2}, {-25,   2}, {-19,   2}, {-14,   2},
    { -5,   2}, { -3,   2}, { -2,   2}, { -1,   2}, {  0,   2}, {  1,   2},
    {  2,   2}, {  3,   2}, {  5,   2}, {  7,   2}, { 10,   2}, { 14,   2},
    {-33,   3}, { -6,   3}, { -4,   3}, { -2,   3}, { -1,   3}, {  0,   3},
    {  1,   3}, {  2,   3}, {  4,   3}, { 19,   3}, { -9,   4}, { -3,   4},
    {  3,   4}, {  7,   4}, { 25,   4}, {-13,   5}, { -5,   5}, { -2,   5},
    {  0,   5}, {  2,   5}, {  5,   5}, {  9,   5}, { 33,   5}, { -8,   6},
    { -4,   6}, {  4,   6}, { 13,   6}, { 43,   6}, {-18,   7}, { -2,   7},
    {  0,   7}, {  2,   7}, {  7,   7}, { 18,   7}, {-24,   8}, { -6,   8},
    {-42,   9}, {-11,   9}, { -4,   9}, {  5,   9}, { 11,   9}, { 23,   9},
    {-31,  10}, { -1,  10}, {  2,  10}, {-15,  11}, { -8,  11}, {  8,  11},
    { 15,  11}, { 31,  12}, {-21,  13}, { -5,  13}, {  5,  13}, { 41,  13},
    { -1,  14}, {  1,  14}, { 21,  14}, {-12,  15}, { 12,  15}, {-39,  17},
    {-28,  17}, {-18,  17}, { -8,  17}, {  8,  17}, { 17,  18}, { -4,  19},
    {  0,  19}, {  4,  19}, { 27,  19}, { 38,  20}, {-13,  21}, { 12,  22},
    {-36,  23}, {-24,  23}, { -8,  24}, {  7,  24}, { -3,  25}, {  1,  25},
    { 22,  25}, { 34,  26}, {-18,  28}, {-32,  29}, { 16,  29}, {-11,  31},
    {  9,  32}, { 29,  32}, { -4,  33}, {  2,  33}, {-26,  34}, { 23,  36},
    {-19,  39}, { 16,  40}, {-13,  41}, {  9,  42}, { -6,  43}, {  1,  43},
    {  0,   0}, {  0,   0}, {  0,   0}
};

/* ------------------------------------------------------------------ */
/*  State globals.                                                    */
/*                                                                    */
/*  BSS storage, zeroed at load. Init writes Share/Config before any  */
/*  consumer runs.                                                    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *blocky16_MemoryService_6B9E40;
struct insane_bitmap_vtable  *blocky16_BitmapService_6B9E44;
struct lec_share             *blocky16_Share_6B9E48;
void                         *blocky16_Config_6B9E4C;

/** Blit callback set via Configure cmd 1 (NULL -> bitmap_BlitDefault_52EAA7). */
static blocky16_blit_func blocky16_BlitFunc_6B9E50;
/** Frame bitmap handed to the last blit (Configure cmd 3 returns it). */
static struct insane_bitmap *blocky16_LastDecodedBitmap_6B9E54;
static char *blocky16_dst_6B9E58;
/** 64K-entry (128 KB) 16bpp colour-conversion LUT from MEMORY.workspace. */
static uint16_t *blocky16_ColorLut_6B9E5C;
static int   blocky16_CachedRShift_6B9E60;
static int   blocky16_CachedGShift_6B9E64;
static int   blocky16_CachedBShift_6B9E68;
static int   blocky16_Format_6B9E6C;

static struct insane_bitmap *blocky16_Bitmap_6B9E70;
static struct insane_bitmap *blocky16_BackBuf1_6B9E74;
static struct insane_bitmap *blocky16_BackBuf2_6B9E78;
static int   blocky16_FrameSize_6B9E7C;
static char *blocky16_OutputPtr_6B9E80;
static char  blocky16_EmptyString_6B9E84[4];

/** Previous decoded frame sequence number. Original @ 0x635A30. */
static int blocky16_PrevSeqNb_635A30 = -1;

/* The three rotating frame buffers (ping-ponged by swapMode). DeltaBuf0
 * is the "two-frames-ago" reference, DeltaBuf1 the "previous" reference,
 * and blocky16_dst the current write target. AllocState seeds them with
 * the output bitmap + the two back buffers' pixel pointers. */
static char *blocky16_DeltaBuf0_7086C0;
static char *blocky16_DeltaBuf1_720AE0;

/* DecodeType2 / tile-kernel shared context (BSS). DecodeType2 stores the
 * per-frame context here; the tile kernels read it. */
static int  blocky16_NextLine_708694;
static int16_t *blocky16_MotionTablePtr_708698;
static struct blocky16_big_entry *blocky16_TableBigPtr_70869C;
/** frameHeader->solidColors - 0xF9 elements: indexed by opcode 0xF9..0xFC. */
static int16_t *blocky16_SolidColorsPtr_7086A0;
static int  blocky16_Offset1_7086A4;
static uint8_t blocky16_BlocksHeight_7086A8;
static uint8_t blocky16_BlocksLeft_7086A9;
/** Frame width in pixels; written by DecodeType2, never read. */
static int  blocky16_Width_7086AC;
static uint8_t blocky16_BlocksWidth_7086B0;
static int  blocky16_Offset2_7086B4;
static int16_t *blocky16_PalettePtr_7086B8;
static uint8_t *blocky16_TableSmallPtr_7086BC;

/* ------------------------------------------------------------------ */
/*  Partition edge points (.rdata).                                    */
/*                                                                    */
/*  Four 16-entry lists of the perimeter points a partition line runs  */
/*  between: X = column, Y = row, for the 4x4 (Small) and 8x8 (Big)    */
/*  tiles. InitTables walks every (pointA, pointB) pair.               */
/* ------------------------------------------------------------------ */

/** Original: blocky16_SmallEdgeX (D_bloc16.c @ 0x635930). */
static const int blocky16_SmallEdgeX_635930[16] =
    { 0, 1, 2, 3, 3, 3, 3, 2, 1, 0, 0, 0, 1, 2, 2, 1 };
/** Original: blocky16_SmallEdgeY (D_bloc16.c @ 0x635970). */
static const int blocky16_SmallEdgeY_635970[16] =
    { 0, 0, 0, 0, 1, 2, 3, 3, 3, 3, 2, 1, 1, 1, 2, 2 };
/** Original: blocky16_BigEdgeX (D_bloc16.c @ 0x6359B0). */
static const int blocky16_BigEdgeX_6359B0[16] =
    { 0, 2, 5, 7, 7, 7, 7, 7, 7, 5, 2, 0, 0, 0, 0, 0 };
/** Original: blocky16_BigEdgeY (D_bloc16.c @ 0x6359F0). */
static const int blocky16_BigEdgeY_6359F0[16] =
    { 0, 0, 0, 0, 1, 3, 4, 6, 7, 7, 7, 7, 6, 4, 3, 1 };

/* ------------------------------------------------------------------ */
/*  Runtime tables (BSS, zeroed at load).                             */
/* ------------------------------------------------------------------ */

/** Original: blocky16_LastTableWidth (D_bloc16.c @ 0x63592C). */
static int blocky16_LastTableWidth_63592C = -1;

/** Original: blocky16_TableSmall (D_bloc16.c @ 0x720B00, 0x8000 bytes). */
struct blocky16_small_entry blocky16_TableSmall_720B00[256];
_Static_assert(sizeof(blocky16_TableSmall_720B00) == 0x8000,
               "blocky16_TableSmall_720B00 spans 0x720B00..0x728B00");
_Static_assert(sizeof(blocky16_MotionVectors_635530) == 0x3FC,
               "blocky16_MotionVectors_635530 spans 0x635530..0x63592C");
/** Original: blocky16_BigInsideOfs (D_bloc16.c @ 0x7086E0). */
struct blocky16_big_entry blocky16_BigInsideOfs_7086E0[256];
/** Original: blocky16_Table (D_bloc16.c @ 0x728B00). */
int16_t blocky16_Table_728B00[256];

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl blocky16_Init_52C5A0(struct lec_share *share, void *config)
{
    blocky16_Share_6B9E48 = share;
    blocky16_Config_6B9E4C = config;
    share->RegisterService_50BB16(LECMODULE_INSANE_BLOCKY16_FLOBDEC_635A34, &blocky16_ModuleVtable_635500);
    blocky16_Share_6B9E48->RegisterService_50BB16((char *)FLOBDEC_INSANE_BLOCKY16_635A58, &blocky16_FlobdecVtable_635510);
    return 0;
}

int __cdecl blocky16_Configure_52C5E1(int cmd, ...)
{
    va_list ap;

    va_start(ap, cmd);
    while (cmd)
    {
        void *value = va_arg(ap, void *);
        switch (cmd)
        {
            case 1:
                blocky16_BlitFunc_6B9E50 = (blocky16_blit_func)value;
                break;
            case 2:
                *(blocky16_blit_func *)value = blocky16_BlitFunc_6B9E50;
                break;
            case 3:
                *(struct insane_bitmap **)value = blocky16_LastDecodedBitmap_6B9E54;
                break;
            default:
                va_end(ap);
                return -1;
        }
        cmd = va_arg(ap, int);
    }
    va_end(ap);
    return 0;
}

int __cdecl blocky16_Shutdown_52C68E(void)
{
    blocky16_Share_6B9E48->UnregisterService_50BBDE(FLOBDEC_INSANE_BLOCKY16_635A70);
    return blocky16_Share_6B9E48->UnregisterService_50BBDE(LECMODULE_INSANE_BLOCKY16_FLOBDEC_635A88);
}

int __cdecl blocky16_Startup_52C6B4(void)
{
    blocky16_BitmapService_6B9E44 =
        (struct insane_bitmap_vtable *)blocky16_Share_6B9E48->GetService_50BC78(BITMAP_CLEAR_635AAC, blocky16_Config_6B9E4C);
    blocky16_MemoryService_6B9E40 =
        (struct memory_buffers_vtable *)blocky16_Share_6B9E48->GetService_50BC78(MEMORY_WORKSPACE_635ABC, blocky16_Config_6B9E4C);
    if (blocky16_BitmapService_6B9E44)
    {
        if (blocky16_MemoryService_6B9E40)
        {
            return 0;
        }
        else
        {
            blocky16_Share_6B9E48->Printf_50C66C(FLOBDEC_BLOCKY16_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_635B0C);
            return -1;
        }
    }
    else
    {
        blocky16_Share_6B9E48->Printf_50C66C(FLOBDEC_BLOCKY16_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_635AD0);
        return -1;
    }
}

void __cdecl blocky16_Cleanup_52C731(void)
{
    blocky16_Reset_52C7AC();
    blocky16_Share_6B9E48->ReleaseService_50BDBD(blocky16_BitmapService_6B9E44);
    blocky16_Share_6B9E48->ReleaseService_50BDBD(blocky16_MemoryService_6B9E40);
}

/* ------------------------------------------------------------------ */
/*  FLOBDEC codec service vtable slots.                                */
/* ------------------------------------------------------------------ */

char *__cdecl blocky16_GetInfo_52C75F(int query)
{
    switch (query)
    {
        case 0:
            return BLOCKY16_TILE_635B48;
        case 1:
            return DECOMPRESSES_A_BLOCK16_TILE_VIDEO_FRAME_635B58;
        case 2:
            return THIS_MODULE_DECOMPRESSES_THE_BLOCK16_TILE_635B84;
    }
    return blocky16_EmptyString_6B9E84;
}

int __cdecl blocky16_GetCodecId_52C79B(void)
{
    return 'Bl16';
}

int __cdecl blocky16_GetFlags_52C7A5(void)
{
    return 0;
}

void __cdecl blocky16_Reset_52C7AC(void)
{
    blocky16_FreeState_52C9E3();
}

int __cdecl blocky16_Setup_52C7B6(int16_t *params)
{
    unsigned int height;
    int          width;

    width = params[1];
    height = ((unsigned int)params[2] + 7) & 0xFFFFFFF8u;
    if (params[3] != blocky16_Format_6B9E6C
        || !blocky16_Bitmap_6B9E70
        || width != blocky16_Bitmap_6B9E70->width
        || (int)height != blocky16_Bitmap_6B9E70->height)
    {
        blocky16_FreeState_52C9E3();
        blocky16_AllocState_52C839(width, (int)height, params[3]);
    }
    return 0;
}

int __cdecl blocky16_GetFrameInfo_52CAB2(int16_t *frameHeader, int query,
                                         int *outField0, int *outField4,
                                         int *outWidth, int *outHeight)
{
    if (query != 256)
        return -1;
    if (outField0)
        *outField0 = *frameHeader;
    if (outField4)
        *outField4 = frameHeader[2];
    if (outWidth)
        *outWidth = frameHeader[4];
    if (outHeight)
        *outHeight = frameHeader[6];
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Decode state.                                                      */
/* ------------------------------------------------------------------ */

int __cdecl blocky16_AllocState_52C839(int width, int height, int format)
{
    int result;

    blocky16_FrameSize_6B9E7C = height * width;
    blocky16_InitTables_52CD87(4);
    blocky16_InitTables_52CD87(8);
    blocky16_CachedRShift_6B9E60 = 0;
    blocky16_CachedGShift_6B9E64 = 0;
    blocky16_CachedBShift_6B9E68 = 0;
    result = blocky16_BitmapService_6B9E44->Create_50D2C7(&blocky16_Bitmap_6B9E70, width, height, format);
    if (!result)
    {
        result = blocky16_BitmapService_6B9E44->Create_50D2C7(&blocky16_BackBuf1_6B9E74, width, height, format);
        if (!result)
        {
            result = blocky16_BitmapService_6B9E44->Create_50D2C7(&blocky16_BackBuf2_6B9E78, width, height, format);
            if (!result)
            {
                blocky16_Format_6B9E6C = format;
                blocky16_DeltaBuf0_7086C0 = (char *)blocky16_Bitmap_6B9E70->pixels;
                blocky16_DeltaBuf1_720AE0 = (char *)blocky16_BackBuf1_6B9E74->pixels;
                blocky16_dst_6B9E58 = (char *)blocky16_BackBuf2_6B9E78->pixels;
                memset(blocky16_DeltaBuf0_7086C0, 0, (size_t)(2 * blocky16_FrameSize_6B9E7C));
                memset(blocky16_DeltaBuf1_720AE0, 0, (size_t)(2 * blocky16_FrameSize_6B9E7C));
                memset(blocky16_dst_6B9E58, 0, (size_t)(2 * blocky16_FrameSize_6B9E7C));
                blocky16_ColorLut_6B9E5C = (uint16_t *)blocky16_MemoryService_6B9E40->Alloc_55032D(0x20000, D_BLOC16_C_635C54, 328);
                result = (blocky16_ColorLut_6B9E5C != NULL) - 1;
                if (blocky16_ColorLut_6B9E5C != NULL)
                    return 0;
                blocky16_BitmapService_6B9E44->Free_50DAE8(&blocky16_BackBuf2_6B9E78);
            }
            blocky16_BitmapService_6B9E44->Free_50DAE8(&blocky16_BackBuf1_6B9E74);
        }
        blocky16_BitmapService_6B9E44->Free_50DAE8(&blocky16_Bitmap_6B9E70);
    }
    return result;
}

void __cdecl blocky16_FreeState_52C9E3(void)
{
    if (blocky16_Bitmap_6B9E70)
        blocky16_BitmapService_6B9E44->Free_50DAE8(&blocky16_Bitmap_6B9E70);
    if (blocky16_BackBuf1_6B9E74)
        blocky16_BitmapService_6B9E44->Free_50DAE8(&blocky16_BackBuf1_6B9E74);
    if (blocky16_BackBuf2_6B9E78)
        blocky16_BitmapService_6B9E44->Free_50DAE8(&blocky16_BackBuf2_6B9E78);
    if (blocky16_ColorLut_6B9E5C)
    {
        blocky16_MemoryService_6B9E40->Free_550477(blocky16_ColorLut_6B9E5C, D_BLOC16_C_635C80, 352);
        blocky16_ColorLut_6B9E5C = NULL;
    }
    blocky16_LastDecodedBitmap_6B9E54 = NULL;
    blocky16_FrameSize_6B9E7C = 0;
}

/** @brief FLOBDEC slot +0x18: always returns -1. Original: D_bloc16.c */
static int blocky16_Stub_52CAAA(void)
{
    return -1;
}

int __cdecl blocky16_Decode_52CA81(struct insane_bitmap *dstBitmap,
                                   struct rect_xywh *clipRect,
                                   int dstX, int dstY,
                                   unsigned int *palette,
                                   struct blocky16_frame_header *frameHeader,
                                   int blockSize, char flags)
{
    (void)blockSize;
    return blocky16_DecodeFrame_52D756(dstBitmap, clipRect, dstX, dstY,
                                       (unsigned short *)palette, frameHeader, flags);
}

/* ================================================================== */
/*  Frame decode driver + block-type decoders                          */
/* ================================================================== */

uint16_t __cdecl blocky16_InterpolatePixel_52E0D2(uint16_t pixel1, uint16_t pixel2)
{
    return (uint16_t)((((pixel1 & 0x1Fu) + (pixel2 & 0x1Fu)) >> 1)
                    | ((((pixel1 & 0x7E0u) + (pixel2 & 0x7E0u)) >> 1) & 0x7E0u)
                    | ((((pixel1 & 0xF800u) + (pixel2 & 0xF800u)) >> 1) & 0xF800u));
}

void __cdecl blocky16_DecodeType1_52DF63(uint16_t *dst, uint16_t *src, int width, int height)
{
    uint32_t     *pairPtr;
    uint16_t     *evenRowPtr;
    int           oddRowsLeft;
    int           evenRowsLeft;
    int           pairsLeft;
    int           pixelsLeft;
    unsigned int  pixel1;
    unsigned int  pixel2;

    pairPtr = (uint32_t *)((char *)dst + 2 * width);
    for (oddRowsLeft = height; oddRowsLeft > 0; oddRowsLeft -= 2)
    {
        pixel2 = *src++;
        *pairPtr++ = (pixel2 << 16) | pixel2;
        for (pairsLeft = width - 2; pairsLeft > 0; pairsLeft -= 2)
        {
            pixel1 = pixel2;
            pixel2 = *src++;
            *pairPtr++ = (pixel2 << 16)
                       | blocky16_InterpolatePixel_52E0D2((uint16_t)pixel1, (uint16_t)pixel2);
        }
        /* lea edx,[ecx+eax*2] @52E026: skip the even row below, 2*width BYTES. */
        pairPtr = (uint32_t *)((char *)pairPtr + 2 * width);
    }
    memcpy(dst, (char *)dst + 2 * width, (size_t)(2 * width));
    evenRowPtr = (uint16_t *)((char *)dst + 2 * width + 2 * width);
    for (evenRowsLeft = height - 2; evenRowsLeft > 0; evenRowsLeft -= 2)
    {
        pixelsLeft = width;
        while (pixelsLeft--)
        {
            *evenRowPtr = blocky16_InterpolatePixel_52E0D2(evenRowPtr[width], evenRowPtr[-width]);
            ++evenRowPtr;
        }
        evenRowPtr = (uint16_t *)((char *)evenRowPtr + 2 * width);
    }
}

void __cdecl blocky16_DecodeType7_52E146(uint16_t *dst, uint8_t *src, int width, int height,
                                         uint16_t *palette)
{
    uint32_t     *pairPtr;
    uint16_t     *evenRowPtr;
    int           oddRowsLeft;
    int           evenRowsLeft;
    int           pairsLeft;
    int           pixelsLeft;
    unsigned int  pixel1;
    unsigned int  pixel2;

    pairPtr = (uint32_t *)((char *)dst + 2 * width);
    for (oddRowsLeft = height; oddRowsLeft > 0; oddRowsLeft -= 2)
    {
        pixel2 = palette[*src++];
        *pairPtr++ = (pixel2 << 16) | pixel2;
        for (pairsLeft = width - 2; pairsLeft > 0; pairsLeft -= 2)
        {
            pixel1 = pixel2;
            pixel2 = palette[*src++];
            *pairPtr++ = (pixel2 << 16)
                       | blocky16_InterpolatePixel_52E0D2((uint16_t)pixel1, (uint16_t)pixel2);
        }
        /* lea eax,[edx+ecx*2] @52E219: skip the even row below, 2*width BYTES. */
        pairPtr = (uint32_t *)((char *)pairPtr + 2 * width);
    }
    memcpy(dst, (char *)dst + 2 * width, (size_t)(2 * width));
    evenRowPtr = (uint16_t *)((char *)dst + 2 * width + 2 * width);
    for (evenRowsLeft = height - 2; evenRowsLeft > 0; evenRowsLeft -= 2)
    {
        pixelsLeft = width;
        while (pixelsLeft--)
        {
            *evenRowPtr = blocky16_InterpolatePixel_52E0D2(evenRowPtr[width], evenRowPtr[-width]);
            ++evenRowPtr;
        }
        evenRowPtr = (uint16_t *)((char *)evenRowPtr + 2 * width);
    }
}

/** @brief Codec 2: decode a motion-delta frame as a grid of 8x8 tiles (see blocky16_DecodeTile_52E40E).
 *  Original: D_bloc16.c */
void __cdecl blocky16_DecodeType2_52E351(uint32_t *dst, uint8_t *src, int prevFrameOfs,
                                         int olderFrameOfs, int width, int16_t *motionTable,
                                         int16_t *solidColors, int height, int unusedRowSkip,
                                         uint8_t *tableSmall, struct blocky16_big_entry *tableBig,
                                         int16_t *palette)
{
    uint8_t *dstCursor = (uint8_t *)dst;   /* edi: destination byte cursor */
    uint8_t *srcCursor = src;              /* esi: shared opcode-stream cursor */

    (void)unusedRowSkip;
    blocky16_Offset1_7086A4 = 2 * prevFrameOfs;
    blocky16_Offset2_7086B4 = 2 * olderFrameOfs;
    blocky16_Width_7086AC = width;
    blocky16_MotionTablePtr_708698 = motionTable;
    /* sub eax,0F9h twice: solidColors - 0xF9 elements, so the opcode value
     * itself (0xF9..0xFC) indexes the four solid colours. */
    blocky16_SolidColorsPtr_7086A0 = (int16_t *)((uintptr_t)solidColors - 2u * 0xF9u);
    blocky16_TableSmallPtr_7086BC = tableSmall;
    blocky16_TableBigPtr_70869C = tableBig;
    blocky16_PalettePtr_7086B8 = palette;
    /* shr: unsigned shift, low byte stored. */
    blocky16_BlocksHeight_7086A8 = (uint8_t)((unsigned int)(height + 7) >> 3);
    blocky16_BlocksWidth_7086B0 = (uint8_t)((unsigned int)(width + 7) >> 3);
    blocky16_NextLine_708694 = ((2 * width) << 3) - 2 * width;
    do
    {
        blocky16_BlocksLeft_7086A9 = blocky16_BlocksWidth_7086B0;
        do
        {
            blocky16_DecodeTile_52E40E(2 * width, dstCursor, &srcCursor);
            dstCursor += 16;
            --blocky16_BlocksLeft_7086A9;
        }
        while (blocky16_BlocksLeft_7086A9);
        dstCursor += blocky16_NextLine_708694;
        --blocky16_BlocksHeight_7086A8;
    }
    while (blocky16_BlocksHeight_7086A8);
}

/** @brief Core frame decoder: dispatches on codecType 0..8, blits, rotates the buffers per swapMode.
 *  Quirk: returns 0 where the original returns an uninitialised value when nothing is blitted.
 *  Original: D_bloc16.c */
static int blocky16_DecodeFrame_52D756(struct insane_bitmap *dstBitmap,
                                       struct rect_xywh *clipRect, int x, int y,
                                       unsigned short *blitPalette,
                                       struct blocky16_frame_header *frameHeader, char flags)
{
    int       format;
    char     *oldDeltaBuf0;
    char     *tmpBuf;
    uint16_t *writePtr8;
    int       pixelCount8;
    uint16_t *writePtr;
    uint8_t  *readPtr;
    int       pixelCount;
    int       blitResult = 0;
    int      *convTable;
    char     *gfxData;
    int       height;
    int       width;
    int       offset1;
    int       offset2;

    gfxData = (char *)frameHeader->gfxData;
    width = frameHeader->width;
    height = frameHeader->height;
    if (!blocky16_Bitmap_6B9E70
        || width != blocky16_Bitmap_6B9E70->width
        || (int)((height + 7) & 0xFFFFFFF8u) != blocky16_Bitmap_6B9E70->height)
    {
        blocky16_FreeState_52C9E3();
        if (frameHeader->pixelFormat)
            format = frameHeader->pixelFormat;
        else
            format = 8;
        /* add eax,7 / and al,0F8h @52D7DE: only AL is masked, so bits 8..31
         * of height+7 survive and the result is (height + 7) & ~7. */
        blocky16_AllocState_52C839(width, (height + 7) & ~7, format);
    }
    offset1 = (int)(blocky16_DeltaBuf1_720AE0 - blocky16_dst_6B9E58) >> 1;
    offset2 = (int)(blocky16_DeltaBuf0_7086C0 - blocky16_dst_6B9E58) >> 1;
    if (dstBitmap)
        blocky16_BuildColorLut_52DE50(dstBitmap);
    if (!frameHeader->seqNb)
    {
        blocky16_BuildMotionTables_52CB19(width);
        bitmap_FillScanline_533AE0(blocky16_DeltaBuf0_7086C0, blocky16_Bitmap_6B9E70,
                                   blocky16_Bitmap_6B9E70->height * blocky16_Bitmap_6B9E70->width,
                                   (char *)frameHeader->fillColor);
        bitmap_FillScanline_533AE0(blocky16_DeltaBuf1_720AE0, blocky16_Bitmap_6B9E70,
                                   blocky16_Bitmap_6B9E70->height * blocky16_Bitmap_6B9E70->width,
                                   (char *)frameHeader->fillColor);
        blocky16_PrevSeqNb_635A30 = -1;
    }
    switch (frameHeader->codecType)
    {
        case 0:
            memcpy(blocky16_dst_6B9E58, gfxData, (size_t)(2 * height * width));
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        case 1:
            blocky16_DecodeType1_52DF63((uint16_t *)blocky16_dst_6B9E58, (uint16_t *)gfxData,
                                        width, height);
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        case 2:
            if ((flags & 4) != 0 && !frameHeader->swapMode)
            {
                blocky16_PrevSeqNb_635A30 = frameHeader->seqNb;
                return 0;
            }
            if (frameHeader->seqNb == blocky16_PrevSeqNb_635A30 + 1)
            {
                blocky16_DecodeType2_52E351(
                    (uint32_t *)blocky16_dst_6B9E58,
                    (uint8_t *)gfxData,
                    offset1,
                    offset2,
                    width,
                    blocky16_Table_728B00,
                    frameHeader->solidColors,
                    height,
                    (int)(width + 8 * width - (width & 0xFFFFFFF8u)),
                    (uint8_t *)blocky16_TableSmall_720B00,
                    blocky16_BigInsideOfs_7086E0,
                    frameHeader->palette);
                blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            }
            goto LABEL_38;
        case 3:
            if ((flags & 4) != 0 && !frameHeader->swapMode)
            {
                blocky16_PrevSeqNb_635A30 = frameHeader->seqNb;
                return 0;
            }
            memcpy(blocky16_dst_6B9E58, blocky16_DeltaBuf1_720AE0, (size_t)(2 * height * width));
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        case 4:
            if ((flags & 4) == 0 || frameHeader->swapMode)
            {
                memcpy(blocky16_dst_6B9E58, blocky16_DeltaBuf0_7086C0, (size_t)(2 * height * width));
                blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
LABEL_38:
                if (blocky16_OutputPtr_6B9E80 && dstBitmap)
                {
                    if (blocky16_CachedRShift_6B9E60 || blocky16_CachedGShift_6B9E64)
                        convTable = (int *)blocky16_ColorLut_6B9E5C;
                    else
                        convTable = NULL;
                    if (blocky16_BlitFunc_6B9E50)
                    {
                        if (blocky16_OutputPtr_6B9E80 == (char *)blocky16_Bitmap_6B9E70->pixels)
                        {
                            blocky16_LastDecodedBitmap_6B9E54 = blocky16_Bitmap_6B9E70;
                            blitResult = blocky16_BlitFunc_6B9E50(dstBitmap, clipRect, x, y,
                                                                  blocky16_Bitmap_6B9E70,
                                                                  blitPalette, convTable);
                        }
                        else if (blocky16_OutputPtr_6B9E80 == (char *)blocky16_BackBuf1_6B9E74->pixels)
                        {
                            blocky16_LastDecodedBitmap_6B9E54 = blocky16_BackBuf1_6B9E74;
                            blitResult = blocky16_BlitFunc_6B9E50(dstBitmap, clipRect, x, y,
                                                                  blocky16_BackBuf1_6B9E74,
                                                                  blitPalette, convTable);
                        }
                        else if (blocky16_OutputPtr_6B9E80 == (char *)blocky16_BackBuf2_6B9E78->pixels)
                        {
                            blocky16_LastDecodedBitmap_6B9E54 = blocky16_BackBuf2_6B9E78;
                            blitResult = blocky16_BlitFunc_6B9E50(dstBitmap, clipRect, x, y,
                                                                  blocky16_BackBuf2_6B9E78,
                                                                  blitPalette, convTable);
                        }
                    }
                    else
                    {
                        if (blocky16_OutputPtr_6B9E80 == (char *)blocky16_Bitmap_6B9E70->pixels)
                        {
                            blocky16_LastDecodedBitmap_6B9E54 = blocky16_Bitmap_6B9E70;
                            bitmap_BlitDefault_52EAA7(dstBitmap, clipRect, x, y,
                                                      blocky16_Bitmap_6B9E70, blitPalette, convTable);
                        }
                        else if (blocky16_OutputPtr_6B9E80 == (char *)blocky16_BackBuf1_6B9E74->pixels)
                        {
                            blocky16_LastDecodedBitmap_6B9E54 = blocky16_BackBuf1_6B9E74;
                            bitmap_BlitDefault_52EAA7(dstBitmap, clipRect, x, y,
                                                      blocky16_BackBuf1_6B9E74, blitPalette, convTable);
                        }
                        else if (blocky16_OutputPtr_6B9E80 == (char *)blocky16_BackBuf2_6B9E78->pixels)
                        {
                            blocky16_LastDecodedBitmap_6B9E54 = blocky16_BackBuf2_6B9E78;
                            bitmap_BlitDefault_52EAA7(dstBitmap, clipRect, x, y,
                                                      blocky16_BackBuf2_6B9E78, blitPalette, convTable);
                        }
                        blitResult = 1;
                    }
                }
                if (frameHeader->seqNb == blocky16_PrevSeqNb_635A30 + 1)
                {
                    if (frameHeader->swapMode == 1)
                    {
                        tmpBuf = blocky16_dst_6B9E58;
                        blocky16_dst_6B9E58 = blocky16_DeltaBuf1_720AE0;
                        blocky16_DeltaBuf1_720AE0 = tmpBuf;
                    }
                    else if (frameHeader->swapMode == 2)
                    {
                        oldDeltaBuf0 = blocky16_DeltaBuf0_7086C0;
                        blocky16_DeltaBuf0_7086C0 = blocky16_DeltaBuf1_720AE0;
                        blocky16_DeltaBuf1_720AE0 = blocky16_dst_6B9E58;
                        blocky16_dst_6B9E58 = oldDeltaBuf0;
                    }
                }
                blocky16_PrevSeqNb_635A30 = frameHeader->seqNb;
                return blitResult;
            }
            else
            {
                blocky16_PrevSeqNb_635A30 = frameHeader->seqNb;
                return 0;
            }
        case 5:
            rle_DecodeBytes_550B80((unsigned char *)blocky16_dst_6B9E58, (const unsigned char *)gfxData,
                                   frameHeader->decompSize);
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        case 6:
            writePtr = (uint16_t *)blocky16_dst_6B9E58;
            readPtr = frameHeader->gfxData;
            pixelCount = height * width;
            while (pixelCount--)
            {
                *writePtr = (uint16_t)frameHeader->palette[*readPtr];
                ++writePtr;
                ++readPtr;
            }
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        case 7:
            blocky16_DecodeType7_52E146((uint16_t *)blocky16_dst_6B9E58, (uint8_t *)gfxData,
                                        width, height, (uint16_t *)frameHeader->palette);
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        case 8:
            rle_Init_550BBB((const unsigned char *)gfxData);
            writePtr8 = (uint16_t *)blocky16_dst_6B9E58;
            pixelCount8 = height * width;
            while (pixelCount8--)
            {
                *writePtr8 = (uint16_t)frameHeader->palette[(unsigned char)rle_ReadByte_550BD7()];
                ++writePtr8;
            }
            rle_Finish_550BD2();
            blocky16_OutputPtr_6B9E80 = blocky16_dst_6B9E58;
            goto LABEL_38;
        default:
            goto LABEL_38;
    }
}

/* ================================================================== */
/*  Table construction                                                 */
/* ================================================================== */

void __cdecl blocky16_BuildMotionTables_52CB19(int stride)
{
    int i;
    int j;
    int smallIn;
    int smallOut;
    int bigIn;
    int bigOut;

    if (stride != blocky16_LastTableWidth_63592C)
    {
        blocky16_LastTableWidth_63592C = stride;
        for (i = 0; i < 255; ++i)
            blocky16_Table_728B00[i] = (int16_t)(blocky16_MotionVectors_635530[i][0]
                                                 + stride * blocky16_MotionVectors_635530[i][1]);
        for (j = 0; j < 256; ++j)
        {
            struct blocky16_small_entry *small = &blocky16_TableSmall_720B00[j];
            struct blocky16_big_entry   *big   = &blocky16_BigInsideOfs_7086E0[j];

            for (smallIn = 0; smallIn < small->insideCount; ++smallIn)
                small->insideOfs[smallIn] = (int16_t)((small->insideIdx[smallIn] & 3)
                                                      + stride * (small->insideIdx[smallIn] >> 2));
            for (smallOut = 0; smallOut < small->outsideCount; ++smallOut)
                small->outsideOfs[smallOut] = (int16_t)((small->outsideIdx[smallOut] & 3)
                                                        + stride * (small->outsideIdx[smallOut] >> 2));
            for (bigIn = 0; bigIn < big->insideCount; ++bigIn)
                big->insideOfs[bigIn] = (int16_t)((big->insideIdx[bigIn] & 7)
                                                  + stride * (big->insideIdx[bigIn] >> 3));
            for (bigOut = 0; bigOut < big->outsideCount; ++bigOut)
                big->outsideOfs[bigOut] = (int16_t)((big->outsideIdx[bigOut] & 7)
                                                    + stride * (big->outsideIdx[bigOut] >> 3));
        }
    }
}

void __cdecl blocky16_InitTables_52CD87(int blockSize)
{
    int v5;
    int v6;
    int v7;
    int v8;
    int v9;
    int v10;
    int v11;
    int v12;
    int v13;
    const int *v14 = NULL;
    int v15;
    int n;
    const int *v17 = NULL;
    int i;
    int j;
    int k;
    int m;
    int x;
    int mm;
    int jj;
    int y;
    int kk;
    int v27;
    int v28;
    int ii;
    int step;
    int tableSmallBig[64];
    int v32;

    v15 = 0;
    if (blockSize == 8)
    {
        v17 = blocky16_BigEdgeX_6359B0;
        v14 = blocky16_BigEdgeY_6359F0;
        for (i = 0; i < 256; ++i)
            blocky16_BigInsideOfs_7086E0[i].insideCount = 0;
        for (j = 0; j < 256; ++j)
            blocky16_BigInsideOfs_7086E0[j].outsideCount = 0;
    }
    if (blockSize == 4)
    {
        v17 = blocky16_SmallEdgeX_635930;
        v14 = blocky16_SmallEdgeY_635970;
        for (k = 0; k < 256; ++k)
            blocky16_TableSmall_720B00[k].insideCount = 0;
        for (m = 0; m < 256; ++m)
            blocky16_TableSmall_720B00[m].outsideCount = 0;
    }
    for (x = 0; x < 16; ++x)
    {
        for (n = 0; n < 16; ++n)
        {
            if (v14[x])
            {
                if (v14[x] == blockSize - 1)
                {
                    v12 = 1;
                }
                else if (v17[x])
                {
                    if (v17[x] == blockSize - 1)
                        v12 = 3;
                    else
                        v12 = 4;
                }
                else
                {
                    v12 = 2;
                }
            }
            else
            {
                v12 = 0;
            }
            if (v14[n])
            {
                if (v14[n] == blockSize - 1)
                {
                    v11 = 1;
                }
                else if (v17[n])
                {
                    if (v17[n] == blockSize - 1)
                        v11 = 3;
                    else
                        v11 = 4;
                }
                else
                {
                    v11 = 2;
                }
            }
            else
            {
                v11 = 0;
            }
            for (ii = blockSize * blockSize; ii--; tableSmallBig[ii] = 0)
                ;
            if (v17[x] - v17[n] >= 0)
                v9 = v17[x] - v17[n];
            else
                v9 = v17[n] - v17[x];
            if (v14[x] - v14[n] >= 0)
                v8 = v14[x] - v14[n];
            else
                v8 = v14[n] - v14[x];
            if (v9 <= v8)
            {
                if (v14[x] - v14[n] >= 0)
                    v5 = v14[x] - v14[n];
                else
                    v5 = v14[n] - v14[x];
                v6 = v5;
            }
            else
            {
                if (v17[x] - v17[n] >= 0)
                    v7 = v17[x] - v17[n];
                else
                    v7 = v17[n] - v17[x];
                v6 = v7;
            }
            v10 = v6 + 1;
            for (step = 0; step < v10; ++step)
            {
                if (v10 <= 1)
                {
                    v13 = v17[x];
                    v32 = v14[x];
                }
                else
                {
                    v13 = ((v6 >> 1) + (v6 - step) * v17[n] + step * v17[x]) / v6;
                    v32 = ((v6 >> 1) + (v6 - step) * v14[n] + step * v14[x]) / v6;
                }
                tableSmallBig[v13 + blockSize * v32] = 1;
                if ((v12 != 2 || v11 != 3) && (v11 != 2 || v12 != 3)
                    && (v12 || v11 == 1) && (v11 || v12 == 1))
                {
                    if ((v12 == 1 && v11) || (v11 == 1 && v12))
                    {
                        for (jj = v32; jj < blockSize; ++jj)
                            tableSmallBig[v13 + blockSize * jj] = 1;
                    }
                    else if ((v12 || v11 != 1) && (v11 || v12 != 1)
                             && (v12 != 3 || v11 == 2) && (v11 != 3 || v12 == 2))
                    {
                        if ((v12 == 2 && v11 != 3) || (v11 == 2 && v12 != 3))
                        {
                            for (kk = v13; kk >= 0; --kk)
                                tableSmallBig[kk + blockSize * v32] = 1;
                        }
                    }
                    else
                    {
                        for (y = v13; y < blockSize; ++y)
                            tableSmallBig[y + blockSize * v32] = 1;
                    }
                }
                else
                {
                    for (mm = v32; mm >= 0; --mm)
                        tableSmallBig[v13 + blockSize * mm] = 1;
                }
            }
            if (blockSize == 8)
            {
                v27 = 64;
                while (v27--)
                {
                    if (tableSmallBig[v27])
                        blocky16_BigInsideOfs_7086E0[v15].insideIdx[blocky16_BigInsideOfs_7086E0[v15].insideCount++] = (uint8_t)v27;
                    else
                        blocky16_BigInsideOfs_7086E0[v15].outsideIdx[blocky16_BigInsideOfs_7086E0[v15].outsideCount++] = (uint8_t)v27;
                }
            }
            else if (blockSize == 4)
            {
                v28 = 16;
                while (v28--)
                {
                    if (tableSmallBig[v28])
                        blocky16_TableSmall_720B00[v15].insideIdx[blocky16_TableSmall_720B00[v15].insideCount++] = (uint8_t)v28;
                    else
                        blocky16_TableSmall_720B00[v15].outsideIdx[blocky16_TableSmall_720B00[v15].outsideCount++] = (uint8_t)v28;
                }
            }
            ++v15;
        }
    }
}

struct insane_bitmap *__cdecl blocky16_BuildColorLut_52DE50(struct insane_bitmap *dstFormat)
{
    struct insane_bitmap *result = NULL;
    int i;

    if (blocky16_ColorLut_6B9E5C)
    {
        result = dstFormat;
        if (dstFormat->bytesPerPixel == 2
            && (dstFormat->colorModel == 1 || dstFormat->colorModel == 2))
        {
            if (dstFormat->rShift != blocky16_Bitmap_6B9E70->rShift
                || dstFormat->bShift != blocky16_Bitmap_6B9E70->bShift
                || (result = dstFormat, dstFormat->gShift != blocky16_Bitmap_6B9E70->gShift))
            {
                if (dstFormat->rShift != blocky16_CachedRShift_6B9E60
                    || ((result = (struct insane_bitmap *)(intptr_t)dstFormat->bShift),
                        dstFormat->bShift != blocky16_CachedBShift_6B9E68)
                    || dstFormat->gShift != blocky16_CachedGShift_6B9E64)
                {
                    blocky16_CachedRShift_6B9E60 = dstFormat->rShift;
                    blocky16_CachedGShift_6B9E64 = dstFormat->gShift;
                    blocky16_CachedBShift_6B9E68 = dstFormat->bShift;
                    for (i = 0; i < 0x10000; ++i)
                        blocky16_ColorLut_6B9E5C[i] = (uint16_t)i;
                    return (struct insane_bitmap *)(intptr_t)bitmap_BlitRow_52F592(blocky16_ColorLut_6B9E5C,
                        blocky16_Bitmap_6B9E70,
                        0x10000,
                        NULL,
                        blocky16_ColorLut_6B9E5C,
                        dstFormat,
                        NULL);
                }
            }
        }
    }
    return result;
}

/* ================================================================== */
/*  Register-pinned motion-tile kernels                                */
/*                                                                    */
/*  DecodeTile (8x8) -> DecodeTile4x4 (4x4) -> DecodeTile2x2 (2x2):    */
/*  a quadtree of motion-compensated tile decoders driven by the      */
/*  opcode byte stream. DecodeType2 dispatches each 8x8               */
/*  block to DecodeTile; the 0xFF opcode subdivides a tile into four  */
/*  child tiles one level down, recursing to the 2x2 leaf.            */
/*                                                                    */
/*  The three kernels (0x52E40E / 0x52E7A3 / 0x52E967) follow the       */
/*  assembly byte for byte; the original threads three machine          */
/*  registers through them:                                             */
/*                                                                      */
/*   - edi (@p dst): a BYTE cursor. DecodeType2 advances it by 16 bytes */
/*     per 8x8 column and by @c NextLine (= 14*width bytes) per band;   */
/*     inside a tile the second motion/fill pointer sits @c 4*pitch     */
/*     (8x8) or @c 2*pitch (4x4) bytes below it. The motion offsets     */
/*     (Offset1/Offset2, pre-doubled to bytes by DecodeType2) and the   */
/*     per-dword reads (+4/+8/+12) are all byte quantities; only the    */
/*     partition fill walks a @c uint16_t -indexed pixel grid.          */
/*                                                                      */
/*   - esi (@p psrc): a SHARED opcode cursor, threaded continuously     */
/*     across every tile and through the 0xFF quadtree recursion. Each  */
/*     opcode consumes a per-opcode, per-tile-level number of bytes     */
/*     (the @c esi += N in the disassembly), so the kernels take a      */
/*     @c uint8_t** and advance @c *psrc in place -- they must NOT take */
/*     @c src by value (that re-reads the same opcode for every tile).  */
/*                                                                      */
/*   - ebp (@p pitch): the per-pixel-row byte stride (2 * width).       */
/*                                                                      */
/*  The @c __usercall@<al> return is never consumed; the kernels        */
/*  return void. ECX is never an input.                                 */
/* ================================================================== */

/** @brief Decode one 8x8 motion tile at *psrc (opcodes 0x00..0xFF; 0xFF recurses into 4x4 tiles).
 *  Original: D_bloc16.c */
static void blocky16_DecodeTile_52E40E(int pitch, uint8_t *dst, uint8_t **psrc)
{
    uint8_t *src  = *psrc;
    uint8_t  code = src[0];
    uint8_t *s, *d;
    int      row;

    if (code <= 0xF5u)
    {
        /* Motion copy of the 8x8 block from reference buffer 1. */
        int off;
        if (code == 0xF5) { off = 2 * *(int16_t *)(src + 1); src += 3; }
        else              { off = 2 * blocky16_MotionTablePtr_708698[code]; src += 1; }
        *psrc = src;
        off += blocky16_Offset1_7086A4;
        s = dst + 4 * pitch;
        d = dst;
        for (row = 0; row < 4; ++row)
        {
            *(uint32_t *)(s)      = *(uint32_t *)(s + off);
            *(uint32_t *)(d)      = *(uint32_t *)(d + off);
            *(uint32_t *)(s + 4)  = *(uint32_t *)(s + off + 4);
            *(uint32_t *)(d + 4)  = *(uint32_t *)(d + off + 4);
            *(uint32_t *)(s + 8)  = *(uint32_t *)(s + off + 8);
            *(uint32_t *)(d + 8)  = *(uint32_t *)(d + off + 8);
            *(uint32_t *)(s + 12) = *(uint32_t *)(s + off + 12);
            *(uint32_t *)(d + 12) = *(uint32_t *)(d + off + 12);
            s += pitch;
            d += pitch;
        }
        return;
    }
    if (code == 0xFF)
    {
        /* Subdivide into four 4x4 quadrants: TL, TR (+8 bytes = +4 px),
         * BL (+4 rows), BR. The shared cursor threads through all four. */
        src += 1;
        *psrc = src;
        blocky16_DecodeTile4x4_52E7A3(pitch, dst,                  psrc);
        blocky16_DecodeTile4x4_52E7A3(pitch, dst + 8,              psrc);
        blocky16_DecodeTile4x4_52E7A3(pitch, dst + 4 * pitch,      psrc);
        blocky16_DecodeTile4x4_52E7A3(pitch, dst + 4 * pitch + 8,  psrc);
        return;
    }
    if (code != 0xF6 && code != 0xF7 && code != 0xF8)
    {
        /* Solid 8x8 fill: 0xFE explicit, 0xFD header palette, 0xF9..0xFC
         * header solid colours (indexed by the opcode itself). */
        uint32_t color;
        if (code > 0xFD)
        {
            uint32_t c = *(uint16_t *)(src + 1);
            color = (c << 16) | c;
            src += 3;
        }
        else if (code == 0xFD)
        {
            uint32_t c = (uint16_t)blocky16_PalettePtr_7086B8[src[1]];
            color = (c << 16) | c;
            src += 2;
        }
        else
        {
            uint32_t c = (uint16_t)blocky16_SolidColorsPtr_7086A0[code];
            color = (c << 16) | c;
            src += 1;
        }
        *psrc = src;
        s = dst + 4 * pitch;
        d = dst;
        for (row = 0; row < 4; ++row)
        {
            *(uint32_t *)(s)      = color;  *(uint32_t *)(d)      = color;
            *(uint32_t *)(s + 4)  = color;  *(uint32_t *)(d + 4)  = color;
            *(uint32_t *)(s + 8)  = color;  *(uint32_t *)(d + 8)  = color;
            *(uint32_t *)(s + 12) = color;  *(uint32_t *)(d + 12) = color;
            s += pitch;
            d += pitch;
        }
        return;
    }
    if (code == 0xF6)
    {
        /* Motion copy of the 8x8 block from reference buffer 0 (Offset2). */
        int off = blocky16_Offset2_7086B4;
        src += 1;
        *psrc = src;
        s = dst + 4 * pitch;
        d = dst;
        for (row = 0; row < 4; ++row)
        {
            *(uint32_t *)(s)      = *(uint32_t *)(s + off);
            *(uint32_t *)(d)      = *(uint32_t *)(d + off);
            *(uint32_t *)(s + 4)  = *(uint32_t *)(s + off + 4);
            *(uint32_t *)(d + 4)  = *(uint32_t *)(d + off + 4);
            *(uint32_t *)(s + 8)  = *(uint32_t *)(s + off + 8);
            *(uint32_t *)(d + 8)  = *(uint32_t *)(d + off + 8);
            *(uint32_t *)(s + 12) = *(uint32_t *)(s + off + 12);
            *(uint32_t *)(d + 12) = *(uint32_t *)(d + off + 12);
            s += pitch;
            d += pitch;
        }
        return;
    }
    /* 0xF7 / 0xF8: two-colour partition fill via the 8x8 big table. */
    {
        uint32_t colors;   /* (outside << 16) | inside */
        int      sel;      /* partition selector */
        struct blocky16_big_entry *e;
        uint16_t *ofs;
        uint16_t  oc;
        int n;
        if (code == 0xF8)
        {
            colors = *(uint32_t *)(src + 2);
            sel    = src[1];
            src += 6;
        }
        else
        {
            uint32_t inside  = (uint16_t)blocky16_PalettePtr_7086B8[src[2]];
            uint32_t outside = (uint16_t)blocky16_PalettePtr_7086B8[src[3]];
            colors = (outside << 16) | inside;
            sel    = src[1];
            src += 4;
        }
        *psrc = src;
        e   = &blocky16_TableBigPtr_70869C[sel];
        n   = e->insideCount;
        ofs = (uint16_t *)e->insideOfs;
        do { *((uint16_t *)dst + *ofs++) = (uint16_t)colors; } while (n-- > 1);
        n   = e->outsideCount;
        oc  = (uint16_t)(colors >> 16);
        ofs = (uint16_t *)e->outsideOfs;
        do { *((uint16_t *)dst + *ofs++) = oc; } while (n-- > 1);
        return;
    }
}

/** @brief Decode one 4x4 sub-tile at *psrc (same opcodes as the 8x8 level; 0xFF recurses into 2x2 tiles).
 *  Original: D_bloc16.c */
static void blocky16_DecodeTile4x4_52E7A3(int pitch, uint8_t *dst, uint8_t **psrc)
{
    uint8_t *src  = *psrc;
    uint8_t  code = src[0];
    uint8_t *s, *d;
    int      row;

    if (code <= 0xF5u)
    {
        int off;
        if (code == 0xF5) { off = 2 * *(int16_t *)(src + 1); src += 3; }
        else              { off = 2 * blocky16_MotionTablePtr_708698[code]; src += 1; }
        *psrc = src;
        off += blocky16_Offset1_7086A4;
        s = dst + 2 * pitch;
        d = dst;
        for (row = 0; row < 2; ++row)
        {
            *(uint32_t *)(s)     = *(uint32_t *)(s + off);
            *(uint32_t *)(d)     = *(uint32_t *)(d + off);
            *(uint32_t *)(s + 4) = *(uint32_t *)(s + off + 4);
            *(uint32_t *)(d + 4) = *(uint32_t *)(d + off + 4);
            s += pitch;
            d += pitch;
        }
        return;
    }
    if (code == 0xFF)
    {
        src += 1;
        *psrc = src;
        blocky16_DecodeTile2x2_52E967(pitch, dst,                 psrc);
        blocky16_DecodeTile2x2_52E967(pitch, dst + 4,             psrc);
        blocky16_DecodeTile2x2_52E967(pitch, dst + 2 * pitch,     psrc);
        blocky16_DecodeTile2x2_52E967(pitch, dst + 2 * pitch + 4, psrc);
        return;
    }
    if (code != 0xF6 && code != 0xF7 && code != 0xF8)
    {
        /* Solid 4x4 fill (0xFE / 0xFD / 0xF9..0xFC). Four rows, 2 dwords each. */
        uint32_t color;
        if (code > 0xFD)
        {
            uint32_t c = *(uint16_t *)(src + 1);
            color = (c << 16) | c;
            src += 3;
        }
        else if (code == 0xFD)
        {
            uint32_t c = (uint16_t)blocky16_PalettePtr_7086B8[src[1]];
            color = (c << 16) | c;
            src += 2;
        }
        else
        {
            uint32_t c = (uint16_t)blocky16_SolidColorsPtr_7086A0[code];
            color = (c << 16) | c;
            src += 1;
        }
        *psrc = src;
        d = dst;
        *(uint32_t *)(d)             = color;  *(uint32_t *)(d + 4)             = color;
        d += pitch;
        *(uint32_t *)(d)             = color;  *(uint32_t *)(d + 4)             = color;
        *(uint32_t *)(d + pitch)     = color;  *(uint32_t *)(d + pitch + 4)     = color;
        *(uint32_t *)(d + 2 * pitch) = color;  *(uint32_t *)(d + 2 * pitch + 4) = color;
        return;
    }
    if (code == 0xF6)
    {
        int off = blocky16_Offset2_7086B4;
        src += 1;
        *psrc = src;
        s = dst + 2 * pitch;
        d = dst;
        for (row = 0; row < 2; ++row)
        {
            *(uint32_t *)(s)     = *(uint32_t *)(s + off);
            *(uint32_t *)(d)     = *(uint32_t *)(d + off);
            *(uint32_t *)(s + 4) = *(uint32_t *)(s + off + 4);
            *(uint32_t *)(d + 4) = *(uint32_t *)(d + off + 4);
            s += pitch;
            d += pitch;
        }
        return;
    }
    /* 0xF7 / 0xF8: two-colour partition fill via the 4x4 small table. */
    {
        uint32_t colors;
        int      sel;
        struct blocky16_small_entry *e;
        uint16_t *ofs;
        uint16_t  oc;
        int n;
        if (code == 0xF8)
        {
            colors = *(uint32_t *)(src + 2);
            sel    = src[1];
            src += 6;
        }
        else
        {
            uint32_t inside  = (uint16_t)blocky16_PalettePtr_7086B8[src[2]];
            uint32_t outside = (uint16_t)blocky16_PalettePtr_7086B8[src[3]];
            colors = (outside << 16) | inside;
            sel    = src[1];
            src += 4;
        }
        *psrc = src;
        /* shl eax,7 / add TableSmallPtr: 128-byte entries. */
        e   = (struct blocky16_small_entry *)&blocky16_TableSmallPtr_7086BC[sel << 7];
        n   = e->insideCount;
        ofs = (uint16_t *)e->insideOfs;
        do { *((uint16_t *)dst + *ofs++) = (uint16_t)colors; } while (n-- > 1);
        n   = e->outsideCount;
        oc  = (uint16_t)(colors >> 16);
        ofs = (uint16_t *)e->outsideOfs;
        do { *((uint16_t *)dst + *ofs++) = oc; } while (n-- > 1);
        return;
    }
}

/** @brief Decode one 2x2 leaf tile at *psrc; per-opcode byte counts differ from the larger levels.
 *  Original: D_bloc16.c */
static void blocky16_DecodeTile2x2_52E967(int pitch, uint8_t *dst, uint8_t **psrc)
{
    uint8_t *src  = *psrc;
    uint8_t  code = src[0];

    if (code <= 0xF5u)
    {
        /* Motion copy of the 2x2 block from reference buffer 1. */
        int off;
        if (code == 0xF5) { off = 2 * *(int16_t *)(src + 1); src += 3; }
        else              { off = 2 * blocky16_MotionTablePtr_708698[code]; src += 1; }
        *psrc = src;
        off += blocky16_Offset1_7086A4;
        *(uint32_t *)(dst)         = *(uint32_t *)(dst + off);
        *(uint32_t *)(dst + pitch) = *(uint32_t *)(dst + pitch + off);
        return;
    }
    if (code == 0xFF || code == 0xF8)
    {
        /* Explicit: one dword (two pixels) per row, read straight from src. */
        *(uint32_t *)(dst)         = *(uint32_t *)(src + 1);
        *(uint32_t *)(dst + pitch) = *(uint32_t *)(src + 5);
        src += 9;
        *psrc = src;
        return;
    }
    if (code > 0xFD)            /* 0xFE explicit 16-bit colour */
    {
        uint32_t c = *(uint16_t *)(src + 1);
        uint32_t v = (c << 16) | c;
        *(uint32_t *)(dst)         = v;
        *(uint32_t *)(dst + pitch) = v;
        src += 3;
        *psrc = src;
        return;
    }
    if (code == 0xFD)          /* header palette */
    {
        uint32_t c = (uint16_t)blocky16_PalettePtr_7086B8[src[1]];
        uint32_t v = (c << 16) | c;
        *(uint32_t *)(dst)         = v;
        *(uint32_t *)(dst + pitch) = v;
        src += 2;
        *psrc = src;
        return;
    }
    if (code >= 0xF9)          /* 0xF9..0xFC header solid colours (indexed by opcode) */
    {
        uint32_t c = (uint16_t)blocky16_SolidColorsPtr_7086A0[code];
        uint32_t v = (c << 16) | c;
        *(uint32_t *)(dst)         = v;
        *(uint32_t *)(dst + pitch) = v;
        src += 1;
        *psrc = src;
        return;
    }
    if (code == 0xF7)          /* four per-pixel palette indices */
    {
        int16_t *p = blocky16_PalettePtr_7086B8;
        uint32_t idx = *(uint32_t *)(src + 1);
        *(uint16_t *)(dst)             = (uint16_t)p[ idx        & 0xFF];
        *(uint16_t *)(dst + 2)         = (uint16_t)p[(idx >> 8)  & 0xFF];
        *(uint16_t *)(dst + pitch)     = (uint16_t)p[(idx >> 16) & 0xFF];
        *(uint16_t *)(dst + pitch + 2) = (uint16_t)p[(idx >> 24) & 0xFF];
        src += 5;
        *psrc = src;
        return;
    }
    if (code == 0xF6)          /* motion copy from reference buffer 0 */
    {
        int off = blocky16_Offset2_7086B4;
        *(uint32_t *)(dst)         = *(uint32_t *)(dst + off);
        *(uint32_t *)(dst + pitch) = *(uint32_t *)(dst + pitch + off);
        src += 1;
        *psrc = src;
        return;
    }
    /* code < 0xF6 in the >0xF5 band: impossible opcode -- the original rets
     * without touching the cursor. */
    *psrc = src;
}
