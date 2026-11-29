#pragma once

/**
 * @file worldMisc_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        worldMisc.lib translation units (objGenerator.c, technologyItem.c).
 *
 * worldMisc.lib hosts two small, independent world-object message
 * handlers that do not warrant their own dedicated library:
 *
 *   - objGenerator: a runtime spawn generator. Level data (objGenerator_def)
 *     drives periodic cloning of a named l3d box into a live world object,
 *     gated by mission flags/counters, a burst limit, and a spawn quota.
 *   - technologyItem: a collectible pickup ("r_pow" HOB model) with a
 *     rise/bob/spin/wobble idle animation and a per-kind gameplay-effect
 *     bit flipped into loadsave_Flags_70423C[0] on collection.
 *
 * It uses math.lib (identity / translate / scale / rotate-Y / rotate-by-quat,
 * build-from-compact, rotation-axes-from-angles) via math's public headers +
 * a ProjectReference. Every other callee -- object, message, ai, l3d,
 * worldObjects, snd, world -- is declared @c extern here and resolves at the
 * final EXE link, matching the pattern used by every other craft/object
 * handler library (shuttle, gunTurret, stormTrooper, ...).
 *
 * Original source files: ObjGenerator.c, TechnologyItem.c
 * (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#include "math/types.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/misc.h"
#include "ai/ai.h"

#include <assert.h>

#include "worldMisc/worldMisc.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* decompiler pseudocode bit-pun lvalue accessor: high byte of a 16-bit value
 * (matches genericDestroyable / nonDestructibles' object_instance_hdr
 * flagWord idiom -- offset +1, NOT the +3 used for 32-bit message_object
 * flagWord elsewhere). */
#ifdef HIBYTE
#undef HIBYTE
#endif
#define HIBYTE(x)   (*((uint8_t *)&(x) + 1))
#ifdef BYTE1
#undef BYTE1
#endif
#define BYTE1(x)    (*((uint8_t *)&(x) + 1))

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT      0x1u
#define MSG_EVENT_DESTROY   0x2u
#define MSG_EVENT_TICK      0x3u
#define MSG_EVENT_RENDER    0x4u
#define MSG_EVENT_HIT       0x5u
#define MSG_EVENT_7                  0x7u

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)          */
/* ================================================================== */

struct raytest_shape_entry;

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)      */
/* ================================================================== */

struct aiSys_AiVars;   /* opaque here -- neither handler dereferences it */
struct l3d_object;     /* opaque -- objGenerator_spawn.cloneTemplate only */

/* mission_run_stats (end-of-run mission statistics) + game_LevelState_704220
 * field aliases (loadsave_Flags_70423C): game/level_state.h. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/* ================================================================== */
/*  objGenerator-owned structs (struct 1325/1326/1335)                 */
/* ================================================================== */

/** @brief Object-generator level-data definition record (0x84 B).
 *
 *  The first 0x34 bytes follow the l3d_object_def_header layout (type code,
 *  zone kind, spawned message id, name, spawn position and Euler angles);
 *  the header's scaleXYZ slots (+0x28..+0x33) hold the generator's runtime
 *  counters instead (zero in level data) and +0x34..+0x3F hold the mission
 *  gate. The name list and the clone-template name are inline strings
 *  addressed as (char *)def + nameListOffset / cloneParamOffset.
 *  Original: objGenerator_def. */
struct objGenerator_def
{
    uint16_t  typeCode;              /* +0x00 l3d object type (25) */
    uint8_t   zoneKind;              /* +0x02 */
    uint8_t   _pad03[3];             /* +0x03 */
    uint16_t  spawnedMsgId;          /* +0x06 live message id; 0xFFFF on teardown */
    uint8_t   recordSize[4];         /* +0x08 */
    char     *name;                  /* +0x0C */
    math_vec3 spawnPosition;         /* +0x10 world spawn origin; grid-insert position */
    math_vec3 spawnEulerXYZ;         /* +0x1C */
    int       nameCursor;            /* +0x28 round-robin token index into the name list */
    int       spawnCount;            /* +0x2C objects spawned in the current activation */
    int       liveCount;             /* +0x30 base spawned count (vs totalQuota) */
    int       gameFlagGate;          /* +0x34 mission game-flag index gate (1..128; 0=none) */
    int       counterGate;           /* +0x38 mission counter index gate (1..128; 0=none) */
    int       counterThreshold;      /* +0x3C min mission counter value required to spawn */
    char      gap40[44];             /* +0x40 rest of the l3d object config (unused here) */
    int       totalQuota;            /* +0x6C max objects to spawn (<=0 = unlimited) */
    int       burstLimit;            /* +0x70 max spawns per activation */
    float     respawnInterval;       /* +0x74 seconds between spawns */
    int       nameListOffset;        /* +0x78 byte offset (from record base) to the name list */
    int       useRandomName;         /* +0x7C nonzero = random pick; zero = round-robin */
    int       cloneParamOffset;      /* +0x80 byte offset (from record base) to the clone name */
};
_Static_assert(sizeof(struct objGenerator_def) == 0x84, "objGenerator_def must be 0x84 bytes");
_Static_assert(offsetof(struct objGenerator_def, spawnedMsgId) == 0x06, "objGenerator_def.spawnedMsgId at +0x06");
_Static_assert(offsetof(struct objGenerator_def, spawnPosition) == 0x10, "objGenerator_def.spawnPosition at +0x10");
_Static_assert(offsetof(struct objGenerator_def, nameCursor) == 0x28, "objGenerator_def.nameCursor at +0x28");
_Static_assert(offsetof(struct objGenerator_def, gameFlagGate) == 0x34, "objGenerator_def.gameFlagGate at +0x34");
_Static_assert(offsetof(struct objGenerator_def, totalQuota) == 0x6C, "objGenerator_def.totalQuota at +0x6C");
_Static_assert(offsetof(struct objGenerator_def, respawnInterval) == 0x74, "objGenerator_def.respawnInterval at +0x74");
_Static_assert(offsetof(struct objGenerator_def, cloneParamOffset) == 0x80, "objGenerator_def.cloneParamOffset at +0x80");

/** @brief Object-generator per-instance state (0x3C B). pose.axisY is never
 *  written. Original: objGenerator_vars. */
struct objGenerator_vars
{
    struct objGenerator_def *descriptor; /* +0x00 */
    math_pose pose;                      /* +0x04 message_object.positionPtr target */
    float     spawnTimer;                /* +0x34 countdown to the next spawn */
    int       outOfRangeTicks;           /* +0x38 ticks out of active-camera range */
};
_Static_assert(sizeof(struct objGenerator_vars) == 0x3C, "objGenerator_vars must be 0x3C bytes");
_Static_assert(offsetof(struct objGenerator_vars, pose) == 0x04, "objGenerator_vars.pose at +0x04");
_Static_assert(offsetof(struct objGenerator_vars, spawnTimer) == 0x34, "objGenerator_vars.spawnTimer at +0x34");
_Static_assert(offsetof(struct objGenerator_vars, outOfRangeTicks) == 0x38, "objGenerator_vars.outOfRangeTicks at +0x38");

/** @brief Object-generator per-spawn payload passed to
 *  worldObjects_SpawnGeneratedObject_4C1145. Original: objGenerator_spawn. */
struct objGenerator_spawn
{
    char              *name;
    struct l3d_object *appearObj;
    math_vec3         *spawnPoint;
    struct l3d_object *cloneTemplate;
    int               *liveCountPtr;
    int               *spawnCountPtr;
};
_Static_assert(sizeof(struct objGenerator_spawn) == 24, "objGenerator_spawn must be 24 bytes");

/* ================================================================== */
/*  technologyItem-owned structs (struct 1214/1215/1216)               */
/* ================================================================== */

/** @brief technology_item_kind values -- index the per-kind gameplay-effect
 *  bit map in loadsave_Flags_70423C[0] (Cross-Module Follow-ups #62, OPEN:
 *  canonical gameplay-effect names not yet recovered). */
enum technology_item_kind
{
    TECHNOLOGY_ITEM_KIND_0 = 0x0,
    TECHNOLOGY_ITEM_KIND_1 = 0x1,
    TECHNOLOGY_ITEM_KIND_2 = 0x2,
    TECHNOLOGY_ITEM_KIND_3 = 0x3,
    TECHNOLOGY_ITEM_KIND_4 = 0x4,
    TECHNOLOGY_ITEM_KIND_5 = 0x5,
    TECHNOLOGY_ITEM_KIND_6 = 0x6,
    TECHNOLOGY_ITEM_KIND_7 = 0x7,
};

/** @brief Technology-item level-data definition record. Original: technologyItem_def. */
struct technologyItem_def
{
    struct l3d_object_def_header header;
    enum technology_item_kind    itemKind;
    float riseEnvelopeAmplitudeMax;
    float riseEnvelopeRate;
    float bobAmplitudeMax;
    float bobRate;
    int   counterAId;          /* +0x80 head of a worldObjects_game_event: counter A index */
    int   counterADelta;       /* +0x84 counter A delta */
    int   flagId;              /* +0x88 mission flag index */
    unsigned int flagValue;    /* +0x8C mission flag value */
};
_Static_assert(sizeof(struct technologyItem_def) == 0x90, "technologyItem_def must be 0x90 bytes");
_Static_assert(offsetof(struct technologyItem_def, itemKind) == 0x6C, "technologyItem_def.itemKind at +0x6C");
_Static_assert(offsetof(struct technologyItem_def, riseEnvelopeAmplitudeMax) == 0x70, "technologyItem_def.riseEnvelopeAmplitudeMax at +0x70");
_Static_assert(offsetof(struct technologyItem_def, bobAmplitudeMax) == 0x78, "technologyItem_def.bobAmplitudeMax at +0x78");
_Static_assert(offsetof(struct technologyItem_def, counterAId) == 0x80, "technologyItem_def.counterAId at +0x80");

/** @brief Technology-item per-instance state. Original: technologyItem_state. */
struct technologyItem_state
{
    struct object_simple_instance *inst;
    struct technologyItem_def     *def;
    math_pose pose;
    struct object_part *tnode_Krypton;
    struct hob_node    *tnode_KryptonNode;
    float scaledBoundRadius;
    float scale;
    float riseEnvelopeAmplitude;
    float riseEnvelopePhase;
    float riseEnvelopeRate;
    float riseEnvelopeOutput;
    float bobPhase;
    float bobRate;
    float spinYawDegrees;
    float wobblePhase;
    float fadeDelta;
    int8_t  outOfCameraTicks;  /* +0x6C ticks out of active-camera range (compared signed) */
    uint8_t collected;
    int8_t  _pad_6E[2];
};
_Static_assert(sizeof(struct technologyItem_state) == 0x70, "technologyItem_state must be 0x70 bytes");
_Static_assert(offsetof(struct technologyItem_state, pose) == 0x08, "technologyItem_state.pose at +0x08");
_Static_assert(offsetof(struct technologyItem_state, scaledBoundRadius) == 0x40, "technologyItem_state.scaledBoundRadius at +0x40");
_Static_assert(offsetof(struct technologyItem_state, fadeDelta) == 0x68, "technologyItem_state.fadeDelta at +0x68");
_Static_assert(offsetof(struct technologyItem_state, outOfCameraTicks) == 0x6C, "technologyItem_state.outOfCameraTicks at +0x6C");

/* ================================================================== */
/*  worldMisc-owned data globals (worldMisc_globals.c)                 */
/* ================================================================== */

extern char R_POW_5FF6EC[];
extern char ROT_A_5FF740[];

extern char OBJ_GENERATOR_C_5FE5E8[];
extern char OBJ_GENERATOR_C_5FE674[];
extern char OBJ_GENERATOR_C_5FE708[];
extern char OBJ_GENERATOR_C_5FE750[];
extern char OBJ_GENERATOR_C_5FE7F0[];
extern char OBJ_GENERATOR_C_5FE7A0[];
extern char OBJ_GENERATOR_C_5FE840[];

extern char TECHNOLOGY_ITEM_C_5FF6F4[];
extern char TECHNOLOGY_ITEM_C_5FF748[];

extern char GEN_L3DPARAM_VALIDATEFLAG_GT_ZERO_AND_GEN_L3DPARAM_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_5FE620[];
extern char GEN_L3DPARAM_VALIDATECOUNTER_GT_ZERO_AND_GEN_L3DPARAM_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_5FE6AC[];
extern char TARGETS_NEQ_ZERO_5FE740[];

extern char NM_APPEAROBJ_NEQ_NULL_5FE788[];
extern char NM_APPEAROBJ_NEQ_NULL_5FE828[];
extern char NM_APPEAROBJ_NEQ_NULL_5FE7D8[];
extern char NM_L3DCLONEPARAM_NEQ_NULL_5FE878[];

extern char ITEM_INST_NEQ_NULL_5FF72C[];
extern char ITEM_TNODE_KRYPTON_NEQ_NULL_5FF780[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)        */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];        /* lecshare-ish msg group table */
extern uint8_t  mission_GameSystemFlags_70547F[129]; /* mission.lib */
extern int      mission_Counters_70525C[129];        /* mission.lib */
extern struct mission_run_stats mission_RunStats_7041D0; /* game.lib (game_frontend.c) */

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)    */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance,
                                                         const char *name, struct hob_node **outScenePtr);
int  __cdecl object_QueueIfVisible_4715B2(void *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* ai forward declarations */
struct message_object;
struct ai_event7_relay_payload;

/* l3d */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
void  __cdecl l3d_InsertObjectIntoGrid_4CA9D0(void *object, math_vec3 *position);
int   __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);

/* worldObjects */
unsigned __int16 __cdecl worldObjects_SpawnGeneratedObject_4C1145(struct objGenerator_spawn *spawnArgs);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

/* world */
math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);

/* snd */
struct snd_3dSource;   /* opaque -- only ever passed as NULL (one-shot, no persistent source) */
int __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                        float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                        uint8_t minVol127, uint8_t maxVol127);

#ifdef __cplusplus
}
#endif
