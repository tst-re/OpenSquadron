#pragma once

/**
 * @file animplay.h
 * @brief ANIMPLAY -- the INSANE animation player (publisher of the
 *        @c ANIMPLAY=insane service / @ref insane_AnimPlay_708610, the
 *        13-slot @ref insane_animplay_vtable the SANIM driver consumes).
 *
 * ANIMPLAY is a timer-driven SANM-stream player. @c Open allocates a
 * 112-byte @ref animplay_handle, binds a STREAMER spooler to the source
 * file, initialises the per-stream state and creates two TIMER callbacks
 * (a sync timer + a frame timer) for frame pacing. @c DecodeFrame /
 * @ref animplay_ProcessFrame_50C869 read the next chunk from the streamer
 * and dispatch it by FourCC (FLHD / ANNO / SHDR / FRME / paws / wait /
 * end ); a FRME chunk is decoded through the ANIMFRAME service
 * (@ref animplay_DisplayFrame_50CF9D), which drives the registered
 * blocky16 codec. @c RenderFrame forwards to ANIMFRAME's Present; @c
 * Close destroys the timers, stops sound, tears down the stream + handle.
 *
 * The decode/render loop never touches the codec directly: it pulls frames
 * via the STREAMER service, decodes them via the ANIMFRAME service, and
 * paces them via the TIMER service -- all resolved at Startup through the
 * LecShare service registry. Timing is integer only (PIT ticks, idiv).
 *
 * Namespace prefix: animplay_
 * Original source files: Pcplay.c (F:\btm\INSANE\source\ANIMATE\Pcplay.c,
 * 0x509C60..0x50AB03) and a second object linked after LECSHARE
 * (0x50C7F0..0x50D1C5, source name unknown; port: animplay_anim.c).
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint16_t, int16_t, uint8_t */
#include <windows.h>          /* BOOL */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/streamer.h"  /* struct streamer_vtable */
#include "insane/timer.h"     /* struct timer_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap_vtable, struct insane_bitmap, struct rect_xywh */
#include "hal/types.h"        /* struct hal_color_rgba */
#include "insane/services.h"  /* struct insane_animplay_vtable, struct insane_debug_vtable, animplay_frame_callback */

#ifdef __cplusplus
extern "C" {
#endif

/* Service vtables owned by other headers (complete in animplay.c):
   struct animframe_vtable       -- animframe/animframe.h (ANIMFRAME.render)
   struct virtherc_vtable        -- insane/services.h (VIRTHERC.debug)     */
struct animframe_vtable;
struct virtherc_vtable;

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 112-byte animation-playback handle (Pcplay.c, Alloc 0x70 at 0x50A120).
 *
 * One per open stream. Holds the two TIMER ids, the bound STREAMER handle,
 * the SANM decode state-machine cursor (@c chunkType is the current
 * FourCC), the frame range/skip bookkeeping and the adaptive timing
 * accumulators that @ref animplay_DecodeFrameInternal_50A5DD nudges to
 * keep playback in sync.
 *
 * Original: animplay_handle (Pcplay.c).
 */
struct animplay_handle {
    int syncTimer;          /**< +0x00 TIMER id (sync pacing). */
    int frameTimer;         /**< +0x04 TIMER id (frame pacing). */
    int param;              /**< +0x08 Open-time render param (bit 0 lip-sync, bit 1 no skip flag). */
    int headerFlags;        /**< +0x0C configFlags latched by the SHDR chunk. */
    int stopped;            /**< +0x10 Set on a fatal decode error. */
    int frameReady;         /**< +0x14 Bumped by the sync-timer callback. */
    int syncTicks;          /**< +0x18 Due-frame counter (frame timer ++, decode --). */
    int frameInterval;      /**< +0x1C Nominal PIT interval (1193180 / fps). */
    int adjustedInterval;   /**< +0x20 Current (drift-adjusted) interval. */
    int chunkData;          /**< +0x24 Last chunk payload pointer (-1 = pending, -2 = error, 0 = end). */
    int currentFrame;       /**< +0x28 Frame cursor. */
    int totalFrames;        /**< +0x2C Frame count (from SHDR, sign-extended). */
    int chunkSize;          /**< +0x30 Size of the current chunk (rounded up to even). */
    int chunkType;          /**< +0x34 Current FourCC state-machine cursor. */
    int hasRange;           /**< +0x38 Frame-range active flag. */
    int configFlags;        /**< +0x3C Config bits (bit 3 = keep frame rate, bit 13 = keep palette). */
    int forceEnd;           /**< +0x40 Treat the stream as complete. */
    int looping;            /**< +0x44 Looping (replay from the ANIMFRAME preload). */
    int skipUntilFrame;     /**< +0x48 Seek-to-frame target (-1 = inactive). */
    int rangeStart;         /**< +0x4C Range start frame. */
    int rangeLength;        /**< +0x50 Range length (-1 = unlimited). */
    int abortFlag;          /**< +0x54 Abort request (consumed by ProcessFrame). */
    int pauseState;         /**< +0x58 Pause state (0 = play, 1 = paused, 3 = pause after this frame). */
    int field_5C;           /**< +0x5C Never accessed. */
    int streamer;           /**< +0x60 Bound STREAMER handle. */
    int skipRender;         /**< +0x64 Skip-render (catch-up) flag. */
    int frameState;         /**< +0x68 Last ProcessFrame result. */
    int started;            /**< +0x6C Set once ProcessFrame returned 1 (early frame); gates the frame timer. */
};
_Static_assert(sizeof(struct animplay_handle) == 112, "animplay_handle must be 112 bytes");
_Static_assert(offsetof(struct animplay_handle, headerFlags) == 0x0C, "headerFlags @ 0x0C");
_Static_assert(offsetof(struct animplay_handle, syncTicks) == 0x18, "syncTicks @ 0x18");
_Static_assert(offsetof(struct animplay_handle, chunkData) == 0x24, "chunkData @ 0x24");
_Static_assert(offsetof(struct animplay_handle, totalFrames) == 0x2C, "totalFrames @ 0x2C");
_Static_assert(offsetof(struct animplay_handle, chunkType) == 0x34, "chunkType @ 0x34");
_Static_assert(offsetof(struct animplay_handle, configFlags) == 0x3C, "configFlags @ 0x3C");
_Static_assert(offsetof(struct animplay_handle, abortFlag) == 0x54, "abortFlag @ 0x54");
_Static_assert(offsetof(struct animplay_handle, streamer) == 0x60, "streamer @ 0x60");
_Static_assert(offsetof(struct animplay_handle, frameState) == 0x68, "frameState @ 0x68");
_Static_assert(offsetof(struct animplay_handle, started) == 0x6C, "started @ 0x6C");

/**
 * @brief SANM 'SHDR' chunk payload (1062 bytes, packed, little-endian).
 *
 * Read by @ref animplay_ProcessSoundHeader_50D03C: the frame count is a
 * signed word (movsx at 0x50D083), the frame rate is
 * 1000000 / @c usPerFrame with a signed idiv (0x50D0AC; COVER.SNM 66667 ->
 * 14 fps), the palette is copied from +0x16 (1024 bytes).
 *
 * @c palette is 256 @c hal_color_rgba entries (1024 bytes).
 *
 * Original: sanm_shdr (SANM file format).
 */
#pragma pack(push, 1)
struct sanm_shdr {
    uint16_t version;           /**< +0x000 */
    int16_t  frameCount;        /**< +0x002 signed (movsx) */
    uint8_t  field_04[4];       /**< +0x004 */
    uint16_t width;             /**< +0x008 */
    uint16_t height;            /**< +0x00A */
    uint16_t field_0C;          /**< +0x00C (3 in the shipped files) */
    int32_t  usPerFrame;        /**< +0x00E microseconds per frame (signed idiv) */
    uint32_t maxFrameSize;      /**< +0x012 largest FRME + 1 */
    hal_color_rgba palette[256]; /**< +0x016 */
    uint8_t  field_416[16];     /**< +0x416 */
};
#pragma pack(pop)
_Static_assert(sizeof(struct sanm_shdr) == 1062, "sanm_shdr must be 1062 bytes");
_Static_assert(offsetof(struct sanm_shdr, frameCount) == 0x02, "frameCount @ 0x02");
_Static_assert(offsetof(struct sanm_shdr, field_04) == 0x04, "field_04 @ 0x04");
_Static_assert(offsetof(struct sanm_shdr, width) == 0x08, "width @ 0x08");
_Static_assert(offsetof(struct sanm_shdr, height) == 0x0A, "height @ 0x0A");
_Static_assert(offsetof(struct sanm_shdr, field_0C) == 0x0C, "field_0C @ 0x0C");
_Static_assert(offsetof(struct sanm_shdr, usPerFrame) == 0x0E, "usPerFrame @ 0x0E");
_Static_assert(offsetof(struct sanm_shdr, maxFrameSize) == 0x12, "maxFrameSize @ 0x12");
_Static_assert(offsetof(struct sanm_shdr, palette) == 0x16, "palette @ 0x16");
_Static_assert(offsetof(struct sanm_shdr, field_416) == 0x416, "field_416 @ 0x416");

/* ------------------------------------------------------------------ */
/*  Module vtables + service pointers (defined in animplay.c).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under
 *        @c LECMODULE=insane_animplay.
 *
 * Original: animplay_ModuleVtable (Pcplay.c @ 0x62DAA0).
 */
extern struct lec_module_vtable animplay_ModuleVtable_62DAA0;

/**
 * @brief 13-slot ANIMPLAY service vtable registered under
 *        @c ANIMPLAY=insane (and bound into @ref insane_AnimPlay_708610).
 *
 * Original: animplay_AnimplayVtable (Pcplay.c @ 0x62DAB0).
 */
extern struct insane_animplay_vtable animplay_AnimplayVtable_62DAB0;

/**
 * @brief 3-slot DEBUG service vtable registered under
 *        @c DEBUG=insane_animplay.
 *
 * Original: animplay_DebugVtable (Pcplay.c @ 0x62DAE8).
 */
extern struct insane_debug_vtable animplay_DebugVtable_62DAE8;

/* Services resolved at Startup + the cached share/config. */
extern struct insane_bitmap_vtable        *animplay_BitmapService_6B0F3C;
extern struct timer_vtable                *animplay_TimerService_6B0F48;
extern void                               *animplay_Config_6B0F4C;
extern void                               *animplay_SoundService_6B0F50;
extern struct virtherc_vtable       *animplay_VirthercService_708668;
extern struct animframe_vtable            *animplay_AnimFrameService_70866C;
extern struct streamer_vtable             *animplay_StreamerService_708670;
extern struct memory_buffers_vtable       *animplay_MemoryService_708674;
extern struct lec_share                   *animplay_Share_708678;

/* ------------------------------------------------------------------ */
/*  Public API -- module lifecycle (Pcplay.c).                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init: registers LECMODULE=insane_animplay, ANIMPLAY=insane and DEBUG=insane_animplay;
 *        default buffer 640*480, 1000 frames.
 * @param share LecShare API.
 * @param param Module config forwarded to GetService.
 * @return Always 0.
 */
int __cdecl animplay_InitAnimplayModule_509C60(struct lec_share *share, void *param);

/**
 * @brief Unreferenced function between Init and Shutdown; returns -1.
 * @return Always -1.
 */
int __cdecl animplay_sub_509CCA(void);

/**
 * @brief Module Shutdown: unregisters ANIMPLAY, LECMODULE and DEBUG.
 * @return Result of the last UnregisterService.
 */
int __cdecl animplay_Shutdown_509CD2(void);

/**
 * @brief Module Startup: acquires MEMORY, VIRTHERC (optional), STREAMER, ANIMFRAME, BITMAP, TIMER and
 *        SOUND.lipsync (optional).
 * @return 0 on success, -1 (after a log line) when a required service is missing.
 */
int __cdecl animplay_Startup_509D09(void);

/**
 * @brief Module Cleanup: releases every acquired service (VIRTHERC and SOUND only when present).
 */
void __cdecl animplay_Cleanup_509E6F(void);

/* ------------------------------------------------------------------ */
/*  Public API -- ANIMPLAY service slots (Pcplay.c).                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Plays an animation to the end: opens, decodes, calls back and presents every frame, @p
 *        loopCount times.
 * @param source Animation path.
 * @param fps Frame rate; 0 = 15.
 * @param param Open/render parameter (handle configFlags, RenderFrame controlFlags).
 * @param dstX Present X.
 * @param dstY Present Y.
 * @param bitmapWidth Render bitmap width.
 * @param bitmapHeight Render bitmap height.
 * @param decodeParam1 Forwarded to DecodeFrame.
 * @param decodeParam2 Forwarded to DecodeFrame.
 * @param frameCallback Optional; called after each decoded frame (states 0, 1, 2). Setting
 *       handle->abortFlag stops playback.
 * @param loopCount Number of plays; 0 = -1 (about 2^32).
 * @param streamerParam1 Forwarded to STREAMER Open.
 * @param streamerParam2 Forwarded to STREAMER Open.
 * @return Result of the last @ref animplay_Open_50A112, or -1 when the render bitmap cannot be created.
 */
int __cdecl animplay_Play_509F06(char *source, int fps, int param, int dstX, int dstY,
                                 int bitmapWidth, int bitmapHeight, int decodeParam1, int decodeParam2,
                                 animplay_frame_callback frameCallback, int loopCount,
                                 int streamerParam1, int streamerParam2);

/**
 * @brief Allocates a handle, opens its STREAMER and the file, and creates the sync and frame timers.
 * @param outHandle Receives the handle (NULL on failure).
 * @param filename Animation path.
 * @param fps Frame rate; interval = 1193180 / fps PIT ticks.
 * @param streamerParam1 STREAMER Open argument.
 * @param streamerParam2 STREAMER Open argument.
 * @param param Render parameter / configFlags.
 * @return 0 on success, -1 on any failure.
 *
 * Original: Pcplay.c
 */
int __cdecl animplay_Open_50A112(struct animplay_handle **outHandle, char *filename, int fps,
                                 int streamerParam1, int streamerParam2, int param);

/**
 * @brief Returns the current (drift-adjusted) frame interval in milliseconds.
 * @param handle Animation handle.
 * @return adjustedInterval * 1000 / 1193180.
 */
int __cdecl animplay_GetElapsedMs_50A363(struct animplay_handle *handle);

/**
 * @brief Tops up the stream buffer (4..12 blocks of 2 KB depending on the fill level) and decodes the
 *        next frame.
 * @param handle Animation handle.
 * @param renderBitmap Bitmap the frame is decoded into.
 * @param clipRect Destination clip rectangle (forwarded to ANIMFRAME DecodeFrame, which hands it to the
 *       codec; Play passes NULL).
 * @param dstX Decode destination X.
 * @param dstY Decode destination Y.
 * @param palette Palette buffer (256 entries); SHDR copies the file palette into it.
 * @param outFrameFlags Receives the decoder's frame flags.
 * @param outPaletteFlags Receives palette-change flags (SHDR sets bits 0 and 1).
 * @param decodeParam1 Forwarded to ANIMFRAME DecodeFrame.
 * @param decodeParam2 Forwarded to ANIMFRAME DecodeFrame.
 * @return -1 when the handle is stopped, otherwise @ref animplay_DecodeFrameInternal_50A5DD.
 *
 * Original: Pcplay.c
 */
int __cdecl animplay_DecodeFrame_50A385(struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                        struct rect_xywh *clipRect, int dstX, int dstY, hal_color_rgba *palette,
                                        int *outFrameFlags, int *outPaletteFlags,
                                        int decodeParam1, int decodeParam2);

/**
 * @brief Presents the render bitmap through ANIMFRAME Present.
 * @param handle Animation handle (not read).
 * @param renderBitmap Decoded frame.
 * @param clipRect Clip rectangle (Play passes NULL).
 * @param dstX Present X.
 * @param dstY Present Y.
 * @param palette Palette buffer.
 * @param frameFlags Frame flags from the decode.
 * @param paletteFlags Palette-change flags from the decode.
 * @param controlFlags Render parameter.
 * @return 0 (Present is void; no caller reads the value).
 *
 * Original: Pcplay.c
 */
int __cdecl animplay_RenderFrame_50A446(struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                        struct rect_xywh *clipRect, int dstX, int dstY,
                                        hal_color_rgba *palette, int frameFlags, int paletteFlags,
                                        int controlFlags);

/**
 * @brief Destroys both timers, stops the lip-sync sound, closes the STREAMER, frees the handle and
 *        resets the ANIMFRAME decoders.
 * @param handlePtr Handle to close; *handlePtr must not be NULL. Set to NULL.
 * @return Result of ANIMFRAME ResetDecoders.
 *
 * Original: Pcplay.c
 */
int __cdecl animplay_Close_50A477(struct animplay_handle **handlePtr);

/**
 * @brief Sets the frame rate (interval = 1193180 / fps) and reprograms both timers.
 * @param handle Animation handle.
 * @param fps Frames per second.
 * @return Result of the last SetInterval.
 */
int __cdecl animplay_SetFrameRate_50A51A(struct animplay_handle *handle, int fps);

/**
 * @brief Clears syncTicks and reprograms the sync timer with adjustedInterval.
 * @param handle Animation handle.
 * @return Result of SetInterval.
 */
int __cdecl animplay_ResetSync_50A578(struct animplay_handle *handle);

/**
 * @brief Returns TRUE while a frame is pending (frameState 5 or frameReady set).
 * @param handle Animation handle.
 * @return TRUE or FALSE.
 */
BOOL __cdecl animplay_IsBusy_50A5A8(struct animplay_handle *handle);

/**
 * @brief Paces decoding: waits for frameReady, adapts adjustedInterval to the sync drift and runs @ref
 *        animplay_ProcessFrame_50C869.
 * @return 6 = no frame due, otherwise the new frameState.
 * @details Parameters as @ref animplay_DecodeFrame_50A385.
 *
 * Original: Pcplay.c
 */
int __cdecl animplay_DecodeFrameInternal_50A5DD(struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                                struct rect_xywh *clipRect, int dstX, int dstY, hal_color_rgba *palette,
                                                int *outFrameFlags, int *outPaletteFlags,
                                                int decodeParam1, int decodeParam2);

/**
 * @brief Sync timer callback: increments handle->frameReady.
 * @param timerId TIMER slot (not read).
 * @param handle userData = the animation handle.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl animplay_SyncTimerCallback_50A9F5(int timerId, struct animplay_handle *handle);

/**
 * @brief Frame timer callback: drives the lip-sync sound and counts due frames in syncTicks (only once
 *        @c started is set).
 * @param timerId TIMER slot (not read).
 * @param handle userData = the animation handle.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl animplay_FrameTimerCallback_50AA09(int timerId, struct animplay_handle *handle);

/* ------------------------------------------------------------------ */
/*  DEBUG service slots (Pcplay.c).                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief DEBUG slot 0: module name, interface name or description.
 * @param query 0 = name, 1 = interface, 2 = description.
 * @return The string, or an empty string.
 */
char *__cdecl animplay_dbg_GetInfo_50AAB0(int query);

/**
 * @brief DEBUG slot 1: sets the debug flags (0x20000 = error prints, 0xC0000000 = timing dump).
 * @param flags New flags.
 * @return flags.
 */
int __cdecl animplay_dbg_SetFlags_50AAEC(int flags);

/**
 * @brief DEBUG slot 2: returns the debug flags.
 * @return Current debug flags.
 */
int __cdecl animplay_dbg_GetFlags_50AAF9(void);

/* ------------------------------------------------------------------ */
/*  SANM stream object (0x50C7F0..0x50D1C5, animplay_anim.c).           */
/* ------------------------------------------------------------------ */

/**
 * @brief Resets the STREAMER and the per-stream state; chunkType starts at 'null' (read the next chunk
 *        header).
 * @param handle Animation handle.
 * @return 0.
 */
int __cdecl animplay_InitAnim_50C7F0(struct animplay_handle *handle);

/**
 * @brief Counterpart of @ref animplay_InitAnim_50C7F0; the body is empty.
 * @param handle Animation handle (not read).
 */
void __cdecl animplay_CleanupAnim_50C864(struct animplay_handle *handle);

/**
 * @brief Chunk state machine of the SANM stream (FLHD, ANNO, SHDR, FRME, paws, wait, end).
 * @return 0 = frame shown, 1 = one of the first 10 frames, 2 = looping, 3 = paused, 4 = last frame, 5 =
 *         waiting for data, -1 = aborted, -2 = read error.
 * @details Parameters as @ref animplay_DecodeFrame_50A385, plus @p renderFlags (param, +0x8000 when
 *          skipping).
 */
int __cdecl animplay_ProcessFrame_50C869(struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                         struct rect_xywh *clipRect, int dstX, int dstY, hal_color_rgba *palette,
                                         int *outFrameFlags, int *outPaletteFlags, int renderFlags,
                                         int decodeParam1, int decodeParam2);

/**
 * @brief Reads @p size bytes into handle->chunkData (-1 = not yet available, -2 = error, 0 = end of
 *        data).
 * @param handle Animation handle.
 * @param size Bytes to read.
 */
void __cdecl animplay_ReadChunk_50CE75(struct animplay_handle *handle, int size);

/**
 * @brief Decides whether the current frame is outside the requested range or before the seek target.
 * @param handle Animation handle.
 * @return 1 = skip, 0 = show (also records the last rendered frame).
 */
int __cdecl animplay_ShouldSkipFrame_50CF26(struct animplay_handle *handle);

/**
 * @brief Decodes the current FRME chunk into the render bitmap (cleared first unless flag 4 is set).
 * @return 0.
 * @details Parameters as @ref animplay_ProcessFrame_50C869. Decoder result bit 0 = abort, bit 1 =
 *          resync (ANIMPLAY ResetSync slot).
 */
int __cdecl animplay_DisplayFrame_50CF9D(struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                         struct rect_xywh *clipRect, int dstX, int dstY, hal_color_rgba *palette,
                                         int *outFrameFlags, int *outPaletteFlags, int renderFlags,
                                         int decodeParam1, int decodeParam2);

/**
 * @brief Applies an SHDR chunk: palette, frame count and frame rate.
 * @param handle Animation handle.
 * @param shdr SHDR payload.
 * @param palette Receives the 1024-byte palette unless configFlags & 0x2000.
 * @param outPaletteFlags Bits 0 and 1 are set when the palette was copied.
 */
void __cdecl animplay_ProcessSoundHeader_50D03C(struct animplay_handle *handle, struct sanm_shdr *shdr,
                                                hal_color_rgba *palette, int *outPaletteFlags);

/**
 * @brief Returns hasRange.
 * @param handle Animation handle.
 * @return hasRange.
 */
int __cdecl animplay_GetHasRange_50D0CC(struct animplay_handle *handle);

/**
 * @brief Resets the ANIMFRAME decoders and requests an abort (consumed by the next @ref
 *        animplay_ProcessFrame_50C869).
 * @param handle Animation handle.
 * @return Result of ResetDecoders.
 */
int __cdecl animplay_ResetAndAbort_50D0D7(struct animplay_handle *handle);

/**
 * @brief Points the STREAMER at a file and sets the frame range.
 * @param handle Animation handle.
 * @param filename Animation path.
 * @param configFlags Bit 3 = keep the frame rate, bit 13 = keep the palette.
 * @param rangeLength Frames to show after the current one (-1 = all).
 * @param skipUntilFrame Seek target (-1 = none).
 * @param forceEnd Treat the stream as complete.
 * @return 0, or -1 when STREAMER SetSource fails.
 */
int __cdecl animplay_OpenFile_50D0ED(struct animplay_handle *handle, char *filename, int configFlags,
                                     int rangeLength, int skipUntilFrame, int forceEnd);

/**
 * @brief Starts a range at the current frame.
 * @param handle Animation handle.
 * @param rangeLength Frames in the range (-1 = unlimited).
 * @param skipUntilFrame Seek target (-1 = none).
 * @return rangeLength.
 */
int __cdecl animplay_SetRange_50D146(struct animplay_handle *handle, int rangeLength, int skipUntilFrame);

/**
 * @brief Pause control: 2 = toggle, 4 = pause after the current frame (state 3), 5 = no change, other
 *        values are stored.
 * @param handle Animation handle.
 * @param command Pause command.
 * @return pauseState after the command.
 */
int __cdecl animplay_SetPauseState_50D169(struct animplay_handle *handle, int command);

#ifdef __cplusplus
}
#endif
