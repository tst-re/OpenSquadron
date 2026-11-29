/**
 * @file songMgr_data.c
 * @brief songMgr module state globals + static .rdata tables.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 *
 * Holds the definition (storage) of every songMgr_* global plus the two
 * module-local .rdata lookup tables (songMgr_LevelSongIds_5FB600 /
 * songMgr_EventSongPageIds_5FB618). Other
 * songMgr TUs reference these via extern in songMgr_internal.h.
 */
#include "internal/songMgr_internal.h"

/* -------------------------------------------------------------------- */
/*  Static song table (0x5FB4D0). Sentinel row = { -1, 0xFFFF, ... }.   */
/* -------------------------------------------------------------------- */
songMgr_SongTableEntry songMgr_SongTable_5FB4D0[50] =
{
    { 4, 6u, 'x', 0u },
    { 4, 7u, 'x', 0u },
    { 4, 8u, 'x', 0u },
    { 4, 9u, 'x', 0u },
    { 4, 10u, 'x', 0u },
    { 5, 11u, 'v', 0u },
    { 5, 12u, 'v', 0u },
    { 6, 13u, 'x', 0u },
    { 6, 14u, 'x', 0u },
    { 7, 15u, '|', 0u },
    { 7, 16u, 'x', 0u },
    { 8, 17u, 'x', 0u },
    { 8, 18u, 'x', 0u },
    { 8, 19u, 'x', 0u },
    { 8, 20u, 'x', 0u },
    { 9, 21u, 'x', 0u },
    { 9, 22u, 'x', 0u },
    { 10, 24u, 'x', 0u },
    { 10, 25u, 'x', 0u },
    { 11, 26u, 'x', 0u },
    { 11, 27u, 'x', 0u },
    { 12, 28u, 'x', 0u },
    { 12, 29u, 'x', 0u },
    { 13, 30u, 's', 0u },
    { 14, 31u, 'x', 0u },
    { 15, 32u, 'x', 0u },
    { 15, 33u, 'x', 0u },
    { 16, 34u, 'x', 0u },
    { 16, 35u, 'x', 0u },
    { 17, 36u, 'x', 0u },
    { 18, 37u, 'x', 0u },
    { 18, 38u, 'x', 0u },
    { 18, 39u, 'x', 0u },
    { 18, 40u, 'x', 0u },
    { 19, 41u, 'x', 0u },
    { 19, 42u, 'x', 0u },
    { 20, 43u, 'x', 0u },
    { 21, 44u, 'x', 0u },
    { 22, 45u, 'x', 0u },
    { 23, 46u, 'x', 0u },
    { 23, 47u, 'n', 0u },
    { 24, 48u, 'x', 0u },
    { 25, 49u, 'x', 0u },
    { 26, 50u, 'x', 0u },
    { 27, 51u, 'x', 0u },
    { 28, 52u, 'x', 0u },
    { 31, 92u, 'x', 0u },
    { 33, 95u, 'x', 0u },
    { 34, 96u, 'x', 0u },
    { -1, 65535u, '\xFF', 0u }
};

/* Per-level default song page-id table (0x5FB600), indexed by game_level_id
 * (0..18 live, 19..23 unused). songMgr_Tick_489A15 feeds songMgr_LevelSongIds_5FB600[levelId]
 * to songMgr_FindSongIdxByLevelId_489104, which linear-scans
 * songMgr_SongTable_5FB4D0 for a row whose pageId matches.
 *
 * This was previously written as the string literal "\r \"%)" -- which is the
 * printable-ASCII subset of the real array, left-compacted. The data export
 * exporter strips control characters, so 14 of the 19 live bytes vanished and
 * every level drew the wrong row: level 0 resolved to page 13, which is
 * bit-identically Nonnah's descriptor, and levels 5..18 resolved to 0, which
 * matches no row at all -- the scan then ran past the sentinel to i=50 and
 * songMgr_LoadSongTable wrote list[50] into a 49-byte allocation.
 *
 * Verified byte-for-byte against Rogue Squadron.EXE .data, VA 0x5FB600 /
 * file offset 0x1F9E00:
 *   06 0c 0d 0f 06 15 18 1a 1c 0f 1e 1f 11 20 22 0f 25 29 1f 00 00 00 00 00 */
uint8_t songMgr_LevelSongIds_5FB600[24] =
{
    0x06u, 0x0Cu, 0x0Du, 0x0Fu, 0x06u, 0x15u, 0x18u, 0x1Au,
    0x1Cu, 0x0Fu, 0x1Eu, 0x1Fu, 0x11u, 0x20u, 0x22u, 0x0Fu,
    0x25u, 0x29u, 0x1Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
};

/* Per-event song page-id table (0x5FB618), indexed by the level-event index
 * of songMgr_QueueLevelEventSong_48A737. */
uint16_t songMgr_EventSongPageIds_5FB618[8] = { 53u, 54u, 55u, 89u, 60u, 58u, 57u, 59u };

/* -------------------------------------------------------------------- */
/*  Runtime state cluster (0x64BD18 .. 0x64C074).                       */
/* -------------------------------------------------------------------- */
char                    songMgr_TransitionPending_64BD18;
char                    songMgr_PageCacheCount_64BD1C;
char                    songMgr_AdvanceDirty_64BD20;
char                    songMgr_Initialized_64BD24;
songMgr_SongDescriptor  songMgr_BoxSwitchSong_64BD28;
songMgr_BoxInfo         songMgr_BoxInfo_64BD50;
float                   songMgr_FadeTimerSec_64BD80;
uint8_t                 songMgr_AdvCounterIdx_64BD84;
songMgr_SongDescriptor  songMgr_CurrentSong_64BD88;
char                    songMgr_StateDirty_64BDAC;
songMgr_SongDescriptor  songMgr_PendingSong_64BDB0;
uint8_t                 songMgr_AdvKeyState_64BDD4;
int                     songMgr_LoopBarTarget_64BDD8;
uint8_t                 songMgr_AdvKeyIdx_64BDDC;
char                    songMgr_BoxSongQueued_64BDE0;
char                    songMgr_AdvanceLogicEnabled_64BDE4;
songMgr_SongDescriptor  songMgr_StartSong_64BDE8;
char                    songMgr_FadeOutSectionPending_64BE0C;
char                    songMgr_AdvanceActive_64BE10;
songMgr_PageCacheSlot   songMgr_PageCache_64BE18[8];
char                    songMgr_BoxInfoPending_64BE98;
int                     songMgr_AdvCounterTarget_64BE9C;
char                    songMgr_LoopMode_64BEA0;
char                    songMgr_UnusedFlagA_64BEA4;
char                    songMgr_AdvanceActiveMirror_64BEA8;
char                    songMgr_UnusedFlagB_64BEAC;
songMgr_SongDescriptor  songMgr_CurSong_64BEB0;
char                    songMgr_RestartPending_64BED4;
char                    songMgr_FadeOutActive_64BED8;
char                    songMgr_UnusedFlagC_64BEDC;
songMgr_SongDescriptor  songMgr_QueuedSong_64BEE0;
float                   songMgr_FadeThresholdSec_64BF04;
songMgr_BoxInfo         songMgr_CfgBoxInfo_64BF08;
int                     songMgr_SectionCounterBase_64BF38;
char                    songMgr_HasActiveSong_64BF3C;
songMgr_StackEntry      songMgr_Stack_64BF40[8];
uint8_t                 songMgr_StackPtr_64C020;
char                    songMgr_TransitionPhase_64C024;
songMgr_SongDescriptor  songMgr_NextSong_64C028;
char                    songMgr_NextSongPending_64C04C;
songMgr_SongDescriptor  songMgr_CandidateSong_64C050;
char                    songMgr_FadeTimerActive_64C074;
