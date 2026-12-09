#pragma once

/**
 * @file atpt.h
 * @brief Public API for atpt.lib -- the AI-driven AT-PT walker world entity.
 *
 * Original module: ATPT.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;
struct atpt_object_vars;    /* defined in atpt_internal.h */

/**
 * @brief Reset AT-PT module-private state at level start (speech throttle).
 */
void __cdecl atpt_ResetModuleState_4906C0(void);

/**
 * @brief AT-PT walker message-event handler.
 * @param self Owning message_object; self->vars is an atpt_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return Always 1.
 *
 * Original: ATPT.c
 */
int __cdecl atpt_HandleMessage_4906CF(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief onInit callback run by aiSys_AttachToCraft: loads the hit points, tracking speed, target
 *        search, gun callback and faction.
 * @param self Owning message_object.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_OnInit_491E4F(struct message_object *self);

/**
 * @brief Play the AT-PT destruction one-shot SFX at the given transform.
 * @param xform World transform.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_PlayDeathSfx_491FDD(math_pose *xform);

/**
 * @brief Play the AT-PT non-fatal hit one-shot SFX at the given transform.
 * @param xform World transform.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_PlayHitSfx_492005(math_pose *xform);

/**
 * @brief Advance the AT-PT walk-cycle phase by one tick; dispatch footfall SFX.
 * @param self Walker state vars.
 * @param dt Tick delta in seconds.
 * @param suppressSfx Non-zero advances phase without firing the SFX.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_AdvanceFootfallPhase_49202D(struct atpt_object_vars *self, float dt, uint8_t suppressSfx);

/**
 * @brief Play the light AT-PT footfall SFX at the given transform.
 * @param xform World transform.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_PlayFootfallLight_492155(math_pose *xform);

/**
 * @brief Play the heavy AT-PT footfall SFX at the given transform.
 * @param xform World transform.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_PlayFootfallHeavy_49217D(math_pose *xform);

/**
 * @brief AI behavior callback firing the AT-PT gun at acquired targets.
 * @param self Owning message_object.
 * @param itemIdx Multi-fire callback index; 0 = burst start.
 * @return Always 0.
 */
int __cdecl atpt_FireGunCallback_4921A5(struct message_object *self, int itemIdx);

/**
 * @brief Per-tick target-search dispatcher for the AT-PT.
 * @param self Walker state vars.
 * @param dt Tick delta in seconds.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_TickTargetAcquire_4922BB(struct atpt_object_vars *self, float dt);

/**
 * @brief Test whether the current target lies inside the turret firing cone.
 * @param self Walker state vars.
 * @return 1 when the target is inside the cone, 0 otherwise.
 *
 * Original: ATPT.c
 */
char __cdecl atpt_TestTargetInCone_49230A(struct atpt_object_vars *self);

/**
 * @brief Per-tick turret aim update for the AT-PT.
 * @param self Walker state vars.
 * @param dt Tick delta in seconds.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_TickTurretAim_4923B1(struct atpt_object_vars *self, float dt);

/**
 * @brief Signed angle (degrees) between two vectors projected onto the XZ plane.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed angle in degrees in [-180, 180].
 *
 * Original: ATPT.c
 */
double __cdecl atpt_SignedAngleXz_49280C(const math_vec3 *a, const math_vec3 *b);

/**
 * @brief Signed angle (degrees) between two vectors, sign from b->y.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed angle in degrees in [-180, 180].
 *
 * Original: ATPT.c
 */
double __cdecl atpt_SignedAngleByYSign_4928B1(const math_vec3 *a, const math_vec3 *b);

/**
 * @brief Advance the muzzle-flash pulse phase by one tick.
 * @param self Walker state vars.
 * @param dt Tick delta in seconds.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_TickMuzzleFlashPulse_492914(struct atpt_object_vars *self, float dt);

/**
 * @brief Apply a pending walk / start / stop animation transition request.
 * @param self Walker state vars.
 *
 * Original: ATPT.c
 */
void __cdecl atpt_ApplyAnimTransition_4929A9(struct atpt_object_vars *self);

#ifdef __cplusplus
}
#endif
