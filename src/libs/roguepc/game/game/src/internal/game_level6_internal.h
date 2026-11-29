#pragma once

/**
 * @file game_level6_internal.h
 * @brief Cross-lib forward declarations + Level-6-local data consumed by
 *        game_level6.c / game_level6_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-6-local declarations only.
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
/*  Speech-cue identifiers used by the Level-6 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level6_speech_cue {
    CUE_REMEMBER_TAKE_OUT_THOSE_SCANNERS_99        = 0x63,
    CUE_GOOD_JOB_ROGUES_THEY_RE_BLIND_NOW_100      = 0x64,
    CUE_THE_BASE_IS_ALERTED_YOUR_SECURITY_101      = 0x65,
    CUE_FORM_UP_257                                = 0x101,
    CUE_WE_RE_GETTING_A_LITTLE_CLOSE_TO_336        = 0x150,
    CUE_SIR_WE_VE_FOUND_SOME_ADVANCED_662          = 0x296,
};

/* ------------------------------------------------------------------ */
/*  Music box name literal, defined in game_level6_globals.c.          */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_LEVELSETTINGS_609448[];

#ifdef __cplusplus
}
#endif
