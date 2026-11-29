/**
 * @file game_level3_globals.c
 * @brief Globals and string constants of the Level 3 (Corellia) mission
 *        script (game_level3.c).
 *
 * The camera names CAMERA_GVT_BLDG_609304, CAMERA_SOLO_NEW_609320 and
 * CAMERA_HL_SHUTTLE_609330 are owned by camera.lib and only declared
 * extern in game_level3_internal.h.
 *
 * Original source: the Level3 object file of the game module (its source file name is not known).
 */

#include "internal/game_level3_internal.h"

/* ------------------------------------------------------------------ */
/*  Box / camera name literals (contents checked against the EXE bytes). */
/*  AMERA_CM_1_609314 holds "Camera_CM_1"; the symbol name lacks the     */
/*  leading C and is kept as given (uppercase literal rule).             */
/* ------------------------------------------------------------------ */
char HAN_SOLO_STATIONARY_6092D4[]        = "Han_Solo_Stationary";
char RIEEKAN_SHUTTLE_STATIONARY_6092E8[] = "Rieekan_Shuttle_Stationary";
char AMERA_CM_1_609314[]                 = "Camera_CM_1";
char GVT_BLDG_MAIN_609344[]              = "GVT_BLDG_main";
char TECH_CENTER_MAIN_609354[]           = "Tech_Center_Main";
char GVT_BLDG_MAIN_609368[]              = "GVT_BLDG_main";

/* ------------------------------------------------------------------ */
/*  Level-3 script state. FailLatch: one-shot mission-failed latch      */
/*  shared by the three failure tests of game_Level3_Tick_4E046F.       */
/*  LossTotal: counter 27 + counter 28, stored by Finalize.             */
/* ------------------------------------------------------------------ */
int game_Level3_FailLatch_653A8C = 0;
int game_Level3_LossTotal_653A90 = 0;
