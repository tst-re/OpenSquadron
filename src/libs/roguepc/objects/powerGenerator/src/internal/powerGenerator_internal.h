#pragma once

/**
 * @file powerGenerator_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        powerGenerator.lib translation unit.
 *
 * powerGenerator.lib is the destructible Imperial power-generator prop
 * (asset "pwrgen", worldObjects node type 0x4A). It owns a 0x214-byte
 * pgen_state (heap-allocated via gsys_Malloc on INIT), 8 cannonball follower
 * anchors, an energy beam instance, an ambient 3D loop source, a per-node HOB
 * transform rebuild, and a disintegration sequence with per-stream FX.
 *
 * It uses math.lib via math's public headers + a ProjectReference. Every other
 * callee -- object, message, aiSys/ai/mission, l3d, snd, sfxHolger/sfxJens/
 * sfxImpact, explosions, worldObjects, gsys, and two unnamed FX helpers
 * (sfxObj_SetDefaultDetachArgs_487627 / sfxObj_SpawnDetachedPart_4876B9) -- is declared @c extern here and resolves at the
 * final EXE link.
 *
 * Original source file: PowerGenerator.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "object/entity.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "hal/types.h"
#include "sfxHolger/sfxHolger_types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/misc.h"
#include "ai/ai.h"
#include "aiSys/aiSys.h"

#include "powerGenerator/powerGenerator.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

#define qmemcpy(d, s, n)       memcpy((d), (s), (n))

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  decompiler pseudocode byte lvalue shims (#undef then redefine)           */
/* ================================================================== */

#undef LOBYTE
#undef HIBYTE
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#define HIBYTE(x)   (*((uint8_t *)&(x) + 1))

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_TICK     0x3u
#define MSG_EVENT_RENDER   0x4u
#define MSG_EVENT_HIT      0x5u
#define MSG_EVENT_RESPAWN  0xCu
#define MSG_EVENT_7                  0x7u
#define MSG_EVENT_PART_DRAW          0xEu
#define MSG_EVENT_PART_EXPIRED       0xFu

/** @brief sfxImpact_shock_ring_type values. */
#define SHOCK_RING_SMALL       0x0
#define SHOCK_RING_SPHERE_FIRE 0x2
#define SHOCK_RING_SPHERE_ION  0x3

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct raytest_shape_entry;

/** @brief 3D positional audio source (opaque mirror, 68 B). Original: snd_3dSource. */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

#include "hal/view.h"           /* struct hal_scene_view */

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief Hit / terrain query record that damage_event::impactOrigin points
 *        at (0x28 bytes). Only hitPartRecord (the hit part name) is read.
 *        Original: world_query_result.
 */
struct world_query_result
{
    math_vec3 position;          /* +0x00 hit position */
    math_vec3 normal;            /* +0x0C hit surface normal */
    float     fraction;          /* +0x18 hit fraction of ray */
    float     distance;          /* +0x1C hit distance */
    float     targetVolume;      /* +0x20 */
    const char *hitPartRecord;   /* +0x24 name of the hit part */
};
_Static_assert(sizeof(struct world_query_result) == 0x28, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, hitPartRecord) == 0x24, "world_query_result.hitPartRecord @ +0x24");

/** @brief AI subsystem handle (opaque; only the pointer is used). Original: aiSys_AiVars. */
struct aiSys_AiVars;

/** @brief Power-generator level-node definition (152 B). Original: pgen_node_def. */
struct pgen_node_def
{
    struct ai_object_def base;       /* +0x00 header, hitPoints @6C, deathFx @70 */
    int      destroyOutOfCamera;     /* +0x88 */
    int      factionId;              /* +0x8C */
    int      reAllegianceFlag;       /* +0x90 */
    float    rotationRate;           /* +0x94 */
};
_Static_assert(sizeof(struct pgen_node_def) == 152, "pgen_node_def must be 152 bytes");
_Static_assert(offsetof(struct pgen_node_def, destroyOutOfCamera) == 0x88, "pgen_node_def.destroyOutOfCamera offset");
_Static_assert(offsetof(struct pgen_node_def, factionId) == 0x8C, "pgen_node_def.factionId offset");
_Static_assert(offsetof(struct pgen_node_def, rotationRate) == 0x94, "pgen_node_def.rotationRate offset");

/** @brief Per-instance runtime state (0x214 B). Original: pgen_state. */
struct pgen_state
{
    struct object_vars_hdr base;              /* +0x000 pose @0, inst @0x30 */
    math_pose energyBeamXform;                /* +0x034 */
    struct object_simple_instance *binst;     /* +0x064 */
    struct pgen_node_def *initData;           /* +0x068 */
    struct aiSys_AiVars *aiHandle;            /* +0x06C */
    struct object_part *partBase;             /* +0x070 */
    struct object_part *partMainTrns;         /* +0x074 */
    struct object_part *partTopTop;           /* +0x078 */
    struct object_part *partCannonball[8];    /* +0x07C */
    struct hob_node *nodeBase;                /* +0x09C */
    struct hob_node *nodeMainTrns;            /* +0x0A0 */
    struct hob_node *nodeTopTop;              /* +0x0A4 */
    struct hob_node *nodeCannonball[8];       /* +0x0A8 */
    math_vec3 energyBeamScale;                /* +0x0C8 */
    int      cannonballHp[8];                 /* +0x0D4 */
    uint16_t followerAnchorMsgIds[8];         /* +0x0F4 */
    uint16_t debrisPartMsgIds[2];             /* +0x104 detached maintrns / base parts */
    uint16_t expiredDebrisMsgIds[2];          /* +0x108 expired debris parts awaiting the burst */
    math_vec3 streamAnchorPos[2];             /* +0x10C */
    uint8_t  destroyedPhase;                  /* +0x124 */
    uint8_t  state;                           /* +0x125 */
    int16_t  destroyedCount;                  /* +0x126 (movsx at 0x4A27EA) */
    float    boundRadius;                     /* +0x128 */
    float    uniformScale;                    /* +0x12C */
    float    yawMainTrns;                     /* +0x130 */
    float    yawCounter;                      /* +0x134 */
    float    yawCannonballs;                  /* +0x138 */
    float    disintegratePhase;               /* +0x13C */
    float    disintegrateSmoothed;            /* +0x140 */
    uint16_t messageGroupIds[4];              /* +0x144 */
    int      outOfCameraTimer;                /* +0x14C */
    struct snd_3dSource audioState;           /* +0x150 */
    uint8_t  _reserved404[68];                /* +0x194 not accessed by this module */
    uint8_t  audioActiveFlag;                 /* +0x1D8 */
    uint8_t  _pad473[3];                      /* +0x1D9 */
    struct sfxHolger_glow_anim glowAnim;      /* +0x1DC */
};
_Static_assert(sizeof(struct pgen_state) == 0x214, "pgen_state must be 532 bytes");
_Static_assert(offsetof(struct pgen_state, energyBeamXform) == 0x34, "pgen_state.energyBeamXform offset");
_Static_assert(offsetof(struct pgen_state, binst) == 0x64, "pgen_state.binst offset");
_Static_assert(offsetof(struct pgen_state, energyBeamScale) == 0xC8, "pgen_state.energyBeamScale offset");
_Static_assert(offsetof(struct pgen_state, cannonballHp) == 0xD4, "pgen_state.cannonballHp offset");
_Static_assert(offsetof(struct pgen_state, debrisPartMsgIds) == 0x104, "pgen_state.debrisPartMsgIds offset");
_Static_assert(offsetof(struct pgen_state, streamAnchorPos) == 0x10C, "pgen_state.streamAnchorPos offset");
_Static_assert(offsetof(struct pgen_state, destroyedCount) == 0x126, "pgen_state.destroyedCount offset");
_Static_assert(offsetof(struct pgen_state, boundRadius) == 0x128, "pgen_state.boundRadius offset");
_Static_assert(offsetof(struct pgen_state, messageGroupIds) == 0x144, "pgen_state.messageGroupIds offset");
_Static_assert(offsetof(struct pgen_state, audioState) == 0x150, "pgen_state.audioState offset");
_Static_assert(offsetof(struct pgen_state, audioActiveFlag) == 0x1D8, "pgen_state.audioActiveFlag offset");
_Static_assert(offsetof(struct pgen_state, glowAnim) == 0x1DC, "pgen_state.glowAnim offset");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern uint8_t  game_CutsceneActive_7041CF;
extern int      game_DifficultyIndex_705508;
extern uint8_t  l3d_CutsceneExtrpFlag_704200;

/* powerGenerator-owned rodata (powerGenerator_globals.c). */
extern char POWER_GENERATOR_C_5FE894[];
extern char PGEN_INST_NEQ_NULL_5FE8CC[];
extern char ENGYBEAM_5FE8E0[];
extern char POWER_GENERATOR_C_5FE8EC[];
extern char PGEN_BINST_NEQ_NULL_5FE924[];
extern char BASE_5FE938[];
extern char MAINTRNS_5FE940[];
extern char TOP_TOP_5FE94C[];
extern char CB_TRNS1_5FE954[];
extern char CB1_5FE960[];
extern char _03_5FE964[];
extern char _03_5FE974[];
extern const char MAINTRNS_5FE978[];
extern const char BASE_5FE984[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* unnamed FX helpers (kept sub_ per naming convention) */
void __cdecl sfxObj_SetDefaultDetachArgs_487627(void *initData);
uint16_t __cdecl sfxObj_SpawnDetachedPart_4876B9(void *initData, struct message_object *self, const char *anchorName);

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
void __cdecl object_SetFlags_471D89(struct object_instance_hdr *instance, void *mesh,
                                    unsigned int setMask, unsigned int clearMask);
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance, const char *name,
                                                         struct hob_node **outScenePtr);
int  __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name,
                                              int itemIdx, math_vec3 *dst, math_matrix4x3 *outMatrix,
                                              int useCallerMatrix);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
uint16_t __cdecl message_AttachFollowerAnchor_46F18B(uint16_t targetId, char *anchorName, math_vec3 *localOffset);

/* ai forward declarations */
struct message_object;
struct ai_event7_relay_payload;

/* l3d */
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

/* sfxJens / sfxImpact / explosions / worldObjects */
void __cdecl sfxJens_TickCalamariAmbientDrips_485B34(void);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

#ifdef __cplusplus
}
#endif
