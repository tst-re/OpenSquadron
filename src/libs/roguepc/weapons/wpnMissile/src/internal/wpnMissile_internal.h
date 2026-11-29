#pragma once

/**
 * @file wpnMissile_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        wpnMissile.lib translation unit.
 *
 * wpnMissile.lib is the homing / cluster missile projectile driver: it owns the
 * message-object handler for weapons_ProjectileType 10 / 11 / 13 / 14, the
 * per-frame homing steering + terrain-avoidance tick, the incoming-missile
 * warning tone (beep cadence + close-range loop on the targeted player), the
 * camera fly-by loop channel pool, the burnout fall step, the cluster fan-out
 * spawner and the cluster target-ranking query.
 *
 * It uses math.lib (Vec3 length / normalize / cross / dot, Acos, quaternion
 * build + multiply + rotate, orthonormalize, compact-xform matrix build) via
 * math's public headers + a ProjectReference. The object public headers supply
 * object_simple_instance / hal_scene_view and the object_* prototypes (header-only
 * use, no ProjectReference). Every other callee -- message, tileLight, world,
 * sfxImpact, sfxHolger, weapons, explosions, raytest, snd, gsys -- is declared
 * @c extern here and resolves at the final EXE link.
 *
 * Original source file: wpn_missile.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "math/types.h"
#include "ai/ai.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"

#include "object/object_types.h"   /* object_simple_instance, object_instance_hdr, hob_object, hal_scene_view */
#include "object/object.h"         /* object_LookupAndAllocInstance, object_DisposeInstance, object_QueueIfVisible */
#include "message/message.h"         /* message_object, message_event_type, message_* prototypes */
#include "message/message_events.h"  /* damage_event */

#include "wpnMissile/wpnMissile.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  decompiler pseudocode byte/word accessors + qmemcpy alias                */
/* ================================================================== */

#undef LOBYTE
#undef HIBYTE
#undef LOWORD
#undef HIWORD
#define LOBYTE(x)  (*((uint8_t  *)&(x)))
#define HIBYTE(x)  (*((uint8_t  *)&(x) + sizeof(x) - 1))
#define LOWORD(x)  (*((uint16_t *)&(x)))
#define HIWORD(x)  (*((uint16_t *)&(x) + 1))
#define qmemcpy    memcpy

/**
 * @brief Copy one 32-bit float slot as raw bits (the binary moves these
 *        values through an integer register, not the FPU).
 */
#define WPN_MISSILE_COPY_F32(dst, src)  memcpy(&(dst), &(src), sizeof(uint32_t))

/** @brief gsys.lib: report a failed assertion (the original _assert continues). */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/* Original _assert(msg, file, line); it can return, so execution continues. */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief weapons_ProjectileType value used by cluster fan-out. */
#define WPN_TYPE_MISSILE_FAST  0xA

/**
 * @brief weapons_ProjectileCommand.command sub-opcodes the missile handler
 *        acts on. Original: wpnMissile_Command.
 *
 * Command 2 (the laser lifetime command) has no missile case and falls to
 * the default. Command 3 sets maxSpeed and then runs the command 1 body.
 */
enum wpnMissile_Command
{
    WPN_MISSILE_CMD_LOCK_ON      = 0x0, /**< lock on targetMsgId with the tracking parameters */
    WPN_MISSILE_CMD_DAMAGE_SCALE = 0x1, /**< hp *= value, clamped to 65535 */
    WPN_MISSILE_CMD_MAX_SPEED    = 0x3, /**< maxSpeed = value, then the DAMAGE_SCALE body */
    WPN_MISSILE_CMD_HOMING_DELAY = 0x4, /**< homingDelay = value */
    WPN_MISSILE_CMD_MARK_DESTROY = 0x5, /**< sets hasReceivedDestroy (no reader) */
};

/** @brief wpnMissile_Instance.trackingMode values. Original: wpnMissile_TrackMode. */
enum wpnMissile_TrackMode
{
    WPN_MISSILE_TRACK_GUIDED        = 0x0, /**< steer only, no terrain probe */
    WPN_MISSILE_TRACK_TERRAIN_AVOID = 0x1, /**< steer + pitch up near the ground */
    WPN_MISSILE_TRACK_MAX           = 0x2,
};

/** @brief Ray/height query result. Original: world_query_result. */
struct world_query_result
{
    math_vec3 position;
    math_vec3 normal;
    float fraction;
    float distance;
    float targetVolume;
    const char *  hitPartRecord;
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");

/** @brief 3D positional audio source (68 B). Original: snd_3dSource. */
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

/** @brief Particle-system RGBA color entry. Original: particle_color. */
struct particle_color
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct particle_color) == 4, "particle_color must be 4 bytes");

/** @brief Impact-trail RGBA color entry. Original: trails_rgba. */
struct trails_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct trails_rgba) == 4, "trails_rgba must be 4 bytes");

/** @brief AI multi-category target search block. Original: ai_MultiCategorySearch. */
struct ai_MultiCategorySearch
{
    math_vec3 origin;
    math_vec3 coneAxis;
    float coneHalfAngleDeg;
    float maxRange;
    float minRange;
    uint8_t *categoryListPtr;
    uint16_t excludeMsgId;
    uint8_t  enforceStuckCheck;
    char     pad43[1];
    uint16_t resultIds[32];
};
_Static_assert(sizeof(struct ai_MultiCategorySearch) == 108, "ai_MultiCategorySearch must be 108 bytes");

/** @brief Mission run-stat counters (wpnMissile bumps shotsHit). Original: mission_run_stats. */
struct mission_run_stats
{
    int completionTime;
    int shotsFired;
    int shotsHit;
    uint16_t enemiesDestroyed;
    uint8_t  friendlySaves;
    uint8_t  bonusesCollected;
};
_Static_assert(sizeof(struct mission_run_stats) == 16, "mission_run_stats must be 16 bytes");

/**
 * @brief MSG_EVENT_INIT / MSG_EVENT_PRIVATE payload of a dynamic light
 *        (32 bytes), built on the stack by the missile handler.
 *        Original: tileLight_SpawnInit (layout owned by tileLight.lib).
 */
struct tileLight_SpawnInit
{
    math_vec3 position;           /* +0x00 world units */
    float    radius;              /* +0x0C world units */
    uint16_t updateFlags;         /* +0x10 TILELIGHT_UPDATE_* */
    uint16_t pad12;               /* +0x12 */
    void    *palette;             /* +0x14 hal_color_rgba palette */
    uint8_t  animFrameStart;      /* +0x18 */
    uint8_t  animFrameEnd;        /* +0x19 */
    uint16_t pad1A;               /* +0x1A */
    float    animSpeed;           /* +0x1C */
};
_Static_assert(sizeof(struct tileLight_SpawnInit) == 0x20, "tileLight_SpawnInit must be 32 bytes");
_Static_assert(offsetof(struct tileLight_SpawnInit, radius) == 0x0C, "tileLight_SpawnInit.radius @ +0x0C");
_Static_assert(offsetof(struct tileLight_SpawnInit, updateFlags) == 0x10, "tileLight_SpawnInit.updateFlags @ +0x10");
_Static_assert(offsetof(struct tileLight_SpawnInit, palette) == 0x14, "tileLight_SpawnInit.palette @ +0x14");
_Static_assert(offsetof(struct tileLight_SpawnInit, animFrameStart) == 0x18, "tileLight_SpawnInit.animFrameStart @ +0x18");
_Static_assert(offsetof(struct tileLight_SpawnInit, animSpeed) == 0x1C, "tileLight_SpawnInit.animSpeed @ +0x1C");

/**
 * @brief MSG_EVENT_INIT payload of a projectile (32 bytes), built on the
 *        stack by weapons_SpawnProjectile_4C3D33.
 *        Original: weapons_ProjectileSpawnData (layout owned by weapons.lib).
 */
struct weapons_ProjectileSpawnData
{
    math_vec3        scale;         /* +0x00 model scale */
    const math_pose *xform;         /* +0x0C spawn pose */
    float            speed;         /* +0x10 speed along axisX */
    int              weaponType;    /* +0x14 weapons_ProjectileType (dword) */
    uint16_t         sourceMsgId;   /* +0x18 shooter */
    int16_t          emitTileLight; /* +0x1A */
    uint16_t         power;         /* +0x1C -> hp */
    uint16_t         pad1E;         /* +0x1E */
};
_Static_assert(sizeof(struct weapons_ProjectileSpawnData) == 0x20, "weapons_ProjectileSpawnData must be 32 bytes");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, xform) == 0x0C, "SpawnData.xform @ +0x0C");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, speed) == 0x10, "SpawnData.speed @ +0x10");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, weaponType) == 0x14, "SpawnData.weaponType @ +0x14");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, sourceMsgId) == 0x18, "SpawnData.sourceMsgId @ +0x18");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, power) == 0x1C, "SpawnData.power @ +0x1C");

/**
 * @brief MSG_EVENT_QUERY_HP payload (8 bytes). Original: message_query_hp_payload.
 *
 * The sender presets requesterMsgId / kindCode to 0xFFFF; a receiver that
 * answers writes a kind code at +0x02 (and optionally hit points at +0x04).
 */
struct message_query_hp_payload
{
    uint16_t requesterMsgId;  /* +0x00 */
    int16_t  kindCode;        /* +0x02 -1 = unanswered */
    int      hitPoints;       /* +0x04 */
};
_Static_assert(sizeof(struct message_query_hp_payload) == 8, "message_query_hp_payload must be 8 bytes");
_Static_assert(offsetof(struct message_query_hp_payload, kindCode) == 0x02, "message_query_hp_payload.kindCode @ +0x02");

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (32 bytes).
 *        Original: weapons_ProjectileCommand.
 *
 * command is a sub-opcode: 0 = lock on targetMsgId, 1 = hp *= value,
 * 2 = lifetime = value / speed with mode flags (laser), 3 = maxSpeed = value
 * then hp *= value (missile), 4 = homing delay = value (missile),
 * 5 = mark destroyed, 6 = splash radius = value (bomb). Lock-on reads
 * trackingPeriod, maxActiveTime, lockParam0C (laser: homing turn rate in
 * degrees per 1/30 s; missile: maxSpeed), lockParam10 (laser: lock cone
 * half-angle in degrees; missile: maneuverFactor) and trackingMode.
 * A sender writes only the fields its sub-opcode reads.
 *
 * wpnMissile_MissileHandler_4C6630 is the missile receiver;
 * wpnMissile_ClusterFanout_4C7EC5 sends commands 0 and 5.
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

/**
 * @brief Homing / cluster missile per-instance state (196 bytes, lives in a
 *        256-byte message-object slot). Original: wpnMissile_Instance
 *        (MISSILE_VARS in wpn_missile.c).
 *
 * position / forward / right / velocity form a math_pose; the handler reads
 * only its position, axisX (forward) and axisY (right) and never the pose
 * velocity slot. lockOnCellId is written only when a lock succeeds.
 * hasReachedActivationTime marks a burned-out motor; maxActiveTime is the
 * motor burn time. hasReceivedDestroy is written but never read.
 */
struct wpnMissile_Instance
{
    struct object_simple_instance *renderInstance; /* +0x00 */
    math_vec3 position;                 /* +0x04 */
    math_vec3 forward;                  /* +0x10 */
    math_vec3 right;                    /* +0x1C */
    math_vec3 velocity;                 /* +0x28 */
    math_vec3 scale;                    /* +0x34 model scale */
    float    timeAlive;                 /* +0x40 */
    uint16_t sourceMsgId;               /* +0x44 */
    uint16_t tileLightId;               /* +0x46 */
    uint16_t hp;                        /* +0x48 */
    uint16_t weaponType;                /* +0x4A read sign-extended (movsx) */
    uint16_t lockOnLinkId;              /* +0x4C */
    uint16_t lockOnCellId;              /* +0x4E */
    uint8_t  hasLockOn;                 /* +0x50 */
    uint8_t  hasLockOnEnabled;          /* +0x51 */
    uint8_t  hasReachedActivationTime;  /* +0x52 motor burned out */
    signed char trackingMode;           /* +0x53 wpnMissile_TrackMode (movsx) */
    float    maxActiveTime;             /* +0x54 motor burn time */
    float    speed;                     /* +0x58 */
    float    speedAccel;                /* +0x5C */
    float    trackingTimer;             /* +0x60 */
    float    trackingPeriod;            /* +0x64 */
    float    maneuverFactor;            /* +0x68 */
    float    maxSpeed;                  /* +0x6C */
    float    homingDelay;               /* +0x70 time before a pending lock arms */
    float    warningBeepTimer;          /* +0x74 seconds to the next warning beep */
    uint16_t smokeStreamId;             /* +0x78 */
    uint8_t  isPlayerTarget;            /* +0x7A */
    uint8_t  warningToneActive;         /* +0x7B */
    struct snd_3dSource warningTone;    /* +0x7C close-range warning loop (sound 65) */
    uint8_t  flybySourceIdx;            /* +0xC0 index into wpnMissile_Sources_64C608, 0xFF = none */
    uint8_t  isCluster;                 /* +0xC1 fans out at burnout (weaponType 14) */
    uint8_t  hasReceivedDestroy;        /* +0xC2 */
    uint8_t  clusterFanoutFlag;         /* +0xC3 cluster children get lock-on commands */
};
_Static_assert(sizeof(struct wpnMissile_Instance) == 196, "wpnMissile_Instance must be 196 bytes");
_Static_assert(offsetof(struct wpnMissile_Instance, scale) == 0x34, "wpnMissile_Instance.scale @ +0x34");
_Static_assert(offsetof(struct wpnMissile_Instance, trackingMode) == 0x53, "wpnMissile_Instance.trackingMode @ +0x53");
_Static_assert(offsetof(struct wpnMissile_Instance, homingDelay) == 0x70, "wpnMissile_Instance.homingDelay @ +0x70");
_Static_assert(offsetof(struct wpnMissile_Instance, warningBeepTimer) == 0x74, "wpnMissile_Instance.warningBeepTimer @ +0x74");
_Static_assert(offsetof(struct wpnMissile_Instance, warningToneActive) == 0x7B, "wpnMissile_Instance.warningToneActive @ +0x7B");
_Static_assert(offsetof(struct wpnMissile_Instance, warningTone) == 0x7C, "wpnMissile_Instance.warningTone @ +0x7C");
_Static_assert(offsetof(struct wpnMissile_Instance, flybySourceIdx) == 0xC0, "wpnMissile_Instance.flybySourceIdx @ +0xC0");
_Static_assert(offsetof(struct wpnMissile_Instance, isCluster) == 0xC1, "wpnMissile_Instance.isCluster @ +0xC1");
_Static_assert(offsetof(struct wpnMissile_Instance, clusterFanoutFlag) == 0xC3, "wpnMissile_Instance.clusterFanoutFlag @ +0xC3");

/* ================================================================== */
/*  wpnMissile-owned data globals (wpnMissile_globals.c)              */
/* ================================================================== */

extern uint8_t wpnMissile_ChannelStackTop_64C600;
extern struct snd_3dSource wpnMissile_Sources_64C608[4];
extern uint8_t wpnMissile_ChannelStack_64C718[4];
extern float wpnMissile_LodDepths_601FB0[2];
extern math_vec3 wpnMissile_ClusterChildScale_601FB8;

/* wpnMissile-owned assertion / source-path constants (blank-sized). */
extern char WPN_MISSILE_C_601FC4[52];
extern char SIZEOF_MISSILE_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_601FF8[44];
extern char WPN_MISSILE_C_602024[52];
extern char MV_INST_NEQ_NULL_602058[17];
extern char WPN_MISSILE_C_60206C[52];
extern char OBJ_POOL_NEQ_NULL_6020A0[20];
extern char WPN_MISSILE_C_6020B4[52];
extern char MC_MAXACTIVETIME_GTEQ_ZERO_6020E8[26];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern char    *weapons_ModelName_601CE0[15];
extern uint8_t  weapons_LightPaletteBand_601CD0[16];
extern void    *weapons_LightsPalette_704070;
extern struct particle_color *particle_ColorPalette_704CC8;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern math_vec3 audio_ListenerPos_707A80;
extern uint8_t  game_CutsceneActive_7041CF;
extern struct mission_run_stats mission_RunStats_7041D0;
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object: prototypes come from object/object.h */

/* message: prototypes come from message/message.h */

/* tileLight (used as message_NewObject callback) */
int __cdecl tileLight_HandleMessage_4D40E1(struct message_object *self, uint16_t eventType, void *data);

/* viewport / world */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);
int      __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);
float    __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx,
                                                   struct world_query_result *result);

/* sfx */
uint16_t __cdecl sfxImpact_SpawnImpactTrail_47FFA3(uint16_t parentMsgId, float lifetime, int16_t width,
                                                   math_vec3 *anchorOffset, struct trails_rgba *colorPtr,
                                                   uint8_t flags, uint8_t useColorPtr);
void     __cdecl sfxHolger_DestroyTrail_481352(uint16_t trailMsgId);

/* weapons */
uint16_t __cdecl weapons_FindFirstTargetHit_4C3B73(const math_pose *sourcePos, uint16_t selfId, float maxDistance,
                                                   uint16_t alsoSkipId, uint16_t targetCategory,
                                                   struct world_query_result *outResult);
uint16_t __cdecl weapons_SpawnProjectile_4C3D33(int weaponType, uint16_t sourceMsgId,
                                                const math_pose *xformPtr, const math_vec3 *modelScaleVec,
                                                int16_t enableLockOn, float velocityScalar, float powerScale);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);

/* explosions */
uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const math_vec3 *origin);
void     __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);

/* raytest */
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);


/* snd (snd_StopSource is __thiscall in the EXE -- single ptr => ecx == __fastcall) */
char __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);
int  __fastcall snd_StartLoopSource3D_58AD55(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                             float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                             uint16_t loopFlags, uint8_t minVol127, uint8_t maxVol127);
char __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                         float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                         uint8_t minVol127, uint8_t maxVol127);

#ifdef __cplusplus
}
#endif
