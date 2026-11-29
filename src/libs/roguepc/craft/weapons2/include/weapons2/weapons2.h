#pragma once

/**
 * @file weapons2.h
 * @brief Public API for weapons2.lib -- the secondary-weapon subsystem of the
 *        flyable craft (ion cannon, missiles, torpedoes, cluster missiles,
 *        bombs): per-slot lifecycle, the per-frame trigger / lock-on state
 *        machine, projectile spawning and the HUD overlay.
 *
 * Two slots exist (weapons2_SecondaryWeaponSlots_707AE0[2]); slot 0 belongs
 * to the player craft; slot 1 is used only by the Y-wing (its second secondary
 * weapon).
 *
 * Original module: weapons2.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stdbool.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct object_simple_instance;
struct view_render_context;
struct hal_color_rgba;
struct weapons2_secondary_weapon_slot;

/**
 * @brief Secondary-weapon type id (one byte in the slot record).
 *        Original: craft_secondary_weapon_type.
 */
enum craft_secondary_weapon_type
{
    SECWPN_ION_CANNON     = 0x1,
    SECWPN_MISSILE        = 0x2,
    SECWPN_MISSILE_SEEK   = 0x3,
    SECWPN_BOMB           = 0x4,
    SECWPN_TORP_HVY       = 0x5,
    SECWPN_CLUSTER        = 0x7,
    SECWPN_TORP_HVY_SEEK  = 0x8,
    SECWPN_CLUSTER_HOMING = 0x9,
    SECWPN_NONE           = 0xFF,
};

/* ------------------------------------------------------------------ */
/*  Slot lifecycle and accessors (weapons2.c)                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize one secondary-weapon slot and build its HUD overlay sprites.
 * @param slotIndex Slot to configure (0 or 1); not range checked.
 * @param weaponType craft_secondary_weapon_type stored in the slot.
 * @param ammo Ammo count; stored in both ammo and initialAmmo.
 * @param modeBit Upgrade bit stored in upgradeTier (indexes the tuning tables).
 * @return The weapon type stored in the slot.
 *
 * Original: weapons2.c
 */
uint8_t __cdecl weapons2_InitSecondaryWeaponSlot_4212A0(uint8_t slotIndex, uint8_t weaponType,
                                                        uint8_t ammo, uint8_t modeBit);

/**
 * @brief Return one secondary-weapon slot to its idle state.
 * @param slotState Slot record inside weapons2_SecondaryWeaponSlots_707AE0.
 *
 * Original: weapons2.c
 */
void __cdecl weapons2_ResetSecondaryWeaponSlot_4215A3(struct weapons2_secondary_weapon_slot *slotState);

/**
 * @brief Initialize secondary-weapon slot @p slot from the selected loadout.
 * @param slot Slot to initialize (0 = player).
 * @return The weapon type stored in the slot.
 */
uint8_t __cdecl weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(uint8_t slot);

/**
 * @brief Release the lock-on resources of both slots and reset them.
 */
void __cdecl weapons2_TeardownSecondaryWeapons_42171B(void);

/**
 * @brief Reset the state machines of both slots (no subscription / sound release).
 */
void __cdecl weapons2_SoftResetSecondaryWeapons_421821(void);

/**
 * @brief Restore the ammo of both slots from initialAmmo.
 */
void __cdecl weapons2_BackupSecondaryAmmo_421865(void);

/**
 * @brief Free the HUD overlay materials and stop the lock-on resources of both slots.
 */
void __cdecl weapons2_ShutdownSecondaryWeapons_423B20(void);

/**
 * @brief Get the predicted impact point of the bomb sight of slot 0.
 * @param outHitPos Receives the impact point; untouched on failure.
 * @return true when a point was written.
 */
bool __cdecl weapons2_GetBombImpactPoint_42437B(math_vec3 *outHitPos);

/**
 * @brief Test whether the bomb sight of slot 0 is engaged.
 * @return true when slot 0 holds a BOMB and its substate is non-zero.
 */
bool __cdecl weapons2_IsBombSightActive_4243C7(void);

/**
 * @brief Get the remaining secondary-weapon ammo of slot 0.
 * @return ammo of slot 0 (0..255, 255 = unlimited).
 */
uint8_t __cdecl weapons2_GetSecondaryWeaponAmmo_4243FA(void);

/* ------------------------------------------------------------------ */
/*  Trigger state machine and firing (weapons2.c)                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-frame trigger / lock-on / bomb-aim / ion-charge state machine of one slot.
 * @param slot Slot index (0..1).
 * @param dt Frame time in seconds.
 * @param craftPose Firing craft pose (position, axisX forward, axisY up, velocity).
 * @param instance Craft model instance (bomb anchor "a").
 * @param fireBtnPressed Secondary fire button held this frame.
 * @param outTargetId Receives the locked message-object id when a seeker fires locked.
 * @param subscriberMsgId Caller's own message-object id (subscriber of the lock).
 * @return 1 when a shot must be fired this frame, else 0.
 */
char __cdecl weapons2_TickSecondaryWeaponFire_4218B4(uint8_t slot, float dt, math_pose *craftPose,
                                                     struct object_simple_instance *instance,
                                                     char fireBtnPressed, uint16_t *outTargetId,
                                                     uint16_t subscriberMsgId);

/**
 * @brief Pick the nearest target message-object inside the 20-unit forward cone.
 * @param aimPose Craft pose (position + forward axisX).
 * @param currentTargetId Target tracked so far (0xFFFF none).
 * @param outPosition Receives the chosen target point (unchanged when none found).
 * @param slotState Slot whose targetSwitchGraceTimer is advanced / reset.
 * @param outCategoryIdx Receives the category-list index (0..3) of the chosen target.
 * @param dt Frame time in seconds.
 * @return Chosen message-object id, or 0xFFFF when nothing is in the cone.
 *
 * Original: weapons2.c
 */
uint16_t __cdecl weapons2_AcquireTargetInCone_42268F(math_pose *aimPose, uint16_t currentTargetId,
                                                     math_vec3 *outPosition,
                                                     struct weapons2_secondary_weapon_slot *slotState,
                                                     uint8_t *outCategoryIdx, float dt);

/**
 * @brief Predict where a dropped bomb meets the terrain by stepping a ballistic arc.
 * @param outImpactPos Receives the hit position (untouched on a miss).
 * @param craftPose Craft pose (axisX forward, velocity).
 * @param instance Craft model instance holding anchor "a".
 * @return 1 when a segment hit the terrain, else 0.
 *
 * Original: weapons2.c
 */
char __cdecl weapons2_PredictBombImpact_42292C(math_vec3 *outImpactPos, math_pose *craftPose,
                                               struct object_simple_instance *instance);

/**
 * @brief Spawn the secondary projectile of one slot from its launcher anchor and play the launch sound.
 * @param slot Slot index (0 or 1).
 * @param sourceMsgId Message id of the firing craft (projectile owner).
 * @param craftPose Craft pose (position / velocity for the sound and the bomb velocity).
 * @param instance Craft model instance holding the launcher anchors.
 * @param secondaryType craft_secondary_weapon_type value (1..9).
 * @param anchorIdx Launcher anchor index.
 * @param lockTargetMsgId Lock-on target message id for the seeking types.
 */
void __cdecl weapons2_FireSecondaryWeaponProjectile_423BF6(uint8_t slot, uint16_t sourceMsgId,
                                                           math_pose *craftPose,
                                                           struct object_simple_instance *instance,
                                                           int secondaryType, int anchorIdx,
                                                           uint16_t lockTargetMsgId);

/* ------------------------------------------------------------------ */
/*  HUD overlay (weapons2.c)                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Project the HUD overlays of one slot to screen space and push them onto the camera overlay
 *        list.
 * @param slot Slot index (0 or 1).
 * @param renderCtx Render context (camera: viewport size, fov, clip planes, view matrix, overlayPass1).
 * @param craftPose Craft pose (position, axisX forward, axisY up).
 */
void __cdecl weapons2_RenderSecondaryWeaponHud_422AC6(uint8_t slot, struct view_render_context *renderCtx,
                                                      math_pose *craftPose);

/**
 * @brief Set the colour of a HUD sprite from the slot ramp level and fade factor.
 * @param color Sprite colour to write.
 * @param rampLevel Slot ramp level (0..190 seeker, 0..200 bomb).
 * @param isActive Slot active flag.
 * @param isEngaged Non-zero when the slot substate is not 0.
 * @param isBombAiming Non-zero when the slot holds a bomb and its substate is not 0.
 * @param alphaScale Slot fadeAlpha multiplier.
 *
 * Original: weapons2.c
 */
void __cdecl weapons2_SetHudSpriteColor_423A32(struct hal_color_rgba *color, uint8_t rampLevel,
                                               char isActive, char isEngaged, char isBombAiming,
                                               float alphaScale);

#ifdef __cplusplus
}
#endif
