#pragma once

/**
 * @file snd_registry.h
 * @brief MusyX runtime asset registries + AudioGroup loader.
 *
 * The mixer resolves SoundMacro programs, samples, keymaps, layers,
 * envelopes and song-pages through six sorted global tables. The
 * Register / Find helpers maintain them; the AudioGroup loader
 * (snd_InitInstrument_596DB2 + snd_AgRegister*) populates them from
 * the on-disk proj/pool/sdir/samp data.
 *
 * Original source file: snd.c (binary).
 */

#include "snd/snd_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Mixer lifecycle / lock                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Create the mixer semaphore and mark the subsystem initialised.
 *
 * Minimal offline-render init: the in-engine path wires DirectSound +
 * the timer thread, neither of which the offline driver needs. This
 * just makes snd_LockMixer_598530 / snd_InitInstrument_596DB2 operate.
 *
 * @return 1 on success.
 */
int snd_OfflineInit(void);

/** @brief Tear down the offline mixer state (releases the semaphore). */
void snd_OfflineShutdown(void);

/**
 * @brief Game-thread mixer lock (recursive by counter).
 *
 * Original: snd.c
 */
void snd_LockMixer_598530(void);

/**
 * @brief Release one level of the mixer lock.
 *
 * Original: snd.c
 */
void snd_UnlockMixer_59855B(void);

/**
 * @brief Returns samplePool unchanged (sample address translation is the identity on PC).
 * @param samplePool Sample pool base.
 * @return samplePool.
 */
void *__fastcall snd_TranslateSampleAddr_59877E(void *samplePool);

/* ------------------------------------------------------------------ */
/*  Registry insert / remove                                          */
/* ------------------------------------------------------------------ */

/* All registry functions hold the mixer lock; ids compare as unsigned 16-bit. */
/**
 * @brief Insert a keymap into the id-sorted keymap registry (256 records).
 * @param id Keymap id.
 * @param keymapPtr First of the 128 snd_KeymapEntry records (one per key).
 * @return 1 on insert, 0 if the id is already present or the table is full.
 */
char __fastcall snd_RegisterKeymap_58C705(uint16_t id, snd_KeymapEntry *keymapPtr);
/**
 * @brief Remove a keymap from the registry by id.
 * @param id Keymap id.
 * @return 1 if removed, 0 if the id is not registered.
 */
char __fastcall snd_UnregisterKeymap_58C83A(uint16_t id);
/**
 * @brief Insert a layer table into the id-sorted layer registry (256 records).
 * @param id Layer id.
 * @param layerPtr First of entryCount 12-byte snd_LayerEntry records.
 * @param entryCount Number of layer entries (16-bit).
 * @return 1 on insert, 0 if the id is already present or the table is full.
 */
char __fastcall snd_RegisterLayer_58C8F2(uint16_t id, snd_LayerEntry *layerPtr, int16_t entryCount);
/**
 * @brief Remove a layer table from the registry by id.
 * @param id Layer id.
 * @return 1 if removed, 0 if the id is not registered.
 */
char __fastcall snd_UnregisterLayer_58CA38(uint16_t id);
/**
 * @brief Insert an envelope (curve) table into the id-sorted envelope registry (256 records).
 * @param id Envelope id.
 * @param envelopePtr Envelope payload (record + 8 in pool.SND).
 * @return 1 on insert, 0 if the id is already present or the table is full.
 */
char __fastcall snd_RegisterEnvelope_58CAF0(uint16_t id, snd_EnvelopePacket *envelopePtr);
/**
 * @brief Remove an envelope from the registry by id.
 * @param id Envelope id.
 * @return 1 if removed, 0 if the id is not registered.
 */
char __fastcall snd_UnregisterEnvelope_58CC25(uint16_t id);
/**
 * @brief Insert a sample into the id-sorted sample registry (256 records).
 * @param id Sample id.
 * @param sampleEntryPtr 16-byte sample descriptor inside the sdir.SND record.
 * @param dataAddr Absolute address of the sample data (sample bank base + record data offset).
 * @return 1 on insert, 0 if the id is already present or the table is full.
 */
char __fastcall snd_RegisterSample_58CCDD(uint16_t id, snd_SampleSdirEntry *sampleEntryPtr,
                                          int dataAddr);
/**
 * @brief Remove a sample from the registry by id.
 * @param id Sample id.
 * @return 1 if removed, 0 if the id is not registered.
 */
char __fastcall snd_UnregisterSample_58CE33(uint16_t id);
/**
 * @brief Insert or overwrite an FX table record in the id-sorted table.
 * @param pageId FX id.
 * @param macroId Object id the FX keys on.
 * @param keygroupVariant Record byte +7 (default pan).
 * @param keygroupId Record byte +6 (default volume).
 * @param priority Record byte +5.
 * @param byte0 Record byte +4 (max voices).
 * @param note Record byte +8 (key).
 * @return 1 on insert or overwrite, 0 if a new id does not fit.
 * @details Unlike the other registries an id that is already present is overwritten in place (returns
 *          1). volGroup is always set to 0x1F.
 */
char __fastcall snd_RegisterSongPage_58CEF5(uint16_t pageId, int16_t macroId,
                                            uint8_t keygroupVariant, uint8_t keygroupId,
                                            uint8_t priority, uint8_t byte0, uint8_t note);
/**
 * @brief Remove an FX table record by id.
 * @param pageId FX id.
 * @return 1 if removed, 0 if the id is not registered.
 */
char __fastcall snd_UnregisterSongPage_58D092(uint16_t pageId);
/**
 * @brief Insert a SoundMacro program into the bucketed program registry.
 * @param id Program id.
 * @param programPtr SoundMacro command stream (record + 8 in pool.SND).
 * @return 1 on insert, 0 if the id is already present or the table is full.
 * @details snd_ProgramTable_7D83A0 (1024 records) is id-sorted within each bucket;
 *          snd_BucketIndex_7DE920 maps id >> 6 to its {count, base} slice (512 entries, ids from 0x8000
 *          up are not bounds checked). The record is inserted into its bucket slice, the array tail
 *          shifts up and every bucket starting after this one has its base bumped. An empty bucket gets
 *          base = current record count before the capacity test.
 */
char __fastcall snd_RegisterProgram_58D154(uint16_t id, snd_SoundMacroOp_t *programPtr);
/**
 * @brief Remove a SoundMacro program from the bucketed registry.
 * @param programId Program id; unknown ids change nothing.
 * @return Always 0.
 */
char __fastcall snd_UnregisterProgram_58D33F(uint16_t programId);

/* ------------------------------------------------------------------ */
/*  Registry lookup (no lock, static key / result scratch)            */
/* ------------------------------------------------------------------ */

/**
 * @brief Binary search over a sorted array of fixed-size records.
 * @param key Key block passed as the first comparator argument.
 * @param base First record.
 * @param count Number of records; 0 returns NULL.
 * @param stride Record size in bytes.
 * @param compar cdecl comparator (key, record).
 * @return Matching record, or NULL.
 * @details Not the CRT bsearch: lo = 1, hi = count, mid = (lo + hi) >> 1, record = base + (mid - 1) *
 *          stride; compar < 0 sets hi = mid - 1, > 0 sets lo = mid + 1 (signed result).
 */
void *__fastcall snd_BSearch_58D49D(const void *key, const void *base, int count, int stride,
                                    int(__cdecl *compar)(const void *, const void *));
/**
 * @brief Find a SoundMacro program by id (bucket id >> 6, no bounds check).
 * @param programId Program id.
 * @return Command stream registered for the id, or NULL.
 */
snd_SoundMacroOp_t *__fastcall snd_FindProgram_58D53C(uint16_t programId);
/**
 * @brief Resolve a sample id to a sample descriptor.
 * @param sampleId Sample id.
 * @param outDescPtr Receives the descriptor.
 * @return 0 on a hit, -1 if the id is not registered.
 * @details On a hit fills field0 (u16 rate, root key in the top byte), dataBase = registered data
 *          address, startSample = 0, endSample = low 24 bits of the descriptor's dword 1, sampleFormat
 *          = its top byte, loop start / length. The pad bytes are not written.
 */
int __fastcall snd_FindSample_58D5ED(uint16_t sampleId, snd_SampleDesc *outDescPtr);
/**
 * @brief Find an envelope (curve) table by id.
 * @param envelopeId Envelope id.
 * @return Payload registered for the id, or NULL.
 */
void *__fastcall snd_FindEnvelope_58D6CA(uint16_t envelopeId);
/**
 * @brief Find a keymap by id.
 * @param keymapId Keymap id.
 * @return First of the 128 key entries, or NULL.
 */
snd_KeymapEntry *__fastcall snd_FindKeymap_58D717(uint16_t keymapId);
/**
 * @brief Find a layer table by id.
 * @param layerId Layer id.
 * @param outEntryCount Receives the entry count (written only on a hit).
 * @return First layer entry, or NULL.
 */
snd_LayerEntry *__fastcall snd_FindLayer_58D77F(uint16_t layerId, uint16_t *outEntryCount);
/**
 * @brief Find an FX table record by id.
 * @param pageId FX id.
 * @return The record, or NULL.
 */
snd_SongPageRecord *__fastcall snd_FindSongPage_58D7F9(uint16_t pageId);

/* ------------------------------------------------------------------ */
/*  AudioGroup loader                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise an instrument from project data, populating the runtime registries.
 * @param projData proj.SND base.
 * @param groupId AudioGroup id to load.
 * @param sampleData samp.SND base.
 * @param sdirTable sdir.SND records.
 * @param samplePool pool.SND header.
 * @return 1 if found + registered, 0 otherwise.
 * @details Walks the proj.SND group chain for the group whose id matches @p groupId, pushes it on the
 *          16-entry snd_LoadedInstruments_7C3B80 stack (no bounds check) and registers its programs /
 *          samples / envelopes / keymaps / layers (and song pages for type-1 groups).
 */
char __fastcall snd_InitInstrument_596DB2(snd_AudioGroupInstrument *projData, uint16_t groupId,
                                          void *sampleData, uint16_t *sdirTable,
                                          snd_AudioGroupPoolHeader *samplePool);

/* AudioGroup bank-data pointers (snd_audiogroup.c). audio_Init loads the
 * proj/pool/sdir/samp .SND resources into these; snd_InitInstrument +
 * audio_SetInstrument read them. Zero-initialised. */
extern snd_AudioGroupInstrument *snd_ProjData_707A8C;   /* proj.SND */
extern snd_AudioGroupPoolHeader *snd_PoolData_707A90;   /* pool.SND */
extern uint16_t                 *snd_SdirData_707ABC;   /* sdir.SND */
extern void                     *snd_SampData_64AE70;   /* samp.SND (persistent) */

char snd_UninitInstrument_596F38(void);

/**
 * @brief Register every program named in an AudioGroup id list.
 * @param idList 0xFFFF-terminated u16 list inside the AudioGroup record.
 * @param agBase pool.SND header.
 *
 * Original: snd.c
 */
void __fastcall snd_AgRegisterPrograms_596EC5(uint16_t *idList, snd_AudioGroupPoolHeader *agBase);
/**
 * @brief Register every sample named in an AudioGroup id list with its absolute data address.
 * @param idList 0xFFFF-terminated u16 list inside the AudioGroup record.
 * @param sampleData samp.SND base.
 * @param sdirTable sdir.SND records.
 */
void __fastcall snd_AgRegisterSampleTables_596C13(uint16_t *idList, void *sampleData,
                                                  uint16_t *sdirTable);
/**
 * @brief Register every envelope named in an AudioGroup id list.
 * @param idList 0xFFFF-terminated u16 list inside the AudioGroup record.
 * @param agBase pool.SND header.
 * @details Ids the pool.SND envelope section does not contain are skipped.
 */
void __fastcall snd_AgRegisterEnvelopes_596A6E(uint16_t *idList, snd_AudioGroupPoolHeader *agBase);
/**
 * @brief Register every keymap named in an AudioGroup id list.
 * @param idList 0xFFFF-terminated u16 list inside the AudioGroup record.
 * @param agBase pool.SND header.
 */
void __fastcall snd_AgRegisterKeymaps_596B23(uint16_t *idList, snd_AudioGroupPoolHeader *agBase);
/**
 * @brief Register every layer table named in an AudioGroup id list.
 * @param idList 0xFFFF-terminated u16 list inside the AudioGroup record.
 * @param agBase pool.SND header.
 */
void __fastcall snd_AgRegisterLayers_596B97(uint16_t *idList, snd_AudioGroupPoolHeader *agBase);
/**
 * @brief Register every song page of an AudioGroup song page block.
 * @param songPageHeader Song page block inside the AudioGroup record (ECX).
 * @details The block is {u16 count, u16 pad} followed by count 12-byte records {u16 pageId, u16
 *          macroId, u8 byte0, u8 priority, u8 keygroupId, u8 keygroupVariant, u8 note, 3 pad}.
 */
void __fastcall snd_AgRegisterSongPages_596CDC(uint16_t *songPageHeader);
/**
 * @brief Clear the loaded audio-group stack (count = 0).
 */
void snd_ResetLoadedInstrumentCount_596A60(void);
/**
 * @brief Dead stub; returns 0 (__fastcall, two stack arguments).
 */
char __fastcall snd_sub_5970F6(int a1, uint16_t a2, int a3, int a4);

/* Loaded audio-group stack (LIFO; 16 entries in the original, no bound check). */
extern snd_AudioGroupInstrument *snd_LoadedInstruments_7C3B80[16];

/* ------------------------------------------------------------------ */
/*  Registry globals (shared with the mixer / VM)                     */
/* ------------------------------------------------------------------ */

extern uint8_t snd_Initialized_6E1940;
extern int snd_SampleCount_7CD7E0;
extern int snd_LayerCount_7CD7E4;
extern int snd_EnvelopeCount_7D0E40;
extern int snd_KeymapCount_7D1740;
extern int snd_ProgramCount_7D8380;
extern int snd_PageIdTableCount_7CCBC4;
extern int16_t snd_LoadedInstrumentCount_7C3BC0;

extern snd_SampleTableEntry snd_SampleTable_7CE000[256];
extern snd_LayerTableEntry snd_LayerTable_7CD800[256];
extern snd_EnvelopeTableEntry snd_EnvelopeTable_7D0E60[256];
extern snd_KeymapTableEntry snd_KeymapTable_7D1760[256];
extern snd_ProgramTableEntry snd_ProgramTable_7D83A0[1024];
extern snd_BucketIndexEntry snd_BucketIndex_7DE920[512];
extern snd_SongPageRecord snd_PageIdTable_7CCBE0[256];

#ifdef __cplusplus
}
#endif
