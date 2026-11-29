#pragma once

/**
 * @file game_level13_internal.h
 * @brief Cross-lib forward declarations + Level-13-local data consumed by
 *        game_level13.c / game_level13_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-13-local declarations only.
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
/*  Level-13 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCue(Delayed)_* take a plain `int    */
/*  cueId` (the enum itself has not been ported wholesale), so these are */
/*  declared as plain enum constants local to this TU.                   */
/* ------------------------------------------------------------------ */
enum game_level13_speech_cue {
    CUE_THAT_SHOULD_DO_IT_THE_SHIELD_245           = 245,
    CUE_OKAY_THAT_S_ONE_YOU_KNOW_WHAT_TO_369       = 369,
    CUE_LET_S_ALL_RENDEZVOUS_BACK_AT_THE_370       = 370,
    CUE_SIR_WE_VE_FOUND_SOME_SEEKER_754            = 754,
};

/* ------------------------------------------------------------------ */
/*  Cutscene camera name literal. Already owned by camera.lib           */
/*  (camera_pending_externs.c); extern only, not redefined here.        */
/* ------------------------------------------------------------------ */
extern char CAMERA_01_60972C[];                    /* owned by camera.lib */

/* ------------------------------------------------------------------ */
/*  L3DP music-range name literal. Genuinely missing everywhere;        */
/*  defined in game_level13_globals.c.                                   */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_LEVELSETTINGS_609738[];

/* ------------------------------------------------------------------ */
/*  Level-13 per-mission scratch state, defined in                      */
/*  game_level13_globals.c.                                              */
/* ------------------------------------------------------------------ */
extern int game_Level13_CapacitorCutsceneLatch_653B54;

#ifdef __cplusplus
}
#endif
