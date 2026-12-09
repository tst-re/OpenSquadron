/**
 * @file attackCraft.c
 * @brief attackCraft.lib translation unit -- the AI-driven attack-craft water
 *        entity (assault_boat / waveskimmer): a seven-event message dispatcher
 *        with spline-follow movement + sinusoidal body wobble, a two-slot
 *        turret aim + fire pipeline (per-subtype behaviour callbacks) with
 *        per-channel recoil envelopes and wake-spray emission, engine loop
 *        audio, an attached water shadow, and a per-subtype death FX cascade
 *        (fire burst, debris, water impact, shock rings).
 *
 * Faithful 1:1 port of AttackCraft.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/attackCraft_internal.h"

/* decompiler pseudocode bit-pun lvalue accessors. */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))

/* Shared .rdata float constants (decompiler literal-folded). */
#define ACRAFT_WOBBLE_SEED_DIV 64.0640640258789f   /* flt_5C0A58 (0x428020CD) */

//----- (00495570) --------------------------------------------------------
int __cdecl attackCraft_HandleMessage_495570(struct message_object *self, uint16_t eventType, void *data)
{
    struct acraft_state *acraft;
    struct acraft_def *def;
    struct acraft_render_params *renderParameters;
    char *name;
    char *v74;
    struct aiSys_SplineDef *spline;
    int a;
    float inv;
    float sx, sy, sz;
    float dt;
    float szb;
    int v63;
    int i;
    struct damage_event *hitPayload;
    char v60;
    /* Two 48-byte compact transforms, not four bare vec3s. The binary lays
     * them out as xformOriginAndVel @ ebp-BCh (+ its velocity @ ebp-98h) and
     * dst @ ebp-8Ch (+ its velocity @ ebp-68h) -- 36 bytes of anchor output
     * followed by the aux slot in each case. decompiler splits every block into
     * separate vec3 locals; declaring them that way in C drops the adjacency
     * guarantee and lets object_GetAnchorTransform_471F3F (which fills
     * dst[0..2]) overflow the 12-byte local. */
    math_pose dst;
    math_pose xformOriginAndVel;
    math_matrix4x3 outMatrix;
    math_vec3 targetOffset;
    float emitterSize;
    float axisAmplitude;

    acraft = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            def = data;
            name = NULL;
            self->vars = gsys_Malloc_5846F0(0x138u, 0);
            acraft = self->vars;
            acraft->def = def;
            a = def->base.base.header.typeCode;
            if ( a == 62 )
            {
                acraft->subtype = ATTACK_CRAFT_SUBTYPE_ASSAULT_BOAT;
                name = (char *)ASSAULT_BOAT_5FD9C0;
            }
            else if ( a == 64 )
            {
                acraft->subtype = ATTACK_CRAFT_SUBTYPE_WAVESKIMMER;
                name = (char *)WAVESKIMMER_5FD9D0;
            }
            else
            {
                /* Unknown type code: the subtype stays unset and the model
                 * lookup gets a NULL name. */
                _assert(a_5FD9BC, ATTAC_CRAFT_C_5FD988, 990);
            }
            acraft->base.inst = object_LookupAndAllocInstance_4706D7(name);
            if ( !acraft->base.inst )
                _assert(ACRAFT_INST_NEQ_NULL_5FDA10, ATTAC_CRAFT_C_5FD9DC, 1002);
            if ( acraft->base.inst->header.modelData->fgLOD2 )
                renderParameters = &acraft_RenderParamsAnim_5FD840;
            else
                renderParameters = &acraft_RenderParamsStatic_5FD838;
            acraft->base.inst->header.lodDepths = (float *)renderParameters;
            acraft->base.pose.position.x = def->base.base.header.spawnPosition.x;
            acraft->base.pose.position.y = def->base.base.header.spawnPosition.y;
            acraft->base.pose.position.z = def->base.base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &acraft->base.pose,
                def->base.base.header.spawnEulerXYZ.x,
                def->base.base.header.spawnEulerXYZ.y,
                def->base.base.header.spawnEulerXYZ.z);
            acraft->base.pose.velocity.z = 0.0f;
            acraft->base.pose.velocity.y = 0.0f;
            acraft->base.pose.velocity.x = 0.0f;
            inv = (float)(1.0f / acraft->base.inst->header.modelData->alpha);
            acraft->scale = inv * def->base.base.header.scaleXYZ.x;
            sz = inv * def->base.base.header.scaleXYZ.z;
            sy = inv * def->base.base.header.scaleXYZ.y;
            sx = inv * def->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&acraft->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&acraft->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&acraft->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&acraft->base.inst->part0.matrix, def->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &acraft->base.inst->part0.matrix,
                acraft->base.pose.position.x,
                acraft->base.pose.position.y,
                acraft->base.pose.position.z);
            acraft->scaledBoundRadius = acraft->base.inst->header.modelData->boundingRadius * acraft->scale;
            self->positionPtr = &acraft->base.pose.position;
            self->target = acraft->base.inst;
            acraft->watchdogCounter = 0;
            v63 = rand() & 0x7F;
            acraft->wobblePhase = ((float)v63 - 64.0f) / ACRAFT_WOBBLE_SEED_DIV;
            acraft->wobbleRate = 1.0f;
            acraft->wakeTimer = 0.0f;
            for ( i = 0; i < 2; ++i )
            {
                if ( acraft_SubtypeBlocks_5FD898[acraft->subtype].primary[i] )
                    acraft->partHandles[i] = object_FindPartByName_471C50(
                                                 &acraft->base.inst->header,
                                                 acraft_SubtypeBlocks_5FD898[acraft->subtype].primary[i],
                                                 &acraft->partNodes[i]);
                else
                    acraft->partHandles[i] = NULL;
                if ( acraft_SubtypeBlocks_5FD898[acraft->subtype].secondary[i] )
                    acraft->partHandles[i + 2] = object_FindPartByName_471C50(
                                                     &acraft->base.inst->header,
                                                     acraft_SubtypeBlocks_5FD898[acraft->subtype].secondary[i],
                                                     &acraft->partNodes[i + 2]);
                else
                    acraft->partHandles[i + 2] = NULL;
                if ( acraft_SubtypeBlocks_5FD898[acraft->subtype].tertiary[i] )
                    acraft->partHandles[i + 4] = object_FindPartByName_471C50(
                                                     &acraft->base.inst->header,
                                                     acraft_SubtypeBlocks_5FD898[acraft->subtype].tertiary[i],
                                                     &acraft->partNodes[i + 4]);
                else
                    acraft->partHandles[i + 4] = NULL;
            }
            acraft->ctrlMsgIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            acraft->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[23 - (def->target.faction != 1)],
                                        self);
            acraft->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[def->target.faction != 1 ? 9 : 7],
                                        self);
            if ( def->target.hasSecondaryGroup )
                acraft->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(
                                            message_GroupIds_7071A0[13 - (def->target.faction != 1)],
                                            self);
            else
                acraft->ctrlMsgIds[3] = (uint16_t)-1;
            aiSys_AttachToCraft_40AC10(&acraft->aiHandle, 0, self, (aiSys_attach_init_fn)attackCraft_OnInit_4966CD, NULL);
            acraft->audioEnabled = 0;
            v74 = (char *)def + def->base.pathNameOffset;
            if ( *v74 != '-' )
            {
                spline = l3d_FindBoxByName_4CBA48(v74);
                if ( !spline )
                    _assert(SPLINE_NEQ_NULL_5FDA5C, ATTAC_CRAFT_C_5FDA28, 1070);
                aiMovement_BeginSplineFollow_403C70(
                    acraft->aiHandle,
                    spline,
                    acraft->moveSpeed,
                    acraft->def->base.followParams.aiSplineParam_c,
                    acraft->def->base.followParams.aiSplineParam_a,
                    acraft->def->base.followParams.aiSplineParam_b,
                    0.0f);
                aiMovement_SetClearModeFlags_4066DC(acraft->aiHandle, 20, 0);
                aiMovement_SetSplineFollowField64_406883(acraft->aiHandle, acraft->def->splineGroundClearance);
                attackCraft_StartAudioLoop_496A15(acraft);
            }
            if ( acraft_ShadowParams_64C3B8[acraft->subtype].fadeHeight == 0.0f )
            {
                acraft->shadow = NULL;
            }
            else
            {
                sy = acraft_ShadowParams_64C3B8[acraft->subtype].dimY * acraft->scale;
                sx = acraft_ShadowParams_64C3B8[acraft->subtype].dimX * acraft->scale;
                acraft->shadow = shadows_AllocState_48785B(sx, sy, acraft_ShadowParams_64C3B8[acraft->subtype].textureClass);
                acraft->shadow->fadeHeight = acraft_ShadowParams_64C3B8[acraft->subtype].fadeHeight;
                acraft->shadow->axialOffset = acraft_ShadowParams_64C3B8[acraft->subtype].axialOffset * acraft->scale;
                acraft->shadow->lightSlant = acraft_ShadowParams_64C3B8[acraft->subtype].lightSlant;
                acraft->shadow->alphaScale = acraft_ShadowParams_64C3B8[acraft->subtype].alphaScale;
            }
            sfxHolger_BindCraftGlows_4815A1(&acraft->animSub, acraft->base.inst);
            return 1;

        case MSG_EVENT_DESTROY:
            attackCraft_StopAudioLoop_496ABC(acraft);
            if ( acraft->shadow )
                gsys_free_584960(acraft->shadow);
            {
                int tierParam = ai_GetTierParam_40108C(acraft->aiHandle);
                ai_ReleaseLevelObjectSlot_401718(acraft->aiHandle, tierParam <= 0, &acraft->def->base.base.header, 0,
                                            &acraft->def->base.base.deathFx);
            }
            aiSys_DetachAiVars_40B096(&acraft->aiHandle);
            sfxHolger_FreeGlowAnchor_481B7B(&acraft->animSub);
            object_DisposeInstance_4710E0(&acraft->base.inst->header);
            return 1;

        case MSG_EVENT_TICK:
            dt = *(float *)data;
            szb = dt * 4.0f;
            attackCraft_TickRecoilEnvelope_497BF5(acraft, szb);
            switch ( acraft->aiSubstate )
            {
                case 0:
                    acraft->aiSubstate = 1;
                    /* fall through */
                case 1:
                    l3d_RaycastSplineNodeList_4CC520(
                        &acraft->base.pose.position.x,
                        dt,
                        acraft->def->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(acraft->aiHandle, dt);
                    attackCraft_TickBodyWobble_498252(acraft, dt);
                    attackCraft_TickPartMatrices_497CFF(acraft);
                    if ( acraft->subtype )
                    {
                        if ( acraft->subtype == ATTACK_CRAFT_SUBTYPE_WAVESKIMMER )
                        {
                            ai_PickTargetFromCategories_401A6A(
                                acraft->aiHandle,
                                acraft->def->target.primaryTargetCategory,
                                acraft->def->target.secondaryTargetCategory,
                                dt);
                            attackCraft_TickTurretAim_49718C(acraft, dt);
                            attackCraft_TickFireCallbacks_497022(acraft, dt);
                            acraft->wakeTimer = acraft->wakeTimer - dt;
                            if ( acraft->wakeTimer <= 0.0f )
                            {
                                acraft->wakeTimer = 0.1f;
                                object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorWk1A_5FDA6C, 0, &dst.position, &outMatrix, 0);
                                object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorWk1B_5FDA70, 1, &xformOriginAndVel.position, &outMatrix, 1);
                                dst.velocity = acraft->base.pose.velocity;
                                xformOriginAndVel.velocity = acraft->base.pose.velocity;
                                dst.position.y = dst.position.y - 0.10000000149011612f;
                                xformOriginAndVel.position.y = xformOriginAndVel.position.y - 0.10000000149011612f;
                                targetOffset.x = acraft->scale / 0.03750000149011612f * -1.5199999809265137f;
                                targetOffset.y = -0.1f;
                                targetOffset.z = acraft->scale / 0.03750000149011612f * -0.800000011920929f;
                                emitterSize = acraft->scale / 0.03750000149011612f * 0.800000011920929f;
                                axisAmplitude = acraft->scale / 0.03750000149011612f * 0.3499999940395355f;
                                sfxJens_SpawnWake_486054(self->Id, &dst, axisAmplitude, 12.0f, 50.0f, 1.0f, 0.6000000238418579f, &targetOffset, emitterSize);
                                targetOffset.x = acraft->scale / 0.03750000149011612f * 1.5199999809265137f;
                                targetOffset.y = -0.1f;
                                targetOffset.z = acraft->scale / 0.03750000149011612f * -0.800000011920929f;
                                emitterSize = acraft->scale / 0.03750000149011612f * 0.800000011920929f;
                                axisAmplitude = acraft->scale / 0.03750000149011612f * 0.3499999940395355f;
                                sfxJens_SpawnWake_486054(self->Id, &xformOriginAndVel, axisAmplitude, 12.0f, 50.0f, 1.0f, 0.6000000238418579f, &targetOffset, emitterSize);
                            }
                        }
                    }
                    else
                    {
                        ai_PickTargetFromCategories_401A6A(
                            acraft->aiHandle,
                            acraft->def->target.primaryTargetCategory,
                            acraft->def->target.secondaryTargetCategory,
                            dt);
                        attackCraft_TickTurretAim_49718C(acraft, dt);
                        attackCraft_TickFireCallbacks_497022(acraft, dt);
                        acraft->wakeTimer = acraft->wakeTimer - dt;
                        if ( acraft->wakeTimer <= 0.0f )
                        {
                            acraft->wakeTimer = 0.1f;
                            targetOffset.x = 0.0f;
                            targetOffset.y = 0.0f;
                            targetOffset.z = acraft->scale / 0.05000000074505806f * -0.699999988079071f;
                            emitterSize = acraft->scale / 0.05000000074505806f * 0.800000011920929f;
                            axisAmplitude = acraft->scale / 0.05000000074505806f * 0.5f;
                            sfxJens_SpawnWake_486054(self->Id, &acraft->base.pose, axisAmplitude, 8.0f, 50.0f, 1.0f, 0.6000000238418579f, &targetOffset, emitterSize);
                        }
                    }
                    break;
                case 2:
                    attackCraft_SpawnDeathFx_498349(acraft);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
            }
            if ( acraft->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&acraft->base.pose.position) )
            {
                if ( ++acraft->watchdogCounter > 20 )
                {
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            else
            {
                acraft->watchdogCounter = 0;
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(acraft->aiHandle);
            if ( acraft->animSub.typeAndFlags != 255 )
                sfxHolger_TickGlowAnchor_481C4E(&acraft->animSub, acraft->base.inst, *(float *)data);
            return 1;

        case MSG_EVENT_RENDER:
            if ( acraft->audioEnabled )
                snd_Update3DSource_58A620(
                    &acraft->audioState,
                    &acraft->base.pose.position,
                    &acraft->base.pose.velocity,
                    acraft->audioVolume);
            if ( object_QueueIfVisible_4715B2(
                     *(struct hal_scene_view **)data,
                     &acraft->base.inst->header,
                     &acraft->base.pose.position,
                     acraft->scaledBoundRadius)
                && acraft->animSub.typeAndFlags != 255 )
            {
                sfxHolger_RenderGlowAnchor_481D18(&acraft->animSub, &acraft->base.inst->header, (struct game_mission_render_payload *)data);
            }
            if ( acraft->shadow )
                shadows_TickAndProject_487B58(
                    ((struct hal_scene_node ***)data)[2],
                    ((struct hal_scene_view **)data)[0],
                    &acraft->base.pose,
                    acraft->shadow);
            return 1;

        case MSG_EVENT_HIT:
            hitPayload = data;
            if ( ai_GetTierParam_40108C(acraft->aiHandle) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(data);
                attackCraft_PlayDamageHitSfx_4969AB(acraft);
                if ( ai_GetFaction_4019AF(acraft->aiHandle) == 1 && !game_CutsceneActive_7041CF )
                    nop_NonArcadeHook_48AEEF();
                if ( ai_SubtractTierParam_4010BD(acraft->aiHandle, hitPayload->damageAmount) <= 0 )
                {
                    acraft->aiSubstate = 2;
                    message_RemoveFromGroup_46D679(acraft->ctrlMsgIds[0], self);
                    if ( acraft->ctrlMsgIds[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(acraft->ctrlMsgIds[3], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        acraft->def->base.base.deathFx.flagId,
                        acraft->def->base.base.deathFx.flagValue,
                        acraft->def->base.base.deathFx.counterAId,
                        acraft->def->base.base.deathFx.counterADelta,
                        acraft->def->base.base.deathFx.counterBId,
                        acraft->def->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(acraft->aiHandle);
                    ai_MarkMessageUntargetable_402644(self);
                    attackCraft_StopAudioLoop_496ABC(acraft);
                }
            }
            if ( hitPayload->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hitPayload->projectileMsgId);
            return 1;

        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;

        case MSG_EVENT_COMMAND:
            v60 = *((char *)data + 24);
            if ( v60 == 1 )
            {
                /* Gate operands are BYTES at payload +9 / +10 / +8 (the packed
                 * bytes of the sender's `v7` dword at +8), not dword slots.
                 * Verified in the EXE: every call site of 0x40667C loads them
                 * with `mov r8,[reg+8/9/0Ah]`. */
                aiMovement_RequestPathSwitch_40667C(
                    acraft->aiHandle,
                    *(const float *)data,
                    *((char *)data + 9),
                    *((char *)data + 10),
                    *((char *)data + 8),
                    ((int *)data)[1]);
            }
            else if ( v60 == 5 )
            {
                aiMovement_RequestSpeedChange_406749(
                    acraft->aiHandle,
                    ((float *)data)[1],
                    ((float *)data)[2],
                    ((float *)data)[3],
                    /* isMultiplier is a BYTE at payload +0x10, not dword slot 16
                     * (= +0x40, past the record). 0x496520 `mov dl,[ecx+10h]`. */
                    *((char *)data + 16));
            }
            else if ( v60 == 8 && ai_GetTierParam_40108C(acraft->aiHandle) > 0 )
            {
                message_RemoveFromGroup_46D679(acraft->ctrlMsgIds[1], self);
                acraft->ctrlMsgIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                message_RemoveFromGroup_46D679(acraft->ctrlMsgIds[2], self);
                acraft->ctrlMsgIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                if ( acraft->ctrlMsgIds[3] != 0xFFFF )
                {
                    message_RemoveFromGroup_46D679(acraft->ctrlMsgIds[3], self);
                    if ( acraft->def->target.hasSecondaryGroup )
                        acraft->ctrlMsgIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (*(int *)data != 1)], self);
                }
                ai_SetFaction_401954(acraft->aiHandle, *(int *)data);
            }
            return 1;

        default:
            return 1;
    }
}

//----- (004966CD) --------------------------------------------------------
void __cdecl attackCraft_OnInit_4966CD(struct message_object *self)
{
    uint8_t subtype;
    struct acraft_state *vars;
    struct acraft_def *definition;
    int i;

    vars = self->vars;
    definition = vars->def;
    vars->aiSubstate = 0;
    for ( i = 0; i < 2; ++i )
    {
        vars->turretYaw[i] = 0.0f;
        vars->turretPitch[i] = 0.0f;
        vars->recoilEnvelopePhase[i] = 1.0f;
        vars->recoilEnvelopeOutput[i] = 0.0f;
    }
    vars->_unk_9B = 0;
    vars->moveSpeed = vars->def->base.followParams.moveSpeed;
    if ( !(vars->moveSpeed > 0.0f) )
        _assert(ACRAFT_MOVE_SPEED_GT_ZERO_5FDAA8, ATTAC_CRAFT_C_5FDA74, 241);
    ai_LoadOrCacheTierParam_401000(vars->aiHandle, &vars->def->base.base.hitPoints, &vars->def->base.base.header);
    ai_SetFaction_401954(vars->aiHandle, vars->def->target.faction);
    vars->trackingSpeed = (&vars->def->cones.trackingSpeed)[game_DifficultyIndex_705508];
    if ( !(vars->trackingSpeed > 0.0f) )
        _assert(ACRAFT_TRACKING_SPEED_GT_ZERO_5FDAF8, ATTAC_CRAFT_C_5FDAC4, 247);
    ai_BeginTargetSearch_4019BE(
        vars->aiHandle,
        (&vars->def->cones.angleDegPrim)[game_DifficultyIndex_705508],
        (&vars->def->cones.rangePrim)[game_DifficultyIndex_705508],
        (&vars->def->cones.angleDegSec)[game_DifficultyIndex_705508],
        (&vars->def->cones.rangeSec)[game_DifficultyIndex_705508]);
    subtype = vars->subtype;
    if ( subtype )
    {
        if ( subtype == ATTACK_CRAFT_SUBTYPE_WAVESKIMMER )
            ai_RegisterBehaviorCallback_402761(
                vars->aiHandle,
                definition->fire.intervalBase,
                definition->fire.intervalAfterTrigger,
                definition->fire.maxCounter,
                definition->fire.intervalJitterScale,
                (int (__cdecl *)(struct message_object *, int))attackCraft_WaveskimmerAiBehavior_496E3E,
                0,
                acraft_SubtypeAiBehaviorParams_5FD858[vars->subtype].scalar_a,
                15.0f,
                0.0f);
    }
    else
    {
        ai_RegisterBehaviorCallback_402761(
            vars->aiHandle,
            definition->fire.intervalBase,
            definition->fire.intervalAfterTrigger,
            definition->fire.maxCounter,
            definition->fire.intervalJitterScale,
            (int (__cdecl *)(struct message_object *, int))attackCraft_AssaultBoatAiBehaviorA_496AE9,
            0,
            acraft_SubtypeAiBehaviorParams_5FD858[vars->subtype].scalar_a,
            15.0f,
            0.0f);
        ai_RegisterBehaviorCallback_402761(
            vars->aiHandle,
            definition->fire.intervalBase,
            definition->fire.intervalAfterTrigger,
            definition->fire.maxCounter,
            definition->fire.intervalJitterScale,
            (int (__cdecl *)(struct message_object *, int))attackCraft_AssaultBoatAiBehaviorB_496D21,
            1,
            acraft_SubtypeAiBehaviorParams_5FD858[vars->subtype].scalar_b,
            15.0f,
            0.0f);
    }
}

//----- (004969AB) --------------------------------------------------------
void __cdecl attackCraft_PlayDamageHitSfx_4969AB(struct acraft_state *acraft)
{
    uint8_t subtype;

    subtype = acraft->subtype;
    if ( subtype )
    {
        if ( subtype == ATTACK_CRAFT_SUBTYPE_WAVESKIMMER )
            snd_PlayOneShot3D_58A6E3(
                NULL,
                &acraft->base.pose.position,
                &acraft->base.pose.velocity,
                24.0f,
                0.4000000059604645f,
                0,
                42,
                0x7Du,
                0x50u);
    }
    else
    {
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &acraft->base.pose.position,
            &acraft->base.pose.velocity,
            20.0f,
            0.5f,
            0,
            42,
            0x7Du,
            0x50u);
    }
}

//----- (00496A15) --------------------------------------------------------
void __cdecl attackCraft_StartAudioLoop_496A15(struct acraft_state *acraft)
{
    if ( acraft->subtype < 2u )
    {
        acraft->audioEnabled = 1;
        acraft->audioVolume = 120;
        snd_StartLoopSource3D_58AD55(
            &acraft->audioState,
            &acraft->base.pose.position,
            &acraft->base.pose.velocity,
            8.0f,
            0.6000000238418579f,
            15,
            76,
            1u,
            0x78u,
            0);
    }
}

//----- (00496ABC) --------------------------------------------------------
void __cdecl attackCraft_StopAudioLoop_496ABC(struct acraft_state *acraft)
{
    if ( acraft->audioEnabled == 1 )
    {
        acraft->audioEnabled = 0;
        snd_StopSource_58ADA8(&acraft->audioState);
    }
}

//----- (00496AE9) --------------------------------------------------------
int __cdecl attackCraft_AssaultBoatAiBehaviorA_496AE9(struct message_object *self)
{
    struct acraft_state *acraft;
    float maxAngleSec;
    float outClippedDist;
    float guidedTargetMsgIdAsFloat;
    struct math_pose axes;
    struct math_pose dst;
    math_matrix4x3 outMatrix;

    acraft = self->vars;
    object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorHullA_5FDB18, 0, &dst.position, &outMatrix, 0);
    object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorHullB_5FDB1C, 1, &axes.position, &outMatrix, 1);
    maxAngleSec = acraft->def->turretMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
    {
        ai_TurnAxesTowardTarget_402B49(
            acraft->aiHandle,
            (math_pose *)&dst.position,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a,
            maxAngleSec);
        ai_TurnAxesTowardTarget_402B49(
            acraft->aiHandle,
            (math_pose *)&axes.position,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a,
            maxAngleSec);
    }
    if ( ai_TestForwardLineForFactionHit_403509(acraft->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1
      && ai_TestForwardLineForFactionHit_403509(acraft->aiHandle, &axes.position, 0, &outClippedDist) == 1 )
    {
        acraft->recoilEnvelopePhase[0] = 0.0f;
        ai_FireProjectile_402A26(
            acraft->aiHandle,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].vec_a,
            1u,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a,
            guidedTargetMsgIdAsFloat);
        ai_FireProjectile_402A26(
            acraft->aiHandle,
            WPN_TYPE_LASER_VARIANT_2,
            &axes,
            &acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].vec_a,
            0,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a,
            outClippedDist);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &acraft->base.pose.position,
            &acraft->base.pose.velocity,
            14.0f,
            0.1f,
            0,
            29,
            0x78u,
            0x28u);
    }
    return 0;
}

//----- (00496D21) --------------------------------------------------------
int __cdecl attackCraft_AssaultBoatAiBehaviorB_496D21(struct message_object *self)
{
    struct acraft_state *acraft;
    float maxAngleSec;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;

    acraft = self->vars;
    object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorAftGun_5FDB20, 0, &dst.position, NULL, 0);
    maxAngleSec = acraft->def->turretMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
        ai_TurnAxesTowardTarget_402B49(
            acraft->aiHandle,
            (math_pose *)&dst.position,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_b,
            maxAngleSec);
    if ( ai_TestForwardLineForFactionHit_403509(acraft->aiHandle, &dst.position, 1, &guidedTargetMsgIdAsFloat) == 1 )
    {
        acraft->recoilEnvelopePhase[1] = 0.0f;
        ai_FireProjectile_402A26(
            acraft->aiHandle,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].vec_b,
            1u,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_b,
            guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &acraft->base.pose.position,
            &acraft->base.pose.velocity,
            14.0f,
            0.1f,
            0,
            29,
            0x78u,
            0x28u);
    }
    return 0;
}

//----- (00496E3E) --------------------------------------------------------
int __cdecl attackCraft_WaveskimmerAiBehavior_496E3E(struct message_object *self)
{
    struct acraft_state *acraft;
    float maxAngleSec;
    float outClippedDist;
    float guidedTargetMsgIdAsFloat;
    struct math_pose axes;
    struct math_pose dst;

    acraft = self->vars;
    object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorSkimmerA_5FDB24, 0, &dst.position, NULL, 0);
    object_GetAnchorTransform_471F3F(acraft->base.inst, attackCraft_AnchorSkimmerB_5FDB28, 0, &axes.position, NULL, 0);
    maxAngleSec = acraft->def->turretMaxTurnDeg[game_DifficultyIndex_705508];
    if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
    {
        ai_TurnAxesTowardTarget_402B49(
            acraft->aiHandle,
            (math_pose *)&dst.position,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a,
            maxAngleSec);
        ai_TurnAxesTowardTarget_402B49(
            acraft->aiHandle,
            (math_pose *)&axes.position,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_b,
            maxAngleSec);
    }
    if ( ai_TestForwardLineForFactionHit_403509(acraft->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1
      && ai_TestForwardLineForFactionHit_403509(acraft->aiHandle, &axes.position, 0, &outClippedDist) == 1 )
    {
        acraft->recoilEnvelopePhase[0] = 0.0f;
        acraft->recoilEnvelopePhase[1] = 0.0f;
        ai_FireProjectile_402A26(
            acraft->aiHandle,
            WPN_TYPE_LASER_VARIANT_2,
            &dst,
            &acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].vec_a,
            1u,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a,
            guidedTargetMsgIdAsFloat);
        ai_FireProjectile_402A26(
            acraft->aiHandle,
            WPN_TYPE_LASER_VARIANT_2,
            &axes,
            &acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].vec_b,
            0,
            acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_b,
            outClippedDist);
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &acraft->base.pose.position,
            &acraft->base.pose.velocity,
            14.0f,
            0.1f,
            0,
            29,
            0x6Eu,
            0x28u);
    }
    return 0;
}

//----- (00497022) --------------------------------------------------------
void __cdecl attackCraft_TickFireCallbacks_497022(struct acraft_state *acraft, float dt)
{
    float degrees;
    math_matrix4x3 m;
    int v4;
    math_vec3 v5[4];
    int i;

    v4 = 0;
    for ( i = 0; i < 2; ++i )
    {
        if ( ai_HasValidTarget_40217A(acraft->aiHandle) == 1 )
        {
            memcpy(v5, &acraft->base.pose, sizeof(v5));
            degrees = acraft->turretPitch[i]
                    + acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchOffset[i];
            math_SetRotationMatrixX_568740(&m, degrees);
            math_RotateMatrixY_568790(&m, acraft->turretYaw[i]);
            math_TransformPoint_568950(&m, &v5[1], &acraft->base.pose.axisX);
            math_TransformPoint_568950(&m, &v5[2], &acraft->base.pose.axisY);
            if ( acraft->subtype <= ATTACK_CRAFT_SUBTYPE_WAVESKIMMER )
            {
                LOBYTE(v4) = (uint8_t)ai_TargetInSecondaryCone_402230(acraft->aiHandle);
                if ( v4 == 1 )
                {
                    if ( i )
                    {
                        if ( i == 1 )
                            ai_TickBehaviorCallbackByIdx_4029DF(acraft->aiHandle, dt, 0, 1);
                    }
                    else
                    {
                        ai_TickBehaviorCallbackByIdx_4029DF(acraft->aiHandle, dt, 0, 0);
                    }
                }
            }
            memcpy(&acraft->base.pose, v5, 0x30u);
        }
    }
}

//----- (0049718C) --------------------------------------------------------
void __cdecl attackCraft_TickTurretAim_49718C(struct acraft_state *acraft, float dt)
{
    double v2;
    double v3;
    double v4;
    double v5;
    double v6;
    double v7;
    float x;
    bool v13;
    bool v14;
    bool v15;
    math_vec3 a1;
    math_quat v17;
    math_matrix4x3 m;
    math_vec3 v19;
    math_vec3 a2;
    float v21;
    math_vec3 axis;
    math_quat q;
    math_vec3 a3;
    math_vec3 dst;
    struct math_pose *targetXform;
    struct math_vec3 v27[4];
    struct math_vec3 src;
    float degrees;
    math_vec3 axisX;
    math_matrix4x3 matrix;
    int v32;
    math_matrix4x3 result;
    int i;

    v32 = 0;
    for ( i = 0; i < 2; ++i )
    {
        math_BuildMatrix4x3FromPose_46F260(&matrix, &acraft->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&result, &matrix);
        if ( acraft->subtype )
        {
            v15 = ai_HasValidTarget_40217A(acraft->aiHandle) == 1 && ai_TargetInPrimaryCone_40232F(acraft->aiHandle);
            LOBYTE(v32) = v15;
        }
        else if ( i )
        {
            if ( i != 1 )
                continue;
            axisX = acraft->base.pose.axisX;
            acraft->base.pose.axisX.x = acraft->base.pose.axisX.x * -1.0f;
            acraft->base.pose.axisX.y = acraft->base.pose.axisX.y * -1.0f;
            acraft->base.pose.axisX.z = acraft->base.pose.axisX.z * -1.0f;
            v13 = ai_HasValidTarget_40217A(acraft->aiHandle) == 1 && ai_TargetInPrimaryCone_40232F(acraft->aiHandle);
            LOBYTE(v32) = v13;
            acraft->base.pose.axisX = axisX;
        }
        else
        {
            v14 = ai_HasValidTarget_40217A(acraft->aiHandle) == 1 && ai_TargetInPrimaryCone_40232F(acraft->aiHandle);
            LOBYTE(v32) = v14;
        }
        if ( v32 == 1 )
        {
            targetXform = (struct math_pose *)ai_GetTargetGroupPosition_402549(acraft->aiHandle, (math_pose *)v27);
            ai_ComputeLeadAimPoint_4037D7(
                &acraft->base.pose.position,
                targetXform,
                (&acraft_SubtypeAiBehaviorParams_5FD858[acraft->subtype].scalar_a)[i],
                &src);
            math_TransformPoint_568950(&result, &src, &dst);
            dst.x = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPosOffset[i].x * acraft->scale + dst.x;
            dst.y = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPosOffset[i].y * acraft->scale + dst.y;
            dst.z = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPosOffset[i].z * acraft->scale + dst.z;
            math_Vec3NormalizeTo_568AC0(&a3, &dst);
            x = acraft->turretPitch[i] + acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchOffset[i];
            math_SetRotationMatrixX_568740(&matrix, x);
            math_RotateMatrixY_568790(&matrix, acraft->turretYaw[i]);
            math_TransformPoint_568950(&matrix, &attackCraft_AxisZSentinel_5FD848, &dst);
            x = (float)math_Vec3Dot_568B00(&dst, &a3);
            v2 = math_Acos_568110(x) * 57.29578f;
            degrees = (float)v2;
            if ( v2 > (double)0.001f )
            {
                if ( dt * 30.0f * acraft->trackingSpeed < degrees )
                    degrees = dt * 30.0f * acraft->trackingSpeed;
                math_Vec3Cross_568B20(&axis, &dst, &a3);
                math_Vec3Normalize_568A80(&axis);
                math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
                math_QuatRotateVector_568D90(&q, &dst, &a3);
                axis.x = a3.x;
                axis.y = 0.0f;
                axis.z = a3.z;
                v3 = attackCraft_SignedYawAngle_497AED(&attackCraft_AxisZSentinel_5FD848, &axis);
                degrees = (float)v3;
                math_SetRotationMatrixY_568820(&matrix,
                    acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchOffset[i] - (float)v3);
                math_TransformPoint_568950(&matrix, &a3, &axis);
                axis.x = 0.0f;
                acraft->turretYaw[i] = degrees
                                           + acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchOffset[i];
                v4 = attackCraft_SignedPitchAngle_497B92(&attackCraft_AxisZSentinel_5FD848, &axis);
                acraft->turretPitch[i] = (float)v4 + acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchOffset[i];
                if ( acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchOffset[i] == 0.0f )
                {
                    if ( acraft->turretYaw[i] <= acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMax[i] )
                    {
                        if ( acraft->turretYaw[i] < acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMin[i] )
                            acraft->turretYaw[i] = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMin[i];
                    }
                    else
                    {
                        acraft->turretYaw[i] = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMax[i];
                    }
                    if ( acraft->turretPitch[i] <= acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMax[i] )
                    {
                        if ( acraft->turretPitch[i] < acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMin[i] )
                            acraft->turretPitch[i] = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMin[i];
                    }
                    else
                    {
                        acraft->turretPitch[i] = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMax[i];
                    }
                }
                else
                {
                    if ( acraft->turretYaw[i] <= 180.0f )
                    {
                        if ( acraft->turretYaw[i] > acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMax[i] )
                            acraft->turretYaw[i] = acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMax[i];
                    }
                    else if ( 360.0f - acraft->turretYaw[i] > acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMax[i] )
                    {
                        acraft->turretYaw[i] = 360.0f - acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotYawMax[i];
                    }
                    if ( acraft->turretPitch[i] <= 180.0f )
                    {
                        if ( -acraft->turretPitch[i] < acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMin[i] )
                            acraft->turretPitch[i] = -acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMin[i];
                    }
                    else if ( 360.0f - acraft->turretPitch[i] > acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMax[i] )
                    {
                        acraft->turretPitch[i] = 360.0f
                                                       - acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotPitchMax[i];
                    }
                }
            }
        }
        else
        {
            math_SetRotationMatrixX_568740(&m, acraft->turretPitch[i]);
            math_RotateMatrixY_568790(&m, acraft->turretYaw[i]);
            math_TransformPoint_568950(&m, &attackCraft_AxisZSentinel_5FD848, &a2);
            x = (float)math_Vec3Dot_568B00(&attackCraft_AxisZSentinel_5FD848, &a2);
            v5 = math_Acos_568110(x) * 57.29578f;
            v21 = (float)v5;
            if ( v5 > (double)0.001f )
            {
                if ( dt * 30.0f * acraft->trackingSpeed < v21 )
                    v21 = dt * 30.0f * acraft->trackingSpeed;
                math_Vec3Cross_568B20(&a1, &a2, &attackCraft_AxisZSentinel_5FD848);
                math_Vec3Normalize_568A80(&a1);
                math_QuatFromUnitAxisAngle_568CE0(&v17, &a1, v21);
                math_QuatRotateVector_568D90(&v17, &a2, &v19);
                a1.x = v19.x;
                a1.y = 0.0f;
                a1.z = v19.z;
                v6 = attackCraft_SignedYawAngle_497AED(&attackCraft_AxisZSentinel_5FD848, &a1);
                v21 = (float)v6;
                math_SetRotationMatrixY_568820(&m, -(float)v6);
                math_TransformPoint_568950(&m, &v19, &a1);
                a1.x = 0.0f;
                acraft->turretYaw[i] = v21;
                v7 = attackCraft_SignedPitchAngle_497B92(&attackCraft_AxisZSentinel_5FD848, &a1);
                acraft->turretPitch[i] = (float)v7;
            }
        }
    }
}

//----- (00497AED) --------------------------------------------------------
double __cdecl attackCraft_SignedYawAngle_497AED(math_vec3 *a, math_vec3 *b)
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

//----- (00497B92) --------------------------------------------------------
double __cdecl attackCraft_SignedPitchAngle_497B92(math_vec3 *a, math_vec3 *b)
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

//----- (00497BF5) --------------------------------------------------------
void __cdecl attackCraft_TickRecoilEnvelope_497BF5(struct acraft_state *acraft, float dt)
{
    double v2;
    int i;

    for ( i = 0; i < 2; ++i )
    {
        if ( acraft->recoilEnvelopePhase[i] < 1.0f )
        {
            acraft->recoilEnvelopePhase[i] = acraft->recoilEnvelopePhase[i] + dt;
            if ( acraft->recoilEnvelopePhase[i] <= 1.0f )
            {
                if ( acraft->recoilEnvelopePhase[i] >= 0.2f )
                    v2 = 1.0 - (acraft->recoilEnvelopePhase[i] - 0.2f) * 1.25f;
                else
                    v2 = acraft->recoilEnvelopePhase[i] * 5.0f;
                acraft->recoilEnvelopeOutput[i] = (float)v2;
            }
            else
            {
                acraft->recoilEnvelopePhase[i] = 1.0f;
                acraft->recoilEnvelopeOutput[i] = 0.0f;
            }
        }
    }
}

//----- (00497CFF) --------------------------------------------------------
void __cdecl attackCraft_TickPartMatrices_497CFF(struct acraft_state *acraft)
{
    float dx;
    float dy;
    float dz;
    struct hob_node *node;
    math_matrix4x3 *m;
    int i;

    math_BuildMatrix4x3FromPose_46F260(&acraft->base.inst->part0.matrix, &acraft->base.pose, acraft->scale);
    if ( ai_GetTierParam_40108C(acraft->aiHandle) > 0 )
    {
        for ( i = 0; i < 2; ++i )
        {
            if ( acraft->partHandles[i] )
            {
                m = &acraft->partHandles[i]->matrix;
                node = acraft->partNodes[i];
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
                math_RotateMatrixY_568790(m, acraft->turretYaw[i]);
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
            if ( acraft->partHandles[i + 2] )
            {
                m = &acraft->partHandles[i + 2]->matrix;
                node = acraft->partNodes[i + 2];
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
                if ( !acraft->partHandles[i + 4] )
                {
                    dz = -acraft->recoilEnvelopeOutput[i]
                       * acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotRecoilExtent[i];
                    math_TranslateMatrix_568580(m, 0.0f, 0.0f, dz);
                }
                math_RotateMatrixX_5686B0(m, acraft->turretPitch[i]);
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
            if ( acraft->partHandles[i + 4] )
            {
                m = &acraft->partHandles[i + 4]->matrix;
                node = acraft->partNodes[i + 4];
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
                dz = -acraft->recoilEnvelopeOutput[i]
                   * acraft_SubtypeBlocks_5FD898[acraft->subtype].turretGeom.slotRecoilExtent[i];
                math_TranslateMatrix_568580(m, 0.0f, 0.0f, dz);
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
    }
}

//----- (00498252) --------------------------------------------------------
void __cdecl attackCraft_TickBodyWobble_498252(struct acraft_state *acraft, float dt)
{
    math_vec3 dst;
    math_matrix4x3 m;
    math_vec3 src;

    acraft->wobblePhase = dt * acraft->wobbleRate + acraft->wobblePhase;
    if ( acraft->wobblePhase > 1.0f )
        acraft->wobblePhase = acraft->wobblePhase - 2.0f;
    math_BuildMatrix4x3FromPose_46F260(&m, &acraft->base.pose, 1.0f);
    memset(&m.m[9], 0, 12);
    src.z = 0.0f;
    src.x = 0.0f;
    /* sin gets the unrounded phase * pi product; the amplitude is a float
     * operand and 0.25 a double constant. */
    src.y = (float)(sin((double)acraft->wobblePhase * (double)3.1415927f) * acraft->def->wobbleAmplitude * 0.25);
    math_TransformPoint_568950(&m, &src, &dst);
    acraft->base.pose.position.x = acraft->base.pose.position.x + dst.x;
    acraft->base.pose.position.y = acraft->base.pose.position.y + dst.y;
    acraft->base.pose.position.z = acraft->base.pose.position.z + dst.z;
}

//----- (00498349) --------------------------------------------------------
void __cdecl attackCraft_SpawnDeathFx_498349(struct acraft_state *acraft)
{
    uint8_t subtype;
    math_vec3 dst;
    math_vec3 outUnitDir;
    math_vec3 outScaled;
    float v35;
    int colorWord;
    int v31;
    int i;
    int r;
    float lifetime;
    float chunkScale;
    float spawnRate;

    colorWord = -262450;
    subtype = acraft->subtype;
    if ( subtype )
    {
        if ( subtype == ATTACK_CRAFT_SUBTYPE_WAVESKIMMER )
        {
            raytest_GetWorldBoundingCenter_466142(acraft->base.inst, &dst);
            v35 = acraft->scale * 40.0f;
            explosions_SpawnFireBurstSized_4C300B(&dst, acraft->scaledBoundRadius * 2.5f);
            weapons_SpawnDeathLight_4C3C64(&acraft->base.pose.position);
            attackCraft_PlayDeathSfx_4987AB(acraft);
            sfxImpact_SpawnShockRingWithFf_47FE00(
                SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
                &dst,
                NULL,
                NULL,
                0.75f * v35,
                1.2f * v35,
                1.0f,
                0.6000000238418579f);
            sfxImpact_SpawnShockRingWithFf_47FE00(
                SHOCK_RING_FLAG_PULSE | SHOCK_RING_BIG,
                &dst,
                NULL,
                (const struct hal_color_rgba *)&colorWord,
                0.5f * v35,
                0.699999988079071f * v35,
                1.0f,
                0.4000000059604645f);
            v31 = rand() % 5 + 10;
            for ( i = 0; i < v31; ++i )
            {
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, acraft->scaledBoundRadius / 2.0f, 60, 0, 0);
                outScaled.x = outScaled.x + dst.x;
                outScaled.y = outScaled.y + dst.y;
                outScaled.z = outScaled.z + dst.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 2.0f, 3.0f);
                r = rand() & 0x7F;
                lifetime = (float)(fabs((r - 64.0) / 320.0) + 0.2000000029802322);
                r = rand() & 0x7F;
                chunkScale = (float)(fabs((r - 64.0) / 32.0) + 2.5);
                r = rand() & 0x7F;
                spawnRate = (float)(fabs((r - 64.0) / (double)12.8f) + 12.0);
                sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, spawnRate, chunkScale, lifetime);
            }
            sfxJens_SpawnWaterImpact_4830A1(&acraft->base.pose.position, v35 * 4.0f, v35 * 6.0f, v35 * 5.0f, v35 * 10.0f, 2.0f);
        }
    }
    else
    {
        raytest_GetWorldBoundingCenter_466142(acraft->base.inst, &dst);
        v35 = acraft->scale * 13.333f;
        explosions_SpawnFireBurstSized_4C300B(&dst, acraft->scaledBoundRadius * 2.5f);
        weapons_SpawnDeathLight_4C3C64(&acraft->base.pose.position);
        attackCraft_PlayDeathSfx_4987AB(acraft);
        v31 = rand() % 3 + 4;
        for ( i = 0; i < v31; ++i )
        {
            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, acraft->scaledBoundRadius / 2.0f, 60, 0, 0);
            outScaled.x = outScaled.x + dst.x;
            outScaled.y = outScaled.y + dst.y;
            outScaled.z = outScaled.z + dst.z;
            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 2.0f, 3.0f);
            r = rand() & 0x7F;
            lifetime = (float)(fabs((r - 64.0) / 320.0) + 0.2000000029802322);
            r = rand() & 0x7F;
            chunkScale = (float)(fabs((r - 64.0) / 64.0) + 1.0);
            r = rand() & 0x7F;
            spawnRate = (float)(fabs((r - 64.0) / (double)12.8f) + 12.0);
            sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, spawnRate, chunkScale, lifetime);
        }
        sfxJens_SpawnWaterImpact_4830A1(&acraft->base.pose.position, v35 * 1.5f, v35 * 2.5f, v35 * 3.0f, v35 * 6.0f, 1.0f);
    }
}

//----- (004987AB) --------------------------------------------------------
void __cdecl attackCraft_PlayDeathSfx_4987AB(struct acraft_state *acraft)
{
    uint8_t subtype;

    subtype = acraft->subtype;
    if ( subtype )
    {
        if ( subtype == ATTACK_CRAFT_SUBTYPE_WAVESKIMMER )
            snd_PlayOneShot3D_58A6E3(
                NULL,
                &acraft->base.pose.position,
                &acraft->base.pose.velocity,
                24.0f,
                0.699999988079071f,
                0,
                33,
                0x7Du,
                0x50u);
    }
    else
    {
        snd_PlayOneShot3D_58A6E3(
            NULL,
            &acraft->base.pose.position,
            &acraft->base.pose.velocity,
            24.0f,
            0.5f,
            0,
            33,
            0x7Du,
            0x50u);
    }
}
