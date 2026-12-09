/**
 * @file worldDevastator.c
 * @brief Faithful 1:1 reimplementation of the World Devastator superweapon boss
 *        module. Original: WorldDevastator.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\).
 *
 * See worldDevastator_internal.h for the module overview, struct mirrors, and
 * the external-callee interface. Inline-FPU sequences from the decompiler export
 * are reproduced as equivalent C float arithmetic; register-pinned constants
 * (flt_5C12xx / dbl_5C12xx) are inlined by their decoded IEEE-754 values with a
 * note at each site.
 */

#include "internal/worldDevastator_internal.h"

/* ------------------------------------------------------------------ */
/*  004B8B60 -- worldDevastator_ResetLoadOnceLatch_4B8B60            */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_ResetLoadOnceLatch_4B8B60(void)
{
    worldDevastator_LoadOnceLatch_64C400 = 0;
}

/* ------------------------------------------------------------------ */
/*  004B8B6C -- worldDevastator_SpawnVortexes_4B8B6C                 */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_SpawnVortexes_4B8B6C(struct worldDevastator_state *self,
                                                  struct object_simple_instance *arcadeInst)
{
    struct message_object *v2;
    uint16_t v3;
    uint16_t v4;
    struct message_object *v5;
    uint16_t v6;
    uint16_t a1;
    char Buffer[8];
    math_matrix4x3 matrix;
    int i;
    math_matrix4x3 result;
    struct worldDevastator_wshld_init initData;
    struct worldDevastator_vortex_init vortexInit;
    math_vec3 src;
    int a3;                     /* [esp+110h] [ebp-4h] BYREF (== 0.033333335f bits) */

    a3 = 1023969417;
    if (game_CutsceneActive_7041CF)
    {
        vortexInit.scaleAxes.x = 5.0f;
        vortexInit.scaleAxes.y = 5.0f;
        vortexInit.scaleAxes.z = 5.0f;
        vortexInit.parentMsgId = (uint16_t)-1;
        vortexInit.anchorInst = arcadeInst;
    }
    else
    {
        vortexInit.scaleAxes.x = self->initData->base.base.header.scaleXYZ.x * 100.0f;
        vortexInit.scaleAxes.y = self->initData->base.base.header.scaleXYZ.x * 100.0f;
        vortexInit.scaleAxes.z = self->initData->base.base.header.scaleXYZ.x * 100.0f;
        vortexInit.parentMsgId = self->aiVars->craftMsgId;
    }
    for (i = 0; i < 4; ++i)
    {
        Buffer[0] = 48;
        Buffer[1] = (char)(i + 49);
        Buffer[2] = 0;
        if (game_CutsceneActive_7041CF)
            object_GetAnchorTransform_471F3F(arcadeInst, Buffer, 0, &vortexInit.anchorXform.position, 0, 0);
        else
            object_GetAnchorTransform_471F3F(self->base.inst, Buffer, 0, &vortexInit.anchorXform.position, 0, 0);
        vortexInit.anchorXform.axisY.x = -vortexInit.anchorXform.axisY.x;
        vortexInit.anchorXform.axisY.y = -vortexInit.anchorXform.axisY.y;
        vortexInit.anchorXform.axisY.z = -vortexInit.anchorXform.axisY.z;
        vortexInit.anchorIndex = (int16_t)i;
        if (game_CutsceneActive_7041CF)
        {
            a1 = message_NewObject_46DB96((int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageVortex_4BF9F8, &vortexInit, MSG_OMEM_SKIP, 0x56u);
            if (a1 == 0xFFFF)
                _assert(TMP_NEQ_NODE_NIL_600718, WORLD_DEVASTATOR_C_6006E0, 973);
            message_PingTarget_46D80A(a1, MSG_EVENT_TICK, &a3);
        }
        else
        {
            v2 = message_GetById_46E422(self->aiVars->craftMsgId);
            v3 = message_NewObject_46DB96(
                     (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageVortex_4BF9F8,
                     &vortexInit,
                     MSG_OMEM_SKIP,
                     v2->priority + 1);
            self->vortexIds[i] = v3;
            if (self->vortexIds[i] == 0xFFFF)
                _assert(WDEV_VORTEXIDS_I_NEQ_NODE_NIL_6006C0, WORLD_DEVASTATOR_C_600688, 965);
            message_PingTarget_46D80A(self->vortexIds[i], MSG_EVENT_TICK, &a3);
            self->vortexDyingIds[i] = (uint16_t)-1;
        }
        if (!game_CutsceneActive_7041CF)
        {
            vortexInit.anchorXform.position.y = vortexInit.anchorXform.position.y - 0.25f * vortexInit.scaleAxes.y;
            v4 = message_AttachFollowerRelative_46F10C(self->aiVars->craftMsgId, &vortexInit.anchorXform);
            self->vortexFollowerIds[i] = v4;
            math_BuildMatrix4x3FromPose_46F260(&matrix, &self->base.pose, 1.0f);
            memset(&matrix.m[9], 0, 12);
            math_InvertMatrix4x3_568400(&result, &matrix);
            src.x = vortexInit.anchorXform.position.x - self->base.pose.position.x;
            src.y = vortexInit.anchorXform.position.y - self->base.pose.position.y;
            src.z = vortexInit.anchorXform.position.z - self->base.pose.position.z;
            math_TransformPoint_568950(&result, &src, &self->vortexAnchorPos0 + i);
            initData.scaleAxes.x = self->initData->base.base.header.scaleXYZ.x * 100.0f;
            initData.scaleAxes.y = self->initData->base.base.header.scaleXYZ.y * 100.0f;
            initData.scaleAxes.z = self->initData->base.base.header.scaleXYZ.z * 100.0f;
            initData.parentMsgId = self->aiVars->craftMsgId;
            initData.modelKey = Buffer;
            sprintf(Buffer, "wshld%d", i + 1);
            qmemcpy(&initData, &vortexInit, 0x30u);
            initData.anchorXform.position.y = 0.079999998f * initData.scaleAxes.y + initData.anchorXform.position.y;
            v5 = message_GetById_46E422(self->aiVars->craftMsgId);
            v6 = message_NewObject_46DB96((int (__cdecl *)(struct message_object *, enum message_event_type, void *))shield_HandleAttachedMessage_4A7327, &initData, MSG_OMEM_SKIP, v5->priority + 1);
            self->wshldMsgIds[i] = v6;
            message_PingTarget_46D80A(self->wshldMsgIds[i], MSG_EVENT_TICK, &a3);
            self->vortexDeathFxIds[i] = (uint16_t)-1;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  004B8FA2 -- worldDevastator_HandleMessage_4B8FA2                 */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_HandleMessage_4B8FA2(struct message_object *self, uint16_t eventType, void *data)
{
    uint32_t flagWord;
    int TierParam_40108C;
    struct object_part *PartByName_471C50;
    uint16_t v22;
    float var_8;
    float sx, sy, sz;
    float lifetime;
    struct worldObjects_game_event *deathFx;
    struct worldDevastator_def *sx_4a;
    int v40;
    char v41;
    int ii, m, n;
    math_vec3 worldPos;
    int kk;
    int v53;
    math_vec3 outUnitDir;
    math_vec3 outScaled;
    int v56, v57;
    int colorWord;
    uint16_t *v59;
    int jj;
    math_pose *PositionById_46E438;
    float v62[12];
    math_matrix4x3 v63;
    /* decomp dataa[6] + v65 -- one contiguous 28-byte MSG_EVENT_COMMAND payload
     * ([esp+F0h] and [esp+108h]); the receiver dispatches on the sub-event
     * selector at +24, which falls outside a bare [6] array. */
    float dataa[7];
    unsigned int v66;
    char *name;
    math_vec3 origin;
    struct damage_event *hitPayload;
    void *view;
    int k;
    math_vec3 dst[4];
    math_vec3 outCenter;
    math_vec3 scaleXYZ;
    /* decomp a3[6] + v76 -- one contiguous 28-byte MSG_EVENT_COMMAND payload
     * ([esp+174h] and [esp+18Ch]); selector lives at +24. */
    int a3[7];
    int i;
    float t;
    int j;
    struct aiSys_SplineDef *splineDef;
    char *v81;
    struct worldDevastator_def *v82;
    struct worldDevastator_state *wdev;

    /* ring-FX force-feedback strength/radius scratch (aliased FPU slots). */
    float ffStrength, ffRadius;
    float scale, chunkScale, spawnRate;
    int v47, v45, v43;

    wdev = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            v82 = data;
            self->vars = gsys_Malloc_5846F0(0x2F4u, 0);
            wdev = self->vars;
            if (!self->vars)
                _assert(OBJ_COMMON_NEQ_NULL_600768, WORLD_DEVASTATOR_C_600730, 1710);
            flagWord = self->flagWord;
            /* 0x004B903E/0x004BFA7A: `mov <r>x,[+14h] / or ch,1 / mov [+14h],<r>x` -- flagWord is
             * the u16 at +0x14, so the high byte of a 16-bit register is bit
             * 0x0100 (not targetable). This TU's HIBYTE macro takes byte 3
             * and the decompiler local is uint32_t (its own comment names a
             * 16-bit register), so the bit landed at 0x01000000 and the u16
             * write-back dropped it -- the object stayed auto-lock
             * targetable, which the binary forbids. */
            flagWord |= 0x0100u;
            self->flagWord = (uint16_t)flagWord;
            wdev->initData = v82;
            wdev->base.inst = object_LookupAndAllocInstance_4706D7(WRLD_DVSTR_600774);
            if (!wdev->base.inst)
                _assert(WDEV_INST_NEQ_NULL_6007B8, WORLD_DEVASTATOR_C_600780, 1719);
            if (!worldDevastator_LoadOnceLatch_64C400)
            {
                worldDevastator_LoadOnceLatch_64C400 = 1;
                texAnim_RegisterPaletteCycle_48C8DB((const char *)VACUUM_6007CC, 0x80u, 0x10u, 10.0f, 1);
                texAnim_RegisterPaletteCycle_48C8DB((const char *)VACUUM_6007D4, 0x90u, 0x10u, 25.0f, 1);
                texAnim_RegisterPaletteCycle_48C8DB((const char *)VACUUM_6007DC, 0xA0u, 0x10u, 25.0f, 1);
                texAnim_RegisterPaletteCycle_48C8DB((const char *)VACUUM_6007E4, 0xB0u, 0x10u, 25.0f, 1);
            }
            wdev->base.pose.position.x = v82->base.base.header.spawnPosition.x;
            wdev->base.pose.position.y = v82->base.base.header.spawnPosition.y;
            wdev->base.pose.position.z = v82->base.base.header.spawnPosition.z;
            math_SetRotationAxesFromAngles_46F626(
                &wdev->base.pose,
                v82->base.base.header.spawnEulerXYZ.x,
                v82->base.base.header.spawnEulerXYZ.y,
                v82->base.base.header.spawnEulerXYZ.z);
            wdev->base.pose.velocity.z = 0.0f;
            wdev->base.pose.velocity.y = 0.0f;
            wdev->base.pose.velocity.x = 0.0f;
            /* var_8 = 1.0f (flt_5C1214) / modelData->alpha */
            var_8 = 1.0f / wdev->base.inst->header.modelData->alpha;
            wdev->scaleX = var_8 * v82->base.base.header.scaleXYZ.x;
            sz = var_8 * v82->base.base.header.scaleXYZ.z;
            sy = var_8 * v82->base.base.header.scaleXYZ.y;
            sx = var_8 * v82->base.base.header.scaleXYZ.x;
            math_SetScaleMatrix_568670(&wdev->base.inst->part0.matrix, sx, sy, sz);
            math_RotateMatrixX_5686B0(&wdev->base.inst->part0.matrix, v82->base.base.header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&wdev->base.inst->part0.matrix, v82->base.base.header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&wdev->base.inst->part0.matrix, v82->base.base.header.spawnEulerXYZ.z);
            math_TranslateMatrix_568580(
                &wdev->base.inst->part0.matrix,
                wdev->base.pose.position.x,
                wdev->base.pose.position.y,
                wdev->base.pose.position.z);
            self->positionPtr = &wdev->base.pose.position;
            self->target = wdev->base.inst;
            wdev->msgGroup14Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            wdev->msgGroupFactionId = message_AddToGroupSorted_46D459(
                                          message_GroupIds_7071A0[25 - (v82->faction != 1)],
                                          self);
            wdev->msgGroup5Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[5], self);
            if (v82->joinBoxGroup)
                wdev->msgGroupBoxId = message_AddToGroupSorted_46D459(
                                          message_GroupIds_7071A0[13 - (v82->faction != 1)],
                                          self);
            else
                wdev->msgGroupBoxId = (uint16_t)-1;
            /* visRadius = modelData->boundingRadius * scaleX */
            wdev->visRadius = wdev->base.inst->header.modelData->boundingRadius * wdev->scaleX;
            wdev->offscreenTicks = 0;
            aiSys_AttachToCraft_40AC10(&wdev->aiVars, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))worldDevastator_OnAiAttached_4BA556, 0);
            worldDevastator_SpawnTurretsAndShieldGen_4BA75E(wdev);
            worldDevastator_SpawnVortexes_4B8B6C(wdev, 0);
            /* A BYTE displacement, as the field name says. Casting after the
             * add scaled it by sizeof(*v82), so the spline name pointed at
             * garbage, l3d_FindBoxByName_4CBA48 returned NULL and
             * aiMovement_BeginSplineFollowImpl_403C9B faulted reading splineDef+0x1C.
             * The binary adds it plainly: `8b 91 8c 00 00 00` (load the
             * offset) then `03 55 f4` (add the base) at 0x4B9345. */
            v81 = (char *)v82 + v82->base.pathNameOffset;
            if (*v81 != 45)
            {
                splineDef = l3d_FindBoxByName_4CBA48(v81);
                if (!splineDef)
                    _assert(SPLINE_NEQ_NULL_600824, WORLD_DEVASTATOR_C_6007EC, 1776);
                aiMovement_BeginSplineFollow_403C70(
                    wdev->aiVars,
                    splineDef,
                    wdev->initData->base.followParams.moveSpeed,
                    wdev->initData->base.followParams.aiSplineParam_c,
                    *(float *)&wdev->initData->base.followParams.aiSplineParam_a,
                    *(float *)&wdev->initData->base.followParams.aiSplineParam_b,
                    0.0f);
                aiMovement_SetSplineFollowField64_406883(wdev->aiVars, wdev->initData->groundClearance);
                aiMovement_SetClearModeFlags_4066DC(wdev->aiVars, 4, 0);
            }
            wdev->humActive = 1;
            snd_StartLoopSource3D_58AD55(
                &wdev->humLoop,
                &wdev->base.pose.position,
                &wdev->base.pose.velocity,
                34.0f,
                0.80000001f,
                7,
                56,
                1u,
                0x7Fu,
                0x50u);
            wdev->thrumActive = 1;
            snd_StartLoopSource3D_58AD55(
                &wdev->thrumLoop,
                &wdev->base.pose.position,
                &wdev->base.pose.velocity,
                14.0f,
                0.60000002f,
                7,
                20,
                1u,
                0x78u,
                0x28u);
            sfxHolger_BindCraftGlows_4815A1(&wdev->glowAnim, wdev->base.inst);
            break;
        case MSG_EVENT_DESTROY:
            for (i = 0; i < wdev->numChildren; ++i)
            {
                if (wdev->childMsgIds[i] != 0xFFFF)
                    message_DestroyObject_46E051(wdev->childMsgIds[i]);
            }
            for (i = 0; i < 4; ++i)
            {
                if (wdev->wshldMsgIds[i] != 0xFFFF)
                    message_DestroyObject_46E051(wdev->wshldMsgIds[i]);
                if (wdev->vortexIds[i] != 0xFFFF)
                    message_DestroyObject_46E051(wdev->vortexIds[i]);
            }
            if (wdev->generatorId != 0xFFFF)
                message_DestroyObject_46E051(wdev->generatorId);
            if (wdev->humActive == 1)
                snd_StopSource_58ADA8(&wdev->humLoop);
            if (wdev->thrumActive == 1)
                snd_StopSource_58ADA8(&wdev->thrumLoop);
            deathFx = &wdev->initData->base.base.deathFx;
            sx_4a = wdev->initData;
            TierParam_40108C = ai_GetTierParam_40108C(wdev->aiVars);
            ai_ReleaseLevelObjectSlot_401718(wdev->aiVars, TierParam_40108C <= 0, &sx_4a->base.base.header, 0, deathFx);
            aiSys_DetachAiVars_40B096(&wdev->aiVars);
            sfxHolger_FreeGlowAnchor_481B7B(&wdev->glowAnim);
            object_DisposeInstance_4710E0(&wdev->base.inst->header);
            break;
        case MSG_EVENT_TICK:
            t = *(float *)data;
            switch (wdev->stateMachine)
            {
                case WORLD_DEVASTATOR_STATE_INITIAL:
                    wdev->stateMachine = WORLD_DEVASTATOR_STATE_RUNNING;
                    goto LABEL_37;
                case WORLD_DEVASTATOR_STATE_RUNNING:
LABEL_37:
                    l3d_RaycastSplineNodeList_4CC520(&wdev->base.pose.position.x, t,
                                                     wdev->initData->base.base.header.objCfg.eventTriggerNodes);
                    aiMovement_TickByState_404198(wdev->aiVars, t);
                    if (wdev->aiVars->movementState == AIMOVE_INACTIVE)
                        math_SetRotationAxesFromAngles_46F626(
                            &wdev->base.pose,
                            wdev->initData->base.base.header.spawnEulerXYZ.x,
                            wdev->initData->base.base.header.spawnEulerXYZ.y,
                            wdev->initData->base.base.header.spawnEulerXYZ.z);
                    qmemcpy(&wdev->prevFrameXform, wdev, sizeof(wdev->prevFrameXform));
                    worldDevastator_TickSwingFall_4BAE1B(wdev, t);
                    worldDevastator_TickHoverBob_4BAC53(wdev, t);
                    math_BuildMatrix4x3FromPose_46F260(&wdev->base.inst->part0.matrix, &wdev->base.pose, wdev->scaleX);
                    worldDevastator_TickVacuumParticles_4BBCA5(wdev);
                    worldDevastator_ApplyVacuumPullToPlayer_4BAD35(wdev, t);
                    if (wdev->swingActiveByte)
                    {
                        *((uint8_t *)a3 + 24) = 16; /* v76: sub-event 0x10 */
                        a3[0] = self->Id;
                        for (j = 0; j < 4; ++j)
                        {
                            if (wdev->vortexIds[j] != 0xFFFF)
                            {
                                message_PingTarget_46D80A(wdev->vortexIds[j], MSG_EVENT_COMMAND, a3);
                                wdev->vortexIds[j] = (uint16_t)-1;
                            }
                        }
                        wdev->stateMachine = WORLD_DEVASTATOR_STATE_DYING;
                        if (wdev->thrumActive == 1)
                        {
                            wdev->thrumActive = 0;
                            snd_StopSource_58ADA8(&wdev->thrumLoop);
                        }
                        worldObjects_ApplyGameEvent_4C1717(
                            wdev->initData->base.base.deathFx.flagId,
                            wdev->initData->base.base.deathFx.flagValue,
                            wdev->initData->base.base.deathFx.counterAId,
                            wdev->initData->base.base.deathFx.counterADelta,
                            wdev->initData->base.base.deathFx.counterBId,
                            wdev->initData->base.base.deathFx.counterBDelta);
                        message_RemoveFromGroup_46D679(wdev->msgGroupFactionId, self);
                        wdev->msgGroupFactionId = (uint16_t)-1;
                        ai_MarkMessageUntargetable_402644(self);
                        ai_CountEnemyDestroyed_403BB9(self);
                    }
                    goto LABEL_52;
                case WORLD_DEVASTATOR_STATE_DYING:
                    l3d_RaycastSplineNodeList_4CC520(&wdev->base.pose.position.x, t,
                                                     wdev->initData->base.base.header.objCfg.eventTriggerNodes);
                    worldDevastator_TickCrashFall_4BB603(wdev, t);
                    worldDevastator_TickSwingFall_4BAE1B(wdev, t);
                    math_BuildMatrix4x3FromPose_46F260(&wdev->base.inst->part0.matrix, &wdev->base.pose, wdev->scaleX);
                    goto LABEL_52;
                case WORLD_DEVASTATOR_STATE_DESTROYED_SPIN:
                    worldDevastator_TickDestroyedSpin_4BBB40(wdev, t);
                    scaleXYZ.z = wdev->scaleX;
                    scaleXYZ.x = scaleXYZ.z;
                    scaleXYZ.y = wdev->scaleY;
                    math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&wdev->base.inst->part0.matrix, &wdev->base.pose, &scaleXYZ);
                    goto LABEL_52;
                case WORLD_DEVASTATOR_STATE_DESPAWNING:
                    /* lifetime = visRadius * 3.0f (flt_5C1218) */
                    lifetime = wdev->visRadius * 3.0f;
                    explosions_SpawnFireBurstSized_4C300B(&wdev->base.pose.position, lifetime);
                    worldDevastator_PlayDespawnSfx_4BA736(&wdev->base.pose);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                default:
LABEL_52:
                    if (wdev->initData->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&wdev->base.pose.position))
                    {
                        if (++wdev->offscreenTicks > 20)
                        {
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                    }
                    else
                    {
                        wdev->offscreenTicks = 0;
                    }
                    if (wdev->glowAnim.typeAndFlags != 255)
                        sfxHolger_TickGlowAnchor_481C4E(&wdev->glowAnim, wdev->base.inst, *(float *)data);
                    aiSys_DestroyAiCraftAtPathEnd_40B24C(wdev->aiVars);
                    break;
            }
            break;
        case MSG_EVENT_RENDER:
            view = data;
            if (object_QueueIfVisible_4715B2(*(void **)data, &wdev->base.inst->header, &wdev->base.pose.position, wdev->visRadius)
                && wdev->glowAnim.typeAndFlags != 255)
            {
                sfxHolger_RenderGlowAnchor_481D18(&wdev->glowAnim, &wdev->base.inst->header, (struct game_mission_render_payload *)view);
            }
            if (wdev->humActive)
            {
                raytest_GetWorldBoundingCenter_466142(wdev->base.inst, &outCenter);
                snd_Update3DSource_58A620(&wdev->humLoop, &outCenter, &wdev->base.pose.velocity, 0x7Fu);
            }
            if (wdev->thrumActive)
            {
                object_GetAnchorTransform_471F3F(wdev->base.inst, VACU0_600834, 0, dst, 0, 0);
                snd_Update3DSource_58A620(&wdev->thrumLoop, dst, &wdev->base.pose.velocity, 0x78u);
            }
            for (k = 0; k < 4; ++k)
            {
                if (wdev->vortexDeathFxIds[k] != 0xFFFF)
                    message_PingTarget_46D80A(wdev->vortexDeathFxIds[k], MSG_EVENT_PART_DRAW, data);
            }
            break;
        case MSG_EVENT_HIT:
            hitPayload = data;
            if (hitPayload->impactOrigin)
            {
                if (wdev->shieldActive)
                {
                    sfxJens_OffsetHitPointAlongNormal_485543(&hitPayload->impactOrigin->position.x, 0, &origin, 0.2f);
                    explosions_SpawnIonFlashLarge_4C3534(&origin, 0.2f, 0.80000001f, 0);
                    snd_PlayOneShot3D_58A6E3(0, &wdev->base.pose.position, &wdev->base.pose.velocity, 24.0f, 0.30000001f, 0, 53, 0x7Fu, 0x46u);
                }
                else
                {
                    sfxJens_SpawnProjectileImpactByType_485A4A(hitPayload);
                    snd_PlayOneShot3D_58A6E3(0, &wdev->base.pose.position, &wdev->base.pose.velocity, 24.0f, 0.69999999f, 0, 42, 0x7Fu, 0x50u);
                }
                if (wdev->stateMachine < WORLD_DEVASTATOR_STATE_DESTROYED_SPIN)
                {
                    if (hitPayload->impactOrigin->hitPartRecord)
                    {
                        name = (char *)hitPayload->impactOrigin->hitPartRecord;
                        if (*name == 102 && name[1] == 95 && !wdev->shieldActive)
                        {
                            v66 = name[3] - 49;
                            if (v66 >= 4)
                                _assert(WHICH_GTEQ_ZERO_AND_WHICH_LTEQ_3_600874, WORLD_DEVASTATOR_C_60083C, 2043);
                            if (wdev->perVortexHitPoints[v66] > 0)
                            {
                                wdev->perVortexHitPoints[v66] -= hitPayload->damageAmount;
                                if (wdev->perVortexHitPoints[v66] <= 0)
                                {
                                    if (wdev->vortexIds[v66] != 0xFFFF)
                                    {
                                        *((uint8_t *)dataa + 24) = 16; /* v65: sub-event 0x10 */
                                        LODWORD(dataa[0]) = self->Id;
                                        message_PingTarget_46D80A(wdev->vortexIds[v66], MSG_EVENT_COMMAND, dataa);
                                        wdev->vortexDyingIds[v66] = wdev->vortexIds[v66];
                                        wdev->vortexIds[v66] = (uint16_t)-1;
                                    }
                                    if (wdev->vortexFollowerIds[v66] != 0xFFFF)
                                    {
                                        /* Payload type: struct sfxObj_detach_init_args (0x30), seeded here and completed by sfxObj_SpawnDetachedPart_4876B9. */
                                        sfxObj_SetDefaultDetachArgs_487627(v62);
                                        PositionById_46E438 = message_GetPositionById_46E438(wdev->vortexFollowerIds[v66]);
                                        PartByName_471C50 = object_FindPartByName_471C50(&wdev->base.inst->header, name, 0);
                                        sfxObj_GetPartWorldMatrix_486C70(PartByName_471C50, &v63);
                                        v62[8] = PositionById_46E438->position.x - v63.m[9];
                                        v62[9] = PositionById_46E438->position.y - v63.m[10];
                                        v62[10] = PositionById_46E438->position.z - v63.m[11];
                                        v62[2] = 0.0f;
                                        v62[3] = 0.30000001f;
                                        v62[4] = 0.0f;
                                        v62[5] = 1.2f;
                                        v62[11] = 45.0f;
                                        v62[6] = -1.0f;
                                        v22 = sfxObj_SpawnDetachedPart_4876B9(v62, self, name);
                                        wdev->vortexDeathFxIds[v66] = v22;
                                        message_DestroyObject_46E051(wdev->vortexFollowerIds[v66]);
                                        wdev->vortexFollowerIds[v66] = (uint16_t)-1;
                                        wdev->vortexDeadMask |= 1 << v66;
                                        ++wdev->killedVortexCount;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (hitPayload->projectileMsgId != 0xFFFF)
                message_DestroyObject_46E051(hitPayload->projectileMsgId);
            break;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            break;
        case MSG_EVENT_COMMAND:
            v41 = *((char *)data + 24);
            if (v41 == 1)
            {
                aiMovement_RequestPathSwitch_40667C(
                    wdev->aiVars,
                    *(const float *)data,
                    *((char *)data + 9),
                    *((char *)data + 10),
                    *((char *)data + 8),
                    /* counterThreshold is the DWORD at payload +4, not a byte at +1.
                     * 0x4BA2D3 `mov eax, dword ptr [edx+4]` -- same as every
                     * other call site of 0x40667C. */
                    *((int *)data + 1));
            }
            else if (v41 == 15)
            {
                v40 = *((uint16_t *)data + 1);
                if (*((uint16_t *)data + 1))
                {
                    if (v40 == 1)
                    {
                        wdev->generatorId = (uint16_t)-1;
                        wdev->shieldActive = 0;
                        for (m = 0; m < 4; ++m)
                        {
                            if (wdev->wshldMsgIds[m] != 0xFFFF)
                            {
                                message_DestroyObject_46E051(wdev->wshldMsgIds[m]);
                                wdev->wshldMsgIds[m] = (uint16_t)-1;
                            }
                        }
                        worldObjects_ApplyGameEvent_4C1717(
                            wdev->initData->shieldDownEvent.flagId,
                            wdev->initData->shieldDownEvent.flagValue,
                            wdev->initData->shieldDownEvent.counterAId,
                            wdev->initData->shieldDownEvent.counterADelta,
                            wdev->initData->shieldDownEvent.counterBId,
                            wdev->initData->shieldDownEvent.counterBDelta);
                    }
                    else if (v40 == 2)
                    {
                        for (n = 0; n < 4; ++n)
                        {
                            if (wdev->vortexDyingIds[n] == *(uint16_t *)data)
                                wdev->vortexDyingIds[n] = (uint16_t)-1;
                        }
                    }
                }
                else
                {
                    for (ii = 0; ii < wdev->numChildren; ++ii)
                    {
                        if (wdev->childMsgIds[ii] == *(uint16_t *)data)
                            wdev->childMsgIds[ii] = (uint16_t)-1;
                    }
                }
            }
            break;
        case MSG_EVENT_PART_EXPIRED:
            v59 = data;
            for (jj = 0; jj < 4; ++jj)
            {
                if (wdev->vortexDeathFxIds[jj] == *v59)
                {
                    colorWord = -1;
                    wdev->vortexDeathFxIds[jj] = (uint16_t)-1;
                    if (wdev->vortexDyingIds[jj] != 0xFFFF)
                    {
                        message_DestroyObject_46E051(wdev->vortexDyingIds[jj]);
                        wdev->vortexDyingIds[jj] = (uint16_t)-1;
                    }
                    worldPos = *(math_vec3 *)(v59 + 2);
                    v57 = 1082130432;   /* 4.0f */
                    v56 = 1077936128;   /* 3.0f */
                    explosions_SpawnFireBurstSized_4C300B(&worldPos, 15.0f);
                    weapons_SpawnDeathLight_4C3C64(&worldPos);
                    worldDevastator_PlayDespawnSfx_4BA736(&wdev->base.pose);
                    /* ring 1 (fire sphere): ffRadius = 1.2f*3.0f (flt_5C121C), ffStrength = 0.75f*3.0f (flt_5C1220) */
                    ffRadius = 1.2f * (*(float *)&v56);
                    ffStrength = 0.75f * (*(float *)&v56);
                    sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &worldPos, 0, 0, ffStrength, ffRadius, 1.0f, 0.60000002f);
                    /* ring 2 (big): ffRadius = 1.9f*3.0f (flt_5C1224), ffStrength = 0.75f*3.0f (flt_5C1220) */
                    ffRadius = 1.9f * (*(float *)&v56);
                    ffStrength = 0.75f * (*(float *)&v56);
                    sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_BIG, &worldPos, 0, &colorWord, ffStrength, ffRadius, 2.0f, 1.0f);
                    v53 = 40;
                    for (kk = 0; kk < v53; ++kk)
                    {
                        /* scale = 4.0f (flt_5C1228 divisor 2.0) */
                        scale = (*(float *)&v57) / 2.0f;
                        sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, scale, 60, 0, 0);
                        outScaled.x = outScaled.x + worldPos.x;
                        outScaled.y = outScaled.y + worldPos.y;
                        outScaled.z = outScaled.z + worldPos.z;
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.5f, 2.8f);
                        v47 = rand() & 0x7F;
                        /* lifetime = |(v47 - 64.0)/320.0| + 0.2 (flt_5C122C/flt_5C1230/dbl_5C1238) */
                        lifetime = (float)(fabs(((double)v47 - 64.0) / 320.0) + 0.20000000298023224);
                        v45 = rand() & 0x7F;
                        /* chunkScale = |(v45 - 64.0)/25.6| + 2.8 (flt_5C1240/dbl_5C1248) */
                        chunkScale = (float)(fabs(((double)v45 - 64.0) / (double)25.6f) + 2.799999952316284);
                        v43 = rand() & 0x7F;
                        /* spawnRate = |(v43 - 64.0)/12.8| + 12.0 (flt_5C1250/dbl_5C1258) */
                        spawnRate = (float)(fabs(((double)v43 - 64.0) / (double)12.8f) + 12.0);
                        sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, spawnRate, chunkScale, lifetime);
                    }
                    return 1;
                }
            }
            break;
        default:
            return 1;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  004BA556 -- worldDevastator_OnAiAttached_4BA556                 */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_OnAiAttached_4BA556(struct message_object *self, void *unused, void *userData)
{
    float *p_typeCode;
    struct worldDevastator_state *wdev;

    (void)unused;
    (void)userData;
    wdev = self->vars;
    p_typeCode = (float *)&wdev->initData->base.base.header.typeCode;
    wdev->stateMachine = WORLD_DEVASTATOR_STATE_INITIAL;
    wdev->perVortexHitPoints[3] = ai_LoadOrCacheTierParam_401000(
                                               wdev->aiVars,
                                               &wdev->initData->base.base.hitPoints,
                                               &wdev->initData->base.base.header);
    wdev->perVortexHitPoints[2] = wdev->perVortexHitPoints[3];
    wdev->perVortexHitPoints[1] = wdev->perVortexHitPoints[2];
    wdev->perVortexHitPoints[0] = wdev->perVortexHitPoints[1];
    wdev->vortexDeadMask = 0;
    wdev->killedVortexCount = 0;
    wdev->shieldActive = 1;
    wdev->bouncePhase = (float)(((rand() & 0x7F) - 64.0) / (double)64.064064f);
    wdev->bounceRate = p_typeCode[42];
    wdev->swingAngle = 0.0f;
    wdev->swingProgress = 0.0f;
    if (!(p_typeCode[44] > 0.0f))
        _assert(PARAM_DAMAGETILTTIME_GT_ZERO_6008C8, WORLD_DEVASTATOR_C_600890, 295);
    wdev->swingProgressDelta = 1.0f / p_typeCode[44];
    wdev->swingMaxAngle = p_typeCode[43];
    wdev->slerpT = 0.0f;
    wdev->swingDirByte = 0;
    wdev->swingActiveByte = 0;
    wdev->vacuumCooldownTimer = 0.0f;
    wdev->vacuumPullAngleCos = (float)cos((double)p_typeCode[game_DifficultyIndex_705508 + 55] * 0.017453292f);
    wdev->vacuumPullMaxDist = p_typeCode[game_DifficultyIndex_705508 + 54];
    wdev->vacuumPullStrength = p_typeCode[game_DifficultyIndex_705508 + 56];
    ai_SetFaction_401954(wdev->aiVars, wdev->initData->faction);
}

/* ------------------------------------------------------------------ */
/*  004BA736 -- worldDevastator_PlayDespawnSfx_4BA736               */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_PlayDespawnSfx_4BA736(math_pose *pose)
{
    snd_PlayOneShot3D_58A6E3(0, &pose->position, &pose->velocity, 25.0f, 0.80000001f, 0, 35, 0x7Fu, 0x64u);
}

/* ------------------------------------------------------------------ */
/*  004BA75E -- worldDevastator_SpawnTurretsAndShieldGen_4BA75E     */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_SpawnTurretsAndShieldGen_4BA75E(struct worldDevastator_state *wdev)
{
    struct message_object *message;
    struct message_object *v2;
    struct message_object *v3;
    struct message_object *v4;
    struct message_object *v5;
    struct message_object *v6;
    uint16_t msgId;
    void *boxes[5];             /* BoxByName / v9 / v10 / v11 / v12 (contiguous; iterated as array) */
    int i;
    int v14;
    struct worldDevastator_wgun_init initData;      /* [esp+20h] [ebp-94h] BYREF */
    /* decomp v16 + x + dst[16] + craftMsgId -- one contiguous 72-byte WGEN
       spawn payload at [ebp-58h], handed to message_NewObject_46DB96 as
       initData. The decompiler types the first slot as a bare math_vec3 because only
       the leading position is written back through the OUT parameter, but
       object_GetAnchorTransform_471F3F fills the full 48-byte
       math_pose and worldDevastator_HandleMessageWgen_4BF142 INIT
       qmemcpy's 0x30 bytes out of it -- so a bare math_vec3 here overflows the
       local by 36 bytes. The layout matches the existing
       worldDevastator_wgen_init mirror exactly:
         +0x00 anchorXform   (48 B)  <- decomp v16        [ebp-58h]
         +0x30 scaleMul      (float) <- decomp x          [ebp-28h]
         +0x34 tierParams[4] (16 B)  <- decomp dst[16]    [ebp-24h]
         +0x44 parentMsgId   (u16)   <- decomp craftMsgId [ebp-14h]
       read by HandleMessageWgen_4BF142 at +0x30 (scale) and +0x44 (parent id),
       and by OnAiAttachedWgen_4BF9A0 at +0x34 (AI tier params). */
    struct worldDevastator_wgen_init wgenInit;      /* [esp+5Ch] [ebp-58h] BYREF */
    float a3;                                       /* [esp+A4h] [ebp-10h] BYREF */
    struct object_anchor_iter iterator;             /* [esp+A8h] [ebp-Ch]  BYREF */

    a3 = 0.033333335f;
    initData.scaleMul = wdev->initData->base.base.header.scaleXYZ.x;
    /* Five record-relative BYTE displacements at +0xE4..+0xF4, naming the
     * turret and shield-generator template boxes. The binary loads each as a
     * dword and adds the record base plainly:
     *   004BA780  8b 91 e4 00 00 00   mov edx,[ecx+0E4h]
     *   004BA789  03 50 34            add edx,[eax+34h]
     * and the same shape at 0xE8 / 0xEC / 0xF0 / 0xF4.
     *
     * Two things were wrong here. The first two read *(int8_t *), so 273
     * (0x111) arrived as 0x11 and 303 (0x12F) as 0x2F. And all five put the
     * cast outside the addition, scaling the displacement by
     * sizeof(struct acraft_def) = 224 -- boxes[4] landed 88 KB out, past the
     * end of a 53 KB level block.
     *
     * All five lookups then returned NULL and the guard below returned before
     * the anchor loop, so not one turret and no shield generator was ever
     * created. This is the same defect the comment at the splineByteOffset
     * site above describes; it was fixed there and missed here. */
    boxes[0] = l3d_FindBoxByName_4CBA48(
                   (const char *)wdev->initData + wdev->initData->turretBoxNameOffset[0]);
    boxes[1] = l3d_FindBoxByName_4CBA48(
                   (const char *)wdev->initData + wdev->initData->turretBoxNameOffset[1]);
    boxes[2] = l3d_FindBoxByName_4CBA48(
                   (const char *)wdev->initData + wdev->initData->turretBoxNameOffset[2]);
    boxes[3] = l3d_FindBoxByName_4CBA48(
                   (const char *)wdev->initData + wdev->initData->turretBoxNameOffset[3]);
    boxes[4] = l3d_FindBoxByName_4CBA48(
                   (const char *)wdev->initData + wdev->initData->turretBoxNameOffset[4]);
    initData.parentMsgId = wdev->aiVars->craftMsgId;
    for (i = 0; i < 5; ++i)
    {
        if (!boxes[i])
            return;
    }
    wdev->numChildren = 0;
    /* object_First/NextAnchor return char (found flag) into a byte slot the
       binary masks with `and 0xff`; the `while (v14)` reads it full-width, so
       store the whole int to avoid looping on stack garbage. */
    v14 = (uint8_t)object_FirstAnchor_47244E(&wdev->base.inst->header, &iterator);
    while (v14)
    {
        object_GetAnchorTransform_471F3F(wdev->base.inst, iterator.name, 0, &initData.anchorXform.position, 0, 0);
        if (iterator.name[0] == 's' && iterator.name[1] == 'p' && iterator.name[2] == 't')
        {
            initData.turretType = WORLD_DEVASTATOR_TURRET_SPT;
            initData.box = boxes[4];
            message = message_GetById_46E422(wdev->aiVars->craftMsgId);
            msgId = message_NewObject_46DB96(
                        (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageWgun_4BC67C,
                        &initData,
                        MSG_EVENT_DESTROY,
                        message->priority + 1);
        }
        else if (iterator.name[0] == 'b' && iterator.name[1] == 't' && iterator.name[2] == 'm')
        {
            initData.turretType = WORLD_DEVASTATOR_TURRET_BTM;
            initData.box = boxes[3];
            v2 = message_GetById_46E422(wdev->aiVars->craftMsgId);
            msgId = message_NewObject_46DB96(
                        (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageWgun_4BC67C,
                        &initData,
                        MSG_EVENT_DESTROY,
                        v2->priority + 1);
        }
        else if (iterator.name[0] == 's' && iterator.name[1] == 'd' && iterator.name[2] == 'h')
        {
            initData.turretType = WORLD_DEVASTATOR_TURRET_SDH;
            initData.box = boxes[1];
            v3 = message_GetById_46E422(wdev->aiVars->craftMsgId);
            msgId = message_NewObject_46DB96(
                        (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageWgun_4BC67C,
                        &initData,
                        MSG_EVENT_DESTROY,
                        v3->priority + 1);
        }
        else if (iterator.name[0] == 't' && iterator.name[1] == 'p' && iterator.name[2] == 't')
        {
            initData.turretType = WORLD_DEVASTATOR_TURRET_TPT;
            initData.box = boxes[0];
            v4 = message_GetById_46E422(wdev->aiVars->craftMsgId);
            msgId = message_NewObject_46DB96(
                        (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageWgun_4BC67C,
                        &initData,
                        MSG_EVENT_DESTROY,
                        v4->priority + 1);
        }
        else
        {
            if (iterator.name[0] != 'b' || iterator.name[1] != 't' || iterator.name[2] != 'g')
                goto LABEL_6;
            initData.turretType = WORLD_DEVASTATOR_TURRET_BTG;
            initData.box = boxes[2];
            v5 = message_GetById_46E422(wdev->aiVars->craftMsgId);
            msgId = message_NewObject_46DB96(
                        (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageWgun_4BC67C,
                        &initData,
                        MSG_EVENT_DESTROY,
                        v5->priority + 1);
        }
        if (msgId != 0xFFFF)
        {
            message_PingTarget_46D80A(msgId, MSG_EVENT_TICK, &a3);
            wdev->childMsgIds[wdev->numChildren++] = msgId;
            if (wdev->numChildren >= 32)
                _assert(WDEV_NUMCHILDREN_LT_MAX_CHILD_OBJECTS_600920, WORLD_DEVASTATOR_C_6008E8, 881);
        }
LABEL_6:
        v14 = (uint8_t)object_NextAnchor_4724C7(&iterator);
    }
    memcpy(wgenInit.tierParams, &wdev->initData->shieldGenHitPoints, 0x10u);
    wgenInit.scaleMul = wdev->initData->base.base.header.scaleXYZ.x;
    wgenInit.parentMsgId = wdev->aiVars->craftMsgId;
    object_GetAnchorTransform_471F3F(wdev->base.inst, SHLD_600948, 0, &wgenInit.anchorXform.position, 0, 0);
    v6 = message_GetById_46E422(wdev->aiVars->craftMsgId);
    wdev->generatorId = message_NewObject_46DB96(
                            (int (__cdecl *)(struct message_object *, enum message_event_type, void *))worldDevastator_HandleMessageWgen_4BF142,
                            &wgenInit,
                            MSG_EVENT_DESTROY,
                            v6->priority + 1);
    if (wdev->generatorId == 0xFFFF)
        _assert(WDEV_GENERATORID_NEQ_NODE_NIL_600988, WORLD_DEVASTATOR_C_600950, 891);
    message_PingTarget_46D80A(wdev->generatorId, MSG_EVENT_TICK, &a3);
}

/* ------------------------------------------------------------------ */
/*  004BAC53 -- worldDevastator_TickHoverBob_4BAC53                 */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickHoverBob_4BAC53(struct worldDevastator_state *self_vars, float dt)
{
    math_vec3 dst;
    math_matrix4x3 m;
    math_vec3 src;

    self_vars->bouncePhase = dt * self_vars->bounceRate + self_vars->bouncePhase;
    if (self_vars->bouncePhase > 1.0f)
        self_vars->bouncePhase = self_vars->bouncePhase - 2.0f;
    math_BuildMatrix4x3FromPose_46F260(&m, &self_vars->base.pose, 1.0f);
    memset(&m.m[9], 0, 12);
    src.z = 0.0f;
    src.x = 0.0f;
    src.y = (float)(sin((double)self_vars->bouncePhase * 3.1415927f) * self_vars->initData->wobbleAmplitude * 0.25);
    math_TransformPoint_568950(&m, &src, &dst);
    self_vars->base.pose.position.x = self_vars->base.pose.position.x + dst.x;
    self_vars->base.pose.position.y = self_vars->base.pose.position.y + dst.y;
    self_vars->base.pose.position.z = self_vars->base.pose.position.z + dst.z;
}

/* ------------------------------------------------------------------ */
/*  004BAD35 -- worldDevastator_ApplyVacuumPullToPlayer_4BAD35      */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_ApplyVacuumPullToPlayer_4BAD35(struct worldDevastator_state *wdev, float dtUnused)
{
    (void)dtUnused;
    double v1;
    /* dst(position) + a[3](axisX/axisY/aux) form one contiguous anchor xform. */
    math_pose anchorXform;
    math_vec3 impulse;
    float v5;
    math_vec3 *position;
    float v7;

    object_GetAnchorTransform_471F3F(wdev->base.inst, VACU0_6009A8, 0, &anchorXform.position, 0, 0);
    position = world_GetCraftPositionVec_4D9D30(0);
    impulse.x = position->x - anchorXform.position.x;
    impulse.y = position->y - anchorXform.position.y;
    impulse.z = position->z - anchorXform.position.z;
    v5 = (float)math_Vec3Normalize_568A80(&impulse);
    v7 = (float)math_Vec3Dot_568B00(&anchorXform.axisX, &impulse);
    if (v7 > wdev->vacuumPullAngleCos && v5 < wdev->vacuumPullMaxDist)
    {
        v5 = wdev->vacuumPullMaxDist - v5;
        v1 = (double)v5 * wdev->vacuumPullStrength;
        v5 = (float)v1;
        v5 = (float)(-v1 * v5);
        impulse.x = impulse.x * v5;
        impulse.y = impulse.y * v5;
        impulse.z = impulse.z * v5;
        craft_SetImpulseVec3_40E72D(0, &impulse);
    }
}

/* ------------------------------------------------------------------ */
/*  004BAE1B -- worldDevastator_TickSwingFall_4BAE1B                */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickSwingFall_4BAE1B(struct worldDevastator_state *wdev, float dt)
{
    math_vec3 dst;
    math_matrix4x3 m;
    math_vec3 v4;
    math_quat q;
    float v6;
    math_vec3 v7;

    math_BuildMatrix4x3FromPose_46F260(&m, &wdev->base.pose, 1.0f);
    switch (wdev->killedVortexCount)
    {
        case 1u:
            wdev->swingDirByte = wdev->vortexDeadMask;
            if ((wdev->vortexDeadMask & 5) != 0)
            {
                if ((wdev->vortexDeadMask & 1) != 0)
                {
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &dst);
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos3, &v7);
                }
                else
                {
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &v7);
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos3, &dst);
                }
            }
            else if ((wdev->vortexDeadMask & 2) != 0)
            {
                math_TransformPoint_568950(&m, &wdev->vortexAnchorPos0, &v7);
                math_TransformPoint_568950(&m, &wdev->vortexAnchorPos2, &dst);
            }
            else
            {
                math_TransformPoint_568950(&m, &wdev->vortexAnchorPos0, &dst);
                math_TransformPoint_568950(&m, &wdev->vortexAnchorPos2, &v7);
            }
            wdev->swingAxis.x = v7.x - dst.x;
            wdev->swingAxis.y = v7.y - dst.y;
            wdev->swingAxis.z = v7.z - dst.z;
            wdev->swingProgress = dt * wdev->swingProgressDelta + wdev->swingProgress;
            if (wdev->swingProgress > 0.5f)
                wdev->swingProgress = 0.5f;
            wdev->swingAngle = (float)(sin((double)wdev->swingProgress * 3.1415927f) * wdev->swingMaxAngle);
            math_QuatFromAxisAngle_568C50(&wdev->currentSwingQuat, &wdev->swingAxis, wdev->swingAngle);
            math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisX, &v4);
            wdev->base.pose.axisX = v4;
            math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisY, &v4);
            wdev->base.pose.axisY = v4;
            break;
        case 2u:
            switch (wdev->vortexDeadMask)
            {
                case WORLD_DEVASTATOR_VORTEX_DEAD_0 | WORLD_DEVASTATOR_VORTEX_DEAD_1:
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos0, &v7);
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &dst);
                    wdev->swingActiveByte = 1;
                    break;
                case WORLD_DEVASTATOR_VORTEX_DEAD_0 | WORLD_DEVASTATOR_VORTEX_DEAD_2:
                    if ((wdev->swingDirByte & 1) != 0)
                    {
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos0, &dst);
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos2, &v7);
                    }
                    else
                    {
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos0, &v7);
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos2, &dst);
                    }
                    break;
                case WORLD_DEVASTATOR_VORTEX_DEAD_1 | WORLD_DEVASTATOR_VORTEX_DEAD_2:
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &dst);
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos2, &v7);
                    wdev->swingActiveByte = 1;
                    break;
                case WORLD_DEVASTATOR_VORTEX_DEAD_0 | WORLD_DEVASTATOR_VORTEX_DEAD_3:
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &v7);
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos2, &dst);
                    wdev->swingActiveByte = 1;
                    break;
                case WORLD_DEVASTATOR_VORTEX_DEAD_1 | WORLD_DEVASTATOR_VORTEX_DEAD_3:
                    if ((wdev->swingDirByte & 2) != 0)
                    {
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &v7);
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos3, &dst);
                    }
                    else
                    {
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &dst);
                        math_TransformPoint_568950(&m, &wdev->vortexAnchorPos3, &v7);
                    }
                    break;
                case WORLD_DEVASTATOR_VORTEX_DEAD_2 | WORLD_DEVASTATOR_VORTEX_DEAD_3:
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos0, &dst);
                    math_TransformPoint_568950(&m, &wdev->vortexAnchorPos1, &v7);
                    wdev->swingActiveByte = 1;
                    break;
                default:
                    break;
            }
            wdev->swingAxis.x = v7.x - dst.x;
            wdev->swingAxis.y = v7.y - dst.y;
            wdev->swingAxis.z = v7.z - dst.z;
            wdev->swingProgress = dt * wdev->swingProgressDelta + wdev->swingProgress;
            if (wdev->swingProgress > 0.5f)
            {
                if (wdev->swingActiveByte)
                    wdev->swingProgress = 0.5f;
                else
                    wdev->swingProgress = wdev->swingProgress - 2.0f;
            }
            v6 = (float)(sin((double)wdev->swingProgress * 3.1415927f) * wdev->swingMaxAngle);
            wdev->swingAngle = v6;
            wdev->slerpT = dt * wdev->swingProgressDelta + wdev->slerpT;
            if (wdev->slerpT >= 1.0f)
            {
                math_QuatFromAxisAngle_568C50(&wdev->currentSwingQuat, &wdev->swingAxis, wdev->swingAngle);
                math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisX, &v4);
                wdev->base.pose.axisX = v4;
                math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisY, &v4);
            }
            else
            {
                math_QuatFromAxisAngle_568C50(&wdev->targetSwingQuat, &wdev->swingAxis, wdev->swingAngle);
                math_QuatSlerp_568F60(&wdev->currentSwingQuat, &wdev->targetSwingQuat, wdev->slerpT, &q);
                math_QuatRotateVector_568D90(&q, &wdev->base.pose.axisX, &v4);
                wdev->base.pose.axisX = v4;
                math_QuatRotateVector_568D90(&q, &wdev->base.pose.axisY, &v4);
            }
            wdev->base.pose.axisY = v4;
            break;
        case 3u:
        case 4u:
            wdev->swingActiveByte = 1;
            wdev->swingProgress = dt * wdev->swingProgressDelta + wdev->swingProgress;
            if (wdev->swingProgress > 0.5f)
                wdev->swingProgress = 0.5f;
            v6 = (float)(sin((double)wdev->swingProgress * 3.1415927f) * wdev->swingMaxAngle);
            wdev->swingAngle = v6;
            wdev->slerpT = dt * wdev->swingProgressDelta + wdev->slerpT;
            if (wdev->slerpT >= 1.0f)
            {
                math_QuatFromAxisAngle_568C50(&wdev->currentSwingQuat, &wdev->swingAxis, wdev->swingAngle);
                math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisX, &v4);
                wdev->base.pose.axisX = v4;
                math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisY, &v4);
            }
            else
            {
                math_QuatFromAxisAngle_568C50(&wdev->targetSwingQuat, &wdev->swingAxis, wdev->swingAngle);
                math_QuatSlerp_568F60(&wdev->currentSwingQuat, &wdev->targetSwingQuat, wdev->slerpT, &q);
                math_QuatRotateVector_568D90(&q, &wdev->base.pose.axisX, &v4);
                wdev->base.pose.axisX = v4;
                math_QuatRotateVector_568D90(&q, &wdev->base.pose.axisY, &v4);
            }
            wdev->base.pose.axisY = v4;
            math_MatrixOrthonormalize_46F4C8(&wdev->base.pose);
            break;
        default:
            return;
    }
}

/* ------------------------------------------------------------------ */
/*  004BB603 -- worldDevastator_TickCrashFall_4BB603                */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickCrashFall_4BB603(struct worldDevastator_state *wdev, float dt)
{
    struct damage_event hitPayload;
    int i;
    float HeightAndNormal_4C8BA0;

    memcpy(wdev, &wdev->prevFrameXform, 0x30u);
    wdev->base.pose.velocity.y = 0.69999999f * dt + wdev->base.pose.velocity.y;
    wdev->base.pose.position.x = wdev->base.pose.velocity.x * dt + wdev->base.pose.position.x;
    wdev->base.pose.position.y = wdev->base.pose.velocity.y * dt + wdev->base.pose.position.y;
    wdev->base.pose.position.z = wdev->base.pose.velocity.z * dt + wdev->base.pose.position.z;
    HeightAndNormal_4C8BA0 = world_QueryHeightAndNormal_4C8BA0(
                                 wdev->base.pose.position.x,
                                 wdev->base.pose.position.z,
                                 &camera_QueryHeightAndNormalContext_7064A4,
                                 0);
    if (HeightAndNormal_4C8BA0 <= wdev->base.pose.position.y)
    {
        wdev->base.pose.position.y = HeightAndNormal_4C8BA0;
        wdev->stateMachine = WORLD_DEVASTATOR_STATE_DESTROYED_SPIN;
        wdev->scaleY = wdev->scaleX;
        wdev->collapseScaleFloor = wdev->scaleX * 0.89999998f;
        for (i = 0; i < 4; ++i)
        {
            if (wdev->vortexFollowerIds[i] != 0xFFFF)
            {
                message_DestroyObject_46E051(wdev->vortexFollowerIds[i]);
                wdev->vortexFollowerIds[i] = (uint16_t)-1;
            }
        }
        hitPayload.projectileMsgId = (uint16_t)-1;
        hitPayload.senderTargetMsgId = (uint16_t)-1;
        hitPayload.weaponClass = 7;
        hitPayload.damageAmount = (uint16_t)-1;
        hitPayload.impactOrigin = 0;
        for (i = 0; i < wdev->numChildren; ++i)
        {
            if (wdev->childMsgIds[i] != 0xFFFF)
            {
                message_PingTarget_46D80A(wdev->childMsgIds[i], MSG_EVENT_HIT, &hitPayload);
                wdev->childMsgIds[i] = (uint16_t)-1;
            }
        }
        worldDevastator_ScatterCrashDebris_4BB82D(wdev);
        worldDevastator_PlayCrashImpactSfx_4BB7E2(&wdev->base.pose);
    }
    memcpy(&wdev->prevFrameXform, wdev, 0x30u);
}

/* ------------------------------------------------------------------ */
/*  004BB7E2 -- worldDevastator_PlayCrashImpactSfx_4BB7E2           */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_PlayCrashImpactSfx_4BB7E2(struct math_pose *xform)
{
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 25.0f, 0.80000001f, 0, 117, 0x7Fu, 0x64u);
    snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 25.0f, 0.80000001f, 0, 119, 0x7Fu, 0x64u);
}

/* ------------------------------------------------------------------ */
/*  004BB82D -- worldDevastator_ScatterCrashDebris_4BB82D           */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_ScatterCrashDebris_4BB82D(struct worldDevastator_state *wdev)
{
    math_vec3 outCorner;
    int i;
    math_vec3 worldX;
    math_vec3 outEdgeY;
    math_vec3 outEdgeX;

    sfxJens_GetTargetBboxFaceEdges_4858E7(wdev->aiVars->craftMsgId, &outCorner, &outEdgeX, &outEdgeY, 1.05f);
    for (i = 0; i < 3; ++i)
    {
        worldX.x = outEdgeX.x / 3.0f * i + outCorner.x;
        worldX.z = outEdgeX.z / 3.0f * i + outCorner.z;
        worldX.y = world_QueryHeightAndNormal_4C8BA0(worldX.x, worldX.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        worldDevastator_SpawnCrashDebrisAt_4BB9DC(&worldX);
        worldX.x = outCorner.x + outEdgeY.x + outEdgeX.x / 3.0f * i;
        worldX.z = outCorner.z + outEdgeY.z + outEdgeX.z / 3.0f * i;
        worldX.y = world_QueryHeightAndNormal_4C8BA0(worldX.x, worldX.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        worldDevastator_SpawnCrashDebrisAt_4BB9DC(&worldX);
    }
    for (i = 1; i < 4; ++i)
    {
        worldX.x = outEdgeY.x / 5.0f * i + outCorner.x;
        worldX.z = outEdgeY.z / 5.0f * i + outCorner.z;
        worldX.y = world_QueryHeightAndNormal_4C8BA0(worldX.x, worldX.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        worldDevastator_SpawnCrashDebrisAt_4BB9DC(&worldX);
        worldX.x = outCorner.x + outEdgeX.x + outEdgeY.x / 5.0f * i;
        worldX.z = outCorner.z + outEdgeX.z + outEdgeY.z / 5.0f * i;
        worldX.y = world_QueryHeightAndNormal_4C8BA0(worldX.x, worldX.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        worldDevastator_SpawnCrashDebrisAt_4BB9DC(&worldX);
    }
}

/* ------------------------------------------------------------------ */
/*  004BB9DC -- worldDevastator_SpawnCrashDebrisAt_4BB9DC           */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_SpawnCrashDebrisAt_4BB9DC(math_vec3 *position)
{
    struct explosions_RGBA *v1;
    struct particle_emitter_init initData;
    float v3;
    float v4;

    v4 = 10.0f;
    v3 = 15.0f;
    initData.visRadius = 5.0f;
    initData.pos = *position;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -3.0f;
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0f;
    initData.axisSide.x = 1.0f;
    initData.axisSide.y = 0.0f;
    initData.axisSide.z = 0.0f;
    initData.spawnDiscRadius = 0.1f;
    initData.axisXSpreadDeg = 0;
    initData.axisSideSpreadDeg = 0;
    initData.spawnRate = 2.0f;
    initData.spawnRateRandom = 0.0f;
    initData.spawnRateDecay = 0.0f;
    initData.particleLifetime = 3.0f;
    initData.particleLifetimeRand = 0.0f;
    initData.drag = 0.80000001f;
    initData.reserved58 = 1.0f;
    initData.reserved5C = 0.0f;
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 14;
    initData.spriteFrameCount = 1;
    if (world_IsWaterAt_4CA7E6(position->x, position->z))
        v1 = explosions_PaletteWater_704080;
    else
        v1 = explosions_PaletteGround_7040E0;
    initData.colorPaletteArray = v1;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = (uint16_t)(int32_t)(256.0 * v4);
    initData.endSize = (uint16_t)(int32_t)(256.0 * v3);
    initData.particleCountdown = 4;
    initData.halObjectFlags = 150994944;
    initData.flags = 1;
    particle_SpawnEmitter_473344(&initData);
}

/* ------------------------------------------------------------------ */
/*  004BBB40 -- worldDevastator_TickDestroyedSpin_4BBB40            */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickDestroyedSpin_4BBB40(struct worldDevastator_state *wdev, float dt)
{
    double v2;
    math_vec3 dst;
    math_vec3 a3;
    float x;

    a3.x = 0.0f;
    a3.y = 1.0f;
    a3.z = 0.0f;
    v2 = math_Vec3Dot_568B00(&a3, &wdev->base.pose.axisY);
    x = (float)v2;
    if (v2 < 0.99959999f)
    {
        math_Vec3Cross_568B20(&wdev->swingAxis, &wdev->base.pose.axisY, &a3);
        if (math_Vec3Length_568A50(&wdev->swingAxis) > 9.9999997e-6f)
        {
            x = (float)(math_Acos_568110(x) * 57.29578f);
            if (3.0f * dt < x)
                x = 3.0f * dt;
            math_QuatFromAxisAngle_568C50(&wdev->currentSwingQuat, &wdev->swingAxis, x);
            math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisX, &dst);
            wdev->base.pose.axisX = dst;
            math_QuatRotateVector_568D90(&wdev->currentSwingQuat, &wdev->base.pose.axisY, &dst);
            wdev->base.pose.axisY = dst;
            math_MatrixOrthonormalize_46F4C8(&wdev->base.pose);
            wdev->scaleY = wdev->scaleY - (wdev->scaleX - wdev->collapseScaleFloor) * dt * 0.33000001f;
            if (wdev->scaleY < wdev->collapseScaleFloor)
                wdev->scaleY = wdev->collapseScaleFloor;
        }
    }
}


/* ------------------------------------------------------------------ */
/*  004BBCA5 -- worldDevastator_TickVacuumParticles_4BBCA5          */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickVacuumParticles_4BBCA5(struct worldDevastator_state *wdev)
{
    int v1;
    int v2;
    int v3;
    uint16_t emitterId;
    uint16_t emitterIda;
    float v6;
    struct particle_emitter_init initData;
    float v8;
    float v9;
    math_vec3 worldX;
    /* One buffer, not three locals. The original frame lays name[4], the
     * digit and the NUL out contiguously, so what reaches
     * object_GetAnchorTransform_471F3F is the C string "vacuN". Split into
     * separate locals the callee received an UNTERMINATED "vacu" followed by
     * whatever the frame held, never matched an anchor, and left the output
     * transform untouched -- measured as 0xCDCDCDCD in every component. The
     * emitter then spawned at that garbage position, far outside the world,
     * which is why the plume was nowhere to be seen. The `(void)v13;` below
     * was the tell. */
    char name[8];
    /* dst(position) + v15/v16/v17(axisX) form one contiguous anchor xform. */
    math_pose dst;
    float *v15 = &dst.axisX.x;
    float *v16 = &dst.axisX.y;
    float *v17 = &dst.axisX.z;

    wdev->vacuumCooldownTimer = wdev->vacuumCooldownTimer - 0.033333335f;
    if (wdev->vacuumCooldownTimer <= 0.0f)
    {
        wdev->vacuumCooldownTimer = 0.40000001f;
        qmemcpy(name, "vacu", 4);
        name[4] = (char)(rand() % 7 + 48);
        /* '3' and '6' fold onto '0', so the two outermost intakes never emit
         * and the centre one fires three times as often. That is the
         * original's behaviour, not a transcription slip. */
        if (name[4] == 51 || name[4] == 54)
            name[4] = 48;
        name[5] = 0;
        object_GetAnchorTransform_471F3F(wdev->base.inst, name, 0, &dst.position, 0, 0);
        worldX.x = *v15 * 6.0f + dst.position.x;
        worldX.z = *v17 * 6.0f + dst.position.z;
        worldX.y = world_QueryHeightAndNormal_4C8BA0(worldX.x, worldX.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
        wdev->vacuumActions[0].center = dst.position;
        wdev->vacuumActions[0].accel.x = 0.0f;
        wdev->vacuumActions[0].accel.y = 0.0f;
        wdev->vacuumActions[0].accel.z = 0.0f;
        wdev->vacuumActions[0].radiusSq = 144.0f;
        wdev->vacuumActions[0].pullStrength = 60.0f;
        wdev->vacuumActions[0].isLocal = 1;
        wdev->vacuumActions[1].center.x = *v15 * 3.0f + dst.position.x;
        wdev->vacuumActions[1].center.y = *v16 * 3.0f + dst.position.y;
        wdev->vacuumActions[1].center.z = *v17 * 3.0f + dst.position.z;
        wdev->vacuumActions[1].accel.x = 0.0f;
        wdev->vacuumActions[1].accel.y = 0.0f;
        wdev->vacuumActions[1].accel.z = 0.0f;
        wdev->vacuumActions[1].radiusSq = 60.0f;
        wdev->vacuumActions[1].pullStrength = -24.0f;
        wdev->vacuumActions[1].isLocal = 1;
        wdev->vacuumActions[2].center.x = dst.position.x;
        wdev->vacuumActions[2].center.y = dst.position.y;
        wdev->vacuumActions[2].center.z = dst.position.z;
        wdev->vacuumActions[2].accel.x = 0.0f;
        wdev->vacuumActions[2].accel.y = 0.0f;
        wdev->vacuumActions[2].accel.z = 0.0f;
        wdev->vacuumActions[2].radiusSq = 160.0f;
        wdev->vacuumActions[2].pullStrength = 80.0f;
        wdev->vacuumActions[2].isLocal = 1;
        wdev->vacuumActions[3].center.x = *v15 * 3.0f + dst.position.x;
        wdev->vacuumActions[3].center.y = *v16 * 3.0f + dst.position.y;
        wdev->vacuumActions[3].center.z = *v17 * 3.0f + dst.position.z;
        wdev->vacuumActions[3].accel.x = 0.0f;
        wdev->vacuumActions[3].accel.y = 0.0f;
        wdev->vacuumActions[3].accel.z = 0.0f;
        wdev->vacuumActions[3].radiusSq = 60.0f;
        wdev->vacuumActions[3].pullStrength = -35.0f;
        wdev->vacuumActions[3].isLocal = 1;
        v3 = rand() & 0x7F;
        v9 = (float)((fabs((v3 - 64.0) / (double)42.666668f) + 0.5) * 0.699999988079071);
        v2 = rand() & 0x7F;
        v8 = (float)((fabs((v2 - 64.0) / (double)42.666668f) + 0.5) * 0.300000011920929);
        initData.visRadius = 5.0f;
        initData.pos = worldX;
        initData.baseVel.x = 0.0f;
        initData.baseVel.y = -2.0f;
        memset(&initData.baseVel.z, 0, 16);
        initData.axisX.z = 1.0f;
        initData.axisSide.x = 1.0f;
        initData.axisSide.y = 0.0f;
        initData.axisSide.z = 0.0f;
        initData.spawnDiscRadius = 2.0f;
        initData.axisXSpreadDeg = 0;
        initData.axisSideSpreadDeg = 0;
        initData.spawnRate = 10.0f;
        initData.spawnRateRandom = 0.0f;
        initData.spawnRateDecay = 0.0f;
        initData.particleLifetime = 1.8f;
        initData.particleLifetimeRand = 0.0f;
        initData.drag = 0.80000001f;
        initData.reserved58 = 1.0f;
        initData.reserved5C = 0.0f;
        initData.spriteFrameArray = particle_MaterialList_704CC4 + 14;
        initData.spriteFrameCount = 1;
        initData.colorPaletteArray = particle_ColorPalette_704CC8;
        initData.colorAnimFrameCount = 16;
        initData.baseSize = (uint16_t)(int32_t)(256.0 * v9);
        initData.endSize = (uint16_t)(int32_t)(256.0 * v8);
        initData.particleCountdown = (int16_t)(int32_t)(10.0);
        initData.halObjectFlags = 150994944;
        initData.flags = 65;
        initData.childHandler = worldDevastator_HandleVacuumDebrisParticle_4BC353;
        emitterId = particle_SpawnEmitter_473344(&initData);
        particle_BindAction_47337B(emitterId, wdev->vacuumActions);
        particle_BindAction_47337B(emitterId, &wdev->vacuumActions[1]);
        v1 = rand() & 0x7F;
        v6 = (float)(fabs((v1 - 64.0) / 64.0) + 0.6000000238418579);
        v9 = 0.69999999f * v6;
        v8 = 0.1f;
        initData.visRadius = 5.0f;
        initData.pos = worldX;
        initData.baseVel.x = 0.0f;
        initData.baseVel.y = -1.8f;
        memset(&initData.baseVel.z, 0, 16);
        initData.axisX.z = 1.0f;
        initData.axisSide.x = 1.0f;
        initData.axisSide.y = 0.0f;
        initData.axisSide.z = 0.0f;
        initData.spawnDiscRadius = 0.80000001f;
        initData.axisXSpreadDeg = 0;
        initData.axisSideSpreadDeg = 0;
        initData.spawnRate = 40.0f;
        initData.spawnRateRandom = 0.0f;
        initData.spawnRateDecay = 0.0f;
        initData.particleLifetime = 1.0f;
        initData.particleLifetimeRand = 0.0f;
        initData.drag = 0.80000001f;
        initData.reserved58 = 1.0f;
        initData.reserved5C = 0.0f;
        initData.spriteFrameArray = particle_MaterialList_704CC4 + 14;
        initData.spriteFrameCount = 1;
        initData.colorPaletteArray = particle_ColorPalette_704CC8;
        initData.colorAnimFrameCount = 16;
        initData.baseSize = (uint16_t)(int32_t)(256.0 * v9);
        initData.endSize = (uint16_t)(int32_t)(256.0 * v8);
        initData.particleCountdown = (int16_t)(int32_t)(initData.spawnRate);
        initData.halObjectFlags = 150994944;
        initData.flags = 1;
        emitterIda = particle_SpawnEmitter_473344(&initData);
        particle_BindAction_47337B(emitterIda, &wdev->vacuumActions[2]);
        particle_BindAction_47337B(emitterIda, &wdev->vacuumActions[3]);
    }
}

/* ------------------------------------------------------------------ */
/*  004BC353 -- worldDevastator_HandleVacuumDebrisParticle_4BC353   */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_HandleVacuumDebrisParticle_4BC353(struct message_object *self, uint16_t eventType, void *data)
{
    double v3;
    float degrees;
    float v6;
    math_quat q;
    void **v8;
    float scale;
    struct worldDevastator_debrisParticle_state *debris;

    debris = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            v8 = data;
            debris->base.inst = object_LookupAndAllocInstance_4706D7(DEBRIS1_6009B0);
            if (!debris->base.inst)
                _assert(DEBRIS_INST_NEQ_NULL_6009F0, WORLD_DEVASTATOR_C_6009B8, 1450);
            debris->base.pose.position.x = *(float *)((char *)v8[0] + 4) + *(float *)((char *)v8[1] + 4);
            debris->base.pose.position.y = *(float *)((char *)v8[0] + 8) + *(float *)((char *)v8[1] + 8);
            debris->base.pose.position.z = *(float *)((char *)v8[0] + 12) + *(float *)((char *)v8[1] + 12);
            debris->base.pose.axisX.x = 0.0f;
            debris->base.pose.axisX.y = 0.0f;
            debris->base.pose.axisX.z = 1.0f;
            debris->base.pose.axisY.x = 0.0f;
            debris->base.pose.axisY.y = 1.0f;
            debris->base.pose.axisY.z = 0.0f;
            debris->baseScale = (float)(*(uint16_t *)((char *)v8[0] + 112) / 256.0 * (double)0.2f);
            scale = (float)(*(uint16_t *)((char *)v8[0] + 114) / 256.0 * (double)0.2f - debris->baseScale);
            if (*(float *)((char *)v8[1] + 28) == 0.0f)
                debris->scaleDelta = 0.0f;
            else
                debris->scaleDelta = scale / *(float *)((char *)v8[1] + 28);
            do
            {
                debris->spinAxis.x = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                debris->spinAxis.y = (float)(((rand() & 0x7F) - 64.0) / 64.0);
                debris->spinAxis.z = (float)(((rand() & 0x7F) - 64.0) / 64.0);
            }
            while (math_Vec3Length_568A50(&debris->spinAxis) == 0.0);
            math_Vec3Normalize_568A80(&debris->spinAxis);
            debris->spinRate = (float)(((rand() & 0x7F) - 64.0) / (double)0.35555556f);
            break;
        case MSG_EVENT_DESTROY:
            object_DisposeInstance_4710E0(&debris->base.inst->header);
            break;
        case MSG_EVENT_RENDER:
            v6 = *(float *)((char *)data + 8);
            debris->base.pose.position.x = *(float *)((char *)((void **)data)[0] + 4) + *(float *)((char *)((void **)data)[1] + 4);
            debris->base.pose.position.y = *(float *)((char *)((void **)data)[0] + 8) + *(float *)((char *)((void **)data)[1] + 8);
            debris->base.pose.position.z = *(float *)((char *)((void **)data)[0] + 12) + *(float *)((char *)((void **)data)[1] + 12);
            degrees = debris->spinRate * v6;
            math_QuatFromUnitAxisAngle_568CE0(&q, &debris->spinAxis, degrees);
            math_QuatRotateVector_568D90(&q, &debris->base.pose.axisX, &debris->base.pose.axisX);
            math_QuatRotateVector_568D90(&q, &debris->base.pose.axisY, &debris->base.pose.axisY);
            v3 = debris->scaleDelta * v6 + debris->baseScale;
            scale = (float)v3;
            if (v3 != 0.0)
            {
                math_BuildMatrix4x3FromPose_46F260(&debris->base.inst->part0.matrix, &debris->base.pose, scale);
                object_QueueIfVisible_4715B2(*(void **)((void **)data)[3], &debris->base.inst->header, &debris->base.pose.position, 1.0f);
            }
            break;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  helper -- WGUN RENDER per-mount transform (traverse/elev/recoil)  */
/*  Reproduces the per-node flags cascade inlined 3x in the original.  */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  004BC67C -- worldDevastator_HandleMessageWgun_4BC67C            */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_HandleMessageWgun_4BC67C(struct message_object *self, uint16_t eventType, void *data)
{
    float negX, negY, negZ;         /* aliased -translate scratch */
    float altX, altY, altZ;         /* aliased altTranslate+translate scratch */
    int turretType;
    int v52;
    double y;
    int v54;
    /* decomp a3[6] + v56 -- one contiguous 28-byte MSG_EVENT_COMMAND payload
     * ([esp+40h] and [esp+58h]); selector lives at +24. */
    int a3[7];
    struct damage_event *hitPayload;
    struct hob_node *nodeElevation;
    void **view;
    math_matrix4x3 *p_matrix;
    math_vec3 origin;
    math_pose *PositionById_46E438;
    math_matrix4x3 m;
    math_matrix4x3 a;
    float dt;
    math_pose *xform;
    math_matrix4x3 matrix;
    math_pose dst;
    math_matrix4x3 result;
    struct worldDevastator_wgun_init *wgunInitData;
    math_vec3 src;
    const char *a1;
    float scaleTmp;
    struct worldDevastator_wgun_state *state;

    state = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            wgunInitData = data;
            a1 = 0;
            if ((self->flagWord & 1) != 0)
                _assert(SIZEOF_WDEV_GUN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600A40, WORLD_DEVASTATOR_C_600A08, 2266);
            state->def = wgunInitData->box;
            switch (wgunInitData->turretType)
            {
                case WORLD_DEVASTATOR_TURRET_TPT: a1 = TPT_600A74; break;
                case WORLD_DEVASTATOR_TURRET_BTG: a1 = BTG_600A78; break;
                case WORLD_DEVASTATOR_TURRET_SDH: a1 = SDH_600A7C; break;
                case WORLD_DEVASTATOR_TURRET_SPT: a1 = SPT_600A80; break;
                case WORLD_DEVASTATOR_TURRET_BTM: a1 = BTM_600A84; break;
                default: break;
            }
            state->base.inst = object_LookupAndAllocInstance_4706D7(a1);
            if (!state->base.inst)
                _assert(WGUN_INST_NEQ_NULL_600AC0, WORLD_DEVASTATOR_C_600A88, 2280);
            state->turretType = wgunInitData->turretType;
            qmemcpy(state, &wgunInitData->anchorXform, 0x30u);
            state->base.pose.velocity.z = 0.0f;
            state->base.pose.velocity.y = 0.0f;
            state->base.pose.velocity.x = 0.0f;
            scaleTmp = 1.0f / state->base.inst->header.modelData->alpha;
            state->scale = scaleTmp * wgunInitData->scaleMul;
            math_BuildMatrix4x3FromPose_46F260(&state->base.inst->part0.matrix, &state->base.pose, state->scale);
            self->positionPtr = &state->base.pose.position;
            self->target = state->base.inst;
            state->msgGroup14Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            state->msgGroup6Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[6], self);
            state->partTraverse = object_FindPartByName_471C50(
                                      &state->base.inst->header,
                                      worldDevastator_turretParams_6004A8[state->turretType].traverseName,
                                      &state->nodeTraverse);
            state->partElevation = object_FindPartByName_471C50(
                                       &state->base.inst->header,
                                       worldDevastator_turretParams_6004A8[state->turretType].elevationName,
                                       &state->nodeElevation);
            state->partRecoil = object_FindPartByName_471C50(
                                    &state->base.inst->header,
                                    worldDevastator_turretParams_6004A8[state->turretType].recoilName,
                                    &state->nodeRecoil);
            state->traverseAngle = 0.0f;
            state->elevationAngle = 0.0f;
            state->cullRadius = state->base.inst->header.modelData->boundingRadius * state->scale;
            aiSys_AttachToCraft_40AC10(&state->aiVars, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))worldDevastator_OnAiAttachedWgun_4BDF56, 0);
            state->parentMsgId = wgunInitData->parentMsgId;
            xform = message_GetPositionById_46E438(wgunInitData->parentMsgId);
            math_BuildMatrix4x3FromPose_46F260(&matrix, xform, 1.0f);
            memset(&matrix.m[9], 0, 12);
            math_InvertMatrix4x3_568400(&result, &matrix);
            src.x = state->base.pose.position.x - xform->position.x;
            src.y = state->base.pose.position.y - xform->position.y;
            src.z = state->base.pose.position.z - xform->position.z;
            math_TransformPoint_568950(&result, &src, &dst.position);
            math_TransformPoint_568950(&result, &state->base.pose.axisX, &dst.axisX);
            math_TransformPoint_568950(&result, &state->base.pose.axisY, &dst.axisY);
            math_BuildMatrix4x3FromPose_46F260(&state->parentRelXform, &dst, 1.0f);
            return 1;
        case MSG_EVENT_DESTROY:
            aiSys_DetachAiVars_40B096(&state->aiVars);
            object_DisposeInstance_4710E0(&state->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(float *)data;
            PositionById_46E438 = message_GetPositionById_46E438(state->parentMsgId);
            math_BuildMatrix4x3FromPose_46F260(&a, PositionById_46E438, 1.0f);
            math_MultiplyMatrix4x3_5682E0(&a, &state->parentRelXform, &m);
            math_BuildPoseFromMatrix4x3_46F44C(&state->base.pose, &m);
            state->base.pose.velocity = PositionById_46E438->velocity;
            if (state->damageState)
            {
                if (state->damageState == 1)
                {
                    worldDevastator_TickFireCooldown_4BF088(state, dt * 4.0f);
                    state->explosionTimer = state->explosionTimer - dt;
                    if (!(state->explosionTimer > 0.0f))
                    {
                        if (--state->explosionBurstCount <= 0)
                        {
                            explosions_SpawnFireBurstSized_4C300B(&state->base.pose.position, state->cullRadius * 5.0f);
                            snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 24.0f, 0.60000002f, 0, 34, 0x7Du, 0x50u);
                            message_DestroyObject_46E051(self->Id);
                            return 1;
                        }
                        v54 = rand() % 3;
                        state->explosionTimer = v54 * 0.033333335f;
                        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 24.0f, 0.40000001f, 0, 42, 0x7Eu, 0x3Cu);
                        origin.x = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (state->cullRadius / 2.0))
                                           + state->base.pose.position.x);
                        y = state->base.pose.position.y;
                        v52 = rand() & 0x7F;
                        origin.y = (float)(y - fabs((v52 - 64.0) / (64.0 / (state->cullRadius / 2.0))));
                        origin.z = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (state->cullRadius / 2.0))
                                           + state->base.pose.position.z);
                        explosions_SpawnFireBurst_4C2D50(&origin);
                    }
                }
            }
            else
            {
                worldDevastator_TickFireCooldown_4BF088(state, dt * 4.0f);
                ai_PickTargetFromCategories_401A6A(state->aiVars, state->def->primaryCategory, state->def->secondaryCategory, dt);
                worldDevastator_TickWgunTracking_4BEB1D(state, dt);
                if (worldDevastator_TestFireGate_4BEFDB(state) == 1)
                    ai_TickBehaviorCallbackByIdx_4029DF(state->aiVars, dt, 0, 0);
            }
            aiSys_DestroyAiCraftAtPathEnd_40B24C(state->aiVars);
            return 1;
        case MSG_EVENT_RENDER:
            view = data;
            math_BuildMatrix4x3FromPose_46F260(&state->base.inst->part0.matrix, &state->base.pose, state->scale);
            turretType = state->turretType;
            if (turretType == 2)
            {
                /* SDH: elevation (X then Y) + recoil */
                p_matrix = &state->partElevation->matrix;
                nodeElevation = state->nodeElevation;
                math_SetIdentity_568550(p_matrix);
                if ((nodeElevation->flags & 1) != 0)
                {
                    negZ = -nodeElevation->translate.z;
                    negY = -nodeElevation->translate.y;
                    negX = -nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
                }
                if ((nodeElevation->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
                if ((nodeElevation->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
                math_RotateMatrixX_5686B0(p_matrix, state->elevationAngle);
                math_RotateMatrixY_568790(p_matrix, state->traverseAngle);
                if ((nodeElevation->flags & 8) != 0 && (nodeElevation->flags & 1) != 0)
                {
                    altZ = nodeElevation->altTranslate.z + nodeElevation->translate.z;
                    altY = nodeElevation->altTranslate.y + nodeElevation->translate.y;
                    altX = nodeElevation->altTranslate.x + nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, altX, altY, altZ);
                }
                else if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
                {
                    if ((nodeElevation->flags & 1) != 0)
                        math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(p_matrix, nodeElevation->altTranslate.x, nodeElevation->altTranslate.y, nodeElevation->altTranslate.z);
                }
                p_matrix = &state->partRecoil->matrix;
                nodeElevation = state->nodeRecoil;
                math_SetIdentity_568550(p_matrix);
                if ((nodeElevation->flags & 1) != 0)
                {
                    negZ = -nodeElevation->translate.z;
                    negY = -nodeElevation->translate.y;
                    negX = -nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
                }
                if ((nodeElevation->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
                if ((nodeElevation->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
                math_TranslateMatrix_568580(p_matrix, 0.0f, 0.0f,
                                            state->recoilOffset * worldDevastator_turretParams_6004A8[state->turretType].recoilMul);
                if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) == 0)
                {
                    if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
                    {
                        if ((nodeElevation->flags & 1) != 0)
                            math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
                        goto LABEL_139;
                    }
                    goto LABEL_107;
                }
LABEL_104:
                altZ = nodeElevation->altTranslate.z + nodeElevation->translate.z;
                altY = nodeElevation->altTranslate.y + nodeElevation->translate.y;
                altX = nodeElevation->altTranslate.x + nodeElevation->translate.x;
                math_TranslateMatrix_568580(p_matrix, altX, altY, altZ);
                goto LABEL_139;
            }
            if (turretType == WORLD_DEVASTATOR_TURRET_BTM)
            {
                /* BTM: traverse (Y) + elevation (X) + recoil (X) */
                p_matrix = &state->partTraverse->matrix;
                nodeElevation = state->nodeTraverse;
                math_SetIdentity_568550(p_matrix);
                if ((nodeElevation->flags & 1) != 0)
                {
                    negZ = -nodeElevation->translate.z;
                    negY = -nodeElevation->translate.y;
                    negX = -nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
                }
                if ((nodeElevation->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
                if ((nodeElevation->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
                math_RotateMatrixY_568790(p_matrix, state->traverseAngle);
                if ((nodeElevation->flags & 8) != 0 && (nodeElevation->flags & 1) != 0)
                {
                    altZ = nodeElevation->altTranslate.z + nodeElevation->translate.z;
                    altY = nodeElevation->altTranslate.y + nodeElevation->translate.y;
                    altX = nodeElevation->altTranslate.x + nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, altX, altY, altZ);
                }
                else if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
                {
                    if ((nodeElevation->flags & 1) != 0)
                        math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(p_matrix, nodeElevation->altTranslate.x, nodeElevation->altTranslate.y, nodeElevation->altTranslate.z);
                }
                p_matrix = &state->partElevation->matrix;
                nodeElevation = state->nodeElevation;
                math_SetIdentity_568550(p_matrix);
                if ((nodeElevation->flags & 1) != 0)
                {
                    negZ = -nodeElevation->translate.z;
                    negY = -nodeElevation->translate.y;
                    negX = -nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
                }
                if ((nodeElevation->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
                if ((nodeElevation->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
                math_RotateMatrixX_5686B0(p_matrix, state->elevationAngle);
                if ((nodeElevation->flags & 8) != 0 && (nodeElevation->flags & 1) != 0)
                {
                    altZ = nodeElevation->altTranslate.z + nodeElevation->translate.z;
                    altY = nodeElevation->altTranslate.y + nodeElevation->translate.y;
                    altX = nodeElevation->altTranslate.x + nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, altX, altY, altZ);
                }
                else if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
                {
                    if ((nodeElevation->flags & 1) != 0)
                        math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
                }
                else
                {
                    math_TranslateMatrix_568580(p_matrix, nodeElevation->altTranslate.x, nodeElevation->altTranslate.y, nodeElevation->altTranslate.z);
                }
                p_matrix = &state->partRecoil->matrix;
                nodeElevation = state->nodeRecoil;
                math_SetIdentity_568550(p_matrix);
                if ((nodeElevation->flags & 1) != 0)
                {
                    negZ = -nodeElevation->translate.z;
                    negY = -nodeElevation->translate.y;
                    negX = -nodeElevation->translate.x;
                    math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
                }
                if ((nodeElevation->flags & 2) != 0)
                    math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
                if ((nodeElevation->flags & 4) != 0)
                    math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
                math_RotateMatrixX_5686B0(p_matrix, state->elevationAngle);
                if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) == 0)
                {
                    if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
                    {
                        if ((nodeElevation->flags & 1) != 0)
                            math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
                        goto LABEL_139;
                    }
                    goto LABEL_107;
                }
                goto LABEL_104;
            }
            /* default (TPT/BTG/SPT): traverse (Y) + elevation (X) + recoil (Z) */
            p_matrix = &state->partTraverse->matrix;
            nodeElevation = state->nodeTraverse;
            math_SetIdentity_568550(p_matrix);
            if ((nodeElevation->flags & 1) != 0)
            {
                negZ = -nodeElevation->translate.z;
                negY = -nodeElevation->translate.y;
                negX = -nodeElevation->translate.x;
                math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
            }
            if ((nodeElevation->flags & 2) != 0)
                math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
            if ((nodeElevation->flags & 4) != 0)
                math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
            math_RotateMatrixY_568790(p_matrix, state->traverseAngle);
            if ((nodeElevation->flags & 8) != 0 && (nodeElevation->flags & 1) != 0)
            {
                altZ = nodeElevation->altTranslate.z + nodeElevation->translate.z;
                altY = nodeElevation->altTranslate.y + nodeElevation->translate.y;
                altX = nodeElevation->altTranslate.x + nodeElevation->translate.x;
                math_TranslateMatrix_568580(p_matrix, altX, altY, altZ);
            }
            else if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
            {
                if ((nodeElevation->flags & 1) != 0)
                    math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(p_matrix, nodeElevation->altTranslate.x, nodeElevation->altTranslate.y, nodeElevation->altTranslate.z);
            }
            p_matrix = &state->partElevation->matrix;
            nodeElevation = state->nodeElevation;
            math_SetIdentity_568550(p_matrix);
            if ((nodeElevation->flags & 1) != 0)
            {
                negZ = -nodeElevation->translate.z;
                negY = -nodeElevation->translate.y;
                negX = -nodeElevation->translate.x;
                math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
            }
            if ((nodeElevation->flags & 2) != 0)
                math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
            if ((nodeElevation->flags & 4) != 0)
                math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
            math_RotateMatrixX_5686B0(p_matrix, state->elevationAngle);
            if ((nodeElevation->flags & 8) != 0 && (nodeElevation->flags & 1) != 0)
            {
                altZ = nodeElevation->altTranslate.z + nodeElevation->translate.z;
                altY = nodeElevation->altTranslate.y + nodeElevation->translate.y;
                altX = nodeElevation->altTranslate.x + nodeElevation->translate.x;
                math_TranslateMatrix_568580(p_matrix, altX, altY, altZ);
            }
            else if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
            {
                if ((nodeElevation->flags & 1) != 0)
                    math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(p_matrix, nodeElevation->altTranslate.x, nodeElevation->altTranslate.y, nodeElevation->altTranslate.z);
            }
            p_matrix = &state->partRecoil->matrix;
            nodeElevation = state->nodeRecoil;
            math_SetIdentity_568550(p_matrix);
            if ((nodeElevation->flags & 1) != 0)
            {
                negZ = -nodeElevation->translate.z;
                negY = -nodeElevation->translate.y;
                negX = -nodeElevation->translate.x;
                math_TranslateMatrix_568580(p_matrix, negX, negY, negZ);
            }
            if ((nodeElevation->flags & 2) != 0)
                math_ScaleMatrix_5685F0(p_matrix, nodeElevation->scale.x, nodeElevation->scale.y, nodeElevation->scale.z);
            if ((nodeElevation->flags & 4) != 0)
                math_RotateMatrixByQuat_5690D0(p_matrix, &nodeElevation->quat);
            math_TranslateMatrix_568580(p_matrix, 0.0f, 0.0f,
                                        state->recoilOffset * worldDevastator_turretParams_6004A8[state->turretType].recoilMul);
            if ((nodeElevation->flags & 8) != 0 && (nodeElevation->flags & 1) != 0)
                goto LABEL_104;
            if ((nodeElevation->flags & 8) == 0 || (nodeElevation->flags & 1) != 0)
            {
                if ((nodeElevation->flags & 1) != 0)
                    math_TranslateMatrix_568580(p_matrix, nodeElevation->translate.x, nodeElevation->translate.y, nodeElevation->translate.z);
                goto LABEL_139;
            }
LABEL_107:
            math_TranslateMatrix_568580(p_matrix, nodeElevation->altTranslate.x, nodeElevation->altTranslate.y, nodeElevation->altTranslate.z);
LABEL_139:
            object_QueueIfVisible_4715B2(*view, &state->base.inst->header, &state->base.pose.position, state->cullRadius);
            return 1;
        case MSG_EVENT_HIT:
            hitPayload = data;
            if (ai_GetTierParam_40108C(state->aiVars) > 0)
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(hitPayload);
                snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 24.0f, 0.40000001f, 0, 42, 0x7Eu, 0x3Cu);
                if (ai_SubtractTierParam_4010BD(state->aiVars, hitPayload->damageAmount) <= 0)
                {
                    state->damageState = 1;
                    state->explosionBurstCount = 3;
                    state->explosionTimer = 0.0f;
                    message_RemoveFromGroup_46D679(state->msgGroup14Id, self);
                    message_RemoveFromGroup_46D679(state->msgGroup6Id, self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    worldObjects_ApplyGameEvent_4C1717(
                        state->def->deathFx.flagId,
                        state->def->deathFx.flagValue,
                        state->def->deathFx.counterAId,
                        state->def->deathFx.counterADelta,
                        state->def->deathFx.counterBId,
                        state->def->deathFx.counterBDelta);
                    ai_TargetingClearLockState_40262E(state->aiVars);
                    ai_MarkMessageUntargetable_402644(self);
                    *((uint8_t *)a3 + 24) = 15; /* v56: sub-event 0xF */
                    a3[0] = self->Id;
                    message_PingTarget_46D80A(state->parentMsgId, MSG_EVENT_COMMAND, a3);
                }
            }
            if (hitPayload->projectileMsgId != 0xFFFF)
                message_DestroyObject_46E051(hitPayload->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        default:
            return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  004BDF56 -- worldDevastator_OnAiAttachedWgun_4BDF56            */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_OnAiAttachedWgun_4BDF56(struct message_object *self, void *unused, void *userData)
{
    struct worldDevastator_wgun_state *wgun;
    float rangePrim;
    float angleDegPrim;
    struct worldDevastator_wgun_def *def;
    float rangeSec;
    float angleDegSec;

    (void)unused;
    (void)userData;
    wgun = self->vars;
    def = wgun->def;
    wgun->damageState = 0;
    wgun->aiVars->forcedOverrideFlag423 = 1;
    ai_LoadOrCacheTierParam_401000(wgun->aiVars, &def->hitPoints, 0);
    wgun->trackingSpeed = *(&def->trackingSpeedBase + game_DifficultyIndex_705508);
    wgun->trackingSpeed = wgun->trackingSpeed * 30.0f;
    if (!(wgun->trackingSpeed > 0.0f))
        _assert(WGUN_TRACKINGSPEED_GT_ZERO_600B0C, WORLD_DEVASTATOR_C_600AD4, 336);
    wgun->fireCooldown = 1.0f;
    wgun->recoilOffset = 0.0f;
    wgun->btmAnchorCycle = 0;
    angleDegPrim = *(&def->angleDegPrim + game_DifficultyIndex_705508);
    rangePrim = *(&def->rangePrim + game_DifficultyIndex_705508);
    angleDegSec = *(&def->angleDegSec + game_DifficultyIndex_705508);
    rangeSec = *(&def->rangeSec + game_DifficultyIndex_705508);
    if (wgun->turretType != WORLD_DEVASTATOR_TURRET_BTM)
    {
        if (rangePrim > 50.0f)
            rangePrim = 50.0f;
        if (rangeSec > 50.0f)
            rangeSec = 50.0f;
        if (angleDegPrim > 70.0f)
            angleDegPrim = 70.0f;
        if (angleDegSec > 70.0f)
            angleDegSec = 70.0f;
    }
    ai_BeginTargetSearch_4019BE(wgun->aiVars, angleDegPrim, rangePrim, angleDegSec, rangeSec);
    switch (wgun->turretType)
    {
        case WORLD_DEVASTATOR_TURRET_TPT:
            ai_RegisterBehaviorCallback_402761(
                wgun->aiVars, def->behaviorParam0, def->behaviorParam1, def->behaviorParam2, def->behaviorParam3,
                worldDevastator_FireTurretTpt_4BE329, 0,
                worldDevastator_turretParams_6004A8[wgun->turretType].projectileSpeed, 15.0f, 0.0f);
            break;
        case WORLD_DEVASTATOR_TURRET_BTG:
            ai_RegisterBehaviorCallback_402761(
                wgun->aiVars, def->behaviorParam0, def->behaviorParam1, def->behaviorParam2, def->behaviorParam3,
                worldDevastator_FireTurretBtg_4BE7A7, 0,
                worldDevastator_turretParams_6004A8[wgun->turretType].projectileSpeed, 15.0f, 0.0f);
            break;
        case WORLD_DEVASTATOR_TURRET_SDH:
            ai_RegisterBehaviorCallback_402761(
                wgun->aiVars, def->behaviorParam0, def->behaviorParam1, def->behaviorParam2, def->behaviorParam3,
                worldDevastator_FireTurretSdh_4BE4DC, 0,
                worldDevastator_turretParams_6004A8[wgun->turretType].projectileSpeed, 15.0f, 0.0f);
            break;
        case WORLD_DEVASTATOR_TURRET_SPT:
            ai_RegisterBehaviorCallback_402761(
                wgun->aiVars, def->behaviorParam0, def->behaviorParam1, def->behaviorParam2, def->behaviorParam3,
                worldDevastator_FireTurretSpt_4BE68F, 0,
                worldDevastator_turretParams_6004A8[wgun->turretType].projectileSpeed, 15.0f, 0.0f);
            break;
        case WORLD_DEVASTATOR_TURRET_BTM:
            ai_RegisterBehaviorCallback_402761(
                wgun->aiVars, def->behaviorParam0, def->behaviorParam1, def->behaviorParam2, def->behaviorParam3,
                worldDevastator_FireTurretBtm_4BE8A4, 0,
                worldDevastator_turretParams_6004A8[wgun->turretType].projectileSpeed, 50.0f, 0.0f);
            wgun->btmMissilesLeft = *(&def->btmMissileCount + game_DifficultyIndex_705508);
            break;
        default:
            break;
    }
    ai_SetFaction_401954(wgun->aiVars, 1);
}

/* ------------------------------------------------------------------ */
/*  004BE329 -- worldDevastator_FireTurretTpt_4BE329               */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_FireTurretTpt_4BE329(struct message_object *self, int subCounter)
{
    (void)subCounter;
    struct worldDevastator_wgun_state *state;
    float outClippedDist;
    float guidedTargetMsgIdAsFloat;
    struct math_pose xformPtr;
    struct math_pose dst;
    math_matrix4x3 outMatrix;

    state = self->vars;
    object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorTptPrimary_600B28, 0, &dst.position, &outMatrix, 0);
    object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorTptSecondary_600B2C, 1, &xformPtr.position, &outMatrix, 1);
    if (ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &dst, 0.5f, 0, &guidedTargetMsgIdAsFloat) == 1
        && ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &xformPtr, 0.5f, 0, &outClippedDist) == 1)
    {
        ai_FireProjectile_402A26(state->aiVars, WPN_TYPE_LASER_VARIANT_2, &dst,
                                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, guidedTargetMsgIdAsFloat);
        ai_FireProjectile_402A26(state->aiVars, WPN_TYPE_LASER_VARIANT_2, &xformPtr,
                                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, outClippedDist);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 12.0f, 0.30000001f, 0, 22, 0x6Eu, 0x3Cu);
        state->fireCooldown = 0.0f;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  004BE4DC -- worldDevastator_FireTurretSdh_4BE4DC               */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_FireTurretSdh_4BE4DC(struct message_object *self, int subCounter)
{
    (void)subCounter;
    struct worldDevastator_wgun_state *state;
    float outClippedDist;
    float guidedTargetMsgIdAsFloat;
    struct math_pose xformPtr;
    struct math_pose dst;
    math_matrix4x3 outMatrix;

    state = self->vars;
    object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorSdhPrimary_600B30, 0, &dst.position, &outMatrix, 0);
    object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorSdhSecondary_600B34, 1, &xformPtr.position, &outMatrix, 1);
    if (ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &dst, 0.5f, 0, &guidedTargetMsgIdAsFloat) == 1
        && ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &xformPtr, 0.5f, 0, &outClippedDist) == 1)
    {
        ai_FireProjectile_402A26(state->aiVars, WPN_TYPE_LASER_VARIANT_2, &dst,
                                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, guidedTargetMsgIdAsFloat);
        ai_FireProjectile_402A26(state->aiVars, WPN_TYPE_LASER_VARIANT_2, &xformPtr,
                                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, outClippedDist);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 12.0f, 0.30000001f, 0, 22, 0x6Eu, 0x3Cu);
        state->fireCooldown = 0.0f;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  004BE68F -- worldDevastator_FireTurretSpt_4BE68F               */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_FireTurretSpt_4BE68F(struct message_object *self, int itemIdx)
{
    struct worldDevastator_wgun_state *state;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;

    state = self->vars;
    if (itemIdx == 2)
    {
        object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorSptSecondary_600B40, 2, &dst.position, 0, 0);
    }
    else
    {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.06666667f, 0);
        object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorSptPrimary_600B38, itemIdx, &dst.position, 0, 0);
    }
    if (ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &dst, 0.5f, 0, &guidedTargetMsgIdAsFloat) == 1)
    {
        ai_FireProjectile_402A26(state->aiVars, WPN_TYPE_LASER_VARIANT_2, &dst,
                                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 12.0f, 0.30000001f, 0, 22, 0x6Eu, 0x3Cu);
        state->fireCooldown = 0.0f;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  004BE7A7 -- worldDevastator_FireTurretBtg_4BE7A7               */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_FireTurretBtg_4BE7A7(struct message_object *self, int itemIdx)
{
    struct worldDevastator_wgun_state *state;
    struct math_pose dst;
    float guidedTargetMsgIdAsFloat;

    state = self->vars;
    if (!itemIdx)
    {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.033333335f, 0);
        goto LABEL_5;
    }
    if (itemIdx == 1)
LABEL_5:
        object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorBtg_600B48, itemIdx, &dst.position, 0, 0);
    if (ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &dst, 0.5f, 0, &guidedTargetMsgIdAsFloat) == 1)
    {
        ai_FireProjectile_402A26(state->aiVars, WPN_TYPE_LASER_VARIANT_2, &dst,
                                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, guidedTargetMsgIdAsFloat);
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 12.0f, 0.30000001f, 0, 22, 0x6Eu, 0x3Cu);
        state->fireCooldown = 0.0f;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  004BE8A4 -- worldDevastator_FireTurretBtm_4BE8A4               */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_FireTurretBtm_4BE8A4(struct message_object *self, int subCounter)
{
    (void)subCounter;
    int64_t v2;
    uint16_t a1;                                        /* [esp+4h]  [ebp-60h] */
    struct weapons_ProjectileCommand lockOn;            /* [esp+8h]  [ebp-5Ch] BYREF */
    struct worldDevastator_wgun_state *state;           /* [esp+28h] [ebp-3Ch] */
    struct math_pose dst;                      /* [esp+2Ch] [ebp-38h] BYREF */
    int v13;                                            /* [esp+5Ch] [ebp-8h]  */
    float guidedTargetMsgIdAsFloat;                     /* [esp+60h] [ebp-4h]  BYREF */

    state = self->vars;
    v13 = 0;
    if (*(int *)&state->def[1].boxHeader[16] && !mission_GameSystemFlags_70547F[*(int *)&state->def[1].boxHeader[16]]
        || *(int *)&state->def[1].boxHeader[20]
        && mission_Counters_70525C[*(int *)&state->def[1].boxHeader[20]] < *(int *)&state->def[1].boxHeader[24])
    {
        return 0;
    }
    if (*(float *)&state->def[1].boxHeader[8] * 0.25 < ((math_vec3 *)ai_GetTargetGroupPosition_402549(state->aiVars, (math_pose *)&dst.position))->y)
        return 0;
    if (state->btmAnchorCycle >= 2)
        object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorBtmB_600B50, state->btmAnchorCycle & 1, &dst.position, 0, 0);
    else
        object_GetAnchorTransform_471F3F(state->base.inst, worldDevastator_anchorBtmA_600B4C, state->btmAnchorCycle & 1, &dst.position, 0, 0);
    v2 = state->btmAnchorCycle + 1;
    state->btmAnchorCycle = (uint16_t)((WORD2(v2) ^ ((BYTE4(v2) ^ v2) - BYTE4(v2)) & 3) - WORD2(v2));
    if (ai_TestLookaheadLineForFactionHit_403784(state->aiVars, &dst, 0.5f, 0, &guidedTargetMsgIdAsFloat) == 1)
    {
        lockOn.command = 0;
        lockOn.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(state->aiVars);
        lockOn.trackingPeriod = 0.0f;
        lockOn.trackingPeriod =
            (float)(*(int *)&state->def[1].boxHeader[4 * game_DifficultyIndex_705508 + 4]) * 0.033333335f; /* int frame count (fild) */
        lockOn.maxActiveTime = 0.0f;    /* decomp v6 = 0 -- handler substitutes 12.0f */
        lockOn.lockParam0C = 0.0f;      /* maxSpeed not > 0 keeps the default       */
        lockOn.lockParam10 = -1.0f;     /* maneuverFactor < 0 keeps the default     */
        lockOn.trackingMode = 0;
        a1 = ai_FireProjectile_402A26(
                 state->aiVars, WPN_TYPE_MISSILE_HEAVY, &dst,
                 &worldDevastator_turretParams_6004A8[state->turretType].projectileScale, 0,
                 worldDevastator_turretParams_6004A8[state->turretType].projectileSpeed, guidedTargetMsgIdAsFloat);
        if (*(int32_t *)&state->def[1].boxHeader[0])
        {
            message_PingTarget_46D80A(a1, MSG_EVENT_PROJECTILE_COMMAND, &lockOn);
            lockOn.command = 4;
            /* Read through a float lvalue: the binary moves the def dword
               verbatim and the handler consumes +0x18 as a float. */
            lockOn.value = *(float *)&state->def[1].boxHeader[12];
            message_PingTarget_46D80A(a1, MSG_EVENT_PROJECTILE_COMMAND, &lockOn);
        }
        snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 12.0f, 0.30000001f, 0, 22, 0x6Eu, 0x3Cu);
        if (!--state->btmMissilesLeft)
            return 1;
    }
    return v13;
}

/* ------------------------------------------------------------------ */
/*  004BEB1D -- worldDevastator_TickWgunTracking_4BEB1D            */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickWgunTracking_4BEB1D(struct worldDevastator_wgun_state *self, float dt)
{
    double v2;
    double v3;
    float x;
    float xa;
    math_vec3 axis;
    math_quat q;
    math_matrix4x3 matrix;
    math_vec3 a3;
    math_vec3 dst;
    math_matrix4x3 result;
    struct math_pose *targetXform;
    struct math_vec3 v13[4];
    struct math_vec3 src;
    float degrees;

    if (ai_HasValidTarget_40217A(self->aiVars) == 1 && ai_TargetInPrimaryCone_40232F(self->aiVars))
    {
        targetXform = (struct math_pose *)ai_GetTargetGroupPosition_402549(self->aiVars, (math_pose *)v13);
        ai_ComputeLeadAimPoint_4037D7(
            &self->base.pose.position, targetXform,
            worldDevastator_turretParams_6004A8[self->turretType].projectileSpeed, &src);
        math_BuildMatrix4x3FromPose_46F260(&matrix, &self->base.pose, 1.0f);
        math_InvertMatrix4x3_568400(&result, &matrix);
        math_TransformPoint_568950(&result, &src, &dst);
        dst.x = worldDevastator_turretParams_6004A8[self->turretType].lookaheadOffset.x * self->scale + dst.x;
        dst.y = worldDevastator_turretParams_6004A8[self->turretType].lookaheadOffset.y * self->scale + dst.y;
        dst.z = worldDevastator_turretParams_6004A8[self->turretType].lookaheadOffset.z * self->scale + dst.z;
        math_Vec3NormalizeTo_568AC0(&a3, &dst);
        math_SetRotationMatrixX_568740(&matrix, self->elevationAngle);
        math_RotateMatrixY_568790(&matrix, self->traverseAngle);
        math_TransformPoint_568950(&matrix, &wingmen_forwardAxis_600498, &dst);
        x = (float)math_Vec3Dot_568B00(&dst, &a3);
        v2 = math_Acos_568110(x) * 57.29578f;
        degrees = (float)v2;
        if (v2 > 0.001f)
        {
            if (self->trackingSpeed * dt < degrees)
                degrees = self->trackingSpeed * dt;
            math_Vec3Cross_568B20(&axis, &dst, &a3);
            math_Vec3Normalize_568A80(&axis);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &dst, &a3);
            axis.x = a3.x;
            axis.y = 0.0f;
            axis.z = a3.z;
            v3 = worldDevastator_SignedAngleXZ_4BEED3(&wingmen_forwardAxis_600498, &axis);
            degrees = (float)v3;
            xa = (float)-v3;
            math_SetRotationMatrixY_568820(&matrix, xa);
            math_TransformPoint_568950(&matrix, &a3, &axis);
            axis.x = 0.0f;
            self->traverseAngle = degrees;
            self->elevationAngle = (float)worldDevastator_SignedAngleY_4BEF78(&wingmen_forwardAxis_600498, &axis);
            if (self->traverseAngle <= worldDevastator_turretParams_6004A8[self->turretType].traverseMax)
            {
                if (self->traverseAngle < worldDevastator_turretParams_6004A8[self->turretType].traverseMin)
                    self->traverseAngle = worldDevastator_turretParams_6004A8[self->turretType].traverseMin;
            }
            else
            {
                self->traverseAngle = worldDevastator_turretParams_6004A8[self->turretType].traverseMax;
            }
            if (self->elevationAngle <= worldDevastator_turretParams_6004A8[self->turretType].elevationMax)
            {
                if (self->elevationAngle < worldDevastator_turretParams_6004A8[self->turretType].elevationMin)
                    self->elevationAngle = worldDevastator_turretParams_6004A8[self->turretType].elevationMin;
            }
            else
            {
                self->elevationAngle = worldDevastator_turretParams_6004A8[self->turretType].elevationMax;
            }
        }
    }
    else
    {
        ai_TargetingClearLockState_40262E(self->aiVars);
    }
}

/* ------------------------------------------------------------------ */
/*  004BEED3 -- worldDevastator_SignedAngleXZ_4BEED3               */
/* ------------------------------------------------------------------ */

double __cdecl worldDevastator_SignedAngleXZ_4BEED3(math_vec3 *a, math_vec3 *b)
{
    float v3;
    float v4;
    math_vec3 a3;
    math_vec3 a2;
    math_vec3 a1;
    float x;

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    x = (float)(v4 / (math_Vec3Length_568A50(b) * (double)v3));
    x = (float)(math_Acos_568110(x) * 57.29578f);
    a2 = *a;
    a2.y = 0.0f;
    a3 = *b;
    a3.y = 0.0f;
    math_Vec3Cross_568B20(&a1, &a2, &a3);
    if (a1.y < 0.0f)
        return -x;
    else
        return x;
}

/* ------------------------------------------------------------------ */
/*  004BEF78 -- worldDevastator_SignedAngleY_4BEF78                */
/* ------------------------------------------------------------------ */

double __cdecl worldDevastator_SignedAngleY_4BEF78(math_vec3 *a, math_vec3 *b)
{
    float v3;
    float v4;
    float xa;
    float x;

    v4 = (float)math_Vec3Dot_568B00(a, b);
    v3 = (float)math_Vec3Length_568A50(a);
    xa = (float)(v4 / (math_Vec3Length_568A50(b) * (double)v3));
    x = (float)(math_Acos_568110(xa) * 57.29578f);
    if (b->y > 0.0f)
        return -x;
    else
        return x;
}

/* ------------------------------------------------------------------ */
/*  004BEFDB -- worldDevastator_TestFireGate_4BEFDB                */
/* ------------------------------------------------------------------ */

char __cdecl worldDevastator_TestFireGate_4BEFDB(struct worldDevastator_wgun_state *self)
{
    math_matrix4x3 m;
    math_pose v3;
    char v4;

    v4 = 0;
    if (ai_HasValidTarget_40217A(self->aiVars) == 1)
    {
        qmemcpy(&v3, self, sizeof(v3));
        math_SetRotationMatrixX_568740(&m, self->elevationAngle);
        math_RotateMatrixY_568790(&m, self->traverseAngle);
        math_TransformPoint_568950(&m, &v3.axisX, &self->base.pose.axisX);
        math_TransformPoint_568950(&m, &v3.axisY, &self->base.pose.axisY);
        if (ai_TargetInSecondaryCone_402230(self->aiVars))
            v4 = 1;
        qmemcpy(self, &v3, 0x30u);
    }
    return v4;
}

/* ------------------------------------------------------------------ */
/*  004BF088 -- worldDevastator_TickFireCooldown_4BF088            */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_TickFireCooldown_4BF088(struct worldDevastator_wgun_state *self, float dt)
{
    double v2;

    if (self->fireCooldown < 1.0f)
    {
        self->fireCooldown = self->fireCooldown + dt;
        if (self->fireCooldown <= 1.0f)
        {
            if (self->fireCooldown >= 0.2f)
                v2 = 1.0 - ((double)self->fireCooldown - (double)0.2f) * 1.25;
            else
                v2 = self->fireCooldown * 5.0;
            self->recoilOffset = (float)v2;
        }
        else
        {
            self->fireCooldown = 1.0f;
            self->recoilOffset = 0.0f;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  004BF142 -- worldDevastator_HandleMessageWgen_4BF142           */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_HandleMessageWgen_4BF142(struct message_object *self, uint16_t eventType, void *data)
{
    float scale;
    float scale_4;
    float X_4;
    float v10;
    int v11;
    float v12;
    int v13;
    float v14;
    int v15;
    /* decomp a3[12] + v17 -- one contiguous 28-byte MSG_EVENT_COMMAND payload
     * ([esp+40h] and [esp+58h]); selector lives at +24. */
    uint16_t a3[14];
    struct damage_event *hitPayload;
    int i;
    math_vec3 outUnitDir;
    math_vec3 origin;
    math_pose *PositionById_46E438;
    math_matrix4x3 m;
    math_matrix4x3 a;
    math_pose *xform;
    math_matrix4x3 matrix;
    math_pose dst;
    math_matrix4x3 result;
    struct worldDevastator_wgun_def *wgenInitData;
    math_vec3 src;
    float v34;
    struct worldDevastator_wgen_state *state;
    int v20;

    state = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            wgenInitData = data;
            if ((self->flagWord & 1) != 0)
                _assert(SIZEOF_WDEV_SHLD_GEN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600B8C, WORLD_DEVASTATOR_C_600B54, 2679);
            state->base.inst = object_LookupAndAllocInstance_4706D7(SHLDGEN_600BC8);
            if (!state->base.inst)
                _assert(WGEN_INST_NEQ_NULL_600C08, WORLD_DEVASTATOR_C_600BD0, 2682);
            qmemcpy(state, wgenInitData, 0x30u);
            state->base.pose.velocity.z = 0.0f;
            state->base.pose.velocity.y = 0.0f;
            state->base.pose.velocity.x = 0.0f;
            v34 = 1.0f / state->base.inst->header.modelData->alpha;
            state->scale = v34 * *(float *)&wgenInitData->boxHeader[48];
            math_BuildMatrix4x3FromPose_46F260(&state->base.inst->part0.matrix, &state->base.pose, state->scale);
            self->positionPtr = &state->base.pose.position;
            self->target = state->base.inst;
            state->msgGroup14Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            state->msgGroup6Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[6], self);
            state->cullRadius = state->base.inst->header.modelData->boundingRadius * state->scale;
            aiSys_AttachToCraft_40AC10(&state->aiVars, 0, self, (void (__cdecl *)(struct message_object *, void *, int *))worldDevastator_OnAiAttachedWgen_4BF9A0, (int *)wgenInitData);
            state->parentMsgId = *(uint16_t *)&wgenInitData->boxHeader[68];
            xform = message_GetPositionById_46E438(*(uint16_t *)&wgenInitData->boxHeader[68]);
            math_BuildMatrix4x3FromPose_46F260(&matrix, xform, 1.0f);
            memset(&matrix.m[9], 0, 12);
            math_InvertMatrix4x3_568400(&result, &matrix);
            src.x = state->base.pose.position.x - xform->position.x;
            src.y = state->base.pose.position.y - xform->position.y;
            src.z = state->base.pose.position.z - xform->position.z;
            math_TransformPoint_568950(&result, &src, &dst.position);
            math_TransformPoint_568950(&result, &state->base.pose.axisX, &dst.axisX);
            math_TransformPoint_568950(&result, &state->base.pose.axisY, &dst.axisY);
            math_BuildMatrix4x3FromPose_46F260(&state->parentRelXform, &dst, 1.0f);
            state->humActive = 1;
            snd_StartLoopSource3D_58AD55(&state->humLoop, &state->base.pose.position, &state->base.pose.velocity, 18.0f, 0.60000002f, 7, 102, 1u, 0x7Du, 0x50u);
            return 1;
        case MSG_EVENT_DESTROY:
            if (state->humActive == 1)
                snd_StopSource_58ADA8(&state->humLoop);
            aiSys_DetachAiVars_40B096(&state->aiVars);
            object_DisposeInstance_4710E0(&state->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            PositionById_46E438 = message_GetPositionById_46E438(state->parentMsgId);
            math_BuildMatrix4x3FromPose_46F260(&a, PositionById_46E438, 1.0f);
            math_MultiplyMatrix4x3_5682E0(&a, &state->parentRelXform, &m);
            math_BuildPoseFromMatrix4x3_46F44C(&state->base.pose, &m);
            state->base.pose.velocity = PositionById_46E438->velocity;
            if (state->damageState && state->damageState == 1)
            {
                v20 = rand() % 3 + 7;
                for (i = 0; i < v20; ++i)
                {
                    scale = state->cullRadius / 3.0f;
                    sfxImpact_BuildRandomDirVec_47F7D4(&origin, &outUnitDir, scale, 60, 0, 0);
                    origin.x = origin.x + state->base.pose.position.x;
                    origin.y = origin.y + state->base.pose.position.y;
                    origin.z = origin.z + state->base.pose.position.z;
                    sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 1.5f, 3.0f);
                    v15 = rand() & 0x7F;
                    v14 = (float)(fabs((v15 - 64.0) / 320.0) + 0.2000000029802322);
                    v13 = rand() & 0x7F;
                    v12 = (float)(fabs((v13 - 64.0) / 64.0) + 1.5);
                    v11 = rand() & 0x7F;
                    v10 = (float)(fabs((v11 - 64.0) / (double)12.8f) + 12.0);
                    sfxImpact_SpawnDebrisChunk_47F124(&origin, &outUnitDir, v10, v12, v14);
                    sfxJens_SpawnSplashGlowEmitter_48373C(&origin, 0.1f, 2.0f);
                }
                scale_4 = state->scale * 30.0f;
                scale = state->scale * 25.0f;
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &state->base.pose.position, 0, 0, scale, scale_4, 1.0f, 1.0f);
                scale_4 = state->scale * 34.0f;
                scale = state->scale * 22.0f;
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_ION, &state->base.pose.position, 0, 0, scale, scale_4, 1.0f, 0.80000001f);
                X_4 = state->cullRadius * 4.0f;
                explosions_SpawnFireBurstSized_4C300B(&state->base.pose.position, X_4);
                snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 24.0f, 0.69999999f, 0, 34, 0x7Fu, 0x50u);
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            else
            {
                aiSys_DestroyAiCraftAtPathEnd_40B24C(state->aiVars);
                return 1;
            }
        case MSG_EVENT_RENDER:
            math_BuildMatrix4x3FromPose_46F260(&state->base.inst->part0.matrix, &state->base.pose, state->scale);
            object_QueueIfVisible_4715B2(*(void **)data, &state->base.inst->header, &state->base.pose.position, state->cullRadius);
            if (state->humActive)
                snd_Update3DSource_58A620(&state->humLoop, &state->base.pose.position, &state->base.pose.velocity, 0x7Du);
            return 1;
        case MSG_EVENT_HIT:
            hitPayload = data;
            if (hitPayload->weaponClass != 7 || ai_GetTierParam_40108C(state->aiVars) >= 0)
            {
                sfxJens_SpawnProjectileImpactByType_485A4A(hitPayload);
                snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 20.0f, 0.40000001f, 0, 42, 0x78u, 0x3Cu);
                if (ai_SubtractTierParam_4010BD(state->aiVars, hitPayload->damageAmount) <= 0)
                {
                    state->damageState = 1;
                    message_RemoveFromGroup_46D679(state->msgGroup14Id, self);
                    message_RemoveFromGroup_46D679(state->msgGroup6Id, self);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    ai_MarkMessageUntargetable_402644(self);
                    *((uint8_t *)a3 + 24) = 15; /* v17: sub-event 0xF */
                    a3[0] = self->Id;
                    a3[1] = 1;
                    message_PingTarget_46D80A(state->parentMsgId, MSG_EVENT_COMMAND, a3);
                    if (state->humActive == 1)
                        snd_StopSource_58ADA8(&state->humLoop);
                    state->humActive = 0;
                }
            }
            if (hitPayload->projectileMsgId != 0xFFFF)
                message_DestroyObject_46E051(hitPayload->projectileMsgId);
            return 1;
        case MSG_EVENT_7:
            ai_RelayEvent7AsHit_403C00(self, data);
            return 1;
        default:
            return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  004BF9A0 -- worldDevastator_OnAiAttachedWgen_4BF9A0            */
/* ------------------------------------------------------------------ */

void __cdecl worldDevastator_OnAiAttachedWgen_4BF9A0(struct message_object *self, void *unused,
                                                     struct worldDevastator_wgen_init *userData)
{
    struct worldDevastator_wgen_state *wgen;

    (void)unused;
    wgen = self->vars;
    wgen->aiVars->forcedOverrideFlag423 = 1;
    ai_LoadOrCacheTierParam_401000(wgen->aiVars, userData->tierParams, 0);
    ai_SetFaction_401954(wgen->aiVars, 1);
    wgen->damageState = 0;
}

/* ------------------------------------------------------------------ */
/*  004BF9F8 -- worldDevastator_HandleMessageVortex_4BF9F8         */
/* ------------------------------------------------------------------ */

int __cdecl worldDevastator_HandleMessageVortex_4BF9F8(struct message_object *self, uint16_t eventType, void *data)
{
    uint32_t flagWord;
    uint16_t v4;
    double v5;
    double v6;
    double renderScaleY;
    struct object_simple_instance *instance;
    /* decomp a3[12] + v11 -- one contiguous 28-byte MSG_EVENT_COMMAND payload
     * ([esp+38h] and [esp+50h]); selector lives at +24. */
    uint16_t a3[14];
    math_pose *PositionById_46E438;
    char name[8];
    float HeightAndNormal_4C8BA0;
    math_quat q;
    math_vec3 origin;
    struct worldDevastator_vortex_init *vortexInitData;
    float alpha;
    struct worldDevastator_vortex_state *state;

    state = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            vortexInitData = data;
            self->vars = gsys_Malloc_5846F0(0xA0u, 0);
            state = self->vars;
            if (!self->vars)
                _assert(OBJ_DATA_NEQ_NULL_600C54, WORLD_DEVASTATOR_C_600C1C, 2913);
            flagWord = self->flagWord;
            /* 0x004B903E/0x004BFA7A: `mov <r>x,[+14h] / or ch,1 / mov [+14h],<r>x` -- flagWord is
             * the u16 at +0x14, so the high byte of a 16-bit register is bit
             * 0x0100 (not targetable). This TU's HIBYTE macro takes byte 3
             * and the decompiler local is uint32_t (its own comment names a
             * 16-bit register), so the bit landed at 0x01000000 and the u16
             * write-back dropped it -- the object stayed auto-lock
             * targetable, which the binary forbids. */
            flagWord |= 0x0100u;
            self->flagWord = (uint16_t)flagWord;
            state->base.inst = object_LookupAndAllocInstance_4706D7(VORTEX_600C68);
            if (!state->base.inst)
                _assert(VORTEX_INST_NEQ_NULL_600CA8, WORLD_DEVASTATOR_C_600C70, 2918);
            object_SetFlags_471D89(&state->base.inst->header, 0, 0x10000u, 0);
            qmemcpy(state, vortexInitData, 0x30u);
            state->base.pose.velocity.z = 0.0f;
            state->base.pose.velocity.y = 0.0f;
            state->base.pose.velocity.x = 0.0f;
            alpha = state->base.inst->header.modelData->alpha;
            state->scaleXZ_base = alpha * vortexInitData->scaleAxes.x;
            state->renderScaleX = alpha * vortexInitData->scaleAxes.x;
            state->renderScaleY = alpha * vortexInitData->scaleAxes.y;
            state->renderScaleZ = alpha * vortexInitData->scaleAxes.z;
            math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&state->base.inst->part0.matrix, &state->base.pose, (math_vec3 *)&state->renderScaleX);
            self->positionPtr = &state->base.pose.position;
            self->target = state->base.inst;
            state->msgGroup14Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            state->msgGroup6Id = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[6], self);
            state->currentRadius = state->base.inst->header.modelData->boundingRadius * alpha * vortexInitData->scaleAxes.y * 100.0f;
            state->deathTriggered = 0;
            state->parentMsgId = vortexInitData->parentMsgId;
            state->anchorInst = vortexInitData->anchorInst;
            state->anchorIndex = vortexInitData->anchorIndex;
            state->rotationAngle = 0.0f;
            state->soundActive = 1;
            snd_StartLoopSource3D_58AD55(&state->vortexSound, &state->base.pose.position, &state->base.pose.velocity, 10.0f, 0.60000002f, 15, 102, 1u, 0x78u, 0x28u);
            origin.x = 0.89999998f * state->scaleXZ_base;
            origin.y = 0.60000002f * state->scaleXZ_base;
            origin.z = 0.89999998f * state->scaleXZ_base;
            v4 = sfxJens_SpawnWaterSprayAtMessage_48266D(self->Id, &origin);
            state->waterSprayMsgId = v4;
            return 1;
        case MSG_EVENT_DESTROY:
            if (state->soundActive == 1)
                snd_StopSource_58ADA8(&state->vortexSound);
            object_DisposeInstance_4710E0(&state->base.inst->header);
            return 1;
        case MSG_EVENT_TICK:
            HeightAndNormal_4C8BA0 = 0.0f;
            (void)HeightAndNormal_4C8BA0;
            name[0] = '0';
            name[1] = (char)(state->anchorIndex + '1');
            name[2] = 0;
            if (game_CutsceneActive_7041CF)
            {
                object_GetAnchorTransform_471F3F(state->anchorInst, name, 0, &state->base.pose.position, 0, 0);
            }
            else
            {
                instance = message_GetById_46E422(state->parentMsgId)->target;
                object_GetAnchorTransform_471F3F(instance, name, 0, &state->base.pose.position, 0, 0);
            }
            state->base.pose.axisY.x = -state->base.pose.axisY.x;
            state->base.pose.axisY.y = -state->base.pose.axisY.y;
            state->base.pose.axisY.z = -state->base.pose.axisY.z;
            if (game_CutsceneActive_7041CF)
            {
                state->base.pose.velocity.x = 0.0f;
                state->base.pose.velocity.y = 0.0f;
                state->base.pose.velocity.z = 0.0f;
            }
            else
            {
                PositionById_46E438 = message_GetPositionById_46E438(state->parentMsgId);
                state->base.pose.velocity = PositionById_46E438->velocity;
            }
            v5 = fmod(state->rotationAngle + 2.0f, 360.0);
            state->rotationAngle = (float)v5;
            math_QuatFromUnitAxisAngle_568CE0(&q, &state->base.pose.axisY, state->rotationAngle);
            math_QuatRotateVector_568D90(&q, &state->base.pose.axisX, &state->base.pose.axisX);
            if (state->deathTriggered)
            {
                if (state->waterSprayMsgId != 0xFFFF)
                {
                    message_DestroyObject_46E051(state->waterSprayMsgId);
                    state->waterSprayMsgId = (uint16_t)-1;
                }
                state->renderScaleY = state->renderScaleY - 3.0f * *(float *)data;
                if (!(state->renderScaleY > 0.0f))
                {
                    if (!game_CutsceneActive_7041CF)
                    {
                        *((uint8_t *)a3 + 24) = 15; /* v11: sub-event 0xF */
                        a3[0] = self->Id;
                        a3[1] = 2;
                        message_PingTarget_46D80A(state->parentMsgId, MSG_EVENT_COMMAND, a3);
                    }
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            else
            {
                HeightAndNormal_4C8BA0 = world_QueryHeightAndNormal_4C8BA0(
                                             state->base.pose.position.x, state->base.pose.position.z,
                                             &camera_QueryHeightAndNormalContext_7064A4, 0);
                state->renderScaleY = (HeightAndNormal_4C8BA0 - state->base.pose.position.y + 0.69999999f) / state->scaleXZ_base;
                if (game_CutsceneActive_7041CF)
                {
                    renderScaleY = state->renderScaleY;
                    v6 = sin(game_ElapsedSeconds_704268 * 3.0);
                    state->renderScaleY = (float)((v6 * 0.300000011920929 + 2.5) * renderScaleY);
                }
                if (!(state->renderScaleY > 0.0f))
                    state->renderScaleY = 0.001f;
            }
            state->currentRadius = state->base.inst->header.modelData->boundingRadius * state->renderScaleY;
            return 1;
        case MSG_EVENT_RENDER:
            math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&state->base.inst->part0.matrix, &state->base.pose, (math_vec3 *)&state->renderScaleX);
            if (game_CutsceneActive_7041CF)
            {
                state->base.inst->part0.links[0] = *(void **)*(void **)data;      /* **data */
                if (state->base.inst->part0.links[0])
                    *((void **)state->base.inst->part0.links[0] + 1) = &state->base.inst->part0;
                state->base.inst->part0.links[1] = 0;
                *(void **)*(void **)data = &state->base.inst->part0;              /* **data = ... */
            }
            else
            {
                object_QueueIfVisible_4715B2(*(void **)data, &state->base.inst->header, &state->base.pose.position, 100.0f);
            }
            if (state->soundActive)
                snd_Update3DSource_58A620(&state->vortexSound, &state->base.pose.position, &state->base.pose.velocity, 0x78u);
            return 1;
        case MSG_EVENT_HIT:
            /* data is _DWORD*: *(data+2) == impactOrigin (ptr @+8). */
            if (*((void **)data + 2))
                explosions_SpawnIonFlashSmall_4C3068(*((void **)data + 2), 0.40000001f);
            snd_PlayOneShot3D_58A6E3(0, &state->base.pose.position, &state->base.pose.velocity, 20.0f, 0.40000001f, 0, 42, 0x78u, 0x50u);
            /* The projectile id is a ZERO-EXTENDED u16 at payload +0, not a
             * dword: 0x4C008C `33 c9  xor ecx,ecx` / 0x4C008E `66 8b 08
             * mov cx,[eax]` / 0x4C0091 `81 f9 ff ff 00 00  cmp ecx,0FFFFh`,
             * and the argument is reloaded the same way at 0x4C009C
             * `66 8b 02  mov ax,[edx]`. Reading a dword folds the attacker id
             * at +2 into the compare, so the "no projectile" guard never
             * fires. message_DestroyObject_46E051 has no range check --
             * 0x46E05B `25 ff ff 00 00  and eax,0FFFFh` then 0x46E066
             * `8b 14 c1  mov edx,[ecx+eax*8]` indexes 0xFFFF*8 = 512 KB into
             * a 0x4000-byte node pool and, if that garbage dword is non-null,
             * ORs the destroy bit into `[ptr+14h]`. */
            if (*(uint16_t *)data != 0xFFFF)
                message_DestroyObject_46E051(*(uint16_t *)data);
            return 1;
        case MSG_EVENT_COMMAND:
            if (*((char *)data + 24) == 16)
                state->deathTriggered = 1;
            return 1;
        default:
            return 1;
    }
}
