#pragma once

/**
 * @file rsmath_internal.h
 * @brief Per-object state, module data, remaining cross-module mirrors and
 *        external-callee declarations for the rsmath.lib translation unit.
 *
 * rsmath.lib is the AT-ST cheat player craft (CHEATF_AT_ST). It is not in
 * craftCallbacks_5F8698: camera_SpawnAtstCheatCraft_462421 creates it with
 * rsmath_HandleMessage_4783A7. The craft keeps its own pose and walker
 * state in obj->vars (struct rsmath_foo_vars) and drives the shared player
 * craft_state world_CraftSlots_704D40[0].cv (slot fixed to 0): it uses the
 * base constructor and spawn point of the craft module but no flight model.
 *
 * Types and prototypes come from the canonical headers of the owning
 * modules; the remaining mirrors (viewport tables, render context, target
 * search block, detached-part payloads) have no public header yet. Every
 * callee resolves at the final EXE link.
 *
 * Original source file: rsmath.c (D:\Scoundrel\Code\RoguePC\src\main\).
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
#include "math/misc.h"
#include "ai/ai.h"

#include "rsmath/rsmath.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "object/object_types.h"
#include "object/object.h"
#include "message/message.h"
#include "camera/camera.h"          /* camera_state, camera_template, world_query_result, camera_TickFollowInterpForAnchor_46127B */
#include "world/world.h"            /* world_hmap_703FA0, world_QueryHeightAndNormal_4C8BA0, world_IsWaterAt_4CA7E6 */
#include "input/game_state.h"       /* di_joystick_state, input_JoystickStates_7048C0 */
#include "weapons2/weapons2.h"      /* weapons2_* secondary-weapon API */
#include "snd/snd_3d.h"             /* snd_PlayOneShot3D_58A6E3 */
#include "shadows/shadows.h"        /* shadows_state, shadows_AllocState_48785B, shadows_TickAndProject_487B58 */
#include "sfxJens/sfxJens.h"        /* hit / death FX emitters */
#include "explosions/explosions.h"  /* explosions_SpawnFireBurstSized_4C300B */
#include "animSystem/animSystem.h"  /* animSystem_FindOrLoadAnim_45D183 */
#include "hal/animtrack.h"          /* hal_CreateSceneAnimTrack_583A70, hal_*Track* */
#include "raytest/raytest.h"        /* raytest_GetWorldBoundingCenter_466142, raytest_TestSphereVsRay_464840 */
#include "game/level_state.h"       /* loadsave_Flags_70423C (0x704220 block) */

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; no public header)   */
/* ================================================================== */

struct hal_scene_node;
struct hal_scene_view;

/** @brief MSG_EVENT_RENDER payload (12 B). Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;              /* +0x00 */
    void    *_unused4;                       /* +0x04 */
    struct hal_scene_node **shadowList;      /* +0x08 */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");
_Static_assert(offsetof(struct view_render_context, shadowList) == 0x08, "view_render_context.shadowList @ +0x08");

/** @brief Multi-category target-search request + result (0x6C). Original: ai_MultiCategorySearch. */
struct ai_MultiCategorySearch
{
    math_vec3 origin;                        /* +0x00 */
    math_vec3 coneAxis;                      /* +0x0C */
    float    coneHalfAngleDeg;               /* +0x18 */
    float    maxRange;                       /* +0x1C */
    float    minRange;                       /* +0x20 */
    uint8_t *categoryListPtr;                /* +0x24 */
    uint16_t excludeMsgId;                   /* +0x28 */
    uint8_t  enforceStuckCheck;              /* +0x2A */
    char     pad43[1];                       /* +0x2B */
    uint16_t resultIds[32];                  /* +0x2C */
};
_Static_assert(sizeof(struct ai_MultiCategorySearch) == 108, "ai_MultiCategorySearch must be 108 bytes");
_Static_assert(offsetof(struct ai_MultiCategorySearch, excludeMsgId) == 0x28, "ai_MultiCategorySearch.excludeMsgId @ +0x28");
_Static_assert(offsetof(struct ai_MultiCategorySearch, resultIds) == 0x2C, "ai_MultiCategorySearch.resultIds @ +0x2C");

/** @brief Per-viewport render/view state (rsmath reads activeCamera). Original: viewport_state (stride 0x12C). */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;   /* +0x04 */
    uint8_t  _tail[292];                 /* +0x08 */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera @ +0x04");
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype @ +0x04");

/** @brief Per-viewport controller/craft state. Original: viewport_controller_state (stride 0x2A0). */
struct viewport_controller_state
{
    uint8_t  deviceActive;
    uint8_t  pad_001;
    uint16_t playerCraftMsgId;           /* +0x02 */
    struct craft_state cv;               /* +0x04 */
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");
_Static_assert(offsetof(struct viewport_controller_state, playerCraftMsgId) == 0x02, "playerCraftMsgId @ +0x02");
_Static_assert(offsetof(struct viewport_controller_state, cv) == 0x04, "cv @ +0x04");

/**
 * @brief Detached-part launch descriptor (48 B). parentMsgId and partName
 *        are filled by sfxObj_SpawnDetachedPart_4876B9.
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
_Static_assert(offsetof(struct sfxObj_detach_init_args, velocity) == 0x08, "sfxObj_detach_init_args.velocity @ +0x08");
_Static_assert(offsetof(struct sfxObj_detach_init_args, gravity) == 0x14, "sfxObj_detach_init_args.gravity @ +0x14");
_Static_assert(offsetof(struct sfxObj_detach_init_args, lifeTimer) == 0x18, "sfxObj_detach_init_args.lifeTimer @ +0x18");
_Static_assert(offsetof(struct sfxObj_detach_init_args, restitution) == 0x1C, "sfxObj_detach_init_args.restitution @ +0x1C");
_Static_assert(offsetof(struct sfxObj_detach_init_args, partOffset) == 0x20, "sfxObj_detach_init_args.partOffset @ +0x20");
_Static_assert(offsetof(struct sfxObj_detach_init_args, spinRate) == 0x2C, "sfxObj_detach_init_args.spinRate @ +0x2C");

/**
 * @brief MSG_EVENT_PART_EXPIRED payload sent by a detached part to its
 *        parent (16 B). Writing 0xFFFF into @c msgId keeps the fragment.
 *        Original: sfxObj_part_expired_payload.
 */
struct sfxObj_part_expired_payload
{
    uint16_t  msgId;                 /* +0x00 */
    uint16_t  _pad02;                /* +0x02 */
    math_vec3 worldPos;              /* +0x04 */
};
_Static_assert(sizeof(struct sfxObj_part_expired_payload) == 16, "sfxObj_part_expired_payload must be 16 bytes");

/* ================================================================== */
/*  rsmath per-object state (obj->vars, 0xB4 B)                       */
/* ================================================================== */

/**
 * @brief AT-ST cheat craft state. Original: rsFoovars (rsmath.c); decompiler name
 *        rsmath_foo_vars. Lives in message_object::vars (bigger than
 *        OBJ_UMEM_SMALL_SIZE).
 */
struct rsmath_foo_vars
{
    math_pose pose;                          /* +0x00 copied into cv pose every TICK; .velocity = axisX * speed * 0.1 */
    struct object_simple_instance *inst;     /* +0x30 = cv.inst */
    struct object_part *tnode_Body;          /* +0x34 part "atst_hed" */
    struct object_part *tnode_Guns;          /* +0x38 part "atst_chn" */
    struct hob_node *tnodePtr_Body;          /* +0x3C */
    struct hob_node *tnodePtr_Guns;          /* +0x40 drives the gun matrix */
    float    scale;                          /* +0x44 1 / modelData->alpha * 0.2 */
    float    headYaw;                        /* +0x48 degrees */
    float    headPitch;                      /* +0x4C degrees */
    float    recoilT;                        /* +0x50 0..1, reset to 0 per shot */
    float    recoilOffset;                   /* +0x54 gun z offset / 8 */
    float    fireCooldown;                   /* +0x58 */
    uint8_t  fireBarrel;                     /* +0x5C 0 = "a", 1 = "b" */
    uint8_t  _pad_5D[3];                     /* +0x5D */
    float    speed;                          /* +0x60 */
    float    brakeTimer;                     /* +0x64 0.06 while KEYFN_BRAKES is held */
    float    headYawTarget;                  /* +0x68 */
    float    headPitchTarget;                /* +0x6C */
    uint16_t _unk_70;                        /* +0x70 never accessed */
    uint16_t msgId;                          /* +0x72 own message id */
    void    *AnimationData[3];               /* +0x74 [0] = imp_stuff/atst_walk */
    uint32_t AnimationObjectHandle;          /* +0x80 */
    uint32_t AnimationHandle;                /* +0x84 */
    float    walkPhase;                      /* +0x88 0..1 */
    float    walkRate;                       /* +0x8C track duration */
    float    walkPhaseReset;                 /* +0x90 0.5 / scale */
    uint8_t  _unk_94[11];                    /* +0x94 never accessed */
    uint8_t  field_9F;                       /* +0x9F zeroed on INIT only */
    int16_t  animType;                       /* +0xA0 index into AnimationData (read sign-extended) */
    uint8_t  blockedFwd;                     /* +0xA2 */
    uint8_t  blockedBack;                    /* +0xA3 */
    struct camera_template *CamCopy;         /* +0xA4 backup of camera_TableCraft0_5F6910 (0x3C0 B) */
    uint8_t  _unk_A8[2];                     /* +0xA8 never accessed */
    uint8_t  footFlagA;                      /* +0xAA set by footstep sound 6 */
    uint8_t  footFlagB;                      /* +0xAB set by footstep sound 5 */
    uint16_t headPartId;                     /* +0xAC detached head message id, 0xFFFF none */
    uint8_t  settling;                       /* +0xAE */
    uint8_t  savedCrosshairs;                /* +0xAF LSF_CROSSHAIRS at INIT */
    float    health;                         /* +0xB0 */
};
_Static_assert(sizeof(struct rsmath_foo_vars) == 0xB4, "rsmath_foo_vars must be 180 bytes");
_Static_assert(offsetof(struct rsmath_foo_vars, inst) == 0x30, "rsmath_foo_vars.inst @ +0x30");
_Static_assert(offsetof(struct rsmath_foo_vars, tnodePtr_Guns) == 0x40, "rsmath_foo_vars.tnodePtr_Guns @ +0x40");
_Static_assert(offsetof(struct rsmath_foo_vars, scale) == 0x44, "rsmath_foo_vars.scale @ +0x44");
_Static_assert(offsetof(struct rsmath_foo_vars, recoilT) == 0x50, "rsmath_foo_vars.recoilT @ +0x50");
_Static_assert(offsetof(struct rsmath_foo_vars, fireBarrel) == 0x5C, "rsmath_foo_vars.fireBarrel @ +0x5C");
_Static_assert(offsetof(struct rsmath_foo_vars, speed) == 0x60, "rsmath_foo_vars.speed @ +0x60");
_Static_assert(offsetof(struct rsmath_foo_vars, headPitchTarget) == 0x6C, "rsmath_foo_vars.headPitchTarget @ +0x6C");
_Static_assert(offsetof(struct rsmath_foo_vars, msgId) == 0x72, "rsmath_foo_vars.msgId @ +0x72");
_Static_assert(offsetof(struct rsmath_foo_vars, AnimationData) == 0x74, "rsmath_foo_vars.AnimationData @ +0x74");
_Static_assert(offsetof(struct rsmath_foo_vars, AnimationObjectHandle) == 0x80, "rsmath_foo_vars.AnimationObjectHandle @ +0x80");
_Static_assert(offsetof(struct rsmath_foo_vars, walkPhase) == 0x88, "rsmath_foo_vars.walkPhase @ +0x88");
_Static_assert(offsetof(struct rsmath_foo_vars, walkPhaseReset) == 0x90, "rsmath_foo_vars.walkPhaseReset @ +0x90");
_Static_assert(offsetof(struct rsmath_foo_vars, field_9F) == 0x9F, "rsmath_foo_vars.field_9F @ +0x9F");
_Static_assert(offsetof(struct rsmath_foo_vars, animType) == 0xA0, "rsmath_foo_vars.animType @ +0xA0");
_Static_assert(offsetof(struct rsmath_foo_vars, blockedFwd) == 0xA2, "rsmath_foo_vars.blockedFwd @ +0xA2");
_Static_assert(offsetof(struct rsmath_foo_vars, CamCopy) == 0xA4, "rsmath_foo_vars.CamCopy @ +0xA4");
_Static_assert(offsetof(struct rsmath_foo_vars, footFlagA) == 0xAA, "rsmath_foo_vars.footFlagA @ +0xAA");
_Static_assert(offsetof(struct rsmath_foo_vars, headPartId) == 0xAC, "rsmath_foo_vars.headPartId @ +0xAC");
_Static_assert(offsetof(struct rsmath_foo_vars, settling) == 0xAE, "rsmath_foo_vars.settling @ +0xAE");
_Static_assert(offsetof(struct rsmath_foo_vars, savedCrosshairs) == 0xAF, "rsmath_foo_vars.savedCrosshairs @ +0xAF");
_Static_assert(offsetof(struct rsmath_foo_vars, health) == 0xB0, "rsmath_foo_vars.health @ +0xB0");

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere; link-resolved) */
/* ================================================================== */

extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];
extern camera_template                  camera_TableCraft0_5F6910[16];
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint32_t mission_ModeFlags_704D38;
extern uint8_t  camera_PausedExceptBlend_704FED;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* ================================================================== */
/*  rsmath-owned data (rsmath_globals.c)                              */
/* ================================================================== */

extern float           rsmath_AtstLodDepths_5F9B18[4];
extern camera_template rsmath_AtstCameraTable_5F9B40[16];
extern const char      rsmath_AnchorMuzzleA_5FA188[2];
extern const char      rsmath_AnchorMuzzleB_5FA18C[2];

/* HOB model / part / animation names. */
extern const char ATST_5F9F94[];
extern const char ATST_HED_5F9FDC[];
extern const char ATST_CHN_5FA02C[];
extern const char IMP_STUFF_ATST_WALK_PATH_5FA07C[];
extern const char ATST_HED_5FA17C[];

/* Assertion source-file + condition-message constants. */
extern const char RSMATH_C_5F9F00[];
extern const char SIZEOF_RSFOOVARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5F9F2C[];
extern const char RSMATH_C_5F9F58[];
extern const char FOO_CAM_COPY_5F9F84[];
extern const char RSMATH_C_5F9F9C[];
extern const char CV_INST_NEQ_NULL_5F9FC8[];
extern const char RSMATH_C_5F9FE8[];
extern const char FOO_TNODE_BODY_NEQ_NULL_5FA014[];
extern const char RSMATH_C_5FA038[];
extern const char FOO_TNODE_GUNS_NEQ_NULL_5FA064[];
extern const char RSMATH_C_5FA090[];
extern const char FOO_ANIMATIONDATA_ANIM_TYPE_WALK_NEQ_NULL_5FA0BC[];
extern const char RSMATH_C_5FA0E8[];
extern const char FOO_ANIMATIONOBJECTHANDLE_NEQ_0_5FA114[];
extern const char RSMATH_C_5FA134[];
extern const char FOO_ANIMATIONHANDLE_NEQ_0_5FA160[];

/* ================================================================== */
/*  Callees without an includable canonical header                    */
/* ================================================================== */

/* weapons: weapons/weapons.h redefines enum weapons_ProjectileType, which
 * ai/ai.h (needed for the target search) already defines. */
uint16_t __cdecl weapons_SpawnProjectile_4C3D33(enum weapons_ProjectileType weaponType, uint16_t sourceMsgId,
                                                const math_pose *xformPtr, const math_vec3 *modelScaleVec,
                                                int16_t emitTileLight, float velocityScalar, float powerScale);
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);

/* sfxObj (implemented in soundBoxes.lib, no public header). */
uint16_t __cdecl sfxObj_SpawnDetachedPart_4876B9(struct sfxObj_detach_init_args *initData, struct message_object *parent,
                                                 const char *partName);

#ifdef __cplusplus
}
#endif
