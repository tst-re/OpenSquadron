/**
 * @file snd_registry.c
 * @brief Sorted runtime asset registries (samples, programs, keymaps,
 *        layers, envelopes, FX table) + the shared binary search.
 *
 * Every Register / Unregister holds the mixer lock and keeps its table
 * sorted by unsigned 16-bit id (insert shifts the tail up, remove shifts it
 * down). The original moves the (id | reserved) halves of a record as one
 * dword; this code copies the fields, with the same result. The Find
 * functions take no lock and keep their key / result in static scratch
 * globals (not reentrant).
 *
 * Address cluster 0x58C705..0x58D82B.
 *
 * Original source file: snd.c (binary).
 */

#include <windows.h>

#include "snd/snd_registry.h"
#include "snd/snd_vm.h"

/* Find-result scratch globals (original storage). */
static snd_ProgramTableEntry *snd_FindProgramResult_6E1470;

static snd_ProgramTableEntry snd_FindProgramKey_6E1478;

static int snd_FindProgramBucketBase_6E14A8;

static snd_LayerTableEntry *snd_FindLayerResult_6E14B0;

static snd_EnvelopeTableEntry snd_FindEnvelopeKey_6E14B8;

static snd_LayerTableEntry snd_FindLayerKey_6E14C0;

static snd_SampleTableEntry snd_FindSampleKey_6E18D0;

static int snd_FindProgramBucket_6E190C;

static snd_EnvelopeTableEntry *snd_FindEnvelopeResult_6E1910;

static uint16_t snd_FindSongPageKey_6E1918;

static snd_KeymapTableEntry *snd_FindKeymapResult_6E1928;

static snd_KeymapTableEntry snd_FindKeymapKey_6E1930;

static snd_SampleSdirEntry *snd_FindSampleSdirEntry_6E1938;

static snd_SampleTableEntry *snd_FindSampleResult_6E193C;

int snd_PageIdTableCount_7CCBC4;

snd_SongPageRecord snd_PageIdTable_7CCBE0[256];

int snd_SampleCount_7CD7E0;

int snd_LayerCount_7CD7E4;

snd_LayerTableEntry snd_LayerTable_7CD800[256];

snd_SampleTableEntry snd_SampleTable_7CE000[256];

int snd_EnvelopeCount_7D0E40;

snd_EnvelopeTableEntry snd_EnvelopeTable_7D0E60[256];

int snd_KeymapCount_7D1740;

snd_KeymapTableEntry snd_KeymapTable_7D1760[256];

int snd_ProgramCount_7D8380;

snd_ProgramTableEntry snd_ProgramTable_7D83A0[1024];

snd_BucketIndexEntry snd_BucketIndex_7DE920[512];

char __fastcall snd_RegisterKeymap_58C705(uint16_t id, snd_KeymapEntry *keymapPtr) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_KeymapCount_7D1740 && snd_KeymapTable_7D1760[i].id < (int)id; ++i)
        ;
    if (i < snd_KeymapCount_7D1740) {
        if (snd_KeymapTable_7D1760[i].id != id && snd_KeymapCount_7D1740 < 256) {
            for (j = snd_KeymapCount_7D1740 - 1; j >= i; --j) {
                snd_KeymapTable_7D1760[j + 1].keymapPtr = snd_KeymapTable_7D1760[j].keymapPtr;
                snd_KeymapTable_7D1760[j + 1].id = snd_KeymapTable_7D1760[j].id;
                snd_KeymapTable_7D1760[j + 1].reserved = snd_KeymapTable_7D1760[j].reserved;
            }
            ++snd_KeymapCount_7D1740;
            goto insert;
        }
        snd_UnlockMixer_59855B();
        return 0;
    }
    if (snd_KeymapCount_7D1740 >= 256) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    ++snd_KeymapCount_7D1740;
insert:
    snd_KeymapTable_7D1760[i].id = id;
    snd_KeymapTable_7D1760[i].keymapPtr = keymapPtr;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_UnregisterKeymap_58C83A(uint16_t id) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_KeymapCount_7D1740 && snd_KeymapTable_7D1760[i].id != id; ++i)
        ;
    if (i == snd_KeymapCount_7D1740) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    for (j = i + 1; j < snd_KeymapCount_7D1740; ++j) {
        snd_KeymapTable_7D1760[j - 1].keymapPtr = snd_KeymapTable_7D1760[j].keymapPtr;
        snd_KeymapTable_7D1760[j - 1].id = snd_KeymapTable_7D1760[j].id;
        snd_KeymapTable_7D1760[j - 1].reserved = snd_KeymapTable_7D1760[j].reserved;
    }
    --snd_KeymapCount_7D1740;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_RegisterLayer_58C8F2(uint16_t id, snd_LayerEntry *layerPtr, int16_t entryCount) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_LayerCount_7CD7E4 && snd_LayerTable_7CD800[i].id < (int)id; ++i)
        ;
    if (i < snd_LayerCount_7CD7E4) {
        if (snd_LayerTable_7CD800[i].id != id && snd_LayerCount_7CD7E4 < 256) {
            for (j = snd_LayerCount_7CD7E4 - 1; j >= i; --j) {
                snd_LayerTable_7CD800[j + 1].layerPtr = snd_LayerTable_7CD800[j].layerPtr;
                snd_LayerTable_7CD800[j + 1].id = snd_LayerTable_7CD800[j].id;
                snd_LayerTable_7CD800[j + 1].entryCount = snd_LayerTable_7CD800[j].entryCount;
            }
            ++snd_LayerCount_7CD7E4;
            goto insert;
        }
        snd_UnlockMixer_59855B();
        return 0;
    }
    if (snd_LayerCount_7CD7E4 >= 256) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    ++snd_LayerCount_7CD7E4;
insert:
    snd_LayerTable_7CD800[i].id = id;
    snd_LayerTable_7CD800[i].layerPtr = layerPtr;
    snd_LayerTable_7CD800[i].entryCount = entryCount;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_UnregisterLayer_58CA38(uint16_t id) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_LayerCount_7CD7E4 && snd_LayerTable_7CD800[i].id != id; ++i)
        ;
    if (i == snd_LayerCount_7CD7E4) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    for (j = i + 1; j < snd_LayerCount_7CD7E4; ++j) {
        snd_LayerTable_7CD800[j - 1].layerPtr = snd_LayerTable_7CD800[j].layerPtr;
        snd_LayerTable_7CD800[j - 1].id = snd_LayerTable_7CD800[j].id;
        snd_LayerTable_7CD800[j - 1].entryCount = snd_LayerTable_7CD800[j].entryCount;
    }
    --snd_LayerCount_7CD7E4;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_RegisterEnvelope_58CAF0(uint16_t id, snd_EnvelopePacket *envelopePtr) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_EnvelopeCount_7D0E40 && snd_EnvelopeTable_7D0E60[i].id < (int)id; ++i)
        ;
    if (i < snd_EnvelopeCount_7D0E40) {
        if (snd_EnvelopeTable_7D0E60[i].id != id && snd_EnvelopeCount_7D0E40 < 256) {
            for (j = snd_EnvelopeCount_7D0E40 - 1; j >= i; --j) {
                snd_EnvelopeTable_7D0E60[j + 1].envelopePtr = snd_EnvelopeTable_7D0E60[j].envelopePtr;
                snd_EnvelopeTable_7D0E60[j + 1].id = snd_EnvelopeTable_7D0E60[j].id;
                snd_EnvelopeTable_7D0E60[j + 1].reserved = snd_EnvelopeTable_7D0E60[j].reserved;
            }
            ++snd_EnvelopeCount_7D0E40;
            goto insert;
        }
        snd_UnlockMixer_59855B();
        return 0;
    }
    if (snd_EnvelopeCount_7D0E40 >= 256) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    ++snd_EnvelopeCount_7D0E40;
insert:
    snd_EnvelopeTable_7D0E60[i].id = id;
    snd_EnvelopeTable_7D0E60[i].envelopePtr = envelopePtr;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_UnregisterEnvelope_58CC25(uint16_t id) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_EnvelopeCount_7D0E40 && snd_EnvelopeTable_7D0E60[i].id != id; ++i)
        ;
    if (i == snd_EnvelopeCount_7D0E40) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    for (j = i + 1; j < snd_EnvelopeCount_7D0E40; ++j) {
        snd_EnvelopeTable_7D0E60[j - 1].envelopePtr = snd_EnvelopeTable_7D0E60[j].envelopePtr;
        snd_EnvelopeTable_7D0E60[j - 1].id = snd_EnvelopeTable_7D0E60[j].id;
        snd_EnvelopeTable_7D0E60[j - 1].reserved = snd_EnvelopeTable_7D0E60[j].reserved;
    }
    --snd_EnvelopeCount_7D0E40;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_RegisterSample_58CCDD(uint16_t id, snd_SampleSdirEntry *sampleEntryPtr,
                                          int dataAddr) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_SampleCount_7CD7E0 && snd_SampleTable_7CE000[i].id < (int)id; ++i)
        ;
    if (i < snd_SampleCount_7CD7E0) {
        if (snd_SampleTable_7CE000[i].id != id && snd_SampleCount_7CD7E0 < 256) {
            for (j = snd_SampleCount_7CD7E0 - 1; j >= i; --j) {
                snd_SampleTable_7CE000[j + 1] = snd_SampleTable_7CE000[j];
            }
            ++snd_SampleCount_7CD7E0;
            goto insert;
        }
        snd_UnlockMixer_59855B();
        return 0;
    }
    if (snd_SampleCount_7CD7E0 >= 256) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    ++snd_SampleCount_7CD7E0;
insert:
    snd_SampleTable_7CE000[i].id = id;
    snd_SampleTable_7CE000[i].sampleEntryPtr = sampleEntryPtr;
    snd_SampleTable_7CE000[i].dataAddr = dataAddr;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_UnregisterSample_58CE33(uint16_t id) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_SampleCount_7CD7E0 && snd_SampleTable_7CE000[i].id != id; ++i)
        ;
    if (i == snd_SampleCount_7CD7E0) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    for (j = i + 1; j < snd_SampleCount_7CD7E0; ++j) {
        snd_SampleTable_7CE000[j - 1] = snd_SampleTable_7CE000[j];
    }
    --snd_SampleCount_7CD7E0;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_RegisterSongPage_58CEF5(uint16_t pageId, int16_t macroId,
                                            uint8_t keygroupVariant, uint8_t keygroupId,
                                            uint8_t priority, uint8_t byte0, uint8_t note) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_PageIdTableCount_7CCBC4 && snd_PageIdTable_7CCBE0[i].fxId < (int)pageId; ++i)
        ;
    if (i >= snd_PageIdTableCount_7CCBC4) {
        if (snd_PageIdTableCount_7CCBC4 >= 256) {
            snd_UnlockMixer_59855B();
            return 0;
        }
        ++snd_PageIdTableCount_7CCBC4;
    } else if (snd_PageIdTable_7CCBE0[i].fxId != pageId) {
        if (snd_PageIdTableCount_7CCBC4 >= 256) {
            snd_UnlockMixer_59855B();
            return 0;
        }
        for (j = snd_PageIdTableCount_7CCBC4 - 1; j >= i; --j) {
            snd_PageIdTable_7CCBE0[j + 1] = snd_PageIdTable_7CCBE0[j];
        }
        ++snd_PageIdTableCount_7CCBC4;
    }
    snd_PageIdTable_7CCBE0[i].fxId = pageId;
    snd_PageIdTable_7CCBE0[i].macroId = macroId;
    snd_PageIdTable_7CCBE0[i].defPan = keygroupVariant;
    snd_PageIdTable_7CCBE0[i].defVolume = keygroupId;
    snd_PageIdTable_7CCBE0[i].priority = priority;
    snd_PageIdTable_7CCBE0[i].maxVoices = byte0;
    snd_PageIdTable_7CCBE0[i].key = note;
    snd_PageIdTable_7CCBE0[i].volGroup = 31;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_UnregisterSongPage_58D092(uint16_t pageId) {
    int i, j;

    snd_LockMixer_598530();
    for (i = 0; i < snd_PageIdTableCount_7CCBC4 && snd_PageIdTable_7CCBE0[i].fxId != pageId; ++i)
        ;
    if (i == snd_PageIdTableCount_7CCBC4) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    for (j = i + 1; j < snd_PageIdTableCount_7CCBC4; ++j) {
        snd_PageIdTable_7CCBE0[j - 1] = snd_PageIdTable_7CCBE0[j];
    }
    --snd_PageIdTableCount_7CCBC4;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_RegisterProgram_58D154(uint16_t id, snd_SoundMacroOp_t *programPtr) {
    int base, v6, i, j, k, bucket;

    snd_LockMixer_598530();
    bucket = (int)id >> 6;
    if (snd_BucketIndex_7DE920[bucket].count) {
        base = snd_BucketIndex_7DE920[bucket].base;
        for (i = 0;
             i < snd_BucketIndex_7DE920[bucket].count &&
             snd_ProgramTable_7D83A0[i + base].id < (int)id;
             ++i)
            ;
        v6 = i + base;
        if (i < snd_BucketIndex_7DE920[bucket].count &&
            snd_ProgramTable_7D83A0[i + base].id == id) {
            snd_UnlockMixer_59855B();
            return 0;
        }
    } else {
        snd_BucketIndex_7DE920[bucket].base = (uint16_t)snd_ProgramCount_7D8380;
        base = (uint16_t)snd_ProgramCount_7D8380;
        v6 = (uint16_t)snd_ProgramCount_7D8380;
    }
    if (snd_ProgramCount_7D8380 >= 1024) {
        snd_UnlockMixer_59855B();
        return 0;
    }
    for (j = 0; j < 512; ++j) {
        if (snd_BucketIndex_7DE920[j].base > base) {
            ++snd_BucketIndex_7DE920[j].base;
        }
    }
    for (k = snd_ProgramCount_7D8380 - 1; k >= v6; --k) {
        snd_ProgramTable_7D83A0[k + 1].programPtr = snd_ProgramTable_7D83A0[k].programPtr;
        snd_ProgramTable_7D83A0[k + 1].id = snd_ProgramTable_7D83A0[k].id;
        snd_ProgramTable_7D83A0[k + 1].reserved = snd_ProgramTable_7D83A0[k].reserved;
    }
    snd_ProgramTable_7D83A0[v6].id = id;
    snd_ProgramTable_7D83A0[v6].programPtr = programPtr;
    ++snd_BucketIndex_7DE920[bucket].count;
    ++snd_ProgramCount_7D8380;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_UnregisterProgram_58D33F(uint16_t programId) {
    int base, i, j, k, bucket;

    snd_LockMixer_598530();
    bucket = (int)programId >> 6;
    if (snd_BucketIndex_7DE920[bucket].count) {
        base = snd_BucketIndex_7DE920[bucket].base;
        for (i = 0;
             i < snd_BucketIndex_7DE920[bucket].count &&
             snd_ProgramTable_7D83A0[i + base].id != programId;
             ++i)
            ;
        if (i < snd_BucketIndex_7DE920[bucket].count) {
            for (j = base + i + 1; j < snd_ProgramCount_7D8380; ++j) {
                snd_ProgramTable_7D83A0[j - 1].programPtr = snd_ProgramTable_7D83A0[j].programPtr;
                snd_ProgramTable_7D83A0[j - 1].id = snd_ProgramTable_7D83A0[j].id;
                snd_ProgramTable_7D83A0[j - 1].reserved = snd_ProgramTable_7D83A0[j].reserved;
            }
            for (k = 0; k < 512; ++k) {
                if (snd_BucketIndex_7DE920[k].base > base) {
                    --snd_BucketIndex_7DE920[k].base;
                }
            }
            --snd_BucketIndex_7DE920[bucket].count;
            --snd_ProgramCount_7D8380;
        }
    }
    snd_UnlockMixer_59855B();
    return 0;
}

void *__fastcall snd_BSearch_58D49D(const void *key, const void *base, int count, int stride,
                                    int(__cdecl *compar)(const void *, const void *)) {
    int lo, hi, mid, cmp;

    if (!count) {
        return NULL;
    }
    lo = 1;
    hi = count;
    while (1) {
        mid = (hi + lo) >> 1;
        cmp = compar(key, (const char *)base + (mid - 1) * stride);
        if (!cmp) {
            break;
        }
        if (cmp >= 0) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
        if (lo > hi) {
            return NULL;
        }
    }
    return (char *)base + (((hi + lo) >> 1) - 1) * stride;
}

/** @brief Compare the u16 ids at byte +4 of a program key and record (zero-extended, cannot overflow). */
static int __cdecl snd_CompareProgramKey_58D521(const void *key, const void *entry) {
    return ((const uint16_t *)key)[2] - ((const uint16_t *)entry)[2];
}

snd_SoundMacroOp_t *__fastcall snd_FindProgram_58D53C(uint16_t programId) {
    snd_FindProgramBucket_6E190C = (int)programId >> 6;
    if (snd_BucketIndex_7DE920[snd_FindProgramBucket_6E190C].count) {
        snd_FindProgramBucketBase_6E14A8 = snd_BucketIndex_7DE920[snd_FindProgramBucket_6E190C].base;
        snd_FindProgramKey_6E1478.id = programId;
        snd_FindProgramResult_6E1470 = (snd_ProgramTableEntry *)snd_BSearch_58D49D(
            &snd_FindProgramKey_6E1478,
            &snd_ProgramTable_7D83A0[snd_FindProgramBucketBase_6E14A8],
            snd_BucketIndex_7DE920[snd_FindProgramBucket_6E190C].count, 8,
            snd_CompareProgramKey_58D521);
        if (snd_FindProgramResult_6E1470) {
            return snd_FindProgramResult_6E1470->programPtr;
        }
    }
    return NULL;
}

/** @brief Compare the u16 ids at byte +8 of a sample key and record. */
static int __cdecl snd_CompareSampleKey_58D5D2(const void *key, const void *entry) {
    return ((const uint16_t *)key)[4] - ((const uint16_t *)entry)[4];
}

int __fastcall snd_FindSample_58D5ED(uint16_t sampleId, snd_SampleDesc *outDescPtr) {
    snd_FindSampleKey_6E18D0.id = sampleId;
    snd_FindSampleResult_6E193C = (snd_SampleTableEntry *)snd_BSearch_58D49D(
        &snd_FindSampleKey_6E18D0, snd_SampleTable_7CE000, snd_SampleCount_7CD7E0, 12,
        snd_CompareSampleKey_58D5D2);
    if (!snd_FindSampleResult_6E193C) {
        return -1;
    }
    snd_FindSampleSdirEntry_6E1938 = snd_FindSampleResult_6E193C->sampleEntryPtr;
    outDescPtr->rateAndRootKey = (int32_t)snd_FindSampleSdirEntry_6E1938->rateAndRootKey;
    outDescPtr->dataBase = snd_FindSampleResult_6E193C->dataAddr;
    outDescPtr->startSample = 0;
    outDescPtr->loopStartSample = snd_FindSampleSdirEntry_6E1938->loopStartSample;
    outDescPtr->endSample = snd_FindSampleSdirEntry_6E1938->endSampleAndFmt & 0xFFFFFF;
    outDescPtr->loopLength = snd_FindSampleSdirEntry_6E1938->loopLength;
    outDescPtr->sampleFormat = (uint8_t)(snd_FindSampleSdirEntry_6E1938->endSampleAndFmt >> 24);
    return 0;
}

/** @brief Compare the u16 ids at byte +4 of an envelope / keymap key and record. */
static int __cdecl snd_CompareIdAt4_58D6AF(const void *key, const void *entry) {
    return ((const uint16_t *)key)[2] - ((const uint16_t *)entry)[2];
}

void *__fastcall snd_FindEnvelope_58D6CA(uint16_t envelopeId) {
    snd_FindEnvelopeKey_6E14B8.id = envelopeId;
    snd_FindEnvelopeResult_6E1910 = (snd_EnvelopeTableEntry *)snd_BSearch_58D49D(
        &snd_FindEnvelopeKey_6E14B8, snd_EnvelopeTable_7D0E60, snd_EnvelopeCount_7D0E40, 8,
        snd_CompareIdAt4_58D6AF);
    if (snd_FindEnvelopeResult_6E1910) {
        return snd_FindEnvelopeResult_6E1910->envelopePtr;
    }
    return NULL;
}

snd_KeymapEntry *__fastcall snd_FindKeymap_58D717(uint16_t keymapId) {
    snd_FindKeymapKey_6E1930.id = keymapId;
    snd_FindKeymapResult_6E1928 = (snd_KeymapTableEntry *)snd_BSearch_58D49D(
        &snd_FindKeymapKey_6E1930, snd_KeymapTable_7D1760, snd_KeymapCount_7D1740, 8,
        snd_CompareIdAt4_58D6AF);
    if (snd_FindKeymapResult_6E1928) {
        return snd_FindKeymapResult_6E1928->keymapPtr;
    }
    return NULL;
}

/** @brief Compare the u16 ids at byte +4 of a layer key and record (same code as
 *  snd_CompareIdAt4_58D6AF, a separate function in the original). */
static int __cdecl snd_CompareLayerKey_58D764(const void *key, const void *entry) {
    return ((const uint16_t *)key)[2] - ((const uint16_t *)entry)[2];
}

snd_LayerEntry *__fastcall snd_FindLayer_58D77F(uint16_t layerId, uint16_t *outEntryCount) {
    snd_FindLayerKey_6E14C0.id = layerId;
    snd_FindLayerResult_6E14B0 = (snd_LayerTableEntry *)snd_BSearch_58D49D(
        &snd_FindLayerKey_6E14C0, snd_LayerTable_7CD800, snd_LayerCount_7CD7E4, 8,
        snd_CompareLayerKey_58D764);
    if (!snd_FindLayerResult_6E14B0) {
        return NULL;
    }
    *outEntryCount = (uint16_t)snd_FindLayerResult_6E14B0->entryCount;
    return snd_FindLayerResult_6E14B0->layerPtr;
}

/** @brief Compare a u16 FX id with the leading id of an FX table record. */
static int __cdecl snd_CompareSongPageKey_58D7E0(const void *key, const void *entry) {
    return *(const uint16_t *)key - *(const uint16_t *)entry;
}

snd_SongPageRecord *__fastcall snd_FindSongPage_58D7F9(uint16_t pageId) {
    snd_FindSongPageKey_6E1918 = pageId;
    return (snd_SongPageRecord *)snd_BSearch_58D49D(&snd_FindSongPageKey_6E1918,
                                                    snd_PageIdTable_7CCBE0,
                                                    snd_PageIdTableCount_7CCBC4, 12,
                                                    snd_CompareSongPageKey_58D7E0);
}
