/**
 * @file songMgr_types.h
 * @brief Struct layout catalog for the songMgr (music/song manager) module.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 *
 * All layouts are byte-faithful to the shipping binary
 * (Rogue Squadron.EXE, decompiler type library). Field widths match the
 * binary; _Static_assert guards below pin the canonical sizes.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Full descriptor for one song "slot" (playing / pending / next / ...).
 *
 * 0x24 (36) bytes. @c sid is the snd song-page handle
 * (snd_StartSongPageLocked_597258 result; -1 = none). @c sectionRef is the 1-based song-table
 * reference (index + 2). The advFlagN bytes carry transition-mode bits.
 *
 * Original: songMgr_SongDescriptor.
 */
typedef struct songMgr_SongDescriptor
{
    unsigned int    sid;         /* +0x00 song-page handle (-1 = none) */
    uint16_t        program;     /* +0x04 */
    uint16_t        pageId;      /* +0x06 */
    char            sectionByte; /* +0x08 */
    char            pad9;        /* +0x09 */
    int16_t         sectionRef;  /* +0x0A 1-based song-table ref (idx + 2) */
    char            advFlag1;    /* +0x0C */
    char            advFlag2;    /* +0x0D */
    char            advFlag3;    /* +0x0E */
    char            advFlag4;    /* +0x0F */
    int16_t         ccRampMs1;   /* +0x10 */
    int16_t         ccRampMs2;   /* +0x12 */
    char            tail[16];    /* +0x14 */
} songMgr_SongDescriptor;

/**
 * @brief One entry of the 8-deep song stack (enter/leave nesting).
 *
 * 0x1C (28) bytes.
 *
 * Original: songMgr_StackEntry.
 */
typedef struct songMgr_StackEntry
{
    unsigned int    sid;         /* +0x00 song-page handle */
    int16_t         program;     /* +0x04 */
    int16_t         pageId;      /* +0x06 */
    int16_t         sectionRef;  /* +0x08 */
    char            sectionByte; /* +0x0A */
    char            pad11[17];   /* +0x0B */
} songMgr_StackEntry;

/**
 * @brief One slot of the 8-way page cache (LRU by @c age).
 *
 * 0x10 (16) bytes. @c key = (program << 16) | pageId, or -1 for empty.
 *
 * Original: songMgr_PageCacheSlot.
 */
typedef struct songMgr_PageCacheSlot
{
    int             key;         /* +0x00 (program<<16)|pageId, -1 = empty */
    unsigned int    handle;      /* +0x04 song-page handle */
    unsigned int    age;         /* +0x08 LRU age counter */
    uint8_t         flag;        /* +0x0C PendingSong.advFlag2 at insert (1 = stop with ramp on reuse) */
    char            pad13[3];    /* +0x0D */
} songMgr_PageCacheSlot;

/**
 * @brief Static song table row (program / pageId / section / load priority).
 *
 * 6 bytes. Sentinel row is { -1, 0xFFFF, 0xFF, 0 }.
 *
 * Original: songMgr_SongTableEntry.
 */
typedef struct songMgr_SongTableEntry
{
    int16_t         program;     /* +0x00 (-1 sentinel) */
    uint16_t        pageId;      /* +0x02 (0xFFFF sentinel) */
    char            sectionByte; /* +0x04 */
    uint8_t         priority;    /* +0x05 load-sort priority */
} songMgr_SongTableEntry;

/**
 * @brief Transient sort node used by LoadSongTable's priority list.
 *
 * 8 bytes. An intrusive singly-linked list threaded by @c self / @c next
 * indices into the caller's array.
 *
 * Original: songMgr_SongLoadEntry.
 */
typedef struct songMgr_SongLoadEntry
{
    int16_t         self;        /* +0x00 own index */
    int16_t         priority;    /* +0x02 sort key */
    int16_t         program;     /* +0x04 program id payload */
    int16_t         next;        /* +0x06 next index (-1 terminator) */
} songMgr_SongLoadEntry;

/**
 * @brief 64-byte box-info / begin-song configuration block.
 *
 * Passed by BeginSong and HandleMusicSwitchBox; mirrors the L3DP
 * music-switch box's field block.
 *
 * Original: songMgr_BoxConfig.
 */
typedef struct songMgr_BoxConfig
{
    float           fadeOutSeconds;    /* +0x00 */
    float           fadeInSeconds;     /* +0x04 */
    int             loopMaxBars;       /* +0x08 */
    int             loopMaxRandRange;  /* +0x0C */
    char            pad10[16];         /* +0x10 */
    uint16_t        songIdx;           /* +0x20 song ref (table row + 2; 0/1 special) */
    int16_t         fallbackSongIdx;   /* +0x22 box Fallback song ref */
    int16_t         choice1SongIdx;    /* +0x24 box Choice1 song ref */
    int16_t         advFollowupIdx;    /* +0x26 */
    int16_t         ccRampMs2;         /* +0x28 */
    int16_t         ccRampMs1;         /* +0x2A */
    int16_t         boxIndex;          /* +0x2C sending box index (-1 = none) */
    char            enterFlag;         /* +0x2E */
    char            advFlag1;          /* +0x2F */
    char            loopFlag;          /* +0x30 */
    char            advTriggerNow;     /* +0x31 */
    char            advFlag3;          /* +0x32 */
    char            advKeyIdx;         /* +0x33 */
    char            advKeyState;       /* +0x34 */
    char            advCounterIdx;     /* +0x35 */
    char            pad36[2];          /* +0x36 */
    int             advCounterTarget;  /* +0x38 */
    char            pad3C[4];          /* +0x3C */
} songMgr_BoxConfig;

/**
 * @brief L3DP music-switch box (baseType == 16) as read by the trigger fns.
 *
 * Original: songMgr_L3dpMusicSwitchBox.
 */
typedef struct songMgr_L3dpMusicSwitchBox
{
    int16_t         baseType;    /* +0x00 must be 16 (L3DP_TYPE_MUSIC_SWITCH) */
    char            pad2[50];    /* +0x02 */
    int             flagBits;    /* +0x34 */
    char            pad38[4];    /* +0x38 */
    int             songEnter;   /* +0x3C */
    int             songChoice1; /* +0x40 */
    int             songFallback;/* +0x44 */
    int             songLeave;   /* +0x48 */
    char            pad4C[4];    /* +0x4C */
    float           fadeInSeconds2; /* +0x50 seconds -> ccRampMs2 */
    float           fadeInSeconds1; /* +0x54 seconds -> ccRampMs1 */
} songMgr_L3dpMusicSwitchBox;

/* Canonical size guards -- pin the binary struct sizes. */
_Static_assert(sizeof(songMgr_SongDescriptor)      == 0x24, "songMgr_SongDescriptor must be 0x24");
_Static_assert(sizeof(songMgr_StackEntry)          == 0x1C, "songMgr_StackEntry must be 0x1C");
_Static_assert(sizeof(songMgr_PageCacheSlot)       == 0x10, "songMgr_PageCacheSlot must be 0x10");
_Static_assert(sizeof(songMgr_SongTableEntry)      == 6,    "songMgr_SongTableEntry must be 6");
_Static_assert(sizeof(songMgr_SongLoadEntry)       == 8,    "songMgr_SongLoadEntry must be 8");
_Static_assert(sizeof(songMgr_BoxConfig)           == 0x40, "songMgr_BoxConfig must be 0x40");
_Static_assert(sizeof(songMgr_L3dpMusicSwitchBox)  == 0x58, "songMgr_L3dpMusicSwitchBox must be 0x58");
_Static_assert(offsetof(songMgr_PageCacheSlot, flag)            == 0x0C, "songMgr_PageCacheSlot.flag at +0x0C");
_Static_assert(offsetof(songMgr_BoxConfig, fadeInSeconds)       == 0x04, "songMgr_BoxConfig.fadeInSeconds at +0x04");
_Static_assert(offsetof(songMgr_BoxConfig, songIdx)             == 0x20, "songMgr_BoxConfig.songIdx at +0x20");
_Static_assert(offsetof(songMgr_BoxConfig, fallbackSongIdx)     == 0x22, "songMgr_BoxConfig.fallbackSongIdx at +0x22");
_Static_assert(offsetof(songMgr_BoxConfig, choice1SongIdx)      == 0x24, "songMgr_BoxConfig.choice1SongIdx at +0x24");
_Static_assert(offsetof(songMgr_BoxConfig, boxIndex)            == 0x2C, "songMgr_BoxConfig.boxIndex at +0x2C");
_Static_assert(offsetof(songMgr_BoxConfig, advCounterTarget)    == 0x38, "songMgr_BoxConfig.advCounterTarget at +0x38");
_Static_assert(offsetof(songMgr_L3dpMusicSwitchBox, songEnter)  == 0x3C, "songMgr_L3dpMusicSwitchBox.songEnter at +0x3C");
_Static_assert(offsetof(songMgr_L3dpMusicSwitchBox, fadeInSeconds2) == 0x50, "songMgr_L3dpMusicSwitchBox.fadeInSeconds2 at +0x50");
_Static_assert(offsetof(songMgr_L3dpMusicSwitchBox, fadeInSeconds1) == 0x54, "songMgr_L3dpMusicSwitchBox.fadeInSeconds1 at +0x54");

#ifdef __cplusplus
}
#endif
