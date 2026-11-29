#pragma once

/**
 * @file interceptor_internal.h
 * @brief Module-private state, cross-module struct mirrors and external-callee
 *        declarations for the interceptor.lib translation unit.
 *
 * interceptor.lib is the TIE Interceptor flyable-craft driver (craft type 6):
 * session setup, per-tick flight driver, primary-laser fire with cockpit-view
 * target-lead aim, per-tick laser volley + secondary-weapon driver, and the
 * message dispatcher.
 *
 * Types and prototypes come from the canonical headers of the owning modules
 * wherever those headers are includable here; the remaining mirrors (viewport
 * tables, render payload) have no public header yet. Every callee resolves at
 * the final EXE link.
 *
 * Original source file: interceptor.c (D:\Scoundrel\Code\RoguePC\src\craft\).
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

#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "object/object_types.h"
#include "object/object.h"
#include "message/message.h"
#include "interceptor/interceptor.h"
#include "camera/camera.h"       /* camera_state, camera_TickFollowInterpForAnchor_46127B */
#include "trails/trails.h"        /* trail_emit_descriptor, trails_* API */
#include "weapons/weapons.h"      /* weapons_SpawnProjectile_4C3D33, WPN_TYPE_* */
#include "weapons2/weapons2.h"    /* weapons2_* secondary-weapon API */
#include "snd/snd_3d.h"           /* snd_PlayOneShot3D_58A6E3 */
#include "shadows/shadows.h"      /* shadows_AllocState_48785B, shadows_TickAndProject_487B58 */
#include "game/cheats.h"          /* CHEATF_EXPERT */
#include "game/level_state.h"     /* game_CheatFlags_704248 (0x704220 block) */

/* craft_EngineSoundHandler_414510 and craftFx_GlowEmitterHandler_4155DF still
 * declare the event code as uint16_t; their registration casts to the
 * canonical callback type. */
typedef int (__cdecl *osq_message_callback_cast)(struct message_object *, enum message_event_type, void *);

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/** @brief camera_state::subtype of the cockpit view (CAM_SUB_FOLLOW_AXIS). */
#define INTERCEPTOR_CAM_SUB_COCKPIT 3

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; no public header)   */
/* ================================================================== */

struct hal_scene_node;

/** @brief MSG_EVENT_RENDER payload (12 B). Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;              /* +0x00 */
    void    *_unused4;                       /* +0x04 */
    struct hal_scene_node **shadowList;      /* +0x08 */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");
_Static_assert(offsetof(struct view_render_context, shadowList) == 0x08, "view_render_context.shadowList @ +0x08");

/** @brief Per-viewport render/view state (interceptor reads activeCamera). Original: viewport_state (stride 0x12C). */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;   /* +0x04 */
    struct hal_scene_view viewCamera;
    void    *renderListBackground;
    void    *renderListSecondary;
    void    *renderListCockpit;
    void    *renderListHud;
    uint8_t  clipRegionList[8];
    uint8_t  field_tail_rest[176];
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

/* craft_state offsets this module touches (craft/craft.h owns the layout). */
_Static_assert(offsetof(struct craft_state, pose) == 0x04, "craft_state.pose @ +0x04");
_Static_assert(offsetof(struct craft_state, pose.velocity) == 0x28, "craft_state.pose.velocity @ +0x28");
_Static_assert(offsetof(struct craft_state, craftType) == 0xB4, "craft_state.craftType @ +0xB4");
_Static_assert(offsetof(struct craft_state, msgObjectId) == 0xB6, "craft_state.msgObjectId @ +0xB6");
_Static_assert(offsetof(struct craft_state, worldSlot) == 0xB8, "craft_state.worldSlot @ +0xB8");
_Static_assert(offsetof(struct craft_state, shadow) == 0xBC, "craft_state.shadow @ +0xBC");
_Static_assert(offsetof(struct craft_state, health) == 0xC0, "craft_state.health @ +0xC0");
_Static_assert(offsetof(struct craft_state, velMag) == 0xE8, "craft_state.velMag @ +0xE8");
_Static_assert(offsetof(struct craft_state, targetSpeed) == 0xEC, "craft_state.targetSpeed @ +0xEC");
_Static_assert(offsetof(struct craft_state, primaryWeaponAnchor) == 0x158, "craft_state.primaryWeaponAnchor @ +0x158");
_Static_assert(offsetof(struct craft_state, laser_cooldown) == 0x160, "craft_state.laser_cooldown @ +0x160");
_Static_assert(offsetof(struct craft_state, laserPowerScale) == 0x16C, "craft_state.laserPowerScale @ +0x16C");
_Static_assert(offsetof(struct craft_state, secondaryWeaponType) == 0x178, "craft_state.secondaryWeaponType @ +0x178");
_Static_assert(offsetof(struct craft_state, phaseTimer) == 0x184, "craft_state.phaseTimer @ +0x184");

/* ================================================================== */
/*  interceptor-owned per-craft vars (24 B; message_object::vars)     */
/* ================================================================== */

/** @brief TIE Interceptor per-craft session state. Original: interceptor_vars. */
struct interceptor_vars
{
    int      cv_slot;                /* +0x00 index into world_CraftSlots_704D40 */
    float    throttleScale;          /* +0x04 throttle-band multiplier; 1.0 after BeginSession and every gated TickFlight */
    uint16_t targetMsgId;            /* +0x08 forward lock target; 0xFFFF = none */
    int16_t  _pad_A;                 /* +0x0A never accessed */
    math_vec3 targetLeadPos;         /* +0x0C lead point from craft_AcquireTargetForward_40C8FC */
};
_Static_assert(sizeof(struct interceptor_vars) == 24, "interceptor_vars must be 24 bytes");
_Static_assert(offsetof(struct interceptor_vars, throttleScale) == 0x04, "interceptor_vars.throttleScale @ +0x04");
_Static_assert(offsetof(struct interceptor_vars, targetMsgId) == 0x08, "interceptor_vars.targetMsgId @ +0x08");
_Static_assert(offsetof(struct interceptor_vars, targetLeadPos) == 0x0C, "interceptor_vars.targetLeadPos @ +0x0C");

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere; link-resolved) */
/* ================================================================== */

extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  interceptor-owned data (interceptor_globals.c)                    */
/* ================================================================== */

extern math_vec3 interceptor_laserScale_5E9938;
extern math_vec3 interceptor_secondaryMuzzleOffsets_5E9948[4];
extern char interceptor_anchorName_cd_5E9978[];
extern char interceptor_anchorName_ab_5E997C[];
extern char interceptor_hobModelKey_5E99C0[];
extern struct trail_emit_descriptor interceptor_TrailDescriptor_646148;

extern char INTERCEPTOR_C_5E9980[];
extern char INTERCEPTOR_C_5E99CC[];
extern char IV_NEQ_NULL_5E99B4[];
extern char CV_INST_NEQ_NULL_5E9A00[];

/* ================================================================== */
/*  Callees without an includable canonical header                    */
/* ================================================================== */

/* pcCifr: pcCifr/pcCifr.h pulls in <dinput.h> (DirectX SDK include path). */
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, signed int gainPct, signed int directionDeg,
                                      int durationMs, char rampFlags);
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);

#ifdef __cplusplus
}
#endif
