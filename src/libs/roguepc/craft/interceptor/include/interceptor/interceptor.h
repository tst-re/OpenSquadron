#pragma once

/**
 * @file interceptor.h
 * @brief Public API for interceptor.lib -- the TIE Interceptor flyable-craft
 *        driver (craft type 6).
 *
 * Original module: interceptor.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct interceptor_vars;             /* defined in interceptor_internal.h */
struct craft_state;                  /* defined in craft/craft.h */
struct message_object;               /* defined in message/message.h */
enum message_event_type;             /* defined in message/message.h */

/**
 * @brief Initialise craft_state for a new TIE Interceptor session.
 * @param iv Interceptor vars block (message_object::vars).
 * @param cv_slot Index into world_CraftSlots_704D40.
 * @param initStateFlags Initial craft_state::stateFlags (1 from INIT with a player slot, 0 from INIT
 *       with a negative slot, 0x40 from RESPAWN).
 */
void __cdecl interceptor_BeginSession_417D30(struct interceptor_vars *iv, int cv_slot, int16_t initStateFlags);

/**
 * @brief Per-frame TIE Interceptor flight driver: throttle band, thrust axis, speed ramp, frame
 *        integration and follow-camera update.
 * @param iv Interceptor vars block.
 * @param dt Frame time in seconds.
 */
void __cdecl interceptor_TickFlight_417FC2(struct interceptor_vars *iv, float dt);

/**
 * @brief Fire one primary laser bolt from gun anchor "a_b" or "c_d"; in the cockpit view the muzzle is
 *        offset and the bolt is bent towards the forward lock lead point.
 * @param iv Interceptor vars block.
 * @param volleyIdx Barrel index: bit 1 selects "c_d" over "a_b", bit 0 the anchor item, bits 0..1 the
 *       cockpit muzzle offset.
 */
void __cdecl interceptor_FireLaser_418361(struct interceptor_vars *iv, char volleyIdx);

/**
 * @brief Per-frame laser volley (single / dual / quad), secondary weapon, fire-mode cycling, forward
 *        target acquisition and trail tick.
 * @param iv Interceptor vars block.
 * @param dt Frame time in seconds.
 */
void __cdecl interceptor_TickSecondary_41853C(struct interceptor_vars *iv, float dt);

/**
 * @brief TIE Interceptor message dispatcher (craftCallbacks_5F8698[6]).
 * @param message Owning message object.
 * @param eventType Event code (compared as 16 bits).
 * @param data Per-event payload: INIT float slot, TICK float dt, RENDER view_render_context, HIT
 *       damage_event.
 * @return Always 1.
 *
 * Original: interceptor.c
 */
int __cdecl interceptor_HandleMessage_41884F(struct message_object *message, enum message_event_type eventType, void *data);

#ifdef __cplusplus
}
#endif
