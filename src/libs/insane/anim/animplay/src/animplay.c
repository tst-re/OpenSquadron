/**
 * @file animplay.c
 * @brief ANIMPLAY -- the INSANE animation player, Pcplay.c part: lifecycle
 *        (Init / Shutdown / Startup / Cleanup), the 13-slot ANIMPLAY
 *        service vtable entries implemented in Pcplay.c (Play / Open /
 *        GetElapsedMs / DecodeFrame / RenderFrame / Close / SetFrameRate /
 *        ResetSync / IsBusy), the adaptive decode pacing
 *        (DecodeFrameInternal), the two timer callbacks and the DEBUG
 *        diagnostics slots. The SANM chunk state machine lives in
 *        animplay_anim.c (a separate object in the original).
 *
 * ANIMPLAY opens a SANM file through the STREAMER spooler service, decodes
 * frames through the ANIMFRAME render service (which drives the blocky16
 * codec), paces playback through two TIMER callbacks, and presents the
 * result through ANIMFRAME Present. All of these are resolved at Startup
 * from the LecShare service registry. Timing is integer only: PIT ticks
 * 1193180 / fps, signed idiv / sar exactly as the original.
 *
 * Source: F:\btm\INSANE\source\ANIMATE\Pcplay.c (0x509C60..0x50AB03)
 */

#include <stdint.h>   /* intptr_t */

#include "animplay/animplay.h"
#include "animframe/animframe.h"  /* struct animframe_vtable (ANIMFRAME.render) */

/* ------------------------------------------------------------------ */
/*  String-literal constants (Pcplay.c .rdata).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_ANIMPLAY_62DAF8[] = "LECMODULE=insane_animplay";
static char ANIM_PLAY_INSANE_62DB14[]          = "ANIMPLAY=insane";
static char DEBUG_INSANE_ANIMPLAY_62DB24[]     = "DEBUG=insane_animplay";
static char ANIMPLAY_INSANE_62DB3C[]           = "ANIMPLAY=insane";
static char LECMODULE_INSANE_ANIMPLAY_62DB4C[] = "LECMODULE=insane_animplay";
static char DEBUG_INSANE_ANIMPLAY_62DB68[]     = "DEBUG=insane_animplay";

static char MEMORY_WORKSPACE_62DB80[]  = "MEMORY.workspace";
static char VIRTHERC_DEBUG_62DB94[]    = "VIRTHERC.debug";
static char STREAMER_SPOOLER_62DBA4[]  = "STREAMER.spooler";
static char ANIM_FRAME_RENDER_62DBB8[] = "ANIMFRAME.render";
static char BITMAP_BUFFERS_62DBCC[]    = "BITMAP.buffers";
static char TIMER_CLOCKS_62DBDC[]      = "TIMER.clocks";
static char SOUND_LIPSYNC_62DBEC[]     = "SOUND.lipsync";

/* The names of the five Startup messages are one service off (the constant
   named ..._STREAMER_SERVICES_62DBFC holds the memory message, etc.); the
   names are kept as given. */
static const char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_STREAMER_SERVICES_62DBFC[] =
    "AnimPlay Module: Cannot allocate memory services.";
static const char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_ANIMFRAME_SERVICES_62DC30[] =
    "AnimPlay Module: Cannot allocate streamer services.";
static const char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_BITMAP_SERVVICES_62DC64[] =
    "AnimPlay Module: Cannot allocate animframe services.";
static const char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_62DC9C[] =
    "AnimPlay Module: Cannot allocate bitmap services.";
static const char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_TIMER_SERVICES_62DCD0[] =
    "AnimPlay Module: Cannot allocate timer services.";
static const char CANNOT_ALLOCATE_RENDER_BITMAP_62DD04[] =
    "Cannot allocate render bitmap.";
static const char PCPLAY_C_62DD24[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pcplay.c";
static char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_FRAME_TIMER_62DD4C[] =
    "AnimPlay Module: Cannot allocate frame timer";
static char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_SYNC_TIMER_62DD7C[] =
    "AnimPlay Module: Cannot allocate sync timer";
static char ANIM_PLAY_MODULE_CANNOT_OPEN_FILE_S_62DDA8[] =
    "AnimPlay Module: Cannot open file %s";
static char ANIM_PLAY_MODULE_CANNOT_INIT_ANIMATION_MODULE_62DDD0[] =
    "AnimPlay Module: Cannot init Animation module";
static char ANIM_PLAY_MODULE_CANNOT_ALLOCATE_STREAMER_BUFFERS_62DE00[] =
    "AnimPlay Module: Cannot allocate streamer buffers";
static const char PCPLAY_C_62DE34[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pcplay.c";
static const char PCPLAY_C_62DE5C[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pcplay.c";

static char BUFFER_LD_62DE84[]                = "Buffer:      %ld%%    \n";
static char FRAME_DELAY_LD_LD_TARGET_62DE9C[] = "Frame Delay: %ld (%ld target)     \n";
static char SYNC_TICKS_LD_62DEC0[]            = "Sync Ticks:  %ld    \n";
static char STATE________D_____62DED8[]       = "State:       %d    \n";

static const char INSANE_ANIMPLAY_62DEF0[]                 = "Insane AnimPlay";
static const char INSANE_ANIMPLAY_DEBUG_INTERFACE_62DF00[] = "Insane AnimPlay Debug Interface";
static const char THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_INSANE_ANIMATION_MODULE_62DF20[] =
    "This is the debugging interface for the Insane Animation module.";

/* ------------------------------------------------------------------ */
/*  Module vtables + globals (Pcplay.c .data / .bss).                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable animplay_ModuleVtable_62DAA0 = {
    &animplay_InitAnimplayModule_509C60,
    &animplay_Shutdown_509CD2,
    &animplay_Startup_509D09,
    &animplay_Cleanup_509E6F,
};

/* The 13-slot ANIMPLAY service vtable (0x62DAB0), followed by a zero dword
   at 0x62DAE4 (no xrefs). The module itself calls SetFrameRate (slot 10)
   and ResetSync (slot 11) through this table (0x50D0B4, 0x50D0C1,
   0x50D02D). */
struct insane_animplay_vtable animplay_AnimplayVtable_62DAB0 = {
    &animplay_Play_509F06,
    &animplay_Open_50A112,
    &animplay_GetElapsedMs_50A363,
    &animplay_DecodeFrame_50A385,
    &animplay_RenderFrame_50A446,
    &animplay_Close_50A477,
    &animplay_GetHasRange_50D0CC,
    &animplay_ResetAndAbort_50D0D7,
    &animplay_OpenFile_50D0ED,
    &animplay_SetPauseState_50D169,
    &animplay_SetFrameRate_50A51A,
    &animplay_ResetSync_50A578,
    &animplay_IsBusy_50A5A8,
};

/* 3-slot DEBUG diagnostics vtable (0x62DAE8). */
struct insane_debug_vtable animplay_DebugVtable_62DAE8 = {
    &animplay_dbg_GetInfo_50AAB0,
    &animplay_dbg_SetFlags_50AAEC,
    &animplay_dbg_GetFlags_50AAF9,
};

static int animplay_StreamBufMultiplier_62DAF4 = 8;

struct insane_bitmap_vtable      *animplay_BitmapService_6B0F3C;
static int                        animplay_DefaultFrameCount_6B0F40;
static int                        animplay_DefaultBufferSize_6B0F44;
struct timer_vtable              *animplay_TimerService_6B0F48;
void                             *animplay_Config_6B0F4C;
void                             *animplay_SoundService_6B0F50;
static int                        animplay_DebugFlags_6B0F54;
static int                        animplay_SoundActive_6B0F58;
static char                       animplay_dbg_EmptyString_6B0F5C[4];
struct virtherc_vtable     *animplay_VirthercService_708668;
struct animframe_vtable          *animplay_AnimFrameService_70866C;
struct streamer_vtable           *animplay_StreamerService_708670;
struct memory_buffers_vtable     *animplay_MemoryService_708674;
struct lec_share                 *animplay_Share_708678;


/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                   */
/* ------------------------------------------------------------------ */

int __cdecl animplay_InitAnimplayModule_509C60(struct lec_share *share, void *param)
{
    animplay_Share_708678 = share;
    animplay_Config_6B0F4C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_ANIMPLAY_62DAF8, &animplay_ModuleVtable_62DAA0);
    animplay_Share_708678->RegisterService_50BB16(ANIM_PLAY_INSANE_62DB14, &animplay_AnimplayVtable_62DAB0);
    animplay_Share_708678->RegisterService_50BB16(DEBUG_INSANE_ANIMPLAY_62DB24, &animplay_DebugVtable_62DAE8);
    animplay_DefaultBufferSize_6B0F44 = 307200;
    animplay_DefaultFrameCount_6B0F40 = 1000;
    return 0;
}

/* 55 8bec 83c8ff 5d c3: no code or data xrefs. */
int __cdecl animplay_sub_509CCA(void)
{
    return -1;
}

int __cdecl animplay_Shutdown_509CD2(void)
{
    animplay_Share_708678->UnregisterService_50BBDE(ANIMPLAY_INSANE_62DB3C);
    animplay_Share_708678->UnregisterService_50BBDE(LECMODULE_INSANE_ANIMPLAY_62DB4C);
    return animplay_Share_708678->UnregisterService_50BBDE(DEBUG_INSANE_ANIMPLAY_62DB68);
}

int __cdecl animplay_Startup_509D09(void)
{
    animplay_MemoryService_708674 =
        animplay_Share_708678->GetService_50BC78(MEMORY_WORKSPACE_62DB80, animplay_Config_6B0F4C);
    animplay_VirthercService_708668 =
        animplay_Share_708678->GetService_50BC78(VIRTHERC_DEBUG_62DB94, animplay_Config_6B0F4C);
    animplay_StreamerService_708670 =
        animplay_Share_708678->GetService_50BC78(STREAMER_SPOOLER_62DBA4, animplay_Config_6B0F4C);
    animplay_AnimFrameService_70866C =
        animplay_Share_708678->GetService_50BC78(ANIM_FRAME_RENDER_62DBB8, animplay_Config_6B0F4C);
    animplay_BitmapService_6B0F3C =
        animplay_Share_708678->GetService_50BC78(BITMAP_BUFFERS_62DBCC, animplay_Config_6B0F4C);
    animplay_TimerService_6B0F48 =
        animplay_Share_708678->GetService_50BC78(TIMER_CLOCKS_62DBDC, animplay_Config_6B0F4C);
    animplay_SoundService_6B0F50 =
        animplay_Share_708678->GetService_50BC78(SOUND_LIPSYNC_62DBEC, animplay_Config_6B0F4C);
    if ( animplay_MemoryService_708674 )
    {
        if ( animplay_StreamerService_708670 )
        {
            if ( animplay_AnimFrameService_70866C )
            {
                if ( animplay_BitmapService_6B0F3C )
                {
                    if ( animplay_TimerService_6B0F48 )
                    {
                        return 0;
                    }
                    else
                    {
                        animplay_Share_708678->Printf_50C66C(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_TIMER_SERVICES_62DCD0);
                        return -1;
                    }
                }
                else
                {
                    animplay_Share_708678->Printf_50C66C(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_62DC9C);
                    return -1;
                }
            }
            else
            {
                animplay_Share_708678->Printf_50C66C(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_BITMAP_SERVVICES_62DC64);
                return -1;
            }
        }
        else
        {
            animplay_Share_708678->Printf_50C66C(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_ANIMFRAME_SERVICES_62DC30);
            return -1;
        }
    }
    else
    {
        animplay_Share_708678->Printf_50C66C(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_STREAMER_SERVICES_62DBFC);
        return -1;
    }
}

void __cdecl animplay_Cleanup_509E6F(void)
{
    animplay_Share_708678->ReleaseService_50BDBD(animplay_MemoryService_708674);
    animplay_Share_708678->ReleaseService_50BDBD(animplay_StreamerService_708670);
    animplay_Share_708678->ReleaseService_50BDBD(animplay_AnimFrameService_70866C);
    animplay_Share_708678->ReleaseService_50BDBD(animplay_BitmapService_6B0F3C);
    animplay_Share_708678->ReleaseService_50BDBD(animplay_TimerService_6B0F48);
    if ( animplay_VirthercService_708668 )
        animplay_Share_708678->ReleaseService_50BDBD(animplay_VirthercService_708668);
    if ( animplay_SoundService_6B0F50 )
        animplay_Share_708678->ReleaseService_50BDBD(animplay_SoundService_6B0F50);
}

/* ------------------------------------------------------------------ */
/*  Playback control (Play / Open / Close / timing).                   */
/* ------------------------------------------------------------------ */

/* The original is __usercall with EBX at entry; EBX is never read (every
   callee is __cdecl), so the port signature is the cdecl stack signature. */
int __cdecl animplay_Play_509F06(
        char *source,
        int fps,
        int param,
        int dstX,
        int dstY,
        int bitmapWidth,
        int bitmapHeight,
        int decodeParam1,
        int decodeParam2,
        animplay_frame_callback frameCallback,
        int loopCount,
        int streamerParam1,
        int streamerParam2)
{
    int abortBefore;
    int openStatus;
    struct insane_bitmap *renderBitmap;
    int paletteFlags;
    int frameFlags;
    int decodeState;
    struct animplay_handle *handle;
    hal_color_rgba palette[256];  /* [ebp-404h] 1024 bytes */
    int loopsLeft;

    /* loopCount is never 0 below, so Open always runs at least once and
       openStatus is always assigned before the return; the initialiser only
       silences the possibly-uninitialised diagnostic. */
    openStatus = 0;
    paletteFlags = 0;
    frameFlags = 0;
    if ( !fps )
        fps = 15;                                   /* fps 0 -> 15 */
    /* render bitmap with pixel format -1 */
    if ( animplay_BitmapService_6B0F3C->Create_50D2C7(&renderBitmap, bitmapWidth, bitmapHeight, -1) )
    {
        animplay_Share_708678->Printf_50C66C(CANNOT_ALLOCATE_RENDER_BITMAP_62DD04);
        return -1;
    }
    if ( !loopCount )
        loopCount = -1;                             /* loopCount 0 -> -1, i.e. about 2^32 plays */
    loopsLeft = loopCount;
LABEL_8:
    for ( ;; )
    {
        if ( loopsLeft-- )
        {
            openStatus = animplay_Open_50A112(&handle, source, fps, streamerParam1, streamerParam2, param);
            /* An Open failure retries on the next iteration; with loopCount 0
               a missing file spins about 2^32 times, and Play returns the
               last Open result -- original behaviour, kept. */
            if ( openStatus )
                continue;
            while ( 1 )
            {
                paletteFlags = 0;
                frameFlags = 0;
                decodeState = animplay_DecodeFrame_50A385(
                                  handle,
                                  renderBitmap,
                                  NULL,             /* clipRect: whole bitmap */
                                  0,
                                  0,
                                  palette,
                                  &frameFlags,
                                  &paletteFlags,
                                  decodeParam1,
                                  decodeParam2);
                if ( !decodeState || decodeState == 2 || decodeState == 1 )
                {
                    if ( frameCallback )
                    {
                        abortBefore = handle->abortFlag;
                        frameCallback(handle, renderBitmap, palette, frameFlags, paletteFlags);
                        if ( !abortBefore )
                        {
                            if ( handle->abortFlag )
                            {
                                loopsLeft = 0;
LABEL_20:
                                animplay_Close_50A477(&handle);
                                goto LABEL_8;
                            }
                        }
                    }
                    animplay_RenderFrame_50A446(handle, renderBitmap, 0, dstX, dstY,
                                                palette, frameFlags, paletteFlags, param);
                }
                if ( decodeState < 0 || decodeState == 4 )
                    goto LABEL_20;
            }
        }
        break;
    }
    animplay_BitmapService_6B0F3C->Free_50DAE8(&renderBitmap);
    return openStatus;
}

int __cdecl animplay_Open_50A112(
        struct animplay_handle **outHandle,
        char *filename,
        int fps,
        int streamerParam1,
        int streamerParam2,
        int param)
{
    struct animplay_handle *handle;

    /* Allocation tag Pcplay.c line 317 (0x50A116 push 13Dh, 0x50A11B push
       offset PCPLAY_C_62DD24); the failure Free below uses line 369. */
    handle = animplay_MemoryService_708674->Alloc_55032D(112, PCPLAY_C_62DD24, 317);
    if ( handle != 0 )
    {
        if ( animplay_StreamerService_708670->Open_51D6FD(
                 (struct streamer_handle **)&handle->streamer, streamerParam1, streamerParam2) )
        {
            if ( animplay_VirthercService_708668 && (animplay_DebugFlags_6B0F54 & 0x20000) != 0 )
                animplay_VirthercService_708668->Printf_5B8A7E(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_STREAMER_BUFFERS_62DE00);
        }
        else
        {
            handle->param = param;
            handle->frameInterval = 1193180 / fps;
            handle->adjustedInterval = 1193180 / fps;
            handle->syncTicks = 0;
            handle->skipRender = 0;
            handle->frameState = 0;
            handle->started = 0;
            *outHandle = handle;
            if ( animplay_InitAnim_50C7F0(*outHandle) )
            {
                /* This print and the open-file print below call VIRTHERC
                   without the NULL / DebugFlags check (0x50A2C5, 0x50A2E5)
                   -- original behaviour, kept. */
                animplay_VirthercService_708668->Printf_5B8A7E(ANIM_PLAY_MODULE_CANNOT_INIT_ANIMATION_MODULE_62DDD0);
            }
            else
            {
                if ( animplay_OpenFile_50D0ED(*outHandle, filename, param, -1, -1, 0) )
                {
                    animplay_VirthercService_708668->Printf_5B8A7E(ANIM_PLAY_MODULE_CANNOT_OPEN_FILE_S_62DDA8, filename);
                }
                else
                {
                    /* Both timers get the handle as userData; the dispatcher
                       hands it to the callback as its 2nd parameter. */
                    handle->syncTimer = animplay_TimerService_6B0F48->Create_552C18(
                                            (void *)&animplay_SyncTimerCallback_50A9F5, 1, 2, (int)(intptr_t)handle);
                    if ( handle->syncTimer )
                    {
                        handle->frameTimer = animplay_TimerService_6B0F48->Create_552C18(
                                                 (void *)&animplay_FrameTimerCallback_50AA09,
                                                 handle->frameInterval, 8, (int)(intptr_t)handle);
                        if ( handle->frameTimer )
                        {
                            handle->stopped = 0;
                            return 0;
                        }
                        if ( animplay_VirthercService_708668 && (animplay_DebugFlags_6B0F54 & 0x20000) != 0 )
                            animplay_VirthercService_708668->Printf_5B8A7E(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_FRAME_TIMER_62DD4C);
                        animplay_TimerService_6B0F48->Destroy_552CD7(handle->syncTimer);
                    }
                    else if ( animplay_VirthercService_708668 && (animplay_DebugFlags_6B0F54 & 0x20000) != 0 )
                    {
                        animplay_VirthercService_708668->Printf_5B8A7E(ANIM_PLAY_MODULE_CANNOT_ALLOCATE_SYNC_TIMER_62DD7C);
                    }
                }
                animplay_CleanupAnim_50C864(*outHandle);
            }
            animplay_StreamerService_708670->Close_51D815((struct streamer_handle **)&handle->streamer);
        }
        if ( handle )
            animplay_MemoryService_708674->Free_550477(handle, PCPLAY_C_62DE34, 369);
    }
    *outHandle = 0;
    return -1;
}

int __cdecl animplay_GetElapsedMs_50A363(struct animplay_handle *handle)
{
    /* Current frame interval in ms: imul 1000, signed idiv 1193180. */
    return 1000 * handle->adjustedInterval / 1193180;
}

int __cdecl animplay_DecodeFrame_50A385(
        struct animplay_handle *handle,
        struct insane_bitmap *renderBitmap,
        struct rect_xywh *clipRect,
        int dstX,
        int dstY,
        hal_color_rgba *palette,
        int *outFrameFlags,
        int *outPaletteFlags,
        int decodeParam1,
        int decodeParam2)
{
    int fillPercent;

    if ( handle->stopped )
        return -1;
    fillPercent = animplay_StreamerService_708670->GetFillPercent_51DF9F((struct streamer_handle *)handle->streamer);
    if ( fillPercent <= 60 || animplay_StreamBufMultiplier_62DAF4 <= 4 )
    {
        if ( fillPercent < 60 && animplay_StreamBufMultiplier_62DAF4 < 12 )
            ++animplay_StreamBufMultiplier_62DAF4;
    }
    else
    {
        --animplay_StreamBufMultiplier_62DAF4;
    }
    animplay_StreamerService_708670->FillBuffer_51D92B(
        (struct streamer_handle *)handle->streamer, animplay_StreamBufMultiplier_62DAF4 << 11);
    return animplay_DecodeFrameInternal_50A5DD(handle, renderBitmap, clipRect, dstX, dstY, palette,
                                               outFrameFlags, outPaletteFlags, decodeParam1, decodeParam2);
}

int __cdecl animplay_RenderFrame_50A446(
        struct animplay_handle *handle,
        struct insane_bitmap *renderBitmap,
        struct rect_xywh *clipRect,
        int dstX,
        int dstY,
        hal_color_rgba *palette,
        int frameFlags,
        int paletteFlags,
        int controlFlags)
{
    (void)handle;
    /* 8 dword pushes + add esp,20h; the function returns Present's EAX
       residue. Present is void, so the port returns 0 (no caller reads it). */
    animplay_AnimFrameService_70866C->Present_509B4D(
        (int)(intptr_t)renderBitmap, clipRect, dstX, dstY, (int)(intptr_t)palette,
        (char)frameFlags, (char)paletteFlags, (short)controlFlags);
    return 0;
}

int __cdecl animplay_Close_50A477(struct animplay_handle **handlePtr)
{
    struct animplay_handle *handle;

    handle = *handlePtr;
    animplay_TimerService_6B0F48->Destroy_552CD7((*handlePtr)->syncTimer);
    animplay_TimerService_6B0F48->Destroy_552CD7(handle->frameTimer);
    if ( animplay_SoundActive_6B0F58 && animplay_SoundService_6B0F50 )
        ((int (__cdecl **)(void))animplay_SoundService_6B0F50)[3]();   /* SOUND slot +0x0C (stop) */
    animplay_CleanupAnim_50C864(handle);
    animplay_StreamerService_708670->Close_51D815((struct streamer_handle **)&handle->streamer);
    if ( *handlePtr )
        animplay_MemoryService_708674->Free_550477(*handlePtr, PCPLAY_C_62DE5C, 464);
    *handlePtr = 0;
    return animplay_AnimFrameService_70866C->ResetDecoders_5091CB();
}

int __cdecl animplay_SetFrameRate_50A51A(struct animplay_handle *handle, int fps)
{
    handle->frameInterval = 1193180 / fps;
    handle->adjustedInterval = 1193180 / fps;
    animplay_TimerService_6B0F48->SetInterval_552CF8(handle->syncTimer, handle->adjustedInterval);
    return animplay_TimerService_6B0F48->SetInterval_552CF8(handle->frameTimer, handle->frameInterval);
}

int __cdecl animplay_ResetSync_50A578(struct animplay_handle *handle)
{
    handle->syncTicks = 0;
    return animplay_TimerService_6B0F48->SetInterval_552CF8(handle->syncTimer, handle->adjustedInterval);
}

BOOL __cdecl animplay_IsBusy_50A5A8(struct animplay_handle *handle)
{
    return handle->frameState == 5 || handle->frameReady;
}

/* ------------------------------------------------------------------ */
/*  Adaptive frame decode pacing.                                       */
/* ------------------------------------------------------------------ */

int __cdecl animplay_DecodeFrameInternal_50A5DD(
        struct animplay_handle *handle,
        struct insane_bitmap *renderBitmap,
        struct rect_xywh *clipRect,
        int dstX,
        int dstY,
        hal_color_rgba *palette,
        int *outFrameFlags,
        int *outPaletteFlags,
        int decodeParam1,
        int decodeParam2)
{
    int skipFlags;
    int screenWidth;
    int renderFlags;
    int fillPercent;

    if ( handle->frameState == 5 )
    {
        handle->frameState = animplay_ProcessFrame_50C869(
                                 handle, renderBitmap, clipRect, dstX, dstY, palette,
                                 outFrameFlags, outPaletteFlags, handle->param, decodeParam1, decodeParam2);
        if ( handle->frameState < 0 )
            handle->stopped = 1;
        return handle->frameState;
    }
    else if ( handle->frameReady )
    {
        fillPercent = animplay_StreamerService_708670->GetFillPercent_51DF9F((struct streamer_handle *)handle->streamer);
        --handle->syncTicks;
        handle->frameReady = 0;
        /* Interval arithmetic is integer: signed divisions by 16 and 8, the
           average by sar 1, the cap 4*frameInterval/3 by idiv. */
        if ( handle->syncTicks > 0 || handle->frameState == 2 || handle->frameState == 3 || handle->frameState == 4 )
        {
            if ( handle->adjustedInterval > handle->frameInterval )
                handle->adjustedInterval = handle->frameInterval;
            if ( handle->syncTicks == 1 )
                handle->adjustedInterval -= handle->frameInterval / 16;
            else
                handle->adjustedInterval -= handle->frameInterval / 8;
            if ( handle->adjustedInterval < 1 )
                handle->adjustedInterval = 1;
        }
        else if ( handle->syncTicks >= 0 )
        {
            if ( !handle->syncTicks )
            {
                handle->adjustedInterval = (handle->frameInterval + handle->adjustedInterval) >> 1;
                if ( handle->adjustedInterval <= handle->frameInterval / 8 + handle->frameInterval )
                {
                    if ( handle->adjustedInterval >= handle->frameInterval - handle->frameInterval / 8 )
                        handle->adjustedInterval = handle->frameInterval;
                    else
                        handle->adjustedInterval += handle->frameInterval / 8;
                }
                else
                {
                    handle->adjustedInterval -= handle->frameInterval / 8;
                }
            }
        }
        else
        {
            if ( handle->adjustedInterval < handle->frameInterval )
                handle->adjustedInterval = handle->frameInterval;
            if ( handle->syncTicks == -1 )
                handle->adjustedInterval += handle->frameInterval / 16;
            else
                handle->adjustedInterval += handle->frameInterval / 8;
            if ( handle->adjustedInterval > 4 * handle->frameInterval / 3 )
                handle->adjustedInterval = 4 * handle->frameInterval / 3;
        }
        animplay_TimerService_6B0F48->SetInterval_552CF8(handle->syncTimer, handle->adjustedInterval);
        if ( handle->syncTicks <= 1 )
        {
            if ( handle->syncTicks < 0 )
                handle->skipRender = 0;
        }
        else
        {
            handle->skipRender = 1;
        }
        if ( !handle->skipRender || (handle->param & 2) != 0 )
        {
            renderFlags = handle->param;
        }
        else
        {
            skipFlags = handle->param;          /* skip render: renderFlags = param | 0x8000 (BYTE1 |= 0x80) */
            skipFlags |= 0x8000;
            renderFlags = skipFlags;
        }
        handle->frameState = animplay_ProcessFrame_50C869(
                                 handle, renderBitmap, clipRect, dstX, dstY, palette,
                                 outFrameFlags, outPaletteFlags, renderFlags, decodeParam1, decodeParam2);
        if ( animplay_VirthercService_708668 && (animplay_DebugFlags_6B0F54 & 0xC0000000) != 0 )
        {
            /* Timing dump (0x50A931..0x50A9BB): clear rows 10..13 with
               DrawBox(0, 10, GetWidth(), 4, ' '), home the cursor to row 10,
               then four Printf lines. */
            screenWidth = animplay_VirthercService_708668->GetWidth_5B8C20();
            animplay_VirthercService_708668->DrawBox_5B8BE8(0, 10, screenWidth, 4, ' ');
            animplay_VirthercService_708668->SetCursor_5B89A6(0, 10);
            animplay_VirthercService_708668->Printf_5B8A7E(BUFFER_LD_62DE84, fillPercent);
            animplay_VirthercService_708668->Printf_5B8A7E(
                FRAME_DELAY_LD_LD_TARGET_62DE9C, handle->adjustedInterval, handle->frameInterval);
            animplay_VirthercService_708668->Printf_5B8A7E(SYNC_TICKS_LD_62DEC0, handle->syncTicks);
            animplay_VirthercService_708668->Printf_5B8A7E(STATE________D_____62DED8, handle->frameState);
        }
        if ( handle->frameState < 0 )
            handle->stopped = 1;
        if ( handle->frameState == 1 )
            handle->started = 1;
        return handle->frameState;
    }
    else
    {
        return 6;
    }
}

/* ------------------------------------------------------------------ */
/*  Timer callbacks.                                                   */
/* ------------------------------------------------------------------ */

int __cdecl animplay_SyncTimerCallback_50A9F5(int timerId, struct animplay_handle *handle)
{
    int status;

    (void)timerId;
    status = (int)(intptr_t)handle;
    ++handle->frameReady;
    return status;
}

int __cdecl animplay_FrameTimerCallback_50AA09(int timerId, struct animplay_handle *handle)
{
    int status;

    (void)timerId;
    status = (int)(intptr_t)handle;
    if ( handle->started )
    {
        status = handle->param & 1;
        if ( !status || animplay_SoundActive_6B0F58 || handle->syncTicks < 7 )
        {
            if ( animplay_SoundActive_6B0F58 )
            {
                status = (int)(intptr_t)handle;
                if ( handle->syncTicks < 0 )
                {
                    animplay_SoundActive_6B0F58 = 0;
                    if ( animplay_SoundService_6B0F50 )
                        status = ((int (__cdecl **)(void))animplay_SoundService_6B0F50)[3]();   /* SOUND +0x0C stop */
                }
            }
        }
        else
        {
            animplay_SoundActive_6B0F58 = 1;
            if ( animplay_SoundService_6B0F50 )
                status = ((int (__cdecl **)(void))animplay_SoundService_6B0F50)[2]();       /* SOUND +0x08 start */
        }
        /* syncTicks counts due frames; capped at 20 only while no sound is
           active -- original behaviour, kept. */
        if ( handle->syncTicks < 20 && !animplay_SoundActive_6B0F58 )
        {
            status = (int)(intptr_t)handle;
            ++handle->syncTicks;
        }
    }
    return status;
}

/* ------------------------------------------------------------------ */
/*  DEBUG diagnostics slots.                                           */
/* ------------------------------------------------------------------ */

char *__cdecl animplay_dbg_GetInfo_50AAB0(int query)
{
    switch ( query )
    {
        case 0:
            return (char *)INSANE_ANIMPLAY_62DEF0;
        case 1:
            return (char *)INSANE_ANIMPLAY_DEBUG_INTERFACE_62DF00;
        case 2:
            return (char *)THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_INSANE_ANIMATION_MODULE_62DF20;
    }
    return animplay_dbg_EmptyString_6B0F5C;
}

int __cdecl animplay_dbg_SetFlags_50AAEC(int flags)
{
    animplay_DebugFlags_6B0F54 = flags;
    return flags;
}

int __cdecl animplay_dbg_GetFlags_50AAF9(void)
{
    return animplay_DebugFlags_6B0F54;
}
