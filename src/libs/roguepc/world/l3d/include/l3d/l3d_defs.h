#pragma once

/**
 * @file l3d_defs.h
 * @brief Level-object definition records shared by the entity modules.
 *
 * Every level object is created from a definition record read out of the
 * level data. The records are layered: all share the 108-byte header, the AI
 * entities extend it with a hit-point cell and a death event (136 bytes),
 * and the entities that follow splines extend that again (160 bytes). Each
 * entity type appends its own tail after the layer it uses.
 *
 * Original: l3d_object_def_header, ai_object_def, ai_spline_object_def
 */

#include <stdint.h>
#include <stddef.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Mission flag/counter gate (12 B): the object exists while the gate passes. */
struct mission_gate
{
    int flagIdx;
    int counterIdx;
    int threshold;
};
_Static_assert(sizeof(struct mission_gate) == 12, "mission_gate must be 12 bytes");

/** Object-config trailer of the definition header (56 B). */
struct l3d_object_cfg
{
    uint16_t eventTriggerNodes[12];          /* +0x00 */
    uint32_t flags;                          /* +0x18 */
    uint32_t _rt_1C;                         /* +0x1C runtime scratch */
    uint32_t maxHitPoints;                   /* +0x20 cached hit points (0x80000000 = not yet loaded) */
    uint32_t ionShieldMax;                   /* +0x24 */
    char    *instanceName;                   /* +0x28 */
    struct mission_gate gate;                /* +0x2C */
};
_Static_assert(sizeof(struct l3d_object_cfg) == 56, "l3d_object_cfg must be 56 bytes");
_Static_assert(offsetof(struct l3d_object_cfg, flags) == 0x18, "l3d_object_cfg.flags at +0x18");
_Static_assert(offsetof(struct l3d_object_cfg, _rt_1C) == 0x1C, "l3d_object_cfg._rt_1C at +0x1C");
_Static_assert(offsetof(struct l3d_object_cfg, maxHitPoints) == 0x20, "l3d_object_cfg.maxHitPoints at +0x20");
_Static_assert(offsetof(struct l3d_object_cfg, ionShieldMax) == 0x24, "l3d_object_cfg.ionShieldMax at +0x24");
_Static_assert(offsetof(struct l3d_object_cfg, instanceName) == 0x28, "l3d_object_cfg.instanceName at +0x28");
_Static_assert(offsetof(struct l3d_object_cfg, gate) == 0x2C, "l3d_object_cfg.gate at +0x2C");

/** Header common to all level-object definitions (108 B). */
struct l3d_object_def_header
{
    uint16_t typeCode;                       /* +0x00 */
    uint8_t  zoneKind;                       /* +0x02 */
    int8_t   _pad_03[3];                     /* +0x03 */
    uint16_t spawnedMsgId;                   /* +0x06 */
    int8_t   _pad_08[4];                     /* +0x08 */
    char    *name;                           /* +0x0C */
    math_vec3 spawnPosition;                 /* +0x10 */
    math_vec3 spawnEulerXYZ;                 /* +0x1C */
    math_vec3 scaleXYZ;                      /* +0x28 */
    struct l3d_object_cfg objCfg;            /* +0x34 */
};
_Static_assert(sizeof(struct l3d_object_def_header) == 108, "l3d_object_def_header must be 108 bytes");
_Static_assert(offsetof(struct l3d_object_def_header, typeCode) == 0x00, "l3d_object_def_header.typeCode at +0x00");
_Static_assert(offsetof(struct l3d_object_def_header, zoneKind) == 0x02, "l3d_object_def_header.zoneKind at +0x02");
_Static_assert(offsetof(struct l3d_object_def_header, spawnedMsgId) == 0x06, "l3d_object_def_header.spawnedMsgId at +0x06");
_Static_assert(offsetof(struct l3d_object_def_header, name) == 0x0C, "l3d_object_def_header.name at +0x0C");
_Static_assert(offsetof(struct l3d_object_def_header, spawnPosition) == 0x10, "l3d_object_def_header.spawnPosition at +0x10");
_Static_assert(offsetof(struct l3d_object_def_header, spawnEulerXYZ) == 0x1C, "l3d_object_def_header.spawnEulerXYZ at +0x1C");
_Static_assert(offsetof(struct l3d_object_def_header, scaleXYZ) == 0x28, "l3d_object_def_header.scaleXYZ at +0x28");
_Static_assert(offsetof(struct l3d_object_def_header, objCfg) == 0x34, "l3d_object_def_header.objCfg at +0x34");

/** Mission-state change applied when an object is destroyed or triggered (24 B). */
struct worldObjects_game_event
{
    int counterAId;
    int counterADelta;
    int flagId;
    int flagValue;
    int counterBId;
    int counterBDelta;
};
_Static_assert(sizeof(struct worldObjects_game_event) == 24, "worldObjects_game_event must be 24 bytes");
_Static_assert(offsetof(struct worldObjects_game_event, flagId) == 0x08, "worldObjects_game_event.flagId at +0x08");
_Static_assert(offsetof(struct worldObjects_game_event, counterBId) == 0x10, "worldObjects_game_event.counterBId at +0x10");

/** Spline-follow tuning of an AI object (16 B). */
struct ai_spline_follow_params
{
    float moveSpeed;                         /* +0x00 */
    float aiSplineParam_a;                   /* +0x04 */
    float aiSplineParam_b;                   /* +0x08 */
    float aiSplineParam_c;                   /* +0x0C */
};
_Static_assert(sizeof(struct ai_spline_follow_params) == 16, "ai_spline_follow_params must be 16 bytes");

/** Timing parameters of an AI behavior callback slot (16 B). */
struct ai_behavior_callback_params
{
    float intervalBase;
    float intervalAfterTrigger;
    float maxCounter;
    float intervalJitterScale;
};
_Static_assert(sizeof(struct ai_behavior_callback_params) == 16, "ai_behavior_callback_params must be 16 bytes");

/** Definition prefix of every AI entity: header, hit-point cell and death event (136 B). */
struct ai_object_def
{
    struct l3d_object_def_header header;     /* +0x00 */
    unsigned int hitPoints;                  /* +0x6C hit points (index 0 on PC) */
    struct worldObjects_game_event deathFx;  /* +0x70 */
};
_Static_assert(sizeof(struct ai_object_def) == 136, "ai_object_def must be 136 bytes");
_Static_assert(offsetof(struct ai_object_def, hitPoints) == 0x6C, "ai_object_def.hitPoints at +0x6C");
_Static_assert(offsetof(struct ai_object_def, deathFx) == 0x70, "ai_object_def.deathFx at +0x70");

/** Definition prefix of the AI entities that follow a spline (160 B). */
struct ai_spline_object_def
{
    struct ai_object_def base;               /* +0x00 */
    unsigned int despawnOffCamera;           /* +0x88 */
    int pathNameOffset;                      /* +0x8C */
    struct ai_spline_follow_params followParams; /* +0x90 */
};
_Static_assert(sizeof(struct ai_spline_object_def) == 160, "ai_spline_object_def must be 160 bytes");
_Static_assert(offsetof(struct ai_spline_object_def, despawnOffCamera) == 0x88, "ai_spline_object_def.despawnOffCamera at +0x88");
_Static_assert(offsetof(struct ai_spline_object_def, pathNameOffset) == 0x8C, "ai_spline_object_def.pathNameOffset at +0x8C");
_Static_assert(offsetof(struct ai_spline_object_def, followParams) == 0x90, "ai_spline_object_def.followParams at +0x90");

/** Target selection of a ground unit (16 B). */
struct ground_target_cfg
{
    int faction;
    int hasSecondaryGroup;
    int primaryTargetCategory;
    int secondaryTargetCategory;
};
_Static_assert(sizeof(struct ground_target_cfg) == 16, "ground_target_cfg must be 16 bytes");

/** Aiming cones of a ground unit's weapons (20 B). */
struct ground_target_cones
{
    float angleDegPrim;
    float rangePrim;
    float trackingSpeed;
    float angleDegSec;
    float rangeSec;
};
_Static_assert(sizeof(struct ground_target_cones) == 20, "ground_target_cones must be 20 bytes");

#ifdef __cplusplus
}
#endif
