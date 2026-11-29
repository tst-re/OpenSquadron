#pragma once

/**
 * @file convoy.h
 * @brief Public API for convoy.lib -- the AI-driven ground-convoy world entity
 *        (reb_transport / cargo_v01 / r_combat variants).
 *
 * Original module: Convoy.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;       /* mirrored in convoy_internal.h */
struct convoy_object_vars;   /* mirrored in convoy_internal.h */

/**
 * @brief Per-level reset hook: clears the player-taunt-speech cooldown.
 */
void __cdecl convoy_ResetTauntCooldown_498820(void);

/**
 * @brief Convoy object message callback: lifecycle + per-event dispatch.
 * @param self Owning message_object; self->vars is convoy_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return 1 on every handled case.
 *
 * Original: Convoy.c
 */
int __cdecl convoy_MessageCallback_49882F(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief AI-tier attach callback wired by aiSys_AttachToCraft.
 * @param self Owning message_object.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_OnAiAttach_499AE0(struct message_object *self);

/**
 * @brief Play the type-keyed convoy destruction explosion 3D SFX.
 * @param vars Convoy vars; the world position is read from them.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_PlayDestructionSfx_499E1A(struct convoy_object_vars *vars);

/**
 * @brief Play the convoy hit / light-damage 3D SFX.
 * @param vars Per-instance convoy state.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_PlayHitSfx_499EAF(struct convoy_object_vars *vars);

/**
 * @brief Stop the convoy turret-side 3D audio loop if active.
 * @param vars Per-instance convoy state.
 * @return Low byte of source-slot pointer (vestigial).
 *
 * Original: Convoy.c
 */
void __cdecl convoy_StopTurretAudio_499F44(struct convoy_object_vars *vars);

/**
 * @brief Start the convoy engine-audio loop with per-type volume/falloff.
 * @param vars Per-instance convoy state.
 * @return Pass-through of snd_StartLoopSource3D return code.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_StartEngineAudio_499F77(struct convoy_object_vars *vars);

/**
 * @brief Stop the convoy engine-audio loop if active.
 * @param vars Per-instance convoy state.
 * @return Low byte of vars pointer (vestigial).
 *
 * Original: Convoy.c
 */
void __cdecl convoy_StopEngineAudio_49A040(struct convoy_object_vars *vars);

/**
 * @brief AI fire behaviour callback for convoyType 0 (reb_transport).
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl convoy_AiBehaviorFireOnTarget_49A06D(struct message_object *self, int subCounter);

/**
 * @brief AI fire behaviour callback for convoyType 1 (cargo_v01).
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl convoy_AiBehaviorTurretFire_Cargo_49A199(struct message_object *self, int subCounter);

/**
 * @brief AI dual-turret fire behaviour callback for convoyType 2 (r_combat).
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl convoy_AiBehaviorTurretFire_CombatDual_49A2C5(struct message_object *self, int subCounter);

/**
 * @brief AI primary-turret fire behaviour callback for convoyType 2 (r_combat).
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl convoy_AiBehaviorTurretFire_Combat_49A445(struct message_object *self, int subCounter);

/**
 * @brief Per-tick hardpoint targeting: fire secondary AI callbacks in-cone.
 * @param vars Per-instance convoy state.
 * @param dt Tick delta in seconds.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_TickHardpointTargeting_49A571(struct convoy_object_vars *vars, float dt);

/**
 * @brief Per-tick hardpoint aim toward the AI target (clamped).
 * @param vars Per-instance convoy state.
 * @param dt Tick delta in seconds.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_UpdateHardpointAim_49A67E(struct convoy_object_vars *vars, float dt);

/**
 * @brief Signed XZ-plane yaw angle (degrees) from a to b.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed angle in degrees.
 *
 * Original: Convoy.c
 */
double __cdecl convoy_GetSignedYawAngleXZ_49ACAE(math_vec3 *a, math_vec3 *b);

/**
 * @brief Signed pitch angle (degrees) from a to b, signed by b.y.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed angle in degrees.
 *
 * Original: Convoy.c
 */
double __cdecl convoy_GetSignedPitchAngle_49AD53(math_vec3 *a, math_vec3 *b);

/**
 * @brief Start the convoy turret-side audio loop if not already active.
 * @param vars Per-instance convoy state.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_StartTurretAudio_49ADB6(struct convoy_object_vars *vars);

/**
 * @brief Per-tick muzzle-flash phase + alpha update for both hardpoints.
 * @param vars Per-instance convoy state.
 * @param dt Tick delta in seconds.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_TickMuzzleFlash_49AE85(struct convoy_object_vars *vars, float dt);

/**
 * @brief Update the 4 hardpoint anchor matrices + refresh the compact xform.
 * @param vars Per-instance convoy state.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_UpdateAnchorTransforms_49AFA0(struct convoy_object_vars *vars, float dtUnused);

/**
 * @brief Advance the idle body-wobble bob and apply the Y position offset.
 * @param vars Per-instance convoy state.
 * @param dt Tick delta in seconds.
 *
 * Original: Convoy.c
 */
void __cdecl convoy_TickWobble_49B336(struct convoy_object_vars *vars, float dt);

#ifdef __cplusplus
}
#endif
