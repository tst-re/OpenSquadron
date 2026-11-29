#pragma once

/**
 * @file atat_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        atat.lib translation unit.
 *
 * atat.lib is the AI-driven Imperial AT-AT walker ground entity: an INIT/
 * DESTROY/TICK/RENDER/HIT/EVENT_7/COMMAND message state machine driven by
 * aiSys/ai/aiMovement, a HAL skeletal-animation-timed gait (walk / die) with a
 * per-leg footstep-SFX cycle, a neck+head turret aim pipeline, a two-turret
 * blaster fire callback with engine-loop audio, a per-foot terrain-stomp ping,
 * and a two-stage (body / head) destruction FX cascade. It owns the per-spawn
 * atat_object_vars on message_object::vars, plus the aim-assist helper
 * atat_FindClosestLegAnchor that walks all live AT-ATs.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos, rotation-axes-from-angles) via math's public headers +
 * a ProjectReference. Every other callee -- object, message, viewport,
 * aiSys/ai/aiMovement/mission, l3d, world, snd, shadows, explosions, weapons,
 * worldObjects, sfxImpact, sfxJens, particle, animSystem, hal, camera, gsys --
 * is declared @c extern here and resolves at the final EXE link.
 *
 * Original source file: ATAT.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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

#include "animSystem/animSystem.h"  /* animSystem_FindOrLoadAnim_45D183 */
#include "atat/atat.h"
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
#define MSG_EVENT_INIT_FLOAT        0x8u
#define MSG_EVENT_COMMAND 0x9u
#define MSG_EVENT_7                  0x7u
#define MSG_EVENT_PROJECTILE_COMMAND 0xAu

/** @brief weapons_ProjectileType: laser variant 5 (AT-AT main gun). */
#define WPN_TYPE_LASER_VARIANT_5 0x5

/** @brief sfxImpact_shock_ring_type flags used by the death cascade. */
#define SHOCK_RING_BIG         0x1
#define SHOCK_RING_SPHERE_FIRE 0x2
/* 0x3, NOT 0x4 -- verified in the shipped image (0x0048FF11 push 0x8003).
 * shockResourceNames_5FA808 has exactly four entries followed by a
 * NULL, and sfxImpact_HandleShockRingMsg_47FA1B indexes it with
 * (typeFlags & 0xFF) unchecked, so 0x4 read one past the table. */
#define SHOCK_RING_SPHERE_ION  0x3
#define SHOCK_RING_FLAG_PULSE  0x8000

/* ================================================================== */
/*  atat gait / animation enum (owned typedef)                        */
/* ================================================================== */

/** @brief Gait animation slot. Original: atat_anim_type. */
enum atat_anim_type
{
    ANIM_TYPE_WALK = 0x0,
    ANIM_TYPE_DIE  = 0x1,
};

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
 *        atat writes are named). Original: shadows_state (struct 959).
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

/**
 * @brief Active camera record (partial mirror; only @c matrix is read here).
 * Original: camera_state (struct 937). @c matrix lives at +0x28.
 */
struct camera_state
{
    uint16_t flagWord;               /* +0x00 */
    uint16_t type;                   /* +0x02 (enum camera_type, 2 bytes) */
    uint16_t subtype;                /* +0x04 */
    uint16_t pad06;                  /* +0x06 */
    int      mode;                   /* +0x08 */
    int      viewport;               /* +0x0C */
    math_vec3 pos;                   /* +0x10 */
    math_vec3 hpr;                   /* +0x1C */
    math_matrix4x3 matrix;           /* +0x28 */

    uint8_t  _guardpad[160];        /* +0x58: opaque remainder to the real 248 B record */
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

/**
 * @brief Viewport record (partial mirror; only @c activeCamera is read here).
 * Original: viewport_state (struct 937 owner).
 */
struct viewport_state
{
    uint8_t  activeFlag;             /* +0x00 */
    uint8_t  pad01[3];               /* +0x01 */
    struct camera_state *activeCamera; /* +0x04 */
    uint8_t  _tail[292];             /* +0x08: opaque remainder to 300 B */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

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
 * atat_AiFireBehaviorCallback_48F280 sends command 0 (lock on) to a laser.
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

/**
 * @brief Detached-part launch descriptor (48 B). Seeded by
 *        sfxObj_SetDefaultDetachArgs_487627; parentMsgId and partName are
 *        filled by sfxObj_SpawnDetachedPart_4876B9.
 *        Original: sfxObj_detach_init_args.
 */
struct sfxObj_detach_init_args
{
    uint16_t   parentMsgId;          /* +0x00 */
    uint16_t   _pad02;               /* +0x02 */
    const char *partName;            /* +0x04 */
    math_vec3  velocity;             /* +0x08 */
    float      gravity;              /* +0x14 */
    float      lifeTimer;            /* +0x18 */
    float      restitution;          /* +0x1C */
    math_vec3  partOffset;           /* +0x20 */
    float      spinRate;             /* +0x2C */
};
_Static_assert(sizeof(struct sfxObj_detach_init_args) == 0x30, "sfxObj_detach_init_args must be 48 bytes");
_Static_assert(offsetof(struct sfxObj_detach_init_args, lifeTimer) == 0x18, "sfxObj_detach_init_args.lifeTimer at +0x18");

/**
 * @brief Hit / terrain query record that damage_event::impactOrigin points
 *        at (40 B). Original: world_query_result.
 */
struct world_query_result
{
    math_vec3   position;            /* +0x00 */
    math_vec3   normal;              /* +0x0C */
    float       fraction;            /* +0x18 */
    float       distance;            /* +0x1C */
    float       targetVolume;        /* +0x20 */
    const char *hitPartRecord;       /* +0x24 name of the model part that was hit */
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, hitPartRecord) == 0x24, "world_query_result.hitPartRecord at +0x24");

/** @brief MSG_EVENT_RENDER payload (12 B). Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;      /* +0x00 */
    void    *_unused4;               /* +0x04 */
    struct hal_scene_node **shadowList; /* +0x08 */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/**
 * @brief MSG_EVENT_COMMAND payload (28 B); the tag byte at +0x18 selects the
 *        command. Same shape as the speeder's speeder_towcable_ping.
 *
 * Tags handled by atat: 8 (slots[0] = new faction, full int), 0xC / 0xD (tow
 * cable wrapped / released), 0xE (toppled by the tow cable: low word of
 * slots[0] = towing speeder id, slots[1] = tow-cable fire serial). Tags sent
 * by atat: 0xE back to the towing speeder (low word of slots[0] = own id,
 * slots[1] = the stored fire serial) and 9 to objects under a foot (only the
 * tag is written).
 */
struct atat_command_ping
{
    int32_t slots[6];                /* +0x00 */
    uint8_t tag;                     /* +0x18 read sign-extended */
    uint8_t _pad[3];                 /* +0x19 */
};
_Static_assert(sizeof(struct atat_command_ping) == 28, "atat_command_ping must be 28 bytes");
_Static_assert(offsetof(struct atat_command_ping, tag) == 0x18, "atat_command_ping.tag at +0x18");

/* ================================================================== */
/*  atat level definition + clone spawn record (owned typedefs)       */
/* ================================================================== */

/**
 * @brief AT-AT level-object definition (232 B). Original: atat_def.
 *
 * def->base.base.header.objCfg.flags bits read here: 0x80000000 already
 * toppled (set on the shared level def by the tow-cable command),
 * 0x40000000 headless / no body anchors (set by the head-kill FX),
 * 0xC0000000 keeps the AT-AT out of message groups 22 / 23.
 * The hit points and cones are difficulty-indexed in the binary
 * (base + 4 * game_DifficultyIndex_705508); the PC build has one value each.
 */
struct atat_def
{
    struct ai_spline_object_def base;            /* +0x00 hitPoints @6C, deathFx @70, despawnOffCamera @88, path @8C, followParams @90 */
    struct ground_target_cfg target;             /* +0xA0 faction (1 = groups 7/13/23), hasSecondaryGroup, target categories */
    struct ground_target_cones cones;            /* +0xB0 */
    struct ai_behavior_callback_params fireCallback; /* +0xC4 */
    float    field_D4;                           /* +0xD4 never read */
    float    weaponPowerScale;                   /* +0xD8 */
    float    destroyHpLoss;                      /* +0xDC (0,1): fraction of hp lost at collapse; 0: despawn; else hp cap */
    int      field_E0;                           /* +0xE0 never read */
    int      field_E4;                           /* +0xE4 never read */
};
_Static_assert(sizeof(struct atat_def) == 232, "atat_def must be 232 bytes");
_Static_assert(offsetof(struct atat_def, base.base.hitPoints) == 0x6C, "atat_def.hitPoints at +0x6C");
_Static_assert(offsetof(struct atat_def, base.despawnOffCamera) == 0x88, "atat_def.despawnOffCamera at +0x88");
_Static_assert(offsetof(struct atat_def, base.followParams) == 0x90, "atat_def.followParams at +0x90");
_Static_assert(offsetof(struct atat_def, target) == 0xA0, "atat_def.target at +0xA0");
_Static_assert(offsetof(struct atat_def, cones) == 0xB0, "atat_def.cones at +0xB0");
_Static_assert(offsetof(struct atat_def, fireCallback) == 0xC4, "atat_def.fireCallback at +0xC4");
_Static_assert(offsetof(struct atat_def, weaponPowerScale) == 0xD8, "atat_def.weaponPowerScale at +0xD8");
_Static_assert(offsetof(struct atat_def, destroyHpLoss) == 0xDC, "atat_def.destroyHpLoss at +0xDC");

/**
 * @brief INIT payload when the message object carries flag 0x20 (clone
 *        spawn, 16 B). Same shape as yacht_init_args / shuttle_init_args.
 */
struct atat_init_args
{
    const char       *name;          /* +0x00 path / spline name */
    const void       *appearObj;     /* +0x04 l3d object; byte +2 == 3 -> use position */
    const math_vec3  *position;      /* +0x08 */
    struct atat_def  *def;           /* +0x0C */
};
_Static_assert(sizeof(struct atat_init_args) == 16, "atat_init_args must be 16 bytes");

/* ================================================================== */
/*  atat per-spawn state + module-constants block (owned typedefs)    */
/* ================================================================== */

/**
 * @brief Module-wide AT-AT tuning constants. Original: atat_module_props
 *        (struct 1162). Padding slots are the natural 4-byte alignment
 *        gaps in the shipped .rdata blob.
 */
struct atat_module_props
{
    float    footprint[2];
    math_vec3 forwardAxis;
    int8_t   _pad_14[4];
    math_vec3 projectileScale;
    int8_t   _pad_24[4];
    float    legStepRamp[10];
    uint8_t  legStepSide[8];
    const char *legAnchorNames[9];
};
_Static_assert(sizeof(struct atat_module_props) == 124, "atat_module_props must be 124 bytes");

/**
 * @brief Per-spawn AT-AT runtime state (256 B). Original: atat_object_vars.
 *
 * aiState: 0 spawn, 1 walking, 2 toppling, 3 collapsed wreck, 4 headless
 * wreck, 5 despawn timer (TrackingSpeed is reused as the timer). The names
 * turretPitch / turretYaw are swapped against their use: turretPitch is the
 * heading about Y (clamped +-22), turretYaw the elevation about X (+-30).
 */
struct atat_object_vars
{
    struct object_vars_hdr base;     /* +0x00 pose, +0x30 inst */
    struct atat_def *def;            /* +0x34 */
    struct aiSys_AiVars *aiVars;     /* +0x38 */
    struct object_part *tnode_Neck;  /* +0x3C */
    struct object_part *tnode_Head;  /* +0x40 */
    struct hob_node *tnodePtr_Neck;  /* +0x44 */
    struct hob_node *tnodePtr_Head;  /* +0x48 */
    struct shadows_state *shadow;    /* +0x4C */
    float    scaledBoundRadius;      /* +0x50 */
    float    scale;                  /* +0x54 */
    float    turretPitch;            /* +0x58 heading about Y */
    float    turretYaw;              /* +0x5C elevation about X */
    uint16_t ctrlMsgIds[6];          /* +0x60 group membership ids: [0] 14, [1] 22/23, [3] 7/9, [4] 12/13, [5] 16 */
    uint8_t  wasHitFlag;             /* +0x6C toppled by the tow cable */
    int8_t   deathStepIdx;           /* +0x6D */
    uint8_t  footAnchorIdx;          /* +0x6E */
    uint8_t  animMode;               /* +0x6F enum atat_anim_type */
    void    *AnimationData[2];       /* +0x70 */
    uint32_t AnimationObjectHandle;  /* +0x78 */
    uint32_t AnimationHandle;        /* +0x7C */
    float    walkPhaseReset;         /* +0x80 */
    float    walkCyclePeriod;        /* +0x84 */
    float    walkRate;               /* +0x88 */
    int8_t   _pad_8C[4];             /* +0x8C */
    uint8_t  dieModeRequested;       /* +0x90 */
    uint8_t  isDying;                /* +0x91 */
    uint8_t  isDestroyed;            /* +0x92 */
    uint8_t  audioEnabled;           /* +0x93 */
    struct snd_3dSource audioState;  /* +0x94 engine loop */
    float    _scratch_D8;            /* +0xD8 */
    float    movementSpeed;          /* +0xDC speed saved while the tow cable holds the walker */
    uint16_t followerSBMsgId;        /* +0xE0 */
    uint16_t followerSHMsgId;        /* +0xE2 */
    int16_t  hitCounter;             /* +0xE4 off-camera tick counter */
    uint8_t  aiState;                /* +0xE6 */
    int8_t   legStepIdx;             /* +0xE7 */
    uint16_t attackerMsgId;          /* +0xE8 towing speeder */
    int8_t   _pad_EA[2];             /* +0xEA */
    uint32_t towFireSerial;          /* +0xEC tow-cable fire serial, echoed back in the tag 0xE ping */
    float    walkPhase;              /* +0xF0 */
    float    walkStepThreshold;      /* +0xF4 */
    float    TrackingSpeed;          /* +0xF8 */
    float    stateTimer;             /* +0xFC */
};
_Static_assert(sizeof(struct atat_object_vars) == 256, "atat_object_vars must be 256 bytes");
_Static_assert(offsetof(struct atat_object_vars, def) == 0x34, "atat_object_vars.def at +0x34");
_Static_assert(offsetof(struct atat_object_vars, ctrlMsgIds) == 0x60, "atat_object_vars.ctrlMsgIds at +0x60");
_Static_assert(offsetof(struct atat_object_vars, wasHitFlag) == 0x6C, "atat_object_vars.wasHitFlag at +0x6C");
_Static_assert(offsetof(struct atat_object_vars, walkPhaseReset) == 0x80, "atat_object_vars.walkPhaseReset at +0x80");
_Static_assert(offsetof(struct atat_object_vars, audioEnabled) == 0x93, "atat_object_vars.audioEnabled at +0x93");
_Static_assert(offsetof(struct atat_object_vars, audioState) == 0x94, "atat_object_vars.audioState at +0x94");
_Static_assert(offsetof(struct atat_object_vars, hitCounter) == 0xE4, "atat_object_vars.hitCounter at +0xE4");
_Static_assert(offsetof(struct atat_object_vars, aiState) == 0xE6, "atat_object_vars.aiState at +0xE6");
_Static_assert(offsetof(struct atat_object_vars, attackerMsgId) == 0xE8, "atat_object_vars.attackerMsgId at +0xE8");
_Static_assert(offsetof(struct atat_object_vars, towFireSerial) == 0xEC, "atat_object_vars.towFireSerial at +0xEC");
_Static_assert(offsetof(struct atat_object_vars, walkPhase) == 0xF0, "atat_object_vars.walkPhase at +0xF0");
_Static_assert(offsetof(struct atat_object_vars, stateTimer) == 0xFC, "atat_object_vars.stateTimer at +0xFC");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern uint32_t mission_ModeFlags_704D38;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern struct viewport_state viewport_States_705000[1];
extern uint16_t *particle_MaterialList_704CC4;
extern struct explosions_RGBA explosions_PaletteWater_704080[16];
extern struct explosions_RGBA explosions_PaletteGround_7040E0[16];

/* atat-owned rodata (atat_globals.c). */
extern struct atat_module_props atat_ModuleProps_5FC6A0;

/* HOB model / bone / anchor name literals. */
extern char       ATAT_5FC7C0[5];
extern const char asc_5FC7BC[2];
extern char       JOINT_4_5FC80C[8];
extern char       HEAD_5FC860[5];
extern char       JOINT_4_5FC8B4[8];
extern char       HEAD_5FC908[5];
extern const char JOINT_4_5FCB70[8];
extern char       SB_5FCB78[3];
extern char       BODY_5FCB7C[5];
extern char       HEAD_5FCB84[5];
extern char       NECK_5FCB8C[5];
extern const char JOINT_4_5FCB94[8];
extern char       aA_5FCBE8[2];
extern char       aB_8[2];
extern char       aA_5[2];
extern char       SB_5FCC94[3];
extern char       SH_5FCC98[3];
extern char       SB_5FCC9C[3];
extern char       SH_5FCCA0[3];
extern char       SH_5FCCA4[3];
extern char       SB_5FCCA8[3];

/* Animation resource path literals. */
extern char IMP_STUFF_ATAT_WALK_PATH_5FC99C[];
extern char IMP_STUFF_ATAT_DIE_PATH_5FCA0C[];

/* Assertion source-file + condition-message constants. */
extern const char ATAT_C_5FC75C[];
extern const char SIZEOF_ATAT_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FC78C[];
extern const char ATAT_C_5FC7C8[];
extern const char ATAT_INST_NEQ_NULL_5FC7F8[];
extern const char ATAT_C_5FC814[];
extern const char ATAT_NODE_NECK_NEQ_NULL_5FC844[];
extern const char ATAT_C_5FC868[];
extern const char ATAT_NODE_HEAD_NEQ_NULL_5FC898[];
extern const char ATAT_C_5FC8BC[];
extern const char ATAT_NODE_NECK_NEQ_NULL_5FC8EC[];
extern const char ATAT_C_5FC910[];
extern const char ATAT_NODE_HEAD_NEQ_NULL_5FC940[];
extern const char ATAT_C_5FC95C[];
extern const char SPLINE_NEQ_NULL_5FC98C[];
extern const char ATAT_C_5FC9B0[];
extern const char ATAT_ANIMATION_DATA_ANIM_TYPE_WALK_NEQ_NULL_5FC9E0[];
extern const char ATAT_C_5FCA20[];
extern const char ATAT_ANIMATION_DATA_ANIM_TYPE_DIE_NEQ_NULL_5FCA50[];
extern const char ATAT_C_5FCA7C[];
extern const char ATAT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FCAAC[];
extern const char ATAT_C_5FCAD0[];
extern const char ATAT_ANIMATION_HANDLE_NEQ_ZERO_5FCB00[];
extern const char ATAT_C_5FCB1C[];
extern const char ATAT_L3DPARAM_SPLINE_SPEED_NEQ_ZERO_5FCB4C[];
extern const char ATAT_C_5FCB9C[];
extern const char ATAT_TRACKING_SPEED_GT_ZEO_5FCBCC[];
extern const char ATAT_C_5FCBF4[];
extern const char ATAT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FCC24[];
extern const char ATAT_C_5FCC48[];
extern const char ATAT_ANIMATION_HANDLE_NEQ_ZERO_5FCC78[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
int  __cdecl object_IsVisible_4719A6(struct hal_scene_view *camera, int unused, math_vec3 *point, float radius);
void __cdecl object_ReleasePoolSlot_471C01(struct object_instance_hdr *instance);
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance, const char *name,
                                                         struct hob_node **outScenePtr);
int __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name, int itemIdx,
                                             math_vec3 *dst, math_matrix4x3 *outMatrix, int useCallerMatrix);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
struct message_object *__cdecl message_GetById_46E422(uint16_t id);
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_FirstByCategory_46E464(uint16_t category, uint16_t *iterState);
uint16_t __cdecl message_NextByCategory_46E537(uint16_t *iterState);
uint16_t __cdecl message_AttachFollowerAnchor_46F18B(uint16_t targetId, char *anchorName, math_vec3 *localOffset);

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* world (l3d_FindBoxByName_4CBA48 / l3d_RaycastSplineNodeList_4CC520 /
 * l3d_IsActiveCameraInRangeOf_4CC03B: l3d/l3d.h via aiSys_types.h) */
int  __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx, void *result);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);
int  __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);

/* hal (skeletal-animation track); animSystem_FindOrLoadAnim_45D183: animSystem/animSystem.h */
int  __fastcall hal_CreateSceneAnimTrack_583A70(void *a1, void *a2);
void __fastcall hal_FreeAnimationTrack_583C00(int handle);
int  __fastcall hal_EnableTrackChannel_583C80(unsigned int slot, int channelIdx);
int  __fastcall hal_DisableTrackChannel_583CE0(unsigned int packedHandle);
unsigned int *__fastcall hal_SetTrackTime_583E90(unsigned int slot, float time);
int  __fastcall hal_SetTrackDuration_583F20(unsigned int slot, float duration);
unsigned int *__fastcall hal_EvaluateTrackMatrices_583F70(unsigned int slot);

/* shadows (self-attached projector helpers; sub_* pair is the attach/bind kernel) */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl sfxObj_SetDefaultDetachArgs_487627(struct sfxObj_detach_init_args *initData);
uint16_t __cdecl sfxObj_SpawnDetachedPart_4876B9(struct sfxObj_detach_init_args *initData, struct message_object *self,
                                                 const char *anchorName);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);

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

/* explosions / weapons / worldObjects / gsys */
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);
void __stdcall gsys_free_584960(void *ptr);

/* sfxImpact / sfxJens / particle */
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
uint16_t __cdecl sfxJens_SpawnImpactStreakDefault_485508(math_vec3 *origin, int16_t parentMsgId, float baseSize,
                                                         float peakSize, float lifetime);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
void       __cdecl sfxJens_GetTargetBboxFaceEdges_4858E7(uint16_t targetMsgId, math_vec3 *outCorner,
                                                         math_vec3 *outEdgeX, math_vec3 *outEdgeY, float bboxScale);
uint16_t __cdecl particle_SpawnEmitter_473344(struct particle_emitter_init *initData);

#ifdef __cplusplus
}
#endif
