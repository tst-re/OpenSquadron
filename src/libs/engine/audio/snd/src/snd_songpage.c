/**
 * @file snd_songpage.c
 * @brief Song-page runtime (MusyX sndSeq* API): activation, id allocation,
 *        per-channel descriptor / program map setup, stop / pause /
 *        continue / loop / speed / track-mute / volume control and the
 *        cross-fade dispatch.
 *
 * snd_PageActivate_593DE0 claims a pool slot and builds the runtime
 * snd_SongPage: the program -> descriptor reverse map, the initial
 * per-MIDI-channel 24-bit descriptors, the per-channel CC defaults and
 * volume-group ramps, and the tempo seed read from the .SNG header.
 *
 * Page handles carry the 31-bit page id; bit 31 marks a pending SYNC
 * cross-fade handle. snd_FindPageSlotByHandle_5946B1 returns the slot
 * index ORed with that bit. Where the original indexes the pool with such
 * a value without masking it, the multiply by sizeof(snd_SongPage)
 * (0xEF8, even) drops bit 31; this code masks the index explicitly.
 *
 * Address cluster 0x593DE0..0x5953E4.
 *
 * Original source file: snd.c (binary).
 */

#include <string.h>

#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

extern uint8_t snd_Initialized_6E1940;
void snd_LockMixer_598530(void);
void snd_UnlockMixer_59855B(void);

unsigned int snd_NextPageId_6E1944;

snd_VoiceStateNode *snd_VoiceStateFreeList_7C3BC4;

snd_SongPage snd_SongPagePool_7C3BE0[8];

unsigned int __fastcall snd_PageActivate_593DE0(const snd_AudioGroupChannelDesc *channelDescTable,
                                                const snd_AudioGroupChannelDesc *drumDescTable,
                                                snd_SongPageBlockRecord *songRecord, void *songData,
                                                snd_PageActivateOpts *optsBlock) {
    unsigned int result;
    uint8_t descIdx;
    const uint8_t *programMap;
    const snd_AudioGroupChannelDesc *descTable;
    int tablePass;
    int idx;
    const uint32_t *trackOffsets;
    snd_SongPage *page;
    unsigned int variant;
    uint8_t midiChan;

    for (variant = 0; variant < 8 && !snd_SongPagePool_7C3BE0[variant].slotFree; ++variant) {
        ;
    }
    if (variant == 8) {
        return 0xFFFFFFFFu;
    }
    page = &snd_SongPagePool_7C3BE0[variant];
    page->syncTransitionPending = 0;
    page->channelDescTable = channelDescTable;
    page->drumDescTable = drumDescTable;
    page->audioGroupBase = songData;
    snd_PageBuildProgramMap_5945EC(page->channelProgramBytes, page->channelDescTable);
    snd_PageBuildProgramMap_5945EC(page->drumProgramBytes, page->drumDescTable);
    page->volGroup = (uint8_t)(variant + 23);
    for (idx = 0; idx < 64; ++idx) {
        page->trackVolGroup[idx] = page->volGroup;
    }
    if (optsBlock) {
        if ((optsBlock->flags & SND_PLAYOPT_TRACKMUTE) != 0) {
            page->trackMuteLo = optsBlock->trackMuteLo;
            page->trackMuteHi = optsBlock->trackMuteHi;
        } else {
            page->trackMuteLo = 0xFFFFFFFFu;
            page->trackMuteHi = 0xFFFFFFFFu;
        }
        if ((optsBlock->flags & SND_PLAYOPT_SPEED) != 0) {
            page->speed = optsBlock->speed;
        } else {
            page->speed = 256;
        }
        if ((optsBlock->flags & SND_PLAYOPT_SEQVOLDEF) != 0) {
            for (idx = 0; idx < (int)optsBlock->numTrackVolGroup; ++idx) {
                page->trackVolGroup[optsBlock->trackVolGroupPairs[2 * idx]] =
                    optsBlock->trackVolGroupPairs[2 * idx + 1];
                snd_CcRampSetState_593758(optsBlock->trackVolGroupPairs[2 * idx + 1], 0);
            }
        }
        if ((optsBlock->flags & SND_PLAYOPT_VOLUME) != 0) {
            snd_CcRampSet_593097(optsBlock->volTarget, optsBlock->volTimeMs, page->volGroup, 0, 0);
            for (idx = 0; idx < (int)optsBlock->numFadedGroups; ++idx) {
                snd_CcRampSet_593097(optsBlock->volTarget, optsBlock->volTimeMs,
                                     optsBlock->fadedGroups[idx], 0, 0);
            }
        }
    } else {
        page->trackMuteLo = 0xFFFFFFFFu;
        page->trackMuteHi = 0xFFFFFFFFu;
        page->speed = 256;
    }
    page->currentTempo = ((const uint32_t *)songData)[4];
    snd_PublishTempoToMixer_58BA8F((int)page->currentTempo, (uint8_t)variant);
    page->rewindAnchor = (const char *)songData + ((const uint32_t *)songData)[3];
    page->tempoEventStreamPtr = page->rewindAnchor;
    page->masterTickLo = 0;
    page->masterTickHi = 0;
    page->loopDisabled = 0;
    trackOffsets = (const uint32_t *)((const char *)songData + ((const uint32_t *)songData)[0]);
    for (idx = 0; idx < 64; ++idx) {
        snd_VoiceCcOverride_7CEC00[idx] = 127;
        page->tracks[idx].clockFrac = 0;
        page->tracks[idx].clockTick = 0;
        page->channels[idx].noteStream = 0;
        page->channels[idx].pitchBendStream = 0;
        page->channels[idx].modWheelStream = 0;
        if (trackOffsets[idx]) {
            page->tracks[idx].recordBase = (uint32_t)(uintptr_t)songData + trackOffsets[idx];
            page->tracks[idx].recordCursor = page->tracks[idx].recordBase;
        } else {
            page->tracks[idx].recordBase = 0;
            page->tracks[idx].recordCursor = 0;
        }
    }
    page->voiceNodeListHead = 0;
    page->invalidVidNodeListHead = 0;
    for (idx = 0; idx < 16; ++idx) {
        snd_VoiceCcReset_58BCD5((uint8_t)idx, (uint8_t)variant);
    }
    for (idx = 0; idx < 16; ++idx) {
        page->midiChanDescriptors[idx] = 0xFFFFFFFFu;
    }
    descTable = page->channelDescTable;
    programMap = page->channelProgramBytes;
    for (tablePass = 0; tablePass < 2; ++tablePass) {
        for (idx = 0; idx < 128; ++idx) {
            descIdx = programMap[idx];
            if (descIdx != 255) {
                midiChan = descTable[descIdx].midiChan;
                /* midiChan comes from the table data and is not range checked
                 * against the 16-entry descriptor array (same as the original). */
                if (midiChan != 255) {
                    page->midiChanDescriptors[midiChan] = descTable[descIdx].packedDescLo |
                                                          (descTable[descIdx].packedDescMid << 8) |
                                                          (descTable[descIdx].packedDescHi << 16);
                }
            }
        }
        descTable = page->drumDescTable;
        programMap = page->drumProgramBytes;
    }
    if (songRecord) {
        for (idx = 0; idx < 16; ++idx) {
            snd_PageWriteChannelDesc_5944BC(page, songRecord->channels[idx].channelDescIdx, (uint8_t)idx);
            snd_VoiceCcWrite_58BB0F(7u, (uint8_t)idx, (uint8_t)variant, songRecord->channels[idx].vol);
            snd_VoiceCcWrite_58BB0F(0xAu, (uint8_t)idx, (uint8_t)variant, songRecord->channels[idx].pan);
            snd_VoiceCcWrite_58BB0F(0x5Bu, (uint8_t)idx, (uint8_t)variant,
                                    songRecord->channels[idx].reverb);
            snd_VoiceCcWrite_58BB0F(0x5Du, (uint8_t)idx, (uint8_t)variant,
                                    songRecord->channels[idx].surround);
        }
    }
    page->loopCount = 0;
    if (optsBlock) {
        if ((optsBlock->flags & SND_PLAYOPT_PAUSE) == 0) {
            page->pageActive = 1;
        }
    } else {
        page->pageActive = 1;
    }
    result = snd_PageAllocId_59441F((int)variant);
    page->slotFree = 0;
    return result;
}

unsigned int __fastcall snd_PageAllocId_59441F(int slotIdx) {
    unsigned int slot, pageId;
    do {
        pageId = snd_NextPageId_6E1944++;
        snd_NextPageId_6E1944 &= ~0x80000000u;
        for (slot = 0; slot < 8; ++slot) {
            if (!snd_SongPagePool_7C3BE0[slot].slotFree && snd_SongPagePool_7C3BE0[slot].pageId == pageId) {
                pageId = 0xFFFFFFFFu;
                break;
            }
        }
    } while (pageId == 0xFFFFFFFFu);
    snd_SongPagePool_7C3BE0[slotIdx].pageId = pageId;
    return pageId;
}

void __fastcall snd_PageWriteChannelDesc_5944BC(snd_SongPage *page, uint8_t instrumentIdx,
                                                uint8_t midiChan) {
    uint8_t descIdx;

    if (midiChan == 9) {
        descIdx = page->drumProgramBytes[instrumentIdx];
        if (descIdx != 255) {
            page->midiChanDescriptors[midiChan] = page->drumDescTable[descIdx].packedDescLo |
                                                  (page->drumDescTable[descIdx].packedDescMid << 8) |
                                                  (page->drumDescTable[descIdx].packedDescHi << 16);
        }
    } else {
        descIdx = page->channelProgramBytes[instrumentIdx];
        if (descIdx != 255) {
            page->midiChanDescriptors[midiChan] = page->channelDescTable[descIdx].packedDescLo |
                                                  (page->channelDescTable[descIdx].packedDescMid << 8) |
                                                  (page->channelDescTable[descIdx].packedDescHi << 16);
        }
    }
}

void __fastcall snd_PageBuildProgramMap_5945EC(uint8_t *outProgramBytes,
                                               const snd_AudioGroupChannelDesc *descTable) {
    uint8_t prog, descIdx;

    for (prog = 0; prog < 0x80u; ++prog) {
        outProgramBytes[prog] = 0xFF;
    }
    descIdx = 0;
    while (descTable->programByte != 255) {
        outProgramBytes[descTable->programByte] = descIdx++;
        ++descTable;
    }
}

uint16_t __fastcall snd_PageGetLoopCount_594668(unsigned int pageHandle) {
    signed int slot;

    if (snd_Initialized_6E1940 && (slot = snd_FindPageSlotByHandle_5946B1(pageHandle), slot >= 0)) {
        return snd_SongPagePool_7C3BE0[slot].loopCount;
    } else {
        return 0;
    }
}

signed int __fastcall snd_FindPageSlotByHandle_5946B1(unsigned int pageHandle) {
    unsigned int i;

    for (i = 0; i < 8; ++i) {
        if (!snd_SongPagePool_7C3BE0[i].slotFree &&
            snd_SongPagePool_7C3BE0[i].pageId == (pageHandle & 0x7FFFFFFF)) {
            return (signed int)((pageHandle & 0x80000000u) | i);
        }
    }
    return -1;
}

bool __fastcall snd_IsPageHandleValid_59471A(unsigned int pageHandle) {
    return snd_Initialized_6E1940 && snd_FindPageSlotByHandle_5946B1(pageHandle) != -1;
}

void __fastcall snd_PagePause_594746(unsigned int pageHandle) {
    signed int slot;
    int slotIdx;

    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot != -1) {
        if (slot < 0) {
            slotIdx = slot & 0x7FFFFFFF;
            if (snd_SongPagePool_7C3BE0[slotIdx].pageActive && !snd_SongPagePool_7C3BE0[slotIdx].slotFree) {
                snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.crossFadeFlags |= SND_CROSSFADE_PAUSENEW;
            }
        } else if (snd_SongPagePool_7C3BE0[slot].pageActive) {
            if (!snd_SongPagePool_7C3BE0[slot].slotFree) {
                snd_SongPagePool_7C3BE0[slot].pageActive = 0;
                snd_PageReleaseVoices_5948FA(&snd_SongPagePool_7C3BE0[slot]);
                snd_PageReleaseNodes_59482B(&snd_SongPagePool_7C3BE0[slot]);
            }
        }
    }
}

void __fastcall snd_PageReleaseNodes_59482B(snd_SongPage *page) {
    snd_VoiceStateNode *tail;
    snd_VoiceStateNode *invalidTail;

    tail = page->voiceNodeListHead;
    if (tail) {
        while (tail->next) {
            tail = tail->next;
        }
        if (snd_VoiceStateFreeList_7C3BC4) {
            tail->next = snd_VoiceStateFreeList_7C3BC4;
            snd_VoiceStateFreeList_7C3BC4->prev = tail;
        }
        snd_VoiceStateFreeList_7C3BC4 = page->voiceNodeListHead;
        page->voiceNodeListHead = 0;
    }
    invalidTail = page->invalidVidNodeListHead;
    if (invalidTail) {
        while (invalidTail->next) {
            invalidTail = invalidTail->next;
        }
        if (snd_VoiceStateFreeList_7C3BC4) {
            invalidTail->next = snd_VoiceStateFreeList_7C3BC4;
            snd_VoiceStateFreeList_7C3BC4->prev = invalidTail;
        }
        snd_VoiceStateFreeList_7C3BC4 = page->invalidVidNodeListHead;
        page->invalidVidNodeListHead = 0;
    }
}

void __fastcall snd_PageReleaseVoices_5948FA(snd_SongPage *page) {
    snd_VoiceStateNode *node;
    snd_VoiceStateNode *invalidNode;

    for (node = page->voiceNodeListHead; node; node = node->next) {
        snd_KillVidVoices_592EB5(node->vidHandle);
    }
    for (invalidNode = page->invalidVidNodeListHead; invalidNode; invalidNode = invalidNode->next) {
        snd_KillVidVoices_592EB5(invalidNode->vidHandle);
    }
}

void __fastcall snd_PagePauseLocked_594959(unsigned int pageHandle) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_PagePause_594746(pageHandle);
        snd_UnlockMixer_59855B();
    }
}

void __fastcall snd_SongPageStop_594981(unsigned int pageHandle) {
    signed int slot;
    int slotIdx;

    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot != -1) {
        if (slot < 0) {
            slotIdx = slot & 0x7FFFFFFF;
            if (snd_SongPagePool_7C3BE0[slotIdx].pageActive && !snd_SongPagePool_7C3BE0[slotIdx].slotFree) {
                snd_SongPagePool_7C3BE0[slotIdx].deferredOutHandle = 0;
            }
        } else {
            if (snd_SongPagePool_7C3BE0[slot].pageActive) {
                if (!snd_SongPagePool_7C3BE0[slot].slotFree) {
                    snd_SongPagePool_7C3BE0[slot].pageActive = 0;
                    snd_PageReleaseVoices_5948FA(&snd_SongPagePool_7C3BE0[slot]);
                    snd_PageReleaseNodes_59482B(&snd_SongPagePool_7C3BE0[slot]);
                }
            }
            snd_SongPagePool_7C3BE0[slot].slotFree = 1;
        }
    }
}

void __fastcall snd_SongPageStopLocked_594A6A(unsigned int pageHandle) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_SongPageStop_594981(pageHandle);
        snd_UnlockMixer_59855B();
    }
}

void snd_StopAllSongs_594A92(void) {
    unsigned int i;
    for (i = 0; i < 8; ++i) {
        snd_SongPageStop_594981(snd_SongPagePool_7C3BE0[i].pageId);
    }
}

char __fastcall snd_PageSetLoop_594AC8(unsigned int pageHandle, char loop) {
    signed int slot;

    if (!snd_Initialized_6E1940) {
        return 0;
    }
    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot < 0) {
        return 0;
    }
    snd_SongPagePool_7C3BE0[slot].loopDisabled = (uint8_t)(loop == 0);
    return 1;
}

void __fastcall snd_PageSetSpeed_594B24(unsigned int pageHandle, uint16_t speed) {
    signed int slot;
    int slotIdx;

    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot != -1) {
        if (slot < 0) {
            slotIdx = slot & 0x7FFFFFFF;
            snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.crossFadeFlags |= SND_CROSSFADE_SPEED;
            snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.speed = speed;
        } else {
            snd_SongPagePool_7C3BE0[slot].speed = speed;
        }
    }
}

void __fastcall snd_PageSetSpeedLocked_594BA8(unsigned int pageHandle, uint16_t speed) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_PageSetSpeed_594B24(pageHandle, speed);
        snd_UnlockMixer_59855B();
    }
}

void __fastcall snd_PageContinue_594BD8(unsigned int pageHandle) {
    signed int slot;

    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot != -1) {
        if (slot < 0) {
            snd_SongPagePool_7C3BE0[slot & 0x7FFFFFFF].stagedTransition.crossFadeFlags &=
                ~SND_CROSSFADE_PAUSENEW;
        } else {
            snd_SongPagePool_7C3BE0[slot].pageActive = 1;
        }
    }
}

void __fastcall snd_PageContinueLocked_594C3E(unsigned int pageHandle) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_PageContinue_594BD8(pageHandle);
        snd_UnlockMixer_59855B();
    }
}

void __fastcall snd_PageSetTrackMute_594C66(unsigned int pageHandle, unsigned int maskLo,
                                            unsigned int maskHi) {
    signed int slot;
    int slotIdx;

    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot != -1) {
        if (slot < 0) {
            slotIdx = slot & 0x7FFFFFFF;
            snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.crossFadeFlags |= SND_CROSSFADE_TRACKMUTE;
            snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.trackMuteLo = maskLo;
            snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.trackMuteHi = maskHi;
        } else {
            snd_SongPagePool_7C3BE0[slot].trackMuteLo = maskLo;
            snd_SongPagePool_7C3BE0[slot].trackMuteHi = maskHi;
        }
    }
}

void __fastcall snd_PageSetTrackMuteLocked_594D10(unsigned int pageHandle, unsigned int maskLo,
                                                  unsigned int maskHi) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_PageSetTrackMute_594C66(pageHandle, maskLo, maskHi);
        snd_UnlockMixer_59855B();
    }
}

void __fastcall snd_PageSetVolume_594D46(uint8_t volume, uint16_t timeMs, unsigned int pageHandle,
                                         char mode) {
    unsigned int track;
    signed int slot;
    int slotIdx;

    slot = snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot != -1) {
        if (slot < 0) {
            slotIdx = slot & 0x7FFFFFFF;
            switch (mode & 0xF) {
            case 0:
                snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.inVolume = volume;
                break;
            case 1:
                snd_SongPagePool_7C3BE0[slotIdx].deferredOutHandle = 0;
                break;
            case 2:
                snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.crossFadeFlags |= SND_CROSSFADE_PAUSENEW;
                snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.inVolume = volume;
                break;
            case 3:
                snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.crossFadeFlags |= SND_CROSSFADE_MUTENEW;
                snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.inVolume = volume;
                break;
            default:
                return;
            }
        } else {
            snd_CcRampSet_593097(volume, timeMs, snd_SongPagePool_7C3BE0[slot].volGroup, mode, pageHandle);
            for (track = 0; track < 0x40; ++track) {
                if (snd_SongPagePool_7C3BE0[slot].trackVolGroup[track] != snd_SongPagePool_7C3BE0[slot].volGroup) {
                    snd_CcRampSet_593097(volume, timeMs, snd_SongPagePool_7C3BE0[slot].trackVolGroup[track], 0,
                                         0);
                }
            }
        }
    }
}

void __fastcall snd_PageSetVolumeLocked_594EE1(uint8_t volume, uint16_t timeMs,
                                               unsigned int pageHandle, char mode) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_PageSetVolume_594D46(volume, timeMs, pageHandle, mode);
        snd_UnlockMixer_59855B();
    }
}

uint8_t __fastcall snd_PageGetVolGroup_594F1B(unsigned int pageHandle) {
    unsigned int slot;

    if (!snd_Initialized_6E1940) {
        return 0;
    }
    slot = (unsigned int)snd_FindPageSlotByHandle_5946B1(pageHandle);
    if (slot == 0xFFFFFFFFu) {
        return 0;
    }
    return snd_SongPagePool_7C3BE0[slot & 0x7FFFFFFFu].volGroup;
}

void __fastcall snd_PageAssignVolGroupToTrack_594F55(unsigned int pageHandle, uint8_t track,
                                                     uint8_t volGroup) {
    unsigned int slot;

    if (snd_Initialized_6E1940) {
        slot = (unsigned int)snd_FindPageSlotByHandle_5946B1(pageHandle);
        if (slot != 0xFFFFFFFFu) {
            snd_SongPagePool_7C3BE0[slot & 0x7FFFFFFFu].trackVolGroup[track] = volGroup;
            snd_CcRampSetState_593758(volGroup, 2);
        }
    }
}

void __fastcall snd_PageCrossFade_594FA9(snd_PageTransitionRequest *req, unsigned int *outHandle,
                                         char skipLock) {
    snd_PageActivateOpts playOpts;
    signed int slot;
    unsigned int slotIdx;

    slot = snd_FindPageSlotByHandle_5946B1(req->outPageHandle);
    if (slot != -1) {
        if ((req->crossFadeFlags & SND_CROSSFADE_SYNC) != 0) {
            slotIdx = (unsigned int)slot & 0x7FFFFFFFu;
            memcpy(&snd_SongPagePool_7C3BE0[slotIdx].stagedTransition, req,
                   sizeof(snd_SongPagePool_7C3BE0[slotIdx].stagedTransition));
            snd_SongPagePool_7C3BE0[slotIdx].syncTransitionPending = 1;
            snd_SongPagePool_7C3BE0[slotIdx].deferredOutHandle = outHandle;
            snd_SongPagePool_7C3BE0[slotIdx].stagedTransition.crossFadeFlags &= ~SND_CROSSFADE_SYNC;
            *outHandle = req->outPageHandle | 0x80000000u;
        } else {
            if (skipLock) {
                if ((req->crossFadeFlags & SND_CROSSFADE_PAUSE) != 0) {
                    snd_PageSetVolume_594D46(0, req->outFadeTime, req->outPageHandle, 2);
                } else if ((req->crossFadeFlags & SND_CROSSFADE_MUTE) != 0) {
                    snd_PageSetVolume_594D46(0, req->outFadeTime, req->outPageHandle, 3);
                } else {
                    snd_PageSetVolume_594D46(0, req->outFadeTime, req->outPageHandle, 1);
                }
            } else if ((req->crossFadeFlags & SND_CROSSFADE_PAUSE) != 0) {
                snd_PageSetVolumeLocked_594EE1(0, req->outFadeTime, req->outPageHandle, 2);
            } else if ((req->crossFadeFlags & SND_CROSSFADE_MUTE) != 0) {
                snd_PageSetVolumeLocked_594EE1(0, req->outFadeTime, req->outPageHandle, 3);
            } else {
                snd_PageSetVolumeLocked_594EE1(0, req->outFadeTime, req->outPageHandle, 1);
            }
            if (outHandle) {
                if ((req->crossFadeFlags & SND_CROSSFADE_CONTINUE) != 0) {
                    if (snd_FindPageSlotByHandle_5946B1(req->inPageHandle) == -1) {
                        *outHandle = 0xFFFFFFFFu;
                    } else {
                        if (skipLock) {
                            snd_PageContinue_594BD8(req->inPageHandle);
                            snd_PageSetVolume_594D46(req->inVolume, req->inFadeTime, req->inPageHandle, 0);
                            if ((req->crossFadeFlags & SND_CROSSFADE_TRACKMUTE) != 0) {
                                snd_PageSetTrackMute_594C66(req->inPageHandle, req->trackMuteLo,
                                                            req->trackMuteHi);
                            }
                            if ((req->crossFadeFlags & SND_CROSSFADE_SPEED) != 0) {
                                snd_PageSetSpeed_594B24(req->inPageHandle, req->speed);
                            }
                        } else {
                            snd_PageContinueLocked_594C3E(req->inPageHandle);
                            snd_PageSetVolumeLocked_594EE1(req->inVolume, req->inFadeTime, req->inPageHandle,
                                                           0);
                            if ((req->crossFadeFlags & SND_CROSSFADE_TRACKMUTE) != 0) {
                                snd_PageSetTrackMuteLocked_594D10(req->inPageHandle, req->trackMuteLo,
                                                                  req->trackMuteHi);
                            }
                            if ((req->crossFadeFlags & SND_CROSSFADE_SPEED) != 0) {
                                snd_PageSetSpeedLocked_594BA8(req->inPageHandle, req->speed);
                            }
                        }
                        *outHandle = req->inPageHandle;
                    }
                } else {
                    /* numTrackVolGroup / trackVolGroupPairs / fadedGroups stay
                     * unset: SND_PLAYOPT_SEQVOLDEF is never set here and
                     * numFadedGroups is 0. */
                    playOpts.flags = SND_PLAYOPT_VOLUME;
                    if ((req->crossFadeFlags & SND_CROSSFADE_PAUSENEW) != 0) {
                        playOpts.flags |= SND_PLAYOPT_PAUSE;
                    }
                    if ((req->crossFadeFlags & SND_CROSSFADE_SPEED) != 0) {
                        playOpts.flags |= SND_PLAYOPT_SPEED;
                        playOpts.speed = req->speed;
                    }
                    if ((req->crossFadeFlags & SND_CROSSFADE_TRACKMUTE) != 0) {
                        playOpts.flags |= SND_PLAYOPT_TRACKMUTE;
                        playOpts.trackMuteLo = req->trackMuteLo;
                        playOpts.trackMuteHi = req->trackMuteHi;
                    }
                    playOpts.volTimeMs = req->inFadeTime;
                    playOpts.volTarget = req->inVolume;
                    playOpts.numFadedGroups = 0;
                    if (skipLock) {
                        *outHandle = snd_StartSongPage_59710B(req->program, req->pageId, req->songData,
                                                              &playOpts, 1);
                        if (*outHandle != 0xFFFFFFFFu && (req->crossFadeFlags & SND_CROSSFADE_MUTENEW) != 0) {
                            snd_PageSetTrackMute_594C66(*outHandle, 0, 0);
                        }
                    } else {
                        *outHandle = snd_StartSongPageLocked_597258(req->program, req->pageId, req->songData,
                                                                    &playOpts);
                        if (*outHandle != 0xFFFFFFFFu && (req->crossFadeFlags & SND_CROSSFADE_MUTENEW) != 0) {
                            snd_PageSetTrackMuteLocked_594D10(*outHandle, 0, 0);
                        }
                    }
                }
            }
        }
    }
}

void __fastcall snd_PageCrossFadeLocked_59538D(snd_PageTransitionRequest *req,
                                               unsigned int *outHandle) {
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        snd_PageCrossFade_594FA9(req, outHandle, 0);
        snd_UnlockMixer_59855B();
    }
}

bool __fastcall snd_PageCrossFadeDone_5953BF(unsigned int *pageHandlePtr) {
    return *pageHandlePtr == 0xFFFFFFFFu || (*pageHandlePtr & 0x80000000u) == 0;
}
