#pragma once

/**
 * @file atst_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        atst.lib translation unit.
 *
 * atst.lib is the AI-driven Imperial AT-ST walker ground entity: an INIT/
 * DESTROY/TICK/RENDER/HIT/ALLEGIANCE message state machine driven by aiSys/ai/
 * aiMovement, a HAL skeletal-animation-timed gait (walk / start / stop) with a
 * per-leg footstep-SFX cycle, a head+chin turret aim pipeline, a chin-blaster
 * fire callback with muzzle-flash + charge-loop audio, and a lethal-hit debris/
 * explosion cascade with a live->destroyed model swap. It owns the per-spawn
 * atst_object_vars on message_object::vars; its level definition is atst_def.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos) via math's public headers + a ProjectReference. Every
 * other callee -- object, message, aiSys/ai/aiMovement/mission, l3d, world,
 * snd, shadows, explosions, weapons, worldObjects, sfxImpact, sfxJens,
 * animSystem, hal, camera, gsys, nop -- is declared @c extern here and resolves
 * at the final EXE link.
 *
 * Original source file: ATST.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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
#include "atst/atst.h"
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

/** @brief weapons_ProjectileType: laser variant 3 (chin blaster). */
#define WPN_TYPE_LASER_VARIANT_3 0x3

/** @brief sfxImpact_shock_ring_type flags used by the death cascade. */
#define SHOCK_RING_BIG         0x1
#define SHOCK_RING_SPHERE_FIRE 0x2
#define SHOCK_RING_FLAG_PULSE  0x8000

/* ================================================================== */
/*  atst gait / lifecycle enums (owned typedefs)                      */
/* ================================================================== */

/** @brief Gait animation slot. Original: atst_anim_type (struct 1168). */
enum atst_anim_type
{
    ATST_ANIM_WALK  = 0x0,
    ATST_ANIM_START = 0x1,
    ATST_ANIM_STOP  = 0x2,
};

/** @brief Pending gait transition request. Original: atst_anim_transition_req. */
enum atst_anim_transition_req
{
    ATST_ANIM_TRANS_NONE     = 0x0,
    ATST_ANIM_TRANS_TO_STOP  = 0x1,
    ATST_ANIM_TRANS_TO_START = 0x2,
    ATST_ANIM_TRANS_TO_WALK  = 0x3,
};

/** @brief Chassis lifecycle state. Original: atst_lifecycle_state. */
enum atst_lifecycle_state
{
    ATST_LIFE_SPAWN = 0x0,
    ATST_LIFE_ALIVE = 0x1,
    ATST_LIFE_DYING = 0x2,
    ATST_LIFE_DEAD  = 0x3,
};

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

/** @brief 3D positional audio source. Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/**
 * @brief Attached-shadow projector record (partial mirror; only the fields
 *        atst writes are named). Original: shadows_state (struct 959).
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

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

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
 * @brief MSG_EVENT_RENDER payload (12 B). Original: view_render_context.
 */
struct view_render_context
{
    struct hal_scene_view *camera;              /* +0x00 */
    void    *_unused4;                       /* +0x04 */
    struct hal_scene_node **shadowList;      /* +0x08 */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/* ================================================================== */
/*  atst level-node definition + event payloads (owned typedefs)      */
/* ================================================================== */

/**
 * @brief AT-ST level-node definition (224 B). Original: atst_def.
 *
 * The per-difficulty values (cones, aimMaxTurnDeg) are indexed with
 * game_DifficultyIndex_705508 starting at the named field; on PC the index is
 * always 0.
 */
struct atst_def
{
    struct ai_spline_object_def base;          /* +0x00 hitPoints @6C, deathFx @70, despawnOffCamera @88, pathNameOffset @8C, followParams @90 */
    int      faction;                          /* +0xA0 */
    int      hasSecondaryGroup;                /* +0xA4 */
    int      wreckMode;                        /* +0xA8 0 swap to atstdest, 1 ground decal, other plain */
    int      primaryTargetCategory;            /* +0xAC */
    int      secondaryTargetCategory;          /* +0xB0 */
    struct ground_target_cones cones;          /* +0xB4 */
    struct ai_behavior_callback_params fireCallback; /* +0xC8 */
    float    aimMaxTurnDeg[1];                 /* +0xD8 */
    int      field_DC;                         /* +0xDC never read */
};
_Static_assert(sizeof(struct atst_def) == 224, "atst_def must be 224 bytes");
_Static_assert(offsetof(struct atst_def, faction) == 0xA0, "atst_def.faction at +0xA0");
_Static_assert(offsetof(struct atst_def, hasSecondaryGroup) == 0xA4, "atst_def.hasSecondaryGroup at +0xA4");
_Static_assert(offsetof(struct atst_def, wreckMode) == 0xA8, "atst_def.wreckMode at +0xA8");
_Static_assert(offsetof(struct atst_def, primaryTargetCategory) == 0xAC, "atst_def.primaryTargetCategory at +0xAC");
_Static_assert(offsetof(struct atst_def, secondaryTargetCategory) == 0xB0, "atst_def.secondaryTargetCategory at +0xB0");
_Static_assert(offsetof(struct atst_def, cones) == 0xB4, "atst_def.cones at +0xB4");
_Static_assert(offsetof(struct atst_def, cones.trackingSpeed) == 0xBC, "atst_def.cones.trackingSpeed at +0xBC");
_Static_assert(offsetof(struct atst_def, fireCallback) == 0xC8, "atst_def.fireCallback at +0xC8");
_Static_assert(offsetof(struct atst_def, aimMaxTurnDeg) == 0xD8, "atst_def.aimMaxTurnDeg at +0xD8");
_Static_assert(offsetof(struct atst_def, field_DC) == 0xDC, "atst_def.field_DC at +0xDC");

/**
 * @brief INIT payload when message_object::flagWord bit 0x20 is set (16 B,
 *        the generator's objGenerator_spawn prefix). Without that bit the
 *        INIT payload is the atst_def itself.
 */
struct atst_init_args
{
    char            *name;       /* +0x00 path name */
    uint8_t         *kindRec;    /* +0x04 kindRec[2] == 3 -> position is valid */
    float           *position;   /* +0x08 */
    struct atst_def *def;        /* +0x0C */
};
_Static_assert(sizeof(struct atst_init_args) == 16, "atst_init_args must be 16 bytes");

/**
 * @brief MSG_EVENT_COMMAND payload, tags 1..3 (28 B). Same layout as
 *        aiMovement_spline_event_ping (aiMovement-internal).
 *
 * Tag 1 requests a stop and stores the path-switch arguments (value = delay);
 * tag 2 sets the walk speed (value = speed, ev->Kind.Speed.Now); tag 3
 * requests a start. Only the bytes at +0x08..+0x0A are read as bytes.
 */
struct atst_path_switch_ping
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
_Static_assert(sizeof(struct atst_path_switch_ping) == 28, "atst_path_switch_ping must be 28 bytes");
_Static_assert(offsetof(struct atst_path_switch_ping, counterThreshold) == 0x04, "atst_path_switch_ping.counterThreshold at +0x04");
_Static_assert(offsetof(struct atst_path_switch_ping, counterIdx) == 0x08, "atst_path_switch_ping.counterIdx at +0x08");
_Static_assert(offsetof(struct atst_path_switch_ping, flagIdx) == 0x09, "atst_path_switch_ping.flagIdx at +0x09");
_Static_assert(offsetof(struct atst_path_switch_ping, flagValue) == 0x0A, "atst_path_switch_ping.flagValue at +0x0A");
_Static_assert(offsetof(struct atst_path_switch_ping, tag) == 0x18, "atst_path_switch_ping.tag at +0x18");

/**
 * @brief MSG_EVENT_COMMAND payload, tag 8 (28 B). Same layout as the mission
 *        sender's ai_set_faction_ping; the faction is a full int.
 */
struct atst_set_faction_ping
{
    int      faction;           /* +0x00 */
    uint8_t  _unset04[20];      /* +0x04 */
    uint8_t  tag;               /* +0x18 */
    uint8_t  _pad19[3];         /* +0x19 */
};
_Static_assert(sizeof(struct atst_set_faction_ping) == 28, "atst_set_faction_ping must be 28 bytes");
_Static_assert(offsetof(struct atst_set_faction_ping, tag) == 0x18, "atst_set_faction_ping.tag at +0x18");

/* ================================================================== */
/*  atst per-spawn state + module-constants block (owned typedefs)    */
/* ================================================================== */

/**
 * @brief Module-wide AT-ST tuning constants. Original: atst_module_props
 *        (struct 1170). Padding slots are the natural 4-byte alignment
 *        gaps in the shipped .rdata blob.
 */
struct atst_module_props
{
    float    footprint[3];
    int8_t   _pad_0C[4];
    math_vec3 forwardAxis;
    int8_t   _pad_1C[4];
    math_vec3 projectileScale;
    int8_t   _pad_2C[4];
    float    walkRamps[5];
    uint8_t  walkSides[4];
    float    startRamps[2];
    uint8_t  startSides[8];
    float    stopRamps[4];
    uint8_t  stopSides[4];
};
_Static_assert(sizeof(struct atst_module_props) == 108, "atst_module_props must be 108 bytes");

/** @brief Per-spawn AT-ST runtime state (252 B). Original: atst_object_vars. */
struct atst_object_vars
{
    struct object_vars_hdr base;               /* +0x00 pose, +0x30 inst */
    struct atst_def *l3dParam;                 /* +0x34 */
    struct aiSys_AiVars *aiVars;               /* +0x38 */
    struct object_part *tnode_Body;            /* +0x3C head part */
    struct object_part *tnode_Guns;            /* +0x40 chin part */
    struct hob_node *tnodePtr_Body;            /* +0x44 */
    struct hob_node *tnodePtr_Guns;            /* +0x48 */
    struct shadows_state *shadow;              /* +0x4C */
    float    scaledBoundRadius;                /* +0x50 */
    float    scale;                            /* +0x54 */
    float    turretYaw;                        /* +0x58 */
    float    turretPitch;                      /* +0x5C */
    float    TrackingSpeed;                    /* +0x60 */
    float    muzzleFlashPhase;                 /* +0x64 */
    float    muzzleFlashScalar;                /* +0x68 */
    float    chinPitch;                        /* +0x6C */
    uint16_t ctrlMsgIds[5];                    /* +0x70 [2] never written */
    uint16_t followerObjId;                    /* +0x7A */
    int8_t   field_7C[2];                      /* +0x7C [0] written 0 at OnInit, never read */
    int16_t  walkMode;                         /* +0x7E atst_anim_type, read sign-extended */
    void    *AnimationData[3];                 /* +0x80 */
    uint32_t AnimationObjectHandle;            /* +0x8C */
    uint32_t AnimationHandle;                  /* +0x90 */
    float    walkPhase;                        /* +0x94 */
    float    walkRate;                         /* +0x98 */
    float    walkPhaseReset;                   /* +0x9C */
    float    pathSwitchDelay;                  /* +0xA0 COMMAND tag 1 payload +0x00 */
    int      pathSwitchCounterThreshold;       /* +0xA4 COMMAND tag 1 payload +0x04 */
    uint8_t  pathSwitchCounterIdx;             /* +0xA8 COMMAND tag 1 payload +0x08 */
    uint8_t  pathSwitchFlagIdx;                /* +0xA9 COMMAND tag 1 payload +0x09 */
    uint8_t  pathSwitchFlagValue;              /* +0xAA COMMAND tag 1 payload +0x0A */
    uint8_t  animTransitionReq;                /* +0xAB atst_anim_transition_req */
    float    footStepPhase;                    /* +0xAC */
    float    footStepThreshold;                /* +0xB0 */
    struct snd_3dSource audioState;            /* +0xB4 charge loop source */
    uint8_t  audioEnabled;                     /* +0xF8 charge loop running */
    uint8_t  cullOutOfRangeCounter;            /* +0xF9 */
    uint8_t  lifeCycleState;                   /* +0xFA atst_lifecycle_state */
    int8_t   legStepIdx;                       /* +0xFB read sign-extended */
};
_Static_assert(sizeof(struct atst_object_vars) == 252, "atst_object_vars must be 252 bytes");
_Static_assert(offsetof(struct atst_object_vars, l3dParam) == 0x34, "atst_object_vars.l3dParam at +0x34");
_Static_assert(offsetof(struct atst_object_vars, shadow) == 0x4C, "atst_object_vars.shadow at +0x4C");
_Static_assert(offsetof(struct atst_object_vars, TrackingSpeed) == 0x60, "atst_object_vars.TrackingSpeed at +0x60");
_Static_assert(offsetof(struct atst_object_vars, ctrlMsgIds) == 0x70, "atst_object_vars.ctrlMsgIds at +0x70");
_Static_assert(offsetof(struct atst_object_vars, field_7C) == 0x7C, "atst_object_vars.field_7C at +0x7C");
_Static_assert(offsetof(struct atst_object_vars, walkMode) == 0x7E, "atst_object_vars.walkMode at +0x7E");
_Static_assert(offsetof(struct atst_object_vars, AnimationObjectHandle) == 0x8C, "atst_object_vars.AnimationObjectHandle at +0x8C");
_Static_assert(offsetof(struct atst_object_vars, walkPhaseReset) == 0x9C, "atst_object_vars.walkPhaseReset at +0x9C");
_Static_assert(offsetof(struct atst_object_vars, pathSwitchDelay) == 0xA0, "atst_object_vars.pathSwitchDelay at +0xA0");
_Static_assert(offsetof(struct atst_object_vars, pathSwitchCounterThreshold) == 0xA4, "atst_object_vars.pathSwitchCounterThreshold at +0xA4");
_Static_assert(offsetof(struct atst_object_vars, pathSwitchCounterIdx) == 0xA8, "atst_object_vars.pathSwitchCounterIdx at +0xA8");
_Static_assert(offsetof(struct atst_object_vars, pathSwitchFlagIdx) == 0xA9, "atst_object_vars.pathSwitchFlagIdx at +0xA9");
_Static_assert(offsetof(struct atst_object_vars, pathSwitchFlagValue) == 0xAA, "atst_object_vars.pathSwitchFlagValue at +0xAA");
_Static_assert(offsetof(struct atst_object_vars, animTransitionReq) == 0xAB, "atst_object_vars.animTransitionReq at +0xAB");
_Static_assert(offsetof(struct atst_object_vars, audioState) == 0xB4, "atst_object_vars.audioState at +0xB4");
_Static_assert(offsetof(struct atst_object_vars, audioEnabled) == 0xF8, "atst_object_vars.audioEnabled at +0xF8");
_Static_assert(offsetof(struct atst_object_vars, legStepIdx) == 0xFB, "atst_object_vars.legStepIdx at +0xFB");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern struct viewport_state viewport_States_705000[1];

/* atst-owned rodata (atst_globals.c). */
extern struct atst_module_props atst_ModuleProps_5FD248;
extern const char atst_AnchorMuzzleA_5FD744[2];
extern const char atst_AnchorMuzzleB_5FD748[2];

/* HOB model / bone name literals. */
extern char ATST_5FD318[5];
extern const char ATSTDEST_5FD320[];
extern const char asc_5FD314[];
extern char ATST_HED_5FD370[];
extern char ATST_CHN_5FD3C8[];
extern char ATSTDEST_5FD74C[];

/* Animation resource path literals. */
extern char IMP_STUFF_ATST_WALK_PATH_5FD460[];
extern char IMP_STUFF_ATST_START_PATH_5FD4D0[];
extern char IMP_STUFF_ATST_STOP_PATH_5FD548[];

/* Assertion source-file + condition-message constants. */
extern const char ATST_C_5FD2B4[];
extern const char SIZEOF_ATST_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FD2E4[];
extern const char ATST_C_5FD32C[];
extern const char ATST_INST_NEQ_NULL_5FD35C[];
extern const char ATST_C_5FD37C[];
extern const char ATST_TNODE_BODY_NEQ_NULL_5FD3AC[];
extern const char ATST_C_5FD3D4[];
extern const char ATST_TNODE_GUNS_NEQ_NULL_5FD404[];
extern const char ATST_C_5FD420[];
extern const char SPLINE_NEQ_NULL_5FD450[];
extern const char ATST_C_5FD474[];
extern const char ATST_ANIMATIONDATA_ANIM_TYPE_WALK_NEQ_NULL_5FD4A4[];
extern const char ATST_C_5FD4E8[];
extern const char ATST_ANIMATIONDATA_ANIM_TYPE_START__NEQ_NULL_5FD518[];
extern const char ATST_C_5FD55C[];
extern const char ATST_ANIMATIONDATA_ANIM_TYPE_STOP_NEQ_NULL_5FD58C[];
extern const char ATST_C_5FD5B8[];
extern const char ATST_ANIMATIONOBJECTHANDLE_NEQ_ZERO_5FD5E8[];
extern const char ATST_C_5FD60C[];
extern const char ATST_ANIMATIONHANDLE_NEQ_ZERO_5FD63C[];
extern const char ATST_C_5FD658[];
extern const char ATST_L3DPARAM_SPLINESPEED_NEQ_ZERO_5FD688[];
extern const char ATST_C_5FD6AC[];
extern const char EV_KIND_SPEED_NOW_NEQ_ZERO_5FD6DC[];
extern const char ATST_C_5FD6F8[];
extern const char ATST_TRACKINGSPEED_GT_ZERO_5FD728[];
extern const char ATST_C_5FD758[];
extern const char ATST_INST_5FD788[];
extern const char ATST_C_5FD794[];
extern const char ATST_ANIMATIONOBJECTHANDLE_NEQ_ZERO_5FD7C4[];
extern const char ATST_C_5FD7E8[];
extern const char ATST_ANIMATIONHANDLE_NEQ_ZERO_5FD818[];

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
uint16_t __cdecl message_AttachFollowerOffset_46EB57(uint16_t targetId, math_vec3 *localOffset);

/* aiSys / ai / aiMovement / mission */
struct message_object;
struct ai_event7_relay_payload;

/* l3d (FindBoxByName, RaycastSplineNodeList, IsActiveCameraInRangeOf: l3d/l3d.h) / world */
int  __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx, void *result);

/* hal (skeletal-animation track); animSystem_FindOrLoadAnim_45D183: animSystem/animSystem.h */
int  __fastcall hal_CreateSceneAnimTrack_583A70(void *a1, void *a2);
void __fastcall hal_FreeAnimationTrack_583C00(int handle);
int  __fastcall hal_EnableTrackChannel_583C80(unsigned int slot, int channelIdx);
int  __fastcall hal_DisableTrackChannel_583CE0(unsigned int packedHandle);
unsigned int *__fastcall hal_SetTrackTime_583E90(unsigned int slot, float time);
int  __fastcall hal_SetTrackDuration_583F20(unsigned int slot, float duration);
unsigned int *__fastcall hal_EvaluateTrackMatrices_583F70(unsigned int slot);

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

/* shadows / explosions / weapons / worldObjects / camera / gsys / nop */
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
void __stdcall gsys_free_584960(void *ptr);
/* The binary pushes 500 before this call; the callee takes no argument. */
void __cdecl nop_NonArcadeHook_48AEEF(void);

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
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float spawnRateMul, float gravity);
void __cdecl sfxJens_SpawnIonImpact_4844CE(math_vec3 *origin, int16_t targetMsgId, float intensity, char spawnTrail);
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance);

#ifdef __cplusplus
}
#endif
