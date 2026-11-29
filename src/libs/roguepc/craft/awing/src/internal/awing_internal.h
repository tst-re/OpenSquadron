#pragma once

/**
 * @file awing_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        awing.lib translation unit.
 *
 * awing.lib is the A-wing flyable-craft driver: session setup, per-tick flight
 * + fire/secondary driver, flap-bone + gun-bone matrix composition, primary-
 * laser fire + gun-pitch auto-aim, and the message dispatcher.
 *
 * It uses math.lib heavily (matrix build / rotate / translate / scale / invert,
 * vec3 dot / length / normalize / transform, quaternion build + rotate, asin)
 * via math's public headers + a ProjectReference. Every other callee -- craft,
 * camera, controller, weapons, weapons2, object, message, snd, pcCifr, shadows,
 * gsys, trails, l3d, loadsave -- is declared in its public header or @c extern
 * here and resolves at the final EXE link.
 *
 * Original source file: awing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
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

#include "awing/awing.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "object/object_types.h"
#include "message/message.h"
#include "game/cheats.h"           /* CHEATF_EXPERT */
#include "camera/camera_types.h"   /* camera_state (activeCamera->subtype) */
#include "trails/trails.h"         /* trail_emit_entry / trail_emit_descriptor, TRAILS_FX_*, trails_* API */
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

/**
 * @brief x87 compare idioms whose unordered (NaN) outcome differs from the C
 *        operator: `fcomp` + `test ah,1` takes the branch on "less or
 *        unordered", `test ah,41h` on "less, equal or unordered", `test ah,40h`
 *        on "equal or unordered".
 */
#define AWING_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
#define AWING_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))
static __inline int awing_X87EqOrUnord(double a, double b) { return !(a < b || a > b); }
#define AWING_X87_EQ_OR_UNORD(a, b)   awing_X87EqOrUnord((a), (b))

_Static_assert(sizeof(snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype at +0x04");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief Per-viewport render/view state (awing reads activeCamera). Original: viewport_state. */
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
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera at +0x04");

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

/* craft_state fields awing touches (craft/craft.h names). */
_Static_assert(offsetof(struct craft_state, pose) == 0x004, "craft_state.pose at +0x004");
_Static_assert(offsetof(struct craft_state, craftType) == 0x0B4, "craft_state.craftType at +0x0B4");
_Static_assert(offsetof(struct craft_state, msgObjectId) == 0x0B6, "craft_state.msgObjectId at +0x0B6");
_Static_assert(offsetof(struct craft_state, worldSlot) == 0x0B8, "craft_state.worldSlot at +0x0B8");
_Static_assert(offsetof(struct craft_state, shadow) == 0x0BC, "craft_state.shadow at +0x0BC");
_Static_assert(offsetof(struct craft_state, health) == 0x0C0, "craft_state.health at +0x0C0");
_Static_assert(offsetof(struct craft_state, maxHealth) == 0x0C4, "craft_state.maxHealth at +0x0C4");
_Static_assert(offsetof(struct craft_state, angAccumEuler) == 0x0D8, "craft_state.angAccumEuler at +0x0D8");
_Static_assert(offsetof(struct craft_state, velMag) == 0x0E8, "craft_state.velMag at +0x0E8");
_Static_assert(offsetof(struct craft_state, targetSpeed) == 0x0EC, "craft_state.targetSpeed at +0x0EC");
_Static_assert(offsetof(struct craft_state, speedAccelStep) == 0x0F0, "craft_state.speedAccelStep at +0x0F0");
_Static_assert(offsetof(struct craft_state, speedDecelStep) == 0x0F4, "craft_state.speedDecelStep at +0x0F4");
_Static_assert(offsetof(struct craft_state, field_104) == 0x104, "craft_state.field_104 at +0x104");
_Static_assert(offsetof(struct craft_state, field_11C) == 0x11C, "craft_state.field_11C at +0x11C");
_Static_assert(offsetof(struct craft_state, bankLimitDeg) == 0x120, "craft_state.bankLimitDeg at +0x120");
_Static_assert(offsetof(struct craft_state, stickXDeadzone) == 0x128, "craft_state.stickXDeadzone at +0x128");
_Static_assert(offsetof(struct craft_state, rollVel) == 0x13C, "craft_state.rollVel at +0x13C");
_Static_assert(offsetof(struct craft_state, field_154) == 0x154, "craft_state.field_154 at +0x154");
_Static_assert(offsetof(struct craft_state, primaryWeaponAnchor) == 0x158, "craft_state.primaryWeaponAnchor at +0x158");
_Static_assert(offsetof(struct craft_state, laser_fire_mode) == 0x15C, "craft_state.laser_fire_mode at +0x15C");
_Static_assert(offsetof(struct craft_state, laser_cooldown) == 0x160, "craft_state.laser_cooldown at +0x160");
_Static_assert(offsetof(struct craft_state, laser_cooldown_base) == 0x164, "craft_state.laser_cooldown_base at +0x164");
_Static_assert(offsetof(struct craft_state, laser_cooldown_dual_or_quad) == 0x168, "craft_state.laser_cooldown_dual_or_quad at +0x168");
_Static_assert(offsetof(struct craft_state, laserPowerScale) == 0x16C, "craft_state.laserPowerScale at +0x16C");
_Static_assert(offsetof(struct craft_state, field_174) == 0x174, "craft_state.field_174 at +0x174");
_Static_assert(offsetof(struct craft_state, secondaryWeaponType) == 0x178, "craft_state.secondaryWeaponType at +0x178");
_Static_assert(offsetof(struct craft_state, stateFlags) == 0x180, "craft_state.stateFlags at +0x180");
_Static_assert(offsetof(struct craft_state, phaseTimer) == 0x184, "craft_state.phaseTimer at +0x184");
_Static_assert(offsetof(struct craft_state, matrixSlot) == 0x250, "craft_state.matrixSlot at +0x250");

/* ================================================================== */
/*  awing-owned per-craft vars (76 B; message_object::vars)           */
/* ================================================================== */

/**
 * @brief A-wing per-craft session state. Original: awing_vars.
 *
 * The *_part members hold the parts returned by object_FindPartByName_471C50
 * (the source's assert text calls them flap_l_tn etc.); the *_node members
 * are its hob_node out-parameters. "rot_b" binds eng_l, "rot_a" binds eng_r.
 */
struct awing_vars
{
    int      cv_slot;                /* +0x00 world/viewport slot */
    struct hob_node   *flap_l_node;  /* +0x04 "f_trns_l" */
    struct hob_node   *flap_r_node;  /* +0x08 "f_trns_r" */
    struct object_part *flap_l_part; /* +0x0C */
    struct object_part *flap_r_part; /* +0x10 */
    struct hob_node   *eng_l_node;   /* +0x14 "rot_b" */
    struct hob_node   *eng_r_node;   /* +0x18 "rot_a" */
    struct object_part *eng_l_part;  /* +0x1C */
    struct object_part *eng_r_part;  /* +0x20 */
    struct hob_node   *gun_l_node;   /* +0x24 "l_gn_trn" */
    struct hob_node   *gun_r_node;   /* +0x28 "r_gn_trn" */
    struct object_part *gun_l_part;  /* +0x2C */
    struct object_part *gun_r_part;  /* +0x30 */
    uint16_t current_target_id;      /* +0x34 0xFFFF = none */
    char     pad_0x36[2];            /* +0x36 never accessed */
    float    gun_pitch_current;      /* +0x38 degrees */
    float    gun_pitch_target_y;     /* +0x3C degrees */
    float    gun_pitch_target_xL;    /* +0x40 left gun convergence angle, degrees */
    float    gun_pitch_target_xR;    /* +0x44 right gun convergence angle, degrees */
    uint8_t  secondary_anchor;       /* +0x48 launcher anchor of the next secondary shot, ^= 1 per shot */
    char     pad_0x49[3];            /* +0x49 */
};
_Static_assert(sizeof(struct awing_vars) == 76, "awing_vars must be 76 bytes");
_Static_assert(offsetof(struct awing_vars, flap_l_node) == 0x04, "awing_vars.flap_l_node at +0x04");
_Static_assert(offsetof(struct awing_vars, flap_l_part) == 0x0C, "awing_vars.flap_l_part at +0x0C");
_Static_assert(offsetof(struct awing_vars, eng_l_node) == 0x14, "awing_vars.eng_l_node at +0x14");
_Static_assert(offsetof(struct awing_vars, eng_l_part) == 0x1C, "awing_vars.eng_l_part at +0x1C");
_Static_assert(offsetof(struct awing_vars, gun_l_node) == 0x24, "awing_vars.gun_l_node at +0x24");
_Static_assert(offsetof(struct awing_vars, gun_l_part) == 0x2C, "awing_vars.gun_l_part at +0x2C");
_Static_assert(offsetof(struct awing_vars, current_target_id) == 0x34, "awing_vars.current_target_id at +0x34");
_Static_assert(offsetof(struct awing_vars, gun_pitch_current) == 0x38, "awing_vars.gun_pitch_current at +0x38");
_Static_assert(offsetof(struct awing_vars, gun_pitch_target_y) == 0x3C, "awing_vars.gun_pitch_target_y at +0x3C");
_Static_assert(offsetof(struct awing_vars, gun_pitch_target_xL) == 0x40, "awing_vars.gun_pitch_target_xL at +0x40");
_Static_assert(offsetof(struct awing_vars, gun_pitch_target_xR) == 0x44, "awing_vars.gun_pitch_target_xR at +0x44");
_Static_assert(offsetof(struct awing_vars, secondary_anchor) == 0x48, "awing_vars.secondary_anchor at +0x48");

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere; link-resolved) */
/* ================================================================== */

/* viewport tables (craft cluster). */
extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];

/* game / camera / loadsave / l3d globals. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern uint8_t  camera_PausedExceptBlend_704FED;
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* awing-owned runtime data (awing_globals.c). */
extern math_vec3 awing_ModelScaleVec_5E8988;
extern struct trail_emit_descriptor awing_TrailDescriptor_5E89F8;
extern math_vec3 awing_GunAnchorOffsets_5E8A10[2];
extern math_vec3 awing_DownAxis_5E8A28;
extern math_vec3 awing_RightAxis_5E8A38;

/* awing-owned string / rodata constants (awing_globals.c). */
extern char F_TRNS_L_5E8A74[];
extern char F_TRNS_R_5E8AC4[];
extern char ROT_B_5E8B14[];
extern char ROT_A_5E8B60[];
extern char L_GN_TRN_5E8BAC[];
extern char R_GN_TRN_5E8BFC[];
extern char aA[];
extern char aB[];
extern char AWING_5E8C8C[];
extern char AWING_C_5E8A80[];
extern char AWING_C_5E8AD0[];
extern char AWING_C_5E8B1C[];
extern char AWING_C_5E8B68[];
extern char AWING_C_5E8BB8[];
extern char AWING_C_5E8C08[];
extern char AWING_C_5E8C54[];
extern char AWING_C_5E8C94[];
extern char AV_FLAP_L_TN_NEQ_NULL_5E8AAC[];
extern char AV_FLAP_R_TN_NEQ_NULL_5E8AFC[];
extern char AV_ENG_L_TN_NEQ_NULL_5E8B48[];
extern char AV_ENG_R_TN_NEQ_NULL_5E8B94[];
extern char AV_GUN_L_TN_NEQ_NULL_5E8BE4[];
extern char AV_GUN_R_TN_NEQ_NULL_5E8C34[];
extern char AV_NEQ_NULL_5E8C80[];
extern char CV_INST_NEQ_NULL_5E8CC0[];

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
