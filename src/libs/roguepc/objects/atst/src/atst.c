/**
 * @file atst.c
 * @brief atst.lib translation unit -- the AI-driven Imperial AT-ST walker
 *        ground entity: six-event message dispatcher with a HAL skeletal-gait
 *        state machine (walk / start / stop) + per-leg footstep SFX, a head +
 *        chin turret aim pipeline, a chin-blaster fire callback with muzzle
 *        flash + charge-loop audio, and the death debris/explosion cascade
 *        with a live->destroyed model swap.
 *
 * Faithful 1:1 port of ATST.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/atst_internal.h"

int __cdecl atst_HandleMessage_492BC0(struct message_object *self, uint16_t eventType, void *data)
{
    uint32_t flagWord;            // dx
    float *v4;                    // eax
    struct atst_object_vars *v5;  // ecx
    uint16_t followerMsgId;                  // ax
    struct shadows_state *shadow;     // eax
    void *animWalk;            // eax
    void *animStart;                     // eax
    void *animStop;                    // eax
    uint32_t animObjHandle;                 // eax
    uint32_t animHandle;                 // eax
    double walkPhaseInit;                   // st7
    int hpRemaining;         // eax
    float sx;                     // [esp+0h] [ebp-108h]
    float sxa;                    // [esp+0h] [ebp-108h]
    struct atst_def *sxb;       // [esp+0h] [ebp-108h]
    float sxc;                    // [esp+0h] [ebp-108h]
    float sxd;                    // [esp+0h] [ebp-108h]
    float X;                      // [esp+4h] [ebp-104h]
    float Xa;                     // [esp+4h] [ebp-104h]
    float Xb;                     // [esp+4h] [ebp-104h]
    float Xc;                     // [esp+4h] [ebp-104h]
    float X_4;                    // [esp+8h] [ebp-100h]
    struct worldObjects_game_event *deathFx; // [esp+8h] [ebp-100h]
    float X_4b;                   // [esp+8h] [ebp-100h]
    float X_4c;                   // [esp+8h] [ebp-100h]
    float X_4d;                   // [esp+8h] [ebp-100h]
    float X_4e;                   // [esp+8h] [ebp-100h]
    float X_4f;                   // [esp+8h] [ebp-100h]
    float X_4g;                   // [esp+8h] [ebp-100h]
    float impactScaleSel;                    // [esp+10h] [ebp-F8h]
    int walkMode;                 // [esp+14h] [ebp-F4h]
    uint8_t lifeCycleState;       // [esp+18h] [ebp-F0h]
    int randBits;                      // [esp+1Ch] [ebp-ECh]
    const char *modelName;                    // [esp+20h] [ebp-E8h]
    math_vec3 origin;             // [esp+34h] [ebp-D4h] BYREF
    float impactScale = 0.0f;        // [esp+40h] [ebp-C8h]
    const struct atst_path_switch_ping *ping;
    const struct atst_set_faction_ping *factionPing;
    struct damage_event *hit;     // [esp+44h] [ebp-C4h]
    struct hob_node *hobNode; // [esp+48h] [ebp-C0h]
    float probeX;                    // [esp+4Ch] [ebp-BCh]
    float probeY;                    // [esp+50h] [ebp-B8h]
    float probeZ;                    // [esp+54h] [ebp-B4h]
    math_matrix4x3 *m;            // [esp+58h] [ebp-B0h]
    math_matrix4x3 b;             // [esp+5Ch] [ebp-ACh] BYREF
    math_matrix4x3 a;             // [esp+8Ch] [ebp-7Ch] BYREF
    math_vec3 rayOrigin;          // [esp+BCh] [ebp-4Ch] BYREF
    math_vec3 rayDir;             // [esp+C8h] [ebp-40h] BYREF
    struct view_render_context *renderCtx; // [esp+D4h] [ebp-34h]
    float dt;                     // [esp+D8h] [ebp-30h]
    struct aiSys_SplineDef *splineDef; // [esp+DCh] [ebp-2Ch]
    math_vec3 localOffset;        // [esp+E0h] [ebp-28h] BYREF
    char *pathName;                    // [esp+ECh] [ebp-1Ch]
    const struct atst_init_args *args; // [esp+F0h] [ebp-18h]
    struct atst_def *def;       // [esp+F4h] [ebp-14h]
    int hitPoints;                      // [esp+F8h] [ebp-10h]
    const char *name;                   // [esp+FCh] [ebp-Ch]
    float invModelAlpha;                    // [esp+100h] [ebp-8h]
    struct atst_object_vars *vars; // [esp+104h] [ebp-4h]

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
        case MSG_EVENT_INIT_FLOAT:
            def = data;
            args = data;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_ATST_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FD2E4, ATST_C_5FD2B4, 790);
            flagWord = self->flagWord;
            /* Bit 0x0100 of the 16-bit flag word: not auto-lock targetable. */
            flagWord |= 0x0100u;
            self->flagWord = (uint16_t)flagWord;
            if ( (self->flagWord & 0x20) != 0 )
            {
                def = args->def;
                vars->l3dParam = def;
                if ( args->kindRec[2] == 3 )
                {
                    v4 = args->position;
                    v5 = vars;
                    vars->base.pose.position.x = *v4;
                    v5->base.pose.position.y = v4[1];
                    v5->base.pose.position.z = v4[2];
                    pathName = args->name;
                }
                else
                {
                    vars->base.pose.position.x = 0.0;
                    vars->base.pose.position.y = 0.0;
                    vars->base.pose.position.z = 0.0;
                    pathName = (char *)asc_5FD314;
                }
            }
            else
            {
                vars->l3dParam = def;
                vars->base.pose.position.x = def->base.base.header.spawnPosition.x;
                vars->base.pose.position.y = def->base.base.header.spawnPosition.y;
                vars->base.pose.position.z = def->base.base.header.spawnPosition.z;
                pathName = (char *)def + def->base.pathNameOffset;
            }
            hitPoints = (int)(&vars->l3dParam->base.base.hitPoints)[game_DifficultyIndex_705508];
            if ( hitPoints <= 0 )
                modelName = ATSTDEST_5FD320;
            else
                modelName = ATST_5FD318;
            name = modelName;
            vars->base.inst = object_LookupAndAllocInstance_4706D7(modelName);
            if ( !vars->base.inst )
                _assert(ATST_INST_NEQ_NULL_5FD35C, ATST_C_5FD32C, 825);
            vars->base.inst->header.lodDepths = (float *)&atst_ModuleProps_5FD248;
            math_SetRotationAxesFromAngles_46F626(
                &vars->base.pose,
                def->base.base.header.spawnEulerXYZ.x,
                def->base.base.header.spawnEulerXYZ.y,
                def->base.base.header.spawnEulerXYZ.z);
            vars->base.pose.velocity.z = 0.0;
            vars->base.pose.velocity.y = 0.0;
            vars->base.pose.velocity.x = 0.0;
            invModelAlpha = (float)(1.0 / vars->base.inst->header.modelData->alpha);
            vars->scale = invModelAlpha * def->base.base.header.scaleXYZ.x;
            vars->chinPitch = vars->scale / 0.25f * -0.520477f;
            X_4 = invModelAlpha * def->base.base.header.scaleXYZ.z;
            X = invModelAlpha * def->base.base.header.scaleXYZ.y;
            sx = invModelAlpha * def->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&vars->base.inst->part0.matrix, sx, X, X_4);
            math_RotateMatrixX_5686B0(&vars->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&vars->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&vars->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &vars->base.inst->part0.matrix,
                vars->base.pose.position.x,
                vars->base.pose.position.y,
                vars->base.pose.position.z);
            self->positionPtr = &vars->base.pose.position;
            self->target = vars->base.inst;
            if ( hitPoints <= 0 )
            {
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                vars->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
                vars->followerObjId = 0xFFFF;
            }
            else
            {
                vars->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
                vars->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[23 - (def->faction != 1)],
                                        self);
                vars->tnode_Body = object_FindPartByName_471C50(&vars->base.inst->header, ATST_HED_5FD370, &vars->tnodePtr_Body);
                if ( !vars->tnode_Body )
                    _assert(ATST_TNODE_BODY_NEQ_NULL_5FD3AC, ATST_C_5FD37C, 853);
                vars->tnode_Guns = object_FindPartByName_471C50(&vars->base.inst->header, ATST_CHN_5FD3C8, &vars->tnodePtr_Guns);
                if ( !vars->tnode_Guns )
                    _assert(ATST_TNODE_GUNS_NEQ_NULL_5FD404, ATST_C_5FD3D4, 855);
                vars->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[def->faction != 1 ? 9 : 7],
                                        self);
                if ( def->hasSecondaryGroup )
                    vars->ctrlMsgIds[4] = message_AddToGroupSorted_46D459(
                                            message_GroupIds_7071A0[13 - (def->faction != 1)],
                                            self);
                else
                    vars->ctrlMsgIds[4] = 0xFFFF;
                localOffset.x = (float)(0.0 * vars->scale);
                localOffset.y = -1.8f * vars->scale;
                localOffset.z = (float)(0.0 * vars->scale);
                followerMsgId = message_AttachFollowerOffset_46EB57(self->Id, &localOffset);
                vars->followerObjId = followerMsgId;
            }
            vars->scaledBoundRadius = vars->base.inst->header.modelData->boundingRadius * vars->scale;
            vars->turretYaw = 0.0;
            vars->turretPitch = 0.0;
            vars->cullOutOfRangeCounter = 0;
            vars->audioEnabled = 0;
            Xa = 0.9f * vars->scale;
            sxa = 0.7f * vars->scale;
            shadow = shadows_AllocState_48785B(sxa, Xa, 10);
            vars->shadow = shadow;
            vars->shadow->fadeHeight = 1.0;
            vars->shadow->axialOffset = -0.65f * vars->scale;
            vars->shadow->lightSlant = 0.0;
            vars->shadow->alphaScale = 0.60000002f;
            aiSys_AttachToCraft_40AC10(
                &vars->aiVars,
                0,
                self,
                (aiSys_attach_init_fn)atst_OnInit_494365,
                eventType != MSG_EVENT_INIT ? (int *)args : 0);
            if ( hitPoints <= 0 )
            {
                vars->AnimationData[2] = 0;
                vars->AnimationData[1] = 0;
                vars->AnimationData[0] = 0;
            }
            else
            {
                if ( *pathName != '-' )
                {
                    splineDef = l3d_FindBoxByName_4CBA48(pathName);
                    if ( !splineDef )
                        _assert(SPLINE_NEQ_NULL_5FD450, ATST_C_5FD420, 903);
                    aiMovement_BeginSplineFollow_403C70(
                        vars->aiVars,
                        splineDef,
                        vars->l3dParam->base.followParams.moveSpeed,
                        vars->l3dParam->base.followParams.aiSplineParam_c,
                        vars->l3dParam->base.followParams.aiSplineParam_a,
                        vars->l3dParam->base.followParams.aiSplineParam_b,
                        0.0f);
                    aiMovement_SetClearModeFlags_4066DC(vars->aiVars, 7, 0);
                }
                vars->walkMode = ATST_ANIM_WALK;
                vars->walkPhaseReset = (float)(0.5 / vars->scale);
                vars->footStepPhase = 0.0;
                vars->footStepThreshold = atst_ModuleProps_5FD248.walkRamps[0];
                vars->legStepIdx = 0;
                vars->animTransitionReq = ATST_ANIM_TRANS_NONE;
                animWalk = animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_WALK_PATH_5FD460);
                vars->AnimationData[0] = animWalk;
                if ( !vars->AnimationData[0] )
                    _assert(ATST_ANIMATIONDATA_ANIM_TYPE_WALK_NEQ_NULL_5FD4A4, ATST_C_5FD474, 918);
                animStart = animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_START_PATH_5FD4D0);
                vars->AnimationData[1] = animStart;
                if ( !vars->AnimationData[1] )
                    _assert(ATST_ANIMATIONDATA_ANIM_TYPE_START__NEQ_NULL_5FD518, ATST_C_5FD4E8, 920);
                animStop = animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_STOP_PATH_5FD548);
                vars->AnimationData[2] = animStop;
                if ( !vars->AnimationData[2] )
                    _assert(ATST_ANIMATIONDATA_ANIM_TYPE_STOP_NEQ_NULL_5FD58C, ATST_C_5FD55C, 922);
                animObjHandle = hal_CreateSceneAnimTrack_583A70(vars->base.inst->part0.links[3], vars->AnimationData[vars->walkMode]);
                vars->AnimationObjectHandle = animObjHandle;
                if ( !vars->AnimationObjectHandle )
                    _assert(ATST_ANIMATIONOBJECTHANDLE_NEQ_ZERO_5FD5E8, ATST_C_5FD5B8, 924);
                animHandle = hal_EnableTrackChannel_583C80(vars->AnimationObjectHandle, 0);
                vars->AnimationHandle = animHandle;
                if ( !vars->AnimationHandle )
                    _assert(ATST_ANIMATIONHANDLE_NEQ_ZERO_5FD63C, ATST_C_5FD60C, 926);
                randBits = rand() & 0x7F;
                walkPhaseInit = fabs((randBits - 64.0) / 64.0);
                vars->walkPhase = (float)walkPhaseInit;
                if ( !(vars->l3dParam->base.followParams.moveSpeed < 0.0f || vars->l3dParam->base.followParams.moveSpeed > 0.0f) )
                    _assert(ATST_L3DPARAM_SPLINESPEED_NEQ_ZERO_5FD688, ATST_C_5FD658, 928);
                vars->walkRate = (float)(1.0 / (vars->l3dParam->base.followParams.moveSpeed * vars->walkPhaseReset));
                hal_SetTrackDuration_583F20(vars->AnimationObjectHandle, vars->walkRate);
                hal_SetTrackTime_583E90(vars->AnimationObjectHandle, 0.0);
            }
            return 1;
        case MSG_EVENT_DESTROY:
            if ( vars->AnimationData[0] )
            {
                vars->AnimationData[0] = 0;
                hal_DisableTrackChannel_583CE0(vars->AnimationHandle);
                hal_FreeAnimationTrack_583C00(vars->AnimationObjectHandle);
            }
            atst_StopChargeLoop_4944F2(vars);
            if ( vars->shadow )
                gsys_free_584960(vars->shadow);
            if ( vars->followerObjId != 0xFFFF )
            {
                message_DestroyObject_46E051(vars->followerObjId);
                vars->followerObjId = 0xFFFF;
            }
            if ( (self->flagWord & 0x20) != 0 )
            {
                deathFx = &vars->l3dParam->base.base.deathFx;
                sxb = vars->l3dParam;
                hpRemaining = ai_GetTierParam_40108C(vars->aiVars);
                ai_ReleaseLevelObjectSlot_401718(vars->aiVars, hpRemaining <= 0, &sxb->base.base.header, 0, deathFx);
            }
            else
            {
                ai_ReleaseLevelObjectSlot_401718(
                    vars->aiVars,
                    vars->l3dParam->wreckMode != 0,
                    &vars->l3dParam->base.base.header,
                    0,
                    &vars->l3dParam->base.base.deathFx);
            }
            aiSys_DetachAiVars_40B096(&vars->aiVars);
            object_DisposeInstance_4710E0(&vars->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(const float *)data;
            X_4b = (float)(dt * 4.0);
            atst_TickMuzzleFlash_4952D7(vars, X_4b);
            lifeCycleState = vars->lifeCycleState;
            switch ( lifeCycleState )
            {
                case ATST_LIFE_SPAWN:
                    vars->lifeCycleState = ATST_LIFE_ALIVE;
LABEL_58:
                    walkMode = vars->walkMode;
                    if ( vars->walkMode )
                    {
                        if ( walkMode != 1 )
                        {
                            if ( walkMode == 2 )
                            {
                                if ( vars->walkPhase >= 1.0 )
                                {
                                    aiMovement_TickByState_404198(vars->aiVars, dt);
                                    if ( vars->animTransitionReq )
                                        atst_CommitAnimTransition_49536C(vars);
                                }
                                else
                                {
                                    vars->walkPhase = dt / vars->walkRate + vars->walkPhase;
                                    /* NaN counts as < 1 and as < 0.25. */
                                    if ( !(vars->walkPhase >= 1.0f) )
                                    {
                                        if ( !(vars->walkPhase >= 0.25f) )
                                        {
                                            l3d_RaycastSplineNodeList_4CC520(
                                                &vars->base.pose.position.x,
                                                dt,
                                                vars->l3dParam->base.base.header.objCfg.eventTriggerNodes);
                                            aiMovement_TickByState_404198(vars->aiVars, dt);
                                            atst_TickFootSteps_49451F(vars, dt, 0);
                                        }
                                    }
                                    else
                                    {
                                        vars->walkPhase = 1.0;
                                        aiMovement_RequestPathSwitch_40667C(
                                            vars->aiVars,
                                            vars->pathSwitchDelay,
                                            vars->pathSwitchFlagIdx,
                                            vars->pathSwitchFlagValue,
                                            vars->pathSwitchCounterIdx,
                                            vars->pathSwitchCounterThreshold);
                                    }
                                }
                            }
                            goto LABEL_77;
                        }
                        l3d_RaycastSplineNodeList_4CC520(
                            &vars->base.pose.position.x,
                            dt,
                            vars->l3dParam->base.base.header.objCfg.eventTriggerNodes);
                        aiMovement_TickByState_404198(vars->aiVars, dt);
                        vars->walkPhase = dt / vars->walkRate + vars->walkPhase;
                        if ( vars->walkPhase > 1.0 )
                        {
                            vars->walkPhase = (float)(vars->walkPhase - 1.0);
                            vars->animTransitionReq = ATST_ANIM_TRANS_TO_WALK;
                            atst_CommitAnimTransition_49536C(vars);
                        }
                    }
                    else
                    {
                        l3d_RaycastSplineNodeList_4CC520(
                            &vars->base.pose.position.x,
                            dt,
                            vars->l3dParam->base.base.header.objCfg.eventTriggerNodes);
                        aiMovement_TickByState_404198(vars->aiVars, dt);
                        vars->walkPhase = dt / vars->walkRate + vars->walkPhase;
                        if ( vars->walkPhase > 1.0 )
                        {
                            vars->walkPhase = (float)(vars->walkPhase - 1.0);
                            if ( vars->animTransitionReq )
                                atst_CommitAnimTransition_49536C(vars);
                        }
                    }
                    atst_TickFootSteps_49451F(vars, dt, 0);
LABEL_77:
                    X_4c = vars->walkPhase * vars->walkRate;
                    hal_SetTrackTime_583E90(vars->AnimationObjectHandle, X_4c);
                    atst_TickTargetSearch_494804(vars, dt);
                    atst_TickTurretAim_4948FB(vars, dt);
                    if ( atst_IsTargetInSecondaryCone_494854(vars) == 1 )
                        ai_TickBehaviorCallbackByIdx_4029DF(vars->aiVars, dt, 0, 0);
                    break;
                case ATST_LIFE_ALIVE:
                    goto LABEL_58;
                case ATST_LIFE_DEAD:
                    goto LABEL_85;
            }
            if ( !vars->l3dParam->base.despawnOffCamera || l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) )
            {
                vars->cullOutOfRangeCounter = 0;
                goto LABEL_86;
            }
            if ( ++vars->cullOutOfRangeCounter > 0x14u )
            {
LABEL_85:
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
LABEL_86:
            aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiVars);
            return 1;
        case MSG_EVENT_RENDER:
            renderCtx = data;
            if ( object_IsVisible_4719A6(renderCtx->camera, (int)(intptr_t)vars->base.inst, &vars->base.pose.position, vars->scaledBoundRadius) )
            {
                if ( vars->lifeCycleState != ATST_LIFE_DYING )
                {
                    probeX = vars->base.pose.position.x - vars->base.pose.axisX.x * vars->scale * 0.3f;
                    probeY = vars->base.pose.position.y - vars->scale * 2.6f;
                    probeZ = vars->base.pose.position.z - vars->base.pose.axisX.z * vars->scale * 0.3f;
                    m = &viewport_States_705000[0].activeCamera->matrix;
                    rayOrigin = *(math_vec3 *)&viewport_States_705000[0].activeCamera->matrix.m[9];
                    rayDir.x = probeX - rayOrigin.x;
                    rayDir.y = probeY - rayOrigin.y;
                    rayDir.z = probeZ - rayOrigin.z;
                    if ( !world_RaycastHeightmap_4C9973(&rayOrigin, &rayDir, &camera_QueryHeightAndNormalContext_7064A4, 0) )
                        hal_EvaluateTrackMatrices_583F70(vars->AnimationObjectHandle);
                    m = &vars->tnode_Body->matrix;
                    hobNode = vars->tnodePtr_Body;
                    X_4d = -vars->turretPitch;
                    math_SetRotationMatrixX_568740(&b, X_4d);
                    math_RotateMatrixY_568790(&b, vars->turretYaw);
                    memcpy(&a, m, 0x30u);
                    math_MultiplyMatrix4x3_5682E0(&a, &b, m);
                    m = &vars->tnode_Guns->matrix;
                    hobNode = vars->tnodePtr_Guns;
                    math_SetIdentity_568550(m);
                    if ( (hobNode->flags & 1) != 0 )
                    {
                        X_4e = -hobNode->translate.z;
                        Xb = -hobNode->translate.y;
                        sxc = -hobNode->translate.x;
                        math_TranslateMatrix_568580(m, sxc, Xb, X_4e);
                    }
                    if ( (hobNode->flags & 2) != 0 )
                        math_ScaleMatrix_5685F0(m, hobNode->scale.x, hobNode->scale.y, hobNode->scale.z);
                    if ( (hobNode->flags & 4) != 0 )
                        math_RotateMatrixByQuat_5690D0(m, &hobNode->quat);
                    X_4f = (float)(vars->muzzleFlashScalar * 8.0);
                    math_TranslateMatrix_568580(m, 0.0, 0.0, X_4f);
                    if ( (hobNode->flags & 8) != 0 && (hobNode->flags & 1) != 0 )
                    {
                        X_4g = hobNode->altTranslate.z + hobNode->translate.z;
                        Xc = hobNode->altTranslate.y + hobNode->translate.y;
                        sxd = hobNode->altTranslate.x + hobNode->translate.x;
                        math_TranslateMatrix_568580(m, sxd, Xc, X_4g);
                    }
                    else if ( (hobNode->flags & 8) == 0 || (hobNode->flags & 1) != 0 )
                    {
                        if ( (hobNode->flags & 1) != 0 )
                            math_TranslateMatrix_568580(
                                m,
                                hobNode->translate.x,
                                hobNode->translate.y,
                                hobNode->translate.z);
                    }
                    else
                    {
                        math_TranslateMatrix_568580(
                            m,
                            hobNode->altTranslate.x,
                            hobNode->altTranslate.y,
                            hobNode->altTranslate.z);
                    }
                }
                if ( vars->audioEnabled )
                    snd_Update3DSource_58A620(&vars->audioState, &vars->base.pose.position, &vars->base.pose.velocity, 0x64u);
                math_BuildMatrix4x3FromPose_46F260(&vars->base.inst->part0.matrix, &vars->base.pose, vars->scale);
                object_QueueIfVisible_4715B2(renderCtx->camera, &vars->base.inst->header, &vars->base.pose.position, vars->scaledBoundRadius);
            }
            else
            {
                if ( vars->audioEnabled )
                    snd_Update3DSource_58A620(&vars->audioState, &vars->base.pose.position, &vars->base.pose.velocity, 0x64u);
                object_ReleasePoolSlot_471C01(&vars->base.inst->header);
                math_BuildMatrix4x3FromPose_46F260(&vars->base.inst->part0.matrix, &vars->base.pose, vars->scale);
            }
            if ( vars->shadow )
                shadows_TickAndProject_487B58(
                    renderCtx->shadowList,
                    renderCtx->camera,
                    &vars->base.pose,
                    vars->shadow);
            return 1;
        case MSG_EVENT_HIT:
            hit = data;
            if ( vars->lifeCycleState == ATST_LIFE_DYING )
            {
                if ( hit->impactOrigin )
                {
                    if ( vars->lifeCycleState == ATST_LIFE_DYING )
                        impactScaleSel = 0.15000001f;
                    else
                        impactScaleSel = 0.40000001f;
                    impactScale = impactScaleSel;
                    /* weaponClass 12: ion weapon. */
                    if ( hit->weaponClass == 12 )
                    {
                        sfxJens_SpawnIonImpact_4844CE(&hit->impactOrigin->position, 0xFFFF, impactScale, 0);
                    }
                    else if ( vars->lifeCycleState == ATST_LIFE_DYING )
                    {
                        explosions_SpawnFireBurstSized_4C300B(&hit->impactOrigin->position, impactScale);
                    }
                    else
                    {
                        sfxJens_OffsetHitPointAlongNormal_485543(&hit->impactOrigin->position.x, 0, &origin, 0.2f);
                        sfxJens_SpawnSplashGlowEmitter_48373C(&origin, 0.050000001f, 0.2f);
                        explosions_SpawnFireBurstSized_4C300B(&origin, 0.2f);
                    }
                }
            }
            else
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(hit);
            }
            if ( ai_GetTierParam_40108C(vars->aiVars) > 0 )
            {
                atst_PlayHitSound_4944CA(&vars->base.pose);
                if ( ai_GetFaction_4019AF(vars->aiVars) == 1 && !game_CutsceneActive_7041CF )
                    nop_NonArcadeHook_48AEEF();
                if ( ai_SubtractTierParam_4010BD(vars->aiVars, hit->damageAmount) <= 0 )
                {
                    atst_Destruct_494EB3(vars);
                    if ( vars->shadow )
                        gsys_free_584960(vars->shadow);
                    vars->shadow = 0;
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[1], self);
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[3], self);
                    if ( vars->ctrlMsgIds[4] != 0xFFFF )
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[4], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        vars->l3dParam->base.base.deathFx.flagId,
                        vars->l3dParam->base.base.deathFx.flagValue,
                        vars->l3dParam->base.base.deathFx.counterAId,
                        vars->l3dParam->base.base.deathFx.counterADelta,
                        vars->l3dParam->base.base.deathFx.counterBId,
                        vars->l3dParam->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(vars->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                    if ( vars->followerObjId != 0xFFFF )
                    {
                        message_DestroyObject_46E051(vars->followerObjId);
                        vars->followerObjId = 0xFFFF;
                    }
                    atst_StopChargeLoop_4944F2(vars);
                }
            }
            /* The projectile is destroyed on every path; 0xFFFF means none. */
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_COMMAND:
            ping = data;
            switch ( (int8_t)ping->tag )
            {
                case 1:
                    vars->pathSwitchFlagIdx = ping->flagIdx;
                    vars->pathSwitchFlagValue = ping->flagValue;
                    vars->pathSwitchCounterIdx = ping->counterIdx;
                    vars->pathSwitchCounterThreshold = ping->counterThreshold;
                    vars->pathSwitchDelay = ping->value;
                    vars->animTransitionReq = ATST_ANIM_TRANS_TO_STOP;
                    break;
                case 2:
                    if ( !(ping->value < 0.0f || ping->value > 0.0f) )
                        _assert(EV_KIND_SPEED_NOW_NEQ_ZERO_5FD6DC, ATST_C_5FD6AC, 1290);
                    vars->walkRate = (float)(1.0 / (ping->value * vars->walkPhaseReset));
                    hal_SetTrackDuration_583F20(vars->AnimationObjectHandle, vars->walkRate);
                    break;
                case 3:
                    vars->animTransitionReq = ATST_ANIM_TRANS_TO_START;
                    break;
                case 8:
                    factionPing = data;
                    if ( ai_GetTierParam_40108C(vars->aiVars) > 0 )
                    {
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[1], self);
                        vars->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (factionPing->faction != 1)], self);
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[3], self);
                        vars->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[factionPing->faction != 1 ? 9 : 7], self);
                        if ( vars->ctrlMsgIds[4] != 0xFFFF )
                        {
                            message_RemoveFromGroup_46D679(vars->ctrlMsgIds[4], self);
                            if ( vars->l3dParam->hasSecondaryGroup )
                                vars->ctrlMsgIds[4] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (factionPing->faction != 1)], self);
                        }
                        ai_SetFaction_401954(vars->aiVars, factionPing->faction);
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

void __cdecl atst_OnInit_494365(struct message_object *self)
{
    struct atst_def *defForCache;  // [esp+0h] [ebp-8h]
    struct atst_object_vars *atst;   // [esp+4h] [ebp-4h]

    atst = self->vars;
    defForCache = atst->l3dParam;
    atst->muzzleFlashPhase = 1.0;
    atst->muzzleFlashScalar = 0.0;
    if ( ai_LoadOrCacheTierParam_401000(atst->aiVars, &defForCache->base.base.hitPoints, &defForCache->base.base.header) <= 0 )
    {
        atst->lifeCycleState = ATST_LIFE_DYING;
    }
    else
    {
        atst->lifeCycleState = ATST_LIFE_SPAWN;
        atst->field_7C[0] = 0;
        atst->TrackingSpeed = (&defForCache->cones.trackingSpeed)[game_DifficultyIndex_705508];
        if ( !(atst->TrackingSpeed > 0.0f) )
            _assert(ATST_TRACKINGSPEED_GT_ZERO_5FD728, ATST_C_5FD6F8, 218);
        ai_BeginTargetSearch_4019BE(
            atst->aiVars,
            (&defForCache->cones.angleDegPrim)[game_DifficultyIndex_705508],
            (&defForCache->cones.rangePrim)[game_DifficultyIndex_705508],
            (&defForCache->cones.angleDegSec)[game_DifficultyIndex_705508],
            (&defForCache->cones.rangeSec)[game_DifficultyIndex_705508]);
        ai_RegisterBehaviorCallback_402761(
            atst->aiVars,
            defForCache->fireCallback.intervalBase,
            defForCache->fireCallback.intervalAfterTrigger,
            defForCache->fireCallback.maxCounter,
            defForCache->fireCallback.intervalJitterScale,
            atst_FireProjectile_4946B7,
            0,
            10.0,
            15.0,
            0.0);
        ai_SetFaction_401954(atst->aiVars, defForCache->faction);
    }
}

void __cdecl atst_PlayHitSound_4944CA(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0, 0.5, 0, 33, 0x7Du, 0x50u);
}

void __cdecl atst_StopChargeLoop_4944F2(struct atst_object_vars *atst)
{
    if ( atst->audioEnabled == 1 )
    {
        atst->audioEnabled = 0;
        snd_StopSource_58ADA8(&atst->audioState);
    }
}

void __cdecl atst_TickFootSteps_49451F(struct atst_object_vars *atst, float dt, char skipFootSfx)
{
    int walkMode;             // [esp+0h] [ebp-Ch]
    uint8_t *startSides;      // [esp+4h] [ebp-8h]
    float *startRamps;        // [esp+8h] [ebp-4h]

    walkMode = atst->walkMode;
    if ( atst->walkMode )
    {
        if ( walkMode == 1 )
        {
            startRamps = atst_ModuleProps_5FD248.startRamps;
            startSides = atst_ModuleProps_5FD248.startSides;
        }
        else
        {
            if ( walkMode != 2 )
                return;
            startRamps = atst_ModuleProps_5FD248.stopRamps;
            startSides = atst_ModuleProps_5FD248.stopSides;
        }
    }
    else
    {
        startRamps = atst_ModuleProps_5FD248.walkRamps;
        startSides = atst_ModuleProps_5FD248.walkSides;
    }
    atst->footStepPhase = dt / atst->walkRate + atst->footStepPhase;
    if ( atst->footStepPhase > 1.0 )
    {
        atst->footStepPhase = atst->walkPhase;
        atst->legStepIdx = 0;
        atst->footStepThreshold = startRamps[atst->legStepIdx];
    }
    if ( !skipFootSfx && atst->footStepPhase >= atst->footStepThreshold )
    {
        if ( startSides[atst->legStepIdx++] )
            atst_PlayFootStepB_49468F(&atst->base.pose);
        else
            atst_PlayFootStepA_494667(&atst->base.pose);
        atst->footStepThreshold = startRamps[atst->legStepIdx];
    }
}

void __cdecl atst_PlayFootStepA_494667(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 18.0, 0.60000002f, 0, 5, 0x78u, 0x32u);
}

void __cdecl atst_PlayFootStepB_49468F(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 16.0, 0.5, 0, 6, 0x78u, 0x32u);
}

int __cdecl atst_FireProjectile_4946B7(struct message_object *self, int subCounter)
{
    float maxAngleSec;                 // [esp+4h] [ebp-3Ch]
    math_pose muzzlePose;              // [esp+8h] [ebp-38h] BYREF
    struct atst_object_vars *vars;     // [esp+38h] [ebp-8h]
    float clippedRange;                // [esp+3Ch] [ebp-4h] BYREF

    vars = self->vars;
    if ( subCounter )
    {
        object_GetAnchorTransform_471F3F(vars->base.inst, atst_AnchorMuzzleB_5FD748, 0, &muzzlePose.position, 0, 0);
    }
    else
    {
        object_GetAnchorTransform_471F3F(vars->base.inst, atst_AnchorMuzzleA_5FD744, 0, &muzzlePose.position, 0, 0);
        ai_SetCallbackSubTimerByIdx_402AE9(vars->aiVars, 0.06666667f, 0);
        vars->chinPitch = muzzlePose.position.y - vars->base.pose.position.y;
        vars->muzzleFlashPhase = 0.0;
    }
    maxAngleSec = vars->l3dParam->aimMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
        ai_TurnAxesTowardTarget_402B49(vars->aiVars, &muzzlePose, 10.0, maxAngleSec);
    ai_ApplyAimJitter_402C27(vars->aiVars, &muzzlePose, 0);
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &muzzlePose.position, 0, &clippedRange) == 1 )
    {
        ai_FireProjectile_402A26(
            vars->aiVars,
            WPN_TYPE_LASER_VARIANT_3,
            &muzzlePose,
            &atst_ModuleProps_5FD248.projectileScale,
            1u,
            10.0,
            clippedRange);
        snd_PlayOneShot3D_58A6E3(
            0,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            20.0,
            0.40000001f,
            0,
            13,
            0x78u,
            0x28u);
    }
    return 0;
}

void __cdecl atst_TickTargetSearch_494804(struct atst_object_vars *atst, float dt)
{
    if ( ai_PickTargetFromCategories_401A6A(
             atst->aiVars,
             atst->l3dParam->primaryTargetCategory,
             atst->l3dParam->secondaryTargetCategory,
             dt) )
    {
        atst->lifeCycleState = ATST_LIFE_ALIVE;
    }
}

char __cdecl atst_IsTargetInSecondaryCone_494854(struct atst_object_vars *atst)
{
    math_matrix4x3 m;     // [esp+8h] [ebp-64h] BYREF
    math_pose savedPose;  // [esp+38h] [ebp-34h] BYREF
    char inCone;          // [esp+68h] [ebp-4h]

    inCone = 0;
    if ( ai_HasValidTarget_40217A(atst->aiVars) == 1 )
    {
        memcpy(&savedPose, &atst->base.pose, sizeof(savedPose));
        math_SetRotationMatrixX_568740(&m, atst->turretPitch);
        math_RotateMatrixY_568790(&m, atst->turretYaw);
        math_TransformPoint_568950(&m, &savedPose.axisX, &atst->base.pose.axisX);
        math_TransformPoint_568950(&m, &savedPose.axisY, &atst->base.pose.axisY);
        if ( ai_TargetInSecondaryCone_402230(atst->aiVars) == 1 )
            inCone = 1;
        memcpy(&atst->base.pose, &savedPose, 0x30u);
    }
    return inCone;
}

void __cdecl atst_TickTurretAim_4948FB(struct atst_object_vars *atst, float dt)
{
    double aimAngleRaw;              // st7
    double yawRaw;              // st7
    double restAngleRaw;              // st7
    double restYawRaw;              // st7
    float x;                // [esp+0h] [ebp-138h]
    float xa;               // [esp+0h] [ebp-138h]
    float xb;               // [esp+0h] [ebp-138h]
    float xc;               // [esp+0h] [ebp-138h]
    math_vec3 restAxis;           // [esp+4h] [ebp-134h] BYREF
    math_quat restQuat;          // [esp+10h] [ebp-128h] BYREF
    math_matrix4x3 m;       // [esp+20h] [ebp-118h] BYREF
    math_vec3 restDir;          // [esp+50h] [ebp-E8h] BYREF
    math_vec3 curDir;           // [esp+5Ch] [ebp-DCh] BYREF
    float restDegrees;              // [esp+68h] [ebp-D0h]
    math_vec3 rotAxis;         // [esp+6Ch] [ebp-CCh] BYREF
    math_quat rotQuat;            // [esp+78h] [ebp-C0h] BYREF
    math_matrix4x3 matrix;  // [esp+88h] [ebp-B0h] BYREF
    math_vec3 targetDir;           // [esp+B8h] [ebp-80h] BYREF
    math_vec3 localDir;          // [esp+C4h] [ebp-74h] BYREF
    math_matrix4x3 invPose;  // [esp+D0h] [ebp-68h] BYREF
    math_vec3 *targetPos;         // [esp+100h] [ebp-38h]
    math_pose targetPose;   // [esp+104h] [ebp-34h] BYREF
    float degrees;          // [esp+134h] [ebp-4h]

    if ( ai_HasValidTarget_40217A(atst->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(atst->aiVars) )
    {
        targetPos = (math_vec3 *)ai_GetTargetGroupPosition_402549(atst->aiVars, &targetPose);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &atst->base.pose, 1.0);
        math_InvertMatrix4x3_568400(&invPose, &matrix);
        math_TransformPoint_568950(&invPose, targetPos, &localDir);
        localDir.y = localDir.y - atst->chinPitch;
        math_Vec3NormalizeTo_568AC0(&targetDir, &localDir);
        math_SetRotationMatrixX_568740(&matrix, atst->turretPitch);
        math_RotateMatrixY_568790(&matrix, atst->turretYaw);
        math_TransformPoint_568950(&matrix, &atst_ModuleProps_5FD248.forwardAxis, &localDir);
        x = (float)math_Vec3Dot_568B00(&localDir, &targetDir);
        aimAngleRaw = math_Acos_568110(x) * 57.29578f;
        degrees = (float)aimAngleRaw;
        if ( !(aimAngleRaw > 0.001f) )
        {
            atst_StopChargeLoop_4944F2(atst);
        }
        else
        {
            if ( degrees > 5.0 )
                atst_StartChargeLoop_494E69(atst);
            if ( !(dt * 30.0f * atst->TrackingSpeed >= degrees) )
                degrees = dt * 30.0f * atst->TrackingSpeed;
            math_Vec3Cross_568B20(&rotAxis, &localDir, &targetDir);
            math_Vec3Normalize_568A80(&rotAxis);
            math_QuatFromUnitAxisAngle_568CE0(&rotQuat, &rotAxis, degrees);
            math_QuatRotateVector_568D90(&rotQuat, &localDir, &targetDir);
            rotAxis.x = targetDir.x;
            rotAxis.y = 0.0;
            rotAxis.z = targetDir.z;
            yawRaw = atst_SignedYawBetween_494D61(&atst_ModuleProps_5FD248.forwardAxis, &rotAxis);
            degrees = (float)yawRaw;
            xa = (float)-yawRaw;
            math_SetRotationMatrixY_568820(&matrix, xa);
            math_TransformPoint_568950(&matrix, &targetDir, &rotAxis);
            rotAxis.x = 0.0;
            atst->turretYaw = degrees;
            atst->turretPitch = (float)atst_SignedPitchBetween_494E06(&atst_ModuleProps_5FD248.forwardAxis, &rotAxis);
            if ( !(atst->turretYaw > 360.0f) )
            {
                if ( !(atst->turretYaw >= -360.0f) )
                    atst->turretYaw = -360.0f;
            }
            else
            {
                atst->turretYaw = 360.0f;
            }
            if ( !(atst->turretPitch > 20.0f) )
            {
                if ( !(atst->turretPitch >= -20.0f) )
                    atst->turretPitch = -20.0f;
            }
            else
            {
                atst->turretPitch = 20.0f;
            }
        }
    }
    else
    {
        math_SetRotationMatrixX_568740(&m, atst->turretPitch);
        math_RotateMatrixY_568790(&m, atst->turretYaw);
        math_TransformPoint_568950(&m, &atst_ModuleProps_5FD248.forwardAxis, &curDir);
        xb = (float)math_Vec3Dot_568B00(&atst_ModuleProps_5FD248.forwardAxis, &curDir);
        restAngleRaw = math_Acos_568110(xb) * 57.29578f;
        restDegrees = (float)restAngleRaw;
        if ( !(restAngleRaw > 0.001f) )
        {
            atst_StopChargeLoop_4944F2(atst);
        }
        else
        {
            if ( restDegrees > 5.0 )
                atst_StartChargeLoop_494E69(atst);
            if ( !(dt * 30.0f * atst->TrackingSpeed >= restDegrees) )
                restDegrees = dt * 30.0f * atst->TrackingSpeed;
            math_Vec3Cross_568B20(&restAxis, &curDir, &atst_ModuleProps_5FD248.forwardAxis);
            math_Vec3Normalize_568A80(&restAxis);
            math_QuatFromUnitAxisAngle_568CE0(&restQuat, &restAxis, restDegrees);
            math_QuatRotateVector_568D90(&restQuat, &curDir, &restDir);
            restAxis.x = restDir.x;
            restAxis.y = 0.0;
            restAxis.z = restDir.z;
            restYawRaw = atst_SignedYawBetween_494D61(&atst_ModuleProps_5FD248.forwardAxis, &restAxis);
            restDegrees = (float)restYawRaw;
            xc = (float)-restYawRaw;
            math_SetRotationMatrixY_568820(&m, xc);
            math_TransformPoint_568950(&m, &restDir, &restAxis);
            restAxis.x = 0.0;
            atst->turretYaw = restDegrees;
            atst->turretPitch = (float)atst_SignedPitchBetween_494E06(&atst_ModuleProps_5FD248.forwardAxis, &restAxis);
        }
    }
}

double __cdecl atst_SignedYawBetween_494D61(math_vec3 *a, math_vec3 *b)
{
    float lenA;       // [esp+0h] [ebp-30h]
    float dotAB;       // [esp+4h] [ebp-2Ch]
    math_vec3 bFlat;   // [esp+8h] [ebp-28h] BYREF
    math_vec3 aFlat;   // [esp+14h] [ebp-1Ch] BYREF
    math_vec3 crossAB;   // [esp+20h] [ebp-10h] BYREF
    float angleDeg;        // [esp+2Ch] [ebp-4h]

    dotAB = (float)math_Vec3Dot_568B00(a, b);
    lenA = (float)math_Vec3Length_568A50(a);
    angleDeg = (float)(dotAB / (math_Vec3Length_568A50(b) * lenA));
    angleDeg = (float)(math_Acos_568110(angleDeg) * 57.29578f);
    aFlat = *a;
    aFlat.y = 0.0;
    bFlat = *b;
    bFlat.y = 0.0;
    math_Vec3Cross_568B20(&crossAB, &aFlat, &bFlat);
    if ( !(crossAB.y >= 0.0f) )
        return -angleDeg;
    else
        return angleDeg;
}

double __cdecl atst_SignedPitchBetween_494E06(math_vec3 *a, math_vec3 *b)
{
    float lenA;       // [esp+0h] [ebp-Ch]
    float dotAB;       // [esp+4h] [ebp-8h]
    float cosAngle; // [esp+8h] [ebp-4h]
    float angleDeg;        // [esp+8h] [ebp-4h]

    dotAB = (float)math_Vec3Dot_568B00(a, b);
    lenA = (float)math_Vec3Length_568A50(a);
    cosAngle = (float)(dotAB / (math_Vec3Length_568A50(b) * lenA));
    angleDeg = (float)(math_Acos_568110(cosAngle) * 57.29578f);
    if ( b->y > 0.0 )
        return -angleDeg;
    else
        return angleDeg;
}

void __cdecl atst_StartChargeLoop_494E69(struct atst_object_vars *atst)
{
    if ( !atst->audioEnabled )
    {
        atst->audioEnabled = 1;
        snd_StartLoopSource3D_58AD55(
            &atst->audioState,
            &atst->base.pose.position,
            &atst->base.pose.velocity,
            8.0,
            0.5,
            7,
            73,
            1u,
            0x6Eu,
            0x28u);
    }
}

void __cdecl atst_Destruct_494EB3(struct atst_object_vars *atst)
{
    float baseSize;       // [esp+0h] [ebp-64h]
    float baseSizea;      // [esp+0h] [ebp-64h]
    float baseSizeb;      // [esp+0h] [ebp-64h]
    float baseSize_4;     // [esp+4h] [ebp-60h]
    float baseSize_4a;    // [esp+4h] [ebp-60h]
    float baseSize_4b;    // [esp+4h] [ebp-60h]
    float baseSize_4c;    // [esp+4h] [ebp-60h]
    float X;              // [esp+8h] [ebp-5Ch]
    float X_4;            // [esp+Ch] [ebp-58h]
    int wreckMode;    // [esp+10h] [ebp-54h]
    float debrisSpawnRate;            // [esp+14h] [ebp-50h]
    int randRate;              // [esp+18h] [ebp-4Ch]
    float debrisScale;            // [esp+1Ch] [ebp-48h]
    int randScale;              // [esp+20h] [ebp-44h]
    float debrisLifetime;            // [esp+24h] [ebp-40h]
    int randLife;              // [esp+28h] [ebp-3Ch]
    math_vec3 burstOrigin;        // [esp+30h] [ebp-34h] BYREF
    int debrisCount;              // [esp+3Ch] [ebp-28h]
    int i;                // [esp+40h] [ebp-24h]
    math_vec3 outUnitDir; // [esp+44h] [ebp-20h] BYREF
    math_vec3 outScaled;  // [esp+50h] [ebp-14h] BYREF
    float ringScale;            // [esp+5Ch] [ebp-8h]
    int ringColor;        // [esp+60h] [ebp-4h] BYREF

    ringColor = -15707492;
    if ( atst->AnimationData[0] )
    {
        atst->AnimationData[0] = 0;
        hal_DisableTrackChannel_583CE0(atst->AnimationHandle);
        hal_FreeAnimationTrack_583C00(atst->AnimationObjectHandle);
    }
    burstOrigin = atst->base.pose.position;
    if ( !atst->l3dParam->wreckMode )
        raytest_GetWorldBoundingCenter_466142(atst->base.inst, &burstOrigin);
    ringScale = (float)(atst->scale * 2.0);
    X_4 = (float)(atst->scaledBoundRadius * 4.0);
    explosions_SpawnFireBurstSized_4C300B(&burstOrigin, X_4);
    weapons_SpawnDeathLight_4C3C64(&atst->base.pose.position);
    atst_PlayDeathSound_4952AF(&atst->base.pose);
    baseSize_4 = 1.2f * ringScale;
    baseSize = (float)(0.75 * ringScale);
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
        &burstOrigin,
        0,
        0,
        baseSize,
        baseSize_4,
        1.0,
        0.60000002f);
    baseSize_4a = 0.9f * ringScale;
    baseSizea = (float)(0.75 * ringScale);
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_FLAG_PULSE | SHOCK_RING_BIG,
        &burstOrigin,
        0,
        &ringColor,
        baseSizea,
        baseSize_4a,
        1.0,
        0.40000001f);
    baseSize_4b = (float)(0.5 * ringScale);
    sfxJens_SpawnWaterMistEmitter_483197(&burstOrigin, 0xFFFFu, 1.6f, baseSize_4b, 1.5, 1.0);
    debrisCount = rand() % 3 + 5;
    for ( i = 0; i < debrisCount; ++i )
    {
        baseSizeb = (float)(atst->scaledBoundRadius / 2.0);
        sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, baseSizeb, 60, 0, 0);
        outScaled.x = outScaled.x + burstOrigin.x;
        outScaled.y = outScaled.y + burstOrigin.y;
        outScaled.z = outScaled.z + burstOrigin.z;
        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0, 4.0);
        randLife = rand() & 0x7F;
        debrisLifetime = (float)(fabs((randLife - 64.0f) / 320.0f) + 0.2000000029802322);
        randScale = rand() & 0x7F;
        debrisScale = (float)(fabs((randScale - 64.0f) / 128.0f) + 1.799999952316284);
        randRate = rand() & 0x7F;
        debrisSpawnRate = (float)(fabs((randRate - 64.0f) / 12.8f) + 12.0);
        sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, debrisSpawnRate, debrisScale, debrisLifetime);
    }
    wreckMode = atst->l3dParam->wreckMode;
    if ( wreckMode )
    {
        if ( wreckMode == 1 )
        {
            X = (float)(2.25 * atst->scale);
            baseSize_4c = (float)(1.75 * atst->scale);
            shadows_SpawnStaticDecal_488456(&atst->base.pose, baseSize_4c, X, 0xCu);
        }
        atst->lifeCycleState = ATST_LIFE_DEAD;
    }
    else
    {
        object_DisposeInstance_4710E0(&atst->base.inst->header);
        atst->base.inst = object_LookupAndAllocInstance_4706D7(ATSTDEST_5FD74C);
        if ( !atst->base.inst )
            _assert(ATST_INST_5FD788, ATST_C_5FD758, 668);
        math_BuildMatrix4x3FromPose_46F260(&atst->base.inst->part0.matrix, &atst->base.pose, atst->scale);
        message_GetById_46E422(atst->aiVars->craftMsgId)->target = atst->base.inst;
        atst->lifeCycleState = ATST_LIFE_DYING;
        ai_StoreSpawnPlacement_4018DF(atst->aiVars, &atst->l3dParam->base.base.header);
    }
}

void __cdecl atst_PlayDeathSound_4952AF(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0, 0.69999999f, 0, 33, 0x7Du, 0x50u);
}

void __cdecl atst_TickMuzzleFlash_4952D7(struct atst_object_vars *atst, float dt)
{
    double v2;   // st7

    if ( !(atst->muzzleFlashPhase >= 1.0f) )
    {
        atst->muzzleFlashPhase = atst->muzzleFlashPhase + dt;
        if ( !(atst->muzzleFlashPhase > 1.0f) )
        {
            if ( !(atst->muzzleFlashPhase >= 0.2f) )
                v2 = atst->muzzleFlashPhase * 5.0f;
            else
                v2 = 1.0f - (atst->muzzleFlashPhase - 0.2f) * 1.25f;
            atst->muzzleFlashScalar = (float)v2;
        }
        else
        {
            atst->muzzleFlashPhase = 1.0;
            atst->muzzleFlashScalar = 0.0;
        }
    }
}

void __cdecl atst_CommitAnimTransition_49536C(struct atst_object_vars *atst)
{
    uint8_t animTransitionReq;   // [esp+0h] [ebp-4h]

    hal_DisableTrackChannel_583CE0(atst->AnimationHandle);
    hal_FreeAnimationTrack_583C00(atst->AnimationObjectHandle);
    animTransitionReq = atst->animTransitionReq;
    switch ( animTransitionReq )
    {
        case ATST_ANIM_TRANS_TO_STOP:
            atst->walkMode = ATST_ANIM_STOP;
            atst->walkRate = (float)(1.0 / (atst->walkRate * atst->walkPhaseReset));
            atst->walkPhaseReset = 0.35576922f / atst->scale;
            break;
        case ATST_ANIM_TRANS_TO_START:
            atst->walkPhase = 0.0;
            atst->walkMode = ATST_ANIM_START;
            atst->walkRate = (float)(1.0 / (atst->walkRate * atst->walkPhaseReset));
            atst->walkPhaseReset = 1.6818181f / atst->scale;
            break;
        case ATST_ANIM_TRANS_TO_WALK:
            atst->walkMode = ATST_ANIM_WALK;
            atst->walkRate = (float)(1.0 / (atst->walkRate * atst->walkPhaseReset));
            atst->walkPhaseReset = (float)(0.5 / atst->scale);
            break;
        default:
            return;
    }
    atst->walkRate = (float)(1.0 / (atst->walkRate * atst->walkPhaseReset));
    atst->AnimationObjectHandle = hal_CreateSceneAnimTrack_583A70(atst->base.inst->part0.links[3], atst->AnimationData[atst->walkMode]);
    if ( !atst->AnimationObjectHandle )
        _assert(ATST_ANIMATIONOBJECTHANDLE_NEQ_ZERO_5FD7C4, ATST_C_5FD794, 753);
    atst->AnimationHandle = hal_EnableTrackChannel_583C80(atst->AnimationObjectHandle, 0);
    if ( !atst->AnimationHandle )
        _assert(ATST_ANIMATIONHANDLE_NEQ_ZERO_5FD818, ATST_C_5FD7E8, 755);
    hal_SetTrackDuration_583F20(atst->AnimationObjectHandle, atst->walkRate);
    atst_TickFootSteps_49451F(atst, 10.0, 1);
    atst->animTransitionReq = ATST_ANIM_TRANS_NONE;
}
