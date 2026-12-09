/**
 * @file snd_api.c
 * @brief Public control surface and lifecycle: global stop, voice-slot
 *        free, channel flags, mute / volume / CC and aux ramps, the mixer
 *        poll, mix-frequency setup, vid-pool init, mixer state reset and the
 *        init / startup / shutdown entry points.
 *
 * snd_Initialize_593C34 / snd_Startup_593CC1 bring up the audio output:
 * clamp the channel count, create the DirectSound device (or only
 * negotiate the format on an existing one), then snd_InitMixer_593BCA
 * resets every per-voice / per-CC / 3D-list record.
 *
 * Address cluster 0x592E45..0x593DDF.
 *
 * Original source file: snd.c (binary).
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_types.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

extern uint8_t snd_Initialized_6E1940;
void snd_LockMixer_598530(void);
void snd_UnlockMixer_59855B(void);
void snd_SeqResetPagePool_596985(void);
void snd_ResetStreamingSampleSlots_599DC0(void);
extern char snd_StreamActive_6E1924;

snd_VidRecord snd_VidRecPool_6E14D0[64];

/* FPU reverb delay-line buffer (allocated by the FPU path; always NULL on the
 * MMX-only build). Freed by the two shutdown entry points. */
void *snd_FpuReverbBuffer_6E19C4;

int snd_Frequency_7DE700; /* active negotiated mix rate */

/* Written once (0x2800) by snd_SetMixFrequency_593801, never read. */
static int snd_MixerInitConst10240_7DE908;

void snd_StopAll_592E45(void) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_StopAllSongs_594A92();
        snd_StopAllStreams_58AE85();
        snd_StopMusic_592F51(0);
        snd_UnlockMixer_59855B();
    }
}

void __fastcall snd_FreeVoiceSlot_592E70(snd_Voice *voice) {
    unsigned int flags;

    snd_DetachVoice_58D82C(voice);
    voice->vidHandle = 0xFFFFFFFFu;
    voice->programBase = 0;
    flags = voice->flags;
    flags = (flags & ~0xFFu) | (flags & 0xFCu); /* LOBYTE(flags) = flags & 0xFC */
    voice->flags = flags;
    voice->priority = 0;
    voice->age = 0;
}

int __fastcall snd_KillVidVoices_592EB5(unsigned int vidHandle) {
    unsigned int slotHandle;
    int result = -1;

    if (snd_Initialized_6E1940) {
        for (slotHandle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle); slotHandle != 0xFFFFFFFFu;
             slotHandle = (unsigned int)snd_Voices_7D1F80[(uint8_t)slotHandle].childHandle) {
            if (snd_Voices_7D1F80[(uint8_t)slotHandle].vidHandle == slotHandle) {
                if (snd_Voices_7D1F80[(uint8_t)slotHandle].programBase) {
                    snd_FreeVoiceSlot_592E70(&snd_Voices_7D1F80[(uint8_t)slotHandle]);
                }
                snd_ChanIface_StopIfActive_598698((uint8_t)slotHandle);
                result = 0;
            }
        }
    }
    return result;
}

void __fastcall snd_StopMusic_592F51(char keepStreamingVoices) {
    int channelIdx;

    for (channelIdx = 0; channelIdx < snd_MaxChannels_7DA3A0; ++channelIdx) {
        if (!snd_Voices_7D1F80[channelIdx].programBase) {
            goto stopChannel;
        }
        if (!keepStreamingVoices || !snd_Voices_7D1F80[channelIdx].streamFlag) {
            unsigned int flags;
            snd_FreeVoiceSlot_592E70(&snd_Voices_7D1F80[channelIdx]);
            snd_Voices_7D1F80[channelIdx].programBase = 0;
            flags = snd_Voices_7D1F80[channelIdx].flags;
            flags = (flags & ~0xFFu) | (flags & 0xFCu);
            snd_Voices_7D1F80[channelIdx].flags = flags;
            snd_Voices_7D1F80[channelIdx].priority = 0;
            snd_Voices_7D1F80[channelIdx].age = 0;
stopChannel:
            snd_ChanIface_StopIfActive_598698((uint8_t)channelIdx);
        }
    }
}

uint8_t __fastcall snd_GetChannelFlag_593044(uint8_t channel) {
    return snd_ChannelFlags_7D1F60[channel & 0xF];
}

void __fastcall snd_SetChannelFlag_593060(uint8_t channel, uint8_t value) {
    snd_ChannelFlags_7D1F60[channel & 0xF] = value;
}

void __fastcall snd_SetMute_593084(char mute) {
    snd_Muted_7D1660 = mute;
}

void __fastcall snd_CcRampSet_593097(uint8_t targetValue7, uint16_t durationQ, uint8_t slot,
                                     char callbackType, unsigned int pageHandle) {
    uint16_t ticks = durationQ;
    unsigned int step;
    char matchState;
    unsigned int i;

    if (!durationQ) {
        ticks = 1;
    }
    step = ticks;
    snd_VmMsToFixedTime_58F8AF(&step);
    switch (slot) {
    case 0xFAu:
        matchState = 2;
        goto class_broadcast;
    case 0xFBu:
        matchState = 3;
        goto class_broadcast;
    case 0xFCu:
        for (i = 0; i < 0x20; ++i) {
            if (snd_CcRamps_7D7E80[i].state == 2 || snd_CcRamps_7D7E80[i].state == 3) {
                snd_CcRamps_7D7E80[i].targetValue = (unsigned int)targetValue7 << 16;
                snd_CcRamps_7D7E80[i].stepCounter = step;
                snd_CcRamps_7D7E80[i].slope =
                    (int)(snd_CcRamps_7D7E80[i].targetValue - snd_CcRamps_7D7E80[i].currentValue) / ticks;
                snd_CcRamps_7D7E80[i].pageHandle = 0xFFFFFFFFu;
            }
        }
        return;
    case 0xFDu:
        matchState = 0;
        goto class_broadcast;
    case 0xFEu:
        matchState = 1;
    class_broadcast:
        for (i = 0; i < 0x20; ++i) {
            if (snd_CcRamps_7D7E80[i].state == (uint8_t)matchState) {
                snd_CcRamps_7D7E80[i].targetValue = (unsigned int)targetValue7 << 16;
                snd_CcRamps_7D7E80[i].stepCounter = step;
                snd_CcRamps_7D7E80[i].slope =
                    (int)(snd_CcRamps_7D7E80[i].targetValue - snd_CcRamps_7D7E80[i].currentValue) / ticks;
                snd_CcRamps_7D7E80[i].pageHandle = 0xFFFFFFFFu;
            }
        }
        break;
    case 0xFFu:
        for (i = 0; i < 0x20; ++i) {
            if (!snd_CcRamps_7D7E80[i].state || snd_CcRamps_7D7E80[i].state == 1) {
                snd_CcRamps_7D7E80[i].targetValue = (unsigned int)targetValue7 << 16;
                snd_CcRamps_7D7E80[i].stepCounter = step;
                snd_CcRamps_7D7E80[i].slope =
                    (int)(snd_CcRamps_7D7E80[i].targetValue - snd_CcRamps_7D7E80[i].currentValue) / ticks;
                snd_CcRamps_7D7E80[i].pageHandle = 0xFFFFFFFFu;
            }
        }
        break;
    default:
        snd_CcRamps_7D7E80[slot].targetValue = (unsigned int)targetValue7 << 16;
        snd_CcRamps_7D7E80[slot].stepCounter = step;
        snd_CcRamps_7D7E80[slot].slope =
            (int)(snd_CcRamps_7D7E80[slot].targetValue - snd_CcRamps_7D7E80[slot].currentValue) / ticks;
        snd_CcRamps_7D7E80[slot].callbackType = (uint8_t)callbackType;
        snd_CcRamps_7D7E80[slot].pageHandle = pageHandle;
        break;
    }
}

void __fastcall snd_SendCommand_5933DA(uint8_t targetValue, uint16_t durationQ, uint8_t slot) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_CcRampSet_593097(targetValue, durationQ, slot, 0, 0);
        snd_UnlockMixer_59855B();
    }
}

int __fastcall snd_SetVolume_593414(uint8_t volume, uint16_t durationQ, char setMusic, char setSfx) {
    int result;

    result = snd_Initialized_6E1940;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        if (setMusic) {
            snd_CcRampSet_593097(volume, durationQ, 0x15u, 0, 0);
        }
        if (setSfx) {
            snd_CcRampSet_593097(volume, durationQ, 0x16u, 0, 0);
        }
        /* snd_UnlockMixer_59855B is void; the binary returns its EAX residue
         * (1 after the outermost release), this code the init flag (1). */
        snd_UnlockMixer_59855B();
    }
    return result;
}

bool __fastcall snd_CcRampIsFadingOut_593477(uint8_t slot) {
    return snd_CcRamps_7D7E80[slot].state != 4 && snd_CcRamps_7D7E80[slot].stepCounter != 0 &&
           snd_CcRamps_7D7E80[slot].slope < 0;
}

void __fastcall snd_AuxRampSet_5934C9(uint8_t targetValue, uint16_t durationQ, uint8_t slot) {
    uint16_t ticks;
    unsigned int i;
    unsigned int step;

    ticks = durationQ;
    if (!durationQ) {
        ticks = 1;
    }
    step = ticks;
    snd_VmMsToFixedTime_58F8AF(&step);
    switch (slot) {
    case 0xFD:
        for (i = 0; i < 0x20; ++i) {
            if (!snd_CcRamps_7D7E80[i].state) {
                snd_CcRamps_7D7E80[i].auxTarget = (unsigned int)(targetValue << 16);
                snd_CcRamps_7D7E80[i].auxStep = step;
                snd_CcRamps_7D7E80[i].auxSlope =
                    (int)(snd_CcRamps_7D7E80[i].auxTarget - snd_CcRamps_7D7E80[i].auxCurrent) / ticks;
            }
        }
        break;
    case 0xFE:
        for (i = 0; i < 0x20; ++i) {
            if (snd_CcRamps_7D7E80[i].state == 1) {
                snd_CcRamps_7D7E80[i].auxTarget = (unsigned int)(targetValue << 16);
                snd_CcRamps_7D7E80[i].auxStep = step;
                snd_CcRamps_7D7E80[i].auxSlope =
                    (int)(snd_CcRamps_7D7E80[i].auxTarget - snd_CcRamps_7D7E80[i].auxCurrent) / ticks;
            }
        }
        break;
    case 0xFF:
        for (i = 0; i < 0x20; ++i) {
            snd_CcRamps_7D7E80[i].auxTarget = (unsigned int)(targetValue << 16);
            snd_CcRamps_7D7E80[i].auxStep = step;
            snd_CcRamps_7D7E80[i].auxSlope =
                (int)(snd_CcRamps_7D7E80[i].auxTarget - snd_CcRamps_7D7E80[i].auxCurrent) / ticks;
        }
        break;
    default:
        snd_CcRamps_7D7E80[slot].auxTarget = (unsigned int)(targetValue << 16);
        snd_CcRamps_7D7E80[slot].auxStep = step;
        snd_CcRamps_7D7E80[slot].auxSlope =
            (int)(snd_CcRamps_7D7E80[slot].auxTarget - snd_CcRamps_7D7E80[slot].auxCurrent) / ticks;
        break;
    }
}

void __fastcall snd_AuxRampSetLocked_593722(uint8_t targetValue, uint16_t durationQ, uint8_t slot) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_AuxRampSet_5934C9(targetValue, durationQ, slot);
        snd_UnlockMixer_59855B();
    }
}

void __fastcall snd_CcRampSetState_593758(uint8_t slot, char state) {
    if (snd_Initialized_6E1940) {
        snd_CcRamps_7D7E80[slot].state = (uint8_t)state;
    }
}

int snd_PollMixer_593788(void) {
    int channelIdx;
    char anyActive = 0;

    if (snd_Initialized_6E1940) {
        snd_StreamActive_6E1924 = 1;
        if (snd_StreamingBusyStub_59859A()) {
            anyActive = 1;
        } else {
            for (channelIdx = 0; channelIdx < snd_MaxChannels_7DA3A0; ++channelIdx) {
                anyActive |= snd_ChanIface_IsActive_598587((uint8_t)channelIdx);
            }
        }
        snd_StreamActive_6E1924 = 0;
    }
    return anyActive == 0;
}

void snd_SetMixFrequency_593801(int frequency) {
    int i, j, k;

    snd_MixFrequency_7DE90C = (unsigned int)frequency;
    snd_MixerInitConst10240_7DE908 = 10240;
    snd_PublishTempoToMixer_58BA8F(120, 0xFFu);
    snd_Muted_7D1660 = 0;
    for (i = 0; i < 64; ++i) {
        snd_Voices_7D1F80[i].vidHandle = 0xFFFFFFFFu;
        snd_Voices_7D1F80[i].programBase = 0;
        snd_Voices_7D1F80[i].flags = 0;
        snd_Voices_7D1F80[i].age = 0;
        snd_Voices_7D1F80[i].priority = 0;
        snd_Voices_7D1F80[i].loopCountdown = 0;
        snd_Voices_7D1F80[i].keygroupId = 0xFF;
        snd_Voices_7D1F80[i].volume = 0;
        snd_Voices_7D1F80[i].pan = 4128768;
        snd_Voices_7D1F80[i].pitchSweep[0] = 0;
        snd_Voices_7D1F80[i].pitchSweep[1] = 0;
        snd_Voices_7D1F80[i].pitchSweepTimes[0] = 0;
        snd_Voices_7D1F80[i].pitchSweepTimes[1] = 0;
        snd_Voices_7D1F80[i].streamSlotInUse = 0;
        snd_Voices_7D1F80[i].volumeGroup = 23;
        snd_Voices_7D1F80[i].lfo0.period = 0;
        snd_Voices_7D1F80[i].lfo0.output = 0;
        snd_Voices_7D1F80[i].lfo1.period = 0;
        snd_Voices_7D1F80[i].lfo1.output = 0;
        snd_Voices_7D1F80[i].portamentoElapsed = 500;
        snd_Voices_7D1F80[i].fade.portamentoMode = 0;
    }
    for (j = 0; j < 32; ++j) {
        snd_CcRamps_7D7E80[j].currentValue = 0;
        snd_CcRamps_7D7E80[j].targetValue = 0;
        snd_CcRamps_7D7E80[j].stepCounter = 0;
        snd_CcRamps_7D7E80[j].state = 4;
        snd_CcRamps_7D7E80[j].auxCurrent = 8323072;
    }
    snd_CcRamps_7D7E80[31].state = 1;
    for (k = 0; k < 8; ++k) {
        snd_CcRamps_7D7E80[k + 23].state = 0;
    }
    snd_CcRamps_7D7E80[21].currentValue = 8323072;
    snd_CcRamps_7D7E80[22].currentValue = 8323072;
    snd_InitVidPool_593A7D();
}

snd_VidRecord *snd_InitVidPool_593A7D(void) {
    snd_VidRecord *prevRec = NULL;
    int i;
    snd_NextVidCounter_6E14AC = 0;
    snd_VidRing_6E1480 = NULL;
    snd_VidFreeHead_6E14A4 = snd_VidRecPool_6E14D0;
    for (i = 0; i < 64; ++i) {
        snd_VidRecPool_6E14D0[i].prev = prevRec;
        if (prevRec) {
            prevRec->next = &snd_VidRecPool_6E14D0[i];
        }
        prevRec = &snd_VidRecPool_6E14D0[i];
    }
    prevRec->next = NULL;
    return prevRec;
}

/** @brief Zero the instrument registry counters and the 512-entry bucket index. */
void snd_ResetMixerState_593B03(void) {
    int i;
    snd_SampleCount_7CD7E0 = 0;
    snd_EnvelopeCount_7D0E40 = 0;
    snd_KeymapCount_7D1740 = 0;
    snd_LayerCount_7CD7E4 = 0;
    snd_ProgramCount_7D8380 = 0;
    for (i = 0; i < 512; ++i) {
        snd_BucketIndex_7DE920[i].count = 0;
        snd_BucketIndex_7DE920[i].base = 0;
    }
}

int *snd_GetActiveFrequencyPtr_593B74(void) {
    if (snd_Initialized_6E1940) {
        return &snd_Frequency_7DE700;
    }
    return NULL;
}

void __fastcall snd_Cleanup_593B8D(void *self) {
    if (snd_Initialized_6E1940) {
        snd_NoopShutdownHook_5986EF((int)(intptr_t)self);
    }
}

int snd_LecShareTick_593BAB(void) {
    int result = snd_Initialized_6E1940;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_NoopTickInner_5986FA();
        /* snd_UnlockMixer_59855B is void; see snd_SetVolume_593414. */
        snd_UnlockMixer_59855B();
    }
    return result;
}

int snd_InitMixer_593BCA(int frequency) {
    int i;
    snd_ResetLoadedInstrumentCount_596A60();
    for (i = 0; i < 16; ++i) {
        snd_ChannelFlags_7D1F60[i] = 0;
    }
    snd_ResetMixerState_593B03();
    snd_SeqResetPagePool_596985();
    snd_StreamActive_6E1924 = 0;
    snd_SetMixFrequency_593801(frequency);
    snd_ResetStreamingSampleSlots_599DC0();
    snd_Reset3dLists_58B971();
    snd_Initialized_6E1940 = 1;
    return 0;
}

int __fastcall snd_Initialize_593C34(int frequency, uint8_t maxChannels, char maxMelodicVoices,
                                     char maxStreamingVoices, char flags, uint16_t config,
                                     char levelFlags, int hwnd) {
    unsigned int negotiatedFrequency = (unsigned int)frequency;
    int status;

    snd_Initialized_6E1940 = 0;
    if (maxChannels > 0x40u) {
        snd_MaxChannels_7DA3A0 = 64;
    } else {
        snd_MaxChannels_7DA3A0 = maxChannels;
    }
    snd_MaxMelodicVoices_7DE910 = (uint8_t)maxMelodicVoices;
    snd_MaxStreamingVoices_7CCBC8 = (uint8_t)maxStreamingVoices;
    status = snd_CreateDevice_598314((HWND)(intptr_t)hwnd, &negotiatedFrequency, snd_MaxChannels_7DA3A0,
                                     flags, config, levelFlags);
    if (!status) {
        return snd_InitMixer_593BCA((int)negotiatedFrequency);
    }
    return status;
}

int __fastcall snd_Startup_593CC1(unsigned int frequency, int maxChannels, char maxMelodicVoices,
                                  char maxStreamingVoices, uint16_t config, char levelFlags) {
    unsigned int negotiatedFrequency = frequency;
    int status;

    snd_Initialized_6E1940 = 0;
    if ((unsigned char)maxChannels > 0x40u) {
        snd_MaxChannels_7DA3A0 = 64;
    } else {
        snd_MaxChannels_7DA3A0 = (uint8_t)maxChannels;
    }
    snd_MaxMelodicVoices_7DE910 = (uint8_t)maxMelodicVoices;
    snd_MaxStreamingVoices_7CCBC8 = (uint8_t)maxStreamingVoices;
    status = snd_InitDriver_598499(&negotiatedFrequency, snd_MaxChannels_7DA3A0, config, levelFlags);
    if (!status) {
        return snd_InitMixer_593BCA((int)negotiatedFrequency);
    }
    return status;
}

void snd_ShutdownFull_593D46(void) {
    if (snd_Initialized_6E1940) {
        snd_FullShutdown_59850B();
        if (snd_FpuReverbBuffer_6E19C4) {
            snd_FreeBuffer_58B9A7(snd_FpuReverbBuffer_6E19C4);
        }
        snd_null_58B98A();
        snd_Initialized_6E1940 = 0;
    }
}

void snd_ShutdownKeepDevice_593D7B(void) {
    if (snd_Initialized_6E1940) {
        snd_LightShutdown_598521();
        if (snd_FpuReverbBuffer_6E19C4) {
            snd_FreeBuffer_58B9A7(snd_FpuReverbBuffer_6E19C4);
        }
        snd_null_58B98A();
        snd_Initialized_6E1940 = 0;
    }
}

uint8_t snd_IsInitialized_593DB0(void) {
    return snd_Initialized_6E1940;
}

void __fastcall snd_SetTimerActive_593DBA(char active) {
    if (snd_Initialized_6E1940) {
        snd_SetOutputPaused_59878C(active);
    }
}
