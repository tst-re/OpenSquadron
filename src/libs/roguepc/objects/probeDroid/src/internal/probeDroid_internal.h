#pragma once

/**
 * @file probeDroid_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        probeDroid.lib translation unit.
 *
 * probeDroid.lib is the AI-driven "probe_droid" hovering reconnaissance droid:
 * a hover/wander/fall/explode state machine driven by aiSys/aiMovement, a
 * cyclic hover-pulse animation, proximity hum, and the damage/death cascade.
 * The per-spawn probeDroid_state (0x11C bytes) is heap-allocated by the INIT
 * handler onto message_object::vars.
 *
 * It uses math.lib (matrix build / compact xform, vec3 dot / cross / normalize
 * / length, quaternion build + rotate, asin, orthonormalize) via math's public
 * headers + a ProjectReference. Every other callee -- object, message, aiSys/
 * ai/aiMovement/mission, sfxHolger/sfxImpact/sfxJens, snd, shadows, explosions,
 * weapons, worldObjects, world, l3d, gsys -- is declared @c extern here and
 * resolves at the final EXE link.
 *
 * Original source file: ProbeDroid.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "object/object_types.h"
#include "object/entity.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "hal/types.h"
#include "sfxHolger/sfxHolger_types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"
#include "ai/ai.h"
#include "aiMovement/aiMovement.h"
#include "aiSys/aiSys.h"

#include "probeDroid/probeDroid.h"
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
#define MSG_EVENT_HIT              0x5u
#define MSG_EVENT_COLLISION_SHOVE    0x6u

/** @brief weapons_ProjectileType: laser variant 3. */
#define WPN_TYPE_LASER_VARIANT_3 0x3

/** @brief sfxImpact_shock_ring_type: big ring. */
#define SHOCK_RING_BIG 0x1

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
 *        probeDroid writes are named). Original: shadows_state (struct 959).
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
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

#include "hal/view.h"           /* struct hal_scene_view */

/**
 * @brief Probe-droid level-node definition (fixed part 208 B; the wander-box
 *        name string follows inline). Original: probeDroid_def.
 *
 * The hit-point cell, the four AI-cone floats and initAngle are read at
 * field + 4 * game_DifficultyIndex_705508.
 */
struct probeDroid_def
{
    struct ai_object_def base;               /* +0x00 header, hitPoints @0x6C, deathFx @0x70 */
    int8_t   _pad_88[4];                     /* +0x88 */
    int      wanderBoxNameOffset;            /* +0x8C byte offset of the wander-box name ('-' = none) */
    struct ground_target_cfg target;         /* +0x90 faction, hasSecondaryGroup, target categories */
    float    aiConeAnglePrim;                /* +0xA0 */
    float    aiConeRangePrim;                /* +0xA4 */
    float    aiConeAngleSec;                 /* +0xA8 */
    float    aiConeRangeSec;                 /* +0xAC */
    struct ai_behavior_callback_params callbackParams; /* +0xB0 */
    float    initAngle;                      /* +0xC0 */
    float    weaponPowerScale;               /* +0xC4 */
    int      _unread_C8;                     /* +0xC8 not read by the module */
    int      _unread_CC;                     /* +0xCC not read by the module */
};
_Static_assert(sizeof(struct probeDroid_def) == 208, "probeDroid_def must be 208 bytes");
_Static_assert(offsetof(struct probeDroid_def, wanderBoxNameOffset) == 0x8C, "probeDroid_def.wanderBoxNameOffset at +0x8C");
_Static_assert(offsetof(struct probeDroid_def, target) == 0x90, "probeDroid_def.target at +0x90");
_Static_assert(offsetof(struct probeDroid_def, aiConeAnglePrim) == 0xA0, "probeDroid_def.aiConeAnglePrim at +0xA0");
_Static_assert(offsetof(struct probeDroid_def, aiConeRangeSec) == 0xAC, "probeDroid_def.aiConeRangeSec at +0xAC");
_Static_assert(offsetof(struct probeDroid_def, callbackParams) == 0xB0, "probeDroid_def.callbackParams at +0xB0");
_Static_assert(offsetof(struct probeDroid_def, initAngle) == 0xC0, "probeDroid_def.initAngle at +0xC0");
_Static_assert(offsetof(struct probeDroid_def, weaponPowerScale) == 0xC4, "probeDroid_def.weaponPowerScale at +0xC4");

/** @brief Probe-droid per-spawn runtime state (284 B). Original: probeDroid_state. */
struct probeDroid_state
{
    struct object_vars_hdr base;             /* +0x00 pose, inst @0x30 */
    struct probeDroid_def *def;              /* +0x34 */
    struct aiSys_AiVars *aiVars;             /* +0x38 */
    struct shadows_state *shadow;            /* +0x3C */
    float    scale;                          /* +0x40 */
    float    scaledBoundRadius;              /* +0x44 */
    float    hoverPulse;                     /* +0x48 */
    float    hoverPulseAccel;                /* +0x4C */
    float    hoverPulseDamping;              /* +0x50 */
    float    hoverRestTimer;                 /* +0x54 */
    float    hoverRestInterval;              /* +0x58 also the state-3 fall timer (0.5 s) */
    math_vec3 home;                          /* +0x5C */
    float    wanderRadius;                   /* +0x68 */
    math_vec3 wanderDest;                    /* +0x6C */
    float    wanderSpeed;                    /* +0x78 velocity multiplier 0.25..0.75 */
    math_vec3 deathSpinAxis;                 /* +0x7C */
    float    deathSpinRate;                  /* +0x88 */
    uint16_t msgGroupIds[4];                 /* +0x8C [0]=group 14, [1]=5|0, [2]=13|12|0xFFFF, [3]=25|24 */
    int      cameraOutOfRangeTimer;          /* +0x94 out-of-camera tick counter */
    struct snd_3dSource audioState;          /* +0x98 */
    float    proximityTimer;                 /* +0xDC */
    uint8_t  audioLoopActive;                /* +0xE0 */
    uint8_t  explosionVariant;               /* +0xE1 */
    uint16_t state;                          /* +0xE2 */
    struct sfxHolger_glow_anim glow;         /* +0xE4 */
};
_Static_assert(sizeof(struct probeDroid_state) == 284, "probeDroid_state must be 284 bytes");
_Static_assert(offsetof(struct probeDroid_state, def) == 0x34, "probeDroid_state.def at +0x34");
_Static_assert(offsetof(struct probeDroid_state, aiVars) == 0x38, "probeDroid_state.aiVars at +0x38");
_Static_assert(offsetof(struct probeDroid_state, shadow) == 0x3C, "probeDroid_state.shadow at +0x3C");
_Static_assert(offsetof(struct probeDroid_state, hoverRestInterval) == 0x58, "probeDroid_state.hoverRestInterval at +0x58");
_Static_assert(offsetof(struct probeDroid_state, wanderRadius) == 0x68, "probeDroid_state.wanderRadius at +0x68");
_Static_assert(offsetof(struct probeDroid_state, wanderSpeed) == 0x78, "probeDroid_state.wanderSpeed at +0x78");
_Static_assert(offsetof(struct probeDroid_state, deathSpinRate) == 0x88, "probeDroid_state.deathSpinRate at +0x88");
_Static_assert(offsetof(struct probeDroid_state, msgGroupIds) == 0x8C, "probeDroid_state.msgGroupIds at +0x8C");
_Static_assert(offsetof(struct probeDroid_state, cameraOutOfRangeTimer) == 0x94, "probeDroid_state.cameraOutOfRangeTimer at +0x94");
_Static_assert(offsetof(struct probeDroid_state, audioState) == 0x98, "probeDroid_state.audioState at +0x98");
_Static_assert(offsetof(struct probeDroid_state, proximityTimer) == 0xDC, "probeDroid_state.proximityTimer at +0xDC");
_Static_assert(offsetof(struct probeDroid_state, explosionVariant) == 0xE1, "probeDroid_state.explosionVariant at +0xE1");
_Static_assert(offsetof(struct probeDroid_state, state) == 0xE2, "probeDroid_state.state at +0xE2");
_Static_assert(offsetof(struct probeDroid_state, glow) == 0xE4, "probeDroid_state.glow at +0xE4");

/**
 * @brief Impact query attached to a MSG_EVENT_HIT payload (40 B).
 *        Original: world_query_result.
 */
struct world_query_result
{
    math_vec3 position;                      /* +0x00 */
    math_vec3 normal;                        /* +0x0C */
    float    fraction;                       /* +0x18 */
    float    distance;                       /* +0x1C */
    float    targetVolume;                   /* +0x20 */
    const char *hitPartRecord;               /* +0x24 */
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, normal) == 0x0C, "world_query_result.normal at +0x0C");

/**
 * @brief MSG_EVENT_COLLISION_SHOVE payload (4 B): the shoving craft's message
 *        id and a byte the receiver sets once it handled the shove.
 *        Original: message_shove_payload.
 */
struct message_shove_payload
{
    uint16_t senderMsgId;                    /* +0x00 */
    uint8_t  handled;                        /* +0x02 */
    uint8_t  _pad_03;                        /* +0x03 */
};
_Static_assert(sizeof(struct message_shove_payload) == 4, "message_shove_payload must be 4 bytes");
_Static_assert(offsetof(struct message_shove_payload, handled) == 0x02, "message_shove_payload.handled at +0x02");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* probeDroid-owned rodata (probeDroid_globals.c). */
extern uint8_t unk_5FE98C[4];
extern char PROBE_DROID_5FE9D0[];
extern char PROBE_DROID_C_5FE990[];
extern char PROBE_DROID_C_5FE9DC[];
extern char DROID_NEQ_NULL_5FE9C4[];
extern char DROID_INST_NEQ_NULL_5FEA10[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueuePartIfVisible_4719C9(struct hal_scene_view *camera, struct object_instance_hdr *part,
                                              math_pose *point, float radius_base, float radius_lod_scale);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_FirstByCategory_46E464(uint16_t category, uint16_t *iterState);

/* sfxHolger */
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst);
struct game_mission_render_payload;
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub);
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt);
void __cdecl sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                               struct object_instance_hdr *inst,
                                               struct game_mission_render_payload *renderCtx);

/* sfxImpact / sfxJens */
uint16_t __cdecl sfxImpact_SpawnShockRingOrientedTiny_47FF7D(math_vec3 *origin, math_vec3 *upAxis,
                                                             void *colorWord, float peakScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float spawnRateMul, float gravity);
void     __cdecl sfxJens_SpawnWaterImpact_4830A1(math_vec3 *origin, float baseSize, float peakSize,
                                                 float scaleY, float intensity, float duration);
void __cdecl sfxJens_BuildCameraAlignedRandomVec_484BE7(math_vec3 *outScaled, math_vec3 *outUnitDir,
                                                        float scale, int randRangeDeg, int baseAngleDeg,
                                                        char horizontalMode);
uint16_t __cdecl sfxJens_SpawnSmokePuffEmitter_48351C(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float lifetimeBase, float burstDuration);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);

/* snd -- single-pointer callee handled via __fastcall where __thiscall. */
char __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);
char __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);
int  __fastcall snd_StartLoopSource3D_58AD55(struct snd_3dSource *callerSlot, math_vec3 *position,
                                             math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                             int sourceFlags, int16_t soundId, uint16_t loopFlags,
                                             uint8_t minVol127, uint8_t maxVol127);

/* shadows / explosions / weapons / worldObjects / world / l3d / gsys */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const math_vec3 *origin);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);
int  __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void __stdcall gsys_free_584960(void *ptr);

#ifdef __cplusplus
}
#endif
