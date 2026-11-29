#pragma once

/**
 * @file game_level0_internal.h
 * @brief Cross-lib forward declarations + Level-0-local data consumed by
 *        game_level0.c / game_level0_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-0-local declarations only.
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
/*  Speech-cue identifiers used by the Level-0 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level0_speech_cue {
    CUE_R2_03_622                                  = 622,
    CUE_LU21I16_328                                = 328,
    CUE_R2_05_624                                  = 624,
    CUE_LUKE_I_THINK_WE_VE_GOT_A_PROBLEM_548       = 548,
    CUE_LUKE_WE_VE_GOT_TO_STAY_HERE_AND_549        = 549,
    CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496           = 496,
    CUE_MOS_EISLEY_IS_UNDER_ATTACK_WE_552          = 552,
    CUE_WE_VE_FAILED_THE_HOMESTEADS_HAVE_553       = 553,
    CUE_WE_VE_FAILED_THE_SPACEPORT_HAS_554         = 554,
};

/* ------------------------------------------------------------------ */
/*  Cutscene camera name literal owned by camera.lib                  */
/*  (camera_pending_externs.c); extern only.                           */
/* ------------------------------------------------------------------ */
extern char CAMERA_POSITION_01_609244[];           /* owned by camera.lib */

/* ------------------------------------------------------------------ */
/*  ROGUE_10 box name literal (three copies, one per use in the Tick), */
/*  defined in game_level0_globals.c.                                  */
/* ------------------------------------------------------------------ */
extern char ROGUE_10_609220[];
extern char ROGUE_10_60922C[];
extern char ROGUE_10_609238[];

/* ------------------------------------------------------------------ */
/*  Level-0 per-mission scratch state, defined in                       */
/*  game_level0_globals.c.                                               */
/* ------------------------------------------------------------------ */
extern int game_Level0_IntroStep0Done_653A58;
extern int game_Level0_IntroStep1Done_653A5C;
extern int game_Level0_IntroStep2Done_653A60;
extern int game_Level0_StayHereCueDone_653A64;
extern int game_Level0_WhatAreYouDoingCueDone_653A68;
extern int game_Level0_UnderAttackStarted_653A6C;
extern int game_Level0_DialogueWait_653A70;

#ifdef __cplusplus
}
#endif
