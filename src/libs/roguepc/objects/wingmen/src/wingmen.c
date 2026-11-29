/**
 * @file wingmen.c
 * @brief AI-flown player-wingman craft driver (X-Wing / Y-Wing / A-Wing /
 *        V-Wing / Snowspeeder / Millennium Falcon / TIE / T-16).
 *
 * Faithful 1:1 port of Wingmen.c
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Wingmen.c).
 */

#include "internal/wingmen_internal.h"

/*----- (004B5AC0) --------------------------------------------------------*/
int __cdecl wingmen_HandleMessage_4B5AC0(struct message_object *self, message_event_type eventType, void *data)
{
    uint16_t v3;
    long double v5;
    int v6;
    float sx;
    float sy;
    float sz;
    math_pose deathAnchor;
    struct damage_event *hit;
    math_vec3 worldStrafeVec;
    math_pose *PositionById_46E438;
    float v14;
    uint16_t *v15;
    struct shadows_state ***v16;
    float tickDt;
    int splineDef;
    char *splineName;
    int *forcedOverrideArgs;
    char *name;
    struct wingman_def *def;
    struct craft_engine_sound_initData initData;
    float v24;
    struct wingman_state *wman;

    wman = (struct wingman_state *)self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            def = (struct wingman_def *)data;
            forcedOverrideArgs = (int *)data;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_WINGMAN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600338, WINGMEN_C_600308, 1452);
            switch ( def->wingmanType )
            {
                case WINGMAN_YWING:
                    name = "wmywng";
                    break;
                case WINGMAN_AWING:
                    name = "wmawng";
                    break;
                case WINGMAN_VWING:
                    name = "wmvwng";
                    break;
                case WINGMAN_SPEEDER:
                    name = "wmspdr";
                    break;
                case WINGMAN_FALCON:
                    name = "wmfalc";
                    break;
                case WINGMAN_TIE:
                    name = (char *)wingmen_hobKey_Tie_60039C;
                    break;
                case WINGMAN_T16:
                    name = (char *)wingmen_hobKey_T16_6003A0;
                    break;
                default:
                    name = "wmxwng";
                    break;
            }
            wman->base.inst = object_LookupAndAllocInstance_4706D7(name);
            if ( !wman->base.inst )
                _assert(WMAN_INST_NEQ_NULL_6003D4, WINGMEN_C_6003A4, 1467);
            wman->def = def;
            wman->base.pose.position.x = def->base.header.spawnPosition.x;
            wman->base.pose.position.y = def->base.header.spawnPosition.y;
            wman->base.pose.position.z = def->base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &wman->base.pose,
                def->base.header.spawnEulerXYZ.x,
                def->base.header.spawnEulerXYZ.y,
                def->base.header.spawnEulerXYZ.z);
            wman->base.pose.velocity.z = 0.0f;
            wman->base.pose.velocity.y = 0.0f;
            wman->base.pose.velocity.x = 0.0f;
            v24 = 1.0f / wman->base.inst->header.modelData->alpha;
            wman->matrixBuildScale = v24 * def->base.header.scaleXYZ.x;
            sz = v24 * def->base.header.scaleXYZ.z;
            sy = v24 * def->base.header.scaleXYZ.y;
            sx = v24 * def->base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&wman->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&wman->base.inst->part0.matrix, def->base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&wman->base.inst->part0.matrix, def->base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&wman->base.inst->part0.matrix, def->base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &wman->base.inst->part0.matrix,
                wman->base.pose.position.x,
                wman->base.pose.position.y,
                wman->base.pose.position.z);
            self->positionPtr = &wman->base.pose.position;
            self->target = wman->base.inst;
            wman->renderVisibilityRadius = wman->base.inst->header.modelData->boundingRadius * wman->def->base.header.scaleXYZ.x;
            aiSys_AttachToCraft_40AC10(
                &wman->aiVars,
                0,
                self,
                (void (__cdecl *)(struct message_object *, void *, int *))wingmen_AiPostAttachCallback_4B6930,
                (int *)(eventType != MSG_EVENT_INIT ? forcedOverrideArgs : 0));
            wman->behaviorClass = (uint8_t)def->wingmanType;
            wingmen_RegisterBehaviorCallback_4B6ABE(wman);
            if ( wman->stateMachine == 4 )
            {
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[18], self);
                wman->engineSoundMsgId = (uint16_t)-1;
            }
            else
            {
                splineName = (char *)def + def->splineNameOffset;
                if ( *splineName != 45 )
                {
                    splineDef = (int)l3d_FindBoxByName_4CBA48(splineName);
                    if ( !splineDef )
                        _assert(SPLINE_NEQ_NULL_600418, WINGMEN_C_6003E8, 1510);
                    aiMovement_BeginSplineFollow_403C70(
                        wman->aiVars,
                        (struct aiSys_SplineDef *)splineDef,
                        wman->def->followParams.moveSpeed,
                        wman->def->splineStartProgress,
                        wman->def->followParams.aiSplineParam_b,
                        wman->def->followParams.aiSplineParam_c,
                        1.5f);
                    aiMovement_ConfigureSway_403FBE(wman->aiVars, wman->def->followParams.aiSplineParam_a,
                                                              2.0f /* 0x4B5E38 push 40000000h */, 10.0f);
                    wman->stateMachine = 1;
                }
                wman->msgGroupIdGen = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
                wman->msgGroupIdLeader = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[18], self);
                wman->msgGroupIdFaction = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[def->faction != 1 ? 0 : 5],
                    self);
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[15], self);
                if ( def->joinAllyGroup )
                    wman->msgGroupIdAlly = message_AddToGroupSorted_46D459(
                        message_GroupIds_7071A0[13 - (def->faction != 1)],
                        self);
                else
                    wman->msgGroupIdAlly = (uint16_t)-1;
                initData.msgTargetId = self->Id;
                initData.craftType = (uint16_t)(wman->behaviorClass + 9);
                v3 = message_NewObject_46DB96(
                    (int (__cdecl *)(struct message_object *, enum message_event_type, void *))craft_EngineSoundHandler_414510,
                    &initData,
                    MSG_OMEM_SMALL,
                    0x64u);
                wman->engineSoundMsgId = v3;
            }
            switch ( wman->behaviorClass )
            {
                case 0u:
                    wman->shadowState = shadows_AllocState_48785B(0.25f, 0.25f, 2);
                    break;
                case 1u:
                    wman->shadowState = shadows_AllocState_48785B(0.15000001f, 0.30000001f, 3);
                    break;
                case 2u:
                    wman->shadowState = shadows_AllocState_48785B(0.125f, 0.125f, 0);
                    break;
                case 3u:
                    wman->shadowState = shadows_AllocState_48785B(0.2f, 0.15000001f, 1);
                    break;
                case 4u:
                    wman->shadowState = shadows_AllocState_48785B(0.125f, 0.125f, 4);
                    break;
                case 5u:
                    wman->shadowState = 0;
                    break;
                case 6u:
                    wman->shadowState = 0;
                    break;
                case 7u:
                    wman->shadowState = shadows_AllocState_48785B(0.25f, 0.25f, 6);
                    break;
                default:
                    break;
            }
            wman->offCameraTicks = 0;
            return 1;
        case MSG_EVENT_DESTROY:
            wingmen_HandleDestroy_4B8B10(wman);
            if ( wman->shadowState )
                gsys_free_584960(wman->shadowState);
            ai_ReleaseLevelObjectSlot_401718(wman->aiVars, 0, &wman->def->base.header, 0, &wman->def->base.deathFx);
            aiSys_DetachAiVars_40B096(&wman->aiVars);
            object_DisposeInstance_4710E0(&wman->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            tickDt = *(float *)data;
            if ( wman->def->base.header.objCfg.gate.flagIdx
                && !mission_GameSystemFlags_70547F[wman->def->base.header.objCfg.gate.flagIdx]
                || wman->def->base.header.objCfg.gate.counterIdx
                && mission_Counters_70525C[wman->def->base.header.objCfg.gate.counterIdx] < wman->def->base.header.objCfg.gate.threshold )
            {
                goto LABEL_57;
            }
            l3d_RaycastSplineNodeList_4CC520(
                &wman->base.pose.position.x,
                tickDt,
                wman->def->base.header.objCfg.eventTriggerNodes);
            switch ( wman->stateMachine )
            {
                case 1u:
                    aiMovement_TickByState_404198(wman->aiVars, tickDt);
                    if ( !wman->behaviorClass )
                        wingmen_TickWingsAndAudio_4B8928(wman, tickDt);
                    math_BuildMatrix4x3FromPose_46F260(&wman->base.inst->part0.matrix, &wman->base.pose, wman->matrixBuildScale);
                    ai_PickTargetFromCategories_401A6A(
                        wman->aiVars,
                        wman->def->targetCategoryPrimary,
                        wman->def->targetCategorySecondary,
                        tickDt);
                    if ( ai_TargetInSecondaryCone_402230(wman->aiVars) )
                        ai_TickBehaviorCallbackByIdx_4029DF(wman->aiVars, tickDt, 0, 0);
                    wingmen_PlayPilotChatter_4B7906(wman, *(int *)&tickDt, 2);
                    break;
                case 2u:
                case 3u:
                    wingmen_TickCrashSequence_4B83D4(wman, tickDt);
                    break;
                case 4u:
                    wingmen_PlayPilotChatter_4B7906(wman, *(int *)&tickDt, 4);
                    break;
                default:
                    break;
            }
            if ( wman->def->despawnWhenOffCamera )
            {
                if ( wman->stateMachine == 1 || wman->stateMachine == 4 )
                {
                    if ( l3d_IsActiveCameraInRangeOf_4CC03B(&wman->base.pose.position) )
                    {
                        wman->offCameraTicks = 0;
                    }
                    else if ( ++wman->offCameraTicks > 20 )
                    {
LABEL_57:
                        message_DestroyObject_46E051(self->Id);
                        return 1;
                    }
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(wman->aiVars);
                }
            }
            else
            {
                wman->offCameraTicks = 0;
                aiSys_DestroyAiCraftAtPathEnd_40B24C(wman->aiVars);
            }
            return 1;
        case MSG_EVENT_RENDER:
            v16 = (struct shadows_state ***)data;
            object_QueueIfVisible_4715B2(
                *(struct hal_scene_view **)data,
                &wman->base.inst->header,
                &wman->base.pose.position,
                wman->renderVisibilityRadius);
            if ( wman->shadowState )
                shadows_TickAndProject_487B58((struct hal_scene_node **)v16[2], (struct hal_scene_view *)*v16, &wman->base.pose, wman->shadowState);
            return 1;
        case MSG_EVENT_HIT:
            hit = (struct damage_event *)data;
            if ( ai_GetTierParam_40108C(wman->aiVars) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(hit);
                if ( !wman->suppressNextHitSfx )
                    wingmen_PlayHitSfx_4B6DE6(&wman->base.pose);
                wman->suppressNextHitSfx = 0;
                if ( hit->projectileMsgId != 0xFFFF )
                {
                    v6 = hit->senderTargetMsgId;
                    if ( v6 != world_GetPlayerCraftMsgId_4D9D7D(0) )
                        wingmen_PlayPilotChatter_4B7906(wman, 0, 0);
                }
                if ( ai_SubtractTierParam_4010BD(wman->aiVars, hit->damageAmount) <= 0 )
                {
                    object_GetAnchorTransform_471F3F(wman->base.inst, "zb", 0, &deathAnchor.position, 0, 0);
                    wman->gravityOffset = deathAnchor.position.y - wman->base.pose.position.y;
                    wman->stateMachine = 2;
                    wingmen_PlayPilotChatter_4B7906(wman, 0, 3);
                    wingmen_SpawnDeathFx_4B80F4(wman);
                    message_RemoveFromGroup_46D679(wman->msgGroupIdGen, self);
                    message_RemoveFromGroup_46D679(wman->msgGroupIdLeader, self);
                    message_RemoveFromGroup_46D679(wman->msgGroupIdFaction, self);
                    if ( wman->msgGroupIdAlly != 0xFFFF )
                        message_RemoveFromGroup_46D679(wman->msgGroupIdAlly, self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        wman->def->base.deathFx.flagId,
                        wman->def->base.deathFx.flagValue,
                        wman->def->base.deathFx.counterAId,
                        wman->def->base.deathFx.counterADelta,
                        wman->def->base.deathFx.counterBId,
                        wman->def->base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_MarkMessageUntargetable_402644(self);
                }
            }
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            return 1;
        case MSG_EVENT_COLLISION_SHOVE:
            v15 = (uint16_t *)data;
            if ( *(uint16_t *)data != 0xFFFF )
            {
                PositionById_46E438 = message_GetPositionById_46E438(*v15);
                worldStrafeVec.x = wman->base.pose.position.x - PositionById_46E438->position.x;
                worldStrafeVec.y = wman->base.pose.position.y - PositionById_46E438->position.y;
                worldStrafeVec.z = wman->base.pose.position.z - PositionById_46E438->position.z;
                v5 = math_Vec3Length_568A50(&worldStrafeVec);
                v14 = (float)v5;
                if ( v5 > 0.0 )
                {
                    worldStrafeVec.x = worldStrafeVec.x / v14 * 0.5f;
                    worldStrafeVec.y = worldStrafeVec.y / v14 * 0.5f;
                    worldStrafeVec.z = worldStrafeVec.z / v14 * 0.5f;
                    aiMovement_RequestStrafeOffset_40406B(wman->aiVars, &worldStrafeVec);
                }
            }
            wman->suppressNextHitSfx = 1;
            wingmen_PlayExplosionSfx_4B6E0E(&wman->base.pose);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_COMMAND:
            switch ( *((uint8_t *)data + 24) )
            {
                case 0:
                    if ( *(int32_t *)data == 2 && !wman->behaviorClass )
                    {
                        if ( (unsigned int)(int32_t)(*((float *)data + 1)) )
                        {
                            wman->wingAnimPhaseVel = 1.0f;
                            snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.0f, 0, 31, 0x5Au, 0);
                        }
                        else
                        {
                            wman->wingAnimPhaseVel = -1.0f;
                            snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.0f, 0, 32, 0x5Au, 0);
                        }
                    }
                    break;
                case 1:
                    aiMovement_RequestPathSwitch_40667C(
                        wman->aiVars,
                        *(const float *)data,
                        *((uint8_t *)data + 9),
                        *((uint8_t *)data + 10),
                        *((uint8_t *)data + 8),
                        *((int32_t *)data + 1));
                    break;
                case 4:
                    wman->weaponMode = *(uint8_t *)data;
                    break;
                case 8:
                    if ( ai_GetTierParam_40108C(wman->aiVars) > 0 )
                    {
                        message_RemoveFromGroup_46D679(wman->msgGroupIdLeader, self);
                        wman->msgGroupIdLeader = message_AddToGroupSorted_46D459(
                            message_GroupIds_7071A0[23 - (*(int32_t *)data != 1)],
                            self);
                        message_RemoveFromGroup_46D679(wman->msgGroupIdFaction, self);
                        wman->msgGroupIdFaction = message_AddToGroupSorted_46D459(
                            message_GroupIds_7071A0[*(int32_t *)data != 1 ? 9 : 7],
                            self);
                        if ( wman->msgGroupIdAlly != 0xFFFF )
                        {
                            message_RemoveFromGroup_46D679(wman->msgGroupIdAlly, self);
                            if ( wman->def->joinAllyGroup )
                                wman->msgGroupIdAlly = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[13 - (*(int32_t *)data != 1)],
                                    self);
                        }
                        ai_SetFaction_401954(wman->aiVars, *(int32_t *)data);
                    }
                    break;
                case 0xB:
                    wingmen_PlayPilotChatter_4B7906(wman, 0, 5);
                    break;
                default:
                    return 1;
            }
            return 1;
        case MSG_EVENT_QUERY_HP:
            *((uint16_t *)data + 1) = 39;
            return 1;
        default:
            return 1;
    }
}

/*----- (004B6930) --------------------------------------------------------*/
void __cdecl wingmen_AiPostAttachCallback_4B6930(struct message_object *self, void *initData, int reserved)
{
    struct wingman_def *def;
    struct wingman_state *wman;

    (void)initData;
    (void)reserved;
    wman = (struct wingman_state *)self->vars;
    def = wman->def;
    memset(&wman->chatterHitLastTime, 0, 0x30u);
    if ( ai_LoadOrCacheTierParam_401000(wman->aiVars, &def->base.hitPoints, &def->base.header) <= 0 )
    {
        wman->stateMachine = 4;
        wman->chatterBanterSpokenOnce = 1;
    }
    else
    {
        ai_BeginTargetSearch_4019BE(
            wman->aiVars,
            def->targetAngleDegPrim[game_DifficultyIndex_705508],
            def->targetRangePrim[game_DifficultyIndex_705508],
            def->targetAngleDegSec[game_DifficultyIndex_705508],
            def->targetRangeSec[game_DifficultyIndex_705508]);
        ai_SetFaction_401954(wman->aiVars, def->faction);
        wman->stateMachine = 0;
    }
    wman->weaponMode = 0;
    wman->suppressNextHitSfx = 0;
    if ( def->wingmanType == WINGMAN_XWING )
    {
        if ( def->wingsOpenAtSpawn )
        {
            wman->wingPivotAngleDeg = 10.0f;
            wman->wingAnimPhase = 1.0f;
        }
        else
        {
            wman->wingPivotAngleDeg = 0.0f;
            wman->wingAnimPhase = 0.0f;
        }
        wman->wingAnimPhaseVel = 0.0f;
        wman->wingRotA = object_FindPartByName_471C50(&wman->base.inst->header, "wngrot_a", 0);
        wman->wingRotB = object_FindPartByName_471C50(&wman->base.inst->header, "wngrot_b", 0);
        wman->engineLoopActive = 0;
    }
}

/*----- (004B6ABE) --------------------------------------------------------*/
void __cdecl wingmen_RegisterBehaviorCallback_4B6ABE(struct wingman_state *wman)
{
    struct wingman_def *def;

    def = wman->def;
    wman->fireAnchorIdx = 0;
    wman->_flag_5F = 0;
    switch ( wman->behaviorClass )
    {
        case 0u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireXWing_4B6E36,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 1u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireYWing_4B727E,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 2u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireAWing_4B7488,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 3u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireVWing_4B7567,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 4u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireSpeeder_4B7646,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 5u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireFalcon_4B7714,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 6u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireTie_4B781D,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        case 7u:
            ai_RegisterBehaviorCallback_402761(
                wman->aiVars, def->fireCallback.intervalBase, def->fireCallback.intervalAfterTrigger,
                def->fireCallback.maxCounter, def->fireCallback.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))wingmen_FireT16_4B7827,
                0, wingmen_aiPriorityScalar_6002E8[wman->behaviorClass], 15.0f, 0.0f);
            break;
        default:
            return;
    }
}

/*----- (004B6DE6) --------------------------------------------------------*/
void __cdecl wingmen_PlayHitSfx_4B6DE6(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 14.0f, 0.40000001f, 0, 27, 0x7Eu, 0x5Au);
}

/*----- (004B6E0E) --------------------------------------------------------*/
void __cdecl wingmen_PlayExplosionSfx_4B6E0E(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 14.0f, 0.40000001f, 0, 62, 0x7Eu, 0x5Au);
}

/*----- (004B6E36) --------------------------------------------------------*/
int __cdecl wingmen_FireXWing_4B6E36(struct message_object *self)
{
    uint8_t weaponMode;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;
    int itemIdx;
    char *name;

    wman = (struct wingman_state *)self->vars;
    name = 0;
    itemIdx = 0;
    weaponMode = wman->weaponMode;
    if ( weaponMode >= 2u && (weaponMode <= 3u || weaponMode == 5) )
    {
        name = "scnd";
        wman->fireAnchorIdx = !(wman->fireAnchorIdx & 1);
        itemIdx = wman->fireAnchorIdx;
        object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
        wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    }
    else
    {
        switch ( wman->fireAnchorIdx )
        {
            case 0u:
                name = "a";
                itemIdx = 0;
                break;
            case 1u:
                name = "a";
                itemIdx = 1;
                break;
            case 2u:
                name = "b";
                itemIdx = 0;
                break;
            case 3u:
                name = "b";
                itemIdx = 1;
                break;
            default:
                break;
        }
        wman->fireAnchorIdx = (wman->fireAnchorIdx + 1) & 3;
        object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
        fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
        if ( fired == 1 )
        {
            if ( wman->weaponMode == 1 )
                snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 52, 0x78u, 0x3Cu);
            else
                snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
        }
    }
    return 0;
}

/*----- (004B6FFB) --------------------------------------------------------*/
char __cdecl wingmen_FireProjectileWorker_4B6FFB(
    struct wingman_state *wman,
    math_pose *axes,
    int reserved,
    int weaponMode)
{
    uint16_t missileMsgId;
    float maxAngleSec;
    struct weapons_ProjectileCommand lockOn;
    char fired;
    float clippedRange;

    (void)reserved;
    fired = 0;
    maxAngleSec = wman->def->aimMaxTurnDegrees[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
        ai_TurnAxesTowardTarget_402B49(
            wman->aiVars,
            axes,
            wingmen_aiPriorityScalar_6002E8[wman->behaviorClass],
            maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(wman->aiVars, &axes->position, 0, &clippedRange) == 1 )
    {
        fired = 1;
        switch ( weaponMode )
        {
            case 2:
                ai_FireProjectile_402A26(wman->aiVars, WPN_TYPE_MISSILE_FAST, axes, 0, 0, 6.0f, clippedRange);
                snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 18.0f, 0.2f, 0, 70, 0x78u, 0);
                break;
            case 3:
                lockOn.command = 0;
                lockOn.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(wman->aiVars);
                lockOn.trackingPeriod = 0.0f;
                lockOn.maxActiveTime = 10.0f;
                lockOn.lockParam0C = 6.0f;       /* missile maxSpeed */
                lockOn.lockParam10 = -1.0f;      /* maneuverFactor < 0 keeps the default */
                lockOn.trackingMode = 0;
                missileMsgId = ai_FireProjectile_402A26(wman->aiVars, WPN_TYPE_MISSILE_FAST, axes, 0, 1u, 6.0f, 0.0f);
                if ( missileMsgId != 0xFFFF )
                    message_PingTarget_46D80A(missileMsgId, MSG_EVENT_PROJECTILE_COMMAND, &lockOn);
                snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 18.0f, 0.2f, 0, 70, 0x78u, 0);
                break;
            case 4:
                ai_FireProjectile_402A26(wman->aiVars, WPN_TYPE_BOMB_FAST, axes, 0, 0, 0.0f, 0.0f);
                snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 18.0f, 0.2f, 0, 71, 0x78u, 0);
                break;
            case 5:
                ai_FireProjectile_402A26(wman->aiVars, WPN_TYPE_PROTON_TORP, axes, 0, 1u, 6.0f, clippedRange);
                snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 18.0f, 0.2f, 0, 70, 0x78u, 0);
                break;
            default:
                ai_FireProjectile_402A26(
                    wman->aiVars,
                    weaponMode != 1 ? WPN_TYPE_LASER_BASIC : WPN_TYPE_ION_CANNON,
                    axes,
                    &wingmen_perCraftFireOffsets_600288[wman->behaviorClass],
                    1u,
                    wingmen_aiPriorityScalar_6002E8[wman->behaviorClass],
                    clippedRange);
                break;
        }
    }
    return fired;
}

/*----- (004B727E) --------------------------------------------------------*/
int __cdecl wingmen_FireYWing_4B727E(struct message_object *self, int tickIdx)
{
    uint8_t fireAnchorIdx;
    uint8_t weaponMode;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;
    int itemIdx;
    char *name;

    wman = (struct wingman_state *)self->vars;
    name = 0;
    itemIdx = 0;
    weaponMode = wman->weaponMode;
    if ( weaponMode == 1 )
    {
        if ( !wman->fireAnchorIdx )
        {
            name = "scnd";
            itemIdx = 0;
        }
        object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
        fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
        if ( fired == 1 )
            snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 52, 0x78u, 0x3Cu);
    }
    else if ( weaponMode == 4 )
    {
        name = "zb";
        itemIdx = 0;
        object_GetAnchorTransform_471F3F(wman->base.inst, "zb", 0, &dst.position, 0, 0);
        dst.velocity.x = wman->base.pose.velocity.x;
        dst.velocity.y = wman->base.pose.velocity.y + 4.0f;
        dst.velocity.z = wman->base.pose.velocity.z;
        wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    }
    else
    {
        fireAnchorIdx = wman->fireAnchorIdx;
        if ( fireAnchorIdx )
        {
            if ( fireAnchorIdx == 1 )
            {
                name = "a";
                itemIdx = 1;
            }
        }
        else
        {
            name = "a";
            itemIdx = 0;
        }
        wman->fireAnchorIdx ^= 1u;
        object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
        fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
        if ( !tickIdx )
            ai_SetCallbackSubTimerByIdx_402AE9(wman->aiVars, 0.033333335f, 0);
        if ( fired == 1 )
            snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
    }
    return 0;
}

/*----- (004B7488) --------------------------------------------------------*/
int __cdecl wingmen_FireAWing_4B7488(struct message_object *self)
{
    uint8_t fireAnchorIdx;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;
    int itemIdx;
    char *name;

    wman = (struct wingman_state *)self->vars;
    name = 0;
    itemIdx = 0;
    fireAnchorIdx = wman->fireAnchorIdx;
    if ( fireAnchorIdx )
    {
        if ( fireAnchorIdx == 1 )
        {
            name = "b";
            itemIdx = 0;
        }
    }
    else
    {
        name = "a";
        itemIdx = 0;
    }
    wman->fireAnchorIdx ^= 1u;
    object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
    fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    if ( fired == 1 )
        snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
    return 0;
}

/*----- (004B7567) --------------------------------------------------------*/
int __cdecl wingmen_FireVWing_4B7567(struct message_object *self)
{
    uint8_t fireAnchorIdx;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;
    int itemIdx;
    char *name;

    wman = (struct wingman_state *)self->vars;
    name = 0;
    itemIdx = 0;
    fireAnchorIdx = wman->fireAnchorIdx;
    if ( fireAnchorIdx )
    {
        if ( fireAnchorIdx == 1 )
        {
            name = (char *)wingmen_anchorName_VWingAb1_60047C;
            itemIdx = 1;
        }
    }
    else
    {
        name = (char *)wingmen_anchorName_VWingAb0_600478;
        itemIdx = 0;
    }
    wman->fireAnchorIdx ^= 1u;
    object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
    fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    if ( fired == 1 )
        snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
    return 0;
}

/*----- (004B7646) --------------------------------------------------------*/
int __cdecl wingmen_FireSpeeder_4B7646(struct message_object *self)
{
    char v1;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;

    wman = (struct wingman_state *)self->vars;
    object_GetAnchorTransform_471F3F(wman->base.inst, wingmen_anchorName_SpeederAb0_600480, 0, &dst.position, 0, 0);
    fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    object_GetAnchorTransform_471F3F(wman->base.inst, wingmen_anchorName_SpeederAb1_600484, 1, &dst.position, 0, 0);
    v1 = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    fired = (uint8_t)(v1 | fired);
    if ( fired == 1 )
        snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
    return 0;
}

/*----- (004B7714) --------------------------------------------------------*/
int __cdecl wingmen_FireFalcon_4B7714(struct message_object *self)
{
    char v1;
    uint8_t fireAnchorIdx;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;
    char *name;

    wman = (struct wingman_state *)self->vars;
    name = 0;
    fireAnchorIdx = wman->fireAnchorIdx;
    if ( fireAnchorIdx )
    {
        if ( fireAnchorIdx == 1 )
            name = (char *)wingmen_anchorName_FalconCd_60048C;
    }
    else
    {
        name = (char *)wingmen_anchorName_FalconAb_600488;
    }
    wman->fireAnchorIdx ^= 1u;
    object_GetAnchorTransform_471F3F(wman->base.inst, name, 0, &dst.position, 0, 0);
    fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    object_GetAnchorTransform_471F3F(wman->base.inst, name, 1, &dst.position, 0, 0);
    v1 = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    fired = (uint8_t)(v1 | fired);
    if ( fired == 1 )
        snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 47, 0x6Eu, 0x3Cu);
    return 0;
}

/*----- (004B781D) --------------------------------------------------------*/
int __cdecl wingmen_FireTie_4B781D(void)
{
    return 1;
}

/*----- (004B7827) --------------------------------------------------------*/
int __cdecl wingmen_FireT16_4B7827(struct message_object *self)
{
    uint8_t fireAnchorIdx;
    math_pose dst;
    uint8_t fired;
    struct wingman_state *wman;
    int itemIdx;
    char *name;

    wman = (struct wingman_state *)self->vars;
    name = 0;
    itemIdx = 0;
    fireAnchorIdx = wman->fireAnchorIdx;
    if ( fireAnchorIdx )
    {
        if ( fireAnchorIdx == 1 )
        {
            name = (char *)wingmen_anchorName_T16Ab1_600494;
            itemIdx = 1;
        }
    }
    else
    {
        name = (char *)wingmen_anchorName_T16Ab0_600490;
        itemIdx = 0;
    }
    wman->fireAnchorIdx ^= 1u;
    object_GetAnchorTransform_471F3F(wman->base.inst, name, itemIdx, &dst.position, 0, 0);
    fired = wingmen_FireProjectileWorker_4B6FFB(wman, &dst, 0, wman->weaponMode);
    if ( fired == 1 )
        snd_PlayOneShot3D_58A6E3(0, &wman->base.pose.position, &wman->base.pose.velocity, 20.0f, 0.2f, 0, 49, 0x64u, 0x32u);
    return 0;
}

/*----- (004B7906) --------------------------------------------------------*/
void __cdecl wingmen_PlayPilotChatter_4B7906(struct wingman_state *wman, int a2_unused, int chatterEvent)
{
    int v3;
    double v4;
    int pilotVoice;
    float v6;
    int sampleId;
    float *p_chatterHitLastTime;
    int a1;

    (void)a2_unused;
    if ( mission_PauseFlag_704D28 == MISSION_PAUSE_NONE && wman->def->pilotVoice != 7 )
    {
        p_chatterHitLastTime = &wman->chatterHitLastTime;
        a1 = -1;
        switch ( chatterEvent )
        {
            case 0:
                sampleId = -1;
                switch ( wman->def->pilotVoice )
                {
                    case 0:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 484;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 545;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 494;
                        }
                        break;
                    case 1:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 38;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 35;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 41;
                        }
                        break;
                    case 2:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 599;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 596;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 602;
                        }
                        break;
                    case 3:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 150;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 147;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 153;
                        }
                        break;
                    case 4:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 188;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 181;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 203;
                        }
                        break;
                    case 5:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 431;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 428;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 434;
                        }
                        break;
                    case 6:
                        if ( !(*p_chatterHitLastTime < 0.0f || *p_chatterHitLastTime > 0.0f) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 30.0f;
                            a1 = 59;
                        }
                        else if ( !((double)game_ElapsedSeconds_704268 - (double)wman->chatterHitLastTime < wman->chatterHitCooldown) )
                        {
                            *p_chatterHitLastTime = game_ElapsedSeconds_704268;
                            wman->chatterHitCooldown = 1000000.0f;
                            a1 = 62;
                        }
                        if ( !wman->chatterHitCritOnce && !(ai_GetTierParamPercent_401171(wman->aiVars) > 50.0f) )
                        {
                            wman->chatterHitCritOnce = 1;
                            sampleId = 65;
                        }
                        break;
                    default:
                        break;
                }
                if ( a1 != -1 )
                    speech_PlayConditional_48B44B(a1, 115, 0.0f, (speech_QueueFlag)0);
                if ( sampleId != -1 )
                    speech_PlayConditional_48B44B(sampleId, 115, 0.0f, (speech_QueueFlag)0);
                break;
            case 2:
                if ( !wman->chatterIdleSpokenOnce )
                {
                    if ( !(wman->chatterIdleWindowEnd < 0.0f || wman->chatterIdleWindowEnd > 0.0f) )
                    {
                        v6 = game_ElapsedSeconds_704268 + 5.0f;
                        wman->chatterIdleWindowEnd = (float)((double)(rand() % 8) * 3.5 + v6);
                    }
                    if ( !(game_ElapsedSeconds_704268 < (double)wman->chatterIdleWindowEnd) )
                    {
                        wman->chatterIdleSpokenOnce = 1;
                        pilotVoice = wman->def->pilotVoice;
                        if ( pilotVoice )
                        {
                            if ( pilotVoice == 4 )
                                a1 = 204;
                        }
                        else
                        {
                            a1 = 490;
                        }
                        if ( a1 != -1 )
                            speech_PlayConditional_48B44B(a1, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                    }
                }
                break;
            case 3:
                switch ( wman->def->pilotVoice )
                {
                    case 0:
                        a1 = rand() % 6 + 509;
                        break;
                    case 1:
                        a1 = rand() % 5 + 30;
                        break;
                    case 2:
                        a1 = rand() % 3 + 608;
                        break;
                    case 3:
                        a1 = 159;
                        break;
                    case 4:
                        a1 = rand() % 4 + 209;
                        break;
                    case 5:
                        a1 = rand() % 6 + 440;
                        break;
                    case 6:
                        a1 = 71;
                        break;
                    default:
                        break;
                }
                if ( a1 != -1 )
                    speech_PlayConditional_48B44B(a1, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW);
                break;
            case 4:
                if ( !wman->chatterBanterSpokenOnce )
                {
                    if ( !(wman->chatterBanterWindowEnd < 0.0f || wman->chatterBanterWindowEnd > 0.0f) )
                    {
                        v4 = game_ElapsedSeconds_704268;
                        v3 = rand() & 0x7F;
                        wman->chatterBanterWindowEnd = (float)(fabs(((double)v3 - 64.0) / 32.0) + v4 + 3.0);
                    }
                    if ( !(game_ElapsedSeconds_704268 < (double)wman->chatterBanterWindowEnd) )
                    {
                        wman->chatterBanterSpokenOnce = 1;
                        switch ( wman->def->pilotVoice )
                        {
                            case 0:
                                a1 = 487;
                                break;
                            case 1:
                                a1 = 36;
                                break;
                            case 2:
                                a1 = 597;
                                break;
                            case 3:
                                a1 = 148;
                                break;
                            case 4:
                                a1 = 187;
                                break;
                            case 5:
                                a1 = 429;
                                break;
                            case 6:
                                a1 = 60;
                                break;
                            default:
                                break;
                        }
                        if ( a1 != -1 )
                            speech_PlayConditional_48B44B(a1, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW);
                    }
                }
                break;
            default:
                return;
        }
    }
}

/*----- (004B80F4) --------------------------------------------------------*/
void __cdecl wingmen_SpawnDeathFx_4B80F4(struct wingman_state *wman)
{
    math_vec3 targetOffset;
    struct particle_emitter_init initData;
    uint16_t emitterId;

    particle_SetupForSpawn_474B52(&initData, &wman->base.pose, 0);
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 12;
    initData.spriteFrameCount = 2;
    initData.colorPaletteArray = particle_ColorPalette_704CC8;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = 85;
    initData.endSize = 256;
    initData.reserved58 = 1.0f;
    initData.flags |= 2u;
    initData.baseVel.z = -1.0f;
    initData.baseVel.x = -1.0f;
    initData.baseVel.y = -0.40000001f;
    initData.axisXSpreadDeg = 5;
    initData.axisSideSpreadDeg = 5;
    initData.spawnDiscRadius = 0.1f;
    initData.drag = 0.80000001f;
    initData.halObjectFlags |= 0x9000000u;
    initData.spawnRate = 20.0f;
    initData.particleLifetime = 1.2f;
    initData.particleCountdown = 80;
    emitterId = particle_SpawnEmitter_473344(&initData);
    targetOffset.x = 0.0f;
    targetOffset.z = -0.2f;
    targetOffset.y = 0.050000001f;
    particle_BindTarget_473404(emitterId, wman->aiVars->craftMsgId, &targetOffset, 0.0f);
    particle_SetupForSpawn_474B52(&initData, &wman->base.pose, 0);
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 6;
    initData.spriteFrameCount = 6;
    initData.colorPaletteArray = particle_ColorPalette_704CC8;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = 4;
    initData.endSize = 4;
    initData.reserved58 = 1.0f;
    initData.flags = initData.flags & 0xFFFC | 2;
    initData.baseVel.z = -1.0f;
    initData.baseVel.x = -1.0f;
    initData.baseVel.y = -0.40000001f;
    initData.axisXSpreadDeg = 5;
    initData.axisSideSpreadDeg = 5;
    initData.spawnDiscRadius = 0.1f;
    initData.drag = 0.80000001f;
    initData.spawnRate = 20.0f;
    initData.particleLifetime = 1.2f;
    initData.particleCountdown = 80;
    emitterId = particle_SpawnEmitter_473344(&initData);
    targetOffset.x = 0.0f;
    targetOffset.z = -0.2f;
    targetOffset.y = 0.050000001f;
    particle_BindTarget_473404(emitterId, wman->aiVars->craftMsgId, &targetOffset, 0.0f);
    particle_SetupForSpawn_474B52(&initData, &wman->base.pose, 0);
    initData.spriteFrameArray = particle_MaterialList_704CC4;
    initData.spriteFrameCount = 6;
    initData.colorPaletteArray = particle_ColorPalette_704CC8;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = 8;
    initData.endSize = 21;
    initData.reserved58 = 1.0f;
    initData.flags = initData.flags & 0xFFFC | 2;
    initData.baseVel.z = 0.0f;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = 0.5f;
    initData.axisXSpreadDeg = 5;
    initData.axisSideSpreadDeg = 5;
    initData.spawnDiscRadius = 0.1f;
    initData.drag = 0.0f;
    initData.spawnRate = 20.0f;
    initData.particleLifetime = 0.5f;
    initData.particleCountdown = 20;
    emitterId = particle_SpawnEmitter_473344(&initData);
    targetOffset.x = 0.0f;
    targetOffset.z = -0.2f;
    targetOffset.y = 0.050000001f;
    particle_BindTarget_473404(emitterId, wman->aiVars->craftMsgId, &targetOffset, 0.0f);
}

/*----- (004B83D4) --------------------------------------------------------*/
int __cdecl wingmen_TickCrashSequence_4B83D4(struct wingman_state *wman, float dt)
{
    double v2;
    double v3;
    double v4;
    float x;
    float xa;
    math_vec3 v8;
    math_quat a;
    math_quat q;
    math_vec3 axis;
    struct wingman_state *wman2;
    math_vec3 a3;
    math_quat dst;
    float v15;
    struct world_query_result outResult;

    a3.x = 0.0f;
    a3.y = 1.0f;
    a3.z = 0.0f;
    wman2 = wman;
    if ( wman->stateMachine == 2 )
    {
        wman2->base.pose.velocity.y = 1.2f * dt + wman2->base.pose.velocity.y;
        x = (float)math_Vec3Dot_568B00(&a3, &wman->base.pose.axisX);
        v2 = (double)math_Acos_568110(x) * (double)57.29578f;
        v15 = (float)v2;
        if ( v2 > 67.5 )
        {
            math_Vec3Cross_568B20(&axis, &wman->base.pose.axisX, &a3);
            if ( math_Vec3Length_568A50(&axis) > 1.0e-4f )
            {
                math_QuatFromAxisIndex_568BB0(&q, 2u, 2.0f);
                if ( !(v15 > 0.60000002f) )
                    math_QuatFromAxisAngle_568C50(&a, &axis, v15);
                else
                    math_QuatFromAxisAngle_568C50(&a, &axis, 0.60000002f);
                math_QuatMultiply_568D10(&a, &q, &dst);
                math_QuatRotateVector_568D90(&dst, &wman->base.pose.axisX, &wman->base.pose.axisX);
                math_QuatRotateVector_568D90(&dst, &wman->base.pose.axisY, &wman->base.pose.axisY);
            }
        }
        wman2->base.pose.position.x = wman2->base.pose.velocity.x * dt + wman2->base.pose.position.x;
        wman2->base.pose.position.y = wman2->base.pose.velocity.y * dt + wman2->base.pose.position.y;
        wman2->base.pose.position.z = wman2->base.pose.velocity.z * dt + wman2->base.pose.position.z;
        aiMovement_SweepShoveFirstCraft_40AA5C(wman->aiVars, dt, 10);
        math_MatrixOrthonormalize_46F4C8(&wman->base.pose);
        v3 = world_QueryHeightAndNormal_4C8BA0(
            wman2->base.pose.position.x,
            wman2->base.pose.position.z,
            &camera_QueryHeightAndNormalContext_7064A4,
            &outResult);
        v15 = (float)v3;
        if ( !((double)wman2->base.pose.position.y - (double)wman->gravityOffset < v3) )
        {
            wman->crashGroundHeight = v15;
            wman2->base.pose.position.y = v15 - wman->gravityOffset;
            wman->crashFallTime = 0.0f;
            wman->stateMachine = 3;
            wingmen_PlayCrashLoopSfx_4B88D8(&wman->base.pose);
            wman->despawnFxTimer = 0.5f;
            if ( wman->engineSoundMsgId != 0xFFFF )
            {
                message_DestroyObject_46E051(wman->engineSoundMsgId);
                wman->engineSoundMsgId = (uint16_t)-1;
            }
            if ( wman->shadowState )
            {
                gsys_free_584960(wman->shadowState);
                wman->shadowState = 0;
            }
        }
    }
    else
    {
        wman->crashFallTime = wman->crashFallTime + dt;
        if ( !(wman->crashFallTime < 3.0f) )
        {
            ai_StoreSpawnPlacement_4018DF(wman->aiVars, (struct l3d_object_def_header *)wman->def);
            wman->stateMachine = 4;
            wingmen_PlayGroundImpactSfx_4B8900(&wman->base.pose);
        }
        else
        {
            wman2->base.pose.position.x = wman2->base.pose.velocity.x * dt + wman2->base.pose.position.x;
            wman2->base.pose.position.z = wman2->base.pose.velocity.z * dt + wman2->base.pose.position.z;
            wman2->base.pose.position.y = world_QueryHeightAndNormal_4C8BA0(
                wman2->base.pose.position.x,
                wman2->base.pose.position.z,
                &camera_QueryHeightAndNormalContext_7064A4,
                &outResult)
                - wman->gravityOffset;
            if ( wman2->base.pose.position.y >= (double)wman->crashGroundHeight )
            {
                wman2->base.pose.velocity.x = wman2->base.pose.velocity.x * 0.95999998f;
                wman2->base.pose.velocity.z = wman2->base.pose.velocity.z * 0.95999998f;
            }
            else
            {
                if ( wman->crashFallTime < 2.0f )
                {
                    math_QuatFromUnitAxisAngle_568CE0(&dst, &wman->base.pose.axisY, 2.0f);
                    math_QuatRotateVector_568D90(&dst, &wman->base.pose.axisX, &wman->base.pose.axisX);
                    math_QuatRotateVector_568D90(&dst, &wman->base.pose.axisY, &wman->base.pose.axisY);
                    math_MatrixOrthonormalize_46F4C8(&wman->base.pose);
                }
                wman->crashGroundHeight = wman2->base.pose.position.y;
                wman2->base.pose.velocity.x = wman2->base.pose.velocity.x * 0.89999998f;
                wman2->base.pose.velocity.z = wman2->base.pose.velocity.z * 0.89999998f;
            }
            xa = (float)math_Vec3Dot_568B00(&outResult.normal, &wman->base.pose.axisY);
            v4 = (double)math_Acos_568110(xa) * (double)57.29578f;
            v15 = (float)v4;
            if ( v4 > 2.0 )
            {
                math_Vec3Cross_568B20(&v8, &wman->base.pose.axisY, &outResult.normal);
                if ( math_Vec3Length_568A50(&v8) > 1.0e-4f )
                {
                    if ( !(v15 > 5.0f) )
                        math_QuatFromAxisAngle_568C50(&dst, &v8, v15);
                    else
                        math_QuatFromAxisAngle_568C50(&dst, &v8, 5.0f);
                    math_QuatRotateVector_568D90(&dst, &wman->base.pose.axisX, &wman->base.pose.axisX);
                    math_QuatRotateVector_568D90(&dst, &wman->base.pose.axisY, &wman->base.pose.axisY);
                    math_MatrixOrthonormalize_46F4C8(&wman->base.pose);
                }
            }
            wman->despawnFxTimer = wman->despawnFxTimer - dt;
            if ( !(wman->despawnFxTimer > 0.0f) )
            {
                wman->despawnFxTimer = 0.5f;
                wingmen_PlayCrashLoopSfx_4B88D8(&wman->base.pose);
            }
            if ( aiMovement_SweepShoveFirstCraft_40AA5C(wman->aiVars, dt, 10) == 1 )
                wman->crashFallTime = 0.0f;
        }
    }
    math_BuildMatrix4x3FromPose_46F260(&wman->base.inst->part0.matrix, &wman->base.pose, wman->matrixBuildScale);
    return 0;
}

/*----- (004B88D8) --------------------------------------------------------*/
void __cdecl wingmen_PlayCrashLoopSfx_4B88D8(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 14.0f, 0.2f, 0, 12, 0x73u, 0x28u);
}

/*----- (004B8900) --------------------------------------------------------*/
void __cdecl wingmen_PlayGroundImpactSfx_4B8900(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.5f, 0, 34, 0x7Eu, 0x32u);
}

/*----- (004B8928) --------------------------------------------------------*/
void __cdecl wingmen_TickWingsAndAudio_4B8928(struct wingman_state *wman, float dt)
{
    float X_4;

    if ( !(wman->wingAnimPhaseVel > 0.0f) )
    {
        if ( wman->wingAnimPhaseVel >= 0.0f )
            goto LABEL_9;
        wman->wingAnimPhase = wman->wingAnimPhaseVel * dt + wman->wingAnimPhase;
        if ( !(wman->wingAnimPhase >= 0.0f) )
        {
            wman->wingAnimPhase = 0.0f;
            wman->wingAnimPhaseVel = 0.0f;
        }
    }
    else
    {
        wman->wingAnimPhase = wman->wingAnimPhaseVel * dt + wman->wingAnimPhase;
        if ( wman->wingAnimPhase > 1.0f )
        {
            wman->wingAnimPhase = 1.0f;
            wman->wingAnimPhaseVel = 0.0f;
        }
    }
    wman->wingPivotAngleDeg = (float)((1.0 - (cos((double)wman->wingAnimPhase * (double)3.1415927f) + 1.0) / 2.0) * 10.0);
LABEL_9:
    math_SetRotationMatrixZ_568900(&wman->wingRotA->matrix, wman->wingPivotAngleDeg);
    X_4 = -wman->wingPivotAngleDeg;
    math_SetRotationMatrixZ_568900(&wman->wingRotB->matrix, X_4);
    if ( wman->engineLoopActive )
    {
        wman->engineLoopActive = snd_IsSourceActive_58A6B8(&wman->engineSound);
        if ( wman->engineLoopActive )
            snd_Update3DSource_58A620(&wman->engineSound, &wman->base.pose.position, &wman->base.pose.velocity, wman->engineLoopVolume);
    }
}

/*----- (004B8B10) --------------------------------------------------------*/
void __cdecl wingmen_HandleDestroy_4B8B10(struct wingman_state *wman)
{
    if ( !wman->behaviorClass && wman->engineLoopActive )
    {
        if ( snd_IsSourceActive_58A6B8(&wman->engineSound) )
        {
            wman->engineLoopActive = 0;
            snd_StopSource_58ADA8(&wman->engineSound);
        }
    }
}
