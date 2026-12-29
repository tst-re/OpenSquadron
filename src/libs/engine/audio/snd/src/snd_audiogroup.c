/**
 * @file snd_audiogroup.c
 * @brief AudioGroup loader: walks proj_SND + pool_SND + sdir_SND and
 *        populates the runtime registries; instrument init / LIFO unload
 *        and the song-page start entry points.
 *
 * Address cluster 0x596A6E..0x59727F.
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
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_types.h"
#include "snd/snd_vm.h"

extern uint8_t snd_Initialized_6E1940;
void snd_LockMixer_598530(void);
void snd_UnlockMixer_59855B(void);
extern int16_t snd_LoadedInstrumentCount_7C3BC0;
static snd_AudioGroupRecord *__fastcall snd_AgFindEnvelopeEntry_596AC1(uint16_t id,
                                                                       snd_AudioGroupPoolHeader *pool);
static snd_AudioGroupRecord *__fastcall snd_AgFindRecordById_596AE2(uint16_t id,
                                                                    snd_AudioGroupRecord *base);
static snd_AudioGroupKeymapRecord *__fastcall snd_AgFindKeymapEntry_596B76(uint16_t id,
                                                                           snd_AudioGroupPoolHeader *pool);
static snd_AudioGroupLayerRecord *__fastcall snd_AgFindLayerEntry_596BF2(uint16_t id,
                                                                         snd_AudioGroupPoolHeader *pool);
static snd_SampleSdirEntry *__fastcall snd_AgFindSampleEntry_596C7C(uint16_t id, int sampleDataAddr,
                                                                    uint16_t *sdirTable, int *outDataAddr);
static snd_AudioGroupRecord *__fastcall snd_AgFindProgramEntry_596F18(uint16_t id,
                                                                      snd_AudioGroupPoolHeader *pool);

/*
 * Load-image note: the zero-initialised globals below whose EXE virtual
 * addresses are at or past the .data section's raw-data end (0x645C00) are
 * zero-filled by the loader at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are
 * zero-initialised here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */

void                     *snd_SampData_64AE70 = 0;

/* AudioGroup bank-data pointers, loaded by audio_Init (audio.lib) from the
 * proj/pool/sdir/samp .SND resources and consumed by snd_InitInstrument. Owned
 * here (snd module). These are ZERO-initialised in the shipped binary's .data
 * (Rogue Squadron.EXE @ 0x707A8C/0x707A90/0x707ABC/0x64AE70 = 0x00000000);
 * audio_Init's `if (!snd_SampData_64AE70)` first-load guard depends on it. */
snd_AudioGroup *snd_ProjData_707A8C = 0;

snd_AudioGroupPoolHeader *snd_PoolData_707A90 = 0;

uint16_t                 *snd_SdirData_707ABC = 0;

/* Loaded audio-group stack (LIFO unload). */
snd_AudioGroup *snd_LoadedInstruments_7C3B80[SND_MAX_LOADED_GROUPS];

void __fastcall snd_AgRegisterEnvelopes_596A6E(uint16_t *idList, snd_AudioGroupPoolHeader *agBase) {
    while (*idList != 0xFFFF) {
        snd_AudioGroupRecord *envelopeEntry = snd_AgFindEnvelopeEntry_596AC1(*idList, agBase);
        if (envelopeEntry) {
            snd_RegisterEnvelope_58CAF0(*idList, (snd_EnvelopePacket *)&envelopeEntry[1]);
        }
        ++idList;
    }
}

/** @brief Find an envelope record in the pool_SND envelope section.
 *  Original: snd.c */
static snd_AudioGroupRecord *__fastcall snd_AgFindEnvelopeEntry_596AC1(uint16_t id,
                                                                       snd_AudioGroupPoolHeader *pool) {
    return snd_AgFindRecordById_596AE2(
        id, (snd_AudioGroupRecord *)((char *)pool + pool->envelopeSectionOffset));
}

/** @brief Find a record by id in a pool_SND section of {u32 size, u16 id, u16 flag} records ended by a
 *  size of 0xFFFFFFFF.
 *  Original: snd.c */
static snd_AudioGroupRecord *__fastcall snd_AgFindRecordById_596AE2(uint16_t id,
                                                                    snd_AudioGroupRecord *base) {
    while (base->stride != -1) {
        if ((uint16_t)base->id == id) {
            return base;
        }
        base = (snd_AudioGroupRecord *)((char *)base + base->stride);
    }
    return NULL;
}

void __fastcall snd_AgRegisterKeymaps_596B23(uint16_t *idList, snd_AudioGroupPoolHeader *agBase) {
    while (*idList != 0xFFFF) {
        snd_AudioGroupKeymapRecord *keymapEntry = snd_AgFindKeymapEntry_596B76(*idList, agBase);
        if (keymapEntry) {
            snd_RegisterKeymap_58C705(*idList, keymapEntry->entries);
        }
        ++idList;
    }
}

/** @brief Find a keymap record in the pool_SND keymap section.
 *  Original: snd.c */
static snd_AudioGroupKeymapRecord *__fastcall snd_AgFindKeymapEntry_596B76(uint16_t id,
                                                                           snd_AudioGroupPoolHeader *pool) {
    return (snd_AudioGroupKeymapRecord *)snd_AgFindRecordById_596AE2(
        id, (snd_AudioGroupRecord *)((char *)pool + pool->keymapSectionOffset));
}

void __fastcall snd_AgRegisterLayers_596B97(uint16_t *idList, snd_AudioGroupPoolHeader *agBase) {
    while (*idList != 0xFFFF) {
        snd_AudioGroupLayerRecord *layerEntry = snd_AgFindLayerEntry_596BF2(*idList, agBase);
        if (layerEntry) {
            snd_RegisterLayer_58C8F2(*idList, layerEntry->entries, (int16_t)layerEntry->entryCount);
        }
        ++idList;
    }
}

/** @brief Find a layer record in the pool_SND layer section.
 *  Original: snd.c */
static snd_AudioGroupLayerRecord *__fastcall snd_AgFindLayerEntry_596BF2(uint16_t id,
                                                                         snd_AudioGroupPoolHeader *pool) {
    return (snd_AudioGroupLayerRecord *)snd_AgFindRecordById_596AE2(
        id, (snd_AudioGroupRecord *)((char *)pool + pool->layerSectionOffset));
}

void __fastcall snd_AgRegisterSampleTables_596C13(uint16_t *idList, void *sampleData,
                                                  uint16_t *sdirTable) {
    void *sampleBase = snd_TranslateSampleAddr_59877E(sampleData);
    while (*idList != 0xFFFF) {
        int dataAddr;
        snd_SampleSdirEntry *sampleEntryPtr =
            snd_AgFindSampleEntry_596C7C(*idList, (int)(intptr_t)sampleBase, sdirTable, &dataAddr);
        if (sampleEntryPtr) {
            snd_RegisterSample_58CCDD(*idList, sampleEntryPtr, dataAddr);
        }
        ++idList;
    }
}

/** @brief Find a sample in sdir_SND (24-byte records {u16 id, u16 pad, u32 data offset, 16-byte
 *  descriptor}, id 0xFFFF ends) and compute its data address.
 *  Original: snd.c */
static snd_SampleSdirEntry *__fastcall snd_AgFindSampleEntry_596C7C(uint16_t id, int sampleDataAddr,
                                                                    uint16_t *sdirTable, int *outDataAddr) {
    while (*sdirTable != 0xFFFF) {
        if (*sdirTable == id) {
            *outDataAddr = *((int32_t *)sdirTable + 1) + sampleDataAddr;
            return (snd_SampleSdirEntry *)(sdirTable + 4);
        }
        sdirTable += 12;
    }
    return NULL;
}

void __fastcall snd_AgRegisterSongPages_596CDC(uint16_t *songPageHeader) {
    int i;
    for (i = 0; i < *songPageHeader; ++i) {
        snd_RegisterSongPage_58CEF5(
            songPageHeader[6 * i + 2], (int16_t)songPageHeader[6 * i + 3],
            (uint8_t)(songPageHeader[6 * i + 5] >> 8), (uint8_t)songPageHeader[6 * i + 5],
            (uint8_t)(songPageHeader[6 * i + 4] >> 8), (uint8_t)songPageHeader[6 * i + 4],
            (uint8_t)songPageHeader[6 * i + 6]);
    }
}

void __fastcall snd_AgUnregisterSongPages_596D71(uint16_t *songPageHeader) {
    int i;
    for (i = 0; i < *songPageHeader; ++i) {
        snd_UnregisterSongPage_58D092(songPageHeader[6 * i + 2]);
    }
}

char __fastcall snd_InitInstrument_596DB2(snd_AudioGroup *projData, uint16_t groupId, void *sampleData,
                                          uint16_t *sdirTable, snd_AudioGroupPoolHeader *samplePool)
{
    if (!snd_Initialized_6E1940) {
        return 0;
    }

    /* Guard: the list of loaded groups is full. */
    if (snd_LoadedInstrumentCount_7C3BC0 >= SND_MAX_LOADED_GROUPS)
    {
        return 0;
    }

    while (projData->nextOffset != -1) {
        if (projData->groupId == groupId)
        {
            char *secBase;
            snd_LoadedInstruments_7C3B80[snd_LoadedInstrumentCount_7C3BC0] = projData;
            /* Section offsets are relative to &programsOffset (record + 8). */
            secBase = (char *)&projData->programsOffset;
            snd_AgRegisterPrograms_596EC5((uint16_t *)(secBase + projData->programsOffset), samplePool);
            snd_AgRegisterSampleTables_596C13((uint16_t *)(secBase + projData->samplesOffset), sampleData,
                                              sdirTable);
            snd_AgRegisterEnvelopes_596A6E((uint16_t *)(secBase + projData->envelopesOffset), samplePool);
            snd_AgRegisterKeymaps_596B23((uint16_t *)(secBase + projData->keymapsOffset), samplePool);
            snd_AgRegisterLayers_596B97((uint16_t *)(secBase + projData->layersOffset), samplePool);
            if (projData->groupType == 1)
            {
                snd_AgRegisterSongPages_596CDC((uint16_t *)(secBase + projData->melodicOrEffectTableOffset));
            }
            ++snd_LoadedInstrumentCount_7C3BC0;
            return 1;
        }
        projData = (snd_AudioGroup *)((char *)projData + projData->nextOffset);
    }
    return 0;
}

void __fastcall snd_AgRegisterPrograms_596EC5(uint16_t *idList, snd_AudioGroupPoolHeader *agBase) {
    while (*idList != 0xFFFF) {
        snd_AudioGroupRecord *programEntry = snd_AgFindProgramEntry_596F18(*idList, agBase);
        if (programEntry) {
            snd_RegisterProgram_58D154(*idList, (snd_SoundMacroOp_t *)&programEntry[1]);
        }
        ++idList;
    }
}

/** @brief Find a program record in the pool_SND program section.
 *  Original: snd.c */
static snd_AudioGroupRecord *__fastcall snd_AgFindProgramEntry_596F18(uint16_t id,
                                                                      snd_AudioGroupPoolHeader *pool) {
    return snd_AgFindRecordById_596AE2(
        id, (snd_AudioGroupRecord *)((char *)pool + pool->programSectionOffset));
}

char snd_UninitInstrument_596F38(void) {
    snd_AudioGroup *agi;
    char *secBase;

    if (!snd_Initialized_6E1940 || !snd_LoadedInstrumentCount_7C3BC0) {
        return 0;
    }
    agi = snd_LoadedInstruments_7C3B80[--snd_LoadedInstrumentCount_7C3BC0];
    secBase = (char *)&agi->programsOffset;
    snd_AgUnregisterPrograms_597001((uint16_t *)(secBase + agi->programsOffset));
    snd_AgUnregisterSampleTables_5970C5((uint16_t *)(secBase + agi->samplesOffset));
    snd_AgUnregisterEnvelopes_597032((uint16_t *)(secBase + agi->envelopesOffset));
    snd_AgUnregisterKeymaps_597063((uint16_t *)(secBase + agi->keymapsOffset));
    snd_AgUnregisterLayers_597094((uint16_t *)(secBase + agi->layersOffset));
    if (agi->groupType == 1)
    {
        snd_AgUnregisterSongPages_596D71((uint16_t *)(secBase + agi->melodicOrEffectTableOffset));
    }
    return 1;
}

void __fastcall snd_AgUnregisterPrograms_597001(uint16_t *idList) {
    while (*idList != 0xFFFF) {
        snd_UnregisterProgram_58D33F(*idList++);
    }
}

void __fastcall snd_AgUnregisterEnvelopes_597032(uint16_t *idList) {
    while (*idList != 0xFFFF) {
        snd_UnregisterEnvelope_58CC25(*idList++);
    }
}

void __fastcall snd_AgUnregisterKeymaps_597063(uint16_t *idList) {
    while (*idList != 0xFFFF) {
        snd_UnregisterKeymap_58C83A(*idList++);
    }
}

void __fastcall snd_AgUnregisterLayers_597094(uint16_t *idList) {
    while (*idList != 0xFFFF) {
        snd_UnregisterLayer_58CA38(*idList++);
    }
}

void __fastcall snd_AgUnregisterSampleTables_5970C5(uint16_t *idList) {
    while (*idList != 0xFFFF) {
        snd_UnregisterSample_58CE33(*idList++);
    }
}

char __fastcall snd_sub_5970F6(int a1, uint16_t a2, int a3, int a4) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    return 0;
}

unsigned int __fastcall snd_StartSongPage_59710B(uint16_t program, uint16_t pageId, void *songData,
                                                 snd_PageActivateOpts *optsBlock, char skipLock) {
    int groupIdx;

    /* Guard: a song that could not be loaded does not start. */
    if (songData == NULL)
    {
        return 0xFFFFFFFFu;
    }

    if (snd_Initialized_6E1940) {
        for (groupIdx = 0; groupIdx < snd_LoadedInstrumentCount_7C3BC0; ++groupIdx) {
            if (snd_LoadedInstruments_7C3B80[groupIdx]->groupId == program)
            {
                if (!snd_LoadedInstruments_7C3B80[groupIdx]->groupType)
                {
                    snd_AudioGroup *group = snd_LoadedInstruments_7C3B80[groupIdx];
                    char *base = (char *)&group->programsOffset; /* group record + 8 */
                    const snd_AudioGroupChannelDesc *channelDescTable =
                        (const snd_AudioGroupChannelDesc *)(base + group->melodicOrEffectTableOffset);
                    const snd_AudioGroupChannelDesc *drumDescTable =
                        (const snd_AudioGroupChannelDesc *)(base + group->drumDescTableOffset);
                    snd_SongPageBlockRecord *songRecord = (snd_SongPageBlockRecord *)(base + group->songRecordsOffset);
                    for (; songRecord->pageId != 0xFFFF; ++songRecord) {
                        if (songRecord->pageId == pageId) {
                            unsigned int pageHandle;
                            if (skipLock) {
                                return snd_PageActivate_593DE0(channelDescTable, drumDescTable,
                                                               songRecord, songData, optsBlock);
                            }
                            snd_LockMixer_598530();
                            pageHandle = snd_PageActivate_593DE0(channelDescTable, drumDescTable, songRecord,
                                                                 songData, optsBlock);
                            snd_UnlockMixer_59855B();
                            return pageHandle;
                        }
                    }
                }
                return 0xFFFFFFFFu;
            }
        }
    }
    return 0xFFFFFFFFu;
}

unsigned int __fastcall snd_StartSongPageLocked_597258(uint16_t program, uint16_t pageId,
                                                       void *songData,
                                                       snd_PageActivateOpts *optsBlock) {
    return snd_StartSongPage_59710B(program, pageId, songData, optsBlock, 0);
}
