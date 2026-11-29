/**
 * @file worldWater_globals.c
 * @brief worldWater.lib-owned data: the private 4x4 grid-word table, the
 *        animated-texture table and its LRU order, the four parity-slot tiles,
 *        the double-buffered water heights and phases, the shoreline composite
 *        buffers, the private water map, and the module's source-path /
 *        assertion string constants.
 *
 * Port of the world_water.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\world\world_water.c). All state is
 * zero-initialised BSS, populated by worldWater_LoadLevel_4D8E50 per level.
 */

#include <stdint.h>
#include "internal/worldWater_internal.h"

/* ================================================================== */
/*  Per-level water / animation state                                 */
/* ================================================================== */

/** @brief Grid words of the private 4x4 water map (cell index 0..3 by column / row parity). */
uint16_t worldWater_TileLookup_6528E8[16];
/** @brief Animated tile-texture sequences (dormant: the count is always 0). */
struct worldWater_AnimatedTexture worldWater_AnimatedTextures_652908[16];
/** @brief Wave amplitude in stencil units (player_StartPosition +0x64, as float). */
float    worldWater_WaveAmplitude_652A48;
/** @brief Z phase of the water surface (radians, never wrapped). */
float    worldWater_PhaseZ_652A4C;
/** @brief The four parity-slot tiles (slot = (x & 1) + 2 * (z & 1)) lit every frame. */
struct tileCache_Tile worldWater_Tiles_652A50[4];
/** @brief X phase of the water surface (radians, never wrapped). */
float    worldWater_PhaseX_652D30;
/** @brief Nonzero when the level has submerged or shoreline cells. */
uint8_t  worldWater_HasWater_652D34;
/** @brief Composite stencils written this frame (reset by StepWaterAnim). */
int      worldWater_MixedTileCount_652D38;
/** @brief Buffer half (0 / 1) written this frame. */
uint8_t  worldWater_FrameToggle_652D3C;
/** @brief X phase rate (player_StartPosition +0x68). */
float    worldWater_PhaseRateX_652D40;
/** @brief Z phase rate (player_StartPosition +0x6C). */
float    worldWater_PhaseRateZ_652D44;
/** @brief Double-buffered slot heights + X sine samples. */
struct worldWater_VertexScratch worldWater_VertexScratch_652D48;
/**
 * @brief Shoreline composite-stencil buffers, one per frame half, indexed by
 *        worldWater_FrameToggle_652D3C (25 bytes per shoreline grid position).
 */
char    *worldWater_HmapBuffer_652E58[2];
/** @brief LRU order of the animated-texture entries. */
uint8_t  worldWater_AnimatedTextureOrder_652E60[16];
/** @brief Private 4x4 water map: copy of the level descriptor with its own words / cells / omap. */
struct world_hmap worldWater_State_652E70;
/** @brief Number of animated-texture sequences (always 0 at runtime). */
int      worldWater_AnimatedTextureCount_652EC8;
/** @brief Highest worldWater_MixedTileCount_652D38 reached. */
int      worldWater_MixedTileCountPeak_652ECC;

/* ================================================================== */
/*  Source-path / condition-message constants                         */
/* ================================================================== */

char PLAYER_STARTPOSITION_602A18[] = "player_StartPosition";
char WORLD_WATER_C_602A30[52] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_water.c";
char HMAP_BUFFER_T_0_NEQ_NULL_602A64[28] = "hmap_buffer_t[0] != NULL";
char WORLD_WATER_C_602A80[52] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_water.c";
char HMAP_BUFFER_T_1_NEQ_NULL_602AB4[28] = "hmap_buffer_t[1] != NULL";
