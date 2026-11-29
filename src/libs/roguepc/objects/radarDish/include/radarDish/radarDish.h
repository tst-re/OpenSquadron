#pragma once

/**
 * @file radarDish.h
 * @brief Public API for radarDish.lib -- the AI-driven "b_lrsp" radar-dish
 *        ground-emplacement entity (rotating pedestal + tracking antenna).
 *
 * Original module: radardish.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;      /* mirrored in radarDish_internal.h */
struct rdish_object_vars;   /* mirrored in radarDish_internal.h */

/**
 * @brief Five-event message-vtable dispatcher for the radarDish entity.
 * @param self Owning message_object; self->vars is a rdish_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Polymorphic per-event payload.
 * @return Always 1 (event acknowledged).
 */
int __cdecl radarDish_HandleMessage_4A4DC0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief aiSys onInit callback, run synchronously by aiSys_AttachToCraft_40AC10 during INIT.
 * @param self Owning message_object (radarDish spawn).
 */
void __cdecl radarDish_AiPostAttachCallback_4A5B00(struct message_object *self);

/**
 * @brief Play the radar-dish death-explosion sfx at the spawn position.
 * @param xform Owning radarDish transform.
 *
 * Original: radardish.c
 */
void __cdecl radarDish_PlayDeathExplosionSfx_4A5BC0(math_pose *xform);

/**
 * @brief Play the radar-dish hit / projectile-impact sfx at the spawn position.
 * @param xform Owning radarDish transform.
 *
 * Original: radardish.c
 */
void __cdecl radarDish_PlayHitSfx_4A5BE8(math_pose *xform);

/**
 * @brief Stop the tracking-hum loop sfx if currently playing.
 * @param vars Owning radarDish per-spawn state.
 *
 * Original: radardish.c
 */
void __cdecl radarDish_StopTrackingLoopSfx_4A5C10(struct rdish_object_vars *vars);

/**
 * @brief Per-frame AI target tracking; updates dish yaw + antenna pitch.
 * @param vars Owning radarDish per-spawn state.
 * @param dt Frame delta in seconds.
 *
 * Original: radardish.c
 */
void __cdecl radarDish_TickTargetTracking_4A5C3A(struct rdish_object_vars *vars, float dt);

/**
 * @brief Signed yaw angle between two vec3s, projected onto the XZ plane.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed yaw angle in degrees.
 *
 * Original: radardish.c
 */
double __cdecl radarDish_SignedYawXZ_4A5EC5(math_vec3 *a, math_vec3 *b);

/**
 * @brief Signed pitch angle between two vec3s, sign derived from b.y.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed pitch angle in degrees.
 *
 * Original: radardish.c
 */
double __cdecl radarDish_SignedPitchY_4A5F6A(math_vec3 *a, math_vec3 *b);

/**
 * @brief Start the tracking-hum loop sfx if not already playing.
 * @param vars Owning radarDish per-spawn state.
 *
 * Original: radardish.c
 */
void __cdecl radarDish_StartTrackingLoopSfx_4A5FCD(struct rdish_object_vars *vars);

#ifdef __cplusplus
}
#endif
