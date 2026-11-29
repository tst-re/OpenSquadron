#pragma once

/**
 * @file naboo.h
 * @brief Public API for naboo.lib -- the Naboo N-1 starfighter flyable-craft
 *        driver (loads the "koelsch" HOB model).
 *
 * Original module: naboo.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct naboo_vars;                   /* defined in naboo_internal.h */
struct message_object;               /* message/message.h */
struct object_part;                  /* object/object_types.h */
struct hob_node;                     /* object/object_types.h */

/**
 * @brief Begin a new Naboo starfighter player session.
 * @param nv Per-craft vars block.
 * @param slot World/viewport craft slot.
 * @param stateFlags Initial craft_state.stateFlags.
 *
 * Original: naboo.c
 */
void __cdecl naboo_BeginSession_418D00(struct naboo_vars *nv, int slot, uint16_t stateFlags);

/**
 * @brief Per-tick Naboo flight driver (throttle band, velMag integration, camera, flaps).
 * @param nv Per-craft vars block.
 * @param dt Frame time in seconds.
 */
void __cdecl naboo_TickFlight_419012(struct naboo_vars *nv, float dt);

/**
 * @brief Compose a Naboo flap object_part local transform (flag-driven + X-rotate).
 * @param part Flap part whose matrix is rebuilt.
 * @param node HOB node supplying the flag-driven translate/scale/quat.
 * @param degrees Flap rotation about the local X axis.
 *
 * Original: naboo.c
 */
void __cdecl naboo_ComposeFlapNodeTransform_41941F(struct object_part *part, struct hob_node *node, float degrees);

/**
 * @brief Fire a single LASER_VARIANT_2 shot from anchor "a_b" item (anchorIdx & 1).
 * @param nv Per-craft vars block.
 * @param anchorIdx Anchor selector; only bit 0 is used.
 * @param outAim Optional; receives the muzzle position.
 */
void __cdecl naboo_FireLaser_41957F(struct naboo_vars *nv, uint8_t anchorIdx, math_vec3 *outAim);

/**
 * @brief Per-tick Naboo weapon driver (single/dual laser, secondary, target lock).
 * @param nv Per-craft vars block.
 * @param dt Frame time in seconds.
 */
void __cdecl naboo_TickSecondary_419755(struct naboo_vars *nv, float dt);

/**
 * @brief Naboo starfighter player-craft message-object dispatcher.
 * @param message Owning message object.
 * @param eventType Message event code (compared as 16 bits).
 * @param data Event payload.
 * @return Always 1.
 *
 * Original: naboo.c
 */
int __cdecl naboo_HandleMessage_419A46(struct message_object *message, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
