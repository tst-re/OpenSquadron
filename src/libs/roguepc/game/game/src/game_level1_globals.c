/**
 * @file game_level1_globals.c
 * @brief Globals and string constants of the Level 1 (Barkhesh) mission
 *        script (game_level1.c).
 *
 * Original source: the Level1 object file of the game module (its source file name is not known).
 */

#include "internal/game_level1_internal.h"

/* ------------------------------------------------------------------ */
/*  Music box name literal (0x609258, 21 bytes up to the next item).    */
/* ------------------------------------------------------------------ */
char MUSICRNG_CONVOYSTART_609258[] = "MUSICRNG_ConvoyStart";

/* ------------------------------------------------------------------ */
/*  Level-1 script latches. ResultLatch: one-shot mission result in     */
/*  game_Level1_Tick_4DF5A8. State1: written (0) by Initialize only.    */
/*  IntroCuesPlayed: gates the intro cues 47/256 in Initialize.         */
/* ------------------------------------------------------------------ */
int game_Level1_ResultLatch_653A74 = 0;
int game_Level1_State1_653A78 = 0;
int game_Level1_IntroCuesPlayed_653A7C = 0;
