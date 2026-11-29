#pragma once

/**
 * @file radarDish_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        radarDish.lib translation unit.
 *
 * radarDish.lib is the "b_lrsp" radar-dish ground emplacement: a rotating
 * pedestal ("top_tran") + a tracking antenna bowl ("dish") driven by the AI
 * subsystem. It owns the per-spawn rdish_object_vars block stored on
 * message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert,
 * vec3 dot / cross / normalize / length, quaternion build + rotate, acos)
 * via math's public headers + a ProjectReference. Every other callee --
 * object, message, aiSys/ai, sfxHolger/sfxImpact/sfxJens, snd, camera,
 * explosions, weapons, shadows, worldObjects, l3d, mission, nop -- is
 * declared @c extern here and resolves at the final EXE link.
 *
 * Original source file: radardish.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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
#include "aiSys/aiSys.h"

#include "radarDish/radarDish.h"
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
#define MSG_EVENT_7                  0x7u

/** @brief rdish_state_machine values. */
#define RDISH_STATE_IDLE     0
#define RDISH_STATE_TRACKING 1
#define RDISH_STATE_DYING    2

/** @brief sfxImpact_shock_ring_type flags. */
#define SHOCK_RING_SPHERE_FIRE 0x2
#define SHOCK_RING_FLAG_PULSE  0x8000

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

/** @brief 3D positional audio source. Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief Opaque HAL render-scene view (passed through to sfxHolger). Original: hal_scene_view. */
struct hal_scene_view;

/** @brief AI subsystem handle (opaque here). Original: aiSys_AiVars. */
struct aiSys_AiVars;

struct world_query_result;

/* ================================================================== */
/*  radarDish level-node def + per-spawn vars                          */
/* ================================================================== */

/** @brief radarDish level-node definition (168 B). Original: rdish_def. */
struct rdish_def
{
    struct ai_object_def base;       /* header @0, hitPoints @0x6C, deathFx @0x70 */
    char     pad88[4];               /* +0x88 */
    int      faction;                /* +0x8C */
    int      hasSecondaryGroup;      /* +0x90 */
    float    trackingSpeed;          /* +0x94 */
    int      rotationMode;           /* +0x98 */
    int      targetButtonCategory;   /* +0x9C */
    float    aiConeAngle;            /* +0xA0 */
    float    aiConeRange;            /* +0xA4 */
};
_Static_assert(sizeof(struct rdish_def) == 168, "rdish_def must be 168 bytes");
_Static_assert(offsetof(struct rdish_def, faction) == 0x8C, "rdish_def.faction at +0x8C");
_Static_assert(offsetof(struct rdish_def, trackingSpeed) == 0x94, "rdish_def.trackingSpeed at +0x94");
_Static_assert(offsetof(struct rdish_def, aiConeRange) == 0xA4, "rdish_def.aiConeRange at +0xA4");

/** @brief radarDish per-spawn runtime state (236 B). Original: rdish_object_vars. */
struct rdish_object_vars
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    struct rdish_def *def;           /* +0x34 */
    struct aiSys_AiVars *aiHandle;   /* +0x38 */
    struct object_part *partDishBase;/* +0x3C */
    struct object_part *partAntenna; /* +0x40 */
    struct hob_node *nodeDishBase;   /* +0x44 */
    struct hob_node *nodeAntenna;    /* +0x48 */
    float    scaledBoundRadius;      /* +0x4C */
    float    uniformScale;           /* +0x50 */
    float    yawDeg;                 /* +0x54 */
    float    pitchDeg;               /* +0x58 */
    float    aimYOffset;             /* +0x5C */
    float    trackingSpeed;          /* +0x60 */
    uint16_t msgGroupIds[4];         /* +0x64 */
    struct snd_3dSource audioState;  /* +0x6C */
    uint8_t  audioActiveFlag;        /* +0xB0 */
    uint8_t  state;                  /* +0xB1 rdish_state_machine */
    int16_t  farTicks;               /* +0xB2 off-camera tick counter (signed compare) */
    struct sfxHolger_glow_anim glowAnim; /* +0xB4 */
};
_Static_assert(sizeof(struct rdish_object_vars) == 236, "rdish_object_vars must be 236 bytes");
_Static_assert(offsetof(struct rdish_object_vars, def) == 0x34, "rdish_object_vars.def at +0x34");
_Static_assert(offsetof(struct rdish_object_vars, msgGroupIds) == 0x64, "rdish_object_vars.msgGroupIds at +0x64");
_Static_assert(offsetof(struct rdish_object_vars, audioState) == 0x6C, "rdish_object_vars.audioState at +0x6C");
_Static_assert(offsetof(struct rdish_object_vars, audioActiveFlag) == 0xB0, "rdish_object_vars.audioActiveFlag at +0xB0");
_Static_assert(offsetof(struct rdish_object_vars, farTicks) == 0xB2, "rdish_object_vars.farTicks at +0xB2");
_Static_assert(offsetof(struct rdish_object_vars, glowAnim) == 0xB4, "rdish_object_vars.glowAnim at +0xB4");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern uint8_t  mission_ByteRegs_7041C0[8];  /* byte_7041C3 == mission_ByteRegs_7041C0[3] */
extern uint8_t  game_CutsceneActive_7041CF;

/* radarDish-owned rodata (radarDish_globals.c). */
extern math_vec3 radarDish_negZAxis_5FEA28;
extern char RADAR_DISH_C_5FEA34[];
extern char SIZEOF_RDISH_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FEA68[];
extern char B_LRSP_5FEA9C[];
extern char RADAR_DISH_C_5FEAA4[];
extern char RDISH_INST_NEQ_NULL_5FEAD8[];
extern char TOP_TRAN_5FEAEC[];
extern char RADAR_DISH_C_5FEAF8[];
extern char RDISH_TNODE_DISH_NEQ_NULL_5FEB2C[];
extern char DISH_5FEB48[];
extern char RADAR_DISH_C_5FEB50[];
extern char RDISH_TNODE_ANTENNA_NEQ_NULL_5FEB84[];
extern char RADAR_DISH_C_5FEBA4[];
extern char RDISH_TRACKINGSPEED_GT_ZERO_5FEBD8[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance,
                                                         const char *name, struct hob_node **outScenePtr);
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
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);

/* snd -- single-pointer callee __thiscall promoted to __fastcall (ABI-identical). */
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

/* camera / explosions / weapons / shadows / worldObjects / l3d / nop */
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
int __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
void __cdecl nop_NonArcadeHook_48AEEF(void);

#ifdef __cplusplus
}
#endif
