#pragma once

/**
 * @file game_level4_internal.h
 * @brief Cross-lib forward declarations + Level-4-local state consumed by
 *        game_level4.c / game_level4_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-4-local declarations only.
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
/*  Speech-cue identifiers used by the Level-4 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level4_speech_cue {
    CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7             = 0x7,
    CUE_ONE_DOWN_LET_S_KEEP_UP_THE_GOOD_10         = 0xA,
    CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11        = 0xB,
    CUE_ROGUE_LEADER_WE_DON_T_WANT_TO_12           = 0xC,
    CUE_NICE_SHOT_39                               = 0x27,
    CUE_GOOD_WORK_40                                = 0x28,
    CUE_THEY_RE_THE_BEST_OF_THE_BEST_48            = 0x30,
    CUE_IT_S_THE_128TH_WATCH_OUT_FOR_49            = 0x31,
    CUE_GOOD_JOB_YOU_CAPTURED_SOME_50              = 0x32,
    CUE_WE_CAN_T_STOP_THE_IMPERIALS_51             = 0x33,
    CUE_GOLD_SQUADRON_S_BEEN_DESTROYED_I_52        = 0x34,
    CUE_ACCELERATE_TO_ATTACK_SPEED_254             = 0xFE,
    CUE_CUT_THE_CHATTER_WEDGE_HOLD_EM_OFF_322      = 0x142,
    CUE_THAT_S_ENOUGH_DACK_323                     = 0x143,
    CUE_LUKE_THIS_IS_WEDGE_I_M_ON_THE_568          = 0x238,
    CUE_WE_VE_GOT_TO_DESTROY_THOSE_673             = 0x2A1,
    CUE_REMEMBER_LET_THE_Y_WINGS_TAKE_674          = 0x2A2,
};

/* ------------------------------------------------------------------ */
/*  Box / camera name literals, defined in game_level4_globals.c.      */
/* ------------------------------------------------------------------ */
extern char CUT_CAMERA_609378[];
extern char Y_WING_INTERCITY_609384[];
extern char Y_WING_UNO_609398[];
extern char Y_WING_INTERCITY_6093A4[];
extern char Y_WING_DOS_6093B8[];
extern char Y_WING_INTERCITY_6093C4[];
extern char Y_WING_TRES_6093D8[];
extern char CUT_TIE_INT1_6093E4[];
extern char CUT_TIE_INT2_6093F4[];
extern char Y_WING_UNO_609404[];
extern char Y_WING_DOS_609410[];
extern char Y_WING_TRES_60941C[];

/* ------------------------------------------------------------------ */
/*  Level-4 script state 0x653A94..0x653AB0, defined in                 */
/*  game_level4_globals.c and cleared by game_Level4_Initialize_4E0B10. */
/* ------------------------------------------------------------------ */
extern int game_Level4_ClearCueLatch_653A94;       /* 0x653A94 -- Tick: counters 29, 30 >= 3 -> cue 7, once */
extern int game_Level4_Phase1Armed_653A98;         /* 0x653A98 -- set by ArmPhase1 (7 s timer), consumed by Tick phase 1 */
extern int game_Level4_TresHitLatch_653A9C;        /* 0x653A9C -- Tick: counter 31 == 5 -> DamageYWingTres timer, once */
extern int game_Level4_Squadron128CueLatch_653AA0; /* 0x653AA0 -- Tick: flags 12, 32 -> cues 49/323, once */
extern int game_Level4_Phase2Armed_653AA4;         /* 0x653AA4 -- set by ArmPhase2 (5 s timer), consumed by Tick phase 2 */
extern int game_Level4_YachtsClear_653AA8;         /* 0x653AA8 -- set by OnYachtsClear; Tick completion gate (counter 28 >= 1) */
extern int game_Level4_FailLatch_653AAC;           /* 0x653AAC -- Tick: flag 26 -> mission failed + cue 12, once */
extern int game_Level4_DosHitLatch_653AB0;         /* 0x653AB0 -- Tick: counter 31 == 3 -> DamageYWingDos timer, once */

#ifdef __cplusplus
}
#endif
