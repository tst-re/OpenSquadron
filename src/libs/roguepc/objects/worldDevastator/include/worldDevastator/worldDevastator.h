#pragma once

/**
 * @file worldDevastator.h
 * @brief Public API for worldDevastator.lib -- the AI-driven Imperial World
 *        Devastator superweapon boss entity (a large multi-component vehicle:
 *        parent hull + up to 32 WGUN turret children + 1 WGEN shield-generator
 *        child + 4 VORTEX energy-beam children + 4 WSHLD shield-panel children).
 *
 * Original module: WorldDevastator.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;             /* mirrored in worldDevastator_internal.h */
struct object_simple_instance;     /* mirrored in worldDevastator_internal.h */
struct worldDevastator_state;      /* mirrored in worldDevastator_internal.h */

/**
 * @brief Reset the worldDevastator module's first-INIT (texture-anim) latch.
 */
void __cdecl worldDevastator_ResetLoadOnceLatch_4B8B60(void);

/**
 * @brief Spawn 4 VORTEX beam children + 4 WSHLD shield-panel children on the WDEV parent's part anchors
 *        "01".."04".
 * @param self WDEV parent state in normal mode; NULL in arcade/cutscene.
 * @param arcadeInst Cutscene model instance in arcade mode; NULL in normal mode.
 */
void __cdecl worldDevastator_SpawnVortexes_4B8B6C(struct worldDevastator_state *self,
                                                  struct object_simple_instance *arcadeInst);

/**
 * @brief PARENT WDEV (World Devastator) per-instance message-event dispatcher.
 * @param self Owning message_object; self->vars is worldDevastator_state*.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload pointer.
 * @return 1 when handled.
 */
int __cdecl worldDevastator_HandleMessage_4B8FA2(struct message_object *self, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
