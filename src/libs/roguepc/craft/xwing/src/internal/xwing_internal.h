#pragma once

/**
 * @file xwing_internal.h
 * @brief Module-private state, cross-module struct mirrors and external-callee
 *        declarations of the xwing.lib translation unit.
 *
 * xwing.lib is the T-65 X-wing flyable-craft driver: session setup, per-tick
 * flight driver (throttle band + S-foils state machine + wing-part dihedral
 * interpolation + primary trail FX), single-muzzle laser fire with auto-aim,
 * per-tick weapon driver (fire-pattern dispatch + secondary weapon + S-foils
 * speech gate + target acquisition), and the message-object dispatcher.
 *
 * It uses math.lib (rotation build, vec3 dot / cross / normalize, quaternion
 * build + rotate, acos) via math's public headers + a ProjectReference. The
 * prototypes of craft, camera, controller, object, message, weapons,
 * weapons2, trails, shadows and gsys come from their public headers; snd and
 * pcCifr are declared @c extern here. Everything resolves at the final EXE
 * link.
 *
 * Original source file: xwing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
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

#include "xwing/xwing.h"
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
#include "speech/speech.h"    /* SPEECH_FLAG_* bits */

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

/** @brief speech_cue values used by the S-foils-locked fire gate. */
#define CUE_CAN_T_FIRE_THE_S_FOILS_ARE_CLOSED_308   0x134
/** @brief Cue 652 has no line: the speech queue ignores it (Calamari, level 15). */
#define CUE_NO_LINE_652                             0x28C

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; no public header)   */
/* ================================================================== */

/** @brief 3D positional audio source (only passed as NULL). Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/** @brief Per-viewport render/view state (xwing reads activeCamera). Original: viewport_state. */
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

/* camera_state (camera/camera_types.h): xwing reads ->subtype (+0x04). */
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype @ +0x04");

/* ================================================================== */
/*  xwing-owned per-craft vars (40 B; message_object::vars)            */
/* ================================================================== */

/** @brief X-wing per-craft session state. Original: xwing_vars. */
struct xwing_vars
{
    int      cv_slot;                   /* +0x00 craft slot (world_CraftSlots index) */
    float    sfoils_closed_frac;        /* +0x04 0 = open attack pose, 1 = closed cruise */
    int      sfoils_closed_latched;     /* +0x08 1 once fully closed */
    struct object_part *wing_a_part;    /* +0x0C "wngrot_a" */
    struct object_part *wing_b_part;    /* +0x10 "wngrot_b" */
    float    throttle_gain_cache;       /* +0x14 1.0 .. 1.5 */
    uint8_t  primary_fire_latched;      /* +0x18 fire-press edge latch (S-foils speech) */
    uint8_t  secondary_alt_toggle;      /* +0x19 secondary launcher anchor index */
    uint16_t target_msg_id;             /* +0x1A 0xFFFF = none */
    math_vec3 target_lead_pos;          /* +0x1C */
};
_Static_assert(sizeof(struct xwing_vars) == 40, "xwing_vars must be 40 bytes");
_Static_assert(offsetof(struct xwing_vars, sfoils_closed_frac) == 0x04, "xwing_vars.sfoils_closed_frac @ +0x04");
_Static_assert(offsetof(struct xwing_vars, sfoils_closed_latched) == 0x08, "xwing_vars.sfoils_closed_latched @ +0x08");
_Static_assert(offsetof(struct xwing_vars, wing_a_part) == 0x0C, "xwing_vars.wing_a_part @ +0x0C");
_Static_assert(offsetof(struct xwing_vars, wing_b_part) == 0x10, "xwing_vars.wing_b_part @ +0x10");
_Static_assert(offsetof(struct xwing_vars, throttle_gain_cache) == 0x14, "xwing_vars.throttle_gain_cache @ +0x14");
_Static_assert(offsetof(struct xwing_vars, primary_fire_latched) == 0x18, "xwing_vars.primary_fire_latched @ +0x18");
_Static_assert(offsetof(struct xwing_vars, secondary_alt_toggle) == 0x19, "xwing_vars.secondary_alt_toggle @ +0x19");
_Static_assert(offsetof(struct xwing_vars, target_msg_id) == 0x1A, "xwing_vars.target_msg_id @ +0x1A");
_Static_assert(offsetof(struct xwing_vars, target_lead_pos) == 0x1C, "xwing_vars.target_lead_pos @ +0x1C");

/* ================================================================== */
/*  xwing-owned data globals (xwing_globals.c)                        */
/* ================================================================== */

extern math_vec3 xwing_LaserSpawnScale_5EA538;
extern math_vec3 xwing_MuzzleOffsets_5EA5D0[4];
extern float     xwing_DeferredBoostFlag_6461C8;
extern struct trail_emit_descriptor xwing_TrailDescriptor_5EA5C8;
extern struct trail_emit_entry xwing_TrailEntries_5EA548[8];

/* S-foils CLOSED-state broadcast caches: 0 = open attack pose, 1 = closed
 * cruise; read by xwing_AreSFoilsNotClosed_424410. */
extern int      xwing_SFoilsClosedLatched_6461A8[4];
extern float    xwing_SFoilsClosedFraction_6461B8[4];

/* xwing-owned string / rodata constants (xwing_globals.c). */
extern char WNGROT_A_5EA640[];
extern char WNGROT_B_5EA68C[];
extern char aB_0[];
extern char aA_1[];
extern char XWING_5EA718[];
extern char XWING_C_5EA64C[];
extern char XWING_C_5EA698[];
extern char XWING_C_5EA6E0[];
extern char XWING_C_5EA720[];
extern char XV_WING_A_NEQ_NULL_5EA678[];
extern char XV_WING_B_NEQ_NULL_5EA6C4[];
extern char XV_NEQ_NULL_5EA70C[];
extern char CV_INST_NEQ_NULL_5EA74C[];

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
int __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);

/* pcCifr (pcCifr/pcCifr.h pulls in dinput.h) */
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, int gainPct, int directionDeg, int durationMs, char rampFlags);
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);

#ifdef __cplusplus
}
#endif
