#pragma once

/**
 * @file atat.h
 * @brief Public API for atat.lib -- the AI-driven Imperial AT-AT walker world
 *        entity.
 *
 * Original module: ATAT.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;    /* message/message.h */
struct atat_object_vars;  /* atat_internal.h */

/**
 * @brief Anchor transform written by object_GetAnchorTransform_471F3F for one
 *        AT-AT leg anchor (48 B; position first).
 *        Original: atat_leg_anchor_set.
 */
struct atat_leg_anchor_set
{
    math_vec3 anchors[4];
};
_Static_assert(sizeof(struct atat_leg_anchor_set) == 48, "atat_leg_anchor_set must be 48 bytes");

/**
 * @brief Find the AT-AT leg anchor closest to the viewport-0 player craft (tow-cable target query of
 *        the snowspeeder).
 * @param maxRange Max player-to-AT-AT origin distance (NaN distance passes).
 * @param minDistInOut Out: distance to the chosen anchor; seeded to 1000000.0f here.
 * @param outLegSets Out: 4 anchor sets -- [0] the chosen anchor, [1..3] the other anchors of the same
 *       4-anchor ring.
 * @param outBestAnchorIdx Out: index 0..7 into atat_ModuleProps_5FC6A0.legAnchorNames.
 * @return Message id of the chosen AT-AT, or 0xFFFF when none qualifies.
 */
uint16_t __cdecl atat_FindClosestLegAnchor_48CE80(float maxRange, float *minDistInOut,
                                                  struct atat_leg_anchor_set *outLegSets, int *outBestAnchorIdx);

/**
 * @brief Per-instance message-object event dispatcher for the AT-AT walker.
 * @param self Owning message_object; self->vars is an atat_object_vars.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return 1 when handled, 0 to fall through.
 *
 * Original: ATAT.c
 */
int __cdecl atat_HandleMessage_48D0B2(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief onInit callback passed to aiSys_AttachToCraft_40AC10 by the INIT handler: hit points, faction,
 *        AI state, target search and fire callback.
 * @param self Owning message_object; self->vars is an atat_object_vars.
 *
 * Original: ATAT.c
 */
void __cdecl atat_OnInit_48EE89(struct message_object *self);

/**
 * @brief Play the AT-AT projectile-impact one-shot SFX.
 * @param xform AT-AT compact transform.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayProjectileHitSfx_48F043(math_pose *xform);

/**
 * @brief Play the AT-AT death-animation step-0 SFX.
 * @param xform AT-AT compact transform.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayDeathStep0Sfx_48F06B(math_pose *xform);

/**
 * @brief Play the AT-AT death-animation step-1 SFX.
 * @param xform AT-AT compact transform.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayDeathStep1Sfx_48F093(math_pose *xform);

/**
 * @brief Play the AT-AT death-animation step-3 SFX.
 * @param xform AT-AT compact transform.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayDeathStep3Sfx_48F0BB(math_pose *xform);

/**
 * @brief Stop the AT-AT's looping engine SFX if playing.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_StopEngineLoop_48F0E3(struct atat_object_vars *atat);

/**
 * @brief Advance the AT-AT walk-cycle phase by one tick.
 * @param atat AT-AT instance state.
 * @param dt Tick delta in seconds.
 * @param suppressFootstep Non-zero suppresses per-step footstep SFX.
 *
 * Original: ATAT.c
 */
void __cdecl atat_AdvanceWalkPhase_48F110(struct atat_object_vars *atat, float dt, char suppressFootstep);

/**
 * @brief Play the AT-AT left-foot impact SFX.
 * @param xform AT-AT compact transform.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayLeftFootSfx_48F230(math_pose *xform);

/**
 * @brief Play the AT-AT right-foot impact SFX.
 * @param xform AT-AT compact transform.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayRightFootSfx_48F258(math_pose *xform);

/**
 * @brief AI fire-behaviour callback: aim turret and fire.
 * @param self Owning message_object.
 * @param turretIdx 0 = primary turret, 1 = secondary.
 * @return Always 0.
 */
int __cdecl atat_AiFireBehaviorCallback_48F280(struct message_object *self, int turretIdx);

/**
 * @brief Whether the active target lies in the AT-AT's secondary aim cone.
 * @param atat AT-AT instance state.
 * @return 1 if target inside secondary cone, 0 otherwise.
 *
 * Original: ATAT.c
 */
char __cdecl atat_IsTargetInSecondaryCone_48F39B(struct atat_object_vars *atat);

/**
 * @brief Step the head/turret tracking towards the active target by one tick.
 * @param atat AT-AT instance state.
 * @param dt Tick delta in seconds.
 *
 * Original: ATAT.c
 */
void __cdecl atat_TickTurretTracking_48F41E(struct atat_object_vars *atat, float dt);

/**
 * @brief Signed angle between two vectors in the X-Z plane.
 * @param a First vector.
 * @param b Second vector.
 * @return Signed angle in degrees.
 *
 * Original: ATAT.c
 */
double __cdecl atat_SignedAngleXZ_48F8EC(math_vec3 *a, math_vec3 *b);

/**
 * @brief Signed angle between two vectors, signed by b.y.
 * @param a First vector.
 * @param b Second vector (sign determined by its Y).
 * @return Signed angle in degrees.
 *
 * Original: ATAT.c
 */
double __cdecl atat_SignedAngleByY_48F991(math_vec3 *a, math_vec3 *b);

/**
 * @brief Start the AT-AT's looping engine SFX if not playing.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_StartEngineLoop_48F9F4(struct atat_object_vars *atat);

/**
 * @brief Switch the AT-AT into death-animation mode.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_TransitionToDieMode_48FA3E(struct atat_object_vars *atat);

/**
 * @brief Play the AT-AT death-impact SFX one-shot.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayDeathImpactSfx_48FB88(struct atat_object_vars *atat);

/**
 * @brief Attach the "sb" (body, y -20 * scale) and "sh" (head, y -5 * scale) follower-anchor messages.
 * @param atat AT-AT instance state.
 * @param self Owning message_object.
 *
 * Original: ATAT.c
 */
void __cdecl atat_AttachBodyAnchors_48FBB0(struct atat_object_vars *atat, struct message_object *self);

/**
 * @brief Drop the SB and/or SH follower-anchor messages.
 * @param atat AT-AT instance state.
 * @param mode Detach selector (0/1/>=2).
 *
 * Original: ATAT.c
 */
void __cdecl atat_DetachBodyAnchors_48FC2B(struct atat_object_vars *atat, int mode);

/**
 * @brief Ping small message-objects under the AT-AT's stepping foot.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PingFootImpactMessages_48FCA1(struct atat_object_vars *atat);

/**
 * @brief Spawn the destruction FX cluster for body or head kill.
 * @param atat AT-AT instance state.
 * @param mode 0 = body kill, 1 = head kill.
 *
 * Original: ATAT.c
 */
void __cdecl atat_SpawnDestructionFx_48FDC1(struct atat_object_vars *atat, int mode);

/**
 * @brief Play the AT-AT destruction rumble SFX one-shot.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_PlayDestructionSfx_4903D0(struct atat_object_vars *atat);

/**
 * @brief Spawn the AT-AT death-collapse terrain-dust pattern.
 * @param atat AT-AT instance state.
 *
 * Original: ATAT.c
 */
void __cdecl atat_SpawnDeathDustPattern_4903F8(struct atat_object_vars *atat);

/**
 * @brief Spawn a single terrain-dust particle emitter.
 * @param worldPos World position at which to spawn the emitter.
 * @return The spawned particle message id.
 *
 * Original: ATAT.c
 */
uint16_t __cdecl atat_SpawnDustParticleEmitter_490554(math_vec3 *worldPos);

#ifdef __cplusplus
}
#endif
