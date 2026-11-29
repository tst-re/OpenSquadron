#pragma once

/**
 * @file worldWater_internal.h
 * @brief Module-private state, cross-module struct mirrors and external-callee
 *        declarations for the worldWater.lib translation units.
 *
 * worldWater.lib is the animated-water heightmap subsystem: per-level set-up
 * (cell and grid-word water flags, shoreline composite buffers, the private
 * 4x4 water map), the per-frame sinusoidal water surface with relighting of
 * its four parity slot tiles, the per-tile composite stencil / vertex colours,
 * and the (dormant) animated-texture stepper.
 *
 * The world / tileCache / l3d structures it touches are mirrored here, each
 * with its layout guarded by _Static_assert. Every callee -- l3d, gsys,
 * tileLight -- is declared here and resolves at the final EXE link.
 *
 * Original source file: world_water.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#include "math/types.h"

#include "worldWater/worldWater.h"

#ifdef __cplusplus
extern "C" {
#endif

/* gsys (gsys/log.h): fatal assert report, active in every build configuration. */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/**
 * @brief The binary's _assert(msg, file, line): reports a fatal assert with
 *        the original message text, source file string and line number.
 *        Expands to a single expression statement, so it is safe as the body
 *        of an unbraced if.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ================================================================== */
/*  Heightmap bit constants (mirror of world/world.h; keep identical)  */
/* ================================================================== */

/** @brief Bits of world_HMapCell.flags. Original: world_HMapCellFlags. Mirror of world/world.h; keep identical. */
enum world_HMapCellFlags {
    WORLD_HMAPCELL_SMOOTH    = 0x01,  /**< stencil is filled linearly in quarters between the corners */
    WORLD_HMAPCELL_HALFSTEP  = 0x02,  /**< stencil is filled from midpoints of the even samples */
    WORLD_HMAPCELL_SUBMERGED = 0x08,  /**< cell lies entirely at or below the water surface */
    WORLD_HMAPCELL_SHORELINE = 0x10   /**< cell crosses the water surface */
};

/** @brief Bits of a heightmap grid word (world_hmap.words[]). Original: world_HMapWord. Mirror of world/world.h; keep identical. */
enum world_HMapWord {
    WORLD_HMAPWORD_CELL_INDEX_MASK = 0x1FFF,  /**< index into world_hmap.cells[] */
    WORLD_HMAPWORD_WATER           = 0x2000,  /**< set while loading a shoreline cell; no reader */
    WORLD_HMAPWORD_HALFSTEP        = 0x4000,  /**< grid position uses half-step interpolation */
    WORLD_HMAPWORD_SMOOTH          = 0x8000   /**< grid position uses a smooth cell */
};

/* ================================================================== */
/*  World heightmap struct mirrors (owned by world; read/written here) */
/* ================================================================== */

/**
 * @brief Heightmap cell: texture slot, flags, height bounds and the 5x5
 *        signed stencil. Original: world_HMapCell.
 *
 * The world is Y-down: maxHeight is the smallest stencil value of the cell
 * (its highest point), minHeight the largest (its lowest point). All three
 * height fields are read with movsx (signed).
 */
struct world_HMapCell
{
    uint16_t textureSlot;     /* +0x00 */
    uint8_t  flags;           /* +0x02 enum world_HMapCellFlags */
    int8_t   maxHeight;       /* +0x03 */
    int8_t   minHeight;       /* +0x04 */
    int8_t   stencil[5][5];   /* +0x05 row-major, index = row * 5 + column */
};
_Static_assert(sizeof(struct world_HMapCell) == 30, "world_HMapCell must be 30 bytes");
_Static_assert(offsetof(struct world_HMapCell, flags)     == 0x02, "world_HMapCell.flags must be at +0x02");
_Static_assert(offsetof(struct world_HMapCell, maxHeight) == 0x03, "world_HMapCell.maxHeight must be at +0x03");
_Static_assert(offsetof(struct world_HMapCell, minHeight) == 0x04, "world_HMapCell.minHeight must be at +0x04");
_Static_assert(offsetof(struct world_HMapCell, stencil)   == 0x05, "world_HMapCell.stencil must be at +0x05");

/** @brief Texture-cache entry (textureId / materialId pair). Original: world_HMapTCacheEntry. */
struct world_HMapTCacheEntry
{
    uint16_t textureId;
    uint16_t materialId;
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

struct world_HMapLightEntry;  /* opaque here */

/**
 * @brief The complete 88-byte heightmap descriptor. Original: world_hmap.
 *
 * worldWater_LoadLevel_4D8E50 copies all 88 bytes of the level descriptor
 * into worldWater_State_652E70 and then overrides words / cells / omap /
 * gridWidth / gridHeight, so the private water map is a second descriptor of
 * exactly this type. Mirror of world/world.h; layout guarded.
 */
struct world_hmap
{
    uint16_t                     *words;             /* +0x00 enum world_HMapWord bits */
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
    struct world_HMapLightEntry  *dirLights[4];      /* +0x48 */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, words)        == 0x00, "world_hmap.words must be at +0x00");
_Static_assert(offsetof(struct world_hmap, cells)        == 0x04, "world_hmap.cells must be at +0x04");
_Static_assert(offsetof(struct world_hmap, omap)         == 0x08, "world_hmap.omap must be at +0x08");
_Static_assert(offsetof(struct world_hmap, tcache)       == 0x0C, "world_hmap.tcache must be at +0x0C");
_Static_assert(offsetof(struct world_hmap, vScale)       == 0x10, "world_hmap.vScale must be at +0x10");
_Static_assert(offsetof(struct world_hmap, gridWidth)    == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, gridHeight)   == 0x3A, "world_hmap.gridHeight must be at +0x3A");
_Static_assert(offsetof(struct world_hmap, ambientColor) == 0x3C, "world_hmap.ambientColor must be at +0x3C");
_Static_assert(offsetof(struct world_hmap, dirLights)    == 0x48, "world_hmap.dirLights must be at +0x48");

/** @brief RGBA byte quad. Original: hal_color_rgba. */
struct hal_color_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");
_Static_assert(offsetof(struct hal_color_rgba, a) == 3, "hal_color_rgba.a must be at +3");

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
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetX) == 0x08, "tileCache_TileDrawHeader.offsetX must be at +0x08");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetZ) == 0x0C, "tileCache_TileDrawHeader.offsetZ must be at +0x0C");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, lod)     == 0x10, "tileCache_TileDrawHeader.lod must be at +0x10");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, colorLod) == 0x15, "tileCache_TileDrawHeader.colorLod must be at +0x15");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, morph)   == 0x16, "tileCache_TileDrawHeader.morph must be at +0x16");

/**
 * @brief Tile-cache render tile. Original: tileCache_Tile.
 *
 * worldWater_Tiles_652A50 holds four of these (one per parity slot of the
 * water surface); visible water tiles get heights / cnormSlots / vertexColor
 * from them.
 */
struct tileCache_Tile
{
    uint16_t prev;                          /* +0x00 */
    uint16_t next;                          /* +0x02 */
    int16_t  compChildPrev;                 /* +0x04 */
    uint16_t compChildNext;                 /* +0x06 */
    uint16_t compParentRef;                 /* +0x08 */
    uint16_t cnormSlots[5];                 /* +0x0A */
    int16_t  flags;                         /* +0x14 0x40 pure water, 0x80 partly under water */
    int16_t  slotId;                        /* +0x16 */
    int16_t  tileX;                         /* +0x18 */
    int16_t  tileZ;                         /* +0x1A */
    int16_t  textureSlot;                   /* +0x1C texture-cache slot (0xFFFF = none) */
    uint16_t mapNodeIdx;                    /* +0x1E 0xFFFF = no map node */
    struct tileCache_TileDrawHeader draw;   /* +0x20 */
    int16_t  gridSize;                      /* +0x40 vertices per side (5) */
    int16_t  vertexStep;                    /* +0x42 vertex spacing, 8.8 fixed (128 = 0.5) */
    char    *heights;                       /* +0x44 5x5 signed vertex heights */
    struct hal_color_rgba *colors;          /* +0x48 active vertex-colour array */
    int16_t  materialId;                    /* +0x4C HAL material index */
    int16_t  triSortFlags;                  /* +0x4E triangle sort flags */
    float    cachedHeight;                  /* +0x50 */
    struct hal_color_rgba vertexColor[25];  /* +0x54 per-vertex RGBA, 5x5 */
};
_Static_assert(sizeof(struct tileCache_Tile) == 184, "tileCache_Tile must be 184 bytes");
_Static_assert(offsetof(struct tileCache_Tile, cnormSlots)   == 0x0A, "tileCache_Tile.cnormSlots must be at +0x0A");
_Static_assert(offsetof(struct tileCache_Tile, flags)        == 0x14, "tileCache_Tile.flags must be at +0x14");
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

/* ================================================================== */
/*  l3d record mirrors (owned by l3d; read here)                      */
/* ================================================================== */

/** @brief Generator gate of an l3d object (flag / counter condition). Original: l3d_object_gate. */
struct l3d_object_gate
{
    int flagId;
    int counterId;
    int counterThreshold;
};
_Static_assert(sizeof(struct l3d_object_gate) == 12, "l3d_object_gate must be 12 bytes");

/**
 * @brief The "player_StartPosition" record (l3d object type 1, 0x90 bytes).
 *        Original: l3d_player_start_box.
 *
 * +0x00..+0x5F is the common l3d object header; the player-start type keeps
 * the level's water parameters at +0x60 and the spawn clamp floats at +0x84.
 * worldWater_LoadLevel_4D8E50 reads +0x60..+0x6F.
 */
struct l3d_player_start_box
{
    uint16_t  type;                    /* +0x00 l3d_object_type (1 = player start) */
    uint16_t  kind;                    /* +0x02 */
    uint16_t  index;                   /* +0x04 */
    uint16_t  objectId;                /* +0x06 */
    uint32_t  recordSize;              /* +0x08 */
    char     *name;                    /* +0x0C */
    math_vec3 spawnPosition;           /* +0x10 */
    math_vec3 spawnEulerXYZ;           /* +0x1C */
    math_vec3 scaleXYZ;                /* +0x28 */
    struct l3d_object_gate genGate;    /* +0x34 */
    void     *genSpawnExt;             /* +0x40 */
    uint32_t  _unk44;                  /* +0x44 */
    uint32_t  _unk48;                  /* +0x48 */
    uint32_t  flags;                   /* +0x4C */
    uint32_t  runtimeData;             /* +0x50 */
    uint32_t  aiInitParamCache;        /* +0x54 */
    uint32_t  ionShieldMax;            /* +0x58 */
    char     *instanceName;            /* +0x5C */
    int       waterHeight;             /* +0x60 water level above stencil 127; 0 = no water */
    int       waterWaveAmplitude;      /* +0x64 wave amplitude in stencil units */
    float     waterPhaseRateX;         /* +0x68 X phase rate (phase += pi * rate * dt) */
    float     waterPhaseRateZ;         /* +0x6C Z phase rate */
    int       _reserved_70[5];         /* +0x70 */
    float     spawnYFloor;             /* +0x84 */
    float     spawnYCeiling;           /* +0x88 */
    float     spawnXZMargin;           /* +0x8C */
};
_Static_assert(sizeof(struct l3d_player_start_box) == 0x90, "l3d_player_start_box must be 144 bytes");
_Static_assert(offsetof(struct l3d_player_start_box, genGate)            == 0x34, "l3d_player_start_box.genGate must be at +0x34");
_Static_assert(offsetof(struct l3d_player_start_box, instanceName)       == 0x5C, "l3d_player_start_box.instanceName must be at +0x5C");
_Static_assert(offsetof(struct l3d_player_start_box, waterHeight)        == 0x60, "l3d_player_start_box.waterHeight must be at +0x60");
_Static_assert(offsetof(struct l3d_player_start_box, waterWaveAmplitude) == 0x64, "l3d_player_start_box.waterWaveAmplitude must be at +0x64");
_Static_assert(offsetof(struct l3d_player_start_box, waterPhaseRateX)    == 0x68, "l3d_player_start_box.waterPhaseRateX must be at +0x68");
_Static_assert(offsetof(struct l3d_player_start_box, waterPhaseRateZ)    == 0x6C, "l3d_player_start_box.waterPhaseRateZ must be at +0x6C");
_Static_assert(offsetof(struct l3d_player_start_box, _reserved_70)       == 0x70, "l3d_player_start_box._reserved_70 must be at +0x70");
_Static_assert(offsetof(struct l3d_player_start_box, spawnYFloor)        == 0x84, "l3d_player_start_box.spawnYFloor must be at +0x84");
_Static_assert(offsetof(struct l3d_player_start_box, spawnXZMargin)      == 0x8C, "l3d_player_start_box.spawnXZMargin must be at +0x8C");

/* ================================================================== */
/*  worldWater-owned struct mirrors                                    */
/* ================================================================== */

/**
 * @brief Animated water heights (double-buffered) and the per-frame X sine
 *        samples. Original: worldWater_VertexScratch.
 *
 * cells[half][slot] are the four parity-slot cells (slot = (x & 1) +
 * 2 * (z & 1)) of buffer half 0 / 1; only their stencils are written. The
 * private water map points its cells at cells[FrameToggle].
 */
struct worldWater_VertexScratch
{
    struct world_HMapCell cells[2][4];  /* +0x000 */
    float    sinLookup[8];              /* +0x0F0 sin(phaseX + k * pi/4) */
};
_Static_assert(sizeof(struct worldWater_VertexScratch) == 272, "worldWater_VertexScratch must be 272 bytes");
_Static_assert(offsetof(struct worldWater_VertexScratch, sinLookup) == 0xF0, "worldWater_VertexScratch.sinLookup must be at +0xF0");

/** @brief One animated tile-texture sequence. Original: worldWater_AnimatedTexture. */
struct worldWater_AnimatedTexture
{
    struct world_HMapTCacheEntry *animDataPtr;  /* +0x00 12-byte sequence header in the tcache blob */
    uint16_t firstFrameSlot;                    /* +0x04 tcache index of the first frame entry */
    uint16_t frameCount;                        /* +0x06 */
    uint16_t tcacheIndex;                       /* +0x08 tcache slot that is animated */
    uint16_t field0A;                           /* +0x0A */
    float    phase;                             /* +0x0C frame position (never wrapped) */
    float    rate;                              /* +0x10 frames per time unit */
};
_Static_assert(sizeof(struct worldWater_AnimatedTexture) == 20, "worldWater_AnimatedTexture must be 20 bytes");
_Static_assert(offsetof(struct worldWater_AnimatedTexture, firstFrameSlot) == 0x04, "worldWater_AnimatedTexture.firstFrameSlot must be at +0x04");
_Static_assert(offsetof(struct worldWater_AnimatedTexture, frameCount)     == 0x06, "worldWater_AnimatedTexture.frameCount must be at +0x06");
_Static_assert(offsetof(struct worldWater_AnimatedTexture, tcacheIndex)    == 0x08, "worldWater_AnimatedTexture.tcacheIndex must be at +0x08");
_Static_assert(offsetof(struct worldWater_AnimatedTexture, phase)          == 0x0C, "worldWater_AnimatedTexture.phase must be at +0x0C");
_Static_assert(offsetof(struct worldWater_AnimatedTexture, rate)           == 0x10, "worldWater_AnimatedTexture.rate must be at +0x10");

/* ================================================================== */
/*  worldWater-owned data globals (worldWater_globals.c)              */
/* ================================================================== */

extern uint16_t worldWater_TileLookup_6528E8[16];
extern struct worldWater_AnimatedTexture worldWater_AnimatedTextures_652908[16];
extern float    worldWater_WaveAmplitude_652A48;
extern float    worldWater_PhaseZ_652A4C;
extern struct tileCache_Tile worldWater_Tiles_652A50[4];
extern float    worldWater_PhaseX_652D30;
extern uint8_t  worldWater_HasWater_652D34;
extern int      worldWater_MixedTileCount_652D38;
extern uint8_t  worldWater_FrameToggle_652D3C;
extern float    worldWater_PhaseRateX_652D40;
extern float    worldWater_PhaseRateZ_652D44;
extern struct worldWater_VertexScratch worldWater_VertexScratch_652D48;
extern char    *worldWater_HmapBuffer_652E58[2];
extern uint8_t  worldWater_AnimatedTextureOrder_652E60[16];
extern struct world_hmap worldWater_State_652E70;
extern int      worldWater_AnimatedTextureCount_652EC8;
extern int      worldWater_MixedTileCountPeak_652ECC;

/* worldWater-owned source-path / condition-message constants. */
extern char PLAYER_STARTPOSITION_602A18[];
extern char WORLD_WATER_C_602A30[52];
extern char HMAP_BUFFER_T_0_NEQ_NULL_602A64[28];
extern char WORLD_WATER_C_602A80[52];
extern char HMAP_BUFFER_T_1_NEQ_NULL_602AB4[28];

/* ================================================================== */
/*  Cross-module data globals (owned by world; final EXE link)        */
/* ================================================================== */

extern int      world_WaterLevelThreshold_703DC0;
extern float    world_WaterToleranceHeight_703DC8;
extern struct world_hmap world_hmap_703FA0;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* l3d / gsys */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);

/* tileLight */
void __cdecl tileLight_CalcCornerNormals_4D0920(struct tileCache_Tile *tile, struct world_hmap *hmap);
void __cdecl tileLight_CalcMidNormals_4D0EBA(struct tileCache_Tile *tile, struct world_hmap *hmap);
void __cdecl tileLight_CalcFullNormals_4D139E(struct tileCache_Tile *tile, struct world_hmap *hmap);
void __cdecl tileLight_FinalizeTileLighting_4D1D3B(struct tileCache_Tile *tile);

#ifdef __cplusplus
}
#endif
