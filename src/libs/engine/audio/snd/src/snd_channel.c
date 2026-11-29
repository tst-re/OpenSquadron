/**
 * @file snd_channel.c
 * @brief Channel dispatch layer (FPU / MMX selection on snd_MixPath_6E1B98),
 *        MMX mix-gain computation, mix-output write dispatch and the mixer
 *        backend allocate / free.
 *
 * snd_AllocMixer_59AA30 always sets snd_MixPath_6E1B98 = 1, so the FPU
 * branches (snd_MixPath 0) are never taken. They call the stubbed snd_Fpu*
 * functions; FPU branches that touch snd_MixerContext_7C2640 inline are
 * stubs.
 *
 * Address cluster 0x59A230..0x59AB6B.
 *
 * Original source file: snd.c (binary).
 */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_render.h"

#include "snd_internal.h"

/* The byte-exact MMX gain-table block (volume curve, pan curve, 32767.0f). */
#include "snd_volpan.inc"

void *snd_LegacyFpuHeap_6E1B94;

uint8_t snd_MixPath_6E1B98 = 1; /* set to 1 by snd_AllocMixer_59AA30 */

/* FPU context array as the FPU dispatch branches index it. */
#define SND_FPU_CTX ((snd_MixerContext *)snd_MixerContext_7C2640)

/** @brief Mix one tick and write it to the output buffer. */
void __fastcall snd_WriteMixOutput_59A230(int channelStateBase, int sampleCount,
                                          int16_t *outBuf) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxMixWriteOutput_59B193(sampleCount, outBuf);
        }
    } else {
        snd_FpuMixWriteOutput_598DC0((snd_MixerContext *)(intptr_t)channelStateBase, sampleCount,
                                     outBuf);
    }
}

char __fastcall snd_ChannelIsActive_59A279(uint8_t channelIdx) {
    if (!snd_MixPath_6E1B98) {
        return 0; /* STUB: FPU path reads snd_MixerContext_7C2640[channelIdx].active */
    }
    if (snd_MixPath_6E1B98 == 1) {
        return (char)snd_MmxChannelIsActive_59C03D(channelIdx);
    }
    return 0;
}

void __fastcall snd_ChannelSetEnvelope_59A2C9(uint8_t channel, const snd_EnvelopePacket *envelope) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelSetEnvelope_59C44E(channel, envelope);
        }
    } else {
        /* STUB: FPU path stores the envelope into snd_MixerContext_7C2640[channel]. */
    }
}

void __fastcall snd_ChannelSetReleaseTime_59A372(uint8_t channel, uint16_t releaseTime) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelSetReleaseTime_59C4C6(channel, releaseTime);
        }
    } else {
        /* STUB: FPU path stores envReleaseTime into snd_MixerContext_7C2640[channel]. */
    }
}

void __fastcall snd_ChannelLoadSample_59A3BC(uint8_t channel, const snd_SampleDesc *sample,
                                             uint8_t resetEnv) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelLoadSample_59C059(channel, sample, resetEnv);
        }
    } else {
        /* STUB: FPU path stores the sample pointers into snd_MixerContext_7C2640[channel]. */
    }
}

void __fastcall snd_ChannelSetPitch_59A4D4(uint8_t channel, uint16_t pitchRatio) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelSetPitch_59C156(channel, pitchRatio);
        }
    } else {
        /* STUB: FPU path stores min(pitchRatio, 0x2000) into snd_MixerContext_7C2640[channel]. */
    }
}

void __fastcall snd_ChannelKickVoice_59A545(uint8_t channel, uint8_t rampOn) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelKickVoice_59C1AA(channel);
        }
    } else {
        snd_FpuChannelKickVoice_59918A(&SND_FPU_CTX[channel], rampOn);
    }
}

void __fastcall snd_ChannelReleaseTail_59A594(uint8_t channel) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelReleaseTail_59C21F(channel);
        }
    } else {
        snd_FpuChannelReleaseTail_59920F(&SND_FPU_CTX[channel]);
    }
}

void __fastcall snd_ChannelStopVoice_59A5DC(uint8_t channel) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelStopVoice_59C4ED(channel);
        }
    } else {
        snd_FpuChannelStopVoice_59923E(&SND_FPU_CTX[channel]);
    }
}

void __fastcall snd_ChannelEnterRelease_59A624(uint8_t channel) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelEnterRelease_59B156(channel);
        }
    } else {
        snd_FpuChannelEnterRelease_59910C(&SND_FPU_CTX[channel]);
    }
}

/*
 * fistp m16 of a float under round-to-nearest: nearest integer (ties to
 * even); a result outside [-32768, 32767] (or NaN) stores the integer
 * indefinite 0x8000.
 */
static int16_t snd_FistpI16(float value) {
    float rounded = nearbyintf(value);
    if (rounded >= -32768.0f && rounded <= 32767.0f) {
        return (int16_t)rounded;
    }
    return INT16_MIN; /* 0x8000 */
}

void __fastcall snd_ChannelSetVolume_59A66C(uint8_t channel, int vol, int pan, int aux1,
                                            int aux2) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            float outL, outR, outAuxA, outAuxB;
            int16_t targetAuxB, targetR, targetAuxA, targetL;

            snd_ComputeMmxMixGains_59A748(&outL, &outR, &outAuxA, &outAuxB, vol, pan, aux1, aux2);
            targetAuxB = snd_FistpI16((float)(outAuxB * snd_GainToI16Scale_641568));
            targetR = snd_FistpI16((float)(outR * snd_GainToI16Scale_641568));
            targetAuxA = snd_FistpI16((float)(outAuxA * snd_GainToI16Scale_641568));
            targetL = snd_FistpI16((float)(outL * snd_GainToI16Scale_641568));
            snd_MmxChannelSetTargetVolumes_59C3E1(channel, targetR, targetL, targetAuxA,
                                                  targetAuxB);
        }
    } else {
        snd_FpuComputeStereoGains_598CD9(&SND_FPU_CTX[channel].targetVolL,
                                         &SND_FPU_CTX[channel].targetVolR, (unsigned int)vol,
                                         (unsigned int)pan);
    }
}

/* 2^-16: Q16 fraction -> float (0x5E2EBC). */
#define SND_MMX_Q16_FRAC 1.52587890625e-05f
/* 2^-22: Q22 fraction -> float (snd_PanFracScale, 0x5E2F30). */
#define SND_MMX_Q22_FRAC 2.384185791015625e-07f
/* -3 dB gain 0.7079f (snd_Minus3dBGain, 0x5E2F2C) and its negation (0x5E2F28). */
#define SND_MMX_MINUS3DB 0.7078999876976013f

/*
 * One curve lerp of snd_ComputeMmxMixGains_59A748, every operation rounded
 * to float as the x87 code does with the mixer's 24-bit precision control:
 *   f = fracInt * scale;  out = (1 - f) * curve[idx] + f * curve[idx + 1]
 */
static float snd_MmxCurveLerp(const float *curve, int idx, int fracInt, float scale) {
    float f = (float)((float)fracInt * scale);
    float lo = (float)((float)(1.0f - f) * curve[idx]);
    float hi = (float)(f * curve[idx + 1]);
    return (float)(lo + hi);
}

void __fastcall snd_ComputeMmxMixGains_59A748(float *outL, float *outR, float *outAuxA,
                                              float *outAuxB, int vol, int pan, int aux1,
                                              int aux2) {
    float volGain;
    float curve;
    float dryGain;
    int aux1Dry;
    int panLeft;

    if (vol > 0x7F0000) {
        vol = 0x7F0000;
    }
    volGain = snd_MmxCurveLerp(snd_VolCurveMmx_64135C, vol >> 16, vol & 0xFFFF, SND_MMX_Q16_FRAC);
    curve = snd_MmxCurveLerp(snd_PanCurveMmx_64155C, aux1 >> 22, aux1 & 0x3FFFFF,
                             SND_MMX_Q22_FRAC);
    *outAuxA = (float)((float)(volGain * curve) * SND_MMX_MINUS3DB);
    aux1Dry = 0x7F0000 - aux1;
    curve = snd_MmxCurveLerp(snd_PanCurveMmx_64155C, aux1Dry >> 22, aux1Dry & 0x3FFFFF,
                             SND_MMX_Q22_FRAC);
    dryGain = (float)(volGain * curve);
    if (pan == 0x800000) {
        *outL = (float)(dryGain * SND_MMX_MINUS3DB);
        *outR = (float)(dryGain * -SND_MMX_MINUS3DB);
    } else {
        curve = snd_MmxCurveLerp(snd_PanCurveMmx_64155C, pan >> 22, pan & 0x3FFFFF,
                                 SND_MMX_Q22_FRAC);
        *outR = (float)(dryGain * curve);
        panLeft = 0x7F0000 - pan;
        curve = snd_MmxCurveLerp(snd_PanCurveMmx_64155C, panLeft >> 22, panLeft & 0x3FFFFF,
                                 SND_MMX_Q22_FRAC);
        *outL = (float)(dryGain * curve);
    }
    if (aux2 > 0x7F0000) {
        aux2 = 0x7F0000;
    }
    curve = snd_MmxCurveLerp(snd_VolCurveMmx_64135C, aux2 >> 16, aux2 & 0xFFFF, SND_MMX_Q16_FRAC);
    *outAuxB = (float)(curve * SND_MMX_MINUS3DB);
}

void __fastcall snd_ChannelClear_59A999(uint8_t channelIdx) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_MmxChannelKill_59C3C4(channelIdx);
        }
    } else {
        /* STUB: FPU path clears snd_MixerContext_7C2640[channelIdx].active. */
    }
}

unsigned int __fastcall snd_ChannelGetPlayPos_59A9D9(uint8_t channelIdx) {
    if (!snd_MixPath_6E1B98) {
        return 0; /* STUB: FPU path returns (workCurPtr - curPtr) >> 1 */
    }
    if (snd_MixPath_6E1B98 == 1) {
        return (unsigned int)snd_MmxChannelGetPlayPos_59C50A(channelIdx);
    }
    return 0;
}

/** @brief Select the MMX mix path and allocate the mixer busses. */
char __fastcall snd_AllocMixer_59AA30(snd_MixerContext *fpuChannelBase, int maxChannels,
                                      unsigned int frequency, char fpuOutputFormat,
                                      char fpuRampEnable, int bufferSize, int perChannelMix,
                                      char outputLevelMode) {
    (void)fpuChannelBase;
    (void)fpuOutputFormat;
    (void)fpuRampEnable;
    snd_MixPath_6E1B98 = 1;
    snd_LegacyFpuHeap_6E1B94 = 0;
    return snd_AllocMmxRingBuffers_59AB6C(maxChannels, (int)frequency, bufferSize,
                                          perChannelMix, outputLevelMode);
}

/** @brief Free the mixer state: the MMX bus pool (or the FPU hook) and the legacy FPU heap. */
void snd_FreeMixer_59AAE9(void) {
    if (snd_MixPath_6E1B98) {
        if (snd_MixPath_6E1B98 == 1) {
            snd_FreeMmxRingBuffers_59AE06();
        }
    } else {
        snd_FpuFreeMixerNop_599189();
    }
    if (snd_LegacyFpuHeap_6E1B94) {
        free(snd_LegacyFpuHeap_6E1B94);
    }
}

/** @brief Byte memset. */
void __fastcall snd_ByteFill_59AB30(void *dst, char value, unsigned int count) {
    memset(dst, value, count);
}
