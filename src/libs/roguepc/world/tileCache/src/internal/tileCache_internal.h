/**
 * @file tileCache_internal.h
 * @brief Internal declarations of tileCache.lib: mirrors of the world
 *        heightmap structs, the shared world / tileLight globals, the
 *        assertion strings and the gsys allocator.
 *
 * Original source file: tile_cache.c
 * (D:\Scoundrel\Code\RoguePC\src\world\tile_cache.c)
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "tileCache/tileCache.h"
#include "gsys/memory.h"   /* gsys_Malloc_5846F0, gsys_free_584960 */
#include "gsys/log.h"      /* gsys_ReportFatalAssert */

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------- */
/*  Assertion message / source-file strings (tile_cache.c _assert).      */
/* -------------------------------------------------------------------- */
extern const char TILE_CACHE_C_602564[];
extern const char CACHED_TILES_POOL_NEQ_NULL_602598[];
extern const char TILE_CACHE_C_6025B4[];
extern const char CNORM_POOL_NEQ_NULL_6025E8[];
extern const char TILE_CACHE_C_6025FC[];
extern const char CNORM_FREE_NEQ_NULL_602630[];
extern const char TILE_CACHE_C_602644[];
extern const char TILE_DCOL_BUFS_0_NEQ_NULL_602678[];

/* -------------------------------------------------------------------- */
/*  Mirrors of structs owned by other modules.                           */
/* -------------------------------------------------------------------- */

/** @brief 3-component float vector. Original: math_vec3. */
struct math_vec3
{
    float x;
    float y;
    float z;
};
_Static_assert(sizeof(struct math_vec3) == 12, "math_vec3 must be 12 bytes");

/**
 * @brief Node of a heightmap cell chain or of the free list. Original: map_node.
 *
 * Every cell has a chain of nodes (head index in world_hmap.omap). value
 * points at the object the node stands for; kind says which one:
 * 0 tileCache_Tile, 1 tileLight light vars, 2 world_HMapLightEntry,
 * 3 l3d grid object. A tile node is always the head of its cell chain
 * (omap = node | 0x8000).
 */
struct map_node
{
    uint16_t prevIndex;   /* +0x00 0xFFFF = none */
    uint16_t nextIndex;   /* +0x02 0xFFFF = none */
    uint16_t kind;        /* +0x04 object kind, see above */
    uint16_t cellIndex;   /* +0x06 grid cell index, truncated to 16 bits */
    void    *value;       /* +0x08 */
};
_Static_assert(sizeof(struct map_node) == 12, "map_node must be 12 bytes");
_Static_assert(offsetof(struct map_node, nextIndex) == 0x02, "map_node.nextIndex must be at +0x02");
_Static_assert(offsetof(struct map_node, kind)      == 0x04, "map_node.kind must be at +0x04");
_Static_assert(offsetof(struct map_node, cellIndex) == 0x06, "map_node.cellIndex must be at +0x06");
_Static_assert(offsetof(struct map_node, value)     == 0x08, "map_node.value must be at +0x08");

/** @brief Bits of world_HMapCell.flags. Original: world_HMapCellFlags. */
/* mirror of world/world.h; keep identical */
enum world_HMapCellFlags {
    WORLD_HMAPCELL_SMOOTH    = 0x01,  /**< stencil is filled linearly in quarters between the corners */
    WORLD_HMAPCELL_HALFSTEP  = 0x02,  /**< stencil is filled from midpoints of the even samples */
    WORLD_HMAPCELL_SUBMERGED = 0x08,  /**< cell lies entirely at or below the water surface */
    WORLD_HMAPCELL_SHORELINE = 0x10   /**< cell crosses the water surface */
};

/** @brief Bits of a heightmap grid word (world_hmap.words[]). Original: world_HMapWord. */
/* mirror of world/world.h; keep identical */
enum world_HMapWord {
    WORLD_HMAPWORD_CELL_INDEX_MASK = 0x1FFF,  /**< index into world_hmap.cells[] */
    WORLD_HMAPWORD_WATER           = 0x2000,  /**< set while loading a shoreline cell; no reader */
    WORLD_HMAPWORD_HALFSTEP        = 0x4000,  /**< grid position uses half-step interpolation */
    WORLD_HMAPWORD_SMOOTH          = 0x8000   /**< grid position uses a smooth cell */
};

/** @brief Heightmap cell record (30 bytes). Original: world_HMapCell. */
struct world_HMapCell
{
    uint16_t textureSlot;    /* +0x00 texture-cache entry */
    uint8_t  flags;          /* +0x02 0x08 submerged, 0x10 shoreline */
    char     maxHeight;      /* +0x03 */
    char     minHeight;      /* +0x04 */
    char     stencil[5][5];  /* +0x05 5 x 5 vertex heights */
};
_Static_assert(sizeof(struct world_HMapCell) == 30, "world_HMapCell must be 30 bytes");
_Static_assert(offsetof(struct world_HMapCell, flags)     == 0x02, "world_HMapCell.flags must be at +0x02");
_Static_assert(offsetof(struct world_HMapCell, maxHeight) == 0x03, "world_HMapCell.maxHeight must be at +0x03");
_Static_assert(offsetof(struct world_HMapCell, minHeight) == 0x04, "world_HMapCell.minHeight must be at +0x04");
_Static_assert(offsetof(struct world_HMapCell, stencil)   == 0x05, "world_HMapCell.stencil must be at +0x05");

/**
 * @brief Heightmap texture-cache entry. Original: world_HMapTCacheEntry.
 *
 * textureId bit 0x8000: the entry is an alias of entry textureId & 0x7FFF.
 */
struct world_HMapTCacheEntry
{
    uint16_t textureId;   /* +0x00 */
    uint16_t materialId;  /* +0x02 HAL material index */
};
_Static_assert(sizeof(struct world_HMapTCacheEntry) == 4, "world_HMapTCacheEntry must be 4 bytes");

/** @brief RGB float triple. Original: world_RGBColor. */
struct world_RGBColor
{
    float r;
    float g;
    float b;
};
_Static_assert(sizeof(struct world_RGBColor) == 12, "world_RGBColor must be 12 bytes");

/** @brief Heightmap descriptor at 0x703FA0 (88 bytes). Original: world_hmap. */
struct world_hmap
{
    uint16_t                     *words;             /* +0x00 per cell: cell record index (low 13 bits) + flags 0x8000 / 0x4000 */
    struct world_HMapCell        *cells;             /* +0x04 */
    uint16_t                     *omap;              /* +0x08 per cell: map-node chain head (0xFFFF = empty, 0x8000 = tile node) */
    struct world_HMapTCacheEntry *tcache;            /* +0x0C */
    float                         vScale;            /* +0x10 */
    float                         originXCached;     /* +0x14 */
    float                         vBias;             /* +0x18 */
    float                         originZCached;     /* +0x1C */
    float                         worldOriginX;      /* +0x20 */
    float                         worldMaxX;         /* +0x24 */
    float                         worldWidthM;       /* +0x28 */
    float                         worldOriginZ;      /* +0x2C */
    float                         worldMaxZ;         /* +0x30 */
    float                         worldHeightM;      /* +0x34 */
    uint16_t                      gridWidth;         /* +0x38 */
    uint16_t                      gridHeight;        /* +0x3A */
    struct world_RGBColor         ambientColor;      /* +0x3C */
    void                         *lightColorPtrs[4]; /* +0x48 */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, omap)           == 0x08, "world_hmap.omap must be at +0x08");
_Static_assert(offsetof(struct world_hmap, tcache)         == 0x0C, "world_hmap.tcache must be at +0x0C");
_Static_assert(offsetof(struct world_hmap, vScale)         == 0x10, "world_hmap.vScale must be at +0x10");
_Static_assert(offsetof(struct world_hmap, gridWidth)      == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, gridHeight)     == 0x3A, "world_hmap.gridHeight must be at +0x3A");
_Static_assert(offsetof(struct world_hmap, ambientColor)   == 0x3C, "world_hmap.ambientColor must be at +0x3C");
_Static_assert(offsetof(struct world_hmap, lightColorPtrs) == 0x48, "world_hmap.lightColorPtrs must be at +0x48");

/* -------------------------------------------------------------------- */
/*  Globals defined by world.lib.                                        */
/* -------------------------------------------------------------------- */
extern struct world_hmap world_hmap_703FA0;
/** Head of the free map-node list (0xFFFF = empty). */
extern uint16_t          world_CurrentMapNode_703DCC;
extern struct map_node  *world_MapNode_703F8C;

/* Field aliases of world_hmap_703FA0 (identical to world/world.h). */
#define world_HMapVScale_703FB0 (world_hmap_703FA0.vScale)      /* 0x703FA0 + 0x10 */
#define world_GridWidth_703FD8  (world_hmap_703FA0.gridWidth)   /* 0x703FA0 + 0x38 */
#define world_GridHeight_703FDA (world_hmap_703FA0.gridHeight)  /* 0x703FA0 + 0x3A */

/* -------------------------------------------------------------------- */
/*  tileLight buffers allocated by tileCache_Init_4CF5E0 (storage in     */
/*  tileLight.lib, tileLight_globals.c).                                 */
/* -------------------------------------------------------------------- */
extern uint16_t          *tileLight_CNormFreeStack_70400C;
extern int                tileLight_DColBufCount_704010;
extern void              *tileLight_DColBufs_704018[2];
extern int                tileLight_CNormFreeCapacity_704020;
extern struct math_vec3  *tileLight_CNormPool_704024;
extern uint16_t           tileLight_CNormFreeTop_70402C;

#ifdef __cplusplus
}
#endif
