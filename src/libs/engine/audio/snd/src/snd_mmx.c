/**
 * @file snd_mmx.c
 * @brief MMX mixer: ring-buffer pool allocate / free, the i16 output
 *        writer, envelope stepping, the multi-voice mix pump
 *        (snd_MmxMixWriteOutput_59B193) with its per-voice kernel
 *        (snd_MmxMixChannel = per-channel body of 0x59B193 + the inner
 *        kernel snd_MmxMixVoice_59B9C9), bus init, release-accumulator decay
 *        and the snd_MmxChannel* primitives.
 *
 * The integer MMX code is implemented as bit-exact scalar C. The float-bus
 * variant of the pump (snd_MixUseFloat_7C173B != 0) is not implemented: its
 * helpers are stubs and snd_AllocMmxRingBuffers_59AB6C always selects the
 * integer busses.
 *
 * Address cluster 0x59AB6C..0x59C52F.
 *
 * Original source file: snd.c (binary).
 */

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
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

/* The byte-exact 4-tap Q15 polyphase kernel. */
#include "snd_pitchcoef.inc"

extern int snd_TicksPerBuffer_7CCBCC;
extern unsigned int snd_MixFrequency_6E1B74;

/* MMX pmaddwd pair-sum vector = {1,1,1,1} (packed i16). */
const int64_t snd_PmaddwdSumPair_64156C = 0x0001000100010001LL;

/* levelFlags & 3 -> float-kernel selector (non-zero selects the float busses). */
const unsigned char snd_ForceFloatLut_641974[4] = {0u, 1u, 2u, 3u};

/* i16 saturate threshold (32767.0). */
const float snd_MixOutputI16Threshold_641978 = 32767.0f;

/* FPU release-accum decay (0.97). */
const float snd_MixReleaseAccumDecayFpu_64197C = 0.9700000286102295f;

/* Float pitch-coefficient table of the float-bus variant (not filled in the
 * port; the integer kernel reads snd_PitchCoefQ15_641574). */
float snd_PitchCoefFloat_7BF220[512];

/*
 * 256 entries, not the binary's 64. snd_PreMixTick pushes pitch/volume
 * for inactive voices too; those carry vidHandle = -1 so their channel
 * index is (uint8_t)-1 = 255. The binary's [64] array lets that write
 * spill into adjacent .data (never read back); we give channel 255 a
 * real, unused home so the access is in-bounds. Indices 0..63 are the
 * live channels and match the binary exactly.
 */
snd_MmxChannelState snd_MmxChannels_7BFA20[256];

int snd_MixChannelCount_7C1620;

int16_t *snd_MixLeftAccum_7C1624;

int16_t *snd_MixRightAccum_7C1628;

int16_t *snd_MixAuxPingPong_7C162C[2];

int16_t *snd_MixScratch_7C1634[64];

uint8_t snd_MixAuxPingIdx_7C1738;

uint8_t snd_MixScratchIdx_7C1739;

uint8_t snd_MixScratchCount_7C173A;

/* The contiguous ring pool the busses are carved from. */
void *snd_MixRingPool_7C1734;

uint8_t snd_MixUseFloat_7C173B;

uint8_t snd_MixForceFloat_7C173C;

int snd_MmxTimeStep_7C1740;

/* Release-tail accumulator (mixer-bus state; fed by
 * snd_MmxChannelReleaseTail, consumed by the bus seeder
 * snd_MixInitBussesMmx_59BCA4). See snd_mixer.h. */
int32_t snd_MixReleaseAccum_7C1750[4];

/** @brief Allocate the mixer bus pool and select the integer or float busses. */
char __fastcall snd_AllocMmxRingBuffers_59AB6C(int maxChannels, int frequency, int bufferSize,
                                               int perChannelScratch, char fpuKernelSel) {
    unsigned int scratchIdx;
    unsigned int channelIdx;
    int bytesPerSample;
    int ticksPerBuffer = (int)snd_TicksPerBuffer_7CCBCC;

    (void)bufferSize;

    if (perChannelScratch) {
        snd_MixScratchCount_7C173A = 64;
    } else {
        snd_MixScratchCount_7C173A = 1;
    }
    snd_MixForceFloat_7C173C = snd_ForceFloatLut_641974[fpuKernelSel & 3];
    /* Integer busses only (see above). */
    snd_MixUseFloat_7C173B = 0;
    bytesPerSample = snd_MixUseFloat_7C173B != 0 ? 4 : 2;
    snd_MixRingPool_7C1734 =
        malloc((snd_MixScratchCount_7C173A + 4) * ticksPerBuffer * bytesPerSample);
    if (!snd_MixRingPool_7C1734) {
        return 3;
    }
    snd_MixFrequency_6E1B74 = frequency;
    snd_MixLeftAccum_7C1624 = (int16_t *)snd_MixRingPool_7C1734;
    snd_MixRightAccum_7C1628 =
        (int16_t *)((char *)snd_MixRingPool_7C1734 + bytesPerSample * ticksPerBuffer);
    snd_MixAuxPingPong_7C162C[0] =
        (int16_t *)((char *)snd_MixRingPool_7C1734 + 2 * bytesPerSample * ticksPerBuffer);
    snd_MixAuxPingPong_7C162C[1] =
        (int16_t *)((char *)snd_MixRingPool_7C1734 + 3 * bytesPerSample * ticksPerBuffer);
    for (scratchIdx = 0; scratchIdx < snd_MixScratchCount_7C173A; ++scratchIdx) {
        snd_MixScratch_7C1634[scratchIdx] =
            (int16_t *)((char *)snd_MixRingPool_7C1734 +
                        bytesPerSample * ticksPerBuffer * (scratchIdx + 4));
        snd_ByteFill_59AB30(snd_MixScratch_7C1634[scratchIdx], 0,
                            (unsigned int)(bytesPerSample * ticksPerBuffer));
    }
    snd_MixScratchIdx_7C1739 = 0;
    snd_MixChannelCount_7C1620 = maxChannels;
    snd_MixAuxPingIdx_7C1738 = 0;
    snd_ByteFill_59AB30(snd_MixAuxPingPong_7C162C[0], 0,
                        (unsigned int)(bytesPerSample * ticksPerBuffer));
    snd_ByteFill_59AB30(snd_MixAuxPingPong_7C162C[1], 0,
                        (unsigned int)(bytesPerSample * ticksPerBuffer));
    for (channelIdx = 0; channelIdx < (unsigned int)snd_MixChannelCount_7C1620; ++channelIdx) {
        snd_MmxChannels_7BFA20[channelIdx].active = 0;
    }
    if (snd_MixUseFloat_7C173B) {
        snd_MixReleaseAccum_7C1750[0] = 0;
        snd_MixReleaseAccum_7C1750[1] = 0;
        snd_MixReleaseAccum_7C1750[2] = 0;
        snd_MixReleaseAccum_7C1750[3] = 0;
        /* STUB: float-bus coefficient table snd_PitchCoefFloat_7BF220. */
    } else {
        snd_MixReleaseAccum_7C1750[0] = 0;
        snd_MixReleaseAccum_7C1750[1] = 0;
        snd_MixReleaseAccum_7C1750[2] = 0;
        snd_MixReleaseAccum_7C1750[3] = 0;
    }
    return 0;
}

/** @brief Free the master mix-output ring pool (MMX path). */
void snd_FreeMmxRingBuffers_59AE06(void) {
    free(snd_MixRingPool_7C1734);
}

void __fastcall snd_MixOutputI16Stereo_59AE19(int16_t *outBuf, unsigned int sampleCount) {
    int16_t *srcRight = snd_MixRightAccum_7C1628;
    int16_t *srcLeft = snd_MixLeftAccum_7C1624;
    while (sampleCount) {
        *outBuf = *srcRight;
        ++srcRight;
        outBuf[1] = *srcLeft;
        ++srcLeft;
        outBuf += 2;
        --sampleCount;
    }
}

void snd_MixOutputI16StereoSat_59AE89(int16_t *outBuf, int sampleCount) {
    /* STUB */
    (void)outBuf;
    (void)sampleCount;
}

void __fastcall snd_MmxChannelRestartEnvelope_59AF20(snd_MmxChannelState *channel) {
    channel->adsrState = 0;
    channel->adsrTimeAccum = 0;
    channel->adsrCurrent = 0;
}

char __fastcall snd_MmxStepEnvelope_59AF46(uint8_t channel) {
    snd_MmxChannelState *v2 = &snd_MmxChannels_7BFA20[channel];
    char v3 = 1;

    switch (v2->adsrState) {
    case 0: /* attack */
        v2->adsrTimeAccum += (uint32_t)snd_MmxTimeStep_7C1740;
        if (!v2->adsrGate) {
            goto release_enter;
        }
        if ((uint16_t)(v2->adsrTimeAccum >> 16) >= v2->adsrAttackTime) {
            v2->adsrState = 1;
            v2->adsrTimeAccum -= (uint32_t)v2->adsrAttackTime << 16;
            goto decay;
        }
        v2->adsrCurrent = (int32_t)(v2->adsrTimeAccum / v2->adsrAttackTime);
        break;
    case 1: /* decay */
        v2->adsrTimeAccum += (uint32_t)snd_MmxTimeStep_7C1740;
        if (!v2->adsrGate) {
            goto release_enter;
        }
    decay:
        if ((uint16_t)(v2->adsrTimeAccum >> 16) >= v2->adsrDecayTime) {
            v2->adsrState = 2;
            v2->adsrCurrent = v2->adsrTarget;
            goto sustain;
        }
        v2->adsrCurrent =
            snd_LerpQ16_59B12E((int)(v2->adsrTimeAccum / v2->adsrDecayTime), 0x10000,
                               v2->adsrTarget);
        break;
    case 2: /* sustain */
    sustain:
        if (!v2->adsrGate) {
        release_enter:
            v2->adsrState = 3;
            v2->adsrTimeAccum = 0;
            v2->adsrStart = v2->adsrCurrent;
            goto release;
        }
        break;
    case 3: /* release */
        v2->adsrTimeAccum += (uint32_t)snd_MmxTimeStep_7C1740;
    release:
        if ((uint16_t)(v2->adsrTimeAccum >> 16) >= v2->adsrReleaseTime) {
            v2->adsrCurrent = 0;
            v3 = 0;
        } else {
            v2->adsrCurrent =
                snd_LerpQ16_59B12E((int)(v2->adsrTimeAccum / v2->adsrReleaseTime),
                                   v2->adsrStart, 0);
        }
        break;
    default:
        return v3;
    }
    return v3;
}

int snd_LerpQ16_59B12E(int t, int a, int b) {
    return a + (int)(((int64_t)t * (int64_t)(b - a)) >> 16);
}

void __fastcall snd_MmxChannelEnterRelease_59B156(uint8_t channel) {
    snd_MmxChannelState *v1 = &snd_MmxChannels_7BFA20[channel];
    v1->adsrTimeAccum = 0;
    v1->adsrState = 3;
    v1->adsrStart = v1->adsrCurrent;
}

/* Saturating signed 16-bit add (PADDSW semantics). */
static inline int16_t snd_satadd16(int16_t a, int16_t b) {
    int32_t s = (int32_t)a + (int32_t)b;
    if (s > 32767) {
        return (int16_t)32767;
    }
    if (s < -32768) {
        return (int16_t)-32768;
    }
    return (int16_t)s;
}

/* Saturate a 32-bit accumulator to signed 16-bit (PACKSSDW semantics). */
static inline int16_t snd_sat16(int32_t v) {
    if (v > 32767) {
        return (int16_t)32767;
    }
    if (v < -32768) {
        return (int16_t)-32768;
    }
    return (int16_t)v;
}

/*
 * 4-tap Q15 polyphase resampler (the four pmaddwd lanes of one block of
 * snd_MmxMixVoice_59B9C9). For each output sample: read four consecutive
 * i16 source samples at the integer phase index, multiply by the four Q15
 * taps selected by the top 6 bits of the fraction (frac >> 26, one of 64
 * phases), fold as
 *   lo  = (s0*c0 + s1*c1) >> 15            (pmaddwd, psrad 15)
 *   hi  = (s2*c2 + s3*c3) >> 15
 *   out = sat16( sat16(lo) + sat16(hi) )   (packssdw, pmaddwd {1,1,1,1}, packssdw)
 * then advance the 64-bit (index:frac) phase by (stepHi:stepLo) (add/adc)
 * and wrap the index to loopStartWrap + index - loopEnd when the 32-bit
 * difference index - loopEnd is not negative (sub, jns).
 */
static void snd_MmxResample4Tap(const int16_t *data, int32_t *pIndex, uint32_t *pFrac,
                                uint32_t stepHi, uint32_t stepLo, int32_t loopEnd,
                                int32_t loopStartWrap, int16_t *out, int count) {
    int32_t index = *pIndex;
    uint32_t frac = *pFrac;
    int n;

    for (n = 0; n < count; ++n) {
        const int16_t *coef = &snd_PitchCoefQ15_641574[4 * (frac >> 26)];
        const int16_t *s = &data[index];
        int32_t lo = (int32_t)((uint32_t)((int32_t)s[0] * coef[0]) +
                               (uint32_t)((int32_t)s[1] * coef[1])) >> 15;
        int32_t hi = (int32_t)((uint32_t)((int32_t)s[2] * coef[2]) +
                               (uint32_t)((int32_t)s[3] * coef[3])) >> 15;
        int32_t diff;
        uint64_t acc;

        out[n] = snd_sat16((int32_t)snd_sat16(lo) + (int32_t)snd_sat16(hi));

        acc = ((((uint64_t)(uint32_t)index) << 32) | frac) + (((uint64_t)stepHi << 32) | stepLo);
        index = (int32_t)(uint32_t)(acc >> 32);
        frac = (uint32_t)acc;
        diff = (int32_t)((uint32_t)index - (uint32_t)loopEnd);
        if (diff >= 0) {
            index = (int32_t)((uint32_t)diff + (uint32_t)loopStartWrap);
        }
    }

    *pIndex = index;
    *pFrac = frac;
}

/*
 * Gain lane read for each sample of a 4-sample block. The MMX kernel loads
 * the four running Q16 bus gains with movq [esi] (lanes 0,1) and
 * movq [esi+4] (lanes 1,2), so samples 0..3 of every block use lanes
 * 0,1,1,2; lane 3 is never read.
 */
static const uint32_t snd_MmxGainLane[4] = {0u, 1u, 1u, 2u};

/**
 * @brief Mix one active MMX voice for a tick into the four i16 busses.
 *
 * Scalar transcription of the per-channel MMX branch of
 * snd_MmxMixWriteOutput_59B193 (envelope step, Q16 bus targets
 * adsrCurrent * targetVol, per-sample gain ramp from rampVol, loop window,
 * phase setup, state write-back) fused with the inner kernel
 * snd_MmxMixVoice_59B9C9 (4-tap resample, Q15 gain multiply, saturating
 * add, last-block capture). Bit-exact with the MMX code, including its
 * gain-lane pattern 0,1,1,2 per 4-sample block.
 *
 * Bus wiring: busL (LeftAccum) gets the targetVolR gain, busR (RightAccum)
 * the targetVolL gain, busAuxA the AuxA gain, busAuxB the AuxB gain.
 *
 * @param channel     Slot index into snd_MmxChannels_7BFA20.
 * @param busL        Left i16 accumulator (snd_MixLeftAccum_7C1624).
 * @param busR        Right i16 accumulator (snd_MixRightAccum_7C1628).
 * @param busAuxA     Current aux ping-pong bus.
 * @param busAuxB     Current scratch bus.
 * @param sampleCount Samples in the tick (a multiple of 4).
 *
 * Original: snd_MmxMixWriteOutput (snd.c @ 0x59B193) per-channel body +
 *           snd_MmxMixVoice (snd.c @ 0x59B9C9).
 */
void snd_MmxMixChannel(uint8_t channel, int16_t *busL, int16_t *busR, int16_t *busAuxA,
                       int16_t *busAuxB, int sampleCount) {
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[channel];
    int16_t *bus[4];
    int32_t target[4];
    uint32_t laneBase[4];
    uint32_t laneStep[4];
    uint32_t blockStep[4];
    int16_t lastOut[4][4];
    int32_t loopEnd;
    int32_t loopWrap;
    uint32_t stepHi;
    uint32_t stepLo;
    const int16_t *data;
    int32_t index;
    uint32_t frac;
    unsigned int blocks;
    int pos;
    int b;
    int j;
    char stillActive;

    bus[0] = busL;
    bus[1] = busR;
    bus[2] = busAuxA;
    bus[3] = busAuxB;

    /* Envelope step + Q16 bus targets (imul, 32-bit wrap). */
    stillActive = snd_MmxStepEnvelope_59AF46(channel);
    target[0] = (int32_t)((uint32_t)(int32_t)ch->targetVolR * (uint32_t)ch->adsrCurrent);
    target[1] = (int32_t)((uint32_t)(int32_t)ch->targetVolL * (uint32_t)ch->adsrCurrent);
    target[2] = (int32_t)((uint32_t)(int32_t)ch->targetVolAuxA * (uint32_t)ch->adsrCurrent);
    target[3] = (int32_t)((uint32_t)(int32_t)ch->targetVolAuxB * (uint32_t)ch->adsrCurrent);
    if (ch->rampReset) {
        for (b = 0; b < 4; ++b) {
            ch->rampVol[b] = target[b];
        }
    }

    /* Per-sample gain increment (sub, cdq, idiv) and the lane-0 start gain. */
    for (b = 0; b < 4; ++b) {
        int32_t delta = (int32_t)((uint32_t)target[b] - (uint32_t)ch->rampVol[b]);
        laneStep[b] = (uint32_t)(delta / sampleCount);
        laneBase[b] = (uint32_t)ch->rampVol[b];
        blockStep[b] = laneStep[b] << 2;
    }
    for (b = 0; b < 4; ++b) {
        ch->rampVol[b] = target[b];
    }

    /* Loop window: loop while the key is held or the loop ends past endSample. */
    if (ch->loopLength &&
        (ch->adsrGate ||
         ch->endSample <= (uint32_t)(ch->loopStartSample + ch->loopLength))) {
        loopEnd = ch->loopStartSample + ch->loopLength;
        loopWrap = ch->loopStartSample;
    } else {
        loopEnd = (int32_t)(ch->endSample + 8);
        loopWrap = (int32_t)ch->endSample;
        if ((uint32_t)(ch->startSample + sampleCount) >= ch->endSample) {
            stillActive = 0;
        }
    }

    data = (const int16_t *)(intptr_t)ch->dataBase;
    stepHi = (uint32_t)ch->pitchRatio >> 16;
    stepLo = (uint32_t)ch->pitchRatio << 16;
    index = ch->startSample;
    frac = ch->playCursor;

    /* Kernel: sampleCount / 4 blocks (dec ebp; jnz). */
    blocks = (unsigned int)sampleCount >> 2;
    pos = 0;
    do {
        int16_t smp[4];

        snd_MmxResample4Tap(data, &index, &frac, stepHi, stepLo, loopEnd, loopWrap, smp, 4);
        for (b = 0; b < 4; ++b) {
            for (j = 0; j < 4; ++j) {
                uint32_t gainQ16 = laneBase[b] + snd_MmxGainLane[j] * laneStep[b];
                int16_t gain = snd_sat16((int32_t)gainQ16 >> 16);
                int16_t contrib = snd_sat16(((int32_t)smp[j] * (int32_t)gain) >> 15);
                lastOut[b][j] = contrib;
                bus[b][pos + j] = snd_satadd16(bus[b][pos + j], contrib);
            }
            laneBase[b] += blockStep[b];
        }
        pos += 4;
    } while (--blocks);

    memcpy(ch->lastOut, lastOut, sizeof(ch->lastOut));
    ch->startSample = index;
    ch->playCursor = frac;
    ch->rampReset = 0;
    ch->active = (uint8_t)stillActive;
}

void __fastcall snd_MmxMixWriteOutput_59B193(int sampleCount, int16_t *outBuf) {
    unsigned int channel;

    snd_MmxTimeStep_7C1740 =
        (int)(1000u * (((unsigned int)sampleCount << 16) / snd_MixFrequency_6E1B74));
    if (!snd_MixUseFloat_7C173B) {
        snd_MixInitBussesMmx_59BCA4((unsigned int)sampleCount);
    } else {
        snd_MixInitBussesFpu_59BEAC((unsigned int)sampleCount);
    }
    for (channel = 0; channel < (unsigned int)snd_MixChannelCount_7C1620; ++channel) {
        if (snd_MmxChannels_7BFA20[channel].active) {
            if (!snd_MixUseFloat_7C173B) {
                snd_MmxMixChannel((uint8_t)channel, snd_MixLeftAccum_7C1624,
                                  snd_MixRightAccum_7C1628,
                                  snd_MixAuxPingPong_7C162C[snd_MixAuxPingIdx_7C1738],
                                  snd_MixScratch_7C1634[snd_MixScratchIdx_7C1739], sampleCount);
            } else {
                /* Float-bus variant (never selected, see
                 * snd_AllocMmxRingBuffers_59AB6C): the original builds the
                 * per-voice work area with float ramps and dispatches on
                 * snd_MixForceFloat_7C173C to the float resamplers. */
                switch (snd_MixForceFloat_7C173C) {
                case 0:
                    snd_FpuResamp4TapMixWet_59C530(0);
                    break;
                case 1:
                    snd_FpuResamp4TapMixDry_59CDD5(0);
                    break;
                case 2:
                    snd_FpuResampPointMixWet_59C8FD(0);
                    break;
                case 3:
                    snd_FpuResampPointMixDry_59CBE6(0);
                    break;
                default:
                    break;
                }
            }
        }
    }
    if (!snd_MixUseFloat_7C173B) {
        snd_MixDecayReleaseAccumQ16_59BF99();
        snd_MixOutputI16Stereo_59AE19(outBuf, (unsigned int)sampleCount);
    } else {
        snd_MixDecayReleaseAccumFpu_59BFEC();
        snd_MixOutputI16StereoSat_59AE89(outBuf, sampleCount);
    }
    snd_MixAuxPingIdx_7C1738 ^= 1u;
    snd_MixScratchIdx_7C1739 =
        (uint8_t)((snd_MixScratchIdx_7C1739 + 1) % snd_MixScratchCount_7C173A);
}

void snd_MixInitBussesMmx_59BCA4(unsigned int sampleCount) {
    int16_t r0 = snd_render_sat16(snd_MixReleaseAccum_7C1750[0]);
    int16_t r1 = snd_render_sat16(snd_MixReleaseAccum_7C1750[1]);
    int16_t r2 = snd_render_sat16(snd_MixReleaseAccum_7C1750[2]);
    int16_t r3 = snd_render_sat16(snd_MixReleaseAccum_7C1750[3]);
    const int16_t *prevAux = snd_MixAuxPingPong_7C162C[snd_MixAuxPingIdx_7C1738 ^ 1];
    int16_t *l = snd_MixLeftAccum_7C1624;
    int16_t *r = snd_MixRightAccum_7C1628;
    int16_t *auxCur = snd_MixAuxPingPong_7C162C[snd_MixAuxPingIdx_7C1738];
    int16_t *scratch = snd_MixScratch_7C1634[snd_MixScratchIdx_7C1739];
    unsigned int i;

    for (i = 0; i < sampleCount; ++i) {
        int16_t pa = prevAux[i];
        l[i] = snd_render_satsub16(r0, pa);
        r[i] = snd_render_satadd16(r1, pa);
        auxCur[i] = r2;
        scratch[i] = r3;
    }
}

void snd_MixInitBussesFpu_59BEAC(unsigned int sampleCount) {
    /* STUB */
    (void)sampleCount;
}

void snd_MixDecayReleaseAccumQ16_59BF99(void) {
    snd_MixReleaseAccum_7C1750[0] = (int32_t)((63568LL * snd_MixReleaseAccum_7C1750[0]) >> 16);
    snd_MixReleaseAccum_7C1750[1] = (int32_t)((63568LL * snd_MixReleaseAccum_7C1750[1]) >> 16);
    snd_MixReleaseAccum_7C1750[2] = (int32_t)((63568LL * snd_MixReleaseAccum_7C1750[2]) >> 16);
    snd_MixReleaseAccum_7C1750[3] = (int32_t)((63568LL * snd_MixReleaseAccum_7C1750[3]) >> 16);
}

void snd_MixDecayReleaseAccumFpu_59BFEC(void) {
    /* STUB */
}

uint8_t __fastcall snd_MmxChannelIsActive_59C03D(uint8_t channel) {
    return snd_MmxChannels_7BFA20[channel].active;
}

void __fastcall snd_MmxChannelLoadSample_59C059(uint8_t channel, const snd_SampleDesc *sample,
                                                uint8_t resetEnv) {
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[channel];
    if (resetEnv) {
        ch->adsrAttackTime = 0;
        ch->adsrDecayTime = 0;
        ch->adsrTarget = 0x10000;
        ch->adsrReleaseTime = 40;
    }
    ch->dataBase = sample->dataBase;
    ch->startSample = sample->startSample;
    ch->playCursor = 0;
    ch->loopStartSample = sample->loopStartSample;
    ch->endSample = sample->endSample;
    ch->loopLength = sample->loopLength;
}

void __fastcall snd_MmxChannelSetPitch_59C156(uint8_t channel, uint16_t pitchRatio) {
    if (pitchRatio <= 0x4000u) {
        snd_MmxChannels_7BFA20[channel].pitchRatio = 16 * pitchRatio;
    } else {
        snd_MmxChannels_7BFA20[channel].pitchRatio = 0x40000;
    }
}

void __fastcall snd_MmxChannelKickVoice_59C1AA(uint8_t channel) {
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[channel];
    ch->adsrGate = 1;
    snd_MmxChannelRestartEnvelope_59AF20(ch);
    ch->rampReset = 1;
    ch->active = 1;
    snd_ByteFill_59AB30(ch->lastOut, 0, sizeof(ch->lastOut));
}

void __fastcall snd_MmxChannelReleaseTail_59C21F(uint8_t channel) {
    /* Fold the last sample each bus received into the release-tail
     * accumulator (decayed ~0.97/tick by snd_MixDecayReleaseAccumQ16), so a
     * finished voice fades out instead of clicking off. */
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[channel];
    snd_SaturatingAddToI32_59C333(&snd_MixReleaseAccum_7C1750[0], ch->lastOut[0][3]);
    snd_SaturatingAddToI32_59C333(&snd_MixReleaseAccum_7C1750[1], ch->lastOut[1][3]);
    snd_SaturatingAddToI32_59C333(&snd_MixReleaseAccum_7C1750[2], ch->lastOut[2][3]);
    snd_SaturatingAddToI32_59C333(&snd_MixReleaseAccum_7C1750[3], ch->lastOut[3][3]);
    ch->active = 0;
}

void __fastcall snd_SaturatingAddToI32_59C333(int32_t *accum, int16_t addend) {
    if (addend >= 0) {
        if (*accum <= 0) {
            *accum = (int32_t)((uint32_t)*accum + (uint32_t)(int32_t)addend);
        } else {
            *accum = (int32_t)((uint32_t)*accum + (uint32_t)(int32_t)addend);
            if (*accum < 0) {
                *accum = 0x7FFFFFFF;
            }
        }
    } else if (*accum >= 0) {
        *accum = (int32_t)((uint32_t)*accum + (uint32_t)(int32_t)addend);
    } else {
        *accum = (int32_t)((uint32_t)*accum + (uint32_t)(int32_t)addend);
        if (*accum > 0) {
            *accum = (int32_t)0x80000000;
        }
    }
}

void __fastcall snd_MmxChannelKill_59C3C4(uint8_t channel) {
    snd_MmxChannels_7BFA20[channel].active = 0;
}

void __fastcall snd_MmxChannelSetTargetVolumes_59C3E1(uint8_t channel, int16_t targetR,
                                                      int16_t targetL, int16_t targetAuxA,
                                                      int16_t targetAuxB) {
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[channel];
    ch->targetVolR = targetR;
    ch->targetVolL = targetL;
    ch->targetVolAuxA = targetAuxA;
    ch->targetVolAuxB = targetAuxB;
}

void __fastcall snd_MmxChannelSetEnvelope_59C44E(uint8_t channel, const snd_EnvelopePacket *envelope) {
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[channel];
    ch->adsrAttackTime = envelope->attackTime;
    ch->adsrDecayTime = envelope->decayTime;
    ch->adsrTarget = 16 * envelope->target;
    ch->adsrReleaseTime = envelope->releaseTime;
}

void __fastcall snd_MmxChannelSetReleaseTime_59C4C6(uint8_t channel, uint16_t releaseTime) {
    snd_MmxChannels_7BFA20[channel].adsrReleaseTime = releaseTime;
}

void __fastcall snd_MmxChannelStopVoice_59C4ED(uint8_t channel) {
    snd_MmxChannels_7BFA20[channel].adsrGate = 0;
}

int __fastcall snd_MmxChannelGetPlayPos_59C50A(uint8_t channel) {
    return snd_MmxChannels_7BFA20[channel].startSample;
}
