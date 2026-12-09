/**
 * @file train.c
 * @brief train.lib -- faithful 1:1 reimplementation of Train.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\Train.c), the AI-driven ground
 *        hover-train world entity with 5 variants (tr_engine / tr_defense /
 *        tr_container / r_tr_engine / r_tr_cargo).
 *
 * Organised into themed sections: message dispatcher, AI-attach + fire
 * callbacks, audio-loop control, turret aim solvers, per-tick tickers
 * (recoil / bob / fire-callbacks), coach-link chain walk/ping, instance-matrix
 * refresh, death/debris cascade, and the hit-speech callout. All bodies mirror
 * the decompiler pseudocode control flow, FP truncation, and bit-pun accesses.
 */

#include "internal/train_internal.h"

/* ================================================================== */
/*  Message dispatcher                                                 */
/* ================================================================== */

int __cdecl train_HandleMessage_4B0C10(struct message_object *self, uint16_t eventType, void *data)
{
    int TierParam_40108C;             // eax
    float sx;                         // [esp+0h]
    float sx_4;                       // [esp+4h]
    float sx_4a;                      // [esp+4h]
    struct train_def *sx_4b;          // [esp+4h]
    float sx_4c;                      // [esp+4h]
    float X;                          // [esp+8h]
    float Xa;                         // [esp+8h]
    float Xb;                         // [esp+8h]
    float X_4;                        // [esp+Ch]
    struct worldObjects_game_event *deathFx; // [esp+Ch]
    float X_4c;                       // [esp+Ch]
    float X_4d;                       // [esp+Ch]
    float X_4b;                       // [esp+Ch]
    int v18;                          // [esp+14h]
    float v19;                        // [esp+18h]
    int v20;                          // [esp+1Ch]
    float v21;                        // [esp+20h]
    int v22;                          // [esp+24h]
    float v23;                        // [esp+28h]
    int v24;                          // [esp+2Ch]
    float v25;                        // [esp+30h]
    int v26;                          // [esp+34h]
    uint8_t variantKind;              // [esp+44h]
    int m;                            // [esp+5Ch]
    struct train_def *l3dParam;       // [esp+68h]
    int k;                            // [esp+6Ch]
    int *hpPerCraft;                  // [esp+7Ch]
    void *projectileData;             // [esp+80h]
    struct train_aiState *aiState4;   // [esp+84h]
    void *v36;                        // [esp+88h]
    struct train_aiState *aiState3;   // [esp+8Ch]
    math_vec3 outCenterLocal;         // [esp+90h] BYREF
    math_vec3 outUnitDir;             // [esp+9Ch] BYREF
    int v40;                          // [esp+A8h]
    int j;                            // [esp+ACh]
    math_matrix4x3 dst;               // [esp+B0h] BYREF
    int v43;                          // [esp+E0h]
    math_vec3 origin;                 // [esp+E4h] BYREF
    struct train_aiState *aiState2;   // [esp+F0h]
    float t;                          // [esp+F4h]
    struct aiSys_SplineDef *splineDef;// [esp+F8h]
    char *name;                       // [esp+FCh]
    char *variantName = NULL;         // [esp+100h]
    struct train_def *def;            // [esp+104h]
    int i;                            // [esp+108h]
    struct train_aiState *aiState1;   // [esp+10Ch]
    float v53;                        // [esp+110h]
    struct train_state *state;        // [esp+114h]

    state = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            def = (struct train_def *)data;
            if ((self->flagWord & 1) != 0)
                _assert(SIZEOF_TRAIN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FFE04, TRAIN_C_5FFDD4, 1686);
            state->l3dParam = def;
            switch (def->base.base.header.typeCode)
            {
                case 47u:
                    state->variantKind = TRAIN_VARIANT_ENGINE;
                    variantName = (char *)TR_ENGINE_5FFE6C;
                    break;
                case 48u:
                    state->variantKind = TRAIN_VARIANT_DEFENSE;
                    variantName = (char *)TR_DEFENSE_5FFE78;
                    break;
                case 49u:
                    state->variantKind = TRAIN_VARIANT_CONTAINER;
                    variantName = (char *)TR_CONTAINER_5FFE84;
                    break;
                case 52u:
                    state->variantKind = TRAIN_VARIANT_R_ENGINE;
                    variantName = (char *)R_TR_ENGINE_5FFE94;
                    break;
                case 53u:
                    state->variantKind = TRAIN_VARIANT_R_CARGO;
                    variantName = (char *)R_TR_CARGO_5FFEA0;
                    break;
                default:
                    _assert(a0_2, TRAIN_C_5FFE38, 1694);
                    state->variantKind = TRAIN_VARIANT_ENGINE;
                    variantName = (char *)TR_ENGINE_5FFE6C;
                    break;
            }
            state->base.inst = object_LookupAndAllocInstance_4706D7(variantName);
            if (!state->base.inst)
                _assert(TRAIN_INST_NEQ_NULL_5FFEDC, TRAIN_C_5FFEAC, 1718);
            state->base.inst->header.lodDepths = train_LodDepths_5FF908;
            if (state->variantKind == TRAIN_VARIANT_ENGINE)
            {
                state->HatchAnimID = texAnim_LoadAnimation_48C617((char *)TRN_ENG_TOPMAIN_5FFF08,
                                                                  (char *)IMP_STUFF_TRAINHATCH_PATH_5FFEF0);
                if (state->HatchAnimID == 0xFFFF)
                    _assert(TRAIN_HATCHANIMID_NEQ_TEX_ANIM_ERROR_5FFF48, TRAIN_C_5FFF18, 1724);
            }
            state->base.pose.position.x = def->base.base.header.spawnPosition.x;
            state->base.pose.position.y = def->base.base.header.spawnPosition.y;
            state->base.pose.position.z = def->base.base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &state->base.pose,
                def->base.base.header.spawnEulerXYZ.x,
                def->base.base.header.spawnEulerXYZ.y,
                def->base.base.header.spawnEulerXYZ.z);
            state->base.pose.velocity.z = 0.0f;
            state->base.pose.velocity.y = 0.0f;
            state->base.pose.velocity.x = 0.0f;
            v53 = 1.0f / state->base.inst->header.modelData->alpha;
            state->baseScale = v53 * def->base.base.header.scaleXYZ.x;
            X_4 = v53 * def->base.base.header.scaleXYZ.z;
            X = v53 * def->base.base.header.scaleXYZ.y;
            sx_4 = v53 * def->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&state->base.inst->part0.matrix, sx_4, X, X_4);
            math_RotateMatrixX_5686B0(&state->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&state->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&state->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &state->base.inst->part0.matrix,
                state->base.pose.position.x,
                state->base.pose.position.y,
                state->base.pose.position.z);
            state->scaledBoundRadius = state->base.inst->header.modelData->boundingRadius * state->baseScale;
            self->positionPtr = &state->base.pose.position;
            self->target = state->base.inst;
            state->outOfCameraTicks = 0;
            for (i = 0; i < 3; ++i)
            {
                if (train_VariantConfig_5FFAA0[state->variantKind].anchorNameA[i])
                    state->partIdA[i] = object_FindPartByName_471C50(
                                            &state->base.inst->header,
                                            train_VariantConfig_5FFAA0[state->variantKind].anchorNameA[i],
                                            &state->nodeA[i]);
                else
                    state->partIdA[i] = NULL;
                if (train_VariantConfig_5FFAA0[state->variantKind].anchorNameB[i])
                    state->partIdB[i] = object_FindPartByName_471C50(
                                            &state->base.inst->header,
                                            train_VariantConfig_5FFAA0[state->variantKind].anchorNameB[i],
                                            &state->nodeB[i]);
                else
                    state->partIdB[i] = NULL;
                if (train_VariantConfig_5FFAA0[state->variantKind].anchorNameC[i])
                    state->partIdC[i] = object_FindPartByName_471C50(
                                            &state->base.inst->header,
                                            train_VariantConfig_5FFAA0[state->variantKind].anchorNameC[i],
                                            &state->nodeC[i]);
                else
                    state->partIdC[i] = NULL;
            }
            state->msgGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            state->msgGroupIds[1] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[23 - (def->faction != 1)], self);
            state->msgGroupIds[2] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[def->faction != 1 ? 9 : 7], self);
            if (def->extraGroupFlag)
                state->msgGroupIds[3] = message_AddToGroupSorted_46D459(
                                            message_GroupIds_7071A0[13 - (def->faction != 1)], self);
            else
                state->msgGroupIds[3] = -1;
            aiSys_AttachToCraft_40AC10(&state->aiVars, 224, self, (void (__cdecl *)(struct message_object *, void *, int *))train_OnAiAttached_4B2421, 0);
            aiState1 = state->aiVars->typeState;
            v26 = rand() & 0x7F;   /* v28 (renamed to reuse slot) */
            aiState1->bobPhase = (float)fabs((v26 - 64.0) / 320.0);
            aiState1->bobRate = 1.0f;
            aiState1->motorLoopActive = 0;
            aiState1->engineLoopActive = 0;
            name = (char *)def + def->base.pathNameOffset;
            if (*name != 45)
            {
                splineDef = l3d_FindBoxByName_4CBA48(name);
                if (!splineDef)
                    _assert(SPLINE_NEQ_NULL_5FFFA0, TRAIN_C_5FFF70, 1793);
                aiMovement_BeginSplineFollow_403C70(
                    state->aiVars,
                    splineDef,
                    aiState1->moveSpeed,
                    state->l3dParam->base.followParams.aiSplineParam_c,
                    state->l3dParam->base.followParams.aiSplineParam_a,
                    state->l3dParam->base.followParams.aiSplineParam_b,
                    0.0f);
                aiMovement_SetClearModeFlags_4066DC(state->aiVars, 3, 0);
                train_StartEngineLoop_4B29CA(state);
            }
            Xa = train_ShadowConfig_5FF920[state->variantKind].sizeY * state->baseScale;
            sx_4a = train_ShadowConfig_5FF920[state->variantKind].sizeX * state->baseScale;
            state->shadow = shadows_AllocState_48785B(
                                sx_4a,
                                Xa,
                                train_ShadowConfig_5FF920[state->variantKind].shadowTextureId);
            state->shadow->fadeHeight = train_ShadowConfig_5FF920[state->variantKind].fadeHeight;
            state->shadow->axialOffset = train_ShadowConfig_5FF920[state->variantKind].axialOffset * state->baseScale;
            state->shadow->lightSlant = train_ShadowConfig_5FF920[state->variantKind].lightSlant;
            state->shadow->alphaScale = train_ShadowConfig_5FF920[state->variantKind].alphaScale;
            return 1;

        case MSG_EVENT_DESTROY:
            train_StopMotorLoop_4B298E(state);
            train_StopEngineLoop_4B2A79(state);
            if (state->shadow)
                gsys_free_584960(state->shadow);
            deathFx = &state->l3dParam->base.base.deathFx;
            sx_4b = state->l3dParam;
            TierParam_40108C = ai_GetTierParam_40108C(state->aiVars);
            ai_ReleaseLevelObjectSlot_401718(state->aiVars, TierParam_40108C <= 0, &sx_4b->base.base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&state->aiVars);
            object_DisposeInstance_4710E0(&state->base.inst->header);
            return 1;

        case MSG_EVENT_TICK:
            t = *(float *)data;
            aiState2 = state->aiVars->typeState;
            (void)aiState2;
            X_4b = t * 4.0f;
            train_TickRecoilEnvelope_4B49D4(state, X_4b);
            switch (state->state)
            {
                case TRAIN_STATE_INITIAL:
                    state->state = TRAIN_STATE_RUNNING;
                    goto LABEL_41;
                case TRAIN_STATE_RUNNING:
                LABEL_41:
                    l3d_RaycastSplineNodeList_4CC520(
                        &state->base.pose.position.x,
                        t,
                        state->l3dParam->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(state->aiVars, t);
                    train_TickSplineBob_4B5915(state, t);
                    train_RefreshInstMatrix_4B4EE8(state);
                    variantKind = state->variantKind;
                    if (variantKind)
                    {
                        if (variantKind != TRAIN_VARIANT_DEFENSE)
                        {
                            if (variantKind == TRAIN_VARIANT_R_ENGINE)
                            {
                                train_WalkCoachChain_4B4ACE(state);
                                train_PingCoachChain_4B4E00(state);
                            }
                            goto LABEL_71;
                        }
                    }
                    else
                    {
                        train_WalkCoachChain_4B4ACE(state);
                        train_PingCoachChain_4B4E00(state);
                    }
                    if (!state->ionDisabled)
                    {
                        ai_PickTargetFromCategories_401A6A(
                            state->aiVars,
                            state->l3dParam->missionGate_engineHp.flagIdx,
                            state->l3dParam->missionGate_engineHp.counterIdx,
                            t);
                        train_TickTurretAim_4B385E(state, t);
                        train_TickFireCallbacks_4B33F5(state, t);
                    }
                LABEL_71:
                    if (state->l3dParam->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&state->base.pose.position))
                    {
                        if (++state->outOfCameraTicks > 20)
                        {
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                    }
                    else
                    {
                        state->outOfCameraTicks = 0;
                    }
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(state->aiVars);
                    break;

                case TRAIN_STATE_DYING:
                    aiMovement_TickByState_404198(state->aiVars, t);
                    train_TickSplineBob_4B5915(state, t);
                    train_RefreshInstMatrix_4B4EE8(state);
                    if (state->smokeActive)
                    {
                        state->smokeTimer = state->smokeTimer - t;
                        if (!(state->smokeTimer > 0.0f))
                        {
                            state->smokeTimer = (float)((rand() % 4) * (double)0.033333335f);
                            if (--state->deathCounter <= 0)
                            {
                                X_4c = state->scaledBoundRadius * 3.0f;
                                explosions_SpawnFireBurstSized_4C300B(&state->base.pose.position, X_4c);
                                train_PlayDeathBurstSfx_4B2916(&state->base.pose);
                                if (state->variantKind && state->variantKind != TRAIN_VARIANT_R_ENGINE)
                                    train_SwapToDestroyedModel_4B56A5(state);
                                else
                                    state->debrisFlag = 1;
                                if (state->debrisFlag)
                                    state->state = TRAIN_STATE_DEBRIS;
                                else
                                    state->state = TRAIN_STATE_DESTROYED;
                                state->debrisFallSpeed = 0;
                                state->debrisSpinAngle = 0;
                                state->smokeIntervalSeed = (rand() & 1) != 0 ? 2 : 5;
                            }
                            else
                            {
                                origin.x = (float)(((rand() & 0x7F) - 64.0) / 640.0 + (double)state->base.pose.position.x);
                                origin.y = state->base.pose.position.y - 0.60000002f;
                                origin.z = (float)(((rand() & 0x7F) - 64.0) / 64.0 + (double)state->base.pose.position.z);
                                v26 = rand() & 0x7F;
                                v25 = (float)(fabs((v26 - 64.0) / 64.0) + 1.0);
                                explosions_SpawnFireBurstSized_4C300B(&origin, v25);
                                train_PlayProjectileImpactSfx_4B293E(&state->base.pose);
                            }
                        }
                    }
                    else
                    {
                        state->smokeActive = 1;
                        train_SpawnSmokeEmitters_4B5760(state);
                    }
                    goto LABEL_71;

                case TRAIN_STATE_DESTROYED:
                    aiMovement_TickByState_404198(state->aiVars, t);
                    train_TickSplineBob_4B5915(state, t);
                    train_RefreshInstMatrix_4B4EE8(state);
                    if (state->debrisFlag)
                        state->state = TRAIN_STATE_DEBRIS;
                    goto LABEL_71;

                case TRAIN_STATE_DEBRIS:
                    v43 = 0;
                    LOBYTE(v43) = (uint8_t)train_TickDebrisDescent_4B5453(state, t);
                    train_RefreshInstMatrix_4B4EE8(state);
                    if (v43 != 1)
                        goto LABEL_71;
                    v40 = rand() % 5 + 5;
                    for (j = 0; j < v40; ++j)
                    {
                        sx = state->scaledBoundRadius / 2.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&outCenterLocal, &outUnitDir, sx, 90, 0, 0);
                        outCenterLocal.x = outCenterLocal.x + state->base.pose.position.x;
                        outCenterLocal.y = outCenterLocal.y + state->base.pose.position.y;
                        outCenterLocal.z = outCenterLocal.z + state->base.pose.position.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                        v24 = rand() & 0x7F;
                        v23 = (float)(fabs((v24 - 64.0) / (double)213.33333f) + 0.300000011920929);
                        v22 = rand() & 0x7F;
                        v21 = (float)(fabs((v22 - 64.0) / (double)25.6f) + 2.0);
                        v20 = rand() & 0x7F;
                        v19 = (float)(fabs((v20 - 64.0) / 32.0 * 5.0) + 20.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&outCenterLocal, &outUnitDir, v19, v21, v23);
                    }
                    sfxJens_SpawnWaterMistEmitter_483197(&state->base.pose.position, 0xFFFFu, 2.0f, 1.5f, 1.2f, 0.80000001f);
                    memcpy(&dst, state, 0x30u);
                    sfxJens_GetTargetBoundsAtMessage_4842B8(self->Id, (math_vec3 *)&dst.m[9], &outCenterLocal);
                    dst.m[0] = dst.m[0] + outCenterLocal.x;
                    dst.m[1] = dst.m[1] + outCenterLocal.y;
                    dst.m[2] = dst.m[2] + outCenterLocal.z;
                    Xb = state->scaledBoundRadius * 1.1f;
                    sx_4c = state->scaledBoundRadius * 0.69999999f;
                    sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &dst, 0, sx_4c, Xb, 0.5f);
                    X_4d = state->scaledBoundRadius * 3.5f;
                    explosions_SpawnFireBurstSized_4C300B(&state->base.pose.position, X_4d);
                    train_PlayDeathBurstSfx_4B2916(&state->base.pose);
                    message_DestroyObject_46E051(self->Id);
                    return 1;

                default:
                    goto LABEL_71;
            }
            return 1;

        case MSG_EVENT_RENDER:
            v36 = data;
            aiState3 = state->aiVars->typeState;
            if (aiState3->motorLoopActive)
                snd_Update3DSource_58A620(&aiState3->audioMotor, &state->base.pose.position, &state->base.pose.velocity, 0x6Eu);
            if (aiState3->engineLoopActive)
                snd_Update3DSource_58A620(
                    &aiState3->audioEngine,
                    &state->base.pose.position,
                    &state->base.pose.velocity,
                    aiState3->engineDebounceTimer);
            object_QueueIfVisible_4715B2(*(struct hal_scene_view **)v36, &state->base.inst->header,
                                         &state->base.pose.position, state->scaledBoundRadius);
            if (state->shadow)
                shadows_TickAndProject_487B58(
                    (struct hal_scene_node **)((struct hal_scene_view **)v36)[2],
                    ((struct hal_scene_view **)v36)[0],
                    &state->base.pose,
                    state->shadow);
            return 1;

        case MSG_EVENT_HIT:
            projectileData = data;
            aiState4 = state->aiVars->typeState;
            (void)aiState4;
            train_OnHitPlaySpeech_4B59A0(state, (uint16_t *)data);
            v18 = *((uint16_t *)data + 2);
            if (v18 == 11)
            {
                if (*((uint16_t *)projectileData + 1) == self->Id)
                    goto LABEL_118;
            }
            else if (v18 == 12)
            {
                if (*((int *)projectileData + 2))
                {
                    sfxJens_OffsetHitPointAlongNormal_485543((float *)*((int *)projectileData + 2), 0, &outCenterLocal, 0.050000001f);
                    explosions_SpawnIonFlashSmall_4C3068(&outCenterLocal, 0.40000001f);
                }
                train_PlayIonImpactSfx_4B2966(&state->base.pose);
                if (ai_GetFaction_4019AF(state->aiVars) == 1 && !game_CutsceneActive_7041CF)
                    nop_NonArcadeHook_48AEEF();
                hpPerCraft = state->l3dParam->hpPerCraft;
                if (!state->ionDisabled)
                {
                    hpPerCraft[game_DifficultyIndex_705508] -= *((uint16_t *)projectileData + 3);
                    if (hpPerCraft[game_DifficultyIndex_705508] <= 0)
                    {
                        state->ionDisabled = 1;
                        worldObjects_ApplyGameEvent_4C1717(
                            state->l3dParam->killCreditAux2.flagId,
                            state->l3dParam->killCreditAux2.flagValue,
                            state->l3dParam->killCreditAux2.counterAId,
                            state->l3dParam->killCreditAux2.counterADelta,
                            state->l3dParam->killCreditAux2.counterBId,
                            state->l3dParam->killCreditAux2.counterBDelta);
                        for (k = 0; k < 6; ++k)
                            sfxJens_SpawnIonImpact_4844CE(0, self->Id, 0.40000001f, 1);
                    }
                }
                goto LABEL_118;
            }
            if (ai_GetTierParam_40108C(state->aiVars) > 0)
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(projectileData);
                train_PlayProjectileImpactSfx_4B293E(&state->base.pose);
                if (state->variantKind
                    || (!state->l3dParam->missionGate_hpDefense.flagIdx
                        || mission_GameSystemFlags_70547F[state->l3dParam->missionGate_hpDefense.flagIdx])
                       && (!state->l3dParam->missionGate_hpDefense.counterIdx
                        || mission_Counters_70525C[state->l3dParam->missionGate_hpDefense.counterIdx] >= state->l3dParam->missionGate_hpDefense.threshold))
                {
                    if (state->variantKind != TRAIN_VARIANT_R_ENGINE
                        || ((l3dParam = state->l3dParam, !l3dParam->missionGate_engineHp.flagIdx)
                            || mission_GameSystemFlags_70547F[l3dParam->missionGate_engineHp.flagIdx])
                           && (!l3dParam->missionGate_engineHp.counterIdx
                            || mission_Counters_70525C[l3dParam->missionGate_engineHp.counterIdx] >= l3dParam->missionGate_engineHp.threshold))
                    {
                        train_null_4B5910(state);
                        if (ai_GetFaction_4019AF(state->aiVars) == 1 && !game_CutsceneActive_7041CF)
                            nop_NonArcadeHook_48AEEF();
                        if (ai_SubtractTierParam_4010BD(state->aiVars, *((uint16_t *)projectileData + 3)) <= 0)
                        {
                            state->state = TRAIN_STATE_DYING;
                            state->deathCounter = (int8_t)(rand() % 8 + 10);
                            state->smokeActive = 0;
                            state->smokeTimer = 0.0f;
                            message_RemoveFromGroup_46D679(state->msgGroupIds[0], self);
                            if ((uint16_t)state->msgGroupIds[3] != 0xFFFF)
                                message_RemoveFromGroup_46D679(state->msgGroupIds[3], self);
                            worldObjects_ApplyGameEvent_4C1717(
                                state->l3dParam->base.base.deathFx.flagId,
                                state->l3dParam->base.base.deathFx.flagValue,
                                state->l3dParam->base.base.deathFx.counterAId,
                                state->l3dParam->base.base.deathFx.counterADelta,
                                state->l3dParam->base.base.deathFx.counterBId,
                                state->l3dParam->base.base.deathFx.counterBDelta);
                            ai_CountEnemyDestroyed_403BB9(self);
                            ai_TargetingClearLockState_40262E(state->aiVars);
                            ai_MarkMessageUntargetable_402644(self);
                            train_StopMotorLoop_4B298E(state);
                            train_StopEngineLoop_4B2A79(state);
                        }
                    }
                }
            }
        LABEL_118:
            if (*(uint16_t *)projectileData != 0xFFFF)
                message_DestroyObject_46E051(*(uint16_t *)projectileData);
            return 1;

        case MSG_EVENT_HIT | MSG_EVENT_DESTROY:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;

        case MSG_EVENT_COMMAND:
            switch (*((char *)data + 24))
            {
                case 1:
                    aiMovement_RequestPathSwitch_40667C(
                        state->aiVars,
                        *(const float *)data,
                        *((const uint8_t *)data + 9),
                        *((const uint8_t *)data + 10),
                        *((const uint8_t *)data + 8),
                        *((int *)data + 1));
                    break;
                case 5:
                    if ((state->variantKind == TRAIN_VARIANT_ENGINE || state->variantKind == TRAIN_VARIANT_R_ENGINE)
                        && state->coachSealedFlag)
                    {
                        for (m = 0; m < state->numCoachLinks; ++m)
                        {
                            if (state->linkActive[m] == 1)
                                message_PingTarget_46D80A(state->LinkID[m], MSG_EVENT_COMMAND, data);
                        }
                    }
                    aiMovement_RequestSpeedChange_406749(
                        state->aiVars,
                        *((float *)data + 1),
                        *((float *)data + 2),
                        *((float *)data + 3),
                        *((const uint8_t *)data + 16));
                    break;
                case 8:
                    if (ai_GetTierParam_40108C(state->aiVars) > 0)
                    {
                        message_RemoveFromGroup_46D679(state->msgGroupIds[1], self);
                        state->msgGroupIds[1] = message_AddToGroupSorted_46D459(
                                                    message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                        message_RemoveFromGroup_46D679(state->msgGroupIds[2], self);
                        state->msgGroupIds[2] = message_AddToGroupSorted_46D459(
                                                    message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                        if ((uint16_t)state->msgGroupIds[3] != 0xFFFF)
                        {
                            message_RemoveFromGroup_46D679(state->msgGroupIds[3], self);
                            if (state->l3dParam->extraGroupFlag)
                                state->msgGroupIds[3] = message_AddToGroupSorted_46D459(
                                                            message_GroupIds_7071A0[13 - (*(int *)data != 1)],
                                                            self);
                        }
                        ai_SetFaction_401954(state->aiVars, *(int *)data);
                    }
                    break;
                case 0xA:
                    state->debrisFlag = 1;
                    break;
                default:
                    return 1;
            }
            return 1;

        default:
            return 1;
    }
}

/* ================================================================== */
/*  AI-attach + variant fire behaviour callbacks                      */
/* ================================================================== */


void __cdecl train_OnAiAttached_4B2421(struct message_object *self, struct train_aiState *user)
{
    uint8_t variantKind;         // [esp+0h]
    struct train_def *l3dParam;  // [esp+4h]
    int i;                       // [esp+8h]
    struct train_state *vars;    // [esp+Ch]

    vars = self->vars;
    l3dParam = vars->l3dParam;
    vars->state = TRAIN_STATE_INITIAL;
    for (i = 0; i < 3; ++i)
    {
        vars->turretYaw[i] = 0.0f;
        vars->turretPitch[i] = 0.0f;
        user->recoilTime[i] = 1.0f;
        user->recoilOffset[i] = 0.0f;
    }
    vars->missileAnchorCycle = 0;
    user->hatchOpenSearchActive = 0;
    user->moveSpeed = vars->l3dParam->base.followParams.moveSpeed;
    if (!(user->moveSpeed > 0.0f))
        _assert(USER_MOVESPEED_GT_ZERO_5FFFE0, TRAIN_C_5FFFB0, 300);
    vars->debrisFlag = 0;
    vars->ionDisabled = 0;
    ai_LoadOrCacheTierParam_401000(vars->aiVars, &vars->l3dParam->base.base.hitPoints, &vars->l3dParam->base.base.header);
    ai_SetFaction_401954(vars->aiVars, vars->l3dParam->faction);
    variantKind = vars->variantKind;
    if (variantKind)
    {
        if (variantKind == TRAIN_VARIANT_DEFENSE)
        {
            user->trackingSpeed = vars->l3dParam->perCraftTrackingSpeed[game_DifficultyIndex_705508];
            if (!(user->trackingSpeed > 0.0f))
                _assert(USER_TRACKINGSPEED_GT_ZERO_600074, TRAIN_C_600044, 329);
            ai_BeginTargetSearch_4019BE(
                vars->aiVars,
                ((const float *)&vars->l3dParam->missionGate_engineHp.threshold)[game_DifficultyIndex_705508],
                ((const float *)&vars->l3dParam->numLnkCoachLinks_defense)[game_DifficultyIndex_705508],
                vars->l3dParam->perCraftAimAngleA[game_DifficultyIndex_705508],
                vars->l3dParam->perCraftAimAngleB[game_DifficultyIndex_705508]);
            ai_RegisterBehaviorCallback_402761(
                vars->aiVars,
                l3dParam->behaviorCallbackPrimary_intervalBase,
                l3dParam->behaviorCallbackPrimary_intervalAfterTrigger,
                l3dParam->behaviorCallbackPrimary_intervalJitterScale,
                l3dParam->behaviorCallbackPrimary_cooldownStart,
                (int (__cdecl *)(struct message_object *, int))train_DefenseFirePrimary_4B2E96,
                0,
                train_AnchorSpread_5FF9B0[vars->variantKind][3].x,
                15.0f,
                0.0f);
            ai_RegisterBehaviorCallback_402761(
                vars->aiVars,
                l3dParam->behaviorCallbackPrimary_intervalBase,
                l3dParam->behaviorCallbackPrimary_intervalAfterTrigger,
                l3dParam->behaviorCallbackPrimary_intervalJitterScale,
                l3dParam->behaviorCallbackPrimary_cooldownStart,
                (int (__cdecl *)(struct message_object *, int))train_DefenseFireSecondary_4B323A,
                1,
                train_AnchorSpread_5FF9B0[vars->variantKind][3].y,
                15.0f,
                0.0f);
            ai_InitBehaviorCallbackSlot_402672(
                &user->missileCallback,
                l3dParam->behaviorCallbackMissile_intervalBase,
                l3dParam->behaviorCallbackMissile_intervalAfterTrigger,
                l3dParam->behaviorCallbackMissile_intervalJitterScale,
                l3dParam->behaviorCallbackMissile_cooldownStart,
                train_DefenseFireMissile_4B3251,
                train_AnchorSpread_5FF9B0[vars->variantKind][3].z,
                50.0f,
                0.0f);
        }
        else if (variantKind == TRAIN_VARIANT_R_ENGINE)
        {
            vars->coachReadyCounter = 3;
            vars->coachSealedFlag = 0;
            train_RebelLastSpeechTime_64C3F8 = 0.0f;
        }
    }
    else
    {
        user->trackingSpeed = vars->l3dParam->perCraftTrackingSpeed[game_DifficultyIndex_705508];
        if (!(user->trackingSpeed > 0.0f))
            _assert(USER_TRACKINGSPEED_GT_ZERO_600028, TRAIN_C_5FFFF8, 313);
        ai_BeginTargetSearch_4019BE(
            vars->aiVars,
            ((const float *)&vars->l3dParam->missionGate_engineHp.threshold)[game_DifficultyIndex_705508],
            ((const float *)&vars->l3dParam->numLnkCoachLinks_defense)[game_DifficultyIndex_705508],
            vars->l3dParam->perCraftAimAngleA[game_DifficultyIndex_705508],
            vars->l3dParam->perCraftAimAngleB[game_DifficultyIndex_705508]);
        ai_RegisterBehaviorCallback_402761(
            vars->aiVars,
            l3dParam->behaviorCallbackPrimary_intervalBase,
            l3dParam->behaviorCallbackPrimary_intervalAfterTrigger,
            l3dParam->behaviorCallbackPrimary_intervalJitterScale,
            l3dParam->behaviorCallbackPrimary_cooldownStart,
            (int (__cdecl *)(struct message_object *, int))train_EngineFirePrimary_4B2AB5,
            0,
            train_AnchorSpread_5FF9B0[vars->variantKind][3].x,
            15.0f,
            0.0f);
        ai_RegisterBehaviorCallback_402761(
            vars->aiVars,
            l3dParam->behaviorCallbackPrimary_intervalBase,
            l3dParam->behaviorCallbackPrimary_intervalAfterTrigger,
            l3dParam->behaviorCallbackPrimary_intervalJitterScale,
            l3dParam->behaviorCallbackPrimary_cooldownStart,
            (int (__cdecl *)(struct message_object *, int))train_EngineFireSecondary_4B2C02,
            1,
            train_AnchorSpread_5FF9B0[vars->variantKind][3].y,
            15.0f,
            0.0f);
        ai_InitBehaviorCallbackSlot_402672(
            &user->missileCallback,
            l3dParam->behaviorCallbackMissile_intervalBase,
            l3dParam->behaviorCallbackMissile_intervalAfterTrigger,
            l3dParam->behaviorCallbackMissile_intervalJitterScale,
            l3dParam->behaviorCallbackMissile_cooldownStart,
            train_EngineFireMissile_4B2D49,
            train_AnchorSpread_5FF9B0[vars->variantKind][3].z,
            50.0f,
            0.0f);
        vars->coachReadyCounter = 3;
        vars->coachSealedFlag = 0;
        train_ImpLastSpeechTime_64C3FC = 0.0f;
    }
}

void __cdecl train_PlayDeathBurstSfx_4B2916(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.5f, 0, 35, 0x7Du, 0x50u);
}

void __cdecl train_PlayProjectileImpactSfx_4B293E(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.40000001f, 0, 42, 0x6Eu, 0x50u);
}

void __cdecl train_PlayIonImpactSfx_4B2966(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 18.0f, 0.30000001f, 0, 53, 0x78u, 0x50u);
}

/* ================================================================== */
/*  Audio-loop control                                                */
/* ================================================================== */

void __cdecl train_StopMotorLoop_4B298E(struct train_state *self)
{
    struct train_aiState *scratch;

    scratch = self->aiVars->typeState;
    if (scratch->motorLoopActive == 1)
    {
        scratch->motorLoopActive = 0;
        snd_StopSource_58ADA8(&scratch->audioMotor);
    }
}

void __cdecl train_StartEngineLoop_4B29CA(struct train_state *self)
{
    uint8_t variantKind;
    struct train_aiState *scratch;

    scratch = self->aiVars->typeState;
    variantKind = self->variantKind;
    if (variantKind == TRAIN_VARIANT_ENGINE || variantKind == TRAIN_VARIANT_R_ENGINE)
    {
        scratch->engineLoopActive = 1;
        scratch->engineDebounceTimer = 120;
        snd_StartLoopSource3D_58AD55(
            &scratch->audioEngine,
            &self->base.pose.position,
            &self->base.pose.velocity,
            10.0f,
            0.60000002f,
            15,
            69,
            1u,
            0x78u,
            0);
    }
}

void __cdecl train_StopEngineLoop_4B2A79(struct train_state *self)
{
    struct train_aiState *scratch;

    scratch = self->aiVars->typeState;
    if (scratch->engineLoopActive == 1)
    {
        scratch->engineLoopActive = 0;
        snd_StopSource_58ADA8(&scratch->audioEngine);
    }
}

void __cdecl train_StartMotorLoop_4B441A(struct train_state *self)
{
    struct train_aiState *scratch;

    scratch = self->aiVars->typeState;
    if (!scratch->motorLoopActive)
    {
        scratch->motorLoopActive = 1;
        snd_StartLoopSource3D_58AD55(
            &scratch->audioMotor,
            &self->base.pose.position,
            &self->base.pose.velocity,
            8.0f,
            0.1f,
            7,
            39,
            1u,
            0x6Eu,
            0x28u);
    }
}

/* ================================================================== */
/*  ENGINE-variant fire callbacks                                     */
/* ================================================================== */

int __cdecl train_EngineFirePrimary_4B2AB5(struct message_object *self, int itemIdx)
{
    float maxAngleSec;                 // [esp+0h]
    struct math_pose dst;     // [esp+4h] BYREF
    struct train_state *state;         // [esp+34h]
    float guidedTargetMsgIdAsFloat;    // [esp+38h] BYREF
    struct train_aiState *aiState;     // [esp+3Ch]

    state = self->vars;
    aiState = state->aiVars->typeState;
    object_GetAnchorTransform_471F3F(state->base.inst, aA_10, itemIdx, &dst.position, 0, 0);
    if (itemIdx != 3)
    {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.033333335f, 0);
        if (!itemIdx)
            aiState->recoilTime[0] = 0.0f;
    }
    maxAngleSec = state->l3dParam->perCraftMaxTurnAngleSec[game_DifficultyIndex_705508];
    if (maxAngleSec < 0.0f || maxAngleSec > 0.0f)
        ai_TurnAxesTowardTarget_402B49(
            state->aiVars,
            (math_pose *)&dst.position,
            train_AnchorSpread_5FF9B0[state->variantKind][3].x,
            maxAngleSec);
    if (ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1)
    {
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            train_AnchorSpread_5FF9B0[state->variantKind],
            0,
            train_AnchorSpread_5FF9B0[state->variantKind][3].x,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 15.0f, 0.31f, 0, 29, 0x6Eu, 0x28u);
    }
    return 0;
}

int __cdecl train_EngineFireSecondary_4B2C02(struct message_object *self, int itemIdx)
{
    float maxAngleSec;                 // [esp+0h]
    struct math_pose dst;     // [esp+4h] BYREF
    struct train_state *state;         // [esp+34h]
    float guidedTargetMsgIdAsFloat;    // [esp+38h] BYREF
    struct train_aiState *aiState;     // [esp+3Ch]

    state = self->vars;
    aiState = state->aiVars->typeState;
    object_GetAnchorTransform_471F3F(state->base.inst, aB_11, itemIdx, &dst.position, 0, 0);
    if (!itemIdx)
    {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.033333335f, 1);
        aiState->recoilTime[1] = 0.0f;
    }
    maxAngleSec = state->l3dParam->perCraftMaxTurnAngleSec[game_DifficultyIndex_705508];
    if (maxAngleSec < 0.0f || maxAngleSec > 0.0f)
        ai_TurnAxesTowardTarget_402B49(
            state->aiVars,
            (math_pose *)&dst.position,
            train_AnchorSpread_5FF9B0[state->variantKind][3].y,
            maxAngleSec);
    if (ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 1, &guidedTargetMsgIdAsFloat) == 1)
    {
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &train_AnchorSpread_5FF9B0[state->variantKind][1],
            0,
            train_AnchorSpread_5FF9B0[state->variantKind][3].y,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 15.0f, 0.30000001f, 0, 13, 0x6Eu, 0x28u);
    }
    return 0;
}

int __cdecl train_EngineFireMissile_4B2D49(struct message_object *self, int subCounter)
{
    (void)subCounter;
    struct weapons_ProjectileCommand a3;    // [esp+0h] BYREF
    uint16_t a1;                            // [esp+20h]
    struct math_pose dst;          // [esp+24h] BYREF
    struct train_state *state;              // [esp+54h]
    float guidedTargetMsgIdAsFloat;         // [esp+58h] BYREF
    struct train_aiState *scratch;          // [esp+5Ch]

    state = self->vars;
    scratch = state->aiVars->typeState;
    object_GetAnchorTransform_471F3F(state->base.inst, aC_0, state->missileAnchorCycle, &dst.position, 0, 0);
    state->missileAnchorCycle = (state->missileAnchorCycle + 1) % 5;
    if (ai_TestForwardLineForFactionHit_403509(
            state->aiVars,
            &dst.position,
            (int)(intptr_t)&scratch->missileCallback,
            &guidedTargetMsgIdAsFloat) == 1)
    {
        a3.command = 0;
        a3.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(state->aiVars);
        a3.trackingPeriod = 0.033333335f;
        a3.maxActiveTime = 5.0f;
        a3.lockParam0C = 6.0f;
        a3.lockParam10 = 10.0f;
        a3.trackingMode = 1;
        a1 = ai_FireProjectile_402A26(
                 state->aiVars,
                 WPN_TYPE_MISSILE_HEAVY,
                 &dst,
                 0,
                 0,
                 train_AnchorSpread_5FF9B0[state->variantKind][3].z,
                 guidedTargetMsgIdAsFloat);
        if (a1 != 0xFFFF)
            message_PingTarget_46D80A(a1, MSG_EVENT_PROJECTILE_COMMAND, &a3);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 15.0f, 0.30000001f, 0, 48, 0x6Eu, 0x28u);
    }
    return 0;
}

/* ================================================================== */
/*  DEFENSE-variant fire callbacks                                    */
/* ================================================================== */

int __cdecl train_DefenseFirePrimary_4B2E96(struct message_object *self, int itemIdx)
{
    return train_DefenseFireDualAnchor_4B2EAD(self, itemIdx, 0);
}

int __cdecl train_DefenseFireDualAnchor_4B2EAD(struct message_object *self, int itemIdx, int isSecondary)
{
    bool v4;                          // [esp+0h]
    bool v5;                          // [esp+4h]
    math_vec3 axisX;                  // [esp+10h]
    float maxAngleSec;                // [esp+1Ch]
    bool v8;                          // [esp+20h]
    float outClippedDist = 0.0f;      // [esp+24h] BYREF
    float guidedTargetMsgIdAsFloat;   // [esp+28h] BYREF
    struct math_pose axes;   // [esp+2Ch] BYREF
    struct math_pose dst;    // [esp+5Ch] BYREF
    struct train_state *state;        // [esp+8Ch]
    struct train_aiState *scratch;    // [esp+90h]
    math_matrix4x3 outMatrix;         // [esp+94h] BYREF

    (void)itemIdx;
    state = self->vars;
    scratch = state->aiVars->typeState;
    if (isSecondary)
        object_GetAnchorTransform_471F3F(state->base.inst, aB_12, 0, &dst.position, &outMatrix, 0);
    else
        object_GetAnchorTransform_471F3F(state->base.inst, aA_11, 0, &dst.position, &outMatrix, 0);
    if (isSecondary)
        object_GetAnchorTransform_471F3F(state->base.inst, aB_13, 1, &axes.position, &outMatrix, 1);
    else
        object_GetAnchorTransform_471F3F(state->base.inst, aA_12, 1, &axes.position, &outMatrix, 1);
    maxAngleSec = state->l3dParam->perCraftMaxTurnAngleSec[game_DifficultyIndex_705508];
    if (maxAngleSec < 0.0f || maxAngleSec > 0.0f)
    {
        ai_TurnAxesTowardTarget_402B49(
            state->aiVars,
            (math_pose *)&dst.position,
            *(&train_AnchorSpread_5FF9B0[state->variantKind][3].x + isSecondary),
            maxAngleSec);
        ai_TurnAxesTowardTarget_402B49(
            state->aiVars,
            (math_pose *)&axes.position,
            *(&train_AnchorSpread_5FF9B0[state->variantKind][3].x + isSecondary),
            maxAngleSec);
    }
    if (isSecondary)
    {
        axisX = state->base.pose.axisX;
        state->base.pose.axisX.x = axisX.x * -1.0f;
        state->base.pose.axisX.y = state->base.pose.axisX.y * -1.0f;
        state->base.pose.axisX.z = state->base.pose.axisX.z * -1.0f;
        v4 = ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 1, &guidedTargetMsgIdAsFloat) == 1
          && ai_TestForwardLineForFactionHit_403509(state->aiVars, &axes.position, 1, &outClippedDist) == 1;
        v8 = v4;
        state->base.pose.axisX = axisX;
    }
    else
    {
        v5 = ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1
          && ai_TestForwardLineForFactionHit_403509(state->aiVars, &axes.position, 0, &outClippedDist) == 1;
        v8 = v5;
    }
    if (v8)
    {
        scratch->recoilTime[isSecondary] = 0.0f;
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &train_AnchorSpread_5FF9B0[state->variantKind][isSecondary],
            0,
            *(&train_AnchorSpread_5FF9B0[state->variantKind][3].x + isSecondary),
            guidedTargetMsgIdAsFloat);
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &axes,
            &train_AnchorSpread_5FF9B0[state->variantKind][isSecondary],
            0,
            *(&train_AnchorSpread_5FF9B0[state->variantKind][3].x + isSecondary),
            outClippedDist);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 15.0f, 0.30000001f, 0, 13, 0x6Eu, 0x28u);
    }
    return 0;
}

int __cdecl train_DefenseFireSecondary_4B323A(struct message_object *self, int itemIdx)
{
    return train_DefenseFireDualAnchor_4B2EAD(self, itemIdx, 1);
}

int __cdecl train_DefenseFireMissile_4B3251(struct message_object *self, int subCounter)
{
    (void)subCounter;
    math_vec3 axisX;                  // [esp+4h]
    float maxAngleSec;                // [esp+10h]
    char v4;                          // [esp+14h]
    struct math_pose dst;    // [esp+18h] BYREF
    struct train_state *state;        // [esp+48h]
    float guidedTargetMsgIdAsFloat;   // [esp+4Ch] BYREF
    struct train_aiState *aiState;    // [esp+50h]

    state = self->vars;
    aiState = state->aiVars->typeState;
    axisX = state->base.pose.axisX;
    state->base.pose.axisX.x = axisX.x * -1.0f;
    state->base.pose.axisX.y = state->base.pose.axisX.y * -1.0f;
    state->base.pose.axisX.z = state->base.pose.axisX.z * -1.0f;
    object_GetAnchorTransform_471F3F(state->base.inst, aC_1, state->missileAnchorCycle, &dst.position, 0, 0);
    maxAngleSec = state->l3dParam->perCraftMaxTurnAngleSec[game_DifficultyIndex_705508];
    if (maxAngleSec < 0.0f || maxAngleSec > 0.0f)
        ai_TurnAxesTowardTarget_402B49(
            state->aiVars,
            (math_pose *)&dst.position,
            train_AnchorSpread_5FF9B0[state->variantKind][3].z,
            maxAngleSec);
    v4 = ai_TestForwardLineForFactionHit_403509(
             state->aiVars,
             &dst.position,
             (int)(intptr_t)&aiState->missileCallback,
             &guidedTargetMsgIdAsFloat);
    state->base.pose.axisX = axisX;
    state->missileAnchorCycle ^= 1u;
    if (v4 == 1)
    {
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_MISSILE_HEAVY,
            &dst,
            0,
            0,
            train_AnchorSpread_5FF9B0[state->variantKind][3].z,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 15.0f, 0.30000001f, 0, 48, 0x6Eu, 0x28u);
    }
    return 0;
}

/* ================================================================== */
/*  Per-tick tickers                                                  */
/* ================================================================== */

void __cdecl train_TickFireCallbacks_4B33F5(struct train_state *self, float dt)
{
    int8_t hatchAnimState;            // [esp+8h]
    uint8_t v3;                       // [esp+10h]
    uint8_t variantKind;              // [esp+14h]
    math_vec3 axisX;                  // [esp+18h]
    math_matrix4x3 m;                 // [esp+24h] BYREF
    int v7;                           // [esp+54h]
    math_vec3 v8[4];                  // [esp+58h] BYREF
    int i;                            // [esp+88h]
    struct train_aiState *aiState;    // [esp+8Ch]

    variantKind = self->variantKind;
    if (variantKind >= TRAIN_VARIANT_CONTAINER && variantKind <= TRAIN_VARIANT_R_CARGO)
        return;
    aiState = self->aiVars->typeState;
    for (i = 0; i < (self->variantKind != TRAIN_VARIANT_ENGINE) + 2; ++i)
    {
        if (ai_HasValidTarget_40217A(self->aiVars) != 1)
            continue;
        v7 = 0;
        LOBYTE(v7) = 0;
        qmemcpy(v8, self, sizeof(v8));
        math_SetRotationMatrixX_568740(&m, self->turretPitch[i]);
        math_RotateMatrixY_568790(&m, self->turretYaw[i]);
        math_TransformPoint_568950(&m, &v8[1], &self->base.pose.axisX);
        math_TransformPoint_568950(&m, &v8[2], &self->base.pose.axisY);
        v3 = self->variantKind;
        if (v3)
        {
            if (v3 != TRAIN_VARIANT_DEFENSE)
                continue;
            if (i)
            {
                axisX = self->base.pose.axisX;
                self->base.pose.axisX.x = axisX.x * -1.0f;
                self->base.pose.axisX.y = self->base.pose.axisX.y * -1.0f;
                self->base.pose.axisX.z = self->base.pose.axisX.z * -1.0f;
                LOBYTE(v7) = (uint8_t)ai_TargetInCustomCone_40242D(
                                 self->aiVars,
                                 self->l3dParam->perCraftConeOuter[game_DifficultyIndex_705508],
                                 self->l3dParam->perCraftConeInner[game_DifficultyIndex_705508]);
                self->base.pose.axisX = axisX;
                goto LABEL_17;
            }
        }
        else if (i)
        {
            if (i == 1)
                LOBYTE(v7) = (uint8_t)ai_TargetInCustomCone_40242D(
                                 self->aiVars,
                                 self->l3dParam->perCraftConeOuter[game_DifficultyIndex_705508],
                                 self->l3dParam->perCraftConeInner[game_DifficultyIndex_705508]);
            goto LABEL_17;
        }
        LOBYTE(v7) = (uint8_t)ai_TargetInSecondaryCone_402230(self->aiVars);
    LABEL_17:
        if (v7 == 1)
        {
            if (i)
            {
                if (i == 1)
                {
                    ai_TickBehaviorCallbackByIdx_4029DF(self->aiVars, dt, 0, 1);
                }
                else if (i == 2)
                {
                    ai_TickBehaviorCallback_4027BC(self->aiVars, &aiState->missileCallback, dt, 0); /* 0x4B367E: push 0 */
                }
            }
            else
            {
                ai_TickBehaviorCallbackByIdx_4029DF(self->aiVars, dt, 0, 0);
            }
        }
        qmemcpy(self, v8, 0x30u);
    }
    if (self->variantKind == TRAIN_VARIANT_ENGINE
        && (!self->l3dParam->missionGate_cone.flagIdx
            || mission_GameSystemFlags_70547F[self->l3dParam->missionGate_cone.flagIdx])
        && (!self->l3dParam->missionGate_cone.counterIdx
            || mission_Counters_70525C[self->l3dParam->missionGate_cone.counterIdx] >= self->l3dParam->missionGate_cone.threshold))
    {
        if (!aiState->hatchOpenSearchActive)
        {
            aiState->hatchOpenSearchActive = 1;
            ai_BeginTargetSearch_4019BE(
                self->aiVars,
                180.0f,
                ((const float *)&self->l3dParam->numLnkCoachLinks_defense)[game_DifficultyIndex_705508],
                self->l3dParam->perCraftAimAngleA[game_DifficultyIndex_705508],
                self->l3dParam->perCraftAimAngleB[game_DifficultyIndex_705508]);
            texAnim_SetAnimParams_48C451(self->HatchAnimID, 5000.0f, 0);
            self->hatchAnimState = 0;
        }
        hatchAnimState = self->hatchAnimState;
        if (hatchAnimState == 3)
        {
            texAnim_SetAnimSpeed_48C4B3(self->HatchAnimID, 0.0f);
            ++self->hatchAnimState;
        }
        else if (hatchAnimState != 4)
        {
            ++self->hatchAnimState;
        }
        ai_TickBehaviorCallback_4027BC(self->aiVars, &aiState->missileCallback, dt, 0); /* 0x4B367E: push 0 */
    }
}

void __cdecl train_TickTurretAim_4B385E(struct train_state *self, float dt)
{
    double v3;                        // st7
    double v4;                        // st7
    double v5;                        // st7
    double v6;                        // st7
    double v7;                        // st7
    double v8;                        // st7
    float v9;                         // [esp+0h]
    float xa;                         // [esp+0h]
    float xb;                         // [esp+0h]
    float xc;                         // [esp+0h]
    float xd;                         // [esp+0h]
    bool v14;                         // [esp+8h]
    bool v15;                         // [esp+Ch]
    uint8_t variantKind;              // [esp+18h]
    math_vec3 a1;                     // [esp+1Ch] BYREF
    math_quat v18;                    // [esp+28h] BYREF
    math_matrix4x3 m;                 // [esp+38h] BYREF
    math_vec3 v20;                    // [esp+68h] BYREF
    math_vec3 a2;                     // [esp+74h] BYREF
    float v22;                        // [esp+80h]
    int v23;                          // [esp+84h]
    math_vec3 axis;                   // [esp+88h] BYREF
    math_quat q;                      // [esp+94h] BYREF
    math_vec3 a3;                     // [esp+A4h] BYREF
    math_vec3 dst;                    // [esp+B0h] BYREF
    float *src;                       // [esp+BCh]
    struct math_vec3 v29[4];          // [esp+C0h] BYREF
    float degrees;                    // [esp+F0h]
    math_vec3 axisX;                  // [esp+F4h]
    math_matrix4x3 matrix;            // [esp+100h] BYREF
    int v33;                          // [esp+130h]
    math_matrix4x3 v34;               // [esp+134h] BYREF
    int i;                            // [esp+164h]
    struct train_aiState *aiState;    // [esp+168h]

    aiState = self->aiVars->typeState;
    variantKind = self->variantKind;
    if (variantKind < TRAIN_VARIANT_CONTAINER || variantKind > TRAIN_VARIANT_R_CARGO)
    {
        if (self->variantKind == TRAIN_VARIANT_ENGINE)
            {
                train_TickTurretAimEngine_4B4473(self, dt);
                return;
            }
        for (i = 0; ; ++i)
        {
            if (i >= 3)
                return;
            math_BuildMatrix4x3FromPose_46F260(&matrix, &self->base.pose, 1.0f);
            math_InvertMatrix4x3_568400(&v34, &matrix);
            if (self->variantKind != TRAIN_VARIANT_DEFENSE)
                return;
            if (i)
            {
                if (i <= 0 || i > 2)
                    goto LABEL_6;
                axisX = self->base.pose.axisX;
                self->base.pose.axisX.x = self->base.pose.axisX.x * -1.0f;
                self->base.pose.axisX.y = self->base.pose.axisX.y * -1.0f;
                self->base.pose.axisX.z = self->base.pose.axisX.z * -1.0f;
                v14 = ai_HasValidTarget_40217A(self->aiVars) == 1
                   && ai_TargetInCustomCone_40242D(
                          self->aiVars,
                          *(float *)&self->l3dParam->_pad_F8[4 * game_DifficultyIndex_705508 + 4],
                          *(float *)&self->l3dParam->_pad_F8[4 * game_DifficultyIndex_705508]);
                v33 = 0;
                LOBYTE(v33) = v14;
                self->base.pose.axisX = axisX;
            }
            else
            {
                v15 = ai_HasValidTarget_40217A(self->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(self->aiVars);
                v33 = 0;
                LOBYTE(v33) = v15;
            }
            if (v33 == 1)
            {
                src = (float *)ai_GetTargetGroupPosition_402549(self->aiVars, (math_pose *)v29);
                math_TransformPoint_568950(&v34, (math_vec3 *)src, &dst);
                dst.x = train_VariantConfig_5FFAA0[self->variantKind].targetOffset[i].x * self->baseScale + dst.x;
                dst.y = train_VariantConfig_5FFAA0[self->variantKind].targetOffset[i].y * self->baseScale + dst.y;
                dst.z = train_VariantConfig_5FFAA0[self->variantKind].targetOffset[i].z * self->baseScale + dst.z;
                math_Vec3NormalizeTo_568AC0(&a3, &dst);
                v9 = self->turretPitch[i] + train_VariantConfig_5FFAA0[self->variantKind].restAngle[i];
                math_SetRotationMatrixX_568740(&matrix, v9);
                math_RotateMatrixY_568790(&matrix, self->turretYaw[i]);
                math_TransformPoint_568950(&matrix, &train_ForwardAxisSentinel_5FF910, &dst);
                xa = (float)math_Vec3Dot_568B00(&dst, &a3);
                v3 = math_Acos_568110(xa) * 57.29578f;
                degrees = (float)v3;
                if (v3 <= 0.001f)
                    goto LABEL_61;
                v23 = 0;
                LOBYTE(v23) = degrees > 10.0f;
                if (dt * 30.0f * aiState->trackingSpeed < degrees)
                    degrees = dt * 30.0f * aiState->trackingSpeed;
                math_Vec3Cross_568B20(&axis, &dst, &a3);
                math_Vec3Normalize_568A80(&axis);
                math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
                math_QuatRotateVector_568D90(&q, &dst, &a3);
                axis.x = a3.x;
                axis.y = 0.0f;
                axis.z = a3.z;
                v4 = train_SignedYawXZ_4B4312(&train_ForwardAxisSentinel_5FF910, &axis);
                degrees = (float)v4;
                xb = train_VariantConfig_5FFAA0[self->variantKind].restAngle[i] - (float)v4;
                math_SetRotationMatrixY_568820(&matrix, xb);
                math_TransformPoint_568950(&matrix, &a3, &axis);
                axis.x = 0.0f;
                self->turretYaw[i] = degrees + train_VariantConfig_5FFAA0[self->variantKind].restAngle[i];
                v5 = train_SignedPitchY_4B43B7(&train_ForwardAxisSentinel_5FF910, &axis);
                self->turretPitch[i] = (float)v5 + train_VariantConfig_5FFAA0[self->variantKind].restAngle[i];
                if (train_VariantConfig_5FFAA0[self->variantKind].restAngle[i] == 0.0f)
                {
                    if (self->turretYaw[i] <= train_VariantConfig_5FFAA0[self->variantKind].yawHardLimit[i])
                    {
                        if (self->turretYaw[i] < train_VariantConfig_5FFAA0[self->variantKind].yawHardLimitNeg[i])
                        {
                            self->turretYaw[i] = train_VariantConfig_5FFAA0[self->variantKind].yawHardLimitNeg[i];
                            LOBYTE(v23) = 0;
                        }
                    }
                    else
                    {
                        self->turretYaw[i] = train_VariantConfig_5FFAA0[self->variantKind].yawHardLimit[i];
                        LOBYTE(v23) = 0;
                    }
                    if (self->turretPitch[i] <= train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimit[i])
                    {
                        if (self->turretPitch[i] < train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimitNeg[i])
                        {
                            self->turretPitch[i] = train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimitNeg[i];
                            LOBYTE(v23) = 0;
                        }
                    }
                    else
                    {
                        self->turretPitch[i] = train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimit[i];
                        LOBYTE(v23) = 0;
                    }
                }
                else
                {
                    if (self->turretYaw[i] <= 180.0f)
                    {
                        if (self->turretYaw[i] > train_VariantConfig_5FFAA0[self->variantKind].yawHardLimit[i])
                        {
                            self->turretYaw[i] = train_VariantConfig_5FFAA0[self->variantKind].yawHardLimit[i];
                            LOBYTE(v23) = 0;
                        }
                    }
                    else if (360.0f - self->turretYaw[i] > train_VariantConfig_5FFAA0[self->variantKind].yawHardLimit[i])
                    {
                        self->turretYaw[i] = 360.0f - train_VariantConfig_5FFAA0[self->variantKind].yawHardLimit[i];
                        LOBYTE(v23) = 0;
                    }
                    if (self->turretPitch[i] <= 180.0f)
                    {
                        if (-self->turretPitch[i] < train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimitNeg[i])
                        {
                            self->turretPitch[i] = -train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimitNeg[i];
                            LOBYTE(v23) = 0;
                        }
                    }
                    else if (360.0f - self->turretPitch[i] > train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimit[i])
                    {
                        self->turretPitch[i] = 360.0f - train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimit[i];
                        LOBYTE(v23) = 0;
                    }
                }
                if (v23)
                    train_StartMotorLoop_4B441A(self);
            }
            else
            {
                math_SetRotationMatrixX_568740(&m, self->turretPitch[i]);
                math_RotateMatrixY_568790(&m, self->turretYaw[i]);
                math_TransformPoint_568950(&m, &train_ForwardAxisSentinel_5FF910, &a2);
                xc = (float)math_Vec3Dot_568B00(&train_ForwardAxisSentinel_5FF910, &a2);
                v6 = math_Acos_568110(xc) * 57.29578f;
                v22 = (float)v6;
                if (v6 <= 0.001f)
                {
                LABEL_61:
                    train_StopMotorLoop_4B298E(self);
                    goto LABEL_6;
                }
                if (v22 > 10.0f)
                    train_StartMotorLoop_4B441A(self);
                if (dt * 30.0f * aiState->trackingSpeed < v22)
                    v22 = dt * 30.0f * aiState->trackingSpeed;
                math_Vec3Cross_568B20(&a1, &a2, &train_ForwardAxisSentinel_5FF910);
                math_Vec3Normalize_568A80(&a1);
                math_QuatFromUnitAxisAngle_568CE0(&v18, &a1, v22);
                math_QuatRotateVector_568D90(&v18, &a2, &v20);
                a1.x = v20.x;
                a1.y = 0.0f;
                a1.z = v20.z;
                v7 = train_SignedYawXZ_4B4312(&train_ForwardAxisSentinel_5FF910, &a1);
                v22 = (float)v7;
                xd = -(float)v7;
                math_SetRotationMatrixY_568820(&m, xd);
                math_TransformPoint_568950(&m, &v20, &a1);
                a1.x = 0.0f;
                self->turretYaw[i] = v22;
                v8 = train_SignedPitchY_4B43B7(&train_ForwardAxisSentinel_5FF910, &a1);
                self->turretPitch[i] = (float)v8;
            }
        LABEL_6:;
        }
    }
    return;
}

double __cdecl train_SignedYawXZ_4B4312(math_vec3 *fromAxis, math_vec3 *toAxis)
{
    float v3;         // [esp+0h]
    float v4;         // [esp+4h]
    math_vec3 a3;     // [esp+8h] BYREF
    math_vec3 a2;     // [esp+14h] BYREF
    math_vec3 a1;     // [esp+20h] BYREF
    float x;          // [esp+2Ch]

    v4 = (float)math_Vec3Dot_568B00(fromAxis, toAxis);
    v3 = (float)math_Vec3Length_568A50(fromAxis);
    x = (float)(v4 / (math_Vec3Length_568A50(toAxis) * v3));
    x = (float)(math_Acos_568110(x) * 57.29578f);
    a2 = *fromAxis;
    a2.y = 0.0f;
    a3 = *toAxis;
    a3.y = 0.0f;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    if (a1.y < 0.0f)
        return -x;
    else
        return x;
}

double __cdecl train_SignedPitchY_4B43B7(math_vec3 *fromAxis, math_vec3 *toAxis)
{
    float v3;     // [esp+0h]
    float v4;     // [esp+4h]
    float xa;     // [esp+8h]
    float x;      // [esp+8h]

    v4 = (float)math_Vec3Dot_568B00(fromAxis, toAxis);
    v3 = (float)math_Vec3Length_568A50(fromAxis);
    xa = (float)(v4 / (math_Vec3Length_568A50(toAxis) * v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if (toAxis->y > 0.0f)
        return -x;
    else
        return x;
}

void __cdecl train_TickTurretAimEngine_4B4473(struct train_state *self, float dt)
{
    double v3;                        // st7
    double v4;                        // st7
    double v5;                        // st7
    double v6;                        // st7
    double v7;                        // st7
    float x;                          // [esp+0h]
    float xa;                         // [esp+0h]
    float xb;                         // [esp+0h]
    math_vec3 a1;                     // [esp+8h] BYREF
    math_quat v12;                    // [esp+14h] BYREF
    math_matrix4x3 m;                 // [esp+24h] BYREF
    math_vec3 v14;                    // [esp+54h] BYREF
    math_vec3 a2;                     // [esp+60h] BYREF
    float v16;                        // [esp+6Ch]
    int v17;                          // [esp+70h]
    math_vec3 axis;                   // [esp+74h] BYREF
    math_quat q;                      // [esp+80h] BYREF
    math_vec3 a3;                     // [esp+90h] BYREF
    math_vec3 dst;                    // [esp+9Ch] BYREF
    float *src;                       // [esp+A8h]
    struct math_vec3 v23[4];          // [esp+ACh] BYREF
    float degrees;                    // [esp+DCh]
    math_matrix4x3 matrix;            // [esp+E0h] BYREF
    math_matrix4x3 v26;               // [esp+110h] BYREF
    int i;                            // [esp+140h]
    struct train_aiState *aiState;    // [esp+144h]
    aiState = self->aiVars->typeState;
    for (i = 0; i < (self->variantKind != TRAIN_VARIANT_ENGINE) + 2; ++i)
    {
        math_BuildMatrix4x3FromPose_46F260(&matrix, &self->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&v26, &matrix);
        if (ai_HasValidTarget_40217A(self->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(self->aiVars))
        {
            src = (float *)ai_GetTargetGroupPosition_402549(self->aiVars, (math_pose *)v23);
            math_TransformPoint_568950(&v26, (math_vec3 *)src, &dst);
            dst.x = 0.0f;
            dst.y = train_VariantConfig_5FFAA0[self->variantKind].targetOffset[i].y * self->baseScale + dst.y;
            dst.z = train_VariantConfig_5FFAA0[self->variantKind].targetOffset[i].z * self->baseScale + dst.z;
            math_Vec3NormalizeTo_568AC0(&a3, &dst);
            math_SetRotationMatrixX_568740(&matrix, self->turretPitch[i]);
            math_RotateMatrixY_568790(&matrix, self->turretYaw[i]);
            math_TransformPoint_568950(&matrix, &train_ForwardAxisSentinel_5FF910, &dst);
            x = (float)math_Vec3Dot_568B00(&dst, &a3);
            v3 = math_Acos_568110(x) * 57.29578f;
            degrees = (float)v3;
            if (v3 <= 0.001f)
                goto LABEL_23;
            v17 = 0;
            LOBYTE(v17) = degrees > 10.0f;
            if (dt * 30.0f * aiState->trackingSpeed < degrees)
                degrees = dt * 30.0f * aiState->trackingSpeed;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            self->turretYaw[i] = 0.0f;
            v4 = train_SignedPitchY_4B43B7(&train_ForwardAxisSentinel_5FF910, &a3);
            self->turretPitch[i] = (float)v4;
            if (self->turretPitch[i] <= train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimit[i])
            {
                if (self->turretPitch[i] < train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimitNeg[i])
                {
                    self->turretPitch[i] = train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimitNeg[i];
                    LOBYTE(v17) = 0;
                }
            }
            else
            {
                self->turretPitch[i] = train_VariantConfig_5FFAA0[self->variantKind].pitchHardLimit[i];
                LOBYTE(v17) = 0;
            }
            if (v17)
                train_StartMotorLoop_4B441A(self);
        }
        else
        {
            math_SetRotationMatrixX_568740(&m, self->turretPitch[i]);
            math_RotateMatrixY_568790(&m, self->turretYaw[i]);
            math_TransformPoint_568950(&m, &train_ForwardAxisSentinel_5FF910, &a2);
            xa = (float)math_Vec3Dot_568B00(&train_ForwardAxisSentinel_5FF910, &a2);
            v5 = math_Acos_568110(xa) * 57.29578f;
            v16 = (float)v5;
            if (v5 <= 0.001f)
            {
            LABEL_23:
                train_StopMotorLoop_4B298E(self);
                goto LABEL_2;
            }
            if (v16 > 10.0f)
                train_StartMotorLoop_4B441A(self);
            if (dt * 30.0f * aiState->trackingSpeed < v16)
                v16 = dt * 30.0f * aiState->trackingSpeed;
            math_Vec3Cross_568B20(&a1, &a2, &train_ForwardAxisSentinel_5FF910);
            math_Vec3Normalize_568A80(&a1);
            math_QuatFromUnitAxisAngle_568CE0(&v12, &a1, v16);
            math_QuatRotateVector_568D90(&v12, &a2, &v14);
            a1.x = v14.x;
            a1.y = 0.0f;
            a1.z = v14.z;
            v6 = train_SignedYawXZ_4B4312(&train_ForwardAxisSentinel_5FF910, &a1);
            v16 = (float)v6;
            xb = -(float)v6;
            math_SetRotationMatrixY_568820(&m, xb);
            math_TransformPoint_568950(&m, &v14, &a1);
            a1.x = 0.0f;
            self->turretYaw[i] = v16;
            v7 = train_SignedPitchY_4B43B7(&train_ForwardAxisSentinel_5FF910, &a1);
            self->turretPitch[i] = (float)v7;
        }
    LABEL_2:;
    }
    return;
}

void __cdecl train_TickRecoilEnvelope_4B49D4(struct train_state *self, float dt)
{
    double v2;                        // st7
    int i;                            // [esp+0h]
    struct train_aiState *aiState;    // [esp+4h]

    aiState = self->aiVars->typeState;
    for (i = 0; i < 3; ++i)
    {
        if (aiState->recoilTime[i] < 1.0f)
        {
            aiState->recoilTime[i] = aiState->recoilTime[i] + dt;
            if (aiState->recoilTime[i] <= 1.0f)
            {
                if (aiState->recoilTime[i] >= 0.2f)
                    v2 = 1.0 - (aiState->recoilTime[i] - 0.2f) * 1.25;
                else
                    v2 = aiState->recoilTime[i] * 5.0;
                aiState->recoilOffset[i] = (float)v2;
            }
            else
            {
                aiState->recoilTime[i] = 1.0f;
                aiState->recoilOffset[i] = 0.0f;
            }
        }
    }
}

/* ================================================================== */
/*  Coach-link chain walk + ping                                      */
/* ================================================================== */

void __cdecl train_WalkCoachChain_4B4ACE(struct train_state *train)
{
    struct train_def *l3dParam;   // [esp+18h]
    uint8_t *v2;                  // [esp+1Ch]
    int y_low;                    // [esp+20h]
    int v4;                       // [esp+24h]
    struct l3d_object *v5;        // [esp+28h]

    if (!train->coachSealedFlag && --train->coachReadyCounter <= 0)
    {
        train->coachSealedFlag = 1;
        if (train->variantKind)
        {
            l3dParam = train->l3dParam;
            if (l3dParam->numLnkCoachLinks_defense > 1)
                _assert(P_NUM_LNK_COACHLINKS_LTEQ_ONE_60013C, TRAIN_C_60010C, 1294);
            if (!l3dParam->numLnkCoachLinks_defense)
            {
                train->numCoachLinks = 0;
                return;
            }
            /* The offset is a BYTE displacement. Casting after the add scaled
             * it by sizeof(int); the binary uses a scale-1 SIB throughout this
             * walk, e.g. `8d 8c 02 34 01 00 00` = lea ecx,[edx+eax*1+0x134]. */
            v2 = (uint8_t *)&l3dParam->numLnkCoachLinks_defense + LODWORD(l3dParam->perCraftTrackingSpeed[0]);
        }
        else
        {
            if (train->l3dParam->numLnkCoachLinks_engine > 1)
                _assert(TRAIN_L3DPARAM_NUM_LNK_COACHLINKS_LTEQ_ONE_6000E0, TRAIN_C_6000B0, 1283);
            if (!train->l3dParam->numLnkCoachLinks_engine)
            {
                train->numCoachLinks = 0;
                return;
            }
            v2 = (uint8_t *)&train->l3dParam->numLnkCoachLinks_engine + train->l3dParam->coachLinkOffset_engine;
        }
        v4 = 0;
        y_low = 1;
        while (v4 < 16 && y_low)
        {
            /* The LNK record is two 16-bit fields, not two bytes: the binary
             * reads them with `66 8b 11` (word at +0, the category) and
             * `66 8b 51 02` (word at +2, the object index, zero-extended into
             * the objects[] subscript). Reading them as bytes made *(v2+1) the
             * high half of the category and indexed objects[] with garbage. */
            if (*(uint16_t *)v2)
                _assert(LNK_CAT_EQ_L3D_CAT_TYPE_GEOMETRY_600188, TRAIN_C_600158, 1304);
            v5 = l3d_LevelData_704040->objects[*((uint16_t *)v2 + 1)];
            train->LinkID[v4] = v5->objectId;
            if (train->LinkID[v4] == 0xFFFF)
                _assert(TRAIN_LINKID_I_NEQ_NODE_NIL_6001DC, TRAIN_C_6001AC, 1307);
            train->linkActive[v4] = 1;
            switch (v5->type)
            {
                case OBJTYPE_TRAIN_CAR_A:
                    y_low = LODWORD(v5[2].spawnPosition.y);
                    v2 = (uint8_t *)&v5[2].spawnPosition.y + LODWORD(v5[2].spawnPosition.z);
                    break;
                case OBJTYPE_TRAIN_CAR_B:
                    y_low = v5[1].wingmanType;
                    /* `8b 91 20 01 00 00` -- the displacement is read as a
                     * dword here, though `type` itself is the u16 at +0. */
                    v2 = (uint8_t *)&v5[1].wingmanType + *(int32_t *)&v5[2].type;
                    break;
                case OBJTYPE_TRAIN_CAR_C:
                    y_low = v5[1].genGate.counterId;
                    v2 = (uint8_t *)&v5[1].genGate.counterId + v5[1].genGate.counterThreshold;
                    break;
                case OBJTYPE_REBEL_TRAIN_A:
                    /* `8b 91 d4 00 00 00` / `8b 88 d8 00 00 00` -- both dword
                     * reads (unk44 and unk48), not byte reads. */
                    y_low = *(int32_t *)&v5[1].unk44;
                    v2 = (uint8_t *)&v5[1].unk44 + *(int32_t *)&v5[1].unk48;
                    break;
                case OBJTYPE_REBEL_TRAIN_B:
                    y_low = v5[1].genGate.counterId;
                    v2 = (uint8_t *)&v5[1].genGate.counterId + v5[1].genGate.counterThreshold;
                    break;
                default:
                    _assert(a0_3, TRAIN_C_6001FC, 1347);
            }
            ++v4;
        }
        train->numCoachLinks = (int16_t)v4;
    }
}

void __cdecl train_PingCoachChain_4B4E00(struct train_state *self)
{
    /* Decomp shows a3[6] (esp+0h) and v2 (esp+18h) as two separate locals,
     * but v2 sits exactly at a3's end (24 bytes) -- one contiguous 25-byte
     * MSG_EVENT_COMMAND payload; train.c's own handler reads the tag at
     * data+24 (case 0xA -> state->debrisFlag = 1). The port previously
     * discarded v2 via `(void)v2;` instead of writing it into the payload,
     * so a3[0..5] was genuine uninitialized stack and the tag byte the
     * receiver reads was whatever garbage happened to follow it --
     * debrisFlag would only get set by accident. See struct
     * train_coach_release_ping in train_internal.h. */
    struct train_coach_release_ping ping = {0};
    int i;                            // [esp+1Ch]
    struct train_aiState *aiState;    // [esp+20h]
    struct aiSys_AiVars *aiVars;      // [esp+24h]

    aiState = self->aiVars->typeState;
    (void)aiState;
    if ((self->variantKind == TRAIN_VARIANT_ENGINE || self->variantKind == TRAIN_VARIANT_R_ENGINE)
        && self->coachSealedFlag == 1)
    {
        for (i = self->numCoachLinks - 1; i >= 0; --i)
        {
            if (self->linkActive[i] == 1)
            {
                aiVars = message_GetById_46E422(self->LinkID[i])->aiVars;
                if (ai_GetTierParam_40108C(aiVars) > 0)
                    return;
                ping.tag = 10;
                self->linkActive[i] = 0;
                message_PingTarget_46D80A(self->LinkID[i], MSG_EVENT_COMMAND, &ping);
            }
        }
    }
}

/* ================================================================== */
/*  Instance-matrix refresh                                           */
/* ================================================================== */

void __cdecl train_RefreshInstMatrix_4B4EE8(struct train_state *self)
{
    float v1;                         // [esp+0h]
    float v2;                         // [esp+0h]
    float v5;                         // [esp+0h]
    float v6;                         // [esp+0h]
    float dy;                         // [esp+4h]
    float dya;                        // [esp+4h]
    float dyd;                        // [esp+4h]
    float dye;                        // [esp+4h]
    float dyc;                        // [esp+4h]
    float dz;                         // [esp+8h]
    float dza;                        // [esp+8h]
    float dzb;                        // [esp+8h]
    float dzc;                        // [esp+8h]
    float dzd;                        // [esp+8h]
    float dze;                        // [esp+8h]
    float dzf;                        // [esp+8h]
    float dzg;                        // [esp+8h]
    float v3;                         // [esp+0h]
    float v4;                         // [esp+0h]
    float dyb;                        // [esp+4h]
    struct hob_node *v21;             // [esp+Ch]
    struct hob_node *v22;             // [esp+Ch]
    struct hob_node *v23;             // [esp+Ch]
    math_matrix4x3 *m;                // [esp+10h]
    math_matrix4x3 *ma;               // [esp+10h]
    math_matrix4x3 *mb;               // [esp+10h]
    int i;                            // [esp+14h]
    struct train_aiState *aiState;    // [esp+18h]

    aiState = self->aiVars->typeState;
    if (ai_GetTierParam_40108C(self->aiVars) > 0)
    {
        for (i = 0; i < 3; ++i)
        {
            if (self->partIdA[i])
            {
                m = (math_matrix4x3 *)((char *)self->partIdA[i] + 28);
                v21 = self->nodeA[i];
                math_SetIdentity_568550(m);
                if ((v21->flags & 1) != 0)
                {
                    dz = -v21->translate.z;
                    dy = -v21->translate.y;
                    v1 = -v21->translate.x;
                    math_TranslateMatrix_568580(m, v1, dy, dz);
                }
                if ((v21->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(m, v21->scale.x, v21->scale.y, v21->scale.z);
                if ((v21->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(m, &v21->quat);
                math_RotateMatrixY_568790(m, self->turretYaw[i]);
                if ((v21->flags & 8) != 0 && (v21->flags & 1) != 0)
                {
                    dza = v21->altTranslate.z + v21->translate.z;
                    dya = v21->altTranslate.y + v21->translate.y;
                    v2 = v21->altTranslate.x + v21->translate.x;
                    math_TranslateMatrix_568580(m, v2, dya, dza);
                }
                else if ((v21->flags & 8) == 0 || (v21->flags & 1) != 0)
                {
                    if ((v21->flags & 1) != 0)
                        math_TranslateMatrix_568580(m, v21->translate.x, v21->translate.y, v21->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(m, v21->altTranslate.x, v21->altTranslate.y, v21->altTranslate.z);
                }
            }
            if (self->partIdB[i])
            {
                ma = (math_matrix4x3 *)((char *)self->partIdB[i] + 28);
                v22 = self->nodeB[i];
                math_SetIdentity_568550(ma);
                if ((v22->flags & 1) != 0)
                {
                    dzb = -v22->translate.z;
                    dyb = -v22->translate.y;
                    v3 = -v22->translate.x;
                    math_TranslateMatrix_568580(ma, v3, dyb, dzb);
                }
                if ((v22->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(ma, v22->scale.x, v22->scale.y, v22->scale.z);
                if ((v22->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(ma, &v22->quat);
                if (!self->partIdC[i])
                {
                    dzc = -aiState->recoilOffset[i] * train_VariantConfig_5FFAA0[self->variantKind].recoilAmplitude[i];
                    math_TranslateMatrix_568580(ma, 0.0f, 0.0f, dzc);
                }
                math_RotateMatrixX_5686B0(ma, self->turretPitch[i]);
                if ((v22->flags & 8) != 0 && (v22->flags & 1) != 0)
                {
                    dzd = v22->altTranslate.z + v22->translate.z;
                    dyc = v22->altTranslate.y + v22->translate.y;
                    v4 = v22->altTranslate.x + v22->translate.x;
                    math_TranslateMatrix_568580(ma, v4, dyc, dzd);
                }
                else if ((v22->flags & 8) == 0 || (v22->flags & 1) != 0)
                {
                    if ((v22->flags & 1) != 0)
                        math_TranslateMatrix_568580(ma, v22->translate.x, v22->translate.y, v22->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(ma, v22->altTranslate.x, v22->altTranslate.y, v22->altTranslate.z);
                }
            }
            if (self->partIdC[i])
            {
                mb = (math_matrix4x3 *)((char *)self->partIdC[i] + 28);
                v23 = self->nodeC[i];
                math_SetIdentity_568550(mb);
                if ((v23->flags & 1) != 0)
                {
                    dze = -v23->translate.z;
                    dyd = -v23->translate.y;
                    v5 = -v23->translate.x;
                    math_TranslateMatrix_568580(mb, v5, dyd, dze);
                }
                if ((v23->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(mb, v23->scale.x, v23->scale.y, v23->scale.z);
                if ((v23->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(mb, &v23->quat);
                dzf = -aiState->recoilOffset[i] * train_VariantConfig_5FFAA0[self->variantKind].recoilAmplitude[i];
                math_TranslateMatrix_568580(mb, 0.0f, 0.0f, dzf);
                if ((v23->flags & 8) != 0 && (v23->flags & 1) != 0)
                {
                    dzg = v23->altTranslate.z + v23->translate.z;
                    dye = v23->altTranslate.y + v23->translate.y;
                    v6 = v23->altTranslate.x + v23->translate.x;
                    math_TranslateMatrix_568580(mb, v6, dye, dzg);
                }
                else if ((v23->flags & 8) == 0 || (v23->flags & 1) != 0)
                {
                    if ((v23->flags & 1) != 0)
                        math_TranslateMatrix_568580(mb, v23->translate.x, v23->translate.y, v23->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(mb, v23->altTranslate.x, v23->altTranslate.y, v23->altTranslate.z);
                }
            }
        }
    }
    math_BuildMatrix4x3FromPose_46F260(&self->base.inst->part0.matrix, &self->base.pose, self->baseScale);
}

/* ================================================================== */
/*  Death / debris cascade                                            */
/* ================================================================== */

char __cdecl train_TickDebrisDescent_4B5453(struct train_state *train, float dt)
{
    double v2;                        // st7
    double HeightAndNormal_4C8BA0;    // st7
    float x;                          // [esp+4h]
    math_quat q;                      // [esp+10h] BYREF
    math_quat dst;                    // [esp+20h] BYREF
    math_vec3 axis;                   // [esp+30h] BYREF
    math_vec3 a3;                     // [esp+3Ch] BYREF
    math_quat b;                      // [esp+48h] BYREF
    float v11;                        // [esp+58h]

    a3.x = 0.0f;
    a3.y = 1.0f;
    a3.z = 0.0f;
    x = (float)math_Vec3Dot_568B00(&a3, &train->base.pose.axisX);
    v2 = math_Acos_568110(x) * 57.29578f;
    v11 = (float)v2;
    if (fabs(v2) > 1.0)
    {
        math_Vec3Cross_568B20(&axis, &train->base.pose.axisX, &a3);
        if (math_Vec3Length_568A50(&axis) > 0.0000099999997f)
        {
            if (v11 >= 0.0f)
            {
                if (v11 > 0.0f)
                {
                    if (v11 <= 5.0f)
                        math_QuatFromUnitAxisAngle_568CE0(&b, &axis, v11);
                    else
                        math_QuatFromUnitAxisAngle_568CE0(&b, &axis, 5.0f);
                }
            }
            else if (v11 >= -5.0f)
            {
                math_QuatFromUnitAxisAngle_568CE0(&b, &axis, v11);
            }
            else
            {
                math_QuatFromUnitAxisAngle_568CE0(&b, &axis, -5.0f);
            }
            math_QuatFromAxisIndex_568BB0(&q, (uint8_t)train->smokeIntervalSeed, train->debrisSpinAngle);
            train->debrisSpinAngle = 10.0f * dt + train->debrisSpinAngle;
            math_QuatMultiply_568D10(&q, &b, &dst);
            math_QuatRotateVector_568D90(&dst, &train->base.pose.axisX, &axis);
            train->base.pose.axisX = axis;
            math_QuatRotateVector_568D90(&dst, &train->base.pose.axisY, &axis);
            train->base.pose.axisY = axis;
            math_MatrixOrthonormalize_46F4C8(&train->base.pose);
        }
    }
    train->debrisFallSpeed = 0.60000002f * dt + train->debrisFallSpeed;
    train->base.pose.velocity.y = train->base.pose.velocity.y + train->debrisFallSpeed;
    train->base.pose.position.x = train->base.pose.velocity.x * dt + train->base.pose.position.x;
    train->base.pose.position.y = train->base.pose.velocity.y * dt + train->base.pose.position.y;
    train->base.pose.position.z = train->base.pose.velocity.z * dt + train->base.pose.position.z;
    HeightAndNormal_4C8BA0 = world_QueryHeightAndNormal_4C8BA0(
                                 train->base.pose.position.x,
                                 train->base.pose.position.z,
                                 &camera_QueryHeightAndNormalContext_7064A4,
                                 0);
    v11 = (float)HeightAndNormal_4C8BA0;
    if (HeightAndNormal_4C8BA0 > train->base.pose.position.y)
        return 0;
    train->base.pose.position.y = v11;
    return 1;
}

void __cdecl train_SwapToDestroyedModel_4B56A5(struct train_state *self)
{
    object_DisposeInstance_4710E0(&self->base.inst->header);
    if (self->variantKind == TRAIN_VARIANT_R_ENGINE || self->variantKind == TRAIN_VARIANT_R_CARGO)
        self->base.inst = object_LookupAndAllocInstance_4706D7(R_TR_DST_600230);
    else
        self->base.inst = object_LookupAndAllocInstance_4706D7(TR_DESTRO_60023C);
    if (!self->base.inst)
        _assert(TRAIN_INST_600278, TRAIN_C_600248, 1541);
    message_GetById_46E422(self->aiVars->craftMsgId)->target = self->base.inst;
    math_BuildMatrix4x3FromPose_46F260(&self->base.inst->part0.matrix, &self->base.pose, self->baseScale);
}

void __cdecl train_SpawnSmokeEmitters_4B5760(struct train_state *self)
{
    math_vec3 targetOffset;                    // [esp+0h] BYREF
    struct particle_emitter_init initData;     // [esp+Ch] BYREF
    uint16_t emitterId;                        // [esp+8Ch]

    particle_SetupForSpawn_474B52(&initData, &self->base.pose, 0);
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 12;
    initData.spriteFrameCount = 2;
    initData.colorPaletteArray = particle_ColorPalette_704CC8;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = 128;
    initData.endSize = 1024;
    initData.reserved58 = 1.0f;
    initData.flags |= 2u;
    initData.baseVel.z = 0.0f;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -3.0f;
    initData.axisXSpreadDeg = 0;
    initData.axisSideSpreadDeg = 0;
    initData.spawnDiscRadius = 0.1f;
    initData.drag = 0.80000001f;
    initData.halObjectFlags |= 0x9000000;
    initData.spawnRate = 4.0f;
    initData.spawnRateDecay = 4.0f / 4.0f;
    emitterId = particle_SpawnEmitter_473344(&initData);
    targetOffset.x = 0.0f;
    targetOffset.z = 0.0f;
    targetOffset.y = -0.1f;
    particle_BindTarget_473404(emitterId, self->aiVars->craftMsgId, &targetOffset, 0.3f);
    emitterId = particle_SpawnEmitter_473344(&initData);
    targetOffset.x = 0.0f;
    targetOffset.z = -0.60000002f;
    targetOffset.y = -0.1f;
    particle_BindTarget_473404(emitterId, self->aiVars->craftMsgId, &targetOffset, 0.3f);
    emitterId = particle_SpawnEmitter_473344(&initData);
    targetOffset.x = 0.0f;
    targetOffset.z = 0.60000002f;
    targetOffset.y = -0.1f;
    particle_BindTarget_473404(emitterId, self->aiVars->craftMsgId, &targetOffset, 0.3f);
}

void __cdecl train_null_4B5910(struct train_state *self)
{
    (void)self;
}

/* ================================================================== */
/*  Spline bob + hit-speech callout                                   */
/* ================================================================== */

void __cdecl train_TickSplineBob_4B5915(struct train_state *self, float dt)
{
    double y;                         // [esp+8h]
    struct train_aiState *scratch;    // [esp+10h]

    scratch = self->aiVars->typeState;
    scratch->bobPhase = dt * scratch->bobRate + scratch->bobPhase;
    if (scratch->bobPhase > 1.0f)
        scratch->bobPhase = scratch->bobPhase - 2.0f;
    y = self->base.pose.position.y;
    self->base.pose.position.y = (float)(sin((double)scratch->bobPhase * (double)3.1415927f) * self->l3dParam->bobAmplitude * 0.25 + y);
}

void __cdecl train_OnHitPlaySpeech_4B59A0(struct train_state *self, uint16_t *projectileMsg)
{
    int v2;           // eax
    float *v3;        // [esp+4h]
    int a1;           // [esp+Ch] (speech_cue)

    if (*projectileMsg != 0xFFFF)
    {
        a1 = -1;
        v3 = 0;
        switch (self->variantKind)
        {
            case TRAIN_VARIANT_ENGINE:
            case TRAIN_VARIANT_DEFENSE:
            case TRAIN_VARIANT_CONTAINER:
                if (projectileMsg[2] != 12 && world_GetPlayerCraftMsgId_4D9D7D(0) == projectileMsg[1])
                {
                    a1 = CUE_THIS_ISN_T_GONNA_WORK_349;
                    v3 = &train_ImpLastSpeechTime_64C3FC;
                }
                goto LABEL_9;
            case TRAIN_VARIANT_R_ENGINE:
            case TRAIN_VARIANT_R_CARGO:
                if (world_GetPlayerCraftMsgId_4D9D7D(0) == projectileMsg[1])
                {
                    v2 = -((rand() & 1) != 0);
                    LOBYTE(v2) = v2 & 0xE6;
                    a1 = v2 + 196;
                    v3 = &train_RebelLastSpeechTime_64C3F8;
                }
            LABEL_9:
                if (a1 != -1 && game_ElapsedSeconds_704268 - *v3 >= 10.0f)
                {
                    *v3 = game_ElapsedSeconds_704268;
                    speech_PlayConditional_48B44B(a1, 115, 0.0f, SPEECH_FLAG_DUCK_MUSIC);
                }
                break;
            default:
                return;
        }
    }
}
