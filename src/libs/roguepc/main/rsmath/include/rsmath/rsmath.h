#pragma once

/**
 * @file rsmath.h
 * @brief Public API for rsmath.lib -- the AT-ST cheat player craft
 *        (CHEATF_AT_ST).
 *
 * The module name is the original source file name; the module is not a math
 * library. camera_SpawnAtstCheatCraft_462421 creates the craft with
 * rsmath_HandleMessage_4783A7; every other function is called only from
 * inside the module.
 *
 * Original module: rsmath.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include <stdint.h>

#include "math/types.h"
#include "message/message.h"

#ifdef __cplusplus
extern "C" {
#endif

struct rsmath_foo_vars;         /* defined in src/internal/rsmath_internal.h */

/**
 * @brief Seed the shared craft_state (world_CraftSlots_704D40[0].cv) with the AT-ST tuning.
 * @param foo Per-object state (not read).
 * @param stateFlags Initial craft_state.stateFlags.
 * @details Writes cv.stateFlags, sets craftType 0, calls craft_BeginPlayerSession_413601, then health =
 *          maxHealth = 300, velMag = targetSpeed = 2.625, the control gains, limits and deadzones,
 *          clears the secondary-weapon timers, clears bit 0x2000000 of loadsave_Flags_70423C[0], sets
 *          field_194 = 4 and stores the zero-extended byte result of
 *          weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0) into secondaryWeaponType.
 */
void __cdecl rsmath_BeginSession_4780CA(struct rsmath_foo_vars *foo, uint16_t stateFlags);

/**
 * @brief Advance the follow camera of viewport 0 toward cv.matrixSlot.
 * @param foo Per-object state (not read).
 * @param dt Frame delta time in seconds.
 * @details camera_TickFollowInterpForAnchor_46127B(0, 0.046875, 0.046875, &cv.matrixSlot, 1.0, dt).
 */
void __cdecl rsmath_TickAtstFollowCamera_478330(struct rsmath_foo_vars *foo, float dt);

/**
 * @brief Message handler of the AT-ST cheat player craft.
 * @param obj The AT-ST message object.
 * @param eventType Message event (only the low 16 bits are used).
 * @param data Event payload (see above).
 * @return Always 1.
 *
 * Original: rsmath.c
 */
int __cdecl rsmath_HandleMessage_4783A7(struct message_object *obj, enum message_event_type eventType, void *data);

/**
 * @brief Per-tick AT-ST locomotion: speed from the stick, step blocking, turning, head aim, leg settle,
 *        footsteps, walk track, pose integration over the terrain, burst fire and gun recoil.
 * @param foo Per-object state.
 * @param dt Frame delta time in seconds.
 * @details KEYFN_BRAKES held keeps the speed and aims the head with the stick; otherwise the stick
 *          drives the speed (x5 with KEYFN_THRUST, x4 more with the KEYFN_ROLL boost) and turns the
 *          walker. KEYFN_FIRE_MAIN fires a two-shot burst (barrel A, barrel B 0.1 s later, then 0.4 s
 *          cooldown).
 *
 * Original: rsmath.c
 */
void __cdecl rsmath_TickAtstMovement_478FC4(struct rsmath_foo_vars *foo, float dt);

/**
 * @brief Fire one chin-gun barrel with a target lead.
 * @param foo Per-object state.
 * @param useBarrelB 0 fires barrel "a", non-zero barrel "b".
 * @return Always 0.
 * @details Muzzle = anchor "a" (useBarrelB == 0) or "b", moved back 0.2 along its axisX; resets
 *          foo->recoilT. Searches a 6 degree / 15 unit cone for category 14; on a hit turns the muzzle
 *          toward the lead point (10 units/s) by at most 3.5 degrees when the angle exceeds 0.01.
 *          Spawns laser type 3 and plays sound 13.
 *
 * Original: rsmath.c
 */
int __cdecl rsmath_FireAtstChinGun_479D64(struct rsmath_foo_vars *foo, int useBarrelB);

/**
 * @brief Test whether the next step of the walker is blocked.
 * @param foo Per-object state.
 * @param dt Frame delta time (not read).
 * @return 1 when blocked, else 0.
 * @details Probes one unit ahead along axisX (behind when the speed is not >= 0): blocked outside the
 *          world_hmap extents or over water. Then casts a 0.2 unit ray from 0.12 below the position
 *          against every other targetable object of message group 14.
 */
char __cdecl rsmath_IsAtstStepBlocked_47A0BB(struct rsmath_foo_vars *foo, float dt);

#ifdef __cplusplus
}
#endif
