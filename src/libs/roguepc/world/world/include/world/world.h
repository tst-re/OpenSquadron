#pragma once

/**
 * @file world.h
 * @brief Public surface of the world module (terrain heightmap query /
 *        raycast, per-frame visible-tile set, level load/unload, per-craft
 *        accessors).
 *
 * Original source: world.c / world_pc.c / world_water.c
 * (D:\Scoundrel\Code\RoguePC\src\world\).
 *
 * world.lib owns every @c world_* global; the definitions live in
 * world_globals.c and the public ones are declared @c extern here.
 */

#include <stdint.h>
#include <stddef.h>

#include "math/types.h"           /* math_vec3, math_pose */
#include "app/lod_distances.h"    /* app_lod_distances (app-owned) */

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Public struct types (layout-faithful; struct indices from decompiler)    */
/* ================================================================== */

/** @brief RGB float triple. Original: world_RGBColor. */
struct world_RGBColor {
    float r;
    float g;
    float b;
};
_Static_assert(sizeof(struct world_RGBColor) == 12, "world_RGBColor must be 12 bytes");

/**
 * @brief Output record of the terrain queries (world_QueryHeightAndNormal_4C8BA0,
 *        world_QueryHeightAndNormalSmooth_4C8FB1, world_RaycastHeightmap_4C9973).
 *        Original: world_query_result.
 *
 * The point queries write position + normal (bytes 0x00..0x17); the raycast
 * additionally writes fraction and distance (0x18..0x1F). targetVolume and
 * hitPartRecord are never written by the world module.
 */
#ifndef WORLD_QUERY_RESULT_DEFINED
#define WORLD_QUERY_RESULT_DEFINED
/* camera/camera_types.h carries a guarded copy of this layout under the same
 * macro; whichever header comes first defines the tag. */
struct world_query_result {
    struct math_vec3 position;
    struct math_vec3 normal;
    float fraction;
    float distance;
    float targetVolume;
    const char *hitPartRecord;
};
#endif
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, normal) == 0x0C, "world_query_result.normal must be at +0x0C");
_Static_assert(offsetof(struct world_query_result, fraction) == 0x18, "world_query_result.fraction must be at +0x18");
_Static_assert(offsetof(struct world_query_result, hitPartRecord) == 0x24, "world_query_result.hitPartRecord must be at +0x24");

/** @brief Bits of world_HMapCell.flags. Original: world_HMapCellFlags. */
enum world_HMapCellFlags {
    WORLD_HMAPCELL_SMOOTH    = 0x01,  /**< stencil is filled linearly in quarters between the corners */
    WORLD_HMAPCELL_HALFSTEP  = 0x02,  /**< stencil is filled from midpoints of the even samples */
    WORLD_HMAPCELL_SUBMERGED = 0x08,  /**< cell lies entirely at or below the water surface */
    WORLD_HMAPCELL_SHORELINE = 0x10   /**< cell crosses the water surface */
};

/** @brief Bits of a heightmap grid word (world_hmap.words[]). Original: world_HMapWord. */
enum world_HMapWord {
    WORLD_HMAPWORD_CELL_INDEX_MASK = 0x1FFF,  /**< index into world_hmap.cells[] */
    WORLD_HMAPWORD_WATER           = 0x2000,  /**< set while loading a shoreline cell; no reader */
    WORLD_HMAPWORD_HALFSTEP        = 0x4000,  /**< grid position uses half-step interpolation */
    WORLD_HMAPWORD_SMOOTH          = 0x8000   /**< grid position uses a smooth cell */
};

/* Forward decls for opaque / internally-detailed types. */
struct world_HMapCell;
struct world_HMapTCacheEntry;
struct world_HMapBufferHeader;
struct world_HMapLightEntry;
struct hal_color_rgba;
struct map_node;
struct message_object;
struct hal_scene_view;

/**
 * @brief The complete 88-byte terrain heightmap descriptor. Original: world_hmap.
 *
 * 0x703FA0..0x703FF7 is ONE object in the shipped image, not a 16-byte
 * pointer block followed by fourteen loose scalars:
 *
 *  - worldWater_LoadLevel_4D8E50 copies it wholesale --
 *    @c memcpy(&worldWater_State_652E70, hmap, 0x58) -- which fixes sizeof
 *    at 0x58 and makes worldWater_State_652E70 a second descriptor of the
 *    identical type (a synthetic 4x4 water grid).
 *  - Consumers address it relative to a passed-in pointer, never by
 *    absolute global: 004D8EA7 @c fmul dword ptr [ecx+0x10] (vScale),
 *    004D8FC2 @c mov dx, word ptr [ecx+0x38] (gridWidth), 004D8FCB
 *    @c mov cx, word ptr [eax+0x3a] (gridHeight), 004D093A
 *    @c mov si, word ptr [edx+0x38].
 *
 * Every access goes through the fields of world_hmap_703FA0; there is
 * exactly one storage object.
 */
struct world_hmap {
    uint16_t                     *words;             /**< +0x00 per-cell word table. */
    struct world_HMapCell        *cells;             /**< +0x04 30-byte cell stencils. */
    uint16_t                     *omap;              /**< +0x08 per-cell map-node head index. */
    struct world_HMapTCacheEntry *tcache;            /**< +0x0C texture/material id pairs. */
    float                         vScale;            /**< +0x10 vertical scale (x256). */
    float                         originXCached;     /**< +0x14 cached world origin X. */
    float                         vBias;             /**< +0x18 vertical bias. */
    float                         originZCached;     /**< +0x1C cached world origin Z. */
    float                         worldOriginX;      /**< +0x20 level extent min X. */
    float                         worldMaxX;         /**< +0x24 level extent max X. */
    float                         worldWidthM;       /**< +0x28 level width in metres. */
    float                         worldOriginZ;      /**< +0x2C level extent min Z. */
    float                         worldMaxZ;         /**< +0x30 level extent max Z. */
    float                         worldHeightM;      /**< +0x34 level depth in metres. */
    uint16_t                      gridWidth;         /**< +0x38 grid width in cells. */
    uint16_t                      gridHeight;        /**< +0x3A grid height in cells. */
    struct world_RGBColor         ambientColor;      /**< +0x3C level ambient rgb. */
    struct world_HMapLightEntry  *dirLights[4];      /**< +0x48 directional HMP light entries, NULL-terminated when < 4. */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, vScale)         == 0x10, "world_hmap.vScale must be at +0x10");
_Static_assert(offsetof(struct world_hmap, gridWidth)      == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, gridHeight)     == 0x3A, "world_hmap.gridHeight must be at +0x3A");
_Static_assert(offsetof(struct world_hmap, ambientColor)   == 0x3C, "world_hmap.ambientColor must be at +0x3C");
_Static_assert(offsetof(struct world_hmap, dirLights)      == 0x48, "world_hmap.dirLights must be at +0x48");

/* ================================================================== */
/*  Public globals (definitions in world_globals.c)                   */
/* ================================================================== */

/**
 * @brief The one heightmap descriptor object at 0x703FA0 (88 bytes).
 *        Original: world_hmap_703FA0. Definition: world_globals.c.
 */
extern struct world_hmap world_hmap_703FA0;

/** @brief Global map-node freelist head + pool. Original: world_CurrentMapNode_703DCC / world_MapNode_703F8C. */
extern uint16_t         world_CurrentMapNode_703DCC;
extern struct map_node *world_MapNode_703F8C;

/** @brief Active LOD-distance table pointer. Original: world_ActiveLODDistances_6508DC. */
extern struct app_lod_distances *world_ActiveLODDistances_6508DC;

/** @brief Level tint colour: the HMP light-table tint bytes / 255 (world_LoadHeightMap_4D7DD9). Original: world_TintColor_704000. */
extern struct world_RGBColor world_TintColor_704000;

/**
 * @brief Per-level visible-tile budget, indexed by level id; the value passed
 *        to world_LoadLevel_4D7BE6. Original: world_LevelMaxTiles_5EDF68 (.data).
 */
extern uint16_t world_LevelMaxTiles_5EDF68[20];

/** @brief Fog range parameter; world_LoadLevel_4D7BE6 and the cutscene setup set it to 5.0. Original: world_FogRange_703DC4. */
extern float world_FogRange_703DC4;

/**
 * @brief Fog start fraction (0.9 by default, 0.3 on level 2); scales the LOD
 *        cull distance in world_ComputeLODFromCamera_4D8AAF.
 *        Original: world_FogStartFraction_703F44.
 */
extern float world_FogStartFraction_703F44;

/** @brief Level clear (background) colour, RGBA bytes. Original: world_ClearColor_703F88. */
extern struct hal_color_rgba world_ClearColor_703F88;

/**
 * @brief Message-object id of the world node (handler world_HandleMessage_4D4FC6);
 *        0xFFFF when not created. Original: world_NodeId_704260.
 */
extern uint16_t world_NodeId_704260;

/** @brief Render pass state flag bits (stored with the world globals). Original: render_StateFlags_704FE8. */
extern uint32_t render_StateFlags_704FE8;

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Return the base size of the map-node pool (constant 2000).
 * @return 2000.
 * @details The code is `if (1) return 2000;` followed by an unreachable per-level switch on the byte at
 *          game_LevelState_704220 (case 4 -> 400, 7 -> 500, 9 -> 400, 13 -> 400, 14 -> 600, 17 -> 1000,
 *          others -> 300). The switch is dead code; only 2000 is ever returned. Consumed by
 *          world_LoadHeightMap_4D7DD9: pool size passed to world_AllocMapNodePool_4D8948 = this value +
 *          world_MaxTiles_650740 + the tile-light coverage count.
 */
int   __cdecl world_GetBaseMapNodeBudget_46CB62(void);
/**
 * @brief Terrain height and flat-triangle normal at a world XZ point.
 * @param worldX World X (metres).
 * @param worldZ World Z (metres).
 * @param ctx Not read. Every caller passes &camera_QueryHeightAndNormalContext_7064A4.
 * @param result Optional; writes position (worldX, height, worldZ) and the unit normal (bytes
 *       0x00..0x17 only; fraction, distance, targetVolume, hitPartRecord are left untouched).
 * @return Terrain y at (worldX, worldZ) (float in st0). Out-of-grid cell index (only via NaN / ftol
 *         overflow): returns 0.0, result gets position (worldX, 0, worldZ) and normal (0, 1, 0).
 * @details Public terrain query.
 */
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx,
                                                struct world_query_result *result);
/**
 * @brief Terrain height with a smoothed (vertex-blended) normal at a world XZ point.
 * @param worldX World X (metres).
 * @param worldZ World Z (metres).
 * @param ctx Not read. Callers pass &camera_QueryHeightAndNormalContext_7064A4.
 * @param result Optional; writes position and unit normal (bytes 0x00..0x17).
 * @return Terrain y (float in st0); 0.0 with normal (0, 1, 0) for an out-of-grid index (NaN / ftol
 *         overflow only).
 * @details Same folding, cell lookup, quad split and height formula as
 *          world_QueryHeightAndNormal_4C8BA0 (identical height result).
 */
float __cdecl world_QueryHeightAndNormalSmooth_4C8FB1(float worldX, float worldZ, void *ctx,
                                                      struct world_query_result *result);
/**
 * @brief Intersect a segment with the terrain heightmap (cell DDA march).
 * @param rayOrigin Segment start (world).
 * @param rayDir Segment delta (end = rayOrigin + rayDir).
 * @param ctx Forwarded to world_QueryHeightAndNormal_4C8BA0 (not read there); callers pass
 *       &camera_QueryHeightAndNormalContext_7064A4.
 * @param result Optional. On a hit: position / normal from world_QueryHeightAndNormal_4C8BA0 at the hit
 *       XZ (position.y = terrain height), fraction = hitFrac, distance = |rayDir| * hitFrac (bytes
 *       0x00..0x1F). Untouched on a miss.
 * @return 1 on a hit (hitFrac < 1), 0 otherwise.
 */
int   __cdecl world_RaycastHeightmap_4C9973(struct math_vec3 *rayOrigin, struct math_vec3 *rayDir,
                                            void *ctx, struct world_query_result *result);
/**
 * @brief Test whether a world XZ point lies on or below the water surface.
 * @param worldX World X (metres).
 * @param worldZ World Z (metres).
 * @return TRUE (1) / FALSE (0).
 * @details Same folding / quad mapping as world_QueryHeightAndNormal_4C8BA0, but WITHOUT the grid
 *          bounds check (relies on the fold). Returns TRUE (callers spawn water splashes) when
 *          cell.flags & 0x08 (cell entirely at or below the surface), or when cell.flags & 0x10 (cell
 *          crossing the surface) and the quad's corner sample stencil[subZ][subX] (signed byte, not
 *          cell.maxHeight) is >= world_WaterLevelThreshold_703DC0 (signed int compare). Both flags are
 *          set by worldWater_LoadLevel_4D8E50 from the player start box.
 */
int   __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);
/**
 * @brief Mark every heightmap grid cell inside an XZ rectangle with word bit 0x8000 and set cell flags
 *        bit 0 (value 1) on the cell stencil it uses.
 * @param xMin Region minimum world X.
 * @param xMax Region maximum world X.
 * @param zMin Region minimum world Z.
 * @param zMax Region maximum world Z.
 */
void  __cdecl world_MarkRegionSmooth_4D4C90(float xMin, float xMax, float zMin, float zMax);
/**
 * @brief Mark every heightmap grid cell inside an XZ rectangle with word bit 0x4000 and set cell flags
 *        bit 1 (value 2) on the cell stencil it uses.
 * @param xMin Region minimum world X.
 * @param xMax Region maximum world X.
 * @param zMin Region minimum world Z.
 * @param zMax Region maximum world Z.
 */
void  __cdecl world_MarkRegionHalfStep_4D4E2B(float xMin, float xMax, float zMin, float zMax);
/**
 * @brief Message callback of the per-level world (terrain) object: INIT allocates the 0xE8-byte world
 *        vars block and creates the sky sub-object; RENDER sets the terrain fog, updates the LOD state,
 *        builds the visible tile set and links the terrain scene node into the secondary render list,
 *        then forwards RENDER to the sky.
 * @param obj World message object (obj->vars = world vars block).
 * @param eventType Message event code (low 16 bits significant).
 * @param data Per-event payload, see above.
 * @return Always 1.
 */
int   __cdecl world_HandleMessage_4D4FC6(struct message_object *obj, uint16_t eventType, void *data);
/**
 * @brief Per-level world bring-up: terrain heightmap, tile cache, level objects, water, fog and terrain
 *        LOD parameters.
 * @param maxTiles Tile-cache capacity: forwarded to tileCache_Init_4CF5E0, sizes the sorted pool, and
 *       (via the 16-bit global) is added to the map-node pool size in world_LoadHeightMap_4D7DD9.
 *
 * Original: world.c
 */
void  __cdecl world_LoadLevel_4D7BE6(int maxTiles);
/**
 * @brief Load the level heightmap (<prefix>/hmp) and its texture table (<prefix>_TEX), register the
 *        terrain materials, build the global light list and allocate the map-node pool.
 * @param isReload Non-zero skips writing world_LightList_703DE0 and the viewport light-list head.
 * @param levelPathPrefix Resource path prefix, e.g. "level/lv_1".
 * @return Always 1.
 * @details A file that is missing, empty, cannot be read or is damaged (@c world_level_check.h), and lights that cover
 *          too many grid positions, end the program; the log and @c ASSERT_FAIL.LOG name the file and the reason. Too
 *          little memory ends the program as well.
 *
 * Original: world.c
 */
int   __cdecl world_LoadHeightMap_4D7DD9(int isReload, const char *levelPathPrefix);
/**
 * @brief Allocate the global map-node pool and thread it as a free list.
 * @param count Number of map_node entries to allocate (must be >= 1; the count-1 index is not guarded).
 * @details Allocates count * sizeof(map_node) (12) bytes into world_MapNode_703F8C and links the nodes
 *          as a doubly-linked list by 16-bit index: node i gets prevIndex = i - 1 and nextIndex = i + 1
 *          (both stored as u16) and value = NULL; afterwards node 0 prevIndex and node count-1
 *          nextIndex are set to 0xFFFF (null index). Fields at +4/+6 are not touched. The head index
 *          world_CurrentMapNode_703DCC is set to 0 and the u16 right behind it (0x703DCE) to 0xFFFF.
 *          The pool is shared by the l3d object grid, tileCache and tileLight. Too little memory ends
 *          the program.
 *
 * Original: world.c
 */
void  __cdecl world_AllocMapNodePool_4D8948(int count);
/**
 * @brief Release the level-scoped world allocations.
 * @details If world_HMapBuffer_703F40 is set: frees world_hmap_703FA0.omap, world_hmap_703FA0.tcache
 *          and the buffer itself, then clears the buffer pointer. Then, unless game_levelId_704264 ==
 *          10 (GAME_LV_TALORAAN; the level for which world_LoadLevel_4D7BE6 builds no tile cache /
 *          sorted pool; 32-bit compare): tileCache_PreShutdown_4CF9A1, tileCache_Shutdown_4CF964,
 *          world_FreeMapNodePool_4D8A6F and a free of world_SortedPool_703F90.
 */
void  __cdecl world_UnloadLevel_4D8A11(void);
/**
 * @brief Free the global map-node pool.
 * @details Calls gsys_free_584960(world_MapNode_703F8C). The pointer is not cleared. Pair of
 *          world_AllocMapNodePool_4D8948.
 *
 * Original: world.c
 */
void  __cdecl world_FreeMapNodePool_4D8A6F(void);
/**
 * @brief Set the terrain LOD visibility threshold.
 * @param threshold New visibility threshold.
 * @details Stores threshold into world_LODVisThreshold_6507F4, which world_BuildVisibleTileSet_4D5543
 *          reads.
 */
void  __cdecl world_SetLODVisThreshold_4D8A7F(float threshold);
/**
 * @brief Set the two end values of the terrain LOD scalar.
 * @param dist0 LOD scalar for the dist0 end of the interpolation.
 * @param dist1 LOD scalar for the dist1 end of the interpolation.
 * @details Stores dist0 / dist1 into world_LODDist0_650744 / world_LODDist1_650748.
 *          world_ComputeLODFromCamera_4D8AAF interpolates between them (dist0 when the camera is above
 *          the low height or the band is empty, dist1 above the high height).
 *
 * Original: world.c
 */
void  __cdecl world_SetLODDistancePair_4D8A8C(float dist0, float dist1);
/**
 * @brief Install the active LOD distance table entry.
 * @param distances Entry of the app LOD distance table (app_lod_distances).
 * @details Stores distances into world_ActiveLODDistances_6508DC; world_BinTileSpanByLOD_4D6A50 reads
 *          the six squared-distance thresholds (dist0_sq..dist5_sq) from it. The pointer is stored, not
 *          copied.
 */
void  __cdecl world_SetActiveLODDistances_4D8AA2(struct app_lod_distances *distances);
/**
 * @brief Per-frame terrain LOD scalar, LOD cull distance and far clip from the active camera height.
 * @param viewCamera View camera of the frame being rendered (the MSG_EVENT_RENDER payload in
 *       world_HandleMessage_4D4FC6); its farClip (+0x28) is written.
 */
void  __cdecl world_ComputeLODFromCamera_4D8AAF(struct hal_scene_view *viewCamera);
/**
 * @brief Return the hal material id of terrain texture textureIndex, creating the material on first
 *        use.
 * @param textureBlob Loaded _TEXT blob.
 * @param matIds Material-id cache, 0xFFFF = not created yet.
 * @param textureIndex Texture number (tcache textureId & 0x3FFF).
 * @return The cached or new material id (16-bit).
 *
 * Original: world_pc.c
 */
uint16_t __cdecl world_CreateOrLoadMaterial_4D8BC0(uint8_t *textureBlob, uint16_t *matIds,
                                                   int textureIndex);
/**
 * @brief Load the level _TEXT texture blob and resolve the materialId of every tcache entry and every
 *        animated-texture frame.
 * @param hmap Heightmap state; its tcache receives the materialIds.
 * @param matCount Number of terrain tcache entries (header textureCount).
 * @param texBlobPath Resource path of the blob ("<prefix>_TEXT").
 * @details The table is one @c world_CheckTextureTable accepted. A blob that is missing, empty, cannot be read or has
 *          fewer textures than the table names, and too little memory end the program.
 *
 * Original: world_pc.c
 */
void  __cdecl world_LoadMaterialIdTable_4D8C87(struct world_hmap *hmap, unsigned int matCount,
                                               char *texBlobPath);
/**
 * @brief Return a pointer to the world position of a craft slot.
 * @param craftIndex Craft slot index; only 0 is valid.
 * @return Pointer to the slot's math_vec3 position.
 * @details Computes &world_CraftSlots_704D40[craftIndex].cv.pose.position (slot stride 0x2A0 = 672
 *          bytes; cv is at slot+0x04 and cv.pose at cv+0x04, so the position is at slot+0x08). Only
 *          index 0 is a valid slot (the array has one element); every caller passes 0 or cv->craftType,
 *          which resolves to 0.
 */
struct math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);
/**
 * @brief Return a pointer to the world transform of a craft slot.
 * @param craftIndex Craft slot index; only 0 is valid.
 * @return Pointer to the slot's math_pose.
 * @details Computes &world_CraftSlots_704D40[craftIndex].cv.pose (slot stride 0x2A0). The result is the
 *          whole math_pose (position is its first member, so the address equals that of
 *          world_GetCraftPositionVec_4D9D30): callers (radar_Render_47617B,
 *          aiMovement_TickStateRoamZone_407AA4) read position and axes through it. Only index 0 is a
 *          valid slot.
 */
struct math_pose *__cdecl world_GetCraftXform_4D9D43(int craftIndex);
/**
 * @brief Return the selected craft-model index (selectedCraftIdx) of a slot.
 * @param craftIndex Craft slot index; only 0 is valid.
 * @return selectedCraftIdx of the slot.
 * @details Reads world_CraftSlots_704D40[craftIndex].cv.selectedCraftIdx (slot offset 0x294, stride
 *          0x2A0). Callers (cockpit, craft secondary weapons, score, wpnMissile) use it to index
 *          per-craft tables. Only index 0 is a valid slot; callers pass 0 or cv->craftType, which
 *          resolves to 0.
 */
int       __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);
/**
 * @brief Return the player-event spline-id list of a craft slot.
 * @param craftIndex Craft slot index; only 0 is valid.
 * @return Pointer to the slot's playerSplineIds[64].
 * @details Computes &world_CraftSlots_704D40[craftIndex].cv.playerSplineIds (slot stride 0x2A0). The
 *          list is 64 u16 entries terminated by 0xFFFF (at most 63 ids). A fresh list is built by writing the initial 0xFFFF terminator and appending
 *          spline ids whose name tokens contain "ply"; bit 0x4000 of an entry marks a spline backed by
 *          a music-switch box rather than a plain one.
 */
uint16_t *__cdecl world_GetCraftSplineSlot_4D9D6A(int craftIndex);
/**
 * @brief Return the message-object id of the craft flown from a viewport slot.
 * @param viewportIdx Index into world_CraftSlots_704D40; callers pass 0 except
 *       gameLoop_UpdateRespawnSequence_46B04A.
 * @return Message id of the player's craft (0 / unset value if no craft has bound to the slot -- not
 *         verified).
 */
uint16_t  __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

#ifdef __cplusplus
}
#endif
