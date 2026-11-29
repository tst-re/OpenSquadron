/**
 * @file snd_sequencer.c
 * @brief Per-mix-buffer .SNG sequencer: tempo / track / note / pitch-bend /
 *        mod-wheel event dispatch, the voice-state node pool and the
 *        page-pool / page-id / loaded-instrument resets.
 *
 * snd_MixChannels_5953E5 is the per-buffer entry: for every active song
 * page it advances the master MIDI clock, walks each of the 64 tracks'
 * region lists and channels' event streams in 16.16 tick time, and fires
 * note-on (snd_KeyOnRouter_58EA44) / note-off (snd_BroadcastKeyOff_58F7E9)
 * through the VM + mixer pipeline. A page with no remaining events
 * deactivates itself.
 *
 * Address cluster 0x5953E5..0x596A6D.
 *
 * Original source file: snd.c (binary).
 */

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "snd/snd.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

extern int snd_TicksPerBuffer_7CCBCC;

int16_t snd_LoadedInstrumentCount_7C3BC0;

uint8_t snd_ActivePageFadeOut_7CB3A0;

unsigned int snd_ActivePageVariant_7CB3A4;

snd_VoiceStateNode snd_VoiceStateNodePool_7CB3C0[256];

snd_SongPage *snd_ActivePageBase_7CCBC0;

void snd_MixChannels_5953E5(void) {
    char trackLive;
    unsigned int slot;
    char noteOffLive;
    char noteLive;

    if (snd_TicksPerBuffer_7CCBCC) {
        for (slot = 0; slot < 8; ++slot) {
            if (snd_SongPagePool_7C3BE0[slot].pageActive) {
                snd_ActivePageBase_7CCBC0 = &snd_SongPagePool_7C3BE0[slot];
                snd_ActivePageVariant_7CB3A4 = slot;
                snd_ActivePageFadeOut_7CB3A0 =
                    (uint8_t)snd_CcRampIsFadingOut_593477(snd_SongPagePool_7C3BE0[slot].volGroup);
                snd_SeqStepTempoEvents_596845();
                snd_SeqRecomputeTempoDelta_5967B2();
                snd_SeqAdvanceMasterClock_5968D4();
                trackLive = snd_SeqStepTrackEvents_5962D3();
                noteLive = snd_SeqStepNoteEvents_5955AF();
                snd_SeqStepPitchBendEvents_595CA9();
                snd_SeqStepModWheelEvents_595FCC();
                snd_SeqAdvanceChannelClocks_595AA7();
                noteOffLive = snd_SeqStepNoteOffs_595B50();
                snd_SeqGcInvalidVids_5954EC();
                if (!trackLive && !noteLive && !noteOffLive) {
                    snd_SongPagePool_7C3BE0[slot].pageActive = 0;
                    snd_SongPagePool_7C3BE0[slot].slotFree = 1;
                }
            }
        }
    }
}

void snd_SeqGcInvalidVids_5954EC(void) {
    snd_VoiceStateNode *node, *next;
    for (node = snd_ActivePageBase_7CCBC0->invalidVidNodeListHead; node; node = next) {
        next = node->next;
        if (snd_ValidateVid_58EE9C(node->vidHandle) == -1) {
            snd_SeqMoveNodeToFreeList_595534(node);
        }
    }
}

void __fastcall snd_SeqMoveNodeToFreeList_595534(snd_VoiceStateNode *node) {
    if (node->next) {
        node->next->prev = node->prev;
    }
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        snd_ActivePageBase_7CCBC0->invalidVidNodeListHead = node->next;
    }
    node->next = snd_VoiceStateFreeList_7C3BC4;
    if (snd_VoiceStateFreeList_7C3BC4) {
        snd_VoiceStateFreeList_7C3BC4->prev = node;
    }
    node->prev = 0;
    snd_VoiceStateFreeList_7C3BC4 = node;
}

char snd_SeqStepNoteEvents_5955AF(void) {
    snd_SongPage *page = snd_ActivePageBase_7CCBC0;
    char anyStream = 0;
    int chan;

    for (chan = 0; chan < 64; ++chan) {
        if (page->channels[chan].noteStream) {
            anyStream = 1;
        }
        while (page->channels[chan].noteStream &&
               *(const uint32_t *)page->channels[chan].noteStream <=
                   page->tempoDeltaHalf + page->channels[chan].clockTick) {
            const char *stream = (const char *)page->channels[chan].noteStream;
            unsigned int cmd0 = *(const uint8_t *)(stream + 6);
            int cmd1 = *(const uint8_t *)(stream + 7);
            uint8_t midiChan = page->channels[chan].midiChan;

            if (cmd0 == 255 && cmd1 == 255) {
                page->channels[chan].noteStream = 0;
            } else {
                if ((cmd0 & 0x80) != 0x80 || *(const uint8_t *)(stream + 7)) {
                    if ((cmd0 & 0x80) == 0x80 && cmd1 == 1) {
                        snd_SeqApplyProgramChange_595A82((uint8_t)(cmd0 & 0x7F), midiChan);
                    } else if ((cmd0 & 0x80) == 0x80 && (cmd1 & 0x80) == 0x80) {
                        if ((cmd1 & 0x7F) == 0x68) {
                            if (page->syncTransitionPending) {
                                snd_PageCrossFade_594FA9(&page->stagedTransition, page->deferredOutHandle, 1);
                                page->syncTransitionPending = 0;
                            }
                        } else {
                            snd_VoiceCcWrite_58BB0F((uint8_t)(cmd1 & 0x7F), midiChan,
                                                    (uint8_t)snd_ActivePageVariant_7CB3A4,
                                                    (char)(cmd0 & 0x7F));
                        }
                    } else {
                        int trackIdx = page->channels[chan].trackIdx;
                        unsigned int mask = (trackIdx < 32) ? page->trackMuteLo : page->trackMuteHi;
                        if (((1u << (trackIdx & 0x1F)) & mask) != 0) {
                            unsigned int chanDesc = page->midiChanDescriptors[midiChan];
                            if (chanDesc != 0xFFFFFFFFu) {
                                int noteSum = page->channels[chan].noteTranspose + (int)cmd0;
                                uint8_t keyNote;
                                char keyVelocity;
                                int velSum;
                                snd_VoiceStateNode *node;

                                if (noteSum <= 127) {
                                    keyNote = (uint8_t)(noteSum < 0 ? 0 : noteSum);
                                } else {
                                    keyNote = 127;
                                }
                                velSum = page->channels[chan].velTranspose + cmd1;
                                if (velSum <= 127) {
                                    keyVelocity = (char)(velSum < 0 ? 0 : velSum);
                                } else {
                                    keyVelocity = 127;
                                }
                                node = snd_SeqAllocVoiceNode_59598D();
                                if (node) {
                                    /* Last argument: -1 while the page volume
                                     * group is fading out, else 0. */
                                    int vid = snd_KeyOnRouter_58EA44(
                                        (int)chanDesc, keyNote, (uint8_t)keyVelocity, 0x40u, midiChan,
                                        (uint8_t)snd_ActivePageVariant_7CB3A4, 0,
                                        (int16_t)(uint8_t)trackIdx, page->trackVolGroup[trackIdx],
                                        (int16_t)-(snd_ActivePageFadeOut_7CB3A0 != 0));
                                    if (vid == -1) {
                                        snd_SeqFreeVoiceNode_595A07(node);
                                    } else {
                                        node->vidHandle = (unsigned int)vid;
                                        node->noteEndTime =
                                            *((const uint16_t *)page->channels[chan].noteStream + 2) +
                                            *(const uint32_t *)page->channels[chan].noteStream;
                                        node->timingAccumLo = page->channels[chan].clockFrac;
                                        node->timingAccumHi = page->channels[chan].clockTick;
                                    }
                                }
                            }
                        }
                    }
                } else {
                    snd_PageWriteChannelDesc_5944BC(page, (uint8_t)(cmd0 & 0x7F), midiChan);
                }
                page->channels[chan].noteStream = (const char *)page->channels[chan].noteStream + 8;
            }
        }
    }
    return anyStream;
}

snd_VoiceStateNode *snd_SeqAllocVoiceNode_59598D(void) {
    snd_VoiceStateNode *node = snd_VoiceStateFreeList_7C3BC4;
    if (snd_VoiceStateFreeList_7C3BC4) {
        snd_VoiceStateFreeList_7C3BC4 = snd_VoiceStateFreeList_7C3BC4->next;
        if (snd_VoiceStateFreeList_7C3BC4) {
            snd_VoiceStateFreeList_7C3BC4->prev = 0;
        }
        node->prev = 0;
        node->next = snd_ActivePageBase_7CCBC0->voiceNodeListHead;
        if (node->next) {
            snd_ActivePageBase_7CCBC0->voiceNodeListHead->prev = node;
        }
        snd_ActivePageBase_7CCBC0->voiceNodeListHead = node;
    }
    return node;
}

void __fastcall snd_SeqFreeVoiceNode_595A07(snd_VoiceStateNode *node) {
    if (node->next) {
        node->next->prev = node->prev;
    }
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        snd_ActivePageBase_7CCBC0->voiceNodeListHead = node->next;
    }
    node->next = snd_VoiceStateFreeList_7C3BC4;
    if (snd_VoiceStateFreeList_7C3BC4) {
        snd_VoiceStateFreeList_7C3BC4->prev = node;
    }
    node->prev = 0;
    snd_VoiceStateFreeList_7C3BC4 = node;
}

void __fastcall snd_SeqApplyProgramChange_595A82(uint8_t program, uint8_t channel) {
    snd_VoiceCcWrite_58BB0F(0x82u, channel, (uint8_t)snd_ActivePageVariant_7CB3A4, (char)program);
}

void snd_SeqAdvanceChannelClocks_595AA7(void) {
    snd_SongPage *page = snd_ActivePageBase_7CCBC0;
    int chan;
    for (chan = 0; chan < 64; ++chan) {
        int fracSum = (int)(page->tempoDeltaLo + page->channels[chan].clockFrac);
        page->channels[chan].clockFrac = (uint16_t)fracSum;
        page->channels[chan].clockTick += page->tempoDeltaHi + (fracSum >> 16);
    }
}

char snd_SeqStepNoteOffs_595B50(void) {
    snd_SongPage *page = snd_ActivePageBase_7CCBC0;
    snd_VoiceStateNode *node, *next;

    if (!page->voiceNodeListHead) {
        return 0;
    }
    for (node = page->voiceNodeListHead; node; node = next) {
        next = node->next;
        if ((int)(page->tempoDeltaHalf + node->timingAccumHi) < (int)node->noteEndTime) {
            int fracSum = (int)(page->tempoDeltaLo + node->timingAccumLo);
            node->timingAccumLo = (uint16_t)fracSum;
            node->timingAccumHi += page->tempoDeltaHi + (fracSum >> 16);
        } else {
            snd_BroadcastKeyOff_58F7E9(node->vidHandle);
            snd_SeqMoveNodeToInvalid_595C1C(node);
        }
    }
    return 1;
}

void __fastcall snd_SeqMoveNodeToInvalid_595C1C(snd_VoiceStateNode *node) {
    if (node->next) {
        node->next->prev = node->prev;
    }
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        snd_ActivePageBase_7CCBC0->voiceNodeListHead = node->next;
    }
    node->next = snd_ActivePageBase_7CCBC0->invalidVidNodeListHead;
    if (node->next) {
        snd_ActivePageBase_7CCBC0->invalidVidNodeListHead->prev = node;
    }
    node->prev = 0;
    snd_ActivePageBase_7CCBC0->invalidVidNodeListHead = node;
}

void snd_SeqStepPitchBendEvents_595CA9(void) {
    snd_SongPage *page = snd_ActivePageBase_7CCBC0;
    int chan;

    for (chan = 0; chan < 64; ++chan) {
        if (page->channels[chan].pitchBendStream) {
            char caughtUp = 0;
            do {
                uint8_t b0 = *(const uint8_t *)page->channels[chan].pitchBendStream;
                uint8_t b1 = *((const uint8_t *)page->channels[chan].pitchBendStream + 1);
                if (b0 != 128 || b1) {
                    uint16_t delta;
                    int deltaLen;
                    unsigned int eventTime;
                    if ((b0 & 0x80) != 0) {
                        delta = (uint16_t)(b1 | ((b0 & 0x7F) << 8));
                        deltaLen = 2;
                    } else {
                        delta = b0;
                        deltaLen = 1;
                    }
                    eventTime = delta + page->channels[chan].pitchBendTime;
                    if (page->tempoDeltaHalf + page->channels[chan].clockTick < eventTime) {
                        caughtUp = 1;
                    } else {
                        char valueLead;
                        int16_t valueDelta;
                        page->channels[chan].pitchBendStream =
                            (const char *)page->channels[chan].pitchBendStream + deltaLen;
                        page->channels[chan].pitchBendTime = eventTime;
                        valueLead = *(const char *)page->channels[chan].pitchBendStream;
                        if (valueLead < 0) {
                            valueDelta =
                                (int16_t)(2 * (*((const uint8_t *)page->channels[chan].pitchBendStream + 1) |
                                               ((valueLead & 0x7F) << 8))) >>
                                1;
                            page->channels[chan].pitchBendStream =
                                (const char *)page->channels[chan].pitchBendStream + 2;
                        } else {
                            valueDelta = (int16_t)(valueLead << 9) >> 9;
                            page->channels[chan].pitchBendStream =
                                (const char *)page->channels[chan].pitchBendStream + 1;
                        }
                        page->channels[chan].pitchBendValue += valueDelta;
                        snd_VoiceCcWrite_58BB0F(0x80u, page->channels[chan].midiChan,
                                                (uint8_t)snd_ActivePageVariant_7CB3A4,
                                                (char)((int)page->channels[chan].pitchBendValue >> 7));
                        snd_VoiceCcWrite_58BB0F(0x81u, page->channels[chan].midiChan,
                                                (uint8_t)snd_ActivePageVariant_7CB3A4,
                                                (char)(page->channels[chan].pitchBendValue & 0x7F));
                    }
                } else {
                    page->channels[chan].pitchBendStream = 0;
                    caughtUp = 1;
                }
            } while (!caughtUp);
        }
    }
}

void snd_SeqStepModWheelEvents_595FCC(void) {
    snd_SongPage *page = snd_ActivePageBase_7CCBC0;
    int chan;

    for (chan = 0; chan < 64; ++chan) {
        if (page->channels[chan].modWheelStream) {
            char caughtUp = 0;
            do {
                uint8_t b0 = *(const uint8_t *)page->channels[chan].modWheelStream;
                uint8_t b1 = *((const uint8_t *)page->channels[chan].modWheelStream + 1);
                if (b0 != 128 || b1) {
                    uint16_t delta;
                    int deltaLen;
                    unsigned int eventTime;
                    if ((b0 & 0x80) != 0) {
                        delta = (uint16_t)(b1 | ((b0 & 0x7F) << 8));
                        deltaLen = 2;
                    } else {
                        delta = b0;
                        deltaLen = 1;
                    }
                    eventTime = delta + page->channels[chan].modWheelTime;
                    if (page->tempoDeltaHalf + page->channels[chan].clockTick < eventTime) {
                        caughtUp = 1;
                    } else {
                        char valueLead;
                        int16_t valueDelta;
                        const char *nextCursor;
                        page->channels[chan].modWheelStream =
                            (const char *)page->channels[chan].modWheelStream + deltaLen;
                        page->channels[chan].modWheelTime = eventTime;
                        valueLead = *(const char *)page->channels[chan].modWheelStream;
                        if (valueLead < 0) {
                            valueDelta =
                                (int16_t)(2 * (*((const uint8_t *)page->channels[chan].modWheelStream + 1) |
                                               ((valueLead & 0x7F) << 8))) >>
                                1;
                            nextCursor = (const char *)page->channels[chan].modWheelStream + 2;
                        } else {
                            valueDelta = valueLead;
                            nextCursor = (const char *)page->channels[chan].modWheelStream + 1;
                        }
                        page->channels[chan].modWheelStream = nextCursor;
                        page->channels[chan].modWheelValue += valueDelta;
                        snd_VoiceCcWrite_58BB0F(1u, page->channels[chan].midiChan,
                                                (uint8_t)snd_ActivePageVariant_7CB3A4,
                                                (char)((int)page->channels[chan].modWheelValue >> 7));
                        snd_VoiceCcWrite_58BB0F(0x21u, page->channels[chan].midiChan,
                                                (uint8_t)snd_ActivePageVariant_7CB3A4,
                                                (char)(page->channels[chan].modWheelValue & 0x7F));
                    }
                } else {
                    page->channels[chan].modWheelStream = 0;
                    caughtUp = 1;
                }
            } while (!caughtUp);
        }
    }
}

char snd_SeqStepTrackEvents_5962D3(void) {
    snd_SongPage *page = snd_ActivePageBase_7CCBC0;
    const uint32_t *songHeader = (const uint32_t *)page->audioGroupBase;
    char firstLoop = 1;
    char anyLive = 0;
    int track;

    for (track = 0; track < 64; ++track) {
        if (page->tracks[track].recordCursor) {
            anyLive = 1;
            while (*(const uint32_t *)(uintptr_t)page->tracks[track].recordCursor <=
                   page->tempoDeltaHalf + page->tracks[track].clockTick) {
                const uint8_t *rec = (const uint8_t *)(uintptr_t)page->tracks[track].recordCursor;
                int regionIdx = *(const uint16_t *)(rec + 8);
                if (regionIdx == 65534) {
                    if (page->loopDisabled) {
                        page->tracks[track].recordCursor = 0;
                        goto next_track;
                    }
                    page->tracks[track].recordCursor =
                        12 * *(const uint16_t *)(rec + 10) + page->tracks[track].recordBase;
                    page->tracks[track].clockTick = songHeader[5];
                    page->tracks[track].clockFrac = 0;
                    if (firstLoop) {
                        snd_SeqRestartSection_59693B(songHeader[5]);
                        ++page->loopCount;
                        firstLoop = 0;
                    }
                } else if (regionIdx == 0xFFFF) {
                    page->tracks[track].recordCursor = 0;
                    goto next_track;
                } else {
                    const uint32_t *region =
                        (const uint32_t *)((const char *)songHeader +
                                           *(const uint32_t *)((const char *)songHeader + 4 * regionIdx +
                                                               songHeader[1]));
                    page->channels[track].clockTick = 0;
                    page->channels[track].clockFrac = 0;
                    page->channels[track].noteStream = region + 3;
                    if (region[1]) {
                        page->channels[track].pitchBendStream = (const char *)songHeader + region[1];
                    } else {
                        page->channels[track].pitchBendStream = 0;
                    }
                    page->channels[track].pitchBendTime = 0;
                    page->channels[track].pitchBendValue = 0x2000;
                    if (region[2]) {
                        page->channels[track].modWheelStream = (const char *)songHeader + region[2];
                    } else {
                        page->channels[track].modWheelStream = 0;
                    }
                    page->channels[track].modWheelTime = 0;
                    page->channels[track].modWheelValue = 0;
                    page->channels[track].midiChan = *((const uint8_t *)songHeader + songHeader[2] + track);
                    page->channels[track].velTranspose = (int8_t)rec[11];
                    page->channels[track].noteTranspose = (int8_t)rec[10];
                    page->channels[track].trackIdx = (uint8_t)track;
                    if (rec[4] != 255) {
                        snd_PageWriteChannelDesc_5944BC(page, rec[4], page->channels[track].midiChan);
                    }
                    if (rec[5] != 255) {
                        snd_SeqWriteVolume_59678D((char)rec[5], page->channels[track].midiChan);
                    }
                    page->tracks[track].recordCursor += 12;
                }
            }
            {
                unsigned int clockSum = page->tempoDeltaLo + page->tracks[track].clockFrac;
                page->tracks[track].clockFrac = (uint16_t)clockSum;
                page->tracks[track].clockTick += page->tempoDeltaHi + SND_HIWORD(clockSum);
            }
        }
    next_track:;
    }
    return anyLive;
}

void __fastcall snd_SeqWriteVolume_59678D(char volume7, uint8_t channel) {
    snd_VoiceCcWrite_58BB0F(7u, channel, (uint8_t)snd_ActivePageVariant_7CB3A4, volume7);
}

void snd_SeqRecomputeTempoDelta_5967B2(void) {
    uint32_t ticksPerBeat;
    int32_t ticksPerBufferQ16;
    uint32_t delta;

    ticksPerBeat = (uint32_t)(snd_ActivePageBase_7CCBC0->currentTempo * 0x600u) / 0xF0u;
    ticksPerBufferQ16 = (int32_t)((uint32_t)snd_TicksPerBuffer_7CCBCC << 16) / (int32_t)snd_MixFrequency_7DE90C;
    delta = ticksPerBeat * (uint32_t)ticksPerBufferQ16;
    delta = (delta * (uint32_t)snd_ActivePageBase_7CCBC0->speed) >> 8;
    snd_ActivePageBase_7CCBC0->tempoDeltaLo = delta & 0xFFFFu;
    snd_ActivePageBase_7CCBC0->tempoDeltaHi = delta >> 16;
    snd_ActivePageBase_7CCBC0->tempoDeltaHalf = (unsigned int)((int)snd_ActivePageBase_7CCBC0->tempoDeltaHi >> 1);
}

void snd_SeqStepTempoEvents_596845(void) {
    while (*(const uint32_t *)snd_ActivePageBase_7CCBC0->tempoEventStreamPtr != 0xFFFFFFFFu &&
           *(const uint32_t *)snd_ActivePageBase_7CCBC0->tempoEventStreamPtr <=
               snd_ActivePageBase_7CCBC0->tempoDeltaHalf + snd_ActivePageBase_7CCBC0->masterTickHi) {
        uint8_t variant = (uint8_t)snd_ActivePageVariant_7CB3A4;
        snd_ActivePageBase_7CCBC0->currentTempo =
            ((const uint32_t *)snd_ActivePageBase_7CCBC0->tempoEventStreamPtr)[1];
        snd_PublishTempoToMixer_58BA8F((int)snd_ActivePageBase_7CCBC0->currentTempo, variant);
        snd_ActivePageBase_7CCBC0->tempoEventStreamPtr =
            (const char *)snd_ActivePageBase_7CCBC0->tempoEventStreamPtr + 8;
    }
}

void snd_SeqAdvanceMasterClock_5968D4(void) {
    unsigned int fracSum = snd_ActivePageBase_7CCBC0->tempoDeltaLo + snd_ActivePageBase_7CCBC0->masterTickLo;
    snd_ActivePageBase_7CCBC0->masterTickLo = (uint16_t)fracSum;
    snd_ActivePageBase_7CCBC0->masterTickHi += snd_ActivePageBase_7CCBC0->tempoDeltaHi + SND_HIWORD(fracSum);
}

void __fastcall snd_SeqRestartSection_59693B(unsigned int loopStartTick) {
    snd_ActivePageBase_7CCBC0->tempoEventStreamPtr = snd_ActivePageBase_7CCBC0->rewindAnchor;
    snd_ActivePageBase_7CCBC0->masterTickHi = loopStartTick;
    snd_ActivePageBase_7CCBC0->masterTickLo = 0;
    snd_SeqStepTempoEvents_596845();
    snd_SeqRecomputeTempoDelta_5967B2();
}

void snd_SeqResetPagePool_596985(void) {
    unsigned int slot;
    for (slot = 0; slot < 8; ++slot) {
        snd_SongPagePool_7C3BE0[slot].pageActive = 0;
        snd_SongPagePool_7C3BE0[slot].slotFree = 1;
    }
    snd_InitVoiceStateNodePool_5969D1();
    snd_ResetPageIdCounter_596A46();
}

void snd_InitVoiceStateNodePool_5969D1(void) {
    snd_VoiceStateNode *prevNode = 0;
    int i;
    snd_VoiceStateFreeList_7C3BC4 = snd_VoiceStateNodePool_7CB3C0;
    for (i = 0; i < 256; ++i) {
        snd_VoiceStateNodePool_7CB3C0[i].prev = prevNode;
        if (prevNode) {
            prevNode->next = &snd_VoiceStateNodePool_7CB3C0[i];
        }
        prevNode = &snd_VoiceStateNodePool_7CB3C0[i];
    }
    prevNode->next = 0;
}

void snd_ResetPageIdCounter_596A46(void) {
    snd_NextPageId_6E1944 = 0;
}

void snd_ResetLoadedInstrumentCount_596A60(void) {
    snd_LoadedInstrumentCount_7C3BC0 = 0;
}
