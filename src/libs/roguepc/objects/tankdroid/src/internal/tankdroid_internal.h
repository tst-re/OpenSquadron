#pragma once

/**
 * @file tankdroid_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        tankdroid.lib translation unit.
 *
 * tankdroid.lib is the AI-driven Imperial tank-droid ground entity: an INIT/
 * DESTROY/TICK/RENDER/HIT/event-7/COMMAND message state machine driven by
 * aiSys/ai/aiMovement, a turret-yaw + barrel-pitch aim pipeline with a recoil
 * envelope, primary/secondary blaster fire callbacks, engine + motor loop
 * audio sources, and a debris/explosion death cascade. It owns the per-spawn
 * tankdroid_state on message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos, rotation-axes-from-angles) via math's public headers +
 * a ProjectReference. Every other callee -- object, message, aiSys/ai/
 * aiMovement/mission, l3d, snd, shadows, explosions, weapons, worldObjects,
 * sfxImpact, sfxJens, nop -- is declared @c extern here and resolves at the
 * final EXE link.
 *
 * Original source file: Tankdroid.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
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

#include "tankdroid/tankdroid.h"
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
#define MSG_EVENT_COMMAND 0x9u
#define MSG_EVENT_7                  0x7u
#define MSG_EVENT_PROJECTILE_COMMAND 0xAu

/** @brief weapons_ProjectileType: laser variant 2 (tank-droid blaster). */
#define WPN_TYPE_LASER_VARIANT_2 0x2

/* ================================================================== */
/*  tankdroid state-machine enum (owned typedef)                      */
/* ================================================================== */

/** @brief Per-spawn AI life state. Original: tankdroid_state_machine. */
enum tankdroid_state_machine
{
    TDROID_STATE_IDLE     = 0x0,
    TDROID_STATE_TRACKING = 0x1,
    TDROID_STATE_DYING    = 0x2,
};

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct raytest_shape_entry;

/** @brief 3D positional audio source. Original: snd_3dSource (68 B). */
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
 * tankdroid_FireWeaponWorker_4AD5B4 sends command 2 (value, mode) to a laser.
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

/* ================================================================== */
/*  Level definition + per-spawn state (owned typedefs)               */
/* ================================================================== */

/**
 * @brief Tank-droid level-object definition (216 B). Original: tankdroid_def.
 *
 * The difficulty-indexed fields are read as (&field)[game_DifficultyIndex_705508],
 * walking into the following fields for a non-zero index, as the binary does.
 */
struct tankdroid_def
{
    struct ai_spline_object_def base;             /* +0x00 header, hitPoints @6C, deathFx @70, pathNameOffset @8C, followParams @90 */
    struct ground_target_cfg target;              /* +0xA0 faction, hasSecondaryGroup, target categories */
    struct ground_target_cones cones;             /* +0xB0 search cones, trackingSpeed @B8 */
    struct ai_behavior_callback_params fireCallback; /* +0xC4 timing of both fire callback slots */
    float    aimMaxTurnDeg[1];                    /* +0xD4 secondary-gun turn limit and custom-cone angle */
};
_Static_assert(sizeof(struct tankdroid_def) == 216, "tankdroid_def must be 216 bytes");
_Static_assert(offsetof(struct tankdroid_def, base.base.deathFx) == 0x70, "tankdroid_def.deathFx at +0x70");
_Static_assert(offsetof(struct tankdroid_def, base.pathNameOffset) == 0x8C, "tankdroid_def.pathNameOffset at +0x8C");
_Static_assert(offsetof(struct tankdroid_def, base.followParams) == 0x90, "tankdroid_def.followParams at +0x90");
_Static_assert(offsetof(struct tankdroid_def, target) == 0xA0, "tankdroid_def.target at +0xA0");
_Static_assert(offsetof(struct tankdroid_def, cones) == 0xB0, "tankdroid_def.cones at +0xB0");
_Static_assert(offsetof(struct tankdroid_def, cones.trackingSpeed) == 0xB8, "tankdroid_def.cones.trackingSpeed at +0xB8");
_Static_assert(offsetof(struct tankdroid_def, fireCallback) == 0xC4, "tankdroid_def.fireCallback at +0xC4");
_Static_assert(offsetof(struct tankdroid_def, aimMaxTurnDeg) == 0xD4, "tankdroid_def.aimMaxTurnDeg at +0xD4");

/** @brief Per-spawn tank-droid runtime state (256 B). Original: tankdroid_state. */
struct tankdroid_state
{
    struct object_vars_hdr base;     /* +0x00 pose, inst @0x30 */
    struct tankdroid_def *def;       /* +0x34 */
    struct aiSys_AiVars *aiVars;     /* +0x38 */
    struct object_part *tnode_guns;  /* +0x3C */
    struct object_part *tnode_barrels; /* +0x40 */
    struct hob_node *nodeGuns;       /* +0x44 */
    struct hob_node *nodeBarrels;    /* +0x48 */
    float    scaledBoundRadius;      /* +0x4C */
    float    scale;                  /* +0x50 */
    float    turretYaw;              /* +0x54 */
    float    turretPitch;            /* +0x58 */
    float    field5C;                /* +0x5C turret pivot height offset subtracted from the local target y */
    uint16_t msgGroupIds[4];         /* +0x60 0xFFFF = slot unused */
    struct snd_3dSource audioMotor;  /* +0x68 */
    struct snd_3dSource audioEngine; /* +0xAC */
    uint8_t  motorLoopActive;        /* +0xF0 */
    uint8_t  engineLoopActive;       /* +0xF1 */
    int8_t   outOfCameraTicks;       /* +0xF2 off-camera tick counter (signed compare) */
    uint8_t  state;                  /* +0xF3 tankdroid_state_machine */
    float    trackingSpeed;          /* +0xF4 */
    float    recoilTime;             /* +0xF8 */
    float    recoilOffset;           /* +0xFC */
};
_Static_assert(sizeof(struct tankdroid_state) == 256, "tankdroid_state must be 256 bytes");
_Static_assert(offsetof(struct tankdroid_state, def) == 0x34, "tankdroid_state.def at +0x34");
_Static_assert(offsetof(struct tankdroid_state, aiVars) == 0x38, "tankdroid_state.aiVars at +0x38");
_Static_assert(offsetof(struct tankdroid_state, field5C) == 0x5C, "tankdroid_state.field5C at +0x5C");
_Static_assert(offsetof(struct tankdroid_state, msgGroupIds) == 0x60, "tankdroid_state.msgGroupIds at +0x60");
_Static_assert(offsetof(struct tankdroid_state, audioMotor) == 0x68, "tankdroid_state.audioMotor at +0x68");
_Static_assert(offsetof(struct tankdroid_state, audioEngine) == 0xAC, "tankdroid_state.audioEngine at +0xAC");
_Static_assert(offsetof(struct tankdroid_state, motorLoopActive) == 0xF0, "tankdroid_state.motorLoopActive at +0xF0");
_Static_assert(offsetof(struct tankdroid_state, outOfCameraTicks) == 0xF2, "tankdroid_state.outOfCameraTicks at +0xF2");
_Static_assert(offsetof(struct tankdroid_state, state) == 0xF3, "tankdroid_state.state at +0xF3");
_Static_assert(offsetof(struct tankdroid_state, trackingSpeed) == 0xF4, "tankdroid_state.trackingSpeed at +0xF4");
_Static_assert(offsetof(struct tankdroid_state, recoilOffset) == 0xFC, "tankdroid_state.recoilOffset at +0xFC");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;

/* tankdroid-owned rodata (tankdroid_globals.c). */
extern float    tankdroid_LodDistances_5FF4A0[2];
extern math_vec3 tankdroid_ForwardAxis_5FF4A8;
extern math_vec3 tankdroid_PrimaryProjectileScale_5FF4B8;
extern math_vec3 tankdroid_SecondaryProjectileScale_5FF4C8;

/* HOB model / node / anchor name literals. */
extern char TANKDROID_5FF53C[10];
extern char TOPTRNS_5FF594[8];
extern char BARRELTR_5FF5EC[9];
extern char aA_9[2];
extern char aB_10[2];

/* Assertion source-file + condition-message constants. */
extern const char TANKDROID_C_5FF4D4[];
extern const char SIZEOF_TDROID_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FF508[];
extern const char TANKDROID_C_5FF548[];
extern const char TDROID_INST_NEQ_NULL_5FF57C[];
extern const char TANKDROID_C_5FF59C[];
extern const char TDROID_TNODE_GUNS_NEQ_NULL_5FF5D0[];
extern const char TANKDROID_C_5FF5F8[];
extern const char TDROID_TNODE_BARRELS_NEQ_NULL_5FF62C[];
extern const char TANKDROID_C_5FF64C[];
extern const char SPLINE_NEQ_NULL_5FF680[];
extern const char TANKDROID_C_5FF690[];
extern const char TDROID_TRACKINGSPEED_GT_ZERO_5FF6C4[];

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

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* l3d: l3d/l3d.h (via aiSys/aiSys_types.h). */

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

/* shadows / explosions / weapons / worldObjects / nop */
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
void __cdecl nop_NonArcadeHook_48AEEF(void);

/* sfxImpact / sfxJens */
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);

#ifdef __cplusplus
}
#endif
