#pragma once

/**
 * @file tileLight_internal.h
 * @brief Module-private state, cross-module struct mirrors and external
 *        callee declarations for the tileLight.lib translation units.
 *
 * tileLight.lib builds the per-tile heightmap vertex normals at three
 * lighting LOD levels, shades the tile vertices from the static heightmap
 * lights and the dynamic lights, and bins dynamic lights into the world
 * heightmap's per-cell map-node chains. It owns the CNorm normal pool and the
 * dynamic vertex-colour buffer globals (defined in tileLight_globals.c).
 *
 * tileLight is a LOW-layer module. Every callee is either a C runtime
 * function or an @c extern symbol owned by a same/higher-layer module (world
 * / tileCache / worldWater / message / gsys) that resolves at the final EXE
 * link. No outgoing ProjectReference is carried: world calls tileLight, so a
 * world reference would invert the graph. The cross-module structs are
 * therefore mirrored here, each with its layout guarded by _Static_assert.
 *
 * None of this is part of the public API; keep it out of include/tileLight/.
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#include "tileLight/tileLight.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief 3-float vector. Original: math_vec3. */
struct math_vec3
{
    float x;
    float y;
    float z;
};
_Static_assert(sizeof(struct math_vec3) == 12, "math_vec3 must be 12 bytes");

/** @brief RGBA byte quad. Original: hal_color_rgba. */
struct hal_color_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");
_Static_assert(offsetof(struct hal_color_rgba, g) == 1, "hal_color_rgba.g must be at +1");
_Static_assert(offsetof(struct hal_color_rgba, b) == 2, "hal_color_rgba.b must be at +2");
_Static_assert(offsetof(struct hal_color_rgba, a) == 3, "hal_color_rgba.a must be at +3");

/** @brief RGB float triple (0..255 per channel). Original: world_RGBColor. */
struct world_RGBColor
{
    float r;
    float g;
    float b;
};
_Static_assert(sizeof(struct world_RGBColor) == 12, "world_RGBColor must be 12 bytes");

/**
 * @brief Map-node pool element (world_MapNode_703F8C). Owned by world.lib;
 *        chained here by index.
 */
struct map_node
{
    uint16_t prevIndex;  /* +0x00 */
    uint16_t nextIndex;  /* +0x02 */
    uint16_t kind;       /* +0x04 0 tileCache_Tile, 1 tileLight_LightVars, 2 world_HMapLightEntry, 3 l3d grid object */
    uint16_t cellIndex;  /* +0x06 grid cell index, truncated to 16 bits */
    void    *value;      /* +0x08 */
};
_Static_assert(sizeof(struct map_node) == 12, "map_node must be 12 bytes");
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

/** @brief One heightmap cell (30-byte micro stencil). Original: world_HMapCell. */
struct world_HMapCell
{
    uint16_t textureSlot;   /* +0x00 */
    uint8_t  flags;         /* +0x02 */
    int8_t   maxHeight;     /* +0x03 */
    int8_t   minHeight;     /* +0x04 */
    int8_t   stencil[5][5]; /* +0x05 5x5 vertex heights, row * 5 + col */
};
_Static_assert(sizeof(struct world_HMapCell) == 30, "world_HMapCell must be 30 bytes");
_Static_assert(offsetof(struct world_HMapCell, maxHeight) == 0x03, "world_HMapCell.maxHeight must be at +0x03");
_Static_assert(offsetof(struct world_HMapCell, minHeight) == 0x04, "world_HMapCell.minHeight must be at +0x04");
_Static_assert(offsetof(struct world_HMapCell, stencil)   == 0x05, "world_HMapCell.stencil must be at +0x05");

/** @brief Per-cell texture/material id pair. Original: world_HMapTCacheEntry. */
struct world_HMapTCacheEntry
{
    uint16_t textureId;
    uint16_t materialId;
};
_Static_assert(sizeof(struct world_HMapTCacheEntry) == 4, "world_HMapTCacheEntry must be 4 bytes");

/**
 * @brief One heightmap light record (HMP light entry). Original:
 *        world_HMapLightEntry. Also the first 0x20 bytes of a dynamic light
 *        (tileLight_LightVars::light).
 */
struct world_HMapLightEntry
{
    struct world_RGBColor color;    /* +0x00 rgb, 0..255 as floats */
    uint8_t  type;                  /* +0x0C 1 = point light */
    uint8_t  flipFlags;             /* +0x0D */
    uint8_t  coverageFlag;          /* +0x0E non-zero: square XZ footprint */
    uint8_t  pad0F;                 /* +0x0F */
    struct math_vec3 vec;           /* +0x10 position (grid units) or sun direction */
    float    radius;                /* +0x1C grid units */
};
_Static_assert(sizeof(struct world_HMapLightEntry) == 32, "world_HMapLightEntry must be 32 bytes");
_Static_assert(offsetof(struct world_HMapLightEntry, type)         == 0x0C, "world_HMapLightEntry.type must be at +0x0C");
_Static_assert(offsetof(struct world_HMapLightEntry, coverageFlag) == 0x0E, "world_HMapLightEntry.coverageFlag must be at +0x0E");
_Static_assert(offsetof(struct world_HMapLightEntry, vec)          == 0x10, "world_HMapLightEntry.vec must be at +0x10");
_Static_assert(offsetof(struct world_HMapLightEntry, radius)       == 0x1C, "world_HMapLightEntry.radius must be at +0x1C");

/**
 * @brief The 88-byte heightmap descriptor. Original: world_hmap.
 *
 * Two instances exist: the terrain heightmap world_hmap_703FA0 and
 * worldWater's synthetic 4x4 water descriptor worldWater_State_652E70 (words
 * = 16-entry water tile lookup, cells = the animated water vertex buffer,
 * gridWidth = gridHeight = 4). The three normal builders read words, cells,
 * vScale, gridWidth and gridHeight off their descriptor parameter. Mirror of
 * world/world.h's canonical definition.
 */
struct world_hmap
{
    uint16_t                     *words;             /* +0x00 */
    struct world_HMapCell        *cells;             /* +0x04 */
    uint16_t                     *omap;              /* +0x08 */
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
    struct world_HMapLightEntry  *dirLights[4];      /* +0x48 [0] = the sun */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, vScale)        == 0x10, "world_hmap.vScale must be at +0x10");
_Static_assert(offsetof(struct world_hmap, originXCached) == 0x14, "world_hmap.originXCached must be at +0x14");
_Static_assert(offsetof(struct world_hmap, vBias)         == 0x18, "world_hmap.vBias must be at +0x18");
_Static_assert(offsetof(struct world_hmap, originZCached) == 0x1C, "world_hmap.originZCached must be at +0x1C");
_Static_assert(offsetof(struct world_hmap, gridWidth)     == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, gridHeight)    == 0x3A, "world_hmap.gridHeight must be at +0x3A");
_Static_assert(offsetof(struct world_hmap, ambientColor)  == 0x3C, "world_hmap.ambientColor must be at +0x3C");
_Static_assert(offsetof(struct world_hmap, dirLights)     == 0x48, "world_hmap.dirLights must be at +0x48");

/** @brief Render header at tileCache_Tile + 0x20 (32 B). Original: tileCache_TileDrawHeader. */
struct tileCache_TileDrawHeader
{
    struct tileCache_TileDrawHeader *next;  /* +0x00 nearer tile's header */
    struct tileCache_TileDrawHeader *prev;  /* +0x04 farther tile's header */
    int16_t  offsetX;                       /* +0x08 */
    int16_t  offsetY;                       /* +0x0A */
    int16_t  offsetZ;                       /* +0x0C */
    int16_t  reserved0E;                    /* +0x0E */
    uint8_t  lod[5];                        /* +0x10 centre, -X, +X, -Z, +Z */
    uint8_t  colorLod;                      /* +0x15 vertex-colour LOD */
    int16_t  morph[5];                      /* +0x16 centre, -X, +X, -Z, +Z */
};
_Static_assert(sizeof(struct tileCache_TileDrawHeader) == 0x20, "tileCache_TileDrawHeader must be 32 bytes");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetX)  == 0x08, "tileCache_TileDrawHeader.offsetX must be at +0x08");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetZ)  == 0x0C, "tileCache_TileDrawHeader.offsetZ must be at +0x0C");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, lod)      == 0x10, "tileCache_TileDrawHeader.lod must be at +0x10");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, colorLod) == 0x15, "tileCache_TileDrawHeader.colorLod must be at +0x15");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, morph)    == 0x16, "tileCache_TileDrawHeader.morph must be at +0x16");

/**
 * @brief Cached heightmap tile record. Original: tileCache_Tile.
 *
 * flags & 3 is the lighting LOD state: 3 = no normals, 2 = corner normals,
 * 1 = + midpoint normals, 0 = all 25 normals. flags & 0x20 = composite
 * child, 0x40 = water, 0x80 = partly under water.
 * cnormSlots[k] = index of a 5 x math_vec3 block in tileLight_CNormPool_704024
 * (0 = not allocated): 0 = corners (0,0) (4,0) (0,4) (4,4) + [4] = (3,4);
 * 1 = (2,0) (0,2) (2,2) (4,2) (2,4); 2 = row 1; 3 = row 3;
 * 4 = (1,0) (3,0) (1,2) (3,2) (1,4).
 */
struct tileCache_Tile
{
    uint16_t prev;                          /* +0x00 */
    uint16_t next;                          /* +0x02 */
    int16_t  compChildPrev;                 /* +0x04 */
    uint16_t compChildNext;                 /* +0x06 */
    uint16_t compParentRef;                 /* +0x08 */
    uint16_t cnormSlots[5];                 /* +0x0A */
    int16_t  flags;                         /* +0x14 */
    int16_t  slotId;                        /* +0x16 */
    int16_t  tileX;                         /* +0x18 */
    int16_t  tileZ;                         /* +0x1A */
    int16_t  textureSlot;                   /* +0x1C texture-cache slot (0xFFFF = none) */
    uint16_t mapNodeIdx;                    /* +0x1E this tile's map node */
    struct tileCache_TileDrawHeader draw;   /* +0x20 */
    int16_t  gridSize;                      /* +0x40 vertices per side (5) */
    int16_t  vertexStep;                    /* +0x42 vertex spacing, 8.8 fixed (128 = 0.5) */
    int8_t  *heights;                       /* +0x44 5x5 signed vertex heights */
    struct hal_color_rgba *colors;          /* +0x48 active vertex-colour array */
    int16_t  materialId;                    /* +0x4C HAL material index */
    int16_t  triSortFlags;                  /* +0x4E triangle sort flags */
    float    cachedHeight;                  /* +0x50 */
    struct hal_color_rgba vertexColor[25];  /* +0x54 per-vertex RGBA, 5x5 */
};
_Static_assert(sizeof(struct tileCache_Tile) == 184, "tileCache_Tile must be 184 bytes");
_Static_assert(offsetof(struct tileCache_Tile, compParentRef) == 0x08, "tileCache_Tile.compParentRef must be at +0x08");
_Static_assert(offsetof(struct tileCache_Tile, cnormSlots)   == 0x0A, "tileCache_Tile.cnormSlots must be at +0x0A");
_Static_assert(offsetof(struct tileCache_Tile, flags)        == 0x14, "tileCache_Tile.flags must be at +0x14");
_Static_assert(offsetof(struct tileCache_Tile, slotId)       == 0x16, "tileCache_Tile.slotId must be at +0x16");
_Static_assert(offsetof(struct tileCache_Tile, tileX)        == 0x18, "tileCache_Tile.tileX must be at +0x18");
_Static_assert(offsetof(struct tileCache_Tile, tileZ)        == 0x1A, "tileCache_Tile.tileZ must be at +0x1A");
_Static_assert(offsetof(struct tileCache_Tile, textureSlot)  == 0x1C, "tileCache_Tile.textureSlot must be at +0x1C");
_Static_assert(offsetof(struct tileCache_Tile, mapNodeIdx)   == 0x1E, "tileCache_Tile.mapNodeIdx must be at +0x1E");
_Static_assert(offsetof(struct tileCache_Tile, draw)         == 0x20, "tileCache_Tile.draw must be at +0x20");
_Static_assert(offsetof(struct tileCache_Tile, gridSize)     == 0x40, "tileCache_Tile.gridSize must be at +0x40");
_Static_assert(offsetof(struct tileCache_Tile, vertexStep)   == 0x42, "tileCache_Tile.vertexStep must be at +0x42");
_Static_assert(offsetof(struct tileCache_Tile, heights)      == 0x44, "tileCache_Tile.heights must be at +0x44");
_Static_assert(offsetof(struct tileCache_Tile, colors)       == 0x48, "tileCache_Tile.colors must be at +0x48");
_Static_assert(offsetof(struct tileCache_Tile, materialId)   == 0x4C, "tileCache_Tile.materialId must be at +0x4C");
_Static_assert(offsetof(struct tileCache_Tile, triSortFlags) == 0x4E, "tileCache_Tile.triSortFlags must be at +0x4E");
_Static_assert(offsetof(struct tileCache_Tile, cachedHeight) == 0x50, "tileCache_Tile.cachedHeight must be at +0x50");
_Static_assert(offsetof(struct tileCache_Tile, vertexColor)  == 0x54, "tileCache_Tile.vertexColor must be at +0x54");

/**
 * @brief Message object header (only the fields tileLight touches).
 *        Original: message_object.
 */
struct message_object
{
    int   (__cdecl *callback)(struct message_object *, uint16_t, void *);
    void *vars;                 /* +0x04 */
    struct math_vec3 *positionPtr;
    void *target;
    void *aiVars;
    uint16_t flagWord;          /* +0x14 */
    uint16_t Id;                /* +0x16 */
    uint8_t  omemSlotIdx;
    uint8_t  priority;
    uint8_t  dispatchDepth;
    uint8_t  nodeCount;
    uint16_t nodeIds[16];
};
_Static_assert(sizeof(struct message_object) == 60, "message_object must be 60 bytes");
_Static_assert(offsetof(struct message_object, vars)     == 0x04, "message_object.vars must be at +0x04");
_Static_assert(offsetof(struct message_object, flagWord) == 0x14, "message_object.flagWord must be at +0x14");
_Static_assert(offsetof(struct message_object, Id)       == 0x16, "message_object.Id must be at +0x16");

/* ================================================================== */
/*  Module structs and flags                                          */
/* ================================================================== */

/** @brief tileLight_LightVars::stateFlags bits. Original: tileLight_StateFlags. */
#define TILELIGHT_STATE_REBIN          0x1u      /* re-bin into the grid on the next TICK */
#define TILELIGHT_STATE_ANIMATING      0x100u    /* colour cycles through the palette */
#define TILELIGHT_STATE_ONESHOT        0x200u    /* destroy at animEnd instead of wrapping */
#define TILELIGHT_STATE_UNINITIALIZED  0x10000u  /* INIT without a payload */

/** @brief tileLight_SpawnInit::updateFlags bits (u16). Original: tileLight_UpdateFlags. */
#define TILELIGHT_UPDATE_POSITION  0x1u
#define TILELIGHT_UPDATE_COLOR     0x2u
#define TILELIGHT_UPDATE_PALETTE   0x100u
#define TILELIGHT_UPDATE_ONESHOT   0x200u

/**
 * @brief Per-light state of a dynamic terrain light (message_object::vars,
 *        DLIGHT_VARS in the original assert text). Original:
 *        tileLight_LightVars.
 *
 * The leading world_HMapLightEntry gives a dynamic light the layout of a
 * static heightmap light (colour, type = 1, coverageFlag = 0, position and
 * radius in grid units).
 */
struct tileLight_LightVars
{
    struct world_HMapLightEntry light;  /* +0x00 */
    uint16_t mapNodeIdx[64];            /* +0x20 bound map nodes, 0xFFFF-terminated when < 64 */
    uint32_t stateFlags;                /* +0xA0 TILELIGHT_STATE_* */
    struct hal_color_rgba *palette;     /* +0xA4 */
    uint8_t  animStart;                 /* +0xA8 */
    uint8_t  animEnd;                   /* +0xA9 */
    uint8_t  padAA[2];                  /* +0xAA */
    float    animTimeScale;             /* +0xAC */
    float    animTimeAccum;             /* +0xB0 palette cursor */
};
_Static_assert(sizeof(struct tileLight_LightVars) == 0xB4, "tileLight_LightVars must be 180 bytes");
_Static_assert(offsetof(struct tileLight_LightVars, light)         == 0x00, "tileLight_LightVars.light must be at +0x00");
_Static_assert(offsetof(struct tileLight_LightVars, mapNodeIdx)    == 0x20, "tileLight_LightVars.mapNodeIdx must be at +0x20");
_Static_assert(offsetof(struct tileLight_LightVars, stateFlags)    == 0xA0, "tileLight_LightVars.stateFlags must be at +0xA0");
_Static_assert(offsetof(struct tileLight_LightVars, palette)       == 0xA4, "tileLight_LightVars.palette must be at +0xA4");
_Static_assert(offsetof(struct tileLight_LightVars, animStart)     == 0xA8, "tileLight_LightVars.animStart must be at +0xA8");
_Static_assert(offsetof(struct tileLight_LightVars, animEnd)       == 0xA9, "tileLight_LightVars.animEnd must be at +0xA9");
_Static_assert(offsetof(struct tileLight_LightVars, padAA)         == 0xAA, "tileLight_LightVars.padAA must be at +0xAA");
_Static_assert(offsetof(struct tileLight_LightVars, animTimeScale) == 0xAC, "tileLight_LightVars.animTimeScale must be at +0xAC");
_Static_assert(offsetof(struct tileLight_LightVars, animTimeAccum) == 0xB0, "tileLight_LightVars.animTimeAccum must be at +0xB0");

/**
 * @brief MSG_EVENT_INIT / MSG_EVENT_PRIVATE payload of a dynamic light
 *        (32 bytes). Original: tileLight_SpawnInit.
 */
struct tileLight_SpawnInit
{
    struct math_vec3 position;          /* +0x00 world units */
    float    radius;                    /* +0x0C world units */
    uint16_t updateFlags;               /* +0x10 TILELIGHT_UPDATE_* */
    uint16_t pad12;                     /* +0x12 */
    struct hal_color_rgba *palette;     /* +0x14 */
    uint8_t  animFrameStart;            /* +0x18 */
    uint8_t  animFrameEnd;              /* +0x19 */
    uint16_t pad1A;                     /* +0x1A */
    float    animSpeed;                 /* +0x1C */
};
_Static_assert(sizeof(struct tileLight_SpawnInit) == 0x20, "tileLight_SpawnInit must be 32 bytes");
_Static_assert(offsetof(struct tileLight_SpawnInit, radius)         == 0x0C, "tileLight_SpawnInit.radius must be at +0x0C");
_Static_assert(offsetof(struct tileLight_SpawnInit, updateFlags)    == 0x10, "tileLight_SpawnInit.updateFlags must be at +0x10");
_Static_assert(offsetof(struct tileLight_SpawnInit, pad12)          == 0x12, "tileLight_SpawnInit.pad12 must be at +0x12");
_Static_assert(offsetof(struct tileLight_SpawnInit, palette)        == 0x14, "tileLight_SpawnInit.palette must be at +0x14");
_Static_assert(offsetof(struct tileLight_SpawnInit, animFrameStart) == 0x18, "tileLight_SpawnInit.animFrameStart must be at +0x18");
_Static_assert(offsetof(struct tileLight_SpawnInit, animFrameEnd)   == 0x19, "tileLight_SpawnInit.animFrameEnd must be at +0x19");
_Static_assert(offsetof(struct tileLight_SpawnInit, pad1A)          == 0x1A, "tileLight_SpawnInit.pad1A must be at +0x1A");
_Static_assert(offsetof(struct tileLight_SpawnInit, animSpeed)      == 0x1C, "tileLight_SpawnInit.animSpeed must be at +0x1C");

/* ================================================================== */
/*  Message-event codes (only the ones handled)                       */
/* ================================================================== */

#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_TICK     0x3u
#define MSG_EVENT_PRIVATE  0x1000u

/** @brief message_object::flagWord bit: vars live in a small object-memory slot. */
#define MSG_OMEM_SMALL     0x1u

/* ================================================================== */
/*  Cross-module data globals (link-resolved)                         */
/* ================================================================== */

/* world.lib heightmap state (world owns; tileLight reads and mutates). */
extern struct world_hmap  world_hmap_703FA0;
extern struct map_node   *world_MapNode_703F8C;
extern uint16_t           world_CurrentMapNode_703DCC;

/* tileCache.lib owns the tile pool. */
extern struct tileCache_Tile *tileCache_Pool_704034;

/* Dynamic vertex-colour buffer state: count of free 25-vertex buffers and
 * this frame's buffer (tileLight_DColBufs_704018[frame & 1]). Single storage
 * in world.lib (world_globals.c); both are reset each frame by
 * world_BuildVisibleTileSet_4D5543. */
extern int                    tileLight_DColBufFree_704028;
extern struct hal_color_rgba *tileLight_DColBufCurrent_704030;

/* message.lib group id table (element 27 = tile lights). */
extern uint16_t message_GroupIds_7071A0[32];

/* Assertion string constants (defined in tileLight_globals.c). */
extern char TILE_LIGHT_C_602694[];
extern char SIZEOF_DLIGHT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_6026C8[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* worldWater */
struct hal_color_rgba *__cdecl worldWater_GetTileVertexColors_4D98ED(struct tileCache_Tile *tile);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void     __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* gsys (gsys/log.h) -- fatal assertion report, stands in for the CRT _assert. */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

#ifdef __cplusplus
}
#endif
