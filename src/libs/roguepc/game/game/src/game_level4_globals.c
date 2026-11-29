/**
 * @file game_level4_globals.c
 * @brief Globals and string constants of the Level 4 (Gerrard V) mission
 *        script (game_level4.c).
 *
 * Original source: the Level4 object file of the game module (its source file name is not known).
 */

#include "internal/game_level4_internal.h"

/* ------------------------------------------------------------------ */
/*  Box / camera name literals (contents checked against the EXE bytes). */
/* ------------------------------------------------------------------ */
char CUT_CAMERA_609378[]           = "Cut_Camera";
char Y_WING_INTERCITY_609384[]     = "y_wing_intercity";
char Y_WING_UNO_609398[]           = "Y_Wing_uno";
char Y_WING_INTERCITY_6093A4[]     = "y_wing_intercity";
char Y_WING_DOS_6093B8[]           = "Y_Wing_dos";
char Y_WING_INTERCITY_6093C4[]     = "y_wing_intercity";
char Y_WING_TRES_6093D8[]          = "Y_Wing_tres";
char CUT_TIE_INT1_6093E4[]         = "cut_tie_int1";
char CUT_TIE_INT2_6093F4[]         = "cut_tie_int2";
char Y_WING_UNO_609404[]           = "Y_Wing_uno";
char Y_WING_DOS_609410[]           = "Y_Wing_dos";
char Y_WING_TRES_60941C[]          = "Y_Wing_tres";

/* ------------------------------------------------------------------ */
/*  Level-4 script state 0x653A94..0x653AB0, cleared by                 */
/*  game_Level4_Initialize_4E0B10; see game_level4_internal.h.          */
/* ------------------------------------------------------------------ */
int game_Level4_ClearCueLatch_653A94 = 0;
int game_Level4_Phase1Armed_653A98 = 0;
int game_Level4_TresHitLatch_653A9C = 0;
int game_Level4_Squadron128CueLatch_653AA0 = 0;
int game_Level4_Phase2Armed_653AA4 = 0;
int game_Level4_YachtsClear_653AA8 = 0;
int game_Level4_FailLatch_653AAC = 0;
int game_Level4_DosHitLatch_653AB0 = 0;
