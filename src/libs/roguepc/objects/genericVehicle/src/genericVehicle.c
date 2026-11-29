/**
 * @file genericVehicle.c
 * @brief Faithful 1:1 port of GenericVehicle.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\GenericVehicle.c) -- the
 *        AI-driven generic NPC ground vehicle: a spline follower with a small
 *        state machine, per-type looping engine audio, hit / death sounds, a
 *        sinusoidal wobble and per-type death FX.
 *
 * Register-pinned FPU sequences from the decompiler export are reproduced as the
 * equivalent scalar float arithmetic; per-use void* payload typing follows the
 * landed entity-lib convention (sub-event = (char*)data+24, faction = (int*)data,
 * HIT payload = (uint16_t*)data). state*-as-matrix casts are preserved.
 */

#include "internal/genericVehicle_internal.h"

/*----- (0049C5F0) --------------------------------------------------------*/
int __cdecl genericVehicle_HandleMessage_49C5F0(struct message_object *self, uint16_t eventType, void *data)
{
    int TierParam_40108C;                        // eax
    float sx;                                    // [esp+0h] [ebp-4Ch]
    float sy;                                    // [esp+4h] [ebp-48h]
    float sz;                                    // [esp+8h] [ebp-44h]
    struct worldObjects_game_event *deathFx;     // [esp+8h] [ebp-44h]
    struct genv_def *sxb;                        // [esp+0h] [ebp-4Ch]
    char v33;                                    // [esp+Ch] [ebp-40h]
    int stateMachine;                            // [esp+10h] [ebp-3Ch]
    int v35;                                     // [esp+18h] [ebp-34h]
    int v36;                                     // [esp+1Ch] [ebp-30h]
    float dt;                                    // [esp+34h] [ebp-18h]
    struct aiSys_SplineDef *spline;              // [esp+38h] [ebp-14h]
    char *name;                                  // [esp+3Ch] [ebp-10h]
    struct genv_object_vars *genv;               // [esp+48h] [ebp-4h]

    genv = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_GENV_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FE0C4, GENERIC_VEHICLE_C_5FE08C, 468);
            genv->def = data;
            genv->base.inst = object_LookupAndAllocInstance_4706D7(genv->def->base.header.objCfg.instanceName);
            if ( !genv->base.inst )
                _assert(GENV_INST_NEQ_NULL_5FE12C, GENERIC_VEHICLE_C_5FE0F4, 474);
            genv->typeIdx = genv->def->typeIdx;
            genv->base.pose.position.x = genv->def->base.header.spawnPosition.x;
            genv->base.pose.position.y = genv->def->base.header.spawnPosition.y;
            genv->base.pose.position.z = genv->def->base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &genv->base.pose,
                genv->def->base.header.spawnEulerXYZ.x,
                genv->def->base.header.spawnEulerXYZ.y,
                genv->def->base.header.spawnEulerXYZ.z);
            genv->base.pose.velocity.z = 0.0f;
            genv->base.pose.velocity.y = 0.0f;
            genv->base.pose.velocity.x = 0.0f;
            genv->scale = 1.0f * genv->def->base.header.scaleXYZ.x;
            sz = 1.0f * genv->def->base.header.scaleXYZ.z;
            sy = 1.0f * genv->def->base.header.scaleXYZ.y;
            sx = 1.0f * genv->def->base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&genv->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&genv->base.inst->part0.matrix, genv->def->base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&genv->base.inst->part0.matrix, genv->def->base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&genv->base.inst->part0.matrix, genv->def->base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &genv->base.inst->part0.matrix,
                genv->base.pose.position.x,
                genv->base.pose.position.y,
                genv->base.pose.position.z);
            genv->scaledBoundRadius = genv->base.inst->header.modelData->boundingRadius * genv->scale;
            self->positionPtr = &genv->base.pose.position;
            self->target = genv->base.inst;
            genv->despawnCounter = 0;
            v36 = rand() & 0x7F;
            genv->wobblePhase = ((float)v36 - 64.0f) / 64.064064f;
            genv->wobbleRate = 1.0f;
            genv->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            if ( genv->def->behaviorClass == 1 )
                v35 = 23;
            else
                v35 = 22 - (genv->def->behaviorClass != 0);
            genv->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v35], self);
            genv->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                message_GroupIds_7071A0[genv->def->behaviorClass != 1 ? 9 : 7], self);
            if ( genv->def->hasFourthButton )
                genv->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[13 - (genv->def->behaviorClass != 1)], self);
            else
                genv->ctrlMsgIds[3] = (uint16_t)-1;
            aiSys_AttachToCraft_40AC10(&genv->aiHandle, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))genericVehicle_OnInit_49D057, 0);
            genv->audioEnabled = 0;
            name = (char *)genv->def + genv->def->splineByteOffset;
            if ( *name != '-' )
            {
                spline = l3d_FindBoxByName_4CBA48(name);
                if ( !spline )
                    _assert(SPLINE_NEQ_NULL_5FE178, GENERIC_VEHICLE_C_5FE140, 525);
                aiMovement_BeginSplineFollow_403C70(
                    genv->aiHandle,
                    spline,
                    genv->movespeed,
                    genv->def->followParams.aiSplineParam_c,
                    genv->def->followParams.aiSplineParam_a,
                    genv->def->followParams.aiSplineParam_b,
                    0.0f);
                switch ( genv->typeIdx )
                {
                    case 0:
                    case 1:
                    case 3:
                    case 4:
                        aiMovement_SetClearModeFlags_4066DC(genv->aiHandle, 20, 0);
                        aiMovement_SetSplineFollowField64_406883(genv->aiHandle, genv->def->weaponLoadout);
                        break;
                    default:
                        break;
                }
                genericVehicle_StartEngineSound_49D2D1(genv);
            }
            if ( genv_shadow_defs_5FE000[genv->typeIdx].fadeHeight == 0.0f )
            {
                genv->shadow = 0;
            }
            else
            {
                float dimY = genv_shadow_defs_5FE000[genv->typeIdx].dimY * genv->scale;
                float dimX = genv_shadow_defs_5FE000[genv->typeIdx].dimX * genv->scale;
                genv->shadow = shadows_AllocState_48785B(
                    dimX, dimY, genv_shadow_defs_5FE000[genv->typeIdx].textureClass);
                genv->shadow->fadeHeight = genv_shadow_defs_5FE000[genv->typeIdx].fadeHeight;
                genv->shadow->axialOffset = genv_shadow_defs_5FE000[genv->typeIdx].axialOffset * genv->scale;
                genv->shadow->lightSlant = genv_shadow_defs_5FE000[genv->typeIdx].lightSlant;
                genv->shadow->alphaScale = genv_shadow_defs_5FE000[genv->typeIdx].alphaScale;
            }
            return 1;
        case MSG_EVENT_DESTROY:
            genericVehicle_StopEngineSound_49D404(genv);
            if ( genv->shadow )
                gsys_free_584960(genv->shadow);
            deathFx = &genv->def->base.deathFx;
            sxb = genv->def;
            TierParam_40108C = ai_GetTierParam_40108C(genv->aiHandle);
            ai_ReleaseLevelObjectSlot_401718(genv->aiHandle, TierParam_40108C <= 0, &sxb->base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&genv->aiHandle);
            object_DisposeInstance_4710E0(&genv->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(const float *)data;
            stateMachine = genv->stateMachine;
            if ( !genv->stateMachine )
            {
                genv->stateMachine = 1;
                goto LABEL_29;
            }
            if ( stateMachine == 1 )
            {
LABEL_29:
                l3d_RaycastSplineNodeList_4CC520(
                    &genv->base.pose.position.x,
                    dt,
                    genv->def->base.header.objCfg.eventTriggerNodes);
                aiMovement_TickByState_404198(genv->aiHandle, dt);
                math_BuildMatrix4x3FromPose_46F260(&genv->base.inst->part0.matrix, &genv->base.pose, genv->scale);
                genericVehicle_TickBob_49D42E(genv, dt);
                goto LABEL_31;
            }
            if ( stateMachine == 2 )
            {
                genericVehicle_SpawnDeathExplosion_49D510(genv);
                genericVehicle_PlayDeathSound_49D0E9(genv);
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
LABEL_31:
            if ( genv->def->splineEndCheckEnabled && !l3d_IsActiveCameraInRangeOf_4CC03B(&genv->base.pose.position) )
            {
                if ( ++genv->despawnCounter > 20 )
                {
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            else
            {
                genv->despawnCounter = 0;
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(genv->aiHandle);
            return 1;
        case MSG_EVENT_RENDER:
            if ( genv->audioEnabled )
                snd_Update3DSource_58A620(
                    &genv->audioState,
                    &genv->base.pose.position,
                    &genv->base.pose.velocity,
                    genv->audioPriority);
            object_QueueIfVisible_4715B2(
                *(struct hal_scene_view **)data,
                &genv->base.inst->header,
                &genv->base.pose.position,
                genv->scaledBoundRadius);
            if ( genv->shadow )
                shadows_TickAndProject_487B58(
                    (struct hal_scene_node **)((void **)data)[2],
                    *(struct hal_scene_view **)data,
                    &genv->base.pose,
                    genv->shadow);
            return 1;
        case MSG_EVENT_HIT:
            if ( ai_GetTierParam_40108C(genv->aiHandle) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(data);
                genericVehicle_PlayHitSound_49D1DD(genv);
                if ( ai_SubtractTierParam_4010BD(genv->aiHandle, *((uint16_t *)data + 3)) <= 0 )
                {
                    genv->stateMachine = 2;
                    message_RemoveFromGroup_46D679(genv->ctrlMsgIds[0], self);
                    if ( genv->ctrlMsgIds[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(genv->ctrlMsgIds[3], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        genv->def->base.deathFx.flagId,
                        genv->def->base.deathFx.flagValue,
                        genv->def->base.deathFx.counterAId,
                        genv->def->base.deathFx.counterADelta,
                        genv->def->base.deathFx.counterBId,
                        genv->def->base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(genv->aiHandle);
                    ai_MarkMessageUntargetable_402644(self);
                    genericVehicle_StopEngineSound_49D404(genv);
                }
            }
            if ( *(uint16_t *)data != 0xFFFF )
                message_DestroyObject_46E051(*(uint16_t *)data);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_COMMAND:
            v33 = *((char *)data + 24);
            if ( v33 == 1 )
            {
                /* Gate operands are BYTES at payload +9 / +10 / +8 (the packed
                 * bytes of the sender's `v7` dword at +8), not dword slots.
                 * Verified in the EXE: every call site of 0x40667C loads them
                 * with `mov r8,[reg+8/9/0Ah]`. */
                aiMovement_RequestPathSwitch_40667C(
                    genv->aiHandle,
                    *(const float *)data,
                    *((char *)data + 9),
                    *((char *)data + 10),
                    *((char *)data + 8),
                    *((int *)data + 1));
            }
            else if ( v33 == 5 )
            {
                aiMovement_RequestSpeedChange_406749(
                    genv->aiHandle,
                    *((float *)data + 1),
                    *((float *)data + 2),
                    *((float *)data + 3),
                    /* isMultiplier is a BYTE at payload +0x10, not dword slot 16
                     * (= +0x40, past the record). 0x49CEC6 `mov dl,[ecx+10h]`. */
                    *((char *)data + 16));
            }
            else if ( v33 == 8 && ai_GetTierParam_40108C(genv->aiHandle) > 0 )
            {
                message_RemoveFromGroup_46D679(genv->ctrlMsgIds[1], self);
                genv->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                message_RemoveFromGroup_46D679(genv->ctrlMsgIds[2], self);
                genv->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                if ( genv->ctrlMsgIds[3] != 0xFFFF )
                {
                    message_RemoveFromGroup_46D679(genv->ctrlMsgIds[3], self);
                    if ( genv->def->hasFourthButton )
                        genv->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                            message_GroupIds_7071A0[13 - (*(int *)data != 1)], self);
                }
                ai_SetFaction_401954(genv->aiHandle, *(int *)data);
            }
            return 1;
        default:
            return 1;
    }
}

/*----- (0049D057) --------------------------------------------------------*/
void __cdecl genericVehicle_OnInit_49D057(struct message_object *self)
{
    struct genv_object_vars *vars;               // [esp+0h] [ebp-4h]

    vars = self->vars;
    vars->stateMachine = 0;
    vars->movespeed = vars->def->followParams.moveSpeed;
    if ( vars->movespeed <= 0.0f )
        _assert(GENV_MOVESPEED_GT_ZERO_5FE1C0, GENERIC_VEHICLE_C_5FE188, 147);
    ai_LoadOrCacheTierParam_401000(vars->aiHandle, &vars->def->base.hitPoints, &vars->def->base.header);
    ai_SetFaction_401954(vars->aiHandle, vars->def->behaviorClass);
}

/*----- (0049D0E9) --------------------------------------------------------*/
void __cdecl genericVehicle_PlayDeathSound_49D0E9(struct genv_object_vars *genv)
{
    switch ( genv->typeIdx )
    {
        case 0:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                20.0f, 0.80000001f, 0, 33, 0x7Fu, 0x50u);
            break;
        case 1:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                24.0f, 0.80000001f, 0, 35, 0x7Fu, 0x50u);
            break;
        case 2:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                24.0f, 0.80000001f, 0, 34, 0x7Fu, 0x50u);
            break;
        case 3:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                24.0f, 0.80000001f, 0, 33, 0x7Fu, 0x50u);
            break;
        case 4:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                24.0f, 0.80000001f, 0, 36, 0x7Fu, 0x50u);
            break;
        default:
            return;
    }
}

/*----- (0049D1DD) --------------------------------------------------------*/
void __cdecl genericVehicle_PlayHitSound_49D1DD(struct genv_object_vars *genv)
{
    switch ( genv->typeIdx )
    {
        case 0:
        case 2:
        case 4:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                24.0f, 0.5f, 0, 42, 0x6Eu, 0x50u);
            break;
        case 1:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                24.0f, 0.5f, 0, 42, 0x7Du, 0x50u);
            break;
        case 3:
            snd_PlayOneShot3D_58A6E3(
                0, &genv->base.pose.position, &genv->base.pose.velocity,
                12.0f, 0.5f, 0, 42, 0x6Eu, 0x50u);
            break;
        default:
            return;
    }
}

/*----- (0049D2D1) --------------------------------------------------------*/
void __cdecl genericVehicle_StartEngineSound_49D2D1(struct genv_object_vars *genv)
{
    switch ( genv->typeIdx )
    {
        case 0:
            genv->audioEnabled = 1;
            genv->audioPriority = 120;
            snd_StartLoopSource3D_58AD55(
                &genv->audioState, &genv->base.pose.position, &genv->base.pose.velocity,
                9.0f, 0.60000002f, 15, 82, 1u, 0x78u, 0);
            break;
        case 1:
            genv->audioEnabled = 1;
            genv->audioPriority = 125;
            snd_StartLoopSource3D_58AD55(
                &genv->audioState, &genv->base.pose.position, &genv->base.pose.velocity,
                18.0f, 0.80000001f, 15, 61, 1u, 0x7Du, 0);
            break;
        case 2:
            genv->audioEnabled = 1;
            genv->audioPriority = 120;
            snd_StartLoopSource3D_58AD55(
                &genv->audioState, &genv->base.pose.position, &genv->base.pose.velocity,
                15.0f, 0.60000002f, 15, 107, 1u, 0x78u, 0);
            break;
        case 3:
            genv->audioEnabled = 1;
            genv->audioPriority = 124;
            snd_StartLoopSource3D_58AD55(
                &genv->audioState, &genv->base.pose.position, &genv->base.pose.velocity,
                15.0f, 0.60000002f, 15, 108, 1u, 0x7Cu, 0);
            break;
        default:
            return;
    }
}

/*----- (0049D404) --------------------------------------------------------*/
void __cdecl genericVehicle_StopEngineSound_49D404(struct genv_object_vars *genv)
{
    if ( genv->audioEnabled == 1 )
    {
        genv->audioEnabled = 0;
        snd_StopSource_58ADA8(&genv->audioState);
    }
}

/*----- (0049D42E) --------------------------------------------------------*/
void __cdecl genericVehicle_TickBob_49D42E(struct genv_object_vars *genv, float dt)
{
    math_vec3 worldOffset;                       // [esp+8h] [ebp-48h] BYREF
    math_matrix4x3 rotOnly;                      // [esp+14h] [ebp-3Ch] BYREF
    math_vec3 localOffset;                       // [esp+44h] [ebp-Ch] BYREF

    genv->wobblePhase = dt * genv->wobbleRate + genv->wobblePhase;
    if ( genv->wobblePhase > 1.0f )
        genv->wobblePhase = genv->wobblePhase - 2.0f;
    math_BuildMatrix4x3FromPose_46F260(&rotOnly, &genv->base.pose, 1.0f);
    memset(&rotOnly.m[9], 0, 12);
    localOffset.z = 0.0f;
    localOffset.x = 0.0f;
    localOffset.y = (float)(sin((double)genv->wobblePhase * (double)3.1415927f) * genv->def->wobbleAmplitude * 0.25);
    math_TransformPoint_568950(&rotOnly, &localOffset, &worldOffset);
    genv->base.pose.position.x = genv->base.pose.position.x + worldOffset.x;
    genv->base.pose.position.y = genv->base.pose.position.y + worldOffset.y;
    genv->base.pose.position.z = genv->base.pose.position.z + worldOffset.z;
}

/*----- (0049D510) --------------------------------------------------------*/
void __cdecl genericVehicle_SpawnDeathExplosion_49D510(struct genv_object_vars *genv)
{
    float scale;                                 // [esp+0h] [ebp-B0h]
    float scalea;                                // [esp+0h] [ebp-B0h]
    float scale_4;                               // [esp+4h] [ebp-ACh]
    float scale_4a;                              // [esp+4h] [ebp-ACh]
    float X;                                     // [esp+8h] [ebp-A8h]
    float Xa;                                    // [esp+8h] [ebp-A8h]
    float X_4;                                   // [esp+Ch] [ebp-A4h]
    float X_4a;                                  // [esp+Ch] [ebp-A4h]
    float X_4b;                                  // [esp+Ch] [ebp-A4h]
    float v10;                                   // [esp+10h] [ebp-A0h]
    int v11;                                     // [esp+14h] [ebp-9Ch]
    float v12;                                   // [esp+18h] [ebp-98h]
    int v13;                                     // [esp+1Ch] [ebp-94h]
    float v14;                                   // [esp+20h] [ebp-90h]
    int v15;                                     // [esp+24h] [ebp-8Ch]
    float v16;                                   // [esp+28h] [ebp-88h]
    int v17;                                     // [esp+2Ch] [ebp-84h]
    float v18;                                   // [esp+30h] [ebp-80h]
    int v19;                                     // [esp+34h] [ebp-7Ch]
    float v20;                                   // [esp+38h] [ebp-78h]
    int v21;                                     // [esp+3Ch] [ebp-74h]
    math_vec3 outScaled;                         // [esp+44h] [ebp-6Ch] BYREF
    math_vec3 outUnitDir;                        // [esp+50h] [ebp-60h] BYREF
    int v24;                                     // [esp+5Ch] [ebp-54h]
    int i;                                       // [esp+60h] [ebp-50h]
    math_vec3 dst;                               // [esp+64h] [ebp-4Ch] BYREF
    math_matrix4x3 xform;                        // [esp+70h] [ebp-40h] BYREF
    float alpha;                                 // [esp+A0h] [ebp-10h]
    math_vec3 outExtents;                        // [esp+A4h] [ebp-Ch] BYREF

    alpha = genv->base.inst->header.modelData->alpha;
    (void)alpha;
    sfxJens_GetTargetBoundsAtMessage_4842B8(genv->aiHandle->craftMsgId, &outExtents, 0);
    raytest_GetWorldBoundingCenter_466142(genv->base.inst, &dst);
    switch ( genv->typeIdx )
    {
        case 0:
            weapons_SpawnDeathLight_4C3C64(&genv->base.pose.position);
            X_4 = genv->scaledBoundRadius * 1.2f;
            explosions_SpawnFireBurstSized_4C300B(&genv->base.pose.position, X_4);
            v24 = rand() % 3 + 5;
            for ( i = 0; i < v24; ++i )
            {
                scale = genv->scaledBoundRadius / 4.0f;
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, scale, 70, 0, 0);
                outScaled.x = outScaled.x + genv->base.pose.position.x;
                outScaled.y = outScaled.y + genv->base.pose.position.y;
                outScaled.z = outScaled.z + genv->base.pose.position.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.0f, 2.0f);
                v21 = rand() & 0x7F;
                v20 = (float)(fabs((v21 - 64.0) / 320.0) + 0.2000000029802322);
                v19 = rand() & 0x7F;
                v18 = (float)(fabs((v19 - 64.0) / 213.33333f) + 0.6000000238418579);
                v17 = rand() & 0x7F;
                v16 = (float)(fabs((v17 - 64.0) / 12.8f) + 12.0);
                sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v16, v18, v20);
            }
            X = 1.5f * genv->scale;
            scale_4 = 1.0f * genv->scale;
            shadows_SpawnStaticDecal_488456(&genv->base.pose, scale_4, X, 0xCu);
            break;
        case 1:
            *(math_vec3 *)&xform.m[6] = genv->base.pose.axisY;
            *(math_vec3 *)&xform.m[3] = genv->base.pose.axisX;
            *(math_vec3 *)&xform.m[9] = outExtents;
            xform.m[0] = dst.x;
            xform.m[1] = dst.y;
            xform.m[2] = dst.z;
            sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &xform, 0, 0.80000001f, 1.2f, 0.60000002f);
            X_4a = genv->scaledBoundRadius * 5.0f;
            explosions_SpawnFireBurstSized_4C300B(&genv->base.pose.position, X_4a);
            weapons_SpawnDeathLight_4C3C64(&genv->base.pose.position);
            for ( i = 0; i < 15; ++i )
            {
                scalea = genv->scaledBoundRadius / 4.0f;
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, scalea, 50, 0, 0);
                outScaled.x = outScaled.x + genv->base.pose.position.x;
                outScaled.y = outScaled.y + genv->base.pose.position.y;
                outScaled.z = outScaled.z + genv->base.pose.position.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.5f, 4.0f);
                v15 = rand() & 0x7F;
                v14 = (float)(fabs((v15 - 64.0) / 320.0) + 0.2000000029802322);
                v13 = rand() & 0x7F;
                v12 = (float)(fabs((v13 - 64.0) / 25.6f) + 2.5);
                v11 = rand() & 0x7F;
                v10 = (float)(fabs((v11 - 64.0) / 12.8f) + 12.0);
                sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v10, v12, v14);
            }
            Xa = 10.0f * genv->scale;
            scale_4a = 6.0f * genv->scale;
            shadows_SpawnStaticDecal_488456(&genv->base.pose, scale_4a, Xa, 0xCu);
            break;
        case 2:
        case 3:
        case 4:
            X_4b = genv->scaledBoundRadius * 3.0f;
            explosions_SpawnFireBurstSized_4C300B(&genv->base.pose.position, X_4b);
            break;
        default:
            return;
    }
}
