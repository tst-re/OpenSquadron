/**
 * @file animframe.c
 * @brief ANIMFRAME -- the INSANE animation-frame service. Parses SANM
 *        (SMUSH) frame blocks and dispatches them to the registered
 *        FLOBDEC video codecs (blocky16 et al.), discovered through the
 *        LecShare registry exactly like READAUTO discovers its READANIM
 *        sub-readers. The whole module: lifecycle (Init / Shutdown /
 *        Startup / Cleanup), the frame service vtable (ResetDecoders /
 *        LoadFrame / DecodeFrame / Present / PreloadData / ReadPreload)
 *        and the DEBUG diagnostics vtable (GetInfo / SetFlags / GetFlags).
 *
 * The decode flows animplay -> animframe -> FLOBDEC (blocky16). ANIMFRAME
 * decodes no pixels itself; @ref animframe_DecodeFrame_50931D matches each
 * sub-block's 4CC type against the cached codecs and calls the matching
 * codec's DecodeBlock slot. It does handle four meta-blocks directly:
 * @c npal (palette fade), @c load (preload), @c stor (overlay save) and
 * @c ftch (overlay replay).
 *
 * Original source file: Frame.c (F:\btm\INSANE\source\ANIMATE\Frame.c)
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>     /* _byteswap_ulong */
#include <string.h>     /* memcpy (substitutes memcpy_lib_sub_5506D0) */

#include "animframe/animframe.h"

/* ------------------------------------------------------------------ */
/*  String-literal constants (Frame.c .rdata).                          */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_ANIMFRAME_62D75C[] = "LECMODULE=insane_animframe";
static char ANIM_FRAME_EQ_INSANCE_62D778[]      = "ANIMFRAME=insane";
static char DEBUG_ANIMFRAME_62D78C[]            = "DEBUG=animframe";
static char ANIM_FRAME_EQ_INSANCE_62D79C[]      = "ANIMFRAME=insane";
static char LECMODULE_INSANE_ANIMFRAME_62D7B0[] = "LECMODULE=insane_animframe";
static char DEBUG_ANIMFRAME_62D7CC[]            = "DEBUG=animframe";

static char BITMAP_BUFFERS_62D7DC[]  = "BITMAP.buffers";
static char MEMORY_WORKSPACE_62D7EC[] = "MEMORY.workspace";
static char VIRTHERC_DEBUG_62D868[]  = "VIRTHERC.debug";
static char VIDEO_DISPLAY_62D878[]   = "VIDEO.display";
static char FLOBDEC_62D8D8[]         = "FLOBDEC";
static char FLOBDEC_62D8E0[]         = "FLOBDEC";
static char FLOBDEC_TEMP_62D8E8[]    = "FLOBDEC.temp";

static const char ANIM_FRAME_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_62D800[] =
    "AnimFrame Module: Cannot allocate bitmap services.";
static const char ANIM_FRAME_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_62D834[] =
    "AnimFrame Module: Cannot allocate memory services.";
static const char ANIM_FRAME_MODULE_CANT_ALLOCATE_PRELOAD_BUFFER_LD_BYTES_62D8F8[] =
    "AnimFrame Module: Can't allocate preload buffer (%ld bytes)";
static const char ANIM_FRAME_MODULE_CANT_ALLOCATE_OVERLAY_BUFFER_LD_BYTES_62D934[] =
    "AnimFrame Module: Can't allocate overlay buffer (%ld bytes)";

static char FRAME_C_62D888[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Frame.c";
static char FRAME_C_62D8B0[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Frame.c";
static char FRAME_C_62D970[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Frame.c";
static char FRAME_C_62D998[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Frame.c";

static char PARSING_BLOCK__C_C_C_C_LD_62D9C0[] = "Parsing Block '%c%c%c%c' (%ld)\n";
static char FOUND_UNKNOWN_BLOCK_C_C_C_C_62D9E0[] = "Found Unknown Block '%c%c%c%c'\n";
static char BAD_HEADER_FOUND_C_C_C_C_62DA00[] = "Bad Header Found '%c%c%c%c'\n";

static const char INSANE_ANIMFRAME_62DA20[] = "Insane AnimFrame";
static const char INSANE_ANIMFRAME_DEBUG_INTERFACE_62DA34[] = "Insane AnimFrame Debug Interface";
static const char THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_INSANE_ANIMATION_FRAME_MODULE_62DA58[] =
    "This is the debugging interface for the Insane Animation Frame module.";

/* ------------------------------------------------------------------ */
/*  Module-private state (Frame.c .data / .bss).                        */
/* ------------------------------------------------------------------ */

static int  animframe_OverlayDecoder_62D720 = -1; /* 0x62D720 index of the decoder whose block is in the overlay buffer, -1 = none */
static int  animframe_PreloadReadPos_62D724   = 8;  /* 0x62D724 preload read cursor (starts at 8) */

/* ------------------------------------------------------------------ */
/*  Service vtables.                                                    */
/* ------------------------------------------------------------------ */

struct lec_module_vtable animframe_ModuleVtable_62D728 = {
    &animframe_InitAnimFrameModule_508D40,
    &animframe_Shutdown_508E10,
    &animframe_Startup_508E47,
    &animframe_Cleanup_50909C,
};

struct animframe_vtable animframe_FrameVtable_62D738 = {
    &animframe_ResetDecoders_5091CB,
    &animframe_LoadFrame_50920C,
    &animframe_DecodeFrame_50931D,
    &animframe_Present_509B4D,
    &animframe_PreloadData_509A27,
    &animframe_ReadPreload_509AE2,
};

struct animframe_debug_vtable animframe_DebugVtable_62D750 = {
    &animframe_DebugGetInfo_509C06,
    &animframe_DebugSetFlags_509C42,
    &animframe_DebugGetFlags_509C4F,
};

/* ------------------------------------------------------------------ */
/*  Decoder discovery tables + resolved services (Frame.c .bss).        */
/* ------------------------------------------------------------------ */

void                  *animframe_DecoderInfo2_6B0658[100]; /* 0x6B0658 codec capability flags */
struct flobdec_vtable *animframe_Decoders_6B07E8[100];     /* 0x6B07E8 codec vtables */
void                  *animframe_DecoderInfo1_6B0978[100]; /* 0x6B0978 codec block-type ids */

static void *animframe_Config_6B0B08;                       /* 0x6B0B08 cached module param */
static unsigned int animframe_PaletteFadeTarget_6B0B10[256];         /* 0x6B0B10 palette the npal fade moves towards */

int          animframe_DebugFlags_6B0F10;                    /* 0x6B0F10 */
int          animframe_DecoderCount_6B0F14;                 /* 0x6B0F14 */
char        *animframe_OverlayBuffer_6B0F18;                /* 0x6B0F18 */
char        *animframe_PreloadBuffer_6B0F1C;                /* 0x6B0F1C */
int          animframe_OverlayBufSize_6B0F20;               /* 0x6B0F20 */
int          animframe_PreloadBufSize_6B0F24;               /* 0x6B0F24 */
int          animframe_PreloadOffset_6B0F28;                /* 0x6B0F28 */
int          animframe_PaletteFadeSteps_6B0F2C;               /* 0x6B0F2C remaining palette fade steps */
int          animframe_PreloadLastSeq_6B0F30;               /* 0x6B0F30 */
static int   animframe_PreloadType_6B0F34;                  /* 0x6B0F34 */
static char  animframe_EmptyString_6B0F38[4];               /* 0x6B0F38 */

struct memory_buffers_vtable    *animframe_MemoryService_70867C; /* 0x70867C */
struct insane_bitmap_vtable     *animframe_BitmapService_708680; /* 0x708680 */
struct lec_share                *animframe_Share_708684;         /* 0x708684 */
struct virtherc_vtable *animframe_DebugService_708688; /* 0x708688 */
struct animframe_video_vtable   *animframe_VideoService_70868C;  /* 0x70868C */

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl animframe_InitAnimFrameModule_508D40(struct lec_share *share, void *param)
{
    animframe_Share_708684 = share;
    animframe_Config_6B0B08 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_ANIMFRAME_62D75C, &animframe_ModuleVtable_62D728);
    animframe_Share_708684->RegisterService_50BB16(ANIM_FRAME_EQ_INSANCE_62D778, &animframe_FrameVtable_62D738);
    animframe_Share_708684->RegisterService_50BB16(DEBUG_ANIMFRAME_62D78C, &animframe_DebugVtable_62D750);
    return 0;
}

int __cdecl animframe_Configure_508D96(int tag, ...)
{
    va_list ap;

    va_start(ap, tag);
    while (tag)
    {
        if (tag == 1)
        {
            animframe_OverlayBufSize_6B0F20 = va_arg(ap, int);
        }
        else if (tag == 2)
        {
            animframe_PreloadBufSize_6B0F24 = va_arg(ap, int);
        }
        else
        {
            va_end(ap);
            return -1;
        }
        tag = va_arg(ap, int);
    }
    va_end(ap);
    return 0;
}

int __cdecl animframe_Shutdown_508E10(void)
{
    animframe_Share_708684->UnregisterService_50BBDE(ANIM_FRAME_EQ_INSANCE_62D79C);
    animframe_Share_708684->UnregisterService_50BBDE(LECMODULE_INSANE_ANIMFRAME_62D7B0);
    return animframe_Share_708684->UnregisterService_50BBDE(DEBUG_ANIMFRAME_62D7CC);
}

int __cdecl animframe_Startup_508E47(void)
{
    int allocResult;
    int clearIndex;
    int decoderIndex;
    const char *decoderName;

    animframe_BitmapService_708680 =
        animframe_Share_708684->GetService_50BC78(BITMAP_BUFFERS_62D7DC, animframe_Config_6B0B08);
    animframe_MemoryService_70867C =
        animframe_Share_708684->GetService_50BC78(MEMORY_WORKSPACE_62D7EC, animframe_Config_6B0B08);
    if (!animframe_BitmapService_708680)
    {
        animframe_Share_708684->Printf_50C66C(ANIM_FRAME_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_62D800);
        return -1;
    }
    if (!animframe_MemoryService_70867C)
    {
        animframe_Share_708684->Printf_50C66C(ANIM_FRAME_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_62D834);
        return -1;
    }
    animframe_DebugService_708688 =
        animframe_Share_708684->GetService_50BC78(VIRTHERC_DEBUG_62D868, animframe_Config_6B0B08);
    animframe_VideoService_70868C =
        animframe_Share_708684->GetService_50BC78(VIDEO_DISPLAY_62D878, animframe_Config_6B0B08);
    if (animframe_OverlayBufSize_6B0F20)
    {
        animframe_OverlayBuffer_6B0F18 =
            animframe_MemoryService_70867C->Alloc_55032D(animframe_OverlayBufSize_6B0F20, FRAME_C_62D888, 205);
        allocResult = (animframe_OverlayBuffer_6B0F18 != 0) - 1;
        if (animframe_OverlayBuffer_6B0F18 == 0)
        {
            animframe_Share_708684->Printf_50C66C(
                ANIM_FRAME_MODULE_CANT_ALLOCATE_OVERLAY_BUFFER_LD_BYTES_62D934,
                animframe_OverlayBufSize_6B0F20);
            return allocResult;
        }
    }
    if (animframe_PreloadBufSize_6B0F24)
    {
        animframe_PreloadBuffer_6B0F1C =
            animframe_MemoryService_70867C->Alloc_55032D(animframe_PreloadBufSize_6B0F24, FRAME_C_62D8B0, 206);
        allocResult = (animframe_PreloadBuffer_6B0F1C != 0) - 1;
        if (animframe_PreloadBuffer_6B0F1C == 0)
        {
            animframe_Share_708684->Printf_50C66C(
                ANIM_FRAME_MODULE_CANT_ALLOCATE_PRELOAD_BUFFER_LD_BYTES_62D8F8,
                animframe_PreloadBufSize_6B0F24);
            return allocResult;
        }
    }
    for (clearIndex = 0; clearIndex < 100; ++clearIndex)
        animframe_Decoders_6B07E8[clearIndex] = 0;
    animframe_DecoderCount_6B0F14 = animframe_Share_708684->GetObjectsOfTypeCount_50C1B2(FLOBDEC_62D8D8);
    if (animframe_DecoderCount_6B0F14 > 100)
        animframe_DecoderCount_6B0F14 = 100;
    for (decoderIndex = 0; decoderIndex < animframe_DecoderCount_6B0F14; ++decoderIndex)
    {
        decoderName = animframe_Share_708684->FindService_50BFB8(FLOBDEC_62D8E0, decoderIndex);
        if (decoderName)
        {
            /* the service name is the fallback configuration; the result is not checked */
            animframe_Decoders_6B07E8[decoderIndex] = animframe_Share_708684->GetService_50BC78(FLOBDEC_TEMP_62D8E8, decoderName);
            animframe_DecoderInfo1_6B0978[decoderIndex] = (void *)(intptr_t)animframe_Decoders_6B07E8[decoderIndex]->GetInfo1();
            animframe_DecoderInfo2_6B0658[decoderIndex] = (void *)(intptr_t)animframe_Decoders_6B07E8[decoderIndex]->GetInfo2();
        }
    }
    return 0;
}

void __cdecl animframe_Cleanup_50909C(void)
{
    int decoderIndex;

    animframe_Share_708684->ReleaseService_50BDBD(animframe_BitmapService_708680);
    animframe_Share_708684->ReleaseService_50BDBD(animframe_MemoryService_70867C);
    if (animframe_VideoService_70868C)
        animframe_Share_708684->ReleaseService_50BDBD(animframe_VideoService_70868C);
    if (animframe_DebugService_708688)
        animframe_Share_708684->ReleaseService_50BDBD(animframe_DebugService_708688);
    if (animframe_OverlayBuffer_6B0F18)
    {
        animframe_MemoryService_70867C->Free_550477(animframe_OverlayBuffer_6B0F18, FRAME_C_62D970, 256);
        animframe_OverlayBuffer_6B0F18 = 0;
    }
    if (animframe_PreloadBuffer_6B0F1C)
    {
        animframe_MemoryService_70867C->Free_550477(animframe_PreloadBuffer_6B0F1C, FRAME_C_62D998, 257);
        animframe_PreloadBuffer_6B0F1C = 0;
    }
    for (decoderIndex = 0; decoderIndex < animframe_DecoderCount_6B0F14; ++decoderIndex)
    {
        if (animframe_Decoders_6B07E8[decoderIndex])
            animframe_Share_708684->ReleaseService_50BDBD(animframe_Decoders_6B07E8[decoderIndex]);
        animframe_Decoders_6B07E8[decoderIndex] = 0;
    }
    animframe_DecoderCount_6B0F14 = 0;
}

/* ------------------------------------------------------------------ */
/*  Frame service vtable                                                */
/* ------------------------------------------------------------------ */

int __cdecl animframe_ResetDecoders_5091CB(void)
{
    int result;
    int decoderIndex;

    result = 0;
    for (decoderIndex = 0; decoderIndex < animframe_DecoderCount_6B0F14; ++decoderIndex)
    {
        if (animframe_Decoders_6B07E8[decoderIndex])
            animframe_Decoders_6B07E8[decoderIndex]->Reset();
        result = decoderIndex + 1;
    }
    return result;
}

int __cdecl animframe_LoadFrame_50920C(void *data, int dataSize)
{
    int decoderIndex;
    unsigned int blockType;
    int chunkSize;
    unsigned char *p;

    p = (unsigned char *)data;
    while (dataSize > 4)
    {
        blockType = _byteswap_ulong(*(uint32_t *)p);
        chunkSize = (int)_byteswap_ulong(*((uint32_t *)p + 1));
        for (decoderIndex = 0; decoderIndex < animframe_DecoderCount_6B0F14; ++decoderIndex)
        {
            if (blockType && (void *)(uintptr_t)blockType == animframe_DecoderInfo1_6B0978[decoderIndex])
            {
                if (animframe_Decoders_6B07E8[decoderIndex])
                    animframe_Decoders_6B07E8[decoderIndex]->LoadData(p + 8, chunkSize);
            }
        }
        p = p + chunkSize + 8;
        dataSize -= chunkSize + 8;
        if ((chunkSize & 1) != 0)
        {
            /* word alignment */
            p = p + 1;
            --dataSize;
        }
    }
    return 0;
}

short __cdecl animframe_DecodeFrame_50931D(int dstBitmap, int dstX, int dstY,
                                           int dstParam, char *palette,
                                           int *outFlags1, int *outFlags2,
                                           short flags, int param1, int param2,
                                           unsigned char *blockData, int blockSize)
{
    unsigned int *pal = (unsigned int *)palette;
    int paletteIndex;
    int curByte1;
    int curByte0;
    int curByte2;
    unsigned int curByte3;
    short status;
    int decoderIndex;
    char blockResult;
    char overlayResult;
    unsigned int blockType;
    int storPending;
    unsigned int chunkSize;
    int codecFlags;
    unsigned char *blockBody;

    storPending = 0;
    status = 0;
    codecFlags = ((flags & 0x20) != 0 ? 0x20 : 0) | ((flags & 0x10) != 0 ? 0x10 : 0) | (flags < 0 ? 4 : 0);
    while (blockSize > 4)
    {
        blockType = _byteswap_ulong(*(uint32_t *)blockData);
        chunkSize = _byteswap_ulong(*((uint32_t *)blockData + 1));
        if (animframe_DebugService_708688 && (animframe_DebugFlags_6B0F10 & 0x80000) != 0)
            animframe_DebugService_708688->Printf_5B8A7E(
                PARSING_BLOCK__C_C_C_C_LD_62D9C0,
                blockData[0],
                blockData[1],
                blockData[2],
                blockData[3],
                chunkSize);
        for (decoderIndex = 0; decoderIndex < animframe_DecoderCount_6B0F14; ++decoderIndex)
        {
            if (blockType && (void *)(uintptr_t)blockType == animframe_DecoderInfo1_6B0978[decoderIndex]
                && animframe_Decoders_6B07E8[decoderIndex])
            {
                if (storPending && animframe_OverlayBuffer_6B0F18
                    && ((uintptr_t)animframe_DecoderInfo2_6B0658[decoderIndex] & 0x10) != 0)
                {
                    if (chunkSize + 8 >= (unsigned int)animframe_OverlayBufSize_6B0F20)
                    {
                        animframe_OverlayDecoder_62D720 = -1;
                    }
                    else
                    {
                        /* whole block, header included */
                        memcpy(animframe_OverlayBuffer_6B0F18, blockData, chunkSize + 8);
                        animframe_OverlayDecoder_62D720 = decoderIndex;
                    }
                    storPending = 0;
                }
                blockResult = animframe_Decoders_6B07E8[decoderIndex]->DecodeBlock(
                    dstBitmap,
                    dstX,
                    dstY,
                    dstParam,
                    palette,
                    blockData + 8,
                    (int)chunkSize,
                    codecFlags,
                    param1,
                    param2);
                if ((blockResult & 1) != 0)
                    *outFlags1 |= 1;
                if ((blockResult & 2) != 0)
                    *outFlags2 |= 1u;
                if ((blockResult & 4) != 0)
                    *outFlags2 |= 2u;
                if (blockResult < 0)
                    status |= 2;
                break;
            }
        }
        /* the original stores the advanced pointer back into the argument slot,
         * which is why the debug messages below print bytes 4..7 of the header */
        blockBody = blockData + 8;
        if (decoderIndex >= animframe_DecoderCount_6B0F14)
        {
            if (blockType > 0x6C6F6164u) /* > 'load' */
            {
                if (blockType == 0x6E70616Cu) /* 'npal' -- palette block / fade */
                {
                    /* data layout: +8 dword mask, +12 short fadeSteps, +14 short start,
                     * +16 short count, +20 colours; start is scaled by 16 bytes */
                    if (*(short *)(blockBody + 12))
                    {
                        memcpy(animframe_PaletteFadeTarget_6B0B10, pal, 0x400u);
                        memcpy(&animframe_PaletteFadeTarget_6B0B10[4 * *(short *)(blockBody + 14)],
                               blockBody + 20,
                               (size_t)(4 * *(short *)(blockBody + 16)));
                        animframe_PaletteFadeSteps_6B0F2C = *(short *)(blockBody + 12);
                    }
                    else
                    {
                        memcpy(&pal[4 * *(short *)(blockBody + 14)],
                               blockBody + 20,
                               (size_t)(4 * *(short *)(blockBody + 16)));
                        *outFlags2 |= *(int *)(blockBody + 8);
                        animframe_PaletteFadeSteps_6B0F2C = 0;
                    }
                    goto LABEL_65;
                }
                if (blockType == 0x73746F72u) /* 'stor' -- mark next block for overlay save */
                {
                    storPending = 1;
                    goto LABEL_65;
                }
            }
            else
            {
                if (blockType == 0x6C6F6164u) /* 'load' -- preload accumulation */
                {
                    animframe_PreloadData_509A27((struct animframe_load_block *)blockBody, (int)chunkSize);
                    goto LABEL_65;
                }
                if (blockType == 0x66746368u) /* 'ftch' -- replay saved overlay block */
                {
                    if (animframe_OverlayBuffer_6B0F18 && animframe_OverlayDecoder_62D720 >= 0)
                    {
                        overlayResult = animframe_Decoders_6B07E8[animframe_OverlayDecoder_62D720]->DecodeBlock(
                            dstBitmap,
                            dstX,
                            dstY,
                            dstParam,
                            palette,
                            animframe_OverlayBuffer_6B0F18 + 8,
                            (int)_byteswap_ulong(*((uint32_t *)animframe_OverlayBuffer_6B0F18 + 1)),
                            codecFlags,
                            param1,
                            param2);
                        if ((overlayResult & 1) != 0)
                            *outFlags1 |= 1u;
                        if ((overlayResult & 2) != 0)
                            *outFlags2 |= 1;
                        if ((overlayResult & 4) != 0)
                            *outFlags2 |= 2u;
                    }
                    goto LABEL_65;
                }
            }
            if (animframe_DebugService_708688 && (animframe_DebugFlags_6B0F10 & 0x40000) != 0)
                animframe_DebugService_708688->Printf_5B8A7E(
                    FOUND_UNKNOWN_BLOCK_C_C_C_C_62D9E0,
                    blockBody[-4],
                    blockBody[-3],
                    blockBody[-2],
                    blockBody[-1]);
            if ((blockType & 0xFF) < 0x30u
                || (blockType & 0xFF) > 0x7Au
                || ((blockType >> 8) & 0xFF) < 0x30u
                || ((blockType >> 8) & 0xFF) > 0x7Au
                || ((blockType >> 16) & 0xFF) < 0x30u
                || ((blockType >> 16) & 0xFF) > 0x7Au
                || (blockType >> 24) < 0x30u
                || (blockType >> 24) > 0x7Au)
            {
                if (animframe_DebugService_708688)
                {
                    if ((animframe_DebugFlags_6B0F10 & 0x20000) != 0)
                        animframe_DebugService_708688->Printf_5B8A7E(
                            BAD_HEADER_FOUND_C_C_C_C_62DA00,
                            blockBody[-4],
                            blockBody[-3],
                            blockBody[-2],
                            blockBody[-1]);
                }
                return (short)(status | 0x8000);
            }
        }
LABEL_65:
        blockData = &blockBody[chunkSize];
        blockSize -= (int)(chunkSize + 8);
        if ((chunkSize & 1) != 0)
        {
            /* word alignment */
            ++blockData;
            --blockSize;
        }
    }
    if (animframe_PaletteFadeSteps_6B0F2C)
    {
        *outFlags2 |= 1u;
        for (paletteIndex = 0; paletteIndex < 256; ++paletteIndex)
        {
            unsigned int steps = (unsigned int)animframe_PaletteFadeSteps_6B0F2C;
            unsigned int target = animframe_PaletteFadeTarget_6B0B10[paletteIndex];

            curByte0 = (int)(pal[paletteIndex] & 0xFF);
            curByte1 = (int)((pal[paletteIndex] >> 8) & 0xFF);
            curByte2 = (int)((pal[paletteIndex] >> 16) & 0xFF);
            curByte3 = (pal[paletteIndex] >> 24) & 0xFF;
            /* unsigned division, as in the original: wrong for a falling
             * channel with more than one step */
            pal[paletteIndex] =
                ((unsigned int)(unsigned char)((((target >> 24) & 0xFF) - curByte3) / steps + curByte3) << 24)
                | ((unsigned int)(unsigned char)((((target >> 16) & 0xFF) - (unsigned int)curByte2) / steps + (unsigned int)curByte2) << 16)
                | ((unsigned int)(unsigned char)((((target >> 8) & 0xFF) - (unsigned int)curByte1) / steps + (unsigned int)curByte1) << 8)
                | (unsigned int)(unsigned char)(((target & 0xFF) - (unsigned int)curByte0) / steps + (unsigned int)curByte0);
        }
        --animframe_PaletteFadeSteps_6B0F2C;
    }
    return status;
}

void __cdecl animframe_PreloadData_509A27(struct animframe_load_block *blockData, int blockSize)
{
    int sequence;
    int loadType;

    loadType = blockData->loadType;
    sequence = blockData->sequence;
    if (!blockData->sequence)
    {
        animframe_PreloadOffset_6B0F28 = 0;
        animframe_PreloadReadPos_62D724 = 8;
        animframe_PreloadLastSeq_6B0F30 = -1;
        /* stored, never read */
        animframe_PreloadType_6B0F34 = loadType;
    }
    if (sequence == animframe_PreloadLastSeq_6B0F30 + 1)
    {
        /* copied only if blockSize + fill offset < buffer size (strict <) */
        if (blockSize + animframe_PreloadOffset_6B0F28 < animframe_PreloadBufSize_6B0F24)
        {
            memcpy(animframe_PreloadOffset_6B0F28 + animframe_PreloadBuffer_6B0F1C,
                   blockData->data,
                   (size_t)(blockSize - 10));
            animframe_PreloadOffset_6B0F28 = animframe_PreloadOffset_6B0F28 + blockSize - 10;
        }
        /* set even when the copy was skipped */
        animframe_PreloadLastSeq_6B0F30 = sequence;
    }
}

char *__cdecl animframe_ReadPreload_509AE2(int size)
{
    if (size >= 0)
    {
        if (size + animframe_PreloadReadPos_62D724 > animframe_PreloadOffset_6B0F28)
        {
            /* not enough data: the cursor goes back to 8 */
            animframe_PreloadReadPos_62D724 = 8;
            return 0;
        }
        else
        {
            animframe_PreloadReadPos_62D724 += size;
            return animframe_PreloadReadPos_62D724 + animframe_PreloadBuffer_6B0F1C - size;
        }
    }
    else if (animframe_PreloadReadPos_62D724 - size > animframe_PreloadOffset_6B0F28)
    {
        return 0;
    }
    else
    {
        /* look-ahead: |size| bytes beyond the cursor, cursor unchanged */
        return animframe_PreloadReadPos_62D724 + animframe_PreloadBuffer_6B0F1C - size;
    }
}

void __cdecl animframe_Present_509B4D(int bitmap, struct rect_xywh *clipRect,
                                      int dstX, int dstY, int palette,
                                      char frameFlags, char paletteFlags,
                                      short controlFlags)
{
    if (animframe_VideoService_70868C
        && (paletteFlags & 2) != 0
        && (!bitmap || !*((int *)animframe_VideoService_70868C->GetInfo() + 8))
        && (controlFlags & 0x2000) == 0)
    {
        animframe_VideoService_70868C->ClearPalette_06(0, 0, 256);
    }
    if ((frameFlags & 1) != 0 && (controlFlags & 0x4000) == 0 && animframe_VideoService_70868C)
        animframe_VideoService_70868C->Blit(bitmap, dstX, dstY, clipRect);
    if ((paletteFlags & 1) != 0 && (controlFlags & 0x2000) == 0)
    {
        if (animframe_VideoService_70868C)
            animframe_VideoService_70868C->SetPalette(palette);
    }
}

/* ------------------------------------------------------------------ */
/*  DEBUG diagnostics vtable                                            */
/* ------------------------------------------------------------------ */

char *__cdecl animframe_DebugGetInfo_509C06(int infoType)
{
    switch (infoType)
    {
        case 0:
            return (char *)INSANE_ANIMFRAME_62DA20;
        case 1:
            return (char *)INSANE_ANIMFRAME_DEBUG_INTERFACE_62DA34;
        case 2:
            return (char *)THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_INSANE_ANIMATION_FRAME_MODULE_62DA58;
    }
    return animframe_EmptyString_6B0F38;
}

int __cdecl animframe_DebugSetFlags_509C42(int flags)
{
    int result;

    result = flags;
    animframe_DebugFlags_6B0F10 = flags;
    return result;
}

int __cdecl animframe_DebugGetFlags_509C4F(void)
{
    return animframe_DebugFlags_6B0F10;
}
