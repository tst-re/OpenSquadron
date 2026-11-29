#pragma once

/**
 * @file ai_internal.h
 * @brief Module-private declarations of ai.lib: the _assert mapping, the x87
 *        compare macros, layout mirrors of the cross-module structs that no
 *        lower-layer public header provides, the ai-owned globals, the
 *        cross-module data globals and the callees in other modules.
 *
 * The AI cluster types (aiSys_AiVars and its sub-blocks, aiSys_AimLockState,
 * ai_behavior_callback_slot, aiSys_CandidateListState, ai_event7_relay_payload)
 * come from aiSys/aiSys_types.h, which also brings message_object (message.h)
 * and the l3d / view / math types.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\ai\ai.c.
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "math/math.h"
#include "view/view.h"
#include "message/message.h"
#include "l3d/l3d.h"
#include "l3d/l3d_defs.h"            /* l3d_object_def_header, l3d_object_cfg, worldObjects_game_event */
#include "message/message_events.h"  /* damage_event */
#include "aiSys/aiSys_types.h"
#include "gsys/log.h"     /* gsys_ReportFatalAssert */
#include "ai/ai.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/*
 * x87 compares. The original compares with fcom/fcomp, fnstsw ax and
 * test ah,<mask>. An unordered result (a NaN operand) sets C3, C2 and C0, so
 * a branch on C0 (mask 01h) or on C3 (mask 40h) is also taken for NaN, while
 * the plain C relational operators are false for NaN. These macros give the
 * original outcome; operands are evaluated more than once, so pass plain
 * values (a local, a field), never a call.
 */
/** test ah,01h branch taken: a < b or unordered. */
#define AI_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
/** test ah,41h branch taken: a <= b or unordered. */
#define AI_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))
/** test ah,40h branch taken: a == b or unordered. */
#define AI_X87_EQ_OR_UNORD(a, b)   (!((a) < (b) || (a) > (b)))

/* ================================================================== */
/*  Cross-module struct mirrors (layout of the original; not owned)    */
/* ================================================================== */

struct object_simple_instance;
struct camera_state;

/** @brief Heightmap / sphere ray query result (40 bytes). Original: world_query_result. */
struct world_query_result
{
    math_vec3 position;   /* +0x00 */
    math_vec3 normal;     /* +0x0C */
    float    fraction;    /* +0x18 */
    float    distance;    /* +0x1C */
    float    targetVolume;/* +0x20 */
    const char *     hitPartRecord;    /* +0x24 */
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, fraction) == 0x18, "world_query_result.fraction at +0x18");
_Static_assert(offsetof(struct world_query_result, distance) == 0x1C, "world_query_result.distance at +0x1C");

/** @brief End-of-run mission statistics. Original: mission_run_stats. */
struct mission_run_stats
{
    int      completionTime;    /* +0x00 */
    int      shotsFired;        /* +0x04 */
    int      shotsHit;          /* +0x08 */
    uint16_t enemiesDestroyed;  /* +0x0C */
    uint8_t  friendlySaves;     /* +0x0E */
    uint8_t  bonusesCollected;  /* +0x0F */
};
_Static_assert(sizeof(struct mission_run_stats) == 16, "mission_run_stats must be 16 bytes");

/** @brief Split-screen viewport state; ai reads activeFlag and viewCamera only.
 *         Original: viewport_state. */
struct viewport_state
{
    uint8_t  activeFlag;               /* +0x00 */
    uint8_t  pad01[3];                 /* +0x01 */
    struct camera_state *activeCamera; /* +0x04 */
    uint8_t  viewCamera[92];           /* +0x08: hal_scene_view */
    uint8_t  _tail[200];               /* +0x64: render lists, clip region and the rest */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");
_Static_assert(offsetof(struct viewport_state, viewCamera) == 8, "viewport_state.viewCamera at +0x08");

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (32 bytes). Original: weapons_ProjectileCommand.
 *
 * command is a sub-opcode; a sender writes only the fields its sub-opcode
 * reads. ai_FireProjectile_402A26 sends command 2 (value, mode) to a laser.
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
_Static_assert(offsetof(struct weapons_ProjectileCommand, value) == 0x18, "weapons_ProjectileCommand.value at +0x18");
_Static_assert(offsetof(struct weapons_ProjectileCommand, mode) == 0x1C, "weapons_ProjectileCommand.mode at +0x1C");

/** @brief Multi-category target search request and result (108 bytes).
 *         Original: ai_MultiCategorySearch. */
struct ai_MultiCategorySearch
{
    math_vec3 origin;            /* +0x00 */
    math_vec3 coneAxis;          /* +0x0C */
    float    coneHalfAngleDeg;   /* +0x18 */
    float    maxRange;           /* +0x1C */
    float    minRange;           /* +0x20 */
    uint8_t *categoryListPtr;    /* +0x24 */
    uint16_t excludeMsgId;       /* +0x28 */
    uint8_t  enforceStuckCheck;  /* +0x2A */
    char     pad43[1];           /* +0x2B */
    uint16_t resultIds[32];      /* +0x2C */
};
_Static_assert(sizeof(struct ai_MultiCategorySearch) == 108, "ai_MultiCategorySearch must be 108 bytes");
_Static_assert(offsetof(struct ai_MultiCategorySearch, resultIds) == 0x2C, "ai_MultiCategorySearch.resultIds at +0x2C");

/* ================================================================== */
/*  ai-owned globals (defined in ai_globals.c)                         */
/* ================================================================== */
extern int     ai_RetargetMissProbability_5E8030[4];
extern int     ai_SecondaryConeProbability_5E8040[4];
extern uint8_t ai_RaycastCategoryFilter_5E8050[16];
extern float   ai_AimJitterYaw_645A10;
extern float   ai_AimJitterPitch_645A14;

/* ai.c assertion strings (ASCII log/assert messages; do not rename) */
extern char AI_C_5E8060[];
extern char AI_C_5E809C[];
extern char AI_C_5E80E0[];
extern char AI_C_5E8118[];
extern char L3DPARAM_NEQ_NULL_5E8088[];
extern char TARGET_ID_NEQ_AI_COMMON_MY_ID_5E80C4[];
extern char GRP_NEQ_NODE_NIL_5E8108[];
extern char GRP_NEQ_NODE_NIL_5E8140[];

/* ================================================================== */
/*  Cross-module data globals (resolved at the final EXE link)         */
/* ================================================================== */

/* game: difficulty level 0..3 (a dword in the original). */
extern int game_DifficultyIndex_705508;

/* camera: heightmap query context. */
extern void *camera_QueryHeightAndNormalContext_7064A4;

/* mission */
extern struct mission_run_stats mission_RunStats_7041D0;

/* viewport */
extern struct viewport_state viewport_States_705000[1];

/* ================================================================== */
/*  Callees in other modules (resolved at the final EXE link)          */
/* ================================================================== */

/* camera */
void  __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);
int   __cdecl raytest_TestSphereVsRay_464840(struct object_simple_instance *target, math_vec3 *sourcePos, math_vec3 *rayDir, struct world_query_result *outResult);
float __cdecl raytest_GetSphereRayHitFraction_465FEB(struct object_simple_instance *target, math_vec3 *sourcePos, math_vec3 *rayDir);

/* world / viewport */
int      __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx, struct world_query_result *result);
float    __cdecl world_QueryHeightAndNormalSmooth_4C8FB1(float worldX, float worldZ, void *ctx, struct world_query_result *result);
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* weapons */
uint16_t __cdecl weapons_SpawnProjectile_4C3D33(enum weapons_ProjectileType weaponType, uint16_t sourceMsgId, const math_pose *xformPtr, const math_vec3 *modelScaleVec, int16_t emitTileLight, float velocityScalar, float powerScale);

/* worldObjects */
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId, int counterADelta, int counterBId, int counterBDelta);

#ifdef __cplusplus
}
#endif
