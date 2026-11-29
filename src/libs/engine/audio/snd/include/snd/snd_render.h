#pragma once

/**
 * @file snd_render.h
 * @brief Offline render loop: the multi-voice MMX output pump + an
 *        offline driver that replaces the DirectSound timer feed.
 *
 * The shipping engine feeds a DirectSound secondary buffer from a timer
 * callback (snd_MixOutputTick @ 0x59A...). For desktop-tool playback we
 * drive the same per-buffer pipeline (snd_MixChannels -> snd_SynthTick
 * -> snd_MmxMixWriteOutput) directly into a caller-supplied i16 buffer.
 *
 * Original source file: snd.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** L/R 16-bit mix accumulators (the busses the per-voice mix sums into). */
extern int16_t *snd_MixLeftAccum_7C1624;
extern int16_t *snd_MixRightAccum_7C1628;

/** Aux (reverb) send ping-pong busses + the (unused-for-render) scratch. */
extern int16_t *snd_MixAuxPingPong_7C162C[2];
extern int16_t *snd_MixScratch_7C1634[64];
extern uint8_t snd_MixAuxPingIdx_7C1738;
extern uint8_t snd_MixScratchIdx_7C1739;
extern uint8_t snd_MixScratchCount_7C173A;

/* snd_MixReleaseAccum_7C1750 + snd_SaturatingAddToI32_59C333 are declared in
 * snd_mixer.h (mixer-bus state shared with the per-voice release tail). */

/**
 * @brief Seed the mix busses for a fresh buffer: fold the prev-tick aux bus into L/R (M/S reverb
 *        feedback) + clear aux/scratch to the decaying release-tail accumulator.
 *
 * Original: snd.c
 */
void snd_MixInitBussesMmx_59BCA4(unsigned int sampleCount);

/**
 * @brief Decay the release-tail accumulator ~0.97/tick (Q16).
 *
 * Original: snd.c
 */
void snd_MixDecayReleaseAccumQ16_59BF99(void);

/**
 * @brief Interleave the two i16 busses into the output buffer: out[0] = RightAccum[i], out[1] =
 *        LeftAccum[i].
 * @param outBuf Destination, 2 * sampleCount i16.
 * @param sampleCount Frames to write.
 */
void __fastcall snd_MixOutputI16Stereo_59AE19(int16_t *outBuf, unsigned int sampleCount);

/**
 * @brief Mix all active voices for one buffer and emit i16 stereo PCM.
 * @details Sets the per-buffer ADSR time step, seeds the busses (M/S reverb feedback + release-tail),
 *          mixes every active channel (< snd_MixChannelCount) via snd_MmxMixChannel into L/R + aux,
 *          decays the release accumulator, interleaves to @p outBuf, and advances the aux ping /
 *          scratch indices.
 */
void __fastcall snd_MmxMixWriteOutput_59B193(int sampleCount, int16_t *outBuf);

/* ------------------------------------------------------------------ */
/*  Offline driver (replaces the DirectSound timer feed)              */
/* ------------------------------------------------------------------ */

/**
 * @brief Configure the snd runtime for offline rendering at @p frequency.
 *
 * Initialises the registries (snd_OfflineInit), the voice pool + CC ramps
 * (snd_SetMixFrequency), the song-page pool + voice-state nodes
 * (snd_SeqResetPagePool), and the mix-rate / channel-count / ticks-per-
 * buffer globals. Mirrors the rate setup of snd_SetTicksPerBuffer without
 * the DirectSound mixer allocation. Returns the ticks-per-buffer (= the
 * render granularity in stereo frames).
 */
int snd_RenderInit(int frequency, int channelCount);

/** @brief Render exactly one ticks-per-buffer chunk of i16 stereo frames. */
void snd_RenderBuffer(int16_t *out);

/** @brief Ticks-per-buffer (stereo-frame render granularity). */
int snd_RenderTicksPerBuffer(void);

#ifdef __cplusplus
}
#endif
