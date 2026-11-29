#pragma once

/**
 * @file attackCraft.h
 * @brief Public API for attackCraft.lib -- the AI-driven attack-craft water
 *        entity (assault_boat / waveskimmer subtypes).
 *
 * Original module: AttackCraft.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;   /* mirrored in attackCraft_internal.h */
struct acraft_state;     /* mirrored in attackCraft_internal.h */

/**
 * @brief message_object dispatcher for assault_boat + waveskimmer.
 * @param self Owning message_object; self->vars is acraft_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return Always 1 (event consumed).
 */
int __cdecl attackCraft_HandleMessage_495570(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief One-shot onInit callback run by aiSys_AttachToCraft_40AC10: resets the state machine and
 *        turret/recoil state, caches the move and tracking speeds (asserted > 0), loads the hit points,
 *        sets the faction, starts the target search and registers the fire callbacks.
 * @param self Owning message_object; self->vars is the acraft_state.
 */
void __cdecl attackCraft_OnInit_4966CD(struct message_object *self);

/**
 * @brief Play the per-subtype damage-hit one-shot 3D SFX.
 * @param acraft Owning acraft_state.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_PlayDamageHitSfx_4969AB(struct acraft_state *acraft);

/**
 * @brief Begin the per-craft 3D engine-audio loop.
 * @param acraft Owning acraft_state.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_StartAudioLoop_496A15(struct acraft_state *acraft);

/**
 * @brief Stop the per-craft 3D engine-audio loop.
 * @param acraft Owning acraft_state.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_StopAudioLoop_496ABC(struct acraft_state *acraft);

/**
 * @brief AI fire callback for assault_boat (subtype 0) -- channel A.
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl attackCraft_AssaultBoatAiBehaviorA_496AE9(struct message_object *self);

/**
 * @brief AI fire callback for assault_boat (subtype 0) -- channel B.
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl attackCraft_AssaultBoatAiBehaviorB_496D21(struct message_object *self);

/**
 * @brief AI fire callback for waveskimmer (subtype 1) -- fused channels.
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl attackCraft_WaveskimmerAiBehavior_496E3E(struct message_object *self);

/**
 * @brief Per-tick fire-callback dispatcher (one tick per turret slot).
 * @param acraft Owning acraft_state.
 * @param dt Tick delta in seconds.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_TickFireCallbacks_497022(struct acraft_state *acraft, float dt);

/**
 * @brief Per-tick turret-aim update (slerp toward target + clamp).
 * @param acraft Owning acraft_state.
 * @param dt Tick delta in seconds.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_TickTurretAim_49718C(struct acraft_state *acraft, float dt);

/**
 * @brief Signed yaw angle (degrees) from a to b in the xz-plane.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed yaw angle in degrees.
 *
 * Original: AttackCraft.c
 */
double __cdecl attackCraft_SignedYawAngle_497AED(math_vec3 *a, math_vec3 *b);

/**
 * @brief Signed pitch angle (degrees) from a to b.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed pitch angle in degrees.
 *
 * Original: AttackCraft.c
 */
double __cdecl attackCraft_SignedPitchAngle_497B92(math_vec3 *a, math_vec3 *b);

/**
 * @brief Per-channel recoil-envelope advance.
 * @param acraft Owning acraft_state.
 * @param dt Tick delta in seconds.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_TickRecoilEnvelope_497BF5(struct acraft_state *acraft, float dt);

/**
 * @brief Per-tick composition of HOB part matrices (turret aim).
 * @param acraft Owning acraft_state.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_TickPartMatrices_497CFF(struct acraft_state *acraft);

/**
 * @brief Per-tick sinusoidal body wobble (vertical bob).
 * @param acraft Owning acraft_state.
 * @param dt Tick delta in seconds.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_TickBodyWobble_498252(struct acraft_state *acraft, float dt);

/**
 * @brief Spawn the per-subtype destruction visual + sound effects.
 * @param acraft Owning acraft_state.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_SpawnDeathFx_498349(struct acraft_state *acraft);

/**
 * @brief Play the per-subtype destruction one-shot 3D SFX.
 * @param acraft Owning acraft_state.
 *
 * Original: AttackCraft.c
 */
void __cdecl attackCraft_PlayDeathSfx_4987AB(struct acraft_state *acraft);

#ifdef __cplusplus
}
#endif
