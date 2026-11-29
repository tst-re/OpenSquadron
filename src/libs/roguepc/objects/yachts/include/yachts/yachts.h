#pragma once

/**
 * @file yachts.h
 * @brief Public API for yachts.lib -- the AI-driven Imperial yacht NPC
 *        driver (world-object type 0x21).
 *
 * Original module: Yachts.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;         /* message/message.h */
enum message_event_type;       /* message/message.h */
struct yacht_object_vars;      /* yachts_internal.h */
struct yacht_init_args;        /* yachts_internal.h */

/**
 * @brief Per-craft message_object dispatcher for Imperial yacht NPCs (world-object type 0x21).
 * @param self Owning message_object; self->vars points at the per-instance yacht_object_vars block.
 * @param eventType One of the MSG_EVENT_* enum values driving the craft lifecycle; only the low 16 bits
 *       are used.
 * @param data Per-event payload (typed varies by event).
 * @return 1 (handled) for every event including the default arm.
 * @details Handles the standard craft 8-event protocol (INIT / INIT_FLOAT / DESTROY / TICK / RENDER /
 *          HIT / RENDER|DESTROY / HIT|DESTROY / MSG_EVENT_COMMAND). On INIT allocates the 0x104-byte
 *          yacht_object_vars block via gsys_Malloc and subscribes to up to four message-group chain
 *          heads. Binds an aiSys handle via aiSys_AttachToCraft_40AC10 with yachts_OnInit_4C2927 as the
 *          vars-init callback.
 *
 * Original: Yachts.c
 */
int __cdecl yachts_HandleMessage_4C19D0(struct message_object *self, enum message_event_type eventType, void *data);

/**
 * @brief One-shot AI vars-init callback fired by aiSys_AttachToCraft_40AC10 during yacht SPAWN.
 * @param self Owning message_object (the yacht being attached).
 * @param unused_a2 aiSys callback-signature slot; unused.
 * @param args yacht_init_args carrying l3dCloneParam (when self->flagWord & MSG_INIT_VIA_ARGS is set);
 *       NULL on the standard MSG_EVENT_INIT path.
 * @details Populates the yacht_object_vars block's ion-shield pair from the per-difficulty
 *          health-override table in def, seeds the wobble jitter rates from rand(), zero-inits the
 *          wobble phases + amp ramp, and snapshots the current xform.axisX/axisY for the stall-wobble
 *          baseline.
 */
void __cdecl yachts_OnInit_4C2927(struct message_object *self, int unused_a2, struct yacht_init_args *args);

/**
 * @brief Play the yacht death-explosion audio cue (sound id 35).
 * @param xform Yacht pose; position + velocity source.
 *
 * Original: Yachts.c
 */
void __cdecl yachts_PlayDeathCue_4C2AFD(math_pose *xform);

/**
 * @brief Play the yacht shielded-hit audio cue (sound id 79).
 * @param xform Yacht pose; position + velocity source.
 *
 * Original: Yachts.c
 */
void __cdecl yachts_PlayShieldHitCue_4C2B25(math_pose *xform);

/**
 * @brief Play the yacht ion-hit audio cue (sound id 53).
 * @param xform Yacht pose; position + velocity source.
 *
 * Original: Yachts.c
 */
void __cdecl yachts_PlayIonHitCue_4C2B4D(math_pose *xform);

/**
 * @brief Play the yacht ion-shield-broken audio cue (sound id 68).
 * @param xform Yacht pose; position + velocity source.
 *
 * Original: Yachts.c
 */
void __cdecl yachts_PlayShieldBreakCue_4C2B75(math_pose *xform);

/**
 * @brief Bind and start the yacht's looping engine 3D audio source.
 * @param vars Yacht per-instance state.
 *
 * Original: Yachts.c
 */
void __cdecl yachts_StartEngineLoop_4C2B9D(struct yacht_object_vars *vars);

/**
 * @brief Advance the stall-state wobble integrator by one tick.
 * @param vars Yacht per-instance state.
 * @param dt Tick delta in seconds.
 *
 * Original: Yachts.c
 */
void __cdecl yachts_TickStallWobble_4C2BD8(struct yacht_object_vars *vars, float dt);

#ifdef __cplusplus
}
#endif
