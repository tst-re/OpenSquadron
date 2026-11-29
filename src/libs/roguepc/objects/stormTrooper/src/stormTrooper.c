/**
 * @file stormTrooper.c
 * @brief stormTrooper.lib translation unit -- the AI-driven running-trooper
 *        ground entity (STRUN / RPRUN / CIVRUN / IBURUN variants): eight-event
 *        message dispatcher with a full run/shoot state machine, aiSys/
 *        aiMovement drive, texAnim-timed pose swap, target-aim pipeline, and
 *        the death/hit 3D SFX + two signed-angle helpers.
 *
 * Faithful 1:1 port of StormTrooper.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/stormTrooper_internal.h"

int __cdecl stormTrooper_HandleMessage_4AAAA0(struct message_object *self, uint16_t eventType, void *data)
{
    uint32_t flagWord;                /* ax */
    long double v6;                   /* st7 */
    double HeightAndNormal_4C8BA0;    /* st7 */
    struct shadows_state *v8;         /* eax */
    int TierParam_40108C;             /* eax */
    float sx;                         /* [esp+0h] [ebp-A4h] */
    struct stormTrooper_def *sxa;     /* [esp+0h] [ebp-A4h] */
    float X;                          /* [esp+4h] [ebp-A0h] */
    float Xa;                         /* [esp+4h] [ebp-A0h] */
    float Xb;                         /* [esp+4h] [ebp-A0h] */
    float X_4a;                       /* [esp+8h] [ebp-9Ch] */
    float X_4b;                       /* [esp+8h] [ebp-9Ch] */
    float X_4c;                       /* [esp+8h] [ebp-9Ch] */
    float X_4;                        /* [esp+8h] [ebp-9Ch] */
    float X_4d;                       /* [esp+8h] [ebp-9Ch] */
    float X_4e;                       /* [esp+8h] [ebp-9Ch] */
    struct worldObjects_game_event *deathFx; /* [esp+8h] [ebp-9Ch] */
    float X_4g;                       /* [esp+8h] [ebp-9Ch] */
    char v24;                         /* [esp+Ch] [ebp-98h] */
    int v25;                          /* [esp+1Ch] [ebp-88h] */
    double z;                         /* [esp+20h] [ebp-84h] */
    int v27;                          /* [esp+28h] [ebp-7Ch] */
    double v28;                       /* [esp+2Ch] [ebp-78h] */
    int v29;                          /* [esp+34h] [ebp-70h] */
    int v30;                          /* [esp+38h] [ebp-6Ch] */
    uint8_t v31;                      /* [esp+44h] [ebp-60h] */
    int typeCode;                     /* [esp+48h] [ebp-5Ch] */
    uint8_t v33;                      /* [esp+4Ch] [ebp-58h] */
    float dt;                         /* [esp+64h] [ebp-40h] */
    struct l3d_box_record *patrolBox; /* [esp+68h] [ebp-3Ch] */
    math_vec3 v;                      /* [esp+6Ch] [ebp-38h] BYREF */
    float v37;                        /* [esp+78h] [ebp-2Ch] */
    struct l3d_spline_node *chaseNode; /* [esp+7Ch] [ebp-28h] */
    struct aiSys_SplineDef *splineLink; /* [esp+80h] [ebp-24h] */
    struct l3d_box_record *box;       /* [esp+84h] [ebp-20h] */
    struct objGenerator_spawn *spawnArgs; /* [esp+88h] [ebp-1Ch] */
    float v42;                        /* [esp+8Ch] [ebp-18h] */
    struct stormTrooper_def *def;     /* [esp+90h] [ebp-14h] */
    char *v44;                        /* [esp+94h] [ebp-10h] */
    char *name;                       /* [esp+98h] [ebp-Ch] */
    float v46;                        /* [esp+9Ch] [ebp-8h] */
    struct stormTrooper_state *trooper; /* [esp+A0h] [ebp-4h] */

    trooper = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
        case MSG_EVENT_INIT_FLOAT:
            def = data;
            spawnArgs = data;
            flagWord = self->flagWord;
            /* flagWord is the u16 at +0x14; `or ah,1` (0x4AAAEE) sets bit
             * 0x0100, which keeps the object out of auto-lock targeting. */
            flagWord |= 0x0100u;
            self->flagWord = (uint16_t)flagWord;
            v42 = 12.0f;
            if ( (self->flagWord & 0x20) != 0 )
            {
                def = (struct stormTrooper_def *)spawnArgs->cloneTemplate;
                trooper->def = def;
                v33 = *((const uint8_t *)spawnArgs->appearObj + 2);
                if ( v33 == 3 || (v33 > 5u && v33 <= 7u) )
                {
                    trooper->base.pose.position = *spawnArgs->spawnPoint;
                    v44 = spawnArgs->name;
                }
                else
                {
                    trooper->base.pose.position.x = 0.0f;
                    trooper->base.pose.position.y = 0.0f;
                    trooper->base.pose.position.z = 0.0f;
                    v44 = stormTrooper_NoLinkSentinel_5FF2E4;
                }
            }
            else
            {
                trooper->def = def;
                trooper->base.pose.position.x = def->base.base.header.spawnPosition.x;
                trooper->base.pose.position.y = def->base.base.header.spawnPosition.y;
                trooper->base.pose.position.z = def->base.base.header.spawnPosition.z;
                v44 = (char *)def + def->base.pathNameOffset;
            }
            typeCode = def->base.base.header.typeCode;
            switch ( typeCode )
            {
                case ';':
                    name = GT_STRUN_5FF2E8;
                    trooper->animSetIdx = 0;
                    X_4a = v42 * def->base.followParams.moveSpeed;
                    texAnim_SetAnimSpeed_48C4B3(stormTrooper_animSet_7041B0[0].runTimerId, X_4a);
                    X_4b = v42 * def->base.followParams.moveSpeed;
                    texAnim_SetAnimSpeed_48C4B3(stormTrooper_animSet_7041B0[0].shootTimerId, X_4b);
                    break;
                case '<':
                    name = GT_RPRUN_5FF2F4;
                    trooper->animSetIdx = 1;
                    X_4c = v42 * def->base.followParams.moveSpeed;
                    texAnim_SetAnimSpeed_48C4B3(stormTrooper_animSet_7041B0[1].runTimerId, X_4c);
                    break;
                case 'P':
                    name = GT_IBURUN_5FF30C;
                    trooper->animSetIdx = 3;
                    X_4d = v42 * def->base.followParams.moveSpeed;
                    texAnim_SetAnimSpeed_48C4B3(stormTrooper_animSet_7041B0[3].runTimerId, X_4d);
                    break;
                default:
                    name = GT_CIVRUN_5FF300;
                    trooper->animSetIdx = 2;
                    X_4 = v42 * def->base.followParams.moveSpeed;
                    texAnim_SetAnimSpeed_48C4B3(stormTrooper_animSet_7041B0[2].runTimerId, X_4);
                    break;
            }
            trooper->base.inst = object_LookupAndAllocInstance_4706D7(name);
            if ( !trooper->base.inst )
                _assert(TROOPER_INST_NEQ_NULL_5FF350, STORM_TROOPER_C_5FF318, 529);
            math_SetRotationAxesFromAngles_46F626(
                &trooper->base.pose,
                def->base.base.header.spawnEulerXYZ.x,
                def->base.base.header.spawnEulerXYZ.y,
                def->base.base.header.spawnEulerXYZ.z);
            trooper->base.pose.velocity.z = 0.0f;
            trooper->base.pose.velocity.y = 0.0f;
            trooper->base.pose.velocity.x = 0.0f;
            v46 = 1.0f / trooper->base.inst->header.modelData->alpha;
            trooper->invScale = v46 * def->base.base.header.scaleXYZ.x;
            X_4e = v46 * def->base.base.header.scaleXYZ.z;
            X = v46 * def->base.base.header.scaleXYZ.y;
            sx = v46 * def->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&trooper->base.inst->part0.matrix, sx, X, X_4e);
            math_RotateMatrixX_5686B0(&trooper->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&trooper->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&trooper->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &trooper->base.inst->part0.matrix,
                trooper->base.pose.position.x,
                trooper->base.pose.position.y,
                trooper->base.pose.position.z);
            self->positionPtr = &trooper->base.pose.position;
            self->target = trooper->base.inst;
            trooper->msgGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            trooper->msgGroupIds[1] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[23 - (def->faction != 1)],
                                        self);
            trooper->msgGroupIds[2] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[def->faction != 1 ? 9 : 7],
                                        self);
            if ( def->hasSecondaryGroup )
                trooper->msgGroupIds[3] = message_AddToGroupSorted_46D459(
                                            message_GroupIds_7071A0[13 - (def->faction != 1)],
                                            self);
            else
                trooper->msgGroupIds[3] = -1;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[17], self);
            trooper->scaledBoundRadius = trooper->base.inst->header.modelData->boundingRadius * trooper->invScale;
            trooper->yaw = 0.0f;
            trooper->pitch = 0.0f;
            trooper->animFrameTimer = 0;
            trooper->outOfRangeTimer = 0;
            trooper->field68 = 0.0f;
            aiSys_AttachToCraft_40AC10(
                &trooper->aiVars,
                0,
                self,
                (aiSys_attach_init_fn)stormTrooper_OnInit_4ABB89,
                (int *)(eventType != MSG_EVENT_INIT ? spawnArgs : 0));
            if ( *v44 != 45 )
            {
                box = (struct l3d_box_record *)l3d_FindBoxByName_4CBA48(v44);
                if ( !box )
                    _assert(LINKOBJ_NEQ_NULL_5FF3A0, STORM_TROOPER_C_5FF368, 578);
                v31 = *((const uint8_t *)box + 2);
                switch ( v31 )
                {
                    case 3u:
                        splineLink = (struct aiSys_SplineDef *)box;
                        aiMovement_BeginSplineFollow_403C70(
                            trooper->aiVars,
                            (struct aiSys_SplineDef *)box,
                            trooper->MoveSpeed,
                            trooper->def->base.followParams.aiSplineParam_c,
                            trooper->def->base.followParams.aiSplineParam_a,
                            trooper->def->base.followParams.aiSplineParam_b,
                            0.0f);
                        aiMovement_SetClearModeFlags_4066DC(trooper->aiVars, 4, 0);
                        break;
                    case 6u:
                        patrolBox = box;
                        aiMovement_BeginStatePatrolBox_406ED8(trooper->aiVars, box, trooper->MoveSpeed,
                                                              5.0f /* 0x4AB1D9 push 40A00000h */);
                        aiMovement_UpdatePatrolBoxParams_406F8C(
                            trooper->aiVars,
                            4.0f,    /* 0x4AB20C push 40800000h */
                            3.0f,    /* 0x4AB207 push 40400000h */
                            22.5f,   /* 0x4AB202 push 41B40000h */
                            180.0f,  /* 0x4AB1FD push 43340000h */
                            1.0f);   /* 0x4AB1F8 push 3F800000h */
                        if ( (self->flagWord & 0x20) != 0 )
                        {
                            v28 = box->minCorner.x;
                            v27 = rand() & 0x7F;
                            trooper->base.pose.position.x = (float)(fabs((v27 - 64.0) / (64.0 / box->size.x)) + v28);
                            z = patrolBox->minCorner.z;
                            v25 = rand() & 0x7F;
                            trooper->base.pose.position.z = (float)(fabs((v25 - 64.0) / (64.0 / patrolBox->size.z)) + z);
                            trooper->base.pose.position.y = world_QueryHeightAndNormal_4C8BA0(
                                                            trooper->base.pose.position.x,
                                                            trooper->base.pose.position.z,
                                                            &camera_QueryHeightAndNormalContext_7064A4,
                                                            0);
                            trooper->base.pose.axisX.x = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                            trooper->base.pose.axisX.y = 0.0f;
                            trooper->base.pose.axisX.z = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                            math_Vec3Normalize_568A80(&trooper->base.pose.axisX);
                        }
                        break;
                    case 7u:
                        chaseNode = (struct l3d_spline_node *)box;
                        aiMovement_BeginStateChasePoint_4068B7(trooper->aiVars, (struct l3d_spline_node *)box, trooper->MoveSpeed,
                                                               5.0f /* 0x4AB020 push 40A00000h */);
                        aiMovement_UpdateChasePointParams_40696B(
                            trooper->aiVars,
                            4.0f,    /* 0x4AB053 push 40800000h */
                            3.0f,    /* 0x4AB04E push 40400000h */
                            22.5f,   /* 0x4AB049 push 41B40000h */
                            180.0f,  /* 0x4AB044 push 43340000h */
                            1.0f);   /* 0x4AB03F push 3F800000h */
                        if ( (self->flagWord & 0x20) != 0 )
                        {
                            trooper->base.pose.position.x = (float)(((rand() & 0x7F) - 64.0) / (64.0 / chaseNode->radius)
                                                      + chaseNode->position.x);
                            trooper->base.pose.position.y = chaseNode->position.y;
                            trooper->base.pose.position.z = (float)(((rand() & 0x7F) - 64.0) / (64.0 / chaseNode->radius)
                                                      + chaseNode->position.z);
                            v.x = trooper->base.pose.position.x - chaseNode->position.x;
                            v.y = trooper->base.pose.position.y - chaseNode->position.y;
                            v.z = trooper->base.pose.position.z - chaseNode->position.z;
                            v6 = math_Vec3Length_568A50(&v);
                            v37 = (float)v6;
                            if ( v6 > chaseNode->radius )
                            {
                                trooper->base.pose.position.x = chaseNode->radius / v37 * v.x + chaseNode->position.x;
                                trooper->base.pose.position.z = chaseNode->radius / v37 * v.z + chaseNode->position.z;
                            }
                            HeightAndNormal_4C8BA0 = world_QueryHeightAndNormal_4C8BA0(
                                                        trooper->base.pose.position.x,
                                                        trooper->base.pose.position.z,
                                                        &camera_QueryHeightAndNormalContext_7064A4,
                                                        0);
                            trooper->base.pose.position.y = (float)HeightAndNormal_4C8BA0;
                            v30 = rand() & 0x7F;
                            trooper->base.pose.axisX.x = (float)((v30 - 64.0) / 64.0);
                            trooper->base.pose.axisX.y = 0.0f;
                            v29 = rand() & 0x7F;
                            trooper->base.pose.axisX.z = (float)((v29 - 64.0) / 64.0);
                            math_Vec3Normalize_568A80(&trooper->base.pose.axisX);
                        }
                        break;
                    default:
                        _assert(STORM_TROOPER_UNKNOWNLINK_5FF3E8, STORM_TROOPER_C_5FF3B0, 644);
                }
                aiMovement_SetClearModeFlags_4066DC(trooper->aiVars, 4, 0);
            }
            Xa = 1.0f * trooper->invScale;
            v8 = shadows_AllocState_48785B(Xa, Xa, 10);
            trooper->shadow = v8;
            trooper->shadow->fadeHeight = 1.0f;
            trooper->shadow->lightSlant = 0.0f;
            trooper->shadow->alphaScale = 0.80000001f;
            return 1;
        case MSG_EVENT_DESTROY:
            if ( trooper->shadow )
                gsys_free_584960(trooper->shadow);
            deathFx = &trooper->def->base.base.deathFx;
            sxa = trooper->def;
            TierParam_40108C = ai_GetTierParam_40108C(trooper->aiVars);
            ai_ReleaseLevelObjectSlot_401718(trooper->aiVars, (char)(TierParam_40108C <= 0), &sxa->base.base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&trooper->aiVars);
            object_DisposeInstance_4710E0(&trooper->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(float *)data;
            switch ( trooper->stateMachineMode )
            {
                case 0:
                    trooper->stateMachineMode = 1;
                    goto LABEL_43;
                case 1:
LABEL_43:
                    trooper->animFrameTimer = (int16_t)texAnim_GetCurrentFrame_48C4F0(stormTrooper_animSet_7041B0[trooper->animSetIdx].runTimerId);
                    l3d_RaycastSplineNodeList_4CC520(
                        &trooper->base.pose.position.x,
                        dt,
                        trooper->def->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(trooper->aiVars, dt);
                    if ( !trooper->animSetIdx && trooper->animFrameTimer > 1 )
                    {
                        stormTrooper_TickPickTarget_4ABDD2(trooper, dt);
                        stormTrooper_TurnTowardTarget_4ABF58(trooper, dt);
                        stormTrooper_AimTestAndPromote_4ABE94(trooper, dt);
                    }
                    goto LABEL_58;
                case 2:
                    X_4g = trooper->scaledBoundRadius * 3.0f;
                    explosions_SpawnFireBurstSized_4C300B(&trooper->base.pose.position, X_4g);
                    stormTrooper_PlayDeathSfx_4ABCC2(&trooper->base.pose);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                case 3:
                    trooper->animFrameTimer = (int16_t)texAnim_GetCurrentFrame_48C4F0(stormTrooper_animSet_7041B0[0].runTimerId);
                    if ( trooper->animFrameTimer )
                    {
                        l3d_RaycastSplineNodeList_4CC520(
                            &trooper->base.pose.position.x,
                            dt,
                            trooper->def->base.base.header.objCfg.eventTriggerNodes);
                        aiMovement_TickByState_404198(trooper->aiVars, dt);
                    }
                    else
                    {
                        stormTrooper_SwapAnimInstance_4AC3EB(trooper, 0);
                        trooper->stateMachineMode = 4;
                        trooper->shootFired = 0;
                    }
                    goto LABEL_58;
                case 4:
                    trooper->animFrameTimer = (int16_t)texAnim_GetCurrentFrame_48C4F0(stormTrooper_animSet_7041B0[0].shootTimerId);
                    if ( trooper->animFrameTimer || trooper->shootFired != 1 )
                    {
                        if ( trooper->animFrameTimer == 4 )
                        {
                            stormTrooper_TickFireBehavior_4ABE16(trooper, dt);
                            trooper->shootFired = 1;
                        }
                    }
                    else
                    {
                        stormTrooper_SwapAnimInstance_4AC3EB(trooper, 1);
                        trooper->stateMachineMode = 1;
                    }
                    goto LABEL_58;
                default:
LABEL_58:
                    if ( trooper->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&trooper->base.pose.position) )
                    {
                        if ( ++trooper->outOfRangeTimer > 20 )
                        {
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                    }
                    else
                    {
                        trooper->outOfRangeTimer = 0;
                    }
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(trooper->aiVars);
                    break;
            }
            return 1;
        case MSG_EVENT_RENDER:
            math_BuildMatrix4x3FromPose_46F260(&trooper->base.inst->part0.matrix, &trooper->base.pose, trooper->invScale);
            object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &trooper->base.inst->header, &trooper->base.pose.position, trooper->scaledBoundRadius);
            if ( trooper->shadow )
                shadows_TickAndProject_487B58(
                    ((struct hal_scene_node ***)data)[2],
                    ((struct hal_scene_view **)data)[0],
                    &trooper->base.pose,
                    trooper->shadow);
            return 1;
        case MSG_EVENT_HIT:
            if ( ai_GetTierParam_40108C(trooper->aiVars) > 0 )
            {
                stormTrooper_PlayHitSfx_4ABCEA(&trooper->base.pose);
                if ( ai_GetFaction_4019AF(trooper->aiVars) == 1 && !game_CutsceneActive_7041CF )
                    nop_NonArcadeHook_48AEEF();
                if ( ai_SubtractTierParam_4010BD(trooper->aiVars, *((uint16_t *)data + 3)) <= 0 )
                {
                    trooper->stateMachineMode = 2;
                    message_RemoveFromGroup_46D679(trooper->msgGroupIds[0], self);
                    message_RemoveFromGroup_46D679(trooper->msgGroupIds[1], self);
                    message_RemoveFromGroup_46D679(trooper->msgGroupIds[2], self);
                    /* Zero-extended compare (0x4AB84E): an unused slot holds 0xFFFF. */
                    if ( (uint16_t)trooper->msgGroupIds[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(trooper->msgGroupIds[3], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        trooper->def->base.base.deathFx.flagId,
                        trooper->def->base.base.deathFx.flagValue,
                        trooper->def->base.base.deathFx.counterAId,
                        trooper->def->base.base.deathFx.counterADelta,
                        trooper->def->base.base.deathFx.counterBId,
                        trooper->def->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(trooper->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                }
            }
            if ( *(uint16_t *)data != 0xFFFF )
                message_DestroyObject_46E051(*(uint16_t *)data);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_COMMAND:
            v24 = *((char *)data + 24);
            switch ( v24 )
            {
                case 1:
                    /* Payload: delay float at +0, counter threshold dword at
                     * +4, counter index / flag index / flag value bytes at
                     * +8 / +9 / +10 (0x4AB94F..0x4AB967). */
                    aiMovement_RequestPathSwitch_40667C(
                        trooper->aiVars,
                        *(const float *)data,
                        *((char *)data + 9),
                        *((char *)data + 10),
                        *((char *)data + 8),
                        *((int *)data + 1));
                    break;
                case 8:
                    if ( ai_GetTierParam_40108C(trooper->aiVars) > 0 )
                    {
                        message_RemoveFromGroup_46D679(trooper->msgGroupIds[1], self);
                        trooper->msgGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                        message_RemoveFromGroup_46D679(trooper->msgGroupIds[2], self);
                        trooper->msgGroupIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                        /* Zero-extended compare (0x4ABA20): an unused slot holds 0xFFFF. */
                        if ( (uint16_t)trooper->msgGroupIds[3] != 0xFFFF )
                        {
                            message_RemoveFromGroup_46D679(trooper->msgGroupIds[3], self);
                            if ( trooper->def->hasSecondaryGroup )
                                trooper->msgGroupIds[3] = message_AddToGroupSorted_46D459(
                                                            message_GroupIds_7071A0[13 - (*(int *)data != 1)],
                                                            self);
                        }
                        ai_SetFaction_401954(trooper->aiVars, *(const int *)data);
                    }
                    break;
                case 9:
                    stormTrooper_PlayDeathSfx_4ABCC2(&trooper->base.pose);
                    worldObjects_ApplyGameEvent_4C1717(
                        trooper->def->base.base.deathFx.flagId,
                        trooper->def->base.base.deathFx.flagValue,
                        trooper->def->base.base.deathFx.counterAId,
                        trooper->def->base.base.deathFx.counterADelta,
                        trooper->def->base.base.deathFx.counterBId,
                        trooper->def->base.base.deathFx.counterBDelta);
                    Xb = 1.0f * trooper->invScale;
                    shadows_SpawnStaticDecal_488456(&trooper->base.pose, Xb, Xb, 0xCu);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                default:
                    break;
            }
            return 1;
        default:
            return 1;
    }
}

void __cdecl stormTrooper_OnInit_4ABB89(struct message_object *self)
{
    struct stormTrooper_state *trooper; /* [esp+0h] [ebp-4h] */

    trooper = self->vars;
    trooper->stateMachineMode = 0;
    trooper->MoveSpeed = trooper->def->base.followParams.moveSpeed;
    if ( !(trooper->MoveSpeed > 0.0f) )
        _assert(TROOPER_MOVESPEED_GT_ZERO_5FF424, STORM_TROOPER_C_5FF3EC, 154);
    trooper->trackingSpeed = 10.0f;
    ai_LoadOrCacheTierParam_401000(trooper->aiVars, &trooper->def->base.base.hitPoints, &trooper->def->base.base.header);
    ai_SetFaction_401954(trooper->aiVars, trooper->def->faction);
    if ( !trooper->animSetIdx )
    {
        ai_BeginTargetSearch_4019BE(
            trooper->aiVars,
            trooper->def->angleDegPrim[game_DifficultyIndex_705508],
            trooper->def->rangePrim[game_DifficultyIndex_705508],
            trooper->def->angleDegSec[game_DifficultyIndex_705508],
            trooper->def->rangeSec[game_DifficultyIndex_705508]);
        ai_RegisterBehaviorCallback_402761(
            trooper->aiVars,
            1.0f,
            0.0f,
            1.0f,
            0.0f,
            stormTrooper_FireBehavior_4ABD12,
            0,
            10.0f,
            15.0f,
            0.0f);
    }
}

void __cdecl stormTrooper_PlayDeathSfx_4ABCC2(math_pose *self_xform)
{
    snd_PlayOneShot3D_58A6E3(0, &self_xform->position, &self_xform->velocity, 24.0f, 0.5f, 0, 78, 0x78u, 0x3Cu);
}

void __cdecl stormTrooper_PlayHitSfx_4ABCEA(math_pose *self_xform)
{
    snd_PlayOneShot3D_58A6E3(0, &self_xform->position, &self_xform->velocity, 24.0f, 0.5f, 0, 12, 0x78u, 0x3Cu);
}

int __cdecl stormTrooper_FireBehavior_4ABD12(struct message_object *self, int subCounter)
{
    struct stormTrooper_state *trooper; /* [esp+8h] [ebp-38h] */
    math_pose muzzlePose;             /* [esp+Ch] [ebp-34h] BYREF */
    float clippedRange;               /* [esp+3Ch] [ebp-4h] BYREF */

    (void)subCounter;
    trooper = self->vars;
    memcpy(&muzzlePose, trooper, sizeof(muzzlePose));
    muzzlePose.position.y = muzzlePose.position.y - 2.4000001f * trooper->invScale;
    ai_TurnAxesTowardTarget_402B49(trooper->aiVars, &muzzlePose, 10.0f, 45.0f);
    if ( ai_TestForwardLineForFactionHit_403509(trooper->aiVars, &muzzlePose.position, 0, &clippedRange) == 1 )
    {
        ai_FireProjectile_402A26(
            trooper->aiVars,
            WPN_TYPE_LASER_HEAVY,
            &muzzlePose,
            &stormTrooper_LaserScatter_5FF2D8,
            1u,
            10.0f,
            clippedRange);
        snd_PlayOneShot3D_58A6E3(0, &trooper->base.pose.position, &trooper->base.pose.velocity, 12.0f, 0.80000001f, 0, 29, 0x6Eu, 0x28u);
    }
    return 0;
}

void __cdecl stormTrooper_TickPickTarget_4ABDD2(struct stormTrooper_state *trooper, float dt)
{
    if ( ai_PickTargetFromCategories_401A6A(trooper->aiVars, trooper->def->primaryTargetCategory, 6, dt) )
        trooper->stateMachineMode = 1;
}

void __cdecl stormTrooper_TickFireBehavior_4ABE16(struct stormTrooper_state *trooper, float dt)
{
    if ( ai_HasValidTarget_40217A(trooper->aiVars) == 1 && ai_TargetInSecondaryCone_402230(trooper->aiVars) == 1 )
    {
        ai_RegisterBehaviorCallback_402761(
            trooper->aiVars,
            1.0f,
            0.0f,
            1.0f,
            0.0f,
            stormTrooper_FireBehavior_4ABD12,
            0,
            10.0f,
            15.0f,
            0.0f);
        ai_TickBehaviorCallbackByIdx_4029DF(trooper->aiVars, dt, 0, 0);
    }
}

void __cdecl stormTrooper_AimTestAndPromote_4ABE94(struct stormTrooper_state *trooper, float dt)
{
    math_matrix4x3 aimRot;            /* [esp+8h] [ebp-60h] BYREF */
    math_pose savedPose;              /* [esp+38h] [ebp-30h] BYREF */

    (void)dt;
    if ( ai_HasValidTarget_40217A(trooper->aiVars) == 1 )
    {
        memcpy(&savedPose, trooper, sizeof(savedPose));
        math_SetRotationMatrixX_568740(&aimRot, trooper->pitch);
        math_RotateMatrixY_568790(&aimRot, trooper->yaw);
        math_TransformPoint_568950(&aimRot, &savedPose.axisX, &trooper->base.pose.axisX);
        math_TransformPoint_568950(&aimRot, &savedPose.axisY, &trooper->base.pose.axisY);
        if ( ai_TargetInSecondaryCone_402230(trooper->aiVars) == 1 )
            trooper->stateMachineMode = 3;
        memcpy(trooper, &savedPose, 0x30u);
    }
}

void __cdecl stormTrooper_TurnTowardTarget_4ABF58(struct stormTrooper_state *trooper, float dt)
{
    double v2;                        /* st7 */
    double v3;                        /* st7 */
    double v4;                        /* st7 */
    double v5;                        /* st7 */
    float x;                          /* [esp+0h] [ebp-138h] */
    float xa;                         /* [esp+0h] [ebp-138h] */
    float xb;                         /* [esp+0h] [ebp-138h] */
    float xc;                         /* [esp+0h] [ebp-138h] */
    math_vec3 a1;                     /* [esp+4h] [ebp-134h] BYREF */
    math_quat v11;                    /* [esp+10h] [ebp-128h] BYREF */
    math_matrix4x3 m;                 /* [esp+20h] [ebp-118h] BYREF */
    math_vec3 v13;                    /* [esp+50h] [ebp-E8h] BYREF */
    math_vec3 a2;                     /* [esp+5Ch] [ebp-DCh] BYREF */
    float v15;                        /* [esp+68h] [ebp-D0h] */
    math_vec3 axis;                   /* [esp+6Ch] [ebp-CCh] BYREF */
    math_quat q;                      /* [esp+78h] [ebp-C0h] BYREF */
    math_matrix4x3 matrix;            /* [esp+88h] [ebp-B0h] BYREF */
    math_vec3 a3;                     /* [esp+B8h] [ebp-80h] BYREF */
    math_vec3 dst;                    /* [esp+C4h] [ebp-74h] BYREF */
    math_matrix4x3 result;            /* [esp+D0h] [ebp-68h] BYREF */
    math_vec3 *src;                   /* [esp+100h] [ebp-38h] */
    math_pose targetPoseBuf;          /* [esp+104h] [ebp-34h] BYREF */
    float degrees;                    /* [esp+134h] [ebp-4h] */

    if ( ai_HasValidTarget_40217A(trooper->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(trooper->aiVars) == 1 )
    {
        src = (math_vec3 *)ai_GetTargetGroupPosition_402549(trooper->aiVars, &targetPoseBuf);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &trooper->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&result, &matrix);
        math_TransformPoint_568950(&result, src, &dst);
        math_Vec3NormalizeTo_568AC0(&a3, &dst);
        math_SetRotationMatrixX_568740(&matrix, trooper->pitch);
        math_RotateMatrixY_568790(&matrix, trooper->yaw);
        math_TransformPoint_568950(&matrix, &stormTrooper_ForwardRef_5FF2C8, &dst);
        x = (float)math_Vec3Dot_568B00(&dst, &a3);
        v2 = math_Acos_568110(x) * 57.29578f;
        degrees = (float)v2;
        if ( v2 > 0.001f )
        {
            if ( dt * 30.0f * trooper->trackingSpeed < degrees )
                degrees = dt * 30.0f * trooper->trackingSpeed;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0f;
            axis.z = a3.z;
            v3 = stormTrooper_SignedYawDelta_4AC2E3(&stormTrooper_ForwardRef_5FF2C8, &axis);
            degrees = (float)v3;
            xa = -(float)v3;
            math_SetRotationMatrixY_568820(&matrix, xa);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0f;
            trooper->yaw = degrees;
            trooper->pitch = (float)stormTrooper_SignedYawDeltaNegY_4AC388(&stormTrooper_ForwardRef_5FF2C8, &axis);
        }
    }
    else
    {
        math_SetRotationMatrixX_568740(&m, trooper->pitch);
        math_RotateMatrixY_568790(&m, trooper->yaw);
        math_TransformPoint_568950(&m, &stormTrooper_ForwardRef_5FF2C8, &a2);
        xb = (float)math_Vec3Dot_568B00(&stormTrooper_ForwardRef_5FF2C8, &a2);
        v4 = math_Acos_568110(xb) * 57.29578f;
        v15 = (float)v4;
        if ( v4 > 0.001f )
        {
            if ( dt * 30.0f * trooper->trackingSpeed < v15 )
                v15 = dt * 30.0f * trooper->trackingSpeed;
            math_Vec3Cross_568B20(&a1, &a2, &stormTrooper_ForwardRef_5FF2C8);
            math_Vec3Normalize_568A80(&a1);
            math_QuatFromUnitAxisAngle_568CE0(&v11, &a1, v15);
            math_QuatRotateVector_568D90(&v11, &a2, &v13);
            a1.x = v13.x;
            a1.y = 0.0f;
            a1.z = v13.z;
            v5 = stormTrooper_SignedYawDelta_4AC2E3(&stormTrooper_ForwardRef_5FF2C8, &a1);
            v15 = (float)v5;
            xc = -(float)v5;
            math_SetRotationMatrixY_568820(&m, xc);
            math_TransformPoint_568950(&m, &v13, &a1);
            a1.x = 0.0f;
            trooper->yaw = v15;
            trooper->pitch = (float)stormTrooper_SignedYawDeltaNegY_4AC388(&stormTrooper_ForwardRef_5FF2C8, &a1);
        }
    }
}

double __cdecl stormTrooper_SignedYawDelta_4AC2E3(math_vec3 *a, math_vec3 *b)
{
    float v3;                         /* [esp+0h] [ebp-30h] */
    float v4;                         /* [esp+4h] [ebp-2Ch] */
    math_vec3 a3;                     /* [esp+8h] [ebp-28h] BYREF */
    math_vec3 a2;                     /* [esp+14h] [ebp-1Ch] BYREF */
    math_vec3 a1;                     /* [esp+20h] [ebp-10h] BYREF */
    float x;                          /* [esp+2Ch] [ebp-4h] */

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    x = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(x) * 57.29578f);
    a2 = *a;
    a2.y = 0.0f;
    a3 = *b;
    a3.y = 0.0f;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    if ( !(a1.y >= 0.0f) )
        return -x;
    else
        return x;
}

double __cdecl stormTrooper_SignedYawDeltaNegY_4AC388(math_vec3 *a, math_vec3 *b)
{
    float v3;                         /* [esp+0h] [ebp-Ch] */
    float v4;                         /* [esp+4h] [ebp-8h] */
    float xa;                         /* [esp+8h] [ebp-4h] */
    float x;                          /* [esp+8h] [ebp-4h] */

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if ( b->y > 0.0f )
        return -x;
    else
        return x;
}

void __cdecl stormTrooper_SwapAnimInstance_4AC3EB(struct stormTrooper_state *trooper, int useRunPose)
{
    struct object_simple_instance *v2; /* eax */

    object_DisposeInstance_4710E0(&trooper->base.inst->header);
    if ( useRunPose )
        v2 = object_LookupAndAllocInstance_4706D7(GT_STRUN_5FF440);
    else
        v2 = object_LookupAndAllocInstance_4706D7(GT_STSHT_5FF44C);
    trooper->base.inst = v2;
    if ( !trooper->base.inst )
        _assert(TROOPER_INST_5FF490, STORM_TROOPER_C_5FF458, 427);
    message_GetById_46E422(trooper->aiVars->craftMsgId)->target = trooper->base.inst;
    math_BuildMatrix4x3FromPose_46F260(&trooper->base.inst->part0.matrix, &trooper->base.pose, trooper->invScale);
}
