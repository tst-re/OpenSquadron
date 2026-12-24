#pragma once

/**
 * @file snd_mixdsp.h
 * @brief Vector and matrix math of the 3D solver, two calls of the channel
 *        layer, small hooks, and the voice context of the x87 mixer.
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
/*  Voice context of the x87 mixer (84 B)                              */
/* ------------------------------------------------------------------ */

/**
 * Voice of the x87 mixer of the original (0x54 B), element of
 * snd_MixerContext_7C2640. That mixer is not ported: the array is only passed
 * along. The MMX mixer uses snd_MmxChannelState.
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
/*  Channel calls                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Hard-stop a channel (active = 0, no release tail).
 * @param channel Slot index.
 */
void __fastcall snd_MmxChannelKill_59C3C4(uint8_t channel);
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
 * @brief Read the CPU time-stamp counter (rdtsc).
 * @return EDX:EAX of rdtsc.
 */
uint64_t snd_ReadTimestampCounter_599D9F(void);
/**
 * @brief Sets snd_OutputPaused_6E1964 (WM_ACTIVATEAPP via snd_SetTimerActive_593DBA).
 * @param paused 1 = pause output, 0 = resume.
 * @details 1 = app deactivated: snd_LockBuffer_597280 stops the secondary buffer and skips mixing; 0 =
 *          resume (the buffer is restarted on the next pump). Written without the mixer lock.
 */
void __fastcall snd_SetOutputPaused_59878C(char paused);

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

extern const int64_t snd_PmaddwdSumPair_64156C;
extern unsigned int snd_LcgState_63EC04;

#ifdef __cplusplus
}
#endif
