/**
 * @file worldMisc.h
 * @brief Public API for worldMisc.lib -- small world-object message
 *        handlers that do not warrant their own dedicated library:
 *        the runtime spawn-generator (objGenerator) and the collectible
 *        technology-item pickup (technologyItem).
 *
 * Original modules: ObjGenerator.c, TechnologyItem.c
 * (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;     /* mirrored in worldMisc_internal.h */

/**
 * @brief Object-generator entity message handler -- registered callback for objGenerator message_object
 *        instances.
 * @param self The objGenerator message_object instance; self->vars points at the per-instance
 *       objGenerator_vars state block.
 * @param eventType message_event_type (INIT / DESTROY / TICK / HIT).
 * @param data Event-specific payload (INIT: objGenerator_def spawn descriptor; TICK: float *
 *       delta-time; otherwise unused).
 * @return 1 to acknowledge dispatch; consumed by the message dispatcher.
 * @details Dispatches per event type: INIT (latch the spawn descriptor + cache its origin into the
 *          per-instance vars block, register the object into message group 10), DESTROY (mark the
 *          descriptor's grid handle dead and re-insert it into the l3d spatial grid while the spawn
 *          quota is unmet), TICK (the periodic spawning logic), and HIT (forward to the AI target-ping
 *          path).
 */
int __cdecl objGenerator_HandleMessage_4A0BC0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Message dispatcher for the "technology item" pickup object.
 * @param msg Owning message-object slot. msg->vars points at a technologyItem_state instance.
 * @param eventType One of MSG_EVENT_INIT / MSG_EVENT_DESTROY / MSG_EVENT_TICK / MSG_EVENT_RENDER.
 * @param data Event-type-dependent payload: INIT = technologyItem_def * (the level-loaded def); TICK =
 *       float *dt (tick delta in seconds); RENDER = camera pointer-to-pointer; DESTROY = unused.
 * @return 1 in every branch (message-system success ACK).
 */
int __cdecl technologyItem_HandleMessage_4ADF40(struct message_object *msg, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
