#pragma once

/**
 * @file vwing_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        vwing.lib translation unit.
 *
 * vwing.lib is the V-wing flyable-craft driver: session setup, per-tick flight
 * driver (throttle band, booster burst, trail FX, aileron flaps), flap-part
 * matrix composition, primary laser fire (single / rapid-fire mode with a
 * heat meter) plus secondary weapon, laser cooling, and the message
 * dispatcher.
 *
 * It uses math.lib heavily (matrix build / rotate / translate / scale / multiply,
 * point transform, vec3 dot / cross / normalize, quaternion build + rotate, acos)
 * via math's public headers + a ProjectReference. Every other callee -- craft,
 * craftFx, camera, controller, weapons, weapons2, object, message, snd, pcCifr,
 * shadows, gsys, trails, l3d -- is declared in its public header or @c extern
 * here and resolves at the final EXE link.
 *
 * Original source file: vwing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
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

#include "vwing/vwing.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "object/object_types.h"
#include "message/message.h"
#include "game/cheats.h"           /* CHEATF_EXPERT, CHEATF_SECRET_CRAFT */
#include "camera/camera_types.h"   /* camera_state (activeCamera->subtype) */
#include "trails/trails.h"         /* trail_emit_entry / trail_emit_descriptor, TRAILS_FX_*, trails_* API */
#include "snd/snd_3d.h"            /* snd_3dSource, snd_PlayOneShot3D_58A6E3 */
#include "weapons/weapons.h"       /* weapons_SpawnProjectile_4C3D33, WPN_TYPE_* */
#include "weapons2/weapons2.h"     /* weapons2_* secondary-weapon API */
#include "speech/speech.h"         /* speech_QueueFlag bits */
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
#define VWING_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
#define VWING_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))
#define VWING_X87_EQ_OR_UNORD(a, b)   (!((a) < (b) || (a) > (b)))

_Static_assert(sizeof(snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype at +0x04");
_Static_assert(sizeof(struct trail_emit_entry) == 16, "trail_emit_entry must be 16 bytes");
_Static_assert(sizeof(struct trail_emit_descriptor) == 8, "trail_emit_descriptor must be 8 bytes");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief Per-viewport render/view state (vwing reads activeCamera). Original: viewport_state. */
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

/** @brief MSG_EVENT_RENDER payload (12 B). Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;         /* +0x00 visibility list head for object_QueueIfVisible */
    void    *_unused4;                  /* +0x04 */
    struct hal_scene_node **shadowList; /* +0x08 shadow chain head */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");
_Static_assert(offsetof(struct view_render_context, shadowList) == 0x08, "view_render_context.shadowList at +0x08");

/* craft_state fields vwing touches (craft/craft.h names). */
_Static_assert(offsetof(struct craft_state, pose) == 0x004, "craft_state.pose at +0x004");
_Static_assert(offsetof(struct craft_state, inst) == 0x000, "craft_state.inst at +0x000");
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
_Static_assert(offsetof(struct craft_state, yawInputGain) == 0x118, "craft_state.yawInputGain at +0x118");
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
_Static_assert(offsetof(struct craft_state, field_170) == 0x170, "craft_state.field_170 at +0x170");
_Static_assert(offsetof(struct craft_state, field_174) == 0x174, "craft_state.field_174 at +0x174");
_Static_assert(offsetof(struct craft_state, secondaryWeaponType) == 0x178, "craft_state.secondaryWeaponType at +0x178");
_Static_assert(offsetof(struct craft_state, stateFlags) == 0x180, "craft_state.stateFlags at +0x180");
_Static_assert(offsetof(struct craft_state, phaseTimer) == 0x184, "craft_state.phaseTimer at +0x184");
_Static_assert(offsetof(struct craft_state, boostTimer) == 0x190, "craft_state.boostTimer at +0x190");
_Static_assert(offsetof(struct craft_state, matrixSlot) == 0x250, "craft_state.matrixSlot at +0x250");

/* ================================================================== */
/*  vwing-owned per-craft vars (48 B; message_object::vars)           */
/* ================================================================== */

/**
 * @brief V-wing per-craft session state. Original: vwing_vars.
 *
 * The *_part members hold the parts returned by object_FindPartByName_471C50
 * (the source's assert text calls them flap_l_tn / flap_r_tn); the *_node
 * members are its hob_node out-parameters.
 */
struct vwing_vars
{
    int      cv_slot;                /* +0x00 world/viewport slot */
    struct hob_node   *flap_l_node;  /* +0x04 "f_trns_l" */
    struct hob_node   *flap_r_node;  /* +0x08 "f_trns_r" */
    struct object_part *flap_l_part; /* +0x0C */
    struct object_part *flap_r_part; /* +0x10 */
    float    rapid_spin_deg;         /* +0x14 rapid-fire muzzle spiral angle, +800 deg/s, wraps at 360 */
    float    laser_heat;             /* +0x18 +100/s while rapid firing, -20/s while cooling */
    uint8_t  laser_overheated;       /* +0x1C set when heat > 100, cleared when heat < 30 */
    uint8_t  trigger_latched;        /* +0x1D fire held while overheated; cleared on release */
    uint8_t  rapid_shot_counter;     /* +0x1E every 6th rapid-fire bolt emits a tile light */
    uint8_t  _pad_1F;                /* +0x1F */
    uint16_t target_msg_id;          /* +0x20 0xFFFF = none */
    uint16_t _pad_22;                /* +0x22 */
    math_vec3 target_position;       /* +0x24 lead position from craft_AcquireTargetForward_40C8FC */
};
_Static_assert(sizeof(struct vwing_vars) == 48, "vwing_vars must be 48 bytes");
_Static_assert(offsetof(struct vwing_vars, flap_l_node) == 0x04, "vwing_vars.flap_l_node at +0x04");
_Static_assert(offsetof(struct vwing_vars, flap_r_node) == 0x08, "vwing_vars.flap_r_node at +0x08");
_Static_assert(offsetof(struct vwing_vars, flap_l_part) == 0x0C, "vwing_vars.flap_l_part at +0x0C");
_Static_assert(offsetof(struct vwing_vars, flap_r_part) == 0x10, "vwing_vars.flap_r_part at +0x10");
_Static_assert(offsetof(struct vwing_vars, rapid_spin_deg) == 0x14, "vwing_vars.rapid_spin_deg at +0x14");
_Static_assert(offsetof(struct vwing_vars, laser_heat) == 0x18, "vwing_vars.laser_heat at +0x18");
_Static_assert(offsetof(struct vwing_vars, laser_overheated) == 0x1C, "vwing_vars.laser_overheated at +0x1C");
_Static_assert(offsetof(struct vwing_vars, trigger_latched) == 0x1D, "vwing_vars.trigger_latched at +0x1D");
_Static_assert(offsetof(struct vwing_vars, rapid_shot_counter) == 0x1E, "vwing_vars.rapid_shot_counter at +0x1E");
_Static_assert(offsetof(struct vwing_vars, target_msg_id) == 0x20, "vwing_vars.target_msg_id at +0x20");
_Static_assert(offsetof(struct vwing_vars, target_position) == 0x24, "vwing_vars.target_position at +0x24");

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere; link-resolved) */
/* ================================================================== */

/* viewport tables (craft cluster). */
extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];

/* game / l3d / message globals. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* vwing-owned data globals (vwing_globals.c). */
extern math_vec3 vwing_LaserModelScale_5EA1A0;
extern struct trail_emit_entry vwing_TrailEmitEntries_5EA1B0[4];
extern struct trail_emit_descriptor vwing_TrailDescriptor_5EA1F0;
extern math_vec3 vwing_GunBarrelOffsets_5EA1F8[2];
extern char      vwing_GunAnchorKey_5EA2C8[];
extern float     vwing_DeferredBoostFlag_6461A0;

/* vwing-owned string / rodata constants (vwing_globals.c). */
extern char F_TRNS_L_5EA228[];
extern char F_TRNS_R_5EA278[];
extern char VWING_5EA304[];
extern char VWING_C_5EA234[];
extern char VWING_C_5EA284[];
extern char VWING_C_5EA2CC[];
extern char VWING_C_5EA30C[];
extern char VV_FLAP_L_TN_NEQ_NULL_5EA260[];
extern char VV_FLAP_R_TN_NEQ_NULL_5EA2B0[];
extern char VV_NEQ_NULL_5EA2F8[];
extern char CV_INST_NEQ_NULL_5EA338[];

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
