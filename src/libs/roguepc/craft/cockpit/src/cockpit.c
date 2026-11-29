/**
 * @file cockpit.c
 * @brief Player craft cockpit model: collision sway kick, the cockpit message
 *        handler (INIT / DESTROY / TICK / RENDER), the blinking dashboard lamp
 *        quads, mesh lookup / transform copy-out for the HUD modules, the
 *        cockpit-pass clip planes and the damage-shake timer mirror.
 *
 * Float compares follow the x87 flag tests of the original (fcomp + fnstsw +
 * test ah): where the original takes the else-branch on NaN the condition is
 * written in its negated form (e.g. `!(x >= limit)`). Expressions that the
 * original evaluates in one x87 register chain are written with explicit
 * (double) operands; every fstp dword is a float store.
 *
 * Original source file: cockpit.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/cockpit_internal.h"

/** @brief Lateral sway clamp value 0x3CCCCCCC (0.024999998f, one ulp below 0.025f). */
#define COCKPIT_SWAY_X_CLAMP  0x1.999998p-6f
/** @brief Vertical sway clamp value 0x3C75C28F (0.015f). */
#define COCKPIT_SWAY_Y_CLAMP  0.015f
/** @brief Initial lateral sway gain 0xBBA3D70A (-0.005f), an immediate in the original. */
#define COCKPIT_SWAY_X_GAIN   (-0.005f)

//----- (0040D660) --------------------------------------------------------
void __cdecl cockpit_ApplyCollisionShake_40D660(struct craft_state *cv, math_vec3 *contactDir)
{
    struct cockpit_state *ckpt;

    ckpt = (struct cockpit_state *)message_GetById_46E422(
        world_CraftSlots_704D40[cv->worldSlot].cv.cockpitMsgId)->vars;
    if (!ckpt)
        gsys_ReportFatalAssert(CKPT_NEQ_NULL_5E92B8, COCKPIT_C_5E9288, 173); /* the original continues after _assert; a NULL ckpt faults below */
    if (math_Vec3Dot_568B00(contactDir, &cv->pose.axisX) > (double)cockpit_FloatZero_5BF420)
        ckpt->swayOffset.x = ckpt->swayOffset.x - cockpit_SwayStep_5BF424;   /* dot > 0 */
    else
        ckpt->swayOffset.x = ckpt->swayOffset.x + cockpit_SwayStep_5BF424;   /* dot <= 0 or NaN (test ah,41h) */
    if ((contactDir->y > cockpit_FloatZero_5BF420 && cv->pose.axisY.y > cockpit_FloatZero_5BF420)
        || (!(contactDir->y >= cockpit_FloatZero_5BF420) && !(cv->pose.axisY.y >= cockpit_FloatZero_5BF420)))
        ckpt->swayOffset.y = ckpt->swayOffset.y + cockpit_SwayStep_5BF424;   /* same sign; NaN counts as negative */
    else
        ckpt->swayOffset.y = ckpt->swayOffset.y - cockpit_SwayStep_5BF424;   /* any other case, zero included */
}

//----- (0040D762) --------------------------------------------------------
int __cdecl cockpit_HandleMessage_40D762(struct message_object *obj, enum message_event_type eventId, void *payload)
{
    int craftAssetIdx;
    uint8_t bindAssetIdx;
    int eyeAssetIdx;
    uint8_t tickAssetIdx;
    float dt;
    float swayYLimitSigned;
    float swayXLimitSigned;
    float swayXGain;
    math_matrix4x3 scaleMat;
    struct cockpit_state *cv;
    math_vec3 sidePointWorld;
    struct camera_state *activeCamera;
    math_vec3 offset;
    math_vec3 point;
    struct viewport_state *viewport;
    float *tickDt;
    math_matrix4x3 cockpitMat;
    float craftScale;
    struct game_mission_render_payload *renderPayload;

    cv = (struct cockpit_state *)obj->vars;
    tickDt = (float *)payload;
    switch ((int)eventId & 0xFFFF) /* 1 INIT, 2 DESTROY, 3 TICK, 4 RENDER; anything else returns 1 */
    {
    case MSG_EVENT_INIT:
        cv = (struct cockpit_state *)gsys_Malloc_5846F0(0x1E8u, 0);
        obj->vars = cv;
        if (!cv)
            gsys_ReportFatalAssert(CV_NEQ_NULL_5E92F8, COCKPIT_C_5E92C8, 378); /* the original continues after _assert */
        /* INIT payload: float initData[8] built by gameLoop_SpawnPlayerCraft_46B8EE /
         * camera_SpawnAtstCheatCraft_462421; [0] = (float)world slot, truncated by ftol. */
        cv->worldSlot = (int)cockpit_ftol_59E130(*(float *)payload);
        craftAssetIdx = world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot); /* selectedCraftIdx of the slot (0..8) */
        cv->cockpitInstance = object_LookupAndAllocInstance_4706D7(cockpit_PerCraftAssetKey_5E8D48[craftAssetIdx]);
        if (!cv->cockpitInstance)
            gsys_ReportFatalAssert(CV_COCKPIT_INST_NEQ_NULL_5E9334, COCKPIT_C_5E9304, 384); /* the original continues after _assert */
        math_SetIdentity_568550(&cv->cockpitInstance->part0.matrix);
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], obj);
        object_SetFlags_471D89(&cv->cockpitInstance->header, 0,
                              COCKPIT_HAL_OBJECT_FLAG_CACHE_COMMANDS | COCKPIT_HAL_OBJECT_FLAG_NO_FOG, 0);
        cv->swayOffset.x = 0.0f;
        cv->swayOffset.y = 0.0f;
        cv->swayOffset.z = 0.0f;
        cv->damageShakeTimer = 0.0f;
        cockpit_DamageShakeTimer_645A40 = cv->damageShakeTimer;
        cockpit_ActiveState_645A3C = cv;
        math_SetIdentity_568550(&cv->cockpitInstance->part0.matrix); /* original: identity set a second time */
        bindAssetIdx = (uint8_t)world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot);
        cockpit_BindCraftMeshes_40DF80(cv, bindAssetIdx);
        break;
    case MSG_EVENT_DESTROY:
        /* payload unused; original: the cockpit_state block is not freed here */
        object_DisposeInstance_4710E0(&cv->cockpitInstance->header);
        break;
    case MSG_EVENT_TICK:
        /* TICK payload: float *dt */
        cockpit_DamageShakeTimer_645A40 = cv->damageShakeTimer;
        craftScale = cockpit_PerCraftScale_5E8D70[world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot)];
        eyeAssetIdx = world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot);
        /* offset = per-craft eye offset * craftScale, craft space (x lateral, y vertical, z longitudinal) */
        math_Vec3Scale_477A6B(&offset, craftScale, &cockpit_PerCraftPositionBase_5E8CD8[eyeAssetIdx]);
        memcpy(&cockpitMat, &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, sizeof(cockpitMat));
        switch (world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot))
        {
        case 1:
            break;
        case 5:
            /* Falcon: matrix origin moved to the craft-space point (offset.x, 0, 0);
             * m[9..11] is the translation row */
            point.x = offset.x;
            point.y = 0.0f;
            point.z = 0.0f;
            math_TransformPoint_568950(&cockpitMat, &point, &sidePointWorld);
            cockpitMat.m[9] = sidePointWorld.x;
            cockpitMat.m[10] = sidePointWorld.y;
            cockpitMat.m[11] = sidePointWorld.z;
            break;
        }
        swayXGain = COCKPIT_SWAY_X_GAIN;
        if ((world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0) /* craft active (16-bit read) */
        {
            if (controller_IsEventActive_46833E(cv->worldSlot, KEYFN_ROLL)
                && (loadsave_Flags_70423C[cv->worldSlot] & COCKPIT_LSF_RELATIVE_CONTROLS) == 0)
                swayXGain = swayXGain * cockpit_SwayXGainBoost_5BF428; /* fmul dword, fstp dword */
            /* input gate: (KEYFN_ROLL not held, or relative controls off and camera not paused) and
             * KEYFN_CAMERA_ROTATE not held and fabs(turn) > (double)0.1f (strict, NaN -> no input) */
            if ((!controller_IsEventActive_46833E(cv->worldSlot, KEYFN_ROLL)
                 || ((loadsave_Flags_70423C[cv->worldSlot] & COCKPIT_LSF_RELATIVE_CONTROLS) == 0 && !camera_PausedExceptBlend_704FED))
                && !controller_IsEventActive_46833E(cv->worldSlot, KEYFN_CAMERA_ROTATE)
                && fabs((double)controller_DeviceSmoothedAxes_706920[cv->worldSlot][AXISFN_TURN]) > cockpit_StickDeadzone_5BF430)
            {
                /* fabs(sway.x) < limit OR NaN (test ah,1): x accumulates only inside the limit */
                if (!(fabs((double)cv->swayOffset.x) >= cockpit_SwayXLimit_5BF438))
                {
                    /* sway.x += turn * swayXGain; one x87 chain, float store */
                    cv->swayOffset.x = (float)((double)controller_DeviceSmoothedAxes_706920[cv->worldSlot][AXISFN_TURN]
                                               * (double)swayXGain + (double)cv->swayOffset.x);
                    if (fabs((double)cv->swayOffset.x) > cockpit_SwayXLimit_5BF438) /* strict, NaN -> no clamp */
                    {
                        if (cv->swayOffset.x > cockpit_FloatZero_5BF420)
                            swayXLimitSigned = COCKPIT_SWAY_X_CLAMP;
                        else
                            swayXLimitSigned = -COCKPIT_SWAY_X_CLAMP; /* <= 0 or NaN */
                        cv->swayOffset.x = swayXLimitSigned;
                    }
                }
                /* sway.y += pitch * 0.005f; no inner-limit gate */
                cv->swayOffset.y = (float)((double)controller_DeviceSmoothedAxes_706920[cv->worldSlot][AXISFN_PITCH]
                                           * (double)cockpit_SwayStep_5BF424 + (double)cv->swayOffset.y);
                if (fabs((double)cv->swayOffset.y) > cockpit_SwayYLimit_5BF440) /* strict, NaN -> no clamp */
                {
                    if (cv->swayOffset.y > cockpit_FloatZero_5BF420)
                        swayYLimitSigned = COCKPIT_SWAY_Y_CLAMP;
                    else
                        swayYLimitSigned = -COCKPIT_SWAY_Y_CLAMP; /* <= 0 or NaN */
                    cv->swayOffset.y = swayYLimitSigned;
                }
            }
            /* sway.z = pitch * 0.005f every active tick (not accumulated, not gated) */
            cv->swayOffset.z = controller_DeviceSmoothedAxes_706920[cv->worldSlot][AXISFN_PITCH] * cockpit_SwayStep_5BF424;
            /* return to centre by a fixed 0.00125f per tick */
            if (cv->swayOffset.x > cockpit_FloatZero_5BF420)
            {
                cv->swayOffset.x = cv->swayOffset.x - cockpit_SwayReturnStep_5BF448;
                if (!(cv->swayOffset.x >= cockpit_FloatZero_5BF420)) /* < 0 or NaN (test ah,1) */
                    cv->swayOffset.x = 0.0f;
            }
            else /* <= 0 or NaN */
            {
                cv->swayOffset.x = cv->swayOffset.x + cockpit_SwayReturnStep_5BF448;
                if (cv->swayOffset.x > cockpit_FloatZero_5BF420) /* strict */
                    cv->swayOffset.x = 0.0f;
            }
            if (cv->swayOffset.y > cockpit_FloatZero_5BF420)
            {
                cv->swayOffset.y = cv->swayOffset.y - cockpit_SwayReturnStep_5BF448;
                if (!(cv->swayOffset.y >= cockpit_FloatZero_5BF420)) /* < 0 or NaN (test ah,1) */
                    cv->swayOffset.y = 0.0f;
            }
            else /* <= 0 or NaN */
            {
                cv->swayOffset.y = cv->swayOffset.y + cockpit_SwayReturnStep_5BF448;
                if (cv->swayOffset.y > cockpit_FloatZero_5BF420) /* strict */
                    cv->swayOffset.y = 0.0f;
            }
            cv->damageShakeTimer = cv->damageShakeTimer - *tickDt;
            if (!(cv->damageShakeTimer >= cockpit_FloatZero_5BF420)) /* < 0 or NaN (test ah,1) */
                cv->damageShakeTimer = 0.0f;
            cockpit_DamageShakeTimer_645A40 = cv->damageShakeTimer;
        }
        else
        {
            cv->damageShakeTimer = 0.0f;
            cockpit_DamageShakeTimer_645A40 = cv->damageShakeTimer;
        }
        /* camera for the eye offset: active camera if cockpit view (subtype 3), else camera_Ring_705520[slot][0] */
        if (viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3)
            activeCamera = viewport_States_705000[cv->worldSlot].activeCamera;
        else
            activeCamera = &camera_Ring_705520[cv->worldSlot][0];
        /* targetOffset = (offset.x, -offset.y + default.y, -offset.z + default.z); float stores */
        activeCamera->targetOffset.x = offset.x;
        activeCamera->targetOffset.y = -offset.y + activeCamera->targetOffsetDefault.y;
        activeCamera->targetOffset.z = -offset.z + activeCamera->targetOffsetDefault.z;
        offset = cv->swayOffset; /* offset reused as the sway vector */
        /* point = cockpitMat * sway (translation and Falcon shift included): world origin of the model */
        math_TransformPoint_568950(&cockpitMat, &offset, &point);
        math_SetScaleMatrix_568670(&scaleMat, craftScale, craftScale, craftScale);
        /* cockpitMat = cockpitMat * scale(craftScale); dst aliases a (MultiplyMatrix copies its inputs) */
        math_MultiplyMatrix4x3_5682E0(&cockpitMat, &scaleMat, &cockpitMat);
        cockpitMat.m[9] = point.x;
        cockpitMat.m[10] = point.y;
        cockpitMat.m[11] = point.z;
        memcpy(&cv->cockpitInstance->part0.matrix, &cockpitMat, sizeof(cv->cockpitInstance->part0.matrix));
        dt = *tickDt; /* dt read again from the TICK payload */
        tickAssetIdx = (uint8_t)world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot);
        cockpit_TickCraftMeshes_40E09D(cv, tickAssetIdx, dt);
        break;
    case MSG_EVENT_RENDER:
        renderPayload = (struct game_mission_render_payload *)payload;
        viewport = &viewport_States_705000[cv->worldSlot]; /* written, never read (original) */
        (void)viewport;
        /* gate: cockpit view, LSF_COCKPIT, craft not hidden, damageShakeTimer == 0 OR NaN
         * (test ah,40h), and not (bomb sight active AND secondary ammo != 0 AND craft active);
         * both weapons2 returns are masked to 8 bits */
        if (viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3
            && (loadsave_Flags_70423C[cv->worldSlot] & COCKPIT_LSF_COCKPIT) != 0
            && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x100) == 0
            && !(cv->damageShakeTimer < cockpit_FloatZero_5BF420 || cv->damageShakeTimer > cockpit_FloatZero_5BF420)
            && (!(uint8_t)weapons2_IsBombSightActive_4243C7()
                || !(uint8_t)weapons2_GetSecondaryWeaponAmmo_4243FA()
                || (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) == 0))
        {
            /* cockpit clip planes for this pass, read by cockpit_GetClipPlanes_40E371 */
            cockpit_FarClip_5E8E58 = cockpit_PerCraftFarClipBase_5E8E30[world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot)];
            cockpit_NearClip_5E8E54 = cockpit_PerCraftNearClipBase_5E8E08[world_GetCraftSelectedCraftIdx_4D9D56(cv->worldSlot)];
            /* push model part0 at the front of renderListCockpit: links[0] = next, links[1] = prev */
            cv->cockpitInstance->part0.links[0] = *renderPayload->renderListCockpit;
            if (cv->cockpitInstance->part0.links[0])
                cv->cockpitInstance->part0.links[0]->links[1] = &cv->cockpitInstance->part0;
            *renderPayload->renderListCockpit = &cv->cockpitInstance->part0;
        }
        break;
    default:
        return 1;
    }
    return 1;
}

//----- (0040DF80) --------------------------------------------------------
void __cdecl cockpit_BindCraftMeshes_40DF80(struct cockpit_state *ckpt, uint8_t craftAssetIdx)
{
    struct object_mesh_dir_entry *mesh;
    uint8_t entryIdx;

    if (cockpit_MeshNameDispatch_5E9080[craftAssetIdx])
    {
        entryIdx = 0;
        ckpt->slotCount = 0;
        while (cockpit_MeshNameDispatch_5E9080[craftAssetIdx][entryIdx].name)
        {
            mesh = cockpit_LookupMesh_40E33A(cockpit_MeshNameDispatch_5E9080[craftAssetIdx][entryIdx].name);
            if (mesh)
            {
                score_BindQuadFace_47A3AB(&ckpt->meshSlots[ckpt->slotCount], mesh, 1); /* arg 3 = 1 -> meshSlot->face.flags |= 2 */
                /* original bug: pattern read from entry [slotCount], not [entryIdx]
                 * (differs after a failed lookup); byte read */
                ckpt->slotPhaseTimeLeft[ckpt->slotCount] = cockpit_SlotPhaseDurations_5E8E60
                    [cockpit_MeshNameDispatch_5E9080[craftAssetIdx][ckpt->slotCount].blinkPattern][0];
                ckpt->slotPhase[ckpt->slotCount++] = 0;
            }
            ++entryIdx;
        }
    }
}

//----- (0040E09D) --------------------------------------------------------
void __cdecl cockpit_TickCraftMeshes_40E09D(struct cockpit_state *ckpt, uint8_t craftAssetIdx, float dt)
{
    char meshNameChar5;
    uint8_t slot;
    float phaseProgress;
    /* The original has no initialiser for either local (both are only set in the
     * switches below); the NULL / 0 here only keep the C well-defined. */
    struct score_hud_element_color *colorSlotPtr = NULL;
    uint8_t alphaByte = 0;

    if (cockpit_MeshNameDispatch_5E9080[craftAssetIdx])
    {
        for (slot = 0; slot < ckpt->slotCount; ++slot)
        {
            ckpt->slotPhaseTimeLeft[slot] = ckpt->slotPhaseTimeLeft[slot] - dt;
            if (!(ckpt->slotPhaseTimeLeft[slot] > cockpit_FloatZero_5BF420)) /* <= 0 or NaN (test ah,41h) */
            {
                ckpt->slotPhase[slot] = (uint8_t)((ckpt->slotPhase[slot] + 1) & 3); /* overshoot discarded */
                ckpt->slotPhaseTimeLeft[slot] = cockpit_SlotPhaseDurations_5E8E60
                    [cockpit_MeshNameDispatch_5E9080[craftAssetIdx][slot].blinkPattern][ckpt->slotPhase[slot]];
            }
            /* progress runs 1 -> 0 over the phase (fstp dword) */
            phaseProgress = ckpt->slotPhaseTimeLeft[slot]
                / cockpit_SlotPhaseDurations_5E8E60
                    [cockpit_MeshNameDispatch_5E9080[craftAssetIdx][slot].blinkPattern][ckpt->slotPhase[slot]];
            switch (ckpt->slotPhase[slot])
            {
            case 0u:
                alphaByte = 0; /* off */
                break;
            case 1u:
                /* fade-in: x87 (1.0f - p) * 255.0f, ftol truncates, low byte kept */
                alphaByte = (uint8_t)cockpit_ftol_59E130(((double)cockpit_FloatOne_5BF44C - (double)phaseProgress)
                                                         * (double)cockpit_Float255_5BF450);
                break;
            case 2u:
                alphaByte = 0xFF; /* on */
                break;
            case 3u:
                /* fade-out: x87 p * 255.0f, ftol truncates, low byte kept */
                alphaByte = (uint8_t)cockpit_ftol_59E130((double)phaseProgress * (double)cockpit_Float255_5BF450);
                break;
            default:
                break;
            }
            meshNameChar5 = cockpit_MeshNameDispatch_5E9080[craftAssetIdx][slot].name[5]; /* ckpg1r -> 'r' */
            switch (meshNameChar5)
            {
            case 'g':
                colorSlotPtr = &cockpit_LampColorYellow_5E9074;
                break;
            case 'r':
                colorSlotPtr = &cockpit_LampColorRed_5E9078;
                break;
            case 'w':
                colorSlotPtr = &cockpit_LampColorWhite_5E9070;
                break;
            }
            /* latent original bug: colorSlotPtr unset for a name[5] other than g/r/w
             * (keeps the previous slot's pointer; uninitialised on slot 0) */
            colorSlotPtr->A = alphaByte;
            if (ckpt->slotPhase[slot])
                /* material [18] = "halo" sprite of part_spr; shows the quad and copies the colour */
                score_SetQuadFaceMaterial_47A664(&ckpt->meshSlots[slot], particle_MaterialList_704CC4[18], colorSlotPtr);
            else
                /* 0xFFFF -> flags |= 0x100 (quad hidden), colour not copied */
                score_SetQuadFaceMaterial_47A664(&ckpt->meshSlots[slot], 0xFFFFu, colorSlotPtr);
        }
    }
}

//----- (0040E33A) --------------------------------------------------------
struct object_mesh_dir_entry *__cdecl cockpit_LookupMesh_40E33A(const char *meshName)
{
    return object_LookupMeshByName_471CFC(&cockpit_ActiveState_645A3C->cockpitInstance->header, meshName);
}

//----- (0040E354) --------------------------------------------------------
void __cdecl cockpit_CopyMeshTransform_40E354(math_matrix4x3 *outMatrix)
{
    memcpy(outMatrix, &cockpit_ActiveState_645A3C->cockpitInstance->part0.matrix, sizeof(math_matrix4x3));
}

//----- (0040E371) --------------------------------------------------------
void __cdecl cockpit_GetClipPlanes_40E371(float *outNearClip, float *outFarClip)
{
    *outNearClip = cockpit_NearClip_5E8E54;
    *outFarClip = cockpit_FarClip_5E8E58;
}

//----- (0040E438) --------------------------------------------------------
double __cdecl cockpit_GetDamageShakeTimer_40E438(void)
{
    return cockpit_DamageShakeTimer_645A40;
}
