#pragma once

/**
 * @file naboo_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        naboo.lib translation unit.
 *
 * naboo.lib is the Naboo N-1 starfighter flyable-craft driver (loads the
 * "koelsch" HOB model): session setup, per-tick flight driver (throttle band +
 * velMag integration + symmetric flap deflection), single/dual secondary laser
 * fire with target-lead auto-aim, per-tick weapon driver, and the message-
 * object dispatcher.
 *
 * It uses math.lib (identity / translate / scale / rotate, quat build + rotate,
 * vec3 dot / cross / normalize, acos) via math's public headers + a
 * ProjectReference. Other callees come from their canonical public headers
 * (controller, craft, craftFx, message, camera types, trails, snd, weapons,
 * weapons2) or are declared @c extern here (object, camera tick, message
 * groups, pcCifr, shadows, gsys); all resolve at the final EXE link.
 *
 * Original source file: naboo.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include <stdbool.h>
#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"

#include "naboo/naboo.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "object/object_types.h"
#include "message/message.h"
#include "camera/camera_types.h"   /* camera_state (activeCamera->subtype) */
#include "trails/trails.h"         /* trail_emit_entry / trail_emit_descriptor, trails_* API */
#include "snd/snd_3d.h"            /* snd_3dSource, snd_PlayOneShot3D_58A6E3 */
#include "weapons/weapons.h"       /* weapons_SpawnProjectile_4C3D33, WPN_TYPE_* */
#include "weapons2/weapons2.h"     /* weapons2_* secondary-weapon API */
/* Event-code parameter of existing handlers is still uint16_t; call sites cast to the canonical callback type. */
typedef int (__cdecl *osq_message_callback_cast)(struct message_object *, enum message_event_type, void *);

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
#define MSG_EVENT_RESPAWN           0xCu

/** @brief message_NewObject flag-word (small object memory). */
/* 0x1, NOT 0x0 -- the shipped image pushes 1 at every message_NewObject_46DB96
 * call site that uses it (0x004C2D65, 0x004C3025, 0x00485040, 0x004257DC,
 * 0x004257F4). 0x0 selected the 256-byte omem pool instead of the 128-byte
 * one, so every small object drained the wrong pool. */
#define MSG_OMEM_SMALL              0x1
/** @brief game_CheatFlags bits. */
#define CHEATF_EXPERT               0x40

/**
 * @brief x87 compare idioms whose unordered (NaN) outcome differs from the C
 *        operator: `fcomp` + `test ah,1` takes the branch on "less or
 *        unordered", `test ah,41h` on "less, equal or unordered".
 */
#define NABOO_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
#define NABOO_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))

_Static_assert(sizeof(snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype at +0x04");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief Per-viewport render/view state (naboo reads activeCamera). Original: viewport_state. */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;
    struct hal_scene_view viewCamera;
    void    *renderListBackground;
    void    *renderListSecondary;
    void    *renderListCockpit;
    void    *renderListHud;
    uint8_t  clipRegionList[8];
    uint8_t  field_tail_rest[176];
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

/** @brief Per-viewport controller/craft state. Original: viewport_controller_state. */
struct viewport_controller_state
{
    uint8_t  deviceActive;
    uint8_t  pad_001;
    uint16_t playerCraftMsgId;
    struct craft_state cv;
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");
_Static_assert(offsetof(struct viewport_controller_state, playerCraftMsgId) == 0x02, "viewport_controller_state.playerCraftMsgId at +0x02");
_Static_assert(offsetof(struct viewport_controller_state, cv) == 0x04, "viewport_controller_state.cv at +0x04");
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera at +0x04");

/* craft_state fields naboo touches (craft/craft.h names). */
_Static_assert(offsetof(struct craft_state, pose) == 0x004, "craft_state.pose at +0x004");
_Static_assert(offsetof(struct craft_state, craftType) == 0x0B4, "craft_state.craftType at +0x0B4");
_Static_assert(offsetof(struct craft_state, msgObjectId) == 0x0B6, "craft_state.msgObjectId at +0x0B6");
_Static_assert(offsetof(struct craft_state, worldSlot) == 0x0B8, "craft_state.worldSlot at +0x0B8");
_Static_assert(offsetof(struct craft_state, shadow) == 0x0BC, "craft_state.shadow at +0x0BC");
_Static_assert(offsetof(struct craft_state, health) == 0x0C0, "craft_state.health at +0x0C0");
_Static_assert(offsetof(struct craft_state, angAccumEuler) == 0x0D8, "craft_state.angAccumEuler at +0x0D8");
_Static_assert(offsetof(struct craft_state, velMag) == 0x0E8, "craft_state.velMag at +0x0E8");
_Static_assert(offsetof(struct craft_state, field_104) == 0x104, "craft_state.field_104 at +0x104");
_Static_assert(offsetof(struct craft_state, bankLimitDeg) == 0x120, "craft_state.bankLimitDeg at +0x120");
_Static_assert(offsetof(struct craft_state, stickXDeadzone) == 0x128, "craft_state.stickXDeadzone at +0x128");
_Static_assert(offsetof(struct craft_state, rollVel) == 0x13C, "craft_state.rollVel at +0x13C");
_Static_assert(offsetof(struct craft_state, field_154) == 0x154, "craft_state.field_154 at +0x154");
_Static_assert(offsetof(struct craft_state, primaryWeaponAnchor) == 0x158, "craft_state.primaryWeaponAnchor at +0x158");
_Static_assert(offsetof(struct craft_state, laser_cooldown) == 0x160, "craft_state.laser_cooldown at +0x160");
_Static_assert(offsetof(struct craft_state, laserPowerScale) == 0x16C, "craft_state.laserPowerScale at +0x16C");
_Static_assert(offsetof(struct craft_state, field_174) == 0x174, "craft_state.field_174 at +0x174");
_Static_assert(offsetof(struct craft_state, secondaryWeaponType) == 0x178, "craft_state.secondaryWeaponType at +0x178");
_Static_assert(offsetof(struct craft_state, phaseTimer) == 0x184, "craft_state.phaseTimer at +0x184");

/* ================================================================== */
/*  naboo-owned per-craft vars (0x24 B; message_object::vars)          */
/* ================================================================== */

/**
 * @brief Naboo starfighter per-craft session state. Original: naboo_vars.
 *
 * The source's assert text "nv->flap_l_tn != NULL" tests the returned part at
 * +0x1C; the hob_node out-parameters of object_FindPartByName_471C50 are at
 * +0x14 / +0x18.
 */
struct naboo_vars
{
    int      cv_slot;                            /* +0x00 world/viewport slot */
    uint8_t  altFireToggle;                      /* +0x04 secondary anchor, ^= 1 per shot */
    uint8_t  _pad_5;                             /* +0x05 never accessed */
    uint16_t targetMsgId;                        /* +0x06 0xFFFF = no target */
    math_vec3 targetLeadPos;                     /* +0x08 */
    struct hob_node *flap_l_node;                /* +0x14 */
    struct hob_node *flap_r_node;                /* +0x18 */
    struct object_part *flap_l_part;             /* +0x1C */
    struct object_part *flap_r_part;             /* +0x20 */
};
_Static_assert(sizeof(struct naboo_vars) == 36, "naboo_vars must be 36 bytes");
_Static_assert(offsetof(struct naboo_vars, altFireToggle) == 0x04, "naboo_vars.altFireToggle at +0x04");
_Static_assert(offsetof(struct naboo_vars, targetMsgId) == 0x06, "naboo_vars.targetMsgId at +0x06");
_Static_assert(offsetof(struct naboo_vars, targetLeadPos) == 0x08, "naboo_vars.targetLeadPos at +0x08");
_Static_assert(offsetof(struct naboo_vars, flap_l_node) == 0x14, "naboo_vars.flap_l_node at +0x14");
_Static_assert(offsetof(struct naboo_vars, flap_r_node) == 0x18, "naboo_vars.flap_r_node at +0x18");
_Static_assert(offsetof(struct naboo_vars, flap_l_part) == 0x1C, "naboo_vars.flap_l_part at +0x1C");
_Static_assert(offsetof(struct naboo_vars, flap_r_part) == 0x20, "naboo_vars.flap_r_part at +0x20");

/* ================================================================== */
/*  naboo-owned data globals (naboo_globals.c)                         */
/* ================================================================== */

extern math_vec3 naboo_LaserScaleVec_5E9A18;
extern struct trail_emit_descriptor naboo_TrailDesc_5E9A68;
extern math_vec3 naboo_LaserAnchorOffsetsLR_5E9A70[2];
extern struct trail_emit_entry naboo_TrailEntries_5E9A28[4];

/* naboo-owned string / rodata constants (naboo_globals.c). */
extern char F_TRNS_L_5E9AA0[];
extern char F_TRNS_R_5E9AF0[];
extern char naboo_AnchorPartName_5E9B40[];
extern char KOELSCH_5E9B7C[];
extern char NABOO_C_5E9AAC[];
extern char NABOO_C_5E9AFC[];
extern char NABOO_C_5E9B44[];
extern char NABOO_C_5E9B84[];
extern char NV_FLAP_L_TN_NEQ_NULL_5E9AD8[];
extern char NV_FLAP_R_TN_NEQ_NULL_5E9B28[];
extern char NV_NEQ_NULL_5E9B70[];
extern char CV_INST_NEQ_NULL_5E9BB0[];

/* ================================================================== */
/*  Cross-module data globals (owned by other modules; resolved at    */
/*  the final EXE link).                                              */
/* ================================================================== */

/* viewport tables (craft cluster). */
extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];

/* game / loadsave / l3d / controller globals. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance,
                                                         const char *name, struct hob_node **outScenePtr);
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(void *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
void __cdecl object_ReleasePoolSlot_471C01(struct object_instance_hdr *instance);
int  __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name,
                                              int itemIdx, math_vec3 *dst, math_matrix4x3 *outMatrix,
                                              int useCallerMatrix);

/* craft: prototypes in craft/craft.h. weapons / weapons2: weapons/weapons.h,
 * weapons2/weapons2.h. snd: snd/snd_3d.h. trails: trails/trails.h. */

/* camera */
void __cdecl camera_TickFollowInterpForAnchor_46127B(int viewport, float defaultDist, float targetDist,
                                                     math_matrix4x3 *anchor, float accelScale, float dt);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* pcCifr */
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, int gainPct, int directionDeg, int durationMs, char rampFlags);
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);

/* shadows */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

#ifdef __cplusplus
}
#endif
