/**
 * @file score_message.c
 * @brief Score module message-bus handler (HUD overlay lifecycle).
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 */

#include "internal/score_internal.h"

#include "math/matrix.h"
#include "message/message.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


int __cdecl score_HandleMessage_47A6B5(struct message_object *self, enum message_event_type eventType, void *data)
{
    int16_t ovPlayerMaterialSlotIndex;                 // ax
    struct radar_state *radarState;                    // eax
    int selectedCraftIdx;                              // eax
    int16_t ovCraftMaterialSlotIndex;                  // ax
    int16_t ovSecondaryWeaponMaterialSlotIndex;        // ax
    int16_t ovSecondaryWeaponLevelMaterialSlotIndex;   // ax
    struct object_mesh_dir_entry *meshN0;              // eax
    struct object_mesh_dir_entry *meshN1;              // eax
    struct object_mesh_dir_entry *meshN3;              // eax
    struct object_mesh_dir_entry *meshLI;              // eax
    struct object_mesh_dir_entry *meshSH;              // eax
    struct object_simple_instance *logoInstance;       // eax
    struct object_mesh_dir_entry *logoWindowMeshEntry; // eax
    int16_t ovWbMaterialSlotIndex;                     // ax
    int16_t ovWpMaterialSlotIndex;                     // ax
    double fadeOut;                                    // st7
    double fadeIn;                                     // st7
    float wipeSlide;                                   // [esp+Ch] [ebp-74h]
    int linkSlotWorld;                                 // [esp+20h] [ebp-60h]
    int linkSlotWeapon;                                // [esp+24h] [ebp-5Ch]
    int linkSlotLives;                                 // [esp+28h] [ebp-58h]
    float wipeRestValue;                               // [esp+30h] [ebp-50h]
    int16_t *ammoDigitMaterials;                       // [esp+3Ch] [ebp-44h]
    int radarInCockpit;                                // [esp+48h] [ebp-38h]
    _DWORD *radarNodeCockpit;                          // [esp+4Ch] [ebp-34h]
    _DWORD *radarNodeHud;                              // [esp+4Ch] [ebp-34h]
    int16_t lifeTimerStep;                             // [esp+50h] [ebp-30h]
    struct object_mesh_dir_entry *meshSY;              // [esp+58h] [ebp-28h]
    struct object_mesh_dir_entry *meshKR;              // [esp+58h] [ebp-28h]
    char path[20];                                     // [esp+5Ch] [ebp-24h] BYREF
    struct score_state *sv;                            // [esp+70h] [ebp-10h]
    int i;                                             // [esp+74h] [ebp-Ch]
    struct math_matrix4x3 *radarMatrix;                // [esp+78h] [ebp-8h] BYREF
    int linkSlot;                                      // [esp+7Ch] [ebp-4h]
    struct game_mission_render_payload *payload = (struct game_mission_render_payload *)data;

    sv = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            sv = gsys_Malloc_5846F0(0xF64u, 0);
            self->vars = sv;
            if ( !sv )
                _assert(SV_NEQ_NULL_5FA6CC, SCORE_C_5FA6A0, 600);
            /* slot 0 = full-screen wipe quad (ov_wp / ov_wb, linked only while the wipe runs) */
            score_InitHudElement_47BBAA(sv, 0, (uint16_t *)&sv->ovWpMaterial, 0, 0, 0, 2.0f, 0);
            sv->hudElement[0].properties |= 0x2400003u;
            score_WipeColor_704CBC.A = 0;
            score_WipeColor_704CBC.B = 0;
            score_WipeColor_704CBC.G = 0;
            score_WipeColor_704CBC.R = 0;
            sv->wipeProgress = 0.0f;
            sv->wipeRate = 0.0f;
            /* slot 7 = radar frame (ov/radar strip, 4 tiles of 32 px) */
            i = score_ProbeVariantPath_47A310(path, OV_RADAR_PATH_5FA6D8, (char)game_AssetVariant_704FE0);
            halHelper_LoadMaterialList_46C416(path, 0, (uint16_t *)sv, 0, 0);
            if ( i )
            {
                score_InitHudElement_47BBAA(
                    sv,
                    7,
                    (uint16_t *)sv,
                    (layer_tile_offset *)sv->slot7StripUV,
                    166,
                    -221,
                    1.0f,
                    1);
                sv->hudElement[7].yTileCount = 4;
            }
            else
            {
                score_InitHudElement_47BBAA(sv, 7, (uint16_t *)sv, 0, 166, -221, 1.0f, 0);
            }
            for ( i = 0; i < 4; ++i )
            {
                sv->slot7StripUV[i].u = 0;
                sv->slot7StripUV[i].v = (int16_t)(32 * i);
            }
            sv->hudElement[7].properties |= 0x2400003u;
            sv->hudElementColor[7].R = 0xBE;
            sv->hudElementColor[7].G = 5;
            sv->hudElementColor[7].B = 0;
            /* slot 8 = player id badge */
            score_InitHudElement_47BBAA(sv, 8, (uint16_t *)&sv->ovPlayerIdMaterial, 0, 228, -157, 2.0f, 0);
            ovPlayerMaterialSlotIndex = halHelper_LoadAsMaterial_46C343(OV_OV_PLAYER_ID_PATH_5FA6E4, 0, 0);
            sv->ovPlayerIdMaterial = ovPlayerMaterialSlotIndex;
            sv->hudElement[8].properties |= 0x2400003u;
            sv->hudElementColor[8].R = 31;
            sv->hudElementColor[8].G = 0xA5;
            sv->hudElementColor[8].B = 12;
            radarState = radar_Init_475533(&sv->radarGeoPool, &radarMatrix);
            sv->radarGeoHandle = radarState;
            math_SetScaleMatrix_568670(radarMatrix, 0.13f, 0.13f, 0.2f);
            math_TranslateMatrix_568580(radarMatrix, 0.55f, -0.372f, 0.9f);
            selectedCraftIdx = world_GetCraftSelectedCraftIdx_4D9D56(0);
            strcpy(path, score_OverlayCraftPaths_5FA190[selectedCraftIdx]);
            i = score_ProbeVariantPath_47A310(path, 0, (char)game_AssetVariant_704FE0);
            ovCraftMaterialSlotIndex = halHelper_LoadAsMaterial_46C343(path, 0, 0);
            sv->ovCraftMaterial = ovCraftMaterialSlotIndex;
            /* slot 2 = craft silhouette; slot 3 = same material 2 px up-left at 1.05f */
            score_InitHudElement_47BBAA(sv, 2, (uint16_t *)&sv->ovCraftMaterial, 0, -280, -200, 1.0f, i != 0);
            sv->hudElement[2].properties |= 0x2400003u;
            score_InitHudElement_47BBAA(sv, 3, (uint16_t *)&sv->ovCraftMaterial, 0, -282, -202, 1.05f, i != 0);
            sv->hudElement[3].properties |= 0x2400003u;
            i = score_ProbeVariantPath_47A310(path, OV_OV_FONT_PATH_5FA6F4, (char)game_AssetVariant_704FE0);
            halHelper_LoadStripAsMaterials_46C68D(path, AA_5FA700, 0x14u, sv->fontGlyphs, 1000, 0);
            /* slot 1 = lives digit (font glyph), alpha starts at 100 */
            score_InitHudElement_47BBAA(sv, 1, (uint16_t *)sv->fontGlyphs, 0, -256, -180, 1.0f, 1);
            sv->hudElement[1].properties |= 0x2400003u;
            sv->hudElementColor[1].A = 100;
            /* slot 4 = ammo digits: two-tile strip over cachedDigitHi / cachedDigitLo */
            score_InitHudElement_47BBAA(
                sv,
                4,
                (uint16_t *)&sv->cachedDigitHi,
                (layer_tile_offset *)sv->slot4DigitUV,
                -254,
                162 - (i != 0),
                1.0f,
                1);
            sv->hudElement[4].properties |= 0x2400003u;
            sv->slot4DigitUV[0].u = 0;
            sv->slot4DigitUV[1].u = 16;
            sv->slot4DigitUV[1].v = 0;
            sv->slot4DigitUV[0].v = 0;
            /* slot 5 = secondary weapon icon, slot 6 = its level icon */
            score_InitHudElement_47BBAA(sv, 5, (uint16_t *)&sv->ovSecondaryWeaponMaterial, 0, -280, 140, 1.0f, 0);
            score_UpdateSecondaryWeaponIcons_47C1AF(sv);
            sprintf(path, "ov/ov_2_%s", score_OverlaySecondaryWeaponPaths_5FA1B8[sv->secondaryWeaponIconGroup]);
            if ( score_ProbeVariantPath_47A310(path, 0, (char)game_AssetVariant_704FE0) )
            {
                sv->hudElement[5].yScale = 1.0f;
                sv->hudElement[5].xScale = 1.0f;
            }
            ovSecondaryWeaponMaterialSlotIndex = halHelper_LoadAsMaterial_46C343(path, 0, 0);
            sv->ovSecondaryWeaponMaterial = ovSecondaryWeaponMaterialSlotIndex;
            sv->hudElement[5].properties |= 0x2400003u;
            sv->hudElementColor[5] = score_SecondaryWeaponGroupColors_5FA1D8[sv->secondaryWeaponIconVariant];
            score_InitHudElement_47BBAA(
                sv,
                6,
                (uint16_t *)&sv->ovSecondaryWeaponVariantMaterial,
                0,
                -280,
                140,
                1.0f,
                0);
            sprintf(path, "ov/ov_2_lv%c", sv->secondaryWeaponIconVariant + 49);
            if ( score_ProbeVariantPath_47A310(path, 0, (char)game_AssetVariant_704FE0) )
            {
                sv->hudElement[6].yScale = 1.0f;
                sv->hudElement[6].xScale = 1.0f;
            }
            ovSecondaryWeaponLevelMaterialSlotIndex = halHelper_LoadAsMaterial_46C343(path, 0, 0);
            sv->ovSecondaryWeaponVariantMaterial = ovSecondaryWeaponLevelMaterialSlotIndex;
            sv->hudElement[6].properties |= 0x2400003u;
            sv->hudElementColor[6] = score_SecondaryWeaponVariantColors_5FA1C8[sv->secondaryWeaponIconVariant];
            sv->livesDigitTimer = 0;
            sv->damagePulsePhase = 0.0f;
            sv->damageOverlayBaseAmp = 1.0f;
            /* cockpit quads (camera subtype 3): [0] sy <- slot 5, [6] kr <- slot 6,
               [1..3] n0/n1/n3 <- slot 4 digits, [4] li <- slot 1, [5] sh <- slot 2 */
            meshSY = cockpit_LookupMesh_40E33A(CKP_SY_5FA724);
            if ( meshSY )
            {
                score_BindQuadFace_47A3AB(sv->cockpitQuad, meshSY, 1);
                meshKR = cockpit_LookupMesh_40E33A(CKP_KR_5FA72C);
                if ( meshKR )
                {
                    score_BindQuadFace_47A3AB(&sv->cockpitQuad[6], meshKR, 1);
                    meshN0 = cockpit_LookupMesh_40E33A(CKP_N0_5FA734);
                    score_BindQuadFace_47A3AB(&sv->cockpitQuad[1], meshN0, 1);
                    meshN1 = cockpit_LookupMesh_40E33A(CKP_N1_5FA73C);
                    score_BindQuadFace_47A3AB(&sv->cockpitQuad[2], meshN1, 1);
                    meshN3 = cockpit_LookupMesh_40E33A(CKP_N3_5FA744);
                    score_BindQuadFace_47A3AB(&sv->cockpitQuad[3], meshN3, 1);
                    meshLI = cockpit_LookupMesh_40E33A(CKP_LI_5FA74C);
                    score_BindQuadFace_47A3AB(&sv->cockpitQuad[4], meshLI, 1);
                    meshSH = cockpit_LookupMesh_40E33A(CKP_SH_5FA754);
                    score_BindQuadFace_47A3AB(&sv->cockpitQuad[5], meshSH, 1);
                    sv->cockpitQuadsBound = 1;
                }
            }
            else
            {
                sv->cockpitQuadsBound = 0;
            }
            /* The original has a constant if (1) here; its dead else branch loads
               a different logo model. */
            object_LoadModel_46FA6C(GNRC_STUFF_R_LOGO_REF_PATH_5FA75C, 0, 0, 0);
            logoInstance = object_LookupAndAllocInstance_4706D7(R_LOGO_REF_5FA774);
            sv->logoRef = logoInstance;
            object_SetFlags_471D89(&sv->logoRef->header, 0, 0x30440000u, 0x100008u);
            if ( (game_Options_704240 & 1) != 0 )
                object_SetFlags_471D89(&sv->logoRef->header, 0, 0x10420000u, 0x31C00000u);
            logoWindowMeshEntry = object_LookupMeshByName_471CFC(&sv->logoRef->header, WND_A_5FA7A0);
            sv->logoWindowMesh = logoWindowMeshEntry;
            sv->pauseMenuState = 0;
            ovWbMaterialSlotIndex = halHelper_LoadAsMaterial_46C343(OV_OV_WB_PATH_5FA7A8, 0, 0);
            sv->ovWbMaterial = ovWbMaterialSlotIndex;
            ovWpMaterialSlotIndex = halHelper_LoadAsMaterial_46C343(OV_OV_WP_PATH_5FA7B4, 0, 0);
            sv->ovWpMaterial = ovWpMaterialSlotIndex;
            score_FadeAlpha_704CC0 = 1.0f;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[11], self);
            sv->craftIdx = 0;
            break;
        case MSG_EVENT_DESTROY:
            object_DisposeInstance_4710E0(&sv->logoRef->header);
            gsys_free_584960(sv->radarGeoHandle);
            break;
        case MSG_EVENT_TICK:
            lifeTimerStep = (int16_t)(int32_t)(*(float *)data * 256.0);
            if ( (l3d_VisibilityFlags_704D24 & 0x100) | (l3d_VisibilityFlags_704D24 & 0x80) )
            {
                fadeOut = score_FadeAlpha_704CC0 - *(float *)data / 0.5;
                score_FadeAlpha_704CC0 = (float)fadeOut;
                /* fcomp on the unrounded value; taken when < 0 OR NaN */
                if ( !(fadeOut >= 0.0) )
                    score_FadeAlpha_704CC0 = 0.0f;
            }
            else
            {
                fadeIn = *(float *)data / 0.5 + score_FadeAlpha_704CC0;
                score_FadeAlpha_704CC0 = (float)fadeIn;
                if ( fadeIn > 1.0 )
                    score_FadeAlpha_704CC0 = 1.0f;
            }
            /* lives digit: invisible below 0x100, fades in to 0x180, then the
               timer advances twice per frame, solid until 0x680, fades out to
               0x780, then 0xFFFF = off */
            if ( sv->livesDigitTimer != 0xFFFF )
            {
                sv->livesDigitTimer += lifeTimerStep;
                if ( sv->livesDigitTimer >= 0x100u )
                {
                    if ( sv->livesDigitTimer >= 0x180u )
                    {
                        sv->livesDigitTimer += lifeTimerStep;
                        if ( sv->livesDigitTimer >= 0x680u )
                        {
                            if ( sv->livesDigitTimer >= 0x780u )
                            {
                                sv->hudElementColor[1].A = 0;
                                sv->livesDigitTimer = 0xFFFF;
                            }
                            else
                            {
                                sv->hudElementColor[1].A = (uint8_t)(255 * (1920 - sv->livesDigitTimer) / 256);
                            }
                        }
                        else
                        {
                            sv->hudElementColor[1].A = 0xFF;
                        }
                    }
                    else
                    {
                        sv->hudElementColor[1].A = (uint8_t)(255 * (sv->livesDigitTimer - 256) / 128);
                    }
                }
                else
                {
                    sv->hudElementColor[1].A = 0;
                }
            }
            score_AnimateCraftStatusColor_47BD10(sv, *(float *)data);
            score_TickPauseMenu_47C45D(sv, *(float *)data);
            i = weapons2_GetSecondaryWeaponAmmo_4243FA();
            if ( (unsigned int)i > 0x63 )
                i = 99;
            sv->cachedDigitHi = sv->fontGlyphs[i / 10];
            sv->cachedDigitLo = sv->fontGlyphs[i % 10];
            if ( i < 10 )
                ammoDigitMaterials = &sv->cachedDigitLo;
            else
                ammoDigitMaterials = &sv->cachedDigitHi;
            sv->hudElement[4].tileMap = (uint16_t *)ammoDigitMaterials;
            sv->hudElement[4].xTileCount = (i >= 10) + 1;
            if ( sv->hudElement[4].xTileCount == 1 )
                sv->hudElement[4].left = (float)((double)app_GetXResolution_46CA7A() * -254.0 / 640.0);
            else
                sv->hudElement[4].left = (float)((double)app_GetXResolution_46CA7A() * -262.0 / 640.0);
            radar_Tick_477871(sv->radarGeoHandle, *(float *)data);
            if ( sv->wipeProgress > 0.0f )
            {
                sv->wipeProgress = sv->wipeProgress - sv->wipeRate * *(float *)data;
                /* entered when <= 0 OR NaN. A != 0 (cover wipe) parks at
                   0.001f so the quad stays linked; A == 0 ends the wipe */
                if ( !(sv->wipeProgress > 0.0f) )
                {
                    if ( score_WipeColor_704CBC.A )
                        wipeRestValue = 0.001f;
                    else
                        wipeRestValue = 0.0f;
                    sv->wipeProgress = wipeRestValue;
                }
            }
            break;
        case MSG_EVENT_RENDER:
            radarInCockpit = 0;
            radar_Render_47617B(sv->radarGeoHandle);
            if ( viewport_States_705000[0].activeCamera->subtype == 3
              && (loadsave_Flags_70423C[0] & 0x20) != 0
              && radar_HasCockpitAnchor_47616D(sv->radarGeoHandle) )
            {
                /* radar drawn inside the cockpit: push it on renderListCockpit */
                radarNodeCockpit = (_DWORD *)sv->radarGeoPool;
                *radarNodeCockpit = (_DWORD)(uintptr_t)*payload->renderListCockpit;
                if ( *radarNodeCockpit )
                    *(_DWORD *)(*radarNodeCockpit + 4) = (_DWORD)(uintptr_t)radarNodeCockpit;
                *(radarNodeCockpit + 1) = 0;
                *payload->renderListCockpit = radarNodeCockpit;
                radarInCockpit = 1;
            }
            if ( !((l3d_VisibilityFlags_704D24 & 0x100) | (l3d_VisibilityFlags_704D24 & 0x80))
              || score_FadeAlpha_704CC0 > 0.0f
              || viewport_States_705000[0].activeCamera->subtype == 3 )
            {
                if ( !radarInCockpit )
                {
                    /* otherwise push the radar on renderListHud */
                    radarNodeHud = (_DWORD *)sv->radarGeoPool;
                    *radarNodeHud = (_DWORD)(uintptr_t)*payload->renderListHud;
                    if ( *radarNodeHud )
                        *(_DWORD *)(*radarNodeHud + 4) = (_DWORD)(uintptr_t)radarNodeHud;
                    *(radarNodeHud + 1) = 0;
                    *payload->renderListHud = radarNodeHud;
                }
                for ( i = 8; i >= 0; --i )
                {
                    switch ( i )
                    {
                        case 0:
                            linkSlot = -1;
                            break;
                        case 1:
                            if ( radarInCockpit || sv->livesDigitTimer == 0xFFFF )
                                linkSlotLives = -1;
                            else
                                linkSlotLives = i;
                            linkSlot = linkSlotLives;
                            break;
                        case 2:
                        case 3:
                        case 7:
                        case 8:
                            if ( radarInCockpit )
                                linkSlotWorld = -1;
                            else
                                linkSlotWorld = i;
                            linkSlot = linkSlotWorld;
                            break;
                        case 4:
                        case 5:
                        case 6:
                            if ( !world_GetCraftSelectedCraftIdx_4D9D56(0) && craft_SecondaryWeaponType_704942 == SECWPN_ION_CANNON
                              || world_GetCraftSelectedCraftIdx_4D9D56(0) == 4
                              || craft_SecondaryWeaponType_704942 == SECWPN_NONE
                              || radarInCockpit )
                            {
                                linkSlotWeapon = -1;
                            }
                            else
                            {
                                linkSlotWeapon = i;
                            }
                            linkSlot = linkSlotWeapon;
                            break;
                        default:
                            linkSlot = i;
                            break;
                    }
                    if ( linkSlot >= 0 )
                    {
                        sv->hudElement[i].color.r = sv->hudElementColor[i].R;
                        sv->hudElement[i].color.g = sv->hudElementColor[i].G;
                        sv->hudElement[i].color.b = sv->hudElementColor[i].B;
                        /* fild(byte alpha) * fade in x87 precision, ftol truncates */
                        sv->hudElement[i].color.a = (uint8_t)(int32_t)((double)sv->hudElementColor[i].A * score_FadeAlpha_704CC0);
                        sv->hudElement[linkSlot].next = (struct score_hud_element *)payload->camera->overlayPass1;
                        if ( sv->hudElement[linkSlot].next )
                            sv->hudElement[linkSlot].next->prev = &sv->hudElement[linkSlot];
                        sv->hudElement[linkSlot].prev = 0;
                        payload->camera->overlayPass1 = (struct layer *)&sv->hudElement[linkSlot];
                    }
                    if ( sv->cockpitQuadsBound && viewport_States_705000[0].activeCamera->subtype == 3 )
                    {
                        switch ( i )
                        {
                            case 1:
                                score_SetQuadFaceMaterial_47A664(
                                    &sv->cockpitQuad[4],
                                    *sv->hudElement[i].tileMap,
                                    &sv->hudElementColor[i]);
                                break;
                            case 2:
                                score_SetQuadFaceMaterial_47A664(
                                    &sv->cockpitQuad[5],
                                    *sv->hudElement[i].tileMap,
                                    &sv->hudElementColor[i]);
                                break;
                            case 4:
                                if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4
                                  || craft_SecondaryWeaponType_704942 == SECWPN_NONE )
                                {
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[1], 0xFFFFu, &sv->hudElementColor[i]);
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[2], 0xFFFFu, &sv->hudElementColor[i]);
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[3], 0xFFFFu, &sv->hudElementColor[i]);
                                }
                                else if ( sv->hudElement[i].xTileCount <= 1u )
                                {
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[1], 0xFFFFu, &sv->hudElementColor[i]);
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[2], 0xFFFFu, &sv->hudElementColor[i]);
                                    score_SetQuadFaceMaterial_47A664(
                                        &sv->cockpitQuad[3],
                                        *sv->hudElement[i].tileMap,
                                        &sv->hudElementColor[i]);
                                }
                                else
                                {
                                    score_SetQuadFaceMaterial_47A664(
                                        &sv->cockpitQuad[1],
                                        *sv->hudElement[i].tileMap,
                                        &sv->hudElementColor[i]);
                                    score_SetQuadFaceMaterial_47A664(
                                        &sv->cockpitQuad[2],
                                        sv->hudElement[i].tileMap[1],
                                        &sv->hudElementColor[i]);
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[3], 0xFFFFu, &sv->hudElementColor[i]);
                                }
                                break;
                            case 5:
                                if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4
                                  || craft_SecondaryWeaponType_704942 == SECWPN_NONE )
                                    score_SetQuadFaceMaterial_47A664(sv->cockpitQuad, 0xFFFFu, &sv->hudElementColor[i]);
                                else
                                    score_SetQuadFaceMaterial_47A664(sv->cockpitQuad, *sv->hudElement[i].tileMap, &sv->hudElementColor[i]);
                                break;
                            case 6:
                                if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4
                                  || craft_SecondaryWeaponType_704942 == SECWPN_NONE )
                                    score_SetQuadFaceMaterial_47A664(&sv->cockpitQuad[6], 0xFFFFu, &sv->hudElementColor[i]);
                                else
                                    score_SetQuadFaceMaterial_47A664(
                                        &sv->cockpitQuad[6],
                                        *sv->hudElement[i].tileMap,
                                        &sv->hudElementColor[i]);
                                break;
                            default:
                                continue;
                        }
                    }
                }
            }
            if ( sv->pauseMenuState )
                score_RenderPauseScreen_47D455(payload, sv);
            if ( sv->wipeProgress > 0.0f )
            {
                /* wipe quad: RGBA from score_WipeColor_704CBC (integer copy), alpha forced to 255 */
                memcpy(&sv->hudElement[0].color, &score_WipeColor_704CBC, sizeof(sv->hudElement[0].color));
                sv->hudElement[0].color.a = 0xFF;
                sv->hudElement[0].left = (float)(-payload->camera->viewportWidth / 2);
                sv->hudElement[0].top = (float)(-payload->camera->viewportHeight / 2);
                /* A != 0: cover wipe (slides in while progress falls 1 -> 0); A == 0: uncover */
                if ( score_WipeColor_704CBC.A )
                    wipeSlide = 1.0f - sv->wipeProgress;
                else
                    wipeSlide = sv->wipeProgress;
                /* x87: fild(w / 2) - fild(w) * slide, one rounding at the fstp */
                sv->hudElement[0].left = (float)((double)(payload->camera->viewportWidth / 2)
                                               - (double)payload->camera->viewportWidth * wipeSlide);
                /* taken when (-w/2 + 1) < left OR NaN -> ov_wp edge material; fully covering -> ov_wb */
                if ( !((double)(-payload->camera->viewportWidth / 2 + 1) >= sv->hudElement[0].left) )
                    sv->hudElement[0].tileMap = (uint16_t *)&sv->ovWpMaterial;
                else
                    sv->hudElement[0].tileMap = (uint16_t *)&sv->ovWbMaterial;
                sv->hudElement[0].xScale = (float)((double)payload->camera->viewportWidth / 14.0);
                sv->hudElement[0].yScale = (float)((double)payload->camera->viewportHeight / 5.0);
                sv->hudElement[0].next = (struct score_hud_element *)payload->camera->overlayPass1;
                if ( sv->hudElement[0].next )
                    sv->hudElement[0].next->prev = sv->hudElement;
                sv->hudElement[0].prev = 0;
                payload->camera->overlayPass1 = (struct layer *)sv->hudElement;
            }
            break;
        case MSG_EVENT_HIT:
            /* screen wipe start: data = float *rate (score_StartScreenWipe_47EF53) */
            sv->wipeProgress = 1.0f;
            sv->wipeRate = *(float *)data;
            /* write-only; the rand() call still advances the CRT seed */
            sv->wipeRandBit = rand() & 1;
            break;
        case MSG_EVENT_RESPAWN:
            sv->hudElement[1].tileMap = (uint16_t *)&sv->fontGlyphs[game_PlayerLives_704940[0]];
            sv->livesDigitTimer = 0;
            sv->damagePulsePhase = 0.0f;
            sv->hitFlashTimer = 0.0f;
            sv->prevHealthFraction = 0.0f;
            break;
        default:
            return 1;
    }
    return 1;
}
