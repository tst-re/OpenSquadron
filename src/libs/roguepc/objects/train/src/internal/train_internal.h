#pragma once

/**
 * @file train_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        train.lib translation unit.
 *
 * train.lib is the AI-driven ground hover-train world entity (five variants:
 * tr_engine / tr_defense / tr_container / r_tr_engine / r_tr_cargo). It is an
 * INIT / DESTROY / TICK / RENDER / HIT / PING / ALLEGIANCE message state
 * machine driven by aiSys/ai/aiMovement, a spline-follow movement path with a
 * sine-wave body bob, a 3-anchor turret aim + fire pipeline (per-variant
 * engine / defense behaviour callbacks) with per-anchor recoil envelopes,
 * engine + motor loop audio, an attached ground shadow, a coach-link chain
 * walker/pinger for the multi-car heads, a vulnerable-hatch tex-anim one-shot
 * (ENGINE variant), and a type-keyed death -> smoke -> debris-descent ->
 * shock-ring cascade. It owns the per-spawn train_state on
 * message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate +
 * multiply, transform-point, acos, rotation-axes-from-angles,
 * orthonormalize) via math's public headers + a ProjectReference. Every other
 * callee -- object, message, viewport, aiSys/ai/aiMovement/mission, l3d, world,
 * snd, shadows, explosions, worldObjects, sfxImpact, sfxJens, texAnim,
 * particle, speech, nop, gsys -- is declared @c extern here and resolves at the
 * final EXE link.
 *
 * Original source file: Train.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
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

#include "train/train.h"
#include "gsys/log.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  decompiler pseudocode bit-pun helper macros (lvalue + rvalue)            */
/* ================================================================== */

#undef LODWORD
#undef LOBYTE
#define LODWORD(x) (*((uint32_t *)&(x)))
#define LOBYTE(x)  (*((uint8_t *)&(x)))

/* decompiler memcpy intrinsic. */
#define qmemcpy(dst, src, n) memcpy((dst), (src), (n))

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
/* MSG_EVENT_HIT | MSG_EVENT_DESTROY == 0x7 (target-ping relay). */
#define MSG_EVENT_PROJECTILE_COMMAND 0xAu

/** @brief weapons_ProjectileType values used by train hardpoints. */
#define WPN_TYPE_LASER_VARIANT_2 0x2
#define WPN_TYPE_MISSILE_HEAVY   0xB

/** @brief sfxImpact_shock_ring_type: full fire sphere. */
#define SHOCK_RING_SPHERE_FIRE 0x2

/** @brief speech_cue: player callout when the train is hit (imperial side). */
#define CUE_THIS_ISN_T_GONNA_WORK_349 0x15D

#include "speech/speech.h"   /* SPEECH_FLAG_DUCK_MUSIC, speech_PlayConditional_48B44B */

/** @brief l3d_object_type discriminants for coach cars (train chain walk). */
#define OBJTYPE_TRAIN_CAR_A  0x2F
#define OBJTYPE_TRAIN_CAR_B  0x30
#define OBJTYPE_TRAIN_CAR_C  0x31
#define OBJTYPE_REBEL_TRAIN_A 0x34
#define OBJTYPE_REBEL_TRAIN_B 0x35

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
 *        train writes are named). Original: shadows_state (struct 959).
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

_Static_assert(offsetof(struct ai_behavior_callback_slot, intervalBase) == 0x0, "ai_behavior_callback_slot.intervalBase at +0x0");
_Static_assert(offsetof(struct ai_behavior_callback_slot, intervalAfterTrigger) == 0x4, "ai_behavior_callback_slot.intervalAfterTrigger at +0x4");
_Static_assert(offsetof(struct ai_behavior_callback_slot, intervalJitterScale) == 0x8, "ai_behavior_callback_slot.intervalJitterScale at +0x8");
_Static_assert(offsetof(struct ai_behavior_callback_slot, cooldownTimer) == 0xC, "ai_behavior_callback_slot.cooldownTimer at +0xC");
_Static_assert(offsetof(struct ai_behavior_callback_slot, subTimer) == 0x10, "ai_behavior_callback_slot.subTimer at +0x10");
_Static_assert(offsetof(struct ai_behavior_callback_slot, powerScale) == 0x14, "ai_behavior_callback_slot.powerScale at +0x14");
_Static_assert(offsetof(struct ai_behavior_callback_slot, callback) == 0x18, "ai_behavior_callback_slot.callback at +0x18");
_Static_assert(offsetof(struct ai_behavior_callback_slot, maxCounter) == 0x1C, "ai_behavior_callback_slot.maxCounter at +0x1C");
_Static_assert(offsetof(struct ai_behavior_callback_slot, currentCounter) == 0x1E, "ai_behavior_callback_slot.currentCounter at +0x1E");
_Static_assert(offsetof(struct ai_behavior_callback_slot, cachedRayDistance) == 0x20, "ai_behavior_callback_slot.cachedRayDistance at +0x20");
_Static_assert(offsetof(struct ai_behavior_callback_slot, maxRange_x100) == 0x24, "ai_behavior_callback_slot.maxRange_x100 at +0x24");
_Static_assert(offsetof(struct ai_behavior_callback_slot, scalar_x100) == 0x26, "ai_behavior_callback_slot.scalar_x100 at +0x26");
_Static_assert(offsetof(struct ai_behavior_callback_slot, subCounter) == 0x28, "ai_behavior_callback_slot.subCounter at +0x28");
_Static_assert(offsetof(struct ai_behavior_callback_slot, rayClippedByTerrain) == 0x29, "ai_behavior_callback_slot.rayClippedByTerrain at +0x29");
_Static_assert(offsetof(struct ai_behavior_callback_slot, angleEncoded) == 0x2A, "ai_behavior_callback_slot.angleEncoded at +0x2A");
_Static_assert(offsetof(struct ai_behavior_callback_slot, active) == 0x2B, "ai_behavior_callback_slot.active at +0x2B");

/** @brief Particle emitter spawn descriptor. Original: particle_emitter_init (struct 975). */
struct particle_emitter_init
{
    float    visRadius;
    math_vec3 pos;
    math_vec3 baseVel;
    float    velRandomness;
    math_vec3 axisX;
    math_vec3 axisSide;
    float    spawnDiscRadius;
    int16_t  axisXSpreadDeg;
    int16_t  axisSideSpreadDeg;
    float    spawnRate;
    float    spawnRateRandom;
    float    spawnRateDecay;
    float    particleLifetime;
    float    particleLifetimeRand;
    float    drag;
    float    reserved58;
    float    reserved5C;
    int    (__cdecl *childHandler)(struct message_object *, uint16_t, void *);
    uint16_t *spriteFrameArray;
    void    *colorPaletteArray;
    uint8_t  spriteFrameCount;
    uint8_t  colorAnimFrameCount;
    uint16_t  spriteFrameRate;
    uint16_t baseSize;
    uint16_t endSize;
    uint16_t  particleCountdown;
    int16_t  _pad76;
    unsigned      halObjectFlags;
    uint16_t  flags;
    int16_t  _pad7E;
};
_Static_assert(sizeof(struct particle_emitter_init) == 128, "particle_emitter_init must be 128 bytes");
_Static_assert(offsetof(struct particle_emitter_init, axisSide) == 0x2C, "particle_emitter_init.axisSide @ +0x2C");
_Static_assert(offsetof(struct particle_emitter_init, spawnDiscRadius) == 0x38, "particle_emitter_init.spawnDiscRadius @ +0x38");
_Static_assert(offsetof(struct particle_emitter_init, axisXSpreadDeg) == 0x3C, "particle_emitter_init.axisXSpreadDeg @ +0x3C");
_Static_assert(offsetof(struct particle_emitter_init, axisSideSpreadDeg) == 0x3E, "particle_emitter_init.axisSideSpreadDeg @ +0x3E");
_Static_assert(offsetof(struct particle_emitter_init, drag) == 0x54, "particle_emitter_init.drag @ +0x54");
_Static_assert(offsetof(struct particle_emitter_init, reserved58) == 0x58, "particle_emitter_init.reserved58 @ +0x58");
_Static_assert(offsetof(struct particle_emitter_init, reserved5C) == 0x5C, "particle_emitter_init.reserved5C @ +0x5C");
_Static_assert(offsetof(struct particle_emitter_init, childHandler) == 0x60, "particle_emitter_init.childHandler @ +0x60");
_Static_assert(offsetof(struct particle_emitter_init, spriteFrameRate) == 0x6E, "particle_emitter_init.spriteFrameRate @ +0x6E");
_Static_assert(offsetof(struct particle_emitter_init, particleCountdown) == 0x74, "particle_emitter_init.particleCountdown @ +0x74");
_Static_assert(offsetof(struct particle_emitter_init, halObjectFlags) == 0x78, "particle_emitter_init.halObjectFlags @ +0x78");
_Static_assert(offsetof(struct particle_emitter_init, flags) == 0x7C, "particle_emitter_init.flags @ +0x7C");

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
 * train_EngineFireMissile_4B2D49 sends command 0 (lock on) to a heavy
 * missile.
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

/** @brief MSG_EVENT_COMMAND coach-release ping for
 *  train_PingCoachChain_4B4E00. Decomp shows a3[6]/v2 as two separate
 *  locals, one contiguous 25-byte range; train.c's own handler reads the
 *  tag at data+24 (case 0xA -> debrisFlag=1). */
struct train_coach_release_ping
{
    int32_t slots[6]; /* +0x00 -- decomp a3[0..5], never written upstream */
    uint8_t tag;      /* +0x18 -- decomp v2, always 10 (0xA) here */
    uint8_t _pad[3];
};

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief Train AI-scratch overlay (aiVars->typeState reinterpretation; the
 *        224-byte block attached by aiSys_AttachToCraft). This type name is
 *        shared with convoy.lib (which mirrors the audio-source region only).
 *        Original: train_aiState (struct 1229).
 */
struct train_aiState
{
    float    bobPhase;
    float    bobRate;
    float    trackingSpeed;
    float    moveSpeed;
    float    recoilTime[3];
    float    recoilOffset[3];
    struct snd_3dSource audioMotor;        /* +0x28 */
    struct snd_3dSource audioEngine;       /* +0x6C */
    uint8_t  motorLoopActive;
    uint8_t  engineLoopActive;
    uint8_t  engineDebounceTimer;
    uint8_t  hatchOpenSearchActive;
    struct ai_behavior_callback_slot missileCallback;
};
_Static_assert(sizeof(struct train_aiState) == 224, "train_aiState must be 224 bytes");

/* ================================================================== */
/*  train per-spawn state + module-constant blocks (owned typedefs)   */
/* ================================================================== */

/** @brief Train variant. Original: train_variant_kind (struct 1230). */
enum train_variant_kind
{
    TRAIN_VARIANT_ENGINE    = 0x0,
    TRAIN_VARIANT_DEFENSE   = 0x1,
    TRAIN_VARIANT_CONTAINER = 0x2,
    TRAIN_VARIANT_R_ENGINE  = 0x3,
    TRAIN_VARIANT_R_CARGO   = 0x4,
};

/** @brief Train lifecycle phase. Original: train_state_machine (struct 1231). */
enum train_state_machine
{
    TRAIN_STATE_INITIAL   = 0x0,
    TRAIN_STATE_RUNNING   = 0x1,
    TRAIN_STATE_DYING     = 0x2,
    TRAIN_STATE_DESTROYED = 0x3,
    TRAIN_STATE_DEBRIS    = 0x4,
};

/** @brief Train level-node init payload. Original: train_def (struct 1228). */
struct train_def
{
    struct ai_spline_object_def base;      /* hitPoints @6C, deathFx @70, despawn @88, path @8C, followParams @90 */
    float    bobAmplitude;
    int      faction;
    int      extraGroupFlag;
    struct worldObjects_game_event killCreditAux2;
    int      hpPerCraft[1];
    struct mission_gate missionGate_engineHp;
    int      numLnkCoachLinks_defense;
    float    perCraftTrackingSpeed[1];
    float    perCraftAimAngleA[1];
    float    perCraftAimAngleB[1];
    float    behaviorCallbackPrimary_intervalBase;
    float    behaviorCallbackPrimary_intervalAfterTrigger;
    float    behaviorCallbackPrimary_intervalJitterScale;
    float    behaviorCallbackPrimary_cooldownStart;
    float    perCraftMaxTurnAngleSec[1];
    char     _pad_F8[8];
    float    perCraftConeInner[1];
    float    perCraftConeOuter[1];
    float    behaviorCallbackMissile_intervalBase;
    float    behaviorCallbackMissile_intervalAfterTrigger;
    float    behaviorCallbackMissile_intervalJitterScale;
    float    behaviorCallbackMissile_cooldownStart;
    char     _pad_118[4];
    struct mission_gate missionGate_hpDefense;
    struct mission_gate missionGate_cone;
    int      numLnkCoachLinks_engine;
    int      coachLinkOffset_engine;
};
_Static_assert(sizeof(struct train_def) == 316, "train_def must be 316 bytes");

/** @brief Per-spawn train runtime state. Original: train_state (struct 1232). */
struct train_state
{
    struct object_vars_hdr base;           /* pose @0, inst @0x30 */
    struct train_def *l3dParam;            /* +0x34 */
    struct aiSys_AiVars *aiVars;           /* +0x38 */
    struct object_part *partIdA[3];        /* +0x3C */
    struct object_part *partIdB[3];        /* +0x48 */
    struct object_part *partIdC[3];        /* +0x54 */
    struct hob_node *nodeA[3];             /* +0x60 */
    struct hob_node *nodeB[3];             /* +0x6C */
    struct hob_node *nodeC[3];             /* +0x78 */
    float    scaledBoundRadius;            /* +0x84 */
    float    baseScale;                    /* +0x88 */
    float    turretYaw[3];                 /* +0x8C */
    float    turretPitch[3];               /* +0x98 */
    struct shadows_state *shadow;          /* +0xA4 */
    int16_t  msgGroupIds[4];               /* +0xA8 */
    int8_t   outOfCameraTicks;             /* +0xB0 */
    uint8_t  ionDisabled;                  /* +0xB1 */
    uint8_t  variantKind;                  /* +0xB2 (enum train_variant_kind) */
    int8_t   deathCounter;                 /* +0xB3 */
    int16_t  state;                        /* +0xB4 (enum train_state_machine) */
    int16_t  missileAnchorCycle;           /* +0xB6 */
    float    debrisFallSpeed;              /* +0xB8 */
    float    debrisSpinAngle;              /* +0xBC */
    float    smokeTimer;                   /* +0xC0 */
    int8_t   smokeIntervalSeed;            /* +0xC4 */
    int8_t   smokeActive;                  /* +0xC5 */
    int8_t   debrisFlag;                   /* +0xC6 */
    int8_t   hatchAnimState;               /* +0xC7 */
    uint16_t HatchAnimID;                  /* +0xC8 */
    uint16_t LinkID[16];                   /* +0xCA */
    int8_t   linkActive[16];               /* +0xEA */
    int16_t  numCoachLinks;                /* +0xFA */
    int8_t   coachReadyCounter;            /* +0xFC */
    int8_t   coachSealedFlag;              /* +0xFD */
    char     pad_FE[2];                    /* +0xFE */
};
_Static_assert(sizeof(struct train_state) == 256, "train_state must be 256 bytes");

/** @brief Per-variant shadow config. Original: train_shadow_config (struct 1234). */
struct train_shadow_config
{
    float    fadeHeight;
    float    lightSlant;
    float    sizeY;
    float    sizeX;
    float    axialOffset;
    float    alphaScale;
    uint16_t shadowTextureId;
    int16_t  _pad_1A;
};
_Static_assert(sizeof(struct train_shadow_config) == 28, "train_shadow_config must be 28 bytes");

/** @brief Per-variant anchor + aim/recoil config. Original: train_variant_config (struct 1233). */
struct train_variant_config
{
    char    *anchorNameA[3];
    char    *anchorNameB[3];
    char    *anchorNameC[3];
    math_vec3 targetOffset[3];
    float    restAngle[3];
    float    yawHardLimit[3];
    float    yawHardLimitNeg[3];
    float    pitchHardLimit[3];
    float    pitchHardLimitNeg[3];
    float    recoilAmplitude[3];
};
_Static_assert(sizeof(struct train_variant_config) == 144, "train_variant_config must be 144 bytes");

/** @brief Train instance render-params blob (aliased through inst header). */

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern float    game_ElapsedSeconds_704268;
extern uint8_t  game_CutsceneActive_7041CF;
extern uint8_t  mission_GameSystemFlags_70547F[129];
extern int      mission_Counters_70525C[129];
extern struct l3d_LevelData *l3d_LevelData_704040;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern uint16_t *particle_MaterialList_704CC4;
extern void    *particle_ColorPalette_704CC8;

/* ================================================================== */
/*  train-owned rodata (train_globals.c).                             */
/* ================================================================== */

extern float train_LodDepths_5FF908[2];
extern math_vec3 train_ForwardAxisSentinel_5FF910;
extern struct train_shadow_config  train_ShadowConfig_5FF920[5];
extern math_vec3 train_AnchorSpread_5FF9B0[5][4];
extern struct train_variant_config train_VariantConfig_5FFAA0[5];
extern float    train_RebelLastSpeechTime_64C3F8;
extern float    train_ImpLastSpeechTime_64C3FC;

/* Model / anchor / animation name literals. */
extern const char TR_ENGINE_5FFE6C[];
extern const char TR_DEFENSE_5FFE78[];
extern const char TR_CONTAINER_5FFE84[];
extern const char R_TR_ENGINE_5FFE94[];
extern const char R_TR_CARGO_5FFEA0[];
extern const char R_TR_DST_600230[];
extern const char TR_DESTRO_60023C[];
extern const char IMP_STUFF_TRAINHATCH_PATH_5FFEF0[];
extern const char TRN_ENG_TOPMAIN_5FFF08[];
extern char aA_10[4];
extern char aB_11[4];
extern char aC_0[4];
extern const char aA_11[];
extern const char aB_12[];
extern const char aA_12[];
extern const char aB_13[];
extern char aC_1[4];

/* Assertion source-file + condition-message + zero constants. */
extern const char TRAIN_C_5FFDD4[];
extern const char SIZEOF_TRAIN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FFE04[];
extern const char TRAIN_C_5FFE38[];
extern const char a0_2[];
extern const char TRAIN_C_5FFEAC[];
extern const char TRAIN_INST_NEQ_NULL_5FFEDC[];
extern const char TRAIN_C_5FFF18[];
extern const char TRAIN_HATCHANIMID_NEQ_TEX_ANIM_ERROR_5FFF48[];
extern const char TRAIN_C_5FFF70[];
extern const char SPLINE_NEQ_NULL_5FFFA0[];
extern const char TRAIN_C_5FFFB0[];
extern const char USER_MOVESPEED_GT_ZERO_5FFFE0[];
extern const char TRAIN_C_5FFFF8[];
extern const char USER_TRACKINGSPEED_GT_ZERO_600028[];
extern const char TRAIN_C_600044[];
extern const char USER_TRACKINGSPEED_GT_ZERO_600074[];
extern const char TRAIN_C_6000B0[];
extern const char TRAIN_L3DPARAM_NUM_LNK_COACHLINKS_LTEQ_ONE_6000E0[];
extern const char TRAIN_C_60010C[];
extern const char P_NUM_LNK_COACHLINKS_LTEQ_ONE_60013C[];
extern const char TRAIN_C_600158[];
extern const char LNK_CAT_EQ_L3D_CAT_TYPE_GEOMETRY_600188[];
extern const char TRAIN_C_6001AC[];
extern const char TRAIN_LINKID_I_NEQ_NODE_NIL_6001DC[];
extern const char TRAIN_C_6001FC[];
extern const char a0_3[];
extern const char TRAIN_C_600248[];
extern const char TRAIN_INST_600278[];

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
struct message_object *__cdecl message_GetById_46E422(uint16_t id);

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* l3d / world */
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);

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
void __cdecl explosions_SpawnIonFlashSmall_4C3068(const math_vec3 *origin, float scale);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
void __stdcall gsys_free_584960(void *ptr);

/* sfxImpact / sfxJens */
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
void __cdecl sfxJens_GetTargetBoundsAtMessage_4842B8(uint16_t targetMsgId, math_vec3 *outExtents,
                                                     math_vec3 *outCenterLocal);
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance);
void __cdecl sfxJens_SpawnIonImpact_4844CE(math_vec3 *origin, int16_t targetMsgId, float intensity,
                                           char spawnTrail);

/* shadows */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);

/* texAnim */
uint16_t __cdecl texAnim_LoadAnimation_48C617(char *materialName, char *resourcePath);
void __cdecl texAnim_SetAnimParams_48C451(uint16_t index, float speed, uint16_t flags);
void __cdecl texAnim_SetAnimSpeed_48C4B3(uint16_t index, float speed);

/* particle */
void __cdecl particle_SetupForSpawn_474B52(struct particle_emitter_init *blob, math_pose *baseXform, int reserved);
uint16_t __cdecl particle_SpawnEmitter_473344(struct particle_emitter_init *initData);
void __cdecl particle_BindTarget_473404(uint16_t emitterId, uint16_t targetId, math_vec3 *targetOffset,
                                        float velocityScale);

/* nop */
void __cdecl nop_NonArcadeHook_48AEEF(void);

#ifdef __cplusplus
}
#endif
