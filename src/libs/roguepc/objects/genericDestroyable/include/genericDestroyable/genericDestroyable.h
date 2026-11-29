#pragma once

/**
 * @file genericDestroyable.h
 * @brief Public API for genericDestroyable.lib -- generic destroyable level
 *        props (buildings, fuel tanks) with a per-craft HP slot, damage FX,
 *        and a destroyed-variant model swap.
 *
 * Original module: GenericDestroyable.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;   /* message/message.h */
struct gdest_state;      /* defined in genericDestroyable_internal.h */

/**
 * @brief Message dispatcher for generic destroyable level props.
 * @param self Owning message_object; self->vars is a gdest_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload (at SPAWN: gdest_def *).
 * @return Always 1 (message-dispatcher ABI ignores the value).
 */
int __cdecl genericDestroyable_HandleMessage_49B430(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Forward a 3D-positioned impact / death sound to snd_PlayOneShot3D.
 * @param xform Prop pose (position and velocity are passed to the mixer).
 * @param sfxId Sample-bank id.
 *
 * Original: GenericDestroyable.c
 */
void __cdecl genericDestroyable_PlayImpactSfx_49C36E(math_pose *xform, uint16_t sfxId);

/**
 * @brief Dispose the live instance and spawn the destroyed-variant prop.
 * @param message Owning message_object (target is cleared, not rebound).
 * @param state Per-instance gdest_state of the destroyable being destroyed.
 * @return 1 if a destroyed-variant was spawned; 0 if none configured (caller self-destroys).
 *
 * Original: GenericDestroyable.c
 */
char __cdecl genericDestroyable_SwapToDestroyedPropModel_49C399(struct message_object *message, struct gdest_state *state);

#ifdef __cplusplus
}
#endif
