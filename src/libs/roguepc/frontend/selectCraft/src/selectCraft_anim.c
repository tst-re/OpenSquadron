/**
 * @file selectCraft_anim.c
 * @brief Cursor-selection state machine, per-object transform updates,
 *        and craft-description voice handling for the hangar
 *        craft-selection screen.
 *
 * Float compares follow the x87 outcome of the original code: where the
 * original test is also taken for an unordered (NaN) operand, the port
 * spells it as the negated opposite compare (`!(x >= c)` for
 * "less or unordered", `!(x > c)` for "less, equal or unordered").
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <math.h>
#include <string.h>
#include "internal/selectCraft_internal.h"

/** @brief Per-frame craft-description voice handling for the hangar craft-select screen. */
void __cdecl selectCraft_TickSelectionConfirmAudio_446F7D(void)
{
    uint16_t cursorCraft;
    uint16_t pressedCraft;

    if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0xF) != 0 )
    {
        pressedCraft = selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8];
        selectCraft_CraftVoicePlayed_6484F7[selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8]] = 0;
        if ( selectCraft_Queue_6484E0 )
        {
            if ( pressedCraft != (unsigned __int8)selectCraft_SeqCraft_648690 )
            {
                queue_RequestStop_43EC20(selectCraft_Queue_6484E0);
                selectCraft_VoiceSwitchPending_648400 = 1;
            }
        }
        else
        {
            selectCraft_SeqHoldTime_648698 = 5.0100002f;
        }
    }
    if ( (unsigned __int8)selectCraft_CameraSeqState_6486B0 < 5u
      && selectCraft_SeqHoldTime_648698 > 5.0f
      && selectCraft_SeqHoldTime_648698 < 6.0f )
    {
        cursorCraft = selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8];
        if ( !selectCraft_Queue_6484E0
          && !selectCraft_CraftVoicePlayed_6484F7[selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8]] )
        {
            selectCraft_Queue_6484E0 = queue_Create_43E9A0(
                                         selectCraft_lineIds_5F1B64[selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8]],
                                         0.69999999f,
                                         120);
            selectCraft_CraftVoicePlayed_6484F7[cursorCraft] = 1;
            selectCraft_SeqHoldTime_648698 = 6.0f;
            selectCraft_SeqCraft_648690 = (char)cursorCraft;
        }
    }
}

/** @brief Per-frame hangar camera / craft-selection state machine.
 *  Original: select_craft.c */
char __cdecl selectCraft_TickSelectionStateMachine_443B88(unsigned __int8 mode)
{
    double v1;
    double v2;
    double v3;
    double v4;
    double v5;
    double v6;
    double v7;
    double v8;
    double v9;
    double v10;
    double v11;
    double v12;
    double v13;
    char *columnLabel;
    double v15;
    char *tieLabel;
    double v17;
    double v18;
    double v19;
    int craftIdx;
    double v21;
    double v24;
    double v25;
    double v26;
    double v27;
    double v28;
    double v29;
    double v30;
    double v31;
    double v32;
    double v33;
    double v34;
    double v35;
    double v36;
    object_part *wingPartA;
    object_part *wingPartARevert;
    float deltaTime_4;
    float deltaTime_4a;
    float deltaTime_4b;
    float deltaTime_4c;
    float deltaTime_4d;
    float deltaTime_4e;
    float deltaTime_4f;
    float deltaTime_4g;
    float deltaTime_4h;
    float deltaTime_4i;
    float deltaTime_4j;
    float deltaTime_4k;
    float deltaTime_4l;
    float v53;
    float v54;
    double camPosZ;
    double camPosX;
    float newRoll;
    float rollBlend;
    float routeProgressSmooth;
    math_vec3 *endCameraPos;
    math_vec3 *endCameraTarget;
    bool returnToSnapCond;
    unsigned __int8 leftColumn;
    unsigned __int8 rightColumn;
    float layer2FadeDir;
    float v66;
    float v67;
    float v68;
    float v69;
    float targetSpeedSign;
    float v71;
    float v72;
    float v73;
    float v74;
    float posSpeedSign;
    float v76;
    float v77;
    float v78;
    float v79;
    object_part *wingPartBRevert;
    object_part *wingPartB;
    float detourS;
    math_vec3 routeRot;
    float prevYaw;
    math_vec3 routePos;
    float columnParamDist;
    float columnTDist;
    unsigned __int16 idx;
    unsigned __int16 prevColumn;
    unsigned __int16 settledFlags;
    float targetSpeed;
    math_vec3 viewDirNorm;
    unsigned __int8 returnToSnap;
    float yawDelta;
    float routeProgress;
    unsigned __int16 movingFlags;
    math_matrix4x3 negYawRot;
    float speedStep;
    float splineDelta;
    unsigned __int8 zeroRoll;
    float splineDist;
    math_matrix4x3 cameraMatrix;
    math_vec3 viewDir;

    splineDist = 0.0f;
    splineDelta = 0.0f;
    speedStep = 0.0f;
    memset(&routeRot, 0, sizeof(routeRot));
    if ( selectCraft_CameraSeqState_6486B0 == 2 )
    {
        if ( selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] <= selectCraft_CamPosRouteT_6481C0 )
            v1 = selectCraft_CamPosRouteT_6481C0 - selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8];
        else
            v1 = selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] - selectCraft_CamPosRouteT_6481C0;
        v79 = (float)v1;
        if ( !(v79 >= 0.00019999999f) )
        {
            v2 = selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] <= selectCraft_CamTargetRouteT_6482EC
               ? selectCraft_CamTargetRouteT_6482EC - selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8]
               : selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] - selectCraft_CamTargetRouteT_6482EC;
            v78 = (float)v2;
            if ( !(v78 >= 0.00019999999f) )
            {
                selectCraft_CameraSeqState_6486B0 = 3;
                selectCraft_DisplayedColumn_648404 = (char)selectCraft_CursorColumn_6481D8;
                selectCraft_CursorCraftIdx_648164 = selectCraft_ColumnToCraft_5F1A68[selectCraft_CursorColumn_6481D8];
                /* Integer copy of the craft's placement y (no FPU round trip). */
                LODWORD(selectCraft_CraftRestY_6485FC) = LODWORD(selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition.y);
            }
        }
        splineDelta = selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] - selectCraft_CamPosRouteT_6481C0;
        if ( selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] >= selectCraft_CamPosRouteT_6481C0 )
            v3 = selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] - selectCraft_CamPosRouteT_6481C0;
        else
            v3 = selectCraft_CamPosRouteT_6481C0 - selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8];
        v77 = (float)v3;
        splineDist = v77;
        if ( v77 > 0.5f )
        {
            splineDelta = -splineDelta;
            splineDist = 1.0f - splineDist;
        }
        /* The 0.13f compare uses the unrounded sum dist + 0.005f. */
        v4 = (double)splineDist + (double)0.005f;
        targetSpeed = (float)v4;
        if ( v4 > (double)0.13f )
            targetSpeed = 0.13f;
        if ( splineDelta >= 0.0f )
            posSpeedSign = 1.0f;
        else
            posSpeedSign = -1.0f;
        targetSpeed = targetSpeed * posSpeedSign;
        if ( selectCraft_CamPosRouteSpeed_6481D4 >= targetSpeed )
            v5 = selectCraft_CamPosRouteSpeed_6481D4 - targetSpeed;
        else
            v5 = targetSpeed - selectCraft_CamPosRouteSpeed_6481D4;
        v74 = (float)v5;
        if ( !(v74 > 0.0040000002f) )
        {
            if ( selectCraft_CamPosRouteSpeed_6481D4 >= targetSpeed )
                v6 = selectCraft_CamPosRouteSpeed_6481D4 - targetSpeed;
            else
                v6 = targetSpeed - selectCraft_CamPosRouteSpeed_6481D4;
            v72 = (float)v6;
            v73 = v72 / 2.0f;
        }
        else
        {
            v73 = 0.0040000002f;
        }
        speedStep = v73;
        if ( !(selectCraft_CamPosRouteSpeed_6481D4 >= targetSpeed) )
            selectCraft_CamPosRouteSpeed_6481D4 = selectCraft_CamPosRouteSpeed_6481D4 + speedStep;
        if ( selectCraft_CamPosRouteSpeed_6481D4 > targetSpeed )
            selectCraft_CamPosRouteSpeed_6481D4 = selectCraft_CamPosRouteSpeed_6481D4 - speedStep;
        if ( selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] <= selectCraft_CamPosRouteT_6481C0 )
            v7 = selectCraft_CamPosRouteT_6481C0 - selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8];
        else
            v7 = selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] - selectCraft_CamPosRouteT_6481C0;
        v71 = (float)v7;
        if ( !(v71 >= 0.00019999999f) )
            selectCraft_CamPosRouteSpeed_6481D4 = 0.0f;
        splineDelta = selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] - selectCraft_CamTargetRouteT_6482EC;
        if ( selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] >= selectCraft_CamTargetRouteT_6482EC )
            v8 = selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] - selectCraft_CamTargetRouteT_6482EC;
        else
            v8 = selectCraft_CamTargetRouteT_6482EC - selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8];
        v69 = (float)v8;
        splineDist = v69;
        if ( v69 > 0.5f )
        {
            splineDelta = -splineDelta;
            splineDist = 1.0f - splineDist;
        }
        /* The 0.17f compare uses the unrounded sum dist + 0.005f. */
        v9 = (double)splineDist + (double)0.005f;
        targetSpeed = (float)v9;
        if ( v9 > (double)0.17f )
            targetSpeed = 0.17f;
        if ( splineDelta >= 0.0f )
            targetSpeedSign = 1.0f;
        else
            targetSpeedSign = -1.0f;
        targetSpeed = targetSpeed * targetSpeedSign;
        if ( selectCraft_CamTargetRouteSpeed_6481EC >= targetSpeed )
            v10 = selectCraft_CamTargetRouteSpeed_6481EC - targetSpeed;
        else
            v10 = targetSpeed - selectCraft_CamTargetRouteSpeed_6481EC;
        v68 = (float)v10;
        if ( !(v68 > 0.0070000002f) )
        {
            if ( selectCraft_CamTargetRouteSpeed_6481EC >= targetSpeed )
                v11 = selectCraft_CamTargetRouteSpeed_6481EC - targetSpeed;
            else
                v11 = targetSpeed - selectCraft_CamTargetRouteSpeed_6481EC;
            v66 = (float)v11;
            v67 = v66 / 2.0f;
        }
        else
        {
            v67 = 0.0070000002f;
        }
        speedStep = v67;
        if ( !(selectCraft_CamTargetRouteSpeed_6481EC >= targetSpeed) )
            selectCraft_CamTargetRouteSpeed_6481EC = selectCraft_CamTargetRouteSpeed_6481EC + speedStep;
        if ( selectCraft_CamTargetRouteSpeed_6481EC > targetSpeed )
            selectCraft_CamTargetRouteSpeed_6481EC = selectCraft_CamTargetRouteSpeed_6481EC - speedStep;
        if ( selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] <= selectCraft_CamTargetRouteT_6482EC )
            v12 = selectCraft_CamTargetRouteT_6482EC - selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8];
        else
            v12 = selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] - selectCraft_CamTargetRouteT_6482EC;
        v76 = (float)v12;
        if ( !(v76 >= 0.00019999999f) )
            selectCraft_CamTargetRouteSpeed_6481EC = 0.0f;
    }
    selectCraft_TickSelectionConfirmAudio_446F7D();
    /* Byte flag: only state 0 sets it -> camera roll 0 on the reset frame. */
    zeroRoll = 0;
    switch ( selectCraft_CameraSeqState_6486B0 )
    {
        case 0:
            selectCraft_CamPosRouteT_6481C0 = 0.0f;
            selectCraft_CameraSeqState_6486B0 = 1;
            zeroRoll = 1;
            selectCraft_VaporSpeed_6481F8 = 3.0f;
            LODWORD(selectCraft_CraftRestY_6485FC) = LODWORD(selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition.y);
            selectCraft_ConfirmArmed_6482E4 = 0;
            selectCraft_IntroFadeTimer_5F1A44 = 0.5f;
            selectCraft_SeqHoldTime_648698 = 0.0f;
            selectCraft_SeqCraft_648690 = 0;
            alpha = 0.0f;
            selectCraft_CamRouteFromIdx_64815C = 0;
            selectCraft_CamRouteToIdx_6484AC = 1;
            goto LABEL_69;
        case 1:
LABEL_69:
            selectCraft_CamPosRouteT_6481C0 = deltaTime / 3.0f + selectCraft_CamPosRouteT_6481C0;
            for ( idx = 0; idx < 8u && selectCraft_ColumnToCraft_5F1A68[idx] != selectCraft_CursorCraftIdx_648164; ++idx )
                ;
            if ( !(selectCraft_CamPosRouteT_6481C0 >= 1.0f) )
            {
                alpha = math_SmoothStep_43D9C4(selectCraft_CamPosRouteT_6481C0);
                view_SplineEvaluate_5694B0(
                    &selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].spline,
                    &selectCraft_cameraLerpCurTarget_6486A0,
                    selectCraft_ColumnSplineParam_5F1A98[idx]);
                selectCraft_cameraLerpCurTarget_6486A0.x = selectCraft_cameraLerpCurTarget_6486A0.x
                                                         + selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].origin->x;
                selectCraft_cameraLerpCurTarget_6486A0.y = selectCraft_cameraLerpCurTarget_6486A0.y
                                                         + selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].origin->y;
                selectCraft_cameraLerpCurTarget_6486A0.z = selectCraft_cameraLerpCurTarget_6486A0.z
                                                         + selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].origin->z;
                view_SplineEvaluate_5694B0(
                    &selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].spline,
                    &selectCraft_cameraLerpCurPos_6484B8,
                    selectCraft_ColumnSplineT_5F1A78[idx]);
                selectCraft_cameraLerpCurPos_6484B8.x = selectCraft_cameraLerpCurPos_6484B8.x
                                                      + selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].origin->x;
                selectCraft_cameraLerpCurPos_6484B8.y = selectCraft_cameraLerpCurPos_6484B8.y
                                                      + selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].origin->y;
                selectCraft_cameraLerpCurPos_6484B8.z = selectCraft_cameraLerpCurPos_6484B8.z
                                                      + selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].origin->z;
                if ( selectCraft_CameraSeqState_6486B0 != 3 )
                {
                    deltaTime_4 = math_SmoothStep_43D9C4(selectCraft_CamPosRouteT_6481C0);
                    mathUtility_Vec3Lerp_43E04E(
                        &selectCraft_cameraLerpCurPos_6484B8,
                        &selectCraft_CamStart_6483A0[selectCraft_CursorCraftIdx_648164 - 1],
                        &selectCraft_cameraLerpCurPos_6484B8,
                        deltaTime_4);
                }
            }
            else
            {
                /* idx = column showing the cursor craft, 8 when not found. */
                selectCraft_CursorColumn_6481D8 = (unsigned __int8)idx;
                selectCraft_DisplayedColumn_648404 = (char)idx;
                LODWORD(selectCraft_CamPosRouteT_6481C0) = LODWORD(selectCraft_ColumnSplineT_5F1A78[idx]);
                LODWORD(selectCraft_CamTargetRouteT_6482EC) = LODWORD(selectCraft_ColumnSplineParam_5F1A98[idx]);
                alpha = 1.0f;
                selectCraft_CameraSeqState_6486B0 = 3;
            }
            goto LABEL_210;
        case 2:
            selectCraft_CamPosRouteT_6481C0 = selectCraft_CamPosRouteSpeed_6481D4 * deltaTime + selectCraft_CamPosRouteT_6481C0;
            selectCraft_CamTargetRouteT_6482EC = selectCraft_CamTargetRouteSpeed_6481EC * deltaTime + selectCraft_CamTargetRouteT_6482EC;
            if ( !(selectCraft_CamPosRouteT_6481C0 >= 0.0f) )
                selectCraft_CamPosRouteT_6481C0 = selectCraft_CamPosRouteT_6481C0 + 1.0f;
            if ( selectCraft_CamPosRouteT_6481C0 >= 1.0f )
                selectCraft_CamPosRouteT_6481C0 = selectCraft_CamPosRouteT_6481C0 - 1.0f;
            if ( !(selectCraft_CamTargetRouteT_6482EC >= 0.0f) )
                selectCraft_CamTargetRouteT_6482EC = selectCraft_CamTargetRouteT_6482EC + 1.0f;
            if ( selectCraft_CamTargetRouteT_6482EC >= 1.0f )
                selectCraft_CamTargetRouteT_6482EC = selectCraft_CamTargetRouteT_6482EC - 1.0f;
            view_SplineEvaluate_5694B0(
                &selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].spline,
                &selectCraft_cameraLerpCurTarget_6486A0,
                selectCraft_CamTargetRouteT_6482EC);
            selectCraft_cameraLerpCurTarget_6486A0.x = selectCraft_cameraLerpCurTarget_6486A0.x
                                                     + selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].origin->x;
            selectCraft_cameraLerpCurTarget_6486A0.y = selectCraft_cameraLerpCurTarget_6486A0.y
                                                     + selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].origin->y;
            selectCraft_cameraLerpCurTarget_6486A0.z = selectCraft_cameraLerpCurTarget_6486A0.z
                                                     + selectCraft_CamRoutes_648500[selectCraft_CamRouteToIdx_6484AC].origin->z;
            view_SplineEvaluate_5694B0(
                &selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].spline,
                &selectCraft_cameraLerpCurPos_6484B8,
                selectCraft_CamPosRouteT_6481C0);
            selectCraft_cameraLerpCurPos_6484B8.x = selectCraft_cameraLerpCurPos_6484B8.x
                                                  + selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].origin->x;
            selectCraft_cameraLerpCurPos_6484B8.y = selectCraft_cameraLerpCurPos_6484B8.y
                                                  + selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].origin->y;
            selectCraft_cameraLerpCurPos_6484B8.z = selectCraft_cameraLerpCurPos_6484B8.z
                                                  + selectCraft_CamRoutes_648500[(unsigned __int8)selectCraft_CamRouteFromIdx_64815C].origin->z;
            goto LABEL_87;
        case 3:
LABEL_87:
            if ( selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164] == 8 )
                layer2FadeDir = -1.0f;
            else
                layer2FadeDir = 1.0f;
            v13 = deltaTime * layer2FadeDir + selectCraft_Layer2AlphaScale_6485E8;
            selectCraft_Layer2AlphaScale_6485E8 = (float)v13;
            if ( v13 > 1.0 )
                selectCraft_Layer2AlphaScale_6485E8 = 1.0f;
            if ( !(selectCraft_Layer2AlphaScale_6485E8 >= 0.0f) )
                selectCraft_Layer2AlphaScale_6485E8 = 0.0f;
            if ( selectCraft_CameraSeqState_6486B0 == 3 && selectCraft_ConfirmArmed_6482E4 )
                goto LABEL_102;
            if ( selectCraft_ConfirmArmed_6482E4
              || (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x9000) == 0 )
            {
                goto LABEL_114;
            }
            if ( ((1 << selectCraft_ColumnToTextIdx_5F1A70[selectCraft_CursorColumn_6481D8]) & selectCraft_Context_648600) == 0 )
            {
                snd_KeyOnPageLocked_58EE59(25, 95, 0x40u);
                goto LABEL_114;
            }
            if ( selectCraft_CameraSeqState_6486B0 == 3 )
                goto LABEL_101;
            snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
            selectCraft_ConfirmArmed_6482E4 = 1;
            goto LABEL_114;
        case 4:
            /* Returning from the TIE detour: direction < 0 and RouteT == 0;
             * both tests are also taken for a NaN operand. */
            returnToSnapCond = !(selectCraft_FalconDetourDir_648150 >= 0.0f)
                            && (selectCraft_CameraRouteT_6484D8 == 0.0f
                             || selectCraft_CameraRouteT_6484D8 != selectCraft_CameraRouteT_6484D8);
            returnToSnap = returnToSnapCond;
            if ( returnToSnapCond )
                endCameraTarget = &selectCraft_CameraSnapTarget_648310;
            else
                endCameraTarget = &selectCraft_CameraRouteTarget_6484A0;
            if ( returnToSnap )
                endCameraPos = &selectCraft_CameraSnapPos_6484E8;
            else
                endCameraPos = &selectCraft_CameraRoutePos_6485F0;
            deltaTime_4a = deltaTime * 3.5f;
            if ( !selectCraft_AdvanceCameraTransition_447102(endCameraPos, endCameraTarget, deltaTime_4a) )
                goto LABEL_210;
            detourS = math_SmoothStep_43D9C4(selectCraft_CameraRouteT_6484D8);
            view_SplineEvaluate_5694B0(&selectCraft_CamRoutes_648500[4].spline, &selectCraft_CameraRoutePos_6485F0, detourS);
            selectCraft_CameraRoutePos_6485F0.x = selectCraft_CameraRoutePos_6485F0.x
                                                + selectCraft_CamRoutes_648500[4].origin->x;
            selectCraft_CameraRoutePos_6485F0.y = selectCraft_CameraRoutePos_6485F0.y
                                                + selectCraft_CamRoutes_648500[4].origin->y;
            selectCraft_CameraRoutePos_6485F0.z = selectCraft_CameraRoutePos_6485F0.z
                                                + selectCraft_CamRoutes_648500[4].origin->z;
            view_SplineEvaluate_5694B0(&selectCraft_CamRoutes_648500[5].spline, &selectCraft_CameraRouteTarget_6484A0, detourS);
            selectCraft_CameraRouteTarget_6484A0.x = selectCraft_CameraRouteTarget_6484A0.x
                                                   + selectCraft_CamRoutes_648500[5].origin->x;
            selectCraft_CameraRouteTarget_6484A0.y = selectCraft_CameraRouteTarget_6484A0.y
                                                   + selectCraft_CamRoutes_648500[5].origin->y;
            selectCraft_CameraRouteTarget_6484A0.z = selectCraft_CameraRouteTarget_6484A0.z
                                                   + selectCraft_CamRoutes_648500[5].origin->z;
            if ( !(selectCraft_FalconDetourDir_648150 > 0.0f) )
            {
                if ( selectCraft_CameraRouteT_6484D8 == 0.0f
                  || selectCraft_CameraRouteT_6484D8 != selectCraft_CameraRouteT_6484D8 )
                {
                    selectCraft_CursorColumn_6481D8 = (unsigned __int8)selectCraft_SavedColumn_648300;
                    selectCraft_DisplayedColumn_648404 = selectCraft_SavedColumn_648300;
                    goto LABEL_135;
                }
                v17 = selectCraft_CameraRouteT_6484D8 - deltaTime / 5.0;
                selectCraft_CameraRouteT_6484D8 = (float)v17;
                if ( !(v17 >= 0.0) )
                {
                    selectCraft_CameraRouteT_6484D8 = 0.0f;
                    selectCraft_BeginCameraTransition_4470B1(
                        &selectCraft_cameraLerpCurPos_6484B8,
                        &selectCraft_cameraLerpCurTarget_6486A0);
                }
            }
            else
            {
                if ( !(selectCraft_CameraRouteT_6484D8 >= 1.0f) )
                {
                    v15 = deltaTime / 5.0 + selectCraft_CameraRouteT_6484D8;
                    selectCraft_CameraRouteT_6484D8 = (float)v15;
                    if ( v15 > 1.0 )
                    {
                        selectCraft_CameraRouteT_6484D8 = 1.0f;
                        tieLabel = text_GetString_48CD2A(30);
                        fonts_SwapInstanceText_434C53(selectCraft_Font_648494, tieLabel);
                        selectCraft_CursorCraftIdx_648164 = 7;
                        LODWORD(selectCraft_CraftRestY_6485FC) = LODWORD(selectCraft_HangarObjs_6482FC[7].placement->spawnPosition.y);
                        selectCraft_SeqHoldTime_648698 = 4.0f;
                    }
                    goto LABEL_210;
                }
                if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x9000) == 0 )
                {
                    if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x100400) != 0 )
                    {
                        snd_KeyOnPageLocked_58EE59(23, 100, 0x40u);
                        selectCraft_FalconDetourDir_648150 = -1.0f;
                    }
                    goto LABEL_210;
                }
LABEL_101:
                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
LABEL_102:
                selectCraft_BeginCameraTransition_4470B1(
                    &selectCraft_cameraLerpCurPos_6484B8,
                    &selectCraft_cameraLerpCurTarget_6486A0);
                selectCraft_ConfirmAnimT_64840C = 0.0f;
                object_SetFlags_471D89(
                    &selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header,
                    0,
                    0x10000000u,
                    0x20000000u);
                selectCraft_CameraSeqState_6486B0 = 5;
                if ( selectCraft_Queue_6484E0 )
                    queue_RequestStop_43EC20(selectCraft_Queue_6484E0);
                selectCraft_MusicPageRequest_5F1AD8.outPageHandle = selectCraft_MusicSongPage_648408;
                selectCraft_MusicPageRequest_5F1AD8.songData = audio_GetSongData_45D6C0(4);
                snd_PageCrossFadeLocked_59538D(&selectCraft_MusicPageRequest_5F1AD8, &selectCraft_SoundPageHandle_648490);
                if ( game_Volumes_704250[GAME_VOLUME_MUSIC] > 0x6Eu )
                    snd_BroadcastKeyOffLocked_58F878(selectCraft_KeyOnVoice_648128);
                for ( idx = 1; idx <= 8u; ++idx )
                {
                    if ( selectCraft_HangarObjs_6482FC[idx].audio.flags && idx != selectCraft_CursorCraftIdx_648164 )
                        snd_StopSource_58ADA8(&selectCraft_HangarObjs_6482FC[idx].audio);
                }
LABEL_114:
                if ( !selectCraft_ConfirmArmed_6482E4 )
                {
                    if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x800200) != 0 )
                    {
                        prevColumn = selectCraft_CursorColumn_6481D8;
                        do
                        {
                            if ( selectCraft_CursorColumn_6481D8 == 6 )
                                rightColumn = 0;
                            else
                                rightColumn = selectCraft_CursorColumn_6481D8 + 1;
                            selectCraft_CursorColumn_6481D8 = rightColumn;
                        }
                        while ( selectCraft_ColumnToTextIdx_5F1A70[rightColumn] == 5 && !selectCraft_FalconUnlocked_648308
                             || selectCraft_ColumnToTextIdx_5F1A70[selectCraft_CursorColumn_6481D8] == 8
                             && !selectCraft_KoelschPresent_648694 );
                    }
                    else
                    {
                        if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x400100) == 0 )
                        {
                            if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x200800) != 0
                              && selectCraft_ColumnToTextIdx_5F1A70[(unsigned __int8)selectCraft_DisplayedColumn_648404] == 5
                              && selectCraft_TieUnlocked_6482F8 )
                            {
                                selectCraft_CameraSnapPos_6484E8 = selectCraft_cameraLerpCurPos_6484B8;
                                selectCraft_CameraSnapTarget_648310 = selectCraft_cameraLerpCurTarget_6486A0;
                                selectCraft_SavedColumn_648300 = selectCraft_DisplayedColumn_648404;
                                view_SplineEvaluate_5694B0(
                                    &selectCraft_CamRoutes_648500[4].spline,
                                    &selectCraft_CameraRoutePos_6485F0,
                                    0.0f);
                                selectCraft_CameraRoutePos_6485F0.x = selectCraft_CameraRoutePos_6485F0.x
                                                                    + selectCraft_CamRoutes_648500[4].origin->x;
                                selectCraft_CameraRoutePos_6485F0.y = selectCraft_CameraRoutePos_6485F0.y
                                                                    + selectCraft_CamRoutes_648500[4].origin->y;
                                selectCraft_CameraRoutePos_6485F0.z = selectCraft_CameraRoutePos_6485F0.z
                                                                    + selectCraft_CamRoutes_648500[4].origin->z;
                                view_SplineEvaluate_5694B0(
                                    &selectCraft_CamRoutes_648500[5].spline,
                                    &selectCraft_CameraRouteTarget_6484A0,
                                    0.0f);
                                selectCraft_CameraRouteTarget_6484A0.x = selectCraft_CameraRouteTarget_6484A0.x
                                                                       + selectCraft_CamRoutes_648500[5].origin->x;
                                selectCraft_CameraRouteTarget_6484A0.y = selectCraft_CameraRouteTarget_6484A0.y
                                                                       + selectCraft_CamRoutes_648500[5].origin->y;
                                selectCraft_CameraRouteTarget_6484A0.z = selectCraft_CameraRouteTarget_6484A0.z
                                                                       + selectCraft_CamRoutes_648500[5].origin->z;
                                snd_KeyOnPageLocked_58EE59(23, 100, 0x40u);
                                selectCraft_CursorColumn_6481D8 = 7;
                                selectCraft_DisplayedColumn_648404 = 7;
                                selectCraft_CameraRouteT_6484D8 = 0.0f;
                                selectCraft_FalconDetourDir_648150 = 1.0f;
                                selectCraft_BeginCameraTransition_4470B1(
                                    &selectCraft_cameraLerpCurPos_6484B8,
                                    &selectCraft_cameraLerpCurTarget_6486A0);
                                if ( selectCraft_Queue_6484E0 )
                                {
                                    selectCraft_SeqCraft_648690 = (char)selectCraft_ColumnToCraft_5F1A68[6];
                                    queue_RequestStop_43EC20(selectCraft_Queue_6484E0);
                                }
                                selectCraft_SeqHoldTime_648698 = 9.0f;
                                selectCraft_CameraSeqState_6486B0 = 4;
                            }
                            goto LABEL_210;
                        }
                        prevColumn = selectCraft_CursorColumn_6481D8;
                        do
                        {
                            if ( selectCraft_CursorColumn_6481D8 )
                                leftColumn = selectCraft_CursorColumn_6481D8 - 1;
                            else
                                leftColumn = 6;
                            selectCraft_CursorColumn_6481D8 = leftColumn;
                        }
                        while ( selectCraft_ColumnToTextIdx_5F1A70[leftColumn] == 5 && !selectCraft_FalconUnlocked_648308
                             || selectCraft_ColumnToTextIdx_5F1A70[selectCraft_CursorColumn_6481D8] == 8
                             && !selectCraft_KoelschPresent_648694 );
                    }
                    (void)prevColumn;
                    snd_KeyOnPageLocked_58EE59(23, 100, 0x40u);
LABEL_135:
                    selectCraft_CameraSeqState_6486B0 = 2;
                    selectCraft_SeqHoldTime_648698 = 0.0f;
                    columnLabel = text_GetString_48CD2A((unsigned __int8)selectCraft_ColumnToTextIdx_5F1A70[selectCraft_CursorColumn_6481D8] + 24);
                    fonts_SwapInstanceText_434C53(selectCraft_Font_648494, columnLabel);
                }
            }
LABEL_210:
            prevYaw = selectCraft_CameraYaw_6484CC;
            viewDir.x = selectCraft_cameraLerpCurTarget_6486A0.x - selectCraft_cameraLerpCurPos_6484B8.x;
            viewDir.y = selectCraft_cameraLerpCurTarget_6486A0.y - selectCraft_cameraLerpCurPos_6484B8.y;
            viewDir.z = selectCraft_cameraLerpCurTarget_6486A0.z - selectCraft_cameraLerpCurPos_6484B8.z;
            viewDirNorm.x = viewDir.x;
            viewDirNorm.z = viewDir.z;
            viewDirNorm.y = 0.0f;
            math_Vec3Normalize_568A80(&viewDirNorm);
            /* asin(...) * 57.29578f in x87, fabs in double, then the double
             * quadrant offset. */
            if ( !(viewDirNorm.x >= 0.0f) && !(viewDirNorm.z >= 0.0f) )
            {
                deltaTime_4h = -viewDirNorm.x;
                v26 = math_Asin_568020(deltaTime_4h);
                selectCraft_CameraYaw_6484CC = (float)(fabs(v26 * (double)57.29578f) - 180.0);
            }
            if ( viewDirNorm.x >= 0.0f && !(viewDirNorm.z >= 0.0f) )
            {
                v27 = math_Asin_568020(viewDirNorm.x);
                selectCraft_CameraYaw_6484CC = (float)(-fabs(v27 * (double)57.29578f) - 180.0);
            }
            if ( !(viewDirNorm.x >= 0.0f) && viewDirNorm.z >= 0.0f )
            {
                deltaTime_4i = -viewDirNorm.x;
                v28 = math_Asin_568020(deltaTime_4i);
                selectCraft_CameraYaw_6484CC = (float)(-fabs(v28 * (double)57.29578f));
            }
            if ( viewDirNorm.x >= 0.0f && viewDirNorm.z >= 0.0f )
            {
                v29 = math_Asin_568020(viewDirNorm.x);
                selectCraft_CameraYaw_6484CC = (float)fabs(v29 * (double)57.29578f);
            }
            if ( !(selectCraft_CameraYaw_6484CC >= 0.0f) )
                selectCraft_CameraYaw_6484CC = selectCraft_CameraYaw_6484CC + 360.0f;
            deltaTime_4j = -selectCraft_CameraYaw_6484CC;
            math_SetRotationMatrixY_568820(&negYawRot, deltaTime_4j);
            math_TransformPoint_568950(&negYawRot, &viewDir, &viewDirNorm);
            viewDirNorm.x = 0.0f;
            math_Vec3Normalize_568A80(&viewDirNorm);
            /* selectCraft_CameraPitch_6484C8 keeps its previous value when no
             * quadrant test passes. */
            if ( !(viewDirNorm.y >= 0.0f) && !(viewDirNorm.z >= 0.0f) )
            {
                deltaTime_4k = -viewDirNorm.z;
                v30 = math_Asin_568020(deltaTime_4k);
                selectCraft_CameraPitch_6484C8 = (float)(fabs(v30 * (double)57.29578f) - 270.0);
            }
            if ( viewDirNorm.y >= 0.0f && !(viewDirNorm.z >= 0.0f) )
            {
                deltaTime_4l = -viewDirNorm.z;
                v31 = math_Asin_568020(deltaTime_4l);
                selectCraft_CameraPitch_6484C8 = (float)(-fabs(v31 * (double)57.29578f) - 90.0);
            }
            if ( !(viewDirNorm.y >= 0.0f) && viewDirNorm.z >= 0.0f )
            {
                v32 = math_Asin_568020(viewDirNorm.z);
                selectCraft_CameraPitch_6484C8 = (float)(-fabs(v32 * (double)57.29578f) - 270.0);
            }
            if ( viewDirNorm.y >= 0.0f && viewDirNorm.z >= 0.0f )
            {
                v33 = math_Asin_568020(viewDirNorm.z);
                selectCraft_CameraPitch_6484C8 = (float)(fabs(v33 * (double)57.29578f) - 90.0);
            }
            v34 = selectCraft_CameraYaw_6484CC - prevYaw;
            yawDelta = (float)v34;
            if ( v34 > 180.0 )
                yawDelta = yawDelta - 360.0f;
            if ( !(yawDelta >= -180.0f) )
                yawDelta = yawDelta + 360.0f;
            if ( selectCraft_CameraSeqState_6486B0 == 1 )
                rollBlend = 0.0f;
            else
                rollBlend = yawDelta * 0.5f + selectCraft_CameraRoll_6484D0;
            yawDelta = rollBlend;
            if ( zeroRoll )
                newRoll = 0.0f;
            else
                newRoll = yawDelta * 337.5f / 360.0f;
            selectCraft_CameraRoll_6484D0 = newRoll;
            math_SetIdentity_568550(&cameraMatrix);
            math_RotateMatrixZ_568870(&cameraMatrix, selectCraft_CameraRoll_6484D0);
            math_RotateMatrixX_5686B0(&cameraMatrix, selectCraft_CameraPitch_6484C8);
            math_RotateMatrixY_568790(&cameraMatrix, selectCraft_CameraYaw_6484CC);
            /* Sway: sin(AnimPhase / 21) * (double)0.11f on x,
             * sin(AnimPhase / 27) * (double)0.09f on z. */
            camPosX = selectCraft_cameraLerpCurPos_6484B8.x;
            selectCraft_cameraOriginDefault_5F1A48.x = (float)(sin(selectCraft_AnimPhase_6485D8 / 21.0)
                                                     * (double)0.11f
                                                     + camPosX);
            selectCraft_cameraOriginDefault_5F1A48.y = selectCraft_cameraLerpCurPos_6484B8.y;
            camPosZ = selectCraft_cameraLerpCurPos_6484B8.z;
            selectCraft_cameraOriginDefault_5F1A48.z = (float)(sin(selectCraft_AnimPhase_6485D8 / 27.0)
                                                     * (double)0.09f
                                                     + camPosZ);
            math_TranslateMatrix_568580(
                &cameraMatrix,
                selectCraft_cameraOriginDefault_5F1A48.x,
                selectCraft_cameraOriginDefault_5F1A48.y,
                selectCraft_cameraOriginDefault_5F1A48.z);
            selectCraft_AudioListenerPos_6486B8 = selectCraft_cameraOriginDefault_5F1A48;
            selectCraft_cameraHeadingDefault_5F1B10.x = cameraMatrix.m[2];
            selectCraft_cameraHeadingDefault_5F1B10.y = cameraMatrix.m[5];
            selectCraft_cameraHeadingDefault_5F1B10.z = cameraMatrix.m[8];
            selectCraft_cameraUpDefault_5F1B00.x = -cameraMatrix.m[1];
            selectCraft_cameraUpDefault_5F1B00.y = -cameraMatrix.m[4];
            selectCraft_cameraUpDefault_5F1B00.z = -cameraMatrix.m[7];
            if ( !selectCraft_AudioListenerAdded_648304 )
            {
                snd_AddListener_58B021(
                    &selectCraft_AudioListener_648608,
                    &selectCraft_AudioListenerPos_6486B8,
                    &selectCraft_cameraHeadingDefault_5F1B10,
                    &selectCraft_cameraHeadingDefault_5F1B10,
                    &selectCraft_cameraUpDefault_5F1B00,
                    2.0f,
                    2.0f,
                    200.0f,
                    0,
                    0x7Fu);
                selectCraft_AudioListenerAdded_648304 = 1;
            }
            snd_UpdateListener_58AEB7(
                &selectCraft_AudioListener_648608,
                &selectCraft_AudioListenerPos_6486B8,
                &selectCraft_cameraHeadingDefault_5F1B10,
                &selectCraft_cameraHeadingDefault_5F1B10,
                &selectCraft_cameraUpDefault_5F1B00,
                0x7Fu);
            math_InvertMatrix4x3_568400(&selectCraft_Camera_648430.matrix, &cameraMatrix);
            /* columnTDist / columnParamDist are dead stores. */
            if ( selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] >= selectCraft_CamPosRouteT_6481C0 )
                v35 = selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8] - selectCraft_CamPosRouteT_6481C0;
            else
                v35 = selectCraft_CamPosRouteT_6481C0 - selectCraft_ColumnSplineT_5F1A78[selectCraft_CursorColumn_6481D8];
            v54 = (float)v35;
            columnTDist = v54;
            if ( selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] >= selectCraft_CamTargetRouteT_6482EC )
                v36 = selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8] - selectCraft_CamTargetRouteT_6482EC;
            else
                v36 = selectCraft_CamTargetRouteT_6482EC - selectCraft_ColumnSplineParam_5F1A98[selectCraft_CursorColumn_6481D8];
            v53 = (float)v36;
            columnParamDist = v53;
            (void)columnTDist;
            (void)columnParamDist;
            movingFlags = 0;
            settledFlags = 0;
            if ( selectCraft_CamPosRouteSpeed_6481D4 == 0.0f
              && selectCraft_CamTargetRouteSpeed_6481EC == 0.0f
              && selectCraft_CameraSeqState_6486B0 == 3 )
            {
                settledFlags |= 1u;
                if ( (unsigned __int8)selectCraft_PrevCraftIdx_648160 != selectCraft_CursorCraftIdx_648164 )
                {
                    if ( selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164] )
                    {
                        object_SetFlags_471D89(
                            &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].Inst->header,
                            0,
                            0x20000000u,
                            0x10000000u);
                        object_UncacheInstance_473139(&selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].Inst->header);
                        selectCraft_PrevCraftIdx_648160 = (char)selectCraft_CursorCraftIdx_648164;
                    }
                    else
                    {
                        /* Text index 0 (x-wing): wngrot_a / wngrot_b parts;
                         * PrevCraftIdx is not updated on this path. */
                        wingPartA = object_FindPartByName_471C50(
                                        &selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header,
                                        WNGROT_A_5F2474,
                                        0);
                        object_SetFlags_471D89(0, wingPartA->extras->indirectObject, 0x20000000u, 0x10000000u);
                        wingPartB = object_FindPartByName_471C50(
                                        &selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header,
                                        WNGROT_B_5F2480,
                                        0);
                        object_SetFlags_471D89(0, wingPartB->extras->indirectObject, 0x20000000u, 0x10000000u);
                        object_UncacheInstance_473139(&selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header);
                    }
                }
            }
            else
            {
                movingFlags |= 1u;
                if ( selectCraft_PrevCraftIdx_648160 )
                {
                    if ( selectCraft_CraftIdToTextIdx_5F1A58[(unsigned __int8)selectCraft_PrevCraftIdx_648160] )
                    {
                        object_SetFlags_471D89(
                            &selectCraft_HangarObjs_6482FC[(unsigned __int8)selectCraft_PrevCraftIdx_648160].Inst->header,
                            0,
                            0x10000000u,
                            0x20000000u);
                        object_UncacheInstance_473139(&selectCraft_HangarObjs_6482FC[(unsigned __int8)selectCraft_PrevCraftIdx_648160].Inst->header);
                    }
                    else
                    {
                        wingPartARevert = object_FindPartByName_471C50(
                                              &selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header,
                                              WNGROT_A_5F248C,
                                              0);
                        object_SetFlags_471D89(0, wingPartARevert->extras->indirectObject, 0x10000000u, 0x20000000u);
                        wingPartBRevert = object_FindPartByName_471C50(
                                              &selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header,
                                              WNGROT_B_5F2498,
                                              0);
                        object_SetFlags_471D89(0, wingPartBRevert->extras->indirectObject, 0x10000000u, 0x20000000u);
                        object_UncacheInstance_473139(&selectCraft_HangarObjs_6482FC[selectCraft_XwingObjIdx_6481F4].Inst->header);
                    }
                    selectCraft_PrevCraftIdx_648160 = 0;
                }
            }
            /* settledFlags / movingFlags only reach ECX of glide_sub_573D40,
             * which ignores it and returns 1. */
            (void)settledFlags;
            (void)movingFlags;
            glide_sub_573D40();
            return glide_sub_573D40();
        case 5:
            if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x9000) != 0 )
                goto LABEL_169;
            goto LABEL_171;
        case 6:
            if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x9000) != 0 )
                goto LABEL_169;
            v24 = deltaTime * selectCraft_CraftShowcaseSpeed_5F1AB4[selectCraft_CursorCraftIdx_648164] + selectCraft_ConfirmAnimT_64840C;
            selectCraft_ConfirmAnimT_64840C = (float)v24;
            if ( v24 > 1.0 )
                selectCraft_ConfirmAnimT_64840C = 1.0f;
            mathUtility_ComputeSplineOrientationNoBank_43D5F5(
                &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].route,
                &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition,
                &routePos,
                &routeRot,
                0.0f);
            deltaTime_4d = math_SmoothStep_43D9C4(selectCraft_ConfirmAnimT_64840C);
            mathUtility_Vec3Lerp_43E04E(
                &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate,
                &selectCraft_CraftStartPos_648200,
                &routePos,
                deltaTime_4d);
            deltaTime_4e = math_SmoothStep_43D9C4(selectCraft_ConfirmAnimT_64840C);
            mathUtility_Vec3Lerp_43E04E(
                &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].rotation,
                &selectCraft_CraftStartRot_6481C8,
                &routeRot,
                deltaTime_4e);
            /* Integer compare: t == 0x3F800000 (1.0f). */
            if ( LODWORD(selectCraft_ConfirmAnimT_64840C) == 0x3F800000u )
            {
                selectCraft_ConfirmAnimT_64840C = 0.0f;
                selectCraft_CameraSeqState_6486B0 = 7;
            }
            selectCraft_cameraLerpCurTarget_6486A0 = selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate;
            goto LABEL_210;
        case 7:
            if ( (input_GetButtonsPressed_43E4BE((char)selectCraft_ScreenMode_6482F0) & 0x9000) != 0 )
            {
LABEL_169:
                if ( backdrop_IsActive_42895A() )
                {
LABEL_171:
                    if ( alpha > 0.0f )
                    {
                        v18 = alpha - deltaTime * 200.0 / 255.0;
                        alpha = (float)v18;
                        if ( !(v18 > 0.0) )
                            alpha = 0.0f;
                    }
                    if ( selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164] == 6 )
                    {
                        routeProgress = selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_elapsed
                                      / selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_duration;
                        deltaTime_4b = math_SmoothStep_43D9C4(routeProgress);
                        mathUtility_Vec3Lerp_43E04E(
                            &selectCraft_CameraEndPos_648320,
                            &selectCraft_CamWatch_648330[selectCraft_CursorCraftIdx_648164 - 1],
                            &selectCraft_CamWatch_648330[8],
                            deltaTime_4b);
                    }
                    else
                    {
                        selectCraft_CameraEndPos_648320 = selectCraft_CamWatch_648330[selectCraft_CursorCraftIdx_648164 - 1];
                    }
                    selectCraft_AdvanceCameraTransition_447102(
                        &selectCraft_CameraEndPos_648320,
                        &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate,
                        deltaTime);
                    v19 = deltaTime / (double)3.4953814f + selectCraft_ConfirmAnimT_64840C;
                    selectCraft_ConfirmAnimT_64840C = (float)v19;
                    if ( v19 > 1.0 )
                        selectCraft_ConfirmAnimT_64840C = 1.0f;
                    /* Skipped when equal to 26.0f or unordered. */
                    if ( selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition.y < 26.0f
                      || selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition.y > 26.0f )
                    {
                        deltaTime_4c = 1.0f - selectCraft_ConfirmAnimT_64840C;
                        selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition.y = (float)(math_SmoothStep_43D9C4(deltaTime_4c) * (selectCraft_CraftRestY_6485FC - 26.0f) + 26.0f);
                        craftIdx = selectCraft_CursorCraftIdx_648164;
                        selectCraft_HangarObjs_6482FC[craftIdx].pitchWheel = (int16_t)(int32_t)(selectCraft_ConfirmAnimT_64840C * 12032.0f + 256.0f);
                    }
                    if ( !(selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_elapsed >= selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_duration) )
                    {
                        if ( !(selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition.y >= 26.5f) )
                            selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_elapsed = deltaTime * 4.5f
                                                                                                            + selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_elapsed;
                        v21 = selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_elapsed
                            / selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_duration;
                        routeProgress = (float)v21;
                        /* Compare on the unrounded quotient; NaN takes the SmoothStep path. */
                        if ( !(v21 > 1.0) )
                            routeProgressSmooth = math_SmoothStep_43D9C4(routeProgress);
                        else
                            routeProgressSmooth = 1.0f;
                        routeProgress = routeProgressSmooth;
                        mathUtility_ComputeSplineFollowOrientation_43D62A(
                            &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].route,
                            &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition,
                            &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate,
                            &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].rotation,
                            selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_bankGain,
                            selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].scale,
                            routeProgressSmooth);
                        /* Integer compare against 0x3F800000 (1.0f). */
                        if ( LODWORD(routeProgressSmooth) == 0x3F800000u )
                        {
                            selectCraft_ConfirmAnimT_64840C = 0.0f;
                            idx = (unsigned __int8)selectCraft_ModeDecorSide_5F1C60[mode] + 2;
                            selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].route = selectCraft_CamRoutes_648500[idx].spline;
                            selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition = *selectCraft_CamRoutes_648500[idx].origin;
                            selectCraft_CraftStartPos_648200 = selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate;
                            selectCraft_CraftStartRot_6481C8 = selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].rotation;
                            if ( !(selectCraft_CraftStartRot_6481C8.y >= -180.0f) )
                                selectCraft_CraftStartRot_6481C8.y = selectCraft_CraftStartRot_6481C8.y + 360.0f;
                            if ( selectCraft_CraftStartRot_6481C8.y > 180.0f )
                                selectCraft_CraftStartRot_6481C8.y = selectCraft_CraftStartRot_6481C8.y - 360.0f;
                            selectCraft_CameraSeqState_6486B0 = 6;
                        }
                    }
                }
                else
                {
                    selectCraft_ExitResult_6482F4 = (unsigned __int8)selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164];
                    backdrop_Init_428856(selectCraft_LayerPool_648158, &selectCraft_Camera_648430, 24.0f);
                    snd_PageSetVolumeLocked_594EE1(0, 0x15Eu, selectCraft_SoundPageHandle_648490, 1);
                    snd_SendCommand_5933DA(0, 0x15Eu, 0xFEu);
                    selectCraft_CameraSeqState_6486B0 = 8;
                }
            }
            else
            {
                v25 = deltaTime / (double)4.2129002f + selectCraft_ConfirmAnimT_64840C;
                selectCraft_ConfirmAnimT_64840C = (float)v25;
                if ( v25 > 1.0 )
                    selectCraft_ConfirmAnimT_64840C = 1.0f;
                if ( selectCraft_ConfirmAnimT_64840C > 0.94999999f && !backdrop_IsActive_42895A() )
                {
                    selectCraft_ExitResult_6482F4 = (unsigned __int8)selectCraft_CraftIdToTextIdx_5F1A58[selectCraft_CursorCraftIdx_648164];
                    backdrop_Init_428856(selectCraft_LayerPool_648158, &selectCraft_Camera_648430, 24.0f);
                    snd_PageSetVolumeLocked_594EE1(0, 0x190u, selectCraft_SoundPageHandle_648490, 1);
                    snd_SendCommand_5933DA(0, 0x190u, 0xFEu);
                }
                if ( !(selectCraft_IntroFadeTimer_5F1A44 >= 3.0f) )
                    selectCraft_IntroFadeTimer_5F1A44 = deltaTime / 3.0f + selectCraft_IntroFadeTimer_5F1A44;
                selectCraft_VaporSpeed_6481F8 = 8.0f;
                selectCraft_cameraLerpCurPos_6484B8.x = selectCraft_CameraEndPos_648320.x;
                selectCraft_cameraLerpCurPos_6484B8.y = math_SmoothStep_43D9C4(selectCraft_ConfirmAnimT_64840C) + selectCraft_CameraEndPos_648320.y;
                selectCraft_cameraLerpCurPos_6484B8.z = math_SmoothStep_43D9C4(selectCraft_ConfirmAnimT_64840C) + selectCraft_CameraEndPos_648320.z;
                selectCraft_cameraLerpCurTarget_6486A0 = selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate;
                deltaTime_4f = selectCraft_ConfirmAnimT_64840C / 2.0f;
                deltaTime_4g = math_SmoothStep_43D9C4(deltaTime_4f) * 2.0f;
                mathUtility_ComputeSplineFollowOrientation_43D62A(
                    &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].route,
                    &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].placement->spawnPosition,
                    &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].translate,
                    &selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].rotation,
                    selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].spline_bankGain,
                    selectCraft_HangarObjs_6482FC[selectCraft_CursorCraftIdx_648164].scale,
                    deltaTime_4g);
            }
            goto LABEL_210;
        case 8:
            goto LABEL_210;
        default:
            /* The original continues into the common camera tail. */
            _assert(FALSE_5F246C, SELECT_CRAFT_C_5F2434, 1576);
            goto LABEL_210;
    }
}

/** @brief Per-frame transform update of every hangar object that is not a static structure (flag 0x2
 *  clear), plus craft FX / 3D audio and the scene attach of the updated object. */
void __cdecl selectCraft_TickHangarObjTransforms_44624C(void)
{
    uint16_t pitchWheel;
    unsigned int voiceId;
    float roofStep;
    float wobbleX;
    float wobbleZ;
    float wobbleAmp;
    unsigned int objIdx;
    float splineT;

    for ( objIdx = 0; objIdx < selectCraft_AnimObjCount_6484DC; ++objIdx )
    {
        if ( (selectCraft_HangarObjs_6482FC[objIdx].flags & 2) == 0 )
        {
            selectCraft_HangarObjs_6482FC[objIdx].prev_translate = selectCraft_HangarObjs_6482FC[objIdx].translate;
            math_SetScaleMatrix_568670(
                &selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix,
                selectCraft_HangarObjs_6482FC[objIdx].scale,
                selectCraft_HangarObjs_6482FC[objIdx].scale,
                selectCraft_HangarObjs_6482FC[objIdx].scale);
            if ( !(selectCraft_HangarObjs_6482FC[objIdx].spline_duration > 0.0f) )
            {
                if ( objIdx == selectCraft_RoofObjIdx_6485E4 )
                {
                    if ( selectCraft_HangarObjs_6482FC[objIdx].sweepReverse )
                        roofStep = -deltaTime;
                    else
                        roofStep = deltaTime;
                    selectCraft_HangarObjs_6482FC[objIdx].translate.x = 2.0f * roofStep
                                                                      + selectCraft_HangarObjs_6482FC[objIdx].translate.x;
                    if ( !(selectCraft_HangarObjs_6482FC[objIdx].translate.x >= -14.0f)
                      && selectCraft_HangarObjs_6482FC[objIdx].sweepReverse
                      || selectCraft_HangarObjs_6482FC[objIdx].translate.x > 14.0f
                      && !selectCraft_HangarObjs_6482FC[objIdx].sweepReverse )
                    {
                        selectCraft_HangarObjs_6482FC[objIdx].sweepReverse = ~selectCraft_HangarObjs_6482FC[objIdx].sweepReverse;
                    }
                }
                else if ( objIdx == selectCraft_activeCursorObjIdx_6481F0
                       || objIdx == selectCraft_Transport2ObjIdx_6484B0 )
                {
                    selectCraft_HangarObjs_6482FC[objIdx].translate.x = selectCraft_HangarObjs_6482FC[objIdx].translate.x
                                                                      - deltaTime / 1.2717f;
                    if ( !(selectCraft_HangarObjs_6482FC[objIdx].translate.x >= -50.0f) )
                        selectCraft_HangarObjs_6482FC[objIdx].translate.x = 50.0f;
                }
                math_RotateMatrixX_5686B0(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[objIdx].rotation.x);
                math_RotateMatrixY_568790(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[objIdx].rotation.y);
                math_RotateMatrixZ_568870(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[objIdx].rotation.z);
            }
            else
            {
                if ( (selectCraft_HangarObjs_6482FC[objIdx].flags & 1) != 0 )
                {
                    if ( objIdx == selectCraft_CursorCraftIdx_648164 )
                        LODWORD(wobbleAmp) = LODWORD(selectCraft_IntroFadeTimer_5F1A44);
                    else
                        wobbleAmp = 0.5f;
                    if ( (selectCraft_HangarObjs_6482FC[objIdx].flags & 0x400) != 0 )
                    {
                        /* double sin() * float amplitude, rounded to float once. */
                        wobbleZ = (float)(sin(selectCraft_AnimPhase_6485D8 / 9.0) * wobbleAmp);
                        math_RotateMatrixZ_568870(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, wobbleZ);
                        wobbleX = (float)(sin(selectCraft_AnimPhase_6485D8 / 11.0) * wobbleAmp);
                        math_RotateMatrixX_5686B0(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, wobbleX);
                    }
                }
                else
                {
                    splineT = selectCraft_HangarObjs_6482FC[objIdx].spline_elapsed
                            / selectCraft_HangarObjs_6482FC[objIdx].spline_duration;
                    selectCraft_HangarObjs_6482FC[objIdx].spline_elapsed = selectCraft_HangarObjs_6482FC[objIdx].spline_elapsed
                                                                         + deltaTime;
                    if ( splineT >= 1.0f )
                    {
                        selectCraft_HangarObjs_6482FC[objIdx].spline_elapsed = selectCraft_HangarObjs_6482FC[objIdx].spline_elapsed
                                                                             - selectCraft_HangarObjs_6482FC[objIdx].spline_duration;
                        splineT = selectCraft_HangarObjs_6482FC[objIdx].spline_elapsed
                                / selectCraft_HangarObjs_6482FC[objIdx].spline_duration;
                        mathUtility_ComputeSplineOrientationNoBank_43D5F5(
                            &selectCraft_HangarObjs_6482FC[objIdx].route,
                            &selectCraft_HangarObjs_6482FC[objIdx].placement->spawnPosition,
                            &selectCraft_HangarObjs_6482FC[objIdx].translate,
                            &selectCraft_HangarObjs_6482FC[objIdx].rotation,
                            splineT);
                    }
                    mathUtility_ComputeSplineFollowOrientation_43D62A(
                        &selectCraft_HangarObjs_6482FC[objIdx].route,
                        &selectCraft_HangarObjs_6482FC[objIdx].placement->spawnPosition,
                        &selectCraft_HangarObjs_6482FC[objIdx].translate,
                        &selectCraft_HangarObjs_6482FC[objIdx].rotation,
                        selectCraft_HangarObjs_6482FC[objIdx].spline_bankGain,
                        selectCraft_HangarObjs_6482FC[objIdx].scale,
                        splineT);
                }
                math_RotateMatrixZ_568870(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[objIdx].rotation.z);
                math_RotateMatrixX_5686B0(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[objIdx].rotation.x);
                math_RotateMatrixY_568790(&selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix, selectCraft_HangarObjs_6482FC[objIdx].rotation.y);
            }
            math_TranslateMatrix_568580(
                &selectCraft_HangarObjs_6482FC[objIdx].Inst->part0.matrix,
                selectCraft_HangarObjs_6482FC[objIdx].translate.x,
                selectCraft_HangarObjs_6482FC[objIdx].translate.y,
                selectCraft_HangarObjs_6482FC[objIdx].translate.z);
            if ( (selectCraft_HangarObjs_6482FC[objIdx].flags & 1) != 0 )
            {
                if ( (selectCraft_HangarObjs_6482FC[objIdx].flags & 0x200) != 0 )
                {
                    if ( objIdx == selectCraft_CursorCraftIdx_648164 )
                        craftFx_TickGlowAndVapor_4153E0(
                            selectCraft_HangarObjs_6482FC[objIdx].fxState,
                            &selectCraft_cameraOriginDefault_5F1A48,
                            selectCraft_VaporSpeed_6481F8);
                    else
                        craftFx_TickGlowAndVapor_4153E0(
                            selectCraft_HangarObjs_6482FC[objIdx].fxState,
                            &selectCraft_cameraOriginDefault_5F1A48,
                            3.0f);
                }
                if ( selectCraft_HangarObjs_6482FC[objIdx].audio.flags )
                {
                    pitchWheel = (uint16_t)selectCraft_HangarObjs_6482FC[objIdx].pitchWheel;
                    voiceId = (unsigned int)snd_GetVoiceId_58AE40(&selectCraft_HangarObjs_6482FC[objIdx].audio);
                    snd_BroadcastPitchWheel14Locked_58F4A0(voiceId, pitchWheel);
                    selectCraft_HangarObjs_6482FC[objIdx].velocity.x = selectCraft_HangarObjs_6482FC[objIdx].translate.x
                                                                     - selectCraft_HangarObjs_6482FC[objIdx].prev_translate.x;
                    selectCraft_HangarObjs_6482FC[objIdx].velocity.y = selectCraft_HangarObjs_6482FC[objIdx].translate.y
                                                                     - selectCraft_HangarObjs_6482FC[objIdx].prev_translate.y;
                    selectCraft_HangarObjs_6482FC[objIdx].velocity.z = selectCraft_HangarObjs_6482FC[objIdx].translate.z
                                                                     - selectCraft_HangarObjs_6482FC[objIdx].prev_translate.z;
                    snd_Update3DSource_58A620(
                        &selectCraft_HangarObjs_6482FC[objIdx].audio,
                        &selectCraft_HangarObjs_6482FC[objIdx].translate,
                        &selectCraft_HangarObjs_6482FC[objIdx].velocity,
                        selectCraft_HangarObjs_6482FC[objIdx].audioVolume);
                }
            }
            if ( (objIdx != selectCraft_TieInterObjIdx_6485DC || selectCraft_TieUnlocked_6482F8)
              && (objIdx != selectCraft_KoelschObjIdx_6485E0 || selectCraft_KoelschPresent_648694)
              && (selectCraft_HangarObjs_6482FC[objIdx].flags & 0x800) == 0 )
            {
                selectCraft_AttachToSceneIfVisible_44341D((uint16_t)objIdx);
            }
        }
    }
}
