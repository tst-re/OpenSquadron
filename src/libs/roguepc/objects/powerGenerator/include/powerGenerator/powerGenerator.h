#pragma once

/**
 * @file powerGenerator.h
 * @brief Public API for powerGenerator.lib -- the destructible Imperial
 *        power-generator prop (asset "pwrgen") with 8 cannonball HP slots,
 *        an energy beam, and a disintegration sequence.
 *
 * Original module: PowerGenerator.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;   /* mirrored in powerGenerator_internal.h */
struct pgen_state;       /* mirrored in powerGenerator_internal.h */

/**
 * @brief Message dispatcher for the destructible power-generator prop.
 * @param self Owning message_object; self->vars is a pgen_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload (at SPAWN: pgen_node_def *).
 * @return Always 1 (message-dispatcher ABI ignores the value).
 */
int __cdecl powerGenerator_HandleMessage_4A10E0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief aiSys post-attach callback: seed cannonball HP + faction.
 * @param self Owning message_object; self->vars is the pgen_state.
 */
void __cdecl powerGenerator_AiInitCallback_4A2B81(struct message_object *self);

/**
 * @brief Spawn the per-stream destruction FX volley and tear down its anchor.
 * @param state Owning pgen_state.
 * @param streamIdx Which damaged-stream slot to burst (0 or 1).
 *
 * Original: PowerGenerator.c
 */
void __cdecl powerGenerator_BurstStreamFx_4A2C13(struct pgen_state *state, uint8_t streamIdx);

#ifdef __cplusplus
}
#endif
