#pragma once

/**
 * @file atst.h
 * @brief Public API for atst.lib -- the AI-driven Imperial AT-ST walker world
 *        entity.
 *
 * Original module: ATST.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;
struct atst_object_vars;    /* defined in atst_internal.h */

/**
 * @brief Per-instance message-object event dispatcher for the AT-ST walker.
 * @param self Owning message_object; self->vars is an atst_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return Always 1.
 *
 * Original: ATST.c
 */
int __cdecl atst_HandleMessage_492BC0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief onInit callback run by aiSys_AttachToCraft: loads the hit points, tracking speed, target
 *        search, fire callback and faction.
 * @param self Owning message_object.
 *
 * Original: ATST.c
 */
void __cdecl atst_OnInit_494365(struct message_object *self);

/**
 * @brief Play the AT-ST hit-spark one-shot SFX at the chassis position.
 * @param xform AT-ST chassis xform.
 *
 * Original: ATST.c
 */
void __cdecl atst_PlayHitSound_4944CA(math_pose *xform);

/**
 * @brief Stop the cannon-charge looping audio source.
 * @param atst AT-ST instance state.
 *
 * Original: ATST.c
 */
void __cdecl atst_StopChargeLoop_4944F2(struct atst_object_vars *atst);

/**
 * @brief Advance the footstep cycle by one tick; fire foot SFX on wrap.
 * @param atst AT-ST instance state.
 * @param dt Frame delta in seconds.
 * @param skipFootSfx Non-zero suppresses the foot-impact SFX.
 *
 * Original: ATST.c
 */
void __cdecl atst_TickFootSteps_49451F(struct atst_object_vars *atst, float dt, char skipFootSfx);

/**
 * @brief Play one chassis foot-step sound (variant A).
 * @param xform AT-ST chassis xform.
 *
 * Original: ATST.c
 */
void __cdecl atst_PlayFootStepA_494667(math_pose *xform);

/**
 * @brief Play one chassis foot-step sound (variant B).
 * @param xform AT-ST chassis xform.
 *
 * Original: ATST.c
 */
void __cdecl atst_PlayFootStepB_49468F(math_pose *xform);

/**
 * @brief Fire one chin-blaster bolt; registered as the AI behavior callback.
 * @param self Owning message_object.
 * @param subCounter Callback sub counter (0 = first shot, muzzle a; non-zero = second shot, muzzle b).
 * @return Always 0.
 */
int __cdecl atst_FireProjectile_4946B7(struct message_object *self, int subCounter);

/**
 * @brief Advance the AI target-search state by one tick.
 * @param atst AT-ST instance state.
 * @param dt Frame delta in seconds.
 *
 * Original: ATST.c
 */
void __cdecl atst_TickTargetSearch_494804(struct atst_object_vars *atst, float dt);

/**
 * @brief Test whether the current AI target lies within the chin-blaster cone.
 * @param atst AT-ST instance state.
 * @return Non-zero if the target is inside the cone.
 *
 * Original: ATST.c
 */
char __cdecl atst_IsTargetInSecondaryCone_494854(struct atst_object_vars *atst);

/**
 * @brief Slew the head + chin turret toward the current AI target by one tick.
 * @param atst AT-ST instance state.
 * @param dt Frame delta in seconds.
 *
 * Original: ATST.c
 */
void __cdecl atst_TickTurretAim_4948FB(struct atst_object_vars *atst, float dt);

/**
 * @brief Signed yaw angle (degrees) between two direction vectors.
 * @param a First direction vector.
 * @param b Second direction vector.
 * @return Angle in degrees, range [-180, 180]; sign from cross(a,b).y.
 *
 * Original: ATST.c
 */
double __cdecl atst_SignedYawBetween_494D61(math_vec3 *a, math_vec3 *b);

/**
 * @brief Signed pitch angle (degrees) between two direction vectors.
 * @param a First direction vector.
 * @param b Second direction vector.
 * @return Angle in degrees, range [-180, 180]; sign from b->y.
 *
 * Original: ATST.c
 */
double __cdecl atst_SignedPitchBetween_494E06(math_vec3 *a, math_vec3 *b);

/**
 * @brief Start the cannon-charge looping audio source.
 * @param atst AT-ST instance state.
 *
 * Original: ATST.c
 */
void __cdecl atst_StartChargeLoop_494E69(struct atst_object_vars *atst);

/**
 * @brief Destroy the live chassis and spawn the explosion FX cascade.
 * @param atst AT-ST instance state being destroyed.
 *
 * Original: ATST.c
 */
void __cdecl atst_Destruct_494EB3(struct atst_object_vars *atst);

/**
 * @brief Play one death-explosion sound at the chassis position.
 * @param xform AT-ST chassis xform.
 *
 * Original: ATST.c
 */
void __cdecl atst_PlayDeathSound_4952AF(math_pose *xform);

/**
 * @brief Advance the muzzle-flash intensity envelope by one tick.
 * @param atst AT-ST instance state.
 * @param dt Frame delta in seconds.
 *
 * Original: ATST.c
 */
void __cdecl atst_TickMuzzleFlash_4952D7(struct atst_object_vars *atst, float dt);

/**
 * @brief Apply a pending walk-mode transition to the gait state machine.
 * @param atst AT-ST instance state.
 *
 * Original: ATST.c
 */
void __cdecl atst_CommitAnimTransition_49536C(struct atst_object_vars *atst);

#ifdef __cplusplus
}
#endif
