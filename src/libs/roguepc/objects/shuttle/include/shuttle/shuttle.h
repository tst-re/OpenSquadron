#pragma once

/**
 * @file shuttle.h
 * @brief Public API for shuttle.lib -- the AI-driven shuttle craft driver
 *        (imp_shuttle / v_hls_hi heavy lifter / mshuttle boss / raptor).
 *
 * Original module: Shuttle.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;     /* message/message.h */
enum message_event_type;   /* message/message.h */
struct shuttle_state;      /* shuttle_internal.h */

/**
 * @brief Message handler of the shuttle family.
 * @param self Owning message object; self->vars is a shuttle_state.
 * @param eventType Message event type.
 * @param data Event payload.
 * @return Always 1.
 *
 * Original: Shuttle.c
 */
int __cdecl shuttle_HandleMessage_4A7A20(struct message_object *self, enum message_event_type eventType, void *data);

/**
 * @brief AI attach callback: mode / muzzle reset, hit points, faction, target search and the variant's
 *        fire callbacks.
 * @param self Owning message object (self->vars is the shuttle_state).
 */
void __cdecl shuttle_OnInit_4A9295(struct message_object *self);

/**
 * @brief Fire callback of the imp_shuttle (variant 0): alternating twin laser.
 * @param self Owning message object.
 * @param subCounter Behavior-callback sub counter (0 first shot, nonzero second).
 * @return Always 0.
 */
int __cdecl shuttle_ImpShuttleFireLaser_4A955E(struct message_object *self, int subCounter);

/**
 * @brief Fire callback of the heavy lifter and the boss shuttle (variants 1, 2).
 * @param self Owning message object.
 * @param subCounter Behavior-callback sub counter.
 * @return Always 0.
 */
int __cdecl shuttle_HeavyFireLaser_4A971F(struct message_object *self, int subCounter);

/**
 * @brief Missile fire callback of the boss shuttle (variant 2).
 * @param self Owning message object.
 * @return Always 0.
 */
int __cdecl shuttle_BossFireMissile_4A990E(struct message_object *self);

/**
 * @brief Plays the death explosion one-shot at the craft.
 * @param state Shuttle state.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_PlayDeathExplosionSfx_4A9A7A(struct shuttle_state *state);

/**
 * @brief Plays the damage-hit one-shot at the craft.
 * @param state Shuttle state.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_PlayHitSfx_4A9AD7(struct shuttle_state *state);

/**
 * @brief Starts the engine loop source in state->engineLoop.
 * @param state Shuttle state.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_StartEngineLoop_4A9B34(struct shuttle_state *state);

/**
 * @brief Plays the wing deploy servo one-shot (silent for the raptor).
 * @param state Shuttle state.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_PlayWingDeploySfx_4A9BB7(struct shuttle_state *state);

/**
 * @brief Plays the wing fold servo one-shot (silent for the raptor).
 * @param state Shuttle state.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_PlayWingFoldSfx_4A9BEF(struct shuttle_state *state);

/**
 * @brief Advances the cosine-eased wing deploy animation.
 * @param state Shuttle state.
 * @param dt Tick delta.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_UpdateWingDeploy_4A9C27(struct shuttle_state *state, float dt);

/**
 * @brief Starts the death sequence (ion fall for weapon class 12, else explosion).
 * @param state Shuttle state.
 * @param projectileMsgId Killing projectile id (unused).
 * @param senderTargetMsgId Sender id of the hit (unused).
 * @param weaponClass Weapon class of the killing hit.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_BeginDeath_4A9D3F(struct shuttle_state *state, uint16_t projectileMsgId,
                                      uint16_t senderTargetMsgId, int weaponClass);

/**
 * @brief Ion-disabled fall tick (mode 2).
 * @param state Shuttle state.
 * @param dt Tick delta.
 *
 * Original: Shuttle.c
 */
void __cdecl shuttle_TickDisabledFall_4AA13E(struct shuttle_state *state, float dt);

#ifdef __cplusplus
}
#endif
