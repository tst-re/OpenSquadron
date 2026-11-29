/**
 * @file shuttle.c
 * @brief shuttle.lib translation unit -- the AI-driven shuttle craft driver
 *        (imp_shuttle / v_hls_hi / mshuttle / raptor variants 0..3):
 *        message-object dispatcher, AI attach callback, three weapon-fire
 *        behavior callbacks, 3D SFX helpers, the wing deploy animation, the
 *        death trigger and the ion-disabled fall tick.
 *
 * Faithful 1:1 port of Shuttle.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/shuttle_internal.h"

int __cdecl shuttle_HandleMessage_4A7A20(struct message_object *self, enum message_event_type eventType, void *data)
{
    uint16_t flagWord;
    int tierParam;
    double fxScale;
    double strafeLength;
    float halfRadius;
    float sx;
    float sy;
    float sz;
    float debrisSpawnRate;
    int spawnRateRand;
    float debrisChunkScale;
    int chunkScaleRand;
    float debrisLifetime;
    int lifetimeRand;
    uint8_t variant8;
    int16_t roamSetMask;
    char *zoneName;
    struct damage_event relayHit;
    uint8_t *cmdPayload;
    math_vec3 origin;
    struct damage_event *hit;
    math_vec3 worldStrafeVec;
    math_pose *senderPose;
    float strafeLen;
    uint16_t *shoveSenderId;
    struct hob_node *wingNode;
    struct hal_scene_view *view;
    math_matrix4x3 *wingMatrix;
    math_vec3 outScaled;
    math_vec3 outUnitDir;
    int debrisCount;
    int i;
    math_pose fxPose;
    struct shuttle_def *def;
    float dt;
    struct aiSys_SplineDef *splineDef;
    int16_t splineSetMask;
    int16_t setMask;
    char *name;
    struct shuttle_init_args *initArgs;
    struct shuttle_def *initDef;
    int variant;
    float invModelAlpha;
    struct shuttle_state *src;

    src = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
        case MSG_EVENT_INIT_FLOAT:
            initDef = data;
            initArgs = data;
            variant = 0;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_SHUTTLE_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FEE10, SHUTTLE_C_5FEDE0, 724);
            if ( (self->flagWord & 0x20) != 0 )
            {
                initDef = initArgs->def;
                src->def = initDef;
                /* low byte of the appear object's kind */
                if ( (uint8_t)initArgs->appearObj->kind == 3 )
                {
                    src->base.pose.position = *initArgs->position;
                    name = (char *)initArgs->name;
                }
                else
                {
                    src->base.pose.position.x = 0.0f;
                    src->base.pose.position.y = 0.0f;
                    src->base.pose.position.z = 0.0f;
                    name = "-";
                }
            }
            else
            {
                src->def = initDef;
                src->base.pose.position.x = initDef->base.base.header.spawnPosition.x;
                src->base.pose.position.y = initDef->base.base.header.spawnPosition.y;
                src->base.pose.position.z = initDef->base.base.header.spawnPosition.z;
                name = (char *)initDef + initDef->base.pathNameOffset;
            }
            switch ( initDef->base.base.header.typeCode )
            {
                case '$':
                    variant = SHUTTLE_VARIANT_IMP_SHUTTLE;
                    src->base.inst = object_LookupAndAllocInstance_4706D7(IMP_SHUTTLE_5FEE48);
                    break;
                case ',':
                    variant = SHUTTLE_VARIANT_HEAVY;
                    src->base.inst = object_LookupAndAllocInstance_4706D7(V_HLS_HI_5FEE54);
                    break;
                case 'H':
                    variant = SHUTTLE_VARIANT_BOSS;
                    src->base.inst = object_LookupAndAllocInstance_4706D7(MSHUTTLE_5FEE60);
                    break;
                case 'M':
                    variant = SHUTTLE_VARIANT_RAPTOR;
                    src->base.inst = object_LookupAndAllocInstance_4706D7(RAPTOR_5FEE6C);
                    break;
                default:
                    break;
            }
            if ( !src->base.inst )
                _assert(SHUTTLE_INST_NEQ_NULL_5FEEA4, SHUTTLE_C_5FEE74, 774);
            flagWord = src->base.inst->header.flagWord;
            flagWord = (uint16_t)((flagWord & 0xFF00u) | (uint8_t)(flagWord | 0x40));
            src->base.inst->header.flagWord = flagWord;
            src->base.inst->header.lodDepths = shuttle_LodDepths_5FEDD8;
            src->variant = (uint8_t)variant;
            math_SetRotationAxesFromAngles_46F626(
                &src->base.pose,
                initDef->base.base.header.spawnEulerXYZ.x,
                initDef->base.base.header.spawnEulerXYZ.y,
                initDef->base.base.header.spawnEulerXYZ.z);
            src->base.pose.velocity.z = 0.000099999997f;
            src->base.pose.velocity.y = 0.000099999997f;
            src->base.pose.velocity.x = 0.000099999997f;
            invModelAlpha = 1.0f / src->base.inst->header.modelData->alpha;
            src->maxAxisScale = invModelAlpha * initDef->base.base.header.scaleXYZ.x;
            sz = invModelAlpha * initDef->base.base.header.scaleXYZ.z;
            sy = invModelAlpha * initDef->base.base.header.scaleXYZ.y;
            sx = invModelAlpha * initDef->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&src->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&src->base.inst->part0.matrix, initDef->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&src->base.inst->part0.matrix, initDef->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&src->base.inst->part0.matrix, initDef->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &src->base.inst->part0.matrix,
                src->base.pose.position.x,
                src->base.pose.position.y,
                src->base.pose.position.z);
            if ( src->variant != SHUTTLE_VARIANT_RAPTOR )
            {
                src->tnode_Wing1 = object_FindPartByName_471C50(&src->base.inst->header, WNGROT_A_5FEEBC, &src->wng1Node);
                if ( !src->tnode_Wing1 )
                    _assert(SHUTTLE_TNODE_WING1_NEQ_NULL_5FEEF8, SHUTTLE_C_5FEEC8, 797);
                src->tnode_Wing2 = object_FindPartByName_471C50(&src->base.inst->header, WNGROT_B_5FEF18, &src->wng2Node);
                if ( !src->tnode_Wing2 )
                    _assert(SHUTTLE_TNODE_WING2_NEQ_NULL_5FEF54, SHUTTLE_C_5FEF24, 799);
            }
            self->positionPtr = &src->base.pose.position;
            self->target = src->base.inst;
            src->msgGrpHandles[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            /* faction group: [25] if faction == 1 else [24] */
            src->msgGrpHandles[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[25 - (initDef->faction != 1)], self);
            /* side group: [5] if faction == 1 else [0] */
            src->msgGrpHandles[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[initDef->faction != 1 ? 0 : 5], self);
            if ( initDef->joinsSecondaryAttackGroup )
                src->msgGrpHandles[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (initDef->faction != 1)], self);
            else
                src->msgGrpHandles[3] = 0xFFFF;
            src->boundingRadius = src->base.inst->header.modelData->boundingRadius * src->def->base.base.header.scaleXYZ.x;
            /* forced-override args = the spawn args, only for MSG_EVENT_INIT_FLOAT */
            aiSys_AttachToCraft_40AC10(
                &src->aiVars,
                0,
                self,
                (aiSys_attach_init_fn)shuttle_OnInit_4A9295,
                eventType != MSG_EVENT_INIT ? (int *)initArgs : 0);
            if ( *name == '+' )
            {
                setMask = 0;
                aiMovement_BeginStateRoamZone_407690(
                    src->aiVars,
                    name + 1,
                    src->def->base.followParams.moveSpeed,
                    src->def->roamMaxTurnDeg,
                    src->def->roamAggressiveness);
                if ( src->def->roamSkipTerrainRays )
                    setMask |= 0x40;
                if ( src->def->roamSkipObjectRays )
                    setMask = (int16_t)(setMask | 0x80);
                aiMovement_SetClearModeFlags_4066DC(src->aiVars, setMask, (int16_t)~setMask);
            }
            else if ( *name != '-' )
            {
                splineDef = l3d_FindBoxByName_4CBA48(name);
                if ( !splineDef )
                    _assert(SPLINE_NEQ_NULL_5FEFA4, SHUTTLE_C_5FEF74, 843);
                /* speed +0x90, startProgress +0x9C, followA +0x94, followB +0x98, bank gain 0.5 */
                aiMovement_BeginSplineFollow_403C70(
                    src->aiVars,
                    splineDef,
                    src->def->base.followParams.moveSpeed,
                    src->def->base.followParams.aiSplineParam_c,
                    src->def->base.followParams.aiSplineParam_a,
                    src->def->base.followParams.aiSplineParam_b,
                    0.5f);
                src->mode = 1;
                splineSetMask = 2;
                if ( src->def->splineSetModeFlag8 )
                    splineSetMask |= 8;
                aiMovement_SetClearModeFlags_4066DC(src->aiVars, splineSetMask, 0);
                if ( initDef->completeRollOnSpawn )
                    aiMovement_CompleteRollTransition_40671A(src->aiVars);
            }
            src->offCameraTimer = 0;
            if ( initDef->wingsDeployedAtSpawn )
            {
                src->wingAngle = 110.0f;
                src->wingDeployT = 1.0f;
            }
            else
            {
                src->wingAngle = 0.0f;
                src->wingDeployT = 0.0f;
            }
            src->wingDeployRate = 0.0f;
            shuttle_StartEngineLoop_4A9B34(src);
            sfxHolger_BindCraftGlows_4815A1(&src->glow, src->base.inst);
            break;
        case MSG_EVENT_DESTROY:
            if ( src->hasEngineLoop == 1 )
                snd_StopSource_58ADA8(&src->engineLoop);
            {
                struct worldObjects_game_event *deathFx = &src->def->base.base.deathFx;
                struct shuttle_def *deathDef = src->def;
                tierParam = ai_GetTierParam_40108C(src->aiVars);
                ai_ReleaseLevelObjectSlot_401718(src->aiVars, (char)(tierParam <= 0), &deathDef->base.base.header, 0, deathFx);
            }
            aiSys_DetachAiVars_40B096(&src->aiVars);
            sfxHolger_FreeGlowAnchor_481B7B(&src->glow);
            object_DisposeInstance_4710E0(&src->base.inst->header);
            break;
        case MSG_EVENT_TICK:
            dt = *(float *)data;
            l3d_RaycastSplineNodeList_4CC520(&src->base.pose.position.x, dt, src->def->base.base.header.objCfg.eventTriggerNodes);
            switch ( src->mode )
            {
                case 0:
                    shuttle_UpdateWingDeploy_4A9C27(src, dt);
                    goto LABEL_65;
                case 1:
                    aiMovement_TickByState_404198(src->aiVars, dt);
                    shuttle_UpdateWingDeploy_4A9C27(src, dt);
                    variant8 = src->variant;
                    if ( variant8 <= 1u )
                    {
                        ai_PickTargetFromCategories_401A6A(src->aiVars, src->def->primaryTargetCategory, 6, dt);
                        if ( ai_TargetInSecondaryCone_402230(src->aiVars) )
                            ai_TickBehaviorCallbackByIdx_4029DF(src->aiVars, dt, 0, 0);
                    }
                    else if ( variant8 == SHUTTLE_VARIANT_BOSS )
                    {
                        def = src->def;
                        ai_PickTargetFromCategories_401A6A(
                            src->aiVars,
                            def->primaryTargetCategory,
                            def->secondaryTargetCategory,
                            dt);
                        if ( ai_TargetInSecondaryCone_402230(src->aiVars) )
                            ai_TickBehaviorCallbackByIdx_4029DF(src->aiVars, dt, 0, 0);
                        if ( ai_TargetInCustomCone_40242D(
                                 src->aiVars,
                                 def->missileConeRange[game_DifficultyIndex_705508],
                                 def->missileConeAngleDeg[game_DifficultyIndex_705508]) )
                        {
                            ai_TickBehaviorCallbackByIdx_4029DF(src->aiVars, dt, 0, 1);
                        }
                    }
                    goto LABEL_65;
                case 2:
                    shuttle_TickDisabledFall_4AA13E(src, dt);
                    goto LABEL_65;
                case 3:
                    /* crash explosion; rand order: count, then per chunk lifetime, chunkScale, spawnRate */
                    debrisCount = rand() % 5 + 5;
                    for ( i = 0; i < debrisCount; ++i )
                    {
                        halfRadius = src->boundingRadius / 2.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, halfRadius, 90, 0, 0);
                        outScaled.x = outScaled.x + src->base.pose.position.x;
                        outScaled.y = outScaled.y + src->base.pose.position.y;
                        outScaled.z = outScaled.z + src->base.pose.position.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                        lifetimeRand = rand() & 0x7F;
                        debrisLifetime = (float)(fabs((lifetimeRand - 64.0) / (double)213.33333f) + 0.300000011920929);
                        chunkScaleRand = rand() & 0x7F;
                        debrisChunkScale = (float)(fabs((chunkScaleRand - 64.0) / 128.0) + 1.0);
                        spawnRateRand = rand() & 0x7F;
                        debrisSpawnRate = (float)(fabs((spawnRateRand - 64.0) / 32.0 * 5.0) + 40.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, debrisSpawnRate, debrisChunkScale, debrisLifetime);
                    }
                    sfxJens_SpawnWaterMistEmitter_483197(&src->base.pose.position, 0xFFFFu, 2.0f, 1.5f, 1.2f, 0.80000001f);
                    sfxImpact_SpawnShockRingOrientedTiny_47FF7D(&src->base.pose.position, 0, 0, 2.5f, 1.0f);
                    memcpy(&fxPose, src, 0x30u);
                    if ( src->variant )
                    {
                        fxPose.velocity.x = src->boundingRadius * 0.60000002f;
                        fxPose.velocity.y = src->boundingRadius * 0.60000002f;
                        fxScale = src->boundingRadius * 0.60000002f;
                    }
                    else
                    {
                        fxPose.velocity.x = src->boundingRadius * 1.0f;
                        fxPose.velocity.y = src->boundingRadius * 1.0f;
                        fxScale = src->boundingRadius * 1.0f;
                    }
                    fxPose.velocity.z = (float)fxScale;
                    sy = src->boundingRadius * 1.2f;
                    sx = src->boundingRadius * 0.80000001f;
                    sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &fxPose, 0, sx, sy, 0.5f);
                    sz = src->boundingRadius * 4.0f;
                    explosions_SpawnFireBurstSized_4C300B(&src->base.pose.position, sz);
                    shuttle_PlayDeathExplosionSfx_4A9A7A(src);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                case 4:
                    goto LABEL_69;
                default:
LABEL_65:
                    /* off-camera watchdog: destroy after more than 20 ticks */
                    if ( src->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&src->base.pose.position) )
                    {
                        if ( ++src->offCameraTimer > 20 )
                        {
LABEL_69:
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                    }
                    else
                    {
                        src->offCameraTimer = 0;
                    }
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(src->aiVars);
                    if ( src->glow.typeAndFlags != 255 )
                        sfxHolger_TickGlowAnchor_481C4E(&src->glow, src->base.inst, *(float *)data);
                    break;
            }
            break;
        case MSG_EVENT_RENDER:
            view = data;
            if ( src->variant != SHUTTLE_VARIANT_RAPTOR )
            {
                wingMatrix = &src->tnode_Wing1->matrix;
                wingNode = src->wng1Node;
                math_SetIdentity_568550(wingMatrix);
                if ( (wingNode->flags & 1) != 0 )
                {
                    sz = -wingNode->translate.z;
                    sy = -wingNode->translate.y;
                    sx = -wingNode->translate.x;
                    math_TranslateMatrix_568580(wingMatrix, sx, sy, sz);
                }
                if ( (wingNode->flags & 2) != 0 )
                    math_ScaleMatrix_5685F0(wingMatrix, wingNode->scale.x, wingNode->scale.y, wingNode->scale.z);
                if ( (wingNode->flags & 4) != 0 )
                    math_RotateMatrixByQuat_5690D0(wingMatrix, &wingNode->quat);
                math_RotateMatrixZ_568870(wingMatrix, src->wingAngle);
                if ( (wingNode->flags & 8) != 0 && (wingNode->flags & 1) != 0 )
                {
                    sz = wingNode->altTranslate.z + wingNode->translate.z;
                    sy = wingNode->altTranslate.y + wingNode->translate.y;
                    sx = wingNode->altTranslate.x + wingNode->translate.x;
                    math_TranslateMatrix_568580(wingMatrix, sx, sy, sz);
                }
                else if ( (wingNode->flags & 8) == 0 || (wingNode->flags & 1) != 0 )
                {
                    if ( (wingNode->flags & 1) != 0 )
                        math_TranslateMatrix_568580(wingMatrix, wingNode->translate.x, wingNode->translate.y, wingNode->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(wingMatrix, wingNode->altTranslate.x, wingNode->altTranslate.y, wingNode->altTranslate.z);
                }
                wingMatrix = &src->tnode_Wing2->matrix;
                wingNode = src->wng2Node;
                math_SetIdentity_568550(wingMatrix);
                if ( (wingNode->flags & 1) != 0 )
                {
                    sz = -wingNode->translate.z;
                    sy = -wingNode->translate.y;
                    sx = -wingNode->translate.x;
                    math_TranslateMatrix_568580(wingMatrix, sx, sy, sz);
                }
                if ( (wingNode->flags & 2) != 0 )
                    math_ScaleMatrix_5685F0(wingMatrix, wingNode->scale.x, wingNode->scale.y, wingNode->scale.z);
                if ( (wingNode->flags & 4) != 0 )
                    math_RotateMatrixByQuat_5690D0(wingMatrix, &wingNode->quat);
                sz = -src->wingAngle;
                math_RotateMatrixZ_568870(wingMatrix, sz);
                if ( (wingNode->flags & 8) != 0 && (wingNode->flags & 1) != 0 )
                {
                    sz = wingNode->altTranslate.z + wingNode->translate.z;
                    sy = wingNode->altTranslate.y + wingNode->translate.y;
                    sx = wingNode->altTranslate.x + wingNode->translate.x;
                    math_TranslateMatrix_568580(wingMatrix, sx, sy, sz);
                }
                else if ( (wingNode->flags & 8) == 0 || (wingNode->flags & 1) != 0 )
                {
                    if ( (wingNode->flags & 1) != 0 )
                        math_TranslateMatrix_568580(wingMatrix, wingNode->translate.x, wingNode->translate.y, wingNode->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(wingMatrix, wingNode->altTranslate.x, wingNode->altTranslate.y, wingNode->altTranslate.z);
                }
            }
            math_BuildMatrix4x3FromPose_46F260(&src->base.inst->part0.matrix, &src->base.pose, src->maxAxisScale);
            if ( object_QueueIfVisible_4715B2((struct hal_scene_view *)view->sceneRoot, &src->base.inst->header,
                                              &src->base.pose.position, src->boundingRadius)
              && src->glow.typeAndFlags != 255 )
            {
                sfxHolger_RenderGlowAnchor_481D18(&src->glow, &src->base.inst->header, (struct game_mission_render_payload *)view);
            }
            if ( src->hasEngineLoop == 1 )
                snd_Update3DSource_58A620(&src->engineLoop, &src->base.pose.position, &src->base.pose.velocity, 0x6Eu);
            break;
        case MSG_EVENT_HIT:
            hit = data;
            if ( ai_GetTierParam_40108C(src->aiVars) > 0 )
            {
                if ( hit->impactOrigin )
                {
                    sfxJens_OffsetHitPointAlongNormal_485543((float *)hit->impactOrigin, 0, &origin, 0.2f);
                    if ( hit->weaponClass == 12 )
                    {
                        explosions_SpawnIonFlashSmall_4C3068(&origin, 0.40000001f);
                    }
                    else
                    {
                        sfxJens_SpawnSplashGlowEmitter_48373C(&origin, 0.050000001f, 0.2f);
                        explosions_SpawnFireBurstSized_4C300B(&origin, 0.2f);
                    }
                }
                shuttle_PlayHitSfx_4A9AD7(src);
                /* the binary pushes 500; the hook takes no parameter */
                if ( ai_GetFaction_4019AF(src->aiVars) == 1 && !game_CutsceneActive_7041CF )
                    nop_NonArcadeHook_48AEEF();
                if ( ai_SubtractTierParam_4010BD(src->aiVars, hit->damageAmount) <= 0 )
                {
                    shuttle_BeginDeath_4A9D3F(src, hit->projectileMsgId, hit->senderTargetMsgId, hit->weaponClass);
                    message_RemoveFromGroup_46D679(src->msgGrpHandles[0], self);
                    message_RemoveFromGroup_46D679(src->msgGrpHandles[1], self);
                    message_RemoveFromGroup_46D679(src->msgGrpHandles[2], self);
                    if ( src->msgGrpHandles[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(src->msgGrpHandles[3], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        src->def->base.base.deathFx.flagId,
                        src->def->base.base.deathFx.flagValue,
                        src->def->base.base.deathFx.counterAId,
                        src->def->base.base.deathFx.counterADelta,
                        src->def->base.base.deathFx.counterBId,
                        src->def->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_MarkMessageUntargetable_402644(self);
                }
            }
            /* the projectile message is destroyed on every HIT path */
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            break;
        case MSG_EVENT_COLLISION_SHOVE:
            shoveSenderId = data;
            if ( *(uint16_t *)data != 0xFFFF )
            {
                senderPose = message_GetPositionById_46E438(*shoveSenderId);
                worldStrafeVec.x = src->base.pose.position.x - senderPose->position.x;
                worldStrafeVec.y = src->base.pose.position.y - senderPose->position.y;
                worldStrafeVec.z = src->base.pose.position.z - senderPose->position.z;
                strafeLength = (double)math_Vec3Length_568A50(&worldStrafeVec);
                strafeLen = (float)strafeLength;
                if ( strafeLength > 0.0 )
                {
                    worldStrafeVec.x = worldStrafeVec.x / strafeLen * 0.2f;
                    worldStrafeVec.y = worldStrafeVec.y / strafeLen * 0.2f;
                    worldStrafeVec.z = worldStrafeVec.z / strafeLen * 0.2f;
                    aiMovement_RequestStrafeOffset_40406B(src->aiVars, &worldStrafeVec);
                }
            }
            break;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            break;
        case MSG_EVENT_COMMAND:
            cmdPayload = data;
            /* sub-kind: signed byte at payload +0x18 (senders write only that byte) */
            switch ( *(int8_t *)(cmdPayload + 0x18) )
            {
                case 0:
                    /* dword +0 == 1: ftol(param1 +4) != 0 -> deploy at rate 1/param2 (+8), else fold at -1/param2 */
                    if ( *(int *)cmdPayload == 1 )
                    {
                        if ( (int32_t)*(float *)(cmdPayload + 4) )
                        {
                            if ( !(*(float *)(cmdPayload + 8) > 0.0f) )
                                _assert(EV_KIND_USER_PARAM2_GT_ZERO_5FF030, SHUTTLE_C_5FF000, 1202);
                            src->wingDeployRate = 1.0f / *(float *)(cmdPayload + 8);
                            shuttle_PlayWingDeploySfx_4A9BB7(src);
                        }
                        else
                        {
                            if ( !(*(float *)(cmdPayload + 8) > 0.0f) )
                                _assert(EV_KIND_USER_PARAM2_GT_ZERO_5FEFE4, SHUTTLE_C_5FEFB4, 1195);
                            src->wingDeployRate = -1.0f / *(float *)(cmdPayload + 8);
                            shuttle_PlayWingFoldSfx_4A9BEF(src);
                        }
                    }
                    break;
                case 1:
                    /* delay dword +0, flagIdx byte +9, flagValue byte +10, counterIdx byte +8, threshold dword +4 */
                    aiMovement_RequestPathSwitch_40667C(
                        src->aiVars,
                        *(float *)cmdPayload,
                        cmdPayload[9],
                        cmdPayload[10],
                        cmdPayload[8],
                        *(int *)(cmdPayload + 4));
                    break;
                case 6:
                    /* relay as HIT {id word +0, 0xFFFF, class 7, damage word +2, no impact}; not for the boss */
                    if ( src->variant != SHUTTLE_VARIANT_BOSS )
                    {
                        relayHit.projectileMsgId = *(uint16_t *)cmdPayload;
                        relayHit.senderTargetMsgId = 0xFFFF;
                        relayHit.weaponClass = 7;
                        relayHit.damageAmount = *(uint16_t *)(cmdPayload + 2);
                        relayHit.impactOrigin = 0;
                        message_PingTarget_46D80A(self->Id, MSG_EVENT_HIT, &relayHit);
                    }
                    break;
                case 7:
                    /* '+zone' name pointer at +0; keeps the current speed */
                    zoneName = *(char **)cmdPayload;
                    if ( *zoneName == '+' )
                    {
                        int aggressiveness;
                        float maxTurnDeg;
                        float speed;

                        roamSetMask = 0;
                        aggressiveness = src->def->roamAggressiveness;
                        maxTurnDeg = src->def->roamMaxTurnDeg;
                        speed = (float)aiMovement_GetCurrentSpeed_406830(src->aiVars);
                        aiMovement_BeginStateRoamZone_407690(src->aiVars, zoneName + 1, speed, maxTurnDeg, aggressiveness);
                        if ( src->def->roamSkipTerrainRays )
                            roamSetMask = 64;
                        if ( src->def->roamSkipObjectRays )
                            roamSetMask = (int16_t)(roamSetMask | 0x80);
                        aiMovement_SetClearModeFlags_4066DC(src->aiVars, roamSetMask, (int16_t)~roamSetMask);
                    }
                    break;
                case 8:
                    /* faction switch, full dword at +0 */
                    if ( ai_GetTierParam_40108C(src->aiVars) > 0 )
                    {
                        message_RemoveFromGroup_46D679(src->msgGrpHandles[1], self);
                        src->msgGrpHandles[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)cmdPayload != 1)], self);
                        message_RemoveFromGroup_46D679(src->msgGrpHandles[2], self);
                        src->msgGrpHandles[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)cmdPayload != 1 ? 9 : 7], self);
                        if ( src->msgGrpHandles[3] != 0xFFFF )
                        {
                            message_RemoveFromGroup_46D679(src->msgGrpHandles[3], self);
                            if ( src->def->joinsSecondaryAttackGroup )
                                src->msgGrpHandles[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (*(int *)cmdPayload != 1)], self);
                        }
                        ai_SetFaction_401954(src->aiVars, *(int *)cmdPayload);
                    }
                    break;
                default:
                    return 1;
            }
            break;
        default:
            return 1;
    }
    return 1;
}

void __cdecl shuttle_OnInit_4A9295(struct message_object *self)
{
    uint8_t variant;
    struct shuttle_def *bossDef;
    struct shuttle_state *state;
    struct shuttle_def *def;

    state = self->vars;
    state->mode = 0;
    state->muzzleToggle = 0;
    def = state->def;
    ai_LoadOrCacheTierParam_401000(state->aiVars, &def->base.base.hitPoints, &def->base.base.header);
    ai_SetFaction_401954(state->aiVars, state->def->faction);
    variant = state->variant;
    if ( variant )
    {
        if ( variant == SHUTTLE_VARIANT_HEAVY )
        {
            const struct shuttle_laser_def *ldef = (const struct shuttle_laser_def *)def;

            ai_BeginTargetSearch_4019BE(
                state->aiVars,
                ldef->searchAngleDeg[game_DifficultyIndex_705508],
                ldef->searchRange[game_DifficultyIndex_705508],
                ldef->searchAngleDeg[game_DifficultyIndex_705508],
                ldef->searchRange[game_DifficultyIndex_705508]);
            ai_RegisterBehaviorCallback_402761(
                state->aiVars,
                ldef->laserFire.intervalBase,
                ldef->laserFire.intervalAfterTrigger,
                ldef->laserFire.maxCounter,
                ldef->laserFire.intervalJitterScale,
                shuttle_HeavyFireLaser_4A971F,
                0,
                10.0f,
                15.0f,
                0.0f);
        }
        else if ( variant == SHUTTLE_VARIANT_BOSS )
        {
            bossDef = def;
            ai_BeginTargetSearch_4019BE(
                state->aiVars,
                def->searchAngleDeg[game_DifficultyIndex_705508],
                def->searchRange[game_DifficultyIndex_705508],
                def->searchAngleDeg[game_DifficultyIndex_705508],
                def->searchRange[game_DifficultyIndex_705508]);
            ai_RegisterBehaviorCallback_402761(
                state->aiVars,
                bossDef->laserFire.intervalBase,
                bossDef->laserFire.intervalAfterTrigger,
                bossDef->laserFire.maxCounter,
                bossDef->laserFire.intervalJitterScale,
                shuttle_HeavyFireLaser_4A971F,
                0,
                10.0f,
                15.0f,
                0.0f);
            ai_RegisterBehaviorCallback_402761(
                state->aiVars,
                bossDef->missileFire.intervalBase,
                bossDef->missileFire.intervalAfterTrigger,
                bossDef->missileFire.maxCounter,
                bossDef->missileFire.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))shuttle_BossFireMissile_4A990E,
                1,
                5.0f,
                50.0f,
                0.0f);
        }
    }
    else
    {
        const struct shuttle_laser_def *ldef = (const struct shuttle_laser_def *)def;

        ai_BeginTargetSearch_4019BE(
            state->aiVars,
            ldef->searchAngleDeg[game_DifficultyIndex_705508],
            ldef->searchRange[game_DifficultyIndex_705508],
            ldef->searchAngleDeg[game_DifficultyIndex_705508],
            ldef->searchRange[game_DifficultyIndex_705508]);
        ai_RegisterBehaviorCallback_402761(
            state->aiVars,
            ldef->laserFire.intervalBase,
            ldef->laserFire.intervalAfterTrigger,
            ldef->laserFire.maxCounter,
            ldef->laserFire.intervalJitterScale,
            shuttle_ImpShuttleFireLaser_4A955E,
            0,
            10.0f,
            15.0f,
            0.0f);
    }
}

int __cdecl shuttle_ImpShuttleFireLaser_4A955E(struct message_object *self, int subCounter)
{
    struct shuttle_state *state;
    float maxAngleSec;
    math_pose dst;
    float guidedTargetMsgIdAsFloat;

    state = self->vars;
    if ( !(state->wingAngle >= 90.0f) )
        return 0;
    if ( state->muzzleToggle )
    {
        if ( subCounter )
        {
            object_GetAnchorTransform_471F3F(state->base.inst, B_D_5FF058, 1, &dst.position, 0, 0);
            state->muzzleToggle ^= 1;
        }
        else
        {
            object_GetAnchorTransform_471F3F(state->base.inst, B_D_5FF054, 0, &dst.position, 0, 0);
            ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.16666667f, 0);
        }
    }
    else if ( subCounter )
    {
        object_GetAnchorTransform_471F3F(state->base.inst, A_C_5FF050, 1, &dst.position, 0, 0);
        state->muzzleToggle ^= 1;
    }
    else
    {
        object_GetAnchorTransform_471F3F(state->base.inst, A_C_5FF04C, 0, &dst.position, 0, 0);
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.16666667f, 0);
    }
    maxAngleSec = ((struct shuttle_laser_def *)state->def)->laserMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec != 0.0f && !isnan(maxAngleSec) )
        ai_TurnAxesTowardTarget_402B49(state->aiVars, &dst, 10.0f, maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
    {
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &shuttle_LaserSpreadTier0_5FEDA8,
            1u,
            10.0f,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 18.0f, 0.30000001f, 0, 72, 0x6Eu, 0x28u);
    }
    return 0;
}

int __cdecl shuttle_HeavyFireLaser_4A971F(struct message_object *self, int subCounter)
{
    struct shuttle_state *state;
    float maxAngleSec;
    math_pose dst;
    float guidedTargetMsgIdAsFloat;

    state = self->vars;
    if ( !(state->wingAngle >= 70.0f) )
        return 0;
    if ( state->muzzleToggle )
    {
        if ( subCounter )
        {
            object_GetAnchorTransform_471F3F(state->base.inst, C_D_5FF068, 1, &dst.position, 0, 0);
            state->muzzleToggle ^= 1;
        }
        else
        {
            object_GetAnchorTransform_471F3F(state->base.inst, C_D_5FF064, 0, &dst.position, 0, 0);
            ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.16666667f, 0);
        }
    }
    else if ( subCounter )
    {
        object_GetAnchorTransform_471F3F(state->base.inst, A_B_5FF060, 1, &dst.position, 0, 0);
        state->muzzleToggle ^= 1;
    }
    else
    {
        object_GetAnchorTransform_471F3F(state->base.inst, A_B_5FF05C, 0, &dst.position, 0, 0);
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.16666667f, 0);
    }
    if ( state->variant == SHUTTLE_VARIANT_HEAVY )
        maxAngleSec = ((struct shuttle_laser_def *)state->def)->laserMaxTurnDeg[game_DifficultyIndex_705508];
    else
        maxAngleSec = state->def->aimMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec != 0.0f && !isnan(maxAngleSec) )
        ai_TurnAxesTowardTarget_402B49(state->aiVars, &dst, 10.0f, maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
    {
        ai_FireProjectile_402A26(
            state->aiVars,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &shuttle_LaserSpreadTier1_5FEDB8,
            1u,
            10.0f,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 18.0f, 0.30000001f, 0, 72, 0x6Eu, 0x28u);
    }
    return 0;
}

int __cdecl shuttle_BossFireMissile_4A990E(struct message_object *self)
{
    uint16_t missileMsgId;
    struct weapons_ProjectileCommand lockCmd;
    struct shuttle_state *state;
    float maxAngleSec;
    struct shuttle_def *def;
    math_pose dst;
    float guidedTargetMsgIdAsFloat;

    state = self->vars;
    if ( !(state->wingAngle >= 70.0f) )
        return 0;
    object_GetAnchorTransform_471F3F(state->base.inst, SCND_5FF06C, state->muzzleToggle, &dst.position, 0, 0);
    state->muzzleToggle ^= 1;
    def = state->def;
    maxAngleSec = def->aimMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec != 0.0f && !isnan(maxAngleSec) )
        ai_TurnAxesTowardTarget_402B49(state->aiVars, &dst, 5.0f, maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(state->aiVars, &dst.position, 1, &guidedTargetMsgIdAsFloat) == 1 )
    {
        missileMsgId = ai_FireProjectile_402A26(
                           state->aiVars,
                           WPN_TYPE_MISSILE_HEAVY,
                           &dst,
                           &shuttle_MissileSpread_5FEDC8,
                           0,
                           5.0f,
                           guidedTargetMsgIdAsFloat);
        lockCmd.command = 0;
        memset(&lockCmd.trackingPeriod, 0, 12);
        lockCmd.lockParam10 = -1.0f;
        lockCmd.trackingMode = 1;
        lockCmd.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(state->aiVars);
        message_PingTarget_46D80A(missileMsgId, MSG_EVENT_PROJECTILE_COMMAND, &lockCmd);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 18.0f, 0.30000001f, 0, 48, 0x78u, 0x50u);
    }
    return 0;
}

void __cdecl shuttle_PlayDeathExplosionSfx_4A9A7A(struct shuttle_state *state)
{
    if ( state->variant == SHUTTLE_VARIANT_RAPTOR )
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 24.0f, 0.80000001f, 0, 34, 0x7Fu, 0x50u);
    else
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 24.0f, 0.30000001f, 0, 34, 0x7Du, 0x50u);
}

void __cdecl shuttle_PlayHitSfx_4A9AD7(struct shuttle_state *state)
{
    if ( state->variant == SHUTTLE_VARIANT_RAPTOR )
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 20.0f, 0.30000001f, 0, 79, 0x78u, 0x50u);
    else
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 18.0f, 0.1f, 0, 79, 0x78u, 0x50u);
}

void __cdecl shuttle_StartEngineLoop_4A9B34(struct shuttle_state *state)
{
    if ( state->variant == SHUTTLE_VARIANT_RAPTOR )
    {
        state->hasEngineLoop = 1;
        snd_StartLoopSource3D_58AD55(
            &state->engineLoop, &state->base.pose.position, &state->base.pose.velocity,
            18.0f, 0.60000002f, 15, 83, 1u, 0x7Fu, 0x28u);
    }
    else
    {
        state->hasEngineLoop = 1;
        snd_StartLoopSource3D_58AD55(
            &state->engineLoop, &state->base.pose.position, &state->base.pose.velocity,
            14.0f, 0.40000001f, 15, 57, 1u, 0x78u, 0x28u);
    }
}

void __cdecl shuttle_PlayWingDeploySfx_4A9BB7(struct shuttle_state *state)
{
    if ( state->variant != SHUTTLE_VARIANT_RAPTOR )
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 10.0f, 0.1f, 0, 80, 0x78u, 0x28u);
}

void __cdecl shuttle_PlayWingFoldSfx_4A9BEF(struct shuttle_state *state)
{
    if ( state->variant != SHUTTLE_VARIANT_RAPTOR )
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 10.0f, 0.1f, 0, 80, 0x78u, 0x28u);
}

void __cdecl shuttle_UpdateWingDeploy_4A9C27(struct shuttle_state *state, float dt)
{
    if ( !(state->wingDeployRate > 0.0f) )
    {
        if ( state->wingDeployRate >= 0.0f )
            return;
        state->wingDeployT = state->wingDeployRate * dt + state->wingDeployT;
        if ( !(state->wingDeployT >= 0.0f) )
        {
            state->wingDeployT = 0.0f;
            state->wingDeployRate = 0.0f;
        }
    }
    else
    {
        state->wingDeployT = state->wingDeployRate * dt + state->wingDeployT;
        if ( state->wingDeployT > 1.0f )
        {
            state->wingDeployT = 1.0f;
            state->wingDeployRate = 0.0f;
        }
    }
    /* pi is a float constant; 1.0, 2.0, 110.0 are double constants */
    state->wingAngle = (float)((1.0 - (cos((double)state->wingDeployT * (double)3.1415927f) + 1.0) / 2.0) * 110.0);
}

void __cdecl shuttle_BeginDeath_4A9D3F(struct shuttle_state *state, uint16_t projectileMsgId,
                                      uint16_t senderTargetMsgId, int weaponClass)
{
    double fxScale;
    float baseScale;
    float peakScale;
    float burstSize;
    int tumbleRand;
    float debrisSpawnRate;
    int spawnRateRand;
    float debrisChunkScale;
    int chunkScaleRand;
    float debrisLifetime;
    int lifetimeRand;
    math_vec3 outScaled;
    math_vec3 outUnitDir;
    int debrisCount;
    int i;
    math_pose fxPose;

    (void)projectileMsgId;
    (void)senderTargetMsgId;

    /* death kind: 0 explode, 2 ion fall */
    i = 0;
    if ( weaponClass == 12 )
        i = 2;
    if ( i )
    {
        state->mode = 2;
    }
    else
    {
        burstSize = state->boundingRadius * 4.0f;
        explosions_SpawnFireBurstSized_4C300B(&state->base.pose.position, burstSize);
        state->mode = 4;
        memcpy(&fxPose, state, 0x30u);
        if ( state->variant )
        {
            fxPose.velocity.x = state->boundingRadius * 0.60000002f;
            fxPose.velocity.y = state->boundingRadius * 0.60000002f;
            fxScale = state->boundingRadius * 0.60000002f;
        }
        else
        {
            fxPose.velocity.x = state->boundingRadius * 1.0f;
            fxPose.velocity.y = state->boundingRadius * 1.0f;
            fxScale = state->boundingRadius * 1.0f;
        }
        fxPose.velocity.z = (float)fxScale;
        peakScale = state->boundingRadius * 1.2f;
        baseScale = state->boundingRadius * 0.80000001f;
        sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &fxPose, 0, baseScale, peakScale, 0.5f);
        sfxJens_SpawnWaterMistEmitter_483197(&state->base.pose.position, 0xFFFFu, 1.0f, 0.69999999f, 1.2f, 0.5f);
        debrisCount = rand() % 5 + 5;
        for ( i = 0; i < debrisCount; ++i )
        {
            baseScale = state->boundingRadius / 2.0f;
            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, baseScale, 135, 0, 0);
            outScaled.x = outScaled.x + state->base.pose.position.x;
            outScaled.y = outScaled.y + state->base.pose.position.y;
            outScaled.z = outScaled.z + state->base.pose.position.z;
            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
            lifetimeRand = rand() & 0x7F;
            debrisLifetime = (float)(fabs((lifetimeRand - 64.0) / (double)213.33333f) + 0.300000011920929);
            chunkScaleRand = rand() & 0x7F;
            debrisChunkScale = (float)(fabs((chunkScaleRand - 64.0) / 128.0) + 1.0);
            spawnRateRand = rand() & 0x7F;
            debrisSpawnRate = (float)(fabs((spawnRateRand - 64.0) / 32.0 * 5.0) + 40.0);
            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, debrisSpawnRate, debrisChunkScale, debrisLifetime);
        }
    }
    do
    {
        state->deathTumbleAxis.x = (float)(((rand() & 0x7F) - 64.0) / 64.0);
        state->deathTumbleAxis.y = (float)(((rand() & 0x7F) - 64.0) / 64.0);
        state->deathTumbleAxis.z = (float)(((rand() & 0x7F) - 64.0) / 64.0);
    }
    while ( math_Vec3Length_568A50(&state->deathTumbleAxis) == 0.0 );
    math_Vec3Normalize_568A80(&state->deathTumbleAxis);
    tumbleRand = rand() & 0x7F;
    state->deathTumbleSpeed = (float)(fabs((tumbleRand - 64.0) / 16.0) + 4.0);
}

void __cdecl shuttle_TickDisabledFall_4AA13E(struct shuttle_state *state, float dt)
{
    double groundY;
    float groundYf;
    float degrees;
    math_vec3 rotated;
    math_quat q;

    if ( state->mode == 2 )
    {
        state->base.pose.position.x = state->base.pose.velocity.x * dt + state->base.pose.position.x;
        state->base.pose.position.y = state->base.pose.velocity.y * dt + state->base.pose.position.y;
        state->base.pose.position.z = state->base.pose.velocity.z * dt + state->base.pose.position.z;
        if ( aiMovement_SweepShoveFirstCraft_40AA5C(state->aiVars, dt, 100) == 1 )
            state->mode = 3;
        state->base.pose.velocity.y = 2.2f * dt + state->base.pose.velocity.y;
        groundY = world_QueryHeightAndNormal_4C8BA0(
                      state->base.pose.position.x,
                      state->base.pose.position.z,
                      &camera_QueryHeightAndNormalContext_7064A4,
                      0);
        groundYf = (float)groundY;
        if ( !(groundY >= state->base.pose.position.y) )
        {
            state->base.pose.position.y = groundYf;
            state->mode = 3;
        }
        degrees = -state->deathTumbleSpeed;
        math_QuatFromUnitAxisAngle_568CE0(&q, &state->deathTumbleAxis, degrees);
        math_QuatRotateVector_568D90(&q, &state->base.pose.axisX, &rotated);
        state->base.pose.axisX = rotated;
        math_QuatRotateVector_568D90(&q, &state->base.pose.axisY, &rotated);
        state->base.pose.axisY = rotated;
    }
}
