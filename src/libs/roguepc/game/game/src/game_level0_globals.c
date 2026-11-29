/**
 * @file game_level0_globals.c
 * @brief Globals and string constants of the Level 0 (Mos Eisley) mission
 *        script (game_level0.c).
 *
 * The cutscene camera name CAMERA_POSITION_01_609244 is owned by
 * camera.lib and only declared extern in game_level0_internal.h.
 *
 * Original source: the Level0 object file of the game module (its source file name is not known).
 */

#include "internal/game_level0_internal.h"

/* ------------------------------------------------------------------ */
/*  ROGUE_10 box name literal, three copies (one per use in the Tick;  */
/*  contents checked against the EXE bytes).                           */
/* ------------------------------------------------------------------ */
char ROGUE_10_609220[] = "ROGUE_10";
char ROGUE_10_60922C[] = "ROGUE_10";
char ROGUE_10_609238[] = "ROGUE_10";

/* ------------------------------------------------------------------ */
/*  Level-0 script latches -- cleared by game_Level0_Initialize_4DEC60, */
/*  read/written by game_Level0_Tick_4DED59. IntroStep0..2Done mark the */
/*  three timed intro stages; StayHereCueDone / WhatAreYouDoingCueDone   */
/*  latch cues 549 / 496; UnderAttackStarted latches the Mos Eisley      */
/*  under attack cutscene; DialogueWait blocks the dialogue sequence     */
/*  until float register 7 reaches 6.                                    */
/* ------------------------------------------------------------------ */
int game_Level0_IntroStep0Done_653A58 = 0;
int game_Level0_IntroStep1Done_653A5C = 0;
int game_Level0_IntroStep2Done_653A60 = 0;
int game_Level0_StayHereCueDone_653A64 = 0;
int game_Level0_WhatAreYouDoingCueDone_653A68 = 0;
int game_Level0_UnderAttackStarted_653A6C = 0;
int game_Level0_DialogueWait_653A70 = 0;
