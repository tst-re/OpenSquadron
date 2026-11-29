#pragma once

/**
 * @file genericVehicle.h
 * @brief Public API for genericVehicle.lib -- the AI-driven generic NPC ground
 *        vehicle entity (spline-follower with per-type engine/hit/death FX).
 *
 * Original module: GenericVehicle.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;      /* mirrored in genericVehicle_internal.h */
struct genv_object_vars;    /* mirrored in genericVehicle_internal.h */

/**
 * @brief Per-instance message dispatcher for the generic NPC vehicle entity.
 * @param self Owning message_object; self->vars is a genv_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer (at SPAWN: genv_def *).
 * @return Always 1 (message-dispatcher ABI ignores the value).
 */
int __cdecl genericVehicle_HandleMessage_49C5F0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief One-shot onInit callback run by aiSys_AttachToCraft_40AC10: resets the state machine, caches
 *        movespeed (asserted > 0), loads the hit points and sets the faction.
 * @param self Owning message_object; self->vars is the genv_object_vars.
 * @details Installed as the onInit callback of aiSys_AttachToCraft_40AC10.
 */
void __cdecl genericVehicle_OnInit_49D057(struct message_object *self);

/**
 * @brief Play the per-type 3D death sound at the dying vehicle's position.
 * @param genv Dying vehicle state.
 *
 * Original: GenericVehicle.c
 */
void __cdecl genericVehicle_PlayDeathSound_49D0E9(struct genv_object_vars *genv);

/**
 * @brief Play the per-type 3D hit/damage sound (shared cue id 42).
 * @param genv Vehicle taking the hit.
 *
 * Original: GenericVehicle.c
 */
void __cdecl genericVehicle_PlayHitSound_49D1DD(struct genv_object_vars *genv);

/**
 * @brief Spawn the per-type looping 3D engine-drone audio source.
 * @param genv Spawning vehicle.
 *
 * Original: GenericVehicle.c
 */
void __cdecl genericVehicle_StartEngineSound_49D2D1(struct genv_object_vars *genv);

/**
 * @brief Stop the per-vehicle engine looping audio source (idempotent).
 * @param genv Vehicle whose engine audio is torn down.
 *
 * Original: GenericVehicle.c
 */
void __cdecl genericVehicle_StopEngineSound_49D404(struct genv_object_vars *genv);

/**
 * @brief Per-tick sinusoidal wobble: advance phase, add rotated local-Y offset.
 * @param genv Per-instance state.
 * @param dt Tick delta in seconds.
 *
 * Original: GenericVehicle.c
 */
void __cdecl genericVehicle_TickBob_49D42E(struct genv_object_vars *genv, float dt);

/**
 * @brief Spawn the per-type death visual (shockwave + debris + smoke).
 * @param genv Dying vehicle.
 *
 * Original: GenericVehicle.c
 */
void __cdecl genericVehicle_SpawnDeathExplosion_49D510(struct genv_object_vars *genv);

#ifdef __cplusplus
}
#endif
