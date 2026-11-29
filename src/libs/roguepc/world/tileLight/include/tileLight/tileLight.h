#pragma once

/**
 * @file tileLight.h
 * @brief Public API for tileLight.lib -- the three lighting LOD levels of
 *        heightmap vertex normals, static and dynamic per-vertex shading of
 *        terrain tiles, heightmap light coverage, dynamic-light grid binning
 *        and the dynamic-light message handler.
 *
 * tileLight is a LOW-layer module: it reads world.lib's heightmap state and
 * map-node pool (declared @c extern, resolved at final link) but carries no
 * outgoing ProjectReference toward world (world calls tileLight, not the
 * reverse). It owns the CNorm pool and the dynamic vertex-colour buffer
 * globals.
 *
 * Only forward declarations of the structs are exposed here: the layouts
 * live in the module-private header (and in the owning libraries), so that
 * this header never clashes with the canonical hal / math / world
 * definitions in an including translation unit.
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for the structs the API passes by pointer. */
struct math_vec3;
struct hal_color_rgba;
struct tileCache_Tile;
struct message_object;
struct world_hmap;
struct world_HMapLightEntry;
struct tileLight_LightVars;

/* ================================================================== */
/*  Owned globals (definitions in tileLight_globals.c)                */
/* ================================================================== */

extern uint16_t              *tileLight_CNormFreeStack_70400C;
extern int                    tileLight_DColBufCount_704010;
extern struct hal_color_rgba *tileLight_DColBufs_704018[2];
extern int                    tileLight_CNormFreeCapacity_704020;
extern struct math_vec3      *tileLight_CNormPool_704024;
extern uint16_t               tileLight_CNormFreeTop_70402C;

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/* hmap: the heightmap descriptor the normal builders walk --
 * &world_hmap_703FA0 for terrain, &worldWater_State_652E70 for the
 * synthetic 4x4 water grid. */
/**
 * @brief Compute the four tile-corner vertex normals (lighting LOD state 2).
 * @param tile Tile to light (worldWater passes its own 0xB8-byte tile slots).
 * @param hmap Heightmap whose cells supply the 5x5 int8 stencils: &world_hmap_703FA0 for terrain tiles,
 *       &worldWater_State_652E70 for the animated water tiles.
 * @details Lazily takes a CNorm block into cnormSlots[0] and writes slot0[0..3] = normals of stencil
 *          vertices (0,0), (4,0), (0,4), (4,4). On success sets the lighting LOD state (flags & 3) to
 *          2. If no block is free and tileLight_HarvestUnusedCNorm_4D0D89 fails, returns without
 *          touching the flags.
 *
 * Original: tile_light.c
 */
void __cdecl tileLight_CalcCornerNormals_4D0920(struct tileCache_Tile *tile, struct world_hmap *hmap);
/**
 * @brief Refill the CNorm free stack by taking the cached normal blocks away from tiles in the LRU
 *        chain.
 * @return 1 once at least 10 blocks are free; 0 when the tail sentinel (slot 4) is reached first (the
 *         stack may still have been partly refilled).
 *
 * Original: tile_light.c
 */
int  __cdecl tileLight_HarvestUnusedCNorm_4D0D89(void);
/**
 * @brief Compute the five 3x3-midpoint vertex normals (lighting LOD state 1).
 * @param tile Tile to light.
 * @param hmap Heightmap whose cells supply the 5x5 int8 stencils: &world_hmap_703FA0 for terrain tiles,
 *       &worldWater_State_652E70 for the animated water tiles.
 * @details Lazily takes a CNorm block into cnormSlots[1] and writes slot1[0..4] = normals of stencil
 *          vertices (2,0), (0,2), (2,2), (4,2), (2,4), using the same central-difference formula as
 *          tileLight_CalcCornerNormals_4D0920. On success sets the lighting LOD state (flags & 3) to 1;
 *          on allocation failure returns without touching the flags.
 *
 * Original: tile_light.c
 */
void __cdecl tileLight_CalcMidNormals_4D0EBA(struct tileCache_Tile *tile, struct world_hmap *hmap);
/**
 * @brief Compute the remaining sixteen vertex normals (lighting LOD state 0, full 5x5).
 * @param tile Tile to light.
 * @param hmap Heightmap whose cells supply the 5x5 int8 stencils: &world_hmap_703FA0 for terrain tiles,
 *       &worldWater_State_652E70 for the animated water tiles.
 * @details Takes CNorm blocks into cnormSlots[2], [3] and [4] together when slot 2 is empty (needs 3
 *          free blocks, otherwise harvests). Writes slot2 = row 1 vertices (0..4,1), slot3 = row 3
 *          vertices (0..4,3), slot4 = vertices (1,0), (3,0), (1,2), (3,2), (1,4), and slot0[4] = vertex
 *          (3,4). Clears the lighting LOD state (flags & 3). Slot 0 is used without an allocation
 *          check: if it is 0 the write lands in pool element 4, inside the first pool block (original
 *          behaviour).
 *
 * Original: tile_light.c
 */
void __cdecl tileLight_CalcFullNormals_4D139E(struct tileCache_Tile *tile, struct world_hmap *hmap);
/**
 * @brief Shade the tile vertices of the current draw LOD from the static lighting into
 *        tile->vertexColor.
 * @param tile Tile whose normals were prepared by the normal builders.
 *
 * Original: tile_light.c
 */
void __cdecl tileLight_FinalizeTileLighting_4D1D3B(struct tileCache_Tile *tile);
/**
 * @brief Shade one terrain vertex from the static lighting: ambient + the heightmap sun + up to 9
 *        static heightmap light entries.
 * @param outRGB Receives r, g, b (a untouched).
 * @param normal Vertex normal.
 * @param lightList NULL-terminated array of static heightmap light entries.
 * @param worldX Vertex X in grid units.
 * @param worldY Vertex Y (height * vScale / 512).
 * @param worldZ Vertex Z in grid units.
 * @details Sun = world_hmap_703FA0.dirLights[0] only (its type is not checked): d = dot(normal,
 *          sun->vec), compared unrounded; d <= 0 or NaN -> ambient only, else ambient + sun->color * d
 *          (d rounded to float).
 *
 * Original: tile_light.c
 */
void __cdecl tileLight_ShadeVertex_4D27E1(struct hal_color_rgba *outRGB, struct math_vec3 *normal,
                                          struct world_HMapLightEntry **lightList,
                                          float worldX, float worldY, float worldZ);
/**
 * @brief Count or bind the heightmap cells covered by a static heightmap light.
 * @param coverageEntry Heightmap light entry (type 1).
 * @param commitPass 0 = count only, non-zero = bind map nodes.
 * @return Number of covered cells.
 */
int  __cdecl tileLight_LightCoverage2x2_4D2BA7(struct world_HMapLightEntry *coverageEntry,
                                               int commitPass);
/**
 * @brief Point a composite child tile at the vertex colours of its parent, relighting the parent first
 *        when needed.
 * @param childTile Composite child tile.
 */
void __cdecl tileLight_BuildTileNormals_4D3101(struct tileCache_Tile *childTile);
/**
 * @brief Per-frame lighting of one visible terrain tile: refresh the static lighting when needed, then
 *        apply the dynamic lights.
 * @param tile Visible terrain tile.
 */
void __cdecl tileLight_ShadeTile_4D3205(struct tileCache_Tile *tile);
/**
 * @brief Add the dynamic lights of a tile to a base vertex colour.
 * @param outRGB Receives r, g, b (a untouched).
 * @param normal Vertex normal.
 * @param lightList NULL-terminated array of dynamic lights.
 * @param baseColor Static (or water) colour of the same vertex.
 * @param worldX Vertex X in grid units.
 * @param worldY Vertex Y (height * vScale / 512).
 * @param worldZ Vertex Z in grid units.
 * @details Starts from baseColor r, g, b (bytes zero-extended, rounded to float; no sun, no ambient)
 *          and adds every light as a point light with the formula of the point branch of
 *          tileLight_ShadeVertex_4D27E1 (coverageFlag is not read). Clamp and truncation as in
 *          ShadeVertex. The alpha byte of outRGB is not written.
 *
 * Original: tile_light.c
 */
void __cdecl tileLight_AccumDiffuseRGB_4D3E73(struct hal_color_rgba *outRGB, struct math_vec3 *normal,
                                              struct tileLight_LightVars **lightList,
                                              struct hal_color_rgba *baseColor,
                                              float worldX, float worldY, float worldZ);
/**
 * @brief Message handler of a dynamic terrain light.
 * @param self Light message object.
 * @param eventType Event code.
 * @param data Event payload (see above).
 * @return Always 1.
 * @details The first 0x20 bytes of the vars have the layout of world_HMapLightEntry (rgb floats, type =
 *          1, coverageFlag = 0, position, radius), so tileLight_AccumDiffuseRGB_4D3E73 reads both light
 *          kinds the same way. Position and radius are kept in grid units (world / 2, relative to the
 *          grid origin).
 *
 * Original: tile_light.c
 */
int  __cdecl tileLight_HandleMessage_4D40E1(struct message_object *self,
                                            uint16_t eventType, void *data);
/**
 * @brief Bind a dynamic light to the heightmap cells its sphere reaches.
 * @param light Light vars (position / radius in grid units).
 * @param outNodeIdxArr Receives the node indices: light->mapNodeIdx.
 */
void __cdecl tileLight_BinLightToGrid_4D4774(struct tileLight_LightVars *light,
                                             uint16_t *outNodeIdxArr);

#ifdef __cplusplus
}
#endif
