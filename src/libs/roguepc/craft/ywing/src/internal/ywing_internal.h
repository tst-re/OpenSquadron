#pragma once

/**
 * @file ywing_internal.h
 * @brief Module-private state, cross-module struct mirrors and external-callee
 *        declarations of the ywing.lib translation unit.
 *
 * ywing.lib is the Y-Wing (BTL-A4 Y-wing bomber) flyable-craft driver:
 * session setup, per-tick flight driver, per-tick weapon dispatcher
 * (primary lasers, loadout secondary weapon, ion cannon), a top-mounted
 * gun-turret aim driver + turret-matrix composer, and the message dispatcher.
 *
 * It uses math.lib (matrix build / invert / rotate / translate / scale, vec3
 * dot / normalize / transform, asin / acos, quat rotate) via math's public
 * headers + a ProjectReference. The prototypes of craft, craftFx, camera,
 * controller, object, message, weapons, weapons2, trails, shadows and gsys
 * come from their public headers; snd and pcCifr are declared @c extern
 * here. Everything resolves at the final EXE link.
 *
 * Original source file: ywing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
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

#include "ywing/ywing.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "object/object.h"
#include "message/message.h"
#include "camera/camera.h"
#include "weapons/weapons.h"
#include "weapons2/weapons2.h"
#include "trails/trails.h"
#include "shadows/shadows.h"
#include "game/cheats.h"
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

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
/*  Engine constants (only the ones referenced)                       */
/* ================================================================== */

/** @brief message_NewObject flag-word (small object memory). */
/* 0x1, NOT 0x0 -- the shipped image pushes 1 at every message_NewObject_46DB96
 * call site that uses it (0x004C2D65, 0x004C3025, 0x00485040, 0x004257DC,
 * 0x004257F4). 0x0 selects the 256-byte omem pool instead of the 128-byte
 * one. */
#define MSG_OMEM_SMALL              0x1

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; no public header)   */
/* ================================================================== */

/** @brief 3D positional audio source (only passed as NULL). Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/** @brief Per-viewport render/view state (ywing reads activeCamera). Original: viewport_state. */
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
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera @ +0x04");

/** @brief Per-viewport controller/craft state. Original: viewport_controller_state. */
struct viewport_controller_state
{
    uint8_t  deviceActive;
    uint8_t  pad_001;
    uint16_t playerCraftMsgId;
    struct craft_state cv;
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");
_Static_assert(offsetof(struct viewport_controller_state, playerCraftMsgId) == 0x02, "viewport_controller_state.playerCraftMsgId @ +0x02");
_Static_assert(offsetof(struct viewport_controller_state, cv) == 0x04, "viewport_controller_state.cv @ +0x04");

/** @brief MSG_EVENT_RENDER payload. Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;           /* +0x00 */
    void    *_unused4;                    /* +0x04 */
    struct hal_scene_node **shadowList;   /* +0x08 */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");
_Static_assert(offsetof(struct view_render_context, shadowList) == 0x08, "view_render_context.shadowList @ +0x08");

/**
 * @brief Cockpit message-object vars (ywing writes damageShakeTimer only).
 *        Original: cockpit_state (0x1E8 B; full layout in cockpit.lib).
 */
struct cockpit_state
{
    struct object_simple_instance *cockpitInstance; /* +0x000 */
    int       worldSlot;                            /* +0x004 */
    math_vec3 swayOffset;                           /* +0x008 */
    float     damageShakeTimer;                     /* +0x014 */
    uint8_t   _rest[0x1E8 - 0x18];                  /* +0x018 lamp quads + blink state */
};
_Static_assert(sizeof(struct cockpit_state) == 0x1E8, "cockpit_state must be 0x1E8 bytes");
_Static_assert(offsetof(struct cockpit_state, damageShakeTimer) == 0x14, "cockpit_state.damageShakeTimer @ +0x14");

/* camera_state (camera/camera_types.h): ywing reads ->subtype (+0x04). */
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype @ +0x04");

/* ================================================================== */
/*  ywing-owned per-craft vars (24 B; message_object::vars)           */
/* ================================================================== */

/** @brief Y-Wing per-craft session state. Original: ywing_vars. */
struct ywing_vars
{
    int      cv_slot;                /* +0x00 craft slot (world_CraftSlots index) */
    uint16_t target_msg_id;          /* +0x04 0xFFFF until the first target; kept when the target is lost */
    uint16_t _pad06;                 /* +0x06 */
    float    turret_yaw_target;      /* +0x08 degrees */
    float    turret_yaw_cur;         /* +0x0C degrees, slews at 15 deg/s */
    struct hob_node    *gun_tn;      /* +0x10 "tpgn_trn" scene node */
    struct object_part *gun_part;    /* +0x14 "tpgn_trn" part */
};
_Static_assert(sizeof(struct ywing_vars) == 24, "ywing_vars must be 24 bytes");
_Static_assert(offsetof(struct ywing_vars, target_msg_id) == 0x04, "ywing_vars.target_msg_id @ +0x04");
_Static_assert(offsetof(struct ywing_vars, turret_yaw_target) == 0x08, "ywing_vars.turret_yaw_target @ +0x08");
_Static_assert(offsetof(struct ywing_vars, turret_yaw_cur) == 0x0C, "ywing_vars.turret_yaw_cur @ +0x0C");
_Static_assert(offsetof(struct ywing_vars, gun_tn) == 0x10, "ywing_vars.gun_tn @ +0x10");
_Static_assert(offsetof(struct ywing_vars, gun_part) == 0x14, "ywing_vars.gun_part @ +0x14");

/* ================================================================== */
/*  ywing-owned data globals (ywing_globals.c)                        */
/* ================================================================== */

extern math_vec3 ywing_LaserSpawnScale_5EA760;
extern struct trail_emit_entry ywing_TrailEntries_5EA770[2];
extern struct trail_emit_descriptor ywing_TrailDescriptor_5EA790;
extern math_vec3 ywing_MuzzleOffsets_5EA798[2];
extern math_vec3 ywing_LocalXAxis_5EA7B0;
extern math_vec3 ywing_SecondaryMuzzleOffset_5EA7C0;

extern char GLWA_5EA7CC[];
extern char GLWA_5EA7D4[];
extern char TPGN_TRN_5EA7DC[];
extern char YWING_C_5EA7E8[];
extern char YV_GUN_TN_NEQ_NULL_5EA814[];
extern char aA_2[];
extern char SCND_5EA82C[];
extern char YWING_C_5EA834[];
extern char YV_NEQ_NULL_5EA860[];
extern char YWING_5EA86C[];
extern char YWING_C_5EA874[];
extern char CV_INST_NEQ_NULL_5EA8A0[];

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link)       */
/* ================================================================== */

extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  Callees without an includable public header                       */
/* ================================================================== */

/* snd */
int __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                        float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                        uint8_t minVol127, uint8_t maxVol127);

/* pcCifr (pcCifr/pcCifr.h pulls in dinput.h) */
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, int gainPct, int directionDeg, int durationMs, char rampFlags);
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);

#ifdef __cplusplus
}
#endif
