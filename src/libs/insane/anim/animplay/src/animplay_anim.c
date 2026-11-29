/**
 * @file animplay_anim.c
 * @brief ANIMPLAY -- the SANM stream object: per-stream state
 *        (InitAnim / CleanupAnim), the chunk state machine
 *        (ProcessFrame + ReadChunk / ShouldSkipFrame / DisplayFrame /
 *        ProcessSoundHeader) and the range / pause / open-file slots of
 *        the ANIMPLAY vtable (GetHasRange / ResetAndAbort / OpenFile /
 *        SetRange / SetPauseState).
 *
 * A SANM stream is a sequence of chunks: an 8-byte header (big-endian
 * FourCC + big-endian size, rounded up to even) and the payload.
 * @c handle->chunkType is the cursor of the state machine: 'null' reads the
 * next header, the chunk FourCCs read and handle their payload, and the
 * internal states 'paws' (pause), 'wait' (STREAMER not ready) and 'end '
 * (final frame) are set by the machine itself.
 *
 * FourCCs: 'null' 0x6E756C6C, 'end ' 0x656E6420, 'FLHD' 0x464C4844,
 * 'ANNO' 0x414E4E4F, 'SHDR' 0x53484452, 'FRME' 0x46524D45,
 * 'paws' 0x70617773, 'wait' 0x77616974.
 *
 * Source: a separate object linked after LECSHARE (0x50C7F0..0x50D1C5;
 * its .rdata string sits at 0x632A6C, its .bss at 0x6B480C); source file
 * name unknown.
 */

#include <stdint.h>   /* intptr_t */
#include <string.h>   /* memcpy */
#include <stdlib.h>   /* _byteswap_ulong */

#include "animplay/animplay.h"
#include "animframe/animframe.h"  /* struct animframe_vtable (ANIMFRAME.render) */

/* ------------------------------------------------------------------ */
/*  String-literal constants + globals.                                 */
/* ------------------------------------------------------------------ */

static const char READ_INVALID_FRAME_HEADER_C_C_C_C_CD_MAY_BE_DIRTY_OR_DAMAGED_632A6C[] =
    "Read invalid frame header %c%c%c%c -- CD may be dirty or damaged.";

static int animplay_LastRenderedFrame_6B480C;

/* ------------------------------------------------------------------ */
/*  Per-stream anim state.                                             */
/* ------------------------------------------------------------------ */

int __cdecl animplay_InitAnim_50C7F0(struct animplay_handle *handle)
{
    animplay_StreamerService_708670->Reset_51D8AF((struct streamer_handle *)handle->streamer);
    handle->headerFlags = 0;
    handle->currentFrame = 0;
    handle->chunkType = 1853189228;  /* 'null' (0x6E756C6C): read the next chunk header */
    handle->totalFrames = 1;
    handle->hasRange = 0;
    handle->abortFlag = 0;
    handle->pauseState = 0;
    handle->forceEnd = 0;
    handle->looping = 0;
    return 0;
}

void __cdecl animplay_CleanupAnim_50C864(struct animplay_handle *handle)
{
    /* Empty body (55 8bec 5d c3); callers push the handle. */
    (void)handle;
}

/* ------------------------------------------------------------------ */
/*  SANM chunk state machine.                                          */
/* ------------------------------------------------------------------ */

int __cdecl animplay_ProcessFrame_50C869(
        struct animplay_handle *handle,
        struct insane_bitmap *renderBitmap,
        struct rect_xywh *clipRect,
        int dstX,
        int dstY,
        hal_color_rgba *palette,
        int *outFrameFlags,
        int *outPaletteFlags,
        int renderFlags,
        int decodeParam1,
        int decodeParam2)
{
    int chunkSize;
    unsigned int chunkType;

    if ( handle->abortFlag )
    {
        handle->abortFlag = 0;
        return -1;
    }
    while ( 1 )
    {
        while ( 1 )
        {
            while ( 1 )
            {
                chunkType = (unsigned int)handle->chunkType;
                if ( chunkType > 0x464C4844 )
                    break;
                if ( chunkType == 1179404356 )   /* 'FLHD' (0x464C4844) */
                {
                    animplay_ReadChunk_50CE75(handle, handle->chunkSize);
                    if ( handle->chunkData == -1 )
                        return 5;
                    if ( handle->chunkData == -2 )
                        return -2;
                    animplay_AnimFrameService_70866C->LoadFrame_50920C((void *)(intptr_t)handle->chunkData,
                                                                       handle->chunkSize);
                    handle->chunkType = 1853189228;   /* 'null' */
                }
                else
                {
                    if ( chunkType != 1095650895 )   /* 'ANNO' (0x414E4E4F): annotation, skipped */
                        goto LABEL_89;
                    animplay_ReadChunk_50CE75(handle, handle->chunkSize);
                    if ( handle->chunkData == -1 )
                        return 5;
                    if ( handle->chunkData == -2 )
                        return -2;
                    handle->chunkType = 1853189228;
                }
            }
            if ( chunkType > 0x53484452 )
                break;
            if ( chunkType == 1397245010 )   /* 'SHDR' (0x53484452) */
            {
                animplay_ReadChunk_50CE75(handle, handle->chunkSize);
                if ( handle->chunkData == -1 )
                    return 5;
                if ( handle->chunkData == -2 )
                    return -2;
                handle->chunkType = 1853189228;
                if ( handle->chunkData )
                    animplay_ProcessSoundHeader_50D03C(handle, (struct sanm_shdr *)(intptr_t)handle->chunkData,
                                                       palette, outPaletteFlags);
            }
            else
            {
                if ( chunkType != 1179798853 )   /* 'FRME' (0x46524D45) */
                    goto LABEL_89;
                animplay_ReadChunk_50CE75(handle, handle->chunkSize);
                if ( handle->chunkData == -1 )
                    return 5;
                if ( handle->chunkData == -2 )
                    return -2;
                handle->chunkType = 1853189228;
                if ( handle->chunkData )
                {
                    ++handle->currentFrame;
                    if ( handle->looping || !animplay_ShouldSkipFrame_50CF26(handle) )
                    {
                        animplay_DisplayFrame_50CF9D(
                            handle, renderBitmap, clipRect, dstX, dstY, palette, outFrameFlags, outPaletteFlags,
                            renderFlags, decodeParam1, decodeParam2);
                        if ( handle->currentFrame < handle->totalFrames - 1 || handle->looping )
                        {
                            if ( handle->pauseState == 1 )
                            {
                                handle->chunkType = 1885435763;   /* 'paws' */
                            }
                            else if ( handle->pauseState == 3 )
                            {
                                handle->pauseState = 1;
                            }
                        }
                        else if ( animplay_StreamerService_708670->IsReady_51DD1A((struct streamer_handle *)handle->streamer)
                                  || handle->forceEnd )
                        {
                            handle->chunkType = 1853189228;
                        }
                        else
                        {
                            handle->chunkType = 1701733408;   /* 'end ' */
                        }
                        if ( handle->looping )
                            return 2;
                        /* frames 1..9 return 1 (early frame); later 0, or 4 on the last frame */
                        if ( handle->currentFrame >= 10 )
                            return handle->currentFrame < handle->totalFrames - 1 ? 0 : 4;
                        else
                            return 1;
                    }
                    if ( handle->currentFrame >= handle->totalFrames - 1 )
                    {
                        if ( animplay_StreamerService_708670->IsReady_51DD1A((struct streamer_handle *)handle->streamer)
                             || handle->forceEnd )
                            handle->chunkType = 1853189228;
                        else
                            handle->chunkType = 1701733408;   /* 'end ' */
                    }
                }
            }
        }
        if ( chunkType > 0x6E756C6C )
        {
            if ( chunkType == 1885435763 )   /* 'paws' (0x70617773): re-show the frame while paused */
            {
                animplay_DisplayFrame_50CF9D(
                    handle, renderBitmap, clipRect, dstX, dstY, palette, outFrameFlags, outPaletteFlags,
                    renderFlags, decodeParam1, decodeParam2);
                if ( handle->pauseState != 1 )
                {
                    if ( handle->pauseState == 3 )
                        handle->pauseState = 1;
                    handle->chunkType = 1853189228;
                }
                return 3;
            }
            else
            {
                if ( chunkType != 2002872692 )   /* 'wait' (0x77616974): wait for the STREAMER */
                    goto LABEL_89;
                if ( animplay_StreamerService_708670->IsReady_51DD1A((struct streamer_handle *)handle->streamer)
                     || (handle->forceEnd && animplay_AnimFrameService_70866C->ReadPreload_509AE2(-8)) )
                {
                    handle->chunkType = 1853189228;
                }
                return 5;
            }
        }
        if ( chunkType != 1853189228 )   /* 'null' (0x6E756C6C): read a chunk header */
            break;
        if ( handle->forceEnd )
        {
            handle->forceEnd = 0;
            handle->looping = 1;
        }
        animplay_ReadChunk_50CE75(handle, 8);
        if ( handle->chunkData == -1 )
            return 5;
        if ( handle->chunkData == -2 )
            return -2;
        /* chunkData 0 (end of data): loops again in state 'null' without a
           state change -- original behaviour, kept. */
        if ( handle->chunkData )
        {
            /* big-endian FourCC and size; size rounded up to even (and al, 0FEh) */
            handle->chunkType = (int)_byteswap_ulong(*(unsigned long *)(intptr_t)handle->chunkData);
            chunkSize = (int)_byteswap_ulong(*(unsigned long *)((intptr_t)handle->chunkData + 4)) + 1;
            chunkSize = (chunkSize & ~0xFF) | (chunkSize & 0xFE);   /* LOBYTE(chunkSize) &= 0xFE */
            handle->chunkSize = chunkSize;
        }
    }
    if ( chunkType != 1701733408 )   /* 'end ' (0x656E6420): show the final frame */
    {
LABEL_89:
        /* Unknown chunk: the four FourCC bytes are passed as chunkType >> 24 /
           >> 16 / >> 8 / chunkType (%c uses the low byte). */
        animplay_Share_708678->Printf_50C66C(
            READ_INVALID_FRAME_HEADER_C_C_C_C_CD_MAY_BE_DIRTY_OR_DAMAGED_632A6C,
            (unsigned char)((unsigned int)handle->chunkType >> 24),
            (unsigned short)((unsigned int)handle->chunkType >> 16),
            (unsigned int)handle->chunkType >> 8,
            handle->chunkType);
        return -2;
    }
    ++handle->currentFrame;
    if ( !animplay_ShouldSkipFrame_50CF26(handle) )
        animplay_DisplayFrame_50CF9D(handle, renderBitmap, clipRect, dstX, dstY, palette, outFrameFlags,
                                     outPaletteFlags, renderFlags, decodeParam1, decodeParam2);
    if ( animplay_StreamerService_708670->IsReady_51DD1A((struct streamer_handle *)handle->streamer)
         || (handle->forceEnd && animplay_AnimFrameService_70866C->ReadPreload_509AE2(-8)) )
    {
        handle->chunkType = 1853189228;
    }
    return 4;
}

void __cdecl animplay_ReadChunk_50CE75(struct animplay_handle *handle, int size)
{
    if ( handle->looping )
    {
        /* Looping: the data comes from the ANIMFRAME preload and the STREAMER
           chunk is dropped; no data ends looping and switches to 'wait'. */
        handle->chunkData = (int)(intptr_t)animplay_AnimFrameService_70866C->ReadPreload_509AE2(size);
        animplay_StreamerService_708670->GetChunk_51DD4F((struct streamer_handle *)handle->streamer, -1);
        if ( !handle->chunkData )
        {
            handle->looping = 0;
            handle->rangeLength = 0;
            handle->rangeStart = 0;
            handle->chunkType = 2002872692;   /* 'wait' */
        }
    }
    else
    {
        handle->chunkData = animplay_StreamerService_708670->GetChunk_51DD4F(
                                (struct streamer_handle *)handle->streamer, size);
        if ( !handle->chunkData )
        {
            handle->currentFrame = -1;
            handle->hasRange = 0;
        }
    }
}

int __cdecl animplay_ShouldSkipFrame_50CF26(struct animplay_handle *handle)
{
    if ( handle->looping )
        return 0;
    if ( handle->hasRange )
    {
        if ( handle->rangeLength >= 0 && handle->currentFrame > handle->rangeStart + handle->rangeLength )
            return 1;
    }
    else if ( handle->skipUntilFrame >= 0 )
    {
        if ( handle->currentFrame < handle->skipUntilFrame )
            return 1;
        handle->skipUntilFrame = -1;
    }
    animplay_LastRenderedFrame_6B480C = handle->currentFrame;
    return 0;
}

int __cdecl animplay_DisplayFrame_50CF9D(
        struct animplay_handle *handle,
        struct insane_bitmap *renderBitmap,
        struct rect_xywh *clipRect,
        int dstX,
        int dstY,
        hal_color_rgba *palette,
        int *outFrameFlags,
        int *outPaletteFlags,
        int renderFlags,
        int decodeParam1,
        int decodeParam2)
{
    int decodeResult;

    if ( ((handle->headerFlags | renderFlags) & 4) == 0 )
        bitmap_Fill_52EDE0(renderBitmap, 0);   /* EBX reaches bitmap_Fill unchanged; EBX is never read */
    /* 12 pushes + add esp,30h (0x50CFC2..0x50D003); the result is stored as
       a dword and bits 0 / 1 are tested. */
    decodeResult = animplay_AnimFrameService_70866C->DecodeFrame_50931D(
                       (int)(intptr_t)renderBitmap,
                       /* ANIMFRAME types this slot as int; it hands the
                          value to the codec as the destination clip rect. */
                       (int)(intptr_t)clipRect,
                       dstX,
                       dstY,
                       (char *)palette,
                       outFrameFlags,
                       outPaletteFlags,
                       (short)(handle->headerFlags | renderFlags),
                       decodeParam1,
                       decodeParam2,
                       (unsigned char *)(intptr_t)handle->chunkData,
                       handle->chunkSize);
    if ( (decodeResult & 1) != 0 )
        animplay_ResetAndAbort_50D0D7(handle);
    if ( (decodeResult & 2) != 0 )
        animplay_AnimplayVtable_62DAB0.ResetSync_50A578(handle);   /* ANIMPLAY slot 11 (0x50D02D) */
    return 0;
}

void __cdecl animplay_ProcessSoundHeader_50D03C(
        struct animplay_handle *handle,
        struct sanm_shdr *shdr,
        hal_color_rgba *palette,
        int *outPaletteFlags)
{
    handle->headerFlags = handle->configFlags;
    if ( (handle->configFlags & 0x2000) == 0 )
    {
        memcpy(palette, shdr->palette, 0x400u);   /* memcpy_lib_5506D0, non-overlapping */
        *outPaletteFlags |= 3u;
    }
    handle->totalFrames = shdr->frameCount;       /* movsx (0x50D083) */
    if ( shdr->usPerFrame )
    {
        if ( (handle->headerFlags & 8) == 0 )
        {
            /* rate = 1000000 / usPerFrame (cdq + idiv, 0x50D0AC; 66667 -> 14)
               through the ANIMPLAY SetFrameRate and ResetSync slots */
            animplay_AnimplayVtable_62DAB0.SetFrameRate_50A51A(handle, 1000000 / shdr->usPerFrame);
            animplay_AnimplayVtable_62DAB0.ResetSync_50A578(handle);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Range / pause / open-file slots.                                    */
/* ------------------------------------------------------------------ */

int __cdecl animplay_GetHasRange_50D0CC(struct animplay_handle *handle)
{
    return handle->hasRange;
}

int __cdecl animplay_ResetAndAbort_50D0D7(struct animplay_handle *handle)
{
    int result;

    result = animplay_AnimFrameService_70866C->ResetDecoders_5091CB();
    handle->abortFlag = 1;
    return result;
}

int __cdecl animplay_OpenFile_50D0ED(
        struct animplay_handle *handle,
        char *filename,
        int configFlags,
        int rangeLength,
        int skipUntilFrame,
        int forceEnd)
{
    handle->forceEnd = forceEnd;
    handle->configFlags = configFlags;
    if ( animplay_StreamerService_708670->SetSource_51DB06(
             (struct streamer_handle *)handle->streamer, filename, 8) )
        return -1;
    handle->hasRange = 1;
    animplay_SetRange_50D146(handle, rangeLength, skipUntilFrame);
    return 0;
}

int __cdecl animplay_SetRange_50D146(struct animplay_handle *handle, int rangeLength, int skipUntilFrame)
{
    handle->rangeStart = handle->currentFrame;
    handle->skipUntilFrame = skipUntilFrame;
    handle->rangeLength = rangeLength;
    return rangeLength;
}

int __cdecl animplay_SetPauseState_50D169(struct animplay_handle *handle, int command)
{
    if ( command == 2 )
    {
        if ( handle->pauseState )
            handle->pauseState = 0;
        else
            handle->pauseState = 1;
    }
    else if ( command == 4 )
    {
        if ( handle->pauseState )
            handle->pauseState = 3;
    }
    else if ( command != 5 )
    {
        handle->pauseState = command;
    }
    return handle->pauseState;
}
