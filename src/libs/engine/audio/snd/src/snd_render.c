/**
 * @file snd_render.c
 * @brief Offline render driver -- a DirectSound-free pump for desktop-tool
 *        playback, the static mix busses it runs on, and the offline
 *        init / shutdown.
 *
 * Port-only code: the original has no offline driver. snd_RenderBuffer
 * pumps one buffer of the same pipeline the DirectSound timer would
 * (sequencer -> effects -> mix through snd_MmxMixWriteOutput_59B193) into a
 * caller buffer. snd_OfflineInit / snd_OfflineShutdown bring up the
 * registries, the vid pool and the mixer semaphore without a DirectSound
 * device.
 *
 * Original source file: snd.c (binary) -- the pumped functions only.
 */

#include <string.h>

#include "snd/snd_render.h"
#include "snd/snd_mixer.h"
#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"
#include "snd/snd_stream.h"

#include "snd_internal.h"

extern int snd_OfflineInit(void);

/* ------------------------------------------------------------------ */
/*  Mix busses                                                        */
/* ------------------------------------------------------------------ */

#define SND_MAX_BUS 2048

/*
 * The shipping engine allocates one contiguous ring pool
 * (snd_AllocMmxRingBuffers_59AB6C) carved into L, R, AuxPingPong[2] and
 * snd_MixScratchCount scratch buffers. For the offline render the scratch
 * count is 1 (the per-channel-mix config that bumps it to 64 is never
 * enabled), so static arrays stand in for the pool with the same layout.
 */
static int16_t snd_MixLeftBus[SND_MAX_BUS];
static int16_t snd_MixRightBus[SND_MAX_BUS];
static int16_t snd_MixAuxBus0[SND_MAX_BUS];
static int16_t snd_MixAuxBus1[SND_MAX_BUS];
static int16_t snd_MixScratchBus0[SND_MAX_BUS];

int16_t *snd_MixLeftAccum_7C1624 = snd_MixLeftBus;
int16_t *snd_MixRightAccum_7C1628 = snd_MixRightBus;
int16_t *snd_MixAuxPingPong_7C162C[2] = {snd_MixAuxBus0, snd_MixAuxBus1};
/*
 * 64 scratch-buffer pointer slots: the offline driver uses only slot 0
 * (snd_MixScratchCount = 1), but the real snd_AllocMmxRingBuffers_59AB6C
 * (per-channel-mix config) populates up to 64. Sized for the larger of the
 * two so the real allocator's writes stay in bounds.
 */
int16_t *snd_MixScratch_7C1634[64] = {snd_MixScratchBus0};

uint8_t snd_MixAuxPingIdx_7C1738;
uint8_t snd_MixScratchIdx_7C1739;
uint8_t snd_MixScratchCount_7C173A = 1;

/* ------------------------------------------------------------------ */
/*  Offline driver                                                    */
/* ------------------------------------------------------------------ */

int snd_RenderInit(int frequency, int channelCount) {
    int tpb;

    snd_OfflineInit();

    if (channelCount > 64) {
        channelCount = 64;
    }
    snd_MaxChannels_7DA3A0 = (uint8_t)channelCount;
    snd_MixChannelCount_7C1620 = channelCount;
    snd_MixFrequency_6E1B74 = (unsigned int)frequency;

    /* TicksPerBuffer = frequency / 0x32 with the low nibble masked off
     * (snd_SetTicksPerBuffer @ 0x59...); the tempo formula depends on it. */
    tpb = (frequency / 0x32) & ~0xF;
    if (tpb > SND_MAX_BUS) {
        tpb = SND_MAX_BUS;
    }
    snd_TicksPerBuffer_7CCBCC = (unsigned int)tpb;

    /*
     * Clear the MMX mixer channels. They hold per-voice sample pointers
     * (dataBase) into the AudioGroup's sample pool; on a song reload the old
     * pool is freed, so any channel left active from a previous song would make
     * the mix pump dereference a dangling pointer (AccessViolation). The voice
     * pool (snd_Voices) is reset by snd_SetMixFrequency, but the mixer-channel
     * array is separate and must be cleared here too.
     */
    memset(snd_MmxChannels_7BFA20, 0, sizeof(snd_MmxChannels_7BFA20));

    /*
     * Reset the bus infrastructure: the aux ping-pong + scratch buffers and
     * the release-tail accumulator are persistent cross-tick state. Stale aux
     * content from a previous song would bleed reverb into the first ticks of
     * the next one; a stale release accumulator would add a DC click.
     */
    memset(snd_MixAuxBus0, 0, sizeof(snd_MixAuxBus0));
    memset(snd_MixAuxBus1, 0, sizeof(snd_MixAuxBus1));
    memset(snd_MixScratchBus0, 0, sizeof(snd_MixScratchBus0));
    memset(snd_MixReleaseAccum_7C1750, 0, sizeof(snd_MixReleaseAccum_7C1750));
    snd_MixAuxPingIdx_7C1738 = 0;
    snd_MixScratchIdx_7C1739 = 0;

    snd_SetMixFrequency_593801(frequency); /* voice pool + CC ramps + vid pool */
    snd_SeqResetPagePool_596985();         /* song-page pool + voice-state nodes */

    /*
     * Voice caps. In the game snd_Initialize_593C34 / snd_Startup_593CC1
     * store the app sound settings here; KeyOn's victim selection reads
     * them. The offline driver uses fixed caps of 48 melodic / 16 streaming
     * voices (the golden reference renders use the same values).
     */
    snd_MaxMelodicVoices_7DE910 = 48;
    snd_MaxStreamingVoices_7CCBC8 = 16;

    /*
     * Streaming speech subsystem. snd_ResetStreamingSampleSlots_599DC0
     * clears every per-channel ring descriptor's active flag; it runs per
     * render so a speech stream never leaks across renders (the ring
     * descriptors hold pointers into freed PCM rings, and a stale active
     * flag would make PreMix/PostMix touch a dangling ring). snd_BufferDesc
     * is fully zeroed for a clean state. snd_StreamInit_59DAAF runs once per
     * process like in the game (snd_StreamCodecInitialized_702AED guard): it
     * creates the stream semaphore and registers the hal timer hook.
     */
    memset(snd_BufferDesc_7C1760, 0, sizeof(snd_BufferDesc_7C1760));
    if (!snd_StreamCodecInitialized_702AED) {
        snd_StreamInit_59DAAF();
    }
    snd_ResetStreamingSampleSlots_599DC0();
    return tpb;
}

int snd_RenderTicksPerBuffer(void) {
    return (int)snd_TicksPerBuffer_7CCBCC;
}

void snd_RenderBuffer(int16_t *out) {
    /*
     * Faithful per-buffer order of the binary's snd_MixBufferFill inner loop:
     *   snd_StreamRingsPreMix_599FBB   -- mirror each active ring's wrap-tail
     *   snd_MixChannels_5953E5  -- sequencer: fire KeyOn/KeyOff per MIDI tick
     *   snd_SynthTick_591484 -- VM step + per-voice pitch/volume push
     *   snd_MmxMixWriteOutput   -- mix ALL active channels (music + speech)
     *   snd_StreamRingsPostMix_599DF6  -- read each ring's play cursor, fire callback
     * PreMix/PostMix are exact no-ops with no active ring slot, so music-only
     * renders are bit-identical to the previous order.
     *
     * snd_StreamFrameHook_59D622 runs on the hal 10 ms timer thread in the
     * game; offline it is pumped once per render buffer instead (decode
     * ahead + start/stop of the streaming voice via the codec state
     * machine). It is a no-op when no stream slot is active.
     */
    snd_StreamFrameHook_59D622();
    snd_StreamRingsPreMix_599FBB();
    snd_MixChannels_5953E5();
    snd_SynthTick_591484();
    snd_MmxMixWriteOutput_59B193((int)snd_TicksPerBuffer_7CCBCC, out);
    snd_StreamRingsPostMix_599DF6();
}

int snd_OfflineInit(void) {
    if (snd_Initialized_6E1940) {
        return 1;
    }
    if (snd_MixSemaphore_6E195C == NULL) {
        snd_MixSemaphore_6E195C = CreateSemaphoreA(NULL, 1, 1, NULL);
        if (snd_MixSemaphore_6E195C == NULL) {
            return 0;
        }
    }
    snd_MixLockCount_6E19B0 = 0;

    snd_SampleCount_7CD7E0 = 0;
    snd_LayerCount_7CD7E4 = 0;
    snd_EnvelopeCount_7D0E40 = 0;
    snd_KeymapCount_7D1740 = 0;
    snd_ProgramCount_7D8380 = 0;
    snd_PageIdTableCount_7CCBC4 = 0;
    snd_LoadedInstrumentCount_7C3BC0 = 0;

    for (int i = 0; i < 512; ++i) {
        snd_BucketIndex_7DE920[i].count = 0;
        snd_BucketIndex_7DE920[i].base = 0;
    }

    snd_InitVidPool_593A7D(); /* thread the vid-record free list */

    snd_Initialized_6E1940 = 1;
    return 1;
}

void snd_OfflineShutdown(void) {
    snd_Initialized_6E1940 = 0;
    snd_MixLockCount_6E19B0 = 0;
    if (snd_MixSemaphore_6E195C != NULL) {
        CloseHandle(snd_MixSemaphore_6E195C);
        snd_MixSemaphore_6E195C = NULL;
    }
}
