/**
 * @file game_level7_globals.c
 * @brief Globals and string constants of the Level 7 (Kile II) mission
 *        script (game_level7.c).
 *
 * CAMERA_SHUTTLE_01_609478 is owned by camera.lib and only declared
 * extern in game_level7_internal.h. The camera name literals below were
 * checked against the EXE bytes.
 *
 * Original source: the Level7 object file of the game module (its source file name is not known).
 */

#include "internal/game_level7_internal.h"

char CAM_2_609460[]         = "cam_2";
char CAM_1_609468[]         = "cam_1";
char CAM_1C_609470[]        = "cam_1c";
char WEDGE_CAM_1_60948C[]   = "Wedge_Cam_1";
char WEDGE_CAM_1_609498[]   = "Wedge_Cam_1";
char WEDGE_CAM_1_6094A4[]   = "Wedge_Cam_1";

/* ------------------------------------------------------------------ */
/*  Level-7 one-shot cutscene latches, cleared by                       */
/*  game_Level7_Initialize_4E17D0 and set by game_Level7_Tick_4E1858:   */
/*  ShuttleCut (Camera_Shuttle_01), Cam1cCut (cam_1c), WedgeCut          */
/*  (Wedge_Cam_1), Cam1Cut (cam_1), Cam2Cut (cam_2).                     */
/* ------------------------------------------------------------------ */
int game_Level7_ShuttleCutLatch_653ABC = 0;
int game_Level7_Cam1cCutLatch_653AC0 = 0;
int game_Level7_WedgeCutLatch_653AC4 = 0;
int game_Level7_Cam1CutLatch_653AC8 = 0;
int game_Level7_Cam2CutLatch_653ACC = 0;
