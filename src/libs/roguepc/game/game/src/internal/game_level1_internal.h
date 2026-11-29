#pragma once

/**
 * @file game_level1_internal.h
 * @brief Cross-lib forward declarations + Level-1-local state consumed by
 *        game_level1.c / game_level1_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-1-local declarations only.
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
/*  Speech-cue identifiers used by the Level-1 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level1_speech_cue {
    CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11        = 0xB,
    CUE_LUKE_WE_VE_ALREADY_GOT_TROUBLE_47          = 0x2F,
    CUE_ALL_RIGHT_ROGUE_GROUP_THE_SUPPLY_76        = 0x4C,
    CUE_COMMANDER_THIS_IS_RIEEKAN_IT_S_77          = 0x4D,
    CUE_ROGUE_GROUP_THE_CONVOY_HAS_BEEN_80         = 0x50,
    CUE_PICK_YOUR_TARGETS_AND_GO_256               = 0x100,
    CUE_WATCH_FOR_ENEMY_FIGHTERS_504               = 0x1F8,
    CUE_GOOD_SHOOTING_540                          = 0x21C,
    CUE_THE_CONVOY_S_NOT_GONNA_LAST_MUCH_556       = 0x22C,
    CUE_THE_SMALLER_CRAFT_ARE_THE_COMBAT_668       = 0x29C,
};

/* ------------------------------------------------------------------ */
/*  Music box name literal, defined in game_level1_globals.c.          */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_CONVOYSTART_609258[];

/* ------------------------------------------------------------------ */
/*  Level-1 script latches, defined in game_level1_globals.c.          */
/* ------------------------------------------------------------------ */
extern int game_Level1_ResultLatch_653A74;     /* 0x653A74 -- Tick: one-shot mission result latch */
extern int game_Level1_State1_653A78;          /* 0x653A78 -- written (0) by Initialize only */
extern int game_Level1_IntroCuesPlayed_653A7C; /* 0x653A7C -- Initialize: gates the intro cues 47/256 */

#ifdef __cplusplus
}
#endif
