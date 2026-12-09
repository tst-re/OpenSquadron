#pragma once

/**
 * @file snd_vm.h
 * @brief SoundMacro bytecode VM -- per-voice interpreter (snd_Voice +
 *        snd_VmStep_59257C + opcode handlers).
 *
 * Each voice carries a programBase/programPC into a SoundMacro program
 * (8-byte opcode words). The per-tick-block driver
 * (snd_UpdateVoicesAndRamps_5914B1) steps every active voice once; the VM
 * executes opcodes until a handler yields (returns non-zero), driving
 * the mixer channel via the chan-iface bridge.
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
/*  snd_Voice sub-structures (EXE_types.h layouts)                     */
/* ------------------------------------------------------------------ */

typedef struct snd_VidRecord {
    struct snd_VidRecord *next;
    struct snd_VidRecord *prev;
    unsigned int vid;
    unsigned int headSlot;
} snd_VidRecord;

/** Controller LFO (lfo0 / lfo1): 16.8 ms phase and period, sine output. */
typedef struct snd_VoiceLfo {
    unsigned int phase; /* +0 */
    unsigned int period; /* +4 0 = LFO off */
    int16_t output; /* +8 -4095..4095 */
    int16_t pad; /* +10 */
} snd_VoiceLfo; /* 12 B */
_Static_assert(sizeof(snd_VoiceLfo) == 0xC, "snd_VoiceLfo size");
_Static_assert(offsetof(snd_VoiceLfo, phase) == 0x0, "snd_VoiceLfo.phase");
_Static_assert(offsetof(snd_VoiceLfo, period) == 0x4, "snd_VoiceLfo.period");
_Static_assert(offsetof(snd_VoiceLfo, output) == 0x8, "snd_VoiceLfo.output");
_Static_assert(offsetof(snd_VoiceLfo, pad) == 0xA, "snd_VoiceLfo.pad");

/** Vibrato LFO: same phase / period as snd_VoiceLfo, output kept as 32 bits. */
typedef struct snd_VoiceVibratoLfo {
    int phase; /* +0 */
    int period; /* +4 */
    int output; /* +8 sign-extended LUT sample */
} snd_VoiceVibratoLfo; /* 12 B */
_Static_assert(sizeof(snd_VoiceVibratoLfo) == 0xC, "snd_VoiceVibratoLfo size");
_Static_assert(offsetof(snd_VoiceVibratoLfo, phase) == 0x0, "snd_VoiceVibratoLfo.phase");
_Static_assert(offsetof(snd_VoiceVibratoLfo, period) == 0x4, "snd_VoiceVibratoLfo.period");
_Static_assert(offsetof(snd_VoiceVibratoLfo, output) == 0x8, "snd_VoiceVibratoLfo.output");

/** One controller-routing source: {source code, combine op, 8.8 weight}. */
typedef struct snd_VoiceCcRoutingEntry {
    uint8_t sourceCode; /* +0 MIDI CC number or special source 0x80..0xA1 */
    uint8_t combine; /* +1 0 replace, 1 add, 2 multiply, other = keep */
    int16_t weight; /* +2 8.8 (0x100 = 1.0) */
} snd_VoiceCcRoutingEntry; /* 4 B */
_Static_assert(sizeof(snd_VoiceCcRoutingEntry) == 0x4, "snd_VoiceCcRoutingEntry size");
_Static_assert(offsetof(snd_VoiceCcRoutingEntry, sourceCode) == 0x0, "snd_VoiceCcRoutingEntry.sourceCode");
_Static_assert(offsetof(snd_VoiceCcRoutingEntry, combine) == 0x1, "snd_VoiceCcRoutingEntry.combine");
_Static_assert(offsetof(snd_VoiceCcRoutingEntry, weight) == 0x2, "snd_VoiceCcRoutingEntry.weight");

/** One controller-selection list (up to 4 sources). */
typedef struct snd_VoiceCcRoutingRecord {
    snd_VoiceCcRoutingEntry entries[4]; /* +0 */
    uint8_t entryCount; /* +0x10 */
    uint8_t pad17; /* +0x11 */
} snd_VoiceCcRoutingRecord; /* 18 B */
_Static_assert(sizeof(snd_VoiceCcRoutingRecord) == 0x12, "snd_VoiceCcRoutingRecord size");
_Static_assert(offsetof(snd_VoiceCcRoutingRecord, entries) == 0x0, "snd_VoiceCcRoutingRecord.entries");
_Static_assert(offsetof(snd_VoiceCcRoutingRecord, entryCount) == 0x10, "snd_VoiceCcRoutingRecord.entryCount");
_Static_assert(offsetof(snd_VoiceCcRoutingRecord, pad17) == 0x11, "snd_VoiceCcRoutingRecord.pad17");

/** Voice +0xBE..+0x163 viewed as one block (outputVolume, 9 lists, pad). */
typedef struct snd_VoiceCcRoutingBlock {
    char head[2]; /* +0 */
    snd_VoiceCcRoutingRecord records[9]; /* +2 */
    char trailer[2]; /* +0xA4 */
} snd_VoiceCcRoutingBlock; /* 166 B */
_Static_assert(sizeof(snd_VoiceCcRoutingBlock) == 0xA6, "snd_VoiceCcRoutingBlock size");
_Static_assert(offsetof(snd_VoiceCcRoutingBlock, head) == 0x0, "snd_VoiceCcRoutingBlock.head");
_Static_assert(offsetof(snd_VoiceCcRoutingBlock, records) == 0x2, "snd_VoiceCcRoutingBlock.records");
_Static_assert(offsetof(snd_VoiceCcRoutingBlock, trailer) == 0xA4, "snd_VoiceCcRoutingBlock.trailer");

/** Voice +0x74..+0x93: vibrato LFO and modulation state. */
typedef struct snd_VoicePad116 {
    snd_VoiceVibratoLfo vibratoLfo; /* +0 (+0x74) */
    uint8_t vibratoSemitones; /* +0xC (+0x80) */
    uint8_t vibratoCents; /* +0xD (+0x81) */
    char pad14[2]; /* +0xE */
    int pitchSweepAdd[2]; /* +0x10 (+0x84) per-step sweep delta, 16.16 */
    int volFadeSlope; /* +0x18 (+0x8C) */
    int volFadeTarget; /* +0x1C (+0x90) */
} snd_VoicePad116; /* 32 B */
_Static_assert(sizeof(snd_VoicePad116) == 0x20, "snd_VoicePad116 size");
_Static_assert(offsetof(snd_VoicePad116, vibratoLfo) == 0x0, "snd_VoicePad116.vibratoLfo");
_Static_assert(offsetof(snd_VoicePad116, vibratoSemitones) == 0xC, "snd_VoicePad116.vibratoSemitones");
_Static_assert(offsetof(snd_VoicePad116, vibratoCents) == 0xD, "snd_VoicePad116.vibratoCents");
_Static_assert(offsetof(snd_VoicePad116, pad14) == 0xE, "snd_VoicePad116.pad14");
_Static_assert(offsetof(snd_VoicePad116, pitchSweepAdd) == 0x10, "snd_VoicePad116.pitchSweepAdd");
_Static_assert(offsetof(snd_VoicePad116, volFadeSlope) == 0x18, "snd_VoicePad116.volFadeSlope");
_Static_assert(offsetof(snd_VoicePad116, volFadeTarget) == 0x1C, "snd_VoicePad116.volFadeTarget");

/**
 * Voice +0xA0..+0xB5: portamento mode, pan / volume fade timers and the
 * cached pitch wheel. align(2) with unaligned ints in the binary, so it is
 * packed to 2 and stays 22 B inside snd_Voice.
 */
#pragma pack(push, 2)
typedef struct snd_VoicePad160 {
    uint8_t portamentoMode; /* +0 (+0xA0) 1 = glide from the last note */
    char pad1[3]; /* +1 */
    unsigned int panFadeTime; /* +4 (+0xA4) */
    int panFadeTarget; /* +8 (+0xA8) */
    uint8_t pitchSweepCountdown[2]; /* +0xC (+0xAC) */
    char pad14[2]; /* +0xE */
    int volFadeTime; /* +0x10 (+0xB0) */
    uint16_t cachedPitchWheel; /* +0x14 (+0xB4) */
} snd_VoicePad160; /* 22 B */
#pragma pack(pop)
_Static_assert(sizeof(snd_VoicePad160) == 0x16, "snd_VoicePad160 size");
_Static_assert(offsetof(snd_VoicePad160, portamentoMode) == 0x0, "snd_VoicePad160.portamentoMode");
_Static_assert(offsetof(snd_VoicePad160, pad1) == 0x1, "snd_VoicePad160.pad1");
_Static_assert(offsetof(snd_VoicePad160, panFadeTime) == 0x4, "snd_VoicePad160.panFadeTime");
_Static_assert(offsetof(snd_VoicePad160, panFadeTarget) == 0x8, "snd_VoicePad160.panFadeTarget");
_Static_assert(offsetof(snd_VoicePad160, pitchSweepCountdown) == 0xC, "snd_VoicePad160.pitchSweepCountdown");
_Static_assert(offsetof(snd_VoicePad160, pad14) == 0xE, "snd_VoicePad160.pad14");
_Static_assert(offsetof(snd_VoicePad160, volFadeTime) == 0x10, "snd_VoicePad160.volFadeTime");
_Static_assert(offsetof(snd_VoicePad160, cachedPitchWheel) == 0x14, "snd_VoicePad160.cachedPitchWheel");

/* ------------------------------------------------------------------ */
/*  snd_Voice (380 B) -- VM + voice-pool state                        */
/* ------------------------------------------------------------------ */

typedef struct snd_Voice {
    snd_SoundMacroOp_t *programBase; /* +0x00 0 = slot free */
    snd_SoundMacroOp_t *programPC; /* +0x04 */
    snd_SoundMacroOp_t *returnBase; /* +0x08 one-level return point (op 0x06 / 0x01) */
    snd_SoundMacroOp_t *returnPC; /* +0x0C */
    int childHandle; /* +0x10 vid of the voice started by op 0x08 */
    int parentHandle; /* +0x14 vid of the voice that started this one */
    snd_VidRecord *vidRec; /* +0x18 */
    snd_SoundMacroOp_t *trapBase; /* +0x1C key-off trap (op 0x28) */
    snd_SoundMacroOp_t *trapPC; /* +0x20 */
    unsigned int flags; /* +0x24 */
    unsigned int age; /* +0x28 16.16 steal score */
    uint16_t ageCountSpeed; /* +0x2C */
    uint8_t priority; /* +0x2E */
    uint8_t voiceCcOverrideIdx; /* +0x2F */
    unsigned int volume; /* +0x30 16.16, 0..0x7F0000 */
    unsigned int startVolume; /* +0x34 key-on velocity << 16 */
    int pan; /* +0x38 16.16, 0..0x7F0000 */
    int panFadeSlope; /* +0x3C */
    int waitTimer; /* +0x40 wait / start-delay countdown, 0xFFFF = forever */
    int pitchSweep[2]; /* +0x44 sweep accumulators, 16.16 */
    uint8_t pitchSweepTimes[2]; /* +0x4C sweep step counts */
    uint8_t keygroupId; /* +0x4E MIDI channel, 0xFF = none */
    uint8_t keygroupVariant; /* +0x4F */
    uint8_t streamFlag; /* +0x50 */
    char pad81; /* +0x51 */
    int16_t keyOnNote; /* +0x52 */
    uint16_t currentNote; /* +0x54 */
    uint8_t velocity; /* +0x56 */
    uint8_t startPan; /* +0x57 */
    uint8_t midiChan; /* +0x58 */
    uint8_t midiVariant; /* +0x59 */
    uint8_t pendingCcOverrideIdx; /* +0x5A */
    char pad91; /* +0x5B */
    int sampleDataBase; /* +0x5C */
    unsigned int rootKeyRate; /* +0x60 (root key << 24) | sample rate */
    unsigned int vidHandle; /* +0x64 slot | (note << 8) | (macroId << 16) */
    int16_t macroId16; /* +0x68 */
    char pad106[2]; /* +0x6A */
    uint16_t loopCountdown; /* +0x6C op 0x05 counter */
    uint8_t pitchWheelRange[2]; /* +0x6E [0] down, [1] up, semitones */
    int targetPitch; /* +0x70 16.16, high word = Q4.12 rate */
    snd_VoicePad116 mod; /* +0x74 */
    unsigned int portamentoElapsed; /* +0x94 */
    unsigned int portamentoTotal; /* +0x98 */
    int portamentoStartPitch; /* +0x9C */
    snd_VoicePad160 fade; /* +0xA0 */
    uint16_t rootObjectId; /* +0xB6 */
    char pad184; /* +0xB8 */
    uint8_t streamSlotInUse; /* +0xB9 */
    uint8_t volumeGroup; /* +0xBA snd_CcRamps_7D7E80 index */
    uint8_t pendingVolumeGroup; /* +0xBB */
    int8_t detune; /* +0xBC cents */
    uint8_t lastNote; /* +0xBD */
    uint16_t outputVolume; /* +0xBE */
    snd_VoiceCcRoutingRecord ccRoutes[9]; /* +0xC0 */
    char pad162[2]; /* +0x162 */
    snd_VoiceLfo lfo0; /* +0x164 */
    snd_VoiceLfo lfo1; /* +0x170 */
} snd_Voice;
_Static_assert(sizeof(snd_Voice) == 0x17C, "snd_Voice size");
_Static_assert(offsetof(snd_Voice, programBase) == 0x00, "snd_Voice.programBase");
_Static_assert(offsetof(snd_Voice, programPC) == 0x04, "snd_Voice.programPC");
_Static_assert(offsetof(snd_Voice, returnBase) == 0x08, "snd_Voice.returnBase");
_Static_assert(offsetof(snd_Voice, returnPC) == 0x0C, "snd_Voice.returnPC");
_Static_assert(offsetof(snd_Voice, childHandle) == 0x10, "snd_Voice.childHandle");
_Static_assert(offsetof(snd_Voice, parentHandle) == 0x14, "snd_Voice.parentHandle");
_Static_assert(offsetof(snd_Voice, vidRec) == 0x18, "snd_Voice.vidRec");
_Static_assert(offsetof(snd_Voice, trapBase) == 0x1C, "snd_Voice.trapBase");
_Static_assert(offsetof(snd_Voice, trapPC) == 0x20, "snd_Voice.trapPC");
_Static_assert(offsetof(snd_Voice, flags) == 0x24, "snd_Voice.flags");
_Static_assert(offsetof(snd_Voice, age) == 0x28, "snd_Voice.age");
_Static_assert(offsetof(snd_Voice, ageCountSpeed) == 0x2C, "snd_Voice.ageCountSpeed");
_Static_assert(offsetof(snd_Voice, priority) == 0x2E, "snd_Voice.priority");
_Static_assert(offsetof(snd_Voice, voiceCcOverrideIdx) == 0x2F, "snd_Voice.voiceCcOverrideIdx");
_Static_assert(offsetof(snd_Voice, volume) == 0x30, "snd_Voice.volume");
_Static_assert(offsetof(snd_Voice, startVolume) == 0x34, "snd_Voice.startVolume");
_Static_assert(offsetof(snd_Voice, pan) == 0x38, "snd_Voice.pan");
_Static_assert(offsetof(snd_Voice, panFadeSlope) == 0x3C, "snd_Voice.panFadeSlope");
_Static_assert(offsetof(snd_Voice, waitTimer) == 0x40, "snd_Voice.waitTimer");
_Static_assert(offsetof(snd_Voice, pitchSweep) == 0x44, "snd_Voice.pitchSweep");
_Static_assert(offsetof(snd_Voice, pitchSweepTimes) == 0x4C, "snd_Voice.pitchSweepTimes");
_Static_assert(offsetof(snd_Voice, keygroupId) == 0x4E, "snd_Voice.keygroupId");
_Static_assert(offsetof(snd_Voice, keygroupVariant) == 0x4F, "snd_Voice.keygroupVariant");
_Static_assert(offsetof(snd_Voice, streamFlag) == 0x50, "snd_Voice.streamFlag");
_Static_assert(offsetof(snd_Voice, pad81) == 0x51, "snd_Voice.pad81");
_Static_assert(offsetof(snd_Voice, keyOnNote) == 0x52, "snd_Voice.keyOnNote");
_Static_assert(offsetof(snd_Voice, currentNote) == 0x54, "snd_Voice.currentNote");
_Static_assert(offsetof(snd_Voice, velocity) == 0x56, "snd_Voice.velocity");
_Static_assert(offsetof(snd_Voice, startPan) == 0x57, "snd_Voice.startPan");
_Static_assert(offsetof(snd_Voice, midiChan) == 0x58, "snd_Voice.midiChan");
_Static_assert(offsetof(snd_Voice, midiVariant) == 0x59, "snd_Voice.midiVariant");
_Static_assert(offsetof(snd_Voice, pendingCcOverrideIdx) == 0x5A, "snd_Voice.pendingCcOverrideIdx");
_Static_assert(offsetof(snd_Voice, pad91) == 0x5B, "snd_Voice.pad91");
_Static_assert(offsetof(snd_Voice, sampleDataBase) == 0x5C, "snd_Voice.sampleDataBase");
_Static_assert(offsetof(snd_Voice, rootKeyRate) == 0x60, "snd_Voice.rootKeyRate");
_Static_assert(offsetof(snd_Voice, vidHandle) == 0x64, "snd_Voice.vidHandle");
_Static_assert(offsetof(snd_Voice, macroId16) == 0x68, "snd_Voice.macroId16");
_Static_assert(offsetof(snd_Voice, pad106) == 0x6A, "snd_Voice.pad106");
_Static_assert(offsetof(snd_Voice, loopCountdown) == 0x6C, "snd_Voice.loopCountdown");
_Static_assert(offsetof(snd_Voice, pitchWheelRange) == 0x6E, "snd_Voice.pitchWheelRange");
_Static_assert(offsetof(snd_Voice, targetPitch) == 0x70, "snd_Voice.targetPitch");
_Static_assert(offsetof(snd_Voice, mod) == 0x74, "snd_Voice.mod");
_Static_assert(offsetof(snd_Voice, portamentoElapsed) == 0x94, "snd_Voice.portamentoElapsed");
_Static_assert(offsetof(snd_Voice, portamentoTotal) == 0x98, "snd_Voice.portamentoTotal");
_Static_assert(offsetof(snd_Voice, portamentoStartPitch) == 0x9C, "snd_Voice.portamentoStartPitch");
_Static_assert(offsetof(snd_Voice, fade) == 0xA0, "snd_Voice.fade");
_Static_assert(offsetof(snd_Voice, rootObjectId) == 0xB6, "snd_Voice.rootObjectId");
_Static_assert(offsetof(snd_Voice, pad184) == 0xB8, "snd_Voice.pad184");
_Static_assert(offsetof(snd_Voice, streamSlotInUse) == 0xB9, "snd_Voice.streamSlotInUse");
_Static_assert(offsetof(snd_Voice, volumeGroup) == 0xBA, "snd_Voice.volumeGroup");
_Static_assert(offsetof(snd_Voice, pendingVolumeGroup) == 0xBB, "snd_Voice.pendingVolumeGroup");
_Static_assert(offsetof(snd_Voice, detune) == 0xBC, "snd_Voice.detune");
_Static_assert(offsetof(snd_Voice, lastNote) == 0xBD, "snd_Voice.lastNote");
_Static_assert(offsetof(snd_Voice, outputVolume) == 0xBE, "snd_Voice.outputVolume");
_Static_assert(offsetof(snd_Voice, ccRoutes) == 0xC0, "snd_Voice.ccRoutes");
_Static_assert(offsetof(snd_Voice, pad162) == 0x162, "snd_Voice.pad162");
_Static_assert(offsetof(snd_Voice, lfo0) == 0x164, "snd_Voice.lfo0");
_Static_assert(offsetof(snd_Voice, lfo1) == 0x170, "snd_Voice.lfo1");

/* ------------------------------------------------------------------ */
/*  VM globals                                                        */
/* ------------------------------------------------------------------ */

extern snd_Voice snd_Voices_7D1F80[64];
extern snd_SoundMacroOp_t snd_VmCurrentOp_6E18E0; /* per-dispatch scratch */
extern int snd_PortamentoStep_6E14C8;
/* 16 entries are used (the other accessors mask the id with 0xF); op 0x32
 * writes with an unmasked byte id, so the array spans all 256 ids. */
extern uint8_t snd_ChannelFlags_7D1F60[256];

/* ------------------------------------------------------------------ */
/*  VM step + entry                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Run one tick of a voice's SoundMacro program.
 * @param vox Voice with programBase != NULL.
 */
void __fastcall snd_VmStep_59257C(snd_Voice *vox);

/**
 * @brief Convert a millisecond duration to the VM fixed time unit, in place.
 * @param duration In/out: milliseconds on entry, 1/256 ms on return.
 */
void __fastcall snd_VmMsToFixedTime_58F8AF(unsigned int *duration);

/**
 * @brief Convert a tick duration to the VM fixed time unit, in place.
 * @param duration In/out: ticks on entry, fixed time on return.
 * @param vox Voice whose tempo slot (keygroupVariant) scales the ticks.
 * @return The converted value.
 * @details duration = ((duration * 32000) / snd_LookupTempoScalar_58BAD4(vox)) << 3, all unsigned.
 */
unsigned int __fastcall snd_VmTicksToFixedTime_58F8C7(unsigned int *duration, snd_Voice *vox);

/* ------------------------------------------------------------------ */
/*  Voice allocation + vid ring (snd_voice.c)                         */
/* ------------------------------------------------------------------ */

extern snd_VidRecord *snd_VidRing_6E1480;
extern snd_VidRecord *snd_VidFreeHead_6E14A4;
extern snd_VidRecord snd_VidRecPool_6E14D0[64];
extern char snd_StreamActive_6E1924;
/* Voice-class caps, written by snd_Initialize/snd_Startup from the
 * per-screen sound config. Single definition in snd_voice.c; the binary
 * types both as unsigned __int8 (byte stores at 0x593C6C / 0x593C75). */
extern uint8_t snd_MaxStreamingVoices_7CCBC8;
extern uint8_t snd_MaxMelodicVoices_7DE910;

/**
 * @brief Thread the 64 vid records into a free list.
 * @return Last record of the pool.
 *
 * Original: snd.c
 */
snd_VidRecord *snd_InitVidPool_593A7D(void);
/* Voice pool + vid ring (snd_voice.c); __thiscall ones take the voice in ECX. */
/**
 * @brief Unlink a voice from its vid chain.
 * @param self Voice to detach.
 * @details No-op if vidHandle == -1. A voice with a parent is spliced out of the chain. A chain head
 *          with a child hands the vid record to the child; a lone head returns its record from the
 *          sorted ring to the free list. The voice's own links and vidRec are left stale. Caller holds
 *          the lock.
 */
void __fastcall snd_DetachVoice_58D82C(snd_Voice *self);
/**
 * @brief Allocate a vid record for a chain-head voice and insert it into the ascending vid ring.
 * @param self Head voice; its vidHandle is stored in rec->headSlot.
 * @return New vid, or -1 if the 64-record pool is empty.
 * @details vid = NextVid(); while walking the ring an equal vid takes NextVid() again (no rescan).
 *          Caller holds the lock.
 */
unsigned int __fastcall snd_AssignNewVid_58D978(snd_Voice *self);
/**
 * @brief Find a vid record in the ascending vid ring.
 * @param vid Vid number.
 * @return Record or NULL (early exit once rec->vid > vid, unsigned).
 *
 * Original: snd.c
 */
snd_VidRecord *__fastcall snd_FindVidRec_58DABB(unsigned int vid);
/**
 * @brief Map a vid to the vidHandle of its chain-head voice.
 * @param vid Vid number.
 * @return rec->headSlot (voice handle, low byte = slot) or -1.
 */
int __fastcall snd_FindVoiceVid_58DA8C(unsigned int vid);
/**
 * @brief Choose a voice slot for a new key-on, stealing if a cap is reached.
 * @param priority Priority of the new voice.
 * @param maxVoices Max concurrent voices with this rootId (0xFF = no limit).
 * @param rootId Requested object id the per-id cap counts.
 * @param isSfx Voice class: 1 = SFX / stream (cap snd_MaxStreamingVoices_7CCBC8), 0 = music (cap
 *       snd_MaxMelodicVoices_7DE910).
 * @return Slot index or -1.
 */
int __fastcall snd_PickVictimVoice_58DB01(uint8_t priority, uint8_t maxVoices, uint16_t rootId,
                                          uint8_t isSfx);
/**
 * @brief Return the last output volume of a vid's chain-head voice.
 * @param vid Vid number.
 * @return outputVolume of the head voice, or 0 if there is no voice, the handle is stale or the start
 *         is still pending (flags & 2).
 */
uint16_t __fastcall snd_GetVidVolume_58E098(unsigned int vid);
/**
 * @brief Release one voice slot back to the free pool.
 * @param voice Voice slot in snd_Voices_7D1F80 (ECX).
 * @details Detaches the voice from its vid ring, then vidHandle = -1, programBase = 0, flags &= ~3 (low
 *          byte only), priority = 0, age = 0.
 */
void __fastcall snd_FreeVoiceSlot_592E70(snd_Voice *voice);
/**
 * @brief Kill every voice that belongs to one vid group.
 * @param vidHandle Vid group id (ECX).
 * @return 0 if at least one voice matched, else -1.
 * @details Does nothing unless initialised. Starts from snd_FindVoiceVid_58DA8C(vid) and walks the
 *          voice chain; for each voice whose vidHandle equals the current chain value: frees the slot
 *          when programBase != 0, then stops its hardware channel.
 */
int __fastcall snd_KillVidVoices_592EB5(unsigned int vidHandle);

/**
 * @brief Key on one SoundMacro voice.
 * @param packedDesc maxVoices | priority << 8 | macroId << 16.
 * @param key Note; bit 7 = SFX class.
 * @param startStep Initial VM PC = program + startStep.
 * @param allocateVid Non-zero -> return a new vid.
 * @return vid (or the raw voice handle if allocateVid == 0), -1 on failure.
 */
unsigned int __fastcall snd_KeyOnSoundMacro_58E3C4(int packedDesc, uint16_t rootId, uint8_t key,
                                                   uint8_t volume, uint8_t pan, uint8_t midiChan,
                                                   uint8_t midiSet, uint16_t startStep,
                                                   uint8_t ccOverrideIdx, uint8_t allocateVid,
                                                   uint8_t vGroup);

/**
 * @brief Return the current portamento pitch and advance the glide clock.
 * @param vox Voice.
 * @return Q16 pitch.
 * @details Only when flags & 0x800 and portamentoElapsed < portamentoTotal (unsigned): frac = (elapsed
 *          << 8) / (total >> 8) (unsigned; divides by zero if total < 256), result = (start >> 16) *
 *          (0x10000 - frac) + (target >> 16) * frac, then elapsed += snd_PortamentoStep_6E14C8.
 */
int __fastcall snd_LerpPitchPortamento_58DFE8(snd_Voice *vox);

/* ------------------------------------------------------------------ */
/*  CC + keygroup state storage (snd_ccroute.c)                       */
/* ------------------------------------------------------------------ */

/* NOTE: the SHARED pools are indexed by voice slot [0, 64) (streaming voices
 * set midiChan = slot, variant = 0xFF); only the KEYED pools are per-MIDI-
 * channel [0, 16). See snd_ccroute.c for the binary extents. */
extern char snd_VoiceCcShared_7CEC40[64][0x86];
extern char snd_VoiceCcKeyed_7DA3C0[8][16][0x86];
extern uint8_t snd_KeygroupLastNoteShared_7DE6C0[64];
extern uint8_t snd_KeygroupLastNoteKeyed_7D0DC0[8][16];
extern uint8_t snd_KeygroupVoiceStateShared_7D1680[64];
extern uint8_t snd_KeygroupVoiceStateKeyed_7D16C0[8][16];

/**
 * @brief Store one 7-bit CC value (value & 0x7F) in the shared (variant 0xFF) or keyed pool.
 * @param ccNum CC slot 0..0x85 (not range checked).
 * @param channel Voice slot (shared) or MIDI channel 0..15 (keyed).
 * @param variant 0xFF = shared pool, else 0..7.
 * @param value Value; bits 0..6 are kept.
 */
void __fastcall snd_VoiceCcWrite_58BB0F(uint8_t ccNum, uint8_t channel, uint8_t variant,
                                        char value);
/**
 * @brief Remember the last note played in a keygroup.
 * @param keygroupId Voice slot (shared) or MIDI channel (keyed).
 * @param keygroupVariant 0xFF = shared pool, else 0..7.
 * @param note Note number, 0xFF = none.
 */
void __fastcall snd_KeygroupSetLastNote_58BB97(uint8_t keygroupId, uint8_t keygroupVariant,
                                               uint8_t note);
/**
 * @brief Read the last note of a keygroup.
 * @param keygroupId Voice slot (shared) or MIDI channel (keyed).
 * @param keygroupVariant 0xFF = shared pool, else 0..7.
 * @return Stored note byte (0xFF when none).
 */
char __fastcall snd_KeygroupGetLastNote_58BBEB(uint8_t keygroupId, uint8_t keygroupVariant);
/**
 * @brief Store the per-keygroup voice state byte (1 = portamento glide armed).
 * @param keygroupId Voice slot (shared) or MIDI channel (keyed).
 * @param keygroupVariant 0xFF = shared pool, else 0..7.
 * @param mode State byte.
 */
void __fastcall snd_KeygroupSetVoiceState_58BC36(uint8_t keygroupId, uint8_t keygroupVariant,
                                                 uint8_t mode);
/**
 * @brief Read the per-keygroup voice state byte.
 * @param keygroupId Voice slot (shared) or MIDI channel (keyed).
 * @param keygroupVariant 0xFF = shared pool, else 0..7.
 * @return Stored state byte.
 */
char __fastcall snd_KeygroupGetVoiceState_58BC8A(uint8_t keygroupId, uint8_t keygroupVariant);
/**
 * @brief Reset one channel's CC table and keygroup scratch to defaults.
 * @param channel Voice slot (shared) or MIDI channel (keyed).
 * @param variant 0xFF = shared pool, else 0..7.
 * @details Zeroes the 0x86 CC bytes of (channel, variant), then writes CC 0x07 = 127 (volume), 0x0A =
 *          64 (pan), 0x80 = 64 / 0x81 = 0 (pitch wheel MSB / LSB, centre 0x2000), 0x40 = 0 (sustain),
 *          0x41 = 0 (portamento), 0x5B = 0 (reverb send), 0x83 = 0 (aux send 1), 0x84 = 64 (pitch
 *          scale, 0x2000 = 1.0), 0x85 = 0; last note = 0xFF, voice state = 0.
 */
void __fastcall snd_VoiceCcReset_58BCD5(uint8_t channel, uint8_t variant);

/* Volume ramp slot (40 B): main ramp with a completion action plus an aux
 * ramp; values 16.16, times in the VM fixed time unit. snd_CcRamps_7D7E80[32]. */
typedef struct snd_CcRamps {
    int currentValue; /* +0x00 */
    int targetValue; /* +0x04 */
    int slope; /* +0x08 */
    int stepCounter; /* +0x0C remaining time, ends at <= 0 */
    unsigned int pageHandle; /* +0x10 page handle passed to the completion action */
    uint8_t state; /* +0x14 */
    uint8_t callbackType; /* +0x15 1 stop, 2 pause, 3 track mute */
    char pad22[2]; /* +0x16 */
    int auxCurrent; /* +0x18 */
    int auxTarget; /* +0x1C */
    int auxSlope; /* +0x20 */
    int auxStep; /* +0x24 */
} snd_CcRamps;
_Static_assert(sizeof(snd_CcRamps) == 0x28, "snd_CcRamps size");
_Static_assert(offsetof(snd_CcRamps, currentValue) == 0x00, "snd_CcRamps.currentValue");
_Static_assert(offsetof(snd_CcRamps, targetValue) == 0x04, "snd_CcRamps.targetValue");
_Static_assert(offsetof(snd_CcRamps, slope) == 0x08, "snd_CcRamps.slope");
_Static_assert(offsetof(snd_CcRamps, stepCounter) == 0x0C, "snd_CcRamps.stepCounter");
_Static_assert(offsetof(snd_CcRamps, pageHandle) == 0x10, "snd_CcRamps.pageHandle");
_Static_assert(offsetof(snd_CcRamps, state) == 0x14, "snd_CcRamps.state");
_Static_assert(offsetof(snd_CcRamps, callbackType) == 0x15, "snd_CcRamps.callbackType");
_Static_assert(offsetof(snd_CcRamps, pad22) == 0x16, "snd_CcRamps.pad22");
_Static_assert(offsetof(snd_CcRamps, auxCurrent) == 0x18, "snd_CcRamps.auxCurrent");
_Static_assert(offsetof(snd_CcRamps, auxTarget) == 0x1C, "snd_CcRamps.auxTarget");
_Static_assert(offsetof(snd_CcRamps, auxSlope) == 0x20, "snd_CcRamps.auxSlope");
_Static_assert(offsetof(snd_CcRamps, auxStep) == 0x24, "snd_CcRamps.auxStep");

extern snd_CcRamps snd_CcRamps_7D7E80[32];

/* ------------------------------------------------------------------ */
/*  Per-tick-block synth update (snd_synth.c)                         */
/* ------------------------------------------------------------------ */

extern uint8_t snd_MaxChannels_7DA3A0; /* defined in snd_voice.c */
extern char snd_Muted_7D1660;
extern int snd_TicksPerBuffer_7CCBCC;
extern int snd_MixFrequency_7DE90C;
extern const int16_t snd_QuarterSineLut_63EC08[1024];

/**
 * @brief Full-period sine sample (-4095..4095) from the quarter-wave table.
 * @param phase LFO phase; bits 0..11 are used.
 */
int16_t __fastcall snd_LfoLut_58B9DB(int phase);

/**
 * @brief Turn portamento on for a voice and set the glide start pitch.
 */
void __fastcall snd_VmPortamentoEnable_591314(snd_Voice *vox);

/**
 * @brief Per tick-block voice parameter update and CC ramp stepping.
 *
 * Original: snd.c
 */
void snd_UpdateVoicesAndRamps_5914B1(void);

/**
 * @brief Per tick-block synth update: derive the tick time, then update voices and ramps.
 */
void snd_SynthTick_591484(void);

/* ------------------------------------------------------------------ */
/*  Pitch modulation helpers (vibrato + pitch-bend, snd_pitch.c)      */
/* ------------------------------------------------------------------ */

/** Q20 pitch-bend ratio LUTs (769 entries; one octave at 1/64-semitone). */
extern const unsigned int snd_PitchBendUpLut_63F910[769];
extern const unsigned int snd_PitchBendDownLut_640514[769];

/**
 * @brief Raise a pitch by one semitone: (pitch * 0x10D390) >> 20.
 * @param inputPitch Q4.12 pitch.
 * @return Transposed pitch.
 */
int snd_PitchSemitoneUp_598BBB(uint16_t inputPitch);
/**
 * @brief Lower a pitch by one semitone: (pitch * 0xF1A1C) >> 20.
 * @param inputPitch Q4.12 pitch.
 * @return Transposed pitch.
 */
int snd_PitchSemitoneDown_598BD2(uint16_t inputPitch);
/**
 * @brief Transpose a pitch up by N semitones via the Q20 LUT.
 */
int snd_PitchTransposeUp_598BE9(uint16_t inputPitch, int semitoneOffset);
/**
 * @brief Transpose a pitch down by N semitones via the Q20 LUT.
 */
int snd_PitchTransposeDown_598C06(uint16_t inputPitch, int semitoneOffset);
/**
 * @brief Pitch-bend up: bracket pitch pair for caller-side interpolation.
 */
void snd_PitchBendUp_598C23(uint16_t phaseSubunit, unsigned int *pCurr, unsigned int *pNext,
                            uint16_t inputPitch);
/**
 * @brief Pitch-bend down: bracket pitch pair for caller-side interpolation.
 */
void snd_PitchBendDown_598C7E(uint16_t phaseSubunit, unsigned int *pCurr, unsigned int *pNext,
                              uint16_t inputPitch);

/* CC route evaluation (snd_ccroute.c). Every getter returns 0..0x3FFF in a
 * 16-bit value that callers zero-extend. */
/**
 * @brief Resolve a routing source id to its 14-bit controller value.
 * @param sourceCode Routing source id.
 * @param chan Voice slot (variant 0xFF) or MIDI channel.
 * @param variant 0xFF = shared pool, else 0..7.
 * @return 14-bit value, 0..0x3FFF.
 * @details By source code s: s < 0x40 -> (cc[s & 0x1F] << 7) | cc[(s & 0x1F) + 0x20]; 0x80 / 0x81 ->
 *          (cc[s & 0xFE] << 7) | cc[(s & 0xFE) + 1]; 0x40..0x45 -> cc[s] >= 0x40 ? 0x3FFF : 0;
 *          0x60..0x65 -> 0; any other s -> cc[s] << 7.
 */
uint16_t __fastcall snd_GetCcSourceValue_58BE30(uint8_t sourceCode, uint8_t chan, uint8_t variant);
/**
 * @brief Install the default controller routing into a voice.
 * @param vox Voice.
 */
void __fastcall snd_VoiceInitCcRouting_58C191(snd_Voice *vox);
/**
 * @brief Evaluate one controller routing list.
 * @param vox Voice (keygroupId / keygroupVariant, lfo0, lfo1).
 * @param recordBase One of the 9 lists in vox->ccRoutes.
 * @return Low 16 bits of acc (normally 0..0x3FFF).
 *
 * Original: snd.c
 */
uint16_t __fastcall snd_VoiceCcRouteAccumulate_58C332(snd_Voice *vox,
                                                      snd_VoiceCcRoutingRecord *recordBase);
/**
 * @brief Evaluate the volume routing list (ccRoutes[0], default CC 0x07).
 * @param vox Voice.
 * @return 14-bit routed value.
 */
uint16_t __fastcall snd_VoiceGetCcRouteRoot_58C316(snd_Voice *vox);
/**
 * @brief Evaluate routing list 1: pan (default CC 0x0A).
 * @param vox Voice.
 * @return 14-bit routed value.
 */
uint16_t __fastcall snd_VoiceGetCcRoute0_58C625(snd_Voice *vox);
/**
 * @brief Evaluate routing list 2: aux send 1 (default 0x83).
 * @param vox Voice.
 * @return 14-bit routed value.
 */
uint16_t __fastcall snd_VoiceGetCcRoute1_58C641(snd_Voice *vox);
/**
 * @brief Evaluate routing list 3: pitch wheel (default 0x80/0x81 pair).
 * @param vox Voice.
 * @return 14-bit routed value, centre 0x2000.
 */
uint16_t __fastcall snd_VoiceGetCcRoute2_58C65D(snd_Voice *vox);
/**
 * @brief Evaluate routing list 4: pitch scale (default 0x84, 0x2000 = 1.0).
 * @param vox Voice.
 * @return 14-bit routed value.
 */
uint16_t __fastcall snd_VoiceGetCcRoute3_58C679(snd_Voice *vox);
/**
 * @brief Evaluate routing list 5: modulation wheel (default CC 0x01).
 * @param vox Voice.
 * @return 14-bit routed value.
 */
uint16_t __fastcall snd_VoiceGetCcRoute4_58C695(snd_Voice *vox);
/**
 * @brief Evaluate routing list 6: sustain pedal (default CC 0x40).
 * @param vox Voice.
 * @return 14-bit routed value; > 0x1F80 holds the note.
 */
uint16_t __fastcall snd_VoiceGetCcRoute5_58C6B1(snd_Voice *vox);
/**
 * @brief Evaluate routing list 7: portamento switch (default CC 0x41).
 * @param vox Voice.
 * @return 14-bit routed value; > 0x1F80 turns portamento on.
 */
uint16_t __fastcall snd_VoiceGetCcRoute6_58C6CD(snd_Voice *vox);
/**
 * @brief Evaluate routing list 8: reverb / aux send 2 (default CC 0x5B).
 * @param vox Voice.
 * @return 14-bit routed value.
 */
uint16_t __fastcall snd_VoiceGetCcRoute7_58C6E9(snd_Voice *vox);

#ifdef __cplusplus
}
#endif
