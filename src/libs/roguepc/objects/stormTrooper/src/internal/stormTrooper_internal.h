#pragma once

/**
 * @file stormTrooper_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        stormTrooper.lib translation unit.
 *
 * stormTrooper.lib is the AI-driven running-trooper ground entity with four
 * variants (STRUN / RPRUN / CIVRUN / IBURUN): a full run/shoot state machine
 * driven by aiSys/aiMovement, texAnim-timed pose swaps, and the target aim
 * pipeline. It owns the per-spawn stormTrooper_state on message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert,
 * vec3 dot / cross / normalize / length, quaternion build + rotate, acos)
 * via math's public headers + a ProjectReference. Every other callee --
 * object, message, aiSys/ai/aiMovement/mission, texAnim, l3d, world, snd,
 * shadows, explosions, worldObjects, gsys, nop -- is declared @c extern here
 * and resolves at the final EXE link. The stormTrooper_animSet_7041B0 table
 * is owned by worldObjects.lib and only referenced (extern) here.
 *
 * Original source file: StormTrooper.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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
#include "object/entity.h"
#include "worldObjects/worldObjects_types.h"   /* objGenerator_spawn */

#include "stormTrooper/stormTrooper.h"
#include "gsys/log.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"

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
#define MSG_EVENT_HIT              0x5u
#define MSG_EVENT_INIT_FLOAT        0x8u
#define MSG_EVENT_COMMAND 0x9u
#define MSG_EVENT_7                  0x7u

/** @brief weapons_ProjectileType: heavy laser. */
#define WPN_TYPE_LASER_HEAVY 0x6

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct raytest_shape_entry;

/** @brief 3D positional audio source. Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/**
 * @brief Attached-shadow projector record (partial mirror; only the fields
 *        stormTrooper writes are named). Original: shadows_state (struct 959).
 */
struct shadows_state
{
    float lateralOffset;
    float axialOffset;
    float dimX;
    float dimY;
    float lightSlant;
    float fadeHeight;
    float alphaScale;
    uint8_t _tail[0x140 - 0x1C];     /* opaque remainder */

    uint8_t  _guardpad[140];        /* +0x140: opaque remainder to the real 460 B record */
};
_Static_assert(sizeof(struct shadows_state) == 460, "shadows_state must be 460 bytes");
_Static_assert(offsetof(struct shadows_state, lateralOffset) == 0x00, "shadows_state.lateralOffset offset");
_Static_assert(offsetof(struct shadows_state, axialOffset) == 0x04, "shadows_state.axialOffset offset");
_Static_assert(offsetof(struct shadows_state, lightSlant) == 0x10, "shadows_state.lightSlant offset");
_Static_assert(offsetof(struct shadows_state, fadeHeight) == 0x14, "shadows_state.fadeHeight offset");

/* ================================================================== */
/*  stormTrooper definition record, per-spawn vars, anim-set entry    */
/* ================================================================== */

/** @brief stormTrooper_state.stateMachineMode values. Original: stormTrooper_state_machine. */
enum stormTrooper_state_machine
{
    STORMTROOPER_STATE_INITIAL  = 0x0,
    STORMTROOPER_STATE_RUNNING  = 0x1,
    STORMTROOPER_STATE_DYING    = 0x2,
    STORMTROOPER_STATE_PRESHOOT = 0x3,
    STORMTROOPER_STATE_SHOOT    = 0x4,
};

/**
 * @brief Running-trooper level definition record (188 B). Original: stormTrooper_def.
 *
 * The four aim-cone arrays are indexed by game_DifficultyIndex_705508 with a
 * 4-byte stride; on PC the index is 0, so each array holds one element.
 */
struct stormTrooper_def
{
    struct ai_spline_object_def base;      /* hitPoints @6C, deathFx @70, despawn @88, path @8C, followParams @90 */
    int      faction;                      /* +0xA0 */
    int      hasSecondaryGroup;            /* +0xA4 */
    int      primaryTargetCategory;        /* +0xA8 */
    float    angleDegPrim[1];              /* +0xAC */
    float    rangePrim[1];                 /* +0xB0 */
    float    angleDegSec[1];               /* +0xB4 */
    float    rangeSec[1];                  /* +0xB8 */
};
_Static_assert(sizeof(struct stormTrooper_def) == 188, "stormTrooper_def must be 188 bytes");
_Static_assert(offsetof(struct stormTrooper_def, faction) == 0xA0, "stormTrooper_def.faction at +0xA0");
_Static_assert(offsetof(struct stormTrooper_def, hasSecondaryGroup) == 0xA4, "stormTrooper_def.hasSecondaryGroup at +0xA4");
_Static_assert(offsetof(struct stormTrooper_def, primaryTargetCategory) == 0xA8, "stormTrooper_def.primaryTargetCategory at +0xA8");
_Static_assert(offsetof(struct stormTrooper_def, angleDegPrim) == 0xAC, "stormTrooper_def.angleDegPrim at +0xAC");
_Static_assert(offsetof(struct stormTrooper_def, rangePrim) == 0xB0, "stormTrooper_def.rangePrim at +0xB0");
_Static_assert(offsetof(struct stormTrooper_def, angleDegSec) == 0xB4, "stormTrooper_def.angleDegSec at +0xB4");
_Static_assert(offsetof(struct stormTrooper_def, rangeSec) == 0xB8, "stormTrooper_def.rangeSec at +0xB8");

/** @brief Per-variant texAnim timer id pair. Original: stormTrooper_animSet_7041B0 (struct 1207). */
struct stormTrooper_animSet_7041B0
{
    int16_t runTimerId;
    int16_t shootTimerId;
};
_Static_assert(sizeof(struct stormTrooper_animSet_7041B0) == 4, "stormTrooper_animSet_7041B0 must be 4 bytes");

/** @brief Running-trooper per-spawn runtime state (108 B). Original: stormTrooper_state (struct 1208). */
struct stormTrooper_state
{
    struct object_vars_hdr base;           /* pose @0, inst @0x30 */
    struct stormTrooper_def *def;          /* +0x34 */
    struct aiSys_AiVars *aiVars;           /* +0x38 */
    struct shadows_state *shadow;          /* +0x3C */
    float    scaledBoundRadius;            /* +0x40 */
    float    invScale;                     /* +0x44 */
    float    yaw;                          /* +0x48 */
    float    pitch;                        /* +0x4C */
    int16_t  msgGroupIds[4];               /* +0x50 */
    float    MoveSpeed;                    /* +0x58 */
    float    trackingSpeed;                /* +0x5C */
    int16_t  animSetIdx;                   /* +0x60 */
    int16_t  animFrameTimer;               /* +0x62 */
    int16_t  stateMachineMode;             /* +0x64 (enum stormTrooper_state_machine) */
    int8_t   shootFired;                   /* +0x66 */
    int8_t   outOfRangeTimer;              /* +0x67 */
    float    field68;                      /* +0x68 */
};
_Static_assert(sizeof(struct stormTrooper_state) == 108, "stormTrooper_state must be 108 bytes");
_Static_assert(offsetof(struct stormTrooper_state, def) == 0x34, "stormTrooper_state.def at +0x34");
_Static_assert(offsetof(struct stormTrooper_state, aiVars) == 0x38, "stormTrooper_state.aiVars at +0x38");
_Static_assert(offsetof(struct stormTrooper_state, shadow) == 0x3C, "stormTrooper_state.shadow at +0x3C");
_Static_assert(offsetof(struct stormTrooper_state, invScale) == 0x44, "stormTrooper_state.invScale at +0x44");
_Static_assert(offsetof(struct stormTrooper_state, yaw) == 0x48, "stormTrooper_state.yaw at +0x48");
_Static_assert(offsetof(struct stormTrooper_state, msgGroupIds) == 0x50, "stormTrooper_state.msgGroupIds at +0x50");
_Static_assert(offsetof(struct stormTrooper_state, MoveSpeed) == 0x58, "stormTrooper_state.MoveSpeed at +0x58");
_Static_assert(offsetof(struct stormTrooper_state, trackingSpeed) == 0x5C, "stormTrooper_state.trackingSpeed at +0x5C");
_Static_assert(offsetof(struct stormTrooper_state, animSetIdx) == 0x60, "stormTrooper_state.animSetIdx at +0x60");
_Static_assert(offsetof(struct stormTrooper_state, stateMachineMode) == 0x64, "stormTrooper_state.stateMachineMode at +0x64");
_Static_assert(offsetof(struct stormTrooper_state, shootFired) == 0x66, "stormTrooper_state.shootFired at +0x66");
_Static_assert(offsetof(struct stormTrooper_state, outOfRangeTimer) == 0x67, "stormTrooper_state.outOfRangeTimer at +0x67");
_Static_assert(offsetof(struct stormTrooper_state, field68) == 0x68, "stormTrooper_state.field68 at +0x68");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern uint8_t  game_CutsceneActive_7041CF;
extern int      game_DifficultyIndex_705508;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* owned by worldObjects.lib -- referenced only. */
extern struct stormTrooper_animSet_7041B0 stormTrooper_animSet_7041B0[4];

/* stormTrooper-owned rodata (stormTrooper_globals.c). */
extern math_vec3 stormTrooper_ForwardRef_5FF2C8;
extern math_vec3 stormTrooper_LaserScatter_5FF2D8;
extern char stormTrooper_NoLinkSentinel_5FF2E4[4];
extern char GT_STRUN_5FF2E8[];
extern char GT_RPRUN_5FF2F4[];
extern char GT_CIVRUN_5FF300[];
extern char GT_IBURUN_5FF30C[];
extern char GT_STRUN_5FF440[];
extern char GT_STSHT_5FF44C[];
extern char STORM_TROOPER_C_5FF318[];
extern char STORM_TROOPER_C_5FF368[];
extern char STORM_TROOPER_C_5FF3B0[];
extern char STORM_TROOPER_C_5FF3EC[];
extern char STORM_TROOPER_C_5FF458[];
extern char TROOPER_INST_NEQ_NULL_5FF350[];
extern char LINKOBJ_NEQ_NULL_5FF3A0[];
extern char STORM_TROOPER_UNKNOWNLINK_5FF3E8[];
extern char TROOPER_MOVESPEED_GT_ZERO_5FF424[];
extern char TROOPER_INST_5FF490[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
struct message_object *__cdecl message_GetById_46E422(uint16_t id);

/* texAnim */
void __cdecl texAnim_SetAnimSpeed_48C4B3(uint16_t index, float speed);
unsigned int __cdecl texAnim_GetCurrentFrame_48C4F0(uint16_t index);

/* l3d / world */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);

/* snd -- single-pointer callee handled via __fastcall where __thiscall. */
int __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                        math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                        int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);

/* shadows / explosions / worldObjects / gsys / nop */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
void __stdcall gsys_free_584960(void *ptr);
void __cdecl nop_NonArcadeHook_48AEEF(void);

#ifdef __cplusplus
}
#endif
