/**
 * @file convoy.c
 * @brief convoy.lib translation unit -- the AI-driven ground-convoy world
 *        entity (reb_transport / cargo_v01 / r_combat): a seven-event message
 *        dispatcher with spline-follow movement + idle body wobble, a
 *        two-hardpoint turret aim + fire pipeline (per-type behaviour
 *        callbacks) with muzzle-flash envelopes and engine/turret loop audio,
 *        an attached ground shadow, and a type-keyed death debris + shock-ring
 *        + fire-burst cascade.
 *
 * Faithful 1:1 port of Convoy.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/convoy_internal.h"

/* decompiler pseudocode bit-pun lvalue accessors. */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#ifdef BYTE2
#undef BYTE2
#endif
#define BYTE2(x)    (*(((uint8_t *)&(x)) + 2))
#ifdef HIBYTE
#undef HIBYTE
#endif
#define HIBYTE(x)   (*(((uint8_t *)&(x)) + 3))

/* Shared .rdata float constant used for the rand()-seeded wobble phase. */
#define CONVOY_WOBBLE_SEED_DIV 64.0640640258789f   /* flt_5C0B28 (0x428020CD) */

//----- (00498820) --------------------------------------------------------
void __cdecl convoy_ResetTauntCooldown_498820(void)
{
    convoy_LastTauntTime_64C3F0 = 0.0f;
}

//----- (0049882F) --------------------------------------------------------
int __cdecl convoy_MessageCallback_49882F(struct message_object *self, uint16_t eventType, void *data)
{
    struct convoy_object_vars *vars;
    struct convoy_initData_payload *initData;
    struct convoy_aiState *aiState;
    char *modelName;
    int typeCode;
    float inv;
    float sx, sy, sz;
    int i;
    int j;
    int v95;
    int v90;
    struct math_vec3 outScaled;
    struct math_vec3 outUnitDir;
    struct math_matrix4x3 dst;
    struct convoy_aiState *renderTypeState;
    struct convoy_aiState *v98;
    struct convoy_aiState *v100;
    struct aiSys_SplineDef *splineDef;
    char *name;
    float t;
    float dt;
    uint16_t *hitPayload;
    int v66;
    char v88;

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            initData = data;
            modelName = NULL;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_CONVOY_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FDD5C, CONVOY_C_5FDD2C, 974);
            vars->initData = initData;
            typeCode = initData->base.base.header.typeCode;
            switch ( typeCode )
            {
                case '+':
                    vars->convoyType = CONVOY_TYPE_REB_TRANSPORT;
                    modelName = (char *)REB_TRANSPORT_5FDDC4;
                    break;
                case '-':
                    vars->convoyType = CONVOY_TYPE_CARGO_V01;
                    modelName = (char *)CARGO_V01_5FDDD4;
                    break;
                case '.':
                    vars->convoyType = CONVOY_TYPE_R_COMBAT;
                    modelName = (char *)R_COMBAT_5FDDE0;
                    break;
                default:
                    _assert(ZERO_5FDDC0, CONVOY_C_5FDD90, 982);
                    break;
            }
            vars->base.inst = object_LookupAndAllocInstance_4706D7(modelName);
            if ( !vars->base.inst )
                _assert(CONVOY_INST_NEQ_NULL_5FDE1C, CONVOY_C_5FDDEC, 998);
            vars->base.inst->header.lodDepths = convoy_LodDepths_5FDB30;
            vars->base.pose.position.x = initData->base.base.header.spawnPosition.x;
            vars->base.pose.position.y = initData->base.base.header.spawnPosition.y;
            vars->base.pose.position.z = initData->base.base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &vars->base.pose,
                initData->base.base.header.spawnEulerXYZ.x,
                initData->base.base.header.spawnEulerXYZ.y,
                initData->base.base.header.spawnEulerXYZ.z);
            vars->base.pose.velocity.z = 0.0f;
            vars->base.pose.velocity.y = 0.0f;
            vars->base.pose.velocity.x = 0.0f;
            inv = (float)(1.0f / vars->base.inst->header.modelData->alpha);
            vars->scale = inv * initData->base.base.header.scaleXYZ.x;
            sz = inv * initData->base.base.header.scaleXYZ.z;
            sy = inv * initData->base.base.header.scaleXYZ.y;
            sx = inv * initData->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&vars->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&vars->base.inst->part0.matrix, initData->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&vars->base.inst->part0.matrix, initData->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&vars->base.inst->part0.matrix, initData->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &vars->base.inst->part0.matrix,
                vars->base.pose.position.x,
                vars->base.pose.position.y,
                vars->base.pose.position.z);
            vars->scaledBoundRadius = vars->base.inst->header.modelData->boundingRadius * vars->scale;
            self->positionPtr = &vars->base.pose.position;
            self->target = vars->base.inst;
            vars->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            vars->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[23 - (initData->factionSelector != 1)],
                                    self);
            vars->offscreenDespawnCounter = 0;
            v90 = rand() & 0x7F;
            vars->wobblePhase = ((float)v90 - 64.0f) / CONVOY_WOBBLE_SEED_DIV;
            vars->wobbleRate = 1.0f;
            for ( i = 0; i < 2; ++i )
            {
                if ( convoy_TypeAnchors_5FDBE0[vars->convoyType].anchorName[i] )
                    vars->tnode_anchor[i] = object_FindPartByName_471C50(
                                                &vars->base.inst->header,
                                                convoy_TypeAnchors_5FDBE0[vars->convoyType].anchorName[i],
                                                &vars->tnodePtr_anchor[i]);
                else
                    vars->tnode_anchor[i] = NULL;
                if ( convoy_TypeAnchors_5FDBE0[vars->convoyType].anchorName[i + 2] )
                    vars->tnode_anchor[i + 2] = object_FindPartByName_471C50(
                                                    &vars->base.inst->header,
                                                    convoy_TypeAnchors_5FDBE0[vars->convoyType].anchorName[i + 2],
                                                    &vars->tnodePtr_anchor[i + 2]);
                else
                    vars->tnode_anchor[i + 2] = NULL;
            }
            vars->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[initData->factionSelector != 1 ? 9 : 7],
                                    self);
            if ( initData->hasObjectiveFlag )
                vars->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[13 - (initData->factionSelector != 1)],
                                        self);
            else
                vars->ctrlMsgIds[3] = (uint16_t)-1;
            aiSys_AttachToCraft_40AC10(&vars->aiVars, 128, self, (void (__cdecl *)(struct message_object *, void *, int *))convoy_OnAiAttach_499AE0, NULL);
            aiState = vars->aiVars->typeState;
            aiState->turretAudioActive = 0;
            vars->audioEnabled = 0;
            name = (char *)initData + initData->base.pathNameOffset;
            if ( *name != 45 )
            {
                splineDef = l3d_FindBoxByName_4CBA48(name);
                if ( !splineDef )
                    _assert(SPLINE_NEQ_NULL_5FDE64, CONVOY_C_5FDE34, 1065);
                aiMovement_BeginSplineFollow_403C70(
                    vars->aiVars,
                    splineDef,
                    vars->MoveSpeed,
                    vars->initData->base.followParams.aiSplineParam_c,
                    vars->initData->base.followParams.aiSplineParam_a,
                    vars->initData->base.followParams.aiSplineParam_b,
                    0.0f);
                aiMovement_SetSplineFollowField64_406883(vars->aiVars, vars->initData->aiSplineField64);
                aiMovement_SetClearModeFlags_4066DC(vars->aiVars, 23, 0);
                convoy_StartEngineAudio_499F77(vars);
            }
            sy = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimX * vars->scale;
            sx = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimY * vars->scale;
            vars->shadow = shadows_AllocState_48785B(sx, sy, convoy_TypeParams_5FDB48[vars->convoyType].shadowFlags);
            vars->shadow->fadeHeight = convoy_TypeParams_5FDB48[vars->convoyType].shadowParam0;
            vars->shadow->axialOffset = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimZ * vars->scale;
            vars->shadow->lightSlant = convoy_TypeParams_5FDB48[vars->convoyType].shadowParam1;
            vars->shadow->alphaScale = convoy_TypeParams_5FDB48[vars->convoyType].shadowParam5;
            sfxHolger_BindCraftGlows_4815A1(
                &aiState->glow,
                vars->base.inst);
            return 1;

        case MSG_EVENT_DESTROY:
            v100 = vars->aiVars->typeState;
            convoy_StopTurretAudio_499F44(vars);
            convoy_StopEngineAudio_49A040(vars);
            sfxHolger_FreeGlowAnchor_481B7B(&v100->glow);
            if ( vars->shadow )
                gsys_free_584960(vars->shadow);
            {
                int tierParam = ai_GetTierParam_40108C(vars->aiVars);
                ai_ReleaseLevelObjectSlot_401718(vars->aiVars, tierParam <= 0, &vars->initData->base.base.header, 0,
                                            &vars->initData->base.base.deathFx);
            }
            aiSys_DetachAiVars_40B096(&vars->aiVars);
            object_DisposeInstance_4710E0(&vars->base.inst->header);
            return 1;

        case MSG_EVENT_TICK:
            t = *(float *)data;
            v98 = vars->aiVars->typeState;
            dt = t * 4.0f;
            convoy_TickMuzzleFlash_49AE85(vars, dt);
            switch ( vars->lifecycleState )
            {
                case CONVOY_LIFECYCLE_INIT:
                    vars->lifecycleState = CONVOY_LIFECYCLE_ACTIVE;
                    /* fall through */
                case CONVOY_LIFECYCLE_ACTIVE:
                    l3d_RaycastSplineNodeList_4CC520(
                        &vars->base.pose.position.x,
                        t,
                        vars->initData->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(vars->aiVars, t);
                    convoy_TickWobble_49B336(vars, t);
                    convoy_UpdateAnchorTransforms_49AFA0(vars, dt);
                    ai_PickTargetFromCategories_401A6A(
                        vars->aiVars,
                        vars->initData->targetParam_B0,
                        vars->initData->targetParam_B4,
                        t);
                    convoy_UpdateHardpointAim_49A67E(vars, t);
                    convoy_TickHardpointTargeting_49A571(vars, t);
                    break;
                case CONVOY_LIFECYCLE_DESTROYED:
                    convoy_UpdateAnchorTransforms_49AFA0(vars, dt);
                    if ( vars->convoyType > CONVOY_TYPE_CARGO_V01 )
                    {
                        v95 = rand() % 3 + 3;
                        for ( j = 0; j < v95; ++j )
                        {
                            sx = vars->scaledBoundRadius / 2.0f;
                            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, sx, 90, 0, 0);
                            outScaled.x = outScaled.x + vars->base.pose.position.x;
                            outScaled.y = outScaled.y + vars->base.pose.position.y;
                            outScaled.z = outScaled.z + vars->base.pose.position.z;
                            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, 30.0f, 0.800000011920929f, 0.30000001192092896f);
                        }
                        sfxJens_SpawnWaterMistEmitter_483197(&vars->base.pose.position, 0xFFFFu, 1.0f, 0.699999988079071f, 1.2000000476837158f, 0.5f);
                        memcpy(&dst, vars, 0x30u);
                        dst.m[9]  = vars->scaledBoundRadius * 0.800000011920929f;
                        dst.m[10] = vars->scaledBoundRadius * 0.4000000059604645f;
                        dst.m[11] = vars->scaledBoundRadius * 0.800000011920929f;
                        sy = vars->scaledBoundRadius * 1.5f;
                        sx = vars->scaledBoundRadius * 1.0f;
                        sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &dst, NULL, sx, sy, 0.3499999940395355f);
                        sy = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimX * vars->scale * 1.5f;
                        sx = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimY * vars->scale * 2.5f;
                        shadows_SpawnStaticDecal_488456(&vars->base.pose, sx, sy, 0xCu);
                    }
                    else
                    {
                        v95 = (rand() & 1) + 2;
                        for ( j = 0; j < v95; ++j )
                        {
                            sx = vars->scaledBoundRadius / 2.0f;
                            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, sx, 90, 0, 0);
                            outScaled.x = outScaled.x + (vars->base.pose.position.x + vars->base.pose.axisX.x * vars->scaledBoundRadius / 1.5f);
                            outScaled.y = outScaled.y + (vars->base.pose.position.y + vars->base.pose.axisX.y * vars->scaledBoundRadius / 1.5f);
                            outScaled.z = outScaled.z + (vars->base.pose.position.z + vars->base.pose.axisX.z * vars->scaledBoundRadius / 1.5f);
                            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, 30.0f, 0.800000011920929f, 0.30000001192092896f);
                            sx = vars->scaledBoundRadius / 2.0f;
                            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, sx, 90, 0, 0);
                            outScaled.x = outScaled.x + (vars->base.pose.position.x - vars->base.pose.axisX.x * vars->scaledBoundRadius / 1.5f);
                            outScaled.y = outScaled.y + (vars->base.pose.position.y - vars->base.pose.axisX.y * vars->scaledBoundRadius / 1.5f);
                            outScaled.z = outScaled.z + (vars->base.pose.position.z - vars->base.pose.axisX.z * vars->scaledBoundRadius / 1.5f);
                            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, 30.0f, 0.800000011920929f, 0.30000001192092896f);
                        }
                        sfxJens_SpawnWaterMistEmitter_483197(&vars->base.pose.position, 0xFFFFu, 1.0f, 0.699999988079071f, 1.2000000476837158f, 0.5f);
                        memcpy(&dst, vars, 0x30u);
                        dst.m[9]  = vars->scaledBoundRadius * 0.4000000059604645f;
                        dst.m[10] = vars->scaledBoundRadius * 0.4000000059604645f;
                        dst.m[11] = vars->scaledBoundRadius * 0.8999999761581421f;
                        sy = vars->scaledBoundRadius * 1.5f;
                        sx = vars->scaledBoundRadius * 1.0f;
                        sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &dst, NULL, sx, sy, 0.3499999940395355f);
                        sy = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimX * vars->scale * 1.5f;
                        sx = convoy_TypeParams_5FDB48[vars->convoyType].shadowDimY * vars->scale * 4.0f;
                        shadows_SpawnStaticDecal_488456(&vars->base.pose, sx, sy, 0xCu);
                    }
                    explosions_SpawnFireBurstSized_4C300B(&vars->base.pose.position, vars->scaledBoundRadius * 5.0f);
                    convoy_PlayDestructionSfx_499E1A(vars);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
            }
            if ( !l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) && vars->initData->base.despawnOffCamera )
            {
                if ( ++vars->offscreenDespawnCounter > 20 )
                {
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            else
            {
                vars->offscreenDespawnCounter = 0;
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiVars);
            if ( v98->glow.typeAndFlags != 255 )
                sfxHolger_TickGlowAnchor_481C4E(
                    &v98->glow,
                    vars->base.inst,
                    *(float *)data);
            return 1;

        case MSG_EVENT_RENDER:
            renderTypeState = vars->aiVars->typeState;
            if ( renderTypeState->turretAudioActive )
                snd_Update3DSource_58A620(&renderTypeState->turretAudio, &vars->base.pose.position, &vars->base.pose.velocity, 0x7Fu);
            if ( vars->audioEnabled )
                snd_Update3DSource_58A620(&vars->engineAudio, &vars->base.pose.position, &vars->base.pose.velocity, 0x7Fu);
            if ( object_QueueIfVisible_4715B2(
                     *(struct hal_scene_view **)data,
                     &vars->base.inst->header,
                     &vars->base.pose.position,
                     vars->scaledBoundRadius)
                && renderTypeState->glow.typeAndFlags != 255 )
            {
                sfxHolger_RenderGlowAnchor_481D18(
                    &renderTypeState->glow,
                    &vars->base.inst->header,
                    (struct game_mission_render_payload *)data);
            }
            if ( vars->shadow )
                shadows_TickAndProject_487B58(
                    ((struct hal_scene_node ***)data)[2],
                    ((struct hal_scene_view **)data)[0],
                    &vars->base.pose,
                    vars->shadow);
            return 1;

        case MSG_EVENT_HIT:
            hitPayload = data;
            if ( ai_GetTierParam_40108C(vars->aiVars) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(data);
                convoy_PlayHitSfx_499EAF(vars);
                if ( ai_GetFaction_4019AF(vars->aiVars) == 1 && !game_CutsceneActive_7041CF )
                    nop_NonArcadeHook_48AEEF();
                if ( ai_SubtractTierParam_4010BD(vars->aiVars, hitPayload[3]) > 0 )
                {
                    if ( hitPayload[1] != 0xFFFF && !ai_GetFaction_4019AF(vars->aiVars) )
                    {
                        v66 = hitPayload[1];
                        if ( v66 == world_GetPlayerCraftMsgId_4D9D7D(0) )
                        {
                            if ( !(convoy_LastTauntTime_64C3F0 >= game_ElapsedSeconds_704268) )
                            {
                                convoy_LastTauntTime_64C3F0 = game_ElapsedSeconds_704268 + 20.0f;
                                speech_PlayConditional_48B44B(CUE_CHECK_YOUR_FIRE_535, 115, 0.0f, 0);
                            }
                        }
                    }
                }
                else
                {
                    vars->lifecycleState = CONVOY_LIFECYCLE_DESTROYED;
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[0], self);
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[1], self);
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[2], self);
                    if ( vars->ctrlMsgIds[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(vars->ctrlMsgIds[3], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        vars->initData->base.base.deathFx.flagId,
                        vars->initData->base.base.deathFx.flagValue,
                        vars->initData->base.base.deathFx.counterAId,
                        vars->initData->base.base.deathFx.counterADelta,
                        vars->initData->base.base.deathFx.counterBId,
                        vars->initData->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(vars->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                    convoy_StopTurretAudio_499F44(vars);
                    convoy_StopEngineAudio_49A040(vars);
                }
            }
            if ( hitPayload[0] != 0xFFFF )
                message_DestroyObject_46E051(hitPayload[0]);
            return 1;

        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;

        case MSG_EVENT_COMMAND:
            v88 = *((char *)data + 24);
            if ( v88 == 1 )
            {
                /* Gate operands are BYTES at payload +9 / +10 / +8 (the packed
                 * bytes of the sender's `v7` dword at +8), not dword slots.
                 * Verified in the EXE: every call site of 0x40667C loads them
                 * with `mov r8,[reg+8/9/0Ah]`. */
                aiMovement_RequestPathSwitch_40667C(
                    vars->aiVars,
                    *(const float *)data,
                    *((char *)data + 9),
                    *((char *)data + 10),
                    *((char *)data + 8),
                    ((int *)data)[1]);
            }
            else if ( v88 == 8 && ai_GetTierParam_40108C(vars->aiVars) > 0 )
            {
                message_RemoveFromGroup_46D679(vars->ctrlMsgIds[1], self);
                vars->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                message_RemoveFromGroup_46D679(vars->ctrlMsgIds[2], self);
                vars->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                if ( vars->ctrlMsgIds[3] != 0xFFFF )
                {
                    message_RemoveFromGroup_46D679(vars->ctrlMsgIds[3], self);
                    if ( vars->initData->hasObjectiveFlag )
                        vars->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (*(int *)data != 1)], self);
                }
                ai_SetFaction_401954(vars->aiVars, *(int *)data);
            }
            return 1;

        default:
            return 1;
    }
}

//----- (00499AE0) --------------------------------------------------------
void __cdecl convoy_OnAiAttach_499AE0(struct message_object *self)
{
    struct convoy_object_vars *vars;
    struct convoy_initData_payload *initData;
    uint8_t convoyType;
    int i;

    vars = self->vars;
    initData = vars->initData;
    vars->lifecycleState = CONVOY_LIFECYCLE_INIT;
    for ( i = 0; i < 2; ++i )
    {
        vars->hardpointAimYaw[i] = 0.0f;
        vars->hardpointAimPitch[i] = 0.0f;
        vars->muzzleFlashPhase[i] = 1.0f;
        vars->muzzleFlashAlpha[i] = 0.0f;
    }
    vars->_pad_D2 = 0;
    vars->MoveSpeed = vars->initData->base.followParams.moveSpeed;
    if ( !(vars->MoveSpeed > 0.0f) )
        _assert(CONVOY_MOVESPEED_GT_ZERO_5FDEA4, CONVOY_C_5FDE74, 252);
    ai_LoadOrCacheTierParam_401000(vars->aiVars, &vars->initData->base.base.hitPoints, &vars->initData->base.base.header);
    ai_SetFaction_401954(vars->aiVars, vars->initData->factionSelector);
    vars->TrackingSpeed = vars->initData->perCraft_search_arg2[game_DifficultyIndex_705508 + 2];
    if ( !(vars->TrackingSpeed > 0.0f) )
        _assert(CONVOY_TRACKINGSPEED_GT_ZERO_5FDEF0, CONVOY_C_5FDEC0, 258);
    ai_BeginTargetSearch_4019BE(
        vars->aiVars,
        vars->initData->perCraft_search_arg2[game_DifficultyIndex_705508],
        vars->initData->perCraft_search_arg2[game_DifficultyIndex_705508 + 1],
        vars->initData->perCraft_search_arg2[game_DifficultyIndex_705508 + 3],
        vars->initData->perCraft_search_arg2[game_DifficultyIndex_705508 + 4]);
    convoyType = vars->convoyType;
    if ( convoyType )
    {
        if ( convoyType == CONVOY_TYPE_CARGO_V01 )
        {
            ai_RegisterBehaviorCallback_402761(
                vars->aiVars,
                initData->perCraft_search_arg2[5],
                initData->perCraft_search_arg2[6],
                initData->perCraft_search_arg2[7],
                initData->perCraft_search_arg2[8],
                convoy_AiBehaviorTurretFire_Cargo_49A199,
                0,
                convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
                15.0f,
                0.0f);
        }
        else if ( convoyType == CONVOY_TYPE_R_COMBAT )
        {
            ai_RegisterBehaviorCallback_402761(
                vars->aiVars,
                initData->perCraft_search_arg2[5],
                initData->perCraft_search_arg2[6],
                initData->perCraft_search_arg2[7],
                initData->perCraft_search_arg2[8],
                convoy_AiBehaviorTurretFire_Combat_49A445,
                0,
                convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
                15.0f,
                0.0f);
            ai_RegisterBehaviorCallback_402761(
                vars->aiVars,
                initData->perCraft_search_arg2[5],
                initData->perCraft_search_arg2[6],
                initData->perCraft_search_arg2[7],
                initData->perCraft_search_arg2[8],
                convoy_AiBehaviorTurretFire_CombatDual_49A2C5,
                1,
                convoy_DualTurretSpeed_5FDBDC,
                15.0f,
                0.0f);
        }
    }
    else
    {
        ai_RegisterBehaviorCallback_402761(
            vars->aiVars,
            initData->perCraft_search_arg2[5],
            initData->perCraft_search_arg2[6],
            initData->perCraft_search_arg2[7],
            initData->perCraft_search_arg2[8],
            convoy_AiBehaviorFireOnTarget_49A06D,
            0,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            15.0f,
            0.0f);
    }
}

//----- (00499E1A) --------------------------------------------------------
void __cdecl convoy_PlayDestructionSfx_499E1A(struct convoy_object_vars *vars)
{
    uint8_t x_high;

    x_high = vars->convoyType;
    if ( x_high < 2u )
    {
        snd_PlayOneShot3D_58A6E3(NULL, &vars->base.pose.position, &vars->base.pose.velocity, 24.0f, 0.5f, 0, 33, 0x7Du, 0x50u);
    }
    else if ( x_high == 2 )
    {
        snd_PlayOneShot3D_58A6E3(NULL, &vars->base.pose.position, &vars->base.pose.velocity, 24.0f, 0.5f, 0, 34, 0x7Du, 0x50u);
    }
}

//----- (00499EAF) --------------------------------------------------------
void __cdecl convoy_PlayHitSfx_499EAF(struct convoy_object_vars *vars)
{
    if ( vars->convoyType <= CONVOY_TYPE_R_COMBAT )
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            20.0f,
            0.5f,
            0,
            42,
            0x78u,
            0x50u);
}

//----- (00499F44) --------------------------------------------------------
void __cdecl convoy_StopTurretAudio_499F44(struct convoy_object_vars *vars)
{
    struct convoy_aiState *sourceSlot;

    sourceSlot = vars->aiVars->typeState;
    if ( sourceSlot->turretAudioActive == 1 )
    {
        sourceSlot->turretAudioActive = 0;
        snd_StopSource_58ADA8(&sourceSlot->turretAudio);
    }
}

//----- (00499F77) --------------------------------------------------------
void __cdecl convoy_StartEngineAudio_499F77(struct convoy_object_vars *vars)
{
    vars->audioEnabled = 1;
    vars->engineAudioInitFlag = 0x2000;
    switch ( vars->convoyType )
    {
        case 0:
            snd_StartLoopSource3D_58AD55(
                     &vars->engineAudio,
                     &vars->base.pose.position,
                     &vars->base.pose.velocity,
                     5.0f,
                     0.4000000059604645f,
                     15,
                     76,
                     1u,
                     0x50u,
                     0);
            break;
        case 1:
            snd_StartLoopSource3D_58AD55(
                     &vars->engineAudio,
                     &vars->base.pose.position,
                     &vars->base.pose.velocity,
                     5.0f,
                     0.1f,
                     15,
                     76,
                     1u,
                     0x50u,
                     0);
            break;
        case 2:
            snd_StartLoopSource3D_58AD55(
                     &vars->engineAudio,
                     &vars->base.pose.position,
                     &vars->base.pose.velocity,
                     8.0f,
                     0.6000000238418579f,
                     15,
                     76,
                     1u,
                     0x78u,
                     0);
            break;
    }
}

//----- (0049A040) --------------------------------------------------------
void __cdecl convoy_StopEngineAudio_49A040(struct convoy_object_vars *vars)
{
    if ( vars->audioEnabled == 1 )
    {
        vars->audioEnabled = 0;
        snd_StopSource_58ADA8(&vars->engineAudio);
    }
}

//----- (0049A06D) --------------------------------------------------------
int __cdecl convoy_AiBehaviorFireOnTarget_49A06D(struct message_object *self, int subCounter)
{
    (void)subCounter;
    float maxAngleSec;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;
    struct convoy_object_vars *vars;

    vars = self->vars;
    object_GetAnchorTransform_471F3F(vars->base.inst, convoy_TurretAnchor_A7_5FDF10, 0, &dst.position, NULL, 0);
    maxAngleSec = vars->initData->perCraft_search_arg3[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
        ai_TurnAxesTowardTarget_402B49(
            vars->aiVars,
            (math_pose *)&dst.position,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
    {
        vars->muzzleFlashPhase[0] = 0.0f;
        ai_FireProjectile_402A26(
            vars->aiVars,
            WPN_TYPE_LASER_BASIC,
            &dst,
            &convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileScale,
            1u,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            18.0f,
            0.5f,
            0,
            72,
            0x6Eu,
            0x28u);
    }
    return 0;
}

//----- (0049A199) --------------------------------------------------------
int __cdecl convoy_AiBehaviorTurretFire_Cargo_49A199(struct message_object *self, int subCounter)
{
    (void)subCounter;
    float maxAngleSec;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;
    struct convoy_object_vars *vars;

    vars = self->vars;
    object_GetAnchorTransform_471F3F(vars->base.inst, convoy_TurretAnchor_A8_5FDF14, 0, &dst.position, NULL, 0);
    maxAngleSec = vars->initData->perCraft_search_arg3[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
        ai_TurnAxesTowardTarget_402B49(
            vars->aiVars,
            (math_pose *)&dst.position,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
    {
        vars->muzzleFlashPhase[0] = 0.0f;
        ai_FireProjectile_402A26(
            vars->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileScale,
            1u,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            18.0f,
            0.4000000059604645f,
            0,
            72,
            0x6Eu,
            0x28u);
    }
    return 0;
}

//----- (0049A2C5) --------------------------------------------------------
int __cdecl convoy_AiBehaviorTurretFire_CombatDual_49A2C5(struct message_object *self, int subCounter)
{
    (void)subCounter;
    float maxAngleSec;
    struct math_pose axes;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;
    struct convoy_object_vars *vars;
    math_matrix4x3 outMatrix;

    vars = self->vars;
    object_GetAnchorTransform_471F3F(vars->base.inst, convoy_DualTurretAnchorA_5FDF18, 0, &dst.position, &outMatrix, 0);
    object_GetAnchorTransform_471F3F(vars->base.inst, convoy_DualTurretAnchorB_5FDF1C, 1, &axes.position, &outMatrix, 1);
    maxAngleSec = vars->initData->perCraft_search_arg3[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
    {
        ai_TurnAxesTowardTarget_402B49(vars->aiVars, (math_pose *)&dst.position, convoy_DualTurretSpeed_5FDBDC, maxAngleSec);
        ai_TurnAxesTowardTarget_402B49(vars->aiVars, (math_pose *)&axes.position, convoy_DualTurretSpeed_5FDBDC, maxAngleSec);
    }
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &dst.position, 1, &guidedTargetMsgIdAsFloat) == 1 )
    {
        vars->muzzleFlashPhase[1] = 0.0f;
        ai_FireProjectile_402A26(
            vars->aiVars,
            WPN_TYPE_LASER_BASIC,
            &dst,
            &convoy_DualTurretMuzzleOffset_5FDBD0,
            1u,
            convoy_DualTurretSpeed_5FDBDC,
            guidedTargetMsgIdAsFloat);
        ai_FireProjectile_402A26(
            vars->aiVars,
            WPN_TYPE_LASER_BASIC,
            &axes,
            &convoy_DualTurretMuzzleOffset_5FDBD0,
            0,
            convoy_DualTurretSpeed_5FDBDC,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            18.0f,
            0.30000001192092896f,
            0,
            29,
            0x78u,
            0x28u);
    }
    return 0;
}

//----- (0049A445) --------------------------------------------------------
int __cdecl convoy_AiBehaviorTurretFire_Combat_49A445(struct message_object *self, int subCounter)
{
    (void)subCounter;
    float maxAngleSec;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;
    struct convoy_object_vars *vars;

    vars = self->vars;
    object_GetAnchorTransform_471F3F(vars->base.inst, convoy_TurretAnchor_A24_5FDF20, 0, &dst.position, NULL, 0);
    maxAngleSec = vars->initData->perCraft_search_arg3[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
        ai_TurnAxesTowardTarget_402B49(
            vars->aiVars,
            (math_pose *)&dst.position,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
    {
        vars->muzzleFlashPhase[0] = 0.0f;
        ai_FireProjectile_402A26(
            vars->aiVars,
            WPN_TYPE_LASER_BASIC,
            &dst,
            &convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileScale,
            1u,
            convoy_MuzzleOffsets_5FDBA0[vars->convoyType].projectileSpeed,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            19.0f,
            0.5f,
            0,
            72,
            0x78u,
            0x28u);
    }
    return 0;
}

//----- (0049A571) --------------------------------------------------------
void __cdecl convoy_TickHardpointTargeting_49A571(struct convoy_object_vars *vars, float dt)
{
    math_matrix4x3 m;
    math_vec3 v3[4];
    int i;

    for ( i = 0; i < 2; ++i )
    {
        if ( ai_HasValidTarget_40217A(vars->aiVars) == 1 )
        {
            memcpy(v3, vars, sizeof(v3));
            math_SetRotationMatrixX_568740(&m, vars->hardpointAimPitch[i]);
            math_RotateMatrixY_568790(&m, vars->hardpointAimYaw[i]);
            math_TransformPoint_568950(&m, &v3[1], &vars->base.pose.axisX);
            math_TransformPoint_568950(&m, &v3[2], &vars->base.pose.axisY);
            if ( ai_TargetInSecondaryCone_402230(vars->aiVars) )
            {
                if ( i )
                {
                    if ( i == 1 )
                        ai_TickBehaviorCallbackByIdx_4029DF(vars->aiVars, dt, 0, 1);
                }
                else
                {
                    ai_TickBehaviorCallbackByIdx_4029DF(vars->aiVars, dt, 0, 0);
                }
            }
            memcpy(vars, v3, 0x30u);
        }
    }
}

//----- (0049A67E) --------------------------------------------------------
void __cdecl convoy_UpdateHardpointAim_49A67E(struct convoy_object_vars *vars, float dt)
{
    double v2;
    double signedYaw;
    double signedPitch;
    double v5;
    double v6;
    double v7;
    float x;
    math_vec3 a1;
    math_quat v13;
    math_matrix4x3 m;
    math_vec3 v15;
    math_vec3 a2;
    float v17;
    int v18;
    math_vec3 axis;
    math_quat q;
    math_matrix4x3 matrix;
    math_vec3 a3;
    math_vec3 dst;
    math_matrix4x3 result;
    float *src;
    struct math_vec3 v26[4];
    float degrees;
    int i;

    v18 = 0;
    for ( i = 0; i < 2; ++i )
    {
        if ( ai_HasValidTarget_40217A(vars->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(vars->aiVars) )
        {
            src = (float *)ai_GetTargetGroupPosition_402549(vars->aiVars, (math_pose *)v26);
            math_BuildMatrix4x3FromPose_46F260(&matrix, &vars->base.pose, 1.0f);
            math_InvertMatrix4x3_568400(&result, &matrix);
            math_TransformPoint_568950(&result, (math_vec3 *)src, &dst);
            dst.x = convoy_TypeAnchors_5FDBE0[vars->convoyType].muzzleOffsetLocal[i].x * vars->scale + dst.x;
            dst.y = convoy_TypeAnchors_5FDBE0[vars->convoyType].muzzleOffsetLocal[i].y * vars->scale + dst.y;
            dst.z = convoy_TypeAnchors_5FDBE0[vars->convoyType].muzzleOffsetLocal[i].z * vars->scale + dst.z;
            math_Vec3NormalizeTo_568AC0(&a3, &dst);
            math_SetRotationMatrixX_568740(&matrix, vars->hardpointAimPitch[i]);
            math_RotateMatrixY_568790(&matrix, vars->hardpointAimYaw[i]);
            math_TransformPoint_568950(&matrix, &convoy_LocalForwardAxis_5FDB38, &dst);
            x = (float)math_Vec3Dot_568B00(&dst, &a3);
            v2 = math_Acos_568110(x) * 57.29578f;
            degrees = (float)v2;
            if ( !(v2 > 0.001f) )
            {
                convoy_StopTurretAudio_499F44(vars);
                continue;
            }
            LOBYTE(v18) = degrees > 10.0f;
            if ( dt * 30.0f * vars->TrackingSpeed < degrees )
                degrees = dt * 30.0f * vars->TrackingSpeed;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0f;
            axis.z = a3.z;
            signedYaw = convoy_GetSignedYawAngleXZ_49ACAE(&convoy_LocalForwardAxis_5FDB38, &axis);
            degrees = (float)signedYaw;
            math_SetRotationMatrixY_568820(&matrix, -(float)signedYaw);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0f;
            vars->hardpointAimYaw[i] = degrees;
            signedPitch = convoy_GetSignedPitchAngle_49AD53(&convoy_LocalForwardAxis_5FDB38, &axis);
            vars->hardpointAimPitch[i] = (float)signedPitch;
            if ( vars->hardpointAimYaw[i] <= convoy_TypeAnchors_5FDBE0[vars->convoyType].yawUpperLimit[i] )
            {
                if ( vars->hardpointAimYaw[i] < convoy_TypeAnchors_5FDBE0[vars->convoyType].yawLowerLimit[i] )
                {
                    vars->hardpointAimYaw[i] = convoy_TypeAnchors_5FDBE0[vars->convoyType].yawLowerLimit[i];
                    LOBYTE(v18) = 0;
                }
            }
            else
            {
                vars->hardpointAimYaw[i] = convoy_TypeAnchors_5FDBE0[vars->convoyType].yawUpperLimit[i];
                LOBYTE(v18) = 0;
            }
            if ( vars->hardpointAimPitch[i] <= convoy_TypeAnchors_5FDBE0[vars->convoyType].pitchUpperLimit[i] )
            {
                if ( vars->hardpointAimPitch[i] < convoy_TypeAnchors_5FDBE0[vars->convoyType].pitchLowerLimit[i] )
                {
                    vars->hardpointAimPitch[i] = convoy_TypeAnchors_5FDBE0[vars->convoyType].pitchLowerLimit[i];
                    LOBYTE(v18) = 0;
                }
            }
            else
            {
                vars->hardpointAimPitch[i] = convoy_TypeAnchors_5FDBE0[vars->convoyType].pitchUpperLimit[i];
                LOBYTE(v18) = 0;
            }
            if ( v18 )
                convoy_StartTurretAudio_49ADB6(vars);
        }
        else
        {
            math_SetRotationMatrixX_568740(&m, vars->hardpointAimPitch[i]);
            math_RotateMatrixY_568790(&m, vars->hardpointAimYaw[i]);
            math_TransformPoint_568950(&m, &convoy_LocalForwardAxis_5FDB38, &a2);
            x = (float)math_Vec3Dot_568B00(&convoy_LocalForwardAxis_5FDB38, &a2);
            v5 = math_Acos_568110(x) * 57.29578f;
            v17 = (float)v5;
            if ( !(v5 > 0.001f) )
            {
                convoy_StopTurretAudio_499F44(vars);
                continue;
            }
            if ( v17 > 10.0f )
                convoy_StartTurretAudio_49ADB6(vars);
            if ( dt * 30.0f * vars->TrackingSpeed < v17 )
                v17 = dt * 30.0f * vars->TrackingSpeed;
            math_Vec3Cross_568B20(&a1, &a2, &convoy_LocalForwardAxis_5FDB38);
            math_Vec3Normalize_568A80(&a1);
            math_QuatFromUnitAxisAngle_568CE0(&v13, &a1, v17);
            math_QuatRotateVector_568D90(&v13, &a2, &v15);
            a1.x = v15.x;
            a1.y = 0.0f;
            a1.z = v15.z;
            v6 = convoy_GetSignedYawAngleXZ_49ACAE(&convoy_LocalForwardAxis_5FDB38, &a1);
            v17 = (float)v6;
            math_SetRotationMatrixY_568820(&m, -(float)v6);
            math_TransformPoint_568950(&m, &v15, &a1);
            a1.x = 0.0f;
            vars->hardpointAimYaw[i] = v17;
            v7 = convoy_GetSignedPitchAngle_49AD53(&convoy_LocalForwardAxis_5FDB38, &a1);
            vars->hardpointAimPitch[i] = (float)v7;
        }
    }
}

//----- (0049ACAE) --------------------------------------------------------
double __cdecl convoy_GetSignedYawAngleXZ_49ACAE(math_vec3 *a, math_vec3 *b)
{
    float v3;
    float v4;
    math_vec3 a3;
    math_vec3 a2;
    math_vec3 a1;
    float x;

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    x = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(x) * 57.29578f);
    a2 = *a;
    a2.y = 0.0f;
    a3 = *b;
    a3.y = 0.0f;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    if ( a1.y < 0.0f )
        return -x;
    else
        return x;
}

//----- (0049AD53) --------------------------------------------------------
double __cdecl convoy_GetSignedPitchAngle_49AD53(math_vec3 *a, math_vec3 *b)
{
    float v3;
    float v4;
    float xa;
    float x;

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if ( b->y > 0.0f )
        return -x;
    else
        return x;
}

//----- (0049ADB6) --------------------------------------------------------
void __cdecl convoy_StartTurretAudio_49ADB6(struct convoy_object_vars *vars)
{
    struct convoy_aiState *callerSlot;

    callerSlot = vars->aiVars->typeState;
    if ( !callerSlot->turretAudioActive )
    {
        callerSlot->turretAudioActive = 1;
        callerSlot->turretAudioInitFlag = 0x2000;
        if ( vars->convoyType <= CONVOY_TYPE_R_COMBAT )
            snd_StartLoopSource3D_58AD55(
                &callerSlot->turretAudio,
                &vars->base.pose.position,
                &vars->base.pose.velocity,
                8.0f,
                0.1f,
                7,
                75,
                1u,
                0x7Fu,
                0x28u);
    }
}

//----- (0049AE85) --------------------------------------------------------
void __cdecl convoy_TickMuzzleFlash_49AE85(struct convoy_object_vars *vars, float dt)
{
    double v2;
    int i;

    for ( i = 0; i < 2; ++i )
    {
        if ( vars->muzzleFlashPhase[i] < 1.0f )
        {
            vars->muzzleFlashPhase[i] = vars->muzzleFlashPhase[i] + dt;
            if ( vars->muzzleFlashPhase[i] <= 1.0f )
            {
                if ( vars->muzzleFlashPhase[i] >= 0.2f )
                    v2 = 1.0f - (vars->muzzleFlashPhase[i] - 0.2f) * 1.25f;
                else
                    v2 = vars->muzzleFlashPhase[i] * 5.0f;
                vars->muzzleFlashAlpha[i] = (float)v2;
            }
            else
            {
                vars->muzzleFlashPhase[i] = 1.0f;
                vars->muzzleFlashAlpha[i] = 0.0f;
            }
        }
    }
}

//----- (0049AFA0) --------------------------------------------------------
void __cdecl convoy_UpdateAnchorTransforms_49AFA0(struct convoy_object_vars *vars, float dtUnused)
{
    (void)dtUnused;
    float dx;
    float dy;
    float dz;
    struct hob_node *node;
    math_matrix4x3 *m;
    int i;

    for ( i = 0; i < 2; ++i )
    {
        if ( vars->tnode_anchor[i] )
        {
            m = &vars->tnode_anchor[i]->matrix;
            node = vars->tnodePtr_anchor[i];
            math_SetIdentity_568550(m);
            if ( (node->flags & 1) != 0 )
            {
                dz = -node->translate.z;
                dy = -node->translate.y;
                dx = -node->translate.x;
                math_TranslateMatrix_568580(m, dx, dy, dz);
            }
            if ( (node->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, node->scale.x, node->scale.y, node->scale.z);
            if ( (node->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &node->quat);
            math_RotateMatrixY_568790(m, vars->hardpointAimYaw[i]);
            if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
            {
                dz = node->altTranslate.z + node->translate.z;
                dy = node->altTranslate.y + node->translate.y;
                dx = node->altTranslate.x + node->translate.x;
                math_TranslateMatrix_568580(m, dx, dy, dz);
            }
            else if ( (node->flags & 8) == 0 || (node->flags & 1) != 0 )
            {
                if ( (node->flags & 1) != 0 )
                    math_TranslateMatrix_568580(m, node->translate.x, node->translate.y, node->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(m, node->altTranslate.x, node->altTranslate.y, node->altTranslate.z);
            }
        }
        if ( vars->tnode_anchor[i + 2] )
        {
            m = &vars->tnode_anchor[i + 2]->matrix;
            node = vars->tnodePtr_anchor[i + 2];
            math_SetIdentity_568550(m);
            if ( (node->flags & 1) != 0 )
            {
                dz = -node->translate.z;
                dy = -node->translate.y;
                dx = -node->translate.x;
                math_TranslateMatrix_568580(m, dx, dy, dz);
            }
            if ( (node->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, node->scale.x, node->scale.y, node->scale.z);
            if ( (node->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &node->quat);
            dz = -vars->muzzleFlashAlpha[i] * convoy_TypeAnchors_5FDBE0[vars->convoyType].barrelRecoilDistance[i];
            math_TranslateMatrix_568580(m, 0.0f, 0.0f, dz);
            math_RotateMatrixX_5686B0(m, vars->hardpointAimPitch[i]);
            if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
            {
                dz = node->altTranslate.z + node->translate.z;
                dy = node->altTranslate.y + node->translate.y;
                dx = node->altTranslate.x + node->translate.x;
                math_TranslateMatrix_568580(m, dx, dy, dz);
            }
            else if ( (node->flags & 8) == 0 || (node->flags & 1) != 0 )
            {
                if ( (node->flags & 1) != 0 )
                    math_TranslateMatrix_568580(m, node->translate.x, node->translate.y, node->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(m, node->altTranslate.x, node->altTranslate.y, node->altTranslate.z);
            }
        }
    }
    math_BuildMatrix4x3FromPose_46F260(&vars->base.inst->part0.matrix, &vars->base.pose, vars->scale);
}

//----- (0049B336) --------------------------------------------------------
void __cdecl convoy_TickWobble_49B336(struct convoy_object_vars *vars, float dt)
{
    math_vec3 dst;
    math_matrix4x3 m;
    math_vec3 src;

    vars->wobblePhase = dt * vars->wobbleRate + vars->wobblePhase;
    if ( vars->wobblePhase > 1.0f )
        vars->wobblePhase = vars->wobblePhase - 2.0f;
    math_BuildMatrix4x3FromPose_46F260(&m, &vars->base.pose, 1.0f);
    memset(&m.m[9], 0, 12);
    src.z = 0.0f;
    src.x = 0.0f;
    src.y = (float)(sin((double)vars->wobblePhase * (double)3.1415927f) * vars->initData->wobbleAmplitude * 0.25);
    math_TransformPoint_568950(&m, &src, &dst);
    vars->base.pose.position.x = vars->base.pose.position.x + dst.x;
    vars->base.pose.position.y = vars->base.pose.position.y + dst.y;
    vars->base.pose.position.z = vars->base.pose.position.z + dst.z;
}
