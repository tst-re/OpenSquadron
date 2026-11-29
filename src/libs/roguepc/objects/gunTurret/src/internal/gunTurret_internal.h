#pragma once

/**
 * @file gunTurret_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        gunTurret.lib translation unit.
 *
 * gunTurret.lib is the AI-driven emplaced gun-turret ground entity with five
 * variants (i_gtu / i_mtu / megaturret / r_tur / b_ttu): an INIT/DESTROY/TICK/
 * RENDER/HIT state machine driven by aiSys/ai, per-frame yaw+pitch barrel slew
 * toward the AI target, a per-variant fire behavior (dual laser / single laser /
 * missiles), a muzzle-recoil cosmetic envelope, a motor-loop 3D sound, and a
 * lethal-hit debris/explosion cascade with a destroyed-model swap. It owns the
 * per-spawn gturret_object_vars on message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos) via math's public headers + a ProjectReference. Every
 * other callee -- object, message, aiSys/ai/mission, l3d, snd, explosions,
 * weapons, worldObjects, sfxImpact, sfxJens -- is declared @c extern here and
 * resolves at the final EXE link.
 *
 * Original source file: GunTurret.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "object/entity.h"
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
#include "aiSys/aiSys.h"
#include "aiSys/aiSys_types.h"

#include "gunTurret/gunTurret.h"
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

/* message_event_type values come from message/message.h (MSG_EVENT_*). */

/** @brief weapons_ProjectileType constants used by the turret fire paths. */
#define WPN_TYPE_LASER_BASIC     0x0
#define WPN_TYPE_LASER_VARIANT_2 0x2
#define WPN_TYPE_MISSILE_HEAVY   0xB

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


/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief Gun-turret level-node definition. Original: gturret_node_def (216 B).
 *
 * The per-craft arrays (*PerCraft, primary / secondary cone and range) are
 * declared [1] in the source type but indexed by game_DifficultyIndex_705508
 * (always 0 on PC). The weapon fields at +0xC0..+0xD7 are read with two
 * layouts: i_mtu uses ammo @C0, alternate @C4, ping @C8, frames @CC, height
 * @D0; b_ttu uses missile enable @C0 and the same layout shifted by +4.
 */
struct gturret_node_def
{
    struct ai_object_def base;            /* header @0, hitPoints @6C, deathFx @70 */
    char     pad88[4];                    /* +0x88 */
    int      factionId;                   /* +0x8C */
    int      reAllegianceFlag;            /* +0x90 */
    int      primaryTargetCategory;       /* +0x94 */
    float    primaryConeAngleDeg[1];      /* +0x98 */
    float    trackingSpeedPerCraft[1];    /* +0x9C */
    float    primaryRange[1];             /* +0xA0 */
    float    secondaryConeAngleDeg[1];    /* +0xA4 */
    float    secondaryRange[1];           /* +0xA8 */
    struct ai_behavior_callback_params callbackParams; /* +0xAC */
    float    fireRatePerCraft[1];         /* +0xBC aim jitter (deg), initAngle of the fire callback */
    int      weaponField_C0;              /* +0xC0 */
    int      weaponField_C4;              /* +0xC4 */
    int      weaponField_C8;              /* +0xC8 */
    int      weaponField_CC;              /* +0xCC */
    float    weaponField_D0;              /* +0xD0 */
    float    weaponField_D4;              /* +0xD4 */
};
_Static_assert(sizeof(struct gturret_node_def) == 216, "gturret_node_def must be 216 bytes");
_Static_assert(offsetof(struct gturret_node_def, factionId) == 0x8C, "gturret_node_def.factionId at +0x8C");
_Static_assert(offsetof(struct gturret_node_def, primaryTargetCategory) == 0x94, "gturret_node_def.primaryTargetCategory at +0x94");
_Static_assert(offsetof(struct gturret_node_def, primaryConeAngleDeg) == 0x98, "gturret_node_def.primaryConeAngleDeg at +0x98");
_Static_assert(offsetof(struct gturret_node_def, trackingSpeedPerCraft) == 0x9C, "gturret_node_def.trackingSpeedPerCraft at +0x9C");
_Static_assert(offsetof(struct gturret_node_def, secondaryRange) == 0xA8, "gturret_node_def.secondaryRange at +0xA8");
_Static_assert(offsetof(struct gturret_node_def, callbackParams) == 0xAC, "gturret_node_def.callbackParams at +0xAC");
_Static_assert(offsetof(struct gturret_node_def, fireRatePerCraft) == 0xBC, "gturret_node_def.fireRatePerCraft at +0xBC");
_Static_assert(offsetof(struct gturret_node_def, weaponField_C0) == 0xC0, "gturret_node_def.weaponField_C0 at +0xC0");
_Static_assert(offsetof(struct gturret_node_def, weaponField_D4) == 0xD4, "gturret_node_def.weaponField_D4 at +0xD4");

/** @brief Per-variant pitch-range clamp pair. Original: gturret_pitch_limit_pair (struct 1188). */
struct gturret_pitch_limit_pair
{
    float maxDownDeg;
    float negMaxUpDeg;
};
_Static_assert(sizeof(struct gturret_pitch_limit_pair) == 8, "gturret_pitch_limit_pair must be 8 bytes");

/** @brief Per-spawn gun-turret runtime state. Original: gturret_object_vars (struct 1187). */
struct gturret_object_vars
{
    struct object_vars_hdr base;          /* pose @0, inst @0x30 */
    struct gturret_node_def *def;
    struct aiSys_AiVars *aiHandle;
    struct object_part *bodyPart;
    struct object_part *gunsPart;
    struct object_part *barrelsPart;
    struct hob_node *bodyHob;
    struct hob_node *gunsHob;
    struct hob_node *barrelsHob;
    float    scaleRatio;
    float    scaledBoundRadius;
    float    yawDeg;
    float    pitchDeg;
    uint16_t msgGroupIds[4];              /* +0x64 [0] group 14, [1] faction, [2] faction target, [3] re-allegiance or 0xFFFF */
    int      farTicks;                    /* +0x6C ticks out of active-camera range */
    uint16_t variantId;
    uint16_t stateMachine;
    uint16_t fireToggle;
    char     pad76[2];
    float    trackingSpeed;
    float    recoilPhase;
    float    recoilIntensity;
    float    dyingBurstTimer;
    int      dyingDebrisCounter;
    struct snd_3dSource motorLoopSrc;
    uint16_t motorPitchWheel;
    uint8_t  motorIsPlaying;
    char     padD3[1];
};
_Static_assert(sizeof(struct gturret_object_vars) == 212, "gturret_object_vars must be 212 bytes");
_Static_assert(offsetof(struct gturret_object_vars, def) == 0x34, "gturret_object_vars.def at +0x34");
_Static_assert(offsetof(struct gturret_object_vars, aiHandle) == 0x38, "gturret_object_vars.aiHandle at +0x38");
_Static_assert(offsetof(struct gturret_object_vars, scaleRatio) == 0x54, "gturret_object_vars.scaleRatio at +0x54");
_Static_assert(offsetof(struct gturret_object_vars, msgGroupIds) == 0x64, "gturret_object_vars.msgGroupIds at +0x64");
_Static_assert(offsetof(struct gturret_object_vars, farTicks) == 0x6C, "gturret_object_vars.farTicks at +0x6C");
_Static_assert(offsetof(struct gturret_object_vars, variantId) == 0x70, "gturret_object_vars.variantId at +0x70");
_Static_assert(offsetof(struct gturret_object_vars, trackingSpeed) == 0x78, "gturret_object_vars.trackingSpeed at +0x78");
_Static_assert(offsetof(struct gturret_object_vars, dyingDebrisCounter) == 0x88, "gturret_object_vars.dyingDebrisCounter at +0x88");
_Static_assert(offsetof(struct gturret_object_vars, motorLoopSrc) == 0x8C, "gturret_object_vars.motorLoopSrc at +0x8C");
_Static_assert(offsetof(struct gturret_object_vars, motorPitchWheel) == 0xD0, "gturret_object_vars.motorPitchWheel at +0xD0");
_Static_assert(offsetof(struct gturret_object_vars, motorIsPlaying) == 0xD2, "gturret_object_vars.motorIsPlaying at +0xD2");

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
 * gunTurret_FireMissilesIMTU_49F557 / gunTurret_FireMissilesBTTU_49F97A
 * send command 0 (lock on) to a heavy missile.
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
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern uint8_t  mission_ByteRegs_7041C0[8];
extern int      game_levelId_704264;

/* gunTurret-owned rodata (gunTurret_globals.c). */
extern math_vec3 gturret_forward_axis_local_5FE1D8;
extern math_vec3 gturret_projectile_spawn_offset_5FE1E8;
extern float     gturret_pitch_lead_offsets_5FE1F8[5];
extern struct gturret_pitch_limit_pair gturret_pitch_limits_5FE210[5];

/* Anchor-name strings: inline 4-byte char arrays in .data, NOT pointers.
 * the decompiler's `= &unk_625F61` rendering is the pointer-bytes-instead-of-table
 * artefact -- see the byte dump in gunTurret_globals.c. Every anchor is
 * "a_b" except rtur, which is "a". */
extern char gturret_anchor_default_left_5FE4F8[4];
extern char gturret_anchor_default_right_5FE4FC[4];
extern char gturret_anchor_rtur_5FE500[4];
extern char gturret_anchor_imtu_left_5FE504[4];
extern char gturret_anchor_imtu_right_5FE508[4];
extern char gturret_anchor_bttu_default_left_5FE50C[4];
extern char gturret_anchor_bttu_default_right_5FE510[4];
extern char gturret_anchor_bttu_active_left_5FE514[4];
extern char gturret_anchor_bttu_active_right_5FE518[4];

/* HOB model-name literals. */
extern const char I_GTU_HI_5FE2A0[];
extern const char I_GTU_HI_DST_5FE2AC[];
extern const char I_MTU_HI_5FE2BC[];
extern const char I_GTU_HI_DST_5FE2C8[];
extern const char MEGATURRET_5FE2D8[];
extern const char MEGATURDST_5FE2E4[];
extern const char R_TUR_HI_5FE2F0[];
extern const char R_TUR_DST_5FE2FC[];
extern const char B_TTU_HI_5FE308[];
extern const char B_TTU_DST_5FE314[];
extern const char TOP_TRAN_5FE36C[];
extern const char BARREL_T_5FE378[];
extern const char ROHR_TRA_5FE384[];
extern const char TOP_TRAN_5FE390[];
extern const char BARREL_T_5FE39C[];
extern const char BARRELS_5FE3A8[];
extern const char MEGATURDST_5FE51C[];
extern const char R_TUR_DST_5FE528[];
extern const char B_TTU_DST_5FE534[];
extern const char I_GTU_HI_DST_5FE540[];

/* Assertion source-file + condition-message constants. */
extern const char GUN_TURRET_C_5FE238[];
extern const char SIZEOF_GTURRET_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FE26C[];
extern const char GUN_TURRET_C_5FE320[];
extern const char TURRET_INST_NEQ_NULL_5FE354[];
extern const char GUN_TURRET_C_5FE3B0[];
extern const char TURRET_TNODE_BODY_NEQ_NULL_5FE3E4[];
extern const char GUN_TURRET_C_5FE400[];
extern const char TURRET_TNODE_GUNS_NEQ_NULL_5FE434[];
extern const char GUN_TURRET_C_5FE450[];
extern const char TURRET_TNODE_BARRELS_NEQ_NULL_5FE484[];
extern const char GUN_TURRET_C_5FE4A4[];
extern const char TURRET_TRACKINGSPEED_LT_ZERO_5FE4D8[];
extern const char GUN_TURRET_C_5FE550[];
extern const char TURRET_INST_5FE584[];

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

/* aiSys / ai / mission */
struct message_object;
struct ai_event7_relay_payload;

/* l3d */
int __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);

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
int  __fastcall snd_GetVoiceId_58AE40(struct snd_3dSource *sourceSlot);
int  __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(unsigned int vidHandle, uint16_t pitch14);

/* explosions / weapons / worldObjects */
uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const math_vec3 *origin);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
uint16_t __cdecl weapons_SpawnTileLightColored_4C3CC8(const math_vec3 *worldPos, uint8_t colorBaseIdx);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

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
