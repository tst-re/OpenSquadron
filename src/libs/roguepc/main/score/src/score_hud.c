/**
 * @file score_hud.c
 * @brief Per-frame craft-status colour animation, secondary-weapon icon
 *        selection, craft health query, and the pause-screen renderer.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "internal/score_internal.h"

#include "layers/types.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "math/vec.h"

double __cdecl score_GetCraftHealthFraction_47EF78(int craftSlot)
{
    if ( world_CraftSlots_704D40[craftSlot].cv.health > 0.0 )
        return (double)world_CraftSlots_704D40[craftSlot].cv.health
             / (double)world_CraftSlots_704D40[craftSlot].cv.maxHealth;
    else
        return 0.0;
}

void __cdecl score_AnimateCraftStatusColor_47BD10(struct score_state *sv, float dt)
{
    double healthExact;        // st7
    double scaledHealthExact;  // st7
    double pulseCos;           // st7
    double flashCos;           // st7
    double flashAlphaBase;     // [esp+8h] [ebp-70h]
    double pulseAlphaBase;     // [esp+2Ch] [ebp-4Ch]
    float health;              // [esp+6Ch] [ebp-Ch]
    float lerpT;               // [esp+70h] [ebp-8h]
    float scaledHealth;        // [esp+70h] [ebp-8h]
    float flashMix;            // [esp+70h] [ebp-8h]
    struct score_hud_element_color *keyframe; // [esp+74h] [ebp-4h]

    healthExact = score_GetCraftHealthFraction_47EF78(sv->craftIdx);
    /* st0 keeps the unrounded double for the 0.25 test (NaN -> danger) */
    health = (float)healthExact;
    if ( healthExact >= 0.25 )
    {
        /* gradient when postSpawnTimer <= 0 OR NaN */
        if ( !(world_CraftSlots_704D40[sv->craftIdx].cv.postSpawnTimer > 0.0) )
        {
            scaledHealthExact = (1.0 - health) * 4.0;
            scaledHealth = (float)scaledHealthExact;
            keyframe = score_HealthColorKeyframes_5FA1E8[(int32_t)scaledHealthExact + 1];
            lerpT = (float)(scaledHealth - (double)(int32_t)scaledHealth);
        }
        else
        {
            lerpT = (float)(1.0 - world_CraftSlots_704D40[sv->craftIdx].cv.postSpawnTimer / 1.0);
            keyframe = score_HealthColorKeyframes_5FA1E8[0];
            /* integer mov copy of the float */
            memcpy(&sv->prevHealthFraction, &health, sizeof(health));
        }
    }
    else
    {
        lerpT = (float)((0.25 - health) / 0.25);
        keyframe = score_HealthColorKeyframes_5FA1E8[3];
    }
    /* health dropped since the previous frame (NaN -> no flash) */
    if ( sv->prevHealthFraction > (double)health )
        sv->hitFlashTimer = 1.0f;
    sv->prevHealthFraction = health;
    /* keyframe[0] / [1] = row r fill / outline, keyframe[2] / [3] = row r+1 */
    sv->hudElementColor[2].R = (uint8_t)(int32_t)((double)keyframe->R + (double)(keyframe[2].R - keyframe->R) * (double)lerpT);
    sv->hudElementColor[2].G = (uint8_t)(int32_t)((double)keyframe->G + (double)(keyframe[2].G - keyframe->G) * (double)lerpT);
    sv->hudElementColor[2].B = (uint8_t)(int32_t)((double)keyframe->B + (double)(keyframe[2].B - keyframe->B) * (double)lerpT);
    sv->hudElementColor[2].A = 0xB9;
    sv->hudElementColor[3].R = (uint8_t)(int32_t)((double)keyframe[1].R + (double)(keyframe[3].R - keyframe[1].R) * (double)lerpT);
    sv->hudElementColor[3].G = (uint8_t)(int32_t)((double)keyframe[1].G + (double)(keyframe[3].G - keyframe[1].G) * (double)lerpT);
    sv->hudElementColor[3].B = (uint8_t)(int32_t)((double)keyframe[1].B + (double)(keyframe[3].B - keyframe[1].B) * (double)lerpT);
    sv->hudElementColor[3].A = 92;
    /* rounded float health < 0.25 OR NaN */
    if ( !(health >= 0.25f) )
    {
        pulseAlphaBase = (double)sv->hudElementColor[2].A;
        pulseCos = cos(sv->damagePulsePhase * (double)3.1415927f * 2.0);
        sv->hudElementColor[2].A = (uint8_t)(int32_t)((pulseCos + 1.0) / 2.0 * pulseAlphaBase);
        sv->damagePulsePhase = (float)((2.0 * lerpT + 1.0) * dt + sv->damagePulsePhase);
    }
    if ( sv->hitFlashTimer > 0.0f )
    {
        flashMix = (float)((sin(sv->hitFlashTimer * 2.0 * (double)3.1415927f * 2.0 - (double)1.5707964f) + 1.0) / 2.0);
        sv->hudElementColor[2].R = (uint8_t)(int32_t)((double)sv->hudElementColor[2].R
                                                    + (double)(255 - sv->hudElementColor[2].R) * (double)flashMix);
        sv->hudElementColor[2].G = (uint8_t)(int32_t)((double)sv->hudElementColor[2].G
                                                    + (double)(255 - sv->hudElementColor[2].G) * (double)flashMix);
        sv->hudElementColor[2].B = (uint8_t)(int32_t)((double)sv->hudElementColor[2].B
                                                    + (double)(255 - sv->hudElementColor[2].B) * (double)flashMix);
        flashAlphaBase = (double)sv->hudElementColor[2].A;
        flashCos = cos(sv->hitFlashTimer * 2.0 * (double)3.1415927f * 2.0);
        sv->hudElementColor[2].A = (uint8_t)(int32_t)((flashCos + 1.0) / 2.0 * flashAlphaBase);
        sv->hitFlashTimer = (float)(sv->hitFlashTimer - 1.0 * dt);
        /* clamp when < 0 OR NaN */
        if ( !(sv->hitFlashTimer >= 0.0f) )
            sv->hitFlashTimer = 0.0f;
    }
}

void __cdecl score_UpdateSecondaryWeaponIcons_47C1AF(struct score_state *sv)
{
    int torpVariant;      // [esp+0h] [ebp-10h]
    uint8_t iconGroup;    // [esp+8h] [ebp-8h]
    uint8_t iconVariant;  // [esp+Ch] [ebp-4h]

    switch ( craft_SecondaryWeaponType_704942 )
    {
        case SECWPN_MISSILE:
            iconGroup = 0;
            iconVariant = (loadsave_Flags_70423C[0] & 0x800) != 0;
            break;
        case SECWPN_MISSILE_SEEK:
            iconGroup = 0;
            iconVariant = 2;
            break;
        case SECWPN_BOMB:
            iconGroup = 3;
            iconVariant = (loadsave_Flags_70423C[0] & 0x10000) != 0;
            break;
        case SECWPN_TORP_HVY:
            iconGroup = 2;
            if ( (loadsave_Flags_70423C[0] & 0x2000) != 0 )
                torpVariant = 1;
            else
                torpVariant = (loadsave_Flags_70423C[0] & 0x4000) != 0 ? 2 : 0;
            iconVariant = (uint8_t)torpVariant;
            break;
        case SECWPN_CLUSTER:
            iconGroup = 1;
            iconVariant = (loadsave_Flags_70423C[0] & 0x8000) != 0;
            break;
        case SECWPN_TORP_HVY_SEEK:
            iconGroup = 2;
            iconVariant = 2;
            break;
        case SECWPN_CLUSTER_HOMING:
            iconGroup = 1;
            iconVariant = 2;
            break;
        default:
            iconGroup = 0;
            iconVariant = 0;
            break;
    }
    sv->secondaryWeaponIconGroup = iconGroup;
    sv->secondaryWeaponIconVariant = iconVariant;
}

void __cdecl score_RenderPauseScreen_47D455(struct game_mission_render_payload *payload, struct score_state *sv)
{
    unsigned int rowFlagsOff;   // edx
    unsigned int rowFlagsOn;    // eax
    char *strOn;                // eax
    char *strOff;               // eax
    double pulseSinR;           // st7
    double pulseSinG;           // st7
    double goalPulseCosR;       // st7
    double goalPulseCosG;       // st7
    char *goalText;             // eax
    char *optLabel;             // eax
    char *optLabel2;            // eax
    char *strVolMin;            // eax
    int fillProps;              // eax
    int backProps;              // eax
    char *rowText;              // eax
    double newTop;              // st7
    double fadeRatio;           // st7
    char *optValueText;         // [esp+4h] [ebp-16Ch]
    char *strVolMax;            // [esp+4h] [ebp-16Ch]
    float logoYawArg;           // [esp+4h] [ebp-16Ch]
    float yawFlip;              // [esp+Ch] [ebp-164h]
    double wobbleY;             // [esp+10h] [ebp-160h]
    double wobbleX;             // [esp+20h] [ebp-150h]
    BOOL facingFrontTmp;        // [esp+28h] [ebp-148h]
    struct score_pause_menu_row *rowsSelD2; // [esp+40h] [ebp-130h]
    struct score_pause_menu_row *rowsSelC2; // [esp+44h] [ebp-12Ch]
    struct score_pause_menu_row *rowsSelB2; // [esp+48h] [ebp-128h]
    struct score_pause_menu_row *rowsSelA2; // [esp+4Ch] [ebp-124h]
    int volSelTmp;              // [esp+64h] [ebp-10Ch]
    int volume;                 // [esp+68h] [ebp-108h]
    double baseG;               // [esp+6Ch] [ebp-104h]
    double baseR;               // [esp+78h] [ebp-F8h]
    int16_t *offsetsBase;       // [esp+84h] [ebp-ECh]
    int16_t *mapBase;           // [esp+88h] [ebp-E8h]
    struct layer *prevLayer;    // [esp+8Ch] [ebp-E4h]
    struct score_pause_menu_row *rowsSelD; // [esp+90h] [ebp-E0h]
    struct score_pause_menu_row *rowsSelC; // [esp+94h] [ebp-DCh]
    struct score_pause_menu_row *rowsSelB; // [esp+98h] [ebp-D8h]
    struct score_pause_menu_row *rowsSelA; // [esp+9Ch] [ebp-D4h]
    float logoYawDeg;           // [esp+A0h] [ebp-D0h]
    struct layer *lay;          // [esp+A4h] [ebp-CCh]
    struct layer *layB;         // [esp+A4h] [ebp-CCh]
    int maxRowWidth;            // [esp+A8h] [ebp-C8h]
    int aux;                    // [esp+ACh] [ebp-C4h]
    int goalsTop;               // [esp+ACh] [ebp-C4h]
    int col;                    // [esp+B0h] [ebp-C0h]
    int insPos;                 // [esp+B0h] [ebp-C0h]
    char text[80];              // [esp+B4h] [ebp-BCh] BYREF
    int idx;                    // [esp+104h] [ebp-6Ch]
    struct math_vec3 wobble;    // [esp+108h] [ebp-68h] BYREF
    int row;                    // [esp+114h] [ebp-5Ch]
    int penY;                   // [esp+118h] [ebp-58h]
    int goalsBottom;            // [esp+11Ch] [ebp-54h]
    struct math_pose camPose;   // [esp+120h] [ebp-50h] BYREF
    struct object_part *logoPart; // [esp+150h] [ebp-20h]
    int wrapCols;               // [esp+154h] [ebp-1Ch]
    int selRow;                 // [esp+158h] [ebp-18h]
    int barWidth;               // [esp+15Ch] [ebp-14h]
    struct score_pause_menu_row *rowEntry; // [esp+160h] [ebp-10h]
    float scale;                // [esp+164h] [ebp-Ch]
    int lineHeight;             // [esp+168h] [ebp-8h]
    int onOffWidth;             // [esp+16Ch] [ebp-4h]

    aux = 0;
    wrapCols = 27;
    lineHeight = 0;
    barWidth = 0;
    onOffWidth = 0;
    goalsBottom = 0;
    if ( camera_PausedExceptBlend_704FED )
        return;
    /* score_PauseMenuSoundSettings_5FA388[17].flags (decompiler dword_5FA410) is the
     * SUBTITLES row: bit 14 set, bits 13/15 cleared, bit 0 (selectable) =
     * speech volume != 0 */
    if ( game_Volumes_704250[GAME_VOLUME_SPEECH] )
    {
        rowFlagsOn = score_PauseMenuSoundSettings_5FA388[17].flags;
        HIWORD(rowFlagsOn) = HIWORD(score_PauseMenuSoundSettings_5FA388[17].flags);
        BYTE1(rowFlagsOn) = BYTE1(score_PauseMenuSoundSettings_5FA388[17].flags) & 0x1F | 0x40;
        LOBYTE(rowFlagsOn) = LOBYTE(score_PauseMenuSoundSettings_5FA388[17].flags) | 1;
        score_PauseMenuSoundSettings_5FA388[17].flags = rowFlagsOn;
    }
    else
    {
        rowFlagsOff = score_PauseMenuSoundSettings_5FA388[17].flags & 0xFFFF1FFE;
        BYTE1(rowFlagsOff) = ((uint16_t)(score_PauseMenuSoundSettings_5FA388[17].flags & 0x1FFE) >> 8) | 0x40;
        score_PauseMenuSoundSettings_5FA388[17].flags = rowFlagsOff;
    }
    if ( sv->menuPage )
    {
        if ( sv->menuPage == 1 )
        {
            rowsSelB = score_PauseMenuGameSettings_5FA330;
        }
        else
        {
            if ( sv->menuPage == 2 )
            {
                rowsSelC = score_PauseMenuSoundSettings_5FA388;
            }
            else
            {
                if ( sv->menuPage == 3 )
                    rowsSelD = score_PauseMenuAbortLevel_5FA430;
                else
                    rowsSelD = score_PauseMenuAbortGame_5FA478;
                rowsSelC = rowsSelD;
            }
            rowsSelB = rowsSelC;
        }
        rowsSelA = rowsSelB;
    }
    else
    {
        rowsSelA = score_PauseMenuRoot_5FA2C0;
    }
    rowEntry = rowsSelA;
    penY = 0;
    maxRowWidth = 0;
    selRow = 0;
    row = 0;
    /* terminator: the whole flags dword == 0xFFFF */
    while ( rowEntry->flags != 0xFFFF )
    {
        lay = &sv->layerPool[row];
        /* +0 of a layer is the forward link of this chain, +4 the back link */
        if ( row )
            prevLayer = &sv->layerPool[row - 1];
        else
            prevLayer = 0;
        sv->layerPool[row].prev = prevLayer;
        lay->next = &sv->layerPool[row + 1];
        lay->yTileCount = 1;
        lay->xTileCount = 1;
        if ( row )
            mapBase = (int16_t *)&lay->prev->layerMap[lay->prev->xTileCount];
        else
            mapBase = sv->layoutBufA;
        lay->layerMap = (uint16_t *)mapBase;
        if ( row )
            offsetsBase = (int16_t *)&lay->prev->offsets[lay->prev->xTileCount];
        else
            offsetsBase = sv->layoutBufB;
        lay->offsets = (layer_tile_offset *)offsetsBase;
        lay->properties = HAL_LAYER_USE_COLOR | HAL_LAYER_TILE_DIRECT | HAL_LAYER_PRIORITY_TOP;
        /* integer mov copy (bit copy) of camera->nearClip */
        memcpy(&lay->zOffset, &payload->camera->nearClip, sizeof(lay->zOffset));
        lay->yScale = 1.0f;
        lay->xScale = 1.0f;
        lay->color.r = 0xE1;
        lay->color.g = 0xAF;
        lay->color.b = 0;
        lay->color.a = 0xFF;
        if ( !lineHeight )
        {
            /* line height from the 'A\nA' probe */
            fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, AA_5FA7C0, 0, 0);
            lineHeight = lay->offsets[lay->xTileCount - 1].y;
        }
        if ( !onOffWidth )
        {
            /* widest of 'ON A' / 'OFF A' -> value column width */
            strOn = text_GetString_48CD2A(44);
            sprintf(text, "%sA", strOn);
            fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
            onOffWidth = lay->offsets[lay->xTileCount - 1].x;
            strOff = text_GetString_48CD2A(45);
            sprintf(text, "%sA", strOff);
            fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
            if ( onOffWidth < lay->offsets[lay->xTileCount - 1].x )
                onOffWidth = lay->offsets[lay->xTileCount - 1].x;
        }
        if ( !barWidth )
            barWidth = 100;
        if ( (rowEntry->flags & 0x4000) != 0 )
        {
            /* gold (dimmed) row */
            lay->color.r = 0xA0;
            lay->color.g = 125;
            lay->color.b = 0;
        }
        if ( (rowEntry->flags & 0x8000) != 0 )
        {
            /* white row */
            lay->color.r = 0xFF;
            lay->color.g = 0xFF;
            lay->color.b = 0xFF;
        }
        if ( (rowEntry->flags & 1) != 0 )
        {
            /* selectable; the cursor row pulses r/g */
            if ( sv->menuCursorRow == selRow )
            {
                baseR = (double)lay->color.r;
                pulseSinR = sin(sv->cursorBlinkPhaseA * (double)3.1415927f * 2.0);
                lay->color.r = (uint8_t)(int32_t)(pulseSinR * 40.0 + baseR);
                baseG = (double)lay->color.g;
                pulseSinG = sin(sv->cursorBlinkPhaseA * (double)3.1415927f * 2.0);
                lay->color.g = (uint8_t)(int32_t)(pulseSinG * 40.0 + baseG);
            }
            ++selRow;
        }
        if ( (rowEntry->flags & 0x10) != 0 )
        {
            /* mission goal slot textId: hidden if the level has no such
               objective or mission_PrimaryFlagBits_704946 has its bit */
            if ( !score_LevelObjectiveTextIds_5FA218[game_levelId_704264][rowEntry->textId]
              || ((1 << rowEntry->textId) & mission_PrimaryFlagBits_704946) != 0 )
            {
                --row;
                goto LABEL_18;
            }
            if ( sv->goalCueSpeakingIdx == rowEntry->textId )
            {
                /* goal currently being spoken pulses */
                goalPulseCosR = cos(sv->cursorBlinkPhaseA * (double)3.1415927f * 2.0);
                lay->color.r = (uint8_t)(int32_t)(goalPulseCosR * 30.0 + 160.0);
                goalPulseCosG = cos(sv->cursorBlinkPhaseA * (double)3.1415927f * 2.0);
                lay->color.g = (uint8_t)(int32_t)(goalPulseCosG * 30.0 + 125.0);
            }
            goalText = text_GetString_48CD2A(score_LevelObjectiveTextIds_5FA218[game_levelId_704264][rowEntry->textId]);
            sprintf(text, "# %s", goalText);
            /* word wrap after wrapCols chars: last space -> '\n' + 3-space indent */
            idx = 2;
            col = 0;
            while ( text[idx] )
            {
                if ( col > wrapCols )
                {
                    for ( col = idx; col > 0; --col )
                    {
                        if ( text[col] == 32 )
                        {
                            for ( aux = col; text[aux]; ++aux )
                                ;
                            while ( aux > col )
                            {
                                text[aux + 3] = text[aux];
                                --aux;
                            }
                            text[col] = 10;
                            insPos = col + 1;
                            text[insPos++] = 32;
                            text[insPos++] = 32;
                            text[insPos] = 32;
                            idx += 3;
                            col = idx - insPos;
                            break;
                        }
                    }
                }
                ++idx;
                ++col;
            }
            text[idx++] = 65;
            text[idx++] = 10;
            text[idx++] = 65;
            text[idx++] = 0;
            if ( ((1 << rowEntry->textId) & mission_SecondaryFlagBits_704945) != 0 )
            {
                /* goal done: '$' glyph instead of '#', green */
                text[0] = 36;
                lay->color.r = 70;
                lay->color.g = 0xE1;
                lay->color.b = 70;
            }
            fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
            lay->top = (float)penY;
            lay->xTileCount -= 2;
            for ( idx = 0; idx <= lay->xTileCount; ++idx )
            {
                if ( maxRowWidth < lay->offsets[idx].x )
                    maxRowWidth = lay->offsets[idx].x;
            }
            goalsBottom = lay->offsets[lay->xTileCount + 1].y + penY;
            penY += lineHeight / 3;
        }
        else
        {
            if ( (rowEntry->flags & 0x1000) != 0 )
            {
                /* spacer, textId = height in half lines */
                penY += lineHeight * rowEntry->textId / 2;
                --row;
                goto LABEL_18;
            }
            if ( (rowEntry->flags & 0xE) != 0 )
            {
                /* ON/OFF option, param = bit index; aux = option state */
                if ( (rowEntry->flags & 4) != 0 )
                {
                    aux = (1 << rowEntry->param) & loadsave_Flags_70423C[sv->craftIdx];
                }
                else if ( (rowEntry->flags & 8) != 0 )
                {
                    aux = (1 << rowEntry->param) & game_Options_704240;
                }
                else if ( (rowEntry->flags & 2) != 0 )
                {
                    aux = (1 << rowEntry->param) & l3d_VisibilityFlags_704D24;
                }
                else
                {
                    aux = 1;
                }
                if ( (rowEntry->flags & 0x100) != 0 )
                    aux = aux == 0;
                /* game_Options bit 4 (subtitles) shows OFF while speech volume is 0 */
                if ( (rowEntry->flags & 8) != 0 && rowEntry->param == 4 && !game_Volumes_704250[GAME_VOLUME_SPEECH] )
                    aux = 0;
                optLabel = text_GetString_48CD2A(rowEntry->textId);
                sprintf(text, "%s  A", optLabel);
                fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
                if ( maxRowWidth < onOffWidth + lay->offsets[lay->xTileCount - 1].x )
                    maxRowWidth = onOffWidth + lay->offsets[lay->xTileCount - 1].x;
                /* text 44 ON / 45 OFF */
                optValueText = text_GetString_48CD2A(45 - (aux != 0));
                optLabel2 = text_GetString_48CD2A(rowEntry->textId);
                sprintf(text, "%s\n%sAAA", optLabel2, optValueText);
                fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
                lay->top = (float)penY;
                lay->xTileCount -= 2;
            }
            else if ( (rowEntry->flags & 0x400) != 0 )
            {
                /* volume caption 'OFF ... MAX' (text 54 / 55) */
                strVolMax = text_GetString_48CD2A(55);
                strVolMin = text_GetString_48CD2A(54);
                sprintf(text, "%sAA\nA%sAA", strVolMin, strVolMax);
                fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
                lay->top = (float)penY;
                lay->xTileCount -= 2;
                penY -= lay->offsets[lay->xTileCount + 1].y;
            }
            else if ( (rowEntry->flags & 0x800) != 0 )
            {
                /* volume bar, glyph 'O' re-skinned with ovWbMaterial */
                sprintf(text, O_5FA7F4);
                fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
                *lay->layerMap = sv->ovWbMaterial;
                lay->top = (float)penY;
                if ( rowEntry->param )
                {
                    /* dark background bar */
                    lay->xScale = (float)(((double)barWidth + 2.0) / 16.0);
                    lay->yScale = 1.0f;
                    lay->color.b = 0;
                    lay->color.g = 0;
                    lay->color.r = 0;
                    lay->color.a = 127;
                    backProps = lay->properties;
                    LOBYTE(backProps) = (uint8_t)(backProps | 1);
                    lay->properties = backProps;
                    lay->left = (float)(-(barWidth + 2) / 2);
                }
                else
                {
                    /* fill bar: textId = volume channel 0/1/2 */
                    if ( rowEntry->textId )
                    {
                        if ( rowEntry->textId == 1 )
                            volSelTmp = game_Volumes_704250[GAME_VOLUME_SFX];
                        else
                            volSelTmp = game_Volumes_704250[GAME_VOLUME_SPEECH];
                        volume = volSelTmp;
                    }
                    else
                    {
                        volume = game_Volumes_704250[GAME_VOLUME_MUSIC];
                    }
                    aux = volume;
                    lay->color.a = 0xFF;
                    lay->xScale = (float)((double)barWidth / 16.0 / 127.0 * (double)volume);
                    /* xScale < 0.01f or NaN -> hidden */
                    if ( !(lay->xScale >= 0.01f) )
                    {
                        lay->xScale = 1.0f;
                        lay->color.a = 0;
                    }
                    lay->yScale = 0.8f;
                    fillProps = lay->properties;
                    LOBYTE(fillProps) = (uint8_t)(fillProps | 1);
                    lay->properties = fillProps;
                    lay->left = (float)(-barWidth / 2);
                    lay->top = (float)(lay->top + 1.0);
                    penY -= lay->offsets[lay->xTileCount - 1].y;
                }
                lay->xTileCount -= 2;
            }
            else
            {
                /* header / action rows: centred; 49 YES / 50 NO at -/+50 px (640-scaled) */
                rowText = text_GetString_48CD2A(rowEntry->textId);
                sprintf(text, "%sA\nA", rowText);
                fonts_LayoutText_434518(subtitles_FontSlotId_7041CC, lay, 0x50u, text, 0, 0);
                lay->xTileCount -= 2;
                if ( rowEntry->textId == 49 )
                {
                    lay->left = (float)(-50 * (int)app_GetXResolution_46CA7A() / 640);
                }
                else if ( rowEntry->textId == 50 )
                {
                    lay->left = (float)(50 * (int)app_GetXResolution_46CA7A() / 640 - lay->offsets[lay->xTileCount].x);
                }
                else
                {
                    lay->left = (float)(-lay->offsets[lay->xTileCount].x / 2);
                }
                lay->top = (float)penY;
            }
        }
        penY += lay->offsets[lay->xTileCount + 1].y;
LABEL_18:
        ++row;
        ++rowEntry;
    }
    /* page 0 without goals: use row 1 top */
    if ( !sv->menuPage && !goalsBottom )
        goalsBottom = (int32_t)sv->layerPool[1].top;
    if ( goalsBottom > 0 )
    {
        /* goals block at H/10 + centred remainder, min 16 px; aux = shift */
        penY -= goalsBottom;
        goalsTop = payload->camera->viewportHeight / 10 + (payload->camera->viewportHeight / 2 - goalsBottom) / 2;
        if ( goalsTop < 16 )
            goalsTop = 16;
        aux = goalsTop - payload->camera->viewportHeight / 2;
    }
    if ( sv->menuPage )
    {
        if ( sv->menuPage == 1 )
        {
            rowsSelB2 = score_PauseMenuGameSettings_5FA330;
        }
        else
        {
            if ( sv->menuPage == 2 )
            {
                rowsSelC2 = score_PauseMenuSoundSettings_5FA388;
            }
            else
            {
                if ( sv->menuPage == 3 )
                    rowsSelD2 = score_PauseMenuAbortLevel_5FA430;
                else
                    rowsSelD2 = score_PauseMenuAbortGame_5FA478;
                rowsSelC2 = rowsSelD2;
            }
            rowsSelB2 = rowsSelC2;
        }
        rowsSelA2 = rowsSelB2;
    }
    else
    {
        rowsSelA2 = score_PauseMenuRoot_5FA2C0;
    }
    rowEntry = rowsSelA2;
    row = 0;
    while ( 1 )
    {
        if ( rowEntry->flags != 0xFFFF )
        {
            layB = &sv->layerPool[row];
            if ( (rowEntry->flags & 0x1000) != 0 )
            {
                --row;
LABEL_134:
                ++row;
                ++rowEntry;
                continue;
            }
            if ( (rowEntry->flags & 0x10) != 0 )
            {
                if ( !score_LevelObjectiveTextIds_5FA218[game_levelId_704264][rowEntry->textId]
                  || ((1 << rowEntry->textId) & mission_PrimaryFlagBits_704946) != 0 )
                {
                    --row;
                    goto LABEL_134;
                }
                sv->layerPool[row].left = (float)(-maxRowWidth / 2);
            }
            else if ( (rowEntry->flags & 0xE) != 0 )
            {
                /* pass 2: right-align ON/OFF value tiles to maxRowWidth */
                --sv->layerPool[row].xTileCount;
                for ( idx = 0; idx < layB->xTileCount && layB->offsets->y >= layB->offsets[idx].y; ++idx )
                    ;
                while ( idx < layB->xTileCount )
                {
                    layB->offsets[idx].x = (int16_t)(maxRowWidth - (layB->offsets[layB->xTileCount].x - layB->offsets[idx].x));
                    layB->offsets[idx++].y = layB->offsets->y;
                }
                layB->left = (float)(-maxRowWidth / 2);
            }
            else if ( (rowEntry->flags & 0x400) != 0 )
            {
                for ( idx = 0;
                      idx < sv->layerPool[row].xTileCount
                   && sv->layerPool[row].offsets->y >= sv->layerPool[row].offsets[idx].y;
                      ++idx )
                {
                    ;
                }
                /* volume caption: hide probe glyphs, spread OFF / MAX around the bar */
                sv->layerPool[row].layerMap[idx] = 0xFFFF;
                layB->layerMap[idx - 1] = 0xFFFF;
                layB->layerMap[idx - 2] = 0xFFFF;
                layB->left = (float)(-barWidth / 2 - layB->offsets[idx - 1].x);
                aux = barWidth + layB->offsets[idx - 1].x;
                while ( idx < layB->xTileCount )
                {
                    layB->offsets[idx].x += (int16_t)aux;
                    layB->offsets[idx++].y = layB->offsets->y;
                }
            }
            /* goalsBottom > top (false on NaN): rows above the goals bottom
               shift by aux; otherwise (incl. NaN top) centre vertically */
            if ( goalsBottom > 0 && (double)goalsBottom > layB->top )
            {
                layB->top = (float)((double)aux + layB->top);
            }
            else
            {
                if ( goalsBottom <= 0 )
                    newTop = (double)(-penY / 2) + layB->top;
                else
                    newTop = (double)((payload->camera->viewportHeight / 2 - penY) / 2 - goalsBottom) + layB->top;
                layB->top = (float)newTop;
            }
            goto LABEL_134;
        }
        break;
    }
    if ( row > 0 && sv->pauseMenuState == 3 )
    {
        /* splice the chain (forward link of layerPool[row - 1]) in front of
           camera->overlayPass1 */
        sv->layerPool[row - 1].next = payload->camera->overlayPass1;
        if ( sv->layerPool[row - 1].next )
            sv->layerPool[row - 1].next->prev = &sv->layerPool[row - 1];
        sv->layerPool[0].prev = 0;
        payload->camera->overlayPass1 = sv->layerPool;
    }
    math_BuildPoseFromMatrix4x3_46F44C(&camPose, &viewport_States_705000[0].activeCamera->matrix);
    camPose.position.x = camPose.position.x + camPose.axisX.x;
    camPose.position.y = camPose.position.y + camPose.axisX.y;
    camPose.position.z = camPose.position.z + camPose.axisX.z;
    /* result overwritten by the memcpy below (dead in the original) */
    math_BuildMatrix4x3FromPose_46F260(&sv->pauseQuadNode.localTransform, &camPose, 1.0f);
    memcpy(&sv->pauseQuadNode.localTransform, &viewport_States_705000[0].activeCamera->matrix, 0x30u);
    /* background quad matrix = camera matrix translated by m[2], m[5], m[8] */
    math_TranslateMatrix_568580(
        &sv->pauseQuadNode.localTransform,
        sv->pauseQuadNode.localTransform.m[2],
        sv->pauseQuadNode.localTransform.m[5],
        sv->pauseQuadNode.localTransform.m[8]);
    /* background quad alpha = 128 * min(progress / 0.5, 1); fst keeps the
       unrounded value for the > 1.0 compare */
    fadeRatio = sv->pauseMenuFade / 0.5;
    scale = (float)fadeRatio;
    if ( fadeRatio > 1.0 )
        scale = 1.0f;
    sv->pauseQuadFace.color.a = (uint8_t)(int32_t)(128.0 * scale);
    /* link the background quad scene node (sv+0xC74) into renderListCockpit */
    sv->pauseQuadNode.nextSibling = (struct hal_scene_node *)*payload->renderListCockpit;
    if ( sv->pauseQuadNode.nextSibling )
        sv->pauseQuadNode.nextSibling->prev_scene_node = &sv->pauseQuadNode.nextSibling;
    sv->pauseQuadNode.prev_scene_node = 0;
    *payload->renderListCockpit = &sv->pauseQuadNode;
    /* logo scale 0..0.18 and yaw 0..360 over an ease-in-out of the progress */
    scale = (float)((1.0 - (cos(sv->pauseMenuFade * (double)3.1415927f) + 1.0) / 2.0) * (double)0.18f);
    logoYawDeg = (float)((1.0 - (cos(sv->pauseMenuFade * (double)3.1415927f) + 1.0) / 2.0) * 360.0);
    if ( scale > (double)0.01f )
    {
        /* key light (node 1) direction follows the spin angle pauseMenuPhase */
        score_LogoLightList_5FA4C0[1].worldDir.x = (float)sin(sv->pauseMenuPhase);
        score_LogoLightList_5FA4C0[1].worldDir.y = (float)cos(sv->pauseMenuPhase);
        score_LogoLightList_5FA4C0[1].worldDir.z = 0.0f;
        math_Vec3Normalize_568A80(&score_LogoLightList_5FA4C0[1].worldDir);
        /* back side faces the camera between 90 and 270 deg -> no 180 flip */
        facingFrontTmp = logoYawDeg > 90.0 && logoYawDeg < 270.0;
        row = facingFrontTmp;
        /* wobble: rotation angles in degrees here, glow offset below */
        wobbleX = sin(sv->cursorBlinkPhaseB * 30.0 / 39.0) * 2.5;
        wobble.x = (float)((sin(sv->cursorBlinkPhaseB * 30.0 / 67.0) * (double)1.2f + wobbleX) * (double)0.8f);
        wobbleY = sin(sv->cursorBlinkPhaseB * 30.0 / 47.0) * 2.5;
        wobble.y = (float)((sin(sv->cursorBlinkPhaseB * 30.0 / 53.0) * (double)1.1f + wobbleY) * (double)0.8f
                         + logoYawDeg);
        wobble.z = 0.0f;
        logoPart = &sv->logoRef->part0;
        math_SetScaleMatrix_568670(&logoPart->matrix, scale, scale, scale);
        math_RotateMatrixX_5686B0(&logoPart->matrix, wobble.x);
        if ( row )
            yawFlip = 0.0f;
        else
            yawFlip = 180.0f;
        logoYawArg = wobble.y + yawFlip;
        math_RotateMatrixY_568790(&logoPart->matrix, logoYawArg);
        math_TranslateMatrix_568580(&logoPart->matrix, 0.0f, 0.0f, 1.0f);
        /* link logo part0 into renderListHud */
        sv->logoRef->part0.links[0] = *payload->renderListHud;
        if ( sv->logoRef->part0.links[0] )
            ((struct object_part *)sv->logoRef->part0.links[0])->links[1] = &sv->logoRef->part0;
        *payload->renderListHud = &sv->logoRef->part0;
        sv->logoRef->part0.links[1] = 0;
        if ( sv->logoWindowMesh )
        {
            /* logo window glow lit by the private light list
               (hob_meshdef0 +0x10, field i4) */
            ((struct hob_meshdef0 *)sv->logoWindowMesh->meshPtr)->i4 = score_LogoLightList_5FA4C0;
            wobble.x = (float)(cos(sv->cursorBlinkPhaseB * 30.0 * (double)1.1f * (double)3.1415927f / 180.0) * (double)0.1f);
            wobble.y = (float)(sin(sv->cursorBlinkPhaseB * 30.0 * (double)1.3f * (double)3.1415927f / 180.0) * (double)0.1f);
            wobble.z = (float)(sin(sv->cursorBlinkPhaseB * 30.0 * (double)3.1415927f / 180.0) * (double)0.1f - 0.0);
            craftFx_TransformGlowVerts_414948(sv->logoWindowMesh->meshPtr, &sv->logoRef->part0.matrix, &wobble);
        }
        /* clears camera +4 (lightList) while the logo is visible */
        payload->camera->lightList = 0;
    }

}
