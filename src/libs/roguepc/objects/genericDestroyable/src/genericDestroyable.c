/**
 * @file genericDestroyable.c
 * @brief Faithful 1:1 port of GenericDestroyable.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\GenericDestroyable.c) -- the
 *        generic destroyable-prop level entity (buildings, fuel tanks) with a
 *        per-craft HP slot, hit / death FX, cutscene pre-destroy handling and a
 *        destroyed-variant model swap.
 *
 * x87 sequences keep the binary's precision: products and quotients that
 * stay on the FPU stack are evaluated in double and rounded once on store,
 * float constants used in double expressions are written as (double)Nf, and
 * NaN-sensitive branches use the !(a > b) / !(a >= b) forms of the binary's
 * fcomp + test ah masks. Byte/word lvalue writes use the LOBYTE/HIBYTE shims.
 */

#include "internal/genericDestroyable_internal.h"

/*----- (0049B430) --------------------------------------------------------*/
int __cdecl genericDestroyable_HandleMessage_49B430(struct message_object *self, uint16_t eventType, void *data)
{
    uint16_t v3;                                 // dx
    uint16_t v4;                                 // ax
    uint16_t flagWord;                           // dx
    uint32_t v6;                                 // cx
    uint16_t v7;                                 // cx
    int senderTargetMsgId;                       // esi
    double v12;                                  // st7
    float baseSize;                              // [esp+0h] [ebp-10Ch]
    float X;                                     // [esp+8h] [ebp-104h]
    float v15;                                   // [esp+18h] [ebp-F4h]
    int v16;                                     // [esp+1Ch] [ebp-F0h]
    float spawnRate;                             // [esp+20h] [ebp-ECh]
    float v18;                                   // [esp+24h] [ebp-E8h]
    int v19;                                     // [esp+28h] [ebp-E4h]
    float v20;                                   // [esp+2Ch] [ebp-E0h]
    int v21;                                     // [esp+30h] [ebp-DCh]
    float v22;                                   // [esp+34h] [ebp-D8h]
    int v23;                                     // [esp+38h] [ebp-D4h]
    float v24;                                   // [esp+3Ch] [ebp-D0h]
    float v25;                                   // [esp+40h] [ebp-CCh]
    int v26;                                     // [esp+44h] [ebp-C8h]
    float v27;                                   // [esp+48h] [ebp-C4h]
    int v28;                                     // [esp+4Ch] [ebp-C0h]
    float v29;                                   // [esp+50h] [ebp-BCh]
    int v30;                                     // [esp+54h] [ebp-B8h]
    float v31;                                   // [esp+58h] [ebp-B4h]
    int v32;                                     // [esp+5Ch] [ebp-B0h]
    int v33;                                     // [esp+64h] [ebp-A8h]
    math_pose dst;                               // [esp+74h] [ebp-98h] BYREF
    int debrisChunkCount;                        // [esp+A4h] [ebp-68h]
    int i;                                       // [esp+A8h] [ebp-64h]
    math_vec3 worldX;                            // [esp+ACh] [ebp-60h] BYREF
    float v38;                                   // [esp+B8h] [ebp-54h]
    float v39;                                   // [esp+BCh] [ebp-50h]
    float v40;                                   // [esp+C0h] [ebp-4Ch]
    float lifetime;                              // [esp+C4h] [ebp-48h]
    int v42 = 0;                                 // [esp+C8h] [ebp-44h]
    math_vec3 outUnitDir;                        // [esp+CCh] [ebp-40h] BYREF
    math_vec3 origin;                            // [esp+D8h] [ebp-34h] BYREF
    math_vec3 outScaled;                         // [esp+E4h] [ebp-28h] BYREF
    int *hp;                                     // [esp+F0h] [ebp-1Ch]
    struct damage_event *event;                  // [esp+F4h] [ebp-18h]
    struct hal_scene_view *view;                 // [esp+F8h] [ebp-14h]
    struct gdest_def *def;                       // [esp+FCh] [ebp-10h]
    int8_t cutsceneAlreadyDestroyed;             // [esp+100h] [ebp-Ch]
    float z;                                     // [esp+104h] [ebp-8h]
    struct gdest_state *state;                   // [esp+108h] [ebp-4h]

    state = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            def = data;
            self->positionPtr = &state->base.pose.position;
            state->def = def;
            state->base.pose.position.x = def->base.header.spawnPosition.x;
            state->base.pose.position.y = def->base.header.spawnPosition.y;
            state->base.pose.position.z = def->base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &state->base.pose,
                def->base.header.spawnEulerXYZ.x,
                def->base.header.spawnEulerXYZ.y,
                def->base.header.spawnEulerXYZ.z);
            state->base.pose.velocity.z = 0.0f;
            state->base.pose.velocity.y = 0.0f;
            state->base.pose.velocity.x = 0.0f;
            state->watchdogCounter = 0;
            state->selfDestroyedFlag = 0;
            state->base.inst = object_LookupAndAllocInstance_4706D7(def->base.header.objCfg.instanceName);
            if ( !state->base.inst )
                _assert(GENERIC_INST_NEQ_NULL_5FDF60, GENERIC_DESTROYABLE_C_5FDF24, 156);
            if ( state->def->base.header.scaleXYZ.x >= state->def->base.header.scaleXYZ.y )
            {
                if ( state->def->base.header.scaleXYZ.x >= state->def->base.header.scaleXYZ.z )
                {
                    z = state->def->base.header.scaleXYZ.x;
                }
                else
                {
                    flagWord = state->base.inst->header.flagWord;
                    HIBYTE(flagWord) |= 8u;
                    state->base.inst->header.flagWord = flagWord;
                    z = state->def->base.header.scaleXYZ.z;
                }
            }
            else if ( state->def->base.header.scaleXYZ.z >= state->def->base.header.scaleXYZ.y )
            {
                v4 = state->base.inst->header.flagWord;
                HIBYTE(v4) |= 8u;
                state->base.inst->header.flagWord = v4;
                z = state->def->base.header.scaleXYZ.z;
            }
            else
            {
                v3 = state->base.inst->header.flagWord;
                HIBYTE(v3) |= 4u;
                state->base.inst->header.flagWord = v3;
                z = state->def->base.header.scaleXYZ.y;
            }
            state->scaledBoundRadius = state->base.inst->header.modelData->boundingRadius * z;
            if ( game_CutsceneActive_7041CF )
                cutsceneAlreadyDestroyed = cutscene_RemapHiTextureToDst_42EDB4(
                    def->base.header.objCfg.instanceName,
                    0,
                    &def->base.header.spawnPosition,
                    (char)state->def->destroyedPropTypeCode);
            else
                cutsceneAlreadyDestroyed = ((int *)&state->def->base.hitPoints)[game_DifficultyIndex_705508] <= 0;
            if ( cutsceneAlreadyDestroyed )
            {
                genericDestroyable_SwapToDestroyedPropModel_49C399(self, state);
            }
            else
            {
                math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(
                    &state->base.inst->part0.matrix,
                    &state->base.pose,
                    &def->base.header.scaleXYZ);
                state->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[def->allegiance != 1 ? 8 : 6], self);
                if ( def->useAltHitGroup )
                {
                    state->ctrlMsgIds[1] = (uint16_t)-1;
                    v6 = self->flagWord;
                    HIBYTE(v6) |= 1u;
                    self->flagWord = (uint16_t)v6;
                }
                else
                {
                    if ( def->allegiance == 1 )
                        v33 = 19;
                    else
                        v33 = (def->allegiance != 0) + 20;
                    state->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v33], self);
                }
                if ( def->participatesInRenderGroup )
                    state->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                        message_GroupIds_7071A0[13 - (def->allegiance != 1)], self);
                else
                    state->ctrlMsgIds[3] = (uint16_t)-1;
                state->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
                self->target = state->base.inst;
                v7 = state->base.inst->header.flagWord;
                LOBYTE(v7) = (uint8_t)(v7 | 0x20);
                state->base.inst->header.flagWord = v7;
            }
            sfxHolger_BindCraftGlows_4815A1(&state->glowAnim, state->base.inst);
            state->visibleLastFrame = 1;
            return 1;
        case MSG_EVENT_DESTROY:
            state->def->base.header.spawnedMsgId = (uint16_t)-1;
            if ( !state->selfDestroyedFlag )
                l3d_InsertObjectIntoGrid_4CA9D0(state->def, &state->def->base.header.spawnPosition);
            sfxHolger_FreeGlowAnchor_481B7B(&state->glowAnim);
            if ( state->base.inst )
                object_DisposeInstance_4710E0(&state->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            if ( l3d_IsActiveCameraInRangeOf_4CC03B(&state->base.pose.position) )
            {
                state->watchdogCounter = 0;
            }
            else if ( ++state->watchdogCounter > 0x14u )
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            if ( state->visibleLastFrame && state->glowAnim.typeAndFlags != 255 )
                sfxHolger_TickGlowAnchor_481C4E(&state->glowAnim, state->base.inst, *(float *)data);
            return 1;
        case MSG_EVENT_RENDER:
            view = data;
            state->visibleLastFrame = (uint8_t)object_QueueIfVisible_4715B2(
                *(struct hal_scene_view **)data,
                &state->base.inst->header,
                &state->base.pose.position,
                state->scaledBoundRadius);
            if ( state->visibleLastFrame && state->glowAnim.typeAndFlags != 255 )
                sfxHolger_RenderGlowAnchor_481D18(&state->glowAnim, &state->base.inst->header, (struct game_mission_render_payload *)view);
            return 1;
        case MSG_EVENT_HIT:
            event = data;
            hp = (int *)&state->def->base.hitPoints;
            if ( hp[game_DifficultyIndex_705508] <= 0 )
                goto LABEL_99;
            if ( !state->def->suppressDamageWhenTargeted
              || (senderTargetMsgId = event->senderTargetMsgId,
                  senderTargetMsgId != world_GetPlayerCraftMsgId_4D9D7D(0)) )
            {
                hp[game_DifficultyIndex_705508] -= event->damageAmount;
            }
            if ( event->impactOrigin )
            {
                LOBYTE(v42) = 0;
                if ( game_CutsceneActive_7041CF )
                {
                    origin = event->impactOrigin->position;
                }
                else if ( mission_PauseFlag_704D28 )
                {
                    origin = event->impactOrigin->position;
                }
                else
                {
                    sfxJens_OffsetHitPointAlongNormal_485543(&event->impactOrigin->position.x, 0, &origin, 0.2f);
                }
                switch ( event->weaponClass )
                {
                    case 8:
                    case 9:
                        break;
                    case 0xA:
                    case 0xB:
                    case 0xD:
                    case 0xE:
                        explosions_SpawnFireBurstSized_4C300B(&origin, 0.60000002f);
                        LOBYTE(v42) = 1;
                        break;
                    case 0xC:
                        sfxJens_SpawnIonImpact_4844CE(&origin, (int16_t)-1, 0.40000001f, 0);
                        break;
                    default:
                        explosions_SpawnFireBurstSized_4C300B(&origin, 0.2f);
                        sfxJens_SpawnSplashGlowEmitter_48373C(&origin, 0.050000001f, 0.2f);
                        LOBYTE(v42) = 1;
                        break;
                }
                if ( v42 && rand() % 100 < 5 )
                {
                    sfxJens_BuildCameraAlignedRandomVec_484BE7(0, &outUnitDir, 0.0f, 20, 5, 1);
                    sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, -0.69999999f, -1.5f);
                    v32 = rand() & 0x7F;
                    v31 = (float)(fabs((v32 - 64.0) / 320.0) + 0.2000000029802322);
                    v30 = rand() & 0x7F;
                    v29 = (float)(fabs((v30 - 64.0) / 128.0) + 0.6000000238418579);
                    v28 = rand() & 0x7F;
                    v27 = (float)(fabs((v28 - 64.0) / (double)12.8f) + 12.0);
                    sfxImpact_SpawnDebrisChunk_47F124(&origin, &outUnitDir, v27, v29, v31);
                }
            }
            genericDestroyable_PlayImpactSfx_49C36E(&state->base.pose, 0xCu);
            if ( hp[game_DifficultyIndex_705508] > 0 )
                goto LABEL_99;
            lifetime = (float)sqrt(state->base.inst->header.modelData->boundingRadiusSquared);
            raytest_GetWorldBoundingCenter_466142(state->base.inst, &worldX);
            explosions_SpawnFireBurstSized_4C300B(&worldX, lifetime);
            if ( event->impactOrigin )
                lifetime = event->impactOrigin->targetVolume;
            else
                lifetime = 1.0f;
            if ( lifetime > 3.0f )
            {
                memcpy(&dst, state, 0x30u);
                sfxJens_GetTargetBoundsAtMessage_4842B8(self->Id, &dst.velocity, 0);
                sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SPHERE_FIRE, &dst, 0, 0.80000001f, 1.0f, 0.40000001f);
            }
            if ( lifetime > 6.0f )
                lifetime = 6.0f;
            if ( !(lifetime > 3.0f) )
            {
                if ( lifetime >= 1.0f )
                    v25 = lifetime;
                else
                    v25 = 1.0f;
                *(float *)&v26 = v25;
            }
            else
            {
                *(float *)&v26 = 3.0f;
            }
            v39 = *(float *)&v26;
            v40 = lifetime / 2.0f;
            if ( lifetime >= 1.0f )
                v24 = lifetime;
            else
                v24 = 1.0f;
            v38 = v24;
            debrisChunkCount = rand() % 3 + 4;
            debrisChunkCount = (int32_t)((double)debrisChunkCount * (double)v38);
            for ( i = 0; i < debrisChunkCount; ++i )
            {
                baseSize = state->scaledBoundRadius / 2.0f;
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, baseSize, 60, 0, 0);
                outScaled.x = outScaled.x + state->base.pose.position.x;
                outScaled.y = outScaled.y + state->base.pose.position.y;
                outScaled.z = outScaled.z + state->base.pose.position.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 2.0f, 3.5f);
                v23 = rand() & 0x7F;
                v22 = (float)((fabs((v23 - 64.0) / 320.0) + 0.2000000029802322) * v40);
                v21 = rand() & 0x7F;
                v20 = (float)((fabs((v21 - 64.0) / 128.0) + 1.0) * v39);
                v19 = rand() & 0x7F;
                v18 = (float)(fabs((v19 - 64.0) / (double)12.8f) + 12.0);
                sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v18, v20, v22);
            }
            v12 = 2.5 * (double)v40;
            lifetime = (float)v12;
            if ( !(v12 >= 1.0) )
                lifetime = 1.0f;
            if ( lifetime > 3.0f )
                lifetime = 3.0f;
            raytest_GetWorldBoundingCenter_466142(state->base.inst, &worldX);
            worldX.y = world_QueryHeightAndNormal_4C8BA0(worldX.x, worldX.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
            if ( (game_Options_704240 & 1) != 0 )
                spawnRate = lifetime / 1.5f;
            else
                spawnRate = lifetime;
            v16 = rand() & 0x7F;
            v15 = (float)(fabs((v16 - 64.0) / 64.0) + 1.5);
            X = 0.80000001f * v39;
            sfxJens_SpawnWaterMistEmitter_483197(&worldX, 0xFFFFu, spawnRate, X, X, v15);
            genericDestroyable_PlayImpactSfx_49C36E(&state->base.pose, 0x22u);
            message_RemoveFromGroup_46D679(state->ctrlMsgIds[0], self);
            message_RemoveFromGroup_46D679(state->ctrlMsgIds[2], self);
            if ( (uint16_t)state->ctrlMsgIds[3] != 0xFFFF )
                message_RemoveFromGroup_46D679(state->ctrlMsgIds[3], self);
            if ( (uint16_t)state->ctrlMsgIds[1] != 0xFFFF )
                message_RemoveFromGroup_46D679(state->ctrlMsgIds[1], self);
            if ( !game_CutsceneActive_7041CF )
            {
                worldObjects_ApplyGameEvent_4C1717(
                    state->def->base.deathFx.flagId,
                    state->def->base.deathFx.flagValue,
                    state->def->base.deathFx.counterAId,
                    state->def->base.deathFx.counterADelta,
                    state->def->base.deathFx.counterBId,
                    state->def->base.deathFx.counterBDelta);
                ai_CountEnemyDestroyed_403BB9(self);
                ai_MarkMessageUntargetable_402644(self);
            }
            if ( genericDestroyable_SwapToDestroyedPropModel_49C399(self, state) )
            {
                sfxHolger_FreeGlowAnchor_481B7B(&state->glowAnim);
LABEL_99:
                /* Zero-extended sentinel compare (0x49C112). */
                if ( (uint16_t)event->projectileMsgId != 0xFFFF )
                    message_DestroyObject_46E051(event->projectileMsgId);
                return 1;
            }
            else
            {
                state->selfDestroyedFlag = 1;
                /* Zero-extended sentinel compare (0x49C161). */
                if ( (uint16_t)event->projectileMsgId != 0xFFFF )
                    message_DestroyObject_46E051(event->projectileMsgId);
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
        case MSG_EVENT_COMMAND:
            if ( *((char *)data + 24) == 8 && ((int *)&state->def->base.hitPoints)[game_DifficultyIndex_705508] > 0 )
            {
                if ( (uint16_t)state->ctrlMsgIds[1] != 0xFFFF )
                    message_RemoveFromGroup_46D679(state->ctrlMsgIds[1], self);
                if ( !state->def->useAltHitGroup )
                    state->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                        message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                message_RemoveFromGroup_46D679(state->ctrlMsgIds[2], self);
                state->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                if ( (uint16_t)state->ctrlMsgIds[3] != 0xFFFF )
                {
                    message_RemoveFromGroup_46D679(state->ctrlMsgIds[3], self);
                    if ( state->def->participatesInRenderGroup )
                        state->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                            message_GroupIds_7071A0[13 - (*(int *)data != 1)], self);
                }
                self->flagWord |= (3 - *(int *)data) << 6;
            }
            goto LABEL_112;
        case MSG_EVENT_QUERY_HP:
LABEL_112:
            /* Reply: 16-bit tag 20 at data+2 (0x49C2F7), 32-bit HP at data+4 (0x49C312). */
            *((uint16_t *)data + 1) = 20;
            *((int32_t *)data + 1) = ((int *)&state->def->base.hitPoints)[game_DifficultyIndex_705508];
            return 1;
        default:
            return 1;
    }
}

/*----- (0049C36E) --------------------------------------------------------*/
void __cdecl genericDestroyable_PlayImpactSfx_49C36E(math_pose *xform, uint16_t sfxId)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.80000001f, 0, sfxId, 0x7Fu, 0x50u);
}

/*----- (0049C399) --------------------------------------------------------*/
char __cdecl genericDestroyable_SwapToDestroyedPropModel_49C399(struct message_object *message, struct gdest_state *state)
{
    float sx;                                    // [esp+0h] [ebp-18h]
    float sy;                                    // [esp+4h] [ebp-14h]
    float sz;                                    // [esp+8h] [ebp-10h]
    const char *a1;                              // [esp+10h] [ebp-8h]
    float alpha;                                 // [esp+14h] [ebp-4h]

    alpha = state->base.inst->header.modelData->alpha;
    object_DisposeInstance_4710E0(&state->base.inst->header);
    switch ( state->def->destroyedPropTypeCode )
    {
        case 1:
            a1 = BLD_A_DST_5FDF78;
            goto LABEL_8;
        case 2:
            a1 = BLD_B_DST_5FDF84;
            goto LABEL_8;
        case 3:
            a1 = BLD_C_DST_5FDF90;
            goto LABEL_8;
        case 4:
            a1 = FUELTNK_DST_5FDF9C;
            goto LABEL_8;
        case 5:
            state->base.inst = 0;
            return 0;
        default:
            a1 = state->def->base.header.objCfg.instanceName;
LABEL_8:
            message->target = 0;
            state->base.inst = object_LookupAndAllocInstance_4706D7(a1);
            if ( !state->base.inst )
                _assert(GENERIC_INST_NEQ_NULL_5FDFE4, GENERIC_DESTROYABLE_C_5FDFA8, 91);
            if ( state->def->destroyedScaleOverride.z == 0.0f )
                sz = 1.0f * state->def->base.header.scaleXYZ.z * alpha;
            else
                sz = state->def->destroyedScaleOverride.z * 0.25f;
            if ( state->def->destroyedScaleOverride.y == 0.0f )
                sy = 1.0f * state->def->base.header.scaleXYZ.y * alpha;
            else
                sy = state->def->destroyedScaleOverride.y * 0.25f;
            if ( state->def->destroyedScaleOverride.x == 0.0f )
                sx = 1.0f * state->def->base.header.scaleXYZ.x * alpha;
            else
                sx = state->def->destroyedScaleOverride.x * 0.25f;
            math_SetScaleMatrix_568670(&state->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&state->base.inst->part0.matrix, state->def->base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&state->base.inst->part0.matrix, state->def->base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&state->base.inst->part0.matrix, state->def->base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &state->base.inst->part0.matrix,
                state->base.pose.position.x,
                state->base.pose.position.y,
                state->base.pose.position.z);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], message);
            return 1;
    }
}
