/**
 * @file snd_ccroute.c
 * @brief CC + keygroup state storage and the per-voice CC routing.
 *
 * The per-channel MIDI CC values (volume, pan, reverb, pitch, mod, ...)
 * and per-keygroup last-note / voice-state scratch. Each has a "shared"
 * pool (variant 0xFF) and a "keyed" pool (variant 0..7). The song-page
 * activation writes these via snd_VoiceCcWrite_58BB0F; the per-tick CC
 * route evaluation (snd_GetCcSourceValue_58BE30, the CC route
 * accumulate / getters) reads them.
 *
 * Address cluster 0x58BB0F..0x58C704.
 *
 * Original source file: snd.c (binary).
 */

#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"

#define SND_CC_SLOTS 0x86 /* 134 CC slots per channel */

/* Per-channel CC tables (shared + 8 keyed variants).
 *
 * The SHARED pool is indexed by VOICE SLOT, not by MIDI channel: a streaming
 * (SFX) key-on sets `midiChan = channelIdx` / `midiVariant = 0xFF`
 * (snd_KeyOnSoundMacro_58E3C4), so the index range is the whole voice pool
 * [0, 64). Only the KEYED pools are per-MIDI-channel [0, 16) x 8 variants.
 * Binary extents confirm the dimensions:
 *   snd_VoiceCcShared_7CEC40 .. snd_KeygroupLastNoteKeyed_7D0DC0 = 0x2180
 *     = 64 * 134
 *   snd_KeygroupVoiceStateShared_7D1680 .. _7D16C0 = 0x40 = 64
 *   snd_KeygroupLastNoteShared_7DE6C0   .. _7DE700 = 0x40 = 64
 * (EXE_data.c types the two keygroup arrays [64] directly.) */
char snd_VoiceCcShared_7CEC40[64][SND_CC_SLOTS];

uint8_t snd_KeygroupLastNoteKeyed_7D0DC0[8][16];

uint8_t snd_KeygroupVoiceStateShared_7D1680[64];

uint8_t snd_KeygroupVoiceStateKeyed_7D16C0[8][16];

char snd_VoiceCcKeyed_7DA3C0[8][16][SND_CC_SLOTS];

/* Per-keygroup last-note + voice-state scratch. */
uint8_t snd_KeygroupLastNoteShared_7DE6C0[64];

void __fastcall snd_VoiceCcWrite_58BB0F(uint8_t ccNum, uint8_t channel, uint8_t variant,
                                        char value) {
    if (variant == 255) {
        snd_VoiceCcShared_7CEC40[channel][ccNum] = value & 0x7F;
    } else {
        snd_VoiceCcKeyed_7DA3C0[variant][channel][ccNum] = value & 0x7F;
    }
}

void __fastcall snd_KeygroupSetLastNote_58BB97(uint8_t keygroupId, uint8_t keygroupVariant,
                                               uint8_t note) {
    if (keygroupVariant == 255) {
        snd_KeygroupLastNoteShared_7DE6C0[keygroupId] = note;
    } else {
        snd_KeygroupLastNoteKeyed_7D0DC0[keygroupVariant][keygroupId] = note;
    }
}

char __fastcall snd_KeygroupGetLastNote_58BBEB(uint8_t keygroupId, uint8_t keygroupVariant) {
    if (keygroupVariant == 255) {
        return (char)snd_KeygroupLastNoteShared_7DE6C0[keygroupId];
    }
    return (char)snd_KeygroupLastNoteKeyed_7D0DC0[keygroupVariant][keygroupId];
}

void __fastcall snd_KeygroupSetVoiceState_58BC36(uint8_t keygroupId, uint8_t keygroupVariant,
                                                 uint8_t mode) {
    if (keygroupVariant == 255) {
        snd_KeygroupVoiceStateShared_7D1680[keygroupId] = mode;
    } else {
        snd_KeygroupVoiceStateKeyed_7D16C0[keygroupVariant][keygroupId] = mode;
    }
}

char __fastcall snd_KeygroupGetVoiceState_58BC8A(uint8_t keygroupId, uint8_t keygroupVariant) {
    if (keygroupVariant == 255) {
        return (char)snd_KeygroupVoiceStateShared_7D1680[keygroupId];
    }
    return (char)snd_KeygroupVoiceStateKeyed_7D16C0[keygroupVariant][keygroupId];
}

void __fastcall snd_VoiceCcReset_58BCD5(uint8_t channel, uint8_t variant) {
    unsigned int i;
    if (variant == 255) {
        for (i = 0; i < SND_CC_SLOTS; ++i) {
            snd_VoiceCcShared_7CEC40[channel][i] = 0;
        }
    } else {
        for (i = 0; i < SND_CC_SLOTS; ++i) {
            snd_VoiceCcKeyed_7DA3C0[variant][channel][i] = 0;
        }
    }
    snd_VoiceCcWrite_58BB0F(0x07, channel, variant, 127); /* volume */
    snd_VoiceCcWrite_58BB0F(0x0A, channel, variant, 64);  /* pan */
    snd_VoiceCcWrite_58BB0F(0x80, channel, variant, 64);  /* pitch wheel MSB */
    snd_VoiceCcWrite_58BB0F(0x81, channel, variant, 0);   /* pitch wheel LSB */
    snd_VoiceCcWrite_58BB0F(0x40, channel, variant, 0);   /* sustain */
    snd_VoiceCcWrite_58BB0F(0x41, channel, variant, 0);   /* portamento */
    snd_VoiceCcWrite_58BB0F(0x5B, channel, variant, 0);   /* reverb send */
    snd_VoiceCcWrite_58BB0F(0x83, channel, variant, 0);   /* aux send 1 */
    snd_VoiceCcWrite_58BB0F(0x84, channel, variant, 64);  /* pitch scale */
    snd_VoiceCcWrite_58BB0F(0x85, channel, variant, 0);
    snd_KeygroupSetLastNote_58BB97(channel, variant, 0xFF);
    snd_KeygroupSetVoiceState_58BC36(channel, variant, 0);
}

uint16_t __fastcall snd_GetCcSourceValue_58BE30(uint8_t sourceCode, uint8_t chan, uint8_t variant) {
    if (variant == 255) {
        char *cc = snd_VoiceCcShared_7CEC40[chan];
        if (sourceCode >= 0x40) {
            if (sourceCode == 128 || sourceCode == 129) {
                return (uint16_t)(cc[(sourceCode & 0xFE) + 1] | (cc[sourceCode & 0xFE] << 7));
            }
            if (sourceCode >= 0x46) {
                if (sourceCode < 0x60 || sourceCode >= 0x66) {
                    return (uint16_t)(cc[sourceCode] << 7);
                }
                return 0;
            }
            return (uint8_t)cc[sourceCode] >= 0x40 ? 0x3FFF : 0;
        }
        return (uint16_t)(cc[(sourceCode & 0x1F) + 32] | (cc[sourceCode & 0x1F] << 7));
    } else {
        char *cc = snd_VoiceCcKeyed_7DA3C0[variant][chan];
        if (sourceCode >= 0x40) {
            if (sourceCode == 128 || sourceCode == 129) {
                return (uint16_t)(cc[(sourceCode & 0xFE) + 1] | (cc[sourceCode & 0xFE] << 7));
            }
            if (sourceCode >= 0x46) {
                if (sourceCode < 0x60 || sourceCode >= 0x66) {
                    return (uint16_t)(cc[sourceCode] << 7);
                }
                return 0;
            }
            return (uint8_t)cc[sourceCode] >= 0x40 ? 0x3FFF : 0;
        }
        return (uint16_t)(cc[(sourceCode & 0x1F) + 32] | (cc[sourceCode & 0x1F] << 7));
    }
}

void __fastcall snd_VoiceInitCcRouting_58C191(snd_Voice *vox) {
    vox->ccRoutes[0].entries[0].sourceCode = 7;
    vox->ccRoutes[0].entries[0].combine = 0;
    vox->ccRoutes[0].entries[0].weight = 256;
    vox->ccRoutes[0].entryCount = 1;
    vox->ccRoutes[1].entries[0].sourceCode = 10;
    vox->ccRoutes[1].entries[0].combine = 0;
    vox->ccRoutes[1].entries[0].weight = 256;
    vox->ccRoutes[1].entryCount = 1;
    vox->ccRoutes[2].entries[0].sourceCode = 0x83;
    vox->ccRoutes[2].entries[0].combine = 0;
    vox->ccRoutes[2].entries[0].weight = 256;
    vox->ccRoutes[2].entryCount = 1;
    vox->ccRoutes[3].entries[0].sourceCode = 0x80;
    vox->ccRoutes[3].entries[0].combine = 0;
    vox->ccRoutes[3].entries[0].weight = 256;
    vox->ccRoutes[3].entryCount = 1;
    vox->ccRoutes[5].entries[0].sourceCode = 1;
    vox->ccRoutes[5].entries[0].combine = 0;
    vox->ccRoutes[5].entries[0].weight = 256;
    vox->ccRoutes[5].entryCount = 1;
    vox->ccRoutes[6].entries[0].sourceCode = 64;
    vox->ccRoutes[6].entries[0].combine = 0;
    vox->ccRoutes[6].entries[0].weight = 256;
    vox->ccRoutes[6].entryCount = 1;
    vox->ccRoutes[7].entries[0].sourceCode = 65;
    vox->ccRoutes[7].entries[0].combine = 0;
    vox->ccRoutes[7].entries[0].weight = 256;
    vox->ccRoutes[7].entryCount = 1;
    vox->ccRoutes[8].entries[0].sourceCode = 91;
    vox->ccRoutes[8].entries[0].combine = 0;
    vox->ccRoutes[8].entries[0].weight = 256;
    vox->ccRoutes[8].entryCount = 1;
    vox->ccRoutes[4].entries[0].sourceCode = 0x84;
    vox->ccRoutes[4].entries[0].combine = 0;
    vox->ccRoutes[4].entries[0].weight = 256;
    vox->ccRoutes[4].entryCount = 1;
}

uint16_t __fastcall snd_VoiceGetCcRouteRoot_58C316(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, vox->ccRoutes);
}

uint16_t __fastcall snd_VoiceCcRouteAccumulate_58C332(snd_Voice *vox,
                                                      snd_VoiceCcRoutingRecord *recordBase) {
    int acc = 0;
    for (unsigned int entryIdx = 0; entryIdx < recordBase->entryCount; ++entryIdx) {
        uint8_t sourceCode = recordBase->entries[entryIdx].sourceCode;
        if (sourceCode == 128 || sourceCode == 1 || sourceCode == 10 || sourceCode == 160 ||
            sourceCode == 161 || sourceCode == 131 || sourceCode == 132) {
            int biAcc = acc - 0x2000;
            int biSource;
            int biScaled;
            int biClamped;
            uint8_t combine;
            if (sourceCode == 0xA0) {
                biSource = 2 * vox->lfo0.output;
            } else if (sourceCode == 0xA1) {
                biSource = 2 * vox->lfo1.output;
            } else {
                biSource = snd_GetCcSourceValue_58BE30(sourceCode, vox->keygroupId,
                                                       vox->keygroupVariant) -
                           0x2000;
            }
            biScaled = (recordBase->entries[entryIdx].weight * biSource) >> 8;
            biClamped = (biScaled >= -8192) ? (biScaled <= 0x1FFF ? biScaled : 0x1FFF) : -8192;
            combine = recordBase->entries[entryIdx].combine;
            if (combine == 0) {
                biAcc = biClamped;
            } else if (combine == 1) {
                int biSum = biClamped + biAcc;
                biAcc = (biSum >= -8192) ? (biSum <= 0x1FFF ? biSum : 0x1FFF) : -8192;
            } else if (combine == 2) {
                int biProduct = (biClamped * biAcc) >> 13;
                biAcc = (biProduct >= -8192) ? (biProduct <= 0x1FFF ? biProduct : 0x1FFF)
                                             : -8192;
            }
            /* combine >= 3 leaves the centred accumulator unchanged. */
            acc = biAcc + 0x2000;
        } else {
            uint8_t unipolarOp;
            int scaled = (recordBase->entries[entryIdx].weight *
                          snd_GetCcSourceValue_58BE30(sourceCode, vox->keygroupId,
                                                      vox->keygroupVariant)) >>
                         8;
            if (scaled > 0x3FFF) {
                scaled = 0x3FFF;
            }
            unipolarOp = recordBase->entries[entryIdx].combine;
            if (unipolarOp == 0) {
                acc = scaled;
            } else if (unipolarOp == 1) {
                unsigned int accSum = (unsigned int)scaled + (unsigned int)acc;
                acc = (accSum <= 0x3FFF) ? (int)accSum : 0x3FFF;
            } else if (unipolarOp == 2) {
                unsigned int accProduct = ((unsigned int)scaled * (unsigned int)acc) >> 14;
                acc = (accProduct <= 0x3FFF) ? (int)accProduct : 0x3FFF;
            }
            /* combine >= 3 leaves acc unchanged. */
        }
    }
    return (uint16_t)acc;
}

uint16_t __fastcall snd_VoiceGetCcRoute0_58C625(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[1]);
}

uint16_t __fastcall snd_VoiceGetCcRoute1_58C641(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[2]);
}

uint16_t __fastcall snd_VoiceGetCcRoute2_58C65D(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[3]);
}

uint16_t __fastcall snd_VoiceGetCcRoute3_58C679(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[4]);
}

uint16_t __fastcall snd_VoiceGetCcRoute4_58C695(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[5]);
}

uint16_t __fastcall snd_VoiceGetCcRoute5_58C6B1(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[6]);
}

uint16_t __fastcall snd_VoiceGetCcRoute6_58C6CD(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[7]);
}

uint16_t __fastcall snd_VoiceGetCcRoute7_58C6E9(snd_Voice *vox) {
    return snd_VoiceCcRouteAccumulate_58C332(vox, &vox->ccRoutes[8]);
}
