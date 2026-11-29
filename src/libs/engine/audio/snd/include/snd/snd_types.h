#pragma once

/**
 * @file snd_types.h
 * @brief MusyX runtime + on-disk record layouts for the snd subsystem.
 *
 * These mirror the runtime and on-disk layouts of the original sound system.
 * Pseudocode-style integer types (_DWORD / __int16 / ...) are mapped to
 * the project's <stdint.h> spelling.
 *
 * Layout (field order + size) is authoritative: the register/find
 * helpers and the FPU mixer read these by offset.
 *
 * Original namespace: snd.c (binary).
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  On-disk AudioGroup records (proj.SND / pool.SND)                   */
/* ------------------------------------------------------------------ */

/** pool.SND 16-byte header: four absolute section offsets. */
typedef struct snd_AudioGroupPoolHeader {
    int32_t programSectionOffset;
    int32_t envelopeSectionOffset;
    int32_t keymapSectionOffset;
    int32_t layerSectionOffset;
} snd_AudioGroupPoolHeader;

/** Generic pool record prefix: (stride, id, flag) then payload. */
typedef struct snd_AudioGroupRecord {
    int32_t stride; /* -1 = end of section */
    int16_t id;
    int16_t flag;
} snd_AudioGroupRecord;

/** One 8-byte SoundMacro opcode word (program byte stream). */
typedef struct snd_SoundMacroOp_t {
    uint8_t opcode; /* dispatch = opcode & 0x7F */
    uint8_t flags;
    uint16_t imm0;
    uint16_t imm1;
    uint16_t imm2;
} snd_SoundMacroOp_t;

/** 8-byte keymap entry (note -> child macro). */
typedef struct snd_KeymapEntry {
    uint16_t childMacroId;
    int8_t keyTranspose;
    uint8_t panSourceFlags;
    int16_t panAdjust;
    int16_t reserved;
} snd_KeymapEntry;

/** 12-byte layer entry (note-range -> child macro). */
typedef struct snd_LayerEntry {
    uint16_t childMacroId;
    uint8_t keyLow;
    uint8_t keyHigh;
    int8_t keyTranspose;
    uint8_t velocityScale;
    int16_t panAdjust;
    uint8_t panSourceFlags;
    char unknown[3];
} snd_LayerEntry;

/** 8-byte envelope packet (ADSR-ish curve descriptor). */
typedef struct snd_EnvelopePacket {
    uint16_t attackTime;
    uint16_t decayTime;
    uint16_t target;
    uint16_t releaseTime;
} snd_EnvelopePacket;

/** Keymap pool record: prefix + 128 note-indexed keymap entries (inline). */
typedef struct snd_AudioGroupKeymapRecord {
    int32_t stride;
    int16_t id;
    int16_t flag;
    snd_KeymapEntry entries[128];
} snd_AudioGroupKeymapRecord;

/** Layer pool record: prefix + entryCount + variable layer-entry array (inline). */
typedef struct snd_AudioGroupLayerRecord {
    int32_t stride;
    int16_t id;
    int16_t flag;
    int32_t entryCount;
    snd_LayerEntry entries[1];
} snd_AudioGroupLayerRecord;

/**
 * proj.SND per-instrument record (40 B header). Section offsets at
 * +8..+36 are BYTE offsets relative to &programsOffset
 * (= instrument base + 8); see formats/SND.md.
 */
typedef struct snd_AudioGroupInstrument {
    int32_t nextOffset; /* -1 sentinel ends the chain */
    uint16_t programByte;
    int16_t typeFlag; /* 0 = melodic / song bank, 1 = drum / song-page bank */
    int32_t programsOffset;
    int32_t samplesOffset;
    int32_t envelopesOffset;
    int32_t keymapsOffset;
    int32_t layersOffset;
    int32_t channelDescOrSongPagesOffset;
    int32_t drumDescTableOffset;
    int32_t songPageRecordsOffset;
} snd_AudioGroupInstrument;

/* ------------------------------------------------------------------ */
/*  Sample directory (sdir.SND) runtime view                          */
/* ------------------------------------------------------------------ */

/**
 * In-memory SDIR view (16 B), overlaid at byte +8 of the 24-byte
 * on-disk record (see formats/SND.md "runtime registry").
 *   field0          = (pitch << 24) | (sampleRate & 0xFFFF)
 *   endSampleAndFmt = (format << 24) | (sampleCount & 0xFFFFFF)
 */
typedef struct snd_SampleSdirEntry {
    uint32_t field0;
    uint32_t endSampleAndFmt;
    int32_t loopStartSample;
    int32_t loopLength;
} snd_SampleSdirEntry;

/** Resolved sample descriptor filled by snd_FindSample_58D5ED. */
typedef struct snd_SampleDesc {
    int32_t field0; /* packed pitch|sampleRate (from SDIR field0) */
    int32_t dataBase; /* absolute byte offset into samp.SND */
    int32_t startSample;
    uint32_t endSample; /* sample count (low 24 of endSampleAndFmt) */
    int32_t loopStartSample;
    int32_t loopLength;
    uint8_t sampleFormat; /* high byte of endSampleAndFmt */
    char pad25[3];
} snd_SampleDesc;

/**
 * 12-byte FX table record in snd_PageIdTable_7CCBE0 (MusyX sndFXStart
 * table), filled by snd_RegisterSongPage_58CEF5. 0xFF volume / pan passed to
 * snd_KeyOnPage_58ED9E select defVolume / defPan.
 */
typedef struct snd_SongPageRecord {
    uint16_t fxId; /* +0x0 */
    int16_t macroId; /* +0x2 object id (tag bits 0x4000 keymap, 0x8000 layer) */
    uint8_t maxVoices; /* +0x4 */
    uint8_t priority; /* +0x5 */
    uint8_t defVolume; /* +0x6 */
    uint8_t defPan; /* +0x7 */
    uint8_t key; /* +0x8 */
    uint8_t volGroup; /* +0x9 0x1F after registration */
    uint16_t reserved; /* +0xA */
} snd_SongPageRecord;
_Static_assert(sizeof(snd_SongPageRecord) == 12, "snd_SongPageRecord size");
_Static_assert(offsetof(snd_SongPageRecord, fxId) == 0x0, "snd_SongPageRecord.fxId");
_Static_assert(offsetof(snd_SongPageRecord, macroId) == 0x2, "snd_SongPageRecord.macroId");
_Static_assert(offsetof(snd_SongPageRecord, maxVoices) == 0x4, "snd_SongPageRecord.maxVoices");
_Static_assert(offsetof(snd_SongPageRecord, priority) == 0x5, "snd_SongPageRecord.priority");
_Static_assert(offsetof(snd_SongPageRecord, defVolume) == 0x6, "snd_SongPageRecord.defVolume");
_Static_assert(offsetof(snd_SongPageRecord, defPan) == 0x7, "snd_SongPageRecord.defPan");
_Static_assert(offsetof(snd_SongPageRecord, key) == 0x8, "snd_SongPageRecord.key");
_Static_assert(offsetof(snd_SongPageRecord, volGroup) == 0x9, "snd_SongPageRecord.volGroup");
_Static_assert(offsetof(snd_SongPageRecord, reserved) == 0xA, "snd_SongPageRecord.reserved");

/* ------------------------------------------------------------------ */
/*  Runtime registry table entries                                    */
/* ------------------------------------------------------------------ */

/** 12-byte sample registry record; dataAddr is an absolute address. */
typedef struct snd_SampleTableEntry {
    snd_SampleSdirEntry *sampleEntryPtr; /* +0x0 */
    int32_t dataAddr; /* +0x4 sample bank base + record data offset */
    uint16_t id; /* +0x8 */
    int16_t reserved; /* +0xA */
} snd_SampleTableEntry;
_Static_assert(sizeof(snd_SampleTableEntry) == 12, "snd_SampleTableEntry size");
_Static_assert(offsetof(snd_SampleTableEntry, sampleEntryPtr) == 0x0,
               "snd_SampleTableEntry.sampleEntryPtr");
_Static_assert(offsetof(snd_SampleTableEntry, dataAddr) == 0x4, "snd_SampleTableEntry.dataAddr");
_Static_assert(offsetof(snd_SampleTableEntry, id) == 0x8, "snd_SampleTableEntry.id");
_Static_assert(offsetof(snd_SampleTableEntry, reserved) == 0xA, "snd_SampleTableEntry.reserved");

typedef struct snd_LayerTableEntry {
    snd_LayerEntry *layerPtr; /* +0x0 */
    uint16_t id; /* +0x4 */
    int16_t entryCount; /* +0x6 */
} snd_LayerTableEntry;
_Static_assert(sizeof(snd_LayerTableEntry) == 8, "snd_LayerTableEntry size");
_Static_assert(offsetof(snd_LayerTableEntry, layerPtr) == 0x0, "snd_LayerTableEntry.layerPtr");
_Static_assert(offsetof(snd_LayerTableEntry, id) == 0x4, "snd_LayerTableEntry.id");
_Static_assert(offsetof(snd_LayerTableEntry, entryCount) == 0x6, "snd_LayerTableEntry.entryCount");

typedef struct snd_EnvelopeTableEntry {
    void *envelopePtr; /* +0x0 */
    uint16_t id; /* +0x4 */
    int16_t reserved; /* +0x6 */
} snd_EnvelopeTableEntry;
_Static_assert(sizeof(snd_EnvelopeTableEntry) == 8, "snd_EnvelopeTableEntry size");
_Static_assert(offsetof(snd_EnvelopeTableEntry, envelopePtr) == 0x0,
               "snd_EnvelopeTableEntry.envelopePtr");
_Static_assert(offsetof(snd_EnvelopeTableEntry, id) == 0x4, "snd_EnvelopeTableEntry.id");
_Static_assert(offsetof(snd_EnvelopeTableEntry, reserved) == 0x6, "snd_EnvelopeTableEntry.reserved");

typedef struct snd_KeymapTableEntry {
    snd_KeymapEntry *keymapPtr; /* +0x0 */
    uint16_t id; /* +0x4 */
    int16_t reserved; /* +0x6 */
} snd_KeymapTableEntry;
_Static_assert(sizeof(snd_KeymapTableEntry) == 8, "snd_KeymapTableEntry size");
_Static_assert(offsetof(snd_KeymapTableEntry, keymapPtr) == 0x0, "snd_KeymapTableEntry.keymapPtr");
_Static_assert(offsetof(snd_KeymapTableEntry, id) == 0x4, "snd_KeymapTableEntry.id");
_Static_assert(offsetof(snd_KeymapTableEntry, reserved) == 0x6, "snd_KeymapTableEntry.reserved");

typedef struct snd_ProgramTableEntry {
    snd_SoundMacroOp_t *programPtr; /* +0x0 */
    uint16_t id; /* +0x4 */
    int16_t reserved; /* +0x6 */
} snd_ProgramTableEntry;
_Static_assert(sizeof(snd_ProgramTableEntry) == 8, "snd_ProgramTableEntry size");
_Static_assert(offsetof(snd_ProgramTableEntry, programPtr) == 0x0, "snd_ProgramTableEntry.programPtr");
_Static_assert(offsetof(snd_ProgramTableEntry, id) == 0x4, "snd_ProgramTableEntry.id");
_Static_assert(offsetof(snd_ProgramTableEntry, reserved) == 0x6, "snd_ProgramTableEntry.reserved");

/** Program bucket index: {count, base} slice of snd_ProgramTable_7D83A0 per 64 ids. */
typedef struct snd_BucketIndexEntry {
    uint16_t count; /* +0x0 */
    uint16_t base; /* +0x2 */
} snd_BucketIndexEntry;
_Static_assert(sizeof(snd_BucketIndexEntry) == 4, "snd_BucketIndexEntry size");
_Static_assert(offsetof(snd_BucketIndexEntry, count) == 0x0, "snd_BucketIndexEntry.count");
_Static_assert(offsetof(snd_BucketIndexEntry, base) == 0x2, "snd_BucketIndexEntry.base");

#ifdef __cplusplus
}
#endif
