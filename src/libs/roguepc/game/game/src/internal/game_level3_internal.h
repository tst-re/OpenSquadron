#pragma once

/**
 * @file game_level3_internal.h
 * @brief Cross-lib forward declarations + Level-3-local state consumed by
 *        game_level3.c / game_level3_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-3-local declarations only.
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
/*  Cutscene camera name literals owned by camera.lib                  */
/*  (camera_pending_externs.c); extern only.                           */
/* ------------------------------------------------------------------ */
extern char CAMERA_GVT_BLDG_609304[];
extern char CAMERA_SOLO_NEW_609320[];
extern char CAMERA_HL_SHUTTLE_609330[];

/* ------------------------------------------------------------------ */
/*  Speech-cue identifiers used by the Level-3 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level3_speech_cue {
    CUE_RAOWR_1                                    = 0x1,
    CUE_ROMF_2                                      = 0x2,
    CUE_ROMF_3                                      = 0x3,
    CUE_CAN_YOU_HEAR_ME_ROGUE_SQUADRON_4            = 0x4,
    CUE_ROGUES_I_VE_GOT_TROUBLE_OVER_HERE_5         = 0x5,
    CUE_CM14I25_6                                   = 0x6,
    CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7              = 0x7,
    CUE_ROGUE_GROUP_THOSE_BOMBERS_ARE_91            = 0x5B,
    CUE_MORE_BOMBERS_HEADED_THIS_WAY_92             = 0x5C,
    CUE_ROGUE_SQUADRON_MISSION_IS_A_93              = 0x5D,
    CUE_WE_VE_JUST_LOST_CONTACT_WITH_THE_86         = 0x56,
    CUE_REPEAT_UNDER_ATTACK_GET_BACK_HERE_90        = 0x5A,
    CUE_YEE_HA_141                                  = 0x8D,
    CUE_HOW_YA_DOIN_KID_THOUGHT_I_MIGHT_142         = 0x8E,
    CUE_CHEWIE_SAYS_WE_SHOULD_START_143             = 0x8F,
    CUE_INCREASE_SPEED_FULL_THROTTLE_259            = 0x103,
    CUE_FORM_UP_257                                 = 0x101,
    CUE_I_COPY_282                                  = 0x11A,
    CUE_USE_YOUR_HARPOONS_AND_TOW_CABLES_294        = 0x126,
    CUE_GO_FOR_THE_LEGS_295                         = 0x127,
    CUE_THEY_RE_ATTACKING_THE_CITY_316              = 0x13C,
    CUE_HAN_CHEWIE_WHA_WHAT_ARE_YOU_DOING_317       = 0x13D,
    CUE_GENERAL_RIEEKAN_320                         = 0x140,
    CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331        = 0x14B,
    CUE_HOLD_ON_WEDGE_342                           = 0x156,
    CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_486        = 0x1E6,
    CUE_I_VE_GOT_A_PROBLEM_HERE_488                 = 0x1E8,
    CUE_RIGHT_WITH_YOU_BOSS_495                     = 0x1EF,
    CUE_THAT_S_THE_TECH_CENTER_CRIX_563             = 0x233,
    CUE_OUR_DEFECTOR_MUST_BE_HOTTER_THAN_564        = 0x234,
    CUE_YOU_HEARD_HIM_FULL_THROTTLE_BACK_565        = 0x235,
    CUE_AFFIRMATIVE_LUKE_I_VE_GOT_MY_566            = 0x236,
    CUE_THEY_DESTROYED_THE_BUILDING_567             = 0x237,
    CUE_IMPERIAL_PROBE_DROIDS_DEAD_AHEAD_629        = 0x275,
    CUE_COMMANDER_SKYWALKER_WE_ARE_670              = 0x29E,
    CUE_WE_VE_SPOTTED_AN_IMPERIAL_WALKER_671        = 0x29F,
    CUE_SIR_WE_VE_FOUND_SOME_ADVANCED_755           = 0x2F3,
    CUE_PICKING_UP_SOMETHING_STRANGE_ON_653         = 0x28D,
};

/* ------------------------------------------------------------------ */
/*  Box / camera name literals, defined in game_level3_globals.c.      */
/*  AMERA_CM_1_609314 holds "Camera_CM_1" (symbol name kept as given). */
/* ------------------------------------------------------------------ */
extern char HAN_SOLO_STATIONARY_6092D4[];
extern char RIEEKAN_SHUTTLE_STATIONARY_6092E8[];
extern char AMERA_CM_1_609314[];
extern char GVT_BLDG_MAIN_609344[];
extern char TECH_CENTER_MAIN_609354[];
extern char GVT_BLDG_MAIN_609368[];

/* ------------------------------------------------------------------ */
/*  Level-3 script state, defined in game_level3_globals.c.            */
/* ------------------------------------------------------------------ */
extern int game_Level3_FailLatch_653A8C;  /* 0x653A8C -- Tick: one-shot mission-failed latch (flags 4/18/21) */
extern int game_Level3_LossTotal_653A90;  /* 0x653A90 -- Finalize: counter 27 + counter 28 */

#ifdef __cplusplus
}
#endif
