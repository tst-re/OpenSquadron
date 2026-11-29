#pragma once

/**
 * @file t16.h
 * @brief Public API for t16.lib -- the T-16 Skyhopper flyable-craft driver
 *        (craft type 7, flown on Beggar's Canyon).
 *
 * Original module: t16.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct t16_vars;                     /* mirrored in t16_internal.h */
struct craft_state;                  /* defined in craft/craft.h */
struct message_object;               /* defined in message/message.h */
enum message_event_type;             /* defined in message/message.h */

/**
 * @brief Derived constructor of the T-16 Skyhopper player craft: seed the craft_state flight model and
 *        the t16_vars block.
 * @param vars Per-craft t16_vars (8 B) allocated by the INIT handler.
 * @param cv_slot Index into world_CraftSlots_704D40.
 * @param stateBits Initial craft_state.stateFlags.
 */
void __cdecl t16_BeginSession_41C780(struct t16_vars *vars, int cv_slot, uint16_t stateBits);

/**
 * @brief Per-tick flight driver of the T-16: throttle band, speed slew, engine trail FX, integration
 *        and chase camera.
 * @param vars t16_vars of this craft.
 * @param dt Frame time step.
 */
void __cdecl t16_TickFlight_41CA09(struct t16_vars *vars, float dt);

/**
 * @brief Fire one T-16 laser bolt from gun anchor 'a' or 'b'.
 * @param vars t16_vars of this craft.
 * @param side Gun selector; only bit 0 is used.
 */
void __cdecl t16_FireLaser_41CE38(struct t16_vars *vars, char side);

/**
 * @brief Per-tick weapons driver of the T-16: alternating laser, secondary weapon and fire-mode key.
 * @param vars t16_vars of this craft.
 * @param dt Frame time step.
 */
void __cdecl t16_TickSecondary_41CF00(struct t16_vars *vars, float dt);

/**
 * @brief Message handler of the T-16 Skyhopper player craft (craft type 7).
 * @param message Owning message object; message->vars holds t16_vars.
 * @param eventType Event code (low 16 bits are switched on).
 * @param data Event payload.
 * @return Always 1.
 *
 * Original: t16.c
 */
int __cdecl t16_HandleMessage_41D0A8(struct message_object *message, enum message_event_type eventType, void *data);

#ifdef __cplusplus
}
#endif
