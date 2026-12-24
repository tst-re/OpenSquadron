/**
 * @file snd_internal.h
 * @brief Declarations shared between the snd translation units that are
 *        not part of the public snd headers.
 *
 * Original source file: snd.c (binary).
 */
#pragma once

#include <stdint.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_output.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_types.h"
#include "snd/snd_vm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SND_HIWORD(x) ((uint16_t)((unsigned int)(x) >> 16))
#define SND_SHIWORD(x) ((int16_t)((unsigned int)(x) >> 16))
#define SND_BYTE1(x) ((uint8_t)((unsigned int)(x) >> 8))

/** @brief Output set with snd_SetOutput, NULL = none. */
extern const snd_output *snd_Output;

extern unsigned int snd_NextVidCounter_6E14AC;
extern int snd_MixLockCount_6E19B0;
extern snd_MixerContext snd_MixerContext_7C2640[64];
extern uint8_t snd_VoiceCcOverride_7CEC00[64];
extern int snd_Frequency_7DE700;
extern snd_3dSource *snd_3dSrcList_7DF124;

void snd_StopAllStreams_58AE85(void);
void snd_Reset3dLists_58B971(void);
void snd_null_58B98A(void);
void *__fastcall snd_AllocBuffer_58B990(size_t size);
void __fastcall snd_FreeBuffer_58B9A7(void *buffer);
unsigned int snd_RandomU32_58B9BE(void);
void __fastcall snd_VmMsToFixedTime_58F8AF(unsigned int *duration);
void snd_StopAllSongs_594A92(void);
void snd_ResetLoadedInstrumentCount_596A60(void);

/**
 * @brief Opens the output and sets the mixer up for its format (snd_Initialize_593C34).
 * @param hwnd Window of the game.
 * @param frequency Output rate in Hz.
 * @param maxChannels Voice count.
 * @param flags Mixer flags (unused by the integer mixer).
 * @param config Not 0: a scratch buffer for each channel.
 * @param levelFlags Output level mode.
 * @return 0 on success, 1 without an output, else the error of the output or the mixer.
 */
int __fastcall snd_CreateDevice_598314(HWND hwnd, unsigned int *frequency, uint16_t maxChannels, char flags, int config,
                                       char levelFlags);

/**
 * @brief Allocates the mixer and stores the active output format.
 * @param frequency Output rate in Hz.
 * @param stereo 0 = mono, else stereo.
 * @param bitsPerSample 8 or 16.
 * @param bufferSamples Length of the output buffer in frames.
 * @param maxChannels Voice count.
 * @param flags Mixer flags (unused by the integer mixer).
 * @param config Not 0: a scratch buffer for each channel.
 * @param levelFlags Output level mode.
 * @return Result of snd_AllocMixer_59AA30 (0 = success).
 */
char __fastcall snd_ConfigureMixer_59838A(unsigned int frequency, char stereo, uint8_t bitsPerSample, int bufferSamples,
                                          uint16_t maxChannels, char flags, int config, char levelFlags);

/**
 * @brief Makes a new buffer on the open output and sets the mixer up for its format (snd_Startup_593CC1).
 * @param frequency Output rate in Hz.
 * @param maxChannels Voice count.
 * @param config Not 0: a scratch buffer for each channel.
 * @param levelFlags Output level mode.
 * @return 0 on success, 1 without an output, else the error of the output or the mixer.
 */
int __fastcall snd_InitDriver_598499(unsigned int *frequency, uint16_t maxChannels, int config, char levelFlags);

/** @brief Closes the output and frees the mixer. */
void snd_FullShutdown_59850B(void);

/** @brief Releases the buffer of the output, which stays open, and frees the mixer. */
void snd_LightShutdown_598521(void);

char snd_StreamingBusyStub_59859A(void);
void __fastcall snd_null_598649(unsigned int voiceIdx);
void __fastcall snd_WriteMixOutput_59A230(int channelStateBase, int sampleCount, int16_t *outBuf);
char __fastcall snd_AllocMixer_59AA30(snd_MixerContext *fpuChannelBase, int maxChannels,
                                      unsigned int frequency, char fpuOutputFormat,
                                      char fpuRampEnable, int bufferSize, int perChannelMix,
                                      char outputLevelMode);
void snd_FreeMixer_59AAE9(void);
void __fastcall snd_ByteFill_59AB30(void *dst, char value, unsigned int count);
char __fastcall snd_AllocMmxRingBuffers_59AB6C(int maxChannels, int frequency, int bufferSize,
                                               int perChannelScratch, char fpuKernelSel);
void snd_FreeMmxRingBuffers_59AE06(void);

/* Saturate a 32-bit accumulator to signed 16-bit (PACKSSDW semantics). */
static inline int16_t snd_render_sat16(int32_t v) {
    if (v > 32767) {
        return (int16_t)32767;
    }
    if (v < -32768) {
        return (int16_t)-32768;
    }
    return (int16_t)v;
}

/* Saturating signed 16-bit add/sub (PADDSW / PSUBSW semantics). */
static inline int16_t snd_render_satadd16(int16_t a, int16_t b) {
    return snd_render_sat16((int32_t)a + (int32_t)b);
}

static inline int16_t snd_render_satsub16(int16_t a, int16_t b) {
    return snd_render_sat16((int32_t)a - (int32_t)b);
}


#ifdef __cplusplus
}
#endif
