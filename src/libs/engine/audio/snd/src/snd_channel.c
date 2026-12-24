/**
 * @file snd_channel.c
 * @brief Channel layer over the MMX mixer: every call goes to its snd_Mmx*
 *        function. Also the mix-gain computation, the write of the mix output
 *        and the allocate / free of the mixer.
 *
 * The original has a second, x87 mixer behind the same calls but never selects
 * it, so only the MMX mixer is ported.
 *
 * Address cluster 0x59A230..0x59AB6B.
 *
 * Original source file: snd.c (binary).
 */

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"

#include "snd_internal.h"

/* The byte-exact MMX gain-table block (volume curve, pan curve, 32767.0f). */
#include "snd_volpan.inc"

/** @brief Mix one tick and write it to the output buffer. */
void __fastcall snd_WriteMixOutput_59A230(int channelStateBase, int sampleCount, int16_t *outBuf)
{
    (void)channelStateBase;
    snd_MmxMixWriteOutput_59B193(sampleCount, outBuf);
}

char __fastcall snd_ChannelIsActive_59A279(uint8_t channelIdx)
{
    return (char)snd_MmxChannelIsActive_59C03D(channelIdx);
}

void __fastcall snd_ChannelSetEnvelope_59A2C9(uint8_t channel, const snd_EnvelopePacket *envelope)
{
    snd_MmxChannelSetEnvelope_59C44E(channel, envelope);
}

void __fastcall snd_ChannelSetReleaseTime_59A372(uint8_t channel, uint16_t releaseTime)
{
    snd_MmxChannelSetReleaseTime_59C4C6(channel, releaseTime);
}

void __fastcall snd_ChannelLoadSample_59A3BC(uint8_t channel, const snd_SampleDesc *sample, uint8_t resetEnv)
{
    snd_MmxChannelLoadSample_59C059(channel, sample, resetEnv);
}

void __fastcall snd_ChannelSetPitch_59A4D4(uint8_t channel, uint16_t pitchRatio)
{
    snd_MmxChannelSetPitch_59C156(channel, pitchRatio);
}

void __fastcall snd_ChannelKickVoice_59A545(uint8_t channel, uint8_t rampOn)
{
    (void)rampOn;
    snd_MmxChannelKickVoice_59C1AA(channel);
}

void __fastcall snd_ChannelReleaseTail_59A594(uint8_t channel)
{
    snd_MmxChannelReleaseTail_59C21F(channel);
}

void __fastcall snd_ChannelStopVoice_59A5DC(uint8_t channel)
{
    snd_MmxChannelStopVoice_59C4ED(channel);
}

void __fastcall snd_ChannelEnterRelease_59A624(uint8_t channel)
{
    snd_MmxChannelEnterRelease_59B156(channel);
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

void __fastcall snd_ChannelSetVolume_59A66C(uint8_t channel, int vol, int pan, int aux1, int aux2)
{
    float outL, outR, outAuxA, outAuxB;
    int16_t targetAuxB, targetR, targetAuxA, targetL;

    snd_ComputeMmxMixGains_59A748(&outL, &outR, &outAuxA, &outAuxB, vol, pan, aux1, aux2);
    targetAuxB = snd_FistpI16((float)(outAuxB * snd_GainToI16Scale_641568));
    targetR = snd_FistpI16((float)(outR * snd_GainToI16Scale_641568));
    targetAuxA = snd_FistpI16((float)(outAuxA * snd_GainToI16Scale_641568));
    targetL = snd_FistpI16((float)(outL * snd_GainToI16Scale_641568));
    snd_MmxChannelSetTargetVolumes_59C3E1(channel, targetR, targetL, targetAuxA, targetAuxB);
}

/* 2^-16: Q16 fraction -> float (0x5E2EBC). */
#define SND_MMX_Q16_FRAC 1.52587890625e-05f
/* 2^-22: Q22 fraction -> float. */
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

void __fastcall snd_ChannelClear_59A999(uint8_t channelIdx)
{
    snd_MmxChannelKill_59C3C4(channelIdx);
}

unsigned int __fastcall snd_ChannelGetPlayPos_59A9D9(uint8_t channelIdx)
{
    return (unsigned int)snd_MmxChannelGetPlayPos_59C50A(channelIdx);
}

/** @brief Allocate the mixer. The fpu* arguments belong to the x87 mixer and are not used. */
char __fastcall snd_AllocMixer_59AA30(snd_MixerContext *fpuChannelBase, int maxChannels, unsigned int frequency,
                                      char fpuOutputFormat, char fpuRampEnable, int bufferSize, int perChannelMix,
                                      char outputLevelMode)
{
    (void)fpuChannelBase;
    (void)fpuOutputFormat;
    (void)fpuRampEnable;

    return snd_AllocMmxRingBuffers_59AB6C(maxChannels, (int)frequency, bufferSize, perChannelMix, outputLevelMode);
}

/** @brief Free the mixer. */
void snd_FreeMixer_59AAE9(void)
{
    snd_FreeMmxRingBuffers_59AE06();
}

/** @brief Byte memset. */
void __fastcall snd_ByteFill_59AB30(void *dst, char value, unsigned int count) {
    memset(dst, value, count);
}
