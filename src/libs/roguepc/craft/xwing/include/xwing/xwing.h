#pragma once

/**
 * @file xwing.h
 * @brief Public API for xwing.lib -- the T-65 X-wing flyable-craft driver.
 *
 * Original module: xwing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stdbool.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct xwing_vars;                   /* defined in xwing_internal.h */
struct message_object;               /* defined in message/message.h */

/**
 * @brief Test whether the S-foils of a craft slot are not (fully) closed.
 * @param craftSlot Craft slot index (0..3).
 * @return false only when the slot's broadcast latch is 1 and its fraction is above 0.95f; true
 *         otherwise (also for a NaN fraction).
 */
bool __cdecl xwing_AreSFoilsNotClosed_424410(uint8_t craftSlot);

/**
 * @brief Begin a new X-wing player session: bind the vars block to its craft slot, run the shared
 *        player-session setup, write the X-wing flight model, open the S-foils and resolve the two wing
 *        parts.
 * @param xv X-wing per-craft vars.
 * @param cv_slot Craft slot (world_CraftSlots index).
 * @param stateBits Initial craft_state stateFlags word.
 *
 * Original: xwing.c
 */
void __cdecl xwing_BeginSession_42445A(struct xwing_vars *xv, int cv_slot, uint16_t stateBits);

/**
 * @brief Per-tick X-wing flight driver: throttle band, S-foils state machine, wing dihedral pose,
 *        primary trail FX, frame integration and the follow-camera interpolation.
 * @param xv X-wing per-craft vars.
 * @param dt Frame time in seconds.
 */
void __cdecl xwing_TickFlight_4247E1(struct xwing_vars *xv, float dt);

/**
 * @brief Spawn one LASER_BASIC projectile from wing-tip muzzle @p muzzleIdx, with the cinema-camera
 *        offset and the auto-aim toward the lead point.
 * @param xv X-wing per-craft vars.
 * @param muzzleIdx Muzzle 0..3: bit 1 selects anchor "b" (else "a"), bit 0 the anchor item.
 * @param outPos Receives the muzzle position (may be NULL).
 */
void __cdecl xwing_FireSingleLaser_424F84(struct xwing_vars *xv, char muzzleIdx, math_vec3 *outPos);

/**
 * @brief Per-tick X-wing weapon driver: laser pattern (single / dual / quad), S-foils-closed speech
 *        gate, secondary weapon, fire-mode cycling, forward target acquisition and the trail tick.
 * @param xv X-wing per-craft vars.
 * @param dt Frame time in seconds.
 */
void __cdecl xwing_TickSecondary_425170(struct xwing_vars *xv, float dt);

/**
 * @brief X-wing player-craft message-object handler (INIT / DESTROY / TICK / RENDER / HIT / RESPAWN).
 * @param message Message object of the craft.
 * @param eventType Event code (masked to 16 bits).
 * @param data Per-event payload: float slot (INIT), float dt (TICK), view_render_context (RENDER),
 *       damage_event (HIT).
 * @return Always 1.
 *
 * Original: xwing.c
 */
int __cdecl xwing_HandleMessage_4255C7(struct message_object *message, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
