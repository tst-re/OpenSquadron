#pragma once

/**
 * @file game_level5_internal.h
 * @brief Cross-lib forward declarations + Level-5-local state consumed by
 *        game_level5.c / game_level5_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-5-local declarations only.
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
/*  Speech-cue identifiers used by the Level-5 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level5_speech_cue {
    CUE_WE_CAN_T_GET_PAST_THE_BASE_SHIELD_13       = 0xD,
    CUE_THE_BASE_SHIELD_IS_DOWN_WE_RE_14           = 0xE,
    CUE_DID_SKYWALKER_MAKE_THAT_SHOT_15            = 0xF,
    CUE_ROGUE_SQUADRON_WE_NEED_AIR_COVER_17        = 0x11,
    CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11        = 0xB,
    CUE_GOOD_SHOOTING_175                          = 0xAF,
    CUE_THERE_S_THE_SHIELD_GENERATOR_NOT_219       = 0xDB,
    CUE_SKM21I17_220                               = 0xDC,
    CUE_THEY_RE_GONE_221                           = 0xDD,
    CUE_PRIVATE_CHANNEL_GO_AHEAD_324               = 0x144,
    CUE_NOT_NOW_WEDGE_325                          = 0x145,
    CUE_I_LL_HANDLE_IT_WEDGE_326                   = 0x146,
    CUE_327                                        = 0x147,
    CUE_LU21I16_328                                = 0x148,
    CUE_OKAY_ROGUES_WE_RE_NOT_DONE_HERE_329        = 0x149,
    CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331       = 0x14B,
    CUE_THIS_ISN_T_GONNA_WORK_349                  = 0x15D,
    CUE_I_FOUND_SOME_ADVANCED_SHIELD_355           = 0x163,
    CUE_PRIVATE_CHANNEL_SIR_569                    = 0x239,
    CUE_LUKE_HOW_DO_WE_KNOW_KASAN_ISN_T_570        = 0x23A,
    CUE_THE_ANGLE_S_IMPOSSIBLE_571                 = 0x23B,
    CUE_HEY_I_THOUGHT_I_WAS_THE_BEST_574           = 0x23E,
    CUE_MAKE_SURE_TO_DESTROY_ALL_IMPERIAL_675      = 0x2A3,
    CUE_STAY_LOW_TO_AVOID_THAT_MISSILE_676         = 0x2A4,
};

/* ------------------------------------------------------------------ */
/*  Camera / music box name literals, defined in game_level5_globals.c. */
/* ------------------------------------------------------------------ */
extern char CAMERA1_609428[];
extern char MUSICRNG_LEVELDEFAULTS_609430[];

/* ------------------------------------------------------------------ */
/*  Level-5 one-shot result latches, defined in game_level5_globals.c. */
/* ------------------------------------------------------------------ */
extern int game_Level5_CompleteLatch_653AB4; /* 0x653AB4 -- Tick: counter 4 >= 9 -> mission complete, once */
extern int game_Level5_FailLatch_653AB8;     /* 0x653AB8 -- Tick: counter 2 >= 4 -> mission failed, once */

#ifdef __cplusplus
}
#endif
