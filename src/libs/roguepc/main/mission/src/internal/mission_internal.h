#pragma once

/**
 * @file mission_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        mission.lib translation unit.
 *
 * mission.lib is the mission/level-script runtime-state subsystem. It owns the
 * mission-script state banks (game-system flags, counters, byte/float
 * registers, primary/secondary flag words, per-frame mode flags, pause +
 * retry flag, friendly-saves stat) and the thin script-callable helpers
 * per-level mission code uses to manipulate that state and the world.
 *
 * It also hosts the gameEvents module (GameEvents.c, gameEvents.c here): the
 * deferred-event pump reads mission's flag / counter banks and nothing else,
 * so hosting it adds no library edge.
 *
 * It uses math.lib (math_vec3 / math_pose) via math's public headers
 * plus a ProjectReference. Every other callee -- message, aiSys, ai, viewport,
 * l3d, world, worldObjects, speech, songMgr, game -- is declared
 * @c extern here and resolves at the final EXE link.
 *
 * Original: object file 0x40B280..0x40BBBB; the source file name is unknown (no assert strings).
 */

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "message/message.h"         /* message_object, message_event_type, message_* prototypes */
#include "message/message_events.h"  /* damage_event */
#include "l3d/l3d_defs.h"            /* l3d_object_def_header */
#include "ai/ai.h"
#include "aiMovement/aiMovement.h"

#include "mission/mission.h"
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
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

#include "speech/speech.h"   /* speech_QueueFlag values, speech_* */
#include "game/level_state.h"   /* game_SessionState_704940 + field aliases */

/** @brief aiMovement_state_machine value tested by the spline helpers. */
#define AIMOVE_SPLINE_FOLLOW        0x1

/* ================================================================== */
/*  message_PingTarget_46D80A payload structs                          */
/*  (must live here, not function-local, per project convention).      */
/* ================================================================== */

struct world_query_result;

/**
 * @brief MSG_EVENT_COMMAND tag 5 payload: spline speed change (0x1C bytes).
 *        Original: ai_speed_change_ping.
 *
 * Receivers forward +0x04/+0x08/+0x0C/+0x10 to
 * aiMovement_RequestSpeedChange_406749. The sender leaves +0x00 and
 * +0x11..+0x17 uninitialised.
 */
struct ai_speed_change_ping
{
    int      _unset00;        /* +0x00 never written by the sender */
    float    speed;           /* +0x04 */
    float    minSpeed;        /* +0x08 */
    float    transitionTime;  /* +0x0C */
    uint8_t  isMultiplier;    /* +0x10 */
    uint8_t  _unset11[7];     /* +0x11 */
    uint8_t  tag;             /* +0x18 command tag (5) */
    uint8_t  _pad19[3];       /* +0x19 */
};
_Static_assert(sizeof(struct ai_speed_change_ping) == 0x1C, "ai_speed_change_ping must be 0x1C bytes");
_Static_assert(offsetof(struct ai_speed_change_ping, speed) == 0x04, "ai_speed_change_ping.speed @ +0x04");
_Static_assert(offsetof(struct ai_speed_change_ping, minSpeed) == 0x08, "ai_speed_change_ping.minSpeed @ +0x08");
_Static_assert(offsetof(struct ai_speed_change_ping, transitionTime) == 0x0C, "ai_speed_change_ping.transitionTime @ +0x0C");
_Static_assert(offsetof(struct ai_speed_change_ping, isMultiplier) == 0x10, "ai_speed_change_ping.isMultiplier @ +0x10");
_Static_assert(offsetof(struct ai_speed_change_ping, tag) == 0x18, "ai_speed_change_ping.tag @ +0x18");

/**
 * @brief MSG_EVENT_COMMAND tag 8 payload: set faction (0x1C bytes).
 *        Original: ai_set_faction_ping.
 *
 * Receivers call ai_SetFaction_401954(aiVars, faction). The sender leaves
 * +0x04..+0x17 uninitialised.
 */
struct ai_set_faction_ping
{
    int      faction;         /* +0x00 */
    uint8_t  _unset04[20];    /* +0x04 never written by the sender */
    uint8_t  tag;             /* +0x18 command tag (8) */
    uint8_t  _pad19[3];       /* +0x19 */
};
_Static_assert(sizeof(struct ai_set_faction_ping) == 0x1C, "ai_set_faction_ping must be 0x1C bytes");
_Static_assert(offsetof(struct ai_set_faction_ping, faction) == 0x00, "ai_set_faction_ping.faction @ +0x00");
_Static_assert(offsetof(struct ai_set_faction_ping, tag) == 0x18, "ai_set_faction_ping.tag @ +0x18");

/**
 * @brief MSG_EVENT_QUERY_HP payload (8 bytes). Original: message_query_hp_payload.
 *
 * The sender presets the words at +0x00 and +0x02 to 0xFFFF; a receiver that
 * answers writes a kind code at +0x02 and the hit points at +0x04.
 */
struct message_query_hp_payload
{
    uint16_t requesterMsgId;  /* +0x00 */
    int16_t  kindCode;        /* +0x02 -1 = unanswered */
    int      hitPoints;       /* +0x04 */
};
_Static_assert(sizeof(struct message_query_hp_payload) == 8, "message_query_hp_payload must be 8 bytes");
_Static_assert(offsetof(struct message_query_hp_payload, kindCode) == 0x02, "message_query_hp_payload.kindCode @ +0x02");
_Static_assert(offsetof(struct message_query_hp_payload, hitPoints) == 0x04, "message_query_hp_payload.hitPoints @ +0x04");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief AI clearance-grid sub-block (mission reads coneFullAngleDeg).
 *         Original: aiSys_ClearanceGrid (struct 1085). Size 40 (0x28). */
struct aiSys_ClearanceGrid
{
    float   coneFullAngleDeg;        /* +0x00 */
    float   coneVerticalSweepDeg;    /* +0x04 */
    float   maxScanDistance;         /* +0x08 */
    float   threshold;               /* +0x0C */
    uint8_t intensity[7][3];         /* +0x10 */
    uint8_t _pad25[3];               /* +0x25 */
};
_Static_assert(sizeof(struct aiSys_ClearanceGrid) == 40, "aiSys_ClearanceGrid must be 40 bytes");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, coneFullAngleDeg) == 0x0, "aiSys_ClearanceGrid.coneFullAngleDeg at +0x0");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, coneVerticalSweepDeg) == 0x4, "aiSys_ClearanceGrid.coneVerticalSweepDeg at +0x4");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, maxScanDistance) == 0x8, "aiSys_ClearanceGrid.maxScanDistance at +0x8");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, threshold) == 0xC, "aiSys_ClearanceGrid.threshold at +0xC");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, intensity) == 0x10, "aiSys_ClearanceGrid.intensity at +0x10");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, _pad25) == 0x25, "aiSys_ClearanceGrid._pad25 at +0x25");

/** @brief Spline-follow view of the per-mode area aiSys_AiVars.moveView --
 *         partial mirror exposing only the fields mission reads. Size 264.
 *         Original: aiSys_MoveSplineView. */
struct aiSys_MoveSplineView
{
    uint8_t  _pad00[0x44];                  /* +0x000 */
    float    bankGain;                      /* +0x044 */
    float    speed;                         /* +0x048 */
    uint8_t  _pad4C[0x108 - 0x4C];          /* +0x04C .. +0x107 */
};
_Static_assert(sizeof(struct aiSys_MoveSplineView) == 264, "aiSys_MoveSplineView must be 264 bytes");
_Static_assert(offsetof(struct aiSys_MoveSplineView, bankGain) == 0x44, "aiSys_MoveSplineView.bankGain at +0x44");
_Static_assert(offsetof(struct aiSys_MoveSplineView, speed) == 0x48, "aiSys_MoveSplineView.speed at +0x48");

/** @brief AI subsystem per-craft state -- offset-faithful mirror exposing only
 *         the fields mission touches; interior regions padded. Total 428 bytes
 *         (0x1AC). Original: aiSys_AiVars (struct 1080). */
struct aiSys_AiVars
{
    uint8_t  _pad00[8];                     /* +0x000 */
    struct aiSys_MoveSplineView moveView;   /* +0x008 .. +0x10F */
    uint8_t  _pad110[274 - 272];            /* +0x110 .. +0x111 */
    uint8_t  movementState;                 /* +0x112 (274) */
    uint8_t  _pad113[408 - 275];            /* +0x113 .. +0x197 */
    uint16_t craftMsgId;                    /* +0x198 (408) */
    uint8_t  _pad19A[420 - 410];            /* +0x19A .. +0x1A3 */
    uint8_t  splineEndReached;              /* +0x1A4 (420) */
    uint8_t  _padtail[428 - 421];           /* +0x1A5 .. +0x1AB */
};
_Static_assert(sizeof(struct aiSys_AiVars) == 428, "aiSys_AiVars must be 428 bytes");
_Static_assert(offsetof(struct aiSys_AiVars, moveView) == 0x8, "aiSys_AiVars.moveView at +0x8");
_Static_assert(offsetof(struct aiSys_AiVars, movementState) == 0x112, "aiSys_AiVars.movementState at +0x112");
_Static_assert(offsetof(struct aiSys_AiVars, craftMsgId) == 0x198,
               "aiSys_AiVars.craftMsgId must be at +0x198");
_Static_assert(offsetof(struct aiSys_AiVars, splineEndReached) == 0x1A4, "aiSys_AiVars.splineEndReached at +0x1A4");

/** @brief AI spline definition -- opaque here (only used as a pointer type).
 *         Original: aiSys_SplineDef. */
struct aiSys_SplineDef;

/** @brief Generic-destroyable level-object record (mission reads/writes hp[]).
 *         Original: gdest_def (owned by genericDestroyable). For
 *         OBJTYPE_DEST_BUILDING records hp[1..6] overlap the deathFx game
 *         event (counterAId, counterADelta, flagId, flagValue, counterBId,
 *         counterBDelta). */
struct gdest_def
{
    struct l3d_object_def_header header;   /* +0x00 */
    int       hp[7];                       /* +0x6C hp[difficulty] */
    int       allegiance;                  /* +0x88 */
    int       participatesInRenderGroup;   /* +0x8C */
    int       destroyedPropTypeCode;       /* +0x90 */
    math_vec3 destroyedScaleOverride;      /* +0x94 */
    int       suppressDamageWhenTargeted;  /* +0xA0 */
    int       useAltHitGroup;              /* +0xA4 */
};
_Static_assert(sizeof(struct gdest_def) == 168, "gdest_def must be 168 bytes");
_Static_assert(offsetof(struct gdest_def, hp) == 0x6C, "gdest_def.hp at +0x6C");
_Static_assert(offsetof(struct gdest_def, allegiance) == 0x88, "gdest_def.allegiance at +0x88");

/** @brief OBJTYPE_DEST_BUILDING level-object type code. */
#define OBJTYPE_DEST_BUILDING       20

/* struct mission_run_stats (end-of-run statistics) comes from game/level_state.h. */
_Static_assert(offsetof(struct mission_run_stats, friendlySaves) == 0x0E,
               "mission_run_stats.friendlySaves must be at +0x0E (0x7041DE)");

/* ================================================================== */
/*  gameEvents module (GameEvents.c) -- hosted in mission.lib          */
/* ================================================================== */

/** @brief Condition-mode predicate parameters. Original: gameEvent_cond.
 *  Overlays the timer float at gameEvent+0x04. */
struct gameEvent_cond
{
    uint8_t flag;      /* +0x00 -- gameFlags index; 0 disables the half */
    uint8_t state;     /* +0x01 -- expected gameFlags[flag] value */
    uint8_t counter;   /* +0x02 -- gameCounters index; 0 disables the half */
    uint8_t counterLT; /* +0x03 -- 0 = '>=', 1 = '<' */
};
_Static_assert(sizeof(struct gameEvent_cond) == 4, "gameEvent_cond must be 4 bytes");

/** @brief Mode-dependent slot payload at gameEvent+0x04.
 *  Original: gameEvent_param. */
union gameEvent_param
{
    float timerSeconds;          /* mode 1 -- countdown in game-seconds */
    struct gameEvent_cond cond;  /* mode 0 -- flag / counter predicate */
};

/** @brief One slot of the 48-entry deferred-event pool. Original: gameEvent.
 *  Size 16 (0x10); confirmed by the pump's `add ecx,0x10` slot stride and the
 *  register paths' `shl e?x,4` index scaling at 0x469C73 / 0x469DBC. */
struct gameEvent
{
    gameEvents_Callback callback; /* +0x00 -- called via `call dword ptr [edx]` */
    union gameEvent_param u;   /* +0x04 */
    int      counterArg;       /* +0x08 -- signed threshold (jge / jl) */
    uint8_t  mode;             /* +0x0C -- 0 = condition, 1 = timer */
    uint8_t  suppressCallback; /* +0x0D -- non-zero: consume slot, skip call */
    uint8_t  occupied;         /* +0x0E -- 1 = live; anything else is skipped */
    uint8_t  pad0F;            /* +0x0F -- never touched by the binary */
};
_Static_assert(sizeof(struct gameEvent) == 16, "gameEvent must be 16 bytes");
_Static_assert(offsetof(struct gameEvent, u) == 0x04, "gameEvent.u must be at +0x04");
_Static_assert(offsetof(struct gameEvent, counterArg) == 0x08, "gameEvent.counterArg must be at +0x08");
_Static_assert(offsetof(struct gameEvent, mode) == 0x0C, "gameEvent.mode must be at +0x0C");
_Static_assert(offsetof(struct gameEvent, suppressCallback) == 0x0D, "gameEvent.suppressCallback must be at +0x0D");
_Static_assert(offsetof(struct gameEvent, occupied) == 0x0E, "gameEvent.occupied must be at +0x0E");

/** @brief The 48-entry event slot pool. Original: 0x64AF20, 0x300 bytes,
 *  ending exactly where byte_64B220 begins. Defined in gameEvents.c. */
extern struct gameEvent gameEvents_Slots_64AF20[48];
extern float gameEvents_FloatZero_5C037C;
_Static_assert(48 * sizeof(struct gameEvent) == 0x300,
               "gameEvents_Slots_64AF20 must span 0x64AF20..0x64B21F");

char __cdecl gameEvents_Init_469C20(void);
char __cdecl gameEvents_Tick_469C51(float dt);
uint8_t __cdecl gameEvents_RegisterCondition_469D9D(gameEvents_Callback callback, uint8_t flag, uint8_t state,
                                                    uint8_t counter, int counterArg, uint8_t counterLT);
uint8_t __cdecl gameEvents_RegisterTimer_469F15(gameEvents_Callback callback, float timerSeconds);

/* ================================================================== */
/*  mission-owned data globals (mission_globals.c)                     */
/*  mission_TieLaserTurnRate_70406C and mission_FreshEntryFlag_704FEC  */
/*  are declared in mission/mission.h.                                 */
/* ================================================================== */

extern uint8_t  mission_ByteRegs_7041C0[8];
extern float    mission_FloatRegs_704D00[8];
extern int      mission_PauseFlag_704D28;
extern uint32_t mission_ModeFlags_704D38;
extern int      mission_Counters_70525C[129];
extern uint8_t  mission_GameSystemFlags_70547F[129];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern int   game_DifficultyIndex_705508;
extern int   game_levelId_704264;              /* 0x704264, game_level_id (dword) */
extern float game_ElapsedSeconds_704268;       /* 0x704268 */
extern float game_MissionClockSeconds_704CDC;  /* 0x704CDC, defined in game.lib */
extern char *camera_CutsceneCameraName_64AF08;
/* 0x7041D0; friendlySaves (+0x0E) is the byte mission_SetFriendlySaves_40B4FC
 * writes. Defined by game.lib (game_frontend.c) and read by the tally screen. */
extern struct mission_run_stats mission_RunStats_7041D0;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* message: prototypes come from message/message.h */

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);
int __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);

/* l3d */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);

/* world / worldObjects */
math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);


/* songMgr */
void __cdecl songMgr_TriggerEnterMusicSwitch_48ABB1(const char *boxName, int fieldIdx);
void __cdecl songMgr_TriggerLeaveMusicSwitch_48AD7A(const char *boxName, int fieldIdx);
void __cdecl songMgr_QueueLevelEventSong_48A737(int eventIdx);

#ifdef __cplusplus
}
#endif
