#pragma once

/**
 * @file stormTrooper.h
 * @brief Public API for stormTrooper.lib -- the AI-driven running-trooper
 *        ground entity (STRUN / RPRUN / CIVRUN / IBURUN variants).
 *
 * Original module: StormTrooper.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;        /* message/message.h */
struct stormTrooper_state;    /* defined in stormTrooper_internal.h */

/**
 * @brief Per-instance message dispatcher for the four running-trooper variants.
 * @param self Owning message_object; self->vars is a stormTrooper_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return Always 1 (message-dispatcher ABI ignores the value).
 */
int __cdecl stormTrooper_HandleMessage_4AAAA0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief AI-attach callback: seed the run state, faction, aim cones and the fire behaviour of a freshly
 *        attached trooper.
 * @param self Owning message_object; self->vars is a stormTrooper_state.
 */
void __cdecl stormTrooper_OnInit_4ABB89(struct message_object *self);

/**
 * @brief Play the trooper death sfx (sample id 78, 24 m range).
 * @param self_xform Source pose for the 3D sound emitter.
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_PlayDeathSfx_4ABCC2(math_pose *self_xform);

/**
 * @brief Play the trooper hit sfx (sample id 12, 24 m range).
 * @param self_xform Source pose for the 3D sound emitter.
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_PlayHitSfx_4ABCEA(math_pose *self_xform);

/**
 * @brief AI behavior callback: fire one heavy-laser projectile at the target.
 * @param self Owning message_object; self->vars is a stormTrooper_state.
 * @param subCounter Behaviour slot sub counter (unused).
 * @return Always 0.
 */
int __cdecl stormTrooper_FireBehavior_4ABD12(struct message_object *self, int subCounter);

/**
 * @brief Per-tick target acquisition step.
 * @param trooper Owning trooper state.
 * @param dt Delta tick in seconds.
 * @details Sets the run state when a target is picked.
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_TickPickTarget_4ABDD2(struct stormTrooper_state *trooper, float dt);

/**
 * @brief Per-tick fire-behavior tick (during the SHOOT state).
 * @param trooper Owning trooper state.
 * @param dt Delta tick in seconds.
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_TickFireBehavior_4ABE16(struct stormTrooper_state *trooper, float dt);

/**
 * @brief Test aim against the secondary cone; promote to PRESHOOT on match.
 * @param trooper Owning trooper state.
 * @param dt Delta tick in seconds (only read by an unreachable branch).
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_AimTestAndPromote_4ABE94(struct stormTrooper_state *trooper, float dt);

/**
 * @brief Smoothly rotate the trooper's aim (yaw + pitch) toward the target.
 * @param trooper Owning trooper state.
 * @param dt Delta tick in seconds.
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_TurnTowardTarget_4ABF58(struct stormTrooper_state *trooper, float dt);

/**
 * @brief Signed angle in the XZ plane between two vec3s.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed angle in degrees.
 *
 * Original: StormTrooper.c
 */
double __cdecl stormTrooper_SignedYawDelta_4AC2E3(math_vec3 *a, math_vec3 *b);

/**
 * @brief Variant of SignedYawDelta with an inverted Y sign test.
 * @param a First vector.
 * @param b Second vector (Y component drives the sign).
 * @return Signed angle in degrees.
 *
 * Original: StormTrooper.c
 */
double __cdecl stormTrooper_SignedYawDeltaNegY_4AC388(math_vec3 *a, math_vec3 *b);

/**
 * @brief Swap the trooper's object instance between the run and shoot poses.
 * @param trooper Owning trooper state.
 * @param useRunPose Non-zero -> run pose; zero -> shoot pose.
 *
 * Original: StormTrooper.c
 */
void __cdecl stormTrooper_SwapAnimInstance_4AC3EB(struct stormTrooper_state *trooper, int useRunPose);

#ifdef __cplusplus
}
#endif
