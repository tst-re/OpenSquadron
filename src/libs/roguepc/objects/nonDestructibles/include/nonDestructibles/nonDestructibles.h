#pragma once

/**
 * @file nonDestructibles.h
 * @brief Public API for nonDestructibles.lib -- static world props / obstacles
 *        (object types 0x33, 0x36, 0x44, 0x4B, 0x4F).
 *
 * Original module: NonDestructibles.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;   /* message/message.h */
struct nondestr_state;   /* defined in nonDestructibles_internal.h */
struct damage_event;     /* message/message_events.h */

/**
 * @brief Message dispatcher for static world props / obstacles.
 * @param self Owning message_object; self->vars is a nondestr_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload (at SPAWN: nondestr_def *).
 * @return Always 1 (message-dispatcher ABI ignores the value).
 */
int __cdecl nonDestructibles_HandleMessage_4A0630(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Play a 3D sound at the obstacle's position (module-fixed params).
 * @param obstacle Source obstacle for 3D positioning + doppler.
 * @param soundId Sound asset id.
 *
 * Original: NonDestructibles.c
 */
void __cdecl nonDestructibles_PlaySound_4A0B21(struct nondestr_state *obstacle, uint16_t soundId);

/**
 * @brief One-shot voice cue when the player shoots a type 0x33 prop (latched).
 * @param obstacle Receiving obstacle; triggerFired latch is mutated here.
 * @param payload Damage / probe event; senderTargetMsgId selects target.
 *
 * Original: NonDestructibles.c
 */
void __cdecl nonDestructibles_TryFireOneShotTrigger_4A0B4F(struct nondestr_state *obstacle, struct damage_event *payload);

#ifdef __cplusplus
}
#endif
