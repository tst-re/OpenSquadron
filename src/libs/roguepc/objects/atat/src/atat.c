/**
 * @file atat.c
 * @brief atat.lib translation unit -- the AI-driven Imperial AT-AT walker
 *        ground entity: a multi-event message dispatcher with a HAL skeletal-
 *        gait state machine (walk / die) + per-leg footstep SFX, a neck+head
 *        turret aim pipeline, a two-turret blaster fire callback with an
 *        engine-loop audio source, a per-foot terrain-stomp ping, and a
 *        two-stage (body / head) destruction FX cascade.
 *
 * Faithful 1:1 port of ATAT.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/atat_internal.h"

/* decompiler pseudocode bit-pun lvalue accessors. */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#ifdef HIBYTE
#undef HIBYTE
#endif
#define HIBYTE(x)   (*(((uint8_t *)&(x)) + 3))
#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)   (*((uint16_t *)&(x)))
#ifdef LODWORD
#undef LODWORD
#endif
#define LODWORD(x)  (*((uint32_t *)&(x)))

/*----- (0048CE80) --------------------------------------------------------*/
uint16_t __cdecl atat_FindClosestLegAnchor_48CE80(
        float maxRange,
        float *minDistInOut,
        struct atat_leg_anchor_set *outLegSets,
        int *outBestAnchorIdx)
{
    uint16_t msgId;                       // ax
    double v5;                            // st7
    int v7;                              // [esp+8h] [ebp-74h]
    int v8;                              // [esp+Ch] [ebp-70h]
    int v9;                              // [esp+10h] [ebp-6Ch]
    struct message_object *v10;          // [esp+14h] [ebp-68h]
    int i;                               // [esp+18h] [ebp-64h]
    float v12;                           // [esp+1Ch] [ebp-60h]
    uint16_t id;                         // [esp+20h] [ebp-5Ch]
    uint16_t v14;                        // [esp+24h] [ebp-58h]
    math_pose *PositionById_46E438; // [esp+28h] [ebp-54h]
    struct atat_leg_anchor_set dst;      // [esp+30h] [ebp-4Ch] BYREF
    math_pose *pos;             // [esp+60h] [ebp-1Ch]
    struct message_object *v18;          // [esp+64h] [ebp-18h]
    math_vec3 v;                         // [esp+68h] [ebp-14h] BYREF
    uint16_t iterState[4];               // [esp+74h] [ebp-8h] BYREF

    v18 = 0;
    msgId = world_GetPlayerCraftMsgId_4D9D7D(0);
    pos = message_GetPositionById_46E438(msgId);
    *minDistInOut = 1000000.0f;
    v14 = 0xFFFF;
    for ( id = message_FirstByCategory_46E464(message_GroupIds_7071A0[16], iterState);
          id != 0xFFFF;
          id = message_NextByCategory_46E537(iterState) )
    {
        PositionById_46E438 = message_GetPositionById_46E438(id);
        v.x = pos->position.x - PositionById_46E438->position.x;
        v.y = pos->position.y - PositionById_46E438->position.y;
        v.z = pos->position.z - PositionById_46E438->position.z;
        if ( !(math_Vec3Length_568A50(&v) > maxRange) )
        {
            v10 = message_GetById_46E422(id);
            for ( i = 0; atat_ModuleProps_5FC6A0.legAnchorNames[i]; ++i )
            {
                object_GetAnchorTransform_471F3F(v10->target, atat_ModuleProps_5FC6A0.legAnchorNames[i], 0, dst.anchors, 0, 0);
                v.x = pos->position.x - dst.anchors[0].x;
                v.y = pos->position.y - dst.anchors[0].y;
                v.z = pos->position.z - dst.anchors[0].z;
                v5 = (double)math_Vec3Length_568A50(&v);
                if ( !(v5 > *minDistInOut) )
                {
                    v14 = id;
                    v12 = (float)v5;
                    *minDistInOut = v12;
                    memcpy(outLegSets, &dst, sizeof(*outLegSets));
                    *outBestAnchorIdx = i;
                    v18 = v10;
                }
            }
        }
    }
    if ( v14 != 0xFFFF )
    {
        v9 = 1;
        v8 = *outBestAnchorIdx;
        v7 = *outBestAnchorIdx >= 4 ? 4 : 0;
        while ( v9 < 4 )
        {
            if ( !(++v8 % 4) )
                v8 = v7;
            object_GetAnchorTransform_471F3F(
                v18->target,
                atat_ModuleProps_5FC6A0.legAnchorNames[v8],
                0,
                outLegSets[v9++].anchors,
                0,
                0);
        }
    }
    return v14;
}

/*----- (0048D0B2) --------------------------------------------------------*/
int __cdecl atat_HandleMessage_48D0B2(struct message_object *self, uint16_t eventType, void *data)
{
    uint32_t flagWord;                   // dx
    const math_vec3 *v4;                 // eax
    struct atat_object_vars *v5;         // ecx
    uint16_t v6;                         // ax
    uint16_t v7;                         // cx
    unsigned int v8;                     // eax
    int v9;                              // eax
    unsigned int v10;                    // eax
    int v12;                             // eax
    unsigned int v13;                    // edx
    float sx;                            // [esp+0h] [ebp-1ACh]
    float X;                             // [esp+4h] [ebp-1A8h]
    float X_4;                           // [esp+8h] [ebp-1A4h]
    int v33;                             // [esp+24h] [ebp-188h]
    int v34;                             // [esp+38h] [ebp-174h]
    struct sfxObj_detach_init_args v35;  // [esp+3Ch] [ebp-170h] BYREF
    struct damage_event *projectileData; // [esp+6Ch] [ebp-140h]
    float v37;                           // [esp+70h] [ebp-13Ch]
    int v38 = 0;                         // [esp+74h] [ebp-138h]
    int v39 = 0;                         // [esp+78h] [ebp-134h]
    math_pose shadowAnchor;              // [esp+7Ch] [ebp-130h] BYREF
    float v41;                           // [esp+ACh] [ebp-100h]
    float v42;                           // [esp+B0h] [ebp-FCh]
    float z;                             // [esp+B4h] [ebp-F8h]
    math_vec3 rayOrigin;                 // [esp+B8h] [ebp-F4h] BYREF
    math_vec3 rayDir;                    // [esp+C4h] [ebp-E8h] BYREF
    struct hob_node *tnodePtr_Neck;      // [esp+D0h] [ebp-DCh]
    struct view_render_context *v47;     // [esp+D4h] [ebp-D8h]
    math_matrix4x3 *m;                   // [esp+D8h] [ebp-D4h]
    math_matrix4x3 b;                    // [esp+DCh] [ebp-D0h] BYREF
    math_matrix4x3 a;                    // [esp+10Ch] [ebp-A0h] BYREF
    int TierParam_40108C;                // [esp+13Ch] [ebp-70h]
    struct atat_command_ping a3;         // [esp+140h] [ebp-6Ch] BYREF
    float t;                             // [esp+15Ch] [ebp-50h]
    struct sfxObj_detach_init_args v55;  // [esp+160h] [ebp-4Ch] BYREF
    struct aiSys_SplineDef *splineDef;   // [esp+190h] [ebp-1Ch]
    const char *name;                    // [esp+194h] [ebp-18h]
    struct atat_init_args *v58;          // [esp+198h] [ebp-14h]
    struct atat_def *v59;              // [esp+19Ch] [ebp-10h]
    int v60;                             // [esp+1A0h] [ebp-Ch]
    float v61;                           // [esp+1A4h] [ebp-8h]
    struct atat_object_vars *atat;       // [esp+1A8h] [ebp-4h]

    atat = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
        case MSG_EVENT_INIT_FLOAT:
            v59 = data;
            v58 = data;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_ATAT_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FC78C, ATAT_C_5FC75C, 1023);
            flagWord = self->flagWord;
            /* flagWord is the u16 at +0x14; bit 0x0100 marks the object as not
             * auto-lock targetable. */
            flagWord |= 0x0100u;
            self->flagWord = (uint16_t)flagWord;
            if ( (self->flagWord & 0x20) != 0 )
            {
                v59 = v58->def;
                atat->def = v59;
                if ( ((const char *)v58->appearObj)[2] == 3 )
                {
                    v4 = v58->position;
                    v5 = atat;
                    atat->base.pose.position.x = v4->x;
                    v5->base.pose.position.y = v4->y;
                    v5->base.pose.position.z = v4->z;
                    name = v58->name;
                }
                else
                {
                    atat->base.pose.position.x = 0.0;
                    atat->base.pose.position.y = 0.0;
                    atat->base.pose.position.z = 0.0;
                    name = asc_5FC7BC;
                }
            }
            else
            {
                atat->def = v59;
                atat->base.pose.position.x = v59->base.base.header.spawnPosition.x;
                atat->base.pose.position.y = v59->base.base.header.spawnPosition.y;
                atat->base.pose.position.z = v59->base.base.header.spawnPosition.z;
                name = (const char *)v59 + v59->base.pathNameOffset;
            }
            v60 = (int)(&atat->def->base.base.hitPoints)[game_DifficultyIndex_705508];
            atat->base.inst = object_LookupAndAllocInstance_4706D7(ATAT_5FC7C0);
            if ( !atat->base.inst )
                _assert(ATAT_INST_NEQ_NULL_5FC7F8, ATAT_C_5FC7C8, 1057);
            atat->base.inst->header.lodDepths = (float *)&atat_ModuleProps_5FC6A0;
            math_SetRotationAxesFromAngles_46F626(
                &atat->base.pose,
                v59->base.base.header.spawnEulerXYZ.x,
                v59->base.base.header.spawnEulerXYZ.y,
                v59->base.base.header.spawnEulerXYZ.z);
            atat->base.pose.velocity.z = 0.0;
            atat->base.pose.velocity.y = 0.0;
            atat->base.pose.velocity.x = 0.0;
            v61 = (float)(1.0 / atat->base.inst->header.modelData->alpha);
            atat->scale = v61 * v59->base.base.header.scaleXYZ.x;
            X_4 = v61 * v59->base.base.header.scaleXYZ.z;
            X = v61 * v59->base.base.header.scaleXYZ.y;
            sx = v61 * v59->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&atat->base.inst->part0.matrix, sx, X, X_4);
            math_RotateMatrixX_5686B0(&atat->base.inst->part0.matrix, v59->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&atat->base.inst->part0.matrix, v59->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&atat->base.inst->part0.matrix, v59->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &atat->base.inst->part0.matrix,
                atat->base.pose.position.x,
                atat->base.pose.position.y,
                atat->base.pose.position.z);
            self->positionPtr = &atat->base.pose.position;
            self->target = atat->base.inst;
            if ( v60 <= 0 )
            {
                atat->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                atat->tnode_Neck = object_FindPartByName_471C50(&atat->base.inst->header, JOINT_4_5FC8B4, &atat->tnodePtr_Neck);
                if ( !atat->tnode_Neck )
                    _assert(ATAT_NODE_NECK_NEQ_NULL_5FC8EC, ATAT_C_5FC8BC, 1112);
                atat->tnode_Head = object_FindPartByName_471C50(&atat->base.inst->header, HEAD_5FC908, &atat->tnodePtr_Head);
                if ( !atat->tnode_Head )
                    _assert(ATAT_NODE_HEAD_NEQ_NULL_5FC940, ATAT_C_5FC910, 1114);
                atat->followerSBMsgId = 0xFFFF;
                atat->followerSHMsgId = 0xFFFF;
            }
            else
            {
                atat->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
                atat->tnode_Neck = object_FindPartByName_471C50(&atat->base.inst->header, JOINT_4_5FC80C, &atat->tnodePtr_Neck);
                if ( !atat->tnode_Neck )
                    _assert(ATAT_NODE_NECK_NEQ_NULL_5FC844, ATAT_C_5FC814, 1082);
                atat->tnode_Head = object_FindPartByName_471C50(&atat->base.inst->header, HEAD_5FC860, &atat->tnodePtr_Head);
                if ( !atat->tnode_Head )
                    _assert(ATAT_NODE_HEAD_NEQ_NULL_5FC898, ATAT_C_5FC868, 1084);
                atat->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[v59->target.faction != 1 ? 9 : 7],
                                        self);
                if ( v59->target.hasSecondaryGroup )
                    atat->ctrlMsgIds[4] = message_AddToGroupSorted_46D459(
                                            message_GroupIds_7071A0[13 - (v59->target.faction != 1)],
                                            self);
                else
                    atat->ctrlMsgIds[4] = 0xFFFF;
                if ( (atat->def->base.base.header.objCfg.flags & 0x40000000) != 0 )
                {
                    atat->followerSBMsgId = 0xFFFF;
                    atat->followerSHMsgId = 0xFFFF;
                }
                else
                {
                    atat_AttachBodyAnchors_48FBB0(atat, self);
                }
                if ( (atat->def->base.base.header.objCfg.flags & 0xC0000000) != 0 )
                    atat->ctrlMsgIds[1] = 0xFFFF;
                else
                    atat->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                                            message_GroupIds_7071A0[23 - (v59->target.faction != 1)],
                                            self);
            }
            atat->scaledBoundRadius = atat->base.inst->header.modelData->boundingRadius * atat->scale;
            atat->turretPitch = 0.0;
            atat->turretYaw = 0.0;
            atat->isDying = 0;
            atat->wasHitFlag = 0;
            atat->isDestroyed = 0;
            atat->footAnchorIdx = 0;
            atat->hitCounter = 0;
            atat->audioEnabled = 0;
            X = 32.0f * atat->scale;
            sx = 12.0f * atat->scale;
            atat->shadow = shadows_AllocState_48785B(sx, X, 11);
            atat->shadow->fadeHeight = 7.0;
            atat->shadow->axialOffset = 0.0f * atat->scale;
            atat->shadow->lightSlant = 0.0;
            atat->shadow->alphaScale = 0.60000002f;
            aiSys_AttachToCraft_40AC10(
                &atat->aiVars,
                0,
                self,
                (void (__cdecl *)(struct message_object *, void *, int *))atat_OnInit_48EE89,
                (int *)(eventType != MSG_EVENT_INIT ? v58 : 0));
            atat->stateTimer = 0.0;
            if ( v60 > 0 )
            {
                atat->_scratch_D8 = 0.0;
                if ( v60 > 0 && (atat->def->base.base.header.objCfg.flags & 0x80000000) == 0 && *name != 45 )
                {
                    splineDef = l3d_FindBoxByName_4CBA48(name);
                    if ( !splineDef )
                        _assert(SPLINE_NEQ_NULL_5FC98C, ATAT_C_5FC95C, 1155);
                    aiMovement_BeginSplineFollow_403C70(
                        atat->aiVars,
                        splineDef,
                        atat->def->base.followParams.moveSpeed,
                        atat->def->base.followParams.aiSplineParam_c,
                        atat->def->base.followParams.aiSplineParam_a,
                        atat->def->base.followParams.aiSplineParam_b,
                        0.0f);
                    aiMovement_SetClearModeFlags_4066DC(atat->aiVars, 36, 0);
                }
            }
            atat->dieModeRequested = 0;
            atat->AnimationData[0] = animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATAT_WALK_PATH_5FC99C);
            if ( !atat->AnimationData[0] )
                _assert(ATAT_ANIMATION_DATA_ANIM_TYPE_WALK_NEQ_NULL_5FC9E0, ATAT_C_5FC9B0, 1164);
            atat->AnimationData[1] = animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATAT_DIE_PATH_5FCA0C);
            if ( !atat->AnimationData[1] )
                _assert(ATAT_ANIMATION_DATA_ANIM_TYPE_DIE_NEQ_NULL_5FCA50, ATAT_C_5FCA20, 1166);
            if ( v60 <= 0 || (atat->def->base.base.header.objCfg.flags & 0x80000000) != 0 )
            {
                atat->animMode = ANIM_TYPE_DIE;
                atat->walkRate = 0.10122f / atat->scale;
                atat->walkPhase = 2.0;
                atat->walkStepThreshold = atat_ModuleProps_5FC6A0.legStepRamp[0];
                atat->legStepIdx = 0;
                atat->walkPhaseReset = 1.0;
                v6 = atat->base.inst->header.flagWord;
                LOBYTE(v6) = (uint8_t)(v6 | 0x40);
                atat->base.inst->header.flagWord = v6;
                atat->isDying = 1;
                atat->ctrlMsgIds[5] = 0xFFFF;
                ai_TargetingClearLockState_40262E(atat->aiVars);
                ai_MarkMessageUntargetable_402644(self);
            }
            else
            {
                atat->animMode = ANIM_TYPE_WALK;
                atat->walkRate = 0.0379575f / atat->scale;
                atat->walkPhase = 0.0;
                atat->walkStepThreshold = atat_ModuleProps_5FC6A0.legStepRamp[0];
                atat->legStepIdx = 0;
                v33 = rand() & 0x7F;
                atat->walkPhaseReset = (float)fabs((v33 - 64.0) / 64.0);
                atat->ctrlMsgIds[5] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[16], self);
            }
            atat->AnimationObjectHandle = hal_CreateSceneAnimTrack_583A70(atat->base.inst->part0.links[3], atat->AnimationData[atat->animMode]);
            if ( !atat->AnimationObjectHandle )
                _assert(ATAT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FCAAC, ATAT_C_5FCA7C, 1195);
            atat->AnimationHandle = hal_EnableTrackChannel_583C80(atat->AnimationObjectHandle, 0);
            if ( !atat->AnimationHandle )
                _assert(ATAT_ANIMATION_HANDLE_NEQ_ZERO_5FCB00, ATAT_C_5FCAD0, 1197);
            /* Asserts on 0 and on NaN (x87 equal-or-unordered). */
            if ( !(atat->def->base.followParams.moveSpeed < 0.0f || atat->def->base.followParams.moveSpeed > 0.0f) )
                _assert(ATAT_L3DPARAM_SPLINE_SPEED_NEQ_ZERO_5FCB4C, ATAT_C_5FCB1C, 1198);
            atat->walkCyclePeriod = (float)(1.0 / ((double)atat->def->base.followParams.moveSpeed * atat->walkRate));
            if ( atat->aiState == 4 || (atat->def->base.base.header.objCfg.flags & 0x40000000) != 0 )
            {
                hal_SetTrackDuration_583F20(atat->AnimationObjectHandle, 1.0);
                hal_SetTrackTime_583E90(atat->AnimationObjectHandle, 1.0);
                sfxObj_SetDefaultDetachArgs_487627(&v55);
                v55.lifeTimer = 0.0;
                sfxObj_SpawnDetachedPart_4876B9(&v55, self, JOINT_4_5FCB70);
            }
            else
            {
                hal_SetTrackDuration_583F20(atat->AnimationObjectHandle, atat->walkCyclePeriod);
                hal_SetTrackTime_583E90(atat->AnimationObjectHandle, atat->walkPhaseReset);
            }
            return 1;
        case MSG_EVENT_DESTROY:
            if ( atat->AnimationData[0] )
            {
                atat->AnimationData[0] = 0;
                hal_DisableTrackChannel_583CE0(atat->AnimationHandle);
                hal_FreeAnimationTrack_583C00(atat->AnimationObjectHandle);
            }
            atat_StopEngineLoop_48F0E3(atat);
            gsys_free_584960(atat->shadow);
            atat_DetachBodyAnchors_48FC2B(atat, 0);
            ai_ReleaseLevelObjectSlot_401718(atat->aiVars, atat->isDestroyed, &atat->def->base.base.header, 0, &atat->def->base.base.deathFx);
            aiSys_DetachAiVars_40B096(&atat->aiVars);
            object_DisposeInstance_4710E0(&atat->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            t = *(float *)data;
            switch ( atat->aiState )
            {
                case 0:
                    atat->aiState = 1;
                    goto LABEL_61;
                case 1:
LABEL_61:
                    if ( atat->animMode == ANIM_TYPE_WALK )
                    {
                        l3d_RaycastSplineNodeList_4CC520(
                            &atat->base.pose.position.x,
                            t,
                            atat->def->base.base.header.objCfg.eventTriggerNodes);
                        aiMovement_TickByState_404198(atat->aiVars, t);
                        atat->walkPhaseReset = (float)((double)t / atat->walkCyclePeriod + atat->walkPhaseReset);
                        if ( atat->wasHitFlag == 1 )
                            atat->walkPhaseReset = 1.0;
                        if ( atat->walkPhaseReset >= 1.0 )
                        {
                            atat->walkPhaseReset = atat->walkPhaseReset - 1.0f;
                            if ( atat->isDying == 1 )
                            {
                                if ( atat->wasHitFlag )
                                {
                                    /* Tag 0xE back to the towing speeder: {own id, tow fire serial}. */
                                    a3.tag = 14;
                                    LOWORD(a3.slots[0]) = self->Id;
                                    a3.slots[1] = (int32_t)atat->towFireSerial;
                                    message_PingTarget_46D80A(atat->attackerMsgId, MSG_EVENT_COMMAND, &a3);
                                }
                                atat->dieModeRequested = 1;
                                atat->aiState = 2;
                                v7 = atat->base.inst->header.flagWord;
                                LOBYTE(v7) = (uint8_t)(v7 | 0x40);
                                atat->base.inst->header.flagWord = v7;
                            }
                            if ( atat->dieModeRequested )
                                atat_TransitionToDieMode_48FA3E(atat);
                        }
                        atat_AdvanceWalkPhase_48F110(atat, t, 0);
                    }
                    hal_SetTrackTime_583E90(atat->AnimationObjectHandle, atat->walkPhaseReset * atat->walkCyclePeriod);
                    ai_PickTargetFromCategories_401A6A(atat->aiVars, atat->def->target.primaryTargetCategory, atat->def->target.secondaryTargetCategory, t);
                    atat_TickTurretTracking_48F41E(atat, t);
                    if ( atat_IsTargetInSecondaryCone_48F39B(atat) == 1 )
                        ai_TickBehaviorCallbackByIdx_4029DF(atat->aiVars, t, 0, 0);
                    atat_PingFootImpactMessages_48FCA1(atat);
                    goto LABEL_104;
                case 2:
                    atat->walkPhaseReset = (float)((double)t / atat->walkCyclePeriod + atat->walkPhaseReset);
                    switch ( atat->deathStepIdx )
                    {
                        case 0:
                            if ( atat->walkPhaseReset > 0.41999999f )
                            {
                                ++atat->deathStepIdx;
                                atat_PlayDeathStep0Sfx_48F06B(&atat->base.pose);
                            }
                            break;
                        case 1:
                            if ( atat->walkPhaseReset > 0.68000001f )
                            {
                                ++atat->deathStepIdx;
                                atat_PlayDeathStep1Sfx_48F093(&atat->base.pose);
                            }
                            break;
                        case 2:
                            if ( atat->walkPhaseReset > 0.75f )
                            {
                                ++atat->deathStepIdx;
                                atat_SpawnDeathDustPattern_4903F8(atat);
                            }
                            goto LABEL_84;
                        case 3:
LABEL_84:
                            if ( atat->walkPhaseReset > 0.92000002f )
                            {
                                ++atat->deathStepIdx;
                                atat_PlayDeathStep3Sfx_48F0BB(&atat->base.pose);
                            }
                            break;
                        default:
                            break;
                    }
                    if ( !(atat->walkPhaseReset > 1.0f) )
                        goto LABEL_97;
                    if ( atat->wasHitFlag )
                    {
                        v8 = mission_ModeFlags_704D38;
                        LOBYTE(v8) = (uint8_t)(mission_ModeFlags_704D38 | 0x80);
                        mission_ModeFlags_704D38 = v8;
                    }
                    atat->walkPhaseReset = 1.0;
                    atat->aiState = 3;
                    TierParam_40108C = ai_GetTierParam_40108C(atat->aiVars);
                    /* Fraction only for 0 < x < 1; NaN takes the despawn branch. */
                    if ( !(atat->def->destroyHpLoss > 0.0f && atat->def->destroyHpLoss < 1.0f) )
                    {
                        if ( !(atat->def->destroyHpLoss < 0.0f || atat->def->destroyHpLoss > 0.0f) )
                        {
                            ai_SubtractTierParam_4010BD(atat->aiVars, TierParam_40108C + 10);
                            atat_SpawnDestructionFx_48FDC1(atat, 0);
                            atat->aiState = 5;
                            atat->TrackingSpeed = 1.0;
                            v10 = mission_ModeFlags_704D38;
                            LOBYTE(v10) = mission_ModeFlags_704D38 & 0x7F;
                            mission_ModeFlags_704D38 = v10;
                            atat->isDestroyed = 1;
                            return 1;
                        }
                        if ( TierParam_40108C > (int32_t)(atat->def->destroyHpLoss) )
                        {
                            v12 = (int32_t)(atat->def->destroyHpLoss);
                            ai_SubtractTierParam_4010BD(atat->aiVars, TierParam_40108C - v12);
                        }
                    }
                    else
                    {
                        v9 = (int32_t)((double)TierParam_40108C * atat->def->destroyHpLoss);
                        ai_SubtractTierParam_4010BD(atat->aiVars, v9);
                    }
                    worldObjects_ApplyGameEvent_4C1717(
                        atat->def->base.base.deathFx.flagId,
                        atat->def->base.base.deathFx.flagValue,
                        atat->def->base.base.deathFx.counterAId,
                        atat->def->base.base.deathFx.counterADelta,
                        atat->def->base.base.deathFx.counterBId,
                        atat->def->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    message_RemoveFromGroup_46D679(atat->ctrlMsgIds[1], self);
LABEL_97:
                    hal_SetTrackTime_583E90(atat->AnimationObjectHandle, atat->walkPhaseReset * atat->walkCyclePeriod);
                    ai_PickTargetFromCategories_401A6A(atat->aiVars, 6, 6, t);
                    atat_TickTurretTracking_48F41E(atat, t);
LABEL_104:
                    /* Skipped when 0 or NaN; expires at <= 0 or NaN. */
                    if ( atat->stateTimer < 0.0f || atat->stateTimer > 0.0f )
                    {
                        atat->stateTimer = atat->stateTimer - t;
                        if ( !(atat->stateTimer > 0.0f) )
                        {
                            atat->stateTimer = 0.0;
                            atat->base.inst->header.lodDepths = (float *)&atat_ModuleProps_5FC6A0;
                        }
                    }
                    if ( atat->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&atat->base.pose.position) )
                    {
                        if ( ++atat->hitCounter > 20 )
                        {
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                    }
                    else
                    {
                        atat->hitCounter = 0;
                    }
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(atat->aiVars);
                    break;
                case 3:
                    hal_SetTrackDuration_583F20(atat->AnimationObjectHandle, 1.0);
                    hal_SetTrackTime_583E90(atat->AnimationObjectHandle, 1.0);
                    if ( ai_GetTierParam_40108C(atat->aiVars) > 0 )
                        goto LABEL_104;
                    atat_SpawnDestructionFx_48FDC1(atat, 0);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                case 5:
                    atat->TrackingSpeed = atat->TrackingSpeed - t;
                    if ( !(atat->TrackingSpeed > 0.0f) )
                    {
                        v13 = mission_ModeFlags_704D38;
                        LOBYTE(v13) = (uint8_t)(mission_ModeFlags_704D38 | 0x80);
                        mission_ModeFlags_704D38 = v13;
                        atat->isDestroyed = 1;
                        message_DestroyObject_46E051(self->Id);
                    }
                    return 1;
                default:
                    goto LABEL_104;
            }
            return 1;
        case MSG_EVENT_RENDER:
            v47 = data;
            if ( atat->aiState == 5 )
                return 1;
            if ( object_IsVisible_4719A6(v47->camera, (int)(intptr_t)atat->base.inst, &atat->base.pose.position, atat->scaledBoundRadius) )
            {
                if ( atat->aiState != 4 )
                {
                    v41 = atat->base.pose.position.x;
                    v42 = (float)(atat->base.pose.position.y - (double)atat->scale * 80.0f);
                    z = atat->base.pose.position.z;
                    m = &viewport_States_705000[0].activeCamera->matrix;
                    rayOrigin = *(math_vec3 *)&viewport_States_705000[0].activeCamera->matrix.m[9];
                    rayDir.x = v41 - rayOrigin.x;
                    rayDir.y = v42 - rayOrigin.y;
                    rayDir.z = z - rayOrigin.z;
                    if ( !world_RaycastHeightmap_4C9973(&rayOrigin, &rayDir, &camera_QueryHeightAndNormalContext_7064A4, 0) )
                        hal_EvaluateTrackMatrices_583F70(atat->AnimationObjectHandle);
                    m = &atat->tnode_Neck->matrix;
                    tnodePtr_Neck = atat->tnodePtr_Neck;
                    math_TranslateMatrix_568580(m, -tnodePtr_Neck->translate.x, -tnodePtr_Neck->translate.y, -tnodePtr_Neck->translate.z);
                    math_RotateMatrixX_5686B0(m, atat->turretYaw / 2.0f);
                    math_TranslateMatrix_568580(
                        m,
                        tnodePtr_Neck->translate.x,
                        tnodePtr_Neck->translate.y,
                        tnodePtr_Neck->translate.z);
                    math_SetRotationMatrixY_568820(&b, atat->turretPitch / 4.0f);
                    memcpy(&a, m, 0x30u);
                    math_MultiplyMatrix4x3_5682E0(&a, &b, m);
                    m = &atat->tnode_Head->matrix;
                    tnodePtr_Neck = atat->tnodePtr_Head;
                    math_SetIdentity_568550(m);
                    if ( (tnodePtr_Neck->flags & 1) != 0 )
                        math_TranslateMatrix_568580(m, -tnodePtr_Neck->translate.x, -tnodePtr_Neck->translate.y, -tnodePtr_Neck->translate.z);
                    if ( (tnodePtr_Neck->flags & 2) != 0 )
                        math_ScaleMatrix_5685F0(m, tnodePtr_Neck->scale.x, tnodePtr_Neck->scale.y, tnodePtr_Neck->scale.z);
                    if ( (tnodePtr_Neck->flags & 4) != 0 )
                        math_RotateMatrixByQuat_5690D0(m, &tnodePtr_Neck->quat);
                    math_RotateMatrixX_5686B0(m, atat->turretYaw / 2.0f);
                    math_RotateMatrixY_568790(m, atat->turretPitch);
                    if ( (tnodePtr_Neck->flags & 8) != 0 && (tnodePtr_Neck->flags & 1) != 0 )
                    {
                        math_TranslateMatrix_568580(
                            m,
                            tnodePtr_Neck->altTranslate.x + tnodePtr_Neck->translate.x,
                            tnodePtr_Neck->altTranslate.y + tnodePtr_Neck->translate.y,
                            tnodePtr_Neck->altTranslate.z + tnodePtr_Neck->translate.z);
                    }
                    else if ( (tnodePtr_Neck->flags & 8) == 0 || (tnodePtr_Neck->flags & 1) != 0 )
                    {
                        if ( (tnodePtr_Neck->flags & 1) != 0 )
                            math_TranslateMatrix_568580(
                                m,
                                tnodePtr_Neck->translate.x,
                                tnodePtr_Neck->translate.y,
                                tnodePtr_Neck->translate.z);
                    }
                    else
                    {
                        math_TranslateMatrix_568580(
                            m,
                            tnodePtr_Neck->altTranslate.x,
                            tnodePtr_Neck->altTranslate.y,
                            tnodePtr_Neck->altTranslate.z);
                    }
                }
                math_BuildMatrix4x3FromPose_46F260(&atat->base.inst->part0.matrix, &atat->base.pose, atat->scale);
                object_QueueIfVisible_4715B2(v47->camera, &atat->base.inst->header, &atat->base.pose.position, atat->scaledBoundRadius);
            }
            else
            {
                object_ReleasePoolSlot_471C01(&atat->base.inst->header);
                math_BuildMatrix4x3FromPose_46F260(&atat->base.inst->part0.matrix, &atat->base.pose, atat->scale);
            }
            if ( atat->audioEnabled )
                snd_Update3DSource_58A620(&atat->audioState, &atat->base.pose.position, &atat->base.pose.velocity, 0x64u);
            if ( atat->shadow )
            {
                object_GetAnchorTransform_471F3F(atat->base.inst, SB_5FCB78, 0, &shadowAnchor.position, 0, 0);
                shadows_TickAndProject_487B58(v47->shadowList, v47->camera, &shadowAnchor, atat->shadow);
            }
            return 1;
        case MSG_EVENT_HIT:
            projectileData = data;
            sfxJens_SpawnProjectileImpactByType_485A4A(data);
            atat_PlayProjectileHitSfx_48F043(&atat->base.pose);
            if ( ai_GetTierParam_40108C(atat->aiVars) <= 0 )
                goto LABEL_171;
            LOBYTE(v38) = 0;
            if ( projectileData->impactOrigin && projectileData->impactOrigin->hitPartRecord )
            {
                if ( strcmp(projectileData->impactOrigin->hitPartRecord, BODY_5FCB7C) )
                {
                    if ( strcmp(projectileData->impactOrigin->hitPartRecord, HEAD_5FCB84) )
                    {
                        if ( strcmp(projectileData->impactOrigin->hitPartRecord, NECK_5FCB8C) )
                        {
                            v37 = atat->aiState > 1u ? 0.2f : 0.1f;
                        }
                        else
                        {
                            v37 = 1.0;
                            LOBYTE(v38) = 1;
                        }
                    }
                    else
                    {
                        v37 = 0.60000002f;
                        LOBYTE(v38) = 1;
                    }
                }
                else
                {
                    v37 = atat->aiState > 1u ? 0.2f : 0.1f;
                }
            }
            else
            {
                v37 = atat->aiState > 1u ? 0.2f : 0.1f;
            }
            LOBYTE(v39) = 0;
            switch ( atat->aiState )
            {
                case 0:
                case 1:
                    LOBYTE(v39) = 1;
                    goto LABEL_159;
                case 2:
                case 3:
LABEL_159:
                    /* The 16-bit damage word is scaled in place. */
                    projectileData->damageAmount =
                        (uint16_t)(int32_t)((double)projectileData->damageAmount * v37);
                    break;
                default:
                    break;
            }
            if ( ai_SubtractTierParam_4010BD(atat->aiVars, (uint16_t)projectileData->damageAmount) > 0 )
                goto LABEL_171;
            if ( v39 == 1 )
            {
                if ( !atat->isDying )
                    worldObjects_ApplyGameEvent_4C1717(
                        atat->def->base.base.deathFx.flagId,
                        atat->def->base.base.deathFx.flagValue,
                        atat->def->base.base.deathFx.counterAId,
                        atat->def->base.base.deathFx.counterADelta,
                        atat->def->base.base.deathFx.counterBId,
                        atat->def->base.base.deathFx.counterBDelta);
LABEL_164:
                atat_SpawnDestructionFx_48FDC1(atat, 0);
                atat->isDestroyed = 1;
                message_DestroyObject_46E051(self->Id);
                goto LABEL_170;
            }
            if ( !v38 )
            {
                if ( !atat->isDying )
                    worldObjects_ApplyGameEvent_4C1717(
                        atat->def->base.base.deathFx.flagId,
                        atat->def->base.base.deathFx.flagValue,
                        atat->def->base.base.deathFx.counterAId,
                        atat->def->base.base.deathFx.counterADelta,
                        atat->def->base.base.deathFx.counterBId,
                        atat->def->base.base.deathFx.counterBDelta);
                goto LABEL_164;
            }
            atat_StopEngineLoop_48F0E3(atat);
            atat_SpawnDestructionFx_48FDC1(atat, 1);
            sfxObj_SetDefaultDetachArgs_487627(&v35);
            v35.lifeTimer = 0.0;
            sfxObj_SpawnDetachedPart_4876B9(&v35, self, JOINT_4_5FCB94);
            atat->aiState = 4;
            atat->base.inst->header.flagWord &= ~0x40u;
            atat_DetachBodyAnchors_48FC2B(atat, 2);
            v34 = ai_SubtractTierParam_4010BD(atat->aiVars, 0);
            ai_SubtractTierParam_4010BD(atat->aiVars, v34 - 500);
LABEL_170:
            ai_TargetingClearLockState_40262E(atat->aiVars);
            ai_MarkMessageUntargetable_402644(self);
LABEL_171:
            if ( (uint16_t)projectileData->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051((uint16_t)projectileData->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_COMMAND:
            switch ( (int8_t)((const struct atat_command_ping *)data)->tag )
            {
                case 8:
                    if ( ai_GetTierParam_40108C(atat->aiVars) > 0 )
                    {
                        message_RemoveFromGroup_46D679(atat->ctrlMsgIds[1], self);
                        atat->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                        message_RemoveFromGroup_46D679(atat->ctrlMsgIds[3], self);
                        atat->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                        if ( atat->ctrlMsgIds[4] != 0xFFFF )
                        {
                            message_RemoveFromGroup_46D679(atat->ctrlMsgIds[4], self);
                            if ( atat->def->target.hasSecondaryGroup )
                                atat->ctrlMsgIds[4] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (*(int *)data != 1)], self);
                        }
                        ai_SetFaction_401954(atat->aiVars, *(int *)data);
                    }
                    break;
                case 0xC:
                    atat->movementSpeed = (float)aiMovement_GetCurrentSpeed_406830(atat->aiVars);
                    aiMovement_RequestSpeedChange_406749(atat->aiVars, 0.0, 0.0, 0.0, 0);
                    atat->base.inst->header.lodDepths = (float *)&atat_ModuleProps_5FC6A0.footprint[1];
                    atat->stateTimer = 0.0;
                    break;
                case 0xD:
                    aiMovement_RequestSpeedChange_406749(atat->aiVars, atat->movementSpeed, 0.0, 0.0, 0);
                    atat->stateTimer = 3.0;
                    break;
                case 0xE:
                    atat->isDying = 1;
                    atat->def->base.base.header.objCfg.flags |= 0x80000000;
                    atat->towFireSerial = (uint32_t)((const struct atat_command_ping *)data)->slots[1];
                    atat->attackerMsgId = *(const uint16_t *)data;
                    atat->wasHitFlag = 1;
                    atat->stateTimer = 3.0;
                    if ( atat->ctrlMsgIds[5] != 0xFFFF )
                    {
                        message_RemoveFromGroup_46D679(atat->ctrlMsgIds[5], self);
                        atat->ctrlMsgIds[5] = 0xFFFF;
                    }
                    ai_TargetingClearLockState_40262E(atat->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                    break;
                default:
                    return 1;
            }
            return 1;
        default:
            return 1;
    }
}

/*----- (0048EE89) --------------------------------------------------------*/
void __cdecl atat_OnInit_48EE89(struct message_object *self)
{
    struct atat_def *definition;       // [esp+0h] [ebp-Ch]
    struct atat_object_vars *atat;       // [esp+4h] [ebp-8h]
    int v3;                              // [esp+8h] [ebp-4h]

    atat = self->vars;
    v3 = ai_LoadOrCacheTierParam_401000(atat->aiVars, &atat->def->base.base.hitPoints, &atat->def->base.base.header);
    ai_SetFaction_401954(atat->aiVars, atat->def->target.faction);
    if ( v3 <= 0 || (atat->def->base.base.header.objCfg.flags & 0x80000000) != 0 )
    {
        if ( v3 <= 0 )
            atat->aiState = 4;
        else
            atat->aiState = 3;
    }
    else
    {
        definition = atat->def;
        atat->aiState = 0;
        atat->TrackingSpeed = (&atat->def->cones.trackingSpeed)[game_DifficultyIndex_705508];
        atat->TrackingSpeed = atat->TrackingSpeed * 3.0f;
        if ( !(atat->TrackingSpeed > 0.0f) )
            _assert(ATAT_TRACKING_SPEED_GT_ZEO_5FCBCC, ATAT_C_5FCB9C, 294);
        ai_BeginTargetSearch_4019BE(
            atat->aiVars,
            (&definition->cones.angleDegPrim)[game_DifficultyIndex_705508],
            (&definition->cones.rangePrim)[game_DifficultyIndex_705508],
            (&definition->cones.angleDegSec)[game_DifficultyIndex_705508],
            (&definition->cones.rangeSec)[game_DifficultyIndex_705508]);
        ai_RegisterBehaviorCallback_402761(
            atat->aiVars,
            definition->fireCallback.intervalBase,
            definition->fireCallback.intervalAfterTrigger,
            definition->fireCallback.maxCounter,
            definition->fireCallback.intervalJitterScale,
            atat_AiFireBehaviorCallback_48F280,
            0,
            10.0,
            15.0,
            0.0);
        ai_SetWeaponPowerScale_402B36(atat->aiVars, definition->weaponPowerScale);
    }
}

/*----- (0048F043) --------------------------------------------------------*/
void __cdecl atat_PlayProjectileHitSfx_48F043(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 20.0, 0.5, 0, 42, 0x78u, 0x50u);
}

/*----- (0048F06B) --------------------------------------------------------*/
void __cdecl atat_PlayDeathStep0Sfx_48F06B(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0, 0.80000001f, 0, 97, 0x7Fu, 0x7Fu);
}

/*----- (0048F093) --------------------------------------------------------*/
void __cdecl atat_PlayDeathStep1Sfx_48F093(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0, 0.80000001f, 0, 97, 0x7Fu, 0x7Fu);
}

/*----- (0048F0BB) --------------------------------------------------------*/
void __cdecl atat_PlayDeathStep3Sfx_48F0BB(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0, 0.60000002f, 0, 119, 0x7Du, 0x7Du);
}

/*----- (0048F0E3) --------------------------------------------------------*/
void __cdecl atat_StopEngineLoop_48F0E3(struct atat_object_vars *atat)
{
    if ( atat->audioEnabled == 1 )
    {
        atat->audioEnabled = 0;
        snd_StopSource_58ADA8(&atat->audioState);
    }
}

/*----- (0048F110) --------------------------------------------------------*/
void __cdecl atat_AdvanceWalkPhase_48F110(struct atat_object_vars *atat, float dt, char suppressFootstep)
{
    if ( atat->animMode == ANIM_TYPE_WALK )
    {
        atat->walkPhase = (float)((double)dt / atat->walkCyclePeriod + atat->walkPhase);
        if ( !(atat->walkPhase > 1.0f) )
        {
            if ( !suppressFootstep && atat->walkPhase >= atat->walkStepThreshold )
            {
                if ( atat_ModuleProps_5FC6A0.legStepSide[atat->legStepIdx++] )
                    atat_PlayRightFootSfx_48F258(&atat->base.pose);
                else
                    atat_PlayLeftFootSfx_48F230(&atat->base.pose);
                atat->walkStepThreshold = atat_ModuleProps_5FC6A0.legStepRamp[atat->legStepIdx];
            }
        }
        else
        {
            atat->walkPhase = atat->walkPhaseReset;
            atat->legStepIdx = 0;
            atat->walkStepThreshold = atat_ModuleProps_5FC6A0.legStepRamp[atat->legStepIdx];
        }
    }
}

/*----- (0048F230) --------------------------------------------------------*/
void __cdecl atat_PlayLeftFootSfx_48F230(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0, 0.5, 0, 8, 0x7Fu, 0x5Au);
}

/*----- (0048F258) --------------------------------------------------------*/
void __cdecl atat_PlayRightFootSfx_48F258(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 15.0, 0.60000002f, 0, 9, 0x78u, 0x28u);
}

/*----- (0048F280) --------------------------------------------------------*/
int __cdecl atat_AiFireBehaviorCallback_48F280(struct message_object *self, int turretIdx)
{
    uint16_t a1;                         // [esp+0h] [ebp-58h]
    struct weapons_ProjectileCommand cmd; // [esp+4h] [ebp-54h] BYREF
    struct atat_object_vars *vars;       // [esp+24h] [ebp-34h]
    struct math_pose dst;       // [esp+28h] [ebp-30h] BYREF

    vars = self->vars;
    if ( turretIdx )
    {
        object_GetAnchorTransform_471F3F(vars->base.inst, aB_8, 0, &dst.position, 0, 0);
    }
    else
    {
        object_GetAnchorTransform_471F3F(vars->base.inst, aA_5FCBE8, 0, &dst.position, 0, 0);
        ai_SetCallbackSubTimerByIdx_402AE9(vars->aiVars, 0.06666667f, 0);
    }
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiVars, &dst.position, 0, 0) == 1 )
    {
        cmd.command = 0;
        cmd.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(vars->aiVars);
        cmd.lockParam0C = 5.0f;
        cmd.lockParam10 = 10.0f;
        a1 = ai_FireProjectile_402A26(
                 vars->aiVars,
                 WPN_TYPE_LASER_VARIANT_5,
                 &dst,
                 &atat_ModuleProps_5FC6A0.projectileScale,
                 1u,
                 10.0,
                 -1.0);
        message_PingTarget_46D80A(a1, MSG_EVENT_PROJECTILE_COMMAND, &cmd);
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

/*----- (0048F39B) --------------------------------------------------------*/
char __cdecl atat_IsTargetInSecondaryCone_48F39B(struct atat_object_vars *atat)
{
    uint8_t v2[48];                      // [esp+8h] [ebp-34h] BYREF
    char v3;                             // [esp+38h] [ebp-4h]

    v3 = 0;
    if ( ai_HasValidTarget_40217A(atat->aiVars) == 1 )
    {
        memcpy(v2, atat, sizeof(v2));
        object_GetAnchorTransform_471F3F(atat->base.inst, aA_5, 0, &atat->base.pose.position, 0, 0);
        if ( ai_TargetInSecondaryCone_402230(atat->aiVars) )
            v3 = 1;
        memcpy(atat, v2, 0x30u);
    }
    return v3;
}

/*----- (0048F41E) --------------------------------------------------------*/
void __cdecl atat_TickTurretTracking_48F41E(struct atat_object_vars *atat, float dt)
{
    double v2;                           // st7
    double v3;                           // st7
    double v4;                           // st7
    double v5;                           // st7
    float x;                             // [esp+0h] [ebp-144h]
    float xb;                            // [esp+0h] [ebp-144h]
    math_vec3 a1;                        // [esp+4h] [ebp-140h] BYREF
    math_quat v11;                       // [esp+10h] [ebp-134h] BYREF
    math_matrix4x3 m;                    // [esp+20h] [ebp-124h] BYREF
    math_vec3 v13;                       // [esp+50h] [ebp-F4h] BYREF
    math_vec3 a2;                        // [esp+5Ch] [ebp-E8h] BYREF
    float v15;                           // [esp+68h] [ebp-DCh]
    math_vec3 axis;                      // [esp+6Ch] [ebp-D8h] BYREF
    math_quat q;                         // [esp+78h] [ebp-CCh] BYREF
    math_matrix4x3 matrix;               // [esp+88h] [ebp-BCh] BYREF
    math_vec3 a3;                        // [esp+B8h] [ebp-8Ch] BYREF
    math_vec3 dst;                       // [esp+C4h] [ebp-80h] BYREF
    math_matrix4x3 result;               // [esp+D0h] [ebp-74h] BYREF
    struct math_pose *targetXform; // [esp+100h] [ebp-44h]
    struct math_vec3 v23[4];             // [esp+104h] [ebp-40h] BYREF
    struct math_vec3 src;                // [esp+134h] [ebp-10h] BYREF
    float degrees;                       // [esp+140h] [ebp-4h]

    if ( ai_HasValidTarget_40217A(atat->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(atat->aiVars) )
    {
        targetXform = (struct math_pose *)ai_GetTargetGroupPosition_402549(atat->aiVars, (math_pose *)v23);
        ai_ComputeLeadAimPoint_4037D7(&atat->base.pose.position, targetXform, 10.0, &src);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &atat->base.pose, 1.0);
        math_InvertMatrix4x3_568400(&result, &matrix);
        math_TransformPoint_568950(&result, &src, &dst);
        dst.x = -0.85176498f * atat->scale + dst.x;
        dst.y = 55.258598f * atat->scale + dst.y;
        dst.z = -33.5938f * atat->scale + dst.z;
        math_Vec3NormalizeTo_568AC0(&a3, &dst);
        math_SetRotationMatrixX_568740(&matrix, atat->turretYaw);
        math_RotateMatrixY_568790(&matrix, atat->turretPitch);
        math_TransformPoint_568950(&matrix, &atat_ModuleProps_5FC6A0.forwardAxis, &dst);
        x = (float)math_Vec3Dot_568B00(&dst, &a3);
        v2 = math_Acos_568110(x) * 57.29578f;
        degrees = (float)v2;
        if ( !(v2 > 0.001f) )
        {
            atat_StopEngineLoop_48F0E3(atat);
        }
        else
        {
            if ( !(degrees > 5.0f) )
                atat_StopEngineLoop_48F0E3(atat);
            else
                atat_StartEngineLoop_48F9F4(atat);
            if ( !((double)atat->TrackingSpeed * dt >= degrees) )
                degrees = atat->TrackingSpeed * dt;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0;
            axis.z = a3.z;
            v3 = atat_SignedAngleXZ_48F8EC(&atat_ModuleProps_5FC6A0.forwardAxis, &axis);
            degrees = (float)v3;
            math_SetRotationMatrixY_568820(&matrix, (float)-v3);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0;
            atat->turretPitch = degrees;
            atat->turretYaw = (float)atat_SignedAngleByY_48F991(&atat_ModuleProps_5FC6A0.forwardAxis, &axis);
            if ( atat->turretPitch > 22.0f )
                atat->turretPitch = 22.0f;
            else if ( !(atat->turretPitch >= -22.0f) )
                atat->turretPitch = -22.0f;
            if ( atat->turretYaw > 30.0f )
                atat->turretYaw = 30.0f;
            else if ( !(atat->turretYaw >= -30.0f) )
                atat->turretYaw = -30.0f;
        }
    }
    else
    {
        math_SetRotationMatrixX_568740(&m, atat->turretYaw);
        math_RotateMatrixY_568790(&m, atat->turretPitch);
        math_TransformPoint_568950(&m, &atat_ModuleProps_5FC6A0.forwardAxis, &a2);
        xb = (float)math_Vec3Dot_568B00(&atat_ModuleProps_5FC6A0.forwardAxis, &a2);
        v4 = math_Acos_568110(xb) * 57.29578f;
        v15 = (float)v4;
        if ( !(v4 > 0.001f) )
        {
            atat_StopEngineLoop_48F0E3(atat);
        }
        else
        {
            if ( !(v15 > 5.0f) )
                atat_StopEngineLoop_48F0E3(atat);
            else
                atat_StartEngineLoop_48F9F4(atat);
            if ( !((double)atat->TrackingSpeed * dt >= v15) )
                v15 = atat->TrackingSpeed * dt;
            math_Vec3Cross_568B20(&a1, &a2, &atat_ModuleProps_5FC6A0.forwardAxis);
            math_Vec3Normalize_568A80(&a1);
            math_QuatFromUnitAxisAngle_568CE0(&v11, &a1, v15);
            math_QuatRotateVector_568D90(&v11, &a2, &v13);
            a1.x = v13.x;
            a1.y = 0.0;
            a1.z = v13.z;
            v5 = atat_SignedAngleXZ_48F8EC(&atat_ModuleProps_5FC6A0.forwardAxis, &a1);
            v15 = (float)v5;
            math_SetRotationMatrixY_568820(&m, (float)-v5);
            math_TransformPoint_568950(&m, &v13, &a1);
            a1.x = 0.0;
            atat->turretPitch = v15;
            atat->turretYaw = (float)atat_SignedAngleByY_48F991(&atat_ModuleProps_5FC6A0.forwardAxis, &a1);
        }
    }
}

/*----- (0048F8EC) --------------------------------------------------------*/
double __cdecl atat_SignedAngleXZ_48F8EC(math_vec3 *a, math_vec3 *b)
{
    float v3;                            // [esp+0h] [ebp-30h]
    float v4;                            // [esp+4h] [ebp-2Ch]
    math_vec3 a3;                        // [esp+8h] [ebp-28h] BYREF
    math_vec3 a2;                        // [esp+14h] [ebp-1Ch] BYREF
    math_vec3 a1;                        // [esp+20h] [ebp-10h] BYREF
    float x;                             // [esp+2Ch] [ebp-4h]

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    x = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(x) * 57.29578f);
    a2 = *a;
    a2.y = 0.0;
    a3 = *b;
    a3.y = 0.0;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    if ( !(a1.y >= 0.0f) )
        return -x;
    else
        return x;
}

/*----- (0048F991) --------------------------------------------------------*/
double __cdecl atat_SignedAngleByY_48F991(math_vec3 *a, math_vec3 *b)
{
    float v3;                            // [esp+0h] [ebp-Ch]
    float v4;                            // [esp+4h] [ebp-8h]
    float xa;                            // [esp+8h] [ebp-4h]
    float x;                             // [esp+8h] [ebp-4h]

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if ( b->y > 0.0 )
        return -x;
    else
        return x;
}

/*----- (0048F9F4) --------------------------------------------------------*/
void __cdecl atat_StartEngineLoop_48F9F4(struct atat_object_vars *atat)
{
    if ( !atat->audioEnabled )
    {
        atat->audioEnabled = 1;
        snd_StartLoopSource3D_58AD55(
            &atat->audioState,
            &atat->base.pose.position,
            &atat->base.pose.velocity,
            9.0,
            0.1f,
            7,
            73,
            1u,
            0x6Eu,
            0x28u);
    }
}

/*----- (0048FA3E) --------------------------------------------------------*/
void __cdecl atat_TransitionToDieMode_48FA3E(struct atat_object_vars *atat)
{
    hal_DisableTrackChannel_583CE0(atat->AnimationHandle);
    hal_FreeAnimationTrack_583C00(atat->AnimationObjectHandle);
    atat->animMode = ANIM_TYPE_DIE;
    atat->walkCyclePeriod = (float)(1.0 / (atat->walkCyclePeriod * atat->walkRate));
    atat->walkRate = 0.10122f / atat->scale;
    atat_PlayDeathImpactSfx_48FB88(atat);
    atat->deathStepIdx = 0;
    ai_StoreSpawnPlacement_4018DF(atat->aiVars, &atat->def->base.base.header);
    atat->walkCyclePeriod = (float)(1.0 / (atat->walkCyclePeriod * atat->walkRate));
    atat->AnimationObjectHandle = hal_CreateSceneAnimTrack_583A70(atat->base.inst->part0.links[3], atat->AnimationData[atat->animMode]);
    if ( !atat->AnimationObjectHandle )
        _assert(ATAT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FCC24, ATAT_C_5FCBF4, 740);
    atat->AnimationHandle = hal_EnableTrackChannel_583C80(atat->AnimationObjectHandle, 0);
    if ( !atat->AnimationHandle )
        _assert(ATAT_ANIMATION_HANDLE_NEQ_ZERO_5FCC78, ATAT_C_5FCC48, 742);
    hal_SetTrackDuration_583F20(atat->AnimationObjectHandle, atat->walkCyclePeriod);
    atat_AdvanceWalkPhase_48F110(atat, 10.0, 1);
    atat->dieModeRequested = 0;
}

/*----- (0048FB88) --------------------------------------------------------*/
void __cdecl atat_PlayDeathImpactSfx_48FB88(struct atat_object_vars *atat)
{
    snd_PlayOneShot3D_58A6E3(
        0,
        &atat->base.pose.position,
        &atat->base.pose.velocity,
        24.0,
        0.80000001f,
        0,
        96,
        0x7Fu,
        0x7Fu);
}

/*----- (0048FBB0) --------------------------------------------------------*/
void __cdecl atat_AttachBodyAnchors_48FBB0(struct atat_object_vars *atat, struct message_object *self)
{
    math_vec3 localOffset;               // [esp+0h] [ebp-Ch] BYREF

    localOffset.z = 0.0;
    localOffset.x = 0.0;
    localOffset.y = -20.0f * atat->scale;
    atat->followerSBMsgId = message_AttachFollowerAnchor_46F18B(self->Id, SB_5FCC94, &localOffset);
    localOffset.y = -5.0f * atat->scale;
    atat->followerSHMsgId = message_AttachFollowerAnchor_46F18B(self->Id, SH_5FCC98, &localOffset);
}

/*----- (0048FC2B) --------------------------------------------------------*/
void __cdecl atat_DetachBodyAnchors_48FC2B(struct atat_object_vars *atat, int mode)
{
    if ( mode < 2 && atat->followerSBMsgId != 0xFFFF )
    {
        message_DestroyObject_46E051(atat->followerSBMsgId);
        atat->followerSBMsgId = 0xFFFF;
    }
    if ( mode != 1 && atat->followerSHMsgId != 0xFFFF )
    {
        message_DestroyObject_46E051(atat->followerSHMsgId);
        atat->followerSHMsgId = 0xFFFF;
    }
}

/*----- (0048FCA1) --------------------------------------------------------*/
void __cdecl atat_PingFootImpactMessages_48FCA1(struct atat_object_vars *atat)
{
    double v1;                           // st7
    struct atat_command_ping a3;         // [esp+0h] [ebp-70h] BYREF
    uint16_t a1[2];                      // [esp+1Ch] [ebp-54h]
    math_pose footPose;                  // [esp+20h] [ebp-50h] BYREF (anchor query writes 36 B)
    uint16_t iterState[4];               // [esp+50h] [ebp-20h] BYREF
    math_pose *PositionById_46E438; // [esp+58h] [ebp-18h]
    float v8;                            // [esp+5Ch] [ebp-14h]
    float v9;                            // [esp+60h] [ebp-10h]
    float v10;                           // [esp+64h] [ebp-Ch]
    float v11;                           // [esp+68h] [ebp-8h]
    char name[4];                        // [esp+6Ch] [ebp-4h] BYREF

    memcpy(name, "sf", 2);
    name[2] = (char)(atat->footAnchorIdx + 49);
    name[3] = 0;
    object_GetAnchorTransform_471F3F(atat->base.inst, name, 0, &footPose.position, 0, 0);
    for ( a1[0] = message_FirstByCategory_46E464(message_GroupIds_7071A0[17], iterState);
          a1[0] != 0xFFFF;
          a1[0] = message_NextByCategory_46E537(iterState) )
    {
        PositionById_46E438 = message_GetPositionById_46E438(a1[0]);
        v1 = PositionById_46E438->position.y - footPose.position.y;
        v10 = (float)v1;
        if ( !(v1 >= 0.05f) )
        {
            v9 = PositionById_46E438->position.x - footPose.position.x;
            v11 = PositionById_46E438->position.z - footPose.position.z;
            v8 = atat->scale / 0.042174999f * 0.32390001f;
            if ( v8 * v8 >= v9 * v9 + v11 * v11 )
            {
                a3.tag = 9;
                message_PingTarget_46D80A(a1[0], MSG_EVENT_COMMAND, &a3);
            }
        }
    }
    atat->footAnchorIdx = (atat->footAnchorIdx + 1) & 3;
}

/*----- (0048FDC1) --------------------------------------------------------*/
void __cdecl atat_SpawnDestructionFx_48FDC1(struct atat_object_vars *atat, int mode)
{
    float baseSize;                      // [esp+0h] [ebp-ACh]
    float baseSize_4;                    // [esp+4h] [ebp-A8h]
    float X;                             // [esp+8h] [ebp-A4h]
    float X_4;                           // [esp+Ch] [ebp-A0h]
    float v23;                           // [esp+10h] [ebp-9Ch]
    int v24;                             // [esp+14h] [ebp-98h]
    float v25;                           // [esp+18h] [ebp-94h]
    int v26;                             // [esp+1Ch] [ebp-90h]
    float v27;                           // [esp+20h] [ebp-8Ch]
    int v28;                             // [esp+24h] [ebp-88h]
    float v29;                           // [esp+28h] [ebp-84h]
    int v30;                             // [esp+2Ch] [ebp-80h]
    float v31;                           // [esp+30h] [ebp-7Ch]
    int v32;                             // [esp+34h] [ebp-78h]
    float v33;                           // [esp+38h] [ebp-74h]
    int v34;                             // [esp+3Ch] [ebp-70h]
    math_vec3 origin;                    // [esp+48h] [ebp-64h] BYREF
    int v36;                             // [esp+54h] [ebp-58h]
    int i;                               // [esp+58h] [ebp-54h]
    math_vec3 outUnitDir;                // [esp+5Ch] [ebp-50h] BYREF
    math_pose anchorPose;                // [esp+68h] [ebp-44h] BYREF
    math_vec3 outScaled;                 // [esp+98h] [ebp-14h] BYREF
    float v41;                           // [esp+A4h] [ebp-8h]
    int colorWord;                       // [esp+A8h] [ebp-4h] BYREF

    colorWord = -15707492;
    if ( mode )
    {
        if ( mode == 1 )
        {
            object_GetAnchorTransform_471F3F(atat->base.inst, SH_5FCCA4, 0, &anchorPose.position, 0, 0);
            origin.x = anchorPose.position.x;
            origin.y = anchorPose.position.y;
            origin.z = anchorPose.position.z;
            v41 = atat->scale * 23.71073f;
            atat_PlayDestructionSfx_4903D0(atat);
            origin.y = origin.y - 0.5f;
            X_4 = v41 * 3.0f;
            explosions_SpawnFireBurstSized_4C300B(&origin, X_4);
            baseSize_4 = 0.69999999f * v41;
            baseSize = 0.40000001f * v41;
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &origin, 0, 0, baseSize, baseSize_4, 1.0, 1.0);
            baseSize_4 = 1.0f * v41;
            sfxJens_SpawnWaterMistEmitter_483197(&anchorPose.position, 0xFFFFu, 2.0, baseSize_4, 0.80000001f, 0.60000002f);
            for ( i = 0; i < 12; ++i )
            {
                baseSize = atat->scaledBoundRadius / 8.0f;
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, baseSize, 160, 0, 0);
                outScaled.x = outScaled.x + origin.x;
                outScaled.y = outScaled.y + origin.y;
                outScaled.z = outScaled.z + origin.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.5, 3.0);
                v28 = rand() & 0x7F;
                v27 = (float)(fabs((v28 - 64.0) / 320.0f) + 0.300000011920929);
                v26 = rand() & 0x7F;
                v25 = (float)(fabs((v26 - 64.0) / 42.666668f) + 1.0);
                v24 = rand() & 0x7F;
                v23 = (float)(fabs((v24 - 64.0) / 12.8f) + 12.0);
                sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v23, v25, v27);
            }
            weapons_SpawnDeathLight_4C3C64(&atat->base.pose.position);
            X = 35.0f * atat->scale;
            baseSize_4 = 30.0f * atat->scale;
            shadows_SpawnStaticDecal_488456(&anchorPose, baseSize_4, X, 0xCu);
            atat->def->base.base.header.objCfg.flags |= 0x40000000u;
        }
    }
    else
    {
        object_GetAnchorTransform_471F3F(atat->base.inst, SB_5FCC9C, 0, &anchorPose.position, 0, 0);
        origin.x = anchorPose.position.x;
        origin.y = anchorPose.position.y;
        origin.z = anchorPose.position.z;
        v41 = atat->scale * 23.71073f;
        X = 30.0f * v41;
        baseSize_4 = 10.0f * v41;
        sfxJens_SpawnImpactStreakDefault_485508(&origin, (int16_t)-1, baseSize_4, X, 0.5);
        X_4 = atat->scaledBoundRadius * 4.0f;
        explosions_SpawnFireBurstSized_4C300B(&origin, X_4);
        weapons_SpawnDeathLight_4C3C64(&atat->base.pose.position);
        atat_PlayDestructionSfx_4903D0(atat);
        v36 = 80;
        baseSize_4 = 3.5f * v41;
        baseSize = 2.2f * v41;
        sfxImpact_SpawnShockRingWithFf_47FE00(
            SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
            &origin,
            0,
            0,
            baseSize,
            baseSize_4,
            1.0,
            1.0);
        baseSize_4 = 3.3f * v41;
        baseSize = 2.0f * v41;
        sfxImpact_SpawnShockRingWithFf_47FE00(
            SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_ION,
            &origin,
            0,
            0,
            baseSize,
            baseSize_4,
            1.0,
            0.89999998f);
        baseSize_4 = 4.9000001f * v41;
        baseSize = 1.0f * v41;
        sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_BIG, &origin, 0, &colorWord, baseSize, baseSize_4, 1.5, 2.0);
        for ( i = 0; i < v36; ++i )
        {
            baseSize = atat->scaledBoundRadius / 2.0f;
            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, baseSize, 160, 0, 0);
            outScaled.x = outScaled.x + origin.x;
            outScaled.y = outScaled.y + origin.y;
            outScaled.z = outScaled.z + origin.z;
            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.5, 3.0);
            v34 = rand() & 0x7F;
            v33 = (float)(fabs((v34 - 64.0) / 213.33333f) + 0.300000011920929);
            v32 = rand() & 0x7F;
            v31 = (float)(fabs((v32 - 64.0) / 25.6f) + 2.0);
            v30 = rand() & 0x7F;
            v29 = (float)(fabs((v30 - 64.0) / 8.0f) + 15.0);
            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v29, v31, v33);
        }
        X = 64.0f * atat->scale;
        baseSize_4 = 38.400002f * atat->scale;
        shadows_SpawnStaticDecal_488456(&anchorPose, baseSize_4, X, 0xCu);
        object_GetAnchorTransform_471F3F(atat->base.inst, SH_5FCCA0, 0, &anchorPose.position, 0, 0);
        X = 35.0f * atat->scale;
        baseSize_4 = 30.0f * atat->scale;
        shadows_SpawnStaticDecal_488456(&anchorPose, baseSize_4, X, 0xCu);
    }
}

/*----- (004903D0) --------------------------------------------------------*/
void __cdecl atat_PlayDestructionSfx_4903D0(struct atat_object_vars *atat)
{
    snd_PlayOneShot3D_58A6E3(
        0,
        &atat->base.pose.position,
        &atat->base.pose.velocity,
        24.0,
        0.60000002f,
        0,
        33,
        0x7Du,
        0x50u);
}

/*----- (004903F8) --------------------------------------------------------*/
void __cdecl atat_SpawnDeathDustPattern_4903F8(struct atat_object_vars *atat)
{
    math_vec3 outCorner;                 // [esp+0h] [ebp-64h] BYREF
    math_pose dst;                       // [esp+Ch] [ebp-58h] BYREF (anchor query writes 36 B)
    int i;                               // [esp+3Ch] [ebp-28h]
    math_vec3 pos;                       // [esp+40h] [ebp-24h] BYREF
    math_vec3 outEdgeY;                  // [esp+4Ch] [ebp-18h] BYREF
    math_vec3 outEdgeX;                  // [esp+58h] [ebp-Ch] BYREF

    object_GetAnchorTransform_471F3F(atat->base.inst, SB_5FCCA8, 0, &dst.position, 0, 0);
    sfxJens_GetTargetBboxFaceEdges_4858E7(atat->aiVars->craftMsgId, &outCorner, &outEdgeX, &outEdgeY, 0.69999999f);
    outCorner.x = dst.position.x - outEdgeX.x / 2.0f - outEdgeY.x / 2.0f;
    outCorner.y = dst.position.y - outEdgeX.y / 2.0f - outEdgeY.y / 2.0f;
    outCorner.z = dst.position.z - outEdgeX.z / 2.0f - outEdgeY.z / 2.0f;
    for ( i = 0; i < 3; ++i )
    {
        pos.x = outEdgeY.x / 2.0f * i + outCorner.x;
        pos.z = outEdgeY.z / 2.0f * i + outCorner.z;
        pos.y = world_QueryHeightAndNormal_4C8BA0(pos.x, pos.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        atat_SpawnDustParticleEmitter_490554(&pos);
        pos.x = outCorner.x + outEdgeX.x + outEdgeY.x / 2.0f * i;
        pos.z = outCorner.z + outEdgeX.z + outEdgeY.z / 2.0f * i;
        pos.y = world_QueryHeightAndNormal_4C8BA0(pos.x, pos.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        atat_SpawnDustParticleEmitter_490554(&pos);
    }
}

/*----- (00490554) --------------------------------------------------------*/
uint16_t __cdecl atat_SpawnDustParticleEmitter_490554(math_vec3 *worldPos)
{
    struct explosions_RGBA *v2;               // [esp+0h] [ebp-8Ch]
    struct particle_emitter_init initData; // [esp+4h] [ebp-88h] BYREF
    float v4;                            // [esp+84h] [ebp-8h]
    float v5;                            // [esp+88h] [ebp-4h]

    v5 = 1.5;
    v4 = 2.25;
    initData.visRadius = 5.0;
    initData.pos = *worldPos;
    initData.baseVel.x = 0.0;
    initData.baseVel.y = -2.0;
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0;
    initData.axisSide.x = 1.0;
    initData.axisSide.y = 0.0;
    initData.axisSide.z = 0.0;
    initData.spawnDiscRadius = 0.1f;
    initData.axisXSpreadDeg = 0;
    initData.axisSideSpreadDeg = 0;
    initData.spawnRate = 16.0;
    initData.spawnRateRandom = 0.0;
    initData.spawnRateDecay = 0.0;
    initData.particleLifetime = 1.5;
    initData.particleLifetimeRand = 0.0;
    initData.drag = 0.80000001f;
    initData.reserved58 = 1.0;
    initData.reserved5C = 0.0;
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 14;
    initData.spriteFrameCount = 1;
    if ( world_IsWaterAt_4CA7E6(worldPos->x, worldPos->z) )
        v2 = explosions_PaletteWater_704080;
    else
        v2 = explosions_PaletteGround_7040E0;
    initData.colorPaletteArray = v2;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = (uint16_t)(int32_t)(256.0 * v5);
    initData.endSize = (uint16_t)(int32_t)(256.0 * v4);
    initData.particleCountdown = 8;
    initData.halObjectFlags = 150994944;
    initData.flags = 1;
    return particle_SpawnEmitter_473344(&initData);
}
