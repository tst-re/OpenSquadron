#pragma once

/**
 * @file speeder.h
 * @brief Public API for speeder.lib -- the Snowspeeder (T-47 airspeeder)
 *        flyable-craft driver.
 *
 * Original module: speeder.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct speeder_vars;                 /* speeder_internal.h */
struct craft_state;                  /* craft/craft.h */
struct hob_node;                     /* object headers */
struct message_object;               /* message/message.h */

/**
 * @brief Derived session constructor for the Snowspeeder (INIT and RESPAWN).
 * @param sv Per-craft vars.
 * @param cv_slot Craft slot index into world_CraftSlots_704D40.
 * @param stateBits Initial craft_state.stateFlags (1 player, 0, 0x40 respawn).
 *
 * Original: speeder.c
 */
void __cdecl speeder_BeginSession_41A4B0(struct speeder_vars *sv, int cv_slot, uint16_t stateBits);

/**
 * @brief Per-tick flight driver (throttle, air-brake flaps, tail flaps, speed stepping, frame
 *        integration, camera follow).
 * @param sv Per-craft vars.
 * @param dt Frame delta time in seconds.
 */
void __cdecl speeder_TickFlight_41A9C4(struct speeder_vars *sv, float dt);

/**
 * @brief Build the local matrix of one wing flap rotated @p degrees about X.
 * @param m Output matrix.
 * @param node Flap HOB node (pivot translate, scale, quaternion).
 * @param degrees Flap angle in degrees.
 *
 * Original: speeder.c
 */
void __cdecl speeder_ComposeFlapMatrix_41B57B(math_matrix4x3 *m, struct hob_node *node, float degrees);

/**
 * @brief Fire one primary volley (two laser bolts) and play the fire sound.
 * @param sv Per-craft vars (auto-aim target).
 * @param cv Craft state of the speeder.
 */
void __cdecl speeder_FirePrimaryLaser_41B6CF(struct speeder_vars *sv, struct craft_state *cv);

/**
 * @brief Rotate a muzzle pose 60 percent of the way toward the locked target.
 * @param sv Per-craft vars (target_msg_id, target_pos).
 * @param xform Muzzle pose; axisX / axisY are rotated in place.
 *
 * Original: speeder.c
 */
void __cdecl speeder_AimLaserAtTarget_41B90A(struct speeder_vars *sv, math_pose *xform);

/**
 * @brief Weapons tick: primary laser, tow cable, forward target acquisition, trails.
 * @param sv Per-craft vars.
 * @param dt Frame delta time in seconds.
 */
void __cdecl speeder_TickSecondary_41BA07(struct speeder_vars *sv, float dt);

/**
 * @brief Snowspeeder message handler.
 * @param message The speeder's message object (vars = speeder_vars).
 * @param eventType message_event_type value.
 * @param data Event payload.
 * @return Always 1.
 *
 * Original: speeder.c
 */
int __cdecl speeder_HandleMessage_41C0B8(struct message_object *message, uint16_t eventType, void *data);

/**
 * @brief Craft death / stuck hook: send the cable-release command (13) to the wrapped AT-AT when the
 *        Snowspeeder is linked.
 */
void speeder_OnOwnerDeath_41C71D(void);

#ifdef __cplusplus
}
#endif
