#pragma once

/**
 * @file world_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        world.lib translation units.
 *
 * world.lib is the terrain / level-world module (heightmap height + normal
 * queries, DDA raycast against the heightmap, per-frame visible-tile set
 * build + LOD binning, level load / unload, per-craft accessors). It owns
 * every @c world_* global (definitions in world_globals.c).
 *
 * Strictly-lower foundation libs (gsys / math / hal) are declared @c extern
 * here (world.lib carries ProjectReferences to them so they resolve at
 * link); using externs rather than their public headers avoids clashing the
 * decompiler-approximation struct copies world.c was generated against with the
 * real SDK struct definitions. Every other callee (game / viewport /
 * render / tileCache / tileLight / worldWater / sky / message / camera /
 * craft / l3d / craftFx / towCable / glide) is declared @c extern and
 * resolves at the final EXE link; world stays a LOW layer with no outgoing
 * ProjectReference toward them (no graph inversion).
 *
 * None of this is part of the public API; keep it out of include/world/.
 *
 * Original source file: world.c / world_pc.c / world_water.c
 * (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "world/world.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"

#ifdef __cplusplus
extern "C" {
#endif

/* math_vec3, math_pose, math_matrix4x3 (math/types.h) and app_lod_distances
 * (app/lod_distances.h) arrive as typedefs through world/world.h. */
typedef struct world_query_result   world_query_result;
typedef struct world_raycast_result world_raycast_result;
typedef struct world_hmap           world_hmap;
typedef struct world_HMapCell       world_HMapCell;
typedef struct world_HMapBufferHeader world_HMapBufferHeader;
typedef struct world_tile_sort_node world_tile_sort_node;
typedef struct tileCache_Tile       tileCache_Tile;
typedef struct tileCache_TileDrawHeader tileCache_TileDrawHeader;
typedef struct hal_light_node       hal_light_node;
typedef struct hal_scene_view          hal_scene_view;
typedef struct world_PerCraftSlot   world_PerCraftSlot;

/**
 * @brief Fatal-assert reporter (gsys, src/libs/gsys/include/gsys/log.h).
 *
 * Declared here instead of including gsys/log.h, like the other gsys
 * callees below. Logs the message, file and line, then aborts; it is not
 * compiled out in Release.
 */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/**
 * @brief The binary's @c _assert(msg, file, line): report and abort.
 *
 * Has no condition of its own: every call site wraps it in the original's
 * @c if (!cond) test.
 */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* decompiler word-extraction helpers (lvalue reinterpretation). The Win32
 * SDK defines these as rvalue masks; override to the lvalue form the ports
 * need. */
#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)   (*((uint16_t *)&(x)))
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#ifdef LODWORD
#undef LODWORD
#endif
#define LODWORD(x)  (*((uint32_t *)&(x)))
#ifdef HIBYTE
#undef HIBYTE
#endif
#define HIBYTE(x)   (*((uint8_t *)&(x) + 1))

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief Global spatial-hash / map-node freelist node (struct index 853).
 * Owned by world.lib; other modules chain these by index.
 */
struct map_node
{
    uint16_t prevIndex;
    uint16_t nextIndex;
    uint16_t kind;       /* +0x04 0 tileCache_Tile, 1 tileLight light vars, 2 world_HMapLightEntry, 3 l3d grid object */
    uint16_t cellIndex;  /* +0x06 grid cell index, truncated to 16 bits */
    void    *value;
};

/**
 * @brief One heightmap cell (30-byte micro stencil). Original: world_HMapCell.
 *
 * The decompiler types the heights as @c char; the binary reads them with movsx,
 * so they are declared int8_t here to keep the signed semantics independent
 * of the compiler's char signedness (/J).
 */
struct world_HMapCell
{
    uint16_t textureSlot;
    uint8_t  flags;
    int8_t   maxHeight;
    int8_t   minHeight;
    int8_t   stencil[5][5];
};
_Static_assert(offsetof(struct world_HMapCell, flags)     == 0x02, "world_HMapCell.flags must be at +0x02");
_Static_assert(offsetof(struct world_HMapCell, maxHeight) == 0x03, "world_HMapCell.maxHeight must be at +0x03");
_Static_assert(offsetof(struct world_HMapCell, minHeight) == 0x04, "world_HMapCell.minHeight must be at +0x04");
_Static_assert(offsetof(struct world_HMapCell, stencil)   == 0x05, "world_HMapCell.stencil must be at +0x05");

/** @brief Per-cell texture/material id pair. Original: world_HMapTCacheEntry. */
struct world_HMapTCacheEntry
{
    uint16_t textureId;
    uint16_t materialId;
};

/** @brief One HMP-file light record. Original: world_HMapLightEntry. */
struct world_HMapLightEntry
{
    struct world_RGBColor color;
    uint8_t type;
    uint8_t flipFlags;
    uint8_t coverageFlag;
    uint8_t pad0F;
    struct math_vec3 vec;
    float radius;
};
_Static_assert(sizeof(struct world_HMapLightEntry) == 32, "world_HMapLightEntry must be 32 bytes");

/** @brief HMP-file light table header. Original: world_HMapLightTable. */
struct world_HMapLightTable
{
    int lightCount;
    uint8_t ambientRaw[3];
    uint8_t pad07;
    uint8_t tintNormalized[3];
    uint8_t pad0B;
    struct world_HMapLightEntry entries[64];
};
_Static_assert(sizeof(struct world_HMapLightTable) == 2060, "world_HMapLightTable must be 2060 bytes");

/** @brief HMP heightmap file header + trailing word table. Original: world_HMapBufferHeader. */
struct world_HMapBufferHeader
{
    float worldOriginX;
    float vBias;
    float worldOriginZ;
    float unknown0C;
    float vScale;
    float unknown14;
    uint16_t cellCount;
    uint16_t textureCount;
    struct world_HMapCell *cellTable;
    struct world_HMapLightTable *lightTable;
    uint16_t gridWidth;
    uint16_t gridHeight;
    uint16_t wordTable[1];
};
/* No sizeof guard: wordTable is a trailing array modelled as [1], so sizeof
 * exceeds what the decompiler reports -- and what the decompiler reports IS the offset of that
 * member, the record being variable-length. Guard the header extent. */
_Static_assert(offsetof(struct world_HMapBufferHeader, wordTable) == 0x28,
               "world_HMapBufferHeader.wordTable must start at 0x28");
_Static_assert(offsetof(struct world_HMapBufferHeader, unknown0C) == 0x0C,
               "world_HMapBufferHeader.unknown0C must be at +0x0C");
_Static_assert(offsetof(struct world_HMapBufferHeader, vScale) == 0x10,
               "world_HMapBufferHeader.vScale must be at +0x10");
_Static_assert(offsetof(struct world_HMapBufferHeader, unknown14) == 0x14,
               "world_HMapBufferHeader.unknown14 must be at +0x14");
_Static_assert(offsetof(struct world_HMapBufferHeader, cellCount) == 0x18,
               "world_HMapBufferHeader.cellCount must be at +0x18");
_Static_assert(offsetof(struct world_HMapBufferHeader, cellTable) == 0x1C,
               "world_HMapBufferHeader.cellTable must be at +0x1C");
_Static_assert(offsetof(struct world_HMapBufferHeader, gridWidth) == 0x24,
               "world_HMapBufferHeader.gridWidth must be at +0x24");

/**
 * @brief HAL light-list node (88 B). Original: hal_light_node.
 *
 * world_LightList_703DE0 is four of these, chained through next / prev and
 * hung on viewport_States_705000[0].viewCamera.lightList. type 1 =
 * directional (hal_TransformLight_581FF0 transforms worldDir), type 0 =
 * the grey 0.5 slots.
 */
struct hal_light_node
{
    struct hal_light_node *next;   /* +0x00 */
    struct hal_light_node *prev;   /* +0x04 */
    uint8_t  type;                 /* +0x08 */
    char     _pad09[3];            /* +0x09 */
    struct math_vec3 worldPos;     /* +0x0C */
    struct math_vec3 worldDir;     /* +0x18 */
    float    colorR;               /* +0x24 */
    float    colorG;               /* +0x28 */
    float    colorB;               /* +0x2C */
    float    attenRange;           /* +0x30 */
    float    coneAngleDeg;         /* +0x34 */
    struct math_vec3 viewPos;      /* +0x38 */
    struct math_vec3 viewDir;      /* +0x44 */
    float    viewRange;            /* +0x50 */
    float    cosAngle;             /* +0x54 */
};
_Static_assert(sizeof(struct hal_light_node) == 88, "hal_light_node must be 88 bytes");
_Static_assert(offsetof(struct hal_light_node, type)         == 0x08, "hal_light_node.type must be at +0x08");
_Static_assert(offsetof(struct hal_light_node, worldPos)     == 0x0C, "hal_light_node.worldPos must be at +0x0C");
_Static_assert(offsetof(struct hal_light_node, worldDir)     == 0x18, "hal_light_node.worldDir must be at +0x18");
_Static_assert(offsetof(struct hal_light_node, colorR)       == 0x24, "hal_light_node.colorR must be at +0x24");
_Static_assert(offsetof(struct hal_light_node, colorB)       == 0x2C, "hal_light_node.colorB must be at +0x2C");
_Static_assert(offsetof(struct hal_light_node, attenRange)   == 0x30, "hal_light_node.attenRange must be at +0x30");
_Static_assert(offsetof(struct hal_light_node, coneAngleDeg) == 0x34, "hal_light_node.coneAngleDeg must be at +0x34");
_Static_assert(offsetof(struct hal_light_node, viewPos)      == 0x38, "hal_light_node.viewPos must be at +0x38");
_Static_assert(offsetof(struct hal_light_node, viewDir)      == 0x44, "hal_light_node.viewDir must be at +0x44");
_Static_assert(offsetof(struct hal_light_node, viewRange)    == 0x50, "hal_light_node.viewRange must be at +0x50");
_Static_assert(offsetof(struct hal_light_node, cosAngle)     == 0x54, "hal_light_node.cosAngle must be at +0x54");

/** @brief RGBA byte quad. Original: hal_color_rgba. */
struct hal_color_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");

/**
 * @brief Render header embedded in every cached tile at +0x20 (32 B).
 *        Original: tileCache_TileDrawHeader.
 *
 * world_BinTileSpanByLOD_4D6A50 chains the visible tiles through next /
 * prev (far -> near). offsetX / offsetZ are the 8.8 fixed-point tile corner
 * offsets from the render origin written by world_QueryTileSpanInBounds_4D63FF.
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
    uint8_t  lod[5];                        /* +0x10 */
    uint8_t  colorLod;                      /* +0x15 vertex-colour LOD */
    int16_t  morph[5];                      /* +0x16 */
};
_Static_assert(sizeof(struct tileCache_TileDrawHeader) == 0x20, "tileCache_TileDrawHeader must be 32 bytes");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetX) == 0x08, "tileCache_TileDrawHeader.offsetX must be at +0x08");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetY) == 0x0A, "tileCache_TileDrawHeader.offsetY must be at +0x0A");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, offsetZ) == 0x0C, "tileCache_TileDrawHeader.offsetZ must be at +0x0C");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, lod)     == 0x10, "tileCache_TileDrawHeader.lod must be at +0x10");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, colorLod) == 0x15, "tileCache_TileDrawHeader.colorLod must be at +0x15");
_Static_assert(offsetof(struct tileCache_TileDrawHeader, morph)   == 0x16, "tileCache_TileDrawHeader.morph must be at +0x16");

/**
 * @brief One cached terrain tile slot (184 B). Original: tileCache_Tile.
 *        Identical copies: tileCache.h, tileLight_internal.h,
 *        worldWater_internal.h.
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
    uint16_t mapNodeIdx;                    /* +0x1E */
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
_Static_assert(sizeof(struct tileCache_Tile) == 0xB8, "tileCache_Tile must be 184 bytes");
_Static_assert(offsetof(struct tileCache_Tile, flags)        == 0x14, "tileCache_Tile.flags must be at +0x14");
_Static_assert(offsetof(struct tileCache_Tile, draw)         == 0x20, "tileCache_Tile.draw must be at +0x20");
_Static_assert(offsetof(struct tileCache_Tile, gridSize)     == 0x40, "tileCache_Tile.gridSize must be at +0x40");
_Static_assert(offsetof(struct tileCache_Tile, heights)      == 0x44, "tileCache_Tile.heights must be at +0x44");
_Static_assert(offsetof(struct tileCache_Tile, colors)       == 0x48, "tileCache_Tile.colors must be at +0x48");
_Static_assert(offsetof(struct tileCache_Tile, cachedHeight) == 0x50, "tileCache_Tile.cachedHeight must be at +0x50");
_Static_assert(offsetof(struct tileCache_Tile, vertexColor)  == 0x54, "tileCache_Tile.vertexColor must be at +0x54");
_Static_assert(offsetof(struct tileCache_Tile, textureSlot)  == 0x1C, "tileCache_Tile.textureSlot must be at +0x1C");
_Static_assert(offsetof(struct tileCache_Tile, vertexStep)   == 0x42, "tileCache_Tile.vertexStep must be at +0x42");
_Static_assert(offsetof(struct tileCache_Tile, materialId)   == 0x4C, "tileCache_Tile.materialId must be at +0x4C");
_Static_assert(offsetof(struct tileCache_Tile, triSortFlags) == 0x4E, "tileCache_Tile.triSortFlags must be at +0x4E");

/** @brief hal texture format descriptor. Original: hal_texture_format. */
struct hal_texture_format
{
    uint8_t fmtVersion;
    uint8_t alphaMapScaleExp;
    int16_t formatWord;
};

/** @brief hal material descriptor (registration input). Original: hal_material. */
#pragma pack(push, 1)
struct hal_material
{
    int16_t type;           /**< +0x00. */
    uint16_t index;         /**< +0x02. */
    float ambient;          /**< +0x04. */
    float diffuse;          /**< +0x08. */
    float specular;         /**< +0x0C. */
    uint8_t shininess;      /**< +0x10. */
    int16_t field_11;       /**< +0x11: unaligned 2-byte. */
    char field_13;          /**< +0x13. */
    char name[16];          /**< +0x14..+0x23. */
};
#pragma pack(pop)

/** @brief hal texture-info (registration input). Original: hal_tex_info. */
struct hal_tex_info
{
    uint8_t *data;
    void *extraDataPtr1;
    int extraDataPtr2;
    int extraDataPtr3;
    int extraDataPtr4;
    int extraDataPtr5;
    int extraDataPtr6;
    int extraDataPtr7;
    int palette_offset;
    char *name;
    int16_t width;
    int16_t height;
    struct hal_texture_format texture_format;
    uint8_t transparentColorR;
    uint8_t transparentColorG;
    uint8_t transparentColorB;
    uint8_t transparentColorA;
};
_Static_assert(sizeof(struct hal_tex_info) == 52, "hal_tex_info must be 52 bytes");

/* ---- Viewport / camera / craft mirrors (only fields world touches) ---- */

/** @brief Camera runtime record (only @c matrix is accessed here). */
struct camera_state
{
    uint16_t flagWord;
    uint16_t type;
    uint16_t subtype;
    uint16_t pad06;
    int mode;
    int viewport;
    struct math_vec3 pos;
    struct math_vec3 hpr;
    math_matrix4x3 matrix;   /* +0x28 .. +0x58 */
    /* Remainder of camera_state omitted: world only dereferences ->matrix
     * through a camera_state* the viewport slot points at. */

    uint8_t  _guardpad[160];        /* +0x58: opaque remainder to the real 248 B record */
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

#include "hal/view.h"           /* struct hal_scene_view */

/** @brief hal clip-region list. Original: hal_clip_region_list. */
struct hal_clip_region_list
{
    int count;
    void *regions;
};
_Static_assert(sizeof(struct hal_clip_region_list) == 8, "hal_clip_region_list must be 8 bytes");

/** @brief Per-viewport render/view state. Original: viewport_state. */
struct viewport_state
{
    uint8_t activeFlag;
    uint8_t pad01[3];
    struct camera_state *activeCamera;
    struct hal_scene_view viewCamera;
    void *renderListBackground;
    void *renderListSecondary;
    void *renderListCockpit;
    void *renderListHud;
    struct hal_clip_region_list clipRegionList;
    uint8_t field_tail_rest[176];
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

/**
 * @brief Per-viewport player craft slot (672 B). Original: world_PerCraftSlot.
 *        Storage: world_CraftSlots_704D40 (one slot per viewport).
 */
struct world_PerCraftSlot
{
    uint8_t deviceActive;                /* +0x00 */
    uint8_t pad_001;                     /* +0x01 */
    uint16_t playerCraftMsgId;           /* +0x02 */
    struct craft_state cv;               /* +0x04 */
};
_Static_assert(sizeof(struct world_PerCraftSlot) == 672, "world_PerCraftSlot must be 672 bytes");
_Static_assert(offsetof(struct world_PerCraftSlot, playerCraftMsgId) == 0x02,
               "world_PerCraftSlot.playerCraftMsgId must be at +0x02");
_Static_assert(offsetof(struct world_PerCraftSlot, cv) == 0x04,
               "world_PerCraftSlot.cv must be at +0x04");

/* ================================================================== */
/*  Struct-size guards (binary layout parity)                         */
/* ================================================================== */

_Static_assert(sizeof(struct map_node)            == 12,    "map_node must be 12 bytes");
_Static_assert(offsetof(struct map_node, kind)      == 0x04, "map_node.kind must be at +0x04");
_Static_assert(offsetof(struct map_node, cellIndex) == 0x06, "map_node.cellIndex must be at +0x06");
_Static_assert(offsetof(struct map_node, value)     == 0x08, "map_node.value must be at +0x08");
_Static_assert(sizeof(struct world_HMapCell)      == 30,    "world_HMapCell must be 30 bytes");
_Static_assert(sizeof(struct world_HMapTCacheEntry) == 4,   "world_HMapTCacheEntry must be 4 bytes");
_Static_assert(sizeof(struct hal_material)        == 36,    "hal_material must be 36 bytes");
_Static_assert(offsetof(struct hal_material, field_11) == 0x11, "hal_material.field_11 must be at +0x11");
_Static_assert(offsetof(struct hal_material, name) == 0x14, "hal_material.name must be at +0x14");
_Static_assert(sizeof(struct hal_texture_format)  == 4,     "hal_texture_format must be 4 bytes");
_Static_assert(offsetof(struct hal_texture_format, formatWord) == 2,
               "hal_texture_format.formatWord must be at +0x02");
_Static_assert(offsetof(struct camera_state, matrix) == 0x28, "camera_state.matrix must be at +0x28");
/* world_GetCraftSelectedCraftIdx_4D9D56 is `mov eax,[eax*0x2A0 + 0x704FD4]`,
 * i.e. world_CraftSlots_704D40 + 0x294; cv sits at +0x04, so
 * selectedCraftIdx is at cv+0x290 -- matching craft.h. */
_Static_assert(offsetof(struct craft_state, selectedCraftIdx) == 0x290,
               "craft_state.selectedCraftIdx must be at +0x290");
_Static_assert(offsetof(struct craft_state, playerSplineIds) == 0x34,
               "craft_state.playerSplineIds must be at +0x34");
_Static_assert(offsetof(struct craft_state, pose) == 0x04,
               "craft_state.pose must be at +0x04");
_Static_assert(offsetof(struct viewport_state, viewCamera) == 8,
               "viewport_state.viewCamera must be at +8");
_Static_assert(offsetof(struct hal_scene_view, fov) == 0x20,
               "hal_scene_view.fov must be at +0x20");
_Static_assert(offsetof(struct hal_scene_view, matrix) == 0x2C,
               "hal_scene_view.matrix must be at +0x2C");

/* ================================================================== */
/*  Internal (non-public) world.lib function prototypes               */
/* ================================================================== */

void  *__cdecl world_BuildVisibleTileSet_4D5543(math_vec3 *outRenderOrigin, void **outNearChain,
                                                float fovDegrees);
void   __cdecl world_AdvanceTileLightFrame_4D57D2(void);
void   __cdecl world_ComputeFrustumTileBounds_4D57DC(math_vec3 *cornersTile);
void   __cdecl world_RasterizeTriangleToTileMask_4D5B20(math_vec3 *p0, math_vec3 *p1,
                                                        math_vec3 *p2, float quantizeScale);
int    __cdecl world_BuildScanlineLeft_4D616A(math_vec3 *p0, math_vec3 *p1, int scanIdx);
int    __cdecl world_BuildScanlineRight_4D62B4(math_vec3 *p0, math_vec3 *p1, int scanIdx);
world_tile_sort_node *__cdecl world_QueryTileSpanInBounds_4D63FF(math_vec3 *cameraTile,
                                                                 math_vec3 *renderOrigin);
int    __cdecl world_BinTileSpanByLOD_4D6A50(world_tile_sort_node *farthest, void **outNearChain);
void   __cdecl world_BuildCellMicroStencils_4D72E8(void);
float  __cdecl world_RaycastCellTriangles_4CA507(float subX, float rayY, float subZ,
                                                 float dXScaled, float dY, float dZScaled,
                                                 world_HMapCell *cellPtr);

/* ================================================================== */
/*  world.lib owned globals (definitions in world_globals.c)          */
/* ================================================================== */

/* world_LevelMaxTiles_5EDF68, world_FogRange_703DC4,
 * world_FogStartFraction_703F44, world_ClearColor_703F88 and
 * world_NodeId_704260 are declared in world/world.h. */
extern app_lod_distances world_LODDistances_6026F8;
extern float world_ActiveLODScalar_602710;
extern float world_FrustumCornerDist_602714;

/**
 * @brief Sorted visible-tile list node (24 B). Original: world_tile_sort_node.
 *
 * Pool world_SortedPool_703F90 (world_MaxTiles_650740 entries);
 * world_QueryTileSpanInBounds_4D63FF takes one node per visible tile and
 * keeps the list doubly linked, ordered by distSq: @c farther points toward
 * larger distSq (the list head returned by the query is the farthest tile),
 * @c nearer toward smaller. world_BinTileSpanByLOD_4D6A50 consumes the list.
 */
struct world_tile_sort_node {
    struct world_tile_sort_node *farther;  /* +0x00 toward larger distSq */
    struct world_tile_sort_node *nearer;   /* +0x04 toward smaller distSq */
    float                        distSq;   /* +0x08 XZ distance^2, tile units */
    int32_t                      spanX;    /* +0x0C column in the vis span */
    int32_t                      spanZ;    /* +0x10 row in the vis span */
    struct tileCache_Tile       *tile;     /* +0x14 */
};
_Static_assert(sizeof(struct world_tile_sort_node) == 24,
               "world_tile_sort_node must match the 24-byte pool stride");
_Static_assert(offsetof(struct world_tile_sort_node, distSq) == 0x08,
               "world_tile_sort_node.distSq must be at +0x08");
_Static_assert(offsetof(struct world_tile_sort_node, spanX) == 0x0C,
               "world_tile_sort_node.spanX must be at +0x0C");
_Static_assert(offsetof(struct world_tile_sort_node, spanZ) == 0x10,
               "world_tile_sort_node.spanZ must be at +0x10");
_Static_assert(offsetof(struct world_tile_sort_node, tile) == 0x14,
               "world_tile_sort_node.tile must be at +0x14");

extern struct world_tile_sort_node *world_VisTileNodeGrid_64C738[4096];
extern int world_VisTileOriginX_650738;
extern int world_VisTileOriginZ_65073C;
extern uint16_t world_MaxTiles_650740;
extern float world_LODDist0_650744;
extern float world_LODDist1_650748;
extern float world_LODHighHeight_65074C;
extern int16_t world_ScanlineFirstCol_650750[80];
extern float world_LODLowHeight_6507F0;
extern float world_LODVisThreshold_6507F4;
extern int16_t world_ScanlineLastCol_6507F8[80];
/* View pyramid in tile units: [0] = camera, [1..4] = far corners. One
 * contiguous array: world_ComputeFrustumTileBounds_4D57DC walks it as
 * cornersTile[0..4]. */
extern math_vec3 world_FrustumCornersTile_650898[5];
extern int world_VisTileSpanX_6508D4;
extern int world_VisTileSpanZ_6508D8;
extern int8_t world_VisTileHeightMax_6508E0[4096];
extern int8_t world_VisTileHeightMin_6518E0[4096];
extern float world_LODCullDistanceSq_6528E4;

extern int world_WaterLevelThreshold_703DC0;
extern float world_WaterToleranceHeight_703DC8;
/* world_CurrentMapNode_703DCC is public (world.h); the u16 right behind it
 * (0x703DCE, unnamed in the decompiler data) is written by world_AllocMapNodePool_4D8948. */
extern uint16_t world_MapNodeTail_703DCE;
extern struct hal_light_node world_LightList_703DE0[4];
extern struct world_HMapBufferHeader *world_HMapBuffer_703F40;
extern char world_LevelPathPrefix_703F60[40];
extern struct world_tile_sort_node *world_SortedPool_703F90;
/* world_HMapOriginXCached_703FB4 / world_HMapOriginZCached_703FBC /
 * world_AmbientColor_703FDC are fields of world_hmap_703FA0 (one 88-byte
 * object at 0x703FA0); the legacy names are macro aliases in world/world.h. */

/* tileLight dynamic-colour buffer state, defined in world_globals.c and
 * shared with tileLight_ShadeTile_4D3205: free-buffer count and the current
 * frame's buffer, set per frame by world_BuildVisibleTileSet_4D5543. */
extern int tileLight_DColBufFree_704028;
extern uint8_t *tileLight_DColBufCurrent_704030;

/* ================================================================== */
/*  Assertion / log message string constants (world.c rdata)          */
/* ================================================================== */

extern char WV_NEQ_NULL_602744[];
extern char WORLD_PC_C_602718[];
extern char XA_EQ_XB_60277C[];
extern char WORLD_PC_C_602750[];
extern char CODES_NEQ_NULL_6027B4[];
extern char WORLD_C_602788[];
extern char SORTED_POOL_NEQ_NULL_6027FC[];
extern char WORLD_C_6027D0[];
extern char WORLD_MAP_NEQ_NULL_602850[];
extern char WORLD_PC_C_602824[];
extern char WORLD_HMAP_OMAP_NEQ_NULL_602890[];
extern char WORLD_PC_C_602864[];
extern char WORLD_HMAP_TCACHE_NEQ_NULL_6028DC[];
extern char WORLD_PC_C_6028B0[];
extern char MAP_NODES_POOL_NEQ_NULL_60292C[];
extern char WORLD_PC_C_602900[];
extern char MAT_IDS_NUM_NEQ_0XFFFF_602980[];
extern char WORLD_PC_C_602950[];
extern char MAT_IDS_NEQ_NULL_6029C8[];
extern char WORLD_PC_C_602998[];
extern char BUFFER_NEQ_NULL_602A08[];
extern char WORLD_PC_C_6029D8[];

/* ================================================================== */
/*  Cross-module data globals (owning module unported; link-resolved)  */
/* ================================================================== */

extern int      game_levelId_704264;
extern uint8_t  game_CutsceneActive_7041CF;
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern int      game_DataResourceId_7051F0;
extern int      game_ThreadIndex_704FF0;
extern uint32_t render_StateFlags_704FE8;
extern uint32_t render_FrameCounter_704FE4;
extern uint32_t viewport_StateFlags_70512C;
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint8_t  camera_PausedExceptBlend_704FED;

extern int      tileLight_DColBufCount_704010;
extern void    *tileLight_DColBufs_704018[2];

extern struct viewport_state            viewport_States_705000[1];
/* Storage provided by controller.lib (controller_pending_externs.c). */
extern struct world_PerCraftSlot        world_CraftSlots_704D40[1];

/* ================================================================== */
/*  Strictly-lower foundation callees (gsys / math / hal)             */
/*  world.lib carries ProjectReferences to these; resolved at link.    */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);
int   __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path);
int   __stdcall gsys_LoadResource_586E60(int threadId, void *asyncStatus, int resourceIndex,
                                         const char *resourceName, int16_t loadFlags);
char  __stdcall gsys_GetData_587500(int threadId, void *syncStatus, unsigned int handleIndex,
                                    int resourceIndex, int size, void *destBuffer);
char  __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);

/* math */
void __fastcall math_SetIdentity_568550(math_matrix4x3 *m);
void __fastcall math_ScaleMatrix_5685F0(math_matrix4x3 *m, float sx, float sy, float sz);
void __fastcall math_SetScaleMatrix_568670(math_matrix4x3 *m, float sx, float sy, float sz);
void __fastcall math_TranslateMatrix_568580(math_matrix4x3 *m, float dx, float dy, float dz);
void __fastcall math_TransformPoint_568950(math_matrix4x3 *m, math_vec3 *src, math_vec3 *dst);
float __fastcall math_Vec3Normalize_568A80(void *v);
double __fastcall math_Vec3Dot_568B00(math_vec3 *a, void *b);
void __fastcall math_Vec3Cross_568B20(math_vec3 *dst, math_vec3 *a, math_vec3 *b);

/* hal */
char   __fastcall hal_ClearCacheRef_56E960(void *cacheRef);
char   __fastcall hal_SetClearColor_56EA70(char r, char g, char b);
char   __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled);
char   __fastcall hal_SetFog_56E9E0(char r, char g, int b, float fogStart, float fogDensity);
int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material,
                                             struct hal_tex_info *texInfo, char useDefaults);

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* game */
unsigned int __cdecl game_GetLevelWorldDrawFlagsA_46C925(void);
unsigned int __cdecl game_GetLevelWorldDrawFlagsB_46C971(void);
void __cdecl game_GetLevelClearColor_46CA04(struct hal_color_rgba *color);

/* message / sky */
uint16_t __cdecl message_NewObject_46DB96(void *callback, void *initData, int flagWordInit,
                                          uint8_t priority);
void __cdecl message_PingTarget_46D80A(uint16_t msgId, uint16_t eventType, void *data);
int  __cdecl sky_HandleMessage_4CC990(struct message_object *self, uint16_t eventType, void *data);

/* glide / towCable */
char __cdecl glide_sub_573D40(void);
int  __cdecl towCable_IsIdleOrReleased_41E33C(void);

/* tileLight */
int  __cdecl tileLight_LightCoverage2x2_4D2BA7(struct world_HMapLightEntry *coverageEntry, int commitPass);
void __cdecl tileLight_ShadeTile_4D3205(struct tileCache_Tile *tile);

/* tileCache */
struct tileCache_Tile *__cdecl tileCache_LookupOrAcquire_4CF9A6(int tileX, int tileZ, int evictAllowed);
void  __cdecl tileCache_InsertTile_4D01CA(struct tileCache_Tile *tile, float weight);
void  __cdecl tileCache_Init_4CF5E0(int maxTiles);
void  __cdecl tileCache_PreShutdown_4CF9A1(void);
void  __cdecl tileCache_AdvanceAgeBuckets_4D079B(void);
void  __cdecl tileCache_Shutdown_4CF964(void);

/* worldWater */
void __cdecl worldWater_BuildTileStencil_4D9713(struct tileCache_Tile *tile);
void __cdecl worldWater_LoadLevel_4D8E50(world_hmap *hmap, int cellCount);
void __cdecl worldWater_ResetAnimatedTextureCount_4D99BC(unsigned int textureCount);
unsigned int __cdecl worldWater_GetAnimatedTextureFrames_4D9CEB(int index, struct world_HMapTCacheEntry **outFrameTable);

/* l3d */
void *__cdecl l3d_LoadLevelData_4CAB56(const char *path);

#ifdef __cplusplus
}
#endif
