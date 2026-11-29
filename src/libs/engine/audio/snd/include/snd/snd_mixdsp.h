#pragma once

/**
 * @file snd_mixdsp.h
 * @brief FPU (x87) software-mixer path (snd_MixPath 0), the float-bus
 *        helpers of the MMX pump, the channel dispatch shims, plus the shared
 *        vec/matrix math used by the 3D solver.
 *
 * The port runs only the integer MMX mixer (snd_MixPath_6E1B98 = 1,
 * snd_MixUseFloat_7C173B = 0). The snd_Fpu* functions, the four float
 * resamplers and the float-bus helpers are stubs with the original
 * signatures.
 *
 * Original source file: snd.c (binary).
 */

#include <stddef.h>
#include <stdint.h>

#include "snd/snd_3d.h" /* math_vec3 / math_matrix4x3 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  FPU mixer per-voice context (84 B) -- refined snd_MixerContext      */
/* ------------------------------------------------------------------ */

/**
 * FPU-path per-voice channel state (0x54 B), element of
 * snd_MixerContext_7C2640. The MMX path uses snd_MmxChannelState instead.
 */
typedef struct snd_MixerContext {
    int32_t curPtr;           /* +0x00 sample-data pointer (as int) */
    int32_t totalSamples;     /* +0x04 */
    int32_t loopStartPtr;     /* +0x08 */
    int32_t loopLength;       /* +0x0C */
    int32_t postLoopSamples;  /* +0x10 */
    uint16_t pitchRatio;      /* +0x14 Q4.12 */
    uint8_t active;           /* +0x16 */
    uint8_t flags;            /* +0x17 bit0 interpolate, bit1 dry bus */
    int32_t workCurPtr;       /* +0x18 */
    int32_t remainingSamples; /* +0x1C */
    uint32_t phaseAccum;      /* +0x20 */
    float interpFrac;         /* +0x24 */
    float targetVolL;         /* +0x28 */
    float targetVolR;         /* +0x2C */
    float envLevel;           /* +0x30 */
    float envStep;            /* +0x34 */
    float envNext;            /* +0x38 */
    int16_t envAttackTime;    /* +0x3C */
    int16_t envDecayTime;     /* +0x3E */
    float envTarget;          /* +0x40 */
    int16_t envReleaseTime;   /* +0x44 */
    uint8_t voiceState;       /* +0x46 0 attack, 1 decay, 2 sustain, 3 release */
    uint8_t envGate;          /* +0x47 */
    float envTimeLeft;        /* +0x48 */
    float tailL;              /* +0x4C */
    float tailR;              /* +0x50 */
} snd_MixerContext;

_Static_assert(sizeof(snd_MixerContext) == 0x54, "snd_MixerContext size");
_Static_assert(offsetof(snd_MixerContext, loopLength) == 0x0C, "loopLength");
_Static_assert(offsetof(snd_MixerContext, pitchRatio) == 0x14, "pitchRatio");
_Static_assert(offsetof(snd_MixerContext, active) == 0x16, "active");
_Static_assert(offsetof(snd_MixerContext, flags) == 0x17, "flags");
_Static_assert(offsetof(snd_MixerContext, workCurPtr) == 0x18, "workCurPtr");
_Static_assert(offsetof(snd_MixerContext, remainingSamples) == 0x1C, "remainingSamples");
_Static_assert(offsetof(snd_MixerContext, phaseAccum) == 0x20, "phaseAccum");
_Static_assert(offsetof(snd_MixerContext, interpFrac) == 0x24, "interpFrac");
_Static_assert(offsetof(snd_MixerContext, targetVolL) == 0x28, "targetVolL");
_Static_assert(offsetof(snd_MixerContext, targetVolR) == 0x2C, "targetVolR");
_Static_assert(offsetof(snd_MixerContext, envLevel) == 0x30, "envLevel");
_Static_assert(offsetof(snd_MixerContext, envStep) == 0x34, "envStep");
_Static_assert(offsetof(snd_MixerContext, envNext) == 0x38, "envNext");
_Static_assert(offsetof(snd_MixerContext, envAttackTime) == 0x3C, "envAttackTime");
_Static_assert(offsetof(snd_MixerContext, envTarget) == 0x40, "envTarget");
_Static_assert(offsetof(snd_MixerContext, envReleaseTime) == 0x44, "envReleaseTime");
_Static_assert(offsetof(snd_MixerContext, voiceState) == 0x46, "voiceState");
_Static_assert(offsetof(snd_MixerContext, envGate) == 0x47, "envGate");
_Static_assert(offsetof(snd_MixerContext, envTimeLeft) == 0x48, "envTimeLeft");
_Static_assert(offsetof(snd_MixerContext, tailL) == 0x4C, "tailL");
_Static_assert(offsetof(snd_MixerContext, tailR) == 0x50, "tailR");

/* ------------------------------------------------------------------ */
/*  Shared vec / matrix math (3D solver)                               */
/* ------------------------------------------------------------------ */

float snd_FloatSqrt_598B3F(float x);
void __fastcall snd_TransformPoint4x3_5987A0(const math_matrix4x3 *matrix,
                                             const math_vec3 *inputPoint,
                                             math_vec3 *outputPoint);
float __fastcall snd_Vec3Normalize_598849(math_vec3 *vec);
void __fastcall snd_Vec3Cross_5988B9(math_vec3 *result, const math_vec3 *a, const math_vec3 *b);
void __fastcall snd_InvertMatrix4x3_598926(math_matrix4x3 *outInverse,
                                           const math_matrix4x3 *inMatrix);

/* ------------------------------------------------------------------ */
/*  FPU mixer (snd_MixPath 0) -- stubs                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief FPU mixer: volume + pan -> left/right float gains of one voice.
 * @param outL Left gain output.
 * @param outR Right gain output.
 * @param vol Q16 volume.
 * @param pan Q22 pan.
 */
void snd_FpuComputeStereoGains_598CD9(float *outL, float *outR, unsigned int vol, unsigned int pan);
/**
 * @brief FPU (x87) mix pump for one tick (snd_MixPath 0).
 * @param channelStateBase First snd_MixerContext slot.
 * @param sampleCount Frames in the tick.
 * @param outBuf Output PCM buffer.
 */
void snd_FpuMixWriteOutput_598DC0(snd_MixerContext *channelStateBase, int sampleCount,
                                  void *outBuf);
/* __usercall: channel in EAX, returns EAX. */
/**
 * @brief FPU channel: start the attack stage of the volume envelope.
 * @param channel Voice slot.
 * @return @p channel.
 */
snd_MixerContext *snd_FpuChannelBeginAttack_598F60(snd_MixerContext *channel);
/* __usercall: channel in EAX, sampleCount in EBX. */
/**
 * @brief FPU channel: advance the ADSR volume envelope by one mix block.
 * @param channel Voice slot.
 * @param sampleCount Frames in the block.
 */
void snd_FpuStepEnvelope_598FA4(snd_MixerContext *channel, int sampleCount);
/**
 * @brief FPU channel: request release (voiceState = 2, envelope gate closed).
 * @param channel Voice slot.
 */
void snd_FpuChannelEnterRelease_59910C(snd_MixerContext *channel);
/**
 * @brief FPU channel: route the voice to the dry bus (flags |= 2).
 * @param channel Voice slot.
 */
void snd_FpuChannelSetDryBus_59911B(snd_MixerContext *channel);
/**
 * @brief FPU mixer context init (MixPath 0 branch of snd_AllocMixer_59AA30).
 * @param channelStateBase First snd_MixerContext slot.
 * @param channelCount Slots walked per tick.
 * @param frequency Mix rate in Hz.
 * @param outputFormat Output format byte (8 = U8 mono, 9 = I8 stereo, 17 = I16 stereo).
 * @param rampEnable Allows the interpolating voice path.
 * @param wetBus Reverb-input float bus.
 * @param dryBus Direct float bus.
 */
void snd_FpuInitMixContext_599126(snd_MixerContext *channelStateBase, int channelCount,
                                  unsigned int frequency, int outputFormat, char rampEnable,
                                  float *wetBus, float *dryBus);
/**
 * @brief FPU mixer free hook (MixPath 0 branch of snd_FreeMixer_59AAE9); empty.
 */
void snd_FpuFreeMixerNop_599189(void);
/**
 * @brief FPU channel: start a voice.
 * @param channel Voice slot.
 * @param rampOn Requests the interpolating path.
 */
void snd_FpuChannelKickVoice_59918A(snd_MixerContext *channel, uint8_t rampOn);
/**
 * @brief FPU channel: deactivate and bank the last output pair.
 * @param channel Voice slot.
 */
void snd_FpuChannelReleaseTail_59920F(snd_MixerContext *channel);
/**
 * @brief FPU channel: key off (envelope gate closed).
 * @param channel Voice slot.
 */
void snd_FpuChannelStopVoice_59923E(snd_MixerContext *channel);
/* __usercall: channel in EAX, mixBuf in EDX, sampleCount in EBX, busFlags in EBP. */
/**
 * @brief FPU voice kernel: render one block of a voice into a bus, overwriting it.
 */
void snd_FpuMixVoiceWrite_59926D(int channel, float *mixBuf, int sampleCount, int busFlags);
/**
 * @brief FPU voice kernel: render one block of a voice and add it to a bus.
 */
void snd_FpuMixVoiceAdd_5995DE(int channel, float *mixBuf, int sampleCount, int busFlags);
/* __usercall output writers: first pointer in EAX, outBuf in EDX, dryBus in ECX,
 * sampleCount in EBX (EDX for the reverb / release-tail helpers). */
/**
 * @brief Sum wet + dry float buses and write 16-bit stereo PCM.
 */
void snd_FpuOutputI16StereoMix_599987(float *wetBus, int16_t *outBuf, float *dryBus,
                                      int sampleCount);
/**
 * @brief Convert one float bus to 16-bit stereo PCM (no reverb).
 * @return @p bus.
 */
float *snd_FpuOutputI16Stereo_599A2F(float *bus, int outBuf, int sampleCount);
/**
 * @brief Convert one float bus to unsigned 8-bit mono PCM (no reverb).
 */
void snd_FpuOutputU8Mono_599AD5(float *bus, uint8_t *outBuf, int sampleCount);
/**
 * @brief Sum wet + dry float buses to unsigned 8-bit mono PCM.
 */
void snd_FpuOutputU8MonoMix_599B1A(float *wetBus, uint8_t *outBuf, float *dryBus, int sampleCount);
/**
 * @brief Convert one float bus to signed 8-bit stereo PCM (no reverb).
 */
void snd_FpuOutputI8Stereo_599B6D(float *bus, int8_t *outBuf, int sampleCount);
/**
 * @brief Sum wet + dry float buses to signed 8-bit stereo PCM.
 */
void snd_FpuOutputI8StereoMix_599BF1(float *wetBus, int8_t *outBuf, float *dryBus,
                                     int sampleCount);
/**
 * @brief Multi-tap stereo reverb applied in place to the wet bus.
 */
void snd_FpuReverbProcess_599C87(float *wetBus, int sampleCount);
/**
 * @brief Add the decaying release-tail offset to every frame of a bus.
 */
void snd_FpuApplyReleaseTailDecay_599D44(float *bus, int sampleCount);
/**
 * @brief Read the CPU time-stamp counter (rdtsc).
 * @return EDX:EAX of rdtsc.
 */
uint64_t snd_ReadTimestampCounter_599D9F(void);

/* Float-bus resamplers of snd_MmxMixWriteOutput_59B193 (snd_MixUseFloat != 0) -- stubs. */
/**
 * @brief Float resampler: 4-tap polyphase, 4 output buses (reverb send).
 * @param workArea snd_MmxMixWriteOutput_59B193 per-voice work area.
 */
void snd_FpuResamp4TapMixWet_59C530(int workArea);
/**
 * @brief Float resampler: nearest sample, 4 output buses (reverb send).
 * @param workArea snd_MmxMixWriteOutput_59B193 per-voice work area.
 */
void snd_FpuResampPointMixWet_59C8FD(int workArea);
/**
 * @brief Float resampler: nearest sample, 2 output buses (no reverb send).
 * @param workArea snd_MmxMixWriteOutput_59B193 per-voice work area.
 */
void snd_FpuResampPointMixDry_59CBE6(int workArea);
/**
 * @brief Float resampler: 4-tap polyphase, 2 output buses (no reverb send).
 * @param workArea snd_MmxMixWriteOutput_59B193 per-voice work area.
 */
void snd_FpuResamp4TapMixDry_59CDD5(int workArea);

/* ------------------------------------------------------------------ */
/*  Float-bus helpers (stubs) + dispatch shims                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Seed the four float busses for a tick (float-bus variant).
 * @param sampleCount Frames in the tick.
 *
 * Original: snd.c
 */
void snd_MixInitBussesFpu_59BEAC(unsigned int sampleCount);
/**
 * @brief Decay the float release-tail accumulators by 0.97 (float-bus variant).
 *
 * Original: snd.c
 */
void snd_MixDecayReleaseAccumFpu_59BFEC(void);
/**
 * @brief Hard-stop a channel (active = 0, no release tail).
 * @param channel Slot index.
 */
void __fastcall snd_MmxChannelKill_59C3C4(uint8_t channel);
/**
 * @brief Convert the two float busses to interleaved i16 (float-bus variant).
 * @param outBuf Destination, 2 * sampleCount i16.
 * @param sampleCount Frames to write.
 */
void snd_MixOutputI16StereoSat_59AE89(int16_t *outBuf, int sampleCount);
/**
 * @brief Hard-stop a channel without a release tail.
 * @param channelIdx Mixer channel.
 */
void __fastcall snd_ChannelClear_59A999(uint8_t channelIdx);
/**
 * @brief A channel's play position in samples.
 * @param channelIdx Mixer channel.
 * @return Integer sample index.
 */
unsigned int __fastcall snd_ChannelGetPlayPos_59A9D9(uint8_t channelIdx);

/* ------------------------------------------------------------------ */
/*  Misc no-op / timer hooks                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Empty hook.
 * @param arg Ignored.
 */
void __fastcall snd_NoopShutdownHook_5986EF(int arg);
/**
 * @brief Empty hook.
 */
void snd_NoopTickInner_5986FA(void);
/**
 * @brief Sets snd_OutputPaused_6E1964 (WM_ACTIVATEAPP via snd_SetTimerActive_593DBA).
 * @param paused 1 = pause output, 0 = resume.
 * @details 1 = app deactivated: snd_LockBuffer_597280 stops the secondary buffer and skips mixing; 0 =
 *          resume (the buffer is restarted on the next pump). Written without the mixer lock.
 */
void __fastcall snd_SetOutputPaused_59878C(char paused);

/* ------------------------------------------------------------------ */
/*  FPU DSP globals                                                    */
/* ------------------------------------------------------------------ */

extern int snd_FpuChannelCount_6E1B70;
extern int snd_FpuOutputFormat_6E1B78;
extern float snd_FpuMsPerTick_6E1B7C;
extern float *snd_FpuMixBufWet_6E1B80;
extern float *snd_FpuMixBufDry_6E1B84;
extern float snd_FpuMixBufLastL_6E1B88;
extern float snd_FpuMixBufLastR_6E1B8C;
extern uint8_t snd_FpuRampEnable_6E1B90;
extern uint8_t snd_FpuReverbEnable_6E1B91;
extern int64_t snd_FpuReleaseTailAccum_6E1B68;

extern int snd_FpuReverbTapCount_6E19C0;
extern int snd_FpuReverbWriteIdx_6E19C8;
extern int snd_FpuReverbMask_6E19CC;
extern float snd_FpuReverbFeedbackGainL_6E19D0;
extern float snd_FpuReverbFeedbackGainR_6E19D4;
extern float snd_FpuReverbDryGainL_6E19D8;
extern float snd_FpuReverbDryGainR_6E19DC;
extern float snd_FpuReverbWetGainL_6E19E0;
extern float snd_FpuReverbWetGainR_6E19E4;

extern const float snd_FpuQ12ToFloat_641340;
extern const float snd_FpuFloatToIntBias_641354;
extern const float snd_FpuReleaseTailDecay_641358;
extern const float snd_MixOutputI16Threshold_641978;
extern const float snd_MixReleaseAccumDecayFpu_64197C;
extern const float snd_PanCenterAttenuation_641318;
extern const float snd_PanFracScale_641328;
extern const int64_t snd_PmaddwdSumPair_64156C;
extern const float snd_PanCurveFpu_64131C[3];
extern const float snd_flt_641118[129];

extern unsigned int snd_LcgState_63EC04;

#ifdef __cplusplus
}
#endif
