#pragma once

/**
 * @file probeDroid.h
 * @brief Public API for probeDroid.lib -- the AI-driven "probe_droid" hovering
 *        reconnaissance-droid entity (wander / hover / fall / explode states).
 *
 * Original module: ProbeDroid.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;      /* mirrored in probeDroid_internal.h */
struct probeDroid_state;    /* mirrored in probeDroid_internal.h */

/**
 * @brief Message-handler dispatcher for the AI-driven probe droid prop.
 * @param self Owning message_object; self->vars is a probeDroid_state.
 * @param eventType message_event_type enum value.
 * @param data Case-multiplexed per-event payload.
 * @return Always 1 (handler-completion sentinel).
 */
int __cdecl probeDroid_HandleMessage_4A2FD0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Begin the alive-state 3D-loop hum SFX on the droid's audio source.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_StartHumLoop_4A41E3(struct probeDroid_state *droid);

/**
 * @brief Play the projectile-hit one-shot SFX at the droid's position.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PlayHitSfx_4A4214(struct probeDroid_state *droid);

/**
 * @brief Play the damage / explosion one-shot SFX at the droid's position.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PlayDamageSfx_4A423C(struct probeDroid_state *droid);

/**
 * @brief Play the water-impact one-shot SFX at the droid's position.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PlayWaterDeathSfx_4A4264(struct probeDroid_state *droid);

/**
 * @brief Play the player-collision-kill one-shot SFX at the droid's position.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PlayPlayerKillSfx_4A428C(struct probeDroid_state *droid);

/**
 * @brief Periodic proximity-ping SFX when near the nearest player-craft entity.
 * @param droid Owning probe-droid state.
 * @param dt Tick delta in seconds.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_TickProximityHum_4A42B4(struct probeDroid_state *droid, float dt);

/**
 * @brief aiSys per-type init callback: seed AI state + register behavior.
 * @param self Owning message_object; self->vars is a probeDroid_state.
 */
void __cdecl probeDroid_OnInit_4A4394(struct message_object *self);

/**
 * @brief Behavior callback: aim, faction-test, and fire laser variant 3.
 * @param self Owning message_object; self->vars is a probeDroid_state.
 * @return Always 0 (return value unused by aiSys).
 */
int __cdecl probeDroid_WeaponFireCallback_4A44F8(struct message_object *self);

/**
 * @brief Play the laser-fire one-shot SFX at the droid's position.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PlayWeaponFireSfx_4A4679(struct probeDroid_state *droid);

/**
 * @brief Target-pick tick: ask aiSys to re-evaluate target candidates.
 * @param droid Owning probe-droid state.
 * @param dt Tick delta in seconds.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PickTargetTick_4A46A1(struct probeDroid_state *droid, float dt);

/**
 * @brief Advance the AI behavior callback if a target is in the secondary cone.
 * @param droid Owning probe-droid state.
 * @param dt Tick delta in seconds.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_TickBehaviorIfInCone_4A46D3(struct probeDroid_state *droid, float dt);

/**
 * @brief Pick a fresh wander destination within the home volume.
 * @param droid Owning probe-droid state.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_PickWanderDestination_4A4707(struct probeDroid_state *droid);

/**
 * @brief Advance position / orientation per state-machine state.
 * @param droid Owning probe-droid state.
 * @param dt Tick delta in seconds.
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_TickMovement_4A4886(struct probeDroid_state *droid, float dt);

/**
 * @brief Advance the cyclic hover-pulse animation by one tick.
 * @param droid Owning probe-droid state.
 * @param dt Tick delta in seconds (unused; the pulse is frame-based).
 *
 * Original: ProbeDroid.c
 */
void __cdecl probeDroid_TickHoverPulse_4A4CC9(struct probeDroid_state *droid, float dt);

#ifdef __cplusplus
}
#endif
