/**
 * @file snd_voice.c
 * @brief Voice pool: vid ring, voice stealing, streaming-slot claim, the
 *        key-on leaf / layer / router / FX-table entry points and the
 *        vid-chain MIDI CC broadcasts (pedal, pan, surround, Doppler, pitch
 *        wheel, modulation, volume, reverb, key-off).
 *
 * snd_KeyOnSoundMacro_58E3C4 picks a voice slot (stealing the lowest
 * priority / oldest live voice if a cap is reached), detaches it from any
 * prior vid chain and primes it (programBase / PC, note, volume,
 * flags = start pending) so the next snd_VmStep runs its start path. The
 * vid ring (snd_VidRecord pool) gives each key-on a unique handle whose
 * chain (childHandle links) the CC broadcasts walk.
 *
 * "Locked" functions take the mixer lock themselves; the others expect the
 * caller to hold it.
 *
 * Address cluster 0x58D82C..0x58F8AE.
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

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"    /* snd_ChanIface_*, snd_NoteToPitchRatio_598B60 */
#include "snd/snd_registry.h" /* snd_LockMixer_598530 / snd_UnlockMixer_59855B, snd_Find* */
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_types.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

static unsigned int snd_NextVid_58DA64(void);

snd_VidRecord *snd_VidRing_6E1480;

snd_VidRecord *snd_VidFreeHead_6E14A4;

unsigned int snd_NextVidCounter_6E14AC;

int snd_PortamentoStep_6E14C8;

char snd_StreamActive_6E1924;

uint8_t snd_MaxStreamingVoices_7CCBC8;

snd_Voice snd_Voices_7D1F80[64];

uint8_t snd_MaxChannels_7DA3A0; /* clamped to 64 */

uint8_t snd_MaxMelodicVoices_7DE910;

void __fastcall snd_DetachVoice_58D82C(snd_Voice *self) {
    if (self->vidHandle == 0xFFFFFFFFu) {
        return;
    }
    if (self->parentHandle == -1) {
        if (self->childHandle == -1) {
            if (self->vidRec->prev) {
                self->vidRec->prev->next = self->vidRec->next;
            } else {
                snd_VidRing_6E1480 = self->vidRec->next;
            }
            if (self->vidRec->next) {
                self->vidRec->next->prev = self->vidRec->prev;
            }
            self->vidRec->next = snd_VidFreeHead_6E14A4;
            if (snd_VidFreeHead_6E14A4) {
                snd_VidFreeHead_6E14A4->prev = self->vidRec;
            }
            self->vidRec->prev = NULL;
            snd_VidFreeHead_6E14A4 = self->vidRec;
        } else {
            self->vidRec->headSlot = (unsigned int)self->childHandle;
            snd_Voices_7D1F80[(uint8_t)self->childHandle].parentHandle = -1;
            snd_Voices_7D1F80[(uint8_t)self->childHandle].vidRec = self->vidRec;
        }
    } else {
        snd_Voices_7D1F80[(uint8_t)self->parentHandle].childHandle = self->childHandle;
        if (self->childHandle != -1) {
            snd_Voices_7D1F80[(uint8_t)self->childHandle].parentHandle = self->parentHandle;
        }
    }
}

unsigned int __fastcall snd_AssignNewVid_58D978(snd_Voice *self) {
    snd_VidRecord *rec;
    snd_VidRecord *prev = NULL;
    snd_VidRecord *i;
    unsigned int vid = snd_NextVid_58DA64();

    for (i = snd_VidRing_6E1480; i && i->vid <= vid; i = i->next) {
        if (i->vid == vid) {
            vid = snd_NextVid_58DA64();
        }
        prev = i;
    }
    rec = snd_VidFreeHead_6E14A4;
    if (!snd_VidFreeHead_6E14A4) {
        return 0xFFFFFFFFu;
    }
    snd_VidFreeHead_6E14A4 = snd_VidFreeHead_6E14A4->next;
    if (snd_VidFreeHead_6E14A4) {
        snd_VidFreeHead_6E14A4->prev = NULL;
    }
    if (prev) {
        prev->next = rec;
    } else {
        snd_VidRing_6E1480 = rec;
    }
    rec->prev = prev;
    rec->next = i;
    if (i) {
        i->prev = rec;
    }
    rec->vid = vid;
    rec->headSlot = self->vidHandle;
    self->vidRec = rec;
    return vid;
}

/** @brief Return the next vid counter value, skipping 0xFFFFFFFF.
 *  Original: snd.c */
static unsigned int snd_NextVid_58DA64(void) {
    unsigned int vid;
    do {
        vid = snd_NextVidCounter_6E14AC++;
    } while (vid == 0xFFFFFFFFu);
    return vid;
}

int __fastcall snd_FindVoiceVid_58DA8C(unsigned int vid) {
    snd_VidRecord *rec;
    if (vid == 0xFFFFFFFFu) {
        return -1;
    }
    rec = snd_FindVidRec_58DABB(vid);
    if (!rec) {
        return -1;
    }
    return (int)rec->headSlot;
}

snd_VidRecord *__fastcall snd_FindVidRec_58DABB(unsigned int vid) {
    snd_VidRecord *i;
    for (i = snd_VidRing_6E1480; i; i = i->next) {
        if (i->vid == vid) {
            return i;
        }
        if (i->vid > vid) {
            break;
        }
    }
    return NULL;
}

int __fastcall snd_PickVictimVoice_58DB01(uint8_t priority, uint8_t maxVoices, uint16_t rootId,
                                          uint8_t isSfx) {
    int cap;
    int classVictim = -1;
    int sameIdCount = 0;
    int i;
    int j;
    int classCount = 0;
    int idVictim = -1;
    int victim;

    if (snd_StreamActive_6E1924) {
        return -1;
    }
    if (isSfx) {
        cap = snd_MaxStreamingVoices_7CCBC8;
    } else {
        cap = snd_MaxMelodicVoices_7DE910;
    }
    if (maxVoices >= (int)snd_MaxChannels_7DA3A0 && cap >= snd_MaxChannels_7DA3A0) {
        goto fallback_pass;
    }
    for (i = 0; i < snd_MaxChannels_7DA3A0; ++i) {
        if (!snd_Voices_7D1F80[i].streamSlotInUse && snd_Voices_7D1F80[i].programBase) {
            if (snd_Voices_7D1F80[i].streamFlag == isSfx) {
                ++classCount;
                if ((snd_Voices_7D1F80[i].flags & 1) == 0) {
                    if (classVictim == -1) {
                        classVictim = i;
                    } else if (snd_Voices_7D1F80[i].priority ==
                               snd_Voices_7D1F80[classVictim].priority) {
                        if (snd_Voices_7D1F80[i].age < snd_Voices_7D1F80[classVictim].age) {
                            classVictim = i;
                        }
                    } else if (snd_Voices_7D1F80[i].priority <
                               (int)snd_Voices_7D1F80[classVictim].priority) {
                        classVictim = i;
                    }
                }
            }
            if (snd_Voices_7D1F80[i].rootObjectId == rootId) {
                ++sameIdCount;
                if ((snd_Voices_7D1F80[i].flags & 1) == 0) {
                    if (idVictim == -1) {
                        idVictim = i;
                    } else if (snd_Voices_7D1F80[i].priority ==
                               snd_Voices_7D1F80[idVictim].priority) {
                        if (snd_Voices_7D1F80[i].age < snd_Voices_7D1F80[idVictim].age) {
                            idVictim = i;
                        }
                    } else if (snd_Voices_7D1F80[i].priority <
                               (int)snd_Voices_7D1F80[idVictim].priority) {
                        idVictim = i;
                    }
                }
            }
        }
    }
    if (sameIdCount >= maxVoices) {
        if (idVictim == -1 || priority < (int)snd_Voices_7D1F80[idVictim].priority) {
            return -1;
        }
        return idVictim;
    }
    if (classCount < cap) {
    fallback_pass:
        victim = -1;
        for (j = 0; j < snd_MaxChannels_7DA3A0; ++j) {
            if ((snd_Voices_7D1F80[j].flags & 1) == 0 && !snd_Voices_7D1F80[j].streamSlotInUse) {
                if (victim == -1) {
                    victim = j;
                } else if (snd_Voices_7D1F80[j].priority >=
                           (int)snd_Voices_7D1F80[victim].priority) {
                    if (snd_Voices_7D1F80[victim].priority == snd_Voices_7D1F80[j].priority &&
                        snd_Voices_7D1F80[victim].age > snd_Voices_7D1F80[j].age) {
                        victim = j;
                    }
                } else {
                    victim = j;
                }
            }
        }
        if (victim != -1 && snd_Voices_7D1F80[victim].priority <= (int)priority) {
            return victim;
        }
        return -1;
    }
    if (classVictim == -1 || priority < (int)snd_Voices_7D1F80[classVictim].priority) {
        return -1;
    }
    return classVictim;
}

int __fastcall snd_AllocStreamSlot_58DF10(uint8_t priority) {
    int channelIdx;

    channelIdx = snd_PickVictimVoice_58DB01(priority, 0xFFu, 0xFFFFu, 1u);
    if (channelIdx != -1) {
        snd_Voices_7D1F80[channelIdx].streamSlotInUse = 1;
        snd_DetachVoice_58D82C(&snd_Voices_7D1F80[channelIdx]);
        snd_Voices_7D1F80[channelIdx].vidHandle = 0xFFFFFFFFu;
        if (snd_ChanIface_IsActive_598587((uint8_t)channelIdx))
            snd_ChanIface_ReleaseTail_5985F3((uint8_t)channelIdx);
        snd_Voices_7D1F80[channelIdx].programBase = 0;
        snd_Voices_7D1F80[channelIdx].priority = 0;
    }
    return channelIdx;
}

void __fastcall snd_FreeStreamSlot_58DFAE(int slot) {
    if (slot != -1) {
        if (snd_ChanIface_IsActive_598587((uint8_t)slot))
            snd_ChanIface_ReleaseTail_5985F3((uint8_t)slot);
        snd_Voices_7D1F80[slot].streamSlotInUse = 0;
    }
}

int __fastcall snd_LerpPitchPortamento_58DFE8(snd_Voice *vox) {
    unsigned int frac;
    int pitch;
    if ((vox->flags & 0x800) == 0) {
        return vox->targetPitch;
    }
    if (vox->portamentoElapsed >= vox->portamentoTotal) {
        return vox->targetPitch;
    }
    frac = (vox->portamentoElapsed << 8) / (vox->portamentoTotal >> 8);
    pitch = (int)((unsigned int)SND_HIWORD(vox->portamentoStartPitch) * (0x10000u - frac) +
                  (unsigned int)SND_HIWORD(vox->targetPitch) * frac);
    vox->portamentoElapsed += snd_PortamentoStep_6E14C8;
    return pitch;
}

uint16_t __fastcall snd_GetVidVolume_58E098(unsigned int vid) {
    unsigned int headHandle;

    headHandle = (unsigned int)snd_FindVoiceVid_58DA8C(vid);
    if (headHandle == 0xFFFFFFFFu ||
        snd_Voices_7D1F80[(uint8_t)headHandle].vidHandle != headHandle ||
        (snd_Voices_7D1F80[(uint8_t)headHandle].flags & 2) != 0) {
        return 0;
    }
    return snd_Voices_7D1F80[(uint8_t)headHandle].outputVolume;
}

unsigned int __fastcall snd_RestartChannelNote_58E100(uint8_t key, uint8_t midiChan,
                                                      uint8_t midiSet) {
    unsigned int restarted;
    if (midiChan == 255) {
        return 0xFFFFFFFFu;
    }
    if (!snd_KeygroupGetVoiceState_58BC8A(midiChan, midiSet)) {
        return 0xFFFFFFFFu;
    }
    restarted = snd_RestartChannelToNote_58E15E(key & 0x7F, midiChan, midiSet);
    if (restarted == 0xFFFFFFFFu) {
        return 0xFFFFFFFFu;
    }
    return restarted;
}

unsigned int __fastcall snd_RestartChannelToNote_58E15E(uint8_t key, uint8_t midiChan,
                                                        uint8_t midiSet) {
    unsigned int lastHandle = 0;
    unsigned int channelIdx;
    unsigned int newVid;
    uint8_t lastNoteVariant;

    newVid = 0xFFFFFFFFu;
    for (channelIdx = 0; channelIdx < snd_MaxChannels_7DA3A0; ++channelIdx) {
        if (snd_Voices_7D1F80[channelIdx].keygroupId == midiChan &&
            snd_Voices_7D1F80[channelIdx].keygroupVariant == midiSet &&
            (snd_Voices_7D1F80[channelIdx].flags & 0x10) != 0 &&
            ((snd_Voices_7D1F80[channelIdx].flags & 8) == 0 ||
             (snd_Voices_7D1F80[channelIdx].flags & 0x4000000) != 0)) {
            /* Guard: a voice whose macro has ended has no handle, and its link would go to a voice past the array. */
            if (snd_ChanIface_IsActive_598587((uint8_t)channelIdx) &&
                snd_Voices_7D1F80[channelIdx].vidHandle != 0xFFFFFFFFu)
            {
                snd_Voices_7D1F80[channelIdx].portamentoStartPitch =
                    snd_LerpPitchPortamento_58DFE8(&snd_Voices_7D1F80[channelIdx]);
                snd_Voices_7D1F80[channelIdx].lastNote =
                    (uint8_t)snd_Voices_7D1F80[channelIdx].currentNote;
                snd_Voices_7D1F80[channelIdx].currentNote = key;
                snd_Voices_7D1F80[channelIdx].portamentoElapsed = 0;
                snd_Voices_7D1F80[channelIdx].targetPitch =
                    (int)((unsigned int)(uint16_t)snd_NoteToPitchRatio_598B60(
                              (uint8_t)snd_Voices_7D1F80[channelIdx].currentNote,
                              snd_Voices_7D1F80[channelIdx].rootKeyRate)
                          << 16);
                snd_DetachVoice_58D82C(&snd_Voices_7D1F80[channelIdx]);
                if (newVid == 0xFFFFFFFFu) {
                    snd_Voices_7D1F80[channelIdx].childHandle = -1;
                    snd_Voices_7D1F80[channelIdx].parentHandle = -1;
                    newVid = snd_AssignNewVid_58D978(&snd_Voices_7D1F80[channelIdx]);
                    lastHandle = snd_Voices_7D1F80[channelIdx].vidHandle;
                } else {
                    snd_Voices_7D1F80[(uint8_t)lastHandle].childHandle =
                        (int)snd_Voices_7D1F80[channelIdx].vidHandle;
                    snd_Voices_7D1F80[channelIdx].parentHandle = (int)lastHandle;
                    /* Guard: the link the voice had before can lead back into the chain, which then never ends. */
                    snd_Voices_7D1F80[channelIdx].childHandle = -1;
                    lastHandle = snd_Voices_7D1F80[channelIdx].vidHandle;
                }
            }
        }
    }
    if (newVid != 0xFFFFFFFFu) {
        /*
         * The original reads snd_Voices_7D1F80[channelIdx].keygroupVariant with
         * channelIdx == snd_MaxChannels_7DA3A0 (the loop exit value). With 64
         * channels that is one record past the array: address 0x7D7ECF, the
         * top byte of snd_CcRamps_7D7E80[1].auxStep. The guard reads that byte
         * directly instead of indexing past the array.
         */
        if (channelIdx < 64) {
            lastNoteVariant = snd_Voices_7D1F80[channelIdx].keygroupVariant;
        } else {
            lastNoteVariant = (uint8_t)((unsigned int)snd_CcRamps_7D7E80[1].auxStep >> 24);
        }
        snd_KeygroupSetLastNote_58BB97(midiChan, lastNoteVariant, key);
    }
    return newVid;
}

unsigned int __fastcall snd_KeyOnSoundMacro_58E3C4(int packedDesc, uint16_t rootId, uint8_t key,
                                                   uint8_t volume, uint8_t pan, uint8_t midiChan,
                                                   uint8_t midiSet, uint16_t startStep,
                                                   uint8_t ccOverrideIdx, uint8_t allocateVid,
                                                   uint8_t vGroup) {
    uint16_t macroId;
    snd_SoundMacroOp_t *program;
    uint8_t priority;
    uint8_t maxVoices;
    int channelIdx;

    priority = SND_BYTE1(packedDesc);
    maxVoices = (uint8_t)packedDesc;
    macroId = SND_HIWORD(packedDesc);
    program = snd_FindProgram_58D53C(SND_HIWORD(packedDesc));
    if (!program) {
        return 0xFFFFFFFFu;
    }
    channelIdx = snd_PickVictimVoice_58DB01(priority, maxVoices, rootId, (key & 0x80) != 0);
    if (channelIdx == -1) {
        return 0xFFFFFFFFu;
    }
    snd_DetachVoice_58D82C(&snd_Voices_7D1F80[channelIdx]);
    snd_Voices_7D1F80[channelIdx].flags = (snd_Voices_7D1F80[channelIdx].flags & 0x10) | 2;
    if (snd_ChanIface_IsActive_598587((uint8_t)channelIdx)) {
        snd_Voices_7D1F80[channelIdx].flags |= 1;
    }
    snd_Voices_7D1F80[channelIdx].waitTimer = 0;
    if ((key & 0x80) != 0) {
        snd_Voices_7D1F80[channelIdx].streamFlag = 1;
        key &= 0x7Fu;
        snd_VoiceCcReset_58BCD5((uint8_t)channelIdx, 0xFFu);
        snd_Voices_7D1F80[channelIdx].midiChan = (uint8_t)channelIdx;
        snd_Voices_7D1F80[channelIdx].midiVariant = 0xFF;
    } else {
        snd_Voices_7D1F80[channelIdx].streamFlag = 0;
        snd_Voices_7D1F80[channelIdx].midiChan = midiChan;
        snd_Voices_7D1F80[channelIdx].midiVariant = midiSet;
    }
    snd_Voices_7D1F80[channelIdx].priority = priority;
    snd_Voices_7D1F80[channelIdx].macroId16 = (int16_t)macroId;
    snd_Voices_7D1F80[channelIdx].rootObjectId = rootId;
    snd_Voices_7D1F80[channelIdx].age = 0xEA600000u;
    snd_Voices_7D1F80[channelIdx].ageCountSpeed = 16;
    snd_Voices_7D1F80[channelIdx].programBase = program;
    snd_Voices_7D1F80[channelIdx].programPC = &program[startStep];
    snd_Voices_7D1F80[channelIdx].keyOnNote = key;
    snd_Voices_7D1F80[channelIdx].currentNote = key;
    snd_Voices_7D1F80[channelIdx].detune = 0;
    snd_Voices_7D1F80[channelIdx].velocity = volume;
    snd_Voices_7D1F80[channelIdx].startPan = pan;
    snd_Voices_7D1F80[channelIdx].pendingCcOverrideIdx = ccOverrideIdx;
    snd_Voices_7D1F80[channelIdx].returnBase = 0;
    snd_Voices_7D1F80[channelIdx].childHandle = -1;
    snd_Voices_7D1F80[channelIdx].parentHandle = -1;
    snd_Voices_7D1F80[channelIdx].pendingVolumeGroup = vGroup;
    snd_Voices_7D1F80[channelIdx].vidHandle =
        (unsigned int)channelIdx | ((unsigned int)key << 8) | ((unsigned int)macroId << 16);
    if (allocateVid) {
        return snd_AssignNewVid_58D978(&snd_Voices_7D1F80[channelIdx]);
    }
    return snd_Voices_7D1F80[channelIdx].vidHandle;
}

/** @brief Key on every SoundMacro entry of a layer that covers the key, chained under one vid. */
static unsigned int __fastcall snd_KeyOnLayer_58E6F4(int packedDesc, uint16_t rootId, uint8_t key,
                                                     uint8_t volume, uint8_t pan, uint8_t midiChan,
                                                     uint8_t midiSet, uint16_t startStep,
                                                     int16_t ccOverrideIdx, uint8_t vGroup) {
    int prioClamped;
    int panHi;
    int panClamped;
    int keyClamped;
    uint16_t origDesc;
    uint16_t entryCount = 0;
    unsigned int lastHandle = 0;
    snd_LayerEntry *layers;
    int newKey;
    int i;
    unsigned int firstVid;
    unsigned int handle;
    int childDesc;
    int prio;
    uint8_t layerVolume;
    unsigned int restarted;
    int layerPan;

    origDesc = (uint16_t)packedDesc;
    firstVid = 0xFFFFFFFFu;
    layers = snd_FindLayer_58D77F(SND_HIWORD(packedDesc), &entryCount);
    if (layers) {
        for (i = 0; i < entryCount; ++i) {
            if (layers[i].childMacroId != 0xFFFF && layers[i].keyLow <= (key & 0x7F) &&
                layers[i].keyHigh >= (key & 0x7F)) {
                newKey = layers[i].keyTranspose + (key & 0x7F);
                if (newKey <= 127) {
                    keyClamped = newKey < 0 ? 0 : newKey;
                } else {
                    keyClamped = 127;
                }
                newKey = keyClamped;
                restarted = snd_RestartChannelNote_58E100((uint8_t)keyClamped, midiChan, midiSet);
                if (restarted != 0xFFFFFFFFu) {
                    return restarted;
                }
                if ((layers[i].pan & 0x80) != 0)
                {
                    layerPan = 128;
                }
                else
                {
                    layerPan = layers[i].pan - 64;
                    layerPan += pan;
                    if (layerPan >= 0) {
                        if (layerPan <= 127) {
                            panHi = layerPan;
                        } else {
                            panHi = 127;
                        }
                        panClamped = panHi;
                    } else {
                        panClamped = 0;
                    }
                    layerPan = panClamped;
                }
                layerVolume = (uint8_t)(layers[i].volume * volume / 127);
                /* Layer entry +6 (s16) is the priority offset. */
                prio = layers[i].priorityOffset + SND_BYTE1(origDesc);
                if (prio <= 255) {
                    prioClamped = prio < 0 ? 0 : prio;
                } else {
                    prioClamped = 255;
                }
                prio = prioClamped;
                childDesc = (prioClamped << 8) | (uint8_t)origDesc;
                childDesc |= layers[i].childMacroId << 16;
                if ((layers[i].childMacroId & 0xC000) == 0) {
                    if (firstVid == 0xFFFFFFFFu) {
                        lastHandle = snd_KeyOnSoundMacro_58E3C4(
                            childDesc, rootId, (uint8_t)((key & 0x80) | newKey), layerVolume,
                            (uint8_t)layerPan, midiChan, midiSet, startStep, (uint8_t)ccOverrideIdx,
                            0, vGroup);
                        if (lastHandle != 0xFFFFFFFFu) {
                            firstVid = snd_AssignNewVid_58D978(&snd_Voices_7D1F80[(uint8_t)lastHandle]);
                        }
                    } else {
                        handle = snd_KeyOnSoundMacro_58E3C4(
                            childDesc, rootId, (uint8_t)((key & 0x80) | newKey), layerVolume,
                            (uint8_t)layerPan, midiChan, midiSet, startStep, (uint8_t)ccOverrideIdx,
                            0, vGroup);
                        if (handle != 0xFFFFFFFFu) {
                            snd_Voices_7D1F80[(uint8_t)lastHandle].childHandle = (int)handle;
                            snd_Voices_7D1F80[(uint8_t)handle].parentHandle = (int)lastHandle;
                            lastHandle = handle;
                        }
                    }
                }
            }
        }
    }
    return firstVid;
}

int __fastcall snd_KeyOnRouter_58EA44(int packedDesc, uint8_t key, uint8_t volume, uint8_t pan,
                                      uint8_t midiChan, uint8_t midiSet, uint16_t startStep,
                                      int16_t ccOverrideIdx, uint8_t vGroup,
                                      int16_t priorityOffset) {
    int descNoPrio;
    int childPrioClamped;
    uint8_t newKey;
    int tag;
    int prioHi;
    int prio;
    int desc;
    int childDesc;
    uint8_t keyIdx;
    uint16_t objectId;
    int keySum;
    unsigned int restartedDirect;
    unsigned int restarted;
    int prioSum;
    int childPrioSum;
    snd_KeymapEntry *keymapEntry;
    int panSum;
    uint8_t keymapPan;

    objectId = SND_HIWORD(packedDesc);
    prioSum = priorityOffset + SND_BYTE1(packedDesc);
    if (prioSum >= 0) {
        if (prioSum <= 255) {
            prioHi = priorityOffset + SND_BYTE1(packedDesc);
        } else {
            prioHi = 255;
        }
        prio = prioHi;
    } else {
        prio = 0;
    }
    descNoPrio = packedDesc & ~0x0000FF00;
    desc = (prio << 8) | descNoPrio;
    tag = SND_HIWORD(packedDesc) & 0xC000;
    if ((packedDesc & 0xC0000000) != 0) {
        if (tag != 0x4000) {
            if (tag == 0x8000) {
                return (int)snd_KeyOnLayer_58E6F4(desc, SND_HIWORD(desc), key, volume, pan,
                                                  midiChan, midiSet, startStep, ccOverrideIdx,
                                                  vGroup);
            }
            return -1;
        }
        keymapEntry = snd_FindKeymap_58D717(SND_HIWORD(packedDesc));
        if (!keymapEntry) {
            return -1;
        }
        keyIdx = key & 0x7F;
        if (keymapEntry[key & 0x7F].objectId == 0xFFFF)
        {
            return -1;
        }
        if ((keymapEntry[keyIdx].pan & 0x80) != 0)
        {
            keymapPan = 0x80;
        }
        else
        {
            /* The pan value is read with the unmasked key (0x58EB98). */
            panSum = pan + keymapEntry[key].pan - 64;
            if (panSum >= 0) {
                if (panSum <= 127) {
                    keymapPan = (uint8_t)(pan + keymapEntry[key].pan - 64);
                } else {
                    keymapPan = 127;
                }
            } else {
                keymapPan = 0;
            }
        }
        keySum = keymapEntry[keyIdx].keyTranspose + (key & 0x7F);
        if (keySum <= 127) {
            newKey = (uint8_t)(keySum < 0 ? 0 : keySum);
        } else {
            newKey = 127;
        }
        /* Keymap entry +4 (s16) is the priority offset. */
        childPrioSum = keymapEntry[keyIdx].priorityOffset + prio;
        if (childPrioSum <= 255) {
            childPrioClamped = childPrioSum < 0 ? 0 : childPrioSum;
        } else {
            childPrioClamped = 255;
        }
        childDesc = (keymapEntry[keyIdx].objectId << 16) | (childPrioClamped << 8) | (uint8_t)desc;
        if ((keymapEntry[keyIdx].objectId & 0xC000) != 0)
        {
            return (int)snd_KeyOnLayer_58E6F4(childDesc, objectId, (uint8_t)((key & 0x80) | newKey),
                                              volume, keymapPan, midiChan, midiSet, startStep,
                                              ccOverrideIdx, vGroup);
        }
        restarted = snd_RestartChannelNote_58E100(newKey, midiChan, midiSet);
        if (restarted == 0xFFFFFFFFu) {
            return (int)snd_KeyOnSoundMacro_58E3C4(childDesc, objectId,
                                                   (uint8_t)((key & 0x80) | newKey), volume,
                                                   keymapPan, midiChan, midiSet, startStep,
                                                   (uint8_t)ccOverrideIdx, 1u, vGroup);
        }
        return (int)restarted;
    }
    restartedDirect = snd_RestartChannelNote_58E100(key, midiChan, midiSet);
    if (restartedDirect == 0xFFFFFFFFu) {
        return (int)snd_KeyOnSoundMacro_58E3C4(desc, SND_HIWORD(desc), key, volume, pan, midiChan,
                                               midiSet, startStep, (uint8_t)ccOverrideIdx, 1u,
                                               vGroup);
    }
    return (int)restartedDirect;
}

int __fastcall snd_KeyOnPage_58ED9E(int16_t fxId, uint8_t volume, uint8_t pan) {
    snd_SongPageRecord *fxEntry;
    int status = -1;

    fxEntry = snd_FindSongPage_58D7F9((uint16_t)fxId);
    if (fxEntry) {
        if (volume == 255) {
            volume = fxEntry->defVolume;
        }
        if (pan == 255) {
            pan = fxEntry->defPan;
        }
        return snd_KeyOnRouter_58EA44(fxEntry->maxVoices | (fxEntry->priority << 8) |
                                          (int)((unsigned int)(uint16_t)fxEntry->macroId << 16),
                                      (uint8_t)(fxEntry->key | 0x80), volume, pan, 0xFFu, 0xFFu, 0,
                                      255, fxEntry->volGroup, 0);
    }
    return status;
}

int __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_KeyOnPage_58ED9E(fxId, volume, pan);
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_ValidateVid_58EE9C(unsigned int vid) {
    if (snd_FindVoiceVid_58DA8C(vid) == -1) {
        return -1;
    }
    return (int)vid;
}

void __fastcall snd_SetSongPageProgram_58EEBC(int16_t fxId, uint8_t vGroup) {
    snd_SongPageRecord *fxEntry;

    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        fxEntry = snd_FindSongPage_58D7F9((uint16_t)fxId);
        if (fxEntry) {
            if (vGroup == 254) {
                fxEntry->volGroup = 31;
            } else {
                fxEntry->volGroup = vGroup;
                snd_CcRampSetState_593758(vGroup, 3);
            }
        }
        snd_UnlockMixer_59855B();
    }
}

/*
 * The CC broadcasters walk the vid chain from snd_FindVoiceVid_58DA8C(vid)
 * along childHandle and stop at -1 or at the first voice whose vidHandle no
 * longer equals the link. The CC variant is midiVariant while the start is
 * pending (flags & 2), else keygroupVariant. Each returns 0 if any voice was
 * written, else -1.
 */

int __fastcall snd_BroadcastPedalLocked_58EF1F(unsigned int vidHandle, char pedal7) {
    unsigned int handle;
    int status = -1;

    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
        while (handle != 0xFFFFFFFFu) {
            if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
                snd_UnlockMixer_59855B();
                return status;
            }
            if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
                snd_VoiceCcWrite_58BB0F(0x40u, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].midiVariant, pedal7);
            } else {
                snd_VoiceCcWrite_58BB0F(0x40u, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant, pedal7);
            }
            handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
            status = 0;
        }
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastPan_58F005(unsigned int vidHandle, char pan7) {
    unsigned int handle;
    int status = -1;

    handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
    while (handle != 0xFFFFFFFFu) {
        if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
            return status;
        }
        if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
            snd_VoiceCcWrite_58BB0F(0xAu, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant, pan7);
        } else {
            snd_VoiceCcWrite_58BB0F(0xAu, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant, pan7);
        }
        handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
        status = 0;
    }
    return status;
}

int __fastcall snd_BroadcastPanLocked_58F0CC(unsigned int vidHandle, char pan7) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_BroadcastPan_58F005(vidHandle, pan7);
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastSurround_58F109(unsigned int vidHandle, char value7) {
    unsigned int handle;
    int status = -1;

    handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
    while (handle != 0xFFFFFFFFu) {
        if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
            return status;
        }
        if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
            snd_VoiceCcWrite_58BB0F(0x83u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant, value7);
        } else {
            snd_VoiceCcWrite_58BB0F(0x83u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant, value7);
        }
        handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
        status = 0;
    }
    return status;
}

int __fastcall snd_BroadcastSurroundLocked_58F1D0(unsigned int vidHandle, char span7) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_BroadcastSurround_58F109(vidHandle, span7);
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastDoppler14_58F20D(unsigned int vidHandle, uint16_t doppler14) {
    unsigned int handle;
    int status = -1;

    handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
    while (handle != 0xFFFFFFFFu) {
        if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
            return status;
        }
        if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
            snd_VoiceCcWrite_58BB0F(0x84u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant,
                                    (char)(doppler14 >> 7));
            snd_VoiceCcWrite_58BB0F(0x85u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant,
                                    (char)(doppler14 & 0x7F));
        } else {
            snd_VoiceCcWrite_58BB0F(0x84u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant,
                                    (char)(doppler14 >> 7));
            snd_VoiceCcWrite_58BB0F(0x85u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant,
                                    (char)(doppler14 & 0x7F));
        }
        handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
        status = 0;
    }
    return status;
}

int __fastcall snd_BroadcastDoppler14Locked_58F338(unsigned int vidHandle, uint16_t doppler14) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_BroadcastDoppler14_58F20D(vidHandle, doppler14);
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastPitchWheel14_58F375(unsigned int vidHandle, uint16_t pitch14) {
    unsigned int handle;
    int status = -1;

    handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
    while (handle != 0xFFFFFFFFu) {
        if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
            return status;
        }
        if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
            snd_VoiceCcWrite_58BB0F(0x80u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant,
                                    (char)(pitch14 >> 7));
            snd_VoiceCcWrite_58BB0F(0x81u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant,
                                    (char)(pitch14 & 0x7F));
        } else {
            snd_VoiceCcWrite_58BB0F(0x80u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant,
                                    (char)(pitch14 >> 7));
            snd_VoiceCcWrite_58BB0F(0x81u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant,
                                    (char)(pitch14 & 0x7F));
        }
        handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
        status = 0;
    }
    return status;
}

int __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(unsigned int vidHandle, uint16_t pitch14) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_BroadcastPitchWheel14_58F375(vidHandle, pitch14);
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastModulationLocked_58F4DD(unsigned int vidHandle, char mod7) {
    unsigned int handle;
    int status = -1;

    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
        while (handle != 0xFFFFFFFFu) {
            if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
                snd_UnlockMixer_59855B();
                return status;
            }
            if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
                snd_VoiceCcWrite_58BB0F(1u, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].midiVariant, mod7);
                snd_VoiceCcWrite_58BB0F(0x21u, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].midiVariant, 0);
            } else {
                snd_VoiceCcWrite_58BB0F(1u, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant, mod7);
                snd_VoiceCcWrite_58BB0F(0x21u, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant, 0);
            }
            handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
            status = 0;
        }
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastVolume_58F5FF(unsigned int vidHandle, char vol7) {
    unsigned int handle;
    int status = -1;

    handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
    while (handle != 0xFFFFFFFFu) {
        if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
            return status;
        }
        if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
            snd_VoiceCcWrite_58BB0F(7u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].midiVariant, vol7);
        } else {
            snd_VoiceCcWrite_58BB0F(7u, (uint8_t)handle,
                                    snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant, vol7);
        }
        handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
        status = 0;
    }
    return status;
}

int __fastcall snd_BroadcastVolumeLocked_58F6C6(unsigned int vidHandle, char vol7) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_BroadcastVolume_58F5FF(vidHandle, vol7);
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastReverbLocked_58F703(unsigned int vidHandle, char reverb7) {
    unsigned int handle;
    int status = -1;

    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle);
        while (handle != 0xFFFFFFFFu) {
            if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle != handle) {
                snd_UnlockMixer_59855B();
                return status;
            }
            if ((snd_Voices_7D1F80[(uint8_t)handle].flags & 2) != 0) {
                snd_VoiceCcWrite_58BB0F(0x5Bu, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].midiVariant, reverb7);
            } else {
                snd_VoiceCcWrite_58BB0F(0x5Bu, (uint8_t)handle,
                                        snd_Voices_7D1F80[(uint8_t)handle].keygroupVariant,
                                        reverb7);
            }
            handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle;
            status = 0;
        }
        snd_UnlockMixer_59855B();
    }
    return status;
}

int __fastcall snd_BroadcastKeyOff_58F7E9(unsigned int vidHandle) {
    unsigned int handle;
    int status = -1;
    if (snd_Initialized_6E1940) {
        for (handle = (unsigned int)snd_FindVoiceVid_58DA8C(vidHandle); handle != 0xFFFFFFFFu;
             handle = (unsigned int)snd_Voices_7D1F80[(uint8_t)handle].childHandle) {
            if (snd_Voices_7D1F80[(uint8_t)handle].vidHandle == handle) {
                snd_Voices_7D1F80[(uint8_t)handle].flags |= 8u;
                status = 0;
            }
        }
    }
    return status;
}

int __fastcall snd_BroadcastKeyOffLocked_58F878(unsigned int vidHandle) {
    int status = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        status = snd_BroadcastKeyOff_58F7E9(vidHandle);
        snd_UnlockMixer_59855B();
    }
    return status;
}
