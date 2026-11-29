#pragma once

/**
 * @file aiMovement_internal.h
 * @brief Module-private declarations of aiMovement.lib: the _assert mapping,
 *        the x87 compare macros, layout mirrors of the cross-module structs
 *        that no lower-layer public header provides, the message payloads
 *        aiMovement builds, the ai_movement.c assert strings and globals, the
 *        cross-module data globals and the callees in other modules.
 *
 * The AI cluster types (aiSys_AiVars, its per-mode views aiSys_MoveSplineView,
 * aiSys_MoveRoamView, aiSys_MoveChaseView and aiSys_MovePatrolView, the spline
 * definition and aiMovement_spline_event_node) come from aiSys/aiSys_types.h,
 * which also brings message_object (message.h), math_spline (view.h) and the
 * l3d level types (l3d.h).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\ai\ai_movement.c.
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
#include "object/object_types.h"     /* hob_object, object_instance_hdr, object_simple_instance */
#include "message/message_events.h"  /* damage_event */
#include "aiSys/aiSys_types.h"
#include "gsys/log.h"     /* gsys_ReportFatalAssert */
#include "ai/ai.h"
#include "aiMovement/aiMovement.h"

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
 * values (a local, a field), never a call. Same names and meaning as in
 * ai.lib.
 */
/** test ah,01h branch taken: a < b or unordered. */
#define AI_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
/** test ah,41h branch taken: a <= b or unordered. */
#define AI_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))
/** test ah,40h branch taken: a == b or unordered. */
#define AI_X87_EQ_OR_UNORD(a, b)   (!((a) < (b) || (a) > (b)))

/* qmemcpy (decompiler intrinsic) == memcpy */
#define qmemcpy(d, s, n) memcpy((d), (s), (n))

/*
 * decompiler word/byte lvalue helpers, used by aiMovement_pursuit.c. Any Win32
 * SDK rvalue forms are replaced by the lvalue reinterpretation.
 */
#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)   (*((uint16_t *)&(x)))
#ifdef HIWORD
#undef HIWORD
#endif
#define HIWORD(x)   (*((uint16_t *)&(x) + 1))
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#ifdef LODWORD
#undef LODWORD
#endif
#define LODWORD(x)  (*((uint32_t *)&(x)))
#define BYTE1(x)    (*((uint8_t *)&(x) + 1))
#define BYTE2(x)    (*((uint8_t *)&(x) + 2))
#define BYTE3(x)    (*((uint8_t *)&(x) + 3))
#define SLOBYTE(x)  (*((int8_t *)&(x)))
#define SBYTE1(x)   (*((int8_t *)&(x) + 1))
#define SLOWORD(x)  (*((int16_t *)&(x)))
#define SLODWORD(x) (*((int32_t *)&(x)))

/* ================================================================== */
/*  Cross-module struct mirrors (layout of the original; not owned)    */
/* ================================================================== */

/** @brief Heightmap / sphere ray query result (40 bytes). Original: world_query_result. */
struct world_query_result
{
    math_vec3 position;    /* +0x00 */
    math_vec3 normal;      /* +0x0C */
    float    fraction;     /* +0x18 */
    float    distance;     /* +0x1C */
    float    targetVolume; /* +0x20 */
    const char *hitPartRecord;     /* +0x24 */
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, normal) == 0x0C, "world_query_result.normal at +0x0C");
_Static_assert(offsetof(struct world_query_result, fraction) == 0x18, "world_query_result.fraction at +0x18");
_Static_assert(offsetof(struct world_query_result, distance) == 0x1C, "world_query_result.distance at +0x1C");

/** @brief Camera state, leading fields (aiMovement reads flagWord and mode).
 *         Original: camera_state (248 bytes). */
struct camera_state
{
    uint16_t flagWord;  /* +0x00 */
    uint16_t type;      /* +0x02 */
    uint16_t subtype;   /* +0x04 */
    uint16_t pad06;     /* +0x06 */
    int      mode;      /* +0x08 */
    uint8_t  _tail[236]; /* +0x0C, rest of the record */
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");
_Static_assert(offsetof(struct camera_state, mode) == 0x08, "camera_state.mode at +0x08");

/** @brief Split-screen viewport state, leading fields (aiMovement reads activeCamera).
 *         Original: viewport_state (300 bytes). */
struct viewport_state
{
    uint8_t  activeFlag;               /* +0x00 */
    uint8_t  pad01[3];                 /* +0x01 */
    struct camera_state *activeCamera; /* +0x04 */
    uint8_t  _tail[292];               /* +0x08, rest of the record */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera at +0x04");

/* ================================================================== */
/*  Message payloads built by aiMovement                               */
/* ================================================================== */

/**
 * @brief MSG_EVENT_COLLISION_SHOVE payload (4 bytes): the sender's message id;
 *        the receiver sets handled. Original: message_shove_payload.
 */
struct message_shove_payload
{
    uint16_t senderMsgId; /* +0x00 */
    uint8_t  handled;     /* +0x02 */
    uint8_t  _pad3;       /* +0x03 */
};
_Static_assert(sizeof(struct message_shove_payload) == 4, "message_shove_payload must be 4 bytes");
_Static_assert(offsetof(struct message_shove_payload, handled) == 0x02, "message_shove_payload.handled at +0x02");

/**
 * @brief MSG_EVENT_COMMAND (event 9) payload sent by the spline
 *        follow to the craft's own message handler: six dwords and a tag.
 *        Original: aiMovement_spline_event_ping (28 bytes).
 *
 * The meaning of the slots depends on the tag: 0 = node opcode 0x1A
 * (slot0..5 = node params), 1 = path-switch request (slot0 delay float,
 * slot1 counter threshold, slot2 bytes {counterIdx, flagIdx, flagValue}),
 * 2 = new speed (slot0 float), 3 = path-switch gate passed (tag only),
 * 4 = node opcode 0x20 (slot0, slot1), 6 = roam-zone obstacle contact
 * (slot0 = 0xFFFFFFFF). Only the slots of the tag are written.
 */
struct aiMovement_spline_event_ping
{
    int32_t slot0;   /* +0x00 */
    int32_t slot1;   /* +0x04 */
    int32_t slot2;   /* +0x08 */
    int32_t slot3;   /* +0x0C */
    int32_t slot4;   /* +0x10 */
    int32_t slot5;   /* +0x14 */
    uint8_t tag;     /* +0x18 */
    uint8_t _pad[3]; /* +0x19 */
};
_Static_assert(sizeof(struct aiMovement_spline_event_ping) == 28, "aiMovement_spline_event_ping must be 28 bytes");
_Static_assert(offsetof(struct aiMovement_spline_event_ping, tag) == 0x18, "aiMovement_spline_event_ping.tag at +0x18");

/**
 * @brief Event 9 tag 7 payload staged by spline node opcode 0x4E and sent at
 *        the end of the spline tick: a pointer into the node record (as int)
 *        and the tag. Same layout as aiMovement_spline_event_ping.
 *        Original: aiMovement_spline_allegiance_ping (28 bytes).
 */
struct aiMovement_spline_allegiance_ping
{
    int32_t splineDataPtr; /* +0x00, node + params[0] */
    uint8_t _gap[20];      /* +0x04 */
    uint8_t tag;           /* +0x18, 7 */
    uint8_t _pad[3];       /* +0x19 */
};
_Static_assert(sizeof(struct aiMovement_spline_allegiance_ping) == 28, "aiMovement_spline_allegiance_ping must be 28 bytes");
_Static_assert(offsetof(struct aiMovement_spline_allegiance_ping, tag) == 0x18, "aiMovement_spline_allegiance_ping.tag at +0x18");

/* ================================================================== */
/*  aiMovement-owned data (defined in aiMovement_globals.c)            */
/* ================================================================== */

/* ai_movement.c assert strings (ASCII log/assert messages; do not rename) */
extern char AI_MOVEMENT_C_5E8150[];
extern char AI_MOVEMENT_C_5E8194[];
extern char AI_MOVEMENT_C_5E81F4[];
extern char AI_MOVEMENT_C_5E8278[];
extern char AI_MOVEMENT_C_5E82F8[];
extern char AI_MOVEMENT_C_5E8370[];
extern char AI_MOVEMENT_C_5E83DC[];
extern char AI_MOVEMENT_C_5E8448[];
extern char AI_MOVEMENT_C_5E84A0[];
extern char AI_MOVEMENT_C_5E84E8[];
extern char AI_MOVEMENT_C_5E8550[];
extern char AI_MOVEMENT_C_5E8598[];
extern char AI_MOVEMENT_C_5E85E0[];
extern char AI_MOVEMENT_C_5E8628[];
extern char AI_MOVEMENT_C_5E8670[];
extern char AI_MOVEMENT_C_5E86AC[];
extern char AI_MOVEMENT_C_5E86F0[];
extern char MAXVARIANCE_GTEQ_ZERO_5E8180[];
extern char TURNLIMIT_GTEQ_ZERO_AND_TURNLIMIT_LTEQ_360_5E81C4[];
extern char L3DSP_ENDREACHED_MODCOUNT_GT_ZERO_AND_L3DSP_ENDREACHED_MODCOUNT_LTEQ_MAX_GAME_COUNTERS_5E8224[];
extern char L3DSP_ENDREACHED_SETFLAG_GT_ZERO_AND_L3DSP_ENDREACHED_SETFLAG_LTEQ_MAX_GAME_FLAGS_5E82A8[];
extern char L3DSP_ENDREACHED_SETFLAG_TO_EQ_ZERO_OR_L3DSP_ENDREACHED_SETFLAG_TO_EQ_ONE_5E8328[];
extern char LINK_SP_EVENTIDX_OBJECTCATEGORY_EQ_L3D_CAT_TYPE_SPHERE_5E83A0[];
extern char CHOICE_OPT1_GTEQ_ZERO_AND_CHOICE_OPT1_LTEQ_LAST_GAME_SYSTEM_FLAG_5E840C[];
extern char CHOICE_OPT2_EQ_ZERO_OR_CHOICE_OPT2_EQ_ONE_5E8478[];
extern char SPLINE_NEXT_NEQ_NULL_5E84D0[];
extern char CHOICE_OPT1_GTEQ_ZERO_AND_CHOICE_OPT1_LTEQ_MAX_GAME_COUNTERS_5E8518[];
extern char SPLINE_NEXT_NEQ_NULL_5E8580[];
extern char SPLINE_NEXT_NEQ_NULL_5E85C8[];
extern char SPLINE_NEXT_NEQ_NULL_5E8610[];
extern char SPLINE_NEXT_NEQ_NULL_5E8658[];
extern char FLAG_GTEQ_ZERO_5E86A0[];
extern char NUPF_TIME_GT_ZERO_5E86DC[];
extern char NUPF_TIME_GT_ZERO_5E8720[];

/** Event 9 tag 7 payload, written by node opcode 0x4E (aiMovement_HandleSplineEvent_406104). */
extern struct aiMovement_spline_allegiance_ping aiMovement_SplineAllegiancePing_645A18;

/* ================================================================== */
/*  Cross-module data globals (resolved at the final EXE link)         */
/* ================================================================== */

/* mission: game counters and game-system flags, index 1..128 */
extern int     mission_Counters_70525C[129];
extern uint8_t mission_GameSystemFlags_70547F[129];

/* camera: heightmap query context (its address is passed to the world queries) */
extern void *camera_QueryHeightAndNormalContext_7064A4;

/* l3d: the loaded level */
extern struct l3d_LevelData *l3d_LevelData_704040;

/* viewport */
extern struct viewport_state viewport_States_705000[1];

/* ================================================================== */
/*  Callees in other modules (resolved at the final EXE link)          */
/* ================================================================== */

/* mathUtility (spline samplers) */
#include "mathUtility/mathUtility.h"

/* world / viewport */
float      __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, struct world_query_result *result);
float      __cdecl world_QueryHeightAndNormalSmooth_4C8FB1(float worldX, float worldZ, void *ctx, struct world_query_result *result);
math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex);
math_pose *__cdecl world_GetCraftXform_4D9D43(int craftIndex);
uint16_t   __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* weapons */
uint16_t __cdecl weapons_FindFirstTargetHit_4C3B73(const math_pose *sourcePos, uint16_t selfId, float maxDistance, uint16_t alsoSkipId, uint16_t targetCategory, struct world_query_result *outResult);

#ifdef __cplusplus
}
#endif
