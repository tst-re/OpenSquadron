#pragma once

/**
 * @file snd_stream.h
 * @brief Streaming-codec feed: the 8-slot streaming-voice pool, format-table
 *        caching, slot-open / handle-allocation / close, and subsystem init
 *        for the snd parametric-speech decoder (the "snd_Stream*" namespace).
 *
 * Faithful 1:1 C port of the streaming-manager glue at
 * 0x59A162 / 0x59D0B0..0x59DC05 in "Rogue Squadron.EXE".
 *
 * Heap: gsys_Malloc_5846F0 -> malloc, gsys_free_584960 -> free (CRT).
 *
 * The direct-PCM streaming-voice bridge (snd_PlayDirectPcm_59A014,
 * snd_StopDirectPcm_59A1DB, snd_DirectPcmSetVolumeLocked_59A174, the per-tick
 * PreMix / PostMix ring dispatchers) carries a speech stream into a looping
 * MMX mixer channel that reads the codec's PCM ring. The stream pump
 * snd_StreamFrameHook_59D622 runs on the hal 10 ms winmm hook timer thread;
 * the ring callback snd_StreamMixCallback_59D91C runs on the mixer thread.
 * The offline render loop (snd_render.c) drives PreMix -> mix -> PostMix and
 * calls the pump once per buffer.
 *
 * Original namespace: snd.c (binary).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "snd/snd_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Direct-PCM ring-buffer descriptor (per mixer channel)              */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-channel streaming-sample ring descriptor (24 B).
 *
 * Layout of the decompiler struct snd_RingBufDesc:
 *   +0  active          slot active flag (1 = serviced by the stream-ring
 *                       PreMix / PostMix passes)
 *   +4  callback        per-chunk callback (snd_PlayDirectPcm's chunkCallback)
 *   +8  head            int16* PCM ring base
 *   +12 lengthSamples   ring length in samples (loopLength = whole ring)
 *   +16 lastReportedPos last play cursor passed to the callback
 *   +20 callbackCookie  caller cookie passed back to the callback
 *
 * The chunk callback (= snd_StreamMixCallback_59D91C) is __fastcall with
 * three stack arguments: (region1, region1Samples, region2, region2Samples,
 * cookie). snd_StreamRingsPostMix_599DF6 tests its result in AL.
 */
typedef uint8_t (__fastcall *snd_RingChunkCallback)(int16_t *region1, unsigned int region1Samples,
                                                    int16_t *region2, unsigned int region2Samples,
                                                    int cookie);

typedef struct snd_RingBufDesc {
    uint8_t              active;          /* +0  */
    char                 pad1[3];         /* +1  */
    snd_RingChunkCallback callback;       /* +4  */
    int16_t             *head;            /* +8  */
    int                  lengthSamples;   /* +12 */
    unsigned int         lastReportedPos; /* +16 */
    int                  callbackCookie;  /* +20 */
} snd_RingBufDesc; /* 24 B */

_Static_assert(sizeof(snd_RingBufDesc) == 0x18, "snd_RingBufDesc size");
_Static_assert(offsetof(snd_RingBufDesc, callback) == 0x04, "callback");
_Static_assert(offsetof(snd_RingBufDesc, lastReportedPos) == 0x10, "lastReportedPos");
_Static_assert(offsetof(snd_RingBufDesc, callbackCookie) == 0x14, "callbackCookie");

/** Per-channel direct-PCM ring descriptor table (0x7C1760), 24 B / slot. */
extern snd_RingBufDesc snd_BufferDesc_7C1760[64];

/* ------------------------------------------------------------------ */
/*  Streaming-subsystem globals (original storage)                     */
/* ------------------------------------------------------------------ */

/** 8-slot streaming-voice pool (0x6E1BA8), 16872 B / slot. */
extern snd_StreamSlot snd_StreamSlots_6E1BA8[8];

/** Generation counter for fresh stream handles (0x6E1BA0). */
extern void *snd_NextStreamHandle_6E1BA0;

/** Streaming subsystem ready flag (0x702AED). */
extern uint8_t snd_StreamCodecInitialized_702AED;

/** Re-entrant codec-stream lock depth (0x702AF0); offline: bookkeeping only. */
extern int snd_StreamCodecLockDepth_702AF0;

/** Cached speech bank base (0x7DF12C). */
extern uint8_t *snd_StreamBankBase_7DF12C;

/** Big-endian per-entry offset table = bank + 4 (0x7DF128). */
extern uint32_t *snd_StreamBankOffsets_7DF128;

/** Byte-swapped leading bank dword = entry count (0x7DF130). */
extern uint32_t snd_StreamBankEntryCount_7DF130;

/* ------------------------------------------------------------------ */
/*  Functions                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Reverse the byte order of a dword (big-endian speech bank fields).
 * @param x Dword to swap.
 * @return x with bytes reversed.
 * @details Same operation as codec_bswap32_5BC9C3; a separate copy in the stream manager.
 *
 * Original: snd.c
 */
uint32_t __fastcall snd_BSwap32_59D273(uint32_t x);
/**
 * @brief Compute the heap-alloc byte count for a stream slot's PCM buffer.
 * @param sampleBufferSize Buffer capacity in samples.
 * @return 2 * sampleBufferSize + 8 (2 B/sample + 8 B header).
 */
int      __fastcall snd_PcmBufferBytes_59A162(int sampleBufferSize);

/**
 * @brief Take the stream codec lock (game-thread side) and return a token.
 * @return 0 (token passed back to snd_StreamCodecUnlock_59D2EE).
 * @details When snd_StreamCodecLockDepth_702AF0 is 0, waits INFINITE on snd_StreamSemaphore_702AE8
 *          (count 1, max 1); then increments the depth. The depth counter is not atomic: it only makes
 *          the lock re-entrant for the game thread, which is its only user. The hal timer thread takes
 *          the same semaphore directly through snd_StreamLock_59D97B.
 *
 * Original: snd.c
 */
int      snd_StreamCodecLock_59D2C1(void);
/**
 * @brief Release the stream codec lock taken by snd_StreamCodecLock_59D2C1.
 * @param lockToken Value returned by snd_StreamCodecLock_59D2C1; not used.
 * @details Decrements snd_StreamCodecLockDepth_702AF0; at 0 calls
 *          ReleaseSemaphore(snd_StreamSemaphore_702AE8, 1, NULL).
 *
 * Original: snd.c
 */
void     __fastcall snd_StreamCodecUnlock_59D2EE(int lockToken);

/**
 * @brief Cache the loaded speech bank used by snd_StreamCodecOpen_59D0B0.
 * @param speechBank Loaded speech package.
 * @param threadIndex Game thread index (speech_Startup_48AF00 passes game_ThreadIndex_704FF0); not
 *       used.
 * @return 1, or 0 when snd_StreamInit_59DAAF has not run.
 * @details Bank layout (big-endian): dword 0 = entry count, then one dword per entry (top byte = 16 kHz
 *          flag, low 24 bits = byte offset of the encoded stream from the bank start). Stores
 *          snd_StreamBankBase_7DF12C = bank, snd_StreamBankOffsets_7DF128 = bank + 4,
 *          snd_StreamBankEntryCount_7DF130 = bswap(dword 0).
 */
bool     __fastcall snd_StreamCacheFormat_59DA6A(void *speechBank, int threadIndex);

/**
 * @brief Open a speech stream for one entry of the cached speech bank and return its handle.
 * @param entryIdx Speech bank entry index.
 * @param sampleRate Playback rate in Hz; 0 = take it from the bank entry.
 * @param channelHint Channel allocator hint for snd_PlayDirectPcm_59A014 (speech passes 0xFF).
 * @param vol1 Mixer volume byte 1 (speech: scaled volume).
 * @param vol2 Mixer volume byte 2 (speech: 0x40).
 * @param vol3 Mixer volume byte 3 (speech: 0).
 * @param vol4 Mixer volume byte 4 (speech: 0).
 * @return Stream handle (generation id), or (void *)-1 when not initialised, the index is out of range,
 *         no slot is free or the allocation fails.
 */
void    *__fastcall snd_StreamCodecOpen_59D0B0(unsigned int entryIdx, unsigned int sampleRate,
                                               uint8_t channelHint, uint8_t vol1, uint8_t vol2,
                                               uint8_t vol3, uint8_t vol4);

/**
 * @brief Give a slot a stream handle no other active slot holds.
 * @param slotIdx Slot that receives the handle.
 * @return The handle written into snd_StreamSlots_6E1BA8[slotIdx].streamHandle.
 * @details Game thread, after the lock is released. While another
 *          active slot (state != 0, index != slotIdx) owns snd_NextStreamHandle_6E1BA0, the counter is
 *          incremented (0xFFFFFFFF wraps to 0). The value is stored in the slot and the counter
 *          post-incremented with the same wrap, so a handle is never -1. Handles are generation ids,
 *          not pointers.
 *
 * Original: snd.c
 */
void    *__fastcall snd_AllocateStreamHandle_59D320(int slotIdx);
/**
 * @brief Find the slot that holds a stream handle.
 * @param streamHandle Handle from snd_StreamCodecOpen_59D0B0.
 * @return Slot index 0..7, or -1.
 * @details Linear scan of snd_StreamSlots_6E1BA8[8] (unsigned index); a slot matches when state != 0
 *          and streamHandle == the handle. Takes no lock.
 *
 * Original: snd.c
 */
int      __fastcall snd_StreamSlotByHandle_59D447(void *streamHandle);
/**
 * @brief Stop a speech stream by handle.
 * @param streamHandle Handle from snd_StreamCodecOpen_59D0B0.
 * @return 1 when a slot was found, 0 otherwise.
 * @details Game thread. Handle -1, uninitialised subsystem or unknown handle -> 0. The handle is
 *          resolved outside the lock, then snd_StreamCodecCloseSlot_59D49F runs under the stream codec
 *          lock.
 */
bool     __fastcall snd_StreamCodecClose_59D3FA(void *streamHandle);
/**
 * @brief Stop one stream slot; caller holds the stream codec lock.
 * @param slotIdx Index into snd_StreamSlots_6E1BA8.
 * @details state 1 (pre-roll, no mixer voice yet): free pcmBuffer, state = 0. state 2 (playing):
 *          codec_StreamSignalEndOfStream_5BCAEC (codecStage 4), state = 3, postRollCounter = 4 --
 *          snd_StreamFrameHook_59D622 then stops the voice and frees the ring. state 0 or 3: nothing.
 *
 * Original: snd.c
 */
void     __fastcall snd_StreamCodecCloseSlot_59D49F(int slotIdx);

/**
 * @brief Initialise the speech stream manager.
 * @details snd_StreamBankOffsets_7DF128 = NULL; for the 8 slots codec_StreamSlotInit_5BC4C9(slot, NULL,
 *          NULL, 0) and state = 0; create snd_StreamSemaphore_702AE8; register
 *          snd_StreamFrameHook_59D622 on the hal hook timer (result ignored);
 *          snd_StreamCodecInitialized_702AED = 1; snd_NextStreamHandle_6E1BA0 = 0.
 */
void     snd_StreamInit_59DAAF(void);

/* ------------------------------------------------------------------ */
/*  Direct-PCM streaming-voice bridge                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Reserve a voice slot of the shared 64-slot pool for a stream.
 * @param priority Reservation priority.
 * @return Reserved slot index, or -1.
 * @details PickVictimVoice(priority, 0xFF, 0xFFFF, 1); streamSlotInUse = 1 (the sequencer and the VM
 *          skip the slot); DetachVoice; vidHandle = -1; the mixer channel is released if still active;
 *          programBase = 0, priority = 0.
 */
int __fastcall snd_AllocStreamSlot_58DF10(uint8_t priority);
/**
 * @brief Release a stream-reserved voice slot.
 * @param slot Slot from snd_AllocStreamSlot_58DF10, or -1 (no-op).
 * @details Releases the mixer channel if still active, then clears streamSlotInUse.
 */
void __fastcall snd_FreeStreamSlot_58DFAE(int slot);

/**
 * @brief Copies ring[0..3] to ring[lengthSamples..lengthSamples+3] (interpolation guard samples).
 * @param ring Stream ring buffer (16-bit samples).
 * @param lengthSamples Ring length in samples.
 * @details The 4-tap resampler in the MMX mix kernel reads up to 3 samples past the loop point; the
 *          mirror keeps that read valid on wrap.
 */
void     __fastcall snd_RefreshRingWrapTail_598722(int16_t *ring, int lengthSamples);
/**
 * @brief Empty hook.
 * @param data Start of the consumed region.
 * @param sampleCount Number of samples in the region.
 */
void     __fastcall snd_NoopStreamFlush_598712(int16_t *data, unsigned int sampleCount);
/**
 * @brief Chan-iface shim: snd_ChannelGetPlayPos_59A9D9.
 * @param channelIdx Mixer channel (= reserved streaming slot index).
 * @return Play position in samples.
 */
unsigned int __fastcall snd_ChanIface_GetPlayPos_5986FF(uint8_t channelIdx);

/**
 * @brief Clear the active flag of every direct-PCM ring slot.
 * @details Iterates snd_MaxChannels_7DA3A0 entries of snd_BufferDesc_7C1760[] and zeroes each slot's
 *          .active byte, so no stale streaming-sample registration leaks across a re-init.
 *
 * Original: snd.c
 */
void     snd_ResetStreamingSampleSlots_599DC0(void);
/**
 * @brief Pre-tick: refresh wrap-tail mirrors for all active ring buffers.
 * @details Walks snd_BufferDesc_7C1760[0..snd_MaxChannels-1] and, for each active slot, calls
 *          snd_RefreshRingWrapTail_598722. No-op when no slot is active.
 */
void     snd_StreamRingsPreMix_599FBB(void);
/**
 * @brief Post-tick: dispatch the chunk callback for consumed ring regions.
 * @details Walks the ring slot table; for each active slot reads the channel play cursor via
 *          snd_ChanIface_GetPlayPos_5986FF and, when it advanced past the previously-reported position,
 *          invokes the slot callback with the consumed byte range. On loop-back (cursor regressed) it
 *          dispatches the post-wrap region first then the head segment. Updates lastReportedPos. The
 *          callback result is tested in AL; a non-zero result calls the empty
 *          snd_NoopStreamFlush_598712 once per segment. No-op when no slot is active.
 */
void     snd_StreamRingsPostMix_599DF6(void);

/**
 * @brief Allocate a direct-PCM stream slot, set up a looping snd_SampleDesc, and start the voice.
 * @param priority Voice priority passed to snd_AllocStreamSlot_58DF10.
 * @param pcmHead PCM ring base (16-bit).
 * @param sampleCount Ring length in samples (= loop length).
 * @param sampleRate Sample rate in Hz.
 * @param vol1..vol4 Volume, pan, aux A, aux B bytes (applied as << 16).
 * @param chunkCallback Per-chunk ring callback (snd_RingChunkCallback).
 * @param callbackCookie Caller cookie passed back to the callback.
 * @return Slot index on success, -1 if uninitialized / no free slot.
 * @details Locks the mixer, reserves a slot via snd_AllocStreamSlot_58DF10, records head /
 *          lengthSamples / chunkCallback / callbackCookie in the ring descriptor, builds a format-0
 *          (raw PCM) snd_SampleDesc whose loop spans the whole ring, hands it to
 *          snd_ChanIface_LoadSample_5985A1, sets pitch from sampleRate / mixFreq (Q.4), applies the
 *          4-channel Q.16 volume tuple, then kicks the voice. The MMX mix pump then mixes the channel
 *          into L/R.
 */
int      __fastcall snd_PlayDirectPcm_59A014(uint8_t priority, int16_t *pcmHead,
                                             unsigned int sampleCount, unsigned int sampleRate,
                                             uint8_t vol1, uint8_t vol2, uint8_t vol3,
                                             uint8_t vol4, int chunkCallback,
                                             int callbackCookie);
/**
 * @brief Stop a direct-PCM stream voice and release its slot.
 * @details Locks the mixer, clears slot.active, and returns the voice slot to the pool via
 *          snd_FreeStreamSlot_58DFAE. No-op if the slot was not active.
 */
void     __fastcall snd_StopDirectPcm_59A1DB(int slotIdx);
/**
 * @brief Locked wrapper to set a direct-PCM voice's 4-channel Q.16 volume.
 * @details No-op if channelIdx == -1 or the subsystem is uninitialised.
 */
void     __fastcall snd_DirectPcmSetVolumeLocked_59A174(int channelIdx, uint8_t vol1,
                                                        uint8_t vol2, uint8_t vol3,
                                                        uint8_t vol4);

/**
 * @brief Stream pump run on every hal hook timer tick (10 ms winmm timer thread).
 */
void     snd_StreamFrameHook_59D622(void);
/**
 * @brief Ring consumption callback of a speech voice (mixer thread).
 * @param region1 First consumed region (unused).
 * @param region1Samples Its length in samples.
 * @param region2 Ring head after a wrap, or NULL (unused).
 * @param region2Samples Its length in samples, or 0.
 * @param slotIdx Slot index (the cookie given to snd_PlayDirectPcm_59A014).
 * @return 0 (snd_StreamRingsPostMix_599DF6 tests AL only).
 * @details Installed as the ring callback by snd_PlayDirectPcm_59A014; receives the
 *          samples the voice read since the last tick: one
 *          region (region2 = NULL, region2Samples = 0) or, after the play cursor wrapped, the tail and
 *          the head of the ring. Takes no stream lock. When the subsystem is initialised:
 *          codec_StreamLockChunk_5BCA11(slot, total) and playbackPos += total.
 */
uint8_t  __fastcall snd_StreamMixCallback_59D91C(int16_t *region1, unsigned int region1Samples,
                                                 int16_t *region2, unsigned int region2Samples,
                                                 int slotIdx);

/**
 * @brief Report whether a speech stream handle still owns a slot.
 * @param streamHandle Handle from snd_StreamCodecOpen_59D0B0.
 * @return 1 when the subsystem is initialised and the handle resolves, else 0.
 * @details True for any state != 0 (pre-roll, playing or draining). Takes no lock.
 */
bool     __fastcall snd_IsSoundActive_59D527(void *streamHandle);
/**
 * @brief Change the four mixer volume bytes of a speech stream.
 * @param streamHandle Handle from snd_StreamCodecOpen_59D0B0.
 * @param vol1 Volume byte 1.
 * @param vol2 Volume byte 2.
 * @param vol3 Volume byte 3.
 * @param vol4 Volume byte 4 (live voice only).
 * @return 1 when the handle resolved, 0 otherwise.
 * @details Game thread. Resolves the handle outside the lock; under the stream codec lock applies the
 *          tuple to the live voice with snd_DirectPcmSetVolumeLocked_59A174 when mixerHandle != -1,
 *          then stores vol1..vol3 in the slot for a voice started later. vol4 is not stored (a voice
 *          started later uses the open-time value).
 */
bool     __fastcall snd_StreamCodecSetVolume_59D56F(void *streamHandle, uint8_t vol1, uint8_t vol2,
                                                    uint8_t vol3, uint8_t vol4);
/**
 * @brief Take snd_StreamSemaphore_702AE8 on the hal timer thread (no depth counter).
 *
 * Original: snd.c
 */
void     snd_StreamLock_59D97B(void);
/**
 * @brief Release snd_StreamSemaphore_702AE8 taken by snd_StreamLock_59D97B.
 *
 * Original: snd.c
 */
void     snd_StreamUnlock_59D98E(void);
/**
 * @brief Return the play position of a speech stream and its decoded length, in seconds.
 * @param streamHandle Handle from snd_StreamCodecOpen_59D0B0.
 * @param outDurationSec Receives the slot's durationSec (seconds).
 * @return Position in seconds, or 0.0f.
 * @details Game thread. Handle -1, uninitialised subsystem or unknown handle -> 0.0f and the out value
 *          is not written. Otherwise, under the stream codec lock: position = (double)playbackPos (u32)
 *          / (int)sampleRate, rounded to float, when state == 2, else 0.0f; *outDurationSec =
 *          durationSec (set when the voice started).
 */
float    __fastcall snd_StreamGetPosition_59D9A3(void *streamHandle, float *outDurationSec);
/**
 * @brief Create snd_StreamSemaphore_702AE8 = CreateSemaphoreA(NULL, 1, 1, NULL).
 * @details Result not checked.
 *
 * Original: snd.c
 */
void     snd_StreamCreateSemaphore_59DB25(void);
/**
 * @brief Busy-wait until every stream slot has state 0.
 * @details No lock, no sleep. Only the hal timer thread (snd_StreamFrameHook_59D622) moves draining
 *          slots to 0, so this returns only while the hal hook timer is running.
 */
void     snd_StreamWaitIdle_59DB3D(void);
/**
 * @brief Shut down the speech stream manager.
 * @details Under the stream codec lock snd_StreamCodecCloseSlot_59D49F for all 8 slots; release;
 *          snd_StreamWaitIdle_59DB3D (the hal timer drains the playing slots);
 *          snd_StreamCodecInitialized_702AED = 0; hal_UnregisterHook_57C730; when
 *          snd_StreamBankOffsets_7DF128 != NULL and snd_StreamFormatExternalAlloc_702AEC != 0,
 *          gsys_free_584960 of the offset table (the flag is never written, so this does not run);
 *          close the semaphore.
 */
void     snd_StreamShutdown_59DB7C(void);
/**
 * @brief Close snd_StreamSemaphore_702AE8 (CloseHandle; result ignored).
 *
 * Original: snd.c
 */
void     snd_StreamCloseSemaphore_59DBF4(void);

#ifdef __cplusplus
}
#endif
