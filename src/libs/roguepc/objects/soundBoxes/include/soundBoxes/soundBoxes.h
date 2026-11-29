#pragma once

/**
 * @file soundBoxes.h
 * @brief Public API for soundBoxes.lib -- three small positional-sound-
 *        trigger leaves bundled into one static library:
 *
 *          - soundBoxes: the l3d music-switch-box message handler
 *            (worldObjects category 0x10) + its inner-AABB binder + the
 *            mission-restart broadcast reset.
 *          - sfxObj: the detached model-part physics-fragment message
 *            handler (ballistic bounce / tumble / frustum-gated render).
 *          - sfx: sfx_InitAll, the two-line bootstrap that chains the
 *            sfxHolger and sfxJens FX-bank initializers.
 *
 * Original source files: SoundBoxes.c (D:\Scoundrel\Code\RoguePC\src\Objects\),
 * sfxObj.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module structs consumers pass by pointer. */
struct message_object;         /* mirrored in soundBoxes_internal.h */
struct soundBoxes_state;       /* mirrored in soundBoxes_internal.h */

/* ================================================================== */
/*  soundBoxes public API                                             */
/* ================================================================== */

/**
 * @brief Per-instance message dispatcher for music-switch-box level nodes (l3d category 0x10).
 * @param self Owning message_object (state lives at self->vars).
 * @param eventType Message event discriminator.
 * @param data Event-type-dependent payload.
 * @return 1 in all branches (sentinel).
 * @details Registered with message_NewObject_46DB96 by worldObjects_SpawnObject_4C0CB6 case 0x10.
 *          Handles INIT (cache def + outer-AABB position, bind the inner-AABB, enroll in
 *          message_GroupIds_7071A0[30]), TICK (mission-flag/counter gate then delegate to
 *          soundBoxes_TickQueryAndSwitch_4AA410), and RESPAWN (reset the in-cooldown + currently-inside
 *          flags on mission restart).
 */
int __cdecl soundBoxes_HandleMessage_4AA290(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Per-tick outer/inner AABB query + enter/leave songMgr switch dispatch.
 * @param self Owning sound-box state.
 * @param dt Tick delta in seconds.
 * @return 1 if songMgr requested destruction of the box instance; 0 otherwise.
 * @details Resolves the current player target, tests its current position against the box's outer and
 *          inner AABBs (a predicted position is computed but unused), and on enter/leave transitions
 *          builds a songMgr_BoxConfig payload and calls songMgr_HandleMusicSwitchBox_48A790.
 */
char __cdecl soundBoxes_TickQueryAndSwitch_4AA410(struct soundBoxes_state *self, float dt);

/**
 * @brief Resolve the def's optional inner-AABB l3d link and cache the inner extents into state.
 * @param self Owning sound-box state (called once per box from HandleMessage INIT).
 *
 * Original: SoundBoxes.c
 */
void __cdecl soundBoxes_BindInnerBox_4AA8E0(struct soundBoxes_state *self);

/**
 * @brief Broadcast a state-reset to every active soundBox instance.
 * @details Pings message_GroupIds_7071A0[30] (the soundBoxes group) with MSG_EVENT_RESPAWN.
 */
void __cdecl soundBoxes_BroadcastReset_4AAA7E(void);

/* ================================================================== */
/*  sfxObj public API                                                 */
/* ================================================================== */

/**
 * @brief Detached-SFX physics-object message dispatch entry.
 * @param self Owning message-object; self->vars holds SFX_DETACH_VARS after INIT.
 * @param eventType Message event type.
 * @param data Event-specific payload: sfxObj_detach_init_args * on INIT, float dt on TICK,
 *       view_render_context * (or NULL) on MSG_EVENT_PART_DRAW.
 * @return Always 1.
 * @details Drives a HOB part detached from its parent, flying as an independent debris/effect fragment
 *          under ballistic physics.
 */
int __cdecl sfxObj_HandleMessage_486D5D(struct message_object *self, uint16_t eventType, void *data);

/* ================================================================== */
/*  sfx public API                                                    */
/* ================================================================== */

/**
 * @brief Initialise the two visual-effect modules: sfxHolger (craft trails, glow anchors) then sfxJens
 *        (water / impact particle effects).
 * @details Both callees return nothing, so neither does this. "sfx" is a source-directory prefix, not
 *          audio.
 *
 * Original: SoundBoxes.c
 */
void __cdecl sfx_InitAll_4876F2(void);

#ifdef __cplusplus
}
#endif
