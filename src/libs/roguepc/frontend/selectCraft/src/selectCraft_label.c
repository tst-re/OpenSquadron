/**
 * @file selectCraft_label.c
 * @brief Hangar on-screen craft-selection label: create, per-frame
 *        refresh, and string composition.
 *
 * Faithful port of the original selectCraft module.
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <stdio.h>

#include "internal/selectCraft_internal.h"

/** @brief Create the hangar secondary-weapon label font instance for the initially selected craft. */
void __cdecl selectCraft_InitHangarLabel_44720A(char levelId, char craftId)
{
    char *labelText;

    labelText = selectCraft_FormatHangarLabel_4472C4(levelId, craftId);
    selectCraft_LabelFont_64848C = fonts_CreateInstance_434B2B(2u, labelText, 0x10u, 1u, -320, 151);
    fonts_SetLayerColor_433C82(2u, 1u, &selectCraft_FontColorGray_5F1C04);
    fonts_SetLayerColor_433C82(2u, 2u, &selectCraft_FontColorGray_5F1C04);
    selectCraft_LabelSelection_64839C = craftId;
}

/** @brief Per-frame: re-format the secondary-weapon label when the cursor craft changed, then tick the
 *  label font instance. */
void __cdecl selectCraft_TickHangarLabel_447268(char levelId, char craftId, float tickDeltaTime)
{
    char *labelText;

    if ( craftId != selectCraft_LabelSelection_64839C )
    {
        labelText = selectCraft_FormatHangarLabel_4472C4(levelId, craftId);
        fonts_SwapInstanceText_434C53(selectCraft_LabelFont_64848C, labelText);
        selectCraft_LabelSelection_64839C = craftId;
    }
    fonts_UpdateInstance_434DB0(selectCraft_LabelFont_64848C, alpha, tickDeltaTime);
}

/** @brief Format "SECONDARY WEAPON: [ADVANCED ]<weapon>" for a craft into a 4-slot rotating label
 *  buffer.
 *  Original: select_craft.c */
char *__cdecl selectCraft_FormatHangarLabel_4472C4(char levelId, char craftId)
{
    char *secondaryCaption;
    char *secondaryCaptionNone;
    char *weaponName;
    char *noneText;
    char *advancedPrefix;
    char isAdvanced;
    unsigned __int8 weaponCode;
    unsigned __int8 weaponNameId;
    unsigned __int8 bufferSlot;
    _WORD secondaryWeaponStringId[10];

    secondaryWeaponStringId[0] = 0;
    secondaryWeaponStringId[1] = 78;
    secondaryWeaponStringId[2] = 80;
    secondaryWeaponStringId[3] = 81;
    secondaryWeaponStringId[4] = 82;
    secondaryWeaponStringId[5] = 83;
    secondaryWeaponStringId[6] = 79;
    secondaryWeaponStringId[7] = 84;
    secondaryWeaponStringId[8] = 85;
    secondaryWeaponStringId[9] = 86;
    isAdvanced = 0;
    bufferSlot = selectCraft_LabelBufferSlot_6486C8;
    weaponCode = game_ResolveSecondaryWeapon_43D1BD((uint8_t)levelId, (uint8_t)craftId, (uint8_t)selectCraft_ScreenMode_6482F0);
    if ( weaponCode == 255 )
    {
        noneText = text_GetString_48CD2A(FRONT_STR_NONE);
        secondaryCaptionNone = text_GetString_48CD2A(FRONT_STR_SECONDARY_WPN);
        sprintf(selectCraft_LabelBuffer_648218[bufferSlot], "%s%s", secondaryCaptionNone, noneText);
    }
    else
    {
        if ( (weaponCode == 2 || weaponCode == 3) && (loadsave_Flags_70423C[0] & 0x800) != 0 )
            isAdvanced = 1;
        if ( weaponCode == 4 && (loadsave_Flags_70423C[0] & 0x10000) != 0 )
            isAdvanced = 1;
        if ( weaponCode == 5 && (loadsave_Flags_70423C[0] & 0x2000) != 0 )
            isAdvanced = 1;
        weaponNameId = (unsigned __int8)secondaryWeaponStringId[weaponCode];
        if ( isAdvanced )
            advancedPrefix = text_GetString_48CD2A(FRONT_STR_ADVANCED);
        else
            advancedPrefix = selectCraft_EmptyLabelPrefix_6486D4;
        weaponName = text_GetString_48CD2A(weaponNameId);
        secondaryCaption = text_GetString_48CD2A(FRONT_STR_SECONDARY_WPN);
        sprintf(selectCraft_LabelBuffer_648218[bufferSlot], "%s%s%s", secondaryCaption, advancedPrefix, weaponName);
    }
    selectCraft_LabelBufferSlot_6486C8 = (selectCraft_LabelBufferSlot_6486C8 + 1) & 3;
    return selectCraft_LabelBuffer_648218[bufferSlot];
}
