/**
 * @file songMgr_internal.h
 * @brief Internal declarations for the songMgr module: state globals,
 *        cross-module externs, and decompiler compatibility shims.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 *
 * Not part of the public API. Only songMgr TUs include this header.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

#include "songMgr/songMgr.h"
#include "songMgr/songMgr_types.h"

/* snd SongPage layer -- brings in snd_PageTransitionRequest (decompiler struct index 1027)
 * plus the ported page-transition entry points. */
#include "snd/snd_songpage.h"
#include "snd/snd_registry.h"
#include "snd/snd.h"
#include "gsys/log.h"     /* gsys_ReportFatalAssert */

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  decompiler compatibility shims                                       */
/* ================================================================== */

/* qmemcpy is the decompiler's spelling of an inlined memcpy. */
#ifndef qmemcpy
#define qmemcpy(dst, src, n)    memcpy((dst), (src), (n))
#endif

/* BYTE1 selects the second byte of an lvalue (assignable). */
#undef BYTE1
#define BYTE1(x)    (*((uint8_t *)&(x) + 1))

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#undef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ================================================================== */
/*  Assertion / log message string constants (kept verbatim)          */
/* ================================================================== */
/* These uppercase literals are the binary's assertion message globals,
 * with the exact .rdata texts. */
#define SONG_MGR_C_5FB628 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB668 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB6A8 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB6E8 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB728 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB768 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB7A8 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB7E8 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB828 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB868 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB8A8 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB8E8 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB928 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB978 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FB9C4 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBA10 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBA60 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBAA0 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBAE0 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBB34 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBB80 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBBCC "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBC18 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBC5C "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"
#define SONG_MGR_C_5FBCB4 "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c"

#define RES_NEQ_FALSE_5FB658  "res != FALSE"
#define RES_NEQ_FALSE_5FB698  "res != FALSE"
#define RES_NEQ_FALSE_5FB6D8  "res != FALSE"
#define RES_NEQ_FALSE_5FB718  "res != FALSE"
#define RES_NEQ_FALSE_5FB758  "res != FALSE"
#define RES_NEQ_FALSE_5FB798  "res != FALSE"
#define RES_NEQ_FALSE_5FB7D8  "res != FALSE"
#define RES_NEQ_FALSE_5FB818  "res != FALSE"
#define RES_NEQ_FALSE_5FB858  "res != FALSE"
#define RES_NEQ_FALSE_5FB898  "res != FALSE"
#define RES_NEQ_FALSE_5FBAD0  "res != FALSE"
#define MAXSONGS_NEQ_ZERO_5FB8D8 "MaxSongs != 0"
#define LIST_NEQ_NULL_5FB918  "List != NULL"
#define PUSH_NEQ_NULL_5FBA90  "Push != NULL"
#define BOX_ENTERMUSIC_LT_MAXSONGS_PLUS_2_5FB958   "box->EnterMusic < MaxSongs+2"
#define BOX_CHOICE1_LT_MAXSONGS_PLUS_2_5FB9A8      "box->Choice1 < MaxSongs+2"
#define BOX_FALLBACK_LT_MAXSONGS_PLUS_2_5FB9F4     "box->Fallback < MaxSongs+2"
#define BOX_LEAVEMUSIC_LT_MAXSONGS_PLUS_2_5FBA40   "box->LeaveMusic < MaxSongs+2"
#define SM_CURRENTSONG_SID_NEQ_0XFFFFFFFF_5FBB10   "sm_CurrentSong.sid != 0xffffffff"
#define SM_BOXINFO_MAXLOOPS_NEQ_0_5FBB64           "sm_BoxInfo.MaxLoops != 0"
#define SM_BOXINFO_MAXLOOPS_NEQ_0_5FBBB0           "sm_BoxInfo.MaxLoops != 0"
#define SM_STACKPTR_LT_SM_STACK_SIZE_5FBBFC        "sm_StackPtr < SM_STACK_SIZE"
#define SM_STACKPTR_NEQ_0_5FBC48                   "sm_StackPtr != 0"
#define BOX_BASETYPE_EQ_L3DP_TYPE_MUSIC_SWITCH_5FBC8C "box->BaseType == L3DP_TYPE_MUSIC_Switch"
#define BOX_BASETYPE_EQ_L3DP_TYPE_MUSIC_SWITCH_5FBCE4 "box->BaseType == L3DP_TYPE_MUSIC_Switch"

/* ================================================================== */
/*  Music-switch box info (staged copy and configured copy)           */
/* ================================================================== */

/**
 * @brief Per-box music transition parameters. One instance holds the values
 *        staged from the last entered music-switch box, a second instance
 *        holds the level-configured copy.
 */
typedef struct songMgr_BoxInfo
{
    float    fadeOutSeconds;     /* +0x00 */
    float    fadeInSeconds;      /* +0x04 */
    char     reserved08[16];     /* +0x08 */
    int      loopMaxBars;        /* +0x18 */
    int      maxLoops;           /* +0x1C */
    uint16_t fallbackSongIdx;    /* +0x20 */
    uint16_t choice1SongIdx;     /* +0x22 */
    int16_t  followupSongIdx;    /* +0x24 */
    char     loopFlag;           /* +0x26 */
    char     advTriggerNow;      /* +0x27 */
    char     enterFlag;          /* +0x28 */
    char     advKeyIdx;          /* +0x29 */
    char     advKeyState;        /* +0x2A */
    char     advCounterIdx;      /* +0x2B */
    int      advCounterTarget;   /* +0x2C */
} songMgr_BoxInfo;

_Static_assert(sizeof(songMgr_BoxInfo) == 0x30, "songMgr_BoxInfo size");
_Static_assert(offsetof(songMgr_BoxInfo, fadeOutSeconds) == 0x00, "songMgr_BoxInfo.fadeOutSeconds");
_Static_assert(offsetof(songMgr_BoxInfo, fadeInSeconds) == 0x04, "songMgr_BoxInfo.fadeInSeconds");
_Static_assert(offsetof(songMgr_BoxInfo, reserved08) == 0x08, "songMgr_BoxInfo.reserved08");
_Static_assert(offsetof(songMgr_BoxInfo, loopMaxBars) == 0x18, "songMgr_BoxInfo.loopMaxBars");
_Static_assert(offsetof(songMgr_BoxInfo, maxLoops) == 0x1C, "songMgr_BoxInfo.maxLoops");
_Static_assert(offsetof(songMgr_BoxInfo, fallbackSongIdx) == 0x20, "songMgr_BoxInfo.fallbackSongIdx");
_Static_assert(offsetof(songMgr_BoxInfo, choice1SongIdx) == 0x22, "songMgr_BoxInfo.choice1SongIdx");
_Static_assert(offsetof(songMgr_BoxInfo, followupSongIdx) == 0x24, "songMgr_BoxInfo.followupSongIdx");
_Static_assert(offsetof(songMgr_BoxInfo, loopFlag) == 0x26, "songMgr_BoxInfo.loopFlag");
_Static_assert(offsetof(songMgr_BoxInfo, advTriggerNow) == 0x27, "songMgr_BoxInfo.advTriggerNow");
_Static_assert(offsetof(songMgr_BoxInfo, enterFlag) == 0x28, "songMgr_BoxInfo.enterFlag");
_Static_assert(offsetof(songMgr_BoxInfo, advKeyIdx) == 0x29, "songMgr_BoxInfo.advKeyIdx");
_Static_assert(offsetof(songMgr_BoxInfo, advKeyState) == 0x2A, "songMgr_BoxInfo.advKeyState");
_Static_assert(offsetof(songMgr_BoxInfo, advCounterIdx) == 0x2B, "songMgr_BoxInfo.advCounterIdx");
_Static_assert(offsetof(songMgr_BoxInfo, advCounterTarget) == 0x2C, "songMgr_BoxInfo.advCounterTarget");

/* ================================================================== */
/*  songMgr module data (owned here)                                  */
/* ================================================================== */

extern songMgr_SongTableEntry songMgr_SongTable_5FB4D0[50];
extern uint8_t  songMgr_LevelSongIds_5FB600[24];    /* per-level default page-id table */
extern uint16_t songMgr_EventSongPageIds_5FB618[8]; /* per-event song page-id table    */

extern char                     songMgr_TransitionPending_64BD18;
extern char                     songMgr_PageCacheCount_64BD1C;
extern char                     songMgr_AdvanceDirty_64BD20;
extern char                     songMgr_Initialized_64BD24;
extern songMgr_SongDescriptor   songMgr_BoxSwitchSong_64BD28;
extern songMgr_BoxInfo          songMgr_BoxInfo_64BD50;
extern float                    songMgr_FadeTimerSec_64BD80;
extern uint8_t                  songMgr_AdvCounterIdx_64BD84;
extern songMgr_SongDescriptor   songMgr_CurrentSong_64BD88;
extern char                     songMgr_StateDirty_64BDAC;
extern songMgr_SongDescriptor   songMgr_PendingSong_64BDB0;
extern uint8_t                  songMgr_AdvKeyState_64BDD4;
extern int                      songMgr_LoopBarTarget_64BDD8;
extern uint8_t                  songMgr_AdvKeyIdx_64BDDC;
extern char                     songMgr_BoxSongQueued_64BDE0;
extern char                     songMgr_AdvanceLogicEnabled_64BDE4;
extern songMgr_SongDescriptor   songMgr_StartSong_64BDE8;
extern char                     songMgr_FadeOutSectionPending_64BE0C;
extern char                     songMgr_AdvanceActive_64BE10;
extern songMgr_PageCacheSlot    songMgr_PageCache_64BE18[8];
extern char                     songMgr_BoxInfoPending_64BE98;
extern int                      songMgr_AdvCounterTarget_64BE9C;
extern char                     songMgr_LoopMode_64BEA0;
extern char                     songMgr_UnusedFlagA_64BEA4;
extern char                     songMgr_AdvanceActiveMirror_64BEA8;
extern char                     songMgr_UnusedFlagB_64BEAC;
extern songMgr_SongDescriptor   songMgr_CurSong_64BEB0;
extern char                     songMgr_RestartPending_64BED4;
extern char                     songMgr_FadeOutActive_64BED8;
extern char                     songMgr_UnusedFlagC_64BEDC;
extern songMgr_SongDescriptor   songMgr_QueuedSong_64BEE0;
extern float                    songMgr_FadeThresholdSec_64BF04;
extern songMgr_BoxInfo          songMgr_CfgBoxInfo_64BF08;
extern int                      songMgr_SectionCounterBase_64BF38;
extern char                     songMgr_HasActiveSong_64BF3C;
extern songMgr_StackEntry       songMgr_Stack_64BF40[8];
extern uint8_t                  songMgr_StackPtr_64C020;
extern char                     songMgr_TransitionPhase_64C024;
extern songMgr_SongDescriptor   songMgr_NextSong_64C028;
extern char                     songMgr_NextSongPending_64C04C;
extern songMgr_SongDescriptor   songMgr_CandidateSong_64C050;
extern char                     songMgr_FadeTimerActive_64C074;

/* ================================================================== */
/*  Cross-module externs (owned by already-landed sibling libs)       */
/* ================================================================== */

/* game.lib -- current level id (game_level_id enum, 1 byte storage). */
extern int                      game_levelId_704264;

/* game.lib -- resource-manager thread parameter (-1 = none). */
extern int                      game_ThreadIndex_704FF0;

/* radar.lib */
extern float                    radar_TrackedMessageRadius_5F9A30;
extern int                      mission_Counters_70525C[129];
extern uint8_t                  mission_GameSystemFlags_70547F[129];

/* camera.lib */
extern int                      mission_PauseFlag_704D28;
extern unsigned int             mission_ModeFlags_704D38;

/* l3d.lib -- level placement data (opaque here; only numBoxes/boxes read).
 * Offsets match struct l3d_LevelData: the box count/array live at +0x30/+0x34,
 * not at +0x04/+0x08 (l3d_LoadLevelData's own box loop is `cmp ecx,[eax+0x30]`
 * / `mov eax,[edx+0x34]`). The short mirror made songMgr_LoadSongTable walk
 * objects[] as a box array and fault. */
typedef struct l3d_LevelDataBlock
{
    char            pad0[0x30];
    unsigned int    numBoxes;    /* +0x30 */
    int           **boxes;       /* +0x34 array of box (int*) records */
} l3d_LevelDataBlock;
extern l3d_LevelDataBlock      *l3d_LevelData_704040;

/* camera.lib -- L3DP box lookup by name; returns a box record pointer. */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);

/* audio.lib */
int   __cdecl audio_SetInstrument_45D488(uint16_t program);
int   __cdecl audio_LoadSong_45D4B4(int threadId, int songId);
void  __cdecl audio_FreeSongs_45D624(int songId);
void *__cdecl audio_GetSongData_45D6C0(int songId);

/* gsys.lib */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

/* ================================================================== */
/*  snd module callees                                                */
/* ================================================================== */

/* All of the snd_* SongPage-layer callees used by songMgr now live in
 * snd.lib (snd_songpage.c) and are declared by <snd/snd_songpage.h>,
 * included above: snd_IsPageHandleValid_59471A, snd_SongPageStopLocked_594A6A,
 * snd_PageSetLoop_594AC8, snd_PageGetLoopCount_594668,
 * snd_PageCrossFadeDone_5953BF, snd_PageCrossFadeLocked_59538D.
 * Do not re-declare them here -- a local decl with a different calling
 * convention silently shadows the real symbol under /FORCE:MULTIPLE. */

#ifdef __cplusplus
}
#endif
