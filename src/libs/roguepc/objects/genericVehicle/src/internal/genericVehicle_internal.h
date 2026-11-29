#pragma once

/**
 * @file genericVehicle_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        genericVehicle.lib translation unit.
 *
 * genericVehicle.lib is the AI-driven generic NPC vehicle entity: a spline
 * follower with a small state machine, per-type looping engine audio, hit /
 * death sounds, a sinusoidal wobble, and per-type death FX (fire burst,
 * debris, shockwave). It owns the per-spawn genv_object_vars on
 * message_object::vars and the genv_shadow_defs_5FE000 shadow table.
 *
 * It uses math.lib (matrix build / rotate / translate / scale, compact-xform
 * build, point transform, rotation-axes-from-angles) via math's public headers
 * + a ProjectReference. Every other callee -- object, message,
 * aiSys/ai/aiMovement/mission, l3d, snd, shadows, explosions, weapons,
 * sfxImpact/sfxJens, camera, worldObjects, gsys -- is declared @c extern here
 * and resolves at the final EXE link.
 *
 * Original source file: GenericVehicle.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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
#include "math/misc.h"
#include "ai/ai.h"
#include "aiMovement/aiMovement.h"
#include "aiSys/aiSys.h"
#include "aiSys/aiSys_types.h"
#include "object/entity.h"

#include "genericVehicle/genericVehicle.h"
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
#define MSG_EVENT_HIT               0x5u
#define MSG_EVENT_COMMAND 0x9u
#define MSG_EVENT_7                  0x7u

/** @brief sfxImpact_shock_ring_type: fire-sphere ring. */
#define SHOCK_RING_SPHERE_FIRE 0x2

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

/** @brief 3D positional audio source (opaque mirror, 68 B). Original: snd_3dSource. */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/**
 * @brief Attached-shadow projector record (partial mirror; only the fields
 *        genericVehicle writes are named). Original: shadows_state.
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
/*  Generic-vehicle level definition and per-instance state            */
/* ================================================================== */

/**
 * @brief Generic-vehicle level-node definition. Original: genv_def (184 B).
 *
 * The prefix is the shared ai_object_def (136 B); typeIdx follows the
 * spline-end flag, which shifts followParams 4 B past ai_spline_object_def.
 */
struct genv_def
{
    struct ai_object_def base;
    uint32_t splineEndCheckEnabled;
    int16_t  typeIdx;
    int16_t  _pad_8E;
    uint32_t splineByteOffset;
    struct ai_spline_follow_params followParams;
    float    weaponLoadout;
    float    wobbleAmplitude;
    int      behaviorClass;
    int      hasFourthButton;
    uint32_t field_B4;
};
_Static_assert(sizeof(struct genv_def) == 184, "genv_def must be 184 bytes");
_Static_assert(offsetof(struct genv_def, splineEndCheckEnabled) == 0x88, "genv_def.splineEndCheckEnabled offset");
_Static_assert(offsetof(struct genv_def, typeIdx) == 0x8C, "genv_def.typeIdx offset");
_Static_assert(offsetof(struct genv_def, splineByteOffset) == 0x90, "genv_def.splineByteOffset offset");
_Static_assert(offsetof(struct genv_def, followParams) == 0x94, "genv_def.followParams offset");
_Static_assert(offsetof(struct genv_def, weaponLoadout) == 0xA4, "genv_def.weaponLoadout offset");
_Static_assert(offsetof(struct genv_def, hasFourthButton) == 0xB0, "genv_def.hasFourthButton offset");

/** @brief Per-instance runtime state. Original: genv_object_vars (168 B). */
struct genv_object_vars
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    struct genv_def *def;
    struct aiSys_AiVars *aiHandle;
    int16_t  typeIdx;
    int16_t  stateMachine;
    float    scaledBoundRadius;
    float    scale;
    float    wobblePhase;
    float    wobbleRate;
    float    movespeed;
    struct shadows_state *shadow;
    uint16_t ctrlMsgIds[4];          /* group node ids; 0xFFFF = not joined */
    struct snd_3dSource audioState;
    int8_t   audioEnabled;
    int8_t   audioPriority;
    int16_t  despawnCounter;
};
_Static_assert(sizeof(struct genv_object_vars) == 168, "genv_object_vars must be 168 bytes");
_Static_assert(offsetof(struct genv_object_vars, def) == 0x34, "genv_object_vars.def offset");
_Static_assert(offsetof(struct genv_object_vars, ctrlMsgIds) == 0x58, "genv_object_vars.ctrlMsgIds offset");
_Static_assert(offsetof(struct genv_object_vars, audioState) == 0x60, "genv_object_vars.audioState offset");
_Static_assert(offsetof(struct genv_object_vars, despawnCounter) == 0xA6, "genv_object_vars.despawnCounter offset");

/** @brief Per-type attached-shadow spawn parameters. Original: genv_shadow_def (struct 960). */
struct genv_shadow_def
{
    float    fadeHeight;
    float    lightSlant;
    float    dimY;
    float    dimX;
    float    axialOffset;
    float    alphaScale;
    int16_t  textureClass;
    int16_t  _pad_1A;
};
_Static_assert(sizeof(struct genv_shadow_def) == 28, "genv_shadow_def must be 28 bytes");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];

/* genericVehicle-owned rodata (genericVehicle_globals.c). */
extern struct genv_shadow_def genv_shadow_defs_5FE000[5];
extern char GENERIC_VEHICLE_C_5FE08C[];
extern char SIZEOF_GENV_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FE0C4[];
extern char GENERIC_VEHICLE_C_5FE0F4[];
extern char GENV_INST_NEQ_NULL_5FE12C[];
extern char GENERIC_VEHICLE_C_5FE140[];
extern char SPLINE_NEQ_NULL_5FE178[];
extern char GENERIC_VEHICLE_C_5FE188[];
extern char GENV_MOVESPEED_GT_ZERO_5FE1C0[];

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

/* ai forward declarations */
struct message_object;
struct ai_event7_relay_payload;

/* l3d */
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);

/* snd -- single-pointer / thiscall callees handled via __fastcall (ABI-identical). */
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);
char __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);
int  __fastcall snd_StartLoopSource3D_58AD55(struct snd_3dSource *callerSlot, math_vec3 *position,
                                             math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                             int sourceFlags, int16_t soundId, uint16_t loopFlags,
                                             uint8_t minVol127, uint8_t maxVol127);
char __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);

/* shadows / explosions / weapons / worldObjects / gsys */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
void __stdcall gsys_free_584960(void *ptr);

/* sfxImpact / sfxJens / camera */
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRing_47F9B6(int typeFlags, math_matrix4x3 *xform, void *colorWord,
                                                 float baseScale, float peakScale, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
void __cdecl sfxJens_GetTargetBoundsAtMessage_4842B8(uint16_t targetMsgId, math_vec3 *outExtents,
                                                     math_vec3 *outCenterLocal);
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);

#ifdef __cplusplus
}
#endif
