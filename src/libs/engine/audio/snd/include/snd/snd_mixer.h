#pragma once

/**
 * @file snd_mixer.h
 * @brief MMX mixer: per-voice channel state, envelope, channel setup, the
 *        channel dispatch layer and the gain tables.
 *
 * snd_AllocMixer_59AA30 always selects the MMX mixer path
 * (snd_MixPath_6E1B98 = 1). Its integer Q15 kernel (snd_MmxMixVoice_59B9C9,
 * pmaddwd over snd_PitchCoefQ15_641574) is implemented as bit-exact scalar
 * C in snd_MmxMixChannel.
 *
 * Original source file: snd.c (binary).
 */

#include <stddef.h>
#include <stdint.h>

#include "snd/snd_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  MMX per-voice mixer channel state (112 B)                          */
/* ------------------------------------------------------------------ */

/**
 * Per-voice MMX mixer slot (0x70 B), element of snd_MmxChannels_7BFA20.
 * The FPU path uses the separate 84-B snd_MixerContext.
 */
typedef struct snd_MmxChannelState {
    uint8_t active;           /* +0x00 */
    uint8_t adsrState;        /* +0x01 0 attack, 1 decay, 2 sustain, 3 release */
    uint8_t adsrGate;         /* +0x02 1 = key held; cleared to begin release */
    uint8_t rampReset;        /* +0x03 1 = seed rampVol from the target (no glide) */
    int32_t dataBase;         /* +0x04 pointer to the i16 PCM pool (stored as int) */
    int32_t startSample;      /* +0x08 integer phase index */
    uint32_t playCursor;      /* +0x0C 32-bit phase fraction */
    int32_t loopStartSample;  /* +0x10 */
    uint32_t endSample;       /* +0x14 */
    int32_t loopLength;       /* +0x18 */
    int32_t pitchRatio;       /* +0x1C Q4.12 * 16; 64-bit phase step = pitchRatio << 16 */
    int16_t targetVolR;       /* +0x20 Q15 gain -> LeftAccum */
    int16_t targetVolL;       /* +0x22 Q15 gain -> RightAccum */
    int16_t targetVolAuxA;    /* +0x24 Q15 gain -> AuxPingPong */
    int16_t targetVolAuxB;    /* +0x26 Q15 gain -> Scratch */
    int32_t rampVol[4];       /* +0x28 Q16 bus gains reached at the end of the last tick */
    uint16_t adsrAttackTime;  /* +0x38 ms */
    uint16_t adsrDecayTime;   /* +0x3A ms */
    int32_t adsrTarget;       /* +0x3C Q16 sustain level (= 16 * packet target) */
    uint16_t adsrReleaseTime; /* +0x40 ms */
    uint16_t pad66;           /* +0x42 */
    int32_t adsrCurrent;      /* +0x44 Q16 envelope value */
    int32_t adsrStart;        /* +0x48 Q16 stage entry value */
    uint32_t adsrTimeAccum;   /* +0x4C Q16 ms accumulator */
    int16_t lastOut[4][4];    /* +0x50 last 4-sample block written to each bus */
} snd_MmxChannelState;

_Static_assert(sizeof(snd_MmxChannelState) == 0x70, "snd_MmxChannelState size");
_Static_assert(offsetof(snd_MmxChannelState, adsrGate) == 0x02, "adsrGate");
_Static_assert(offsetof(snd_MmxChannelState, rampReset) == 0x03, "rampReset");
_Static_assert(offsetof(snd_MmxChannelState, dataBase) == 0x04, "dataBase");
_Static_assert(offsetof(snd_MmxChannelState, startSample) == 0x08, "startSample");
_Static_assert(offsetof(snd_MmxChannelState, playCursor) == 0x0C, "playCursor");
_Static_assert(offsetof(snd_MmxChannelState, loopStartSample) == 0x10, "loopStartSample");
_Static_assert(offsetof(snd_MmxChannelState, endSample) == 0x14, "endSample");
_Static_assert(offsetof(snd_MmxChannelState, loopLength) == 0x18, "loopLength");
_Static_assert(offsetof(snd_MmxChannelState, pitchRatio) == 0x1C, "pitchRatio");
_Static_assert(offsetof(snd_MmxChannelState, targetVolR) == 0x20, "targetVolR");
_Static_assert(offsetof(snd_MmxChannelState, targetVolAuxB) == 0x26, "targetVolAuxB");
_Static_assert(offsetof(snd_MmxChannelState, rampVol) == 0x28, "rampVol");
_Static_assert(offsetof(snd_MmxChannelState, adsrAttackTime) == 0x38, "adsrAttackTime");
_Static_assert(offsetof(snd_MmxChannelState, adsrTarget) == 0x3C, "adsrTarget");
_Static_assert(offsetof(snd_MmxChannelState, adsrReleaseTime) == 0x40, "adsrReleaseTime");
_Static_assert(offsetof(snd_MmxChannelState, adsrCurrent) == 0x44, "adsrCurrent");
_Static_assert(offsetof(snd_MmxChannelState, adsrStart) == 0x48, "adsrStart");
_Static_assert(offsetof(snd_MmxChannelState, adsrTimeAccum) == 0x4C, "adsrTimeAccum");
_Static_assert(offsetof(snd_MmxChannelState, lastOut) == 0x50, "lastOut");

/**
 * 4-tap Q15 polyphase kernel, byte-exact from the binary's .rdata.
 * 64 phases x 4 taps = 256 used entries; the upper 256 are zero.
 * Original: snd_PitchCoefQ15_641574 (.rdata @ 0x641574).
 */
extern const int16_t snd_PitchCoefQ15_641574[512];

/* ------------------------------------------------------------------ */
/*  Note -> pitch ratio                                               */
/* ------------------------------------------------------------------ */

/** Q20 transpose LUTs (lut[i] = 2^(+/-i/12) * 2^20), byte-exact. */
extern const unsigned int snd_PitchTransposeUpLut_63F510[128];
extern const unsigned int snd_PitchTransposeDownLut_63F710[128];

/**
 * @brief Convert a sample rate in Hz into a Q12 pitch ratio against the mix rate: ((rate << 13) /
 *        mixRate + 1) >> 1, clamped to 0x4000.
 * @param sampleRate Source sample rate in Hz.
 * @return Q4.12 pitch ratio.
 */
unsigned int snd_RateToQ12PitchRatio_599249(unsigned int sampleRate);

/**
 * @brief MIDI note + sample base -> Q4.12 playback pitch ratio.
 * @param note Target MIDI note (0..127).
 * @param lookupCtx Packed (baseNote << 24) | baseRate; 0 = default.
 * @return Q4.12 pitch ratio for snd_MmxChannelSetPitch_59C156.
 */
unsigned int snd_NoteToPitchRatio_598B60(uint8_t note, unsigned int lookupCtx);

/* ------------------------------------------------------------------ */
/*  MMX mixer globals                                                  */
/* ------------------------------------------------------------------ */

extern snd_MmxChannelState snd_MmxChannels_7BFA20[256];
extern unsigned int snd_MixFrequency_6E1B74; /* mix rate in Hz */
extern int snd_MixChannelCount_7C1620; /* active voice count */
extern int snd_MmxTimeStep_7C1740; /* Q16 ms per tick */

/**
 * Mix busses of one tick, 16 bits per sample, set by
 * snd_AllocMmxRingBuffers_59AB6C (NULL before). The left and right bus go to the
 * output. Of the two aux busses the voices write one while the other, from the
 * tick before, is mixed into left and right.
 */
extern int16_t *snd_MixLeftAccum_7C1624;
extern int16_t *snd_MixRightAccum_7C1628;
extern int16_t *snd_MixAuxPingPong_7C162C[2];
extern int16_t *snd_MixScratch_7C1634[64];
extern uint8_t snd_MixAuxPingIdx_7C1738;   /* aux bus the voices write */
extern uint8_t snd_MixScratchIdx_7C1739;   /* scratch bus the voices write */
extern uint8_t snd_MixScratchCount_7C173A; /* scratch busses in use: 1 or 64 */

/**
 * Geometric release-tail accumulator (i32; folded into the L/R + aux
 * busses each tick by snd_MixInitBussesMmx, decayed by
 * snd_MixDecayReleaseAccumQ16). Fed by snd_MmxChannelReleaseTail when a
 * voice is stolen/finished. Typed float[4] in the binary but the MMX path
 * reinterprets it as i32 (LODWORD/SLODWORD).
 */
extern int32_t snd_MixReleaseAccum_7C1750[4];

/**
 * @brief Add an i16 to an i32 accumulator, saturating at INT32_MAX / INT32_MIN.
 *
 * Original: snd.c
 */
void __fastcall snd_SaturatingAddToI32_59C333(int32_t *accum, int16_t addend);

/* ------------------------------------------------------------------ */
/*  Mix of one tick                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Seed the four busses of a tick with the release tail.
 * @param sampleCount Frames in the tick.
 * @details The aux bus of the previous tick is subtracted from the left and added to the right bus.
 */
void snd_MixInitBussesMmx_59BCA4(unsigned int sampleCount);
/**
 * @brief Decay the release-tail accumulators by about 0.97 (Q16).
 */
void snd_MixDecayReleaseAccumQ16_59BF99(void);
/**
 * @brief Interleave the left and right bus into the output: out[0] = snd_MixRightAccum_7C1628[i],
 *        out[1] = snd_MixLeftAccum_7C1624[i].
 * @param outBuf Destination, 2 * sampleCount i16.
 * @param sampleCount Frames to write.
 */
void __fastcall snd_MixOutputI16Stereo_59AE19(int16_t *outBuf, unsigned int sampleCount);
/**
 * @brief Mix all active channels for one tick into 16-bit stereo.
 * @param sampleCount Frames in the tick (a multiple of 4).
 * @param outBuf Destination, 2 * sampleCount i16.
 * @details Sets the envelope time step, seeds the busses, mixes every active channel below
 *          snd_MixChannelCount_7C1620 (snd_MmxMixChannel), decays the release tail, writes the output and
 *          moves on to the next aux and scratch bus.
 */
void __fastcall snd_MmxMixWriteOutput_59B193(int sampleCount, int16_t *outBuf);

/* ------------------------------------------------------------------ */
/*  ADSR envelope                                                      */
/* ------------------------------------------------------------------ */

int snd_LerpQ16_59B12E(int t, int a, int b);
void __fastcall snd_MmxChannelRestartEnvelope_59AF20(snd_MmxChannelState *channel);
char __fastcall snd_MmxStepEnvelope_59AF46(uint8_t channel);
void __fastcall snd_MmxChannelEnterRelease_59B156(uint8_t channel);

/* ------------------------------------------------------------------ */
/*  Channel setup                                                      */
/* ------------------------------------------------------------------ */

void __fastcall snd_MmxChannelLoadSample_59C059(uint8_t channel, const snd_SampleDesc *sample,
                                                uint8_t resetEnv);
void __fastcall snd_MmxChannelSetPitch_59C156(uint8_t channel, uint16_t pitchRatio);
void __fastcall snd_MmxChannelSetTargetVolumes_59C3E1(uint8_t channel, int16_t targetR,
                                                      int16_t targetL, int16_t targetAuxA,
                                                      int16_t targetAuxB);
void __fastcall snd_MmxChannelSetEnvelope_59C44E(uint8_t channel,
                                                 const snd_EnvelopePacket *envelope);
void __fastcall snd_MmxChannelKickVoice_59C1AA(uint8_t channel);
void __fastcall snd_MmxChannelStopVoice_59C4ED(uint8_t channel);
void __fastcall snd_MmxChannelSetReleaseTime_59C4C6(uint8_t channel, uint16_t releaseTime);
void __fastcall snd_MmxChannelReleaseTail_59C21F(uint8_t channel);
uint8_t __fastcall snd_MmxChannelIsActive_59C03D(uint8_t channel);
int __fastcall snd_MmxChannelGetPlayPos_59C50A(uint8_t channel);

/* ------------------------------------------------------------------ */
/*  Channel dispatch layer + chan-iface (collapsed to the MMX path)   */
/* ------------------------------------------------------------------ */

extern uint8_t snd_MixPath_6E1B98; /* 0 = FPU, 1 = MMX (set by snd_AllocMixer_59AA30) */

/**
 * @brief Whether a mixer channel is playing.
 * @param channelIdx Mixer channel.
 * @return Non-zero while active.
 */
char __fastcall snd_ChannelIsActive_59A279(uint8_t channelIdx);
/**
 * @brief Set a channel's ADSR envelope.
 * @param channel Mixer channel.
 * @param envelope Attack / decay / sustain / release packet.
 */
void __fastcall snd_ChannelSetEnvelope_59A2C9(uint8_t channel, const snd_EnvelopePacket *envelope);
/**
 * @brief Set a channel's release time.
 * @param channel Mixer channel.
 * @param releaseTime Release time in ms.
 */
void __fastcall snd_ChannelSetReleaseTime_59A372(uint8_t channel, uint16_t releaseTime);
/**
 * @brief Bind a sample to a channel, optionally resetting the envelope.
 * @param channel Mixer channel.
 * @param sample Sample descriptor.
 * @param resetEnv Non-zero resets the envelope to the default (0, 0, 1.0, 40).
 */
void __fastcall snd_ChannelLoadSample_59A3BC(uint8_t channel, const snd_SampleDesc *sample,
                                             uint8_t resetEnv);
/**
 * @brief Set a channel's Q4.12 pitch ratio.
 * @param channel Mixer channel.
 * @param pitchRatio Q4.12 pitch ratio.
 */
void __fastcall snd_ChannelSetPitch_59A4D4(uint8_t channel, uint16_t pitchRatio);
/**
 * @brief Start a channel.
 * @param channel Mixer channel.
 * @param rampOn FPU path: requests the interpolating voice path.
 */
void __fastcall snd_ChannelKickVoice_59A545(uint8_t channel, uint8_t rampOn);
/**
 * @brief Stop a channel and fold its last output into the release tail.
 * @param channel Mixer channel.
 */
void __fastcall snd_ChannelReleaseTail_59A594(uint8_t channel);
/**
 * @brief Key off a channel (close the envelope gate).
 * @param channel Mixer channel.
 */
void __fastcall snd_ChannelStopVoice_59A5DC(uint8_t channel);
/**
 * @brief Move a channel's envelope into the release stage.
 * @param channel Mixer channel.
 */
void __fastcall snd_ChannelEnterRelease_59A624(uint8_t channel);

/**
 * Contiguous MMX gain-table block at 0x64135C: [0..127] volume curve,
 * [128..130] pan curve, [131] = 32767.0f (float gain -> i16 scale),
 * [132] = bit pattern 0x00010001 (low dword of snd_PmaddwdSumPair_64156C).
 * snd_ComputeMmxMixGains_59A748 indexes the volume and pan curves without a
 * bound check, so out-of-range pan / aux values read the neighbouring
 * entries of this block.
 */
extern const float snd_MixGainTablesMmx_64135C[133];
#define snd_VolCurveMmx_64135C (snd_MixGainTablesMmx_64135C)
#define snd_PanCurveMmx_64155C (snd_MixGainTablesMmx_64135C + 128)
#define snd_GainToI16Scale_641568 (snd_MixGainTablesMmx_64135C[131])

/**
 * @brief Volume / pan / aux -> the four MMX float bus gains.
 * @param outL Left gain.
 * @param outR Right gain.
 * @param outAuxA Aux A gain.
 * @param outAuxB Aux B gain (aux2 curve only, no vol).
 * @param vol Q16 volume.
 * @param pan Q22 pan.
 * @param aux1 Q22 aux A / dry balance.
 * @param aux2 Q16 aux B send.
 * @details vol and aux2 are clamped (signed) to 0x7F0000 and looked up in the volume curve; aux1 and
 *          pan index the 3-point pan curve unclamped (values above 0x7F0000 read the following entries
 *          of snd_MixGainTablesMmx_64135C). pan == 0x800000 is surround: L = dry * 0.7079, R = dry *
 *          -0.7079.
 *
 * Original: snd.c
 */
void __fastcall snd_ComputeMmxMixGains_59A748(float *outL, float *outR, float *outAuxA,
                                              float *outAuxB, int vol, int pan, int aux1,
                                              int aux2);
/**
 * @brief Set a channel's volume, pan and aux sends.
 * @param channel Mixer channel.
 * @param vol Q16 volume.
 * @param pan Q22 pan (0x800000 = surround).
 * @param aux1 Q16 aux A send.
 * @param aux2 Q16 aux B send.
 * @details MMX path: snd_ComputeMmxMixGains_59A748 gives four float gains, each is scaled by 32767.0f
 *          and stored with fistp m16 (rounded, 0x8000 when out of range) in the order AuxB, R, AuxA, L,
 *          then snd_MmxChannelSetTargetVolumes_59C3E1(channel, R, L, AuxA, AuxB).
 */
void __fastcall snd_ChannelSetVolume_59A66C(uint8_t channel, int vol, int pan, int aux1,
                                            int aux2);
/**
 * @brief Chan-iface shim: snd_ChannelSetVolume_59A66C(channelIdx, vol, pan, aux1, aux2).
 * @param channelIdx Mixer channel.
 * @param vol Volume (16.16).
 * @param pan Pan (16.16).
 * @param aux1 Aux A send.
 * @param aux2 Aux B send.
 */
void __fastcall snd_ChanIface_SetVolume_59866F(uint8_t channelIdx, unsigned int vol,
                                               unsigned int pan, int aux1, int aux2);

/**
 * @brief Chan-iface shim: snd_ChannelIsActive_59A279(channelIdx).
 * @param channelIdx Mixer channel.
 * @return Non-zero while the mixer channel is playing.
 */
char __fastcall snd_ChanIface_IsActive_598587(uint8_t channelIdx);
/**
 * @brief Chan-iface shim: snd_ChannelLoadSample_59A3BC (SoundMacro StartSample, direct PCM).
 * @param channelIdx Mixer channel.
 * @param sampleDesc Sample to bind.
 * @param resetEnv Non-zero resets the envelope.
 */
void __fastcall snd_ChanIface_LoadSample_5985A1(uint8_t channelIdx,
                                                const snd_SampleDesc *sampleDesc,
                                                char resetEnv);
/**
 * @brief Chan-iface StopSample: release time 0x11, then optionally enter release.
 * @param channelIdx Mixer channel.
 * @param enterRelease Non-zero enters the release phase.
 * @details snd_ChannelSetReleaseTime_59A372(channelIdx, 0x11); if enterRelease,
 *          snd_ChannelEnterRelease_59A624.
 */
void __fastcall snd_ChanIface_StopSample_5985C2(uint8_t channelIdx, char enterRelease);
/**
 * @brief Chan-iface shim: snd_ChannelReleaseTail_59A594.
 * @param channelIdx Mixer channel.
 */
void __fastcall snd_ChanIface_ReleaseTail_5985F3(uint8_t channelIdx);
/**
 * @brief Chan-iface shim: snd_ChannelSetEnvelope_59A2C9 (SoundMacro SETADSR).
 * @param channelIdx Mixer channel.
 * @param envelope Envelope packet.
 */
void __fastcall snd_ChanIface_SetEnvelope_598606(uint8_t channelIdx,
                                                 const snd_EnvelopePacket *envelope);
/**
 * @brief Chan-iface shim: snd_ChannelKickVoice_59A545(channelIdx, 1).
 * @param channelIdx Mixer channel.
 */
void __fastcall snd_ChanIface_KickVoice_598621(uint8_t channelIdx);
/**
 * @brief Chan-iface shim: snd_ChannelStopVoice_59A5DC.
 * @param channelIdx Mixer channel.
 */
void __fastcall snd_ChanIface_StopVoice_598636(uint8_t channelIdx);
/**
 * @brief Chan-iface shim: snd_ChannelSetPitch_59A4D4.
 * @param channelIdx Mixer channel.
 * @param pitchQ4 Q4.12 pitch ratio.
 */
void __fastcall snd_ChanIface_SetPitch_598654(uint8_t channelIdx, uint16_t pitchQ4);
/**
 * @brief Chan-iface: if the channel is active, release time 0x11 and enter release.
 * @param channelIdx Mixer channel.
 */
void __fastcall snd_ChanIface_StopIfActive_598698(uint8_t channelIdx);
/**
 * @brief Chan-iface shim: snd_ChannelClear_59A999(channelIdx).
 * @param channelIdx Mixer channel.
 * @details No code or data references.
 */
void __fastcall snd_ChanIface_Clear_5986C9(uint8_t channelIdx);
/**
 * @brief Stores enable into snd_FpuReverbEnable_6E1B91.
 * @param enable New enable byte.
 * @details No code or data references.
 */
void __fastcall snd_SetFpuReverbEnable_5986DC(char enable);

/**
 * @brief Mix one active MMX voice for a tick into the four i16 busses.
 *
 * Covers the per-channel MMX branch of snd_MmxMixWriteOutput_59B193 and
 * the inner kernel snd_MmxMixVoice_59B9C9 (bit-exact, including the
 * 0,1,1,2 gain-lane pattern of each 4-sample block). busL gets the
 * targetVolR gain, busR the targetVolL gain.
 *
 * @param channel     Slot index into snd_MmxChannels_7BFA20.
 * @param busL        snd_MixLeftAccum_7C1624.
 * @param busR        snd_MixRightAccum_7C1628.
 * @param busAuxA     Current aux ping-pong bus.
 * @param busAuxB     Current scratch bus.
 * @param sampleCount Samples in the tick (a multiple of 4).
 *
 * Original: snd_MmxMixWriteOutput (snd.c @ 0x59B193) per-channel body +
 *           snd_MmxMixVoice (snd.c @ 0x59B9C9).
 */
void snd_MmxMixChannel(uint8_t channel, int16_t *busL, int16_t *busR, int16_t *busAuxA,
                       int16_t *busAuxB, int sampleCount);

#ifdef __cplusplus
}
#endif
