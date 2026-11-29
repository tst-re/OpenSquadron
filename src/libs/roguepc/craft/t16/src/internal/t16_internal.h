#pragma once

/**
 * @file t16_internal.h
 * @brief Module-private state, cross-module struct mirrors and external-callee
 *        declarations for the t16.lib translation unit.
 *
 * t16.lib is the T-16 Skyhopper flyable-craft driver (craft type 7, the
 * Beggar's Canyon craft): session setup, per-tick flight driver with the
 * analog thrust-axis throttle band, primary-laser fire from the "a_b" gun
 * anchor, per-tick fire + secondary-weapon driver, and the message
 * dispatcher.
 *
 * Types and prototypes come from the canonical headers of the owning
 * modules wherever those headers are includable here; the remaining
 * mirrors (viewport tables, projectile command payload) have no public
 * header yet. Every callee resolves at the final EXE link.
 *
 * Original source file: t16.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include <stdbool.h>
#include "math/types.h"

#include "t16/t16.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "object/object_types.h"
#include "object/object.h"
#include "message/message.h"
#include "camera/camera.h"        /* camera_state, camera_TickFollowInterpForAnchor_46127B */
#include "trails/trails.h"        /* trail_emit_entry / trail_emit_descriptor, trails_* API, TRAILS_FX_* */
#include "weapons/weapons.h"      /* weapons_SpawnProjectile_4C3D33, WPN_TYPE_* */
#include "weapons2/weapons2.h"    /* weapons2_* secondary-weapon API */
#include "snd/snd_3d.h"           /* snd_3dSource, snd_PlayOneShot3D_58A6E3 */
#include "shadows/shadows.h"      /* shadows_AllocState_48785B, shadows_TickAndProject_487B58 */
#include "game/cheats.h"          /* CHEATF_EXPERT */
#include "game/level_state.h"     /* game_CheatFlags_704248 (0x704220 block) */
/* Event-code parameter of existing handlers is still uint16_t; call sites cast to the canonical callback type. */
typedef int (__cdecl *osq_message_callback_cast)(struct message_object *, enum message_event_type, void *);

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

/* Opaque cross-module types t16 only ever handles by pointer. */
struct view_render_context;
struct shadows_state;
struct hal_scene_node;

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (32 bytes).
 *        Original: weapons_ProjectileCommand.
 *
 * command is a sub-opcode: 0 = lock on targetMsgId, 1 = hp *= value,
 * 2 = lifetime = value / speed with mode flags (laser), 3 = maxSpeed = value
 * then hp *= value (missile), 4 = explode-if-miss timeout = value,
 * 5 = mark destroyed, 6 = splash radius = value (bomb). A sender writes only
 * the fields its sub-opcode reads.
 *
 * t16_FireLaser_41CE38 sends command 1 (hp *= value) to a laser.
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

/** @brief Per-viewport render/view state (t16 reads activeCamera). Original: viewport_state (stride 0x12C). */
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

/* ================================================================== */
/*  t16-owned per-craft vars (8 B; message_object::vars)              */
/* ================================================================== */

/** @brief T-16 Skyhopper per-craft session state. Original: t16_vars. */
struct t16_vars
{
    int      cv_slot;                /* +0x00 index into world_CraftSlots_704D40 */
    float    throttleScale;          /* +0x04 throttle-band multiplier; set to 1.0 by BeginSession and every gated TickFlight */
};
_Static_assert(sizeof(struct t16_vars) == 8, "t16_vars must be 8 bytes");
_Static_assert(offsetof(struct t16_vars, throttleScale) == 0x04, "t16_vars.throttleScale @ +0x04");

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere; link-resolved) */
/* ================================================================== */

extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  t16-owned runtime data (t16_globals.c)                            */
/* ================================================================== */

extern math_vec3 t16_LaserModelScale_5E9E30;
extern struct trail_emit_descriptor t16_TrailDescriptor_5E9E28;

extern char t16_GunAnchorKey_5E9E50[];
extern char T16_5E9E8C[];
extern char T16_C_5E9E54[];
extern char T16_C_5E9E90[];
extern char TV_NEQ_NULL_5E9E80[];
extern char CV_INST_NEQ_NULL_5E9EBC[];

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
