#pragma once

/**
 * @file train.h
 * @brief Public API for train.lib -- the AI-driven ground hover-train world
 *        entity (5 variants: tr_engine / tr_defense / tr_container /
 *        r_tr_engine / r_tr_cargo).
 *
 * Original module: Train.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;   /* mirrored in train_internal.h */
struct train_state;      /* mirrored in train_internal.h */
struct train_aiState;    /* mirrored in train_internal.h */

/**
 * @brief Train message-event dispatcher for worldObjects types 0x2F / 0x30 / 0x31 / 0x34 / 0x35 (the 5
 *        train variants).
 * @param self Owning message_object; self->vars is the train_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload (polymorphic per eventType).
 * @return 1 on every handled case.
 *
 * Original: Train.c
 */
int __cdecl train_HandleMessage_4B0C10(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief aiSys_AttachToCraft callback: init train_aiState + register the variant-specific AI fire
 *        behaviour callbacks.
 * @param self Owning message_object.
 * @param user 224 B AI scratch buffer (the train_aiState).
 *
 * Original: Train.c
 */
void __cdecl train_OnAiAttached_4B2421(struct message_object *self, struct train_aiState *user);

/**
 * @brief Play the train death/explosion-burst one-shot sfx (id 35).
 * @param xform Train world transform.
 * @return snd_PlayOneShot3D voice id, or 0xFFFF on failure.
 *
 * Original: Train.c
 */
void __cdecl train_PlayDeathBurstSfx_4B2916(math_pose *xform);

/**
 * @brief Play the train projectile-impact one-shot sfx (id 42).
 * @param xform Train world transform.
 * @return snd_PlayOneShot3D voice id.
 *
 * Original: Train.c
 */
void __cdecl train_PlayProjectileImpactSfx_4B293E(math_pose *xform);

/**
 * @brief Play the train ion-impact one-shot sfx (id 53).
 * @param xform Train world transform.
 * @return snd_PlayOneShot3D voice id.
 *
 * Original: Train.c
 */
void __cdecl train_PlayIonImpactSfx_4B2966(math_pose *xform);

/**
 * @brief Stop the train motor (turret-tracking) 3D loop source.
 * @param self Owning train_state.
 * @return Not meaningful (callers ignore it).
 *
 * Original: Train.c
 */
void __cdecl train_StopMotorLoop_4B298E(struct train_state *self);

/**
 * @brief Start the train engine-hum 3D loop source (sfx 69, looped).
 * @param self Owning train_state.
 * @return Not meaningful (callers ignore it).
 *
 * Original: Train.c
 */
void __cdecl train_StartEngineLoop_4B29CA(struct train_state *self);

/**
 * @brief Stop the train engine-hum 3D loop source.
 * @param self Owning train_state.
 * @return Not meaningful (callers ignore it).
 *
 * Original: Train.c
 */
void __cdecl train_StopEngineLoop_4B2A79(struct train_state *self);

/**
 * @brief ENGINE-variant primary AI fire callback (laser, anchor "a").
 * @param self Owning message_object.
 * @param itemIdx Sub-anchor index 0..2.
 * @return 0.
 */
int __cdecl train_EngineFirePrimary_4B2AB5(struct message_object *self, int itemIdx);

/**
 * @brief ENGINE-variant secondary AI fire callback (laser, anchor "b").
 * @param self Owning message_object.
 * @param itemIdx Sub-anchor index 0..2.
 * @return 0.
 */
int __cdecl train_EngineFireSecondary_4B2C02(struct message_object *self, int itemIdx);

/**
 * @brief ENGINE-variant missile AI fire callback (heavy missile, anchor "c").
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl train_EngineFireMissile_4B2D49(struct message_object *self, int subCounter);

/**
 * @brief DEFENSE-variant primary AI fire callback wrapper (slot 0).
 * @param self Owning message_object.
 * @param itemIdx Sub-anchor index passed through.
 * @return 0.
 */
int __cdecl train_DefenseFirePrimary_4B2E96(struct message_object *self, int itemIdx);

/**
 * @brief DEFENSE-variant shared dual-anchor fire body.
 * @param self Owning message_object.
 * @param itemIdx Sub-anchor index passed through.
 * @param isSecondary 0 = primary anchor pair; 1 = secondary anchor pair.
 * @return 0.
 *
 * Original: Train.c
 */
int __cdecl train_DefenseFireDualAnchor_4B2EAD(struct message_object *self, int itemIdx, int isSecondary);

/**
 * @brief DEFENSE-variant secondary AI fire callback wrapper (slot 1).
 * @param self Owning message_object.
 * @param itemIdx Sub-anchor index passed through.
 * @return 0.
 */
int __cdecl train_DefenseFireSecondary_4B323A(struct message_object *self, int itemIdx);

/**
 * @brief DEFENSE-variant missile AI fire callback (heavy missile, anchor "c").
 * @param self Owning message_object.
 * @return 0.
 */
int __cdecl train_DefenseFireMissile_4B3251(struct message_object *self, int subCounter);

/**
 * @brief Per-tick AI-cone fire-callback ticker (3 anchor slots).
 * @param self Owning train_state.
 * @param dt Tick delta in seconds.
 *
 * Original: Train.c
 */
void __cdecl train_TickFireCallbacks_4B33F5(struct train_state *self, float dt);

/**
 * @brief Per-tick turret aim solver (variant-discriminated entry point).
 * @param self Owning train_state.
 * @param dt Tick delta in seconds.
 * @return Not meaningful (callers ignore it).
 *
 * Original: Train.c
 */
void __cdecl train_TickTurretAim_4B385E(struct train_state *self, float dt);

/**
 * @brief Signed yaw angle (X-Z plane) from one axis vector to another.
 * @param fromAxis Source axis vector.
 * @param toAxis Target axis vector.
 * @return Signed yaw rotation in degrees.
 *
 * Original: Train.c
 */
double __cdecl train_SignedYawXZ_4B4312(math_vec3 *fromAxis, math_vec3 *toAxis);

/**
 * @brief Signed pitch angle (Y-axis projection) from one axis to another.
 * @param fromAxis Source axis vector.
 * @param toAxis Target axis vector.
 * @return Signed pitch rotation in degrees.
 *
 * Original: Train.c
 */
double __cdecl train_SignedPitchY_4B43B7(math_vec3 *fromAxis, math_vec3 *toAxis);

/**
 * @brief Start the train motor (turret-tracking) 3D loop source (sfx 39).
 * @param self Owning train_state.
 * @return Not meaningful (callers ignore it).
 */
void __cdecl train_StartMotorLoop_4B441A(struct train_state *self);

/**
 * @brief ENGINE-variant turret aim solver inner path (2-iteration).
 * @param self Owning train_state (variantKind ENGINE).
 * @param dt Tick delta in seconds.
 * @return Not meaningful (callers ignore it).
 *
 * Original: Train.c
 */
void __cdecl train_TickTurretAimEngine_4B4473(struct train_state *self, float dt);

/**
 * @brief Per-tick recoil envelope ticker (3 anchor slots).
 * @param self Owning train_state.
 * @param dt Tick delta in seconds.
 *
 * Original: Train.c
 */
void __cdecl train_TickRecoilEnvelope_4B49D4(struct train_state *self, float dt);

/**
 * @brief Walk the coach-link chain and populate state.LinkID[16].
 * @param train Owning train_state (ENGINE or R_TR_ENGINE variant).
 *
 * Original: Train.c
 */
void __cdecl train_WalkCoachChain_4B4ACE(struct train_state *train);

/**
 * @brief Per-tick ping fan-out to each active coach in the chain.
 * @param self Owning train_state (ENGINE or R_TR_ENGINE head).
 *
 * Original: Train.c
 */
void __cdecl train_PingCoachChain_4B4E00(struct train_state *self);

/**
 * @brief Refresh the renderable instance matrix from the state xform.
 * @param self Owning train_state.
 *
 * Original: Train.c
 */
void __cdecl train_RefreshInstMatrix_4B4EE8(struct train_state *self);

/**
 * @brief Per-tick DEBRIS-state descent advance (returns 1 when grounded).
 * @param train Owning train_state.
 * @param dt Tick delta in seconds.
 * @return 1 when the debris has grounded; 0 otherwise.
 *
 * Original: Train.c
 */
char __cdecl train_TickDebrisDescent_4B5453(struct train_state *train, float dt);

/**
 * @brief Swap the train's renderable inst to a destroyed-coach model.
 * @param self Owning train_state (variant != ENGINE and != R_TR_ENGINE).
 *
 * Original: Train.c
 */
void __cdecl train_SwapToDestroyedModel_4B56A5(struct train_state *self);

/**
 * @brief Spawn 3 falling-smoke particle emitters bound to the engine anchor.
 * @param self Owning train_state (in DYING state).
 *
 * Original: Train.c
 */
void __cdecl train_SpawnSmokeEmitters_4B5760(struct train_state *self);

/**
 * @brief Binary-parity stub (empty body); retail-stripped debug hook.
 *
 * Original: Train.c
 */
void __cdecl train_null_4B5910(struct train_state *self);

/**
 * @brief Per-tick sine-wave Y-axis bob along the spline-followed path.
 * @param self Owning train_state.
 * @param dt Tick delta in seconds.
 *
 * Original: Train.c
 */
void __cdecl train_TickSplineBob_4B5915(struct train_state *self, float dt);

/**
 * @brief Trigger a player-callout speech line when the train is hit.
 * @param self Owning train_state.
 * @param projectileMsg Projectile hit-message tuple.
 *
 * Original: Train.c
 */
void __cdecl train_OnHitPlaySpeech_4B59A0(struct train_state *self, uint16_t *projectileMsg);

#ifdef __cplusplus
}
#endif
