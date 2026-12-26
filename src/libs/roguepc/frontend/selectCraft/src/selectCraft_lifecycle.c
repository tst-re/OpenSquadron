/**
 * @file selectCraft_lifecycle.c
 * @brief Init / AddHangarObj / Tick / Shutdown lifecycle entry points
 *        for the hangar craft-selection frontend screen.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <stdio.h>             /* sprintf */
#include <string.h>
#include "internal/selectCraft_internal.h"

#include "rogue/menu_screen.h"

/** @brief Append one hangar object to selectCraft_HangarObjs_6482FC. */
void __cdecl selectCraft_AddHangarObj_443015(uint16_t *outIndex, const char *path, int16_t initFlags)
{
    *outIndex = selectCraft_ObjectCount_648210;
    selectCraft_HangarObjs_6482FC[selectCraft_ObjectCount_648210].path = path;
    selectCraft_HangarObjs_6482FC[selectCraft_ObjectCount_648210++].flags = initFlags;
}

void __cdecl selectCraft_Init_4413D5(char screenMode, char initialCraftId, int enabledCraftMask, unsigned __int8 levelIndex)
{
    object_simple_instance *instance;
    l3d_object *placementRec;
    void *songData;
    char *titleText;
    char *craftNameText;
    char *hintText;
    float scalar44;
    float scalar40;
    char *modelKey;
    l3d_object *camStartObj;
    l3d_object *camWatchObj;
    l3d_routeBox *camRouteBox;
    unsigned int i;
    unsigned int j;
    unsigned int k;
    int m;
    unsigned int n;
    unsigned int ii;
    unsigned int jj;
    unsigned int audioCraftIdx;
    unsigned int kk;
    l3d_object *placement;
    char buffer[128];
    unsigned int groupLeader;
    char pathLastChar;
    l3d_routeBox *routeBox;

    if ( (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 )
    {
        selectCraft_CraftShadowClass_5F1B90[5] = 11;
        selectCraft_ShadowScale_5F1BA0[1].x = selectCraft_ShadowScale_5F1BA0[1].x / 2.0f;
    }
    selectCraft_VoiceSwitchPending_648400 = 0;
    for ( i = 0; i < 8; ++i )
        selectCraft_CraftVoicePlayed_6484F7[i + 1] = 0;
    speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
    selectCraft_Queue_6484E0 = 0;
    selectCraft_ScreenMode_6482F0 = (unsigned __int8)screenMode;
    selectCraft_Context_648600 = enabledCraftMask;
    selectCraft_CursorCraftIdx_648164 = 0;
    selectCraft_PrevCraftIdx_648160 = 0;
    if ( initialCraftId == 6 )
        selectCraft_CursorCraftIdx_648164 = 0;
    for ( j = 0; j < 8; ++j )
    {
        if ( selectCraft_CraftIdToTextIdx_5F1A58[j + 1] == initialCraftId )
        {
            selectCraft_CursorCraftIdx_648164 = (unsigned __int8)(j + 1);
            break;
        }
    }
    if ( !selectCraft_CursorCraftIdx_648164 )
        _assert(AIM_5F1E64, SELECT_CRAFT_C_5F1E2C, 452);
    for ( k = 0; k < 8; ++k )
    {
        if ( selectCraft_ColumnToCraft_5F1A68[k] == selectCraft_CursorCraftIdx_648164 )
        {
            selectCraft_DisplayedColumn_648404 = (char)k;
            selectCraft_CursorColumn_6481D8 = (unsigned __int8)k;
            break;
        }
    }
    selectCraft_FalconUnlocked_648308 = (game_GetEnabledCraftMask_43CEC8(levelIndex) & 0x20) != 0;
    selectCraft_TieUnlocked_6482F8 = (game_GetEnabledCraftMask_43CEC8(levelIndex) & 0x40) != 0;
    selectCraft_KoelschPresent_648694 = 1;
    render_FrameCounter_704FE4 = 0;
    selectCraft_AnimPhase_6485D8 = 0.0f;
    selectCraft_Layer2AlphaScale_6485E8 = 1.0f;
    selectCraft_Camera_648430.lightList = 0;
    selectCraft_Camera_648430.overlayPass1 = 0;
    selectCraft_Camera_648430.overlayPass0 = 0;
    selectCraft_Camera_648430.viewportWidth = MENU_SCREEN_WIDTH;
    selectCraft_Camera_648430.viewportHeight = MENU_SELECT_VIEW_HEIGHT;
    selectCraft_Camera_648430.centerX = MENU_SCREEN_CENTER_X;
    selectCraft_Camera_648430.centerY = MENU_SELECT_VIEW_HEIGHT / 2;
    selectCraft_Camera_648430.fov = 45.0f;
    selectCraft_Camera_648430.nearClip = 0.1171875f;
    selectCraft_Camera_648430.farClip = 93.75f;
    math_SetIdentity_568550(&selectCraft_Camera_648430.matrix);
    hal_SetDitherMode_56E9C0(1u);
    glide_sub_573D40();
    selectCraft_LayerPool_648158 = layers_CreatePool_43A5B0(8u);
    for ( m = 0; !m; m = 1 )
    {
        selectCraft_vestigialInit_64816C = 0;
        selectCraft_vestigialInit_648168 = 0;
        selectCraft_vestigialInit_648170 = 0;
        selectCraft_vestigialInit_648174 = 0;
        selectCraft_vestigialInit_648178 = 0;
        selectCraft_vestigialInit_64817C = 0;
        selectCraft_vestigialInit_648180 = 0;
        selectCraft_vestigialInit_648184 = 0;
        selectCraft_vestigialInit_648188 = 0;
        selectCraft_vestigialPhaseTime_64818C = 0.0f;
        selectCraft_vestigialPhaseTime_648190 = 0.0f;
        selectCraft_vestigialPhaseTime_648194 = 0.0f;
        selectCraft_vestigialInit_648198 = 0;
        selectCraft_vestigialInit_64819C = 0;
    }
    selectCraft_vestigialInit_648170 = 0;
    selectCraft_vestigialPhaseTime_64818C = 3.9000001f;
    selectCraft_vestigialPhaseTime_648190 = 3.5f;
    selectCraft_vestigialPhaseTime_648194 = 3.0999999f;
    selectCraft_HangarLevel_6486C4 = l3d_LoadLevelData_4CAB56(FRONTEND_HANGAR_PATH_5F1E68);
    if ( !selectCraft_HangarLevel_6486C4 )
        _assert(HANGAR_LEVEL_NEQ_NULL_5F1EB0, SELECT_CRAFT_C_5F1E78, 529);
    selectCraft_ObjectCount_648210 = 0;
    selectCraft_HangarObjs_6482FC = (selectCraft_HangarObj *)gsys_Malloc_5846F0(34048u, 0); /* 0x8500 = 56 records of 0x260 */
    if ( !selectCraft_HangarObjs_6482FC )
        _assert(HANGAR_OBJS_5F1F00, SELECT_CRAFT_C_5F1EC8, 534);
    selectCraft_AnimObjCount_6484DC = 48;
    selectCraft_AddHangarObj_443015(selectCraft_HangarPcObjIdx_6486AC, HANGARPC_5F1F0C, 14);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, SNOWSPEEDER_2_5F1F18, 1569);
    selectCraft_AddHangarObj_443015(&selectCraft_XwingObjIdx_6481F4, XWING_2_5F1F28, 1569);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, AWING_3_5F1F30, 1569);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, YWING_2_5F1F38, 1569);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, VWING_2_5F1F40, 1569);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, FALCON_2_5F1F48, 545);
    selectCraft_AddHangarObj_443015(&selectCraft_TieInterObjIdx_6485DC, TIE_INTER_3_5F1F50, 1057);
    selectCraft_AddHangarObj_443015(&selectCraft_KoelschObjIdx_6485E0, KOELSCH_4_5F1F5C, 1569);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, R2D2_1_5F1F68, 384);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, R2D2_2_5F1F70, 384);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN1_5F1F78, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN2_5F1F84, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN3_5F1F90, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN4_5F1F9C, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN5_5F1FA8, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN6_5F1FB4, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, GT_RPRUN7_5F1FC0, 4224);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, PLATFORM_1_5F1FCC, 66);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, PLATFORM_2_5F1FD8, 66);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, PLATFORM_3_5F1FE4, 66);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, PLATFORM_4_5F1FF0, 66);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, PLATFORM_6_5F1FFC, 66);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, REDBOX_1_5F2008, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, REDBOX_2_5F2014, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, REDBOX_3_5F2020, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, REDBOX_4_5F202C, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, REDBOX_5_5F2038, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, REDBOX_6_5F2044, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, CONTAINER_1_5F2050, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, CONTAINER_2_5F2060, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, CONTAINER_3_5F2070, 2);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, CONTAINER_4_5F2080, 2);
    selectCraft_AddHangarObj_443015(&selectCraft_RoofObjIdx_6485E4, ROOF_5F2090, 0);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, FLOOR_FL_5F2098, 22);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, FLOOR_FR_5F20A4, 22);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, FLOOR_BL_5F20B0, 22);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, FLOOR_BR_5F20BC, 22);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, CEILING_5F20C8, 22);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, INT_CEILING_5F20D4, 18);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, INT_FRONT_5F20E4, 18);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, INT_WEST_5F20F0, 18);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, INT_EAST_5F20FC, 18);
    selectCraft_AddHangarObj_443015(selectCraft_ScratchObjIdx_6484D4, INT_SOUTH_5F2108, 18);
    selectCraft_AddHangarObj_443015(&selectCraft_activeCursorObjIdx_6481F0, TRANSPORT1_5F2114, 2080);
    selectCraft_AddHangarObj_443015(&selectCraft_Transport2ObjIdx_6484B0, TRANSPORT2_5F2124, 2080);
    selectCraft_AddHangarObj_443015(selectCraft_StarsObjIdx_6482E8, STARS_5F2134, 38);
    selectCraft_AddHangarObj_443015(&selectCraft_DecorObjIdx_64869C, selectCraft_LevelBackgroud_5F1C10[levelIndex], 2082);
    if ( selectCraft_ObjectCount_648210 != 48 )
        _assert(OBJECT_COUNT_5F2174, SELECT_CRAFT_C_5F213C, 595);
    texAnim_AllocTable_48C380(16);
    craftFx_LoadMaterialFromPath_414850(FRONTEND_REF_TM_PATH_5F2194);
    selectCraft_LoadShadowMaterialsTable_446B6D();
    object_InitDirectory_46F820();
    object_LoadModel_46FA6C(FRONTEND_HANGAR_HANGAR_PATH_5F21A4, 0, 0, 0);
    object_LoadModel_46FA6C(PL_CRAFTS_SNOWSPEEDER_PATH_5F21BC, 0, 0, 0);
    object_LoadModel_46FA6C(PL_CRAFTS_FALCON_PATH_5F21D4, 0, 0, 0);
    if ( (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 )
        object_LoadModel_46FA6C(PL_CRAFTS_RMOBIL_PATH_5F21E8, 0, 0, 0);
    else
        object_LoadModel_46FA6C(PL_CRAFTS_VWING_PATH_5F21FC, 0, 0, 0);
    object_LoadModel_46FA6C(PL_CRAFTS_XWING_PATH_5F220C, 0, 0, 0);
    object_LoadModel_46FA6C(PL_CRAFTS_YWING_PATH_5F221C, 0, 0, 0);
    object_LoadModel_46FA6C(IMP_STUFF_TIEINTER_PATH_5F222C, 0, 0, 0);
    if ( selectCraft_KoelschPresent_648694 )
        object_LoadModel_46FA6C(KOELSCH_5F2240, 0, 0, 0);
    object_LoadModel_46FA6C(PL_CRAFTS_AWING_PATH_5F2248, 0, 0, 0);
    if ( strlen(selectCraft_LevelBackgroud_5F1C10[levelIndex]) )
    {
        sprintf(
            buffer,
            "frontend/%s/%s",
            selectCraft_LevelBackgroud_5F1C10[levelIndex] + 1,
            selectCraft_LevelBackgroud_5F1C10[levelIndex] + 1);
        object_LoadModel_46FA6C(buffer, 0, 0, 0);
    }
    else
    {
        --selectCraft_AnimObjCount_6484DC;
    }
    object_LoadModel_46FA6C(REB_STUFF_R_PILOT_PATH_5F2268, 0, 0, 0);
    selectCraft_PilotAnimIdx_648498 = texAnim_LoadAnimation_48C617(RP_RUN_5F2294, REB_STUFF_R_PILOT_ANM_PATH_5F227C);
    texAnim_SetAnimParams_48C451(selectCraft_PilotAnimIdx_648498, 12.0f, 0);
    groupLeader = 0;
    for ( n = 0; n < selectCraft_AnimObjCount_6484DC; ++n )
    {
        pathLastChar = selectCraft_HangarObjs_6482FC[n].path[strlen(selectCraft_HangarObjs_6482FC[n].path) - 1];
        if ( pathLastChar < 50 || pathLastChar > 57 )
        {
            if ( pathLastChar == 49 )
                groupLeader = n;
        }
        else
        {
            selectCraft_HangarObjs_6482FC[n].groupMemberFlag = 1;
            selectCraft_HangarObjs_6482FC[n].groupLeaderIdx = (uint8_t)groupLeader;
        }
        if ( n != selectCraft_KoelschObjIdx_6485E0 || selectCraft_KoelschPresent_648694 )
        {
            modelKey = selectCraft_ExtractModelKey_441360(selectCraft_HangarObjs_6482FC[n].path);
            instance = object_LookupAndAllocInstance_4706D7(modelKey);
        }
        else
        {
            instance = object_LookupAndAllocInstance_4706D7(XWING_5F229C);
        }
        selectCraft_HangarObjs_6482FC[n].Inst = instance;
        if ( !selectCraft_HangarObjs_6482FC[n].Inst )
            _assert(HANGAR_OBJS_I_INST_NEQ_NULL_5F22DC, SELECT_CRAFT_C_5F22A4, 654);
        selectCraft_HangarObjs_6482FC[n].Inst->header.lodDepths = &selectCraft_HangarLodDepths_5F1A40;
        if ( n == selectCraft_DecorObjIdx_64869C )
            placementRec = (l3d_object *)l3d_HashTableLookup_4CBA60(selectCraft_HangarLevel_6486C4, PLANET_5F22F8);
        else
            placementRec = (l3d_object *)l3d_HashTableLookup_4CBA60(selectCraft_HangarLevel_6486C4, selectCraft_HangarObjs_6482FC[n].path + 1);
        selectCraft_HangarObjs_6482FC[n].placement = placementRec;
        placement = selectCraft_HangarObjs_6482FC[n].placement;
        if ( !placement )
            _assert(G_NEQ_NULL_5F2338, SELECT_CRAFT_C_5F2300, 661);
        selectCraft_HangarObjs_6482FC[n].translate = placement->spawnPosition;
        selectCraft_HangarObjs_6482FC[n].rotation = placement->spawnEulerXYZ;
        selectCraft_HangarObjs_6482FC[n].scale = placement->scaleXYZ.x;
        selectCraft_HangarObjs_6482FC[n].velocity.x = 0.0f;
        selectCraft_HangarObjs_6482FC[n].velocity.y = 0.0f;
        selectCraft_HangarObjs_6482FC[n].velocity.z = 0.0f;
        if ( n == selectCraft_DecorObjIdx_64869C )
        {
            /* Integer +-18 converted by fild. */
            selectCraft_HangarObjs_6482FC[n].translate.x = (float)(selectCraft_ModeDecorSide_5F1C60[levelIndex] != 0 ? 18 : -18);
            selectCraft_HangarObjs_6482FC[n].translate.y = 22.0f;
            selectCraft_HangarObjs_6482FC[n].translate.z = 55.0f;
            selectCraft_HangarObjs_6482FC[n].scale = selectCraft_DecorScale_5F1C78[levelIndex];
        }
        selectCraft_HangarObjs_6482FC[n].sweepReverse = 0;
        sprintf(buffer, "%s_route", selectCraft_HangarObjs_6482FC[n].path + 1);
        routeBox = l3d_QueryBoxDimensions_4CBB36(
                       selectCraft_HangarLevel_6486C4,
                       &selectCraft_HangarObjs_6482FC[n].route.field_0,
                       buffer);
        if ( routeBox )
        {
            /* Secret craft (slot 5 = rmobil): raise the route origin by 0.9f. */
            if ( (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 && n == 5 )
                routeBox->origin.y = routeBox->origin.y + 0.89999998f;
            /* The route origin replaces the placement position (integer copy). */
            placement->spawnPosition = routeBox->origin;
            mathUtility_ComputeSplineOrientationNoBank_43D5F5(
                &selectCraft_HangarObjs_6482FC[n].route,
                &placement->spawnPosition,
                &selectCraft_HangarObjs_6482FC[n].translate,
                &selectCraft_HangarObjs_6482FC[n].rotation,
                0.0f);
        }
        if ( routeBox )
            scalar40 = routeBox->scalar40;
        else
            scalar40 = 0.0f;
        selectCraft_HangarObjs_6482FC[n].spline_duration = scalar40;
        if ( routeBox )
            scalar44 = routeBox->scalar44;
        else
            scalar44 = 1.0f;
        selectCraft_HangarObjs_6482FC[n].spline_bankGain = scalar44;
        selectCraft_HangarObjs_6482FC[n].spline_elapsed = 0.0f;
        if ( (selectCraft_HangarObjs_6482FC[n].flags & 4) != 0 )
            object_SetFlags_471D89(&selectCraft_HangarObjs_6482FC[n].Inst->header, 0, 0x40000u, 0);
        if ( (selectCraft_HangarObjs_6482FC[n].flags & 2) != 0 )
        {
            math_SetScaleMatrix_568670(
                &selectCraft_HangarObjs_6482FC[n].Inst->part0.matrix,
                selectCraft_HangarObjs_6482FC[n].scale,
                selectCraft_HangarObjs_6482FC[n].scale,
                selectCraft_HangarObjs_6482FC[n].scale);
            math_RotateMatrixX_5686B0(&selectCraft_HangarObjs_6482FC[n].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[n].rotation.x);
            math_RotateMatrixY_568790(&selectCraft_HangarObjs_6482FC[n].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[n].rotation.y);
            math_RotateMatrixZ_568870(&selectCraft_HangarObjs_6482FC[n].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[n].rotation.z);
            math_TranslateMatrix_568580(
                &selectCraft_HangarObjs_6482FC[n].Inst->part0.matrix,
                selectCraft_HangarObjs_6482FC[n].translate.x,
                selectCraft_HangarObjs_6482FC[n].translate.y,
                selectCraft_HangarObjs_6482FC[n].translate.z);
        }
        if ( (selectCraft_HangarObjs_6482FC[n].flags & 0xC0) != 0 )
            selectCraft_CopyShadowMaterialToObj_446C2D(
                &selectCraft_HangarObjs_6482FC[n].shadow,
                shadows_MaterialByClass_704CA0[11 - ((selectCraft_HangarObjs_6482FC[n].flags & 0x80) != 0)],
                &selectCraft_PropShadowColor_5F1C08);
    }
    object_SetFlags_471D89(&selectCraft_HangarObjs_6482FC[selectCraft_activeCursorObjIdx_6481F0].Inst->header, 0, 0x60000u, 0);
    object_SetFlags_471D89(&selectCraft_HangarObjs_6482FC[selectCraft_Transport2ObjIdx_6484B0].Inst->header, 0, 0x60000u, 0);
    if ( selectCraft_AnimObjCount_6484DC == 48 )
        object_SetFlags_471D89(&selectCraft_HangarObjs_6482FC[selectCraft_DecorObjIdx_64869C].Inst->header, 0, 0x60000u, 0);
    for ( ii = 0; ii < 6; ++ii )
    {
        sprintf(buffer, "camroute_%ld", ii);
        camRouteBox = l3d_QueryBoxDimensions_4CBB36(
                          selectCraft_HangarLevel_6486C4,
                          &selectCraft_CamRoutes_648500[ii].spline.field_0,
                          buffer);
        if ( !camRouteBox )
            _assert(S_5F2398, SELECT_CRAFT_C_5F2360, 722);
        selectCraft_CamRoutes_648500[ii].origin = &camRouteBox->origin;
        mathUtility_EvalSplineStartPoint_43D5B0(
            &selectCraft_CamRoutes_648500[ii].spline,
            selectCraft_CamRoutes_648500[ii].origin,
            &selectCraft_CamRoutes_648500[ii].startPoint);
        selectCraft_CamRoutes_648500[ii].scalar40 = camRouteBox->scalar40;
        selectCraft_CamRoutes_648500[ii].scalar44 = camRouteBox->scalar44;
    }
    for ( jj = 0; jj < 9; ++jj )
    {
        if ( jj < 8 )
        {
            sprintf(buffer, "camstart_%ld", jj);
            camStartObj = (l3d_object *)l3d_HashTableLookup_4CBA60(selectCraft_HangarLevel_6486C4, buffer);
            if ( !camStartObj )
                _assert(LOC_5F23E4, SELECT_CRAFT_C_5F23AC, 738);
            selectCraft_CamStart_6483A0[jj] = camStartObj->spawnPosition;
        }
        sprintf(buffer, "camwatch_%ld", jj);
        camWatchObj = (l3d_object *)l3d_HashTableLookup_4CBA60(selectCraft_HangarLevel_6486C4, buffer);
        if ( !camWatchObj )
            _assert(LOC_5F2430, SELECT_CRAFT_C_5F23F8, 745);
        selectCraft_CamWatch_648330[jj] = camWatchObj->spawnPosition;
    }
    audio_SetInstrument_45D488(3u);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 3);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 4);
    songData = audio_GetSongData_45D6C0(3);
    selectCraft_MusicSongPage_648408 = snd_StartSongPageLocked_597258(3u, 3u, songData, 0);
    snd_SendCommand_5933DA(0x7Au, 0xFAu, 0xFEu);
    snd_SendCommand_5933DA(0x7Au, 0x1964u, 0xFDu);
    selectCraft_KeyOnVoice_648128 = snd_KeyOnPageLocked_58EE59(21, 80, 0x40u);
    /* Engine sound per craft slot, chosen by the slot's text index
     * (jump table at 0x442FF1). Text index 7 has no sound: the source is
     * marked inactive and no volume is written. */
    for ( audioCraftIdx = 1; audioCraftIdx <= 8; ++audioCraftIdx )
    {
        switch ( (unsigned __int8)selectCraft_CraftIdToTextIdx_5F1A58[audioCraftIdx] )
        {
        case 0u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 14, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 1u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 17, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 2u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 15, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 3u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 18, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 4u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 19, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 5u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 46, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 6u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 7, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        case 7u:
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audio.flags = 0;
            break;
        case 8u:
            snd_PlayOneShot3D_58A6E3(
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].audio,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].translate,
                &selectCraft_HangarObjs_6482FC[audioCraftIdx].velocity,
                10.0f, 0.69999999f, 15, 111, 0x5Au, 0);
            selectCraft_HangarObjs_6482FC[audioCraftIdx].audioVolume = 90;
            break;
        default:
            break;
        }
        selectCraft_HangarObjs_6482FC[audioCraftIdx].pitchWheel = 256;
    }
    selectCraft_AudioListenerAdded_648304 = 0;
    selectCraft_CameraSeqState_6486B0 = 0;
    selectCraft_TickSelectionStateMachine_443B88(levelIndex);
    for ( kk = 1; kk <= 8; ++kk )
    {
        if ( (selectCraft_HangarObjs_6482FC[kk].flags & 0x200) != 0 )
            selectCraft_HangarObjs_6482FC[kk].fxState = craftFx_AllocState_4155AD(selectCraft_HangarObjs_6482FC[kk].Inst);
        selectCraft_CopyShadowMaterialToObj_446C2D(
            &selectCraft_HangarObjs_6482FC[kk].shadow,
            shadows_MaterialByClass_704CA0[(unsigned __int8)selectCraft_CraftShadowClass_5F1B90[kk]],
            &selectCraft_PropShadowColor_5F1C08);
        /* The binary writes `*(&selectCraft_ConfirmAnimT_64840C + kk)`: kk
         * 1..8 address selectCraft_CraftLastShadowY_648410[0..7], the eight
         * floats that follow it. */
        selectCraft_CraftLastShadowY_648410[kk - 1] = 0.0f;
    }
    fonts_LoadFxMaterials_4339A3(0);
    fonts_LoadDefinition_432E5A(selectCraft_LayerPool_648158, 0, 3u, 0x80u);
    fonts_LoadDefinition_432E5A(selectCraft_LayerPool_648158, 2u, 3u, 0x80u);
    fonts_InsertLayers_43429A(0, 0xAu);
    fonts_InsertLayers_43429A(2u, 0xAu);
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    fonts_SetLayerColor_433C82(0, 0, &selectCraft_FontColorGold_5F1C00);
    fonts_SetLayerColor_433C82(0, 1u, &selectCraft_FontColorGray_5F1C04);
    fonts_SetLayerColor_433C82(0, 2u, &selectCraft_FontColorGray_5F1C04);
    titleText = text_GetString_48CD2A(56);
    fonts_SetupLayer_43432A(0, titleText, 0, -320, -163);
    craftNameText = text_GetString_48CD2A((unsigned __int8)selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164] + 24);
    selectCraft_Font_648494 = fonts_CreateInstance_434B2B(0, craftNameText, 0x10u, 1u, -320, 117);
    fonts_SetLayerColor_433C82(2u, 0, &selectCraft_FontColorGray_5F1C04);
    hintText = text_GetString_48CD2A(53);
    fonts_SetupLayer_43432A(2u, hintText, 0, -320, -130);
    selectCraft_InitHangarLabel_44720A(
        levelIndex,
        selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164]);

}

int __cdecl selectCraft_Tick_443070(char levelIndex)
{
    unsigned __int8 layer0Alpha;
    unsigned __int8 layer2Alpha;
    float holdTime;
    int i;
    int j;

    deltaTime = game_CalcDeltaTime_43D4FB();
    input_PollAll_586180();
    game_PollFrontendInput_43E424();
    selectCraft_AnimPhase_6485D8 = deltaTime * 30.0f + selectCraft_AnimPhase_6485D8;
    glide_sub_573D40();
    hal_BeginFrame_56A210();
    fonts_UpdateInstance_434DB0(selectCraft_Font_648494, alpha, deltaTime);
    layer0Alpha = (unsigned __int8)(int32_t)(alpha * 255.0f);
    fonts_SetLayerAlpha_433D0E(0, 0, layer0Alpha);
    layer2Alpha = (unsigned __int8)(int32_t)(selectCraft_Layer2AlphaScale_6485E8 * alpha * 255.0f);
    fonts_SetLayerAlpha_433D0E(2u, 0, layer2Alpha);
    if ( selectCraft_Queue_6484E0 )
    {
        if ( queue_Tick_43EA9E(selectCraft_Queue_6484E0, deltaTime) == 1 )
        {
            selectCraft_Queue_6484E0 = 0;
            if ( selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8] != (unsigned __int8)selectCraft_SeqCraft_648690 )
            {
                if ( selectCraft_VoiceSwitchPending_648400 )
                    holdTime = 5.0f;
                else
                    holdTime = 3.0f;
                selectCraft_SeqHoldTime_648698 = holdTime;
                selectCraft_VoiceSwitchPending_648400 = 0;
            }
        }
    }
    texAnim_Update_48C52A(deltaTime);
    selectCraft_TickHangarLabel_447268(
        levelIndex,
        selectCraft_ColumnToTextIdx_5F1A70[selectCraft_CursorColumn_6481D8],
        deltaTime);
    selectCraft_TickSelectionStateMachine_443B88((unsigned __int8)levelIndex);
    selectCraft_Camera_648430.sceneRoot = 0;
    selectCraft_Camera_648430.overlayPass1 = 0;
    selectCraft_ProjectPlayerCraftShadows_443637();
    selectCraft_AttachToSceneIfVisible_44341D(selectCraft_activeCursorObjIdx_6481F0);
    selectCraft_AttachToSceneIfVisible_44341D(selectCraft_Transport2ObjIdx_6484B0);
    if ( selectCraft_AnimObjCount_6484DC == 48 )
        selectCraft_AttachToSceneIfVisible_44341D(selectCraft_DecorObjIdx_64869C);
    hal_SetClearEnabled_56EA90(1u);
    hal_SetClearColorEnabled_56EAB0(0);
    hal_SetClearDepthEnabled_56EAA0(1);
    for ( i = 0; i < selectCraft_AnimObjCount_6484DC; ++i )
    {
        if ( (selectCraft_HangarObjs_6482FC[i].flags & 0x800) == 0 && (selectCraft_HangarObjs_6482FC[i].flags & 4) != 0 )
            selectCraft_AttachToSceneIfVisible_44341D((uint16_t)i);
    }
    hal_BuildViewportCommands_56D110(&selectCraft_Camera_648430);
    hal_FlushPass_56E330();
    hal_SetClearEnabled_56EA90(0);
    selectCraft_Camera_648430.sceneRoot = 0;
    selectCraft_Camera_648430.overlayPass1 = layers_BuildRenderList_43AA6F(selectCraft_LayerPool_648158);
    selectCraft_TickHangarObjTransforms_44624C();
    for ( j = 0; j < selectCraft_AnimObjCount_6484DC; ++j )
    {
        if ( (selectCraft_HangarObjs_6482FC[j].flags & 0x800) == 0
          && (selectCraft_HangarObjs_6482FC[j].flags & 2) != 0
          && (selectCraft_HangarObjs_6482FC[j].flags & 4) == 0 )
        {
            selectCraft_AttachToSceneIfVisible_44341D((uint16_t)j);
        }
    }
    hal_BuildViewportCommands_56D110(&selectCraft_Camera_648430);
    hal_EndCommandList_56E780();
    hal_PresentFrame_56E7E0();
    if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x4000) != 0 && !backdrop_IsActive_42895A() )
    {
        snd_SendCommand_5933DA(0, 0x190u, 0xFDu);
        snd_SendCommand_5933DA(0, 0x190u, 0xFEu);
        selectCraft_ExitResult_6482F4 = 0xFFFFFE;
        if ( selectCraft_Queue_6484E0 )
            queue_RequestStop_43EC20(selectCraft_Queue_6484E0);
        backdrop_Init_428856(selectCraft_LayerPool_648158, &selectCraft_Camera_648430, 24.0f);
    }
    if ( backdrop_FadeIn_42896B(selectCraft_LayerPool_648158, &selectCraft_Camera_648430, deltaTime) )
        return selectCraft_ExitResult_6482F4;
    else
        return 0xFFFFFF;
}

void __cdecl selectCraft_Shutdown_4435E3(void)
{
    int unusedIdx;

    snd_StopAll_592E45();
    while ( !(unsigned __int8)snd_PollMixer_593788() )
        ;
    hal_WaitForIdle_56E7C0();
    /* The binary also pushes &selectCraft_Camera_648430 as a second
     * argument; backdrop_Shutdown_4289F1 reads only the pool. */
    backdrop_Shutdown_4289F1(selectCraft_LayerPool_648158);
    for ( unusedIdx = 1; unusedIdx <= 8; ++unusedIdx )
        ;
    speech_Shutdown_48B0D8();
}
