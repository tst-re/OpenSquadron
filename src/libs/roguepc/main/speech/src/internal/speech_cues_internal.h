#pragma once

/**
 * @file speech_cues_internal.h
 * @brief SPEECH module -- private state, constants and cross-lib callees.
 *
 * Private to speech.lib: the speech_Consts constants, the queue-entry layout,
 * every module global (defined in speech_cues_globals.c and speech_volume.c),
 * the assert strings, and extern prototypes of the snd / data / gsys / game /
 * mission / subtitles callees.
 *
 * Original source file: RoguePC\src\main\Speech.c.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "speech/speech.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  speech_Consts                                                      */
/* ------------------------------------------------------------------ */

#define SPEECH_QUEUE_CAPACITY   16     /* 0x10 */
#define SPEECH_CHANNEL_COUNT    8      /* 0x8  */
#define SPEECH_SAMPLE_ID_MAX    0x2F4  /* 756 cue ids */
#define SPEECH_NULL_SAMPLE_ID   0x28C  /* 652 = CUE_NO_LINE_652 */
#define SPEECH_VOLUME_MAX       0x7F

/* ------------------------------------------------------------------ */
/*  speech_QueueEntry (12 bytes)                                       */
/* ------------------------------------------------------------------ */

typedef struct speech_QueueEntry {
    float            delay;      /* +0x00 seconds before the line starts */
    uint16_t         sampleId;   /* +0x04 cue id */
    speech_QueueFlag flags;      /* +0x06 SPEECH_FLAG_* */
    uint8_t          volume;     /* +0x08 0..127 */
    uint8_t          _pad[3];    /* +0x09 */
} speech_QueueEntry;

_Static_assert(sizeof(speech_QueueEntry) == 12, "speech_QueueEntry size");
_Static_assert(offsetof(speech_QueueEntry, sampleId) == 4, "speech_QueueEntry.sampleId");
_Static_assert(offsetof(speech_QueueEntry, flags) == 6, "speech_QueueEntry.flags");
_Static_assert(offsetof(speech_QueueEntry, volume) == 8, "speech_QueueEntry.volume");

/* ------------------------------------------------------------------ */
/*  Queue / flag globals (speech_cues_globals.c, .bss 0x64C078..)       */
/* ------------------------------------------------------------------ */

extern char              speech_DisabledFlag_64C078;      /* 0x64C078 */
extern char              speech_PausedFlag_64C07C;        /* 0x64C07C */
extern char              speech_QueueFreeSlots_64C080;    /* 0x64C080 */
extern void              *speech_SpeechRAM_64C084;        /* 0x64C084 */
extern int16_t           speech_RotatingSlot_64C0B4;      /* 0x64C0B4 last started slot 0..7 */
extern char              speech_LockedFlag_64C0B8;        /* 0x64C0B8 */
extern uint8_t           speech_QueueWriteIdx_64C0BC;     /* 0x64C0BC */
extern uint8_t           speech_QueueReadIdx_64C0C0;      /* 0x64C0C0 */
extern uint8_t           speech_CurrentChannel_64C0C4;    /* 0x64C0C4 1-based, 0 = none */
extern int               speech_ResourceHandle_64C0D0;    /* 0x64C0D0 never set in the shipped build */
extern int16_t           speech_LastSampleId_64C0D4;      /* 0x64C0D4 */
extern float             speech_DelayTimer_64C0DC;        /* 0x64C0DC */
extern float             speech_FadeOutTimer_64C0E0;      /* 0x64C0E0 */
extern speech_QueueEntry speech_Queue_64C0E8[SPEECH_QUEUE_CAPACITY]; /* 0x64C0E8 */
extern char              *speech_PackageNames_5FC2F8[1];  /* 0x5FC2F8 {"speech"} */

/* ------------------------------------------------------------------ */
/*  Stream / volume globals (speech_volume.c)                          */
/* ------------------------------------------------------------------ */

/* 1-based channel tables ([0] is never written). The binary indexes them with
 * the channel through these bases and with the 0-based slot through base + 1
 * entry: the source arrays are 8 entries at 0x64C090 / 0x64C0C8 indexed
 * [channel - 1], with the -1 folded into the address. */
extern void    *speech_ChannelHandles_64C08C[SPEECH_CHANNEL_COUNT + 1];
extern uint8_t  speech_ChannelVolumes_64C0C7[SPEECH_CHANNEL_COUNT + 1];
extern float    speech_EffectiveVolume_64C088;    /* user volume * scale */
extern float    speech_VolumeScale_64C0B0;        /* runtime scale */
extern float    speech_UserVolume_64C0D8;         /* options slider / 127 */

/* Cue id -> voice stream index (0 = no recording); also the subtitle line. */
extern int16_t speech_CueStreamIndex_5FBD10[SPEECH_SAMPLE_ID_MAX]; /* 0x5FBD10 */

/* ------------------------------------------------------------------ */
/*  Assert strings (.data)                                             */
/* ------------------------------------------------------------------ */

extern char SPEECH_C_5FC304[];
extern char PACKAGE_ID_LT_SPEECH_NUM_PACKAGES_5FC330[];
extern char SPEECH_C_5FC3AC[];
extern char SPEECHRAM_5FC3D8[];
extern char SPEECH_C_5FC3E4[];
extern char RES_NEQ_FALSE_5FC410[];

/** @brief gsys.lib: report a failed assertion (the original _assert continues). */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/** @brief mission.lib: pause / mode word (cmp dword ptr ..., 0). Original: 0x704D28. */
extern int mission_PauseFlag_704D28;

/* ------------------------------------------------------------------ */
/*  Cross-lib callees already defined elsewhere (extern-declare only)  */
/* ------------------------------------------------------------------ */

/* game_Options_704240: option / FF-gating flag word (game_LevelState_704220.options). */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/** @brief game.lib active thread index used by resource unload. Original: 0x704FF0. */
extern int game_ThreadIndex_704FF0;

/** @brief snd.lib: true while the stream handle owns a slot. 
 *  bool in snd.lib; declared as the AL byte here because speech_IsPlaying_48B2D5
 *  returns that byte unchanged. */
extern char __fastcall snd_IsSoundActive_59D527(void *streamHandle);

/** @brief snd.lib: stop a stream by handle; 1 when a slot was found.
 * */
extern bool __fastcall snd_StreamCodecClose_59D3FA(void *streamHandle);

/** @brief snd.lib: playback position of a stream in seconds; also writes the
 *  stream's decoded length (seconds) through @p outDurationSec.
 * */
extern float __fastcall snd_StreamGetPosition_59D9A3(void *streamHandle, float *outDurationSec);

/** @brief snd.lib: open a speech stream for a bank entry; (void *)-1 on failure.
 * */
extern void *__fastcall snd_StreamCodecOpen_59D0B0(unsigned int entryIdx, unsigned int sampleRate,
                                                   uint8_t channelHint, uint8_t vol1, uint8_t vol2,
                                                   uint8_t vol3, uint8_t vol4);

/** @brief snd.lib: set the four mixer volume bytes of a stream; 1 when the handle resolved.
 * */
extern bool __fastcall snd_StreamCodecSetVolume_59D56F(void *streamHandle, uint8_t vol1,
                                                       uint8_t vol2, uint8_t vol3, uint8_t vol4);

/** @brief snd.lib: initialise the stream manager. */
extern void snd_StreamInit_59DAAF(void);

/** @brief snd.lib: cache the loaded speech bank. 
 *  @return 1 on success, 0 if uninitialised. bool in snd.lib; declared as the AL
 *  byte here because speech_Startup_48AF00 returns that byte unchanged. */
extern char __fastcall snd_StreamCacheFormat_59DA6A(void *speechBank, int threadIndex);

/** @brief snd.lib: tear down the stream manager. */
extern void snd_StreamShutdown_59DB7C(void);

/** @brief data.lib: load a named raw-data resource (default thread/params). */
void *__cdecl data_LoadRawDataDefault_469116(const char *resourceName);

/** @brief gsys.lib: free a heap block. */
extern void __stdcall gsys_free_584960(void *ptr);

/** @brief gsys.lib: unload a resource handle. */
extern char __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);

/** @brief subtitles.lib: begin showing a subtitle synced to a voice stream.
 *  Signature mirrors subtitles/subtitles.h. */
extern void __cdecl subtitles_Show_48BD0C(uint16_t stringId, void *voiceStream);

/** @brief subtitles.lib: mark the currently-shown subtitle inactive.
 *  Signature mirrors subtitles/subtitles.h. */
extern void __cdecl subtitles_Hide_48BD4D(void);

/** @brief snd.lib: mixer-locked aux-send ramp (music/SFX ducking).
 *  Signature mirrors snd/snd_3d.h. */
extern void __fastcall snd_AuxRampSetLocked_593722(uint8_t targetValue, uint16_t durationQ, uint8_t slot);

#ifdef __cplusplus
}
#endif
