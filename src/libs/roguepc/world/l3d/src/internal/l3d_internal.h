#pragma once

/**
 * @file l3d_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims used by the
 *        l3d.lib translation units.
 *
 * l3d.lib is the level-3D geometry module (level-data load, box registry /
 * name hash lookup, spline-node raycast, spatial-hash grid, camera-range
 * visibility culling). It owns the @c l3d_* globals whose definitions live
 * in l3d_state.c.
 *
 * Cross-module globals owned by other modules (world / game / message) are
 * declared @c extern here and resolved at final EXE link. Not-yet-ported
 * callees (world / tileLight / cutscene / sfxHolger) are stubbed in
 * l3d_pending_externs.c while their owning module is unported.
 *
 * None of this is part of the public API; keep it out of include/l3d/.
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include "gsys/log.h"

#include "l3d/l3d.h"

#include "math/types.h"
#include "math/matrix.h"

#include "object/object.h"
#include "object/object_types.h"

#include "message/message.h"

#include "hal/debug_font.h"
#include "gsys/memory.h"
#include "data/data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Truncating double -> long (MSVC @c _ftol semantics).
 *
 * Original: _ftol (RTC runtime helper). Round toward zero,
 * matching the x87 fnstcw/fistp truncation used by the binary.
 */

/**
 * @brief Faithful stand-in for the binary's @c _assert(msg,file,line).
 */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* decompiler word-extraction helpers (lvalue reinterpretation). The Win32
 * SDK defines LOWORD as an rvalue mask; override to the lvalue form the
 * ports need. */
#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)   (*((uint16_t *)&(x)))

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief Global spatial-hash pool node (world module; struct index 853).
 *
 * A doubly-linked freelist node; l3d's grid cells chain these by index.
 * @c kind is the payload discriminator (3 == l3d grid object). Owned by
 * the world module.
 */
struct map_node
{
    uint16_t prevIndex;
    uint16_t nextIndex;
    uint16_t kind;       /* +0x04 0 tileCache_Tile, 1 tileLight light vars, 2 world_HMapLightEntry, 3 l3d grid object */
    uint16_t cellIndex;  /* +0x06 grid cell index, truncated to 16 bits */
    void    *value;
};

/* ================================================================== */
/*  Struct-size guards (binary layout parity)                         */
/* ================================================================== */

_Static_assert(sizeof(struct map_node)        == 12,  "map_node must be 12 bytes");
_Static_assert(offsetof(struct map_node, kind)      == 0x04, "map_node.kind must be at +0x04");
_Static_assert(offsetof(struct map_node, cellIndex) == 0x06, "map_node.cellIndex must be at +0x06");
_Static_assert(offsetof(struct map_node, value)     == 0x08, "map_node.value must be at +0x08");
_Static_assert(sizeof(struct l3d_object_gate) == 12,  "l3d_object_gate must be 12 bytes");
_Static_assert(sizeof(struct l3d_node_effect) == 16,  "l3d_node_effect must be 16 bytes");
_Static_assert(sizeof(struct l3d_LevelData)   == 72,  "l3d_LevelData must be 72 bytes");
_Static_assert(sizeof(struct l3d_routeBox)    == 72,  "l3d_routeBox must be 72 bytes");
_Static_assert(sizeof(struct l3d_object)      == 144, "l3d_object must be 144 bytes");
_Static_assert(sizeof(struct l3d_spline_node) == 104, "l3d_spline_node must be 104 bytes");

/* ================================================================== */
/*  l3d.lib owned globals (definitions in l3d_state.c)                 */
/* ================================================================== */

extern void                  *l3d_NonGridObjects_64C72C;
extern int                    l3d_NonGridObjectCount_64C730;
extern struct l3d_LevelData  *l3d_LevelData_704040;
extern float                  l3d_GridOriginX_704044;
extern float                  l3d_GridOriginZ_704048;
extern float                  l3d_GridMaxX_70404C;
extern float                  l3d_GridMaxZ_704050;
extern int                    l3d_GridWidth_704054;
extern int                    l3d_GridHeight_704058;
extern uint16_t              *l3d_GridCellHeads_70405C;
extern struct math_vec3       l3d_AltCameraPos_704060;
extern uint8_t                l3d_PrecacheModeFlag_7041E0;
extern uint8_t                l3d_CutsceneExtrpFlag_704200;
extern uint32_t               l3d_VisibilityFlags_704D24;

/* ================================================================== */
/*  Assertion / log message string constants (l3d.c rdata)            */
/* ================================================================== */

extern char L3D_C_602130[];
extern char L3D_MAP_NEQ_NULL_60215C[];
extern char L3D_C_60216C[];
extern char PANIC__RUNNING_OUT_OF_MAP_NODES_602108[];
extern char NONGRIDOBJECTS_NEQ_NULL_602198[];
extern char B_TSP_HI_6021C4[];

/* Default-model key strings (l3d.c rdata; l3d.lib owns these copies). */
extern char I_GTU_HI_5EEA34[];
extern char MEGATURRET_5EEA1C[];
extern char B_LRSP_5EE9F8[];
extern char REB_TRANSPORT_5EEA00[];
extern char R_COMBAT_5EEA10[];
extern char R_TUR_HI_5EEA28[];
extern char B_TTU_HI_5EE9EC[];

/* ================================================================== */
/*  Cross-module globals (owning module unported; resolved at link)   */
/* ================================================================== */

/** Cutscene-active flag. Owner: game module. */
extern uint8_t          game_CutsceneActive_7041CF;
/** Active level id (space level == 10). Owner: game module. */
extern int              game_levelId_704264;

/** Global map-node freelist head + pool. Owner: world module. */
extern uint16_t         world_CurrentMapNode_703DCC;
extern struct map_node *world_MapNode_703F8C;

/*
 * World bounding box (level extents). Owner: world module -- but 0x703FA0..
 * 0x703FF7 is ONE 88-byte heightmap descriptor object, defined once in
 * world_globals.c as world_hmap_703FA0. The four extents live at its +0x20 /
 * +0x24 / +0x2C / +0x30, so the legacy names are field aliases, not separate
 * globals. l3d.vcxproj carries no world include path, so the layout is
 * mirrored here and guarded by the offsets below.
 */
struct world_HMapCell;
struct world_HMapTCacheEntry;

/** @brief RGB float triple. Original: world_RGBColor. */
struct world_RGBColor { float r; float g; float b; };

/** @brief Terrain heightmap descriptor (88 B). Original: world_hmap. */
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
    void                         *lightColorPtrs[4]; /* +0x48 */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, vScale)         == 0x10, "world_hmap.vScale must be at +0x10");
_Static_assert(offsetof(struct world_hmap, gridWidth)      == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, gridHeight)     == 0x3A, "world_hmap.gridHeight must be at +0x3A");
_Static_assert(offsetof(struct world_hmap, ambientColor)   == 0x3C, "world_hmap.ambientColor must be at +0x3C");
_Static_assert(offsetof(struct world_hmap, lightColorPtrs) == 0x48, "world_hmap.lightColorPtrs must be at +0x48");

extern struct world_hmap world_hmap_703FA0;
#define world_WorldOriginX_703FC0 (world_hmap_703FA0.worldOriginX)  /* 0x703FA0 + 0x20 */
#define world_WorldMaxX_703FC4    (world_hmap_703FA0.worldMaxX)     /* 0x703FA0 + 0x24 */
#define world_WorldOriginZ_703FCC (world_hmap_703FA0.worldOriginZ)  /* 0x703FA0 + 0x2C */
#define world_WorldMaxZ_703FD0    (world_hmap_703FA0.worldMaxZ)     /* 0x703FA0 + 0x30 */

/** Model tint color (r is first float of an rgba). Owner: world module. */
extern struct { float r, g, b, a; } world_TintColor_704000;

/** Message group id table. Owner: message module. */
extern uint16_t         message_GroupIds_7071A0[32];

/* ================================================================== */
/*  Landed-sibling callees not surfaced in a public header            */
/* ================================================================== */

/* worldObjects.lib (higher layer -- resolved at final link, no ProjectRef) */
char             __cdecl worldObjects_LoadLevelModels_4C0100(void);
int              __cdecl worldObjects_ClassifyObjectGridPlacement_4C12C3(struct l3d_object *objectPtr);
uint16_t         __cdecl worldObjects_SpawnObject_4C0CB6(struct l3d_object *initData);
int              __cdecl worldObjects_ShouldSpawnObject_4C1435(struct l3d_object *objectPtr);
void             __cdecl worldObjects_ApplySplineNodeEvent_4C17FD(struct l3d_spline_node *splineNode, uint8_t useFirstBlock);

/* radar.lib (higher layer -- resolved at final link, no ProjectRef) */
struct radar_region;
void __cdecl radar_ClearBoxRegistry_477981(void);
void __cdecl radar_RegisterBox_47798F(struct radar_region *box);

/* ================================================================== */
/*  Not-yet-ported callees (stubbed in l3d_pending_externs.c)         */
/* ================================================================== */

/* world module (world_message.c) */
void __cdecl world_MarkRegionHalfStep_4D4E2B(float xMin, float xMax, float zMin, float zMax);
void __cdecl world_MarkRegionSmooth_4D4C90(float xMin, float xMax, float zMin, float zMax);

/* world module */
struct math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);
char             *__cdecl world_GetCraftSplineSlot_4D9D6A(int splineIndex);

/* cutscene module: cutscene/cutscene.h */
#include "cutscene/cutscene.h"

/* sfxHolger module: sfxHolger/sfxHolger.h */
#include "sfxHolger/sfxHolger_types.h"
#include "sfxHolger/sfxHolger.h"

#ifdef __cplusplus
}
#endif
