#pragma once

/**
 * @file game_level8_internal.h
 * @brief Cross-lib forward declarations + Level-8-local state consumed by
 *        game_level8.c / game_level8_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-8-local declarations only.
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
/*  Speech-cue identifiers used by the Level-8 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level8_speech_cue {
    CUE_263                                        = 0x107,
    CUE_WATCH_FOR_ENEMY_FIGHTERS_204               = 0xCC,
    CUE_THAT_S_NOT_THEM_FOLLOW_THE_226             = 0xE2,
    CUE_LUKE_WE_RE_NOT_GOING_TO_MAKE_IT_228        = 0xE4,
    CUE_ABORT_MISSION_253                          = 0xFD,
    CUE_WE_LL_TAKE_OUT_THE_CONVOY_344              = 0x158,
    CUE_THERE_IT_IS_ROGUE_GROUP_USE_YOUR_346       = 0x15A,
    CUE_WEDGE_351                                  = 0x15F,
    CUE_THANKS_ARTOO_THE_TRAIN_IS_SLOWING_348      = 0x15C,
    CUE_THAT_WAS_CLOSE_286                         = 0x11E,
    CUE_LUKE_I_JUST_DID_A_LONG_RANGE_SCAN_614      = 0x266,
    CUE_I_I_DON_T_UNDERSTAND_IT_I_M_NOT_613        = 0x265,
    CUE_BAD_NEWS_ROGUE_LEADER_IMPERIAL_615         = 0x267,
    CUE_R2_01_620                                  = 0x26C,
    CUE_ROGUE_SQUADRON_THIS_IS_GENERAL_631         = 0x277,
};

/* ------------------------------------------------------------------ */
/*  Box / camera / music box name literals, defined in                */
/*  game_level8_globals.c.                                             */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_LEVELSETTINGS_6094B0[];
extern char TRAIN_1_ENGINE_6094C8[];
extern char IMP_TRANS2_6094D8[];
extern char CAMERA1_6094E4[];
extern char TRAIN_1_ENGINE_6094EC[];
extern char TRAIN_1_ENGINE_6094FC[];
extern char TRAIN_1_ENGINE_60950C[];
extern char TRAIN_4_CARGO_60951C[];
extern char MUSICRNG_LEVELSETTINGS_60952C[];
extern char MUSICRNG_LEVELSETTINGS_609544[];

/* ------------------------------------------------------------------ */
/*  Level-8 script state, defined in game_level8_globals.c.            */
/*  game_Level8_TrainMusicTimer_653ADC is a float countdown (seconds). */
/* ------------------------------------------------------------------ */
extern int   game_Level8_ConvoyNearLatch_653AD0; /* 0x653AD0 -- Tick: imp_trans2 within 10 -> flag 6 + cues, once */
extern int   game_Level8_TrainNearLatch_653AD4;  /* 0x653AD4 -- Tick: train_1_engine within 15 -> flag 8 + cues, once */
extern int   game_Level8_TrainMusicArmed_653AD8; /* 0x653AD8 -- set with the train-near latch; enables UpdateTrainProximityMusic */
extern float game_Level8_TrainMusicTimer_653ADC; /* 0x653ADC -- UpdateTrainProximityMusic: far-from-cargo countdown, reset to 5.0 */
extern int   game_Level8_FailLatch_653AE0;       /* 0x653AE0 -- Tick: mission-failed latch shared by both fail paths (flag 5 == 1, counter 3 == 1) */
extern int   game_Level8_TrainMusicState_653AE4; /* 0x653AE4 -- UpdateTrainProximityMusic: 1 while the near-cargo music is entered */
extern int   game_Level8_CompleteLatch_653AE8;   /* 0x653AE8 -- Tick: counter 5 == 7 -> mission complete, once */

#ifdef __cplusplus
}
#endif
