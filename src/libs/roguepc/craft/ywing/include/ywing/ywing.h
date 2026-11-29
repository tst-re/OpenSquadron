#pragma once

/**
 * @file ywing.h
 * @brief Public API for ywing.lib -- the Y-Wing (BTL-A4 Y-wing bomber)
 *        flyable-craft driver.
 *
 * Original module: ywing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct ywing_vars;                   /* defined in ywing_internal.h */
struct craft_state;                  /* defined in craft/craft.h */
struct hob_node;                     /* defined in object/object_types.h */
struct object_part;                  /* defined in object/object_types.h */
struct message_object;               /* defined in message/message.h */

/**
 * @brief Begin a Y-Wing player session (flight model, health, turret part).
 * @param yv Y-Wing per-craft vars (message_object::vars).
 * @param cv_slot Craft slot (world_CraftSlots_704D40 index).
 * @param stateBits Initial craft_state stateFlags word.
 *
 * Original: ywing.c
 */
void __cdecl ywing_BeginSession_425A80(struct ywing_vars *yv, int cv_slot, uint16_t stateBits);

/**
 * @brief Per-tick flight driver: throttle band, trail FX, speed tracking, integration and follow
 *        camera.
 * @param yv Y-Wing per-craft vars.
 * @param dt Frame time in seconds.
 */
void __cdecl ywing_TickFlight_425D50(struct ywing_vars *yv, float dt);

/**
 * @brief Spawn one primary-laser bolt from muzzle anchor "a".
 * @param yv Y-Wing per-craft vars.
 * @param anchorIdx Muzzle selector; only bit 0 is used (item of anchor "a").
 * @param outPos OUT: muzzle world position.
 */
void __cdecl ywing_FireSingleLaser_426055(struct ywing_vars *yv, char anchorIdx, math_vec3 *outPos);

/**
 * @brief Per-tick aim driver for the top-mounted gun turret.
 * @param craftAxes Owning craft_state (pose + mesh instance).
 * @param yv Y-Wing per-craft vars (turret yaw + target id updated).
 * @param dt Frame time in seconds.
 */
void __cdecl ywing_AimGunTurret_426126(struct craft_state *craftAxes, struct ywing_vars *yv, float dt);

/**
 * @brief Rebuild the local matrix of the turret part from its scene node with an extra pitch and yaw.
 * @param part Turret part; its matrix is overwritten.
 * @param node Scene node with the TRS body and the flag word.
 * @param yawDeg Rotation about Y in degrees.
 * @param pitchDeg Rotation about X in degrees.
 *
 * Original: ywing.c
 */
void __cdecl ywing_ComposeGunMatrix_4263A1(struct object_part *part, struct hob_node *node,
                                           float yawDeg, float pitchDeg);

/**
 * @brief Per-tick weapon dispatcher: primary lasers, loadout secondary weapon (slot 0), ion cannon
 *        (slot 1), fire-mode toggle, turret aim and trail tick.
 * @param yv Y-Wing per-craft vars.
 * @param dt Frame time in seconds.
 */
void __cdecl ywing_TickSecondary_42650D(struct ywing_vars *yv, float dt);

/**
 * @brief Y-Wing player-craft message handler (INIT / DESTROY / TICK / RENDER / HIT / RESPAWN).
 * @param message Message object of the craft.
 * @param eventType Event code (masked to 16 bits).
 * @param data Per-event payload: float slot (INIT), float dt (TICK), struct view_render_context
 *       (RENDER), struct damage_event (HIT); unused otherwise.
 * @return Always 1.
 *
 * Original: ywing.c
 */
int __cdecl ywing_HandleMessage_42685F(struct message_object *message, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
