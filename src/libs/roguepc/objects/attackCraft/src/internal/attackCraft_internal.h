#pragma once

/**
 * @file attackCraft_internal.h
 * @brief Module-private state, level-definition layout, owned data tables and
 *        the callee declarations not covered by a canonical header for the
 *        attackCraft.lib translation unit.
 *
 * attackCraft.lib is the AI-driven attack-craft water entity (two subtypes:
 * assault_boat and waveskimmer). It is an INIT / DESTROY / TICK / RENDER / HIT /
 * COMMAND message state machine driven by aiSys/ai/aiMovement, a spline-follow
 * movement path with sinusoidal body wobble, a two-slot turret aim + fire
 * pipeline (per-subtype behaviour callbacks) with per-channel recoil
 * envelopes, wake-spray particle emission, engine loop audio, an attached
 * water shadow, and a per-subtype death FX cascade (fire burst, debris, water
 * impact, shock rings). It allocates + owns its per-spawn acraft_state on
 * message_object::vars.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / invert /
 * identity, vec3 dot / cross / normalize / length, quaternion build + rotate,
 * transform-point, acos, rotation-axes-from-angles) via math's public headers +
 * a ProjectReference. Every other callee is declared by its module's public
 * header (or below) and resolves at the final EXE link.
 *
 * Original source file: AttackCraft.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "hal/types.h"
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
#include "object/object_types.h"
#include "object/object.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "l3d/l3d.h"
#include "snd/snd_3d.h"
#include "shadows/shadows.h"
#include "sfxHolger/sfxHolger_types.h"
#include "sfxHolger/sfxHolger.h"
#include "sfxImpact/sfxImpact.h"
#include "sfxJens/sfxJens.h"
#include "explosions/explosions.h"
#include "raytest/raytest.h"
#include "worldObjects/worldObjects.h"
#include "nop/nop.h"

#include "attackCraft/attackCraft.h"
#include "gsys/log.h"
#include "gsys/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Attack-craft level definition                                      */
/* ================================================================== */

/**
 * @brief Attack-craft level-node definition (224 B). Original: acraft_def.
 *
 * The one-element arrays are the difficulty-indexed cells: the code reads
 * field[game_DifficultyIndex_705508]. The PC build always uses index 0; a
 * larger index reads the following field, as in the original.
 */
struct acraft_def
{
    struct ai_spline_object_def base;    /* +0x00 hitPoints @6C, deathFx @70, despawnOffCamera @88, path @8C, followParams @90 */
    float    splineGroundClearance;      /* +0xA0 -> aiMovement_SetSplineFollowField64_406883 */
    float    wobbleAmplitude;            /* +0xA4 body wobble height */
    struct ground_target_cfg target;     /* +0xA8 faction (1 = imperial groups), hasSecondaryGroup (!= 0: ctrlMsgIds[3] joins group 13 / 12), target categories */
    struct ground_target_cones cones;    /* +0xB8 search cones and tracking speed; difficulty-indexed: (&cones.angleDegPrim)[game_DifficultyIndex_705508] */
    struct ai_behavior_callback_params fire; /* +0xCC fire-callback timing */
    float    turretMaxTurnDeg[1];        /* +0xDC difficulty-indexed; 0 = no barrel turn */
};
_Static_assert(sizeof(struct acraft_def) == 224, "acraft_def must be 224 bytes");
_Static_assert(offsetof(struct acraft_def, splineGroundClearance) == 0xA0, "acraft_def.splineGroundClearance offset");
_Static_assert(offsetof(struct acraft_def, wobbleAmplitude) == 0xA4, "acraft_def.wobbleAmplitude offset");
_Static_assert(offsetof(struct acraft_def, target) == 0xA8, "acraft_def.target offset");
_Static_assert(offsetof(struct acraft_def, cones) == 0xB8, "acraft_def.cones offset");
_Static_assert(offsetof(struct acraft_def, fire) == 0xCC, "acraft_def.fire offset");
_Static_assert(offsetof(struct acraft_def, turretMaxTurnDeg) == 0xDC, "acraft_def.turretMaxTurnDeg offset");

/* ================================================================== */
/*  attackCraft per-spawn state + module-constant blocks (owned)      */
/* ================================================================== */

/** @brief Attack-craft subtype. Original: attackCraft_subtype_id. */
enum attackCraft_subtype_id
{
    ATTACK_CRAFT_SUBTYPE_ASSAULT_BOAT = 0x0,
    ATTACK_CRAFT_SUBTYPE_WAVESKIMMER  = 0x1,
};

/** @brief Instance render params. Original: acraft_render_params. */
struct acraft_render_params
{
    float    field_00;
    float    field_04;
};
_Static_assert(sizeof(struct acraft_render_params) == 8, "acraft_render_params must be 8 bytes");

/** @brief Per-slot turret aim geometry. Original: acraft_turret_geom. */
struct acraft_turret_geom
{
    math_vec3 slotPosOffset[2];
    float    slotPitchOffset[2];
    float    slotYawMax[2];
    float    slotYawMin[2];
    float    slotPitchMax[2];
    float    slotPitchMin[2];
    float    slotRecoilExtent[2];
};
_Static_assert(sizeof(struct acraft_turret_geom) == 72, "acraft_turret_geom must be 72 bytes");

/** @brief Per-subtype anchor names + turret geometry. Original: acraft_subtype_block. */
struct acraft_subtype_block
{
    const char *primary[2];
    const char *secondary[2];
    const char *tertiary[2];
    struct acraft_turret_geom turretGeom;
};
_Static_assert(sizeof(struct acraft_subtype_block) == 96, "acraft_subtype_block must be 96 bytes");

/** @brief Per-subtype AI fire behaviour tuning. Original: acraft_subtype_aibehavior_params. */
struct acraft_subtype_aibehavior_params
{
    math_vec3 vec_a;
    math_vec3 vec_b;
    float    scalar_a;
    float    scalar_b;
};
_Static_assert(sizeof(struct acraft_subtype_aibehavior_params) == 32, "acraft_subtype_aibehavior_params must be 32 bytes");

/** @brief Per-subtype attached-shadow parameters. Original: acraft_shadow_params. */
struct acraft_shadow_params
{
    float    fadeHeight;
    float    lightSlant;
    float    dimY;
    float    dimX;
    float    axialOffset;
    float    alphaScale;
    int16_t  textureClass;
    char     _pad_1A[2];
};
_Static_assert(sizeof(struct acraft_shadow_params) == 28, "acraft_shadow_params must be 28 bytes");

/** @brief Life-cycle phase in acraft_state.aiSubstate. */
enum attackCraft_ai_substate
{
    ATTACK_CRAFT_STATE_INIT   = 0x0,
    ATTACK_CRAFT_STATE_ACTIVE = 0x1,
    ATTACK_CRAFT_STATE_DYING  = 0x2,
};

/** @brief Per-spawn attack-craft runtime state (312 B). Original: acraft_state. */
struct acraft_state
{
    struct object_vars_hdr base;           /* pose @0, inst @0x30 */
    struct acraft_def *def;                /* +0x34 */
    struct aiSys_AiVars *aiHandle;         /* +0x38 */
    struct object_part *partHandles[6];    /* +0x3C */
    struct hob_node *partNodes[6];         /* +0x54 */
    float    scaledBoundRadius;            /* +0x6C */
    float    scale;                        /* +0x70 */
    float    turretYaw[2];                 /* +0x74 */
    float    turretPitch[2];               /* +0x7C */
    float    wobblePhase;                  /* +0x84 */
    float    wobbleRate;                   /* +0x88 */
    struct shadows_state *shadow;          /* +0x8C */
    uint16_t ctrlMsgIds[4];                /* +0x90 group node ids; 0xFFFF = not joined */
    int8_t   watchdogCounter;              /* +0x98 off-camera ticks */
    uint8_t  subtype;                      /* +0x99 (enum attackCraft_subtype_id) */
    uint8_t  aiSubstate;                   /* +0x9A (enum attackCraft_ai_substate) */
    uint8_t  _unk_9B;                      /* +0x9B */
    float    trackingSpeed;                /* +0x9C */
    float    moveSpeed;                    /* +0xA0 */
    float    recoilEnvelopePhase[2];       /* +0xA4 */
    float    recoilEnvelopeOutput[2];      /* +0xAC */
    struct snd_3dSource audioState;        /* +0xB4 engine loop */
    uint8_t  audioEnabled;                 /* +0xF8 */
    uint8_t  audioVolume;                  /* +0xF9 volume127 for snd_Update3DSource_58A620 */
    char     _pad_FA[2];                   /* +0xFA */
    float    wakeTimer;                    /* +0xFC */
    struct sfxHolger_glow_anim animSub;    /* +0x100 (ends at 0x138) */
};
_Static_assert(sizeof(struct acraft_state) == 312, "acraft_state must be 312 bytes");
_Static_assert(offsetof(struct acraft_state, def) == 0x34, "acraft_state.def offset");
_Static_assert(offsetof(struct acraft_state, aiHandle) == 0x38, "acraft_state.aiHandle offset");
_Static_assert(offsetof(struct acraft_state, partNodes) == 0x54, "acraft_state.partNodes offset");
_Static_assert(offsetof(struct acraft_state, turretYaw) == 0x74, "acraft_state.turretYaw offset");
_Static_assert(offsetof(struct acraft_state, turretPitch) == 0x7C, "acraft_state.turretPitch offset");
_Static_assert(offsetof(struct acraft_state, shadow) == 0x8C, "acraft_state.shadow offset");
_Static_assert(offsetof(struct acraft_state, ctrlMsgIds) == 0x90, "acraft_state.ctrlMsgIds offset");
_Static_assert(offsetof(struct acraft_state, watchdogCounter) == 0x98, "acraft_state.watchdogCounter offset");
_Static_assert(offsetof(struct acraft_state, aiSubstate) == 0x9A, "acraft_state.aiSubstate offset");
_Static_assert(offsetof(struct acraft_state, trackingSpeed) == 0x9C, "acraft_state.trackingSpeed offset");
_Static_assert(offsetof(struct acraft_state, recoilEnvelopePhase) == 0xA4, "acraft_state.recoilEnvelopePhase offset");
_Static_assert(offsetof(struct acraft_state, audioState) == 0xB4, "acraft_state.audioState offset");
_Static_assert(offsetof(struct acraft_state, audioVolume) == 0xF9, "acraft_state.audioVolume offset");
_Static_assert(offsetof(struct acraft_state, wakeTimer) == 0xFC, "acraft_state.wakeTimer offset");
_Static_assert(offsetof(struct acraft_state, animSub) == 0x100, "acraft_state.animSub offset");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;

/* ================================================================== */
/*  attackCraft-owned rodata / data (attackCraft_globals.c).          */
/* ================================================================== */

extern struct acraft_render_params acraft_RenderParamsStatic_5FD838;
extern struct acraft_render_params acraft_RenderParamsAnim_5FD840;
extern math_vec3 attackCraft_AxisZSentinel_5FD848;
extern struct acraft_subtype_aibehavior_params acraft_SubtypeAiBehaviorParams_5FD858[2];
extern struct acraft_subtype_block acraft_SubtypeBlocks_5FD898[2];
extern struct acraft_shadow_params acraft_ShadowParams_64C3B8[2];

extern char attackCraft_AnchorWk1A_5FDA6C[4];
extern char attackCraft_AnchorWk1B_5FDA70[4];
extern char attackCraft_AnchorHullA_5FDB18[4];
extern char attackCraft_AnchorHullB_5FDB1C[4];
extern char attackCraft_AnchorAftGun_5FDB20[4];
extern char attackCraft_AnchorSkimmerA_5FDB24[4];
extern char attackCraft_AnchorSkimmerB_5FDB28[4];

extern const char ASSAULT_BOAT_5FD9C0[];
extern const char WAVESKIMMER_5FD9D0[];

/* Assertion source-file + condition-message constants. */
extern const char ATTAC_CRAFT_C_5FD988[];
extern const char a_5FD9BC[];
extern const char ATTAC_CRAFT_C_5FD9DC[];
extern const char ACRAFT_INST_NEQ_NULL_5FDA10[];
extern const char ATTAC_CRAFT_C_5FDA28[];
extern const char SPLINE_NEQ_NULL_5FDA5C[];
extern const char ATTAC_CRAFT_C_5FDA74[];
extern const char ACRAFT_MOVE_SPEED_GT_ZERO_5FDAA8[];
extern const char ATTAC_CRAFT_C_5FDAC4[];
extern const char ACRAFT_TRACKING_SPEED_GT_ZERO_5FDAF8[];

/* ================================================================== */
/*  Callees without an includable canonical header                    */
/* ================================================================== */

/* weapons/weapons.h redefines enum weapons_ProjectileType (also in ai/ai.h). */
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);

#ifdef __cplusplus
}
#endif
