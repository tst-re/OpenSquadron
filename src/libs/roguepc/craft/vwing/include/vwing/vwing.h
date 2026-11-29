#pragma once

/**
 * @file vwing.h
 * @brief Public API for vwing.lib -- the V-wing player-flyable craft driver.
 *
 * Original module: vwing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct vwing_vars;                   /* defined in vwing_internal.h */
struct craft_state;                  /* defined in craft/craft.h */
struct object_part;                  /* defined in object/object_types.h */
struct hob_node;                     /* defined in object/object_types.h */
struct message_object;               /* defined in message/message.h */

/**
 * @brief Initialise the V-wing craft state of one slot and configure its flight model.
 * @param vars V-wing per-craft state.
 * @param cv_slot World / viewport slot of the craft.
 * @param stateBits Value stored into craft_state::stateFlags (overwrite).
 *
 * Original: vwing.c
 */
void __cdecl vwing_BeginSession_41F990(struct vwing_vars *vars, int cv_slot, uint16_t stateBits);

/**
 * @brief Per-tick flight driver: throttle band, booster burst, trail FX, camera follow and the
 *        stick-driven aileron flaps.
 * @param vars V-wing per-craft state.
 * @param dt Frame time in seconds.
 */
void __cdecl vwing_TickFlight_41FCAE(struct vwing_vars *vars, float dt);

/**
 * @brief Rebuild a flap part matrix from its scene node transform plus an X-axis rotation.
 * @param part Object part whose matrix is overwritten.
 * @param node Scene node supplying translate / scale / quat / altTranslate.
 * @param degrees Flap rotation about X, degrees.
 *
 * Original: vwing.c
 */
void __cdecl vwing_ComposeFlapNodeTransform_420473(struct object_part *part, struct hob_node *node, float degrees);

/**
 * @brief Fire one primary laser bolt from gun anchor @p side, with the rapid-fire spiral offset and
 *        homing toward the tracked target.
 * @param vars V-wing per-craft state.
 * @param side Gun anchor (bit 0: 0 = "a", 1 = "b").
 * @param spinDeg Rapid-fire spiral angle about the forward axis, degrees.
 * @param emitTileLight Non-zero lets the projectile attach a moving tile light.
 * @param outPos Receives the muzzle position.
 */
void __cdecl vwing_FireLaser_4205D3(struct vwing_vars *vars, char side, float spinDeg,
                                    uint8_t emitTileLight, math_vec3 *outPos);

/**
 * @brief Per-tick weapon driver: primary laser (single / rapid fire with heat meter), secondary weapon,
 *        fire-mode toggle and target lock.
 * @param vars V-wing per-craft state.
 * @param dt Frame time in seconds.
 */
void __cdecl vwing_TickSecondary_42085B(struct vwing_vars *vars, float dt);

/**
 * @brief Cool the laser heat meter by 20 units per second, clamped at 0.
 * @param vars V-wing per-craft state.
 * @param dt Frame time in seconds.
 *
 * Original: vwing.c
 */
void __cdecl vwing_CoolLaserHeat_420D39(struct vwing_vars *vars, float dt);

/**
 * @brief Message handler of the V-wing player craft (craftCallbacks_5F8698[3]).
 * @param message Owning message object.
 * @param eventType message_event_type code.
 * @param data Event payload (INIT: float viewport record; TICK: float dt; RENDER: view_render_context;
 *       HIT: damage_event).
 * @return Always 1.
 *
 * Original: vwing.c
 */
int __cdecl vwing_HandleMessage_420D83(struct message_object *message, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
