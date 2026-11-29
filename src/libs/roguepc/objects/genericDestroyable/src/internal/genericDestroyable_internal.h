#pragma once

/**
 * @file genericDestroyable_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        genericDestroyable.lib translation unit.
 *
 * genericDestroyable.lib is the generic destroyable-prop level entity
 * (buildings, fuel tanks): a per-craft HP slot, hit / death sound + particle
 * FX, an sfxHolger glow anchor, cutscene pre-destroy handling, and a
 * destroyed-variant model swap. It owns the per-spawn gdest_state on
 * message_object::vars.
 *
 * It uses math.lib via math's public headers + a ProjectReference. Every other
 * callee -- object, message, l3d, snd, shadows, explosions, weapons,
 * sfxImpact/sfxJens/sfxHolger, camera, world, cutscene, viewport, worldObjects,
 * ai -- is declared @c extern here and resolves at the final EXE link.
 *
 * Original source file: GenericDestroyable.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "object/entity.h"
#include "object/object_types.h"
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "hal/types.h"
#include "sfxHolger/sfxHolger_types.h"
#include "ai/ai.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/misc.h"

#include "genericDestroyable/genericDestroyable.h"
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
/*  decompiler pseudocode byte/word lvalue shims (#undef then redefine)      */
/* ================================================================== */

#undef LOBYTE
#undef HIBYTE
#undef LOWORD
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#define HIBYTE(x)   (*((uint8_t *)&(x) + 1))
#define LOWORD(x)   (*((uint16_t *)&(x)))

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT              0x1u
#define MSG_EVENT_DESTROY           0x2u
#define MSG_EVENT_TICK              0x3u
#define MSG_EVENT_RENDER            0x4u
#define MSG_EVENT_HIT               0x5u
#define MSG_EVENT_COMMAND 0x9u
#define MSG_EVENT_QUERY_HP          0xBu

/** @brief sfxImpact_shock_ring_type: fire-sphere ring. */
#define SHOCK_RING_SPHERE_FIRE 0x2

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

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

/**
 * @brief Hit / terrain query record that damage_event::impactOrigin points
 *        at (0x28 bytes). Original: world_query_result.
 */
struct world_query_result
{
    math_vec3 position;      /* +0x00 hit position         */
    math_vec3 normal;        /* +0x0C hit surface normal   */
    float     fraction;      /* +0x18 hit fraction of ray  */
    float     distance;      /* +0x1C hit distance         */
    float     targetVolume;  /* +0x20                      */
    const char *      hitPartRecord;      /* +0x24                      */
};
_Static_assert(sizeof(struct world_query_result) == 0x28, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, targetVolume) == 0x20, "world_query_result.targetVolume @ +0x20");
_Static_assert(offsetof(struct world_query_result, hitPartRecord) == 0x24, "world_query_result.hitPartRecord @ +0x24");

/**
 * @brief Generic-destroyable level-node definition (168 B). Original: gdest_def.
 *
 * base.hitPoints is declared unsigned in the shared ai_object_def but this
 * module reads and compares it as a signed int, indexed by
 * game_DifficultyIndex_705508 (always 0 on PC).
 */
struct gdest_def
{
    struct ai_object_def base;            /* +0x00 header, hitPoints @6C, deathFx @70 */
    int      allegiance;                  /* +0x88 */
    int      participatesInRenderGroup;   /* +0x8C */
    int      destroyedPropTypeCode;       /* +0x90 */
    math_vec3 destroyedScaleOverride;     /* +0x94 */
    int      suppressDamageWhenTargeted;  /* +0xA0 */
    int      useAltHitGroup;              /* +0xA4 */
};
_Static_assert(sizeof(struct gdest_def) == 168, "gdest_def must be 168 bytes");
_Static_assert(offsetof(struct gdest_def, allegiance) == 0x88, "gdest_def.allegiance at +0x88");
_Static_assert(offsetof(struct gdest_def, destroyedPropTypeCode) == 0x90, "gdest_def.destroyedPropTypeCode at +0x90");
_Static_assert(offsetof(struct gdest_def, destroyedScaleOverride) == 0x94, "gdest_def.destroyedScaleOverride at +0x94");
_Static_assert(offsetof(struct gdest_def, suppressDamageWhenTargeted) == 0xA0, "gdest_def.suppressDamageWhenTargeted at +0xA0");
_Static_assert(offsetof(struct gdest_def, useAltHitGroup) == 0xA4, "gdest_def.useAltHitGroup at +0xA4");

/** @brief Per-instance runtime state (128 B). Original: gdest_state. */
struct gdest_state
{
    struct object_vars_hdr base;     /* +0x00 pose @0, inst @0x30 */
    struct gdest_def *def;           /* +0x34 */
    float    scaledBoundRadius;      /* +0x38 */
    uint16_t ctrlMsgIds[4];          /* +0x3C __int16 in the decompiler data; compared zero-extended against the 0xFFFF sentinel */
    uint8_t  watchdogCounter;        /* +0x44 */
    uint8_t  selfDestroyedFlag;      /* +0x45 */
    uint8_t  visibleLastFrame;       /* +0x46 */
    int8_t   _pad_47;                /* +0x47 */
    struct sfxHolger_glow_anim glowAnim; /* +0x48 */
};
_Static_assert(sizeof(struct gdest_state) == 128, "gdest_state must be 128 bytes");
_Static_assert(offsetof(struct gdest_state, def) == 0x34, "gdest_state.def at +0x34");
_Static_assert(offsetof(struct gdest_state, ctrlMsgIds) == 0x3C, "gdest_state.ctrlMsgIds at +0x3C");
_Static_assert(offsetof(struct gdest_state, watchdogCounter) == 0x44, "gdest_state.watchdogCounter at +0x44");
_Static_assert(offsetof(struct gdest_state, glowAnim) == 0x48, "gdest_state.glowAnim at +0x48");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern uint8_t  game_CutsceneActive_7041CF;
extern int      game_DifficultyIndex_705508;
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern int      mission_PauseFlag_704D28;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* genericDestroyable-owned rodata (genericDestroyable_globals.c). */
extern char GENERIC_DESTROYABLE_C_5FDF24[60];
extern char GENERIC_INST_NEQ_NULL_5FDF60[22];
extern const char BLD_A_DST_5FDF78[];
extern const char BLD_B_DST_5FDF84[];
extern const char BLD_C_DST_5FDF90[];
extern const char FUELTNK_DST_5FDF9C[];
extern char GENERIC_DESTROYABLE_C_5FDFA8[60];
extern char GENERIC_INST_NEQ_NULL_5FDFE4[22];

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
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);


/* l3d / world / viewport */
void __cdecl l3d_InsertObjectIntoGrid_4CA9D0(void *object, math_vec3 *position);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, void *result);
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* cutscene: cutscene/cutscene.h */
#include "cutscene/cutscene.h"

/* snd -- single-pointer callees handled via __fastcall (ABI-identical). */
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);

/* explosions / worldObjects */
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

/* sfxHolger (glow anchor) */
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst);
struct game_mission_render_payload;
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub);
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt);
void __cdecl sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                               struct object_instance_hdr *inst,
                                               struct game_mission_render_payload *renderCtx);

/* sfxImpact / sfxJens / camera */
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRing_47F9B6(int typeFlags, const math_pose *xform, void *colorWord,
                                                 float baseScale, float peakScale, float lifetime);
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
void __cdecl sfxJens_GetTargetBoundsAtMessage_4842B8(uint16_t targetMsgId, math_vec3 *outExtents,
                                                     math_vec3 *outCenterLocal);
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance);
void __cdecl sfxJens_SpawnIonImpact_4844CE(math_vec3 *origin, int16_t targetMsgId, float intensity, char spawnTrail);
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float spawnRateMul, float gravity);
void __cdecl sfxJens_BuildCameraAlignedRandomVec_484BE7(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                        int randRangeDeg, int baseAngleDeg, char horizontalMode);
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);

#ifdef __cplusplus
}
#endif
