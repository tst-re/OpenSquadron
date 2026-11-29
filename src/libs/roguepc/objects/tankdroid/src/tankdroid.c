/**
 * @file tankdroid.c
 * @brief tankdroid.lib translation unit -- the AI-driven Imperial tank-droid
 *        ground entity: a multi-event message dispatcher with a turret-yaw +
 *        barrel-pitch aim pipeline + recoil envelope, primary/secondary
 *        blaster fire callbacks, engine + motor loop audio, and a debris/
 *        explosion death cascade.
 *
 * Faithful 1:1 port of Tankdroid.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/tankdroid_internal.h"

/*----- (004AC490) --------------------------------------------------------*/
int __cdecl tankdroid_HandleMessage_4AC490(struct message_object *self, uint16_t eventType, void *data)
{
    int TierParam_40108C;                // eax
    float sx;                            // [esp+0h] [ebp-84h]
    float sx_4;                          // [esp+4h] [ebp-80h]
    float X;                             // [esp+8h] [ebp-7Ch]
    float X_4;                           // [esp+Ch] [ebp-78h]
    struct worldObjects_game_event *deathFx; // [esp+Ch] [ebp-78h]
    float X_4b;                          // [esp+Ch] [ebp-78h]
    float v30;                           // [esp+14h] [ebp-70h]
    int v31;                             // [esp+18h] [ebp-6Ch]
    float v32;                           // [esp+1Ch] [ebp-68h]
    int v33;                             // [esp+20h] [ebp-64h]
    float v34;                           // [esp+24h] [ebp-60h]
    int v35;                             // [esp+28h] [ebp-5Ch]
    uint8_t state;                       // [esp+2Ch] [ebp-58h]
    struct hob_node *nodeGuns;           // [esp+40h] [ebp-44h]
    struct hob_node *nodeBarrels;        // [esp+40h] [ebp-44h]
    math_matrix4x3 *m;                   // [esp+48h] [ebp-3Ch]
    math_matrix4x3 *ma;                  // [esp+48h] [ebp-3Ch]
    math_vec3 outScaled;                 // [esp+4Ch] [ebp-38h] BYREF
    math_vec3 outUnitDir;                // [esp+58h] [ebp-2Ch] BYREF
    int v43;                             // [esp+64h] [ebp-20h]
    int i;                               // [esp+68h] [ebp-1Ch]
    struct aiSys_SplineDef *splineDef;   // [esp+70h] [ebp-14h]
    char *name;                          // [esp+74h] [ebp-10h]
    struct tankdroid_def *v48;           // [esp+78h] [ebp-Ch]
    float v49;                           // [esp+7Ch] [ebp-8h]
    struct tankdroid_state *a1;          // [esp+80h] [ebp-4h]
    float t;

    a1 = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            v48 = data;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_TDROID_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FF508, TANKDROID_C_5FF4D4, 578);
            a1->def = v48;
            a1->base.inst = object_LookupAndAllocInstance_4706D7(TANKDROID_5FF53C);
            if ( !a1->base.inst )
                _assert(TDROID_INST_NEQ_NULL_5FF57C, TANKDROID_C_5FF548, 584);
            a1->base.inst->header.lodDepths = (float *)&tankdroid_LodDistances_5FF4A0;
            a1->base.pose.position.x = v48->base.base.header.spawnPosition.x;
            a1->base.pose.position.y = v48->base.base.header.spawnPosition.y;
            a1->base.pose.position.z = v48->base.base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &a1->base.pose,
                v48->base.base.header.spawnEulerXYZ.x,
                v48->base.base.header.spawnEulerXYZ.y,
                v48->base.base.header.spawnEulerXYZ.z);
            a1->base.pose.velocity.z = 0.0;
            a1->base.pose.velocity.y = 0.0;
            a1->base.pose.velocity.x = 0.0;
            v49 = (float)(1.0 / a1->base.inst->header.modelData->alpha);
            a1->scale = v49 * v48->base.base.header.scaleXYZ.x;
            X_4 = v49 * v48->base.base.header.scaleXYZ.z;
            X = v49 * v48->base.base.header.scaleXYZ.y;
            sx_4 = v49 * v48->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&a1->base.inst->part0.matrix, sx_4, X, X_4);
            math_RotateMatrixX_5686B0(&a1->base.inst->part0.matrix, v48->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&a1->base.inst->part0.matrix, v48->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&a1->base.inst->part0.matrix, v48->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &a1->base.inst->part0.matrix,
                a1->base.pose.position.x,
                a1->base.pose.position.y,
                a1->base.pose.position.z);
            self->positionPtr = &a1->base.pose.position;
            self->target = a1->base.inst;
            a1->msgGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            a1->msgGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (v48->target.faction != 1)], self);
            a1->field5C = (float)((double)a1->scale / 0.075f * -0.54f);
            a1->tnode_guns = object_FindPartByName_471C50(&a1->base.inst->header, TOPTRNS_5FF594, &a1->nodeGuns);
            if ( !a1->tnode_guns )
                _assert(TDROID_TNODE_GUNS_NEQ_NULL_5FF5D0, TANKDROID_C_5FF59C, 613);
            a1->tnode_barrels = object_FindPartByName_471C50(&a1->base.inst->header, BARRELTR_5FF5EC, &a1->nodeBarrels);
            if ( !a1->tnode_barrels )
                _assert(TDROID_TNODE_BARRELS_NEQ_NULL_5FF62C, TANKDROID_C_5FF5F8, 615);
            a1->msgGroupIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v48->target.faction != 1 ? 9 : 7], self);
            if ( v48->target.hasSecondaryGroup )
                a1->msgGroupIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (v48->target.faction != 1)], self);
            else
                a1->msgGroupIds[3] = 0xFFFF;
            a1->scaledBoundRadius = a1->base.inst->header.modelData->boundingRadius * a1->scale;
            a1->turretYaw = 0.0;
            a1->turretPitch = 0.0;
            a1->outOfCameraTicks = 0;
            a1->motorLoopActive = 0;
            a1->engineLoopActive = 0;
            aiSys_AttachToCraft_40AC10(&a1->aiVars, 0, self, (aiSys_attach_init_fn)tankdroid_OnInit_4AD304, 0);
            name = (char *)v48 + v48->base.pathNameOffset;
            if ( *name != 45 )
            {
                splineDef = l3d_FindBoxByName_4CBA48(name);
                if ( !splineDef )
                    _assert(SPLINE_NEQ_NULL_5FF680, TANKDROID_C_5FF64C, 643);
                aiMovement_BeginSplineFollow_403C70(
                    a1->aiVars,
                    splineDef,
                    (&a1->def->base.followParams.moveSpeed)[game_DifficultyIndex_705508],
                    0.0f,
                    0.0f,
                    0.0f,
                    0.0f);
                aiMovement_SetClearModeFlags_4066DC(a1->aiVars, 7, 0);
                tankdroid_StartEngineLoopSfx_4AD535(a1);
            }
            return 1;
        case MSG_EVENT_DESTROY:
            tankdroid_StopMotorLoopSfx_4AD50B(a1);
            tankdroid_StopEngineLoopSfx_4AD570(a1);
            deathFx = &a1->def->base.base.deathFx;
            TierParam_40108C = ai_GetTierParam_40108C(a1->aiVars);
            ai_ReleaseLevelObjectSlot_401718(a1->aiVars, TierParam_40108C <= 0, &a1->def->base.base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&a1->aiVars);
            object_DisposeInstance_4710E0(&a1->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            t = *(float *)data;
            X_4b = t * 4.0f;
            tankdroid_TickBarrelRecoil_4ADE82(a1, X_4b);
            state = a1->state;
            switch ( state )
            {
                case TDROID_STATE_IDLE:
                    a1->state = TDROID_STATE_TRACKING;
                    goto LABEL_24;
                case TDROID_STATE_TRACKING:
LABEL_24:
                    l3d_RaycastSplineNodeList_4CC520(&a1->base.pose.position.x, t, a1->def->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(a1->aiVars, t);
                    tankdroid_TickTargetAcquisition_4AD7AE(a1, t);
                    tankdroid_TickTurretAim_4AD8FD(a1, t);
                    tankdroid_TickFireBehaviors_4AD7FE(a1, t);
                    break;
                case TDROID_STATE_DYING:
                    v43 = rand() % 2 + 3;
                    for ( i = 0; i < v43; ++i )
                    {
                        sx = a1->scaledBoundRadius / 2.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, sx, 90, 0, 0);
                        outScaled.x = outScaled.x + a1->base.pose.position.x;
                        outScaled.y = outScaled.y + a1->base.pose.position.y;
                        outScaled.z = outScaled.z + a1->base.pose.position.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                        v35 = rand() & 0x7F;
                        v34 = (float)(fabs((v35 - 64.0f) / (double)320.0f) + 0.2000000029802322);
                        v33 = rand() & 0x7F;
                        v32 = (float)(fabs((v33 - 64.0f) / (double)91.428574f) + 0.6000000238418579);
                        v31 = rand() & 0x7F;
                        v30 = (float)(fabs((v31 - 64.0f) / (double)12.8f) + 27.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v30, v32, v34);
                    }
                    sfxJens_SpawnWaterMistEmitter_483197(&a1->base.pose.position, 0xFFFFu, 1.0f, 0.7f, 1.2f, 0.5f);
                    X = 10.0f * a1->scale;
                    sx_4 = 8.0f * a1->scale;
                    shadows_SpawnStaticDecal_488456(&a1->base.pose, sx_4, X, 0xCu);
                    X_4 = a1->scaledBoundRadius * 5.0f;
                    explosions_SpawnFireBurstSized_4C300B(&a1->base.pose.position, X_4);
                    weapons_SpawnDeathLight_4C3C64(&a1->base.pose.position);
                    tankdroid_PlayDeathExplosionSfx_4AD4BB(&a1->base.pose);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
            }
            if ( l3d_IsActiveCameraInRangeOf_4CC03B(&a1->base.pose.position) )
            {
                a1->outOfCameraTicks = 0;
            }
            else if ( ++a1->outOfCameraTicks > 20 )
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(a1->aiVars);
            return 1;
        case MSG_EVENT_RENDER:
            m = &a1->tnode_guns->matrix;
            nodeGuns = a1->nodeGuns;
            math_SetIdentity_568550(m);
            if ( (nodeGuns->flags & 1) != 0 )
                math_TranslateMatrix_568580(m, -nodeGuns->translate.x, -nodeGuns->translate.y, -nodeGuns->translate.z);
            if ( (nodeGuns->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, nodeGuns->scale.x, nodeGuns->scale.y, nodeGuns->scale.z);
            if ( (nodeGuns->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &nodeGuns->quat);
            math_RotateMatrixY_568790(m, a1->turretYaw);
            if ( (nodeGuns->flags & 8) != 0 && (nodeGuns->flags & 1) != 0 )
            {
                math_TranslateMatrix_568580(
                    m,
                    nodeGuns->altTranslate.x + nodeGuns->translate.x,
                    nodeGuns->altTranslate.y + nodeGuns->translate.y,
                    nodeGuns->altTranslate.z + nodeGuns->translate.z);
            }
            else if ( (nodeGuns->flags & 8) == 0 || (nodeGuns->flags & 1) != 0 )
            {
                if ( (nodeGuns->flags & 1) != 0 )
                    math_TranslateMatrix_568580(m, nodeGuns->translate.x, nodeGuns->translate.y, nodeGuns->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(m, nodeGuns->altTranslate.x, nodeGuns->altTranslate.y, nodeGuns->altTranslate.z);
            }
            ma = &a1->tnode_barrels->matrix;
            nodeBarrels = a1->nodeBarrels;
            math_SetIdentity_568550(ma);
            if ( (nodeBarrels->flags & 1) != 0 )
                math_TranslateMatrix_568580(ma, -nodeBarrels->translate.x, -nodeBarrels->translate.y, -nodeBarrels->translate.z);
            if ( (nodeBarrels->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(ma, nodeBarrels->scale.x, nodeBarrels->scale.y, nodeBarrels->scale.z);
            if ( (nodeBarrels->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(ma, &nodeBarrels->quat);
            math_TranslateMatrix_568580(ma, 0.0, 0.0, -a1->recoilOffset * 1.2f);
            math_RotateMatrixX_5686B0(ma, a1->turretPitch);
            if ( (nodeBarrels->flags & 8) != 0 && (nodeBarrels->flags & 1) != 0 )
            {
                math_TranslateMatrix_568580(
                    ma,
                    nodeBarrels->altTranslate.x + nodeBarrels->translate.x,
                    nodeBarrels->altTranslate.y + nodeBarrels->translate.y,
                    nodeBarrels->altTranslate.z + nodeBarrels->translate.z);
            }
            else if ( (nodeBarrels->flags & 8) == 0 || (nodeBarrels->flags & 1) != 0 )
            {
                if ( (nodeBarrels->flags & 1) != 0 )
                    math_TranslateMatrix_568580(ma, nodeBarrels->translate.x, nodeBarrels->translate.y, nodeBarrels->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(
                    ma,
                    nodeBarrels->altTranslate.x,
                    nodeBarrels->altTranslate.y,
                    nodeBarrels->altTranslate.z);
            }
            if ( a1->motorLoopActive )
                snd_Update3DSource_58A620(&a1->audioMotor, &a1->base.pose.position, &a1->base.pose.velocity, 0x64u);
            math_BuildMatrix4x3FromPose_46F260(&a1->base.inst->part0.matrix, &a1->base.pose, a1->scale);
            object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &a1->base.inst->header, &a1->base.pose.position, a1->scaledBoundRadius);
            return 1;
        case MSG_EVENT_HIT:
            if ( ai_GetTierParam_40108C(a1->aiVars) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(data);
                tankdroid_PlayHitSfx_4AD4E3(&a1->base.pose);
                if ( ai_GetFaction_4019AF(a1->aiVars) == 1 && !game_CutsceneActive_7041CF )
                    ((void (__cdecl *)(int))nop_NonArcadeHook_48AEEF)(500); /* the call site pushes 500; the hook ignores it */
                if ( ai_SubtractTierParam_4010BD(a1->aiVars, ((struct damage_event *)data)->damageAmount) <= 0 )
                {
                    a1->state = TDROID_STATE_DYING;
                    message_RemoveFromGroup_46D679(a1->msgGroupIds[0], self);
                    message_RemoveFromGroup_46D679(a1->msgGroupIds[1], self);
                    message_RemoveFromGroup_46D679(a1->msgGroupIds[2], self);
                    if ( a1->msgGroupIds[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(a1->msgGroupIds[3], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        a1->def->base.base.deathFx.flagId,
                        a1->def->base.base.deathFx.flagValue,
                        a1->def->base.base.deathFx.counterAId,
                        a1->def->base.base.deathFx.counterADelta,
                        a1->def->base.base.deathFx.counterBId,
                        a1->def->base.base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(a1->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                    tankdroid_StopMotorLoopSfx_4AD50B(a1);
                    tankdroid_StopEngineLoopSfx_4AD570(a1);
                }
            }
            if ( ((struct damage_event *)data)->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(((struct damage_event *)data)->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, (struct ai_event7_relay_payload *)data);
            return 1;
        case MSG_EVENT_COMMAND:
        {
            char v29 = *((char *)data + 24);
            if ( v29 == 1 )
            {
                /* Payload bytes, not dword slots: 0x4AD188 `8a 42 08
                 * mov al,[edx+8]`, 0x4AD18F `8a 51 0a`, 0x4AD196
                 * `8a 48 09`. The pseudocode export strips the decompiler's
                 * element casts, so `*(data + 9)` was transcribed as an int
                 * index and read 27 bytes past the 25-byte payload. */
                aiMovement_RequestPathSwitch_40667C(
                    a1->aiVars,
                    *(const float *)data,
                    *((const uint8_t *)data + 9),
                    *((const uint8_t *)data + 10),
                    *((const uint8_t *)data + 8),
                    *((int *)data + 1));
            }
            else if ( v29 == 8 && ai_GetTierParam_40108C(a1->aiVars) > 0 )
            {
                message_RemoveFromGroup_46D679(a1->msgGroupIds[1], self);
                a1->msgGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (*(int *)data != 1)], self);
                message_RemoveFromGroup_46D679(a1->msgGroupIds[2], self);
                a1->msgGroupIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[*(int *)data != 1 ? 9 : 7], self);
                if ( a1->msgGroupIds[3] != 0xFFFF )
                {
                    message_RemoveFromGroup_46D679(a1->msgGroupIds[3], self);
                    if ( a1->def->target.hasSecondaryGroup )
                        a1->msgGroupIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (*(int *)data != 1)], self);
                }
                ai_SetFaction_401954(a1->aiVars, *(int *)data);
            }
            return 1;
        }
        default:
            return 1;
    }
}

/*----- (004AD304) --------------------------------------------------------*/
void __cdecl tankdroid_OnInit_4AD304(struct message_object *self)
{
    struct tankdroid_state *tdroid;      // [esp+0h] [ebp-8h]
    struct tankdroid_def *def;           // [esp+4h] [ebp-4h]

    tdroid = self->vars;
    def = tdroid->def;
    tdroid->state = TDROID_STATE_IDLE;
    tdroid->recoilTime = 1.0f;
    tdroid->recoilOffset = 0.0f;
    tdroid->trackingSpeed = (&tdroid->def->cones.trackingSpeed)[game_DifficultyIndex_705508];
    if ( !(tdroid->trackingSpeed > 0.0f) )
        _assert(TDROID_TRACKINGSPEED_GT_ZERO_5FF6C4, TANKDROID_C_5FF690, 163);
    ai_LoadOrCacheTierParam_401000(tdroid->aiVars, &tdroid->def->base.base.hitPoints, &tdroid->def->base.base.header);
    ai_BeginTargetSearch_4019BE(
        tdroid->aiVars,
        (&tdroid->def->cones.angleDegPrim)[game_DifficultyIndex_705508],
        (&tdroid->def->cones.rangePrim)[game_DifficultyIndex_705508],
        (&tdroid->def->cones.angleDegSec)[game_DifficultyIndex_705508],
        (&tdroid->def->cones.rangeSec)[game_DifficultyIndex_705508]);
    ai_RegisterBehaviorCallback_402761(
        tdroid->aiVars,
        def->fireCallback.intervalBase,
        def->fireCallback.intervalAfterTrigger,
        def->fireCallback.maxCounter,
        def->fireCallback.intervalJitterScale,
        tankdroid_PrimaryFireCallback_4AD59D,
        0,
        10.0f,
        15.0f,
        0.0f);
    ai_RegisterBehaviorCallback_402761(
        tdroid->aiVars,
        def->fireCallback.intervalBase,
        def->fireCallback.intervalAfterTrigger,
        def->fireCallback.maxCounter,
        def->fireCallback.intervalJitterScale,
        tankdroid_SecondaryFireCallback_4AD797,
        1,
        10.0f,
        15.0f,
        0.0f);
    ai_SetFaction_401954(tdroid->aiVars, tdroid->def->target.faction);
}

/*----- (004AD4BB) --------------------------------------------------------*/
void __cdecl tankdroid_PlayDeathExplosionSfx_4AD4BB(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.7f, 0, 33, 0x7Du, 0x50u);
}

/*----- (004AD4E3) --------------------------------------------------------*/
void __cdecl tankdroid_PlayHitSfx_4AD4E3(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.5f, 0, 42, 0x7Du, 0x50u);
}

/*----- (004AD50B) --------------------------------------------------------*/
void __cdecl tankdroid_StopMotorLoopSfx_4AD50B(struct tankdroid_state *self)
{
    if ( self->motorLoopActive == 1 )
    {
        self->motorLoopActive = 0;
        snd_StopSource_58ADA8(&self->audioMotor);
    }
}

/*----- (004AD535) --------------------------------------------------------*/
void __cdecl tankdroid_StartEngineLoopSfx_4AD535(struct tankdroid_state *self)
{
    self->engineLoopActive = 1;
    snd_StartLoopSource3D_58AD55(
        &self->audioEngine,
        &self->base.pose.position,
        &self->base.pose.velocity,
        12.0f,
        0.5f,
        15,
        59,
        1u,
        0x78u,
        0);
}

/*----- (004AD570) --------------------------------------------------------*/
void __cdecl tankdroid_StopEngineLoopSfx_4AD570(struct tankdroid_state *self)
{
    if ( self->engineLoopActive == 1 )
    {
        self->engineLoopActive = 0;
        snd_StopSource_58ADA8(&self->audioEngine);
    }
}

/*----- (004AD59D) --------------------------------------------------------*/
int __cdecl tankdroid_PrimaryFireCallback_4AD59D(struct message_object *self, int aiContext)
{
    return tankdroid_FireWeaponWorker_4AD5B4(self, aiContext, 0);
}

/*----- (004AD5B4) --------------------------------------------------------*/
int __cdecl tankdroid_FireWeaponWorker_4AD5B4(struct message_object *self, int aiContext, int isSecondary)
{
    float maxAngleSec;                   // [esp+0h] [ebp-60h]
    struct weapons_ProjectileCommand cmd; // [esp+4h] [ebp-5Ch] BYREF
    uint16_t a1;                         // [esp+24h] [ebp-3Ch]
    struct tankdroid_state *position;    // [esp+28h] [ebp-38h]
    math_pose dst;              // [esp+2Ch] [ebp-34h] BYREF
    float guidedTargetMsgIdAsFloat;      // [esp+5Ch] [ebp-4h] BYREF

    (void)aiContext;
    position = self->vars;
    if ( isSecondary )
    {
        object_GetAnchorTransform_471F3F(position->base.inst, aB_10, 0, &dst.position, 0, 0);
        maxAngleSec = position->def->aimMaxTurnDeg[game_DifficultyIndex_705508];
        if ( maxAngleSec < 0.0f || maxAngleSec > 0.0f )
            ai_TurnAxesTowardTarget_402B49(position->aiVars, &dst, 10.0f, maxAngleSec);
        if ( ai_TestForwardLineForFactionHit_403509(position->aiVars, &dst.position, 1, &guidedTargetMsgIdAsFloat) == 1 )
        {
            ai_FireProjectile_402A26(
                position->aiVars,
                WPN_TYPE_LASER_VARIANT_2,
                &dst,
                &tankdroid_SecondaryProjectileScale_5FF4C8,
                1u,
                10.0f,
                guidedTargetMsgIdAsFloat);
            snd_PlayOneShot3D_58A6E3(0, &position->base.pose.position, &position->base.pose.velocity, 10.0f, 0.1f, 0, 29, 0x78u, 0x28u);
        }
    }
    else
    {
        object_GetAnchorTransform_471F3F(position->base.inst, aA_9, 0, &dst.position, 0, 0);
        if ( ai_TestForwardLineForFactionHit_403509(position->aiVars, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
        {
            cmd.value = (float)((10.0f + (double)(&position->def->cones.rangeSec)[game_DifficultyIndex_705508]) * 0.25f);
            cmd.mode = 0;
            if ( cmd.value > 50.0f )
                cmd.value = 50.0f;
            cmd.command = 2;
            position->recoilTime = 0.0f;
            a1 = ai_FireProjectile_402A26(
                     position->aiVars,
                     WPN_TYPE_LASER_VARIANT_2,
                     &dst,
                     &tankdroid_PrimaryProjectileScale_5FF4B8,
                     1u,
                     10.0f,
                     guidedTargetMsgIdAsFloat);
            message_PingTarget_46D80A(a1, MSG_EVENT_PROJECTILE_COMMAND, &cmd);
            snd_PlayOneShot3D_58A6E3(0, &position->base.pose.position, &position->base.pose.velocity, 10.0f, 0.3f, 0, 13, 0x7Du, 0x28u);
        }
    }
    return 0;
}

/*----- (004AD797) --------------------------------------------------------*/
int __cdecl tankdroid_SecondaryFireCallback_4AD797(struct message_object *self, int aiContext)
{
    return tankdroid_FireWeaponWorker_4AD5B4(self, aiContext, 1);
}

/*----- (004AD7AE) --------------------------------------------------------*/
void __cdecl tankdroid_TickTargetAcquisition_4AD7AE(struct tankdroid_state *self, float dt)
{
    if ( ai_PickTargetFromCategories_401A6A(
             self->aiVars,
             self->def->target.primaryTargetCategory,
             self->def->target.secondaryTargetCategory,
             dt) )
    {
        self->state = TDROID_STATE_TRACKING;
    }
}

/*----- (004AD7FE) --------------------------------------------------------*/
void __cdecl tankdroid_TickFireBehaviors_4AD7FE(struct tankdroid_state *self, float dt)
{
    math_matrix4x3 m;                    // [esp+8h] [ebp-60h] BYREF
    math_vec3 v3[4];                     // [esp+38h] [ebp-30h] BYREF

    if ( ai_HasValidTarget_40217A(self->aiVars) == 1 )
    {
        memcpy(v3, &self->base.pose, sizeof(v3));
        math_SetRotationMatrixX_568740(&m, self->turretPitch);
        math_RotateMatrixY_568790(&m, self->turretYaw);
        math_TransformPoint_568950(&m, &v3[1], &self->base.pose.axisX);
        math_TransformPoint_568950(&m, &v3[2], &self->base.pose.axisY);
        if ( ai_TargetInSecondaryCone_402230(self->aiVars) == 1 )
            ai_TickBehaviorCallbackByIdx_4029DF(self->aiVars, dt, 0, 0);
        if ( ai_TargetInCustomCone_40242D(self->aiVars, 80.0f, self->def->aimMaxTurnDeg[game_DifficultyIndex_705508]) == 1 )
            ai_TickBehaviorCallbackByIdx_4029DF(self->aiVars, dt, 0, 1);
        memcpy(&self->base.pose, v3, 0x30u);
    }
}

/*----- (004AD8FD) --------------------------------------------------------*/
void __cdecl tankdroid_TickTurretAim_4AD8FD(struct tankdroid_state *self, float dt)
{
    double v2;                           // st7
    double v3;                           // st7
    double v4;                           // st7
    double v5;                           // st7
    float x;                             // [esp+0h] [ebp-138h]
    float xb;                            // [esp+0h] [ebp-138h]
    math_vec3 a1;                        // [esp+4h] [ebp-134h] BYREF
    math_quat v11;                       // [esp+10h] [ebp-128h] BYREF
    math_matrix4x3 m;                    // [esp+20h] [ebp-118h] BYREF
    math_vec3 v13;                       // [esp+50h] [ebp-E8h] BYREF
    math_vec3 a2;                        // [esp+5Ch] [ebp-DCh] BYREF
    float v15;                           // [esp+68h] [ebp-D0h]
    math_vec3 axis;                      // [esp+6Ch] [ebp-CCh] BYREF
    math_quat q;                         // [esp+78h] [ebp-C0h] BYREF
    math_matrix4x3 matrix;               // [esp+88h] [ebp-B0h] BYREF
    math_vec3 a3;                        // [esp+B8h] [ebp-80h] BYREF
    math_vec3 dst;                       // [esp+C4h] [ebp-74h] BYREF
    math_matrix4x3 result;               // [esp+D0h] [ebp-68h] BYREF
    math_vec3 *src;                      // [esp+100h] [ebp-38h]
    math_pose v23;                       // [esp+104h] [ebp-34h] BYREF
    float degrees;                       // [esp+134h] [ebp-4h]

    if ( ai_HasValidTarget_40217A(self->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(self->aiVars) == 1 )
    {
        src = (math_vec3 *)ai_GetTargetGroupPosition_402549(self->aiVars, &v23);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &self->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&result, &matrix);
        math_TransformPoint_568950(&result, src, &dst);
        dst.y = dst.y - self->field5C;
        math_Vec3NormalizeTo_568AC0(&a3, &dst);
        math_SetRotationMatrixX_568740(&matrix, self->turretPitch);
        math_RotateMatrixY_568790(&matrix, self->turretYaw);
        math_TransformPoint_568950(&matrix, &tankdroid_ForwardAxis_5FF4A8, &dst);
        x = (float)math_Vec3Dot_568B00(&dst, &a3);
        v2 = math_Acos_568110(x) * 57.29578f;
        degrees = (float)v2;
        if ( !(v2 > (double)0.001f) )
        {
            tankdroid_StopMotorLoopSfx_4AD50B(self);
        }
        else
        {
            if ( degrees > 10.0f )
                tankdroid_StartMotorLoopSfx_4ADE3B(self);
            if ( !((double)dt * 30.0f * self->trackingSpeed >= degrees) )
                degrees = (float)((double)dt * 30.0f * self->trackingSpeed);
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0f;
            axis.z = a3.z;
            v3 = tankdroid_SignedYawXZ_4ADD33(&tankdroid_ForwardAxis_5FF4A8, &axis);
            degrees = (float)v3;
            math_SetRotationMatrixY_568820(&matrix, (float)-v3);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0f;
            self->turretYaw = degrees;
            self->turretPitch = (float)tankdroid_SignedPitchY_4ADDD8(&tankdroid_ForwardAxis_5FF4A8, &axis);
            if ( self->turretPitch > 35.0f )
                self->turretPitch = 35.0f;
            else if ( !(self->turretPitch >= -10.0f) )
                self->turretPitch = -10.0f;
        }
    }
    else
    {
        math_SetRotationMatrixX_568740(&m, self->turretPitch);
        math_RotateMatrixY_568790(&m, self->turretYaw);
        math_TransformPoint_568950(&m, &tankdroid_ForwardAxis_5FF4A8, &a2);
        xb = (float)math_Vec3Dot_568B00(&tankdroid_ForwardAxis_5FF4A8, &a2);
        v4 = math_Acos_568110(xb) * 57.29578f;
        v15 = (float)v4;
        if ( !(v4 > (double)0.001f) )
        {
            tankdroid_StopMotorLoopSfx_4AD50B(self);
        }
        else
        {
            if ( v15 > 10.0f )
                tankdroid_StartMotorLoopSfx_4ADE3B(self);
            if ( !((double)dt * 30.0f * self->trackingSpeed >= v15) )
                v15 = (float)((double)dt * 30.0f * self->trackingSpeed);
            math_Vec3Cross_568B20(&a1, &a2, &tankdroid_ForwardAxis_5FF4A8);
            math_Vec3Normalize_568A80(&a1);
            math_QuatFromUnitAxisAngle_568CE0(&v11, &a1, v15);
            math_QuatRotateVector_568D90(&v11, &a2, &v13);
            a1.x = v13.x;
            a1.y = 0.0f;
            a1.z = v13.z;
            v5 = tankdroid_SignedYawXZ_4ADD33(&tankdroid_ForwardAxis_5FF4A8, &a1);
            v15 = (float)v5;
            math_SetRotationMatrixY_568820(&m, (float)-v5);
            math_TransformPoint_568950(&m, &v13, &a1);
            a1.x = 0.0f;
            self->turretYaw = v15;
            self->turretPitch = (float)tankdroid_SignedPitchY_4ADDD8(&tankdroid_ForwardAxis_5FF4A8, &a1);
        }
    }
}

/*----- (004ADD33) --------------------------------------------------------*/
double __cdecl tankdroid_SignedYawXZ_4ADD33(math_vec3 *a, math_vec3 *b)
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
    a2.y = 0.0f;
    a3 = *b;
    a3.y = 0.0f;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    if ( !(a1.y >= 0.0f) )
        return -x;
    else
        return x;
}

/*----- (004ADDD8) --------------------------------------------------------*/
double __cdecl tankdroid_SignedPitchY_4ADDD8(math_vec3 *a, math_vec3 *b)
{
    float v3;                            // [esp+0h] [ebp-Ch]
    float v4;                            // [esp+4h] [ebp-8h]
    float xa;                            // [esp+8h] [ebp-4h]
    float x;                             // [esp+8h] [ebp-4h]

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if ( b->y > 0.0f )
        return -x;
    else
        return x;
}

/*----- (004ADE3B) --------------------------------------------------------*/
void __cdecl tankdroid_StartMotorLoopSfx_4ADE3B(struct tankdroid_state *self)
{
    if ( !self->motorLoopActive )
    {
        self->motorLoopActive = 1;
        snd_StartLoopSource3D_58AD55(
            &self->audioMotor,
            &self->base.pose.position,
            &self->base.pose.velocity,
            8.0f,
            0.1f,
            7,
            74,
            1u,
            0x6Eu,
            0x28u);
    }
}

/*----- (004ADE82) --------------------------------------------------------*/
void __cdecl tankdroid_TickBarrelRecoil_4ADE82(struct tankdroid_state *self, float dt)
{
    if ( !(self->recoilTime >= 1.0f) )
    {
        self->recoilTime = self->recoilTime + dt;
        if ( !(self->recoilTime > 1.0f) )
        {
            if ( self->recoilTime >= 0.2f )
                self->recoilOffset = (float)(1.0f - ((double)self->recoilTime - 0.2f) * 1.25f);
            else
                self->recoilOffset = (float)((double)self->recoilTime * 5.0f);
        }
        else
        {
            self->recoilTime = 1.0f;
            self->recoilOffset = 0.0f;
        }
    }
}
