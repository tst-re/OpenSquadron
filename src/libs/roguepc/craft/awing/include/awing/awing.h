#pragma once

/**
 * @file awing.h
 * @brief Public API for awing.lib -- the A-wing flyable-craft driver.
 *
 * Original module: awing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct awing_vars;                   /* defined in awing_internal.h */
struct craft_state;                  /* defined in craft/craft.h */
struct object_part;                  /* defined in object/object_types.h */
struct hob_node;                     /* defined in object/object_types.h */
struct message_object;               /* defined in message/message.h */
enum message_event_type;             /* cross-module enum */

/**
 * @brief Initialise an A-wing player-craft session: overwrite the state flags, run the base craft
 *        session setup, load the A-wing flight and laser tuning, bind the six animated HOB parts and
 *        configure the throttle model.
 * @param av A-wing vars (message_object::vars).
 * @param cvSlot World craft slot (index into world_CraftSlots_704D40).
 * @param stateBits Value stored into craft_state.stateFlags (full overwrite).
 * @details Health is 40 with CHEATF_EXPERT, else 75. Asserts (non-fatal) when a part is missing; the
 *          binding still proceeds.
 *
 * Original: awing.c
 */
void __cdecl awing_BeginSession_40BBC0(struct awing_vars *av, int cvSlot, uint16_t stateBits);

/**
 * @brief Per-frame flight tick: throttle model (brake / thrust / cruise / clamps, velMag ramp), trail
 *        fx latch, frame integration, chase camera follow, and flap / engine-pod animation from the
 *        pitch stick.
 * @param av A-wing vars.
 * @param dt Frame time in seconds.
 * @details The throttle block runs only while bit 0 (input) of the slot's stateFlags is set. Event
 *          codes use av->cv_slot; the input gate and the stick axis use cv->worldSlot.
 */
void __cdecl awing_TickFlight_40BFD1(struct awing_vars *av, float dt);

/**
 * @brief Rebuild a flap / engine part's local matrix from its HOB node's TRS components plus a rotation
 *        about Y.
 * @param part Part whose matrix is rebuilt.
 * @param node HOB node supplying translate / scale / quat / altTranslate and flags.
 * @param degrees Rotation about the Y axis in degrees.
 *
 * Original: awing.c
 */
void __cdecl awing_ComposeFlapNodeTransform_40C476(struct object_part *part, struct hob_node *node, float degrees);

/**
 * @brief Spawn one A-wing laser bolt from gun anchor "a" (left) or "b" (right) and play the fire
 *        force-feedback effect.
 * @param av A-wing vars.
 * @param side Bit 0 selects the gun: 0 left ("a"), 1 right ("b").
 * @param outPos Receives the muzzle position (for the shot sound).
 * @details In the cockpit view (camera subtype 3) the muzzle is offset by awing_GunAnchorOffsets_5E8A10
 *          and the bolt is yawed toward the target by 0.8 x the gun convergence angle when that angle
 *          is inside (0, 18) degrees on the gun's own side. The muzzle pose velocity is not written
 *          before the spawn (the laser handler does not read it).
 */
void __cdecl awing_FireLaser_40C924(struct awing_vars *av, char side, math_vec3 *outPos);

/**
 * @brief Per-frame weapons tick: primary laser (single / dual mode, cooldown, shot sounds), secondary
 *        weapon via weapons2, fire-mode toggle, forward target acquisition, gun convergence / pitch aim
 *        and the gun-part slew.
 * @param av A-wing vars.
 * @param dt Frame time in seconds.
 * @details The fire block runs only while bit 0 (input) of the slot's stateFlags is set; targeting,
 *          slew and trails_TickFrame_41EF0D always run.
 */
void __cdecl awing_TickSecondary_40CAF1(struct awing_vars *av, float dt);

/**
 * @brief Rebuild a gun part's local matrix from its HOB node's TRS components plus a rotation about X.
 * @param part Part whose matrix is rebuilt.
 * @param node HOB node supplying translate / scale / quat / altTranslate and flags.
 * @param degrees Rotation about the X axis in degrees (gun pitch).
 *
 * Original: awing.c
 */
void __cdecl awing_ComposeGunNodeTransform_40D047(struct object_part *part, struct hob_node *node, float degrees);

/**
 * @brief A-wing player-craft message handler (craftCallbacks_5F8698[2]).
 * @param obj Message object of the craft.
 * @param eventType Event code (low 16 bits are used).
 * @param data Event payload: INIT float[8] ([0] = viewport index), TICK float dt, RENDER render
 *       context, HIT damage_event; ignored by DESTROY and RESPAWN.
 * @return Always 1.
 * @details Every event except DESTROY is ignored while l3d_VisibilityFlags_704D24 bit 2 is set.
 *
 * Original: awing.c
 */
int __cdecl awing_HandleMessage_40D1A7(struct message_object *obj, enum message_event_type eventType, void *data);

#ifdef __cplusplus
}
#endif
