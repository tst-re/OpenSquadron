/**
 * @file powerGenerator.c
 * @brief Faithful 1:1 port of PowerGenerator.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\PowerGenerator.c) -- the
 *        destructible Imperial power-generator prop with 8 cannonball HP slots,
 *        an energy beam, an ambient loop source, per-node HOB transform rebuild
 *        and a disintegration sequence.
 *
 * x87 sequences that keep intermediates on the FPU stack are written with
 * double intermediates and a single (float) rounding at each store. The FX
 * descriptor handed to sfxObj_SpawnDetachedPart_4876B9 is one contiguous
 * int[12] buffer written with the original float bit patterns; the anchor-name
 * buffer is a single char buffer with an in-place digit increment.
 *
 * Event payloads: INIT pgen_node_def *, TICK float * (dt), RENDER
 * hal_scene_view *, HIT damage_event *, 7 ai_event7_relay_payload *,
 * PART_EXPIRED {u16 msgId; vec3 worldPos @+4}.
 */

#include "internal/powerGenerator_internal.h"

/*----- (004A10E0) --------------------------------------------------------*/
int __cdecl powerGenerator_HandleMessage_4A10E0(struct message_object *self, uint16_t eventType, void *data)
{
    uint16_t flagWord;                           // ax
    int v50;                                     // [esp+18h] [ebp-10Ch]
    int v51;                                     // [esp+28h] [ebp-FCh]
    uint8_t state;                               // [esp+14h] [ebp-110h]
    /* 48 bytes of frame (ebp-F8h .. ebp-C8h), not 12: the anchor query fills
     * dst[0..2]. Every consumer below only reads the origin. */
    math_vec3 dst[3];                            // [esp+2Ch] [ebp-F8h] BYREF
    int v53[12];                                 // [esp+5Ch] [ebp-C8h] BYREF (aliased FX descriptor)
    int v64 = 0;                                 // [esp+90h] [ebp-94h]
    const char *v65;                             // [esp+94h] [ebp-90h]
    struct damage_event *projectileData;         // [esp+98h] [ebp-8Ch]
    int v67;                                     // [esp+9Ch] [ebp-88h]
    struct hob_node *nodeBase;                   // [esp+A0h] [ebp-84h]
    struct hal_scene_view *view;                 // [esp+A4h] [ebp-80h]
    math_matrix4x3 *m;                           // [esp+A8h] [ebp-7Ch]
    int j;                                       // [esp+ACh] [ebp-78h]
    math_vec3 scaleXYZ;                          // [esp+B0h] [ebp-74h] BYREF
    float v73;                                   // [esp+BCh] [ebp-68h]
    float v74;                                   // [esp+C0h] [ebp-64h]
    float v75[12];                               // [esp+C4h] [ebp-60h] BYREF
    char Buffer[16];                             // [esp+F4h] [ebp-30h] BYREF
    uint8_t v77[4];                              // [esp+100h] [ebp-24h] BYREF
    struct pgen_node_def *v78;                   // [esp+104h] [ebp-20h]
    int i;                                       // [esp+108h] [ebp-1Ch]
    char Destination[16];                        // [esp+10Ch] [ebp-18h] BYREF (aliased anchor-name buffer)
    float v83;                                   // [esp+11Ch] [ebp-8h]
    struct pgen_state *vars;                     // [esp+120h] [ebp-4h]

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            v78 = data;
            self->vars = gsys_Malloc_5846F0(0x214u, 0);
            vars = self->vars;
            flagWord = self->flagWord;
            HIBYTE(flagWord) |= 1u;
            self->flagWord = flagWord;
            vars->initData = v78;
            vars->base.inst = object_LookupAndAllocInstance_4706D7(v78->base.header.objCfg.instanceName);
            if ( !vars->base.inst )
                _assert(PGEN_INST_NEQ_NULL_5FE8CC, POWER_GENERATOR_C_5FE894, 202);
            vars->binst = object_LookupAndAllocInstance_4706D7(ENGYBEAM_5FE8E0);
            if ( !vars->binst )
                _assert(PGEN_BINST_NEQ_NULL_5FE924, POWER_GENERATOR_C_5FE8EC, 204);
            object_SetFlags_471D89(&vars->binst->header, 0, 0x10000u, 0);
            vars->base.pose.position.x = v78->base.header.spawnPosition.x;
            vars->base.pose.position.y = v78->base.header.spawnPosition.y;
            vars->base.pose.position.z = v78->base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &vars->base.pose,
                v78->base.header.spawnEulerXYZ.x,
                v78->base.header.spawnEulerXYZ.y,
                v78->base.header.spawnEulerXYZ.z);
            vars->base.pose.velocity.z = 0.0f;
            vars->base.pose.velocity.y = 0.0f;
            vars->base.pose.velocity.x = 0.0f;
            v83 = 1.0f / vars->base.inst->header.modelData->alpha;
            vars->uniformScale = v83 * v78->base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(
                &vars->base.inst->part0.matrix,
                v83 * v78->base.header.scaleXYZ.x,
                v83 * v78->base.header.scaleXYZ.y,
                v83 * v78->base.header.scaleXYZ.z);
            math_RotateMatrixX_5686B0(&vars->base.inst->part0.matrix, v78->base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&vars->base.inst->part0.matrix, v78->base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&vars->base.inst->part0.matrix, v78->base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &vars->base.inst->part0.matrix,
                vars->base.pose.position.x,
                vars->base.pose.position.y,
                vars->base.pose.position.z);
            self->positionPtr = &vars->base.pose.position;
            self->target = vars->base.inst;
            vars->partBase = object_FindPartByName_471C50(&vars->base.inst->header, BASE_5FE938, &vars->nodeBase);
            vars->partMainTrns = object_FindPartByName_471C50(&vars->base.inst->header, MAINTRNS_5FE940, &vars->nodeMainTrns);
            vars->partTopTop = object_FindPartByName_471C50(&vars->base.inst->header, TOP_TOP_5FE94C, &vars->nodeTopTop);
            strcpy(Destination, CB_TRNS1_5FE954);
            for ( i = 0; i < 8; ++i )
            {
                vars->partCannonball[i] = object_FindPartByName_471C50(
                    &vars->base.inst->header, Destination, &vars->nodeCannonball[i]);
                ++Destination[7];
            }
            strcpy(Destination, CB1_5FE960);
            for ( i = 0; i < 8; ++i )
            {
                vars->followerAnchorMsgIds[i] = message_AttachFollowerAnchor_46F18B(self->Id, Destination, 0);
                ++Destination[2];
            }
            object_GetAnchorTransform_471F3F(vars->base.inst, _03_5FE964, 0, &vars->energyBeamXform.position, 0, 0);
            vars->energyBeamXform.axisY.x = -vars->energyBeamXform.axisY.x;
            vars->energyBeamXform.axisY.y = -vars->energyBeamXform.axisY.y;
            vars->energyBeamXform.axisY.z = -vars->energyBeamXform.axisY.z;
            vars->energyBeamScale.x = 1.8f * vars->uniformScale;
            vars->energyBeamScale.y = 1.5f;
            vars->energyBeamScale.z = 1.8f * vars->uniformScale;
            vars->messageGroupIds[2] = message_AddToGroupSorted_46D459(
                message_GroupIds_7071A0[v78->factionId != 1 ? 9 : 7], self);
            if ( v78->reAllegianceFlag )
                vars->messageGroupIds[3] = message_AddToGroupSorted_46D459(
                    message_GroupIds_7071A0[13 - (v78->factionId != 1)], self);
            else
                vars->messageGroupIds[3] = (uint16_t)-1;
            vars->messageGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            if ( v78->factionId == 1 )
                v50 = 19;
            else
                v50 = (v78->factionId != 0) + 20;
            vars->messageGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v50], self);
            vars->boundRadius = vars->base.inst->header.modelData->boundingRadius * vars->uniformScale;
            vars->yawMainTrns = 0.0f;
            vars->yawCounter = 0.0f;
            vars->yawCannonballs = 0.0f;
            vars->disintegratePhase = 0.0f;
            vars->disintegrateSmoothed = 0.0f;
            vars->debrisPartMsgIds[1] = (uint16_t)-1;
            vars->debrisPartMsgIds[0] = (uint16_t)-1;
            vars->expiredDebrisMsgIds[1] = (uint16_t)-1;
            vars->expiredDebrisMsgIds[0] = (uint16_t)-1;
            vars->destroyedPhase = 0;
            vars->destroyedCount = 0;
            vars->outOfCameraTimer = 0;
            vars->audioActiveFlag = 1;
            snd_StartLoopSource3D_58AD55(
                &vars->audioState,
                &vars->base.pose.position,
                &vars->base.pose.velocity,
                14.0f, 0.60000002f, 7, 20, 1u, 0x7Fu, 0x3Cu);
            if ( game_CutsceneActive_7041CF )
            {
                vars->state = 0;
                if ( l3d_CutsceneExtrpFlag_704200 )
                {
                    for ( i = 0; i < 7; ++i )
                    {
                        vars->cannonballHp[i] = -1;
                        qmemcpy(v77, "cb", 2);
                        v77[2] = (uint8_t)(i + 49);
                        v77[3] = 0;
                        /* Payload type: struct sfxObj_detach_init_args (0x30), seeded here and completed by sfxObj_SpawnDetachedPart_4876B9. */
                        sfxObj_SetDefaultDetachArgs_487627(v75);
                        v75[6] = 0.0f;
                        sprintf(Buffer, "cb_trns%d", i + 1);
                        sfxObj_SpawnDetachedPart_4876B9(v75, self, Buffer);
                        message_DestroyObject_46E051(vars->followerAnchorMsgIds[i]);
                        vars->followerAnchorMsgIds[i] = (uint16_t)-1;
                    }
                    vars->cannonballHp[7] = 1;
                    vars->destroyedCount = 7;
                }
            }
            else
            {
                aiSys_AttachToCraft_40AC10(&vars->aiHandle, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))powerGenerator_AiInitCallback_4A2B81, 0);
            }
            sfxHolger_BindCraftGlows_4815A1(&vars->glowAnim, vars->base.inst);
            return 1;
        case MSG_EVENT_DESTROY:
            if ( vars->audioActiveFlag == 1 )
            {
                vars->audioActiveFlag = 0;
                snd_StopSource_58ADA8(&vars->audioState);
            }
            if ( !game_CutsceneActive_7041CF )
            {
                ai_ReleaseLevelObjectSlot_401718(
                    vars->aiHandle,
                    vars->state == 1,
                    &vars->initData->base.header,
                    0,
                    &vars->initData->base.deathFx);
                aiSys_DetachAiVars_40B096(&vars->aiHandle);
            }
            sfxHolger_FreeGlowAnchor_481B7B(&vars->glowAnim);
            object_DisposeInstance_4710E0(&vars->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            v74 = *(float *)data;
            sfxJens_TickCalamariAmbientDrips_485B34();
            state = vars->state;
            if ( state )
            {
                if ( state == 1 )
                {
                    /* 0x4A194B: dt / 1.5f + phase on the x87 stack, one float store. */
                    vars->disintegratePhase = (float)((double)v74 / (double)1.5f + (double)vars->disintegratePhase);
                    if ( vars->disintegratePhase > 1.0f )
                        vars->disintegratePhase = 1.0f;
                    vars->disintegrateSmoothed = math_SmoothStep_43D9C4(vars->disintegratePhase);
                    /* 0x4A19A4: rate * dt * 30.0f * (1.0f - smoothed) in double, one float store. */
                    v73 = (float)((double)vars->initData->rotationRate * (double)v74 * (double)30.0f
                                  * ((double)1.0f - (double)vars->disintegrateSmoothed));
                    /* 0x4A19D7: the fmod arguments are the unrounded double sums. */
                    vars->yawCounter = (float)fmod((double)vars->yawCounter + (double)v73, 360.0);
                    vars->yawMainTrns = (float)fmod((double)vars->yawMainTrns - (double)v73, 360.0);
                    if ( vars->expiredDebrisMsgIds[0] != 0xFFFF )
                    {
                        vars->streamAnchorPos[0].y = vars->streamAnchorPos[0].y - 6.0f;
                        powerGenerator_BurstStreamFx_4A2C13(vars, 0);
                    }
                    if ( vars->expiredDebrisMsgIds[1] != 0xFFFF )
                        powerGenerator_BurstStreamFx_4A2C13(vars, 1u);
                    if ( vars->destroyedPhase == 2 )
                        goto LABEL_42;
                }
            }
            else
            {
                /* 0x4A18AA: rate * dt * 30.0f in double, one float store. */
                v73 = (float)((double)vars->initData->rotationRate * (double)v74 * (double)30.0f);
                /* 0x4A18CC..0x4A1940: the fmod arguments are the unrounded double sums. */
                vars->yawCounter = (float)fmod((double)vars->yawCounter + (double)v73, 360.0);
                vars->yawMainTrns = (float)fmod((double)vars->yawMainTrns - (double)v73, 360.0);
                vars->yawCannonballs = (float)fmod((double)2.0f * (double)v73 + (double)vars->yawCannonballs, 360.0);
            }
            if ( vars->initData->destroyOutOfCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) )
            {
                if ( ++vars->outOfCameraTimer > 20 )
                {
LABEL_42:
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            else
            {
                vars->outOfCameraTimer = 0;
            }
            if ( vars->glowAnim.typeAndFlags != 255 )
                sfxHolger_TickGlowAnchor_481C4E(&vars->glowAnim, vars->base.inst, *(float *)data);
            if ( !game_CutsceneActive_7041CF )
                aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiHandle);
            return 1;
        case MSG_EVENT_RENDER:
            view = data;
            m = &vars->partBase->matrix;
            nodeBase = vars->nodeBase;
            math_SetIdentity_568550(m);
            if ( (nodeBase->flags & 1) != 0 )
                math_TranslateMatrix_568580(m, -nodeBase->translate.x, -nodeBase->translate.y, -nodeBase->translate.z);
            if ( (nodeBase->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, nodeBase->scale.x, nodeBase->scale.y, nodeBase->scale.z);
            if ( (nodeBase->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &nodeBase->quat);
            math_RotateMatrixY_568790(m, vars->yawCounter);
            if ( (nodeBase->flags & 8) != 0 && (nodeBase->flags & 1) != 0 )
                math_TranslateMatrix_568580(m,
                    nodeBase->altTranslate.x + nodeBase->translate.x,
                    nodeBase->altTranslate.y + nodeBase->translate.y,
                    nodeBase->altTranslate.z + nodeBase->translate.z);
            else if ( (nodeBase->flags & 8) == 0 || (nodeBase->flags & 1) != 0 )
            {
                if ( (nodeBase->flags & 1) != 0 )
                    math_TranslateMatrix_568580(m, nodeBase->translate.x, nodeBase->translate.y, nodeBase->translate.z);
            }
            else
                math_TranslateMatrix_568580(m, nodeBase->altTranslate.x, nodeBase->altTranslate.y, nodeBase->altTranslate.z);
            m = &vars->partMainTrns->matrix;
            nodeBase = vars->nodeMainTrns;
            math_SetIdentity_568550(m);
            if ( (nodeBase->flags & 1) != 0 )
                math_TranslateMatrix_568580(m, -nodeBase->translate.x, -nodeBase->translate.y, -nodeBase->translate.z);
            if ( (nodeBase->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, nodeBase->scale.x, nodeBase->scale.y, nodeBase->scale.z);
            if ( (nodeBase->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &nodeBase->quat);
            math_RotateMatrixY_568790(m, vars->yawMainTrns);
            if ( (nodeBase->flags & 8) != 0 && (nodeBase->flags & 1) != 0 )
                math_TranslateMatrix_568580(m,
                    nodeBase->altTranslate.x + nodeBase->translate.x,
                    nodeBase->altTranslate.y + nodeBase->translate.y,
                    nodeBase->altTranslate.z + nodeBase->translate.z);
            else if ( (nodeBase->flags & 8) == 0 || (nodeBase->flags & 1) != 0 )
            {
                if ( (nodeBase->flags & 1) != 0 )
                    math_TranslateMatrix_568580(m, nodeBase->translate.x, nodeBase->translate.y, nodeBase->translate.z);
            }
            else
                math_TranslateMatrix_568580(m, nodeBase->altTranslate.x, nodeBase->altTranslate.y, nodeBase->altTranslate.z);
            m = &vars->partTopTop->matrix;
            nodeBase = vars->nodeTopTop;
            math_SetIdentity_568550(m);
            if ( (nodeBase->flags & 1) != 0 )
                math_TranslateMatrix_568580(m, -nodeBase->translate.x, -nodeBase->translate.y, -nodeBase->translate.z);
            if ( (nodeBase->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, nodeBase->scale.x, nodeBase->scale.y, nodeBase->scale.z);
            if ( (nodeBase->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &nodeBase->quat);
            math_TranslateMatrix_568580(m, 0.0f, vars->disintegrateSmoothed * 2.0f, 0.0f);
            if ( (nodeBase->flags & 8) != 0 && (nodeBase->flags & 1) != 0 )
                math_TranslateMatrix_568580(m,
                    nodeBase->altTranslate.x + nodeBase->translate.x,
                    nodeBase->altTranslate.y + nodeBase->translate.y,
                    nodeBase->altTranslate.z + nodeBase->translate.z);
            else if ( (nodeBase->flags & 8) == 0 || (nodeBase->flags & 1) != 0 )
            {
                if ( (nodeBase->flags & 1) != 0 )
                    math_TranslateMatrix_568580(m, nodeBase->translate.x, nodeBase->translate.y, nodeBase->translate.z);
            }
            else
                math_TranslateMatrix_568580(m, nodeBase->altTranslate.x, nodeBase->altTranslate.y, nodeBase->altTranslate.z);
            for ( j = 0; j < 8; ++j )
            {
                if ( vars->cannonballHp[j] > 0 )
                {
                    m = &vars->partCannonball[j]->matrix;
                    nodeBase = vars->nodeCannonball[j];
                    math_SetIdentity_568550(m);
                    if ( (nodeBase->flags & 1) != 0 )
                        math_TranslateMatrix_568580(m, -nodeBase->translate.x, -nodeBase->translate.y, -nodeBase->translate.z);
                    if ( (nodeBase->flags & 2) != 0 )
                        math_ScaleMatrix_5685F0(m, nodeBase->scale.x, nodeBase->scale.y, nodeBase->scale.z);
                    if ( (nodeBase->flags & 4) != 0 )
                        math_RotateMatrixByQuat_5690D0(m, &nodeBase->quat);
                    math_RotateMatrixY_568790(m, vars->yawCannonballs);
                    if ( (nodeBase->flags & 8) != 0 && (nodeBase->flags & 1) != 0 )
                        math_TranslateMatrix_568580(m,
                            nodeBase->altTranslate.x + nodeBase->translate.x,
                            nodeBase->altTranslate.y + nodeBase->translate.y,
                            nodeBase->altTranslate.z + nodeBase->translate.z);
                    else if ( (nodeBase->flags & 8) == 0 || (nodeBase->flags & 1) != 0 )
                    {
                        if ( (nodeBase->flags & 1) != 0 )
                            math_TranslateMatrix_568580(m, nodeBase->translate.x, nodeBase->translate.y, nodeBase->translate.z);
                    }
                    else
                        math_TranslateMatrix_568580(m, nodeBase->altTranslate.x, nodeBase->altTranslate.y, nodeBase->altTranslate.z);
                }
            }
            math_BuildMatrix4x3FromPose_46F260(&vars->base.inst->part0.matrix, &vars->base.pose, vars->uniformScale);
            if ( object_QueueIfVisible_4715B2(
                     (struct hal_scene_view *)view->sceneRoot,
                     &vars->base.inst->header,
                     &vars->base.pose.position,
                     vars->boundRadius)
              && vars->glowAnim.typeAndFlags != 255 )
            {
                sfxHolger_RenderGlowAnchor_481D18(&vars->glowAnim, &vars->base.inst->header, (struct game_mission_render_payload *)view);
            }
            object_GetAnchorTransform_471F3F(vars->base.inst, _03_5FE974, 0, &vars->energyBeamXform.position, 0, 0);
            vars->energyBeamXform.axisY.x = -vars->energyBeamXform.axisY.x;
            vars->energyBeamXform.axisY.y = -vars->energyBeamXform.axisY.y;
            vars->energyBeamXform.axisY.z = -vars->energyBeamXform.axisY.z;
            /* 0x4A2385: (1.0f - smoothed) * scale in double, one float store per component. */
            scaleXYZ.x = (float)(((double)1.0f - (double)vars->disintegrateSmoothed) * (double)vars->energyBeamScale.x);
            scaleXYZ.y = (float)(((double)1.0f - (double)vars->disintegrateSmoothed) * (double)vars->energyBeamScale.y);
            scaleXYZ.z = (float)(((double)1.0f - (double)vars->disintegrateSmoothed) * (double)vars->energyBeamScale.z);
            if ( scaleXYZ.y > 0.0f )
            {
                math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&vars->binst->part0.matrix, &vars->energyBeamXform, &scaleXYZ);
                object_QueueIfVisible_4715B2(
                    (struct hal_scene_view *)view->sceneRoot,
                    &vars->binst->header,
                    &vars->energyBeamXform.position,
                    vars->boundRadius);
            }
            for ( j = 0; j < 2; ++j )
            {
                if ( vars->debrisPartMsgIds[j] != 0xFFFF )
                    message_PingTarget_46D80A(vars->debrisPartMsgIds[j], MSG_EVENT_PART_DRAW, data);
            }
            if ( vars->audioActiveFlag )
                snd_Update3DSource_58A620(&vars->audioState, &vars->base.pose.position, &vars->base.pose.velocity, 0x7Fu);
            return 1;
        case MSG_EVENT_HIT:
            projectileData = data;
            if ( game_CutsceneActive_7041CF )
                LOBYTE(v64) = 1;
            else
                LOBYTE(v64) = ai_GetTierParam_40108C(vars->aiHandle) > 0;
            if ( v64 == 1 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(projectileData);
                if ( projectileData->impactOrigin
                  && (v65 = projectileData->impactOrigin->hitPartRecord) != 0
                  && *v65 == 99
                  && v65[1] == 98
                  && v65[2] == 95 )
                {
                    /* "cb_trnsN": slot = name[7] - '1', no bounds check. */
                    v67 = v65[7] - 49;
                    if ( vars->cannonballHp[v67] > 0 )
                    {
                        snd_PlayOneShot3D_58A6E3(
                            0, &vars->base.pose.position, &vars->base.pose.velocity,
                            24.0f, 0.40000001f, 0, 42, 0x78u, 0x3Cu);
                        /* 0x4A25B5: damage is the zero-extended u16 at +0x06. */
                        vars->cannonballHp[v67] -= projectileData->damageAmount;
                        if ( vars->cannonballHp[v67] <= 0 )
                        {
                            char name[4];
                            qmemcpy(name, "cb", 2);
                            name[2] = (char)(v67 + 49);
                            name[3] = 0;
                            object_GetAnchorTransform_471F3F(vars->base.inst, name, 0, dst, 0, 0);
                            sfxImpact_SpawnShockRingWithFf_47FE00(
                                SHOCK_RING_SPHERE_FIRE, dst, 0, 0,
                                vars->uniformScale * 1.3f, vars->uniformScale * 1.9f, 0.80000001f, 0.60000002f);
                            sfxImpact_SpawnShockRingWithFf_47FE00(
                                SHOCK_RING_SPHERE_FIRE, dst, 0, 0,
                                vars->uniformScale * 1.1f, vars->uniformScale * 2.0f, 0.80000001f, 0.5f);
                            sfxImpact_SpawnShockRingWithFf_47FE00(
                                SHOCK_RING_SPHERE_ION, dst, 0, 0,
                                vars->uniformScale * 0.89999998f, vars->uniformScale * 2.2f, 0.80000001f, 0.44999999f);
                            explosions_SpawnFireBurstSized_4C300B(dst, vars->uniformScale * 4.0f);
                            snd_PlayOneShot3D_58A6E3(
                                0, &vars->base.pose.position, &vars->base.pose.velocity,
                                24.0f, 0.60000002f, 0, 35, 0x7Du, 0x50u);
                            if ( vars->followerAnchorMsgIds[v67] != 0xFFFF )
                                message_DestroyObject_46E051(vars->followerAnchorMsgIds[v67]);
                            vars->followerAnchorMsgIds[v67] = (uint16_t)-1;
                            /* Payload type: struct sfxObj_detach_init_args (0x30), seeded here and completed by sfxObj_SpawnDetachedPart_4876B9. */
                            sfxObj_SetDefaultDetachArgs_487627(v53);
                            v53[6] = 0;
                            sfxObj_SpawnDetachedPart_4876B9(v53, self, v65);
                            if ( ++vars->destroyedCount == 8 )
                            {
                                vars->state = 1;
                                /* Payload type: struct sfxObj_detach_init_args (0x30), seeded here and completed by sfxObj_SpawnDetachedPart_4876B9. */
                                sfxObj_SetDefaultDetachArgs_487627(v53);
                                v53[8] = 0;
                                v53[9] = 0;
                                v53[10] = 0;
                                v53[2] = -1090519040;
                                v53[3] = -1070386381;
                                v53[4] = 1056964608;
                                v53[5] = 1075419546;
                                v53[11] = 1084227584;
                                v53[6] = 1075838976;
                                vars->debrisPartMsgIds[0] = sfxObj_SpawnDetachedPart_4876B9(v53, self, MAINTRNS_5FE978);
                                v53[2] = 1045220557;
                                v53[3] = 1045220557;
                                v53[4] = 1063675494;
                                v53[5] = 1067869798;
                                v53[11] = 1110704128;
                                v53[6] = 1079613850;
                                vars->debrisPartMsgIds[1] = sfxObj_SpawnDetachedPart_4876B9(v53, self, BASE_5FE984);
                                if ( !game_CutsceneActive_7041CF )
                                {
                                    message_RemoveFromGroup_46D679(vars->messageGroupIds[1], self);
                                    message_RemoveFromGroup_46D679(vars->messageGroupIds[2], self);
                                    if ( vars->messageGroupIds[3] != 0xFFFF )
                                        message_RemoveFromGroup_46D679(vars->messageGroupIds[3], self);
                                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                                    worldObjects_ApplyGameEvent_4C1717(
                                        vars->initData->base.deathFx.flagId,
                                        vars->initData->base.deathFx.flagValue,
                                        vars->initData->base.deathFx.counterAId,
                                        vars->initData->base.deathFx.counterADelta,
                                        vars->initData->base.deathFx.counterBId,
                                        vars->initData->base.deathFx.counterBDelta);
                                    ai_CountEnemyDestroyed_403BB9(self);
                                    ai_MarkMessageUntargetable_402644(self);
                                }
                                if ( vars->audioActiveFlag == 1 )
                                {
                                    vars->audioActiveFlag = 0;
                                    snd_StopSource_58ADA8(&vars->audioState);
                                }
                            }
                        }
                    }
                }
                else
                {
                    snd_PlayOneShot3D_58A6E3(
                        0, &vars->base.pose.position, &vars->base.pose.velocity,
                        18.0f, 0.40000001f, 0, 42, 0x78u, 0x3Cu);
                }
            }
            /* 0x4A2A3D: the projectile id is the zero-extended u16 at +0x00. */
            if ( projectileData->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(projectileData->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            if ( !game_CutsceneActive_7041CF )
                ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        case MSG_EVENT_PART_EXPIRED:
            v51 = 0;
            while ( 1 )
            {
                if ( v51 >= 2 )
                    return 1;
                if ( vars->debrisPartMsgIds[v51] != *(uint16_t *)data )
                {
                    ++v51;
                    continue;
                }
                break;
            }
            vars->expiredDebrisMsgIds[v51] = vars->debrisPartMsgIds[v51];
            vars->streamAnchorPos[v51].x = *((float *)data + 1);
            vars->streamAnchorPos[v51].y = *((float *)data + 2);
            vars->streamAnchorPos[v51].z = *((float *)data + 3);
            *(uint16_t *)data = (uint16_t)-1;
            return 1;
        default:
            return 1;
    }
}

/*----- (004A2B81) --------------------------------------------------------*/
void __cdecl powerGenerator_AiInitCallback_4A2B81(struct message_object *self)
{
    struct pgen_state *vars;                     // [esp+4h] [ebp-8h]
    int i;                                       // [esp+8h] [ebp-4h]

    vars = self->vars;
    vars->state = 0;
    for ( i = 0; i < 8; ++i )
        vars->cannonballHp[i] = (int)(&vars->initData->base.hitPoints)[game_DifficultyIndex_705508];
    ai_LoadOrCacheTierParam_401000(vars->aiHandle, &vars->initData->base.hitPoints, &vars->initData->base.header);
    /* 0x4A2BF8: the full faction dword is pushed. */
    ai_SetFaction_401954(vars->aiHandle, vars->initData->factionId);
}

/*----- (004A2C13) --------------------------------------------------------*/
void __cdecl powerGenerator_BurstStreamFx_4A2C13(struct pgen_state *state, uint8_t streamIdx)
{
    float X_4;                                   // [esp+Ch] [ebp-4Ch]
    float spawnRate;                             // [esp+14h] [ebp-44h]
    int v4;                                      // [esp+18h] [ebp-40h]
    float v5;                                    // [esp+1Ch] [ebp-3Ch]
    int v6;                                      // [esp+20h] [ebp-38h]
    float v7;                                    // [esp+24h] [ebp-34h]
    int v8;                                      // [esp+28h] [ebp-30h]
    uint8_t i;                                   // [esp+2Ch] [ebp-2Ch]
    math_vec3 outUnitDir;                        // [esp+30h] [ebp-28h] BYREF
    int colorWord;                               // [esp+3Ch] [ebp-1Ch] BYREF
    math_vec3 upAxis;                            // [esp+40h] [ebp-18h] BYREF
    math_vec3 origin;                            // [esp+4Ch] [ebp-Ch] BYREF

    upAxis.x = 0.0f;
    upAxis.y = 1.0f;
    upAxis.z = 0.0f;
    colorWord = -2130706433;
    for ( i = 0; i < 0xCu; ++i )
    {
        sfxImpact_BuildRandomDirVec_47F7D4(&origin, &outUnitDir, 1.5f, 120, 0, 0);
        origin.x = state->streamAnchorPos[streamIdx].x + origin.x;
        origin.y = state->streamAnchorPos[streamIdx].y + origin.y;
        origin.z = state->streamAnchorPos[streamIdx].z + origin.z;
        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 2.0f, 4.0f);
        v8 = rand() & 0x7F;
        v7 = (float)((fabs((v8 - 64.0) / 320.0) + 0.6000000238418579) * 1.5);
        v6 = rand() & 0x7F;
        v5 = (float)((fabs((v6 - 64.0) / 128.0) + 1.0) * 3.0 + 6.0);
        v4 = rand() & 0x7F;
        /* 0x4A2D72: the divisor is the float constant 12.8f (flt_5C0D90). */
        spawnRate = (float)(fabs((v4 - 64.0) / (double)12.8f) + 12.0);
        sfxImpact_SpawnDebrisChunk_47F124(&origin, &outUnitDir, spawnRate, v5, v7);
        if ( (i & 1) != 0 )
        {
            sfxImpact_BuildRandomDirVec_47F7D4(&origin, &outUnitDir, 5.0f, 120, 0, 0);
            sfxImpact_ScaleVecByRandomFactor_47F95D(&origin, 0.25f, 1.5f);
            origin.x = state->streamAnchorPos[streamIdx].x + origin.x;
            origin.y = state->streamAnchorPos[streamIdx].y + origin.y;
            origin.z = state->streamAnchorPos[streamIdx].z + origin.z;
            X_4 = (float)(((rand() & 0x7F) - 64.0) / 16.0 + 10.0);
            explosions_SpawnFireBurstSized_4C300B(&origin, X_4);
        }
    }
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_SMALL, &state->streamAnchorPos[streamIdx], &upAxis, &colorWord, 0.5f, 15.0f, 1.5f, 0.5f);
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_SMALL, &state->streamAnchorPos[streamIdx], &upAxis, &colorWord, 0.5f, 14.0f, 1.5f, 1.0f);
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_SMALL, &state->streamAnchorPos[streamIdx], &upAxis, &colorWord, 0.5f, 13.0f, 1.5f, 1.5f);
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_SPHERE_FIRE, &state->streamAnchorPos[streamIdx], &upAxis, &colorWord, 0.5f, 12.0f, 0.75f, 0.25f);
    message_DestroyObject_46E051(state->expiredDebrisMsgIds[streamIdx]);
    state->expiredDebrisMsgIds[streamIdx] = (uint16_t)-1;
    state->debrisPartMsgIds[streamIdx] = (uint16_t)-1;
    ++state->destroyedPhase;
}
