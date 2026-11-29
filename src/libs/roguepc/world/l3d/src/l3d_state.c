/**
 * @file l3d_state.c
 * @brief l3d.lib owned globals + assertion/log string constants.
 *
 * l3d.lib is the single definer of the l3d_* globals; sibling libs that
 * previously stub-defined them now declare them @c extern and resolve
 * against these definitions at final link.
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include "internal/l3d_internal.h"

/* ================================================================== */
/*  Owned globals                                                     */
/* ================================================================== */

void                 *l3d_NonGridObjects_64C72C;
int                   l3d_NonGridObjectCount_64C730;
struct l3d_LevelData *l3d_LevelData_704040;
float                 l3d_GridOriginX_704044;
float                 l3d_GridOriginZ_704048;
float                 l3d_GridMaxX_70404C;
float                 l3d_GridMaxZ_704050;
int                   l3d_GridWidth_704054;
int                   l3d_GridHeight_704058;
uint16_t             *l3d_GridCellHeads_70405C;
struct math_vec3      l3d_AltCameraPos_704060;
uint8_t               l3d_PrecacheModeFlag_7041E0;
uint8_t               l3d_CutsceneExtrpFlag_704200;
uint32_t              l3d_VisibilityFlags_704D24;

/* ================================================================== */
/*  Assertion / log message string constants (l3d.c rdata)            */
/* ================================================================== */

char L3D_C_602130[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\l3d.c";
char L3D_MAP_NEQ_NULL_60215C[]             = "l3d.map != NULL";
char L3D_C_60216C[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\l3d.c";
char PANIC__RUNNING_OUT_OF_MAP_NODES_602108[] = "PANIC: running out of map nodes";
char NONGRIDOBJECTS_NEQ_NULL_602198[]      = "NonGridObjects != NULL";
char B_TSP_HI_6021C4[]                     = "b_tsp_hi";

/* Default-model key strings. */
char I_GTU_HI_5EEA34[]     = "i_gtu_hi";
char MEGATURRET_5EEA1C[]   = "megaturret";
char B_LRSP_5EE9F8[]       = "b_lrsp";
char REB_TRANSPORT_5EEA00[]= "reb_transport";
char R_COMBAT_5EEA10[]     = "r_combat";
char R_TUR_HI_5EEA28[]     = "r_tur_hi";
char B_TTU_HI_5EE9EC[]     = "b_ttu_hi";
