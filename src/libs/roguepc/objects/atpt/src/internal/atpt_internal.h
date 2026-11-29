#pragma once

/**
 * @file atpt_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        atpt.lib translation unit.
 *
 * atpt.lib is the AI-driven AT-PT walker ground entity: a RESET/INIT/DESTROY/
 * TICK/RENDER/HIT/ALLEGIANCE message state machine driven by aiSys/ai/
 * aiMovement, a HAL skeletal-animation-timed gait (walk / start / stop) with a
 * per-step footfall-SFX cycle, a gun-turret aim pipeline, a lead-aim gun-fire
 * callback with a muzzle-flash pulse, a level-scoped "check your fire" reaction
 * speech throttle, and a death debris/explosion cascade. It owns the per-spawn
 * atpt_object_vars on message_object::vars, plus the module-scoped
 * atpt_LastReactionTime speech throttle.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos) via math's public headers + a ProjectReference. Every
 * other callee -- object, message, aiSys/ai/aiMovement/mission, l3d, world,
 * snd, shadows, explosions, weapons, worldObjects, sfxImpact, sfxJens,
 * animSystem, hal, camera, viewport, speech, gsys -- is declared @c extern here
 * and resolves at the final EXE link.
 *
 * Original source file: ATPT.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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
#include "atpt/atpt.h"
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
/* MSG_EVENT_HIT | MSG_EVENT_DESTROY == 0x7 (event-5 relay). */
#define MSG_EVENT_PROJECTILE_COMMAND 0xAu

/** @brief weapons_ProjectileType: laser variant 4 (AT-PT gun). */
#define WPN_TYPE_LASER_VARIANT_4 0x4

/** @brief sfxImpact_shock_ring_type flags used by the death cascade. */
#define SHOCK_RING_SPHERE_FIRE 0x2
#define SHOCK_RING_SPHERE_ION  0x3
#define SHOCK_RING_FLAG_PULSE  0x8000

/** @brief game_level_id: Fest ground level. */
#define GAME_LV_FEST 0xB

/** @brief speech_cue: "check your fire" reaction line. */
#define CUE_CHECK_YOUR_FIRE_535 0x217
/** @brief speech_cue: alternative reaction line, played on half of the hits on GAME_LV_FEST. */
#define CUE_FEST_REACTION_496   0x1F0

/* ================================================================== */
/*  atpt gait / lifecycle enums (owned typedefs)                      */
/* ================================================================== */

/** @brief Gait animation slot. Original: atpt_anim_type. */
enum atpt_anim_type
{
    ATPT_ANIM_WALK  = 0x0,
    ATPT_ANIM_START = 0x1,
    ATPT_ANIM_STOP  = 0x2,
};

/** @brief Pending gait transition request. Original: atpt_anim_transition_req. */
enum atpt_anim_transition_req
{
    ATPT_ANIM_TRANS_NONE     = 0x0,
    ATPT_ANIM_TRANS_TO_STOP  = 0x1,
    ATPT_ANIM_TRANS_TO_START = 0x2,
    ATPT_ANIM_TRANS_TO_WALK  = 0x3,
};

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

/**
 * @brief Attached-shadow projector record (partial mirror; only the fields
 *        atpt writes are named). Original: shadows_state (struct 959).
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
 * Original: viewport_state.
 */
struct viewport_state
{
    uint8_t  activeFlag;             /* +0x00 */
    uint8_t  pad01[3];               /* +0x01 */
    struct camera_state *activeCamera; /* +0x04 */
    uint8_t  _tail[292];             /* +0x08: opaque remainder to 300 B */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

struct world_query_result;

/* ================================================================== */
/*  atpt level-node definition + per-spawn state (owned typedefs)     */
/* ================================================================== */

/**
 * @brief AT-PT level-node definition (220 B). Original: atpt_def.
 *
 * The per-difficulty values (cones, projectileLockCone) are indexed with
 * game_DifficultyIndex_705508 starting at the named field; on PC the index is
 * always 0.
 */
struct atpt_def
{
    struct ai_spline_object_def base;          /* +0x00 hitPoints @6C, deathFx @70, despawnOffCamera @88, pathNameOffset @8C, followParams @90 */
    int      faction;                          /* +0xA0 */
    int      field_A4;                         /* +0xA4 never read */
    int      hasSecondaryGroup;                /* +0xA8 */
    int      primaryTargetCategory;            /* +0xAC */
    int      secondaryTargetCategory;          /* +0xB0 */
    struct ground_target_cones cones;          /* +0xB4 */
    struct ai_behavior_callback_params fireCallback; /* +0xC8 */
    float    projectileLockCone[1];            /* +0xD8 */
};
_Static_assert(sizeof(struct atpt_def) == 220, "atpt_def must be 220 bytes");
_Static_assert(offsetof(struct atpt_def, faction) == 0xA0, "atpt_def.faction at +0xA0");
_Static_assert(offsetof(struct atpt_def, field_A4) == 0xA4, "atpt_def.field_A4 at +0xA4");
_Static_assert(offsetof(struct atpt_def, hasSecondaryGroup) == 0xA8, "atpt_def.hasSecondaryGroup at +0xA8");
_Static_assert(offsetof(struct atpt_def, primaryTargetCategory) == 0xAC, "atpt_def.primaryTargetCategory at +0xAC");
_Static_assert(offsetof(struct atpt_def, secondaryTargetCategory) == 0xB0, "atpt_def.secondaryTargetCategory at +0xB0");
_Static_assert(offsetof(struct atpt_def, cones) == 0xB4, "atpt_def.cones at +0xB4");
_Static_assert(offsetof(struct atpt_def, cones.trackingSpeed) == 0xBC, "atpt_def.cones.trackingSpeed at +0xBC");
_Static_assert(offsetof(struct atpt_def, fireCallback) == 0xC8, "atpt_def.fireCallback at +0xC8");
_Static_assert(offsetof(struct atpt_def, projectileLockCone) == 0xD8, "atpt_def.projectileLockCone at +0xD8");

/**
 * @brief INIT payload when message_object::flagWord bit 0x20 is set (16 B).
 *        Without that bit the INIT payload is the atpt_def itself.
 */
struct atpt_init_args
{
    char            *name;       /* +0x00 path name */
    uint8_t         *kindRec;    /* +0x04 kindRec[2] == 3 -> position is valid */
    float           *position;   /* +0x08 */
    struct atpt_def *def;        /* +0x0C */
};
_Static_assert(sizeof(struct atpt_init_args) == 16, "atpt_init_args must be 16 bytes");

/**
 * @brief MSG_EVENT_COMMAND payload, tags 1..3 (28 B). Same layout as
 *        aiMovement_spline_event_ping (aiMovement-internal).
 *
 * Tag 1 requests a stop and stores the path-switch arguments (value = delay);
 * tag 2 sets the walk speed (value = speed, ev->Kind.Speed.Now); tag 3
 * requests a start. Only the bytes at +0x08..+0x0A are read as bytes.
 */
struct atpt_path_switch_ping
{
    float    value;             /* +0x00 tag 1 delay, tag 2 speed */
    int      counterThreshold;  /* +0x04 */
    uint8_t  counterIdx;        /* +0x08 */
    uint8_t  flagIdx;           /* +0x09 */
    uint8_t  flagValue;         /* +0x0A */
    uint8_t  _pad0B[13];        /* +0x0B */
    uint8_t  tag;               /* +0x18 read sign-extended */
    uint8_t  _pad19[3];         /* +0x19 */
};
_Static_assert(sizeof(struct atpt_path_switch_ping) == 28, "atpt_path_switch_ping must be 28 bytes");
_Static_assert(offsetof(struct atpt_path_switch_ping, counterThreshold) == 0x04, "atpt_path_switch_ping.counterThreshold at +0x04");
_Static_assert(offsetof(struct atpt_path_switch_ping, counterIdx) == 0x08, "atpt_path_switch_ping.counterIdx at +0x08");
_Static_assert(offsetof(struct atpt_path_switch_ping, flagIdx) == 0x09, "atpt_path_switch_ping.flagIdx at +0x09");
_Static_assert(offsetof(struct atpt_path_switch_ping, flagValue) == 0x0A, "atpt_path_switch_ping.flagValue at +0x0A");
_Static_assert(offsetof(struct atpt_path_switch_ping, tag) == 0x18, "atpt_path_switch_ping.tag at +0x18");

/**
 * @brief MSG_EVENT_COMMAND payload, tag 8 (28 B). Same layout as the mission
 *        sender's ai_set_faction_ping; the faction is a full int.
 */
struct atpt_set_faction_ping
{
    int      faction;           /* +0x00 */
    uint8_t  _unset04[20];      /* +0x04 */
    uint8_t  tag;               /* +0x18 */
    uint8_t  _pad19[3];         /* +0x19 */
};
_Static_assert(sizeof(struct atpt_set_faction_ping) == 28, "atpt_set_faction_ping must be 28 bytes");
_Static_assert(offsetof(struct atpt_set_faction_ping, tag) == 0x18, "atpt_set_faction_ping.tag at +0x18");

/** @brief Per-spawn AT-PT runtime state (184 B). Original: atpt_object_vars. */
struct atpt_object_vars
{
    struct object_vars_hdr base;               /* +0x00 pose, +0x30 inst */
    struct atpt_def *def;                      /* +0x34 */
    struct aiSys_AiVars *aiVars;               /* +0x38 */
    struct object_part *tnode_Guns;            /* +0x3C */
    struct object_part *tnode_Barrels;         /* +0x40 */
    struct hob_node *tnodePtr_Guns;            /* +0x44 */
    struct hob_node *tnodePtr_Barrels;         /* +0x48 */
    struct shadows_state *shadow;              /* +0x4C */
    float    scaledBoundRadius;                /* +0x50 */
    float    scale;                            /* +0x54 */
    float    TrackingSpeed;                    /* +0x58 */
    float    muzzleFlashPhase;                 /* +0x5C */
    float    muzzleFlashScalar;                /* +0x60 */
    float    turretYaw;                        /* +0x64 */
    float    turretPitch;                      /* +0x68 */
    int16_t  lifeCycleState;                   /* +0x6C */
    int16_t  field6E;                          /* +0x6E written 0, never read */
    float    walkPhase;                        /* +0x70 */
    float    nextFootfallThreshold;            /* +0x74 */
    int16_t  footfallPatternIdx;               /* +0x78 */
    uint16_t ctrlMsgIds[5];                    /* +0x7A [2] unused */
    uint16_t walkMode;                         /* +0x84 atpt_anim_type */
    int16_t  field86;                          /* +0x86 unused */
    void    *AnimationData[3];                 /* +0x88 */
    uint32_t AnimationObjectHandle;            /* +0x94 */
    uint32_t AnimationHandle;                  /* +0x98 */
    float    walkPhaseReset;                   /* +0x9C */
    float    walkRate;                         /* +0xA0 */
    float    walkPeriod;                       /* +0xA4 */
    float    pathSwitchDelay;                  /* +0xA8 COMMAND tag 1 payload +0x00 */
    int      pathSwitchCounterThreshold;       /* +0xAC COMMAND tag 1 payload +0x04 */
    uint8_t  pathSwitchCounterIdx;             /* +0xB0 COMMAND tag 1 payload +0x08 */
    uint8_t  pathSwitchFlagIdx;                /* +0xB1 COMMAND tag 1 payload +0x09 */
    uint8_t  pathSwitchFlagValue;              /* +0xB2 COMMAND tag 1 payload +0x0A */
    uint8_t  animTransitionReq;                /* +0xB3 atpt_anim_transition_req */
    int      cullOutOfRangeCounter;            /* +0xB4 */
};
_Static_assert(sizeof(struct atpt_object_vars) == 184, "atpt_object_vars must be 184 bytes");
_Static_assert(offsetof(struct atpt_object_vars, def) == 0x34, "atpt_object_vars.def at +0x34");
_Static_assert(offsetof(struct atpt_object_vars, shadow) == 0x4C, "atpt_object_vars.shadow at +0x4C");
_Static_assert(offsetof(struct atpt_object_vars, TrackingSpeed) == 0x58, "atpt_object_vars.TrackingSpeed at +0x58");
_Static_assert(offsetof(struct atpt_object_vars, lifeCycleState) == 0x6C, "atpt_object_vars.lifeCycleState at +0x6C");
_Static_assert(offsetof(struct atpt_object_vars, ctrlMsgIds) == 0x7A, "atpt_object_vars.ctrlMsgIds at +0x7A");
_Static_assert(offsetof(struct atpt_object_vars, walkMode) == 0x84, "atpt_object_vars.walkMode at +0x84");
_Static_assert(offsetof(struct atpt_object_vars, AnimationObjectHandle) == 0x94, "atpt_object_vars.AnimationObjectHandle at +0x94");
_Static_assert(offsetof(struct atpt_object_vars, walkPhaseReset) == 0x9C, "atpt_object_vars.walkPhaseReset at +0x9C");
_Static_assert(offsetof(struct atpt_object_vars, pathSwitchDelay) == 0xA8, "atpt_object_vars.pathSwitchDelay at +0xA8");
_Static_assert(offsetof(struct atpt_object_vars, pathSwitchCounterThreshold) == 0xAC, "atpt_object_vars.pathSwitchCounterThreshold at +0xAC");
_Static_assert(offsetof(struct atpt_object_vars, pathSwitchCounterIdx) == 0xB0, "atpt_object_vars.pathSwitchCounterIdx at +0xB0");
_Static_assert(offsetof(struct atpt_object_vars, pathSwitchFlagIdx) == 0xB1, "atpt_object_vars.pathSwitchFlagIdx at +0xB1");
_Static_assert(offsetof(struct atpt_object_vars, pathSwitchFlagValue) == 0xB2, "atpt_object_vars.pathSwitchFlagValue at +0xB2");
_Static_assert(offsetof(struct atpt_object_vars, animTransitionReq) == 0xB3, "atpt_object_vars.animTransitionReq at +0xB3");
_Static_assert(offsetof(struct atpt_object_vars, cullOutOfRangeCounter) == 0xB4, "atpt_object_vars.cullOutOfRangeCounter at +0xB4");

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
 * atpt_FireGunCallback_4921A5 sends command 0 (lock on) to a laser.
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
extern int      game_levelId_704264;
extern float    game_ElapsedSeconds_704268;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern struct viewport_state viewport_States_705000[1];

/* atpt-owned rodata (atpt_globals.c). */
extern const float     atpt_InstanceModuleData_5FCCB0[4];
extern const math_vec3 atpt_ForwardAxisZ_5FCCC0;
extern const math_vec3 atpt_ProjectileSpawnScale_5FCCD0;
extern const float     atpt_FootfallThresholds_Walk_5FCCE0[5];
extern const uint8_t   atpt_FootfallPattern_Walk_5FCCF4[4];
extern const float     atpt_FootfallThresholds_Start_5FCCF8[4];
extern const uint8_t   atpt_FootfallPattern_Start_5FCD08[4];
extern const float     atpt_FootfallThresholds_Stop_5FCD10[2];
extern const char      atpt_GunAnchorName_5FD1A0[4];
extern const char      atpt_NoNameSentinel_5FCD78[2];
extern float           atpt_LastReactionTime_64C3AC;
extern uint8_t         atpt_FootfallPattern_Stop_64C3B0[4];

/* HOB model / bone name literals. */
extern char ATPT_IMP_5FCD7C[];
extern char ROHR_TRA_5FCDCC[];
extern char BARREL_T_5FCE24[];

/* Animation resource path literals. */
extern char REB_STUFF_ATPT_WALK_PATH_5FCEBC[];
extern char REB_STUFF_ATPT_START_PATH_5FCF2C[];
extern char REB_STUFF_ATPT_STOP_PATH_5FCFA4[];

/* Assertion source-file + condition-message constants. */
extern const char ATPT_C_5FCD18[];
extern const char SIZEOF_ATPT_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FCD48[];
extern const char ATPT_C_5FCD88[];
extern const char ATPT_INST_NEQ_NULL_5FCDB8[];
extern const char ATPT_C_5FCDD8[];
extern const char ATPT_TNODE_GUNS_NEQ_NULL_5FCE08[];
extern const char ATPT_C_5FCE30[];
extern const char ATPT_TNODE_BARRELS_NEQ_NULL_5FCE60[];
extern const char ATPT_C_5FCE7C[];
extern const char SPLINE_NEQ_NULL_5FCEAC[];
extern const char ATPT_C_5FCED0[];
extern const char ATPT_ANIMATION_DATA_ANIM_TYPE_WALK_NEQ_NULL_5FCF00[];
extern const char ATPT_C_5FCF44[];
extern const char ATPT_ANIMATION_DATA_ANIM_TYPE_START_NEQ_NULL_5FCF74[];
extern const char ATPT_C_5FCFB8[];
extern const char ATPT_ANIMATION_DATA_ANIM_TYPE_STOP_NEQ_NULL_5FCFE8[];
extern const char ATPT_C_5FD014[];
extern const char ATPT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FD044[];
extern const char ATPT_C_5FD068[];
extern const char ATPT_ANIMATION_HANDLE_NEQ_ZERO_5FD098[];
extern const char ATPT_C_5FD0B4[];
extern const char ATPT_L3DPARAM_SPLINE_SPEED_NEQ_ZERO_5FD0E4[];
extern const char ATPT_C_5FD108[];
extern const char EV_KIND_SPEED_NOW_NEQ_ZERO_5FD138[];
extern const char ATPT_C_5FD154[];
extern const char ATPT_TRACKING_SPEED_GT_ZERO_5FD184[];
extern const char ATPT_C_5FD1A4[];
extern const char ATPT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FD1D4[];
extern const char ATPT_C_5FD1F8[];
extern const char ATPT_ANIMATION_HANDLE_NEQ_ZERO_5FD228[];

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

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* l3d / world (l3d_FindBoxByName_4CBA48: l3d/l3d.h) */
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
int  __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx, void *result);

/* hal (skeletal-animation track); animSystem_FindOrLoadAnim_45D183: animSystem/animSystem.h */
int  __fastcall hal_CreateSceneAnimTrack_583A70(void *a1, void *a2);
void __fastcall hal_FreeAnimationTrack_583C00(int handle);
int  __fastcall hal_EnableTrackChannel_583C80(unsigned int slot, int channelIdx);
int  __fastcall hal_DisableTrackChannel_583CE0(unsigned int packedHandle);
unsigned int *__fastcall hal_SetTrackTime_583E90(unsigned int slot, float time);
int  __fastcall hal_SetTrackDuration_583F20(unsigned int slot, float duration);
unsigned int *__fastcall hal_EvaluateTrackMatrices_583F70(unsigned int slot);

/* snd -- single-pointer __thiscall callee handled via __fastcall (ABI-identical). */
int  __fastcall snd_PlayOneShot3D_58A6E3(void *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);

#include "speech/speech.h"   /* speech_PlayConditional_48B44B */

/* shadows / explosions / weapons / worldObjects / camera / viewport / gsys */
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
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);
void __stdcall gsys_free_584960(void *ptr);

/* sfxImpact / sfxJens */
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);

#ifdef __cplusplus
}
#endif
