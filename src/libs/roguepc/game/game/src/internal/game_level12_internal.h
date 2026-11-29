#pragma once

/**
 * @file game_level12_internal.h
 * @brief Cross-lib forward declarations + Level-12-local state consumed by
 *        game_level12.c / game_level12_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-12-local declarations only.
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
/*  Level-12 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCueDelayed_40BB5D takes a plain     */
/*  `int cueId` (the enum itself has not been ported wholesale), so      */
/*  these are declared as plain enum constants local to this TU.        */
/* ------------------------------------------------------------------ */
enum game_level12_speech_cue {
    CUE_COMMANDER_THE_TRAIN_IS_UNDER_55            = 0x37,
    CUE_THE_HOVERTRAIN_LOOKS_REAL_BAD_56           = 0x38,
    CUE_ROGUE_SQUADRON_MISSION_IS_A_93             = 0x5D,
    CUE_ENEMY_FIGHTERS_AT_MARK_TWO_171             = 0xAB,
    CUE_MORE_FIGHTERS_INBOUND_ON_ONE_191           = 0xBF,
    CUE_I_COPY_282                                 = 0x11A,
    CUE_I_M_ON_IT_283                              = 0x11B,
    CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331       = 0x14B,
    CUE_REBEL_SCUM_THIS_IS_MOFF_SEERDON_464        = 0x1D0,
    CUE_REBEL_SCUM_THIS_IS_MOFF_SEERDON_465        = 0x1D1,
    CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_486       = 0x1E6,
    CUE_I_COPY_598                                 = 0x256,
    CUE_SIR_WE_VE_FOUND_SOME_ADVANCED_662          = 0x296,
    CUE_COMMANDER_WE_HAVE_TIE_BOMBERS_AND_677      = 0x2A5,
    CUE_GP14O11_714                                = 0x2CA,
};

/* ------------------------------------------------------------------ */
/*  L3DP mission-box / cutscene-camera / music-range name literals.     */
/*  CAMERA_AT_ST_6096A0 is already owned by camera.lib (see              */
/*  camera_pending_externs.c / camera_internal.h) and is NOT redefined   */
/*  here -- extern-only. The rest are genuinely missing everywhere;      */
/*  defined in game_level12_globals.c.                                   */
/* ------------------------------------------------------------------ */
extern char CITY_CAM_01_60967C[];
extern char MUSICRNG_LEVELSETTINGS_609688[];
extern char CAMERA_AT_ST_6096A0[];             /* owned by camera.lib */
extern char CITY_CAM_02_6096B0[];
extern char TRAIN_ENGINE_6096BC[];
extern char TRAIN_CARGO_02_6096CC[];
extern char TRAIN_CARGO_01_6096DC[];
extern char TRAIN_ENGINE_6096EC[];
extern char MUSICRNG_LEVELSETTINGS_6096FC[];
extern char MUSICRNG_LEVELSETTINGS_609714[];

/* ------------------------------------------------------------------ */
/*  Level-12 per-mission scratch state (TrainMusicTimer is a float       */
/*  countdown, the other two are int). Defined in game_level12_globals.c.*/
/* ------------------------------------------------------------------ */
extern float game_Level12_TrainMusicTimer_653B48;   /* 0x653B48 -- train-proximity music crossfade countdown (seconds) */
extern int   game_Level12_CityTickEnabled_653B4C;   /* 0x653B4C -- Tick: gates the train-proximity music helper, cleared by OnCitySegment */
extern int   game_Level12_TrainMusicLatch_653B50;   /* 0x653B50 -- UpdateTrainProximityMusic: "close to train" one-shot latch */

#ifdef __cplusplus
}
#endif
