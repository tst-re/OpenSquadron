/**
 * @file snd_fpu.c
 * @brief FPU (x87) software-mixer path (snd_MixPath 0) and the float-bus
 *        resamplers of the MMX pump, plus the shared rate -> Q12 pitch
 *        helper and the time-stamp counter read.
 *
 * Only the integer MMX mixer runs: every snd_Fpu* function and the
 * four float resamplers are stubs with the original signatures. Their
 * tables and state globals keep the original storage.
 * snd_RateToQ12PitchRatio_599249 and snd_ReadTimestampCounter_599D9F are
 * real code.
 *
 * Address clusters 0x598CD9..0x599DA1 and 0x59C530..0x59D0AF (resample
 * kernels).
 *
 * Original source file: snd.c (binary).
 */

#include <intrin.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "snd/snd_3d.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_render.h"

#include "snd_internal.h"

/*
 * Load-image note: the zero-initialised globals below whose EXE virtual
 * addresses are at or past the .data section's raw-data end (0x645C00) are
 * zero-filled by the loader at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */

/*
 * FPU volume curve (128 entries in the binary). snd_FpuComputeStereoGains
 * reads index HIWORD(vol)+1, which for the clamped max (0x7F0000) touches
 * index 128 -- in the binary that read lands on the adjacent
 * snd_PanCenterAttenuation_641318 (0.7079). A 129th element mirrors that
 * value so the never-taken FPU read stays in-bounds and numerically exact.
 */
const float snd_flt_641118[129] = {
    0.0f, 3.0518498533638194e-05f, 0.00015259299834724516f, 0.00039674100116826594f,
    0.0007019260083325207f, 0.001129179960116744f, 0.0016479999758303165f, 0.0022278500255197287f,
    0.0029297799337655306f, 0.0037232600152492523f, 0.0046082898043096066f, 0.0055848900228738785f,
    0.0066530401818454266f, 0.0078432597219944f, 0.009125029668211937f, 0.01049839984625578f,
    0.01196330040693283f, 0.013550199568271637f, 0.01519820000976324f, 0.01699879951775074f,
    0.01886039972305298f, 0.020844100043177605f, 0.02291939966380596f, 0.025116700679063797f,
    0.027405599132180214f, 0.029816599562764168f, 0.032319098711013794f, 0.03494369983673096f,
    0.03765980154275894f, 0.04046750068664551f, 0.04342779889702797f, 0.04647969827055931f,
    0.049623098224401474f, 0.052888598293066025f, 0.0562761016190052f, 0.05978579819202423f,
    0.06338690221309662f, 0.06711020320653915f, 0.07095550000667572f, 0.07492289692163467f,
    0.0789818987250328f, 0.08316289633512497f, 0.08746600151062012f, 0.09192179888486862f,
    0.09646899998188019f, 0.10113800317049026f, 0.10593000054359436f, 0.1108430027961731f,
    0.11587899923324585f, 0.12103600054979324f, 0.12634700536727905f, 0.1317480057477951f,
    0.13730299472808838f, 0.1429789960384369f, 0.1487780064344406f, 0.1547289937734604f,
    0.16077199578285217f, 0.1669970005750656f, 0.17331500351428986f, 0.17978499829769135f,
    0.18640699982643127f, 0.19312100112438202f, 0.2000180035829544f, 0.2070070058107376f,
    0.21417899429798126f, 0.22147299349308014f, 0.22891899943351746f, 0.2364879995584488f,
    0.24420900642871857f, 0.2520830035209656f, 0.2600789964199066f, 0.2682580053806305f,
    0.2765589952468872f, 0.28501200675964355f, 0.29364898800849915f, 0.30240800976753235f,
    0.3113189935684204f, 0.3203830122947693f, 0.3296000063419342f, 0.33899998664855957f,
    0.34852099418640137f, 0.3582260012626648f, 0.36808401346206665f, 0.37809398770332336f,
    0.3882870078086853f, 0.3986330032348633f, 0.4091309905052185f, 0.41981300711631775f,
    0.43064698576927185f, 0.4416640102863312f, 0.45286399126052856f, 0.46421700716018677f,
    0.4757530093193054f, 0.4874419867992401f, 0.49931299686431885f, 0.51139897108078f,
    0.52360600233078f, 0.5360270142555237f, 0.5486310124397278f, 0.5614190101623535f,
    0.5743889808654785f, 0.5875419974327087f, 0.6008790135383606f, 0.6143990159034729f,
    0.6281319856643677f, 0.6420180201530457f, 0.6561480164527893f, 0.6704310178756714f,
    0.6849269866943359f, 0.6996369957923889f, 0.7145299911499023f, 0.7296370267868042f,
    0.7449259757995605f, 0.7604299783706665f, 0.7761470079421997f, 0.7920770049095154f,
    0.8081910014152527f, 0.8245490193367004f, 0.8410900235176086f, 0.8578450083732605f,
    0.8748440146446228f, 0.8920559883117676f, 0.9094520211219788f, 0.9271219968795776f,
    0.9450060129165649f, 0.9630730152130127f, 0.9814140200614929f, 1.0f,
    /* [128] mirrors adjacent snd_PanCenterAttenuation_641318 */
    0.7078999876976013f};

/* Center-pan attenuation (1/sqrt(2)). */
const float snd_PanCenterAttenuation_641318 = 0.7078999876976013f;

/* FPU pan curve (3-point), byte-exact from .rdata. */
const float snd_PanCurveFpu_64131C[3] = {0.0f, 0.7078999876976013f, 1.0f};

/* Q.22 pan fraction scale (2^-22). */
const float snd_PanFracScale_641328 = 2.3799999837592622e-07f;

/* Q4.12 -> float scale (1/4096). */
const float snd_FpuQ12ToFloat_641340 = 0.000244140625f;

/* x87 float-to-int magic bias (1.5 * 2^23). */
const float snd_FpuFloatToIntBias_641354 = 12582912.0f;

/* FPU release-tail decay (0.98). */
const float snd_FpuReleaseTailDecay_641358 = 0.9800000190734863f;

/* FPU reverb state region (base = snd_FpuReverbTapCount_6E19C0). The
 * reverb kernel walks per-tap gains/offsets via &snd_FpuReverbTapCount
 * pointer arithmetic; the region layout mirrors the binary's .data. */
int snd_FpuReverbTapCount_6E19C0 = 0;

int snd_FpuReverbWriteIdx_6E19C8 = 0;

int snd_FpuReverbMask_6E19CC = 0;

float snd_FpuReverbFeedbackGainL_6E19D0;

float snd_FpuReverbFeedbackGainR_6E19D4;

float snd_FpuReverbDryGainL_6E19D8;

float snd_FpuReverbDryGainR_6E19DC;

float snd_FpuReverbWetGainL_6E19E0;

float snd_FpuReverbWetGainR_6E19E4;

int64_t snd_FpuReleaseTailAccum_6E1B68 = 0;

int snd_FpuChannelCount_6E1B70 = 0;

unsigned int snd_MixFrequency_6E1B74 = 32000;

int snd_FpuOutputFormat_6E1B78 = 0;

float snd_FpuMsPerTick_6E1B7C;

float *snd_FpuMixBufWet_6E1B80;

float *snd_FpuMixBufDry_6E1B84;

float snd_FpuMixBufLastL_6E1B88;

float snd_FpuMixBufLastR_6E1B8C;

uint8_t snd_FpuRampEnable_6E1B90 = 0;

void snd_FpuComputeStereoGains_598CD9(float *outL, float *outR, unsigned int vol,
                                      unsigned int pan) {
    /* STUB */
    (void)outL;
    (void)outR;
    (void)vol;
    (void)pan;
}

void snd_FpuMixWriteOutput_598DC0(snd_MixerContext *channelStateBase, int sampleCount,
                                  void *outBuf) {
    /* STUB */
    (void)channelStateBase;
    (void)sampleCount;
    (void)outBuf;
}

snd_MixerContext *snd_FpuChannelBeginAttack_598F60(snd_MixerContext *channel) {
    /* STUB */
    return channel;
}

void snd_FpuStepEnvelope_598FA4(snd_MixerContext *channel, int sampleCount) {
    /* STUB */
    (void)channel;
    (void)sampleCount;
}

void snd_FpuChannelEnterRelease_59910C(snd_MixerContext *channel) {
    /* STUB */
    (void)channel;
}

void snd_FpuChannelSetDryBus_59911B(snd_MixerContext *channel) {
    /* STUB */
    (void)channel;
}

void snd_FpuInitMixContext_599126(snd_MixerContext *channelStateBase, int channelCount,
                                  unsigned int frequency, int outputFormat, char rampEnable,
                                  float *wetBus, float *dryBus) {
    /* STUB */
    (void)channelStateBase;
    (void)channelCount;
    (void)frequency;
    (void)outputFormat;
    (void)rampEnable;
    (void)wetBus;
    (void)dryBus;
}

void snd_FpuFreeMixerNop_599189(void) {
}

void snd_FpuChannelKickVoice_59918A(snd_MixerContext *channel, uint8_t rampOn) {
    /* STUB */
    (void)channel;
    (void)rampOn;
}

void snd_FpuChannelReleaseTail_59920F(snd_MixerContext *channel) {
    /* STUB */
    (void)channel;
}

void snd_FpuChannelStopVoice_59923E(snd_MixerContext *channel) {
    /* STUB */
    (void)channel;
}

unsigned int snd_RateToQ12PitchRatio_599249(unsigned int sampleRate) {
    uint64_t v1 = (uint64_t)sampleRate << 13;
    unsigned int result = ((unsigned int)(v1 / snd_MixFrequency_6E1B74) + 1) >> 1;
    if (result > 0x4000) {
        return 0x4000;
    }
    return result;
}

void snd_FpuMixVoiceWrite_59926D(int channel, float *mixBuf, int sampleCount, int busFlags) {
    /* STUB */
    (void)channel;
    (void)mixBuf;
    (void)sampleCount;
    (void)busFlags;
}

void snd_FpuMixVoiceAdd_5995DE(int channel, float *mixBuf, int sampleCount, int busFlags) {
    /* STUB */
    (void)channel;
    (void)mixBuf;
    (void)sampleCount;
    (void)busFlags;
}

void snd_FpuOutputI16StereoMix_599987(float *wetBus, int16_t *outBuf, float *dryBus,
                                      int sampleCount) {
    /* STUB */
    (void)wetBus;
    (void)outBuf;
    (void)dryBus;
    (void)sampleCount;
}

float *snd_FpuOutputI16Stereo_599A2F(float *bus, int outBuf, int sampleCount) {
    /* STUB */
    (void)outBuf;
    (void)sampleCount;
    return bus;
}

void snd_FpuOutputU8Mono_599AD5(float *bus, uint8_t *outBuf, int sampleCount) {
    /* STUB */
    (void)bus;
    (void)outBuf;
    (void)sampleCount;
}

void snd_FpuOutputU8MonoMix_599B1A(float *wetBus, uint8_t *outBuf, float *dryBus,
                                   int sampleCount) {
    /* STUB */
    (void)wetBus;
    (void)outBuf;
    (void)dryBus;
    (void)sampleCount;
}

void snd_FpuOutputI8Stereo_599B6D(float *bus, int8_t *outBuf, int sampleCount) {
    /* STUB */
    (void)bus;
    (void)outBuf;
    (void)sampleCount;
}

void snd_FpuOutputI8StereoMix_599BF1(float *wetBus, int8_t *outBuf, float *dryBus,
                                     int sampleCount) {
    /* STUB */
    (void)wetBus;
    (void)outBuf;
    (void)dryBus;
    (void)sampleCount;
}

void snd_FpuReverbProcess_599C87(float *wetBus, int sampleCount) {
    /* STUB */
    (void)wetBus;
    (void)sampleCount;
}

void snd_FpuApplyReleaseTailDecay_599D44(float *bus, int sampleCount) {
    /* STUB */
    (void)bus;
    (void)sampleCount;
}

uint64_t snd_ReadTimestampCounter_599D9F(void) {
    return __rdtsc();
}

void snd_FpuResamp4TapMixWet_59C530(int workArea) {
    /* STUB */
    (void)workArea;
}

void snd_FpuResampPointMixWet_59C8FD(int workArea) {
    /* STUB */
    (void)workArea;
}

void snd_FpuResampPointMixDry_59CBE6(int workArea) {
    /* STUB */
    (void)workArea;
}

void snd_FpuResamp4TapMixDry_59CDD5(int workArea) {
    /* STUB */
    (void)workArea;
}
