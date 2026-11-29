#pragma once

/**
 * @file game_level15_internal.h
 * @brief Cross-lib forward declarations + Level-15-local state consumed by
 *        game_level15.c / game_level15_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-15-local declarations only.
 *
 * Internal-only header -- do not move to @c include/game/.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  mission.lib public API.                                            */
/* ------------------------------------------------------------------ */
#include "mission/mission.h"

/* ------------------------------------------------------------------ */
/*  Speech-cue identifiers (speech_cue enum subset actually used by the */
/*  Level-15 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCue_40BB46 / _Delayed_40BB5D take   */
/*  a plain `int cueId` (the enum itself has not been ported wholesale), */
/*  so these are declared as plain enum constants local to this TU.      */
/* ------------------------------------------------------------------ */
enum game_level15_speech_cue {
    CUE_SIR_THE_DEVASTATORS_ARE_GETTING_72         = 0x48,
    CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_186       = 0xBA,
    CUE_MORE_FIGHTERS_INBOUND_ON_ONE_491           = 0x1EB,
    CUE_WHOA_THAT_GOT_HIM_508                      = 0x1FC,
    CUE_ANOTHER_VICTORY_FOR_ROGUE_560              = 0x230,
    CUE_GREAT_JOB_MYNOCK_WE_STOPPED_THE_591        = 0x24F,
    CUE_A_BEAUTIFUL_WORLD_SACRIFICED_FOR_592       = 0x250,
    CUE_R2_05_624                                  = 0x270,
    CUE_WEAPONS_MALFUNCTION_659                    = 0x293,
    CUE_CALAMARI_ISN_T_SAFE_UNTIL_THOSE_685        = 0x2AD,
    CUE_THIS_IS_ROGUE_THREE_SIR_MY_R2_HAS_686      = 0x2AE,
    CUE_LET_S_TAKE_OUT_THE_LEG_JETS_687            = 0x2AF,
    CUE_IF_WE_DESTROY_THE_LEGS_THE_688             = 0x2B0,
};

/* ------------------------------------------------------------------ */
/*  L3DP mission-box / music-range name literals genuinely missing      */
/*  everywhere (not owned by camera.lib or any other already-linked     */
/*  lib) -- new definitions in game_level15_globals.c; extern-declared  */
/*  here. Content confirmed verbatim in the master pseudocode export    */
/*  (decompiler-resolved string literals, Rogue Squadron.EXE.c lines           */
/*  79781-79787), unlike the blank placeholders in the decompiler split     */
/*  data slice.                                                         */
/* ------------------------------------------------------------------ */
extern char DEV_SOUTH_6097CC[];
extern char DEV_SOUTH_6097D8[];
extern char DEV_NORTH_6097E4[];
extern char DEV_EAST_6097F0[];
extern char MUSICRNG_LEVELSETTINGS_6097FC[];
extern char MUSICRNG_LEVELSETTINGS_609814[];
extern char MUSICRNG_LEVELSETTINGS_60982C[];

/* ------------------------------------------------------------------ */
/*  Level-15 per-mission scratch state (all int except the float         */
/*  DevMusicTimer countdown).                                            */
/*  game_Level15_DevMusicMode_653BA0 is an int tri-state: 0 = the          */
/*  nearest surviving devastator is far, 1 = it is within 30.0 (whichever  */
/*  of the three it is, chosen by the 120/121/122 cascade -- not always    */
/*  Dev_South), 2 = all three are destroyed. Defined in                    */
/*  game_level15_globals.c.                                               */
/* ------------------------------------------------------------------ */
extern int   game_Level15_State0_653B94;      /* 0x653B94 -- Tick: cnt10+11+12 < 20 && cnt2==3 one-shot latch */
extern int   game_Level15_State1_653B98;      /* 0x653B98 -- Tick: one-shot latch closing the dialogue block, set by EITHER the loss counter passing its threshold OR cnt2>=3 with cnt10+11+12 == 20 */
extern float game_Level15_DevMusicTimer_653B9C; /* 0x653B9C -- UpdateDevastatorMusic: proximity crossfade countdown (seconds) */
extern int   game_Level15_DevMusicMode_653BA0;  /* 0x653BA0 -- UpdateDevastatorMusic: proximity music mode (0/1/2) */
extern int   game_Level15_State4_653BA4;      /* 0x653BA4 -- Tick: Dev_South<=15.0 R2 one-shot latch */

#ifdef __cplusplus
}
#endif
