#pragma once

/**
 * @file worldDevastator_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        worldDevastator.lib translation unit.
 *
 * worldDevastator.lib is the AI-driven Imperial World Devastator superweapon
 * boss: a large multi-component vehicle entity built from a parent hull
 * (worldDevastator_state), up to 32 WGUN turret children, 1 WGEN shield-
 * generator child, 4 VORTEX energy-beam children, and 4 WSHLD shield-panel
 * children. It drives a 5-state lifecycle (initial / running / dying-freefall /
 * destroyed-spin / despawning), spline-follow AI, a vacuum tractor-beam pull,
 * progressive swing-fall as vortices die, a full crash-and-debris cascade, and
 * per-turret fire-control callbacks.
 *
 * It uses math.lib (matrix build / multiply / invert / rotate / translate /
 * scale / identity, build-from-compact + inverse, quat build + rotate + slerp,
 * vec3 dot / cross / length / normalize, acos, rotation-axes-from-angles) via
 * math's public headers + a ProjectReference. Every other callee -- object,
 * message, aiSys/ai/aiMovement/mission, camera, craft, world, l3d, snd, gsys,
 * shield, particle, explosions, weapons, worldObjects, sfxHolger, sfxImpact,
 * sfxJens, shadows sub_* -- is declared @c extern here and resolves at the
 * final EXE link.
 *
 * Original source file: WorldDevastator.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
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
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"

#include "worldDevastator/worldDevastator.h"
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
/*  decompiler pseudocode bit-pun helper macros (lvalue-capable)             */
/* ================================================================== */

#define LODWORD(x)  (*((uint32_t *)&(x)))
#define SLODWORD(x) (*((int32_t  *)&(x)))
#undef LOWORD
#define LOWORD(x)   (*((uint16_t *)&(x)))
#undef HIWORD
#define HIWORD(x)   (*((uint16_t *)&(x) + 1))
#undef LOBYTE
#define LOBYTE(x)   (*((uint8_t  *)&(x)))
#undef HIBYTE
#define HIBYTE(x)   (*((uint8_t  *)&(x) + 3))
#define BYTEn(x, n) (*((uint8_t  *)&(x) + (n)))
#define BYTE4(x)    BYTEn(x, 4)
#define WORD2(x)    (*((uint16_t *)&(x) + 2))
#define qmemcpy     memcpy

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
#define MSG_EVENT_QUERY_HP          0xBu
#define MSG_EVENT_RESPAWN           0xCu
#define MSG_EVENT_7                  0x7u
#define MSG_EVENT_PROJECTILE_COMMAND 0xAu
#define MSG_EVENT_PART_DRAW          0xEu
#define MSG_EVENT_PART_EXPIRED       0xFu

/** @brief message_object omem-alloc placement flag used by NewObject (must match message.h enum message_FlagWord = 0x4). */
#define MSG_OMEM_SKIP 0x4u

/** @brief weapons_ProjectileType values. */
#define WPN_TYPE_LASER_VARIANT_2 0x2
#define WPN_TYPE_MISSILE_HEAVY   0xB

/** @brief sfxImpact_shock_ring_type flags. */
#define SHOCK_RING_BIG         0x1
#define SHOCK_RING_SPHERE_FIRE 0x2
/* 0x3, NOT 0x4 -- verified in the shipped image (0x004BF704 push 3).
 * shockResourceNames_5FA808 has exactly four entries followed by a
 * NULL, and sfxImpact_HandleShockRingMsg_47FA1B indexes it with
 * (typeFlags & 0xFF) unchecked, so 0x4 read one past the table. */
#define SHOCK_RING_SPHERE_ION  0x3

/** @brief aiMovement_state_machine: idle / inactive. */
#define AIMOVE_INACTIVE 0x0

/* ================================================================== */
/*  worldDevastator enums (owned; field storage uses fixed widths)    */
/* ================================================================== */

/** @brief Parent lifecycle state. Original: worldDevastator_stateMachine (u16). */
enum worldDevastator_stateMachine
{
    WORLD_DEVASTATOR_STATE_INITIAL        = 0x0,
    WORLD_DEVASTATOR_STATE_RUNNING        = 0x1,
    WORLD_DEVASTATOR_STATE_DYING          = 0x2,
    WORLD_DEVASTATOR_STATE_DESTROYED_SPIN = 0x3,
    WORLD_DEVASTATOR_STATE_DESPAWNING     = 0x4,
};

/** @brief Per-vortex dead-mask bits. Original: worldDevastator_vortexDeadMask (u8). */
enum worldDevastator_vortexDeadMask
{
    WORLD_DEVASTATOR_VORTEX_DEAD_0 = 0x1,
    WORLD_DEVASTATOR_VORTEX_DEAD_1 = 0x2,
    WORLD_DEVASTATOR_VORTEX_DEAD_2 = 0x4,
    WORLD_DEVASTATOR_VORTEX_DEAD_3 = 0x8,
};

/** @brief Turret variant discriminator. Original: worldDevastator_turretType (i16). */
enum worldDevastator_turretType
{
    WORLD_DEVASTATOR_TURRET_TPT = 0x0,
    WORLD_DEVASTATOR_TURRET_BTG = 0x1,
    WORLD_DEVASTATOR_TURRET_SDH = 0x2,
    WORLD_DEVASTATOR_TURRET_SPT = 0x3,
    WORLD_DEVASTATOR_TURRET_BTM = 0x4,
};

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

/** @brief 3D positional audio source (68 B). Original: snd_3dSource. */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

#include "hal/view.h"           /* struct hal_scene_view */

/** @brief RGBA colour-ramp entry. Original: explosions_RGBA (struct 1071). */
struct explosions_RGBA
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct explosions_RGBA) == 4, "explosions_RGBA must be 4 bytes");

/** @brief Particle-emitter spawn descriptor. Original: particle_emitter_init (struct 975). */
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

/** @brief Particle trailing-action block. Original: particle_action_block (struct 1102). */
struct particle_action_block
{
    math_vec3 center;       /* +0x00 attractor centre (local mode) */
    math_vec3 accel;        /* +0x0C acceleration */
    float     radiusSq;     /* +0x18 squared attractor radius */
    float     pullStrength; /* +0x1C pull toward the centre */
    uint8_t   isLocal;      /* +0x20 0 = uniform acceleration, else local attractor */
    uint8_t   _pad21[3];
};
_Static_assert(sizeof(struct particle_action_block) == 36, "particle_action_block must be 36 bytes");
_Static_assert(offsetof(struct particle_action_block, accel) == 0xC, "particle_action_block.accel @ +0xC");
_Static_assert(offsetof(struct particle_action_block, radiusSq) == 0x18, "particle_action_block.radiusSq @ +0x18");
_Static_assert(offsetof(struct particle_action_block, pullStrength) == 0x1C, "particle_action_block.pullStrength @ +0x1C");
_Static_assert(offsetof(struct particle_action_block, isLocal) == 0x20, "particle_action_block.isLocal @ +0x20");

/**
 * @brief Hit / terrain query record that damage_event::impactOrigin points
 *        at (0x28 bytes). Original: world_query_result.
 */
struct world_query_result
{
    math_vec3 position;      /* +0x00 hit position         */
    math_vec3 normal;        /* +0x0C hit surface normal   */
    float     fraction;      /* +0x18 hit fraction of ray  */
    float     distance;      /* +0x1C hit distance         */
    float     targetVolume;  /* +0x20                      */
    const char *      hitPartRecord;      /* +0x24                      */
};
_Static_assert(sizeof(struct world_query_result) == 0x28, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, targetVolume) == 0x20, "world_query_result.targetVolume @ +0x20");
_Static_assert(offsetof(struct world_query_result, hitPartRecord) == 0x24, "world_query_result.hitPartRecord @ +0x24");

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
 * worldDevastator_FireTurretBtm_4BE8A4 sends command 0 (lock on) and then
 * command 4 (explode-if-miss timeout) through the same buffer to a heavy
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

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief World Devastator level-node definition. Original: worldDevastator_def (248 B). */
struct worldDevastator_def
{
    struct ai_spline_object_def base;         /* hitPoints @6C, deathFx @70, despawn @88, path @8C, followParams @90 */
    float    groundClearance;                 /* +0xA0 */
    float    wobbleAmplitude;                 /* +0xA4 */
    float    bounceRate;                      /* +0xA8 */
    float    swingMaxAngle;                   /* +0xAC */
    float    damageTiltTime;                  /* +0xB0 */
    int      faction;                         /* +0xB4 */
    unsigned int joinBoxGroup;                /* +0xB8 */
    int      shieldGenHitPoints;              /* +0xBC */
    struct worldObjects_game_event shieldDownEvent; /* +0xC0 */
    float    vacuumPullMaxDist;               /* +0xD8 */
    float    vacuumPullConeDeg;               /* +0xDC */
    float    vacuumPullStrength;              /* +0xE0 */
    unsigned int turretBoxNameOffset[5];      /* +0xE4 */
};
_Static_assert(sizeof(struct worldDevastator_def) == 248, "worldDevastator_def must be 248 bytes");
_Static_assert(offsetof(struct worldDevastator_def, faction) == 0xB4, "worldDevastator_def.faction offset");
_Static_assert(offsetof(struct worldDevastator_def, shieldDownEvent) == 0xC0, "worldDevastator_def.shieldDownEvent offset");
_Static_assert(offsetof(struct worldDevastator_def, turretBoxNameOffset) == 0xE4, "worldDevastator_def.turretBoxNameOffset offset");

/* ================================================================== */
/*  worldDevastator per-entity state typedefs (owned)                 */
/* ================================================================== */

/** @brief Parent hull runtime state (0x2F4 B). Original: worldDevastator_state (struct 1241). */
struct worldDevastator_state
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    struct worldDevastator_def *initData;             /* +0x034 */
    struct aiSys_AiVars *aiVars;             /* +0x038 */
    float    visRadius;                      /* +0x03C */
    float    scaleX;                         /* +0x040 */
    float    scaleY;                         /* +0x044 */
    float    collapseScaleFloor;             /* +0x048 (scaleX * 0.9 at crash landing) */
    uint16_t msgGroup14Id;                   /* +0x04C */
    uint16_t msgGroupFactionId;              /* +0x04E */
    uint16_t msgGroup5Id;                    /* +0x050 */
    uint16_t msgGroupBoxId;                  /* +0x052 */
    float    bouncePhase;                    /* +0x054 */
    float    bounceRate;                     /* +0x058 */
    float    swingAngle;                     /* +0x05C */
    float    swingProgress;                  /* +0x060 */
    float    swingProgressDelta;             /* +0x064 */
    float    swingMaxAngle;                  /* +0x068 */
    float    slerpT;                         /* +0x06C */
    math_quat currentSwingQuat;              /* +0x070 */
    math_quat targetSwingQuat;               /* +0x080 */
    math_vec3 swingAxis;                     /* +0x090 */
    math_vec3 field9C;                       /* +0x09C */
    math_vec3 vortexAnchorPos0;              /* +0x0A8 */
    math_vec3 vortexAnchorPos1;              /* +0x0B4 */
    math_vec3 vortexAnchorPos2;              /* +0x0C0 */
    math_vec3 vortexAnchorPos3;              /* +0x0CC */
    uint8_t  swingDirByte;                   /* +0x0D8 */
    uint8_t  swingActiveByte;                /* +0x0D9 */
    uint8_t  pad_DA[2];                      /* +0x0DA */
    float    vacuumPullAngleCos;             /* +0x0DC */
    float    vacuumPullMaxDist;              /* +0x0E0 */
    float    vacuumPullStrength;             /* +0x0E4 */
    int      perVortexHitPoints[4];          /* +0x0E8 */
    uint8_t  shieldActive;                   /* +0x0F8 */
    uint8_t  vortexDeadMask;                 /* +0x0F9 worldDevastator_vortexDeadMask */
    uint16_t killedVortexCount;              /* +0x0FA */
    uint16_t vortexIds[4];                   /* +0x0FC */
    uint16_t vortexDyingIds[4];              /* +0x104 */
    uint16_t wshldMsgIds[4];                 /* +0x10C */
    uint16_t vortexFollowerIds[4];           /* +0x114 */
    uint16_t vortexDeathFxIds[4];            /* +0x11C */
    int      offscreenTicks;                 /* +0x124 */
    struct snd_3dSource humLoop;             /* +0x128 */
    struct snd_3dSource thrumLoop;           /* +0x16C */
    uint8_t  humActive;                      /* +0x1B0 */
    uint8_t  thrumActive;                    /* +0x1B1 */
    int16_t  stateMachine;                   /* +0x1B2 worldDevastator_stateMachine */
    int16_t  numChildren;                    /* +0x1B4 */
    uint16_t childMsgIds[32];                /* +0x1B6 */
    uint16_t generatorId;                    /* +0x1F6 */
    math_pose prevFrameXform;       /* +0x1F8 */
    struct particle_action_block vacuumActions[4]; /* +0x228 */
    float    vacuumCooldownTimer;            /* +0x2B8 */
    struct sfxHolger_glow_anim glowAnim;     /* +0x2BC */
};
_Static_assert(sizeof(struct worldDevastator_state) == 756, "worldDevastator_state must be 756 bytes");

/** @brief WGUN turret def (box-derived tuning). Original: worldDevastator_wgun_def (struct 1259). */
struct worldDevastator_wgun_def
{
    uint8_t  boxHeader[96];          /* +0x00 */
    uint32_t hitPoints;              /* +0x60 */
    struct worldObjects_game_event deathFx; /* +0x64 */
    int      primaryCategory;        /* +0x7C */
    int      secondaryCategory;      /* +0x80 */
    float    angleDegPrim;           /* +0x84 */
    float    trackingSpeedBase;      /* +0x88 */
    float    rangePrim;              /* +0x8C */
    float    angleDegSec;            /* +0x90 */
    float    rangeSec;               /* +0x94 */
    float    behaviorParam0;         /* +0x98 */
    float    behaviorParam1;         /* +0x9C */
    float    behaviorParam2;         /* +0xA0 */
    float    behaviorParam3;         /* +0xA4 */
    int      btmMissileCount;        /* +0xA8 */
};
_Static_assert(sizeof(struct worldDevastator_wgun_def) == 172, "worldDevastator_wgun_def must be 172 bytes");

/** @brief WGUN turret child runtime state (0xB8 B). Original: worldDevastator_wgun_state (struct 1242). */
struct worldDevastator_wgun_state
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    struct worldDevastator_wgun_def *def;    /* +0x34 */
    struct aiSys_AiVars *aiVars;             /* +0x38 */
    struct object_part *partTraverse;        /* +0x3C */
    struct object_part *partElevation;       /* +0x40 */
    struct object_part *partRecoil;          /* +0x44 */
    struct hob_node *nodeTraverse;           /* +0x48 */
    struct hob_node *nodeElevation;          /* +0x4C */
    struct hob_node *nodeRecoil;             /* +0x50 */
    math_matrix4x3 parentRelXform;           /* +0x54 */
    float    scale;                          /* +0x84 */
    float    cullRadius;                     /* +0x88 */
    float    traverseAngle;                  /* +0x8C */
    float    elevationAngle;                 /* +0x90 */
    float    trackingSpeed;                  /* +0x94 */
    float    fireCooldown;                   /* +0x98 */
    float    recoilOffset;                   /* +0x9C */
    int      btmMissilesLeft;                /* +0xA0 (BTM volley counter) */
    uint16_t turretType;                     /* +0xA4 worldDevastator_turretType */
    uint16_t parentMsgId;                    /* +0xA6 */
    uint16_t msgGroup14Id;                   /* +0xA8 */
    uint16_t msgGroup6Id;                    /* +0xAA */
    int16_t  damageState;                    /* +0xAC */
    int16_t  btmAnchorCycle;                 /* +0xAE (BTM anchor cycle 0..3) */
    float    explosionTimer;                 /* +0xB0 */
    int16_t  explosionBurstCount;            /* +0xB4 */
    uint16_t pad_B6;                         /* +0xB6 */
};
_Static_assert(sizeof(struct worldDevastator_wgun_state) == 184, "worldDevastator_wgun_state must be 184 bytes");

/** @brief WGEN shield-generator child runtime state (0xC8 B). Original: worldDevastator_wgen_state (struct 1243). */
struct worldDevastator_wgen_state
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    struct aiSys_AiVars *aiVars;             /* +0x34 */
    float    cullRadius;                     /* +0x38 */
    float    scale;                          /* +0x3C */
    math_matrix4x3 parentRelXform;           /* +0x40 */
    uint16_t parentMsgId;                    /* +0x70 */
    uint16_t field72;                        /* +0x72 */
    uint32_t field74;                        /* +0x74 */
    uint16_t msgGroup14Id;                   /* +0x78 */
    uint16_t msgGroup6Id;                    /* +0x7A */
    int16_t  damageState;                    /* +0x7C */
    uint16_t field7E;                        /* +0x7E */
    struct snd_3dSource humLoop;             /* +0x80 */
    uint8_t  humActive;                      /* +0xC4 */
    uint8_t  pad_C5[3];                      /* +0xC5 */
};
_Static_assert(sizeof(struct worldDevastator_wgen_state) == 200, "worldDevastator_wgen_state must be 200 bytes");

/** @brief VORTEX energy-beam child runtime state (0xA0 B). Original: worldDevastator_vortex_state (struct 1244). */
struct worldDevastator_vortex_state
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    float    scaleXZ_base;                   /* +0x34 */
    float    renderScaleX;                   /* +0x38 */
    float    renderScaleY;                   /* +0x3C */
    float    renderScaleZ;                   /* +0x40 */
    float    currentRadius;                  /* +0x44 */
    float    rotationAngle;                  /* +0x48 */
    uint16_t parentMsgId;                    /* +0x4C */
    uint16_t msgGroup14Id;                   /* +0x4E */
    uint16_t msgGroup6Id;                    /* +0x50 */
    int16_t  anchorIndex;                    /* +0x52 */
    struct snd_3dSource vortexSound;         /* +0x54 */
    uint8_t  soundActive;                    /* +0x98 */
    uint8_t  deathTriggered;                 /* +0x99 */
    uint16_t waterSprayMsgId;                /* +0x9A */
    struct object_simple_instance *anchorInst; /* +0x9C */
};
_Static_assert(sizeof(struct worldDevastator_vortex_state) == 160, "worldDevastator_vortex_state must be 160 bytes");

/** @brief WGUN spawn payload. Original: worldDevastator_wgun_init (struct 1245). */
struct worldDevastator_wgun_init
{
    void    *box;                            /* +0x00 */
    math_pose anchorXform;          /* +0x04 */
    float    scaleMul;                       /* +0x34 */
    uint16_t parentMsgId;                    /* +0x38 */
    uint16_t turretType;                     /* +0x3A worldDevastator_turretType */
};
_Static_assert(sizeof(struct worldDevastator_wgun_init) == 60, "worldDevastator_wgun_init must be 60 bytes");

/** @brief VORTEX spawn payload. Original: worldDevastator_vortex_init (struct 1246). */
struct worldDevastator_vortex_init
{
    math_pose anchorXform;          /* +0x00 */
    math_vec3 scaleAxes;                     /* +0x30 */
    uint16_t parentMsgId;                    /* +0x3C */
    int16_t  anchorIndex;                    /* +0x3E */
    struct object_simple_instance *anchorInst; /* +0x40 */
};
_Static_assert(sizeof(struct worldDevastator_vortex_init) == 68, "worldDevastator_vortex_init must be 68 bytes");

/** @brief WSHLD spawn payload. Original: worldDevastator_wshld_init (struct 1247). */
struct worldDevastator_wshld_init
{
    math_pose anchorXform;          /* +0x00 */
    math_vec3 scaleAxes;                     /* +0x30 */
    uint16_t parentMsgId;                    /* +0x3C */
    uint8_t  pad_3E[2];                      /* +0x3E */
    char    *modelKey;                       /* +0x40 */
};
_Static_assert(sizeof(struct worldDevastator_wshld_init) == 68, "worldDevastator_wshld_init must be 68 bytes");

/** @brief Per-turret tuning constants. Original: worldDevastator_turretParams (struct 1248). */
struct worldDevastator_turretParams
{
    char    *traverseName;
    char    *elevationName;
    char    *recoilName;
    math_vec3 lookaheadOffset;
    math_vec3 projectileScale;
    float    projectileSpeed;
    float    traverseMin;
    float    traverseMax;
    float    elevationMin;
    float    elevationMax;
    float    recoilMul;
};
_Static_assert(sizeof(struct worldDevastator_turretParams) == 60, "worldDevastator_turretParams must be 60 bytes");

/** @brief Vacuum-suction debris particle state. Original: worldDevastator_debrisParticle_state (struct 1255). */
struct worldDevastator_debrisParticle_state
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    float    baseScale;                      /* +0x34 */
    float    scaleDelta;                     /* +0x38 */
    math_vec3 spinAxis;                      /* +0x3C */
    float    spinRate;                       /* +0x48 */
};
_Static_assert(sizeof(struct worldDevastator_debrisParticle_state) == 76, "worldDevastator_debrisParticle_state must be 76 bytes");

/** @brief WGEN spawn payload. Original: worldDevastator_wgen_init (struct 1258). */
struct worldDevastator_wgen_init
{
    math_pose anchorXform;          /* +0x00 */
    float    scaleMul;                       /* +0x30 */
    uint32_t tierParams[4];                  /* +0x34 */
    uint16_t parentMsgId;                    /* +0x44 */
    uint8_t  pad_46[2];                      /* +0x46 */
};
_Static_assert(sizeof(struct worldDevastator_wgen_init) == 72, "worldDevastator_wgen_init must be 72 bytes");

/* ================================================================== */
/*  worldDevastator-owned data globals (worldDevastator_globals.c)    */
/* ================================================================== */

extern struct worldDevastator_turretParams worldDevastator_turretParams_6004A8[5];
extern uint8_t worldDevastator_LoadOnceLatch_64C400;

/* turret muzzle anchor names (owned rodata). */
extern char worldDevastator_anchorTptPrimary_600B28[];
extern char worldDevastator_anchorTptSecondary_600B2C[];
extern char worldDevastator_anchorSdhPrimary_600B30[];
extern char worldDevastator_anchorSdhSecondary_600B34[];
extern char worldDevastator_anchorSptPrimary_600B38[];
extern char worldDevastator_anchorSptSecondary_600B40[];
extern char worldDevastator_anchorBtg_600B48[];
extern char worldDevastator_anchorBtmA_600B4C[4];
extern char worldDevastator_anchorBtmB_600B50[4];

/* model / asset / material keys (owned rodata). */
extern const char WRLD_DVSTR_600774[];
extern const char VACUUM_6007CC[];
extern const char VACUUM_6007D4[];
extern const char VACUUM_6007DC[];
extern const char VACUUM_6007E4[];
extern const char VACU0_600834[];
extern const char SHLD_600948[];
extern const char VACU0_6009A8[];
extern const char DEBRIS1_6009B0[];
extern const char TPT_600A74[];
extern const char BTG_600A78[];
extern const char SDH_600A7C[];
extern const char SPT_600A80[];
extern const char BTM_600A84[];
extern const char SHLDGEN_600BC8[];
extern const char VORTEX_600C68[];

/* assertion source-file + condition-message constants (owned rodata). */
extern const char WORLD_DEVASTATOR_C_600688[];
extern const char WDEV_VORTEXIDS_I_NEQ_NODE_NIL_6006C0[];
extern const char WORLD_DEVASTATOR_C_6006E0[];
extern const char TMP_NEQ_NODE_NIL_600718[];
extern const char WORLD_DEVASTATOR_C_600730[];
extern const char OBJ_COMMON_NEQ_NULL_600768[];
extern const char WORLD_DEVASTATOR_C_600780[];
extern const char WDEV_INST_NEQ_NULL_6007B8[];
extern const char WORLD_DEVASTATOR_C_6007EC[];
extern const char SPLINE_NEQ_NULL_600824[];
extern const char WORLD_DEVASTATOR_C_60083C[];
extern const char WHICH_GTEQ_ZERO_AND_WHICH_LTEQ_3_600874[];
extern const char WORLD_DEVASTATOR_C_600890[];
extern const char PARAM_DAMAGETILTTIME_GT_ZERO_6008C8[];
extern const char WORLD_DEVASTATOR_C_6008E8[];
extern const char WDEV_NUMCHILDREN_LT_MAX_CHILD_OBJECTS_600920[];
extern const char WORLD_DEVASTATOR_C_600950[];
extern const char WDEV_GENERATORID_NEQ_NODE_NIL_600988[];
extern const char WORLD_DEVASTATOR_C_6009B8[];
extern const char DEBRIS_INST_NEQ_NULL_6009F0[];
extern const char WORLD_DEVASTATOR_C_600A08[];
extern const char SIZEOF_WDEV_GUN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600A40[];
extern const char WORLD_DEVASTATOR_C_600A88[];
extern const char WGUN_INST_NEQ_NULL_600AC0[];
extern const char WORLD_DEVASTATOR_C_600AD4[];
extern const char WGUN_TRACKINGSPEED_GT_ZERO_600B0C[];
extern const char WORLD_DEVASTATOR_C_600B54[];
extern const char SIZEOF_WDEV_SHLD_GEN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600B8C[];
extern const char WORLD_DEVASTATOR_C_600BD0[];
extern const char WGEN_INST_NEQ_NULL_600C08[];
extern const char WORLD_DEVASTATOR_C_600C1C[];
extern const char OBJ_DATA_NEQ_NULL_600C54[];
extern const char WORLD_DEVASTATOR_C_600C70[];
extern const char VORTEX_INST_NEQ_NULL_600CA8[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;
extern float    game_ElapsedSeconds_704268;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern uint16_t *particle_MaterialList_704CC4;
extern void    *particle_ColorPalette_704CC8;
extern struct explosions_RGBA explosions_PaletteWater_704080[16];
extern struct explosions_RGBA explosions_PaletteGround_7040E0[16];
extern int      mission_Counters_70525C[129];
extern uint8_t  mission_GameSystemFlags_70547F[129];
extern math_vec3 wingmen_forwardAxis_600498;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(void *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance, const char *name,
                                                         struct hob_node **outScenePtr);
void __cdecl object_SetFlags_471D89(struct object_instance_hdr *instance, void *mesh,
                                    unsigned int setMask, unsigned int clearMask);
int  __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name, int itemIdx,
                                              math_vec3 *dst, math_matrix4x3 *outMatrix, int useCallerMatrix);
char __cdecl object_FirstAnchor_47244E(struct object_instance_hdr *instance, struct object_anchor_iter *iter);
char __cdecl object_NextAnchor_4724C7(struct object_anchor_iter *iter);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
struct message_object *__cdecl message_GetById_46E422(uint16_t id);
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_AttachFollowerRelative_46F10C(uint16_t targetId, const math_pose *spawnPose);

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* camera / craft / world / l3d */
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);
void __cdecl craft_SetImpulseVec3_40E72D(uint8_t slot, math_vec3 *impulse);
math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);
int  __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);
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

/* shield (attached WSHLD message handler; used as a NewObject callback) */
int __cdecl shield_HandleAttachedMessage_4A7327(struct message_object *self, uint16_t eventType, void *data);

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

/* sfxImpact */
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);

/* sfxJens */
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance);
void       __cdecl sfxJens_GetTargetBboxFaceEdges_4858E7(uint16_t targetMsgId, math_vec3 *outCorner,
                                                         math_vec3 *outEdgeX, math_vec3 *outEdgeY, float bboxScale);
uint16_t __cdecl sfxJens_SpawnWaterSprayAtMessage_48266D(uint16_t parentMsgId, math_vec3 *origin);
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float spawnRateMul, float gravity);

/* explosions / weapons / worldObjects */
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const math_vec3 *origin);
void __cdecl explosions_SpawnIonFlashSmall_4C3068(const math_vec3 *origin, float scale);
void __cdecl explosions_SpawnIonFlashLarge_4C3534(const math_vec3 *origin, float intensity, float scale,
                                                  const struct explosions_RGBA *colorOverride);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

/* particle */
uint16_t __cdecl particle_SpawnEmitter_473344(struct particle_emitter_init *initData);
void __cdecl particle_BindAction_47337B(uint16_t emitterId, struct particle_action_block *action);

/* texAnim palette-cycle registration (texAnim.lib). */
int16_t __cdecl texAnim_RegisterPaletteCycle_48C8DB(const char *materialName, uint8_t firstEntry, uint8_t entryCount, float stepRate, uint16_t flags);

/* shadows attach/bind sub_* kernels (self-attached vortex-death projector) */
void __cdecl sfxObj_SetDefaultDetachArgs_487627(void *initData);
uint16_t __cdecl sfxObj_SpawnDetachedPart_4876B9(void *initData, struct message_object *self, const char *anchorName);
void __cdecl sfxObj_GetPartWorldMatrix_486C70(struct object_part *part, math_matrix4x3 *dst);

/* ================================================================== */
/*  Internal (module-private) function prototypes                     */
/* ================================================================== */

void __cdecl worldDevastator_OnAiAttached_4BA556(struct message_object *self, void *unused, void *userData);
void __cdecl worldDevastator_PlayDespawnSfx_4BA736(math_pose *pose);
void __cdecl worldDevastator_SpawnTurretsAndShieldGen_4BA75E(struct worldDevastator_state *wdev);
void __cdecl worldDevastator_TickHoverBob_4BAC53(struct worldDevastator_state *self_vars, float dt);
void __cdecl worldDevastator_ApplyVacuumPullToPlayer_4BAD35(struct worldDevastator_state *wdev, float dtUnused);
void __cdecl worldDevastator_TickSwingFall_4BAE1B(struct worldDevastator_state *wdev, float dt);
void __cdecl worldDevastator_TickCrashFall_4BB603(struct worldDevastator_state *wdev, float dt);
void __cdecl worldDevastator_PlayCrashImpactSfx_4BB7E2(struct math_pose *xform);
void __cdecl worldDevastator_ScatterCrashDebris_4BB82D(struct worldDevastator_state *wdev);
void __cdecl worldDevastator_SpawnCrashDebrisAt_4BB9DC(math_vec3 *position);
void __cdecl worldDevastator_TickDestroyedSpin_4BBB40(struct worldDevastator_state *wdev, float dt);
void __cdecl worldDevastator_TickVacuumParticles_4BBCA5(struct worldDevastator_state *wdev);
int  __cdecl worldDevastator_HandleVacuumDebrisParticle_4BC353(struct message_object *self, uint16_t eventType,
                                                               void *data);
int  __cdecl worldDevastator_HandleMessageWgun_4BC67C(struct message_object *self, uint16_t eventType, void *data);
void __cdecl worldDevastator_OnAiAttachedWgun_4BDF56(struct message_object *self, void *unused, void *userData);
int  __cdecl worldDevastator_FireTurretTpt_4BE329(struct message_object *self, int subCounter);
int  __cdecl worldDevastator_FireTurretSdh_4BE4DC(struct message_object *self, int subCounter);
int  __cdecl worldDevastator_FireTurretSpt_4BE68F(struct message_object *self, int subCounter);
int  __cdecl worldDevastator_FireTurretBtg_4BE7A7(struct message_object *self, int subCounter);
int  __cdecl worldDevastator_FireTurretBtm_4BE8A4(struct message_object *self, int subCounter);
void __cdecl worldDevastator_TickWgunTracking_4BEB1D(struct worldDevastator_wgun_state *self, float dt);
double __cdecl worldDevastator_SignedAngleXZ_4BEED3(math_vec3 *a, math_vec3 *b);
double __cdecl worldDevastator_SignedAngleY_4BEF78(math_vec3 *a, math_vec3 *b);
char __cdecl worldDevastator_TestFireGate_4BEFDB(struct worldDevastator_wgun_state *self);
void __cdecl worldDevastator_TickFireCooldown_4BF088(struct worldDevastator_wgun_state *self, float dt);
int  __cdecl worldDevastator_HandleMessageWgen_4BF142(struct message_object *self, uint16_t eventType, void *data);
void __cdecl worldDevastator_OnAiAttachedWgen_4BF9A0(struct message_object *self, void *unused,
                                                     struct worldDevastator_wgen_init *userData);
int  __cdecl worldDevastator_HandleMessageVortex_4BF9F8(struct message_object *self, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
