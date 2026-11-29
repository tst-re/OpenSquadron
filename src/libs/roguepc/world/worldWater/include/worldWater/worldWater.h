#pragma once

/**
 * @file worldWater.h
 * @brief Public API for worldWater.lib -- the animated-water heightmap
 *        subsystem (per-level water set-up, sinusoidal water surface, per-tile
 *        composite stencil / vertex colours, animated tile textures).
 *
 * Original module: world_water.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct world_hmap;              /* mirrored in worldWater_internal.h */
struct world_HMapTCacheEntry;   /* mirrored in worldWater_internal.h */
struct tileCache_Tile;          /* mirrored in worldWater_internal.h */
struct hal_color_rgba;          /* mirrored in worldWater_internal.h */

/**
 * @brief Per-level water set-up: water level from the player_StartPosition record, cell and grid-word
 *        water flags, shoreline stencil buffers and the private 4x4 water map.
 * @param hmap Level heightmap; its cells and words are modified in place.
 * @param cellCount Number of world_HMapCell records in hmap->cells.
 *
 * Original: world_water.c
 */
void __cdecl worldWater_LoadLevel_4D8E50(struct world_hmap *hmap, int cellCount);

/**
 * @brief Per-frame water animation: rebuild the 2 x 2 block of animated water heights and relight its 4
 *        slot tiles.
 * @param dt Frame time step (the phases advance by pi * rate * dt).
 */
void __cdecl worldWater_StepWaterAnim_4D92A3(float dt);

/**
 * @brief Point a visible water tile at this frame's water heights (pure water) or at a terrain/water
 *        composite (partly under water).
 * @param tile Visible tile with flags & 0xC0.
 */
void __cdecl worldWater_BuildTileStencil_4D9713(struct tileCache_Tile *tile);

/**
 * @brief Return the base vertex colours of a water tile.
 * @param tile Water tile (flags & 0xC0).
 * @return The 25 vertex colours to use as base colours for this frame.
 */
struct hal_color_rgba *__cdecl worldWater_GetTileVertexColors_4D98ED(struct tileCache_Tile *tile);

/**
 * @brief Reset the animated-texture registry (count = 0).
 * @param textureCount Number of ordinary tcache entries (unused by the live code path).
 */
void __cdecl worldWater_ResetAnimatedTextureCount_4D99BC(unsigned int textureCount);

/**
 * @brief Per-tick animated terrain textures (at most 4 slot changes per call, least recently changed
 *        entries first).
 * @param dt Time step forwarded by the mission loop.
 */
void __cdecl worldWater_StepAnimatedTextures_4D9B71(float dt);

/**
 * @brief Iterator: fetch the frame table of one animated-texture sequence.
 * @param index Sequence index (0..AnimatedTextureCount - 1).
 * @param outFrameTable Receives the pointer to the frame entries.
 * @return Frame count; 0 if index is out of range.
 */
unsigned int __cdecl worldWater_GetAnimatedTextureFrames_4D9CEB(int index, struct world_HMapTCacheEntry **outFrameTable);

#ifdef __cplusplus
}
#endif
