/**
 * @file game_level2_globals.c
 * @brief Globals and string constants of the Level 2 (Nonnah) mission
 *        script (game_level2.c).
 *
 * The six cutscene camera names (CAMERA_01_609274 .. CAMERA_06_6092C8)
 * are owned by camera.lib and only declared extern in
 * game_level2_internal.h.
 *
 * Original source: the Level2 object file of the game module (its source file name is not known).
 */

#include "internal/game_level2_internal.h"

/* ------------------------------------------------------------------ */
/*  Music box name literal (0x609298, 23 bytes up to the next item).    */
/* ------------------------------------------------------------------ */
char MUSICRNG_LEVELSETTINGS_609298[] = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Game-system flag index list for mission_SetGameSystemFlagList_40B2D5 */
/*  (bytes 6E 6F 70 00 = {110, 111, 112, 0}): game_Level2_EnterLevelMusic */
/*  clears flags 110, 111 and 112 with it. The name comes from the ASCII  */
/*  reading of the bytes ("nop") and is kept as given.                    */
/* ------------------------------------------------------------------ */
unsigned char NOP_609270[4] = { 0x6E, 0x6F, 0x70, 0x00 };

/* ------------------------------------------------------------------ */
/*  Level-2 search-location latches (one-shot found-ship cutscene per   */
/*  location), cleared by Initialize, set by game_Level2_Tick_4DF899.   */
/* ------------------------------------------------------------------ */
int game_Level2_SearchLocFoundA_653A80 = 0;
int game_Level2_SearchLocFoundB_653A84 = 0;
int game_Level2_SearchLocFoundC_653A88 = 0;
