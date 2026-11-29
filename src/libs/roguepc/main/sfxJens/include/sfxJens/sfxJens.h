#pragma once

/**
 * @file sfxJens.h
 * @brief Public API for sfxJens.lib -- the impact / water / wake / ion FX
 *        spawner family (Jens' half of the craft-downstream FX cluster,
 *        sibling of sfxImpact).
 *
 * sfxJens spawns the water-spray, splash, mist, glow, wake, ion-flash,
 * impact-streak and drip FX objects that ride the L3DP message system. It uses
 * math.lib heavily (matrix / quaternion / vector helpers) via a ProjectReference;
 * every other callee -- particle, object, world, message, snd, shadows, l3d,
 * camera, viewport, weapons, explosions, game, tex/tile/view, mission, and the
 * landed sibling sfxImpact -- is declared @c extern and resolves at the final
 * EXE link. sfxJens carries no ProjectReference toward those (avoids graph
 * cycles).
 *
 * Original source file: sfx_jens.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module structs consumers pass by pointer. */
struct message_object;

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief One-shot init of the sfx_jens water / impact FX module.
 *
 * Original: sfx_jens.c
 */
void     __cdecl sfxJens_Init_482450(void);

/**
 * @brief Spawn a mode-0 (surface-following) water-spray object that rides on a parent message object.
 * @param parentMsgId Message id of the object the spray follows; its pose is copied every tick and Y is
 *       snapped to the terrain / water height.
 * @param sizeXYZ Base XYZ scale of the spray model (copied by value in INIT). Y is the base height the
 *       mode-0 wave oscillates on.
 * @return Spray message id, or 0xFFFF when sfxJens_initialized_64BC88 is clear.
 * @details Builds a sfxJens_water_spray_init_args with only sizeTriple (offset 0), parentMsgId (0x1C)
 *          and mode = 0 (word store at 0x1E) filled; the other fields stay uninitialised because mode 0
 *          never reads them. The spray is created one priority level after the parent.
 */
uint16_t __cdecl sfxJens_SpawnWaterSprayAtMessage_48266D(uint16_t parentMsgId, math_vec3 *sizeXYZ);
/**
 * @brief Message handler of the sfx_jens water-spray object (WTRSPRAY model).
 * @param obj Message object; obj->vars is sfxJens_water_spray_vars (0x6C bytes).
 * @param eventType MSG_EVENT_INIT / DESTROY / TICK / RENDER (others ignored).
 * @param data Per-event payload, see above.
 * @return 1 on every path.
 * @details Payloads: INIT data = sfxJens_water_spray_init_args * (sizeTriple @0, origin @4, modeColor
 *          @8, sizeDelta @0xC, invLifetime @0x10, peakHeight @0x18, parentMsgId @0x1C, mode read as a
 *          BYTE @0x1E); TICK data = float * (frame dt); RENDER data = hal_scene_view ** (first dword is
 *          the camera). DESTROY ignores data.
 *
 * Original: sfx_jens.c
 */
int      __cdecl sfxJens_HandleWaterSprayMsg_4826C4(struct message_object *obj, uint16_t eventType, void *data);
/**
 * @brief Composite water impact: one-shot mode-2 water-spray column, a splash-particle burst and a
 *        shock ring on the water surface.
 * @param origin World-space impact point.
 * @param baseSize Initial XZ scale of the spray.
 * @param peakSize Final XZ scale of the spray.
 * @param startHeight Initial (and final) Y scale of the spray.
 * @param peakHeight Apex Y scale of the spray arc.
 * @param duration Spray lifetime in seconds.
 */
void     __cdecl sfxJens_SpawnWaterImpact_4830A1(math_vec3 *origin, float baseSize, float peakSize,
                                                 float startHeight, float peakHeight, float duration);
/**
 * @brief Spawn a 2-frame water-mist particle emitter (water colour palette, constant downward
 *        velocity), optionally bound to a target.
 * @param origin Emitter world-space origin.
 * @param targetId Message id to bind the emitter to (0xFFFF = unbound).
 * @param spawnRate Rate / size multiplier.
 * @param baseSize Particle size scale.
 * @param gravity Downward velocity magnitude (baseVel.y = -gravity).
 * @param lifetime Emission duration in seconds.
 * @return Emitter id.
 * @details spawnRate is halved when game_LowFxMode is set. Emitter: rate 4*spawnRate per second, disc
 *          radius 0.1f*spawnRate*0.25f, particle lifetime spawnRate/gravity, drag 0.8f, base / end size
 *          scale 0.5*baseSize / 1.5*baseSize (encoded ftol(256*s + 1)), countdown = ftol(stored float
 *          rate * lifetime), sprites particle_MaterialList_704CC4[12..13], palette index 0, flags
 *          TRANSLUCENT | TRACK_TARGET_AXES.
 */
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float gravity, float lifetime);
/* Original: __usercall @<ax> with a dummy double input in ST(0) (the decompiler keeps
 * that fake input; the body never reads it and the callers enter with an empty
 * FPU stack). Effective prototype: */
/**
 * @brief Spawn the 20-particle splash burst of a water impact, bound to sfxJens_splashAction_64BCB8
 *        (accel {0, 2.0, 0}).
 * @param origin Emitter world-space origin.
 * @param scale Size multiplier (overwritten in place by the distance-scaled value).
 * @param gravity Downward velocity magnitude (baseVel.y = -gravity).
 * @return Emitter id (no caller reads it).
 *
 * Original: sfx_jens.c
 */
uint16_t __cdecl sfxJens_SpawnSplashParticleEmitter_48335D(math_vec3 *origin, float scale, float gravity);
/**
 * @brief Spawn a smoke-puff emitter on the 20-frame explosion sprite sheet
 *        (explosions_Explo2Mats_704120, frame rate 0x1400, no palette), bound to a target.
 * @param origin Emitter world-space origin.
 * @param targetId Message id to bind the emitter to.
 * @param spawnRate Rate / size multiplier.
 * @param baseSize Particle size scale.
 * @param lifetimeBase Divisor of the particle lifetime (0 or NaN -> 1.0).
 * @param burstDuration Emission duration in seconds.
 * @return Emitter id, or 0xFFFF when targetId is 0xFFFF.
 * @details Returns 0xFFFF at once when targetId is 0xFFFF (the later bind check is therefore always
 *          true). lifetimeBase is replaced by 1.0 when it compares equal to 0 OR is NaN (test ah,40h).
 *          baseVel.y = -0.0001f, rate 4*spawnRate, disc radius 0.1f*spawnRate*0.25f, particle lifetime
 *          spawnRate/lifetimeBase, drag 0.8f, size scale 0.5*baseSize -> 1.5*baseSize, flags
 *          TRANSLUCENT | TRACK_TARGET_AXES | RANDOM_UV_FLIP | HOLD_LAST_FRAME.
 */
uint16_t __cdecl sfxJens_SpawnSmokePuffEmitter_48351C(math_vec3 *origin, uint16_t targetId, float spawnRate,
                                                      float baseSize, float lifetimeBase, float burstDuration);
/* Original: __usercall @<st0> -- returns the distance in ST(0), unrounded.
 * Modelled as a double return (callers must not round it to float first). */
/**
 * @brief Distance from the active camera (viewport_States_705000[0]) to a world point.
 * @param worldPos World-space point.
 * @return Camera-to-point distance (ST0).
 *
 * Original: sfx_jens.c
 */
double   __cdecl sfxJens_GetCameraDistance_4836F3(math_vec3 *worldPos);
/**
 * @brief Spawn a glow-particle burst bound to sfxJens_glowAction_64BC90 (accel {0, 0.5, 0}) if the
 *        origin is in front of the camera.
 * @param origin Emitter world-space origin.
 * @param sizeMul Size multiplier (scaled by camera distance / 4.5).
 * @param gravity Downward velocity magnitude (baseVel.y = -gravity).
 * @return Emitter id, or 0xFFFF when sfxJens_IsVisibleToCamera fails.
 * @details Particle count 20, reduced to max(1, ftol(20*6/dist)) when the camera distance is > 6 (not
 *          NaN). Size scale s = dist/4.5f*sizeMul, base 1.5*s, end 0.0005*s. Spread 360 deg, 120
 *          particles/s, lifetime 1, drag 0, sprite particle_MaterialList_704CC4[15], palette index 64,
 *          flags TRANSLUCENT | TRACK_TARGET_AXES | RANDOM_UV_FLIP.
 */
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float sizeMul, float gravity);
/**
 * @brief Camera visibility test: point in front of the active camera and within about 80 deg of its
 *        forward axis.
 * @param worldPos World-space point.
 * @param outDistance [out] Camera-to-point distance (always written).
 * @return Non-zero when visible.
 * @details Writes the distance to *outDistance (rounded to float), then requires *outDistance > 0 and
 *          dot(forward, delta) / *outDistance > 0.173648f (0x3E31D0C8, cos 80 deg); forward = matrix
 *          column m[2], m[5], m[8]. Both compares are "greater, not NaN" (test ah,41h), so NaN ->
 *          false.
 *
 * Original: sfx_jens.c
 */
uint8_t  __cdecl sfxJens_IsVisibleToCamera_48393B(math_vec3 *worldPos, float *outDistance);
/**
 * @brief Spawn the surface FX for a projectile / debris impact, routed by world_IsWaterAt(origin->x,
 *        origin->z).
 * @param origin Impact point (world space, Y-down).
 * @param velocity Impact velocity (float[3]); x and z feed the debris.
 * @param sourceMsgId Message id of the shooter; player-only FX compare it against
 *       world_GetPlayerCraftMsgId(0).
 * @return 1 if the water branch ran, 0 otherwise.
 */
char     __cdecl sfxJens_DispatchSurfaceImpact_4839D9(math_vec3 *origin, float *velocity, uint16_t sourceMsgId);
/**
 * @brief Spawn a mode-1 water-spray (splash burst) object at origin.
 * @param origin Spawn point (copied by the handler's INIT).
 * @param baseSize Initial X/Z size.
 * @param peakSize Final X/Z size (stored as the delta to baseSize).
 * @param scaleY Y size; also passed as peakHeight.
 * @param duration Lifetime in seconds.
 * @return New message id, or 0 (not 0xFFFF) when sfxJens_initialized_64BC88 is clear.
 * @details Builds sfxJens_water_spray_init_args {sizeTriple = &(baseSize, scaleY, baseSize), origin,
 *          sizeDelta = peakSize - baseSize, invLifetime = 1 / duration, peakHeight = scaleY,
 *          parentMsgId = 0xFFFF, mode = 1} (modeColor left uninitialised) and creates a
 *          sfxJens_HandleWaterSprayMsg object (MSG_OMEM_SMALL, 0xF).
 *
 * Original: sfx_jens.c
 */
uint16_t __cdecl sfxJens_SpawnSplashBurst_483C0F(math_vec3 *origin, float baseSize, float peakSize,
                                                 float scaleY, float duration);
/**
 * @brief Spawn a burst of falling water drips on the floor below origin, plus a shock ring and a splash
 *        glow emitter there.
 * @param origin Column origin (only x and z are used).
 * @param sizeScale Drip sprite size per camera-distance unit.
 * @param unusedArg3 Pushed by every caller (0.4f), never read.
 * @param unusedArg4 Pushed by every caller (1.0f), never read.
 * @return Message id of the splash glow emitter.
 *
 * Original: sfx_jens.c
 */
uint16_t __cdecl sfxJens_SpawnWaterDropColumn_483C7E(math_vec3 *origin, float sizeScale, float unusedArg3,
                                                     float unusedArg4);
/**
 * @brief Message handler of one falling water drip sprite.
 * @param obj Drip object.
 * @param eventType Message event.
 * @param data Per-event payload (see above).
 * @return 1 always.
 */
int      __cdecl sfxJens_HandleWaterDripMsg_483DEC(struct message_object *obj, uint16_t eventType, void *data);
/**
 * @brief Spawn a mode-3 (tinted) water-spray splash burst at origin.
 * @param origin Spawn point.
 * @param colorWord Pointer to the packed RGBA tint.
 * @param baseSize Initial X/Z size.
 * @param peakSize Final X/Z size.
 * @param scaleY Y size.
 * @param intensity Stored in peakHeight.
 * @param duration Lifetime in seconds.
 * @return New message id, or 0 (not 0xFFFF) when the module is not initialised.
 * @details Same init args as sfxJens_SpawnSplashBurst but mode = 3, peakHeight = intensity and
 *          modeColor = colorWord (the handler reads the tint through the pointer during INIT).
 *
 * Original: sfx_jens.c
 */
uint16_t __cdecl sfxJens_SpawnSplashBurstColored_484243(math_vec3 *origin, int *colorWord, float baseSize,
                                                        float peakSize, float scaleY, float intensity, float duration);
/**
 * @brief Get the world-axis size of a target's model bounding box and, optionally, the box centre in
 *        the target's pose-local space.
 * @param targetMsgId Message id of the target object.
 * @param outExtents [out] Per-axis box size.
 * @param outCenterLocal [out, optional] Box centre in pose-local space.
 */
void     __cdecl sfxJens_GetTargetBoundsAtMessage_4842B8(uint16_t targetMsgId, math_vec3 *outExtents,
                                                         math_vec3 *outCenterLocal);
/**
 * @brief Spawn an ion impact: a large ion flash at origin and/or a persistent ion-flash sprite that
 *        crawls over a target.
 * @param origin Flash position, or NULL for no flash.
 * @param targetMsgId Message id the crawling sprite follows.
 * @param intensity Flash intensity / sprite size.
 * @param spawnTrail Non-zero spawns the crawling sprite.
 * @details origin != NULL -> explosions_SpawnIonFlashLarge(origin, intensity, intensity * 2, NULL).
 *          spawnTrail != 0 -> a sfxJens_HandleIonFlashMsg object (MSG_OMEM_SKIP) with init args
 *          {scaleBase 0.6f, intensity, targetMsgId}.
 */
void     __cdecl sfxJens_SpawnIonImpact_4844CE(math_vec3 *origin, uint16_t targetMsgId, float intensity, char spawnTrail);
/**
 * @brief Message handler of the ion-flash sprite that jumps between random points of a target's
 *        bounding box.
 * @param obj Sprite object.
 * @param eventType Message event (dispatched via jump table at 0x484BD7).
 * @param data Per-event payload (see above).
 * @return 1 always.
 *
 * Original: sfx_jens.c
 */
int      __cdecl sfxJens_HandleIonFlashMsg_484534(struct message_object *obj, uint16_t eventType, void *data);
/**
 * @brief Build a direction derived from the active camera pose.
 * @param outScaled [out, optional] outUnitDir * scale; NULL skips.
 * @param outUnitDir [out] Unit direction.
 * @param scale Magnitude for outScaled.
 * @param randRangeDeg Random angle range in degrees (0 = fixed angle).
 * @param baseAngleDeg Base angle in degrees.
 * @param horizontalMode Mode selector (see above); tested as a byte.
 */
void     __cdecl sfxJens_BuildCameraAlignedRandomVec_484BE7(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                            int randRangeDeg, int baseAngleDeg, char horizontalMode);
/**
 * @brief Spawn a ground-impact burst: two shock rings (SHOCK_RING_SPHERE_ION and SHOCK_RING_BIG, colour
 *        E7 FA FF FF) sized by scale, plus a one-shot tileLight (radius 4, palette
 *        weapons_LightsPalette_704070, frames 48..64, speed 30) placed 2 units above the floor height
 *        when floor - 2 < origin.y (or the compare is NaN).
 * @param origin Impact world position.
 * @param scale Overall size factor (ring 1: 0.1/0.7/0.7/0.37 * scale, ring 2: 0.15/1.5/0.5/0.7 *
 *       scale).
 */
void     __cdecl sfxJens_SpawnGroundImpactBurst_484EA2(math_vec3 *origin, float scale);
/**
 * @brief Spawn an impact-streak sprite object handled by sfxJens_HandleImpactStreakMsg (small pool,
 *        priority 0x64).
 * @param origin World position (copied by the handler at INIT).
 * @param parentMsgId Stored in the payload tail only.
 * @param baseSize Size at age 0.
 * @param peakSize Size target; growth = (peakSize - baseSize).
 * @param sizeFactor X growth uses sizeFactor*3, Y growth sizeFactor/4.
 * @param sinAmpX Extra X growth weight.
 * @param sinAmpY Extra Y growth weight.
 * @param cameraDrift Per-second fraction of the distance to the camera the sprite moves (0 = static).
 * @param fadeStart Age fraction after which alpha fades (0 -> 1/30).
 * @param lifetime Seconds; <= 0 or NaN -> 1.0.
 * @return New message-object id.
 * @details Payload: sfxJens_impact_streak_init_args plus a trailing word parentMsgId at +0x24 that the
 *          handler never reads.
 */
uint16_t __cdecl sfxJens_SpawnImpactStreak_484FD5(math_vec3 *origin, int16_t parentMsgId, float baseSize,
                                                  float peakSize, float sizeFactor, float sinAmpX, float sinAmpY,
                                                  float cameraDrift, float fadeStart, float lifetime);
/**
 * @brief Impact-streak message handler.
 * @param self Message object (vars = sfxJens_impact_streak_vars).
 * @param eventType Event id (compared as a word).
 * @param data Per-event payload.
 * @return 1 always.
 */
int      __cdecl sfxJens_HandleImpactStreakMsg_48505F(struct message_object *self, uint16_t eventType, void *data);
/**
 * @brief sfxJens_SpawnImpactStreak with sizeFactor 4/3 (0x3FAAAAAB), sinAmpX 1, sinAmpY 1, cameraDrift
 *        3, fadeStart 0.5.
 * @param origin World position.
 * @param parentMsgId Passed through.
 * @param baseSize Size at age 0.
 * @param peakSize Size target.
 * @param lifetime Seconds.
 * @return New message-object id.
 */
uint16_t __cdecl sfxJens_SpawnImpactStreakDefault_485508(math_vec3 *origin, int16_t parentMsgId, float baseSize,
                                                         float peakSize, float lifetime);
/* hitPosNormal points at a world_query_result-shaped record: position at +0, normal at +0x0C. */
/**
 * @brief dst = hit->position - hit->normal * distance.
 * @param hitPosNormal Hit record (a world_query_result: position at +0, normal at +0x0C), passed as a
 *       float pointer.
 * @param unused Never read; every caller passes 0.
 * @param dst [out] Offset point.
 * @param distance Offset along -normal.
 * @details Callers pass the impactOrigin of a damage_event (0.2 pulls the FX point back) or a collision
 *          result with -0.1 (pushes it out along the normal).
 */
void     __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst,
                                                          float distance);
/**
 * @brief World-space random point on a target's bbox surface: sfxJens_RandomPointOnTargetBboxEx with
 *        dstLocal = NULL.
 * @param targetMsgId Target message-object id.
 * @param dstWorld [out] Sampled point in world space.
 * @param bboxScale Multiplier on the bbox half-extents.
 * @details No code references this function.
 */
void     __cdecl sfxJens_RandomPointOnTargetBboxWorld_485585(uint16_t targetMsgId, math_vec3 *dstWorld,
                                                             float bboxScale);
/**
 * @brief Sample a random point on one face of a target's local bbox.
 * @param targetMsgId Target message-object id.
 * @param dstWorld [out] Sampled point in world space.
 * @param dstLocal [out, optional] Same point in target-local space.
 * @param bboxScale Multiplier on the bbox half-extents.
 * @details The face axis is chosen by rand() % 3 (0 -> z, 1 -> y, 2 -> x) and its sign by the dot
 *          product of the unit camera->target direction with the matching pose axis (axisX for z, axisY
 *          for y, cross(axisY, axisX) for x): dot < 0 (or NaN) -> +half extent, else -half extent. The
 *          two other coordinates are ((rand() & 0x7F) - 64) / (64 / half), i.e. uniform in [-half,
 *          +63/64 half]. half = extent * 0.5 * bboxScale; the point is offset by the bbox centre and
 *          transformed by the target pose. If the target sits exactly on the camera (length 0 or NaN),
 *          dstWorld = target position and dstLocal is NOT written.
 *
 * Original: sfx_jens.c
 */
void     __cdecl sfxJens_RandomPointOnTargetBboxEx_4855A1(uint16_t targetMsgId, math_vec3 *dstWorld,
                                                          math_vec3 *dstLocal, float bboxScale);
/**
 * @brief Target-local random point on a target's bbox surface: sfxJens_RandomPointOnTargetBboxEx with
 *        the world output sent to a stack scratch.
 * @param targetMsgId Target message-object id.
 * @param dstLocal [out] Sampled point in target-local space.
 * @param bboxScale Multiplier on the bbox half-extents.
 * @details When the target sits on the camera, dstLocal is left unchanged.
 *
 * Original: sfx_jens.c
 */
void     __cdecl sfxJens_RandomPointOnTargetBboxLocal_4858C4(uint16_t targetMsgId, math_vec3 *dstLocal, float bboxScale);
/**
 * @brief World-space corner and two edge vectors of a target's local +Y bbox face. corner = T(c + (-hx,
 *        +hy, -hz)), edgeX = T(c + (+hx, +hy, -hz)) - corner, edgeY = T(c + (-hx, +hy, +hz)) - corner,
 *        with h = extent * 0.5 * bboxScale, c = bbox centre and T = target pose.
 * @param targetMsgId Target message-object id.
 * @param outCorner [out] Face corner, world space.
 * @param outEdgeX [out] Edge along local +X, world space.
 * @param outEdgeY [out] Edge along local +Z, world space.
 * @param bboxScale Multiplier on the bbox half-extents.
 */
void     __cdecl sfxJens_GetTargetBboxFaceEdges_4858E7(uint16_t targetMsgId, math_vec3 *outCorner,
                                                         math_vec3 *outEdgeX, math_vec3 *outEdgeY, float bboxScale);
/* hitEvent is a damage_event *: weaponClass (u16) at +4, impactOrigin pointer at +8. */
/**
 * @brief Spawn the generic hit FX for a damage event.
 * @param hitEvent Hit payload: a damage_event * (weaponClass u16 at +4, impactOrigin pointer at +8).
 *       Kept as void * because the other libs declare it that way.
 * @details Nothing happens when impactOrigin is NULL. The FX point is the impact position (paused) or
 *          position - normal*0.2. By weaponClass (jump table jpt_485AB7, classes 8..14): 8, 9 ->
 *          nothing; 10, 11, 13, 14 -> fire burst 0.6; 12 -> sfxJens_SpawnIonImpact(0xFFFF, 0.4, 0);
 *          other -> splash glow (0.05, 0.2) + fire burst 0.2.
 */
void     __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *hitEvent);
/**
 * @brief Level 13 ambient vent FX tick.
 * @details Runs when game_ElapsedSeconds > sfxJens_calamariDripCooldown_64BCB4. Collects l3d aux
 *          objects within 30 units and in front of the camera (index bytes into a 12-byte buffer; the
 *          scan guard is never incremented, so more than 12 candidates overrun the frame). With none,
 *          the cooldown is set to now. Otherwise picks one at random and at its floor point spawns N
 *          water drips (N = ftol(12 / (min(dist,4)/2.5)), >7 -> 12), a pulsing fire-sphere shock ring,
 *          a splash glow, water smoke, a debris chunk (3 in 4) and a one-shot 3D sound; next cooldown =
 *          now + (|r| + 0.5) / (count / 3), r uniform in [-1, 1).
 */
void     __cdecl sfxJens_TickCalamariAmbientDrips_485B34(void);
/**
 * @brief Spawn a wake object without rate limiting, used by attackCraft_HandleMessage.
 * @param targetMsgId Spray-emitter anchor id.
 * @param xform Source pose (the handler copies all 0x30 bytes; velocity at +0x24 gates the spawn).
 * @param axisAmplitude Full lateral spread; half is stored.
 * @param yawDeg Rotation about the pose axisY.
 * @param pitchDeg Rotation about the pose axisX.
 * @param drift Z scale factor for the wake meshes.
 * @param lifetime Seconds (stored as 1/lifetime).
 * @param targetOffset Spray-emitter offset on the anchor.
 * @param emitterSize Spray particle size.
 * @details Requires sfxJens to be initialised, drift > 0 and |xform->velocity| > 0 (both tests fail on
 *          NaN). Colour: sfxJens_Color_5FAED4, no palette override, spray gravity 0.3. Payload:
 *          sfxJens_wake_init_args, MSG_EVENT_INIT, pool flag 2, priority 0x0F.
 */
void     __cdecl sfxJens_SpawnWake_486054(int16_t targetMsgId, math_pose *xform, float axisAmplitude,
                                          float yawDeg, float pitchDeg, float drift, float lifetime,
                                          math_vec3 *targetOffset, float emitterSize);
/**
 * @brief Wake message handler: two WAKE mesh instances (WAKE_5FB17C, WAKE_5FB1C8) placed either side of
 *        the source pose.
 * @param self Message object (vars = sfxJens_wake_vars).
 * @param eventType Event id (switch on word - 1, table jpt_48613A).
 * @param data Per-event payload.
 * @return 1 always.
 *
 * Original: sfx_jens.c
 */
int      __cdecl sfxJens_HandleWakeMsg_486107(struct message_object *self, uint16_t eventType, void *data);
/**
 * @brief Spawn the wake spray particle emitter bound to a target (asserts parent != NODE_NIL at line
 *        2035).
 * @param targetMsgId Anchor id (0xFFFF asserts).
 * @param origin Initial emitter position.
 * @param targetOffset Offset on the anchor.
 * @param emitterSize Particle size scale.
 * @param gravity Downward base speed.
 * @param colorPaletteOverride Palette or NULL.
 * @return Emitter id.
 * @details Base velocity (0, -gravity, 0), spread 30/30 deg, rate 10/s, life 0.5 s, drag 0.05, sprite
 *          particle_MaterialList_704CC4[14], size ftol(256*size*0.5 + 1) -> ftol(256*size*1.5 + 1), 16
 *          colour frames from colorPaletteOverride or particle_ColorPalette_704CC8 [48] on level 4 /
 *          [32] otherwise. Binds sfxJens_splashAction_64BCB8 and the target (offset, 0.0).
 *
 * Original: sfx_jens.c
 */
uint16_t __cdecl sfxJens_SpawnWakeSprayEmitter_4867F3(uint16_t targetMsgId, math_vec3 *origin, math_vec3 *targetOffset,
                                                      float emitterSize, float gravity, void *colorPaletteOverride);
/**
 * @brief Rate-limited wake spawn, used by craft_TickTerrainPhysics.
 * @param targetMsgId Spray-emitter anchor id.
 * @param xform Craft pose (velocity at +0x24 gates the spawn).
 * @param axisAmplitude Full lateral spread; half is stored.
 * @param yawDeg Rotation about the pose axisY.
 * @param pitchDeg Rotation about the pose axisX.
 * @param drift Z scale factor for the wake meshes.
 * @param lifetime Seconds (stored as 1/lifetime).
 * @param targetOffset Spray-emitter offset on the anchor.
 * @param emitterSize Spray particle size (plain float copy into the payload).
 * @details Runs when sfxJens is initialised and elapsed >= sfxJens_wakeSpawnCooldown_64BCE0; the next
 *          slot is 4/30 s later (8/30 s with game_LowFxMode). Spawns a wake like sfxJens_SpawnWake
 *          (drift > 0 and moving), coloured sfxJens_Color_5FAED4 over water and with
 *          explosions_PaletteGround (also as spray palette) on land. On level 13 also spawns up to 7
 *          water drips (C4 60 60 FF / A6 39 1C FF) and a splash glow (0.1, 0.5) at the floor point
 *          below xform.
 */
void     __cdecl sfxJens_SpawnWakeRateLimited_4869EB(int16_t targetMsgId, math_pose *xform,
                                                     float axisAmplitude, float yawDeg, float pitchDeg, float drift,
                                                     float lifetime, math_vec3 *targetOffset, float emitterSize);

#ifdef __cplusplus
}
#endif
