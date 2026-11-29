#pragma once

/**
 * @file tieFighter_internal.h
 * @brief Module-private types, cross-module struct mirrors and external-callee
 *        declarations of the tieFighter.lib translation unit.
 *
 * tieFighter.lib is the AI-controlled TIE-family craft driver: a single
 * message-object handler backing five variants (FIGHTER / INTERCEPTOR /
 * BOMBER / DEFENDER / V_TCC_HI cloud car) plus the per-variant engine
 * loop, impact/fire SFX helpers, the AI attach and primary laser behaviour
 * callbacks, the death-spin integrator, the bomber bomb run and the
 * death-mode classifier.
 *
 * It uses math.lib (rotation build, matrix build, vec3 dot / length /
 * normalize, quaternion build + rotate) via math's public headers +
 * a ProjectReference. Every other callee -- object, aiSys, aiMovement,
 * ai, world, mission, message, snd, sfxImpact, sfxJens, weapons,
 * explosions, worldObjects, l3d, viewport, shadows, gsys, nop -- is declared
 * @c extern here and resolves at the final EXE link.
 *
 * Original source file: TIE_Fighter.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"
#include "ai/ai.h"
#include "aiMovement/aiMovement.h"
#include "aiSys/aiSys.h"
#include "aiSys/aiSys_types.h"
#include "object/object_types.h"
#include "object/entity.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"

#include "tieFighter/tieFighter.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT              0x1u
#define MSG_EVENT_DESTROY           0x2u
#define MSG_EVENT_TICK              0x3u
#define MSG_EVENT_RENDER            0x4u
#define MSG_EVENT_HIT               0x5u
#define MSG_EVENT_INIT_FLOAT        0x8u
#define MSG_EVENT_COMMAND           0x9u
#define MSG_EVENT_COLLISION_SHOVE    0x6u
#define MSG_EVENT_7                  0x7u
#define MSG_EVENT_PROJECTILE_COMMAND 0xAu

/** @brief weapons_ProjectileType values referenced by the fire paths. */
#define WPN_TYPE_LASER_BASIC        0x0
#define WPN_TYPE_LASER_VARIANT_4    0x4
#define WPN_TYPE_BOMB_HEAVY         0x9
#define WPN_TYPE_ION_CANNON         0xC

/** @brief sfxImpact_shock_ring_type: large ring (death cascade). */
#define SHOCK_RING_BIG              0x1

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct raytest_shape_entry;

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief HUD/render context passed on the DRAW event. Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;
    void    *_unused4;
    struct shadows_state **shadowList;
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/** @brief 3D positional audio source (embedded by value). Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    struct snd_3dSource *next;
    struct snd_3dSource *prev;
    uint32_t  flags;
    math_vec3 pos;
    math_vec3 vel;
    float     maxDistance;
    float     volNear;
    float     volFar;
    float     falloffCurve;
    int       voiceId;
    uint32_t  groupKey;
    int16_t   soundId;
    uint16_t  debounceTicks;
    float     fadeInGain;
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(struct snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(struct snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(struct snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/** @brief Projected-shadow state (tieFighter writes fadeHeight/lightSlant). Original: shadows_state. */
struct shadows_state
{
    float    lateralOffset;
    float    axialOffset;
    float    dimX;
    float    dimY;
    float    lightSlant;                /* +0x10 */
    float    fadeHeight;              /* +0x14 */
    uint8_t  tail[0xE0];

    uint8_t  _guardpad[212];        /* +0xF8: opaque remainder to the real 460 B record */
};
_Static_assert(sizeof(struct shadows_state) == 460, "shadows_state must be 460 bytes");
_Static_assert(offsetof(struct shadows_state, lateralOffset) == 0x00, "shadows_state.lateralOffset offset");
_Static_assert(offsetof(struct shadows_state, axialOffset) == 0x04, "shadows_state.axialOffset offset");
_Static_assert(offsetof(struct shadows_state, lightSlant) == 0x10, "shadows_state.lightSlant offset");
_Static_assert(offsetof(struct shadows_state, fadeHeight) == 0x14, "shadows_state.fadeHeight offset");


/**
 * @brief TIE definition record (244 B), read from the level data.
 *
 * The per-difficulty arrays hold one value on PC (index =
 * game_DifficultyIndex_705508). bombCount is only meaningful for the bomber
 * records; the other variants' records end with a list header at +0xE4 that
 * this module never reads. TickSecondaryFire decrements bombCount in place,
 * so the count is shared by every craft spawned from the same record.
 *
 * Original: tieFighter_def
 */
struct tieFighter_def
{
    struct ai_spline_object_def base;        /* +0x00 header, hit points, death event, path, follow params */
    float splineStartProgress;               /* +0xA0 */
    int   roamSkipTerrainRays;               /* +0xA4 non-zero -> roam-zone mode bit 0x40 */
    int   roamSkipObjectRays;                /* +0xA8 non-zero -> roam-zone mode bit 0x80 */
    int   roamAggressiveness;                /* +0xAC */
    float roamMaxTurnDeg;                    /* +0xB0 */
    int   faction;                           /* +0xB4 */
    int   joinsSecondaryAttackGroup;         /* +0xB8 */
    int   primaryTargetCategory;             /* +0xBC */
    float searchAngleDegPrim[1];             /* +0xC0 [difficulty] */
    float searchRangePrim[1];                /* +0xC4 [difficulty] */
    float searchAngleDegSec[1];              /* +0xC8 [difficulty] */
    float searchRangeSec[1];                 /* +0xCC [difficulty] */
    float fireIntervalBase;                  /* +0xD0 */
    float fireIntervalAfterTrigger;          /* +0xD4 */
    float fireMaxCounter;                    /* +0xD8 */
    float fireIntervalJitterScale;           /* +0xDC */
    float laserLockParam[1];                 /* +0xE0 [difficulty] */
    int   bombCount[4];                      /* +0xE4 [difficulty], bomber only */
};
_Static_assert(sizeof(struct tieFighter_def) == 244, "tieFighter_def must be 244 bytes");
_Static_assert(offsetof(struct tieFighter_def, splineStartProgress) == 0xA0, "tieFighter_def.splineStartProgress at +0xA0");
_Static_assert(offsetof(struct tieFighter_def, roamSkipTerrainRays) == 0xA4, "tieFighter_def.roamSkipTerrainRays at +0xA4");
_Static_assert(offsetof(struct tieFighter_def, roamSkipObjectRays) == 0xA8, "tieFighter_def.roamSkipObjectRays at +0xA8");
_Static_assert(offsetof(struct tieFighter_def, roamAggressiveness) == 0xAC, "tieFighter_def.roamAggressiveness at +0xAC");
_Static_assert(offsetof(struct tieFighter_def, roamMaxTurnDeg) == 0xB0, "tieFighter_def.roamMaxTurnDeg at +0xB0");
_Static_assert(offsetof(struct tieFighter_def, faction) == 0xB4, "tieFighter_def.faction at +0xB4");
_Static_assert(offsetof(struct tieFighter_def, joinsSecondaryAttackGroup) == 0xB8, "tieFighter_def.joinsSecondaryAttackGroup at +0xB8");
_Static_assert(offsetof(struct tieFighter_def, primaryTargetCategory) == 0xBC, "tieFighter_def.primaryTargetCategory at +0xBC");
_Static_assert(offsetof(struct tieFighter_def, searchAngleDegPrim) == 0xC0, "tieFighter_def.searchAngleDegPrim at +0xC0");
_Static_assert(offsetof(struct tieFighter_def, searchRangePrim) == 0xC4, "tieFighter_def.searchRangePrim at +0xC4");
_Static_assert(offsetof(struct tieFighter_def, searchAngleDegSec) == 0xC8, "tieFighter_def.searchAngleDegSec at +0xC8");
_Static_assert(offsetof(struct tieFighter_def, searchRangeSec) == 0xCC, "tieFighter_def.searchRangeSec at +0xCC");
_Static_assert(offsetof(struct tieFighter_def, fireIntervalBase) == 0xD0, "tieFighter_def.fireIntervalBase at +0xD0");
_Static_assert(offsetof(struct tieFighter_def, fireIntervalAfterTrigger) == 0xD4, "tieFighter_def.fireIntervalAfterTrigger at +0xD4");
_Static_assert(offsetof(struct tieFighter_def, fireMaxCounter) == 0xD8, "tieFighter_def.fireMaxCounter at +0xD8");
_Static_assert(offsetof(struct tieFighter_def, fireIntervalJitterScale) == 0xDC, "tieFighter_def.fireIntervalJitterScale at +0xDC");
_Static_assert(offsetof(struct tieFighter_def, laserLockParam) == 0xE0, "tieFighter_def.laserLockParam at +0xE0");
_Static_assert(offsetof(struct tieFighter_def, bombCount) == 0xE4, "tieFighter_def.bombCount at +0xE4");

/* ================================================================== */
/*  message_PingTarget_46D80A payload structs                          */
/*  (must live here, not function-local, per project convention).      */
/* ================================================================== */

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (32 bytes).
 *        Original: weapons_ProjectileCommand.
 *
 * command is a sub-opcode: 0 = lock on targetMsgId, 1 = hp *= value,
 * 2 = lifetime = value / speed with mode flags (laser), 3 = maxSpeed = value
 * then hp *= value (missile), 4 = explode-if-miss timeout = value,
 * 5 = mark destroyed, 6 = splash radius = value (bomb). Lock-on reads
 * trackingPeriod, maxActiveTime, lockParam0C (laser: homing turn rate in
 * degrees per 1/30 s; missile: maxSpeed), lockParam10 (laser: lock cone
 * half-angle in degrees; missile: maneuverFactor) and trackingMode.
 * A sender writes only the fields its sub-opcode reads.
 *
 * tieFighter_PrimaryFire_4AFF2D sends command 0 (lock on) to a
 * laser; tieFighter_TickSecondaryFire_4B0520 sends command 6 (splash
 * radius) to a bomb.
 */
struct weapons_ProjectileCommand
{
    int16_t  command;        /* +0x00 */
    uint16_t targetMsgId;    /* +0x02 */
    float    trackingPeriod; /* +0x04 */
    float    maxActiveTime;  /* +0x08 */
    float    lockParam0C;    /* +0x0C */
    float    lockParam10;    /* +0x10 */
    uint8_t  trackingMode;   /* +0x14 */
    uint8_t  pad15[3];       /* +0x15 */
    float    value;          /* +0x18 */
    uint8_t  mode;           /* +0x1C */
    uint8_t  pad1D[3];       /* +0x1D */
};
_Static_assert(sizeof(struct weapons_ProjectileCommand) == 0x20, "weapons_ProjectileCommand must be 32 bytes");
_Static_assert(offsetof(struct weapons_ProjectileCommand, targetMsgId) == 0x02, "targetMsgId @ +0x02");
_Static_assert(offsetof(struct weapons_ProjectileCommand, trackingPeriod) == 0x04, "trackingPeriod @ +0x04");
_Static_assert(offsetof(struct weapons_ProjectileCommand, maxActiveTime) == 0x08, "maxActiveTime @ +0x08");
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam0C) == 0x0C, "lockParam0C @ +0x0C");
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam10) == 0x10, "lockParam10 @ +0x10");
_Static_assert(offsetof(struct weapons_ProjectileCommand, trackingMode) == 0x14, "trackingMode @ +0x14");
_Static_assert(offsetof(struct weapons_ProjectileCommand, value) == 0x18, "value @ +0x18");
_Static_assert(offsetof(struct weapons_ProjectileCommand, mode) == 0x1C, "mode @ +0x1C");

struct world_query_result;

/* ------------------------------------------------------------------ */
/*  tieFighter sub-event payload (case 9 dispatch)                    */
/* ------------------------------------------------------------------ */

/** @brief Fire-arm sub-event payload. Original: tieFighter_subEvent_payload_fireArm. */
struct tieFighter_subEvent_payload_fireArm
{
    int   allegiance;
    float shots;
    float interval;
    float muzzleHint;
    float powerScale;
    float pingArg;
};
_Static_assert(sizeof(struct tieFighter_subEvent_payload_fireArm) == 24, "tieFighter_subEvent_payload_fireArm must be 24 bytes");

/** @brief Hit-relay sub-event payload. Original: tieFighter_subEvent_payload_hitRelay. */
struct tieFighter_subEvent_payload_hitRelay
{
    uint16_t hitMsgId;
    uint16_t attackerMsgId;
};
_Static_assert(sizeof(struct tieFighter_subEvent_payload_hitRelay) == 4, "tieFighter_subEvent_payload_hitRelay must be 4 bytes");

/** @brief Roam-zone sub-event payload. Original: tieFighter_subEvent_payload_roamZone. */
struct tieFighter_subEvent_payload_roamZone
{
    const char *splineName;
};
_Static_assert(sizeof(struct tieFighter_subEvent_payload_roamZone) == 4, "tieFighter_subEvent_payload_roamZone must be 4 bytes");

/** @brief Faction-change sub-event payload. Original: tieFighter_subEvent_payload_factionChange. */
struct tieFighter_subEvent_payload_factionChange
{
    uint32_t faction;
};
_Static_assert(sizeof(struct tieFighter_subEvent_payload_factionChange) == 4, "tieFighter_subEvent_payload_factionChange must be 4 bytes");

/**
 * @brief MSG_EVENT_COMMAND payload (28 B). Original: tieFighter_subEvent_payload.
 *
 * The 24 argument bytes are read through the view selected by @c kind:
 * 0 = tieFighter_subEvent_payload_fireArm, 6 = _hitRelay, 7 = _roamZone,
 * 8 = _factionChange.
 */
struct tieFighter_subEvent_payload
{
    uint8_t args[24];                    /* +0x00 per-kind view */
    uint8_t kind;                        /* +0x18 */
    uint8_t _pad19[3];
};
_Static_assert(sizeof(struct tieFighter_subEvent_payload) == 28, "tieFighter_subEvent_payload must be 28 bytes");
_Static_assert(offsetof(struct tieFighter_subEvent_payload, kind) == 0x18, "tieFighter_subEvent_payload.kind at +0x18");

/** @brief INIT/FLOAT-INIT envelope arguments. Original: tieFighter_init_args. */
struct tieFighter_init_args
{
    const char       *name;
    const void       *appearObj;         /* l3d_object *; only its low kind byte (+2) is read */
    const math_vec3  *position;
    struct tieFighter_def *def;
};
_Static_assert(sizeof(struct tieFighter_init_args) == 16, "tieFighter_init_args must be 16 bytes");

/* ================================================================== */
/*  tieFighter fly-state / variant enums (owned here)                 */
/* ================================================================== */

/** @brief tieFighter fly-state machine. Original: tieFighter_flyState. */
#define TIE_FLY_STATE_INITIAL    0u
#define TIE_FLY_STATE_NORMAL     1u
#define TIE_FLY_STATE_RAMMING    2u
#define TIE_FLY_STATE_EXPLODED   3u
#define TIE_FLY_STATE_SPLASHED   4u
#define TIE_FLY_STATE_DESPAWNING 5u

/** @brief tieFighter variant id. Original: tieFighter_variant. */
#define TIE_VARIANT_FIGHTER      0u
#define TIE_VARIANT_INTERCEPTOR  1u
#define TIE_VARIANT_BOMBER       2u
#define TIE_VARIANT_DEFENDER     3u
#define TIE_VARIANT_V_TCC_HI     4u

/** @brief TIE-family per-craft state (message_object::vars, 192 B). Original: tieFighter_state. */
struct tieFighter_state
{
    struct object_vars_hdr base;         /* +0x00 pose + render instance */
    struct tieFighter_def *def;          /* +0x34 */
    struct aiSys_AiVars *aiVars;         /* +0x38 */
    struct shadows_state *shadow;        /* +0x3C */
    struct snd_3dSource engineSource;    /* +0x40 (68 B) */
    uint16_t pitchWheel14;               /* +0x84 */
    uint8_t  motorLoopActive;            /* +0x86 */
    uint8_t  flyState;                   /* +0x87 (tieFighter_flyState) */
    uint16_t field88;                    /* +0x88 only zeroed */
    uint16_t variantId;                  /* +0x8A (tieFighter_variant) */
    float    drawnScale;                 /* +0x8C */
    uint16_t msgGroups[4];               /* +0x90 */
    math_vec3 ramSpinAxis;               /* +0x98 */
    float    ramSpinSpeed;               /* +0xA4 degrees per tick */
    float    fireTimer;                  /* +0xA8 */
    float    fireInterval;               /* +0xAC */
    float    firePowerScale;             /* +0xB0 */
    float    firePingArg;                /* +0xB4 */
    int16_t  fireShotsLeft;              /* +0xB8 */
    uint8_t  fireArmed;                  /* +0xBA */
    uint8_t  fireMuzzleFromUp;           /* +0xBB */
    uint8_t  wantsDebris;                /* +0xBC */
    int8_t   outOfCameraTimer;           /* +0xBD off-camera tick counter, destroy at > 20 */
    char     _pad_BE[2];
};
_Static_assert(sizeof(struct tieFighter_state) == 192, "tieFighter_state must be 192 bytes");
_Static_assert(offsetof(struct tieFighter_state, def) == 0x34, "tieFighter_state.def at +0x34");
_Static_assert(offsetof(struct tieFighter_state, aiVars) == 0x38, "tieFighter_state.aiVars at +0x38");
_Static_assert(offsetof(struct tieFighter_state, engineSource) == 0x40, "tieFighter_state.engineSource at +0x40");
_Static_assert(offsetof(struct tieFighter_state, pitchWheel14) == 0x84, "tieFighter_state.pitchWheel14 at +0x84");
_Static_assert(offsetof(struct tieFighter_state, field88) == 0x88, "tieFighter_state.field88 at +0x88");
_Static_assert(offsetof(struct tieFighter_state, msgGroups) == 0x90, "tieFighter_state.msgGroups at +0x90");
_Static_assert(offsetof(struct tieFighter_state, ramSpinAxis) == 0x98, "tieFighter_state.ramSpinAxis at +0x98");
_Static_assert(offsetof(struct tieFighter_state, fireTimer) == 0xA8, "tieFighter_state.fireTimer at +0xA8");
_Static_assert(offsetof(struct tieFighter_state, fireShotsLeft) == 0xB8, "tieFighter_state.fireShotsLeft at +0xB8");
_Static_assert(offsetof(struct tieFighter_state, outOfCameraTimer) == 0xBD, "tieFighter_state.outOfCameraTimer at +0xBD");

/* ================================================================== */
/*  tieFighter-owned data globals (tieFighter_globals.c)              */
/* ================================================================== */

extern float     tieFighter_InstMetaBlock_5FF7A0[2];
extern math_vec3 tieFighter_ProjectileScaleUnit_5FF7A8;
extern char      tieFighter_FallbackCraftName_5FF898[2];
extern char      tieFighter_AnchorPreAimSingle_5FF8E0[4];
extern char      tieFighter_AnchorFireSingle_5FF8E4[4];
extern char      tieFighter_AnchorPreAimDualL_5FF8E8[4];
extern char      tieFighter_AnchorPreAimDualR_5FF8EC[4];
extern char      tieFighter_AnchorFireDualL_5FF8F0[4];
extern char      tieFighter_AnchorFireDualR_5FF8F4[4];
extern char      tieFighter_AnchorPreAimHi_5FF8F8[4];
extern char      tieFighter_AnchorFireHi_5FF8FC[4];
extern char      tieFighter_AnchorBomberMuzzle_5FF900[4];

/* Model-name lookup strings (variant dispatch). */
extern char TIE_INTER_5FF824[];
extern char TIE_BOMBER_5FF818[];
extern char TIE_D_5FF830[];
extern char V_TCC_HI_5FF838[];
extern char TIE_FIGHTER_5FF844[];

/* Assertion source-file + condition-message constants. */
extern char TIE_FIGHTER_C_5FF7B4[];
extern char SIZEOF_TIE_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FF7E8[];
extern char TIE_FIGHTER_C_5FF850[];
extern char TIE_INST_NEQ_NULL_5FF884[];
extern char TIE_FIGHTER_C_5FF89C[];
extern char SPLINE_NEQ_NULL_5FF8D0[];

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere;               */
/*  link-resolved at final EXE link).                                 */
/* ================================================================== */

extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;
extern uint16_t message_GroupIds_7071A0[32];
extern float    mission_TieLaserTurnRate_70406C;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
int  __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name,
                                              int itemIdx, math_vec3 *dst, math_matrix4x3 *outMatrix,
                                              int useCallerMatrix);

/* aiSys */

/* aiMovement */

/* ai */
struct message_object;
struct ai_event7_relay_payload;

/* mission */

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void     __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void     __cdecl message_DestroyObject_46E051(uint16_t msgId);
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);

/* l3d */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
int   __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int   __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);

/* world */
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);
int   __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);
math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* weapons / explosions / worldObjects */
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
void     __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
void     __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, uint32_t flagValue, int counterAId,
                                                    int counterADelta, int counterBId, int counterBDelta);

/* sfxImpact */
void     __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                    int pitchRangeDeg, int basePitchDeg, int yawDeg);
void     __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingOrientedTiny_47FF7D(math_vec3 *origin, math_vec3 *upAxis,
                                                             void *colorWord, float peakScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
uint16_t __cdecl sfxImpact_SpawnDebrisFireEmitter_47EFC0(uint16_t targetMsgId, math_pose *baseXform,
                                                         float lifetime, float spawnRate, float scale);

/* sfxJens */
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float spawnRateMul, float gravity);
void     __cdecl sfxJens_SpawnWaterImpact_4830A1(math_vec3 *origin, float baseSize, float peakSize,
                                                 float scaleY, float intensity, float duration);
void     __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
uint16_t __cdecl sfxJens_SpawnSmokePuffEmitter_48351C(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float lifetimeBase, float burstDuration);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
void     __cdecl sfxJens_BuildCameraAlignedRandomVec_484BE7(math_vec3 *outScaled, math_vec3 *outUnitDir,
                                                            float scale, int randRangeDeg, int baseAngleDeg,
                                                            char horizontalMode);

/* snd */
char __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);
int  __fastcall snd_StartLoopSource3D_58AD55(struct snd_3dSource *callerSlot, math_vec3 *position,
                                             math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                             int sourceFlags, int16_t soundId, uint16_t loopFlags,
                                             uint8_t minVol127, uint8_t maxVol127);
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                         float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                         uint8_t minVol127, uint8_t maxVol127);
char __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);
int  __fastcall snd_GetVoiceId_58AE40(struct snd_3dSource *sourceSlot);
int  __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(uint32_t vidHandle, uint16_t pitch14);
int  __fastcall snd_BroadcastVolumeLocked_58F6C6(uint32_t vidHandle, char vol7);

/* shadows */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);

/* gsys */
void __stdcall gsys_free_584960(void *ptr);

/* misc hooks */
void __cdecl nop_NonArcadeHook_48AEEF(void);

/* Note: math_SetRotationAxesFromAngles_46F626, math_BuildMatrix4x3FromPose_46F260,
 * and math_BuildMatrix4x3FromPoseScaledXYZ_46F34A come from math/misc.h. */

#ifdef __cplusplus
}
#endif
