/**
 * @file tileCache.h
 * @brief Public API of the per-level terrain tile cache.
 *
 * Port of the tileCache_* namespace of tile_cache.c
 * (D:\Scoundrel\Code\RoguePC\src\world\tile_cache.c).
 *
 * The cache is a fixed pool of tileCache_Tile slots bound to heightmap
 * cells (tileX, tileZ). Pool layout:
 *   - slots 0..2: heads of the three age buckets (tiles used in the current,
 *     the previous and the second previous frame);
 *   - slot 3: head sentinel, slot 4: tail sentinel of the LRU list that is
 *     scanned for eviction victims;
 *   - slots 5..maxTiles-1: real tiles.
 * All links are 16-bit slot indices with 0xFFFF as "none".
 *
 * tileCache_Init_4CF5E0 also allocates the CNORM pool, the CNORM free stack
 * and the dynamic colour buffers used by the tileLight module.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "hal/types.h"   /* struct hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* struct hal_color_rgba: hal/types.h. */

/**
 * @brief Render header embedded in every tile at +0x20 (32 bytes).
 *        Original: tileCache_TileDrawHeader.
 *
 * next / prev chain the visible tiles of one frame. offsetX / offsetZ are
 * the 8.8 fixed-point tile corner offsets from the render origin.
 * lod[] / morph[] = centre, -X, +X, -Z, +Z edge.
 */
struct tileCache_TileDrawHeader
{
    struct tileCache_TileDrawHeader *next;  /* +0x00 nearer tile's header */
    struct tileCache_TileDrawHeader *prev;  /* +0x04 farther tile's header */
    int16_t  offsetX;                       /* +0x08 */
    int16_t  offsetY;                       /* +0x0A */
    int16_t  offsetZ;                       /* +0x0C */
    int16_t  reserved0E;                    /* +0x0E */
    uint8_t  lod[5];                        /* +0x10 centre, -X, +X, -Z, +Z */
    uint8_t  colorLod;                      /* +0x15 vertex-colour LOD (always 0) */
    int16_t  morph[5];                      /* +0x16 centre, -X, +X, -Z, +Z */
};
_Static_assert(sizeof(struct tileCache_TileDrawHeader) == 0x20, "tileCache_TileDrawHeader must be 32 bytes");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetX)  == 0x08, "tileCache_TileDrawHeader.offsetX must be at +0x08");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetZ)  == 0x0C, "tileCache_TileDrawHeader.offsetZ must be at +0x0C");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, lod)      == 0x10, "tileCache_TileDrawHeader.lod must be at +0x10");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, colorLod) == 0x15, "tileCache_TileDrawHeader.colorLod must be at +0x15");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, morph)    == 0x16, "tileCache_TileDrawHeader.morph must be at +0x16");

/**
 * @brief One cached terrain tile slot (184 bytes). Original: tileCache_Tile.
 *
 * flags bits: 0..1 lighting LOD state (3 = not lit yet), 0x04 / 0x08 copied
 * from heightmap word bits 0x8000 / 0x4000, 0x20 composite child (tile for
 * an out-of-range cell, bound to the nearest edge cell's tile), 0x40 water
 * cell, 0x80 cell partly under water.
 */
typedef struct tileCache_Tile
{
    uint16_t prev;             /**< +0x00 list predecessor slot (0xFFFF = none). */
    uint16_t next;             /**< +0x02 list successor slot (0xFFFF = none). */
    int16_t  compChildPrev;    /**< +0x04 composite child list: predecessor slot (parent for the first child). */
    uint16_t compChildNext;    /**< +0x06 composite child list: successor slot (0xFFFF = none). */
    uint16_t compParentRef;    /**< +0x08 composite parent slot (0xFFFF = none). */
    uint16_t cnormSlots[5];    /**< +0x0A CNORM pool slot indices (0 = none). */
    int16_t  flags;            /**< +0x14 state bits, see the struct description. */
    int16_t  slotId;           /**< +0x16 own pool index. */
    int16_t  tileX;            /**< +0x18 bound heightmap cell X. */
    int16_t  tileZ;            /**< +0x1A bound heightmap cell Z. */
    int16_t  textureSlot;      /**< +0x1C texture-cache entry of the cell (0xFFFF = none). */
    uint16_t mapNodeIdx;       /**< +0x1E bound map node index (0xFFFF = unbound). */
    struct tileCache_TileDrawHeader draw; /**< +0x20 render header. */
    int16_t  gridSize;         /**< +0x40 vertices per side (5). */
    int16_t  vertexStep;       /**< +0x42 vertex spacing, 8.8 fixed point (128 = 0.5). */
    char    *heights;          /**< +0x44 5 x 5 signed vertex heights of the cell. */
    struct hal_color_rgba *colors; /**< +0x48 active vertex-colour array (default &vertexColor[0]). */
    int16_t  materialId;       /**< +0x4C HAL material index. */
    int16_t  triSortFlags;     /**< +0x4E bit 0: triangle sort flag for the renderer. */
    float    cachedHeight;     /**< +0x50 height of the cell's height-range midpoint. */
    struct hal_color_rgba vertexColor[25]; /**< +0x54 per-vertex RGBA, 5 x 5 vertices. */
} tileCache_Tile;

_Static_assert(sizeof(tileCache_Tile) == 0xB8, "tileCache_Tile must be 184 bytes");
_Static_assert(offsetof(struct tileCache_Tile, compChildPrev) == 0x04, "tileCache_Tile.compChildPrev must be at +0x04");
_Static_assert(offsetof(struct tileCache_Tile, compChildNext) == 0x06, "tileCache_Tile.compChildNext must be at +0x06");
_Static_assert(offsetof(struct tileCache_Tile, compParentRef) == 0x08, "tileCache_Tile.compParentRef must be at +0x08");
_Static_assert(offsetof(struct tileCache_Tile, cnormSlots)    == 0x0A, "tileCache_Tile.cnormSlots must be at +0x0A");
_Static_assert(offsetof(struct tileCache_Tile, flags)         == 0x14, "tileCache_Tile.flags must be at +0x14");
_Static_assert(offsetof(struct tileCache_Tile, slotId)        == 0x16, "tileCache_Tile.slotId must be at +0x16");
_Static_assert(offsetof(struct tileCache_Tile, tileX)         == 0x18, "tileCache_Tile.tileX must be at +0x18");
_Static_assert(offsetof(struct tileCache_Tile, tileZ)         == 0x1A, "tileCache_Tile.tileZ must be at +0x1A");
_Static_assert(offsetof(struct tileCache_Tile, textureSlot)   == 0x1C, "tileCache_Tile.textureSlot must be at +0x1C");
_Static_assert(offsetof(struct tileCache_Tile, mapNodeIdx)    == 0x1E, "tileCache_Tile.mapNodeIdx must be at +0x1E");
_Static_assert(offsetof(struct tileCache_Tile, draw)          == 0x20, "tileCache_Tile.draw must be at +0x20");
_Static_assert(offsetof(struct tileCache_Tile, gridSize)      == 0x40, "tileCache_Tile.gridSize must be at +0x40");
_Static_assert(offsetof(struct tileCache_Tile, vertexStep)    == 0x42, "tileCache_Tile.vertexStep must be at +0x42");
_Static_assert(offsetof(struct tileCache_Tile, heights)       == 0x44, "tileCache_Tile.heights must be at +0x44");
_Static_assert(offsetof(struct tileCache_Tile, colors)        == 0x48, "tileCache_Tile.colors must be at +0x48");
_Static_assert(offsetof(struct tileCache_Tile, materialId)    == 0x4C, "tileCache_Tile.materialId must be at +0x4C");
_Static_assert(offsetof(struct tileCache_Tile, triSortFlags)  == 0x4E, "tileCache_Tile.triSortFlags must be at +0x4E");
_Static_assert(offsetof(struct tileCache_Tile, cachedHeight)  == 0x50, "tileCache_Tile.cachedHeight must be at +0x50");
_Static_assert(offsetof(struct tileCache_Tile, vertexColor)   == 0x54, "tileCache_Tile.vertexColor must be at +0x54");

/**
 * @brief Number of slots in the tile pool (including the 5 list heads / sentinels).
 *
 * Original: tileCache_MaxTiles_64C734.
 */
extern int tileCache_MaxTiles_64C734;

/**
 * @brief Tile pool of tileCache_MaxTiles_64C734 slots.
 *
 * Original: tileCache_Pool_704034.
 */
extern tileCache_Tile *tileCache_Pool_704034;

/**
 * @brief Allocate and initialise the tile pool and the shared tileLight buffers.
 * @param maxTiles Number of pool slots (at least 6).
 * @return void
 * @details Allocates (gsys_Malloc, contents not cleared): the tile pool (maxTiles slots), the CNORM
 *          pool (5 * capacity + 1 vec3 entries, capacity = 2 * maxTiles), the CNORM free stack
 *          (capacity u16 entries, seeded with 5 * n + 1, top = capacity) and the dynamic colour buffers
 *          (200 * (maxTiles / 10) bytes, split in two halves). Slots 5..maxTiles-1 are chained between
 *          the sentinels 3 and 4; the age buckets 0..2 start empty. A failed allocation is fatal.
 *
 * Original: tile_cache.c
 */
void __cdecl tileCache_Init_4CF5E0(int maxTiles);

/**
 * @brief Free the four blocks allocated by tileCache_Init_4CF5E0.
 * @return void
 * @details The global pointers are left unchanged.
 */
void __cdecl tileCache_Shutdown_4CF964(void);

/**
 * @brief Empty hook called at the end of level start-up (mission and cutscene load), skipped for level
 *        10.
 * @return void
 */
void __cdecl tileCache_OnLevelReady_4CF997(void);

/**
 * @brief Empty hook called on every switch between the mission view and the cutscene view.
 * @return void
 */
void __cdecl tileCache_OnViewSwitch_4CF99C(void);

/**
 * @brief Empty hook.
 * @return void
 */
void __cdecl tileCache_PreShutdown_4CF9A1(void);

/**
 * @brief Return the tile cached for heightmap cell (tileX, tileZ), or evict the least recently used
 *        tile and rebind it to that cell.
 * @param tileX Heightmap cell X (any value).
 * @param tileZ Heightmap cell Z (any value).
 * @param reuseCached Non-zero: return the cell's cached tile if there is one; zero: always acquire a
 *       fresh tile.
 * @return The tile, or NULL when no tile is evictable or no map node is free.
 * @details Out-of-range coordinates go to tileCache_FindClampedTile_4CFE84. With @p reuseCached != 0 a tile already
 *          bound to the cell is returned unchanged. Otherwise the first LRU tile that is not a composite parent is
 *          unbound (its CNORM slots released) and rebound with cachedHeight and flags = 3; it is not yet inserted
 *          (see tileCache_InsertTile_4D01CA).
 *
 * Original: tile_cache.c
 */
tileCache_Tile *__cdecl tileCache_LookupOrAcquire_4CF9A6(int tileX, int tileZ, int reuseCached);

/**
 * @brief Return a tile for an out-of-range heightmap cell as a composite child of the nearest edge
 *        cell's tile.
 * @param tileX Heightmap cell X (out of range).
 * @param tileZ Heightmap cell Z (out of range).
 * @return The composite child, or NULL when no tile could be acquired.
 * @details The coordinates are clamped to the edge cell. The edge tile is acquired and inserted when
 *          missing. An existing child bound to (tileX, tileZ) is returned; otherwise a fresh tile is
 *          acquired for the edge cell, rebound to (tileX, tileZ), flagged 0x20 and linked at the head
 *          of the parent's child list. The child is not inserted.
 *
 * Original: tile_cache.c
 */
tileCache_Tile *__cdecl tileCache_FindClampedTile_4CFE84(int tileX, int tileZ);

/**
 * @brief Mark a tile as used this frame (head of age bucket 0) and, on first use, bind it to its
 *        heightmap cell.
 * @param tile Tile to insert.
 * @param weight Insertion weight.
 * @return void
 * @details Runs only when weight >= 0.8f, or weight >= 0.5f and the tile is not the first LRU entry
 *          (NaN never runs). An unbound tile gets a map node (a composite child shares its parent's)
 *          and its cell data: flag bits, heights, textureSlot, cleared draw.lod / draw.morph. A
 *          composite child also inserts its parent. In both cases materialId is refreshed from the
 *          texture cache when textureSlot != 0xFFFF.
 *
 * Original: tile_cache.c
 */
void __cdecl tileCache_InsertTile_4D01CA(tileCache_Tile *tile, float weight);

/**
 * @brief Advance the three age buckets by one frame.
 * @return void
 * @details Bucket 2 is appended to the LRU tail (before sentinel 4), bucket 1 moves to 2, bucket 0 to
 *          1, and bucket 0 is emptied. A tile not inserted for three frames thereby becomes evictable.
 */
void __cdecl tileCache_AdvanceAgeBuckets_4D079B(void);

#ifdef __cplusplus
}
#endif
