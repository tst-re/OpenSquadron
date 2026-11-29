#pragma once

/**
 * @file gunTurret.h
 * @brief Public API for gunTurret.lib -- the AI-driven emplaced gun-turret
 *        world entity (i_gtu / i_mtu / megaturret / r_tur / b_ttu variants).
 *
 * Original module: GunTurret.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"
#include "message/message.h"   /* enum message_event_type */

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;         /* mirrored in gunTurret_internal.h */
struct gturret_object_vars;    /* mirrored in gunTurret_internal.h */

/**
 * @brief Per-instance message-object event dispatcher for all five turret variants.
 * @param self Owning message_object; self->vars is a gturret_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return 1 for every event.
 */
int __cdecl gunTurret_HandleMessage_49D9A0(struct message_object *self, enum message_event_type eventType, void *data);

/**
 * @brief One-shot AI initialisation callback wired by aiSys_AttachToCraft (aiSys_attach_init_fn).
 * @param self Owning message_object; self->vars is a gturret_object_vars.
 * @param typeState AiVars type state (not read).
 * @param forcedOverrideArgs Override arguments (not read).
 */
void __cdecl gunTurret_AiInitCallback_49EFDE(struct message_object *self, void *typeState, int *forcedOverrideArgs);

/**
 * @brief Play the turret death one-shot SFX (sound 38) at a pose.
 * @param pose Source pose (position and velocity).
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_PlayDeathSfx_49F2C8(math_pose *pose);

/**
 * @brief Play the turret hit one-shot SFX (sound 42) at a pose.
 * @param pose Source pose (position and velocity).
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_PlayHitSfx_49F2F0(math_pose *pose);

/**
 * @brief Stop the turret's motor-loop sound if currently playing.
 * @param state Owning gturret_object_vars.
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_StopMotorLoop_49F318(struct gturret_object_vars *state);

/**
 * @brief AI fire behavior: default dual-barrel laser (variants 0, 2).
 * @param self Owning message_object.
 * @param subCounter Behaviour sub counter passed by the AI (not read).
 * @return 0 always.
 */
int __cdecl gunTurret_FireDualLaserDefault_49F345(struct message_object *self, int subCounter);

/**
 * @brief AI fire behavior: r_tur single-barrel laser (variant 3).
 * @param self Owning message_object.
 * @param subCounter Behaviour sub counter passed by the AI (not read).
 * @return 0 always.
 */
int __cdecl gunTurret_FireLaserSingleRTur_49F4A4(struct message_object *self, int subCounter);

/**
 * @brief AI fire behavior: i_mtu heavy-missile launcher (variant 1).
 * @param self Owning message_object.
 * @param subCounter Behaviour sub counter passed by the AI (not read).
 * @return 1 when the fire drained the last shot (the AI then clears the callback); 0 otherwise.
 */
int __cdecl gunTurret_FireMissilesIMTU_49F557(struct message_object *self, int subCounter);

/**
 * @brief AI fire behavior: b_ttu hybrid missile-or-laser (variant 4).
 * @param self Owning message_object.
 * @param subCounter Behaviour sub counter passed by the AI (not read).
 * @return 0 always.
 */
int __cdecl gunTurret_FireMissilesBTTU_49F97A(struct message_object *self, int subCounter);

/**
 * @brief Begin / refresh AI target search; mark the turret alive-tracking.
 * @param state Owning gturret_object_vars.
 * @param dt Tick delta in seconds.
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_BeginAiTargetSearch_49FEA5(struct gturret_object_vars *state, float dt);

/**
 * @brief Slew the turret barrels toward the AI's current target.
 * @param state Owning gturret_object_vars.
 * @param dt Tick delta in seconds (drives the angular speed cap).
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_SlewBarrelsToTarget_49FED5(struct gturret_object_vars *state, float dt);

/**
 * @brief Signed horizontal angle between two vectors, signed by cross.y.
 * @param reference Reference direction vector.
 * @param target Target direction vector.
 * @return Signed angle in degrees.
 *
 * Original: GunTurret.c
 */
double __cdecl gunTurret_HorizAngleByCrossSign_4A02F4(math_vec3 *reference, math_vec3 *target);

/**
 * @brief Signed horizontal angle between two vectors, signed by target.y.
 * @param reference Reference direction vector.
 * @param target Target direction vector.
 * @return Signed angle in degrees.
 *
 * Original: GunTurret.c
 */
double __cdecl gunTurret_HorizAngleByTargetYSign_4A0399(math_vec3 *reference, math_vec3 *target);

/**
 * @brief Start the turret's motor-loop sound if not already playing.
 * @param state Owning gturret_object_vars.
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_StartMotorLoop_4A03FC(struct gturret_object_vars *state);

/**
 * @brief Replace the alive HOB model with the destroyed-variant model.
 * @param state Owning gturret_object_vars.
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_SwapToDestroyedModel_4A0452(struct gturret_object_vars *state);

/**
 * @brief Advance the muzzle-recoil cosmetic envelope by one frame.
 * @param state Owning gturret_object_vars.
 * @param dt Tick delta (multiplied by 4 by the caller).
 *
 * Original: GunTurret.c
 */
void __cdecl gunTurret_AdvanceRecoilEnvelope_4A0588(struct gturret_object_vars *state, float dt);

#ifdef __cplusplus
}
#endif
