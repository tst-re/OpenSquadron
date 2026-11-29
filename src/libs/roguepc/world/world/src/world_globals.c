/**
 * @file world_globals.c
 * @brief Definitions of every @c world_* global owned by world.lib, plus the
 *        file-local scratch globals and the assertion / log message string
 *        constants from world.c / world_pc.c / world_water.c.
 *
 * Initialised values are the EXE .data contents; every global past the
 * .data raw-data end starts at zero.
 *
 * Original source file: world.c (D:\Scoundrel\Code\RoguePC\src\world\world.c).
 */

#include "internal/world_internal.h"

/* ================================================================== */
/*  .data / .rdata initialised globals                                */
/* ================================================================== */

/** Original: world_LevelMaxTiles_5EDF68 (per-level visible-tile budget, indexed by level id). */
uint16_t world_LevelMaxTiles_5EDF68[20] =
{
    650u, 600u, 600u, 600u, 600u, 600u, 560u, 700u, 500u, 500u,
    600u, 550u, 540u, 575u, 600u, 600u, 600u, 600u, 600u, 400u
};

/** Original: world_LODDistances_6026F8 (default squared LOD thresholds, tile units). */
app_lod_distances world_LODDistances_6026F8 = { 256.0f, 49.0f, 30.25f, 16.0f, 6.25f, 0.0f };

/** Original: world_ActiveLODScalar_602710 (view pyramid size). */
float world_ActiveLODScalar_602710 = 14.5f;

/** Original: world_FrustumCornerDist_602714 (pyramid corner distance, tile units). */
float world_FrustumCornerDist_602714 = 16.0f;

/* ================================================================== */
/*  Zero-initialised globals                                          */
/* ================================================================== */

/*
 * Every global below lies at or past the end of the .data section's raw
 * data (0x645C00), so the loader zero-fills it: all start at zero.
 */
struct world_tile_sort_node *world_VisTileNodeGrid_64C738[4096];
int world_VisTileOriginX_650738 = 0;
int world_VisTileOriginZ_65073C = 0;
uint16_t world_MaxTiles_650740 = 0;
float world_LODDist0_650744 = 0.0f;
float world_LODDist1_650748 = 0.0f;
float world_LODHighHeight_65074C = 0.0f;
int16_t world_ScanlineFirstCol_650750[80];
float world_LODLowHeight_6507F0 = 0.0f;
float world_LODVisThreshold_6507F4 = 0.0f;
int16_t world_ScanlineLastCol_6507F8[80];
/* View pyramid in tile units: [0] = camera, [1..4] = far corners. */
math_vec3 world_FrustumCornersTile_650898[5];
int world_VisTileSpanX_6508D4 = 0;
int world_VisTileSpanZ_6508D8 = 0;
app_lod_distances *world_ActiveLODDistances_6508DC = NULL;
int8_t world_VisTileHeightMax_6508E0[4096];
int8_t world_VisTileHeightMin_6518E0[4096];
float world_LODCullDistanceSq_6528E4 = 0.0f;

/**
 * Original: world_CraftSlots_704D40 -- per-player craft slot array (one
 * player, 0x2A0 bytes each). The single definition in the application;
 * camera, craft, controller, gameLoop, radar, score and the flyable-craft
 * libs read and write it through their own layout declarations.
 */
struct world_PerCraftSlot world_CraftSlots_704D40[1];

/** Original: render_StateFlags_704FE8 (render pass state flag bits). */
uint32_t render_StateFlags_704FE8 = 0;

int world_WaterLevelThreshold_703DC0 = 0;
float world_FogRange_703DC4 = 0.0f;
float world_WaterToleranceHeight_703DC8 = 0.0f;
uint16_t world_CurrentMapNode_703DCC = 0;
uint16_t world_MapNodeTail_703DCE = 0;

/** Original: world_LightList_703DE0 (4 light-list nodes). */
struct hal_light_node world_LightList_703DE0[4];

struct world_HMapBufferHeader *world_HMapBuffer_703F40 = NULL;
float world_FogStartFraction_703F44 = 0.0f;
char world_LevelPathPrefix_703F60[40];
struct hal_color_rgba world_ClearColor_703F88 = { 0 };
struct map_node *world_MapNode_703F8C = NULL;
struct world_tile_sort_node *world_SortedPool_703F90 = NULL;
/*
 * SINGLE storage for 0x703FA0..0x703FF7. The 88-byte descriptor is one
 * object: world_HMapVScale_703FB0 ... world_LightColorPtrs_703FE8 are macro
 * aliases onto its fields (world/world.h), not separate globals.
 */
struct world_hmap world_hmap_703FA0 = { 0 };
struct world_RGBColor world_TintColor_704000 = { 0 };

/* tileLight dynamic-colour buffer state (0x704028 / 0x704030), shared with
 * tileLight_ShadeTile_4D3205. */
int tileLight_DColBufFree_704028 = 0;
uint8_t *tileLight_DColBufCurrent_704030 = NULL;

uint16_t world_NodeId_704260 = 0;

/* ================================================================== */
/*  Assertion / log message string constants (world.c rdata)          */
/* ================================================================== */

char WV_NEQ_NULL_602744[]              = "wv != NULL";
char WORLD_PC_C_602718[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char XA_EQ_XB_60277C[]                 = "xa == xb";
char WORLD_PC_C_602750[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char CODES_NEQ_NULL_6027B4[]           = "codes != NULL";
char WORLD_C_602788[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char SORTED_POOL_NEQ_NULL_6027FC[]     = "sorted_pool != NULL";
char WORLD_C_6027D0[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char WORLD_MAP_NEQ_NULL_602850[]       = "world_map != NULL";
char WORLD_PC_C_602824[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char WORLD_HMAP_OMAP_NEQ_NULL_602890[] = "world_hmap.omap != NULL";
char WORLD_PC_C_602864[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char WORLD_HMAP_TCACHE_NEQ_NULL_6028DC[] = "world_hmap.tcache != NULL";
char WORLD_PC_C_6028B0[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char MAP_NODES_POOL_NEQ_NULL_60292C[]  = "map_nodes_pool != NULL";
char WORLD_PC_C_602900[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c";
char MAT_IDS_NUM_NEQ_0XFFFF_602980[]   = "mat_ids[num]!=0xFFFF";
char WORLD_PC_C_602950[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_pc.c";
char MAT_IDS_NEQ_NULL_6029C8[]         = "mat_ids != NULL";
char WORLD_PC_C_602998[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_pc.c";
char BUFFER_NEQ_NULL_602A08[]          = "buffer!=NULL";
char WORLD_PC_C_6029D8[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_pc.c";
