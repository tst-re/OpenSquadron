#pragma once

/**
 * @file nonDestructibles_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        nonDestructibles.lib translation unit.
 *
 * nonDestructibles.lib is the static world-prop / obstacle entity: an
 * out-of-range watchdog, an sfxHolger glow anchor, the type 0x4F
 * proton-torpedo deathFx game event and the type 0x33 one-shot voice cue. It owns the per-spawn
 * nondestr_state on message_object::vars.
 *
 * It uses math.lib via math's public headers + a ProjectReference. Every other
 * callee -- object, message, l3d, snd, sfxHolger/sfxJens, worldObjects, speech,
 * viewport -- is declared @c extern here and resolves at the final EXE link.
 *
 * Original source file: NonDestructibles.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#include "math/types.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "hal/types.h"
#include "sfxHolger/sfxHolger_types.h"
#include "math/matrix.h"
#include "math/misc.h"

#include <assert.h>

#include "nonDestructibles/nonDestructibles.h"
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
/*  decompiler pseudocode byte lvalue shims (#undef then redefine)           */
/* ================================================================== */

#undef LOBYTE
#undef HIBYTE
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#define HIBYTE(x)   (*((uint8_t *)&(x) + 1))

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_TICK     0x3u
#define MSG_EVENT_RENDER   0x4u
#define MSG_EVENT_HIT      0x5u

/** @brief speech_cue: "it must be ray shielded" line. */
#define CUE_IT_MUST_BE_RAY_SHIELDED_347 0x15B
#include "speech/speech.h"   /* SPEECH_FLAG_IDLE_ONLY, speech_PlayConditional_48B44B */

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct raytest_shape_entry;

/** @brief 3D positional audio source (opaque mirror, 68 B). Original: snd_3dSource. */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");

/** @brief Opaque HAL render-scene view (passed through to sfxHolger). Original: hal_scene_view. */
struct hal_scene_view;

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

struct world_query_result;

/**
 * @brief Non-destructible level-node definition. Original: nondestr_def.
 *
 * The 116-byte fixed part (header, field_6C, buttonGateBool) is common to
 * every registered type; deathFx is present (140 B record) only for the
 * type 0x4F exhaust-port target, the only reader of it.
 */
struct nondestr_def
{
    struct l3d_object_def_header header;     /* +0x00 */
    int      field_6C;                       /* +0x6C */
    uint32_t buttonGateBool;                 /* +0x70 */
    struct worldObjects_game_event deathFx;  /* +0x74 */
};
_Static_assert(sizeof(struct nondestr_def) == 140, "nondestr_def must be 140 bytes");
_Static_assert(offsetof(struct nondestr_def, buttonGateBool) == 0x70, "nondestr_def.buttonGateBool at +0x70");
_Static_assert(offsetof(struct nondestr_def, deathFx) == 0x74, "nondestr_def.deathFx at +0x74");

/**
 * @brief Per-instance runtime state (120 B). Original: nondestr_state.
 *
 * Unlike the other entity states this one stores the instance pointer
 * FIRST and the pose after it, so it does not start with object_vars_hdr.
 */
struct nondestr_state
{
    struct object_simple_instance *inst;     /* +0x00 */
    math_pose pose;                          /* +0x04 */
    struct nondestr_def *def;                /* +0x34 */
    float    scaledBoundRadius;              /* +0x38 */
    uint8_t  watchdogCounter;                /* +0x3C */
    int8_t   triggerFired;                   /* +0x3D */
    int8_t   categoryMarker;                 /* +0x3E */
    int8_t   visibleLastFrame;               /* +0x3F */
    struct sfxHolger_glow_anim animSub;      /* +0x40 */
};
_Static_assert(sizeof(struct nondestr_state) == 120, "nondestr_state must be 120 bytes");
_Static_assert(offsetof(struct nondestr_state, pose) == 0x04, "nondestr_state.pose at +0x04");
_Static_assert(offsetof(struct nondestr_state, def) == 0x34, "nondestr_state.def at +0x34");
_Static_assert(offsetof(struct nondestr_state, watchdogCounter) == 0x3C, "nondestr_state.watchdogCounter at +0x3C");
_Static_assert(offsetof(struct nondestr_state, animSub) == 0x40, "nondestr_state.animSub at +0x40");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];

/* nonDestructibles-owned rodata (nonDestructibles_globals.c). */
extern char NON_DESTRUCTABLES_C_5FE594[];
extern char OBSTACLE_INST_NEQ_NULL_5FE5D0[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* l3d / viewport */
void __cdecl l3d_InsertObjectIntoGrid_4CA9D0(void *object, math_vec3 *position);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* snd -- single-pointer callee handled via __fastcall (ABI-identical). */
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);

/* sfxHolger / sfxJens / worldObjects / speech */
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst);
struct game_mission_render_payload;
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub);
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt);
void __cdecl sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                               struct object_instance_hdr *inst,
                                               struct game_mission_render_payload *renderCtx);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

#ifdef __cplusplus
}
#endif
