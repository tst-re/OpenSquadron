#pragma once

/**
 * @file sfxImpact_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        sfxImpact.lib translation unit.
 *
 * sfxImpact.lib spawns craft-downstream impact FX (debris chunks, shock rings,
 * impact trails). It is a LOW-ish module that uses math.lib heavily (matrix /
 * quaternion / vector helpers, pulled in via math's public headers + a
 * ProjectReference). Every other callee -- craft (MUTUAL: craft calls
 * sfxImpact, so no reverse ProjectReference), explosions, particle, camera,
 * world, object, game, message, and the unported shock/sfxJens/sfxHolger
 * neighbours -- is declared @c extern here and resolves at the final EXE link.
 *
 * None of this is part of the public API; keep it out of include/sfxImpact/.
 *
 * Original source file: sfxImpact.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/vec.h"
#include "math/misc.h"
#include "sfxImpact/sfxImpact.h"
#include "camera/camera_types.h"   /* object_* instances, world_query_result (canonical) */
#include "particle/particle.h"       /* particle_emitter_init, message_object, hal_color_rgba (canonical) */

#ifdef __cplusplus
extern "C" {
#endif

#define qmemcpy                 memcpy


/* ================================================================== */
/*  Message-event enum constants (only the ones referenced)           */
/* ================================================================== */

#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_TICK     0x3u
#define MSG_EVENT_RENDER   0x4u

/** @brief message_NewObject flag-words (must match message.h enum message_FlagWord). */
#define MSG_OMEM_SMALL     0x1
#define MSG_OMEM_SKIP      0x4

/** @brief game_level_id: LucasArts logo level (shock lo-FX gate bypass). */
#define GAME_LV_LEC_LOGO   0x13

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */


/* ================================================================== */
/*  sfxImpact-owned init-payload + vars structs                       */
/* ================================================================== */

/** @brief Debris-chunk spawn payload. Original: sfxImpact_debris_init_args (struct 1143). */
struct sfxImpact_debris_init_args
{
    math_vec3 *origin;
    math_vec3 *velocity;
    float lifetime;
    float spawnRate;
    float chunkScale;
};
_Static_assert(sizeof(struct sfxImpact_debris_init_args) == 20, "sfxImpact_debris_init_args must be 20 bytes");

/** @brief Shock-ring spawn payload. Original: sfxImpact_shock_ring_init_args (struct 1144). */
struct sfxImpact_shock_ring_init_args
{
    const math_pose *xform;
    const struct hal_color_rgba *color;
    enum sfxImpact_shock_ring_type typeFlags;
    float baseScale;
    float peakScale;
    float lifetime;
};
_Static_assert(sizeof(struct sfxImpact_shock_ring_init_args) == 24, "sfxImpact_shock_ring_init_args must be 24 bytes");

/**
 * @brief Debris-chunk runtime state (message_object::vars). Original:
 *        sfxImpact_debris_vars (struct 1146). The leading xform doubles as a
 *        math_matrix4x3 for math_MatrixOrthonormalize_46F4C8.
 */
struct sfxImpact_debris_vars
{
    math_pose xform;        /* +0x00 (48 B; first 12 floats = orthonorm target) */
    struct object_simple_instance *meshInstance; /* +0x30 */
    math_vec3 tumbleAxis;            /* +0x34 */
    float tumbleRateDeg;             /* +0x40 */
    float bounceAccum;               /* +0x44 */
    float bounceRestitution;         /* +0x48 */
    float gravityY;                  /* +0x4C */
    float drag;                      /* +0x50 */
    float age;                       /* +0x54 */
    float meshScale;                 /* +0x58 */
    uint16_t emitterId;              /* +0x5C */
    char  pad94[2];
};
_Static_assert(sizeof(struct sfxImpact_debris_vars) == 96, "sfxImpact_debris_vars must be 96 bytes");

/**
 * @brief Shock-ring runtime state (message_object::vars). Original:
 *        sfxImpact_shock_ring_vars (struct 1147).
 */
struct sfxImpact_shock_ring_vars
{
    struct object_simple_instance *instance; /* +0x00 */
    math_pose xform;                /* +0x04 (48 B) */
    struct hal_color_rgba color;             /* +0x34 */
    int   typeFlags;                         /* +0x38 enum sfxImpact_shock_ring_type */
    float baseScale;                         /* +0x3C */
    float peakScaleDelta;                    /* +0x40 */
    float age;                               /* +0x44 */
    float fadeRate;                          /* +0x48 */
    float spinRate;                          /* +0x4C */
    float spinAngle;                         /* +0x50 */
};
_Static_assert(sizeof(struct sfxImpact_shock_ring_vars) == 84, "sfxImpact_shock_ring_vars must be 84 bytes");

/* ================================================================== */
/*  Struct-size guards (binary layout parity)                         */
/* ================================================================== */

_Static_assert(sizeof(struct message_object) == 0x3C, "message_object must be 60 bytes (pool stride 0x2D00/192)");
_Static_assert(offsetof(struct message_object, Id) == 0x16, "message_object.Id @ +0x16");
_Static_assert(sizeof(struct particle_emitter_init) == 0x80, "particle_emitter_init must be 128 bytes");
_Static_assert(offsetof(struct particle_emitter_init, axisSide) == 0x2C, "particle_emitter_init.axisSide @ +0x2C");
_Static_assert(offsetof(struct particle_emitter_init, spawnDiscRadius) == 0x38, "particle_emitter_init.spawnDiscRadius @ +0x38");
_Static_assert(offsetof(struct particle_emitter_init, axisXSpreadDeg) == 0x3C, "particle_emitter_init.axisXSpreadDeg @ +0x3C");
_Static_assert(offsetof(struct particle_emitter_init, axisSideSpreadDeg) == 0x3E, "particle_emitter_init.axisSideSpreadDeg @ +0x3E");
_Static_assert(offsetof(struct particle_emitter_init, drag) == 0x54, "particle_emitter_init.drag @ +0x54");
_Static_assert(offsetof(struct particle_emitter_init, reserved58) == 0x58, "particle_emitter_init.reserved58 @ +0x58");
_Static_assert(offsetof(struct particle_emitter_init, reserved5C) == 0x5C, "particle_emitter_init.reserved5C @ +0x5C");
_Static_assert(offsetof(struct particle_emitter_init, childHandler) == 0x60, "particle_emitter_init.childHandler @ +0x60");
_Static_assert(offsetof(struct particle_emitter_init, spriteFrameRate) == 0x6E, "particle_emitter_init.spriteFrameRate @ +0x6E");
_Static_assert(offsetof(struct particle_emitter_init, particleCountdown) == 0x74, "particle_emitter_init.particleCountdown @ +0x74");
_Static_assert(offsetof(struct particle_emitter_init, halObjectFlags) == 0x78, "particle_emitter_init.halObjectFlags @ +0x78");
_Static_assert(offsetof(struct particle_emitter_init, flags) == 0x7C, "particle_emitter_init.flags @ +0x7C");
_Static_assert(offsetof(struct sfxImpact_debris_vars, meshInstance) == 0x30, "debris_vars.meshInstance @ +0x30");
_Static_assert(offsetof(struct sfxImpact_debris_vars, emitterId)    == 0x5C, "debris_vars.emitterId @ +0x5C");
_Static_assert(offsetof(struct sfxImpact_shock_ring_vars, color)    == 0x34, "shock_vars.color @ +0x34");
_Static_assert(offsetof(struct sfxImpact_shock_ring_vars, spinAngle) == 0x50, "shock_vars.spinAngle @ +0x50");

/* ================================================================== */
/*  Cross-module data globals (owning module unported; link-resolved) */
/* ================================================================== */

/* explosions.lib owns these material tables. */
extern uint16_t explosions_Explo2Mats_704120[32];
extern uint16_t explosions_IonMats_7040C0[16];

/* particle_ColorPalette_704CC8 (pointer to the part_pal table) comes from particle/particle.h. */

/* game.lib flags / level id. */
extern uint8_t game_LowFxMode_64AF0C;
extern int     game_levelId_704264;

/* camera.lib heightmap-query context. */
extern void *camera_QueryHeightAndNormalContext_7064A4;

/* message.lib group id table. */
extern uint16_t message_GroupIds_7071A0[32];

/* object.lib DEBRIS1 mesh resource-name constant. */
extern char DEBRIS1_5FACF8[];

/* sfxImpact.lib owned shock-model resource-name table (defined in
 * sfxImpact_globals.c). */
extern char *shockResourceNames_5FA808[4];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* message: prototypes come from message/message.h (via particle/particle.h). */

/* particle */
void     __cdecl particle_SetupForSpawn_474B52(struct particle_emitter_init *blob, math_pose *baseXform, int reserved);
uint16_t __cdecl particle_SpawnEmitter_473344(struct particle_emitter_init *initData);
void     __cdecl particle_BindTarget_473404(uint16_t emitterId, uint16_t targetId, math_vec3 *targetOffset, float velocityScale);

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
struct object_simple_instance *__cdecl object_LookupAndDeepCopy_470C63(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(void *camera, struct object_instance_hdr *header, math_vec3 *point, float radius);
void __cdecl object_RetintInstance_470E81(struct object_simple_instance *instance, const struct hal_color_rgba *tintRGBA);
void __cdecl object_RemapFaceMaterials_471DCC(struct hal_object *mesh, uint16_t matchMatIdx, uint16_t newMatIdx);

/* world */
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, struct world_query_result *result);
int   __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);

/* craft -- MUTUAL (craft calls sfxImpact); extern only, no ProjectReference. */
struct craft_state;
char __cdecl craft_FfProximityPing_414437(struct craft_state *cv, math_vec3 *origin, float strength, float radiusScale,
                                         float lifetime);

/* sfxJens -- GENUINELY UNPORTED; link-resolved. */
char __cdecl sfxJens_DispatchSurfaceImpact_4839D9(math_vec3 *origin, float *velocity, uint16_t sourceMsgId);

/* sfxHolger -- GENUINELY UNPORTED (shock/trail neighbour); link-resolved. */
int __cdecl sfxHolger_HandleTrailMsg_48003F(struct message_object *obj, enum message_event_type eventType, void *data);

#ifdef __cplusplus
}
#endif
