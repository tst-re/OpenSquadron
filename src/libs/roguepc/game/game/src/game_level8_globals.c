/**
 * @file game_level8_globals.c
 * @brief Globals and string constants of the Level 8 (Rescue on Kessel)
 *        mission script (game_level8.c).
 *
 * Original source: the Level8 object file of the game module (its source file name is not known).
 */

#include "internal/game_level8_internal.h"

/* ------------------------------------------------------------------ */
/*  Box / camera / music box name literals (contents checked against   */
/*  the EXE bytes; the music box name is "MUSICRNG_LevelSettings").    */
/* ------------------------------------------------------------------ */
char MUSICRNG_LEVELSETTINGS_6094B0[]       = "MUSICRNG_LevelSettings";
char TRAIN_1_ENGINE_6094C8[]               = "train_1_engine";
char IMP_TRANS2_6094D8[]                   = "imp_trans2";
char CAMERA1_6094E4[]                      = "camera1";
char TRAIN_1_ENGINE_6094EC[]               = "train_1_engine";
char TRAIN_1_ENGINE_6094FC[]               = "train_1_engine";
char TRAIN_1_ENGINE_60950C[]               = "train_1_engine";
char TRAIN_4_CARGO_60951C[]                = "train_4_cargo";
char MUSICRNG_LEVELSETTINGS_60952C[]       = "MUSICRNG_LevelSettings";
char MUSICRNG_LEVELSETTINGS_609544[]       = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Level-8 script state, cleared by game_Level8_Initialize_4E1D90      */
/*  (music state also by Restart / ResetTrainMusicState); see           */
/*  game_level8_internal.h for each field.                              */
/* ------------------------------------------------------------------ */
int   game_Level8_ConvoyNearLatch_653AD0 = 0;
int   game_Level8_TrainNearLatch_653AD4 = 0;
int   game_Level8_TrainMusicArmed_653AD8 = 0;
float game_Level8_TrainMusicTimer_653ADC = 0.0f;
int   game_Level8_FailLatch_653AE0 = 0;
int   game_Level8_TrainMusicState_653AE4 = 0;
int   game_Level8_CompleteLatch_653AE8 = 0;
