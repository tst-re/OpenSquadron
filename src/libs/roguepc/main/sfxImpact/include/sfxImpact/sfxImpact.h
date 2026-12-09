#pragma once

/**
 * @file sfxImpact.h
 * @brief Public API for sfxImpact.lib -- craft-downstream impact FX: debris
 *        chunks + fire emitters, shock rings (with optional force-feedback and
 *        orientation variants), random direction/scale helpers, and the impact
 *        trail bridge into the sfxHolger trail handler.
 *
 * sfxImpact is a LOW-ish craft-downstream FX module. It uses math.lib heavily
 * (matrix / quaternion / vector helpers) via a ProjectReference; every other
 * callee -- craft (MUTUAL: craft calls sfxImpact back), explosions, particle,
 * camera, world, object, game, message, and the unported shock/sfxJens/
 * sfxHolger neighbours -- is declared @c extern and resolves at the final EXE
 * link. sfxImpact carries no ProjectReference toward those (avoids graph
 * cycles).
 *
 * Original source file: sfxImpact.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include <stdint.h>

#include "math/types.h"
#include "message/message.h"   /* struct message_object, enum message_event_type */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module structs consumers pass by pointer. */
struct message_object;
struct trails_rgba;
struct hal_color_rgba;

/* ================================================================== */
/*  Public types                                                      */
/* ================================================================== */

/** @brief Shock-ring model/behaviour selector. Original: sfxImpact_shock_ring_type. */
enum sfxImpact_shock_ring_type
{
    SHOCK_RING_SMALL       = 0x0,
    SHOCK_RING_BIG         = 0x1,
    SHOCK_RING_SPHERE_FIRE = 0x2,
    SHOCK_RING_SPHERE_ION  = 0x3,
    SHOCK_RING_FLAG_PULSE  = 0x8000,
};

/* struct trails_rgba is owned by trails/trails.h; this header only passes it
 * by pointer (forward declaration above). */

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Spawn the fire-burst particle emitter that rides on a debris chunk.
 * @param targetMsgId Message object the emitter follows (0xFFFF = none).
 * @param baseXform Pose the emitter is set up from.
 * @param lifetime Particle lifetime in seconds; negative selects the palette-less mode (magnitude is
 *       used).
 * @param spawnRate Particles per second.
 * @param scale Sprite size factor.
 * @return Emitter message id.
 */
uint16_t __cdecl sfxImpact_SpawnDebrisFireEmitter_47EFC0(uint16_t targetMsgId, math_pose *baseXform,
                                                         float lifetime, float spawnRate, float scale);
/**
 * @brief Spawn one debris chunk message object (sfxImpact_HandleDebrisChunkMsg_47F169).
 * @param origin World position.
 * @param velocity Initial velocity (world units per second).
 * @param spawnRate Particles per second of the attached fire emitter.
 * @param chunkScale Chunk size: mesh scale = 0.05 * chunkScale; also the emitter sprite scale.
 *       Negative: no DEBRIS1 mesh (sign dropped for the emitter).
 * @param lifetime Particle lifetime of the attached fire emitter.
 * @return Message id of the chunk.
 * @details Packs an sfxImpact_debris_init_args on the stack and creates the object with MSG_OMEM_SMALL
 *          at priority 15. Note the payload order (+8 lifetime, +0xC spawnRate, +0x10 chunkScale)
 *          differs from the parameter order.
 */
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
/**
 * @brief Message handler of a debris chunk: ballistic flight with ground bounce, tumbling DEBRIS1 mesh
 *        and an attached fire emitter.
 * @param self Debris message object.
 * @param eventType Message event.
 * @param data Event payload (see above).
 * @return Always 1.
 * @details Vars: sfxImpact_debris_vars (96 B). Payload per event: INIT sfxImpact_debris_init_args *,
 *          TICK float * (dt), RENDER hal_scene_view **.
 */
int      __cdecl sfxImpact_HandleDebrisChunkMsg_47F169(struct message_object *self, enum message_event_type eventType, void *data);
/**
 * @brief Random direction inside a cone around world up, optionally tilted.
 * @param outScaled [out] Direction times scale.
 * @param outUnitDir [out] Unit direction.
 * @param scale Length of outScaled.
 * @param pitchRangeDeg Cone half-angle range in degrees (rand() % range, signed idiv).
 * @param tiltPitchDeg Extra X rotation of the cone (0 = none).
 * @param tiltYawDeg Extra Y rotation of the cone (0 = none).
 * @details m = RotX(rand() % pitchRangeDeg) (0 when pitchRangeDeg == 0), then RotY((float)rand()) for a
 *          random heading; then RotX(tiltPitchDeg) and RotY(tiltYawDeg) when non-zero. outUnitDir =
 *          -(m[1], m[4], m[7]), i.e. the negated Y column: (0,-1,0) without rotation, which is UP in
 *          the Y-down world. outScaled = outUnitDir * scale (read back from outUnitDir).
 */
void     __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                    int pitchRangeDeg, int tiltPitchDeg, int tiltYawDeg);
/**
 * @brief Variant of sfxImpact_BuildRandomDirVec_47F7D4 whose cone pitch is a band: pitchMinDeg + rand()
 *        % pitchRangeDeg.
 * @param outScaled [out] Direction times scale.
 * @param outUnitDir [out] Unit direction (negated Y column of the matrix).
 * @param scale Length of outScaled.
 * @param pitchRangeDeg Width of the random pitch band in degrees.
 * @param pitchMinDeg Lower edge of the pitch band in degrees.
 * @param tiltPitchDeg Extra X rotation (0 = none).
 * @param tiltYawDeg Extra Y rotation (0 = none).
 */
void     __cdecl sfxImpact_BuildRandomDirVecPitchBand_47F894(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                             int pitchRangeDeg, int pitchMinDeg, int tiltPitchDeg,
                                                             int tiltYawDeg);
/**
 * @brief Scale a vector in place by a random factor in [minFactor, maxFactor].
 * @param inOutVec3 Vector scaled in place.
 * @param minFactor Lower bound.
 * @param maxFactor Upper bound.
 */
void     __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
/**
 * @brief Spawn a shock ring / shock sphere (sfxImpact_HandleShockRingMsg_47FA1B).
 * @param typeFlags Low byte = model (0 shock_sml, 1 shock_big, 2 shock_sph with explosion-fire remap, 3
 *       shock_sph with ion remap); bit 0x8000 = pulse scale curve.
 * @param xform Pose copied into the vars (48 B); its velocity slot is the per-axis scale of the model.
 * @param color Tint (r,g,b used; NULL = white).
 * @param baseScale Scale at birth.
 * @param peakScale Peak scale.
 * @param lifetime Duration in seconds.
 * @return Message id; when gated, the zero-extended low-FX byte instead.
 * @details Low-FX gate: when game_LowFxMode_64AF0C is set, typeFlags exactly 0 or 1 (full dword
 *          compare, so the pulse variants 0x8000 / 0x8001 pass) are dropped unless game_levelId_704264
 *          (read as a dword) is GAME_LV_LEC_LOGO. Otherwise packs sfxImpact_shock_ring_init_args and
 *          creates the object with MSG_OMEM_SMALL at priority 15.
 */
uint16_t __cdecl sfxImpact_SpawnShockRing_47F9B6(enum sfxImpact_shock_ring_type typeFlags, const math_pose *xform,
                                                 const struct hal_color_rgba *color,
                                                 float baseScale, float peakScale, float lifetime);
/**
 * @brief Message handler of a shock ring / sphere: expanding, fading, Y-spinning deep-copied model.
 * @param obj Shock-ring message object.
 * @param eventType Message event.
 * @param data Event payload (see above).
 * @return Always 1.
 * @details Vars: sfxImpact_shock_ring_vars (84 B). Payload per event: INIT
 *          sfxImpact_shock_ring_init_args *, TICK float * (dt), RENDER hal_scene_view **.
 */
int      __cdecl sfxImpact_HandleShockRingMsg_47FA1B(struct message_object *obj, enum message_event_type eventType, void *data);
/**
 * @brief Spawn a shock ring around an up axis and ping force feedback.
 * @param typeFlags Model / pulse selector (see sfxImpact_SpawnShockRing_47F9B6).
 * @param origin World position.
 * @param upAxis Ring axis (NULL = world (0,1,0)).
 * @param color Tint (NULL = white).
 * @param baseScale Scale at birth.
 * @param peakScale Peak scale; also the force-feedback radius scale.
 * @param axialScale Model scale along the ring axis (local Y).
 * @param lifetime Duration in seconds.
 * @return Message id from sfxImpact_SpawnShockRing_47F9B6.
 * @details Calls craft_FfProximityPing_414437(NULL, origin, baseScale, peakScale, lifetime) (the callee
 *          uses only peakScale as its radius scale). Builds a pose: position = origin, axisY = upAxis
 *          or (0,1,0), axisX seed = 1 - axisY per component, scale slot = (1, axialScale, 1);
 *          orthonormalises it and forwards to sfxImpact_SpawnShockRing_47F9B6.
 */
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(enum sfxImpact_shock_ring_type typeFlags, math_vec3 *origin,
                                                       math_vec3 *upAxis, const struct hal_color_rgba *color,
                                                       float baseScale, float peakScale,
                                                       float axialScale, float lifetime);
/**
 * @brief Spawn a small shock ring (type 0) around an up axis.
 * @param origin World position.
 * @param upAxis Ring axis (NULL = world (0,1,0)).
 * @param color Tint (NULL = white).
 * @param baseScale Scale at birth.
 * @param peakScale Peak scale.
 * @param lifetime Duration in seconds.
 * @return Message id (or the low-FX gate value).
 * @details Same pose construction as sfxImpact_SpawnShockRingWithFf_47FE00 with a unit scale slot
 *          (1,1,1) and no force-feedback ping.
 */
uint16_t __cdecl sfxImpact_SpawnShockRingOriented_47FECD(math_vec3 *origin, math_vec3 *upAxis,
                                                         const struct hal_color_rgba *color,
                                                         float baseScale, float peakScale, float lifetime);
/**
 * @brief Spawn a small shock ring that grows from a point.
 * @param origin World position.
 * @param upAxis Ring axis (NULL = world (0,1,0)).
 * @param color Tint (NULL = white).
 * @param peakScale Peak scale.
 * @param lifetime Duration in seconds.
 * @return Message id.
 * @details sfxImpact_SpawnShockRingOriented_47FECD with baseScale = 1.0e-4f (0x38D1B717).
 */
uint16_t __cdecl sfxImpact_SpawnShockRingOrientedTiny_47FF7D(math_vec3 *origin, math_vec3 *upAxis,
                                                             const struct hal_color_rgba *color,
                                                             float peakScale, float lifetime);
/**
 * @brief Attach a ribbon trail (sfxHolger_HandleTrailMsg_48003F) to a message object.
 * @param parentMsgId Message object the trail follows.
 * @param halfWidth Ribbon half-width (handler widthScale).
 * @param segmentPeriod Segment emission divisor: 210 / segmentPeriod segments per second.
 * @param anchorOffset Offset in the parent pose (NULL = keep zero).
 * @param colorPtr Ribbon colour (NULL = white, alpha 0x80).
 * @param orphan Non-zero: do not subscribe to the parent's death.
 * @param trackColorPtr Non-zero: keep colorPtr and re-read it every frame.
 * @return Trail message id, or 0xFFFF.
 * @details Returns 0xFFFF when parentMsgId does not resolve. Builds the 28-byte trail payload: +0
 *          parentMsgId, +2 segmentPeriod (signed, clamped to >= 1), +4..+7 not written, +8 anchor = -1
 *          (use anchorOffset in the parent pose), +0xC halfWidth, +0x10 anchorOffset, +0x14 colorPtr,
 *          +0x18 orphan, +0x19 trackColorPtr. Created with MSG_OMEM_SKIP at priority (signed
 *          char)parent->priority + 1.
 */
uint16_t __cdecl sfxImpact_SpawnImpactTrail_47FFA3(uint16_t parentMsgId, float halfWidth, int16_t segmentPeriod,
                                                   math_vec3 *anchorOffset, struct trails_rgba *colorPtr,
                                                   uint8_t orphan, uint8_t trackColorPtr);

#ifdef __cplusplus
}
#endif
