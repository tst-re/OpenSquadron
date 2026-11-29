#pragma once

/**
 * @file game_level16_internal.h
 * @brief Cross-lib forward declarations + Level-16-local data consumed by
 *        game_level16.c / game_level16_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-16-local declarations only.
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
/*  Level-16 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCue(Delayed)_* take a plain `int    */
/*  cueId` (the enum itself has not been ported wholesale), so these are */
/*  declared as plain enum constants local to this TU.                   */
/* ------------------------------------------------------------------ */
enum game_level16_speech_cue {
    CUE_I_I_LL_TAKE_THE_LEFT_BRANCH_IF_57          = 57,
    CUE_WHOA_YOU_LOST_COMMANDER_YOU_MUST_58        = 58,
    CUE_LU21I16_328                                = 328,
    CUE_THAT_S_ENOUGH_DACK_323                     = 323,
    CUE_THIS_IS_IT_BEGGAR_S_CANYON_IT_S_382        = 382,
    CUE_BIGGS_AND_I_USED_TO_SHOOT_THROUGH_383      = 383,
    CUE_I_GUESS_YOU_RE_ON_THE_RIGHT_384            = 384,
    CUE_I_FEEL_GUILTY_BEATING_YOU_GUYS_I_385       = 385,
    CUE_AH_WEDGE_STILL_SO_MUCH_TO_LEARN_386        = 386,
    CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496           = 496,
    CUE_RACE_YOU_BACK_595                          = 595,
    CUE_YOU_GOT_IT_594                             = 594,
    CUE_WELL_I_M_AN_OLD_BANTHA_SO_I_D_618          = 618,
    CUE_SOMEONE_S_CHEATING_OUT_THERE_WE_619        = 619,
};

/* ------------------------------------------------------------------ */
/*  Cutscene camera name literals. Already owned by camera.lib          */
/*  (camera_pending_externs.c); extern only, not redefined here.        */
/* ------------------------------------------------------------------ */
extern char CAMERA_WIN_609844[];                   /* owned by camera.lib */
extern char CAMERA_WIN_609850[];                   /* owned by camera.lib */
extern char CAMERA_WIN_60985C[];                   /* owned by camera.lib */
extern char CAMERA_LOSE_609868[];                  /* owned by camera.lib */
extern char CAMERA_LOSE_609874[];                  /* owned by camera.lib */
extern char CAMERA_LOSE_609880[];                  /* owned by camera.lib */
extern char CAMERA_LOSE_60988C[];                  /* owned by camera.lib */
extern char CAMERA_LOSE_609898[];                  /* owned by camera.lib */

/* ------------------------------------------------------------------ */
/*  L3DP music-range name literal. Genuinely missing everywhere;        */
/*  defined in game_level16_globals.c.                                   */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_LEVELSETTINGS_6098A4[];

/* ------------------------------------------------------------------ */
/*  Level-16 per-mission scratch state, defined in                      */
/*  game_level16_globals.c.                                              */
/* ------------------------------------------------------------------ */
extern int game_Level16_State0_653BA8;
extern int game_Level16_State1_653BAC;
extern int game_Level16_State2_653BB0;
extern int game_Level16_State3_653BB4;
extern int game_Level16_State4_653BB8;
extern int game_Level16_State5_653BBC;
extern int game_Level16_OutOfBoundsLatch_653BC0;
extern int game_Level16_State7_653BC4;

#ifdef __cplusplus
}
#endif
