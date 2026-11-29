#pragma once

/**
 * @file wingmen_internal.h
 * @brief Module-private state, the wingman level definition, owned data
 *        declarations and the callee declarations not covered by a canonical
 *        header for the wingmen.lib translation unit.
 *
 * wingmen.lib is the AI-flown player-wingman craft driver: it owns the
 * message-object dispatcher for the 8 craft families (X-Wing / Y-Wing / A-Wing /
 * V-Wing / Snowspeeder / Millennium Falcon / TIE / T-16), the post-attach AI
 * init callback, the per-class weapon-fire behavior callbacks, the shared
 * projectile-fire worker, the layered pilot-chatter dispatcher, the death-FX
 * spawner, the ballistic crash-sequence tick, the wing-bank animation + engine
 * audio updater, and the per-hit / explosion / crash-loop / ground-impact 3D
 * SFX helpers.
 *
 * It uses math.lib (identity / translate / scale / rotate matrix, build-from-
 * compact, quat build + multiply + rotate, vec3 length / dot / cross, acos,
 * orthonormalize, rotation-axes-from-angles) via math's public headers + a
 * ProjectReference. Every other callee is declared by its module's public
 * header (or below) and resolves at the final EXE link.
 *
 * Original source file: Wingmen.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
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
#include "particle/particle.h"
#include "shadows/shadows.h"
#include "sfxJens/sfxJens.h"
#include "worldObjects/worldObjects.h"
#include "speech/speech.h"   /* speech_QueueFlag values, speech_PlayConditional_48B44B */
#include "gameLoop/gameLoop.h" /* enum mission_pause_state */

#include "wingmen/wingmen.h"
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
/*  Engine constants (only the ones referenced)                        */
/* ================================================================== */

/** @brief message_event_type discriminant at the dispatcher's 16-bit width. */
typedef uint16_t message_event_type;

/** @brief weapons_ProjectileType values. */
#define WPN_TYPE_LASER_BASIC         0x0
#define WPN_TYPE_BOMB_FAST           0x8
#define WPN_TYPE_MISSILE_FAST        0xA
#define WPN_TYPE_ION_CANNON          0xC
#define WPN_TYPE_PROTON_TORP         0xD

/* ================================================================== */
/*  Cross-module records without a canonical header in reach          */
/* ================================================================== */

struct hob_node;
struct hal_scene_node;
struct hal_scene_view;
struct aiSys_SplineDef;

/** @brief Height-and-normal query result. Original: world_query_result (struct 940). */
struct world_query_result
{
    math_vec3 position;
    math_vec3 normal;
    float fraction;
    float distance;
    float targetVolume;
    const char *hitPartRecord;
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (32 bytes).
 *        Original: weapons_ProjectileCommand.
 *
 * command is a sub-opcode: 0 = lock on targetMsgId, 1 = hp *= value,
 * 2 = lifetime = value / speed with mode flags (laser), 3 = maxSpeed = value
 * then hp *= value (missile), 4 = explode-if-miss timeout = value,
 * 5 = mark destroyed, 6 = splash radius = value (bomb). Lock-on reads
 * trackingPeriod, maxActiveTime, lockParam0C (laser: homing turn rate in
 * degrees per 1/30 s; missile: maxSpeed), lockParam10 (laser: lock cone
 * half-angle in degrees; missile: maneuverFactor) and trackingMode.
 * A sender writes only the fields its sub-opcode reads.
 *
 * wingmen_FireProjectileWorker_4B6FFB sends command 0 (lock on) to a fast
 * missile; bytes 0x15..0x1F of that payload stay uninitialised.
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

/** @brief craft-engine sound INIT payload. Original: craft_engine_sound_initData. */
struct craft_engine_sound_initData
{
    uint16_t msgTargetId;
    uint16_t craftType;
};
_Static_assert(sizeof(struct craft_engine_sound_initData) == 4, "craft_engine_sound_initData must be 4 bytes");

/* ================================================================== */
/*  Wingman level definition                                           */
/* ================================================================== */

/**
 * @brief Wingman level-node definition (228 B). Original: wingman_def.
 *
 * The one-element arrays are the difficulty-indexed cells: the code reads
 * field[game_DifficultyIndex_705508]. The PC build always uses index 0; a
 * larger index reads the following field, as in the original.
 */
struct wingman_def
{
    struct ai_object_def base;               /* +0x00 hitPoints @6C, deathFx @70 */
    unsigned int despawnWhenOffCamera;       /* +0x88 off-camera watchdog enable */
    enum l3d_wingman_type wingmanType;       /* +0x8C model / behaviour class */
    int      pilotVoice;                     /* +0x90 chatter voice 0..6, 7 = silent */
    unsigned int splineNameOffset;           /* +0x94 byte offset of the path name from the def */
    struct ai_spline_follow_params followParams; /* +0x98 */
    float    splineStartProgress;            /* +0xA8 */
    int      faction;                        /* +0xAC 1 = imperial groups */
    int      joinAllyGroup;                  /* +0xB0 != 0: msgGroupIdAlly joins group 13 / 12 */
    int      wingsOpenAtSpawn;               /* +0xB4 X-Wing S-foils start open */
    int      targetCategoryPrimary;          /* +0xB8 */
    int      targetCategorySecondary;        /* +0xBC */
    float    targetAngleDegPrim[1];          /* +0xC0 difficulty-indexed */
    float    targetRangePrim[1];             /* +0xC4 difficulty-indexed */
    float    targetAngleDegSec[1];           /* +0xC8 difficulty-indexed */
    float    targetRangeSec[1];              /* +0xCC difficulty-indexed */
    struct ai_behavior_callback_params fireCallback; /* +0xD0 */
    float    aimMaxTurnDegrees[1];           /* +0xE0 difficulty-indexed; 0 = no muzzle turn */
};
_Static_assert(sizeof(struct wingman_def) == 228, "wingman_def must be 228 bytes");
_Static_assert(offsetof(struct wingman_def, despawnWhenOffCamera) == 0x88, "wingman_def.despawnWhenOffCamera offset");
_Static_assert(offsetof(struct wingman_def, wingmanType) == 0x8C, "wingman_def.wingmanType offset");
_Static_assert(offsetof(struct wingman_def, pilotVoice) == 0x90, "wingman_def.pilotVoice offset");
_Static_assert(offsetof(struct wingman_def, splineNameOffset) == 0x94, "wingman_def.splineNameOffset offset");
_Static_assert(offsetof(struct wingman_def, followParams) == 0x98, "wingman_def.followParams offset");
_Static_assert(offsetof(struct wingman_def, splineStartProgress) == 0xA8, "wingman_def.splineStartProgress offset");
_Static_assert(offsetof(struct wingman_def, faction) == 0xAC, "wingman_def.faction offset");
_Static_assert(offsetof(struct wingman_def, joinAllyGroup) == 0xB0, "wingman_def.joinAllyGroup offset");
_Static_assert(offsetof(struct wingman_def, wingsOpenAtSpawn) == 0xB4, "wingman_def.wingsOpenAtSpawn offset");
_Static_assert(offsetof(struct wingman_def, targetCategoryPrimary) == 0xB8, "wingman_def.targetCategoryPrimary offset");
_Static_assert(offsetof(struct wingman_def, targetAngleDegPrim) == 0xC0, "wingman_def.targetAngleDegPrim offset");
_Static_assert(offsetof(struct wingman_def, targetRangeSec) == 0xCC, "wingman_def.targetRangeSec offset");
_Static_assert(offsetof(struct wingman_def, fireCallback) == 0xD0, "wingman_def.fireCallback offset");
_Static_assert(offsetof(struct wingman_def, aimMaxTurnDegrees) == 0xE0, "wingman_def.aimMaxTurnDegrees offset");

/* ================================================================== */
/*  wingmen-owned per-instance state (0x100; message_object::vars)     */
/* ================================================================== */

/** @brief Wingman craft per-instance state. Original: wingman_state (struct 1236). */
struct wingman_state
{
    struct object_vars_hdr base;             /* +0x00 pose @0, inst @0x30 */
    struct wingman_def *def;                 /* +0x34 */
    struct aiSys_AiVars *aiVars;             /* +0x38 */
    struct shadows_state *shadowState;       /* +0x3C */
    float    renderVisibilityRadius;         /* +0x40 */
    float    matrixBuildScale;               /* +0x44 */
    uint16_t msgGroupIdGen;                  /* +0x48 */
    uint16_t msgGroupIdLeader;               /* +0x4A */
    uint16_t msgGroupIdFaction;              /* +0x4C */
    uint16_t msgGroupIdAlly;                 /* +0x4E */
    uint16_t engineSoundMsgId;               /* +0x50 */
    int8_t   offCameraTicks;                 /* +0x52 signed: destroyed above 20 */
    uint8_t  weaponMode;                     /* +0x53 */
    float    crashFallTime;                  /* +0x54 */
    float    gravityOffset;                  /* +0x58 */
    uint8_t  stateMachine;                   /* +0x5C 0 attached, 1 flying, 2 falling, 3 sliding, 4 parked */
    uint8_t  behaviorClass;                  /* +0x5D low byte of wingmanType */
    uint8_t  fireAnchorIdx;                  /* +0x5E */
    uint8_t  _flag_5F;                       /* +0x5F */
    float    despawnFxTimer;                 /* +0x60 */
    float    crashGroundHeight;              /* +0x64 */
    float    chatterHitLastTime;             /* +0x68 */
    float    chatterHitCooldown;             /* +0x6C */
    int8_t   _flag_70;                       /* +0x70 */
    int8_t   _flag_71;                       /* +0x71 */
    int8_t   _flag_72;                       /* +0x72 */
    int8_t   _flag_73;                       /* +0x73 */
    int8_t   chatterHitCritOnce;             /* +0x74 */
    int8_t   _pad_75[3];                     /* +0x75 */
    float    chatterIdleWindowEnd;           /* +0x78 */
    int8_t   chatterIdleSpokenOnce;          /* +0x7C */
    int8_t   _pad_7D[3];                     /* +0x7D */
    float    chatterBanterWindowEnd;         /* +0x80 */
    int8_t   chatterBanterSpokenOnce;        /* +0x84 */
    int8_t   _pad_85[3];                     /* +0x85 */
    int8_t   _payload_88[16];                /* +0x88 */
    struct object_part *wingRotA;            /* +0x98 */
    struct object_part *wingRotB;            /* +0x9C */
    snd_3dSource engineSound;                /* +0xA0 (68 B) */
    float    wingPivotAngleDeg;              /* +0xE4 */
    float    wingAnimPhase;                  /* +0xE8 */
    float    wingAnimPhaseVel;               /* +0xEC */
    uint8_t  engineLoopActive;               /* +0xF0 */
    uint8_t  engineLoopVolume;               /* +0xF1 */
    int8_t   _pad_F2[2];                     /* +0xF2 */
    uint8_t  suppressNextHitSfx;             /* +0xF4 set by a collision shove, cleared by the next hit */
    int8_t   _tail[11];                      /* +0xF5 */
};
_Static_assert(sizeof(snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(sizeof(struct wingman_state) == 256, "wingman_state must be 256 bytes");
_Static_assert(offsetof(struct wingman_state, def) == 0x34, "wingman_state.def offset");
_Static_assert(offsetof(struct wingman_state, offCameraTicks) == 0x52, "wingman_state.offCameraTicks offset");
_Static_assert(offsetof(struct wingman_state, stateMachine) == 0x5C, "wingman_state.stateMachine offset");
_Static_assert(offsetof(struct wingman_state, chatterHitLastTime) == 0x68, "wingman_state.chatterHitLastTime offset");
_Static_assert(offsetof(struct wingman_state, chatterBanterSpokenOnce) == 0x84, "wingman_state.chatterBanterSpokenOnce offset");
_Static_assert(offsetof(struct wingman_state, wingRotA) == 0x98, "wingman_state.wingRotA offset");
_Static_assert(offsetof(struct wingman_state, engineSound) == 0xA0, "wingman_state.engineSound offset");
_Static_assert(offsetof(struct wingman_state, wingPivotAngleDeg) == 0xE4, "wingman_state.wingPivotAngleDeg offset");
_Static_assert(offsetof(struct wingman_state, engineLoopVolume) == 0xF1, "wingman_state.engineLoopVolume offset");
_Static_assert(offsetof(struct wingman_state, suppressNextHitSfx) == 0xF4, "wingman_state.suppressNextHitSfx offset");

/* ================================================================== */
/*  wingmen-owned data globals (wingmen_globals.c)                     */
/* ================================================================== */

extern math_vec3 wingmen_perCraftFireOffsets_600288[8];
extern float     wingmen_aiPriorityScalar_6002E8[8];

extern const char wingmen_hobKey_XWing_60036C[7];
extern const char wingmen_hobKey_YWing_600374[7];
extern const char wingmen_hobKey_AWing_60037C[7];
extern const char wingmen_hobKey_VWing_600384[7];
extern const char wingmen_hobKey_Speeder_60038C[7];
extern const char wingmen_hobKey_Falcon_600394[7];
extern const char wingmen_hobKey_Tie_60039C[4];
extern const char wingmen_hobKey_T16_6003A0[4];

extern const char wingmen_anchorName_DeathZb_600428[3];
extern const char wingmen_partName_WingRotA_60042C[9];
extern const char wingmen_partName_WingRotB_600438[9];
extern const char wingmen_anchorName_XWingA0_600444[2];
extern const char wingmen_anchorName_XWingA1_600448[2];
extern const char wingmen_anchorName_XWingB0_60044C[2];
extern const char wingmen_anchorName_XWingB1_600450[2];
extern const char wingmen_anchorName_XWingSecondary_600454[5];
extern const char wingmen_anchorName_YWingA0_60045C[2];
extern const char wingmen_anchorName_YWingA1_600460[2];
extern const char wingmen_anchorName_YWingSecondary_600464[5];
extern const char wingmen_anchorName_YWingBomb_60046C[3];
extern const char wingmen_anchorName_AWingA_600470[2];
extern const char wingmen_anchorName_AWingB_600474[2];
extern const char wingmen_anchorName_VWingAb0_600478[4];
extern const char wingmen_anchorName_VWingAb1_60047C[4];
extern const char wingmen_anchorName_SpeederAb0_600480[3];
extern const char wingmen_anchorName_SpeederAb1_600484[3];
extern const char wingmen_anchorName_FalconAb_600488[4];
extern const char wingmen_anchorName_FalconCd_60048C[4];
extern const char wingmen_anchorName_T16Ab0_600490[4];
extern const char wingmen_anchorName_T16Ab1_600494[4];

extern math_vec3 wingmen_forwardAxis_600498;

/* wingmen-owned assertion source-file + condition-message constants. */
extern char WINGMEN_C_600308[];
extern char SIZEOF_WINGMAN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600338[];
extern char WINGMEN_C_6003A4[];
extern char WMAN_INST_NEQ_NULL_6003D4[];
extern char WINGMEN_C_6003E8[];
extern char SPLINE_NEQ_NULL_600418[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern int      game_DifficultyIndex_705508;
extern float    game_ElapsedSeconds_704268;
extern int      mission_PauseFlag_704D28;      /* enum mission_pause_state, 4-byte storage (mission.lib) */
extern uint8_t  mission_GameSystemFlags_70547F[];
extern int      mission_Counters_70525C[];
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* ================================================================== */
/*  Callees without a canonical header in reach (final EXE link)      */
/* ================================================================== */

/* craft */
int __cdecl craft_EngineSoundHandler_414510(struct message_object *obj, uint16_t eventType,
                                            struct craft_engine_sound_initData *data);

/* viewport / world */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);

#ifdef __cplusplus
}
#endif
