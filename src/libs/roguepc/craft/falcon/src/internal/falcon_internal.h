#pragma once

/**
 * @file falcon_internal.h
 * @brief Module-private state, cross-module struct mirrors and external-callee
 *        declarations for the falcon.lib translation unit.
 *
 * falcon.lib is the Millennium Falcon flyable-craft driver (craft type 5):
 * session setup, per-tick flight driver (throttle band + speed slew + trail
 * FX), twin-shot laser fire from the "a_b" / "c_d" anchors, the dual-turret
 * aim solver (target lock-on, turret-local yaw / pitch, angle smoothing and
 * gun-part transform composition), the per-tick weapons driver, and the
 * message dispatcher.
 *
 * Types and prototypes come from the canonical headers of the owning
 * modules wherever those headers are includable here; the remaining
 * mirrors (viewport tables) have no public header yet. math.lib is linked
 * through a ProjectReference; every other callee resolves at the final EXE
 * link.
 *
 * Original source file: falcon.c (D:\Scoundrel\Code\RoguePC\src\craft\).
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

#include "falcon/falcon.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "object/object_types.h"
#include "object/object.h"
#include "message/message.h"
#include "camera/camera.h"        /* camera_state, camera_TickFollowInterpForAnchor_46127B */
#include "trails/trails.h"        /* trail_emit_descriptor, trails_* API, TRAILS_FX_* */
#include "weapons/weapons.h"      /* weapons_SpawnProjectile_4C3D33, WPN_TYPE_* */
#include "weapons2/weapons2.h"    /* weapons2_* secondary-weapon API */
#include "snd/snd_3d.h"           /* snd_3dSource, snd_PlayOneShot3D_58A6E3 */
#include "shadows/shadows.h"      /* shadows_AllocState_48785B, shadows_TickAndProject_487B58 */
#include "speech/speech.h"        /* SPEECH_FLAG_* */
#include "game/cheats.h"          /* CHEATF_EXPERT */
#include "game/level_state.h"     /* game_LevelState_704220, game_CheatFlags_704248, GAME_LV_CALAMARI */
/* Event-code parameter of existing handlers is still uint16_t; call sites cast to the canonical callback type. */
typedef int (__cdecl *osq_message_callback_cast)(struct message_object *, enum message_event_type, void *);

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/** @brief speech_cue values of the laser-fire gunner line. Original: enum speech_cue. */
#define CUE_THOSE_QUAD_GUNS_PACK_A_PUNCH_307        0x133
#define CUE_NO_LINE_652                             0x28C

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; no public header)   */
/* ================================================================== */

/* Opaque cross-module types falcon only ever handles by pointer. */
struct view_render_context;
struct shadows_state;
struct hal_scene_node;

/** @brief Per-viewport render/view state (falcon reads activeCamera). Original: viewport_state (stride 0x12C). */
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

/* Layout facts the turret code relies on. */
_Static_assert(offsetof(struct object_part, links) == 0x00, "object_part.links @ +0x00 (links[2] = parent @ +0x08)");
_Static_assert(offsetof(struct object_part, matrix) == 0x1C, "object_part.matrix @ +0x1C");
_Static_assert(offsetof(struct object_simple_instance, part0) == 0x0C, "object_simple_instance.part0 @ +0x0C");
_Static_assert(offsetof(struct hob_node, flags) == 0x4C, "hob_node.flags @ +0x4C");
_Static_assert(offsetof(struct hob_node, translate) == 0x50, "hob_node.translate @ +0x50");
_Static_assert(offsetof(struct hob_node, scale) == 0x5C, "hob_node.scale @ +0x5C");
_Static_assert(offsetof(struct hob_node, quat) == 0x68, "hob_node.quat @ +0x68");
_Static_assert(offsetof(struct hob_node, altTranslate) == 0x78, "hob_node.altTranslate @ +0x78");

/* ================================================================== */
/*  falcon-owned per-craft vars (0xC4 B; message_object::vars)        */
/* ================================================================== */

/**
 * @brief Millennium Falcon per-craft session state. Original: falcon_vars.
 *
 * Turret rig: t = top turret, b = bottom turret; 1 = yaw ring part,
 * 2 = barrel part. The *_pn pointers are the HOB rest nodes returned through
 * object_FindPartByName_471C50's out parameter (flags / translate read);
 * the *_tn pointers are the instance parts it returns (matrix written).
 */
struct falcon_vars
{
    int      cv_slot;                            /* +0x00 index into world_CraftSlots_704D40 */
    float    throttleScale;                      /* +0x04 always 1.0 (BeginSession and TickFlight write it) */
    struct hob_node *gun_t1_pn;                  /* +0x08 "top_trns" rest node */
    struct hob_node *gun_t2_pn;                  /* +0x0C "rohr_t_1" rest node */
    struct hob_node *gun_b1_pn;                  /* +0x10 "top_tr_2" rest node */
    struct hob_node *gun_b2_pn;                  /* +0x14 "rohr_t_2" rest node */
    struct object_part *gun_t1_tn;               /* +0x18 "top_trns" instance part */
    struct object_part *gun_t2_tn;               /* +0x1C "rohr_t_1" instance part */
    struct object_part *gun_b1_tn;               /* +0x20 "top_tr_2" instance part */
    struct object_part *gun_b2_tn;               /* +0x24 "rohr_t_2" instance part */
    uint16_t turretTargetId[2];                  /* +0x28 locked target message id per turret, 0xFFFF = none */
    math_matrix4x3 turretBaseTransform[2];       /* +0x2C parent-chain transform of each yaw ring */
    math_vec3 turretAnchorPos[2];                /* +0x8C yaw ring rest translation (0 when not flagged) */
    float    turretYaw[2];                       /* +0xA4 target yaw, degrees */
    float    turretYawSmoothed[2];               /* +0xAC */
    float    turretPitch[2];                     /* +0xB4 target pitch, degrees */
    float    turretPitchSmoothed[2];             /* +0xBC */
};
_Static_assert(sizeof(struct falcon_vars) == 196, "falcon_vars must be 196 bytes");
_Static_assert(offsetof(struct falcon_vars, throttleScale) == 0x04, "falcon_vars.throttleScale @ +0x04");
_Static_assert(offsetof(struct falcon_vars, gun_t1_pn) == 0x08, "falcon_vars.gun_t1_pn @ +0x08");
_Static_assert(offsetof(struct falcon_vars, gun_t1_tn) == 0x18, "falcon_vars.gun_t1_tn @ +0x18");
_Static_assert(offsetof(struct falcon_vars, gun_b2_tn) == 0x24, "falcon_vars.gun_b2_tn @ +0x24");
_Static_assert(offsetof(struct falcon_vars, turretTargetId) == 0x28, "falcon_vars.turretTargetId @ +0x28");
_Static_assert(offsetof(struct falcon_vars, turretBaseTransform) == 0x2C, "falcon_vars.turretBaseTransform @ +0x2C");
_Static_assert(offsetof(struct falcon_vars, turretAnchorPos) == 0x8C, "falcon_vars.turretAnchorPos @ +0x8C");
_Static_assert(offsetof(struct falcon_vars, turretYaw) == 0xA4, "falcon_vars.turretYaw @ +0xA4");
_Static_assert(offsetof(struct falcon_vars, turretYawSmoothed) == 0xAC, "falcon_vars.turretYawSmoothed @ +0xAC");
_Static_assert(offsetof(struct falcon_vars, turretPitch) == 0xB4, "falcon_vars.turretPitch @ +0xB4");
_Static_assert(offsetof(struct falcon_vars, turretPitchSmoothed) == 0xBC, "falcon_vars.turretPitchSmoothed @ +0xBC");

/* ================================================================== */
/*  Cross-module data globals (owning module elsewhere; link-resolved) */
/* ================================================================== */

extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  falcon-owned data (falcon_globals.c)                              */
/* ================================================================== */

extern const char *falcon_LaserAnchorTable_5E9740[2];
extern math_vec3   falcon_LaserSpawnVec_5E9748;
extern struct trail_emit_descriptor falcon_TrailDescriptor_646140;

extern char A_B_5E9754[];
extern char C_D_5E9758[];
extern char TOP_TRNS_5E975C[];
extern char ROHR_T_1_5E97B0[];
extern char TOP_TR_2_5E9804[];
extern char ROHR_T_2_5E9858[];
extern char FALCON_5E98E8[];
extern char FALCON_C_5E9768[];
extern char FALCON_C_5E97BC[];
extern char FALCON_C_5E9810[];
extern char FALCON_C_5E9864[];
extern char FALCON_C_5E98AC[];
extern char FALCON_C_5E98F0[];
extern char FV_GUN_T1_TN_NEQ_NULL_5E9798[];
extern char FV_GUN_T2_TN_NEQ_NULL_5E97EC[];
extern char FV_GUN_B1_TN_NEQ_NULL_5E9840[];
extern char FV_GUN_B2_TN_NEQ_NULL_5E9894[];
extern char FV_NEQ_NULL_5E98DC[];
extern char CV_INST_NEQ_NULL_5E9920[];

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
