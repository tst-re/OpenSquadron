#pragma once

/**
 * @file snd_songpage.h
 * @brief .SNG sequencer: song-page activation + the per-mix-buffer MIDI
 *        event driver.
 *
 * A song page binds a song's 64 tracks to per-MIDI-channel SoundMacro
 * programs (24-bit packed descriptors) and steps each track's region
 * list and each channel's note / pitch-bend / mod-wheel event streams in
 * 16.16 fixed-point MIDI-tick time. Once per output buffer the mixer pumps
 * snd_MixChannels_5953E5, which steps tempo / track / note / controller
 * events for every active page and fires KeyOn/KeyOff through the VM +
 * mixer pipeline.
 *
 * Struct layouts follow the on-disk .SNG format.
 *
 * Original source file: snd.c (binary).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "snd/snd_types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct snd_Voice;
typedef struct snd_Voice snd_Voice;

/* ------------------------------------------------------------------ */
/*  On-disk / in-memory song-page records                              */
/* ------------------------------------------------------------------ */

/** 8-byte record of the melodic or drum descriptor table of a song group (docs/formats/snd.md). */
typedef struct snd_AudioGroupChannelDesc {
    uint16_t objectId; /* macro, keymap or layer id */
    uint8_t priority;  /* voice priority, 0..255 */
    uint8_t maxVoices; /* most voices of this object at a time */
    uint8_t midiChan; /* target MIDI channel 0..15, 0xFF = none */
    uint8_t programByte; /* MIDI program key, 0xFF = table terminator */
    char reserved_06[2];
} snd_AudioGroupChannelDesc; /* 8 B */

/** 8-byte defaults of one MIDI channel inside a song record. */
typedef struct snd_SongPageBlockChannelEntry {
    uint8_t channelDescIdx; /* programByte key into the descriptor table */
    uint8_t vol; /* CC 7 */
    uint8_t pan; /* CC 0x0A */
    uint8_t reverb; /* CC 0x5B */
    uint8_t chorus; /* CC 0x5D */
    char reserved_05[3];
} snd_SongPageBlockChannelEntry; /* 8 B */

/** Song record of a song group: the defaults of the 16 MIDI channels, found by song id. */
typedef struct snd_SongPageBlockRecord {
    uint16_t pageId; /* song id, 0xFFFF ends the table */
    uint16_t flags;  /* not read */
    snd_SongPageBlockChannelEntry channels[16];
} snd_SongPageBlockRecord; /* 132 B */

_Static_assert(sizeof(snd_SongPageBlockRecord) == 132, "snd_SongPageBlockRecord must be 132 bytes");

/*
 * snd_PageActivateOpts.flags (MusyX play parameters).
 */
#define SND_PLAYOPT_TRACKMUTE 0x01u /* trackMuteLo/Hi valid */
#define SND_PLAYOPT_SPEED 0x02u /* speed valid */
#define SND_PLAYOPT_VOLUME 0x04u /* ramp the page volume group(s) to volTarget */
#define SND_PLAYOPT_SEQVOLDEF 0x08u /* (track, volGroup) pairs valid */
#define SND_PLAYOPT_PAUSE 0x10u /* start paused (pageActive stays 0) */

/** Optional page-activation overrides (track mute / speed / volume groups). */
typedef struct snd_PageActivateOpts {
    unsigned int flags; /* +0x00 SND_PLAYOPT_* */
    unsigned int trackMuteLo; /* +0x04 tracks 0..31 enable mask */
    unsigned int trackMuteHi; /* +0x08 tracks 32..63 enable mask */
    uint16_t speed; /* +0x0C 8.8 playback speed (0x100 = 1.0) */
    uint16_t volTimeMs; /* +0x0E volume ramp duration */
    uint8_t volTarget; /* +0x10 volume ramp target 0..0x7F */
    char pad17;
    uint8_t numTrackVolGroup; /* +0x12 number of (track, volGroup) pairs */
    char pad19;
    uint8_t *trackVolGroupPairs; /* +0x14 u8 [numTrackVolGroup][2] */
    uint8_t numFadedGroups; /* +0x18 extra volume groups ramped with the page group */
    char pad25[3];
    uint8_t *fadedGroups; /* +0x1C u8 [numFadedGroups] */
} snd_PageActivateOpts;

_Static_assert(sizeof(snd_PageActivateOpts) == 32, "snd_PageActivateOpts must be 32 bytes");
_Static_assert(offsetof(snd_PageActivateOpts, trackMuteLo) == 0x04, "trackMuteLo offset");
_Static_assert(offsetof(snd_PageActivateOpts, trackMuteHi) == 0x08, "trackMuteHi offset");
_Static_assert(offsetof(snd_PageActivateOpts, speed) == 0x0C, "speed offset");
_Static_assert(offsetof(snd_PageActivateOpts, volTimeMs) == 0x0E, "volTimeMs offset");
_Static_assert(offsetof(snd_PageActivateOpts, volTarget) == 0x10, "volTarget offset");
_Static_assert(offsetof(snd_PageActivateOpts, numTrackVolGroup) == 0x12, "numTrackVolGroup offset");
_Static_assert(offsetof(snd_PageActivateOpts, trackVolGroupPairs) == 0x14, "trackVolGroupPairs offset");
_Static_assert(offsetof(snd_PageActivateOpts, numFadedGroups) == 0x18, "numFadedGroups offset");
_Static_assert(offsetof(snd_PageActivateOpts, fadedGroups) == 0x1C, "fadedGroups offset");

/*
 * snd_PageTransitionRequest.crossFadeFlags (MusyX cross-fade flags).
 */
#define SND_CROSSFADE_PAUSE 0x01u /* fade-out action: pause the old page (else stop) */
#define SND_CROSSFADE_CONTINUE 0x02u /* continue inPageHandle instead of starting a new page */
#define SND_CROSSFADE_SYNC 0x04u /* stage the request until the next CC 0x68 song event */
#define SND_CROSSFADE_PAUSENEW 0x08u /* start the new page paused */
#define SND_CROSSFADE_TRACKMUTE 0x10u /* apply trackMuteLo/Hi to the new page */
#define SND_CROSSFADE_SPEED 0x20u /* apply speed to the new page */
#define SND_CROSSFADE_MUTE 0x40u /* fade-out action: mute every track of the old page */
#define SND_CROSSFADE_MUTENEW 0x80u /* new page starts with all tracks muted */

/**
 * 40-byte cross-fade request (MusyX SND_CROSSFADE). A request with
 * SND_CROSSFADE_SYNC is staged into the old page's stagedTransition by
 * snd_PageCrossFade_594FA9; the sequencer replays the staged copy on the
 * next CC 0x68 note event (snd_SeqStepNoteEvents_5955AF). While staged,
 * page calls made with the pending handle (bit 31 set) patch it in place
 * (inVolume, crossFadeFlags 0x08/0x10/0x20/0x80, trackMute*, speed).
 */
typedef struct snd_PageTransitionRequest {
    unsigned int outPageHandle; /* +0x00 page faded out (see snd_FindPageSlotByHandle_5946B1) */
    uint16_t outFadeTime; /* +0x04 fade-out duration */
    int16_t pad6;
    unsigned int inPageHandle; /* +0x08 page continued with SND_CROSSFADE_CONTINUE */
    uint16_t inFadeTime; /* +0x0C fade-in duration */
    int16_t pad14;
    void *songData; /* +0x10 .SNG image of the new page */
    uint16_t program; /* +0x14 audio-group id of the new page */
    uint16_t pageId; /* +0x16 song id of the new page */
    uint8_t inVolume; /* +0x18 fade-in target 0..0x7F */
    char pad25[3];
    unsigned int trackMuteLo; /* +0x1C */
    unsigned int trackMuteHi; /* +0x20 */
    uint16_t speed; /* +0x24 8.8 speed */
    uint8_t crossFadeFlags; /* +0x26 SND_CROSSFADE_* */
    char pad39;
} snd_PageTransitionRequest; /* 40 B */

_Static_assert(sizeof(snd_PageTransitionRequest) == 40, "snd_PageTransitionRequest must be 40 bytes");
_Static_assert(offsetof(snd_PageTransitionRequest, outFadeTime) == 0x04, "outFadeTime offset");
_Static_assert(offsetof(snd_PageTransitionRequest, inPageHandle) == 0x08, "inPageHandle offset");
_Static_assert(offsetof(snd_PageTransitionRequest, inFadeTime) == 0x0C, "inFadeTime offset");
_Static_assert(offsetof(snd_PageTransitionRequest, songData) == 0x10, "songData offset");
_Static_assert(offsetof(snd_PageTransitionRequest, program) == 0x14, "program offset");
_Static_assert(offsetof(snd_PageTransitionRequest, pageId) == 0x16, "pageId offset");
_Static_assert(offsetof(snd_PageTransitionRequest, inVolume) == 0x18, "inVolume offset");
_Static_assert(offsetof(snd_PageTransitionRequest, trackMuteLo) == 0x1C, "trackMuteLo offset");
_Static_assert(offsetof(snd_PageTransitionRequest, trackMuteHi) == 0x20, "trackMuteHi offset");
_Static_assert(offsetof(snd_PageTransitionRequest, speed) == 0x24, "speed offset");
_Static_assert(offsetof(snd_PageTransitionRequest, crossFadeFlags) == 0x26, "crossFadeFlags offset");

/* ------------------------------------------------------------------ */
/*  Runtime song-page state                                           */
/* ------------------------------------------------------------------ */

/**
 * 24-byte voice-state node. Per fired note the sequencer chains one of
 * these to track the scheduled key-off time in MIDI-tick space.
 */
typedef struct snd_VoiceStateNode {
    struct snd_VoiceStateNode *next;
    struct snd_VoiceStateNode *prev;
    unsigned int vidHandle;
    unsigned int noteEndTime;
    unsigned int timingAccumLo;
    unsigned int timingAccumHi;
} snd_VoiceStateNode; /* 24 B */

/**
 * 36-byte per-channel sequencer state inside a song page. Channel i is
 * driven by track i: snd_SeqStepTrackEvents_5962D3 binds a region to it
 * (note / pitch-bend / mod-wheel streams) and resets its clock.
 */
typedef struct snd_SongPageChannel {
    unsigned int clockFrac; /* +0x00 16.16 channel clock, fraction (low 16 bits used) */
    unsigned int clockTick; /* +0x04 channel clock, MIDI ticks */
    const void *noteStream; /* +0x08 8-byte note events */
    const void *pitchBendStream; /* +0x0C [delta][value] pitch-bend stream, 80 00 terminated */
    const void *modWheelStream; /* +0x10 [delta][value] mod-wheel stream, 80 00 terminated */
    uint16_t pitchBendValue; /* +0x14 14-bit bend (0x2000 = centre) */
    uint16_t modWheelValue; /* +0x16 14-bit mod-wheel value */
    unsigned int pitchBendTime; /* +0x18 accumulated pitch-bend event time */
    unsigned int modWheelTime; /* +0x1C accumulated mod-wheel event time */
    uint8_t midiChan; /* +0x20 MIDI channel from the .SNG channel map */
    int8_t velTranspose; /* +0x21 velocity transpose of the bound region */
    int8_t noteTranspose; /* +0x22 note transpose of the bound region */
    uint8_t trackIdx; /* +0x23 track index (mute mask bit) */
} snd_SongPageChannel; /* 36 B */

_Static_assert(sizeof(snd_SongPageChannel) == 36, "snd_SongPageChannel must be 36 bytes");
_Static_assert(offsetof(snd_SongPageChannel, clockTick) == 0x04, "clockTick offset");
_Static_assert(offsetof(snd_SongPageChannel, noteStream) == 0x08, "noteStream offset");
_Static_assert(offsetof(snd_SongPageChannel, pitchBendStream) == 0x0C, "pitchBendStream offset");
_Static_assert(offsetof(snd_SongPageChannel, modWheelStream) == 0x10, "modWheelStream offset");
_Static_assert(offsetof(snd_SongPageChannel, pitchBendValue) == 0x14, "pitchBendValue offset");
_Static_assert(offsetof(snd_SongPageChannel, modWheelValue) == 0x16, "modWheelValue offset");
_Static_assert(offsetof(snd_SongPageChannel, pitchBendTime) == 0x18, "pitchBendTime offset");
_Static_assert(offsetof(snd_SongPageChannel, modWheelTime) == 0x1C, "modWheelTime offset");
_Static_assert(offsetof(snd_SongPageChannel, midiChan) == 0x20, "midiChan offset");
_Static_assert(offsetof(snd_SongPageChannel, velTranspose) == 0x21, "velTranspose offset");
_Static_assert(offsetof(snd_SongPageChannel, noteTranspose) == 0x22, "noteTranspose offset");
_Static_assert(offsetof(snd_SongPageChannel, trackIdx) == 0x23, "trackIdx offset");

/**
 * 16-byte per-track cursor into the .SNG track record list (12-byte
 * records {u32 tick, u8 program key, u8 volume, u16 reserved, u16 region
 * index, s8 noteTranspose, s8 velTranspose}; a loop record holds its
 * target index in the last two bytes, see docs/formats/sng.md). Addresses
 * are stored as 32-bit integers.
 */
typedef struct snd_SongPageTrack {
    unsigned int recordBase; /* +0x0 first record of the track (0 = no track) */
    unsigned int recordCursor; /* +0x4 next record (0 = track ended) */
    unsigned int clockFrac; /* +0x8 16.16 track clock, fraction */
    unsigned int clockTick; /* +0xC track clock, MIDI ticks */
} snd_SongPageTrack; /* 16 B */

_Static_assert(sizeof(snd_SongPageTrack) == 16, "snd_SongPageTrack must be 16 bytes");

/**
 * 3832-byte active song page. One of 8 pooled slots
 * (snd_SongPagePool_7C3BE0); a slot is in use while slotFree == 0.
 */
typedef struct snd_SongPage {
    unsigned int pageId; /* +0x000 31-bit page id (the page handle) */
    const snd_AudioGroupChannelDesc *channelDescTable; /* +0x004 */
    uint8_t channelProgramBytes[128]; /* +0x008 program -> descriptor index */
    const snd_AudioGroupChannelDesc *drumDescTable; /* +0x088 */
    uint8_t drumProgramBytes[128]; /* +0x08C */
    const void *audioGroupBase; /* +0x10C .SNG image */
    unsigned int trackMuteLo; /* +0x110 tracks 0..31 enable mask */
    unsigned int trackMuteHi; /* +0x114 tracks 32..63 enable mask */
    unsigned int tempoDeltaLo; /* +0x118 per-buffer tick delta, fraction */
    unsigned int tempoDeltaHi; /* +0x11C per-buffer tick delta, ticks */
    unsigned int tempoDeltaHalf; /* +0x120 tempoDeltaHi >> 1 (event look-ahead) */
    unsigned int currentTempo; /* +0x124 tempo (BPM) */
    snd_SongPageTrack tracks[64]; /* +0x128 */
    uint8_t trackVolGroup[64]; /* +0x528 volume group (CC ramp slot) per track */
    snd_SongPageChannel channels[64]; /* +0x568 */
    const void *rewindAnchor; /* +0xE68 tempo table start */
    const void *tempoEventStreamPtr; /* +0xE6C tempo table cursor */
    unsigned int masterTickLo; /* +0xE70 16.16 master clock, fraction */
    unsigned int masterTickHi; /* +0xE74 master clock, ticks */
    snd_VoiceStateNode *voiceNodeListHead; /* +0xE78 live notes */
    snd_VoiceStateNode *invalidVidNodeListHead; /* +0xE7C keyed-off notes */
    unsigned int midiChanDescriptors[16]; /* +0xE80 24-bit packed descriptor per MIDI channel */
    uint8_t pageActive; /* +0xEC0 1 = playing, 0 = paused / stopped */
    uint8_t slotFree; /* +0xEC1 1 = slot unused */
    uint16_t speed; /* +0xEC2 8.8 playback speed (0x100 = 1.0) */
    uint8_t volGroup; /* +0xEC4 page volume group = 23 + slot */
    uint8_t loopDisabled; /* +0xEC5 1 = a 0xFFFE loop record ends the track */
    uint16_t loopCount; /* +0xEC6 number of loops played */
    snd_PageTransitionRequest stagedTransition; /* +0xEC8 SYNC cross-fade staged by snd_PageCrossFade_594FA9 */
    unsigned int *deferredOutHandle; /* +0xEF0 caller's handle slot for the staged cross-fade */
    uint8_t syncTransitionPending; /* +0xEF4 1 = stagedTransition armed */
    char pad3829[3];
} snd_SongPage;

_Static_assert(sizeof(snd_SongPage) == 3832, "snd_SongPage must be 3832 bytes");
_Static_assert(offsetof(snd_SongPage, audioGroupBase) == 0x10C, "audioGroupBase offset");
_Static_assert(offsetof(snd_SongPage, trackMuteLo) == 0x110, "trackMuteLo offset");
_Static_assert(offsetof(snd_SongPage, trackMuteHi) == 0x114, "trackMuteHi offset");
_Static_assert(offsetof(snd_SongPage, tempoDeltaLo) == 0x118, "tempoDeltaLo offset");
_Static_assert(offsetof(snd_SongPage, tempoDeltaHi) == 0x11C, "tempoDeltaHi offset");
_Static_assert(offsetof(snd_SongPage, tempoDeltaHalf) == 0x120, "tempoDeltaHalf offset");
_Static_assert(offsetof(snd_SongPage, currentTempo) == 0x124, "currentTempo offset");
_Static_assert(offsetof(snd_SongPage, tracks) == 0x128, "tracks offset");
_Static_assert(offsetof(snd_SongPage, trackVolGroup) == 0x528, "trackVolGroup offset");
_Static_assert(offsetof(snd_SongPage, channels) == 0x568, "channels offset");
_Static_assert(offsetof(snd_SongPage, rewindAnchor) == 0xE68, "rewindAnchor offset");
_Static_assert(offsetof(snd_SongPage, midiChanDescriptors) == 0xE80, "midiChanDescriptors offset");
_Static_assert(offsetof(snd_SongPage, pageActive) == 0xEC0, "pageActive offset");
_Static_assert(offsetof(snd_SongPage, slotFree) == 0xEC1, "slotFree offset");
_Static_assert(offsetof(snd_SongPage, speed) == 0xEC2, "speed offset");
_Static_assert(offsetof(snd_SongPage, volGroup) == 0xEC4, "volGroup offset");
_Static_assert(offsetof(snd_SongPage, loopDisabled) == 0xEC5, "loopDisabled offset");
_Static_assert(offsetof(snd_SongPage, loopCount) == 0xEC6, "loopCount offset");
_Static_assert(offsetof(snd_SongPage, stagedTransition) == 0xEC8, "stagedTransition offset");
_Static_assert(offsetof(snd_SongPage, deferredOutHandle) == 0xEF0, "deferredOutHandle offset");
_Static_assert(offsetof(snd_SongPage, syncTransitionPending) == 0xEF4, "syncTransitionPending offset");

/* ------------------------------------------------------------------ */
/*  Song-page globals                                                 */
/* ------------------------------------------------------------------ */

extern snd_SongPage snd_SongPagePool_7C3BE0[8];
extern snd_SongPage *snd_ActivePageBase_7CCBC0;
extern unsigned int snd_ActivePageVariant_7CB3A4;
extern uint8_t snd_ActivePageFadeOut_7CB3A0;
extern unsigned int snd_NextPageId_6E1944;
extern snd_VoiceStateNode *snd_VoiceStateFreeList_7C3BC4;
extern snd_VoiceStateNode snd_VoiceStateNodePool_7CB3C0[256];
extern unsigned int snd_TempoScalarTable_6E18E8[9];

/* ------------------------------------------------------------------ */
/*  Page build + lifecycle (snd_songpage.c)                           */
/* ------------------------------------------------------------------ */

/* __usercall in the binary: frequency in ECX, no stack arguments. */
/**
 * @brief Set the mix frequency and reset all voices and CC ramps to idle.
 * @param frequency Mix rate in Hz.
 * @details Publishes tempo 120 with the wildcard variant and clears mute. Inactive voices carry
 *          vidHandle = -1. All 32 ramps go to state 4 with auxCurrent = 0x7F0000, then ramp 31 state 1,
 *          ramps 23..30 state 0 and the master ramps 0x15 / 0x16 start at 0x7F0000.
 */
void snd_SetMixFrequency_593801(int frequency);
/**
 * @brief Reset the 8 song-page slots (pageActive = 0, slotFree = 1), the voice-state node pool and the
 *        page-id counter.
 *
 * Original: snd.c
 */
void snd_SeqResetPagePool_596985(void);
/**
 * @brief Thread the 256-node voice-state pool (24 B stride) into the free list.
 *
 * Original: snd.c
 */
void snd_InitVoiceStateNodePool_5969D1(void);
/**
 * @brief Reset the song-page id generator.
 *
 * Original: snd.c
 */
void snd_ResetPageIdCounter_596A46(void);
/**
 * @brief Cache the per-variant tempo scalar (1536 * tempoByte / 0xF0).
 * @param tempoByte MIDI tempo byte (0..0xF0).
 * @param variant Page variant 0..7, or 0xFF for the shared slot (-> 8).
 */
void __fastcall snd_PublishTempoToMixer_58BA8F(int tempoByte, uint8_t variant);
/**
 * @brief Look up the cached tempo scalar for a voice's variant.
 * @param obj Active voice; keygroupVariant selects the table slot.
 * @return Cached scalar = (1536 * tempoByte) / 0xF0.
 * @details Reads the voice's keygroupVariant (0..7, or 0xFF for the shared slot, remapped to 8) and
 *          returns snd_TempoScalarTable_6E18E8[slot]. Pair function to snd_PublishTempoToMixer_58BA8F.
 *          The scalar is the divisor used by snd_VmTicksToFixedTime_58F8C7 to convert a tick duration
 *          into the VM fixed time unit.
 */
unsigned int __fastcall snd_LookupTempoScalar_58BAD4(snd_Voice *obj);

/**
 * @brief Schedule a CC ramp toward a 7-bit target on one ramp slot or on a class of slots.
 * @param targetValue7 Target 0..127 (CL).
 * @param durationQ Ramp length (DX).
 * @param slot Ramp slot or class key.
 * @param callbackType Completion action (direct slot only).
 * @param pageHandle Completion page handle (direct slot only).
 * @details step = durationQ (0 -> 1) converted by snd_VmMsToFixedTime_58F8AF. Class keys select ramps
 *          0..0x1F by state: 250 state 2, 251 state 3, 252 state 2 or 3, 253 state 0, 254 state 1, 255
 *          state 0 or 1; matching ramps get targetValue = target << 16, stepCounter = step, slope =
 *          (target - current) / durationQ and pageHandle = -1. Any other slot indexes the table
 *          directly (no bounds check) and also stores callbackType and pageHandle. Takes no lock.
 */
void __fastcall snd_CcRampSet_593097(uint8_t targetValue7, uint16_t durationQ, uint8_t slot,
                                     char callbackType, unsigned int pageHandle);
/**
 * @brief Write the state byte of a CC ramp slot (no bounds check).
 * @param slot Ramp slot (CL).
 * @param state 0 free, 1 classless, 2 group A, 3 page bound, 4 off (DL).
 */
void __fastcall snd_CcRampSetState_593758(uint8_t slot, char state);
/**
 * @brief Test whether a CC ramp slot is actively decreasing.
 * @param slot Ramp slot (CL).
 * @return true when state != 4, stepCounter != 0 and slope < 0.
 */
bool __fastcall snd_CcRampIsFadingOut_593477(uint8_t slot);

/**
 * @brief Build the program -> descriptor-index map (128 B, 0xFF = unmapped).
 * @param outProgramBytes 128-byte map.
 * @param descTable Table ended by programByte 0xFF.
 * @details outProgramBytes[descTable[k].programByte] = k for each entry until the 0xFF programByte
 *          terminator.
 *
 * Original: snd.c
 */
void __fastcall snd_PageBuildProgramMap_5945EC(uint8_t *outProgramBytes,
                                               const snd_AudioGroupChannelDesc *descTable);
/**
 * @brief Set the 24-bit program descriptor of one MIDI channel from a program number.
 * @param page Song page.
 * @param instrumentIdx MIDI program number (index into the program map).
 * @param midiChan MIDI channel.
 * @details MIDI channel 9 resolves through the drum table; all others through the melodic table. No-op
 *          if the program is unmapped (0xFF).
 *
 * Original: snd.c
 */
void __fastcall snd_PageWriteChannelDesc_5944BC(snd_SongPage *page, uint8_t instrumentIdx,
                                                uint8_t midiChan);
/*
 * Page handles: snd_StartSongPage_59710B returns the page's 31-bit pageId
 * (snd_PageAllocId_59441F); bit 31 marks a pending SYNC cross-fade handle
 * (the old page of a cross-fade staged by snd_PageCrossFade_594FA9).
 * 0xFFFFFFFF (-1) is the "no page" value. Functions that are __thiscall in
 * the binary are declared __fastcall (same single-ECX-argument ABI).
 */
/**
 * @brief Draw the next 31-bit page id that no allocated slot uses and store it in the slot.
 * @param slotIdx Pool slot 0..7.
 * @return The id (also written to the slot's pageId).
 *
 * Original: snd.c
 */
unsigned int __fastcall snd_PageAllocId_59441F(int slotIdx);
/**
 * @brief Claim a free song-page slot and build its runtime state (MusyX seqStartPlay).
 * @param channelDescTable Melodic descriptor table (8 B/entry, programByte 0xFF terminator).
 * @param drumDescTable Drum descriptor table (MIDI channel 9).
 * @param songRecord Per-channel default record (program, CC 7/10/91/93) or NULL.
 * @param songData .SNG image (+0 track table, +0xC tempo table, +0x10 tempo).
 * @param optsBlock Play parameters, or NULL for the defaults.
 * @return New page handle (31-bit id), or 0xFFFFFFFF when all 8 slots are in use.
 * @details The page volume group is 23 + slot; every track starts in it. With @p optsBlock the play
 *          parameters override the track mute mask, the speed, the (track, volume group) routing, ramp
 *          the page group and the faded groups to volTarget, and SND_PLAYOPT_PAUSE starts the page
 *          paused. The caller holds the mixer lock.
 */
unsigned int __fastcall snd_PageActivate_593DE0(const snd_AudioGroupChannelDesc *channelDescTable,
                                                const snd_AudioGroupChannelDesc *drumDescTable,
                                                snd_SongPageBlockRecord *songRecord, void *songData,
                                                snd_PageActivateOpts *optsBlock);
/**
 * @brief Start a song page: resolve (group id, song id) in the loaded audio groups and activate it.
 * @param program Audio-group id.
 * @param pageId Song id in the group's song records.
 * @param songData .SNG image (kept alive by the caller). NULL starts no song.
 * @param optsBlock Optional play parameters (may be NULL).
 * @param skipLock Non-zero -> caller already holds the mixer lock.
 * @return The new page handle, or 0xFFFFFFFF when the sound system is down, the group / song is not
 *         found, @p songData is NULL, or the pool is full.
 * @details Scans the loaded audio groups for the group id; the FIRST match decides: a group with
 *          groupType != 0, or no matching 132-byte song record (0xFFFF-terminated), returns -1. The
 *          descriptor tables + record are byte-offset from the group record + 8.
 */
unsigned int __fastcall snd_StartSongPage_59710B(uint16_t program, uint16_t pageId, void *songData,
                                                 snd_PageActivateOpts *optsBlock, char skipLock);
/**
 * @brief Public song start: snd_StartSongPage_59710B with skipLock = 0 (takes the mixer lock).
 * @return The new page handle, or 0xFFFFFFFF on failure.
 */
unsigned int __fastcall snd_StartSongPageLocked_597258(uint16_t program, uint16_t pageId,
                                                       void *songData,
                                                       snd_PageActivateOpts *optsBlock);

/* Song-page API (snd_songpage.c), MusyX sndSeq* equivalents. */
/**
 * @brief Map a page handle to its slot.
 * @param pageHandle Low 31 bits = page id, bit 31 = pending cross-fade.
 * @return Slot 0..7 ORed with bit 31 of the handle, or -1.
 * @details Linear walk over the 8 slots; only allocated slots (slotFree == 0) match, comparing pageId
 *          against (pageHandle & 0x7FFFFFFF).
 */
signed int __fastcall snd_FindPageSlotByHandle_5946B1(unsigned int pageHandle);
/**
 * @brief Return both voice-node lists of the page to the global free list and clear them.
 * @param page Song page.
 *
 * Original: snd.c
 */
void __fastcall snd_PageReleaseNodes_59482B(snd_SongPage *page);
/**
 * @brief Kill every voice referenced by the page's two voice-node lists.
 * @param page Song page.
 * @details The nodes themselves are released by snd_PageReleaseNodes_59482B.
 *
 * Original: snd.c
 */
void __fastcall snd_PageReleaseVoices_5948FA(snd_SongPage *page);
/**
 * @brief Stop a page and free its slot (MusyX sndSeqStop).
 * @param pageHandle Page handle.
 * @details Plain handle: if playing, pageActive = 0 and its voices / nodes are released; then slotFree
 *          = 1 (also for a paused page). Pending cross-fade handle: deferredOutHandle = NULL, so the
 *          staged cross-fade reports no result. Volume-ramp completion action 1. The caller holds the
 *          mixer lock.
 */
void __fastcall snd_SongPageStop_594981(unsigned int pageHandle);
/**
 * @brief snd_SongPageStop_594981 under the mixer lock.
 * @param pageHandle Page handle.
 */
void __fastcall snd_SongPageStopLocked_594A6A(unsigned int pageHandle);
/**
 * @brief Stop all 8 slots by their stored page id (free slots do not resolve).
 * @details Takes no lock.
 */
void snd_StopAllSongs_594A92(void);
/**
 * @brief Number of times the page's tracks looped (MusyX sndSeqGetLoopCnt).
 * @param pageHandle Page handle.
 * @return Loop count, or 0 if not initialised, unknown, or a pending cross-fade handle.
 */
uint16_t __fastcall snd_PageGetLoopCount_594668(unsigned int pageHandle);
/**
 * @brief True while the handle names an allocated slot (MusyX sndSeqGetValid).
 * @param pageHandle Page handle (bit 31 allowed).
 * @return true if the sound system is up and the slot is allocated.
 */
bool __fastcall snd_IsPageHandleValid_59471A(unsigned int pageHandle);
/**
 * @brief Pause a page: pageActive = 0, kill its voices, free its voice nodes (MusyX sndSeqPause).
 * @param pageHandle Page handle.
 * @details With a pending cross-fade handle, sets SND_CROSSFADE_PAUSENEW on the staged request instead.
 *          Volume-ramp completion action 2. The caller holds the mixer lock.
 */
void __fastcall snd_PagePause_594746(unsigned int pageHandle);
/**
 * @brief snd_PagePause_594746 under the mixer lock (no-op when the sound system is down).
 * @param pageHandle Page handle.
 */
void __fastcall snd_PagePauseLocked_594959(unsigned int pageHandle);
/**
 * @brief Enable / disable track looping (MusyX sndSeqLoop): loopDisabled = !loop.
 * @param pageHandle Page handle.
 * @param loop Non-zero = loop at the 0xFFFE loop record.
 * @return 1 on success, 0 if not initialised / not found.
 * @details Takes no lock. Pending cross-fade handles are rejected.
 */
char __fastcall snd_PageSetLoop_594AC8(unsigned int pageHandle, char loop);
/**
 * @brief Set the page playback speed (8.8 fixed, 0x100 = 1.0; MusyX sndSeqSpeed).
 * @param pageHandle Page handle.
 * @param speed Speed factor.
 * @details A pending cross-fade handle sets SND_CROSSFADE_SPEED and the staged speed.
 */
void __fastcall snd_PageSetSpeed_594B24(unsigned int pageHandle, uint16_t speed);
/**
 * @brief snd_PageSetSpeed_594B24 under the mixer lock.
 * @param pageHandle Page handle.
 * @param speed 8.8 speed.
 */
void __fastcall snd_PageSetSpeedLocked_594BA8(unsigned int pageHandle, uint16_t speed);
/**
 * @brief Resume a paused page: pageActive = 1 (MusyX sndSeqContinue).
 * @param pageHandle Page handle.
 * @details A pending cross-fade handle clears SND_CROSSFADE_PAUSENEW on the staged request instead.
 */
void __fastcall snd_PageContinue_594BD8(unsigned int pageHandle);
/**
 * @brief snd_PageContinue_594BD8 under the mixer lock.
 * @param pageHandle Page handle.
 */
void __fastcall snd_PageContinueLocked_594C3E(unsigned int pageHandle);
/**
 * @brief Set the 64-bit per-track enable mask (MusyX sndSeqMute).
 * @param pageHandle Page handle.
 * @param maskLo Tracks 0..31.
 * @param maskHi Tracks 32..63.
 * @details A pending cross-fade handle sets SND_CROSSFADE_TRACKMUTE and the staged masks. Volume-ramp
 *          completion action 3 calls it with (0, 0).
 */
void __fastcall snd_PageSetTrackMute_594C66(unsigned int pageHandle, unsigned int maskLo,
                                            unsigned int maskHi);
/**
 * @brief snd_PageSetTrackMute_594C66 under the mixer lock.
 * @param pageHandle Page handle.
 * @param maskLo Tracks 0..31.
 * @param maskHi Tracks 32..63.
 */
void __fastcall snd_PageSetTrackMuteLocked_594D10(unsigned int pageHandle, unsigned int maskLo,
                                                  unsigned int maskHi);
/**
 * @brief Ramp the page volume group and every distinct track volume group to a target (MusyX
 *        sndSeqVolume).
 * @param volume Target 0..0x7F.
 * @param timeMs Ramp duration.
 * @param pageHandle Page handle.
 * @param mode Completion action.
 * @details The page volume group carries the completion action @p mode (0 none, 1 stop, 2 pause, 3 mute
 *          all tracks). A pending cross-fade handle patches the staged request: mode 0 sets inVolume, 1
 *          drops deferredOutHandle, 2 sets SND_CROSSFADE_PAUSENEW + inVolume, 3 sets
 *          SND_CROSSFADE_MUTENEW + inVolume; other modes do nothing.
 */
void __fastcall snd_PageSetVolume_594D46(uint8_t volume, uint16_t timeMs, unsigned int pageHandle,
                                         char mode);
/**
 * @brief snd_PageSetVolume_594D46 under the mixer lock.
 * @param volume Target 0..0x7F.
 * @param timeMs Ramp duration.
 * @param pageHandle Page handle.
 * @param mode Completion action (0 none, 1 stop, 2 pause, 3 mute).
 */
void __fastcall snd_PageSetVolumeLocked_594EE1(uint8_t volume, uint16_t timeMs,
                                               unsigned int pageHandle, char mode);
/**
 * @brief Volume group (CC ramp slot) of a page (MusyX sndSeqGetVolGroup).
 * @param pageHandle Page handle.
 * @return The page volume group, or 0 if the sound system is down / the handle is unknown.
 */
uint8_t __fastcall snd_PageGetVolGroup_594F1B(unsigned int pageHandle);
/**
 * @brief Route one track to a volume group and set that group's ramp state to 2 (MusyX
 *        sndSeqAssignVolGroup2Track).
 * @param pageHandle Page handle.
 * @param track Track 0..63.
 * @param volGroup CC ramp slot 0..31. Pool index masked like snd_PageGetVolGroup_594F1B.
 */
void __fastcall snd_PageAssignVolGroupToTrack_594F55(unsigned int pageHandle, uint8_t track,
                                                     uint8_t volGroup);
/**
 * @brief Fade out one page and start or continue another (MusyX sndSeqCrossFade).
 * @param req Cross-fade request.
 * @param outHandle Receives the new handle; NULL = only fade out.
 * @param skipLock Non-zero when the caller holds the mixer lock (sequencer).
 * @details SND_CROSSFADE_SYNC: the request is copied into the old page's stagedTransition (flag
 *          cleared) and replayed by the sequencer on the next CC 0x68 song event; *outHandle receives
 *          the old handle | 0x80000000. Otherwise the old page fades to 0 over outFadeTime with
 *          completion action pause (SND_CROSSFADE_PAUSE), mute (SND_CROSSFADE_MUTE) or stop. With @p
 *          outHandle set, SND_CROSSFADE_CONTINUE resumes inPageHandle and fades it to inVolume
 *          (optionally applying track mute and speed); without it a new page (program, pageId,
 *          songData) starts with a volume ramp, optionally paused / muted / with track mask and speed.
 */
void __fastcall snd_PageCrossFade_594FA9(snd_PageTransitionRequest *req, unsigned int *outHandle,
                                         char skipLock);
/**
 * @brief snd_PageCrossFade_594FA9 under the mixer lock (skipLock = 0).
 * @param req Cross-fade request.
 * @param outHandle Receives the new handle.
 */
void __fastcall snd_PageCrossFadeLocked_59538D(snd_PageTransitionRequest *req,
                                               unsigned int *outHandle);
/**
 * @brief True when a stored handle is -1 or no longer marks a pending SYNC cross-fade (MusyX
 *        sndSeqCrossFadeDone).
 * @param pageHandlePtr Handle slot written by snd_PageCrossFade_594FA9.
 * @return true = done.
 */
bool __fastcall snd_PageCrossFadeDone_5953BF(unsigned int *pageHandlePtr);

/* ------------------------------------------------------------------ */
/*  Per-mix-buffer MIDI event driver (snd_sequencer.c)                */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-buffer song sequencer: step every active song page once.
 * @details Skips everything while snd_TicksPerBuffer_7CCBCC == 0. For each active pool slot: publishes
 *          the slot as snd_ActivePageBase_7CCBC0 / snd_ActivePageVariant_7CB3A4 (= slot index), latches
 *          snd_ActivePageFadeOut_7CB3A0 from the page volume group, then runs the tempo / clock / track
 *          / note / pitch-bend / mod-wheel / note-off / GC passes. When the track, note and note-off
 *          passes all report nothing left, the slot is retired (pageActive = 0, slotFree = 1). Runs on
 *          the mixer thread with the mixer lock held.
 */
void snd_MixChannels_5953E5(void);
/**
 * @brief Apply tempo-table events reached by the master clock.
 * @details 8-byte records {u32 tick, u32 tempo}, terminated by tick 0xFFFFFFFF; fires while tick <=
 *          masterTickHi + deltaHalf (unsigned) and publishes the tempo to the mixer.
 *
 * Original: snd.c
 */
void snd_SeqStepTempoEvents_596845(void);
/**
 * @brief Recompute the page tempo delta (MIDI ticks per mix buffer, 16.16).
 *
 * Original: snd.c
 */
void snd_SeqRecomputeTempoDelta_5967B2(void);
/**
 * @brief Advance the page master clock (16.16) by the tempo delta.
 *
 * Original: snd.c
 */
void snd_SeqAdvanceMasterClock_5968D4(void);
/**
 * @brief Step every track's region list (12-byte records) and bind regions to channels.
 * @return 1 if any track was live, else 0.
 *
 * Original: snd.c
 */
char snd_SeqStepTrackEvents_5962D3(void);
/**
 * @brief Step every channel's region note stream (8-byte events) up to the current tick.
 * @return 1 if any channel still had a note stream when visited, else 0.
 * @details Events {u32 tick, u16 duration, u8 cmd0, u8 cmd1} fire while tick <= channel.clockTick +
 *          deltaHalf (unsigned); cmd0 == cmd1 == 0xFF ends the stream. cmd0 bit 7 clear (or cmd1
 *          2..0x7F): note-on with note = clamp(cmd0 + noteTranspose), velocity = clamp(cmd1 +
 *          velTranspose), if the track's mute bit is set and the MIDI channel has a descriptor. cmd0
 *          bit 7 set: cmd1 0 = channel descriptor, 1 = program change, cmd1 bit 7 = CC (cmd1 & 0x7F) =
 *          cmd0 & 0x7F, except CC 0x68 which replays the staged SYNC cross-fade.
 *
 * Original: snd.c
 */
char snd_SeqStepNoteEvents_5955AF(void);
/**
 * @brief Step every channel's pitch-bend stream (CC 0x80/0x81).
 * @details Records are [delta][value], terminated by bytes 80 00. delta = b0 bit 7 ? ((b0 & 0x7F) << 8
 *          | b1) (2 B) : b0 (1 B), accumulated into pitchBendTime; fires while time <= clockTick +
 *          deltaHalf (unsigned). value = bit 7 set ? 15-bit two's complement (2 B) : 7-bit value
 *          sign-extended from bit 6 (1 B); added to pitchBendValue.
 *
 * Original: snd.c
 */
void snd_SeqStepPitchBendEvents_595CA9(void);
/**
 * @brief Step every channel's mod-wheel stream (CC 1/0x21).
 * @details Same delta encoding as snd_SeqStepPitchBendEvents_595CA9 (time in modWheelTime). value = bit
 *          7 set ? 15-bit two's complement (2 B) : plain 0..127 (1 B, no sign extension); added to
 *          modWheelValue.
 *
 * Original: snd.c
 */
void snd_SeqStepModWheelEvents_595FCC(void);
/**
 * @brief Advance all 64 channel clocks (16.16) by the page tempo delta.
 *
 * Original: snd.c
 */
void snd_SeqAdvanceChannelClocks_595AA7(void);
/**
 * @brief Schedule note-offs: key off live notes whose end tick has been reached (signed compare),
 *        otherwise advance the node's clock.
 * @return 0 if the live list was empty on entry, else 1.
 *
 * Original: snd.c
 */
char snd_SeqStepNoteOffs_595B50(void);
/**
 * @brief Return invalid-list nodes whose voice has finished to the free list (snd_ValidateVid_58EE9C ==
 *        -1).
 *
 * Original: snd.c
 */
void snd_SeqGcInvalidVids_5954EC(void);
/**
 * @brief Restart the tempo map at a loop point.
 * @param loopStartTick Loop start tick (song header loopStartTick).
 * @details Rewinds the tempo cursor to the tempo-table start, sets the master clock to @p loopStartTick
 *          with zero fraction, then re-applies tempo events and recomputes the tempo delta.
 *
 * Original: snd.c
 */
void __fastcall snd_SeqRestartSection_59693B(unsigned int loopStartTick);

/**
 * @brief Pop a node from the free list and push it on the active page's live list.
 * @return The node, or NULL when the 256-node pool is exhausted.
 *
 * Original: snd.c
 */
snd_VoiceStateNode *snd_SeqAllocVoiceNode_59598D(void);
/**
 * @brief Unlink a node from the active page's live list and push it on the free list (used when the
 *        KeyOn router failed).
 * @param node Live node.
 *
 * Original: snd.c
 */
void __fastcall snd_SeqFreeVoiceNode_595A07(snd_VoiceStateNode *node);
/**
 * @brief Move a node from the live list to the invalid list after its key-off.
 * @param node Live node whose voice is now releasing.
 *
 * Original: snd.c
 */
void __fastcall snd_SeqMoveNodeToInvalid_595C1C(snd_VoiceStateNode *node);
/**
 * @brief Unlink a node from the active page's invalid list and push it on the free list.
 * @param node Node on the invalid list.
 *
 * Original: snd.c
 */
void __fastcall snd_SeqMoveNodeToFreeList_595534(snd_VoiceStateNode *node);
/**
 * @brief Program change on a MIDI channel (CC 0x82).
 * @param program Program number (cmd0 & 0x7F).
 * @param channel MIDI channel.
 *
 * Original: snd.c
 */
void __fastcall snd_SeqApplyProgramChange_595A82(uint8_t program, uint8_t channel);
/**
 * @brief Channel volume (CC 7) from a track record.
 * @param volume7 7-bit volume.
 * @param channel MIDI channel.
 *
 * Original: snd.c
 */
void __fastcall snd_SeqWriteVolume_59678D(char volume7, uint8_t channel);

/* Key-on / FX-table entry points (snd_voice.c). */
/**
 * @brief Key on an object id: SoundMacro (tag 0), keymap (0x4000) or layer (0x8000).
 * @param packedDesc maxVoices | priority << 8 | objectId << 16.
 * @param key Note, bit 7 = SFX.
 * @param volume Volume.
 * @param pan Pan.
 * @param midiChan MIDI channel (0xFF = none).
 * @param midiSet Channel set.
 * @param startStep Macro step.
 * @param ccOverrideIdx CC override index.
 * @param vGroup Volume group.
 * @param priorityOffset Added to the priority byte.
 * @return Vid or -1 (tag 0xC000, missing keymap, empty keymap entry).
 * @details priorityOffset is added to the priority byte (bits 8..15, clamp 0..255). Keymap entry (8 B):
 *          id, s8 transpose, pan (0x80 = none), s16 priority offset. The keymap pan value is read with
 *          the unmasked key (keymap[key]) while the 0x80 test uses key & 0x7F. A keymap child with a
 *          non-zero tag goes to the layer path (no legato check).
 */
int __fastcall snd_KeyOnRouter_58EA44(int packedDesc, uint8_t key, uint8_t volume, uint8_t pan,
                                      uint8_t midiChan, uint8_t midiSet, uint16_t startStep,
                                      int16_t ccOverrideIdx, uint8_t vGroup,
                                      int16_t priorityOffset);
/**
 * @brief Legato restart gate: retrigger the playing voices of a MIDI channel instead of keying a new
 *        one.
 * @param key Note (masked & 0x7F before the worker).
 * @param midiChan MIDI channel.
 * @param midiSet Channel set.
 * @return New vid of the re-keyed chain, or -1.
 * @details Calls snd_RestartChannelToNote_58E15E only when midiChan != 0xFF and
 *          snd_KeygroupGetVoiceState_58BC8A(midiChan, midiSet) is non-zero.
 */
unsigned int __fastcall snd_RestartChannelNote_58E100(uint8_t key, uint8_t midiChan,
                                                      uint8_t midiSet);
/**
 * @brief Glide every live voice of (midiChan, midiSet) to a new note and regroup them under one new
 *        vid.
 * @param key Target note 0..127.
 * @param midiChan MIDI channel (voice keygroupId).
 * @param midiSet Channel set (voice keygroupVariant).
 * @return New vid or -1.
 * @details Eligible: keygroup match, flags & 0x10, (!(flags & 8) || flags & 0x4000000), an active
 *          mixer channel and a macro that has not ended. Each sets portamentoStartPitch from the
 *          current glide, lastNote, currentNote = key, portamentoElapsed = 0 and the target pitch. The
 *          first voice gets links -1 and a new vid; later voices are chained behind it, and the last
 *          one has no child.
 *          Afterwards the keygroup's last note is set.
 *
 * Original: snd.c
 */
unsigned int __fastcall snd_RestartChannelToNote_58E15E(uint8_t key, uint8_t midiChan,
                                                        uint8_t midiSet);
/**
 * @brief Arm key-off (flags |= 8) on every voice of a vid.
 * @param vidHandle Vid.
 * @return 0 if any voice matched, else -1 (also when not initialised).
 * @details Unlike the CC broadcasters a stale link does not stop the walk: the voice is skipped and
 *          childHandle is still followed until -1. Caller holds the lock.
 */
int __fastcall snd_BroadcastKeyOff_58F7E9(unsigned int vidHandle);
/**
 * @brief Start a sound effect from the FX table (caller holds the lock).
 * @param fxId FX id (12-byte records in snd_PageIdTable_7CCBE0).
 * @param volume 0..127, 0xFF = table default.
 * @param pan 0..127 (0x40 centre), 0xFF = table default.
 * @return Vid or -1 if the FX id is not registered.
 * @details KeyOnRouter(macroId << 16 | priority << 8 | maxVoices, key | 0x80, volume, pan, 0xFF, 0xFF,
 *          0, 0xFF, volGroup, 0).
 */
int __fastcall snd_KeyOnPage_58ED9E(int16_t fxId, uint8_t volume, uint8_t pan);
/**
 * @brief Start a sound effect from the FX table (mixer-locked).
 * @param fxId FX id.
 * @param volume 0..127 or 0xFF.
 * @param pan 0..127 (0x40 centre) or 0xFF.
 * @return Vid, or -1 (also when the sound system is not initialised).
 */
int __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);
/**
 * @brief Set the volume group of an FX table entry (mixer-locked).
 * @param fxId FX id.
 * @param vGroup Volume group 0..31, or 0xFE.
 * @details vGroup 0xFE stores 0x1F without touching the ramp; any other value is stored and
 *          snd_CcRampSetState_593758(vGroup, 3) is called.
 */
void __fastcall snd_SetSongPageProgram_58EEBC(int16_t fxId, uint8_t vGroup);
/**
 * @brief snd_BroadcastKeyOff_58F7E9 under the mixer lock.
 * @param vidHandle Vid.
 * @return Core result, or -1 when not initialised.
 */
int __fastcall snd_BroadcastKeyOffLocked_58F878(unsigned int vidHandle);
/**
 * @brief Return @p vid if it still has a voice chain, else -1.
 * @param vid Vid number.
 * @return vid or -1.
 */
int __fastcall snd_ValidateVid_58EE9C(unsigned int vid);

#ifdef __cplusplus
}
#endif
