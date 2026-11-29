#pragma once

/**
 * @file game_level14_internal.h
 * @brief Cross-lib forward declarations + Level-14-local data consumed by
 *        game_level14.c / game_level14_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-14-local declarations only.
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
/*  Level-14 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCue(Delayed)_* take a plain `int    */
/*  cueId` (the enum itself has not been ported wholesale), so these are */
/*  declared as plain enum constants local to this TU.                   */
/* ------------------------------------------------------------------ */
enum game_level14_speech_cue {
    CUE_PICK_YOUR_TARGETS_AND_GO_256               = 256,
    CUE_WE_VE_LOST_TOO_MANY_INNOCENT_380           = 380,
    CUE_THE_BACTA_S_ALMOST_GONE_THERE_S_381        = 381,
    CUE_MOFF_SEERDON_378                           = 378,
    CUE_WE_VE_GOT_TO_PROTECT_THOSE_377             = 377,
    CUE_WE_RE_LOSING_A_LOT_OF_BACTA_680            = 680,
    CUE_WE_VE_LOST_A_BACTA_CONTAINER_WE_681        = 681,
    CUE_WATCH_OUT_FOR_THOSE_BACTA_682              = 682,
    CUE_SIR_WE_VE_FOUND_SOME_CLUSTER_667           = 667,
    CUE_GREETINGS_COMMANDER_SKYWALKER_SO_471       = 471,
    CUE_DO_YOU_WISH_TO_SURRENDER_NOW_OR_472        = 472,
    CUE_AH_YOU_RE_A_VERY_TALENTED_PILOT_473        = 473,
    CUE_TOO_BAD_YOU_DIDN_T_JOIN_THE_474            = 474,
    CUE_IMPOSSIBLE_476                             = 476,
    CUE_YOU_AND_ROGUE_SQUADRON_WILL_ALL_477        = 477,
    CUE_EVEN_IF_YOU_WIN_TODAY_THE_EMPIRE_478       = 478,
    CUE_AAAAHHH_481                                = 481,
};

/* ------------------------------------------------------------------ */
/*  L3DP cutscene-camera / music-range / target-box name literals.      */
/*  Genuinely missing everywhere; defined in game_level14_globals.c.     */
/* ------------------------------------------------------------------ */
extern char MOFF_SEERDON_CAMERA_609750[];
extern char MUSICRNG_LEVELSETTINGS_609764[];
extern char MOFF_SEERDON_60977C[];
extern char MOFF_SEERDON_60978C[];
extern char MOFF_SEERDON_60979C[];
extern char MOFF_SEERDON_6097AC[];
extern char MOFF_SEERDON_6097BC[];

/* ------------------------------------------------------------------ */
/*  Level-14 per-mission scratch state, defined in                      */
/*  game_level14_globals.c.                                              */
/* ------------------------------------------------------------------ */
extern int game_Level14_SeerdonLife201Latch_653B58;
extern int game_Level14_SeerdonLife401Latch_653B5C;
extern int game_Level14_SeerdonLife601Latch_653B60;
extern int game_Level14_SeerdonLife801Latch_653B64;
extern int game_Level14_SeerdonLife1001Latch_653B68;
extern int game_Level14_SpeechBusy_653B6C;
extern int game_Level14_ClusterUpgradeLatch_653B70;
extern int game_Level14_BactaLost2Latch_653B74;
extern int game_Level14_IntroLatch_653B78;
extern int game_Level14_SeerdonTauntLatch_653B7C;
extern int game_Level14_CivilianWarnLatch_653B80;
extern int game_Level14_SeerdonEntranceLatch_653B84;
extern int game_Level14_BactaLost7Latch_653B88;
extern int game_Level14_BactaLost10Latch_653B8C;
extern int game_Level14_Secondary3Latch_653B90;

#ifdef __cplusplus
}
#endif
