#pragma once

/**
 * @file game_level9_internal.h
 * @brief Cross-lib forward declarations + Level-9-local state consumed by
 *        game_level9.c / game_level9_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-9-local declarations only.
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
extern char CAMERA_GEN_60958C[];

/* ------------------------------------------------------------------ */
/*  Speech-cue identifiers used by the Level-9 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level9_speech_cue {
    CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7          = 0x7,
    CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11     = 0xB,
    CUE_WE_ARE_RECEIVING_THE_DATA_FROM_18       = 0x12,
    CUE_ROGUE_GROUP_WE_HAVE_A_PROBLEM_19        = 0x13,
    CUE_THAT_GOT_IT_SHIELDS_DOWN_20             = 0x14,
    CUE_RESCUE_COMPLETE_22                      = 0x16,
    CUE_LAST_GROUP_SCANNED_HERE_WE_COME_23      = 0x17,
    CUE_THAT_S_IT_WE_ARE_ALL_DONE_HERE_24       = 0x18,
    CUE_WE_RE_TAKING_HEAVY_FIRE_26              = 0x1A,
    CUE_WE_CAN_T_SHAKE_THESE_TIES_27            = 0x1B,
    CUE_WEDGE_I_I_DON_T_THINK_I_CAN_ARGH_28     = 0x1C,
    CUE_SWITCHING_POWER_TO_FRONT_270            = 0x10E,
    CUE_WE_VE_LOST_THE_COMMANDOS_ABORT_356      = 0x164,
    CUE_YOU_GOT_IT_594                          = 0x252,
    CUE_R2_02_621                               = 0x26D,
    CUE_REBELS_LOCATED_WE_RE_ON_OUR_WAY_628     = 0x274,
    CUE_SIR_WE_VE_FOUND_SOME_SEEKER_665         = 0x299,
    CUE_ROGUE_SQUADRON_MADINE_AND_HIS_747       = 0x2EB,
};

/* ------------------------------------------------------------------ */
/*  Box name literals (EVAC_SHUTTLE_*, read by game_Level9_Tick_4E23D9  */
/*  via mission_GetBoxAiHealthPercent_40B8EE), defined in               */
/*  game_level9_globals.c.                                              */
/* ------------------------------------------------------------------ */
extern char EVAC_SHUTTLE_60955C[];
extern char EVAC_SHUTTLE_60956C[];
extern char EVAC_SHUTTLE_60957C[];

/* ------------------------------------------------------------------ */
/*  Level-9 script state, defined in game_level9_globals.c.            */
/* ------------------------------------------------------------------ */
extern int game_Level9_ShuttleHp2Latch_653AEC;  /* 0x653AEC -- Tick: Evac_Shuttle (0x60957C) health < 2 -> cue, once */
extern int game_Level9_ShuttleHp35Latch_653AF0; /* 0x653AF0 -- Tick: Evac_Shuttle (0x60955C) health < 35 -> cue, once */
extern int game_Level9_FailLatch_653AF4;        /* 0x653AF4 -- Tick: counter 5 >= 1 -> mission failed, once; also gates CueClear */
extern int game_Level9_ShuttleHp15Latch_653AF8; /* 0x653AF8 -- Tick: Evac_Shuttle (0x60956C) health < 15 -> cue, once */
extern int game_Level9_LostCount_653AFC;        /* 0x653AFC -- Finalize: counter 37 + counter 38 */

#ifdef __cplusplus
}
#endif
