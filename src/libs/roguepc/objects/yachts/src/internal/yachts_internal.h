#pragma once

/**
 * @file yachts_internal.h
 * @brief Module-private state, the yacht definition / state records,
 *        external-callee declarations, and decompiler pseudocode compatibility
 *        shims for the yachts.lib translation unit.
 *
 * yachts.lib is the AI-driven Imperial yacht NPC driver (world-object type
 * 0x21): it owns the message-object dispatcher (INIT/DESTROY/TICK/RENDER/
 * HIT/COLLISION-SHOVE/EVENT7/COMMAND), the AI attach-init callback
 * (ion-shield seeding + wobble-jitter rates), four fixed-parameter 3D SFX
 * cue wrappers (death / shield-hit / ion-hit / shield-break), the engine-loop
 * audio starter, and the stall-state wobble integrator.
 *
 * It uses math.lib (build-from-compact-scaled, rotation-axes-from-angles,
 * scale/rotate/translate matrix, quat-from-axis-index, quat multiply/rotate,
 * vec3 length) via math's public headers + a ProjectReference. Every other
 * callee -- object, message, aiSys, aiMovement, ai, sfxHolger, sfxImpact,
 * sfxJens, explosions, worldObjects, l3d, snd, mission, nop -- is declared
 * @c extern here or in its public header and resolves at the final EXE link.
 *
 * Original source file: Yachts.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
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
#include "sfxHolger/sfxHolger_types.h"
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
#include "message/message.h"
#include "message/message_events.h"
#include "l3d/l3d_defs.h"
#include "snd/snd_3d.h"

#include "yachts/yachts.h"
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
/*  Yacht level definition and per-instance state                     */
/* ================================================================== */

struct raytest_shape_entry;

/**
 * @brief Yacht level-node definition (204 B). Original: yacht_def.
 *
 * The prefix is the shared ai_spline_object_def (160 B). ionShield is
 * indexed by game_DifficultyIndex_705508 (always 0 on PC); the ion-shield
 * break writes 0 back into it for level-placed yachts.
 */
struct yacht_def
{
    struct ai_spline_object_def base;                /* +0x00 */
    unsigned int completeRollOnSpawn;                /* +0xA0 */
    int          faction;                            /* +0xA4 */
    unsigned int joinsCraftGroup;                    /* +0xA8 */
    unsigned int ionTreatedAsDamage;                 /* +0xAC */
    struct worldObjects_game_event ionShieldBreakFx; /* +0xB0 */
    int          ionShield[1];                       /* +0xC8 */
};
_Static_assert(sizeof(struct yacht_def) == 204, "yacht_def must be 204 bytes");
_Static_assert(offsetof(struct yacht_def, completeRollOnSpawn) == 0xA0, "yacht_def.completeRollOnSpawn offset");
_Static_assert(offsetof(struct yacht_def, faction) == 0xA4, "yacht_def.faction offset");
_Static_assert(offsetof(struct yacht_def, joinsCraftGroup) == 0xA8, "yacht_def.joinsCraftGroup offset");
_Static_assert(offsetof(struct yacht_def, ionTreatedAsDamage) == 0xAC, "yacht_def.ionTreatedAsDamage offset");
_Static_assert(offsetof(struct yacht_def, ionShieldBreakFx) == 0xB0, "yacht_def.ionShieldBreakFx offset");
_Static_assert(offsetof(struct yacht_def, ionShield) == 0xC8, "yacht_def.ionShield offset");

/** @brief INIT payload variant (flagWord & 0x20). Original: yacht_init_args. */
struct yacht_init_args
{
    const char *spawnName;
    void       *appearObj;          /* l3d_object; byte +2 is the low byte of its kind */
    math_vec3  *spawnPos;
    struct yacht_def *l3dCloneParam;
};
_Static_assert(sizeof(struct yacht_init_args) == 16, "yacht_init_args must be 16 bytes");

/** @brief Yacht per-instance state (260 B). Original: yacht_object_vars. */
struct yacht_object_vars
{
    struct object_vars_hdr base;     /* pose @0, inst @0x30 */
    struct yacht_def *def;
    struct aiSys_AiVars *aiHandle;
    float    scaledBoundRadius;
    uint16_t ctrlMsgIds[4];          /* group node ids; 0xFFFF = not joined */
    unsigned int unused48;           /* only written (0) at INIT */
    int      offCameraTicks;
    int      ionShieldMax;
    int      ionShield;
    float    wobblePhaseY;
    float    wobblePhaseZ;
    float    wobbleRateA;
    float    wobbleRateB_dead;       /* seeded at attach, never read */
    float    wobbleAmpRamp;
    math_vec3 savedAxisX;
    math_vec3 savedAxisY;
    struct snd_3dSource loopSource;
    uint8_t  engineLoopActive;
    uint8_t  stateMachine;           /* 1 spline follow, 2 stall wobble, 3 dying */
    char     padCA[2];
    struct sfxHolger_glow_anim glowAnim;
};
_Static_assert(sizeof(struct yacht_object_vars) == 260, "yacht_object_vars must be 260 bytes");
_Static_assert(offsetof(struct yacht_object_vars, def) == 0x34, "yacht_object_vars.def offset");
_Static_assert(offsetof(struct yacht_object_vars, aiHandle) == 0x38, "yacht_object_vars.aiHandle offset");
_Static_assert(offsetof(struct yacht_object_vars, scaledBoundRadius) == 0x3C, "yacht_object_vars.scaledBoundRadius offset");
_Static_assert(offsetof(struct yacht_object_vars, ctrlMsgIds) == 0x40, "yacht_object_vars.ctrlMsgIds offset");
_Static_assert(offsetof(struct yacht_object_vars, unused48) == 0x48, "yacht_object_vars.unused48 offset");
_Static_assert(offsetof(struct yacht_object_vars, offCameraTicks) == 0x4C, "yacht_object_vars.offCameraTicks offset");
_Static_assert(offsetof(struct yacht_object_vars, ionShieldMax) == 0x50, "yacht_object_vars.ionShieldMax offset");
_Static_assert(offsetof(struct yacht_object_vars, ionShield) == 0x54, "yacht_object_vars.ionShield offset");
_Static_assert(offsetof(struct yacht_object_vars, wobblePhaseY) == 0x58, "yacht_object_vars.wobblePhaseY offset");
_Static_assert(offsetof(struct yacht_object_vars, wobbleRateA) == 0x60, "yacht_object_vars.wobbleRateA offset");
_Static_assert(offsetof(struct yacht_object_vars, wobbleAmpRamp) == 0x68, "yacht_object_vars.wobbleAmpRamp offset");
_Static_assert(offsetof(struct yacht_object_vars, savedAxisX) == 0x6C, "yacht_object_vars.savedAxisX offset");
_Static_assert(offsetof(struct yacht_object_vars, loopSource) == 0x84, "yacht_object_vars.loopSource offset");
_Static_assert(offsetof(struct yacht_object_vars, engineLoopActive) == 0xC8, "yacht_object_vars.engineLoopActive offset");
_Static_assert(offsetof(struct yacht_object_vars, stateMachine) == 0xC9, "yacht_object_vars.stateMachine offset");
_Static_assert(offsetof(struct yacht_object_vars, glowAnim) == 0xCC, "yacht_object_vars.glowAnim offset");

/* ================================================================== */
/*  yachts-owned data globals (yachts_globals.c)                      */
/* ================================================================== */

/** @brief INIT-mode-B spline start-node marker literal. Original: asc_601A08. */
extern const char yachts_SplineStartMarker_601A08[2];

/* yachts-owned string / rodata constants (yachts_globals.c). */
extern char YACHTS_C_6019CC[];
extern char OBJ_DATA_6019FC[];
extern char YACHTS_C_601A0C[];
extern char YACHT_INST_NEQ_NULL_601A3C[];
extern char YACHTS_C_601A50[];
extern char SPLINE_NEQ_NULL_601A80[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      game_DifficultyIndex_705508;
extern uint8_t  game_CutsceneActive_7041CF;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int align);

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);

/* ai forward declarations */
struct message_object;
struct ai_event7_relay_payload;

/* l3d (l3d_FindBoxByName_4CBA48 comes from l3d/l3d.h) */
int  __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
int  __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(math_vec3 *worldPos);

/* sfxHolger */
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst);
struct game_mission_render_payload;
/* The binary pushes a second argument (the instance) that the callee ignores. */
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub);
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt);
void __cdecl sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                               struct object_instance_hdr *inst,
                                               struct game_mission_render_payload *renderCtx);

/* sfxImpact */
void     __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                     int pitchRangeDeg, int basePitchDeg, int yawDeg);
void     __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingOrientedTiny_47FF7D(math_vec3 *origin, math_vec3 *upAxis, void *colorWord,
                                                             float peakScale, float lifetime);

/* sfxJens */
void  __cdecl sfxJens_SpawnIonImpact_4844CE(math_vec3 *origin, int16_t targetMsgId, float intensity, char spawnTrail);
void  __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *projectileData);
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance);

/* explosions */
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);
void __cdecl explosions_SpawnIonFlashSmall_4C3068(const math_vec3 *origin, float scale);

/* worldObjects */
void __cdecl worldObjects_ApplyGameEvent_4C1717(int flagId, unsigned int flagValue, int counterAId,
                                                int counterADelta, int counterBId, int counterBDelta);

/* snd: snd_PlayOneShot3D_58A6E3 / snd_StartLoopSource3D_58AD55 / snd_Update3DSource_58A620 /
 * snd_StopSource_58ADA8 come from snd/snd_3d.h. */

/* mission / nop */
void __cdecl nop_NonArcadeHook_48AEEF(void);

#ifdef __cplusplus
}
#endif
