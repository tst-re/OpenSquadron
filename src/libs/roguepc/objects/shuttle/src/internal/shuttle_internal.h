#pragma once

/**
 * @file shuttle_internal.h
 * @brief Module-private state, the shuttle definition / state records,
 *        owned data and the callee declarations not covered by a canonical
 *        header for the shuttle.lib translation unit.
 *
 * shuttle.lib is the AI-driven shuttle craft driver: it owns the message-object
 * dispatcher for the imp_shuttle / v_hls_hi / mshuttle / raptor variants
 * (variants 0..3), the AI attach callback, three weapon-fire behavior
 * callbacks (imperial shuttle laser, heavy laser, boss missile), the 3D SFX
 * helpers (death explosion, hit, engine loop, wing deploy / fold), the
 * cosine-eased wing deploy animation, the death trigger and the ion-disabled
 * fall tick.
 *
 * It uses math.lib via math's public headers + a ProjectReference. Every other
 * callee is declared by its module's public header (or below) and resolves at
 * the final EXE link.
 *
 * Original source file: Shuttle.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "hal/types.h"
#include "hal/view.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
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
#include "sfxHolger/sfxHolger_types.h"
#include "sfxHolger/sfxHolger.h"
#include "sfxImpact/sfxImpact.h"
#include "sfxJens/sfxJens.h"
#include "explosions/explosions.h"
#include "worldObjects/worldObjects.h"
#include "nop/nop.h"

#include "shuttle/shuttle.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Shuttle level definition                                          */
/* ================================================================== */

/**
 * @brief Shuttle level-node definition (260 B). Original: shuttle_def.
 *
 * The prefix is the shared ai_spline_object_def (160 B). 0xA0..0xC7 is common
 * to every variant. From 0xC8 on this declaration carries the layout of the
 * boss record (variant 2, mshuttle, 260 B in level data). Variants 0, 1 and 3
 * (imp_shuttle, v_hls_hi, raptor) store a shorter 228 B record whose tail from
 * 0xC8 is a different layout; the code reads it through the module-local view
 * struct shuttle_laser_def (same pointer).
 *
 * The one-element arrays are the difficulty-indexed cells: the code reads
 * field[game_DifficultyIndex_705508] (always index 0 on PC).
 */
struct shuttle_def
{
    struct ai_spline_object_def base;    /* +0x00 hitPoints @6C, deathFx @70, despawnOffCamera @88, path @8C, followParams @90 */
    int      roamSkipTerrainRays;        /* +0xA0 != 0: roam mode flag 0x40 */
    int      roamSkipObjectRays;         /* +0xA4 != 0: roam mode flag 0x80 */
    int      roamAggressiveness;         /* +0xA8 */
    float    roamMaxTurnDeg;             /* +0xAC */
    int      wingsDeployedAtSpawn;       /* +0xB0 */
    int      completeRollOnSpawn;        /* +0xB4 */
    int      splineSetModeFlag8;         /* +0xB8 != 0: spline mode flag 8 */
    int      faction;                    /* +0xBC 1 = imperial groups */
    int      joinsSecondaryAttackGroup;  /* +0xC0 != 0: msgGrpHandles[3] joins group 13 / 12 */
    int      primaryTargetCategory;      /* +0xC4 */
    int      secondaryTargetCategory;    /* +0xC8 boss only */
    float    searchAngleDeg[1];          /* +0xCC boss target search cone */
    float    searchRange[1];             /* +0xD0 */
    struct ai_behavior_callback_params laserFire;   /* +0xD4 */
    float    unusedE4;                   /* +0xE4 never read */
    float    missileConeAngleDeg[1];     /* +0xE8 */
    float    missileConeRange[1];        /* +0xEC */
    struct ai_behavior_callback_params missileFire; /* +0xF0 */
    float    aimMaxTurnDeg[1];           /* +0x100 laser and missile turn limit; 0 = no turn */
};
_Static_assert(sizeof(struct shuttle_def) == 260, "shuttle_def must be 260 bytes");
_Static_assert(offsetof(struct shuttle_def, roamSkipTerrainRays) == 0xA0, "shuttle_def.roamSkipTerrainRays offset");
_Static_assert(offsetof(struct shuttle_def, roamSkipObjectRays) == 0xA4, "shuttle_def.roamSkipObjectRays offset");
_Static_assert(offsetof(struct shuttle_def, roamAggressiveness) == 0xA8, "shuttle_def.roamAggressiveness offset");
_Static_assert(offsetof(struct shuttle_def, roamMaxTurnDeg) == 0xAC, "shuttle_def.roamMaxTurnDeg offset");
_Static_assert(offsetof(struct shuttle_def, wingsDeployedAtSpawn) == 0xB0, "shuttle_def.wingsDeployedAtSpawn offset");
_Static_assert(offsetof(struct shuttle_def, completeRollOnSpawn) == 0xB4, "shuttle_def.completeRollOnSpawn offset");
_Static_assert(offsetof(struct shuttle_def, splineSetModeFlag8) == 0xB8, "shuttle_def.splineSetModeFlag8 offset");
_Static_assert(offsetof(struct shuttle_def, faction) == 0xBC, "shuttle_def.faction offset");
_Static_assert(offsetof(struct shuttle_def, joinsSecondaryAttackGroup) == 0xC0, "shuttle_def.joinsSecondaryAttackGroup offset");
_Static_assert(offsetof(struct shuttle_def, primaryTargetCategory) == 0xC4, "shuttle_def.primaryTargetCategory offset");
_Static_assert(offsetof(struct shuttle_def, secondaryTargetCategory) == 0xC8, "shuttle_def.secondaryTargetCategory offset");
_Static_assert(offsetof(struct shuttle_def, searchAngleDeg) == 0xCC, "shuttle_def.searchAngleDeg offset");
_Static_assert(offsetof(struct shuttle_def, searchRange) == 0xD0, "shuttle_def.searchRange offset");
_Static_assert(offsetof(struct shuttle_def, laserFire) == 0xD4, "shuttle_def.laserFire offset");
_Static_assert(offsetof(struct shuttle_def, unusedE4) == 0xE4, "shuttle_def.unusedE4 offset");
_Static_assert(offsetof(struct shuttle_def, missileConeAngleDeg) == 0xE8, "shuttle_def.missileConeAngleDeg offset");
_Static_assert(offsetof(struct shuttle_def, missileConeRange) == 0xEC, "shuttle_def.missileConeRange offset");
_Static_assert(offsetof(struct shuttle_def, missileFire) == 0xF0, "shuttle_def.missileFire offset");
_Static_assert(offsetof(struct shuttle_def, aimMaxTurnDeg) == 0x100, "shuttle_def.aimMaxTurnDeg offset");

/**
 * @brief Record view of the single-laser variants 0, 1, 3 (228 B).
 *
 * Module-local view of the same shuttle_def pointer for imp_shuttle (0),
 * v_hls_hi (1) and raptor (3, which reads no tail field). Identical to
 * shuttle_def up to 0xC7.
 */
struct shuttle_laser_def
{
    struct ai_spline_object_def base;    /* +0x00 */
    int      roamSkipTerrainRays;        /* +0xA0 */
    int      roamSkipObjectRays;         /* +0xA4 */
    int      roamAggressiveness;         /* +0xA8 */
    float    roamMaxTurnDeg;             /* +0xAC */
    int      wingsDeployedAtSpawn;       /* +0xB0 */
    int      completeRollOnSpawn;        /* +0xB4 */
    int      splineSetModeFlag8;         /* +0xB8 */
    int      faction;                    /* +0xBC */
    int      joinsSecondaryAttackGroup;  /* +0xC0 */
    int      primaryTargetCategory;      /* +0xC4 also the secondary category (constant 6 at the pick) */
    float    searchAngleDeg[1];          /* +0xC8 */
    float    searchRange[1];             /* +0xCC */
    struct ai_behavior_callback_params laserFire;   /* +0xD0 */
    float    laserMaxTurnDeg[1];         /* +0xE0 0 = no turn */
};
_Static_assert(sizeof(struct shuttle_laser_def) == 228, "shuttle_laser_def must be 228 bytes");
_Static_assert(offsetof(struct shuttle_laser_def, primaryTargetCategory) == 0xC4, "shuttle_laser_def.primaryTargetCategory offset");
_Static_assert(offsetof(struct shuttle_laser_def, searchAngleDeg) == 0xC8, "shuttle_laser_def.searchAngleDeg offset");
_Static_assert(offsetof(struct shuttle_laser_def, searchRange) == 0xCC, "shuttle_laser_def.searchRange offset");
_Static_assert(offsetof(struct shuttle_laser_def, laserFire) == 0xD0, "shuttle_laser_def.laserFire offset");
_Static_assert(offsetof(struct shuttle_laser_def, laserMaxTurnDeg) == 0xE0, "shuttle_laser_def.laserMaxTurnDeg offset");

/** @brief INIT payload of a generator spawn (flagWord & 0x20). Original: shuttle_init_args. */
struct shuttle_init_args
{
    const char *name;               /* +0x00 path / roam zone name */
    struct l3d_object *appearObj;   /* +0x04 low byte of kind == 3: use position + name */
    const math_vec3 *position;      /* +0x08 */
    struct shuttle_def *def;        /* +0x0C */
};
_Static_assert(sizeof(struct shuttle_init_args) == 16, "shuttle_init_args must be 16 bytes");
_Static_assert(offsetof(struct shuttle_init_args, appearObj) == 0x04, "shuttle_init_args.appearObj offset");
_Static_assert(offsetof(struct shuttle_init_args, def) == 0x0C, "shuttle_init_args.def offset");

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (32 B). Original: weapons_ProjectileCommand.
 *
 * No canonical header owns this record yet (each sender keeps a mirror).
 * shuttle_BossFireMissile sends command 0 (lock on targetMsgId); it writes
 * command, targetMsgId, trackingPeriod..lockParam0C (zeroed), lockParam10 and
 * trackingMode only.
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
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam10) == 0x10, "lockParam10 @ +0x10");
_Static_assert(offsetof(struct weapons_ProjectileCommand, trackingMode) == 0x14, "trackingMode @ +0x14");
_Static_assert(offsetof(struct weapons_ProjectileCommand, value) == 0x18, "value @ +0x18");

/* ================================================================== */
/*  Shuttle per-instance state                                        */
/* ================================================================== */

/** @brief shuttle_state.variant values (from the def typeCode). */
enum shuttle_variant
{
    SHUTTLE_VARIANT_IMP_SHUTTLE = 0,   /* typeCode 0x24 */
    SHUTTLE_VARIANT_HEAVY       = 1,   /* typeCode 0x2C v_hls_hi */
    SHUTTLE_VARIANT_BOSS        = 2,   /* typeCode 0x48 mshuttle */
    SHUTTLE_VARIANT_RAPTOR      = 3,   /* typeCode 0x4D */
};

/** @brief Shuttle per-instance state (256 B, object_umem_small slot). Original: shuttle_state. */
struct shuttle_state
{
    struct object_vars_hdr base;             /* +0x00 pose @0, inst @0x30 */
    struct shuttle_def *def;                 /* +0x34 */
    struct aiSys_AiVars *aiVars;             /* +0x38 */
    struct object_part *tnode_Wing1;         /* +0x3C wngrot_a (not raptor) */
    struct object_part *tnode_Wing2;         /* +0x40 wngrot_b */
    struct hob_node *wng1Node;               /* +0x44 */
    struct hob_node *wng2Node;               /* +0x48 */
    float    boundingRadius;                 /* +0x4C */
    float    maxAxisScale;                   /* +0x50 */
    uint16_t msgGrpHandles[4];               /* +0x54 group node ids; [3] 0xFFFF = not joined */
    int16_t  muzzleToggle;                   /* +0x5C */
    int16_t  mode;                           /* +0x5E 0 idle, 1 flight, 2 ion fall, 3 crash, 4 remove */
    float    wingAngle;                      /* +0x60 degrees, 110 = deployed */
    float    wingDeployT;                    /* +0x64 0..1 */
    float    wingDeployRate;                 /* +0x68 per second, sign = direction */
    int      offCameraTimer;                 /* +0x6C */
    math_vec3 deathTumbleAxis;               /* +0x70 */
    float    deathTumbleSpeed;               /* +0x7C degrees per tick */
    struct snd_3dSource engineLoop;          /* +0x80 (68 B) */
    uint8_t  hasEngineLoop;                  /* +0xC4 */
    uint8_t  variant;                        /* +0xC5 enum shuttle_variant */
    int8_t   _pad_C6[2];                     /* +0xC6 */
    struct sfxHolger_glow_anim glow;         /* +0xC8 */
};
_Static_assert(sizeof(struct shuttle_state) == 256, "shuttle_state must be 256 bytes");
_Static_assert(offsetof(struct shuttle_state, def) == 0x34, "shuttle_state.def offset");
_Static_assert(offsetof(struct shuttle_state, aiVars) == 0x38, "shuttle_state.aiVars offset");
_Static_assert(offsetof(struct shuttle_state, tnode_Wing1) == 0x3C, "shuttle_state.tnode_Wing1 offset");
_Static_assert(offsetof(struct shuttle_state, wng1Node) == 0x44, "shuttle_state.wng1Node offset");
_Static_assert(offsetof(struct shuttle_state, boundingRadius) == 0x4C, "shuttle_state.boundingRadius offset");
_Static_assert(offsetof(struct shuttle_state, maxAxisScale) == 0x50, "shuttle_state.maxAxisScale offset");
_Static_assert(offsetof(struct shuttle_state, msgGrpHandles) == 0x54, "shuttle_state.msgGrpHandles offset");
_Static_assert(offsetof(struct shuttle_state, muzzleToggle) == 0x5C, "shuttle_state.muzzleToggle offset");
_Static_assert(offsetof(struct shuttle_state, mode) == 0x5E, "shuttle_state.mode offset");
_Static_assert(offsetof(struct shuttle_state, wingAngle) == 0x60, "shuttle_state.wingAngle offset");
_Static_assert(offsetof(struct shuttle_state, wingDeployT) == 0x64, "shuttle_state.wingDeployT offset");
_Static_assert(offsetof(struct shuttle_state, wingDeployRate) == 0x68, "shuttle_state.wingDeployRate offset");
_Static_assert(offsetof(struct shuttle_state, offCameraTimer) == 0x6C, "shuttle_state.offCameraTimer offset");
_Static_assert(offsetof(struct shuttle_state, deathTumbleAxis) == 0x70, "shuttle_state.deathTumbleAxis offset");
_Static_assert(offsetof(struct shuttle_state, deathTumbleSpeed) == 0x7C, "shuttle_state.deathTumbleSpeed offset");
_Static_assert(offsetof(struct shuttle_state, engineLoop) == 0x80, "shuttle_state.engineLoop offset");
_Static_assert(offsetof(struct shuttle_state, hasEngineLoop) == 0xC4, "shuttle_state.hasEngineLoop offset");
_Static_assert(offsetof(struct shuttle_state, variant) == 0xC5, "shuttle_state.variant offset");
_Static_assert(offsetof(struct shuttle_state, glow) == 0xC8, "shuttle_state.glow offset");

/* ================================================================== */
/*  shuttle-owned data globals (shuttle_globals.c)                    */
/* ================================================================== */

extern math_vec3 shuttle_LaserSpreadTier0_5FEDA8;
extern math_vec3 shuttle_LaserSpreadTier1_5FEDB8;
extern math_vec3 shuttle_MissileSpread_5FEDC8;

/** @brief LOD switch depths assigned to the instance header at INIT. */
extern float shuttle_LodDepths_5FEDD8[2];

/* shuttle-owned string / rodata constants (shuttle_globals.c). */
extern char SHUTTLE_C_5FEDE0[];
extern char SIZEOF_SHUTTLE_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FEE10[];
extern char IMP_SHUTTLE_5FEE48[];
extern char V_HLS_HI_5FEE54[];
extern char MSHUTTLE_5FEE60[];
extern char RAPTOR_5FEE6C[];
extern char SHUTTLE_C_5FEE74[];
extern char SHUTTLE_INST_NEQ_NULL_5FEEA4[];
extern char WNGROT_A_5FEEBC[];
extern char WNGROT_B_5FEF18[];
extern char SHUTTLE_C_5FEEC8[];
extern char SHUTTLE_TNODE_WING1_NEQ_NULL_5FEEF8[];
extern char SHUTTLE_C_5FEF24[];
extern char SHUTTLE_TNODE_WING2_NEQ_NULL_5FEF54[];
extern char SHUTTLE_C_5FEF74[];
extern char SPLINE_NEQ_NULL_5FEFA4[];
extern char SHUTTLE_C_5FEFB4[];
extern char EV_KIND_USER_PARAM2_GT_ZERO_5FEFE4[];
extern char SHUTTLE_C_5FF000[];
extern char EV_KIND_USER_PARAM2_GT_ZERO_5FF030[];
/* Muzzle anchor names. The binary global at 0x5FF04C is named `name`; it is
 * spelled A_C_5FF04C here so that it does not shadow locals. */
extern char A_C_5FF04C[];
extern char A_C_5FF050[];
extern char B_D_5FF054[];
extern char B_D_5FF058[];
extern char A_B_5FF05C[];
extern char A_B_5FF060[];
extern char C_D_5FF064[];
extern char C_D_5FF068[];
extern char SCND_5FF06C[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* ================================================================== */
/*  Callees without an includable canonical header                    */
/* ================================================================== */

struct world_query_result;

/* world/world.h (not on this library's include path). */
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx,
                                                struct world_query_result *result);

#ifdef __cplusplus
}
#endif
