/**
 * @file weapons2.c
 * @brief Secondary-weapon slot lifecycle (init, reset, teardown, shutdown)
 *        and the slot-0 accessors used by the cockpit, camera, radar and
 *        score code.
 *
 * Functions: weapons2_InitSecondaryWeaponSlot_4212A0,
 * weapons2_ResetSecondaryWeaponSlot_4215A3,
 * weapons2_InitSecondaryWeaponSlotFromLoadout_42165B,
 * weapons2_TeardownSecondaryWeapons_42171B,
 * weapons2_SoftResetSecondaryWeapons_421821,
 * weapons2_BackupSecondaryAmmo_421865,
 * weapons2_ShutdownSecondaryWeapons_423B20,
 * weapons2_GetBombImpactPoint_42437B, weapons2_IsBombSightActive_4243C7,
 * weapons2_GetSecondaryWeaponAmmo_4243FA.
 *
 * Original source file: weapons2.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/weapons2_internal.h"

uint8_t __cdecl weapons2_InitSecondaryWeaponSlot_4212A0(
        uint8_t slotIndex,
        uint8_t weaponType,
        uint8_t ammo,
        uint8_t modeBit)
{
    struct weapons2_secondary_weapon_slot *slotState;
    unsigned int i;
    unsigned int j;
    unsigned int k;

    slotState = &weapons2_SecondaryWeaponSlots_707AE0[slotIndex];
    slotState->weaponType = weaponType;
    slotState->ammo = ammo;
    slotState->initialAmmo = ammo;
    slotState->upgradeTier = modeBit;
    slotState->activeFlag = (loadsave_Flags_70423C[0] & 0x100) != 0;
    slotState->fireOnReleaseFlag = (l3d_VisibilityFlags_704D24 & 0x400) != 0;
    for ( i = 0; i < 10; ++i )
    {
        slotState->hudMaterialIds[i] =
            (uint16_t)halHelper_LoadAsMaterial_46C343(weapons2_OvResources_5EA388[i], NULL, 0x2000);
        if ( slotState->hudMaterialIds[i] == 0xFFFF )
            gsys_ReportFatalAssert(L_MID_I_NEQ_HAL_MATERR_5EA4F8, WEAPONS2_C_5EA4C8, 432);
    }
    slotState->reticleSprite.xTileCount = 1;
    slotState->reticleSprite.yTileCount = 1;
    slotState->reticleSprite.zOffset = 0.0f;
    slotState->reticleSprite.properties = HAL_LAYER_TRANSLUCENT | HAL_LAYER_USE_COLOR;
    slotState->reticleSprite.layerMap = slotState->hudMaterialIds;
    memcpy(&slotState->targetBoxSprite, &slotState->reticleSprite, sizeof(slotState->targetBoxSprite));
    slotState->targetBoxSprite.layerMap = &slotState->hudMaterialIds[1];
    memcpy(&slotState->extraHudB, &slotState->reticleSprite, sizeof(slotState->extraHudB));
    slotState->extraHudB.layerMap = &slotState->hudMaterialIds[8];
    /* RGB only: the alpha byte stays whatever the copied reticle holds. */
    slotState->extraHudB.color.r = 0xFF;
    slotState->extraHudB.color.g = 0xD2;
    slotState->extraHudB.color.b = 0x00;
    memcpy(&slotState->extraHudC, &slotState->extraHudB, sizeof(slotState->extraHudC));
    slotState->extraHudC.layerMap = &slotState->hudMaterialIds[9];
    slotState->extraHudA.xTileCount = 1;
    slotState->extraHudA.yTileCount = 1;
    slotState->extraHudA.zOffset = 0.0f;
    slotState->extraHudA.properties = HAL_LAYER_TRANSLUCENT | HAL_LAYER_USE_COLOR;
    slotState->extraHudA.color.r = 0xFF;
    slotState->extraHudA.color.g = 0xD2;
    slotState->extraHudA.color.b = 0x00;
    slotState->extraHudA.layerMap = &slotState->hudMaterialIds[2];
    for ( j = 0; j < 5; ++j )
    {
        slotState->lockCornerSprites[j].xTileCount = 1;
        slotState->lockCornerSprites[j].yTileCount = 1;
        slotState->lockCornerSprites[j].zOffset = 0.0f;
        slotState->lockCornerSprites[j].properties = HAL_LAYER_TRANSLUCENT | HAL_LAYER_USE_COLOR;
        slotState->lockCornerSprites[j].color.r = 0xFF;
        slotState->lockCornerSprites[j].color.g = 0x00;
        slotState->lockCornerSprites[j].color.b = 0x00;
        slotState->lockCornerSprites[j].color.a = 0xBE;
        slotState->lockCornerSprites[j].layerMap = &slotState->hudMaterialIds[j + 3];
    }
    weapons2_ResetSecondaryWeaponSlot_4215A3(slotState);
    /* Both slots, and a running ion hum is not stopped. */
    for ( k = 0; k < 2; ++k )
        weapons2_SecondaryWeaponSlots_707AE0[k].soundActive = 0;
    return slotState->weaponType;
}

void __cdecl weapons2_ResetSecondaryWeaponSlot_4215A3(struct weapons2_secondary_weapon_slot *slotState)
{
    switch ( slotState->weaponType )
    {
        case SECWPN_ION_CANNON:
            slotState->substate = 0;
            break;
        case SECWPN_MISSILE:
        case SECWPN_TORP_HVY:
            slotState->substate = 0;
            break;
        case SECWPN_MISSILE_SEEK:
        case SECWPN_TORP_HVY_SEEK:
            slotState->substate = 0;
            slotState->lockOnActive = 0;
            slotState->unguidedShotFlag = 0;
            break;
        case SECWPN_BOMB:
            slotState->substate = 0;
            break;
        default:
            break;
    }
    if ( world_GetCraftSelectedCraftIdx_4D9D56(0) || xwing_AreSFoilsNotClosed_424410(0) )
        slotState->fadeAlpha = 1.0f;
    else
        slotState->fadeAlpha = 0.0f;
}

uint8_t __cdecl weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(uint8_t slot)
{
    uint8_t modeBit;

    if ( slot )
    {
        modeBit = 0;
    }
    else
    {
        switch ( craft_SecondaryWeaponType_704942 )
        {
            case SECWPN_MISSILE:
            case SECWPN_MISSILE_SEEK:
                modeBit = (loadsave_Flags_70423C[0] & 0x800) != 0;
                break;
            case SECWPN_BOMB:
                modeBit = (loadsave_Flags_70423C[0] & 0x10000) != 0;
                break;
            case SECWPN_TORP_HVY:
            case SECWPN_TORP_HVY_SEEK:
                modeBit = (loadsave_Flags_70423C[0] & 0x2000) != 0;
                break;
            default:
                modeBit = 0;
                break;
        }
    }
    return weapons2_InitSecondaryWeaponSlot_4212A0(
               slot,
               craft_SecondaryWeaponType_704942,
               craft_SecondaryWeaponCount_704943,
               modeBit);
}

void __cdecl weapons2_TeardownSecondaryWeapons_42171B(void)
{
    uint8_t slotIdx;

    for ( slotIdx = 0; slotIdx < 2u; ++slotIdx )
    {
        if ( (weapons2_SecondaryWeaponSlots_707AE0[slotIdx].weaponType == SECWPN_MISSILE_SEEK
           || weapons2_SecondaryWeaponSlots_707AE0[slotIdx].weaponType == SECWPN_TORP_HVY_SEEK)
          && weapons2_SecondaryWeaponSlots_707AE0[slotIdx].lockOnActive )
        {
            message_ReleaseSubscription_46E945(weapons2_SecondaryWeaponSlots_707AE0[slotIdx].subscriptionMsgId);
        }
        if ( weapons2_SecondaryWeaponSlots_707AE0[slotIdx].soundActive )
        {
            snd_StopSource_58ADA8(&weapons2_SecondaryWeaponSlots_707AE0[slotIdx].ionChargeSound);
            weapons2_SecondaryWeaponSlots_707AE0[slotIdx].soundActive = 0;
        }
        weapons2_ResetSecondaryWeaponSlot_4215A3(&weapons2_SecondaryWeaponSlots_707AE0[slotIdx]);
    }
}

void __cdecl weapons2_SoftResetSecondaryWeapons_421821(void)
{
    uint8_t slotIdx;

    for ( slotIdx = 0; slotIdx < 2u; ++slotIdx )
        weapons2_ResetSecondaryWeaponSlot_4215A3(&weapons2_SecondaryWeaponSlots_707AE0[slotIdx]);
}

void __cdecl weapons2_BackupSecondaryAmmo_421865(void)
{
    uint8_t slotIdx;

    for ( slotIdx = 0; slotIdx < 2u; ++slotIdx )
        weapons2_SecondaryWeaponSlots_707AE0[slotIdx].ammo = weapons2_SecondaryWeaponSlots_707AE0[slotIdx].initialAmmo;
}

void __cdecl weapons2_ShutdownSecondaryWeapons_423B20(void)
{
    unsigned int i;
    unsigned int j;

    /* Slot 0 only (slot 1's materials leak). */
    for ( i = 0; i < 10; ++i )
        hal_FreeMaterial_5697E0(weapons2_SecondaryWeaponSlots_707AE0[0].hudMaterialIds[i]);
    for ( j = 0; j < 2; ++j )
    {
        if ( (weapons2_SecondaryWeaponSlots_707AE0[j].weaponType == SECWPN_MISSILE_SEEK
           || weapons2_SecondaryWeaponSlots_707AE0[j].weaponType == SECWPN_TORP_HVY_SEEK)
          && weapons2_SecondaryWeaponSlots_707AE0[j].lockOnActive )
        {
            message_ReleaseSubscription_46E945(weapons2_SecondaryWeaponSlots_707AE0[j].subscriptionMsgId);
        }
        /* soundActive is not cleared here. */
        if ( weapons2_SecondaryWeaponSlots_707AE0[j].soundActive )
            snd_StopSource_58ADA8(&weapons2_SecondaryWeaponSlots_707AE0[j].ionChargeSound);
    }
}

bool __cdecl weapons2_GetBombImpactPoint_42437B(math_vec3 *outHitPos)
{
    if ( weapons2_SecondaryWeaponSlots_707AE0[0].weaponType != SECWPN_BOMB
      || !weapons2_SecondaryWeaponSlots_707AE0[0].substate
      || !weapons2_SecondaryWeaponSlots_707AE0[0].impactPredicted )
    {
        return false;
    }
    *outHitPos = weapons2_SecondaryWeaponSlots_707AE0[0].lockTargetPos;
    return true;
}

bool __cdecl weapons2_IsBombSightActive_4243C7(void)
{
    return weapons2_SecondaryWeaponSlots_707AE0[0].weaponType == SECWPN_BOMB
        && weapons2_SecondaryWeaponSlots_707AE0[0].substate;
}

uint8_t __cdecl weapons2_GetSecondaryWeaponAmmo_4243FA(void)
{
    return weapons2_SecondaryWeaponSlots_707AE0[0].ammo;
}
