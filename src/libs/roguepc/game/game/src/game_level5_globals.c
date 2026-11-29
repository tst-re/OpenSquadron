/**
 * @file game_level5_globals.c
 * @brief Globals and string constants of the Level 5 (Jade Moon) mission
 *        script (game_level5.c).
 *
 * Original source: the Level5 object file of the game module (its source file name is not known).
 */

#include "internal/game_level5_internal.h"

/* ------------------------------------------------------------------ */
/*  Camera / music box name literals (contents checked against the EXE). */
/* ------------------------------------------------------------------ */
char CAMERA1_609428[]             = "Camera1";
char MUSICRNG_LEVELDEFAULTS_609430[] = "MUSICRNG_LevelDefaults";

/* ------------------------------------------------------------------ */
/*  Level-5 one-shot result latches, cleared by Initialize and set by   */
/*  game_Level5_Tick_4E125C.                                            */
/* ------------------------------------------------------------------ */
int game_Level5_CompleteLatch_653AB4 = 0;
int game_Level5_FailLatch_653AB8 = 0;
