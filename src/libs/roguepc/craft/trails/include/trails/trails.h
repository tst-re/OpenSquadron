#pragma once

/**
 * @file trails.h
 * @brief Public API + owned types for trails.lib -- the craft-cluster
 *        contrail / engine-glow FX spawner.
 *
 * Original module: trails.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stddef.h>
#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct craft_state;                  /* defined in craft/craft.h */
struct hob_meshdef0;                 /* mirrored in trails_internal.h */

/** @brief HOB vertex (16-bit packed coords). Original: hob_vertex (struct 916). */
struct hob_vertex
{
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t tail;
};
_Static_assert(sizeof(struct hob_vertex) == 8, "hob_vertex must be 8 bytes");

/* ================================================================== */
/*  Owned enums / structs                                             */
/* ================================================================== */

/** @brief Trail emitter emission state. Original: trails_emit_state (enum 1128). */
enum trails_emit_state
{
    TRAILS_EMIT_IDLE    = 0x0,
    TRAILS_EMIT_ACTIVE  = 0x1,
    TRAILS_EMIT_STOPPED = 0x2,
};

/** @brief Trail FX mode latch. Original: trails_fx_mode (enum 1129). */
enum trails_fx_mode
{
    TRAILS_FX_OFF       = 0x0,
    TRAILS_FX_PRIMARY_A = 0x1,
    TRAILS_FX_PRIMARY_B = 0x2,
};

/** @brief Packed RGBA colour. Original: trails_rgba (struct 1125). */
struct trails_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct trails_rgba) == 4, "trails_rgba must be 4 bytes");

/** @brief Per-craftType glow-mesh deformation tuning (9 floats). Original: trails_glow_tuning (struct 1126). */
struct trails_glow_tuning
{
    float velMin;
    float velMax;
    float scaleAtVelMin;
    float scaleSpan;
    float accelBoost;
    float decelDrop;
    float growthRate;
    float decayRate;
    float velDeltaClamp;
};
_Static_assert(sizeof(struct trails_glow_tuning) == 36, "trails_glow_tuning must be 36 bytes");

/** @brief One trail-emitter table entry. Original: trail_emit_entry (struct 1124). */
struct trail_emit_entry
{
    const char *nodeName;
    uint8_t  spawnMode;
    uint8_t  flags;                  /* trail_emit_flag */
    uint8_t  pad06[2];
    float    lifetime;
    float    alpha;
};
_Static_assert(sizeof(struct trail_emit_entry) == 16, "trail_emit_entry must be 16 bytes");
_Static_assert(offsetof(struct trail_emit_entry, flags) == 5, "trail_emit_entry.flags");
_Static_assert(offsetof(struct trail_emit_entry, lifetime) == 8, "trail_emit_entry.lifetime");

/** @brief Trail emitter descriptor (count + entries table). Original: trail_emit_descriptor (struct 1121). */
struct trail_emit_descriptor
{
    uint8_t  count;
    uint8_t  pad01[3];
    struct trail_emit_entry *entries;
};
_Static_assert(sizeof(struct trail_emit_descriptor) == 8, "trail_emit_descriptor must be 8 bytes");

/** @brief Per-slot trail runtime state. Original: trails_slot (struct 1122). */
struct trails_slot
{
    struct craft_state *cv;
    struct trail_emit_descriptor *descriptor;
    int16_t *trailParticleRings[2];
    uint8_t  emitStateA;             /* trails_emit_state */
    uint8_t  emitStateB;             /* trails_emit_state */
    uint8_t  fxMode;                 /* trails_fx_mode */
    uint8_t  fxModePrev;             /* trails_fx_mode */
    float    fxTimer;
};
_Static_assert(sizeof(struct trails_slot) == 24, "trails_slot must be 24 bytes");
_Static_assert(offsetof(struct trails_slot, emitStateA) == 0x10, "trails_slot.emitStateA");
_Static_assert(offsetof(struct trails_slot, fxModePrev) == 0x13, "trails_slot.fxModePrev");
_Static_assert(offsetof(struct trails_slot, fxTimer) == 0x14, "trails_slot.fxTimer");

/** @brief Glow-mesh vertex tracking + deformation state. Original: trails_glow_state (struct 1123). */
struct trails_glow_state
{
    struct hob_meshdef0 **meshDefs[4];
    uint8_t  meshCount;
    uint8_t  entryCount;
    uint8_t  pad012[2];
    struct hob_vertex *vertexPtrs[4][4];
    struct hob_vertex vertexCoords[4][4];
    struct hob_vertex centroid[4];
    float    cachedVelMag;
    float    modeScale;
    uint8_t  pad0FC[4];
};
_Static_assert(sizeof(struct trails_glow_state) == 256, "trails_glow_state must be 256 bytes");
_Static_assert(offsetof(struct trails_glow_state, vertexPtrs) == 0x14, "trails_glow_state.vertexPtrs");
_Static_assert(offsetof(struct trails_glow_state, vertexCoords) == 0x54, "trails_glow_state.vertexCoords");
_Static_assert(offsetof(struct trails_glow_state, centroid) == 0xD4, "trails_glow_state.centroid");
_Static_assert(offsetof(struct trails_glow_state, cachedVelMag) == 0xF4, "trails_glow_state.cachedVelMag");

/* ================================================================== */
/*  Public API (12 functions)                                         */
/* ================================================================== */

/**
 * @brief Destroy every spawned trail particle of a slot; emitStateA = IDLE.
 * @param slot Trails slot index.
 * @details Both handle rings are walked; every handle other than 0xFFFF is destroyed with
 *          message_DestroyObject_46E051 and the cell reset to 0xFFFF.
 */
void __cdecl trails_FlushSpawnedFx_41E640(uint8_t slot);
/**
 * @brief Destroy every spawned trail particle of a slot; emitStateA = STOPPED.
 * @param slot Trails slot index.
 * @details Same teardown as trails_FlushSpawnedFx_41E640, but STOPPED is terminal for the primary state
 *          machine until trails_ResetSlot_41E852 or trails_BindDescriptor_41E8E7.
 */
void __cdecl trails_StopSpawnedFx_41E749(uint8_t slot);
/**
 * @brief Flush the particles, clear both emit states and the fxMode latch, re-cache velMag.
 * @param slot Trails slot index.
 */
void __cdecl trails_ResetSlot_41E852(uint8_t slot);
/**
 * @brief cachedVelMag = cv->velMag and modeScale = 1.0 (glow quads at rest size).
 * @param cv Craft state.
 *
 * Original: trails.c
 */
void __cdecl trails_CacheVelMag_41E8C9(struct craft_state *cv);
/**
 * @brief Bind a craft and its trail descriptor to a slot.
 * @param cv Craft state.
 * @param slot Trails slot index.
 * @param descriptor Trail emitter table (count + entries).
 * @details With descriptor->count > 0 two int16[count] handle rings are allocated with
 *          gsys_Malloc_5846F0 (asserts at lines 418 / 419 report and continue), filled with 0xFFFF, and
 *          the slot is reset. Always ends with trails_InitGlowMeshTracking_41EA5A(cv).
 *
 * Original: trails.c
 */
void __cdecl trails_BindDescriptor_41E8E7(struct craft_state *cv, uint8_t slot,
                                          struct trail_emit_descriptor *descriptor);
/**
 * @brief Find the craft's engine-glow meshes and record their quads.
 * @param cv Craft state.
 * @details X-wing: "glw_a" + "glw_b"; Y-wing, A-wing, V-wing, T-16: "glw_a"; other crafts: none. For
 *          every mesh the hob flag 0x8 is cleared and each face of its primitive block is recorded as
 *          one entry: vertexPtrs (live vertices), vertexCoords (8-byte rest copies) and centroid = (sum
 *          of the four) >> 2 per axis. Faces of all meshes share entryCount; the arrays hold 4 entries
 *          and the count is not checked. Ends with cachedVelMag = velMag, modeScale = 1.0.
 *
 * Original: trails.c
 */
void __cdecl trails_InitGlowMeshTracking_41EA5A(struct craft_state *cv);
/**
 * @brief Flush the particles and free both handle rings (count > 0 only).
 * @param slot Trails slot index.
 */
void __cdecl trails_FreeBuffers_41EE5A(uint8_t slot);
/* `mode` is byte-wide: 0041EEC1 `8A 4D 0C  mov cl, byte ptr [ebp+0Ch]` loads
 * the argument slot as a byte before storing it into the byte-wide fxMode
 * field, and the sibling getter trails_GetTrailFxMode_41EEE1 returns uint8_t. */
/**
 * @brief Set the fxMode latch and its countdown.
 * @param slot Trails slot index.
 * @param mode New fxMode (trails_fx_mode, byte).
 * @param timer Seconds until fxMode falls back to OFF; 0.0 = sticky.
 *
 * Original: trails.c
 */
void __cdecl trails_SetTrailFxParams_41EEB3(uint8_t slot, uint8_t mode, float timer);
/**
 * @brief fxModePrev of a slot (the mode the primary trails were spawned with; OFF when none).
 * @param slot Trails slot index.
 * @return trails_fx_mode byte.
 */
uint8_t __cdecl trails_GetTrailFxMode_41EEE1(uint8_t slot);
/**
 * @brief Current fxTimer of a slot in seconds.
 * @param slot Trails slot index.
 * @return fxTimer.
 */
float __cdecl trails_GetTrailFxTimer_41EEF7(uint8_t slot);
/**
 * @brief Per-frame trail emission for a slot; always ends in trails_TickGlowMesh_41F617.
 * @param slot Trails slot index.
 * @param dt Frame time in seconds.
 * @details fullTrailLevel: game_levelId_704264 is neither 5 nor 17. With count == 0 only the glow pulse
 *          runs. Primary trails (TRAIL_EMIT_PRIMARY; on levels 5 and 17 only entries with a colour
 *          index): IDLE and fxMode != OFF spawns them (halfWidth = lifetime * 0.0035f, segmentPeriod =
 *          ftol(alpha * 6) for mode A / alpha * 7 otherwise, colour from the mode's palette) and
 *          latches fxModePrev. ACTIVE: fxTimer 0 (or NaN) is sticky, otherwise it counts down and at <=
 *          0 (or NaN) fxMode becomes OFF; a mode change destroys the primaries and returns to IDLE.
 */
void __cdecl trails_TickFrame_41EF0D(uint8_t slot, float dt);
/**
 * @brief Pulse the engine-glow quads with the speed change.
 * @param cv Craft state.
 * @param dt Frame time in seconds.
 *
 * Original: trails.c
 */
void __cdecl trails_TickGlowMesh_41F617(struct craft_state *cv, float dt);

#ifdef __cplusplus
}
#endif
