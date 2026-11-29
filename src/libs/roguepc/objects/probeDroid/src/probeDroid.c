/**
 * @file probeDroid.c
 * @brief probeDroid.lib translation unit -- the AI-driven "probe_droid" hovering
 *        reconnaissance droid: six-event message dispatcher with a
 *        hover/wander/fall/explode state machine, aiSys/aiMovement drive,
 *        cyclic hover-pulse animation, proximity hum, weapon-fire behavior,
 *        and the damage/death cascade + 3D SFX helpers.
 *
 * Faithful 1:1 port of ProbeDroid.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/probeDroid_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


/* decompiler pseudocode bit-pun lvalue accessors. */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))

int __cdecl probeDroid_HandleMessage_4A2FD0(struct message_object *self, uint16_t eventType, void *data)
{
    math_vec3 *p_spawnPosition;       /* ecx */
    struct probeDroid_state *v4;      /* edx */
    int v5;                           /* eax */
    struct probeDroid_state *v7;      /* ecx */
    float X;                          /* [esp+0h] [ebp-DCh] */
    float Xa;                         /* [esp+0h] [ebp-DCh] */
    float lifetime_4;                 /* [esp+Ch] [ebp-D0h] */
    float v11;                        /* [esp+34h] [ebp-A8h] */
    int v12;                          /* [esp+38h] [ebp-A4h] */
    float v13;                        /* [esp+3Ch] [ebp-A0h] */
    int v14;                          /* [esp+40h] [ebp-9Ch] */
    float v15;                        /* [esp+44h] [ebp-98h] */
    int v16;                          /* [esp+48h] [ebp-94h] */
    math_vec3 outUnitDir;             /* [esp+54h] [ebp-88h] BYREF */
    struct damage_event *projectileData; /* [esp+60h] [ebp-7Ch] */
    math_pose *PositionById_46E438; /* [esp+64h] [ebp-78h] */
    struct damage_event pingBuf; /* [ebp-74h] BYREF (contiguous); see probeDroid_internal.h */
    struct message_shove_payload *v24; /* [esp+74h] [ebp-68h] */
    struct hal_scene_view *view;      /* [esp+78h] [ebp-64h] */
    float v26;                        /* [esp+7Ch] [ebp-60h] */
    float y;                          /* [esp+80h] [ebp-5Ch] */
    float z;                          /* [esp+84h] [ebp-58h] */
    int v29;                          /* [esp+88h] [ebp-54h] */
    int j;                            /* [esp+8Ch] [ebp-50h] */
    math_vec3 inOutVec3;              /* [esp+90h] [ebp-4Ch] BYREF */
    math_vec3 origin;                 /* [esp+9Ch] [ebp-40h] BYREF */
    int v33;                          /* [esp+A8h] [ebp-34h] */
    int i;                            /* [esp+ACh] [ebp-30h] */
    math_vec3 velocity;               /* [esp+B0h] [ebp-2Ch] BYREF */
    math_vec3 outScaled;              /* [esp+BCh] [ebp-20h] BYREF */
    float t;                          /* [esp+C8h] [ebp-14h] */
    char *BoxByName_4CBA48;           /* [esp+CCh] [ebp-10h] */
    struct probeDroid_def *v39;       /* [esp+D0h] [ebp-Ch] */
    char *name;                       /* [esp+D4h] [ebp-8h] */
    struct probeDroid_state *vars;    /* [esp+D8h] [ebp-4h] */
    long double spinAxisLen;             /* st0: the loop test also repeats on NaN */

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            v39 = data;
            self->vars = gsys_Malloc_5846F0(0x11Cu, 0);
            vars = self->vars;
            if ( !vars )
                _assert(DROID_NEQ_NULL_5FE9C4, PROBE_DROID_C_5FE990, 547);
            vars->def = v39;
            vars->base.inst = object_LookupAndAllocInstance_4706D7(PROBE_DROID_5FE9D0);
            if ( !vars->base.inst )
                _assert(DROID_INST_NEQ_NULL_5FEA10, PROBE_DROID_C_5FE9DC, 552);
            vars->base.inst->header.lodDepths = (float *)&unk_5FE98C;
            math_SetRotationAxesFromAngles_46F626(
                &vars->base.pose,
                v39->base.header.spawnEulerXYZ.x,
                v39->base.header.spawnEulerXYZ.y,
                v39->base.header.spawnEulerXYZ.z);
            p_spawnPosition = &v39->base.header.spawnPosition;
            v4 = vars;
            vars->base.pose.position.x = v39->base.header.spawnPosition.x;
            v4->base.pose.position.y = p_spawnPosition->y;
            v4->base.pose.position.z = p_spawnPosition->z;
            vars->base.pose.velocity.z = 0.000099999997f;
            vars->base.pose.velocity.y = 0.000099999997f;
            vars->base.pose.velocity.x = 0.000099999997f;
            vars->scale = v39->base.header.scaleXYZ.x;
            if ( v39->base.header.scaleXYZ.y > vars->scale )
                vars->scale = v39->base.header.scaleXYZ.y;
            if ( v39->base.header.scaleXYZ.z > vars->scale )
                vars->scale = v39->base.header.scaleXYZ.z;
            math_BuildMatrix4x3FromPose_46F260(&vars->base.inst->part0.matrix, &vars->base.pose, vars->scale);
            self->positionPtr = &vars->base.pose.position;
            self->target = vars->base.inst;
            v5 = -(v39->target.faction != 1);
            LOBYTE(v5) = v5 & 0xFB;
            vars->msgGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v5 + 5], self);
            if ( v39->target.hasSecondaryGroup )
                vars->msgGroupIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (v39->target.faction != 1)], self);
            else
                vars->msgGroupIds[2] = 0xFFFF;
            vars->msgGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            vars->msgGroupIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[25 - (v39->target.faction != 1)], self);
            vars->hoverPulse = 1.0f;
            vars->hoverPulseAccel = 0.0f;
            vars->cameraOutOfRangeTimer = 0;
            vars->scaledBoundRadius = vars->base.inst->header.modelData->boundingRadius * vars->scale;
            aiSys_AttachToCraft_40AC10(&vars->aiVars, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))probeDroid_OnInit_4A4394, 0);
            name = (char *)v39 + v39->wanderBoxNameOffset;
            if ( *name == 45 || (BoxByName_4CBA48 = l3d_FindBoxByName_4CBA48(name)) == 0 )
            {
                vars->home = vars->base.pose.position;
                vars->wanderRadius = 1.0f;
            }
            else
            {
                vars->home = *(math_vec3 *)(BoxByName_4CBA48 + 16);
                vars->wanderRadius = ((float *)BoxByName_4CBA48)[7] - vars->scaledBoundRadius;
                if ( !(vars->wanderRadius >= 0.0f) )
                    vars->wanderRadius = 0.0f;
            }
            vars->shadow = shadows_AllocState_48785B(0.2f, 0.2f, 10);
            vars->shadow->fadeHeight = 7.0f;
            vars->shadow->lightSlant = 0.2f;
            probeDroid_StartHumLoop_4A41E3(vars);
            vars->audioLoopActive = 1;
            vars->proximityTimer = 0.0f;
            sfxHolger_BindCraftGlows_4815A1(&vars->glow, vars->base.inst);
            break;
        case MSG_EVENT_DESTROY:
            if ( vars->audioLoopActive == 1 )
                snd_StopSource_58ADA8(&vars->audioState);
            if ( vars->shadow )
                gsys_free_584960(vars->shadow);
            ai_ReleaseLevelObjectSlot_401718(vars->aiVars, (char)(vars->state > 1), &vars->def->base.header, 0, &vars->def->base.deathFx);
            sfxHolger_FreeGlowAnchor_481B7B(&vars->glow);
            aiSys_DetachAiVars_40B096(&vars->aiVars);
            object_DisposeInstance_4710E0(&vars->base.inst->header);
            break;
        case MSG_EVENT_TICK:
            t = *(float *)data;
            l3d_RaycastSplineNodeList_4CC520(&vars->base.pose.position.x, t, vars->def->base.header.objCfg.eventTriggerNodes);
            switch ( vars->state )
            {
                case 0u:
                    vars->hoverRestTimer = vars->hoverRestTimer + t;
                    if ( vars->hoverRestTimer >= vars->hoverRestInterval )
                        probeDroid_PickWanderDestination_4A4707(vars);
                    probeDroid_TickMovement_4A4886(vars, t);
                    probeDroid_PickTargetTick_4A46A1(vars, t);
                    probeDroid_TickBehaviorIfInCone_4A46D3(vars, t);
                    goto LABEL_45;
                case 1u:
                    probeDroid_TickMovement_4A4886(vars, t);
                    probeDroid_TickProximityHum_4A42B4(vars, t);
                    probeDroid_PickTargetTick_4A46A1(vars, t);
                    probeDroid_TickBehaviorIfInCone_4A46D3(vars, t);
                    goto LABEL_45;
                case 2u:
                case 3u:
                    probeDroid_TickMovement_4A4886(vars, t);
                    goto LABEL_45;
                case 4u:
                    if ( vars->explosionVariant )
                    {
                        v33 = rand() % 3 + 2;
                        for ( i = 0; i < v33; ++i )
                        {
                            X = vars->scaledBoundRadius / 2.0f;
                            if ( vars->explosionVariant == 2 )
                                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &velocity, X, 30, 0, 0);
                            else
                                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &velocity, X, 90, 0, 0);
                            outScaled.x = outScaled.x + vars->base.pose.position.x;
                            outScaled.y = outScaled.y + vars->base.pose.position.y;
                            outScaled.z = outScaled.z + vars->base.pose.position.z;
                            sfxImpact_ScaleVecByRandomFactor_47F95D(&velocity, 3.0f, 4.0f);
                            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &velocity, 60.0f, 0.80000001f, 0.30000001f);
                        }
                        if ( vars->explosionVariant == 2 )
                            sfxImpact_SpawnShockRingOrientedTiny_47FF7D(&vars->base.pose.position, 0, 0, 0.5f, 1.0f);
                    }
                    lifetime_4 = vars->scaledBoundRadius * 4.0f;
                    explosions_SpawnFireBurstSized_4C300B(&vars->base.pose.position, lifetime_4);
                    weapons_SpawnDeathLight_4C3C64(&vars->base.pose.position);
                    probeDroid_PlayDamageSfx_4A423C(vars);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                case 5u:
                    v29 = rand() % 3 + 3;
                    for ( j = 0; j < v29; ++j )
                    {
                        Xa = vars->scaledBoundRadius / 2.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&origin, &inOutVec3, Xa, 80, 0, 0);
                        origin.x = origin.x + vars->base.pose.position.x;
                        origin.y = origin.y + vars->base.pose.position.y;
                        origin.z = origin.z + vars->base.pose.position.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&inOutVec3, 1.0f, 2.5f);
                        v16 = rand() & 0x7F;
                        v15 = (float)(fabs((v16 - 64.0) / 320.0) + 0.2000000029802322);
                        v14 = rand() & 0x7F;
                        v13 = (float)(fabs((v14 - 64.0) / 80.0) + 0.5);
                        v12 = rand() & 0x7F;
                        v11 = (float)(fabs((v12 - 64.0) / (double)12.8f) + 20.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&origin, &inOutVec3, v11, v13, v15);
                        sfxJens_SpawnSplashGlowEmitter_48373C(&origin, 0.050000001f, 0.2f);
                    }
                    sfxJens_SpawnWaterImpact_4830A1(&vars->base.pose.position, 0.050000001f, 0.80000001f, 0.80000001f, 1.0f, 1.0f);
                    weapons_SpawnDeathLight_4C3C64(&vars->base.pose.position);
                    probeDroid_PlayWaterDeathSfx_4A4264(vars);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                default:
LABEL_45:
                    if ( l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) )
                    {
                        vars->cameraOutOfRangeTimer = 0;
                    }
                    else if ( ++vars->cameraOutOfRangeTimer > 20 )
                    {
                        message_DestroyObject_46E051(self->Id);
                        return 1;
                    }
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiVars);
                    if ( vars->glow.typeAndFlags != 255 )
                        sfxHolger_TickGlowAnchor_481C4E(&vars->glow, vars->base.inst, *(float *)data);
                    break;
            }
            break;
        case MSG_EVENT_RENDER:
            view = data;
            v26 = vars->base.pose.position.x;
            y = vars->base.pose.position.y;
            z = vars->base.pose.position.z;
            vars->base.pose.position.y = (vars->hoverPulse - 0.5f) * -0.079999998f + vars->base.pose.position.y;
            if ( object_QueuePartIfVisible_4719C9(
                     (struct hal_scene_view *)view->sceneRoot,
                     &vars->base.inst->header,
                     &vars->base.pose,
                     vars->def->base.header.scaleXYZ.x,
                     0.02f)
              && vars->glow.typeAndFlags != 255 )
            {
                sfxHolger_RenderGlowAnchor_481D18(&vars->glow, &vars->base.inst->header, (struct game_mission_render_payload *)view);
            }
            v7 = vars;
            vars->base.pose.position.x = v26;
            v7->base.pose.position.y = y;
            v7->base.pose.position.z = z;
            if ( vars->shadow )
                shadows_TickAndProject_487B58(
                    (struct hal_scene_node **)view->overlayPass1,
                    (struct hal_scene_view *)view->sceneRoot,
                    &vars->base.pose,
                    vars->shadow);
            if ( vars->audioLoopActive == 1 )
                snd_Update3DSource_58A620(&vars->audioState, &vars->base.pose.position, &vars->base.pose.velocity, 0x6Eu);
            break;
        case MSG_EVENT_HIT:
            projectileData = data;
            if ( ai_GetTierParam_40108C(vars->aiVars) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(projectileData);
                probeDroid_PlayHitSfx_4A4214(vars);
                if ( ai_SubtractTierParam_4010BD(vars->aiVars, projectileData->damageAmount) <= 0 )
                {
                    if ( projectileData->impactOrigin )
                    {
                        vars->base.pose.velocity.x = projectileData->impactOrigin->normal.x * 1.5f;
                        vars->base.pose.velocity.y = projectileData->impactOrigin->normal.y * 1.5f;
                        vars->base.pose.velocity.z = projectileData->impactOrigin->normal.z * 1.5f;
                    }
                    do
                    {
                        vars->deathSpinAxis.x = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                        vars->deathSpinAxis.y = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                        vars->deathSpinAxis.z = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                        spinAxisLen = math_Vec3Length_568A50(&vars->deathSpinAxis);
                    }
                    while ( !(spinAxisLen < 0.0) && !(spinAxisLen > 0.0) );
                    math_Vec3Normalize_568A80(&vars->deathSpinAxis);
                    vars->deathSpinRate = (float)(((rand() & 0x7F) - 64.0) / (double)0.35555556f);
                    if ( vars->audioLoopActive == 1 )
                    {
                        vars->audioLoopActive = 0;
                        snd_StopSource_58ADA8(&vars->audioState);
                    }
                    if ( projectileData->weaponClass == 12 )
                    {
                        vars->state = 2;
                        probeDroid_PlayDamageSfx_4A423C(vars);
                    }
                    else
                    {
                        switch ( rand() & 3 )
                        {
                            case 0:
                                vars->state = 4;
                                vars->explosionVariant = (uint8_t)(rand() & 1);
                                sfxJens_BuildCameraAlignedRandomVec_484BE7(0, &outUnitDir, 0.0f, 0, 5, 1);
                                sfxImpact_SpawnShockRingWithFf_47FE00(
                                    SHOCK_RING_BIG,
                                    &vars->base.pose.position,
                                    &outUnitDir,
                                    0,
                                    0.1f,
                                    0.5f,
                                    0.1f,
                                    1.0f);
                                break;
                            case 1:
                                vars->state = 3;
                                vars->base.pose.velocity.x = vars->base.pose.velocity.x * 1.5f;
                                vars->base.pose.velocity.y = vars->base.pose.velocity.y * 1.5f;
                                vars->base.pose.velocity.z = vars->base.pose.velocity.z * 1.5f;
                                vars->hoverRestInterval = 0.5f;
                                explosions_SpawnFireBurst_4C2D50(&vars->base.pose.position);
                                probeDroid_PlayDamageSfx_4A423C(vars);
                                break;
                            case 2:
                                vars->state = 2;
                                explosions_SpawnFireBurst_4C2D50(&vars->base.pose.position);
                                probeDroid_PlayDamageSfx_4A423C(vars);
                                sfxJens_SpawnWaterMistEmitter_483197(&vars->base.pose.position, self->Id, 1.5f, 0.69999999f, 1.2f, 1.0f);
                                break;
                            case 3:
                                vars->state = 2;
                                explosions_SpawnFireBurst_4C2D50(&vars->base.pose.position);
                                probeDroid_PlayDamageSfx_4A423C(vars);
                                sfxJens_SpawnSmokePuffEmitter_48351C(&vars->base.pose.position, self->Id, 1.5f, 0.40000001f, 1.2f, 1.0f);
                                break;
                            default:
                                break;
                        }
                    }
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[0], self);
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[3], self);
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[1], self);
                    if ( vars->msgGroupIds[2] != 0xFFFF )
                        message_RemoveFromGroup_46D679(vars->msgGroupIds[2], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        vars->def->base.deathFx.flagId,
                        vars->def->base.deathFx.flagValue,
                        vars->def->base.deathFx.counterAId,
                        vars->def->base.deathFx.counterADelta,
                        vars->def->base.deathFx.counterBId,
                        vars->def->base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_MarkMessageUntargetable_402644(self);
                }
            }
            if ( projectileData->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(projectileData->projectileMsgId);
            break;
        case MSG_EVENT_COLLISION_SHOVE:
            v24 = data;
            if ( vars->state != 2 && v24->senderMsgId != 0xFFFF )
            {
                PositionById_46E438 = message_GetPositionById_46E438(v24->senderMsgId);
                vars->base.pose.velocity.x = vars->base.pose.position.x - PositionById_46E438->position.x;
                vars->base.pose.velocity.y = vars->base.pose.position.y - PositionById_46E438->position.y;
                vars->base.pose.velocity.z = vars->base.pose.position.z - PositionById_46E438->position.z;
                math_Vec3Normalize_568A80(&vars->base.pose.velocity);
                vars->base.pose.velocity.x = vars->base.pose.velocity.x * 1.5f;
                vars->base.pose.velocity.y = vars->base.pose.velocity.y * 1.5f;
                vars->base.pose.velocity.z = vars->base.pose.velocity.z * 1.5f;
                vars->state = 2;
                do
                {
                    vars->deathSpinAxis.x = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                    vars->deathSpinAxis.y = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                    vars->deathSpinAxis.z = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                    spinAxisLen = math_Vec3Length_568A50(&vars->deathSpinAxis);
                }
                while ( !(spinAxisLen < 0.0) && !(spinAxisLen > 0.0) );
                math_Vec3Normalize_568A80(&vars->deathSpinAxis);
                vars->deathSpinRate = (float)(((rand() & 0x7F) - 64.0) / (double)0.35555556f);
                explosions_SpawnFireBurstSized_4C300B(&vars->base.pose.position, 0.5f);
                probeDroid_PlayPlayerKillSfx_4A428C(vars);
                if ( ((int *)&vars->def->base.hitPoints)[game_DifficultyIndex_705508] > 0 )
                {
                    ((int *)&vars->def->base.hitPoints)[game_DifficultyIndex_705508] = 0;
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[0], self);
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[3], self);
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[1], self);
                    if ( vars->msgGroupIds[2] != 0xFFFF )
                        message_RemoveFromGroup_46D679(vars->msgGroupIds[2], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        vars->def->base.deathFx.flagId,
                        vars->def->base.deathFx.flagValue,
                        vars->def->base.deathFx.counterAId,
                        vars->def->base.deathFx.counterADelta,
                        vars->def->base.deathFx.counterBId,
                        vars->def->base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_MarkMessageUntargetable_402644(self);
                }
                pingBuf.projectileMsgId = (uint16_t)-1;
                pingBuf.senderTargetMsgId = (uint16_t)-1;
                pingBuf.impactOrigin = 0;
                pingBuf.damageAmount = 50;
                pingBuf.weaponClass = 7;
                message_PingTarget_46D80A(v24->senderMsgId, MSG_EVENT_HIT, &pingBuf);
            }
            /* The shove is reported handled even when it was ignored. */
            v24->handled = 1;
            break;
        default:
            return 1;
    }
    return 1;
}

void __cdecl probeDroid_StartHumLoop_4A41E3(struct probeDroid_state *droid)
{
    snd_StartLoopSource3D_58AD55(
        &droid->audioState,
        &droid->base.pose.position,
        &droid->base.pose.velocity,
        15.0f,
        0.80000001f,
        15,
        30,
        1u,
        0x6Eu,
        0);
}

void __cdecl probeDroid_PlayHitSfx_4A4214(struct probeDroid_state *droid)
{
    snd_PlayOneShot3D_58A6E3(0, &droid->base.pose.position, &droid->base.pose.velocity, 24.0f, 0.60000002f, 0, 42, 0x7Du, 0x50u);
}

void __cdecl probeDroid_PlayDamageSfx_4A423C(struct probeDroid_state *droid)
{
    snd_PlayOneShot3D_58A6E3(0, &droid->base.pose.position, &droid->base.pose.velocity, 24.0f, 0.40000001f, 0, 36, 0x7Du, 0x28u);
}

void __cdecl probeDroid_PlayWaterDeathSfx_4A4264(struct probeDroid_state *droid)
{
    snd_PlayOneShot3D_58A6E3(0, &droid->base.pose.position, &droid->base.pose.velocity, 20.0f, 0.40000001f, 0, 115, 0x7Du, 0x28u);
}

void __cdecl probeDroid_PlayPlayerKillSfx_4A428C(struct probeDroid_state *droid)
{
    snd_PlayOneShot3D_58A6E3(0, &droid->base.pose.position, &droid->base.pose.velocity, 24.0f, 0.60000002f, 0, 79, 0x7Du, 0x50u);
}

void __cdecl probeDroid_TickProximityHum_4A42B4(struct probeDroid_state *droid, float dt)
{
    math_vec3 v;                      /* [esp+0h] [ebp-14h] BYREF */
    math_pose *PositionById_46E438; /* [esp+Ch] [ebp-8h] */
    uint16_t id[2];                   /* [esp+10h] [ebp-4h] */

    droid->proximityTimer = droid->proximityTimer - dt;
    if ( !(droid->proximityTimer > 0.0f) )
    {
        droid->proximityTimer = 5.0f;
        id[0] = message_FirstByCategory_46E464(message_GroupIds_7071A0[1], 0);
        if ( id[0] != 0xFFFF )
        {
            PositionById_46E438 = message_GetPositionById_46E438(id[0]);
            v.x = PositionById_46E438->position.x - droid->base.pose.position.x;
            v.y = PositionById_46E438->position.y - droid->base.pose.position.y;
            v.z = PositionById_46E438->position.z - droid->base.pose.position.z;
            if ( !(math_Vec3Length_568A50(&v) > 10.0) )
                snd_PlayOneShot3D_58A6E3(0, &droid->base.pose.position, &droid->base.pose.velocity, 10.0f, 0.2f, 0, 28, 0x78u, 0x50u);
        }
    }
}

void __cdecl probeDroid_OnInit_4A4394(struct message_object *self)
{
    int v1;                           /* [esp+8h] [ebp-Ch] */
    struct probeDroid_state *vars;    /* [esp+Ch] [ebp-8h] */
    struct probeDroid_def *def;       /* [esp+10h] [ebp-4h] */

    vars = self->vars;
    vars->state = 0;
    vars->hoverRestTimer = 0.0f;
    v1 = rand() & 0x7F;
    vars->hoverRestInterval = (float)(fabs((v1 - 64.0) / 32.0) + 1.0);
    def = vars->def;
    ai_LoadOrCacheTierParam_401000(vars->aiVars, &def->base.hitPoints, &def->base.header);
    ai_BeginTargetSearch_4019BE(
        vars->aiVars,
        (&def->aiConeAnglePrim)[game_DifficultyIndex_705508],
        (&def->aiConeRangePrim)[game_DifficultyIndex_705508],
        (&def->aiConeAngleSec)[game_DifficultyIndex_705508],
        (&def->aiConeRangeSec)[game_DifficultyIndex_705508]);
    ai_SetFaction_401954(vars->aiVars, def->target.faction);
    ai_RegisterBehaviorCallback_402761(
        vars->aiVars,
        def->callbackParams.intervalBase,
        def->callbackParams.intervalAfterTrigger,
        def->callbackParams.maxCounter,
        def->callbackParams.intervalJitterScale,
        (int (__cdecl *)(struct message_object *, int))probeDroid_WeaponFireCallback_4A44F8,
        0,
        10.0f,
        15.0f,
        (&def->initAngle)[game_DifficultyIndex_705508]);
    ai_SetWeaponPowerScale_402B36(vars->aiVars, def->weaponPowerScale);
}

int __cdecl probeDroid_WeaponFireCallback_4A44F8(struct message_object *self)
{
    math_vec3 forward;                /* [ebp-90h] */
    struct probeDroid_state *droid;   /* [ebp-84h] */
    math_pose *targetPose;            /* [ebp-80h] */
    math_vec3 side;                   /* [ebp-7Ch] */
    math_pose targetBuf;              /* [ebp-70h] */
    math_pose aimPose;                /* [ebp-40h] velocity left uninitialised */
    math_vec3 up;                     /* [ebp-10h] */
    float clippedRange;               /* [ebp-4h] written by the line test */

    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    droid = self->vars;
    targetPose = ai_GetTargetGroupPosition_402549(droid->aiVars, &targetBuf);
    forward.x = targetPose->position.x - droid->base.pose.position.x;
    forward.y = targetPose->position.y - droid->base.pose.position.y;
    forward.z = targetPose->position.z - droid->base.pose.position.z;
    math_Vec3Cross_568B20(&side, &up, &forward);
    math_Vec3Cross_568B20(&up, &forward, &side);
    math_Vec3Normalize_568A80(&up);
    math_Vec3Normalize_568A80(&side);
    math_Vec3Normalize_568A80(&forward);
    aimPose.axisX = forward;
    aimPose.axisY = up;
    aimPose.position.x = droid->base.pose.position.x;
    aimPose.position.y = droid->base.pose.position.y;
    aimPose.position.z = droid->base.pose.position.z;
    ai_ApplyAimJitter_402C27(droid->aiVars, &aimPose, 0);
    if ( ai_TestForwardLineForFactionHit_403509(droid->aiVars, &aimPose.position, 0, &clippedRange) == 1 )
    {
        ai_FireProjectile_402A26(droid->aiVars, WPN_TYPE_LASER_VARIANT_3, &aimPose, 0, 1u, 10.0f, clippedRange);
        probeDroid_PlayWeaponFireSfx_4A4679(droid);
    }
    return 0;
}

void __cdecl probeDroid_PlayWeaponFireSfx_4A4679(struct probeDroid_state *droid)
{
    snd_PlayOneShot3D_58A6E3(0, &droid->base.pose.position, &droid->base.pose.velocity, 20.0f, 0.5f, 0, 29, 0x73u, 0);
}

void __cdecl probeDroid_PickTargetTick_4A46A1(struct probeDroid_state *droid, float dt)
{
    ai_PickTargetFromCategories_401A6A(
        droid->aiVars,
        droid->def->target.primaryTargetCategory,
        droid->def->target.secondaryTargetCategory,
        dt);
}

void __cdecl probeDroid_TickBehaviorIfInCone_4A46D3(struct probeDroid_state *droid, float dt)
{
    if ( ai_TargetInSecondaryCone_402230(droid->aiVars) )
    {
        ai_TickBehaviorCallbackByIdx_4029DF(droid->aiVars, dt, 0, 0);
    }
}

void __cdecl probeDroid_PickWanderDestination_4A4707(struct probeDroid_state *droid)
{
    int v1;                           /* [esp+8h] [ebp-1Ch] */
    math_vec3 v;                      /* [esp+18h] [ebp-Ch] BYREF */

    if ( !(droid->wanderRadius > 0.0f) )
    {
        droid->wanderDest = droid->base.pose.position;
    }
    else
    {
        v.x = (float)(((rand() & 0x7F) - 64.0) / (64.0 / droid->wanderRadius));
        v.y = (float)(((rand() & 0x7F) - 64.0) / (64.0 / droid->wanderRadius));
        v.z = (float)(((rand() & 0x7F) - 64.0) / (64.0 / droid->wanderRadius));
        if ( !(droid->wanderRadius - droid->scaledBoundRadius >= math_Vec3Length_568A50(&v)) )
        {
            math_Vec3Normalize_568A80(&v);
            v.x = (droid->wanderRadius - droid->scaledBoundRadius) * v.x;
            v.y = (droid->wanderRadius - droid->scaledBoundRadius) * v.y;
            v.z = (droid->wanderRadius - droid->scaledBoundRadius) * v.z;
        }
        droid->wanderDest.x = droid->home.x + v.x;
        droid->wanderDest.y = droid->home.y + v.y;
        droid->wanderDest.z = droid->home.z + v.z;
    }
    v1 = rand() & 0x7F;
    droid->wanderSpeed = (float)(fabs((v1 - 64.0) / 128.0) + 0.25);
    droid->state = 1;
}

void __cdecl probeDroid_TickMovement_4A4886(struct probeDroid_state *droid, float dt)
{
    double v2;                        /* st7 */
    double HeightAndNormal_4C8BA0;    /* st7 */
    float x;                          /* [esp+4h] [ebp-4Ch] */
    float xa;                         /* [esp+4h] [ebp-4Ch] */
    int v6;                           /* [esp+8h] [ebp-48h] */
    float v7;                         /* [esp+Ch] [ebp-44h] */
    math_quat v8;                     /* [esp+14h] [ebp-3Ch] BYREF */
    math_vec3 v;                      /* [esp+24h] [ebp-2Ch] BYREF */
    float degrees;                    /* [esp+30h] [ebp-20h] */
    math_vec3 src;                    /* [esp+34h] [ebp-1Ch] BYREF */
    math_quat q;                      /* [esp+40h] [ebp-10h] BYREF */

    switch ( droid->state )
    {
        case 0u:
            goto LABEL_12;
        case 1u:
            src.x = droid->wanderDest.x - droid->base.pose.position.x;
            src.y = droid->wanderDest.y - droid->base.pose.position.y;
            src.z = droid->wanderDest.z - droid->base.pose.position.z;
            math_Vec3NormalizeTo_568AC0(&droid->base.pose.velocity, &src);
            if ( !(math_Vec3Length_568A50(&src) > 0.5) )
            {
                droid->state = 0;
                droid->hoverRestTimer = 0.0f;
                v6 = rand() & 0x7F;
                droid->hoverRestInterval = (float)(fabs((v6 - 64.0) / 32.0) + 1.0);
                droid->base.pose.velocity.x = 0.0f;
                droid->base.pose.velocity.y = 0.0f;
                droid->base.pose.velocity.z = 0.0f;
            }
            else
            {
                src.y = 0.0f;
                math_Vec3Normalize_568A80(&src);
                v.x = droid->base.pose.axisX.x;
                v.y = 0.0f;
                v.z = droid->base.pose.axisX.z;
                math_Vec3Normalize_568A80(&v);
                x = (float)math_Vec3Dot_568B00(&v, &src);
                v2 = -math_Asin_568020(x) * (double)57.29578f;
                degrees = (float)v2;
                if ( !(15.0 * dt >= fabs(v2)) )
                {
                    if ( degrees >= 0.0f )
                        v7 = 1.0f;
                    else
                        v7 = -1.0f;
                    degrees = v7 * 15.0f * dt;
                }
                if ( fabs(degrees) > 0.00009999999747378752 )
                {
                    math_QuatFromUnitAxisAngle_568CE0(&q, &droid->base.pose.axisY, degrees);
                    math_QuatRotateVector_568D90(&q, &droid->base.pose.axisX, &droid->base.pose.axisX);
                    math_MatrixOrthonormalize_46F4C8(&droid->base.pose);
                }
                droid->base.pose.velocity.x = droid->base.pose.velocity.x * droid->wanderSpeed;
                droid->base.pose.velocity.y = droid->base.pose.velocity.y * droid->wanderSpeed;
                droid->base.pose.velocity.z = droid->base.pose.velocity.z * droid->wanderSpeed;
                droid->base.pose.position.x = droid->base.pose.velocity.x * dt + droid->base.pose.position.x;
                droid->base.pose.position.y = droid->base.pose.velocity.y * dt + droid->base.pose.position.y;
                droid->base.pose.position.z = droid->base.pose.velocity.z * dt + droid->base.pose.position.z;
            }
LABEL_12:
            probeDroid_TickHoverPulse_4A4CC9(droid, dt);
            return;
        case 2u:
        case 3u:
            xa = droid->deathSpinRate * dt * 5.0f;
            math_QuatFromUnitAxisAngle_568CE0(&v8, &droid->deathSpinAxis, xa);
            math_QuatRotateVector_568D90(&v8, &droid->base.pose.axisX, &droid->base.pose.axisX);
            math_QuatRotateVector_568D90(&v8, &droid->base.pose.axisY, &droid->base.pose.axisY);
            if ( droid->state == 3 )
            {
                droid->base.pose.velocity.y = (float)((double)1.2f * dt + droid->base.pose.velocity.y);
                droid->hoverRestInterval = droid->hoverRestInterval - dt;
                if ( !(droid->hoverRestInterval > 0.0f) )
                {
                    droid->explosionVariant = 1;
                    goto LABEL_19;
                }
            }
            else
            {
                droid->base.pose.velocity.y = (float)((double)2.2f * dt + droid->base.pose.velocity.y);
            }
            droid->base.pose.position.y = droid->base.pose.velocity.y * dt + droid->base.pose.position.y;
            droid->base.pose.position.x = droid->base.pose.velocity.x * dt + droid->base.pose.position.x;
            droid->base.pose.position.z = droid->base.pose.velocity.z * dt + droid->base.pose.position.z;
            if ( aiMovement_SweepShoveFirstCraft_40AA5C(droid->aiVars, dt, 10) == 1 )
            {
LABEL_19:
                droid->state = 4;
                if ( droid->shadow )
                {
                    gsys_free_584960(droid->shadow);
                    droid->shadow = 0;
                }
                return;
            }
            HeightAndNormal_4C8BA0 = world_QueryHeightAndNormal_4C8BA0(
                                         droid->base.pose.position.x,
                                         droid->base.pose.position.z,
                                         &camera_QueryHeightAndNormalContext_7064A4,
                                         0);
            degrees = (float)HeightAndNormal_4C8BA0;
            if ( !(HeightAndNormal_4C8BA0 >= droid->base.pose.position.y) )
            {
                droid->explosionVariant = 2;
                droid->base.pose.position.y = degrees;
                droid->state = (uint16_t)((world_IsWaterAt_4CA7E6(droid->base.pose.position.x, droid->base.pose.position.z) != 0) + 4);
                if ( droid->shadow )
                {
                    gsys_free_584960(droid->shadow);
                    droid->shadow = 0;
                }
            }
            return;
        default:
            return;
    }
}

void __cdecl probeDroid_TickHoverPulse_4A4CC9(struct probeDroid_state *droid, float dt)
{
    (void)dt;

    if ( !(droid->hoverPulseAccel > 0.0f) )
    {
        droid->hoverPulse = droid->hoverPulse * 0.89999998f;
        if ( !(droid->hoverPulse >= 0.050000001f) )
        {
            droid->hoverPulseAccel = 0.050000001f;
            droid->hoverPulseDamping = 1.1f;
        }
    }
    else
    {
        if ( droid->hoverPulse > 0.5f )
        {
            droid->hoverPulseDamping = droid->hoverPulseDamping * 0.98000002f;
            if ( !(droid->hoverPulseDamping >= 1.0f) )
                droid->hoverPulseDamping = 1.0f;
        }
        droid->hoverPulseAccel = droid->hoverPulseAccel * droid->hoverPulseDamping;
        droid->hoverPulse = 1.0f * droid->hoverPulseAccel;
        if ( (!(droid->hoverPulseDamping < 1.0f) && !(droid->hoverPulseDamping > 1.0f)) || droid->hoverPulse >= 1.0f )
            droid->hoverPulseAccel = 0.0f;
    }
}
