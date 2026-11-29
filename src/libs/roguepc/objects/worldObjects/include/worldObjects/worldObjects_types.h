/**
 * @file worldObjects_types.h
 * @brief Types owned or mirrored by the worldObjects module: the model-class
 *        and grid-placement codes, the generator spawn-argument record, the
 *        walker texture-animation timer pair, and the view of a destroyable
 *        building definition used to build its message flag word.
 *
 * The level placement records (l3d_object, l3d_spline_node, l3d_node_effect,
 * l3d_object_gate) and the object-type codes (enum l3d_object_type) come from
 * l3d/l3d.h.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "math/types.h"   /* math_vec3 */
#include "l3d/l3d.h"      /* l3d_object, l3d_spline_node, enum l3d_object_type */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Enums                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Model-class index passed to worldObjects_GetModelVariantFlag_46CA90.
 *
 * Only the values used by worldObjects_LoadLevelModels_4C0100 are named.
 */
enum worldObjects_model_class
{
    WOMODELCLASS_ATST             = 0x1,
    WOMODELCLASS_LANDING_PLATFORM = 0x3,
    WOMODELCLASS_TURRET           = 0x4,
};

/** @brief Placement code returned by worldObjects_ClassifyObjectGridPlacement_4C12C3. */
enum worldObjects_grid_placement
{
    WOPLACE_NONE     = 0x0,   /**< not placed */
    WOPLACE_GRID     = 0x1,   /**< inserted into the spatial grid */
    WOPLACE_NON_GRID = 0x2,   /**< kept in the non-grid object list */
};

/* ------------------------------------------------------------------ */
/*  Structs                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Spawn arguments the object generator builds for one clone
 *        (payload of worldObjects_SpawnGeneratedObject_4C1145).
 */
struct objGenerator_spawn
{
    char              *name;
    struct l3d_object *appearObj;
    math_vec3         *spawnPoint;
    struct l3d_object *cloneTemplate;   /**< type selects the handler; objectId receives the new id */
    int               *liveCountPtr;
    int               *spawnCountPtr;
};

/**
 * @brief Texture-animation timer pair of one walker class (storm trooper,
 *        rebel pilot, civilian, blackguard). 0xFFFF = not loaded.
 */
struct stormTrooper_animSet
{
    int16_t runTimerId;
    int16_t shootTimerId;
};

/**
 * @brief View of a destroyable-building definition (gdest_def) reduced to
 *        the field read when its message object is created.
 *
 * The record is the level placement record itself; allegiance overlays
 * l3d_object.dynamicPlacementExt (+0x88).
 */
struct worldObjects_gdest_view
{
    uint8_t headerAndHitPoints[0x88];   /**< l3d_object_def_header + hp[7] */
    int     allegiance;                 /**< 0..3; (3 - allegiance) fills MSG_FACTION_MASK */
};

/* Layout guards against the canonical binary sizes / offsets. */
_Static_assert(sizeof(struct objGenerator_spawn) == 24, "objGenerator_spawn size");
_Static_assert(offsetof(struct objGenerator_spawn, appearObj) == 0x4, "objGenerator_spawn.appearObj off");
_Static_assert(offsetof(struct objGenerator_spawn, cloneTemplate) == 0xC, "objGenerator_spawn.cloneTemplate off");
_Static_assert(sizeof(struct stormTrooper_animSet) == 4, "stormTrooper_animSet size");
_Static_assert(offsetof(struct worldObjects_gdest_view, allegiance) == 0x88, "gdest_def.allegiance off");
_Static_assert(offsetof(struct l3d_object, genGate) == 0x34, "l3d_object.genGate off");
_Static_assert(offsetof(struct l3d_object, genSpawnExt) == 0x40, "l3d_object.genSpawnExt off");
_Static_assert(offsetof(struct l3d_object, gate) == 0x60, "l3d_object.gate off");
_Static_assert(offsetof(struct l3d_object, staticPlacementExt) == 0x6C, "l3d_object.staticPlacementExt off");
_Static_assert(offsetof(struct l3d_object, shieldHardened) == 0x70, "l3d_object.shieldHardened off");
_Static_assert(offsetof(struct l3d_object, dynamicPlacementExt) == 0x88, "l3d_object.dynamicPlacementExt off");
_Static_assert(offsetof(struct l3d_object, wingmanType) == 0x8C, "l3d_object.wingmanType off");
_Static_assert(offsetof(struct l3d_spline_node, gate) == 0x28, "l3d_spline_node.gate off");
_Static_assert(offsetof(struct l3d_spline_node, effects) == 0x38, "l3d_spline_node.effects off");
_Static_assert(offsetof(struct l3d_node_effect, flagValue) == 0xC, "l3d_node_effect.flagValue off");
_Static_assert(sizeof(struct l3d_node_effect) == 16, "l3d_node_effect size");

#ifdef __cplusplus
}
#endif
