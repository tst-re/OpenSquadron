#pragma once

/**
 * @file wpnMissile.h
 * @brief Public API for wpnMissile.lib -- the homing / cluster missile
 *        projectile driver (weapons_ProjectileType 10 / 11 / 13 / 14).
 *
 * Original module: wpn_missile.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;      /* mirrored in wpnMissile_internal.h */
struct wpnMissile_Instance; /* mirrored in wpnMissile_internal.h */

/**
 * @brief Per-event message-object handler for missile-class projectiles.
 * @param self Owning message_object; self->vars is a wpnMissile_Instance.
 * @param eventType message_event_type selector.
 * @param data Per-event payload.
 * @return Always 1.
 *
 * Original: wpn_missile.c
 */
int __cdecl wpnMissile_MissileHandler_4C6630(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Stop the incoming-missile warning loop (sound 65) if it is playing.
 * @param inst Owning missile instance.
 *
 * Original: wpn_missile.c
 */
void __cdecl wpnMissile_StopWarningTone_4C7657(struct wpnMissile_Instance *inst);

/**
 * @brief Apply one frame of homing motion toward @p targetPos, ramp speed, integrate.
 * @param inst Owning missile instance.
 * @param targetPos Locked target's world position.
 * @param dt Frame delta (seconds).
 * @details Steering runs every trackingPeriod seconds: the forward axis turns toward the target by at
 *          most maneuverFactor * 30 * dt degrees; in terrain-avoid mode a ground probe ahead pitches
 *          the missile by at most 15 degrees.
 *
 * Original: wpn_missile.c
 */
void __cdecl wpnMissile_HomingStep_4C767B(struct wpnMissile_Instance *inst, const math_vec3 *targetPos, float dt);

/**
 * @brief Drive the incoming-missile warning for a missile locked on the player.
 * @param inst Owning missile instance.
 * @param distanceToTarget Current distance from missile to target.
 * @param dt Frame delta (seconds).
 * @details Within 6 units the warning loop (sound 65) plays; farther out a one-shot beep (sound 64)
 *          repeats every distance / 25 seconds.
 *
 * Original: wpn_missile.c
 */
void __cdecl wpnMissile_ProximityBeepTick_4C7BFC(struct wpnMissile_Instance *inst, float distanceToTarget, float dt);

/**
 * @brief Start the incoming-missile warning loop (sound 65) if it is not playing.
 * @param inst Owning missile instance.
 *
 * Original: wpn_missile.c
 */
void __cdecl wpnMissile_StartWarningTone_4C7C8C(struct wpnMissile_Instance *inst);

/**
 * @brief One frame of a burned-out missile: tip the nose toward +Y and fall.
 * @param inst Owning missile instance.
 * @param dt Frame delta (seconds).
 * @details The world is Y-down, so +Y points at the ground: the forward axis turns toward (0, 1, 0) by
 *          at most 15 degrees per call and speedAccel (+0.4 per call) is added to the vertical
 *          velocity.
 *
 * Original: wpn_missile.c
 */
void __cdecl wpnMissile_BurnoutFallStep_4C7CD0(struct wpnMissile_Instance *inst, float dt);

/**
 * @brief Spawn a 7-way fan of child missiles, optionally locked to ranked targets.
 * @param inst Owning cluster missile instance.
 * @return Always 1 (the child count is never zero).
 * @details Child 0 flies straight; children 1..6 sit on a 6.25-degree cone rolled by i * 60 degrees.
 *          With clusterFanoutFlag set and at least one ranked target, each child gets a lock-on command
 *          for outIds[i]; every child gets command 5.
 *
 * Original: wpn_missile.c
 */
char __cdecl wpnMissile_ClusterFanout_4C7EC5(struct wpnMissile_Instance *inst);

/**
 * @brief Rank the nearest forward enemy targets and fill @p outIds (cyclically padded).
 * @param originAndForward Two vectors: [0] world position, [1] unit forward.
 * @param maxOutCount Slots to write into outIds.
 * @param maxRange Search range (world units).
 * @param coneHalfAngleDeg Search cone half-angle around the forward axis (degrees).
 * @param outIds Output u16[maxOutCount] receiving ranked ids.
 * @return 0 when no target was found; otherwise the found count, raised to maxOutCount when the cyclic
 *         padding filled the remaining slots.
 */
int __cdecl wpnMissile_RankClusterTargets_4C80F7(const math_vec3 originAndForward[2], int maxOutCount,
                                                 float maxRange, float coneHalfAngleDeg, uint16_t *outIds);

/**
 * @brief Reset the camera fly-by sound-channel pool (all four channels free).
 */
void __cdecl wpnMissile_InitChannelPool_4C81CD(void);

#ifdef __cplusplus
}
#endif
