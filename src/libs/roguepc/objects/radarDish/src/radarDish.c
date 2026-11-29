/**
 * @file radarDish.c
 * @brief radarDish.lib translation unit -- the AI-driven "b_lrsp" radar-dish
 *        ground emplacement (rotating pedestal "top_tran" + tracking antenna
 *        bowl "dish"): five-event message dispatcher, aiSys post-attach
 *        callback, death/hit 3D SFX helpers, tracking-loop SFX start/stop,
 *        per-frame target-tracking integrator, and the two signed-angle
 *        helpers (yaw on XZ, pitch on Y).
 *
 * Faithful 1:1 port of radardish.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/radarDish_internal.h"

int __cdecl radarDish_HandleMessage_4A4DC0(struct message_object *self, uint16_t eventType, void *data)
{
    int TierParam_40108C;             /* eax */
    float v5;                         /* [esp+0h] [ebp-88h] */
    float sxa;                        /* [esp+0h] [ebp-88h] */
    float sx_4;                       /* [esp+4h] [ebp-84h] */
    struct rdish_def *sx_4a;          /* [esp+4h] [ebp-84h] */
    float sx_4b;                      /* [esp+4h] [ebp-84h] */
    float sx_4c;                      /* [esp+4h] [ebp-84h] */
    float sx_4d;                      /* [esp+4h] [ebp-84h] */
    float sx_4e;                      /* [esp+4h] [ebp-84h] */
    float sx_4f;                      /* [esp+4h] [ebp-84h] */
    float sx_4g;                      /* [esp+4h] [ebp-84h] */
    float X;                          /* [esp+8h] [ebp-80h] */
    float Xa;                         /* [esp+8h] [ebp-80h] */
    float Xb;                         /* [esp+8h] [ebp-80h] */
    float Xc;                         /* [esp+8h] [ebp-80h] */
    float Xd;                         /* [esp+8h] [ebp-80h] */
    float Xe;                         /* [esp+8h] [ebp-80h] */
    float Xf;                         /* [esp+8h] [ebp-80h] */
    float X_4;                        /* [esp+Ch] [ebp-7Ch] */
    float X_4a;                       /* [esp+Ch] [ebp-7Ch] */
    struct worldObjects_game_event *deathFx; /* [esp+Ch] [ebp-7Ch] */
    float X_4c;                       /* [esp+Ch] [ebp-7Ch] */
    float X_4d;                       /* [esp+Ch] [ebp-7Ch] */
    float X_4e;                       /* [esp+Ch] [ebp-7Ch] */
    float X_4f;                       /* [esp+Ch] [ebp-7Ch] */
    float X_4g;                       /* [esp+Ch] [ebp-7Ch] */
    float v30;                        /* [esp+10h] [ebp-78h] */
    int v31;                          /* [esp+14h] [ebp-74h] */
    float v32;                        /* [esp+18h] [ebp-70h] */
    int v33;                          /* [esp+1Ch] [ebp-6Ch] */
    float v34;                        /* [esp+20h] [ebp-68h] */
    int v35;                          /* [esp+24h] [ebp-64h] */
    uint8_t state;                    /* [esp+28h] [ebp-60h] */
    int v37;                          /* [esp+2Ch] [ebp-5Ch] */
    struct hob_node *nodeDishBase;    /* [esp+3Ch] [ebp-4Ch] */
    struct hob_node *nodeAntenna;     /* [esp+3Ch] [ebp-4Ch] */
    math_matrix4x3 *m;                /* [esp+44h] [ebp-44h] */
    math_matrix4x3 *ma;               /* [esp+44h] [ebp-44h] */
    math_vec3 dst;                    /* [esp+48h] [ebp-40h] BYREF */
    int v43;                          /* [esp+54h] [ebp-34h] */
    int i;                            /* [esp+58h] [ebp-30h] */
    math_vec3 outUnitDir;             /* [esp+5Ch] [ebp-2Ch] BYREF */
    math_vec3 outScaled;              /* [esp+68h] [ebp-20h] BYREF */
    float v47;                        /* [esp+74h] [ebp-14h] */
    float dt;                         /* [esp+78h] [ebp-10h] */
    struct rdish_def *v49;            /* [esp+7Ch] [ebp-Ch] */
    float v50;                        /* [esp+80h] [ebp-8h] */
    struct rdish_object_vars *vars;   /* [esp+84h] [ebp-4h] */
    struct damage_event *hit;

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            v49 = data;
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_RDISH_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FEA68, RADAR_DISH_C_5FEA34, 361);
            vars->def = v49;
            vars->base.inst = object_LookupAndAllocInstance_4706D7(B_LRSP_5FEA9C);
            if ( !vars->base.inst )
                _assert(RDISH_INST_NEQ_NULL_5FEAD8, RADAR_DISH_C_5FEAA4, 367);
            vars->base.pose.position.x = v49->base.header.spawnPosition.x;
            vars->base.pose.position.y = v49->base.header.spawnPosition.y;
            vars->base.pose.position.z = v49->base.header.spawnPosition.z;
            X = v49->base.header.spawnEulerXYZ.y + 180.0f;
            math_SetRotationAxesFromAngles_46F626(
                (math_pose *)vars, v49->base.header.spawnEulerXYZ.x, X, v49->base.header.spawnEulerXYZ.z);
            vars->base.pose.velocity.z = 0.0f;
            vars->base.pose.velocity.y = 0.0f;
            vars->base.pose.velocity.x = 0.0f;
            v50 = 1.0f / vars->base.inst->header.modelData->alpha;
            vars->uniformScale = v50 * v49->base.header.scaleXYZ.x;
            X_4 = v50 * v49->base.header.scaleXYZ.z;
            Xa = v50 * v49->base.header.scaleXYZ.y;
            sx_4 = v50 * v49->base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&vars->base.inst->part0.matrix, sx_4, Xa, X_4);
            math_RotateMatrixX_5686B0(&vars->base.inst->part0.matrix, v49->base.header.spawnEulerXYZ.x);
            X_4a = v49->base.header.spawnEulerXYZ.y + 180.0f;
            math_RotateMatrixY_568790(&vars->base.inst->part0.matrix, X_4a);
            math_RotateMatrixZ_568870(&vars->base.inst->part0.matrix, v49->base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &vars->base.inst->part0.matrix,
                vars->base.pose.position.x,
                vars->base.pose.position.y,
                vars->base.pose.position.z);
            self->positionPtr = &vars->base.pose.position;
            self->target = vars->base.inst;
            vars->msgGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            if ( v49->faction == 1 )
                v37 = 19;
            else
                v37 = (v49->faction != 0) + 20;
            vars->msgGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v37], self);
            vars->aimYOffset = vars->uniformScale / 0.050000001f * -4.0f;
            vars->partDishBase = object_FindPartByName_471C50(&vars->base.inst->header, TOP_TRAN_5FEAEC, &vars->nodeDishBase);
            if ( !vars->partDishBase )
                _assert(RDISH_TNODE_DISH_NEQ_NULL_5FEB2C, RADAR_DISH_C_5FEAF8, 395);
            vars->partAntenna = object_FindPartByName_471C50(&vars->base.inst->header, DISH_5FEB48, &vars->nodeAntenna);
            if ( !vars->partAntenna )
                _assert(RDISH_TNODE_ANTENNA_NEQ_NULL_5FEB84, RADAR_DISH_C_5FEB50, 397);
            vars->msgGroupIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[v49->faction != 1 ? 9 : 7], self);
            if ( v49->hasSecondaryGroup )
                vars->msgGroupIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (v49->faction != 1)], self);
            else
                vars->msgGroupIds[3] = (uint16_t)-1;
            vars->scaledBoundRadius = vars->base.inst->header.modelData->boundingRadius * vars->uniformScale;
            vars->yawDeg = 0.0f;
            vars->pitchDeg = 0.0f;
            vars->farTicks = 0;
            vars->audioActiveFlag = 0;
            aiSys_AttachToCraft_40AC10(&vars->aiHandle, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))radarDish_AiPostAttachCallback_4A5B00, 0);
            sfxHolger_BindCraftGlows_4815A1(&vars->glowAnim, vars->base.inst);
            return 1;
        case MSG_EVENT_DESTROY:
            radarDish_StopTrackingLoopSfx_4A5C10(vars);
            deathFx = &vars->def->base.deathFx;
            sx_4a = vars->def;
            TierParam_40108C = ai_GetTierParam_40108C(vars->aiHandle);
            ai_ReleaseLevelObjectSlot_401718(vars->aiHandle, (char)(TierParam_40108C <= 0), &sx_4a->base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&vars->aiHandle);
            sfxHolger_FreeGlowAnchor_481B7B(&vars->glowAnim);
            object_DisposeInstance_4710E0(&vars->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(float *)data;
            state = vars->state;
            switch ( state )
            {
                case RDISH_STATE_IDLE:
                    break;
                case RDISH_STATE_TRACKING:
                    if ( mission_ByteRegs_7041C0[3] == 1 )
                    {
                        if ( vars->def->rotationMode )
                        {
                            vars->yawDeg = (float)fmod(dt * 30.0 * vars->trackingSpeed + vars->yawDeg, 360.0);
                        }
                        else
                        {
                            ai_PickTargetFromCategories_401A6A(vars->aiHandle, vars->def->targetButtonCategory, 6, dt);
                            radarDish_TickTargetTracking_4A5C3A(vars, dt);
                        }
                    }
                    break;
                case RDISH_STATE_DYING:
                    raytest_GetWorldBoundingCenter_466142(vars->base.inst, &dst);
                    v47 = vars->uniformScale * 20.0f;
                    X_4c = vars->scaledBoundRadius * 3.0f;
                    explosions_SpawnFireBurstSized_4C300B(&dst, X_4c);
                    weapons_SpawnDeathLight_4C3C64(&vars->base.pose.position);
                    sx_4b = 1.2f * v47;
                    v5 = 0.75f * v47;
                    sfxImpact_SpawnShockRingWithFf_47FE00(
                        SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
                        &dst,
                        0,
                        0,
                        v5,
                        sx_4b,
                        1.0f,
                        0.40000001f);
                    sx_4c = 2.5f * v47;
                    sfxJens_SpawnWaterMistEmitter_483197(&dst, 0xFFFFu, 1.6f, sx_4c, 1.5f, 1.0f);
                    v43 = rand() % 3 + 7;
                    for ( i = 0; i < v43; ++i )
                    {
                        sxa = vars->scaledBoundRadius / 3.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, sxa, 60, 0, 0);
                        outScaled.x = outScaled.x + dst.x;
                        outScaled.y = outScaled.y + dst.y;
                        outScaled.z = outScaled.z + dst.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.5f, 3.0f);
                        v35 = rand() & 0x7F;
                        v34 = (float)(fabs((v35 - 64.0) / 320.0) + 0.2000000029802322);
                        v33 = rand() & 0x7F;
                        v32 = (float)(fabs((v33 - 64.0) / (double)42.666668f) + 2.5);
                        v31 = rand() & 0x7F;
                        v30 = (float)(fabs((v31 - 64.0) / (double)12.8f) + 12.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v30, v32, v34);
                    }
                    Xb = 35.0f * vars->uniformScale;
                    shadows_SpawnStaticDecal_488456((math_pose *)vars, Xb, Xb, 0xCu);
                    radarDish_PlayDeathExplosionSfx_4A5BC0(&vars->base.pose);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                default:
                    break;
            }
            if ( l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) )
            {
                vars->farTicks = 0;
            }
            else if ( ++vars->farTicks > 20 )   /* signed 16-bit compare (movsx) */
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiHandle);
            if ( vars->glowAnim.typeAndFlags != 255 )
                sfxHolger_TickGlowAnchor_481C4E(&vars->glowAnim, vars->base.inst, *(float *)data);
            return 1;
        case MSG_EVENT_RENDER:
            m = &vars->partDishBase->matrix;
            nodeDishBase = vars->nodeDishBase;
            math_SetIdentity_568550(m);
            if ( (nodeDishBase->flags & 1) != 0 )
            {
                X_4d = -nodeDishBase->translate.z;
                Xc = -nodeDishBase->translate.y;
                sx_4d = -nodeDishBase->translate.x;
                math_TranslateMatrix_568580(m, sx_4d, Xc, X_4d);
            }
            if ( (nodeDishBase->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(m, nodeDishBase->scale.x, nodeDishBase->scale.y, nodeDishBase->scale.z);
            if ( (nodeDishBase->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(m, &nodeDishBase->quat);
            math_RotateMatrixY_568790(m, vars->yawDeg);
            if ( (nodeDishBase->flags & 8) != 0 && (nodeDishBase->flags & 1) != 0 )
            {
                X_4e = nodeDishBase->altTranslate.z + nodeDishBase->translate.z;
                Xd = nodeDishBase->altTranslate.y + nodeDishBase->translate.y;
                sx_4e = nodeDishBase->altTranslate.x + nodeDishBase->translate.x;
                math_TranslateMatrix_568580(m, sx_4e, Xd, X_4e);
            }
            else if ( (nodeDishBase->flags & 8) == 0 || (nodeDishBase->flags & 1) != 0 )
            {
                if ( (nodeDishBase->flags & 1) != 0 )
                    math_TranslateMatrix_568580(
                        m,
                        nodeDishBase->translate.x,
                        nodeDishBase->translate.y,
                        nodeDishBase->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(
                    m,
                    nodeDishBase->altTranslate.x,
                    nodeDishBase->altTranslate.y,
                    nodeDishBase->altTranslate.z);
            }
            ma = &vars->partAntenna->matrix;
            nodeAntenna = vars->nodeAntenna;
            math_SetIdentity_568550(ma);
            if ( (nodeAntenna->flags & 1) != 0 )
            {
                X_4f = -nodeAntenna->translate.z;
                Xe = -nodeAntenna->translate.y;
                sx_4f = -nodeAntenna->translate.x;
                math_TranslateMatrix_568580(ma, sx_4f, Xe, X_4f);
            }
            if ( (nodeAntenna->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(ma, nodeAntenna->scale.x, nodeAntenna->scale.y, nodeAntenna->scale.z);
            if ( (nodeAntenna->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(ma, &nodeAntenna->quat);
            math_RotateMatrixX_5686B0(ma, vars->pitchDeg);
            if ( (nodeAntenna->flags & 8) != 0 && (nodeAntenna->flags & 1) != 0 )
            {
                X_4g = nodeAntenna->altTranslate.z + nodeAntenna->translate.z;
                Xf = nodeAntenna->altTranslate.y + nodeAntenna->translate.y;
                sx_4g = nodeAntenna->altTranslate.x + nodeAntenna->translate.x;
                math_TranslateMatrix_568580(ma, sx_4g, Xf, X_4g);
            }
            else if ( (nodeAntenna->flags & 8) == 0 || (nodeAntenna->flags & 1) != 0 )
            {
                if ( (nodeAntenna->flags & 1) != 0 )
                    math_TranslateMatrix_568580(ma, nodeAntenna->translate.x, nodeAntenna->translate.y, nodeAntenna->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(
                    ma,
                    nodeAntenna->altTranslate.x,
                    nodeAntenna->altTranslate.y,
                    nodeAntenna->altTranslate.z);
            }
            math_BuildMatrix4x3FromPose_46F260(&vars->base.inst->part0.matrix, &vars->base.pose, vars->uniformScale);
            if ( object_QueueIfVisible_4715B2(
                     *(struct hal_scene_view **)data,
                     &vars->base.inst->header,
                     &vars->base.pose.position,
                     vars->scaledBoundRadius)
              && vars->glowAnim.typeAndFlags != 255 )
            {
                /* The payload itself, not the camera it points at. The original
                 * dereferences `data` for object_QueueIfVisible above -- `8b 02`
                 * at 0x4A58BE -- but pushes it undereferenced here: `8b 45 b8`
                 * / `50` at 0x4A58E0. The callee then does `8b 48 48`, a plain
                 * pointer load of view+0x48, so the extra `*` handed it
                 * viewMatrix.m[7] (a float, 0.181) to walk as a list head. */
                sfxHolger_RenderGlowAnchor_481D18(&vars->glowAnim, &vars->base.inst->header, (struct game_mission_render_payload *)data);
            }
            if ( vars->audioActiveFlag )
                snd_Update3DSource_58A620(&vars->audioState, &vars->base.pose.position, &vars->base.pose.velocity, 0x64u);
            return 1;
        case MSG_EVENT_HIT:
            hit = (struct damage_event *)data;
            if ( ai_GetTierParam_40108C(vars->aiHandle) > 0 )
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(hit);
                radarDish_PlayHitSfx_4A5BE8(&vars->base.pose);
                /* The original pushes 500 before this call (nop takes an argument). */
                if ( ai_GetFaction_4019AF(vars->aiHandle) == 1 && !game_CutsceneActive_7041CF )
                    nop_NonArcadeHook_48AEEF();
                if ( ai_SubtractTierParam_4010BD(vars->aiHandle, hit->damageAmount) <= 0 )
                {
                    vars->state = RDISH_STATE_DYING;
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[0], self);
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[1], self);
                    message_RemoveFromGroup_46D679(vars->msgGroupIds[2], self);
                    if ( vars->msgGroupIds[3] != 0xFFFF )
                        message_RemoveFromGroup_46D679(vars->msgGroupIds[3], self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        vars->def->base.deathFx.flagId,
                        vars->def->base.deathFx.flagValue,
                        vars->def->base.deathFx.counterAId,
                        vars->def->base.deathFx.counterADelta,
                        vars->def->base.deathFx.counterBId,
                        vars->def->base.deathFx.counterBDelta);
                    ai_CountEnemyDestroyed_403BB9(self);
                    ai_TargetingClearLockState_40262E(vars->aiHandle);
                    ai_MarkMessageUntargetable_402644(self);
                    radarDish_StopTrackingLoopSfx_4A5C10(vars);
                }
            }
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        default:
            return 1;
    }
    /* All switch arms return; unreachable tail elided (C4702). */
}

void __cdecl radarDish_AiPostAttachCallback_4A5B00(struct message_object *self)
{
    struct rdish_object_vars *vars;   /* [esp+0h] [ebp-4h] */

    vars = self->vars;
    vars->state = RDISH_STATE_TRACKING;
    vars->trackingSpeed = vars->def->trackingSpeed;
    if ( !(vars->trackingSpeed > 0.0f) )
        _assert(RDISH_TRACKINGSPEED_GT_ZERO_5FEBD8, RADAR_DISH_C_5FEBA4, 139);
    ai_LoadOrCacheTierParam_401000(vars->aiHandle, &vars->def->base.hitPoints, &vars->def->base.header);
    ai_BeginTargetSearch_4019BE(vars->aiHandle, vars->def->aiConeAngle, vars->def->aiConeRange, 0.0f, 0.0f);
    ai_SetFaction_401954(vars->aiHandle, vars->def->faction);
}

void __cdecl radarDish_PlayDeathExplosionSfx_4A5BC0(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.5f, 0, 38, 0x7Fu, 0x50u);
}

void __cdecl radarDish_PlayHitSfx_4A5BE8(math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 20.0f, 0.5f, 0, 42, 0x7Fu, 0x50u);
}

void __cdecl radarDish_StopTrackingLoopSfx_4A5C10(struct rdish_object_vars *vars)
{
    if ( vars->audioActiveFlag == 1 )
    {
        vars->audioActiveFlag = 0;
        snd_StopSource_58ADA8(&vars->audioState);
    }
}

void __cdecl radarDish_TickTargetTracking_4A5C3A(struct rdish_object_vars *vars, float dt)
{
    double v2;                        /* st7 */
    double v3;                        /* st7 */
    double step;                      /* st0 */
    float x_4;                      /* [esp+Ch] [ebp-A0h] */
    float x_4a;                       /* [esp+Ch] [ebp-A0h] */
    math_vec3 axis;                   /* [esp+10h] [ebp-9Ch] BYREF */
    math_quat q;                      /* [esp+1Ch] [ebp-90h] BYREF */
    math_matrix4x3 matrix;            /* [esp+2Ch] [ebp-80h] BYREF */
    math_vec3 a3;                     /* [esp+5Ch] [ebp-50h] BYREF */
    math_vec3 dst;                    /* [esp+68h] [ebp-44h] BYREF */
    math_matrix4x3 result;            /* [esp+74h] [ebp-38h] BYREF */
    float *src;                       /* [esp+A4h] [ebp-8h] */
    float degrees;                    /* [esp+A8h] [ebp-4h] */

    if ( ai_HasValidTarget_40217A(vars->aiHandle) == 1 && ai_TargetInPrimaryCone_40232F(vars->aiHandle) )
    {
        src = (float *)ai_GetTargetGroupPosition_402549(vars->aiHandle, 0);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &vars->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&result, &matrix);
        math_TransformPoint_568950(&result, (math_vec3 *)src, &dst);
        dst.y = dst.y - vars->aimYOffset;
        math_Vec3NormalizeTo_568AC0(&a3, &dst);
        math_SetRotationMatrixX_568740(&matrix, vars->pitchDeg);
        math_RotateMatrixY_568790(&matrix, vars->yawDeg);
        math_TransformPoint_568950(&matrix, &radarDish_negZAxis_5FEA28, &dst);
        x_4 = (float)math_Vec3Dot_568B00(&dst, &a3);
        v2 = math_Acos_568110(x_4) * (double)57.29578f;
        degrees = (float)v2;
        if ( !(v2 > (double)0.001f) )
        {
            radarDish_StopTrackingLoopSfx_4A5C10(vars);
        }
        else
        {
            if ( degrees > 10.0f )
                radarDish_StartTrackingLoopSfx_4A5FCD(vars);
            step = (double)dt * 30.0 * vars->trackingSpeed;
            if ( !(step >= degrees) )
                degrees = (float)step;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0f;
            axis.z = a3.z;
            v3 = radarDish_SignedYawXZ_4A5EC5(&radarDish_negZAxis_5FEA28, &axis);
            degrees = (float)v3;
            x_4a = -(float)v3;
            math_SetRotationMatrixY_568820(&matrix, x_4a);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0f;
            vars->yawDeg = degrees;
            vars->pitchDeg = -(float)radarDish_SignedPitchY_4A5F6A(&radarDish_negZAxis_5FEA28, &axis);
            if ( !(vars->pitchDeg > 24.0f) )
            {
                if ( !(vars->pitchDeg >= -50.0f) )
                    vars->pitchDeg = -50.0f;
            }
            else
            {
                vars->pitchDeg = 24.0f;
            }
        }
    }
    else
    {
        vars->yawDeg = (float)fmod(dt * 30.0 * vars->trackingSpeed + vars->yawDeg, 360.0);
    }
}

double __cdecl radarDish_SignedYawXZ_4A5EC5(math_vec3 *a, math_vec3 *b)
{
    float v3;                         /* [esp+0h] [ebp-30h] */
    float v4;                         /* [esp+4h] [ebp-2Ch] */
    math_vec3 a3;                     /* [esp+8h] [ebp-28h] BYREF */
    math_vec3 a2;                     /* [esp+14h] [ebp-1Ch] BYREF */
    math_vec3 a1;                     /* [esp+20h] [ebp-10h] BYREF */
    float x;                          /* [esp+2Ch] [ebp-4h] */

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    x = (float)(v4 / (math_Vec3Length_568A50(b) * (double)v3));
    x = (float)(math_Acos_568110(x) * (double)57.29578f);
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

double __cdecl radarDish_SignedPitchY_4A5F6A(math_vec3 *a, math_vec3 *b)
{
    float v3;                         /* [esp+0h] [ebp-Ch] */
    float v4;                         /* [esp+4h] [ebp-8h] */
    float xa;                         /* [esp+8h] [ebp-4h] */
    float x;                          /* [esp+8h] [ebp-4h] */

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * (double)v3));
    x = (float)(math_Acos_568110(xa) * (double)57.29578f);
    if ( b->y > 0.0f )
        return -x;
    else
        return x;
}

void __cdecl radarDish_StartTrackingLoopSfx_4A5FCD(struct rdish_object_vars *vars)
{
    if ( !vars->audioActiveFlag )
    {
        vars->audioActiveFlag = 1;
        snd_StartLoopSource3D_58AD55(
            &vars->audioState,
            &vars->base.pose.position,
            &vars->base.pose.velocity,
            8.0f,
            0.1f,
            7,
            75,
            1u,
            0x64u,
            0x28u);
    }
}
