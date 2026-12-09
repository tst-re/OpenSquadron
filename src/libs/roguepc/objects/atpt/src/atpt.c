/**
 * @file atpt.c
 * @brief atpt.lib translation unit -- the AI-driven AT-PT walker ground entity:
 *        module-state reset + seven-event message dispatcher with a HAL
 *        skeletal-gait state machine (walk / start / stop) + per-step footfall
 *        SFX, a gun-turret aim pipeline, a lead-aim gun-fire callback with a
 *        muzzle-flash pulse, a level-scoped reaction-speech throttle, and an
 *        inline death debris/explosion cascade.
 *
 * Faithful 1:1 port of ATPT.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/atpt_internal.h"

void __cdecl atpt_ResetModuleState_4906C0(void)
{
    atpt_LastReactionTime_64C3AC = 0.0f;
}

int __cdecl atpt_HandleMessage_4906CF(struct message_object *self, uint16_t eventType, void *data)
{
    float *v3;                    // eax
    struct atpt_object_vars *v4;  // ecx
    int TierParam_40108C;         // eax
    int v7;                       // esi
    float sx;                     // [esp+0h] [ebp-D4h]
    float sxa;                    // [esp+0h] [ebp-D4h]
    float sxb;                    // [esp+0h] [ebp-D4h]
    float sx_4;                   // [esp+4h] [ebp-D0h]
    float sx_4a;                  // [esp+4h] [ebp-D0h]
    struct atpt_def *def;       // [esp+4h] [ebp-D0h]
    float sx_4c;                  // [esp+4h] [ebp-D0h]
    float sx_4d;                  // [esp+4h] [ebp-D0h]
    float sx_4e;                  // [esp+4h] [ebp-D0h]
    float sx_4f;                  // [esp+4h] [ebp-D0h]
    float sx_4g;                  // [esp+4h] [ebp-D0h]
    float sx_4h;                  // [esp+4h] [ebp-D0h]
    float sx_4i;                  // [esp+4h] [ebp-D0h]
    float X;                      // [esp+8h] [ebp-CCh]
    float Xa;                     // [esp+8h] [ebp-CCh]
    float Xb;                     // [esp+8h] [ebp-CCh]
    float Xc;                     // [esp+8h] [ebp-CCh]
    float Xd;                     // [esp+8h] [ebp-CCh]
    float Xe;                     // [esp+8h] [ebp-CCh]
    float X_4;                    // [esp+Ch] [ebp-C8h]
    struct worldObjects_game_event *deathFx; // [esp+Ch] [ebp-C8h]
    float X_4b;                   // [esp+Ch] [ebp-C8h]
    float X_4c;                   // [esp+Ch] [ebp-C8h]
    float X_4d;                   // [esp+Ch] [ebp-C8h]
    float X_4e;                   // [esp+Ch] [ebp-C8h]
    float X_4f;                   // [esp+Ch] [ebp-C8h]
    float X_4g;                   // [esp+Ch] [ebp-C8h]
    float X_4h;                   // [esp+Ch] [ebp-C8h]
    float v37;                    // [esp+18h] [ebp-BCh]
    int v38;                      // [esp+1Ch] [ebp-B8h]
    float v39;                    // [esp+20h] [ebp-B4h]
    int v40;                      // [esp+24h] [ebp-B0h]
    float v41;                    // [esp+28h] [ebp-ACh]
    int v42;                      // [esp+2Ch] [ebp-A8h]
    int walkMode;                 // [esp+34h] [ebp-A0h]
    int lifeCycleState;           // [esp+38h] [ebp-9Ch]
    int v45;                      // [esp+3Ch] [ebp-98h]
    struct hob_node *tnodePtr_Guns;    // [esp+54h] [ebp-80h]
    struct hob_node *tnodePtr_Barrels; // [esp+54h] [ebp-80h]
    float v48;                    // [esp+58h] [ebp-7Ch]
    float v49;                    // [esp+5Ch] [ebp-78h]
    float v50;                    // [esp+60h] [ebp-74h]
    math_matrix4x3 *ma;           // [esp+64h] [ebp-70h]
    math_matrix4x3 *m;            // [esp+64h] [ebp-70h]
    math_vec3 rayOrigin;          // [esp+68h] [ebp-6Ch] BYREF
    math_vec3 rayDir;             // [esp+74h] [ebp-60h] BYREF
    void *v55;                    // [esp+80h] [ebp-54h]
    math_vec3 dst;                // [esp+84h] [ebp-50h] BYREF
    int v57;                      // [esp+90h] [ebp-44h]
    int i;                        // [esp+94h] [ebp-40h]
    math_vec3 outUnitDir;         // [esp+98h] [ebp-3Ch] BYREF
    math_vec3 outScaled;          // [esp+A4h] [ebp-30h] BYREF
    float v61;                    // [esp+B0h] [ebp-24h]
    int colorWord;                // [esp+B4h] [ebp-20h] BYREF
    float dt;                     // [esp+B8h] [ebp-1Ch]
    const struct atpt_path_switch_ping *ping; // [esp+4Ch] [ebp-88h]
    struct aiSys_SplineDef *splineDef; // [esp+BCh] [ebp-18h]
    char *name;                   // [esp+C0h] [ebp-14h]
    const struct atpt_init_args *args; // [esp+C4h] [ebp-10h]
    struct atpt_def *v67;       // [esp+C8h] [ebp-Ch]
    float v68;                    // [esp+CCh] [ebp-8h]
    struct atpt_object_vars *atpt; // [esp+D0h] [ebp-4h]

    atpt = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
        case MSG_EVENT_INIT_FLOAT:
            v67 = data;
            args = data;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_ATPT_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FCD48, ATPT_C_5FCD18, 668);
            if ( (self->flagWord & 0x20) != 0 )
            {
                v67 = args->def;
                atpt->def = v67;
                if ( args->kindRec[2] == 3 )
                {
                    v3 = args->position;
                    v4 = atpt;
                    atpt->base.pose.position.x = *v3;
                    v4->base.pose.position.y = v3[1];
                    v4->base.pose.position.z = v3[2];
                    name = args->name;
                }
                else
                {
                    atpt->base.pose.position.x = 0.0f;
                    atpt->base.pose.position.y = 0.0f;
                    atpt->base.pose.position.z = 0.0f;
                    name = (char *)atpt_NoNameSentinel_5FCD78;
                }
            }
            else
            {
                atpt->def = v67;
                atpt->base.pose.position.x = v67->base.base.header.spawnPosition.x;
                atpt->base.pose.position.y = v67->base.base.header.spawnPosition.y;
                atpt->base.pose.position.z = v67->base.base.header.spawnPosition.z;
                name = (char *)v67 + v67->base.pathNameOffset;
            }
            atpt->base.inst = object_LookupAndAllocInstance_4706D7(ATPT_IMP_5FCD7C);
            if ( !atpt->base.inst )
                _assert(ATPT_INST_NEQ_NULL_5FCDB8, ATPT_C_5FCD88, 699);
            atpt->base.inst->header.lodDepths = (float *)atpt_InstanceModuleData_5FCCB0;
            math_SetRotationAxesFromAngles_46F626(
                &atpt->base.pose,
                v67->base.base.header.spawnEulerXYZ.x,
                v67->base.base.header.spawnEulerXYZ.y,
                v67->base.base.header.spawnEulerXYZ.z);
            atpt->base.pose.velocity.z = 0.0f;
            atpt->base.pose.velocity.y = 0.0f;
            atpt->base.pose.velocity.x = 0.0f;
            v68 = 1.0f / atpt->base.inst->header.modelData->alpha;
            atpt->scale = v68 * v67->base.base.header.scaleXYZ.x;
            X_4 = v68 * v67->base.base.header.scaleXYZ.z;
            X = v68 * v67->base.base.header.scaleXYZ.y;
            sx_4 = v68 * v67->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&atpt->base.inst->part0.matrix, sx_4, X, X_4);
            math_RotateMatrixX_5686B0(&atpt->base.inst->part0.matrix, v67->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&atpt->base.inst->part0.matrix, v67->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&atpt->base.inst->part0.matrix, v67->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &atpt->base.inst->part0.matrix,
                atpt->base.pose.position.x,
                atpt->base.pose.position.y,
                atpt->base.pose.position.z);
            self->positionPtr = &atpt->base.pose.position;
            self->target = atpt->base.inst;
            atpt->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            atpt->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[23 - (v67->faction != 1)],
                                    self);
            atpt->tnode_Guns = object_FindPartByName_471C50(&atpt->base.inst->header, ROHR_TRA_5FCDCC, &atpt->tnodePtr_Guns);
            if ( !atpt->tnode_Guns )
                _assert(ATPT_TNODE_GUNS_NEQ_NULL_5FCE08, ATPT_C_5FCDD8, 724);
            atpt->tnode_Barrels = object_FindPartByName_471C50(&atpt->base.inst->header, BARREL_T_5FCE24, &atpt->tnodePtr_Barrels);
            if ( !atpt->tnode_Barrels )
                _assert(ATPT_TNODE_BARRELS_NEQ_NULL_5FCE60, ATPT_C_5FCE30, 726);
            atpt->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[v67->faction != 1 ? 9 : 7],
                                    self);
            if ( v67->hasSecondaryGroup )
                atpt->ctrlMsgIds[4] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[13 - (v67->faction != 1)],
                                        self);
            else
                atpt->ctrlMsgIds[4] = 0xFFFF;
            atpt->scaledBoundRadius = atpt->base.inst->header.modelData->boundingRadius * atpt->scale;
            atpt->turretYaw = 0.0f;
            atpt->turretPitch = 0.0f;
            atpt->cullOutOfRangeCounter = 0;
            Xa = 10.0f * atpt->scale;
            sx_4a = 6.0f * atpt->scale;
            atpt->shadow = shadows_AllocState_48785B(sx_4a, Xa, 10);
            atpt->shadow->fadeHeight = 1.0f;
            atpt->shadow->axialOffset = 0.0f * atpt->scale;
            atpt->shadow->lightSlant = 0.0f;
            atpt->shadow->alphaScale = 0.60000002f;
            aiSys_AttachToCraft_40AC10(&atpt->aiVars, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))atpt_OnInit_491E4F, (int *)(eventType != MSG_EVENT_INIT ? args : 0));
            if ( *name != 45 )
            {
                splineDef = l3d_FindBoxByName_4CBA48(name);
                if ( !splineDef )
                    _assert(SPLINE_NEQ_NULL_5FCEAC, ATPT_C_5FCE7C, 758);
                aiMovement_BeginSplineFollow_403C70(
                    atpt->aiVars,
                    splineDef,
                    atpt->def->base.followParams.moveSpeed,
                    atpt->def->base.followParams.aiSplineParam_c,
                    atpt->def->base.followParams.aiSplineParam_a,
                    atpt->def->base.followParams.aiSplineParam_b,
                    0.0f);
                aiMovement_SetClearModeFlags_4066DC(atpt->aiVars, 23, 0);
            }
            atpt->walkMode = ATPT_ANIM_WALK;
            atpt->walkPeriod = 0.059999999f / atpt->scale;
            atpt->walkPhase = 0.0f;
            atpt->nextFootfallThreshold = atpt_FootfallThresholds_Walk_5FCCE0[0];
            atpt->footfallPatternIdx = 0;
            atpt->animTransitionReq = ATPT_ANIM_TRANS_NONE;
            atpt->AnimationData[0] = animSystem_FindOrLoadAnim_45D183(REB_STUFF_ATPT_WALK_PATH_5FCEBC);
            if ( !atpt->AnimationData[0] )
                _assert(ATPT_ANIMATION_DATA_ANIM_TYPE_WALK_NEQ_NULL_5FCF00, ATPT_C_5FCED0, 773);
            atpt->AnimationData[1] = animSystem_FindOrLoadAnim_45D183(REB_STUFF_ATPT_START_PATH_5FCF2C);
            if ( !atpt->AnimationData[1] )
                _assert(ATPT_ANIMATION_DATA_ANIM_TYPE_START_NEQ_NULL_5FCF74, ATPT_C_5FCF44, 775);
            atpt->AnimationData[2] = animSystem_FindOrLoadAnim_45D183(REB_STUFF_ATPT_STOP_PATH_5FCFA4);
            if ( !atpt->AnimationData[2] )
                _assert(ATPT_ANIMATION_DATA_ANIM_TYPE_STOP_NEQ_NULL_5FCFE8, ATPT_C_5FCFB8, 777);
            atpt->AnimationObjectHandle = hal_CreateSceneAnimTrack_583A70(atpt->base.inst->part0.links[3], atpt->AnimationData[atpt->walkMode]);
            if ( !atpt->AnimationObjectHandle )
                _assert(ATPT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FD044, ATPT_C_5FD014, 779);
            atpt->AnimationHandle = hal_EnableTrackChannel_583C80(atpt->AnimationObjectHandle, 0);
            if ( !atpt->AnimationHandle )
                _assert(ATPT_ANIMATION_HANDLE_NEQ_ZERO_5FD098, ATPT_C_5FD068, 781);
            v45 = rand() & 0x7F;
            atpt->walkPhaseReset = (float)fabs((v45 - 64.0) / 64.0);
            /* Fires on 0 and on NaN (x87 C3 test). */
            if ( !(atpt->def->base.followParams.moveSpeed < 0.0f || atpt->def->base.followParams.moveSpeed > 0.0f) )
                _assert(ATPT_L3DPARAM_SPLINE_SPEED_NEQ_ZERO_5FD0E4, ATPT_C_5FD0B4, 783);
            atpt->walkRate = 1.0f / (atpt->def->base.followParams.moveSpeed * atpt->walkPeriod);
            hal_SetTrackDuration_583F20(atpt->AnimationObjectHandle, atpt->walkRate);
            hal_SetTrackTime_583E90(atpt->AnimationObjectHandle, 0.0f);
            return 1;
        case MSG_EVENT_DESTROY:
            if ( atpt->AnimationData[0] )
            {
                atpt->AnimationData[0] = 0;
                hal_DisableTrackChannel_583CE0(atpt->AnimationHandle);
                hal_FreeAnimationTrack_583C00(atpt->AnimationObjectHandle);
            }
            gsys_free_584960(atpt->shadow);
            deathFx = &atpt->def->base.base.deathFx;
            def = atpt->def;
            TierParam_40108C = ai_GetTierParam_40108C(atpt->aiVars);
            ai_ReleaseLevelObjectSlot_401718(atpt->aiVars, TierParam_40108C <= 0, &def->base.base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&atpt->aiVars);
            object_DisposeInstance_4710E0(&atpt->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(const float *)data;
            X_4b = dt * 4.0f;
            atpt_TickMuzzleFlashPulse_492914(atpt, X_4b);
            lifeCycleState = atpt->lifeCycleState;
            if ( !atpt->lifeCycleState )
            {
                atpt->lifeCycleState = 1;
LABEL_43:
                walkMode = atpt->walkMode;
                if ( atpt->walkMode )
                {
                    if ( walkMode != 1 )
                    {
                        if ( walkMode == 2 )
                        {
                            if ( atpt->walkPhaseReset >= 1.0f )
                            {
                                aiMovement_TickByState_404198(atpt->aiVars, dt);
                                if ( atpt->animTransitionReq )
                                    atpt_ApplyAnimTransition_4929A9(atpt);
                            }
                            else
                            {
                                atpt->walkPhaseReset = dt / atpt->walkRate + atpt->walkPhaseReset;
                                /* NaN keeps walking (x87 C0 test). */
                                if ( !(atpt->walkPhaseReset >= 1.0f) )
                                {
                                    l3d_RaycastSplineNodeList_4CC520(
                                        &atpt->base.pose.position.x,
                                        dt,
                                        atpt->def->base.base.header.objCfg.eventTriggerNodes);
                                    aiMovement_TickByState_404198(atpt->aiVars, dt);
                                    atpt_AdvanceFootfallPhase_49202D(atpt, dt, 0);
                                }
                                else
                                {
                                    atpt->walkPhaseReset = 1.0f;
                                    aiMovement_RequestPathSwitch_40667C(
                                        atpt->aiVars,
                                        atpt->pathSwitchDelay,
                                        atpt->pathSwitchFlagIdx,
                                        atpt->pathSwitchFlagValue,
                                        atpt->pathSwitchCounterIdx,
                                        atpt->pathSwitchCounterThreshold);
                                }
                            }
                        }
                        goto LABEL_60;
                    }
                    l3d_RaycastSplineNodeList_4CC520(
                        &atpt->base.pose.position.x,
                        dt,
                        atpt->def->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(atpt->aiVars, dt);
                    atpt->walkPhaseReset = dt / atpt->walkRate + atpt->walkPhaseReset;
                    if ( atpt->walkPhaseReset >= 1.0f )
                    {
                        atpt->walkPhaseReset = atpt->walkPhaseReset - 1.0f;
                        atpt->animTransitionReq = ATPT_ANIM_TRANS_TO_WALK;
                        atpt_ApplyAnimTransition_4929A9(atpt);
                    }
                }
                else
                {
                    l3d_RaycastSplineNodeList_4CC520(
                        &atpt->base.pose.position.x,
                        dt,
                        atpt->def->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(atpt->aiVars, dt);
                    atpt->walkPhaseReset = dt / atpt->walkRate + atpt->walkPhaseReset;
                    if ( atpt->walkPhaseReset >= 1.0f )
                    {
                        atpt->walkPhaseReset = atpt->walkPhaseReset - 1.0f;
                        if ( atpt->animTransitionReq )
                            atpt_ApplyAnimTransition_4929A9(atpt);
                    }
                }
                atpt_AdvanceFootfallPhase_49202D(atpt, dt, 0);
LABEL_60:
                X_4c = atpt->walkPhaseReset * atpt->walkRate;
                hal_SetTrackTime_583E90(atpt->AnimationObjectHandle, X_4c);
                atpt_TickTargetAcquire_4922BB(atpt, dt);
                atpt_TickTurretAim_4923B1(atpt, dt);
                if ( atpt_TestTargetInCone_49230A(atpt) == 1 )
                    ai_TickBehaviorCallbackByIdx_4029DF(atpt->aiVars, dt, 0, 0);
                goto LABEL_67;
            }
            if ( lifeCycleState == 1 )
                goto LABEL_43;
            if ( lifeCycleState == 2 )
            {
                colorWord = -15707492;
                v61 = atpt->scale * 13.333f;
                raytest_GetWorldBoundingCenter_466142(atpt->base.inst, &dst);
                X_4d = atpt->scaledBoundRadius * 3.0f;
                explosions_SpawnFireBurstSized_4C300B(&dst, X_4d);
                weapons_SpawnDeathLight_4C3C64(&atpt->base.pose.position);
                atpt_PlayDeathSfx_491FDD(&atpt->base.pose);
                sx_4c = 1.2f * v61;
                sx = 0.75f * v61;
                sfxImpact_SpawnShockRingWithFf_47FE00(
                    SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
                    &dst,
                    0,
                    0,
                    sx,
                    sx_4c,
                    1.0f,
                    0.60000002f);
                sx_4d = 1.0f * v61;
                sxa = 0.60000002f * v61;
                sfxImpact_SpawnShockRingWithFf_47FE00(
                    SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_ION,
                    &dst,
                    0,
                    &colorWord,
                    sxa,
                    sx_4d,
                    1.0f,
                    0.60000002f);
                sx_4e = 1.6f * v61;
                sfxJens_SpawnWaterMistEmitter_483197(&atpt->base.pose.position, 0xFFFFu, 1.6f, sx_4e, 1.4f, 1.0f);
                v57 = rand() % 3 + 4;
                for ( i = 0; i < v57; ++i )
                {
                    sxb = atpt->scaledBoundRadius / 2.0f;
                    sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, sxb, 60, 0, 0);
                    outScaled.x = outScaled.x + dst.x;
                    outScaled.y = outScaled.y + dst.y;
                    outScaled.z = outScaled.z + dst.z;
                    sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                    v42 = rand() & 0x7F;
                    v41 = (float)(fabs((v42 - 64.0) / 320.0) + (double)0.2f);
                    v40 = rand() & 0x7F;
                    v39 = (float)(fabs((v40 - 64.0) / 128.0) + (double)1.4f);
                    v38 = rand() & 0x7F;
                    v37 = (float)(fabs((v38 - 64.0) / (double)12.8f) + 12.0);
                    sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v37, v39, v41);
                }
                Xb = 20.0f * atpt->scale;
                sx_4f = 14.400001f * atpt->scale;
                shadows_SpawnStaticDecal_488456(&atpt->base.pose, sx_4f, Xb, 0xCu);
                atpt->lifeCycleState = 3;
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
LABEL_67:
            if ( atpt->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&atpt->base.pose.position) )
            {
                if ( ++atpt->cullOutOfRangeCounter > 20 )
                {
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            else
            {
                atpt->cullOutOfRangeCounter = 0;
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(atpt->aiVars);
            return 1;
        case MSG_EVENT_RENDER:
            v55 = data;
            if ( object_IsVisible_4719A6(*(struct hal_scene_view **)data, (int)(intptr_t)atpt->base.inst, &atpt->base.pose.position, atpt->scaledBoundRadius) )
            {
                if ( atpt->lifeCycleState != 3 )
                {
                    v48 = atpt->base.pose.position.x - atpt->base.pose.axisX.x * atpt->scale * 0.30000001f;
                    v49 = atpt->base.pose.position.y - atpt->scale * 20.0f;
                    v50 = atpt->base.pose.position.z - atpt->base.pose.axisX.z * atpt->scale * 0.30000001f;
                    rayOrigin = *(math_vec3 *)&viewport_States_705000[0].activeCamera->matrix.m[9];
                    rayDir.x = v48 - rayOrigin.x;
                    rayDir.y = v49 - rayOrigin.y;
                    rayDir.z = v50 - rayOrigin.z;
                    if ( !world_RaycastHeightmap_4C9973(&rayOrigin, &rayDir, &camera_QueryHeightAndNormalContext_7064A4, 0) )
                        hal_EvaluateTrackMatrices_583F70(atpt->AnimationObjectHandle);
                    ma = &atpt->tnode_Guns->matrix;
                    tnodePtr_Guns = atpt->tnodePtr_Guns;
                    X_4e = -tnodePtr_Guns->translate.z;
                    Xc = -tnodePtr_Guns->translate.y;
                    sx_4g = -tnodePtr_Guns->translate.x;
                    math_TranslateMatrix_568580(ma, sx_4g, Xc, X_4e);
                    math_RotateMatrixX_5686B0(ma, atpt->turretPitch);
                    math_RotateMatrixY_568790(ma, atpt->turretYaw);
                    math_TranslateMatrix_568580(
                        ma,
                        tnodePtr_Guns->translate.x,
                        tnodePtr_Guns->translate.y,
                        tnodePtr_Guns->translate.z);
                    m = &atpt->tnode_Barrels->matrix;
                    tnodePtr_Barrels = atpt->tnodePtr_Barrels;
                    math_SetIdentity_568550(m);
                    if ( (tnodePtr_Barrels->flags & 1) != 0 )
                    {
                        X_4f = -tnodePtr_Barrels->translate.z;
                        Xd = -tnodePtr_Barrels->translate.y;
                        sx_4h = -tnodePtr_Barrels->translate.x;
                        math_TranslateMatrix_568580(m, sx_4h, Xd, X_4f);
                    }
                    if ( (tnodePtr_Barrels->flags & 2) != 0 )
                        math_ScaleMatrix_5685F0(m, tnodePtr_Barrels->scale.x, tnodePtr_Barrels->scale.y, tnodePtr_Barrels->scale.z);
                    if ( (tnodePtr_Barrels->flags & 4) != 0 )
                        math_RotateMatrixByQuat_5690D0(m, &tnodePtr_Barrels->quat);
                    X_4g = atpt->muzzleFlashScalar * -2.0f;
                    math_TranslateMatrix_568580(m, 0.0f, 0.0f, X_4g);
                    if ( (tnodePtr_Barrels->flags & 8) != 0 && (tnodePtr_Barrels->flags & 1) != 0 )
                    {
                        X_4h = tnodePtr_Barrels->altTranslate.z + tnodePtr_Barrels->translate.z;
                        Xe = tnodePtr_Barrels->altTranslate.y + tnodePtr_Barrels->translate.y;
                        sx_4i = tnodePtr_Barrels->altTranslate.x + tnodePtr_Barrels->translate.x;
                        math_TranslateMatrix_568580(m, sx_4i, Xe, X_4h);
                    }
                    else if ( (tnodePtr_Barrels->flags & 8) == 0 || (tnodePtr_Barrels->flags & 1) != 0 )
                    {
                        if ( (tnodePtr_Barrels->flags & 1) != 0 )
                            math_TranslateMatrix_568580(
                                m,
                                tnodePtr_Barrels->translate.x,
                                tnodePtr_Barrels->translate.y,
                                tnodePtr_Barrels->translate.z);
                    }
                    else
                    {
                        math_TranslateMatrix_568580(
                            m,
                            tnodePtr_Barrels->altTranslate.x,
                            tnodePtr_Barrels->altTranslate.y,
                            tnodePtr_Barrels->altTranslate.z);
                    }
                }
                math_BuildMatrix4x3FromPose_46F260(&atpt->base.inst->part0.matrix, &atpt->base.pose, atpt->scale);
                object_QueueIfVisible_4715B2(*(struct hal_scene_view **)v55, &atpt->base.inst->header, &atpt->base.pose.position, atpt->scaledBoundRadius);
            }
            else
            {
                object_ReleasePoolSlot_471C01(&atpt->base.inst->header);
                math_BuildMatrix4x3FromPose_46F260(&atpt->base.inst->part0.matrix, &atpt->base.pose, atpt->scale);
            }
            if ( atpt->shadow )
                shadows_TickAndProject_487B58(
                    ((struct hal_scene_node ***)v55)[2],
                    ((struct hal_scene_view **)v55)[0],
                    &atpt->base.pose,
                    atpt->shadow);
            return 1;
        case MSG_EVENT_HIT:
            if ( ai_GetTierParam_40108C(atpt->aiVars) > 0 )
            {
                /* Damage (+0x06) and sender (+0x02) are zero-extended u16 reads. */
                const struct damage_event *hit = data;

                sfxJens_SpawnProjectileImpactByType_485A4A(data);
                atpt_PlayHitSfx_492005(&atpt->base.pose);
                if ( ai_SubtractTierParam_4010BD(atpt->aiVars, hit->damageAmount) > 0 )
                {
                    if ( hit->senderTargetMsgId != 0xFFFF && !ai_GetFaction_4019AF(atpt->aiVars) )
                    {
                        v7 = hit->senderTargetMsgId;
                        if ( v7 == world_GetPlayerCraftMsgId_4D9D7D(0)
                          && !(atpt_LastReactionTime_64C3AC >= game_ElapsedSeconds_704268) )
                        {
                            /* NaN timestamp lets the reaction play (x87 C0 test). */
                            atpt_LastReactionTime_64C3AC = game_ElapsedSeconds_704268 + 20.0f;
                            if ( game_levelId_704264 == GAME_LV_FEST )
                                speech_PlayConditional_48B44B((rand() & 1) != 0 ? CUE_FEST_REACTION_496 : CUE_CHECK_YOUR_FIRE_535,
                                                              115, 0.0f, 0);
                            else
                                speech_PlayConditional_48B44B(CUE_CHECK_YOUR_FIRE_535, 115, 0.0f, 0);
                        }
                    }
                }
                else
                {
                    atpt->lifeCycleState = 2;
                    message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[0], self);
                    message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[1], self);
                    message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[3], self);
                    if ( atpt->ctrlMsgIds[4] != 0xFFFF )
                        message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[4], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        atpt->def->base.base.deathFx.flagId,
                        atpt->def->base.base.deathFx.flagValue,
                        atpt->def->base.base.deathFx.counterAId,
                        atpt->def->base.base.deathFx.counterADelta,
                        atpt->def->base.base.deathFx.counterBId,
                        atpt->def->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(atpt->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                }
            }
            /* The projectile is destroyed on every path; 0xFFFF means none. */
            if ( ((const struct damage_event *)data)->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(((const struct damage_event *)data)->projectileMsgId);
            return 1;
        case (MSG_EVENT_HIT | MSG_EVENT_DESTROY):
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_COMMAND:
            ping = data;
            switch ( (int8_t)ping->tag )
            {
                case 1:
                    atpt->pathSwitchFlagIdx = ping->flagIdx;
                    atpt->pathSwitchFlagValue = ping->flagValue;
                    atpt->pathSwitchCounterIdx = ping->counterIdx;
                    atpt->pathSwitchCounterThreshold = ping->counterThreshold;
                    atpt->pathSwitchDelay = ping->value;
                    atpt->animTransitionReq = ATPT_ANIM_TRANS_TO_STOP;
                    break;
                case 2:
                    /* Fires on 0 and on NaN (x87 C3 test). */
                    if ( !(ping->value < 0.0f || ping->value > 0.0f) )
                        _assert(EV_KIND_SPEED_NOW_NEQ_ZERO_5FD138, ATPT_C_5FD108, 1150);
                    atpt->walkRate = 1.0f / (ping->value * atpt->walkPeriod);
                    hal_SetTrackDuration_583F20(atpt->AnimationObjectHandle, atpt->walkRate);
                    break;
                case 3:
                    atpt->animTransitionReq = ATPT_ANIM_TRANS_TO_START;
                    break;
                case 8:
                    if ( ai_GetTierParam_40108C(atpt->aiVars) > 0 )
                    {
                        message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[1], self);
                        atpt->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (((const struct atpt_set_faction_ping *)data)->faction != 1)], self);
                        message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[3], self);
                        atpt->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[((const struct atpt_set_faction_ping *)data)->faction != 1 ? 9 : 7], self);
                        if ( atpt->ctrlMsgIds[4] != 0xFFFF )
                        {
                            message_RemoveFromGroup_46D679(atpt->ctrlMsgIds[4], self);
                            if ( atpt->def->hasSecondaryGroup )
                                atpt->ctrlMsgIds[4] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (((const struct atpt_set_faction_ping *)data)->faction != 1)], self);
                        }
                        ai_SetFaction_401954(atpt->aiVars, ((const struct atpt_set_faction_ping *)data)->faction);
                    }
                    break;
                default:
                    return 1;
            }
            return 1;
        default:
            return 1;
    }
}

void __cdecl atpt_OnInit_491E4F(struct message_object *self)
{
    struct atpt_def *definition;   // [esp+0h] [ebp-8h]
    struct atpt_object_vars *vars;   // [esp+4h] [ebp-4h]

    vars = self->vars;
    if ( ai_LoadOrCacheTierParam_401000(vars->aiVars, &vars->def->base.base.hitPoints, &vars->def->base.base.header) <= 0 )
    {
        vars->lifeCycleState = 3;
    }
    else
    {
        definition = vars->def;
        vars->lifeCycleState = 0;
        vars->muzzleFlashPhase = 1.0f;
        vars->muzzleFlashScalar = 0.0f;
        vars->field6E = 0;
        vars->TrackingSpeed = (&vars->def->cones.trackingSpeed)[game_DifficultyIndex_705508];
        vars->TrackingSpeed = vars->TrackingSpeed * 10.0f;
        /* Fires on <= 0 and on NaN (x87 C0|C3 test). */
        if ( !(vars->TrackingSpeed > 0.0f) )
            _assert(ATPT_TRACKING_SPEED_GT_ZERO_5FD184, ATPT_C_5FD154, 212);
        ai_BeginTargetSearch_4019BE(
            vars->aiVars,
            (&vars->def->cones.angleDegPrim)[game_DifficultyIndex_705508],
            (&vars->def->cones.rangePrim)[game_DifficultyIndex_705508],
            (&vars->def->cones.angleDegSec)[game_DifficultyIndex_705508],
            (&vars->def->cones.rangeSec)[game_DifficultyIndex_705508]);
        ai_RegisterBehaviorCallback_402761(
            vars->aiVars,
            definition->fireCallback.intervalBase,
            definition->fireCallback.intervalAfterTrigger,
            definition->fireCallback.maxCounter,
            definition->fireCallback.intervalJitterScale,
            atpt_FireGunCallback_4921A5,
            0,
            10.0f,
            15.0f,
            0.0f);
        ai_SetFaction_401954(vars->aiVars, vars->def->faction);
    }
}

void __cdecl atpt_PlayDeathSfx_491FDD(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.69999999f, 0, 33, 0x7Du, 0x50u);
}

void __cdecl atpt_PlayHitSfx_492005(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.5f, 0, 42, 0x7Du, 0x50u);
}

void __cdecl atpt_AdvanceFootfallPhase_49202D(struct atpt_object_vars *self, float dt, uint8_t suppressSfx)
{
    int walkMode;         // [esp+0h] [ebp-Ch]
    const uint8_t *v5;    // [esp+4h] [ebp-8h]
    const float *v6;      // [esp+8h] [ebp-4h]

    walkMode = self->walkMode;
    if ( self->walkMode )
    {
        if ( walkMode == 1 )
        {
            v6 = atpt_FootfallThresholds_Start_5FCCF8;
            v5 = atpt_FootfallPattern_Start_5FCD08;
        }
        else
        {
            if ( walkMode != 2 )
                return;
            v6 = atpt_FootfallThresholds_Stop_5FCD10;
            v5 = atpt_FootfallPattern_Stop_64C3B0;
        }
    }
    else
    {
        v6 = atpt_FootfallThresholds_Walk_5FCCE0;
        v5 = atpt_FootfallPattern_Walk_5FCCF4;
    }
    self->walkPhase = dt / self->walkRate + self->walkPhase;
    /* NaN takes the footfall branch (x87 C0|C3 test). */
    if ( !(self->walkPhase > 1.0f) )
    {
        if ( !suppressSfx && self->walkPhase >= self->nextFootfallThreshold )
        {
            if ( v5[self->footfallPatternIdx++] )
                atpt_PlayFootfallHeavy_49217D(&self->base.pose);
            else
                atpt_PlayFootfallLight_492155(&self->base.pose);
            self->nextFootfallThreshold = v6[self->footfallPatternIdx];
        }
    }
    else
    {
        self->walkPhase = self->walkPhaseReset;
        self->footfallPatternIdx = 0;
        self->nextFootfallThreshold = v6[self->footfallPatternIdx];
    }
}

void __cdecl atpt_PlayFootfallLight_492155(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 12.0f, 0.30000001f, 0, 98, 0x78u, 0x28u);
}

void __cdecl atpt_PlayFootfallHeavy_49217D(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 12.0f, 0.30000001f, 0, 99, 0x78u, 0x28u);
}

int __cdecl atpt_FireGunCallback_4921A5(struct message_object *self, int itemIdx)
{
    uint16_t a1;                       // [esp+0h] [ebp-58h]
    struct weapons_ProjectileCommand ping; // [esp+4h] [ebp-54h] BYREF
    math_pose dst;            // [esp+24h] [ebp-34h] BYREF
    struct atpt_object_vars *vars;     // [esp+54h] [ebp-4h]

    vars = self->vars;
    object_GetAnchorTransform_471F3F(vars->base.inst, atpt_GunAnchorName_5FD1A0, itemIdx, &dst.position, 0, 0);
    if ( !itemIdx )
    {
        ai_SetCallbackSubTimerByIdx_402AE9(vars->aiVars, 0.06666667f, 0);
        vars->muzzleFlashPhase = 0.0f;
    }
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &dst.position, 0, 0) == 1 )
    {
        ping.command = 0;
        ping.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(vars->aiVars);
        ping.lockParam0C = 5.0f;
        ping.lockParam10 = vars->def->projectileLockCone[game_DifficultyIndex_705508];
        a1 = ai_FireProjectile_402A26(
               vars->aiVars,
               WPN_TYPE_LASER_VARIANT_4,
               &dst,
               (math_vec3 *)&atpt_ProjectileSpawnScale_5FCCD0,
               1u,
               10.0f,
               -1.0f);
        message_PingTarget_46D80A(a1, MSG_EVENT_PROJECTILE_COMMAND, &ping);
        snd_PlayOneShot3D_58A6E3(
            0,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            20.0f,
            0.40000001f,
            0,
            13,
            0x78u,
            0x28u);
    }
    return 0;
}

void __cdecl atpt_TickTargetAcquire_4922BB(struct atpt_object_vars *self, float dt)
{
    if ( ai_PickTargetFromCategories_401A6A(
             self->aiVars,
             self->def->primaryTargetCategory,
             self->def->secondaryTargetCategory,
             dt) )
    {
        self->lifeCycleState = 1;
    }
}

char __cdecl atpt_TestTargetInCone_49230A(struct atpt_object_vars *self)
{
    math_matrix4x3 m;     // [esp+8h] [ebp-64h] BYREF
    math_vec3 v3[4];      // [esp+38h] [ebp-34h] BYREF
    char v4;              // [esp+68h] [ebp-4h]

    v4 = 0;
    if ( ai_HasValidTarget_40217A(self->aiVars) == 1 )
    {
        memcpy(v3, self, sizeof(v3));
        math_SetRotationMatrixX_568740(&m, self->turretPitch);
        math_RotateMatrixY_568790(&m, self->turretYaw);
        math_TransformPoint_568950(&m, &v3[1], &self->base.pose.axisX);
        math_TransformPoint_568950(&m, &v3[2], &self->base.pose.axisY);
        if ( ai_TargetInSecondaryCone_402230(self->aiVars) == 1 )
            v4 = 1;
        memcpy(self, v3, 0x30u);
    }
    return v4;
}

void __cdecl atpt_TickTurretAim_4923B1(struct atpt_object_vars *self, float dt)
{
    double v2;             // st7
    double v3;             // st7
    double v4;             // st7
    double v5;             // st7
    float x;               // [esp+0h] [ebp-144h]
    float xa;              // [esp+0h] [ebp-144h]
    float xb;              // [esp+0h] [ebp-144h]
    float xc;              // [esp+0h] [ebp-144h]
    math_vec3 a1;          // [esp+4h] [ebp-140h] BYREF
    math_quat v11;         // [esp+10h] [ebp-134h] BYREF
    math_matrix4x3 m;      // [esp+20h] [ebp-124h] BYREF
    math_vec3 v13;         // [esp+50h] [ebp-F4h] BYREF
    math_vec3 a2;          // [esp+5Ch] [ebp-E8h] BYREF
    float v15;             // [esp+68h] [ebp-DCh]
    math_vec3 axis;        // [esp+6Ch] [ebp-D8h] BYREF
    math_quat q;           // [esp+78h] [ebp-CCh] BYREF
    math_matrix4x3 matrix; // [esp+88h] [ebp-BCh] BYREF
    math_vec3 a3;          // [esp+B8h] [ebp-8Ch] BYREF
    math_vec3 dst;         // [esp+C4h] [ebp-80h] BYREF
    math_matrix4x3 result; // [esp+D0h] [ebp-74h] BYREF
    math_pose *targetXform; // [esp+100h] [ebp-44h]
    math_vec3 v23[4];      // [esp+104h] [ebp-40h] BYREF
    math_vec3 src;         // [esp+134h] [ebp-10h] BYREF
    float degrees;         // [esp+140h] [ebp-4h]

    if ( ai_HasValidTarget_40217A(self->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(self->aiVars) == 1 )
    {
        targetXform = (math_pose *)ai_GetTargetGroupPosition_402549(self->aiVars, (math_pose *)v23);
        ai_ComputeLeadAimPoint_4037D7(&self->base.pose.position, targetXform, 10.0f, &src);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &self->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&result, &matrix);
        math_TransformPoint_568950(&result, &src, &dst);
        dst.x = -0.033911999f * self->scale + dst.x;
        dst.y = 13.6147f * self->scale + dst.y;
        dst.z = -6.7080898f * self->scale + dst.z;
        math_Vec3NormalizeTo_568AC0(&a3, &dst);
        math_SetRotationMatrixX_568740(&matrix, self->turretPitch);
        math_RotateMatrixY_568790(&matrix, self->turretYaw);
        math_TransformPoint_568950(&matrix, &atpt_ForwardAxisZ_5FCCC0, &dst);
        x = (float)math_Vec3Dot_568B00(&dst, &a3);
        v2 = math_Acos_568110(x) * 57.29578f;
        degrees = (float)v2;
        if ( v2 > 0.001f )
        {
            /* NaN clamps (x87 C0 test). */
            if ( !(self->TrackingSpeed * dt >= degrees) )
                degrees = self->TrackingSpeed * dt;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0f;
            axis.z = a3.z;
            v3 = atpt_SignedAngleXz_49280C(&atpt_ForwardAxisZ_5FCCC0, &axis);
            degrees = (float)v3;
            xa = (float)-v3;
            math_SetRotationMatrixY_568820(&matrix, xa);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0f;
            self->turretYaw = degrees;
            self->turretPitch = (float)atpt_SignedAngleByYSign_4928B1(&atpt_ForwardAxisZ_5FCCC0, &axis);
            /* A NaN angle skips the +25 clamp and takes the -25 clamp
             * (x87 C0|C3 test, then C0 test). */
            if ( !(self->turretYaw > 25.0f) )
            {
                if ( !(self->turretYaw >= -25.0f) )
                    self->turretYaw = -25.0f;
            }
            else
            {
                self->turretYaw = 25.0f;
            }
            if ( !(self->turretPitch > 25.0f) )
            {
                if ( !(self->turretPitch >= -25.0f) )
                    self->turretPitch = -25.0f;
            }
            else
            {
                self->turretPitch = 25.0f;
            }
        }
    }
    else
    {
        math_SetRotationMatrixX_568740(&m, self->turretPitch);
        math_RotateMatrixY_568790(&m, self->turretYaw);
        math_TransformPoint_568950(&m, &atpt_ForwardAxisZ_5FCCC0, &a2);
        xb = (float)math_Vec3Dot_568B00(&atpt_ForwardAxisZ_5FCCC0, &a2);
        v4 = math_Acos_568110(xb) * 57.29578f;
        v15 = (float)v4;
        if ( v4 > 0.001f )
        {
            /* NaN clamps (x87 C0 test). */
            if ( !(dt * 30.0f * self->TrackingSpeed >= v15) )
                v15 = dt * 30.0f * self->TrackingSpeed;
            math_Vec3Cross_568B20(&a1, &a2, &atpt_ForwardAxisZ_5FCCC0);
            math_Vec3Normalize_568A80(&a1);
            math_QuatFromUnitAxisAngle_568CE0(&v11, &a1, v15);
            math_QuatRotateVector_568D90(&v11, &a2, &v13);
            a1.x = v13.x;
            a1.y = 0.0f;
            a1.z = v13.z;
            v5 = atpt_SignedAngleXz_49280C(&atpt_ForwardAxisZ_5FCCC0, &a1);
            v15 = (float)v5;
            xc = (float)-v5;
            math_SetRotationMatrixY_568820(&m, xc);
            math_TransformPoint_568950(&m, &v13, &a1);
            a1.x = 0.0f;
            self->turretYaw = v15;
            self->turretPitch = (float)atpt_SignedAngleByYSign_4928B1(&atpt_ForwardAxisZ_5FCCC0, &a1);
        }
    }
}

double __cdecl atpt_SignedAngleXz_49280C(const math_vec3 *a, const math_vec3 *b)
{
    float v3;       // [esp+0h] [ebp-30h]
    float v4;       // [esp+4h] [ebp-2Ch]
    math_vec3 a3;   // [esp+8h] [ebp-28h] BYREF
    math_vec3 a2;   // [esp+14h] [ebp-1Ch] BYREF
    math_vec3 a1;   // [esp+20h] [ebp-10h] BYREF
    float x;        // [esp+2Ch] [ebp-4h]

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    x = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(x) * 57.29578f);
    a2 = *a;
    a2.y = 0.0f;
    a3 = *b;
    a3.y = 0.0f;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    /* NaN negates (x87 C0 test). */
    if ( !(a1.y >= 0.0f) )
        return -x;
    else
        return x;
}

double __cdecl atpt_SignedAngleByYSign_4928B1(const math_vec3 *a, const math_vec3 *b)
{
    float v3;       // [esp+0h] [ebp-Ch]
    float v4;       // [esp+4h] [ebp-8h]
    float xa;       // [esp+8h] [ebp-4h]
    float x;        // [esp+8h] [ebp-4h]

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if ( b->y > 0.0f )
        return -x;
    else
        return x;
}

void __cdecl atpt_TickMuzzleFlashPulse_492914(struct atpt_object_vars *self, float dt)
{
    double v2;   // st7

    /* NaN phases enter both outer branches (x87 C0, then C0|C3 tests). */
    if ( !(self->muzzleFlashPhase >= 1.0f) )
    {
        self->muzzleFlashPhase = self->muzzleFlashPhase + dt;
        if ( !(self->muzzleFlashPhase > 1.0f) )
        {
            if ( self->muzzleFlashPhase >= 0.2f )
                v2 = 1.0f - (self->muzzleFlashPhase - 0.2f) * 1.25f;
            else
                v2 = self->muzzleFlashPhase * 5.0f;
            self->muzzleFlashScalar = (float)v2;
        }
        else
        {
            self->muzzleFlashPhase = 1.0f;
            self->muzzleFlashScalar = 0.0f;
        }
    }
}

void __cdecl atpt_ApplyAnimTransition_4929A9(struct atpt_object_vars *self)
{
    uint8_t result;

    hal_DisableTrackChannel_583CE0(self->AnimationHandle);
    hal_FreeAnimationTrack_583C00(self->AnimationObjectHandle);
    result = self->animTransitionReq;
    switch ( result )
    {
        case ATPT_ANIM_TRANS_TO_STOP:
            self->walkMode = ATPT_ANIM_STOP;
            self->walkRate = 1.0f / (self->walkRate * self->walkPeriod);
            self->walkPeriod = 0.14399999f / self->scale;
            break;
        case ATPT_ANIM_TRANS_TO_START:
            self->walkPhaseReset = 0.0f;
            self->walkMode = ATPT_ANIM_START;
            self->walkRate = 1.0f / (self->walkRate * self->walkPeriod);
            self->walkPeriod = 0.074999996f / self->scale;
            break;
        case ATPT_ANIM_TRANS_TO_WALK:
            self->walkMode = ATPT_ANIM_WALK;
            self->walkRate = 1.0f / (self->walkRate * self->walkPeriod);
            self->walkPeriod = 0.059999999f / self->scale;
            break;
        default:
            return;
    }
    self->walkRate = 1.0f / (self->walkRate * self->walkPeriod);
    self->AnimationObjectHandle = hal_CreateSceneAnimTrack_583A70(self->base.inst->part0.links[3], self->AnimationData[self->walkMode]);
    if ( !self->AnimationObjectHandle )
        _assert(ATPT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FD1D4, ATPT_C_5FD1A4, 632);
    self->AnimationHandle = hal_EnableTrackChannel_583C80(self->AnimationObjectHandle, 0);
    if ( !self->AnimationHandle )
        _assert(ATPT_ANIMATION_HANDLE_NEQ_ZERO_5FD228, ATPT_C_5FD1F8, 634);
    hal_SetTrackDuration_583F20(self->AnimationObjectHandle, self->walkRate);
    atpt_AdvanceFootfallPhase_49202D(self, 10.0f, 1u);
    self->animTransitionReq = ATPT_ANIM_TRANS_NONE;
}
