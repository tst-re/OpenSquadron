#pragma once

/**
 * @file game_level7_internal.h
 * @brief Cross-lib forward declarations + Level-7-local data consumed by
 *        game_level7.c / game_level7_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-7-local declarations only.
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
/*  Speech-cue identifiers used by the Level-7 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level7_speech_cue {
    CUE_WEDGE_MADE_IT_BUT_HE_S_GOING_TO_137        = 137,
    CUE_THERE_S_THAT_SENSOR_ARRAY_138              = 138,
    CUE_THERE_S_ONE_OF_THE_GARRISONS_139           = 139,
    CUE_GET_OUT_OF_THERE_WEDGE_HOBBIE_341          = 341,
    CUE_HOLD_ON_WEDGE_342                          = 342,
    CUE_INCREASE_SPEED_FULL_THROTTLE_259           = 259,
    CUE_OKAY_ROGUES_WE_RE_NOT_DONE_HERE_329        = 329,
    CUE_I_COPY_282                                 = 282,
    CUE_LUKE_IT_S_AN_AMBUSH_I_DON_T_KNOW_573       = 573,
    CUE_THERE_S_THE_KILE_II_SPACEPORT_678          = 678,
};

/* ------------------------------------------------------------------ */
/*  Cutscene camera name literal owned by camera.lib                  */
/*  (camera_pending_externs.c); extern only.                           */
/* ------------------------------------------------------------------ */
extern char CAMERA_SHUTTLE_01_609478[];            /* owned by camera.lib */

/* ------------------------------------------------------------------ */
/*  Cutscene camera name literals, defined in game_level7_globals.c.  */
/* ------------------------------------------------------------------ */
extern char CAM_2_609460[];
extern char CAM_1_609468[];
extern char CAM_1C_609470[];
extern char WEDGE_CAM_1_60948C[];
extern char WEDGE_CAM_1_609498[];
extern char WEDGE_CAM_1_6094A4[];

/* ------------------------------------------------------------------ */
/*  Level-7 one-shot cutscene latches, defined in                      */
/*  game_level7_globals.c.                                              */
/* ------------------------------------------------------------------ */
extern int game_Level7_ShuttleCutLatch_653ABC;
extern int game_Level7_Cam1cCutLatch_653AC0;
extern int game_Level7_WedgeCutLatch_653AC4;
extern int game_Level7_Cam1CutLatch_653AC8;
extern int game_Level7_Cam2CutLatch_653ACC;

#ifdef __cplusplus
}
#endif
