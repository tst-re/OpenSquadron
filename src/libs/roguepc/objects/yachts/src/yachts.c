/**
 * @file yachts.c
 * @brief yachts.lib translation unit -- the AI-driven Imperial yacht NPC
 *        driver (world-object type 0x21): message-object dispatcher, AI
 *        attach-init callback, four fixed-parameter 3D SFX cue wrappers,
 *        engine-loop audio starter, and stall-state wobble integrator.
 *
 * Faithful 1:1 port of Yachts.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/yachts_internal.h"

int __cdecl yachts_HandleMessage_4C19D0(struct message_object *self, enum message_event_type eventType, void *data)
{
    int TierParam_40108C;
    long double v5;
    float speedMultiplier;
    float speedMultipliera;
    float speedMultiplierb;
    struct yacht_def *speedMultiplier_4;
    struct worldObjects_game_event *deathFx;
    float X_4a;
    char allegianceSubEvent;
    float minSpeed;
    float v14;
    int v15;
    float v16;
    int v17;
    float v18;
    int v19;
    int v20;
    math_vec3 origin;
    struct damage_event *projectileData;
    math_vec3 worldStrafeVec;
    math_pose *strafeTargetXform;
    float strafeLen;
    uint16_t *strafeMsgIdPtr;
    struct hal_scene_view *view;
    math_vec3 outScaled;
    math_vec3 outUnitDir;
    int v30;
    float dt;
    struct aiSys_SplineDef *splineDef;
    const char *name;
    struct yacht_init_args *args;
    struct yacht_def *def;
    struct yacht_object_vars *vars;
    int i;

    vars = self->vars;
    switch ( (uint16_t)eventType )
    {
        case MSG_EVENT_INIT:
        case MSG_EVENT_INIT_FLOAT:
            def = (struct yacht_def *)data;
            args = (struct yacht_init_args *)data;
            self->vars = gsys_Malloc_5846F0(0x104u, 0);
            vars = self->vars;
            if ( !self->vars )
                _assert(OBJ_DATA_6019FC, YACHTS_C_6019CC, 326);
            if ( (self->flagWord & 0x20) != 0 )
            {
                def = args->l3dCloneParam;
                vars->def = def;
                if ( *((uint8_t *)args->appearObj + 2) == 3 ) /* low byte of l3d_object.kind */
                {
                    vars->base.pose.position = *args->spawnPos;
                    name = args->spawnName;
                }
                else
                {
                    vars->base.pose.position.x = 0.0f;
                    vars->base.pose.position.y = 0.0f;
                    vars->base.pose.position.z = 0.0f;
                    name = yachts_SplineStartMarker_601A08;
                }
            }
            else
            {
                vars->def = def;
                vars->base.pose.position.x = def->base.base.header.spawnPosition.x;
                vars->base.pose.position.y = def->base.base.header.spawnPosition.y;
                vars->base.pose.position.z = def->base.base.header.spawnPosition.z;
                name = (const char *)def + def->base.pathNameOffset;
            }
            vars->base.inst = object_LookupAndAllocInstance_4706D7(def->base.base.header.objCfg.instanceName);
            if ( !vars->base.inst )
                _assert(YACHT_INST_NEQ_NULL_601A3C, YACHTS_C_601A0C, 359);
            math_SetRotationAxesFromAngles_46F626(
                &vars->base.pose,
                def->base.base.header.spawnEulerXYZ.x,
                def->base.base.header.spawnEulerXYZ.y,
                def->base.base.header.spawnEulerXYZ.z);
            vars->base.pose.velocity.z = 0.0f;
            vars->base.pose.velocity.y = 0.0f;
            vars->base.pose.velocity.x = 0.0f;
            math_SetScaleMatrix_568670(&vars->base.inst->part0.matrix, def->base.base.header.scaleXYZ.x, def->base.base.header.scaleXYZ.y, def->base.base.header.scaleXYZ.z);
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
            vars->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            if ( def->faction == 1 )
                v20 = 23;
            else
                v20 = 22 - (def->faction != 0);
            vars->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v20], self);
            vars->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                                      message_GroupIds_7071A0[def->faction != 1 ? 0 : 5],
                                      self);
            if ( def->joinsCraftGroup )
                vars->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                          message_GroupIds_7071A0[13 - (def->faction != 1)],
                                          self);
            else
                vars->ctrlMsgIds[3] = 0xFFFF;
            vars->scaledBoundRadius = vars->base.inst->header.modelData->boundingRadius * vars->def->base.base.header.scaleXYZ.x * 1.25f;
            aiSys_AttachToCraft_40AC10(
                &vars->aiHandle,
                0,
                self,
                (aiSys_attach_init_fn)yachts_OnInit_4C2927,
                (int *)((uint16_t)eventType != MSG_EVENT_INIT ? (void *)args : 0));
            if ( vars->stateMachine != 2 && *name != '-' )
            {
                splineDef = l3d_FindBoxByName_4CBA48(name);
                if ( !splineDef )
                    _assert(SPLINE_NEQ_NULL_601A80, YACHTS_C_601A50, 395);
                aiMovement_BeginSplineFollow_403C70(
                    vars->aiHandle,
                    splineDef,
                    vars->def->base.followParams.moveSpeed,
                    vars->def->base.followParams.aiSplineParam_c,
                    vars->def->base.followParams.aiSplineParam_a,
                    vars->def->base.followParams.aiSplineParam_b,
                    0.5f);
                aiMovement_SetClearModeFlags_4066DC(vars->aiHandle, 1, 0);
                speedMultiplier = (float)((double)vars->ionShield / (double)vars->ionShieldMax);
                aiMovement_RequestSpeedChange_406749(vars->aiHandle, speedMultiplier, 0.0f, 0.0f, 1);
                vars->stateMachine = 1;
                if ( def->completeRollOnSpawn )
                    aiMovement_CompleteRollTransition_40671A(vars->aiHandle);
                yachts_StartEngineLoop_4C2B9D(vars);
            }
            vars->offCameraTicks = 0;
            vars->unused48 = 0;
            if ( vars->ionShield <= 0 )
            {
                for ( i = 0; i < 6; ++i )
                    sfxJens_SpawnIonImpact_4844CE(0, self->Id, 0.60000002f, 1);
            }
            sfxHolger_BindCraftGlows_4815A1(&vars->glowAnim, vars->base.inst);
            break;
        case MSG_EVENT_DESTROY:
            if ( vars->engineLoopActive == 1 )
                snd_StopSource_58ADA8(&vars->loopSource);
            deathFx = &vars->def->base.base.deathFx;
            speedMultiplier_4 = vars->def;
            TierParam_40108C = ai_GetTierParam_40108C(vars->aiHandle);
            ai_ReleaseLevelObjectSlot_401718(vars->aiHandle, TierParam_40108C <= 0, &speedMultiplier_4->base.base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&vars->aiHandle);
            sfxHolger_FreeGlowAnchor_481B7B(&vars->glowAnim);
            object_DisposeInstance_4710E0(&vars->base.inst->header);
            break;
        case MSG_EVENT_TICK:
            dt = *(float *)data;
            l3d_RaycastSplineNodeList_4CC520(&vars->base.pose.position.x, dt, vars->def->base.base.header.objCfg.eventTriggerNodes);
            switch ( vars->stateMachine )
            {
                case 1:
                    aiMovement_TickByState_404198(vars->aiHandle, dt);
                    goto LABEL_39;
                case 2:
                    yachts_TickStallWobble_4C2BD8(vars, dt);
                    goto LABEL_39;
                case 3:
                    v30 = rand() % 5 + 5;
                    for ( i = 0; i < v30; ++i )
                    {
                        speedMultipliera = vars->scaledBoundRadius / 2.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, speedMultipliera, 90, 0, 0);
                        outScaled.x = outScaled.x + vars->base.pose.position.x;
                        outScaled.y = outScaled.y + vars->base.pose.position.y;
                        outScaled.z = outScaled.z + vars->base.pose.position.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 2.0f, 4.0f);
                        v19 = rand() & 0x7F;
                        v18 = (float)(fabs(((double)v19 - 64.0) / 213.33333f) + 0.300000011920929);
                        v17 = rand() & 0x7F;
                        v16 = (float)(fabs(((double)v17 - 64.0) / 25.6f) + 2.0);
                        v15 = rand() & 0x7F;
                        v14 = (float)(fabs(((double)v15 - 64.0) / 32.0 * 5.0) + 20.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v14, v16, v18);
                    }
                    sfxImpact_SpawnShockRingOrientedTiny_47FF7D(&vars->base.pose.position, 0, 0, 2.5f, 1.0f);
                    X_4a = vars->scaledBoundRadius * 3.0f;
                    explosions_SpawnFireBurstSized_4C300B(&vars->base.pose.position, X_4a);
                    yachts_PlayDeathCue_4C2AFD(&vars->base.pose);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                default:
LABEL_39:
                    if ( vars->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) )
                    {
                        if ( ++vars->offCameraTicks > 20 )
                        {
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                    }
                    else
                    {
                        vars->offCameraTicks = 0;
                    }
                    if ( vars->glowAnim.typeAndFlags != 255 )
                        sfxHolger_TickGlowAnchor_481C4E(&vars->glowAnim, vars->base.inst, *(float *)data);
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiHandle);
                    break;
            }
            break;
        case MSG_EVENT_RENDER:
            view = (struct hal_scene_view *)data;
            math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&vars->base.inst->part0.matrix, &vars->base.pose, &vars->def->base.base.header.scaleXYZ);
            if ( object_QueueIfVisible_4715B2(
                     *(struct hal_scene_view **)data,
                     &vars->base.inst->header,
                     &vars->base.pose.position,
                     vars->scaledBoundRadius)
              && vars->glowAnim.typeAndFlags != 255 )
            {
                sfxHolger_RenderGlowAnchor_481D18(&vars->glowAnim, &vars->base.inst->header, (struct game_mission_render_payload *)view);
            }
            if ( vars->engineLoopActive == 1 )
                snd_Update3DSource_58A620(&vars->loopSource, &vars->base.pose.position, &vars->base.pose.velocity, 0x6Eu);
            break;
        case MSG_EVENT_HIT:
            projectileData = (struct damage_event *)data;
            if ( projectileData->weaponClass != 12 || vars->def->ionTreatedAsDamage )
            {
                if ( ai_GetTierParam_40108C(vars->aiHandle) > 0 )
                {
                    sfxJens_SpawnProjectileImpactByType_485A4A(projectileData);
                    yachts_PlayShieldHitCue_4C2B25(&vars->base.pose);
                    if ( ai_GetFaction_4019AF(vars->aiHandle) == 1 && !game_CutsceneActive_7041CF )
                        nop_NonArcadeHook_48AEEF();
                    if ( ai_SubtractTierParam_4010BD(vars->aiHandle, projectileData->damageAmount) <= 0 )
                    {
                        vars->stateMachine = 3;
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[0], self);
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[1], self);
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[2], self);
                        if ( vars->ctrlMsgIds[3] != 0xFFFF )
                            message_RemoveFromGroup_46D679(vars->ctrlMsgIds[3], self);
                        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                        worldObjects_ApplyGameEvent_4C1717(
                            vars->def->base.base.deathFx.flagId,
                            vars->def->base.base.deathFx.flagValue,
                            vars->def->base.base.deathFx.counterAId,
                            vars->def->base.base.deathFx.counterADelta,
                            vars->def->base.base.deathFx.counterBId,
                            vars->def->base.base.deathFx.counterBDelta);
                        ai_CountEnemyDestroyed_403BB9(self);
                        ai_MarkMessageUntargetable_402644(self);
                    }
                }
            }
            else
            {
                if ( projectileData->impactOrigin )
                {
                    sfxJens_OffsetHitPointAlongNormal_485543((float *)projectileData->impactOrigin, 0, &origin, 0.2f);
                    explosions_SpawnIonFlashSmall_4C3068(&origin, 0.40000001f);
                }
                if ( vars->ionShield > 0 )
                {
                    yachts_PlayIonHitCue_4C2B4D(&vars->base.pose);
                    if ( ai_GetFaction_4019AF(vars->aiHandle) == 1 && !game_CutsceneActive_7041CF )
                        nop_NonArcadeHook_48AEEF();
                    vars->ionShield -= projectileData->damageAmount;
                    if ( vars->ionShield <= 0 )
                    {
                        vars->ionShield = 0;
                        if ( (self->flagWord & 0x20) == 0 )
                        {
                            vars->def->ionShield[game_DifficultyIndex_705508] = vars->ionShield;
                            ai_StoreSpawnPlacement_4018DF(vars->aiHandle, &vars->def->base.base.header);
                        }
                        yachts_PlayShieldBreakCue_4C2B75(&vars->base.pose);
                        worldObjects_ApplyGameEvent_4C1717(
                            vars->def->ionShieldBreakFx.flagId,
                            vars->def->ionShieldBreakFx.flagValue,
                            vars->def->ionShieldBreakFx.counterAId,
                            vars->def->ionShieldBreakFx.counterADelta,
                            vars->def->ionShieldBreakFx.counterBId,
                            vars->def->ionShieldBreakFx.counterBDelta);
                        for ( i = 0; i < 6; ++i )
                            sfxJens_SpawnIonImpact_4844CE(0, self->Id, 0.60000002f, 1);
                    }
                    if ( vars->ionShield <= 0 )
                        minSpeed = 0.0f;
                    else
                        minSpeed = 0.1f;
                    speedMultiplierb = (float)((double)vars->ionShield / (double)vars->ionShieldMax);
                    aiMovement_RequestSpeedChange_406749(vars->aiHandle, speedMultiplierb, minSpeed, 4.0f, 1);
                }
            }
            /* Both the hull and the ion path end here: the projectile message is destroyed. */
            if ( projectileData->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(projectileData->projectileMsgId);
            break;
        case MSG_EVENT_COLLISION_SHOVE:
            strafeMsgIdPtr = (uint16_t *)data;
            if ( *(uint16_t *)data != 0xFFFF )
            {
                strafeTargetXform = message_GetPositionById_46E438(*strafeMsgIdPtr);
                worldStrafeVec.x = vars->base.pose.position.x - strafeTargetXform->position.x;
                worldStrafeVec.y = vars->base.pose.position.y - strafeTargetXform->position.y;
                worldStrafeVec.z = vars->base.pose.position.z - strafeTargetXform->position.z;
                v5 = math_Vec3Length_568A50(&worldStrafeVec);
                strafeLen = (float)v5;
                if ( v5 > 0.0 )
                {
                    worldStrafeVec.x = worldStrafeVec.x / strafeLen * 0.2f;
                    worldStrafeVec.y = worldStrafeVec.y / strafeLen * 0.2f;
                    worldStrafeVec.z = worldStrafeVec.z / strafeLen * 0.2f;
                    aiMovement_RequestStrafeOffset_40406B(vars->aiHandle, &worldStrafeVec);
                }
            }
            break;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            break;
        case MSG_EVENT_COMMAND:
            allegianceSubEvent = *((char *)data + 24);
            if ( allegianceSubEvent == 1 )
            {
                aiMovement_RequestPathSwitch_40667C(
                    vars->aiHandle,
                    *(const float *)data,
                    *((char *)data + 9),
                    *((char *)data + 10),
                    *((char *)data + 8),
                    *((int *)data + 1));
            }
            else if ( allegianceSubEvent == 2 )
            {
                /* The binary tests C3 only (test ah,40h): NaN takes the branch too. */
                if ( *(float *)data == 0.0f || isnan(*(float *)data) )
                {
                    aiMovement_SetStateInactive_406874(vars->aiHandle);
                    vars->stateMachine = 2;
                    vars->savedAxisX = vars->base.pose.axisX;
                    vars->savedAxisY = vars->base.pose.axisY;
                }
            }
            else if ( allegianceSubEvent == 8 && ai_GetTierParam_40108C(vars->aiHandle) > 0 )
            {
                message_RemoveFromGroup_46D679(vars->ctrlMsgIds[1], self);
                vars->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                message_RemoveFromGroup_46D679(vars->ctrlMsgIds[2], self);
                vars->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                if ( vars->ctrlMsgIds[3] != 0xFFFF )
                {
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[3], self);
                    if ( vars->def->joinsCraftGroup )
                        vars->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                                  message_GroupIds_7071A0[13 - (*(int *)data != 1)],
                                                  self);
                }
                ai_SetFaction_401954(vars->aiHandle, *(int *)data);
            }
            break;
        default:
            return 1;
    }
    return 1;
}

void __cdecl yachts_OnInit_4C2927(struct message_object *self, int unused_a2, struct yacht_init_args *args)
{
    int v3;
    int v4;
    struct yacht_object_vars *vars;
    struct yacht_def *def;

    (void)unused_a2;

    vars = self->vars;
    def = vars->def;
    ai_LoadOrCacheTierParam_401000(vars->aiHandle, &def->base.base.hitPoints, &def->base.base.header);
    ai_SetFaction_401954(vars->aiHandle, vars->def->faction);
    if ( (self->flagWord & 0x20) != 0 )
    {
        vars->ionShieldMax = args->l3dCloneParam->ionShield[game_DifficultyIndex_705508];
        if ( !vars->ionShieldMax )
            vars->ionShieldMax = 1;
        vars->ionShield = vars->ionShieldMax;
    }
    else
    {
        vars->ionShieldMax = def->base.base.header.objCfg.ionShieldMax;
        if ( !vars->ionShieldMax )
        {
            vars->ionShieldMax = def->ionShield[game_DifficultyIndex_705508];
            if ( !vars->ionShieldMax )
                vars->ionShieldMax = 1;
        }
        vars->ionShield = def->ionShield[game_DifficultyIndex_705508];
    }
    if ( vars->ionShield <= 0 )
        vars->stateMachine = 2;
    else
        vars->stateMachine = 0;
    vars->wobblePhaseY = 0.0f;
    v4 = rand() & 0x7F;
    vars->wobbleRateA = (float)fabs(((double)v4 - 64.0) / 320.0);
    vars->wobblePhaseZ = 0.0f;
    v3 = rand() & 0x7F;
    vars->wobbleRateB_dead = (float)fabs(((double)v3 - 64.0) / 320.0);
    vars->wobbleAmpRamp = 0.0f;
    vars->savedAxisX = vars->base.pose.axisX;
    vars->savedAxisY = vars->base.pose.axisY;
    vars->engineLoopActive = 0;
}

void __cdecl yachts_PlayDeathCue_4C2AFD(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.80000001f, 0, 35, 0x7Du, 0x50u);
}

void __cdecl yachts_PlayShieldHitCue_4C2B25(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 18.0f, 0.30000001f, 0, 79, 0x78u, 0x28u);
}

void __cdecl yachts_PlayIonHitCue_4C2B4D(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 20.0f, 0.30000001f, 0, 53, 0x7Du, 0x50u);
}

void __cdecl yachts_PlayShieldBreakCue_4C2B75(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.80000001f, 0, 68, 0x7Eu, 0x5Au);
}

void __cdecl yachts_StartEngineLoop_4C2B9D(struct yacht_object_vars *vars)
{
    vars->engineLoopActive = 1;
    snd_StartLoopSource3D_58AD55(
        &vars->loopSource,
        &vars->base.pose.position,
        &vars->base.pose.velocity,
        10.0f,
        0.1f,
        15,
        54,
        1u,
        0x6Eu,
        0x28u);
}

void __cdecl yachts_TickStallWobble_4C2BD8(struct yacht_object_vars *vars, float dt)
{
    float v2;
    float v3;
    math_vec3 v4;
    math_quat a;
    math_quat q;
    math_quat dst;

    vars->wobblePhaseY = dt * vars->wobbleRateA + vars->wobblePhaseY;
    if ( vars->wobblePhaseY > 1.0f )
        vars->wobblePhaseY = vars->wobblePhaseY - 2.0f;
    vars->wobblePhaseZ = dt * vars->wobbleRateA + vars->wobblePhaseZ;
    if ( vars->wobblePhaseZ > 1.0f )
        vars->wobblePhaseZ = vars->wobblePhaseZ - 2.0f;
    vars->wobbleAmpRamp = dt * 0.5f + vars->wobbleAmpRamp;
    if ( vars->wobbleAmpRamp > 1.0f )
        vars->wobbleAmpRamp = 1.0f;
    v3 = (float)(sin((double)vars->wobblePhaseY * (double)3.1415927f) * vars->wobbleAmpRamp);
    math_QuatFromAxisIndex_568BB0(&q, 0, v3);
    v2 = (float)(sin((double)vars->wobblePhaseZ * (double)3.1415927f) * vars->wobbleAmpRamp);
    math_QuatFromAxisIndex_568BB0(&a, 2u, v2);
    math_QuatMultiply_568D10(&a, &q, &dst);
    math_QuatRotateVector_568D90(&dst, &vars->savedAxisX, &v4);
    vars->base.pose.axisX = v4;
    math_QuatRotateVector_568D90(&dst, &vars->savedAxisY, &v4);
    vars->base.pose.axisY = v4;
}
