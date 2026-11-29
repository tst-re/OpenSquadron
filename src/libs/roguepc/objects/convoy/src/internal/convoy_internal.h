#pragma once

/**
 * @file convoy_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        convoy.lib translation unit.
 *
 * convoy.lib is the AI-driven ground-convoy world entity (three variants:
 * reb_transport, cargo_v01, r_combat). It is an INIT / DESTROY / TICK / RENDER /
 * HIT / PING / ALLEGIANCE message state machine driven by aiSys/ai/aiMovement,
 * a spline-follow movement path with idle body wobble, a two-hardpoint turret
 * aim + fire pipeline (single, cargo, dual-turret and single-combat behaviour
 * callbacks) with per-hardpoint muzzle-flash envelopes and engine/turret loop
 * audio, an attached ground shadow, and a type-keyed death debris + shock-ring
 * + fire-burst cascade. It owns the per-spawn convoy_object_vars on
 * message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos, rotation-axes-from-angles) via math's public headers +
 * a ProjectReference. Every other callee -- object, message, viewport,
 * aiSys/ai/aiMovement/mission, l3d, world, snd, shadows, explosions, weapons,
 * worldObjects, sfxImpact, sfxJens, sfxHolger, speech, nop, gsys -- is declared
 * @c extern here and resolves at the final EXE link.
 *
 * Original source file: Convoy.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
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
#include "aiSys/aiSys_types.h"
#include "object/entity.h"

#include "convoy/convoy.h"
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

/** @brief weapons_ProjectileType values used by convoy hardpoints. */
#define WPN_TYPE_LASER_BASIC     0x0
#define WPN_TYPE_LASER_VARIANT_2 0x2

/** @brief sfxImpact_shock_ring_type: full fire sphere. */
#define SHOCK_RING_SPHERE_FIRE 0x2

/** @brief speech_cue: "check your fire" ally-hit warning. */
#define CUE_CHECK_YOUR_FIRE_535 0x217

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct raytest_shape_entry;

/** @brief 3D positional audio source. Original: snd_3dSource (68 B / struct 991). */
struct snd_3dSource
{
    struct snd_3dSource *next;
    struct snd_3dSource *prev;
    uint32_t flags;
    math_vec3 pos;
    math_vec3 vel;
    float    maxDistance;
    float    volNear;
    float    volFar;
    float    falloffCurve;
    int      voiceId;
    uint32_t groupKey;
    int16_t  soundId;
    uint16_t debounceTicks;
    float    fadeInGain;
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(struct snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(struct snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(struct snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/**
 * @brief Attached-shadow projector record (partial mirror; only the fields
 *        convoy writes are named). Original: shadows_state (struct 959).
 */
struct shadows_state
{
    float    lateralOffset;
    float    axialOffset;
    float    dimX;
    float    dimY;
    float    lightSlant;
    float    fadeHeight;
    float    alphaScale;
    uint8_t  _tail[0x140 - 0x1C];    /* opaque remainder */

    uint8_t  _guardpad[140];        /* +0x140: opaque remainder to the real 460 B record */
};
_Static_assert(sizeof(struct shadows_state) == 460, "shadows_state must be 460 bytes");
_Static_assert(offsetof(struct shadows_state, lateralOffset) == 0x00, "shadows_state.lateralOffset offset");
_Static_assert(offsetof(struct shadows_state, axialOffset) == 0x04, "shadows_state.axialOffset offset");
_Static_assert(offsetof(struct shadows_state, lightSlant) == 0x10, "shadows_state.lightSlant offset");
_Static_assert(offsetof(struct shadows_state, fadeHeight) == 0x14, "shadows_state.fadeHeight offset");

/** @brief Per-craft AI glow-anchor animation block (opaque; pointer only). */

/**
 * @brief Convoy AI-scratch block behind aiVars->typeState (the 128 bytes
 *        requested from aiSys_AttachToCraft): the turret loop source, its
 *        active flag and the glow animation. Original: convoy_aiState.
 */
struct convoy_aiState
{
    struct snd_3dSource turretAudio;       /* +0x00 */
    int16_t  turretAudioInitFlag;          /* +0x44 */
    uint8_t  turretAudioActive;            /* +0x46 */
    uint8_t  _pad47;                       /* +0x47 */
    struct sfxHolger_glow_anim glow;       /* +0x48 */
};
_Static_assert(sizeof(struct convoy_aiState) == 128, "convoy_aiState must be 128 bytes");
_Static_assert(offsetof(struct convoy_aiState, turretAudioActive) == 0x46, "convoy_aiState.turretAudioActive offset");
_Static_assert(offsetof(struct convoy_aiState, glow) == 0x48, "convoy_aiState.glow offset");

/* ================================================================== */
/*  convoy per-spawn state + module-constant blocks (owned typedefs)  */
/* ================================================================== */

/** @brief Convoy variant. Original: convoy_type (struct 1176). */
enum convoy_type
{
    CONVOY_TYPE_REB_TRANSPORT = 0x0,
    CONVOY_TYPE_CARGO_V01     = 0x1,
    CONVOY_TYPE_R_COMBAT      = 0x2,
};

/** @brief Convoy lifecycle phase. Original: convoy_lifecycle_state (struct 1177). */
enum convoy_lifecycle_state
{
    CONVOY_LIFECYCLE_INIT      = 0x0,
    CONVOY_LIFECYCLE_ACTIVE    = 0x1,
    CONVOY_LIFECYCLE_DESTROYED = 0x2,
};

/** @brief Per-spawn convoy runtime state. Original: convoy_object_vars (struct 1178). */
struct convoy_object_vars
{
    struct object_vars_hdr base;           /* pose @0, inst @0x30 */
    struct convoy_initData_payload *initData; /* +0x34 */
    struct aiSys_AiVars *aiVars;           /* +0x38 */
    struct object_part *tnode_anchor[4];   /* +0x3C */
    struct hob_node *tnodePtr_anchor[4];   /* +0x4C */
    float    scaledBoundRadius;            /* +0x5C */
    float    scale;                        /* +0x60 */
    float    hardpointAimYaw[2];           /* +0x64 */
    float    hardpointAimPitch[2];         /* +0x6C */
    uint16_t ctrlMsgIds[4];                /* +0x74 */
    struct shadows_state *shadow;          /* +0x7C */
    float    wobblePhase;                  /* +0x80 */
    float    wobbleRate;                     /* +0x84 */
    struct snd_3dSource engineAudio;       /* +0x88 */
    int16_t  engineAudioInitFlag;          /* +0xCC */
    uint8_t  audioEnabled;                 /* +0xCE */
    uint8_t  convoyType;                   /* +0xCF (enum convoy_type) */
    uint8_t  offscreenDespawnCounter;      /* +0xD0 */
    uint8_t  lifecycleState;               /* +0xD1 (enum convoy_lifecycle_state) */
    int16_t  _pad_D2;                      /* +0xD2 */
    float    TrackingSpeed;                /* +0xD4 */
    float    MoveSpeed;                    /* +0xD8 */
    float    muzzleFlashPhase[2];          /* +0xDC */
    float    muzzleFlashAlpha[2];          /* +0xE4 */
};
_Static_assert(sizeof(struct convoy_object_vars) == 236, "convoy_object_vars must be 236 bytes");

/** @brief Convoy level-node init payload. Original: convoy_initData_payload (struct 1179). */
struct convoy_initData_payload
{
    struct ai_spline_object_def base;       /* hitPoints @6C, deathFx @70, path @8C, followParams @90 */
    float    aiSplineField64;               /* +0xA0 */
    float    wobbleAmplitude;               /* +0xA4 */
    int      factionSelector;
    int      hasObjectiveFlag;
    int      targetParam_B0;
    int      targetParam_B4;
    float    perCraft_search_arg2[9];
    float    perCraft_search_arg3[9];
    float    perCraft_TrackingSpeed[9];
    float    perCraft_search_arg4[9];
    float    perCraft_search_arg5[9];
};
_Static_assert(sizeof(struct convoy_initData_payload) == 364, "convoy_initData_payload must be 364 bytes");
_Static_assert(offsetof(struct convoy_initData_payload, aiSplineField64) == 0xA0, "convoy_initData_payload.aiSplineField64 offset");
_Static_assert(offsetof(struct convoy_initData_payload, factionSelector) == 0xA8, "convoy_initData_payload.factionSelector offset");

/** @brief Per-type shadow/params. Original: convoy_type_params (struct 1180). */
struct convoy_type_params
{
    float    shadowParam0;
    float    shadowParam1;
    float    shadowDimX;
    float    shadowDimY;
    float    shadowDimZ;
    float    shadowParam5;
    int16_t  shadowFlags;
    int16_t  _pad_1A;
};
_Static_assert(sizeof(struct convoy_type_params) == 28, "convoy_type_params must be 28 bytes");

/** @brief Per-type hardpoint anchors + aim limits. Original: convoy_type_anchors (struct 1181). */
struct convoy_type_anchors
{
    const char *anchorName[4];
    math_vec3 muzzleOffsetLocal[2];
    float    yawUpperLimit[2];
    float    yawLowerLimit[2];
    float    pitchUpperLimit[2];
    float    pitchLowerLimit[2];
    float    barrelRecoilDistance[2];
};
_Static_assert(sizeof(struct convoy_type_anchors) == 80, "convoy_type_anchors must be 80 bytes");

/** @brief Per-type muzzle offset + max aim cone. Original: convoy_muzzle_offsets (struct 1182). */
struct convoy_muzzle_offsets
{
    math_vec3 projectileScale;
    float    projectileSpeed;
};
_Static_assert(sizeof(struct convoy_muzzle_offsets) == 16, "convoy_muzzle_offsets must be 16 bytes");

/** @brief Convoy instance render-params blob (aliased through inst header). */

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern float    game_ElapsedSeconds_704268;
extern uint8_t  game_CutsceneActive_7041CF;

/* ================================================================== */
/*  convoy-owned rodata (convoy_globals.c).                           */
/* ================================================================== */

extern float convoy_LodDepths_5FDB30[2];
extern math_vec3 convoy_LocalForwardAxis_5FDB38;
extern struct convoy_type_params  convoy_TypeParams_5FDB48[3];
extern struct convoy_muzzle_offsets convoy_MuzzleOffsets_5FDBA0[3];
extern math_vec3 convoy_DualTurretMuzzleOffset_5FDBD0;
extern float    convoy_DualTurretSpeed_5FDBDC;
extern struct convoy_type_anchors convoy_TypeAnchors_5FDBE0[3];
extern float    convoy_LastTauntTime_64C3F0;

/* Model / anchor name literals. */
extern const char REB_TRANSPORT_5FDDC4[];
extern const char CARGO_V01_5FDDD4[];
extern const char R_COMBAT_5FDDE0[];
extern char       convoy_TurretAnchor_A7_5FDF10[4];
extern char       convoy_TurretAnchor_A8_5FDF14[4];
extern char       convoy_DualTurretAnchorA_5FDF18[4];
extern char       convoy_DualTurretAnchorB_5FDF1C[4];
extern char       convoy_TurretAnchor_A24_5FDF20[4];

/* Assertion source-file + condition-message constants. */
extern const char CONVOY_C_5FDD2C[];
extern const char SIZEOF_CONVOY_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FDD5C[];
extern const char CONVOY_C_5FDD90[];
extern const char ZERO_5FDDC0[];
extern const char CONVOY_C_5FDDEC[];
extern const char CONVOY_INST_NEQ_NULL_5FDE1C[];
extern const char CONVOY_C_5FDE34[];
extern const char SPLINE_NEQ_NULL_5FDE64[];
extern const char CONVOY_C_5FDE74[];
extern const char CONVOY_MOVESPEED_GT_ZERO_5FDEA4[];
extern const char CONVOY_C_5FDEC0[];
extern const char CONVOY_TRACKINGSPEED_GT_ZERO_5FDEF0[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance, const char *name,
                                                         struct hob_node **outScenePtr);
int __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name, int itemIdx,
                                             math_vec3 *dst, math_matrix4x3 *outMatrix, int useCallerMatrix);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* l3d / world */
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);

/* snd -- single-pointer __thiscall callees handled via __fastcall (ABI-identical). */
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);
int  __fastcall snd_StartLoopSource3D_58AD55(struct snd_3dSource *callerSlot, math_vec3 *position,
                                             math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                             int sourceFlags, int16_t soundId, uint16_t loopFlags,
                                             uint8_t minVol127, uint8_t maxVol127);
char __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);
char __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);

/* explosions / worldObjects / gsys */
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
void __stdcall gsys_free_584960(void *ptr);

/* sfxImpact / sfxJens / sfxHolger */
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnShockRing_47F9B6(int typeFlags, math_matrix4x3 *xform, void *colorWord,
                                                 float baseScale, float peakScale, float lifetime);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst);
struct game_mission_render_payload;
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub);
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt);
void __cdecl sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                               struct object_instance_hdr *inst,
                                               struct game_mission_render_payload *renderCtx);

/* shadows */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);

#include "speech/speech.h"   /* speech_PlayConditional_48B44B */

/* nop */
void __cdecl nop_NonArcadeHook_48AEEF(void);

#ifdef __cplusplus
}
#endif
