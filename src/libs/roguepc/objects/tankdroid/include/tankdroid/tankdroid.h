#pragma once

/**
 * @file tankdroid.h
 * @brief Public API for tankdroid.lib -- the AI-driven Imperial tank-droid
 *        world entity.
 *
 * Original module: Tankdroid.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;    /* mirrored in tankdroid_internal.h */
struct tankdroid_state;   /* mirrored in tankdroid_internal.h */

/**
 * @brief Per-instance message-object event dispatcher for the tank droid.
 * @param self Owning message_object; self->vars is a tankdroid_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return 1 on every recognized event.
 *
 * Original: Tankdroid.c
 */
int __cdecl tankdroid_HandleMessage_4AC490(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief aiSys per-type init callback: reset the aim/recoil state, load the hit points, start the
 *        target search, register both fire callbacks and set the faction.
 * @param self Owning message_object; registered through an aiSys_attach_init_fn cast (the extra
 *       arguments are not read).
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_OnInit_4AD304(struct message_object *self);

/**
 * @brief Play the one-shot death-explosion SFX.
 * @param xform Droid self-transform.
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_PlayDeathExplosionSfx_4AD4BB(math_pose *xform);

/**
 * @brief Play the one-shot impact SFX on hit.
 * @param xform Droid self-transform.
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_PlayHitSfx_4AD4E3(math_pose *xform);

/**
 * @brief Stop the turret-motor loop if active.
 * @param self Droid state.
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_StopMotorLoopSfx_4AD50B(struct tankdroid_state *self);

/**
 * @brief Start the engine-hum loop.
 * @param self Droid state.
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_StartEngineLoopSfx_4AD535(struct tankdroid_state *self);

/**
 * @brief Stop the engine-hum loop if active.
 * @param self Droid state.
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_StopEngineLoopSfx_4AD570(struct tankdroid_state *self);

/**
 * @brief Primary-fire AI behavior callback (slot 0).
 * @param self Owning message_object.
 * @param aiContext AI behavior context (opaque).
 * @return Always 0.
 */
int __cdecl tankdroid_PrimaryFireCallback_4AD59D(struct message_object *self, int aiContext);

/**
 * @brief Shared fire-projectile worker for primary + secondary anchors.
 * @param self Owning message_object.
 * @param aiContext AI behavior context (opaque).
 * @param isSecondary 0 -> primary anchor "a"; non-zero -> secondary "b".
 * @return Always 0.
 *
 * Original: Tankdroid.c
 */
int __cdecl tankdroid_FireWeaponWorker_4AD5B4(struct message_object *self, int aiContext, int isSecondary);

/**
 * @brief Secondary-fire AI behavior callback (slot 1).
 * @param self Owning message_object.
 * @param aiContext AI behavior context (opaque).
 * @return Always 0.
 */
int __cdecl tankdroid_SecondaryFireCallback_4AD797(struct message_object *self, int aiContext);

/**
 * @brief Per-tick target acquisition via AI button categories.
 * @param self Droid state.
 * @param dt Tick delta (seconds).
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_TickTargetAcquisition_4AD7AE(struct tankdroid_state *self, float dt);

/**
 * @brief Per-tick fire-behavior dispatch when the droid has a valid target.
 * @param self Droid state.
 * @param dt Tick delta (seconds).
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_TickFireBehaviors_4AD7FE(struct tankdroid_state *self, float dt);

/**
 * @brief Per-tick turret + barrel aim solver.
 * @param self Droid state.
 * @param dt Tick delta (seconds).
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_TickTurretAim_4AD8FD(struct tankdroid_state *self, float dt);

/**
 * @brief Signed yaw angle (degrees) between two vectors in the X-Z plane.
 * @param a First direction vector.
 * @param b Second direction vector.
 * @return Signed yaw in degrees.
 *
 * Original: Tankdroid.c
 */
double __cdecl tankdroid_SignedYawXZ_4ADD33(math_vec3 *a, math_vec3 *b);

/**
 * @brief Signed pitch angle (degrees) between two vectors, signed by b.y.
 * @param a First direction vector.
 * @param b Second direction vector.
 * @return Signed pitch in degrees.
 *
 * Original: Tankdroid.c
 */
double __cdecl tankdroid_SignedPitchY_4ADDD8(math_vec3 *a, math_vec3 *b);

/**
 * @brief Start the turret-motor loop if not active.
 * @param self Droid state.
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_StartMotorLoopSfx_4ADE3B(struct tankdroid_state *self);

/**
 * @brief Per-tick barrel-recoil envelope animator.
 * @param self Droid state.
 * @param dt Tick delta (seconds).
 *
 * Original: Tankdroid.c
 */
void __cdecl tankdroid_TickBarrelRecoil_4ADE82(struct tankdroid_state *self, float dt);

#ifdef __cplusplus
}
#endif
