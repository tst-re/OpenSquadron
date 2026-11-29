/**
 * @file game_level9_globals.c
 * @brief Globals and string constants of the Level 9 (Prisons of Kessel)
 *        mission script (game_level9.c).
 *
 * The shield-generator cutscene camera name (CAMERA_GEN_60958C) is owned
 * by camera.lib and only declared extern in game_level9_internal.h.
 *
 * Original source: the Level9 object file of the game module (its source file name is not known).
 */

#include "internal/game_level9_internal.h"

/* ------------------------------------------------------------------ */
/*  Box name literal "Evac_Shuttle", one copy per health test in       */
/*  game_Level9_Tick_4E23D9 (0x60955C, 0x60956C, 0x60957C: 13 bytes    */
/*  each, 0x10 apart; contents checked against the EXE bytes).         */
/* ------------------------------------------------------------------ */
char EVAC_SHUTTLE_60955C[] = "Evac_Shuttle";
char EVAC_SHUTTLE_60956C[] = "Evac_Shuttle";
char EVAC_SHUTTLE_60957C[] = "Evac_Shuttle";

/* ------------------------------------------------------------------ */
/*  Level-9 script state, cleared by game_Level9_Initialize_4E21E0;    */
/*  see game_level9_internal.h for each field.                         */
/* ------------------------------------------------------------------ */
int game_Level9_ShuttleHp2Latch_653AEC = 0;
int game_Level9_ShuttleHp35Latch_653AF0 = 0;
int game_Level9_FailLatch_653AF4 = 0;
int game_Level9_ShuttleHp15Latch_653AF8 = 0;
int game_Level9_LostCount_653AFC = 0;
