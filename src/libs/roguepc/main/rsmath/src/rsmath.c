/**
 * @file rsmath.c
 * @brief rsmath.lib translation unit -- the AT-ST cheat player craft
 *        (CHEATF_AT_ST): session seeding of the shared craft_state, follow
 *        camera, message handler, locomotion / walk cycle / burst fire,
 *        chin-gun fire and the step-blocked test.
 *
 * Floating-point compares are written so that a NaN operand takes the same
 * branch as the x87 fcomp / fnstsw / test ah sequence of the binary.
 *
 * Original source file: rsmath.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include "internal/rsmath_internal.h"

void __cdecl rsmath_BeginSession_4780CA(struct rsmath_foo_vars *foo, uint16_t stateFlags)
{
    struct craft_state *cv;

    (void)foo;

    cv = &world_CraftSlots_704D40[0].cv;
    cv->stateFlags = stateFlags;
    cv->craftType = 0;
    craft_BeginPlayerSession_413601(cv);
    cv->health = 300.0f;
    cv->maxHealth = cv->health;
    cv->velMag = 2.625f;
    cv->targetSpeed = 2.625f;
    cv->speedAccelStep = 0.11875f;
    cv->speedDecelStep = 0.11875f;
    cv->stickInputScale = 1.4f;
    cv->steerRateScale = 1.8f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->field_10C = 1.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -40.0f;
    cv->pitchInputGain = -40.0f;
    cv->yawInputGain = 35.0f;
    cv->bankLimitDeg = 35.0f;
    cv->pitchLimitDeg = 35.0f;
    cv->autoLevelPitchRate = 0.75f;
    cv->autoLevelRollRate = 3.0f;
    cv->hitRollKick = 20.0f;
    cv->rollDecay = 10.0f;
    cv->field_144 = 60.0f;
    cv->hitPitchKick = 10.0f;
    cv->pitchDecay = 5.0f;
    cv->field_154 = 40.0f;
    cv->field_11C = 0.0f;
    cv->stickXDeadzone = 0.2f;
    cv->stickYDeadzone = 0.15000001f;
    cv->angAccumEuler.x = 0.0f;
    cv->angAccumEuler.y = 0.0f;
    cv->angAccumEuler.z = 0.0f;
    cv->primaryWeaponAnchor = 0;
    cv->laser_cooldown = 0.0f;
    cv->field_170 = 0.0f;
    cv->laser_cooldown_base = 0.0f;
    cv->laser_cooldown_dual_or_quad = 0.0f;
    cv->field_174 = 0.0f;
    loadsave_Flags_70423C[0] &= ~0x2000000u;
    cv->field_194 = 4;
    cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
}

void __cdecl rsmath_TickAtstFollowCamera_478330(struct rsmath_foo_vars *foo, float dt)
{
    (void)foo;

    camera_TickFollowInterpForAnchor_46127B(0, 0.046875f, 0.046875f, &world_CraftSlots_704D40[0].cv.matrixSlot, 1.0f, dt);
}

int __cdecl rsmath_HandleMessage_4783A7(struct message_object *obj, enum message_event_type eventType, void *data)
{
    struct hob_node *gunsHob;
    math_matrix4x3 *headMatrix;
    math_matrix4x3 *gunsMatrix;
    math_matrix4x3 headRot;
    math_matrix4x3 headBase;
    struct sfxObj_part_expired_payload *expired;
    math_vec3 wreckCenter;
    struct sfxObj_detach_init_args initData;
    math_vec3 impactPoint;
    struct damage_event *hit;
    struct view_render_context *ctx;
    float *dtPtr;
    struct shadows_state *shadow;
    struct craft_state *cv;
    struct rsmath_foo_vars *foo;
    uint16_t initStateFlags;

    foo = (struct rsmath_foo_vars *)obj->vars;
    if ( (eventType & 0xFFFF) != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    cv = &world_CraftSlots_704D40[0].cv;
    switch ( eventType & 0xFFFF )
    {
        case MSG_EVENT_INIT:
            /* sizeof(rsFoovars) > OBJ_UMEM_SMALL_SIZE: the check is constant false. */
            if ( (obj->flagWord & MSG_OMEM_SMALL) != 0 )
                _assert(SIZEOF_RSFOOVARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5F9F2C, RSMATH_C_5F9F00, 1363);
            foo->CamCopy = (struct camera_template *)gsys_Malloc_5846F0(0x3C0u, 0);
            if ( !foo->CamCopy )
                _assert(FOO_CAM_COPY_5F9F84, RSMATH_C_5F9F58, 1369);
            memcpy(foo->CamCopy, camera_TableCraft0_5F6910, 0x3C0u);
            memcpy(camera_TableCraft0_5F6910, rsmath_AtstCameraTable_5F9B40, 0x3C0u);
            foo->savedCrosshairs = (loadsave_Flags_70423C[0] & 0x100) != 0;
            loadsave_Flags_70423C[0] &= ~0x100u;
            cv = &world_CraftSlots_704D40[0].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(ATST_5F9F94);
            foo->inst = cv->inst;
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5F9FC8, RSMATH_C_5F9F9C, 1384);
            cv->inst->header.lodDepths = rsmath_AtstLodDepths_5F9B18;
            cv->msgObjectId = obj->Id;
            obj->target = cv->inst;
            obj->positionPtr = &cv->pose.position;
            world_CraftSlots_704D40[0].playerCraftMsgId = obj->Id;
            cv->worldSlot = 0;
            initStateFlags = 1;
            craft_PlaceAtSpawnPoint_40E765(cv, NULL);
            rsmath_BeginSession_4780CA(foo, initStateFlags);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], obj);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], obj);
            foo->scale = 1.0f / foo->inst->header.modelData->alpha * 0.2f;
            shadow = shadows_AllocState_48785B(0.18000001f, 0.18000001f, 10);
            shadow->fadeHeight = 1.0f;
            shadow->axialOffset = -0.079999998f;
            shadow->lightSlant = 0.0f;
            shadow->alphaScale = 0.5f;
            cv->shadow = shadow;
            foo->tnode_Body = object_FindPartByName_471C50(&foo->inst->header, ATST_HED_5F9FDC, &foo->tnodePtr_Body);
            if ( !foo->tnode_Body )
                _assert(FOO_TNODE_BODY_NEQ_NULL_5FA014, RSMATH_C_5F9FE8, 1417);
            foo->tnode_Guns = object_FindPartByName_471C50(&foo->inst->header, ATST_CHN_5FA02C, &foo->tnodePtr_Guns);
            if ( !foo->tnode_Guns )
                _assert(FOO_TNODE_GUNS_NEQ_NULL_5FA064, RSMATH_C_5FA038, 1419);
            foo->headYaw = 0.0f;
            foo->headPitch = 0.0f;
            foo->speed = 0.1f;
            foo->msgId = obj->Id;
            foo->recoilT = 1.0f;
            foo->recoilOffset = 0.0f;
            foo->fireCooldown = 0.0f;
            foo->fireBarrel = 0;
            foo->headYawTarget = 0.0f;
            foo->headPitchTarget = 0.0f;
            foo->brakeTimer = 0.0f;
            foo->blockedBack = 0;
            foo->blockedFwd = 0;
            foo->footFlagA = 1;
            foo->footFlagB = 0;
            foo->health = 300.0f;
            foo->headPartId = 0xFFFF;
            foo->settling = 0;
            foo->field_9F = 0;
            foo->animType = 0;
            foo->walkPhaseReset = 0.5f / foo->scale;
            foo->AnimationData[0] = animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_WALK_PATH_5FA07C);
            if ( !foo->AnimationData[0] )
                _assert(FOO_ANIMATIONDATA_ANIM_TYPE_WALK_NEQ_NULL_5FA0BC, RSMATH_C_5FA090, 1453);
            foo->AnimationData[1] = NULL;
            foo->AnimationData[2] = NULL;
            foo->AnimationObjectHandle = (uint32_t)hal_CreateSceneAnimTrack_583A70(foo->inst->part0.links[3],
                                                                  foo->AnimationData[foo->animType]);
            if ( !foo->AnimationObjectHandle )
                _assert(FOO_ANIMATIONOBJECTHANDLE_NEQ_0_5FA114, RSMATH_C_5FA0E8, 1457);
            foo->AnimationHandle = (uint32_t)hal_EnableTrackChannel_583C80(foo->AnimationObjectHandle, 0);
            if ( !foo->AnimationHandle )
                _assert(FOO_ANIMATIONHANDLE_NEQ_0_5FA160, RSMATH_C_5FA134, 1459);
            foo->walkPhase = 0.0f;
            foo->walkRate = 1.0f / (foo->speed * foo->walkPhaseReset);
            hal_SetTrackDuration_583F20(foo->AnimationObjectHandle, foo->walkRate);
            hal_SetTrackTime_583E90(foo->AnimationObjectHandle, 0.0f);
            ai_MarkMessageTargetable_40265A(obj);
            obj->flagWord &= 0xFF3Fu;
            obj->flagWord |= 0xC0u;
            foo->pose = cv->pose;
            break;
        case MSG_EVENT_DESTROY:
            memcpy(camera_TableCraft0_5F6910, foo->CamCopy, 0x3C0u);
            gsys_free_584960(foo->CamCopy);
            if ( foo->savedCrosshairs )
                loadsave_Flags_70423C[0] |= 0x100u;
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            break;
        case MSG_EVENT_TICK:
            dtPtr = (float *)data;
            if ( foo->health > 0.0f )
                rsmath_TickAtstMovement_478FC4(foo, *dtPtr);
            cv->pose = foo->pose;
            rsmath_TickAtstFollowCamera_478330(foo, *dtPtr);
            break;
        case MSG_EVENT_RENDER:
            ctx = (struct view_render_context *)data;
            if ( foo->health > 0.0f )
            {
                hal_EvaluateTrackMatrices_583F70(foo->AnimationObjectHandle);
                headMatrix = &foo->tnode_Body->matrix;
                gunsHob = foo->tnodePtr_Body;
                math_SetRotationMatrixX_568740(&headRot, -foo->headPitch);
                math_RotateMatrixY_568790(&headRot, foo->headYaw);
                memcpy(&headBase, headMatrix, sizeof(headBase));
                math_MultiplyMatrix4x3_5682E0(&headBase, &headRot, headMatrix);
                gunsMatrix = &foo->tnode_Guns->matrix;
                gunsHob = foo->tnodePtr_Guns;
                math_SetIdentity_568550(gunsMatrix);
                if ( (gunsHob->flags & 1) != 0 )
                    math_TranslateMatrix_568580(gunsMatrix, -gunsHob->translate.x, -gunsHob->translate.y, -gunsHob->translate.z);
                if ( (gunsHob->flags & 2) != 0 )
                    math_ScaleMatrix_5685F0(gunsMatrix, gunsHob->scale.x, gunsHob->scale.y, gunsHob->scale.z);
                if ( (gunsHob->flags & 4) != 0 )
                    math_RotateMatrixByQuat_5690D0(gunsMatrix, &gunsHob->quat);
                math_TranslateMatrix_568580(gunsMatrix, 0.0f, 0.0f, foo->recoilOffset * 8.0f);
                if ( (gunsHob->flags & 8) != 0 && (gunsHob->flags & 1) != 0 )
                {
                    math_TranslateMatrix_568580(gunsMatrix,
                                                gunsHob->altTranslate.x + gunsHob->translate.x,
                                                gunsHob->altTranslate.y + gunsHob->translate.y,
                                                gunsHob->altTranslate.z + gunsHob->translate.z);
                }
                else if ( (gunsHob->flags & 8) != 0 && (gunsHob->flags & 1) == 0 )
                {
                    math_TranslateMatrix_568580(gunsMatrix, gunsHob->altTranslate.x, gunsHob->altTranslate.y, gunsHob->altTranslate.z);
                }
                else if ( (gunsHob->flags & 1) != 0 )
                {
                    math_TranslateMatrix_568580(gunsMatrix, gunsHob->translate.x, gunsHob->translate.y, gunsHob->translate.z);
                }
            }
            math_BuildMatrix4x3FromPose_46F260(&cv->inst->part0.matrix, &cv->pose, 0.2f);
            math_BuildMatrix4x3FromPose_46F260(&world_CraftSlots_704D40[0].cv.matrixSlot, &cv->pose, 1.0f);
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
                {
                    object_QueueIfVisible_4715B2(ctx->camera, &cv->inst->header, &cv->pose.position, 1.0f);
                    if ( foo->headPartId != 0xFFFF )
                        message_PingTarget_46D80A(foo->headPartId, MSG_EVENT_PART_DRAW, data);
                    if ( (cv->stateFlags & 0x80) == 0 )
                        shadows_TickAndProject_487B58(ctx->shadowList, ctx->camera, &cv->pose, cv->shadow);
                }
                weapons2_RenderSecondaryWeaponHud_422AC6(0, ctx, &cv->pose);
            }
            break;
        case MSG_EVENT_HIT:
            hit = (struct damage_event *)data;
            if ( hit->impactOrigin )
            {
                sfxJens_OffsetHitPointAlongNormal_485543((float *)hit->impactOrigin, 0, &impactPoint, -0.1f);
                sfxJens_SpawnSplashGlowEmitter_48373C(&impactPoint, 0.050000001f, 0.2f);
                explosions_SpawnFireBurstSized_4C300B(&impactPoint, 0.2f);
            }
            if ( foo->health > 0.0f )
            {
                foo->health = foo->health - (float)hit->damageAmount;
                if ( !(foo->health > 0.0f) )
                {
                    raytest_GetWorldBoundingCenter_466142(foo->inst, &wreckCenter);
                    wreckCenter.y = wreckCenter.y - 0.12f;
                    weapons_SpawnDeathLight_4C3C64(&foo->pose.position);
                    sfxJens_SpawnWaterMistEmitter_483197(&wreckCenter, 0xFFFFu, 1.2f, 0.5f, 0.60000002f, 10.0f);
                    explosions_SpawnFireBurstSized_4C300B(&wreckCenter, 3.0f);
                    snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 24.0f, 0.69999999f, 0, 33, 0x7Du, 0x50u);
                    sfxJens_BuildCameraAlignedRandomVec_484BE7(NULL, &initData.velocity, 0.0f, 5, -15, 1);
                    initData.velocity.x = initData.velocity.x * -2.0f;
                    initData.velocity.y = initData.velocity.y * -2.0f;
                    initData.velocity.z = initData.velocity.z * -2.0f;
                    initData.spinRate = 180.0f;
                    initData.restitution = 0.5f;
                    initData.partOffset.x = 0.0f;
                    initData.partOffset.y = -0.050000001f;
                    initData.partOffset.z = 0.0f;
                    initData.gravity = 4.0f;
                    initData.lifeTimer = -3.0f;
                    foo->headPartId = sfxObj_SpawnDetachedPart_4876B9(&initData, obj, ATST_HED_5FA17C);
                }
            }
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            rsmath_BeginSession_4780CA(foo, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            break;
        case MSG_EVENT_PART_EXPIRED:
            expired = (struct sfxObj_part_expired_payload *)data;
            expired->msgId = 0xFFFF;
            mission_ModeFlags_704D38 |= 4u;
            break;
        default:
            break;
    }
    return 1;
}

void __cdecl rsmath_TickAtstMovement_478FC4(struct rsmath_foo_vars *foo, float dt)
{
    float stick[2];
    float throttleScale;
    float boostScale;
    float turnDeg;
    float nextFireCooldown;
    math_quat q;

    if ( controller_IsEventActive_46833E(0, KEYFN_BRAKES) )
    {
        if ( (foo->blockedFwd && foo->speed > 0.0f) || (foo->blockedBack && !(foo->speed >= 0.0f)) )
        {
            foo->speed = 0.0f;
        }
        else if ( foo->speed > 0.0f && foo->blockedBack )
        {
            foo->blockedBack = 0;
        }
        else if ( !(foo->speed >= 0.0f) && foo->blockedFwd )
        {
            foo->blockedFwd = 0;
        }
        if ( rsmath_IsAtstStepBlocked_47A0BB(foo, dt) )
        {
            if ( foo->speed > 0.0f )
                foo->blockedFwd = 1;
            else if ( !(foo->speed >= 0.0f) )
                foo->blockedBack = 1;
        }
        if ( foo->settling )
            foo->speed = 0.0f;
        foo->headYawTarget = controller_DeviceSmoothedAxes_706920[0][1] * 80.0f;
        foo->headPitchTarget = controller_DeviceSmoothedAxes_706920[0][0] * -30.0f;
        foo->brakeTimer = 0.06f;
    }
    else
    {
        stick[1] = controller_DeviceSmoothedAxes_706920[0][1];
        stick[0] = controller_DeviceSmoothedAxes_706920[0][0];
        if ( !(foo->brakeTimer < 0.0f || foo->brakeTimer > 0.0f) )
        {
            if ( !(fabs(stick[1]) >= (double)0.1f) )
                stick[1] = 0.0f;
            if ( !(fabs(stick[0]) >= (double)0.1f) )
                stick[0] = 0.0f;
            if ( controller_IsEventActive_46833E(0, KEYFN_THRUST) )
                throttleScale = 5.0f;
            else
                throttleScale = 3.0f;
            foo->speed = stick[0] * throttleScale;
            if ( controller_IsEventActive_46833E(0, KEYFN_ROLL)
              && ((loadsave_Flags_70423C[0] & 1) != 0 || camera_PausedExceptBlend_704FED) )
                boostScale = 4.0f;
            else
                boostScale = 1.0f;
            foo->speed = foo->speed * boostScale;
        }
        else
        {
            foo->brakeTimer = foo->brakeTimer - dt;
            if ( !(foo->brakeTimer >= 0.0f) )
                foo->brakeTimer = 0.0f;
        }
        if ( (foo->blockedFwd && foo->speed > 0.0f) || (foo->blockedBack && !(foo->speed >= 0.0f)) )
        {
            foo->speed = 0.0f;
        }
        else if ( foo->speed > 0.0f && foo->blockedBack )
        {
            foo->blockedBack = 0;
        }
        else if ( !(foo->speed >= 0.0f) && foo->blockedFwd )
        {
            foo->blockedFwd = 0;
        }
        if ( rsmath_IsAtstStepBlocked_47A0BB(foo, dt) )
        {
            if ( foo->speed > 0.0f )
                foo->blockedFwd = 1;
            else if ( !(foo->speed >= 0.0f) )
                foo->blockedBack = 1;
        }
        if ( fabs(foo->speed) > (double)0.05f )
        {
            turnDeg = controller_DeviceSmoothedAxes_706920[0][1] * stick[0];
            math_QuatFromUnitAxisAngle_568CE0(&q, &foo->pose.axisY, turnDeg);
            math_QuatRotateVector_568D90(&q, &foo->pose.axisX, &foo->pose.axisX);
            math_QuatRotateVector_568D90(&q, &foo->pose.axisY, &foo->pose.axisY);
            math_MatrixOrthonormalizeClean_46F513(&foo->pose);
        }
        if ( input_JoystickStates_7048C0[0].active != 1
          || (controller_IsEventActive_46833E(0, KEYFN_ROLL)
              && ((loadsave_Flags_70423C[0] & 1) != 0 || camera_PausedExceptBlend_704FED)) )
        {
            foo->headYawTarget = 0.0f;
            foo->headPitchTarget = 0.0f;
        }
        else if ( !controller_IsEventActive_46833E(0, KEYFN_THRUST)
               && (!controller_IsEventActive_46833E(0, KEYFN_ROLL)
                   || ((loadsave_Flags_70423C[0] & 1) == 0 && !camera_PausedExceptBlend_704FED)) )
        {
            foo->headYawTarget = controller_DeviceSmoothedAxes_706920[0][1] * 80.0f;
            foo->headPitchTarget = controller_DeviceSmoothedAxes_706920[0][0] * -30.0f;
        }
    }

    /* Leg settle: speed 0 (or NaN) walks at +-2 until the phase is in a rest band. */
    if ( !(foo->speed < 0.0f || foo->speed > 0.0f) )
    {
        foo->settling = 0;
        foo->brakeTimer = 0.0f;
        if ( foo->walkPhase > 0.83f || !(foo->walkPhase >= 0.36f) )
        {
            if ( foo->walkPhase > 0.13f && !(foo->walkPhase >= 0.36f) )
            {
                foo->speed = -2.0f;
                foo->settling = 1;
            }
            else if ( foo->walkPhase > 0.83f )
            {
                foo->speed = 2.0f;
                foo->settling = 1;
            }
        }
        else if ( !(foo->walkPhase > 0.83f) && foo->walkPhase > 0.60000002f )
        {
            foo->speed = -2.0f;
            foo->settling = 1;
        }
        else if ( !(foo->walkPhase >= 0.52999997f) )
        {
            foo->speed = 2.0f;
            foo->settling = 1;
        }
    }

    /* Footsteps: sound 5 sets footFlagB, sound 6 sets footFlagA. */
    if ( foo->speed > 0.5f )
    {
        if ( foo->walkPhase >= 0.0176f && foo->walkPhase < 0.16f && !foo->footFlagB )
        {
            foo->footFlagB = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 18.0f, 0.60000002f, 0, 5, 0x78u, 0x32u);
            foo->footFlagA = 0;
        }
        else if ( foo->walkPhase >= 0.16f && foo->walkPhase < 0.54500002f && !foo->footFlagA )
        {
            foo->footFlagA = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 16.0f, 0.5f, 0, 6, 0x78u, 0x32u);
            foo->footFlagB = 0;
        }
        else if ( foo->walkPhase >= 0.54500002f && foo->walkPhase < 0.625f && !foo->footFlagB )
        {
            foo->footFlagB = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 18.0f, 0.60000002f, 0, 5, 0x78u, 0x32u);
            foo->footFlagA = 0;
        }
        else if ( foo->walkPhase >= 0.625f && foo->walkPhase < 1.0f && !foo->footFlagA )
        {
            foo->footFlagA = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 16.0f, 0.5f, 0, 6, 0x78u, 0x32u);
            foo->footFlagB = 0;
        }
    }
    else if ( !(foo->speed >= -0.5f) )
    {
        if ( !(foo->walkPhase >= 1.0f) && foo->walkPhase > 0.625f && !foo->footFlagA )
        {
            foo->footFlagA = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 16.0f, 0.5f, 0, 6, 0x78u, 0x32u);
            foo->footFlagB = 0;
        }
        else if ( !(foo->walkPhase >= 0.58999997f) && foo->walkPhase > 0.54500002f && !foo->footFlagB )
        {
            foo->footFlagB = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 18.0f, 0.60000002f, 0, 5, 0x78u, 0x32u);
            foo->footFlagA = 0;
        }
        else if ( !(foo->walkPhase >= 0.52999997f) && foo->walkPhase > 0.16f && !foo->footFlagA )
        {
            foo->footFlagA = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 16.0f, 0.5f, 0, 6, 0x78u, 0x32u);
            foo->footFlagB = 0;
        }
        else if ( !(foo->walkPhase >= 0.12f) && foo->walkPhase > 0.0176f && !foo->footFlagB )
        {
            foo->footFlagB = 1;
            snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 18.0f, 0.60000002f, 0, 5, 0x78u, 0x32u);
            foo->footFlagA = 0;
        }
    }

    /* Head easing (ordered and unequal only). */
    if ( foo->headYaw < foo->headYawTarget || foo->headYaw > foo->headYawTarget )
        foo->headYaw = (foo->headYawTarget - foo->headYaw) * dt * 3.0f + foo->headYaw;
    if ( foo->headPitch < foo->headPitchTarget || foo->headPitch > foo->headPitchTarget )
        foo->headPitch = (foo->headPitchTarget - foo->headPitch) * dt * 3.0f + foo->headPitch;

    /* Walk track. */
    if ( foo->speed > 0.0f )
    {
        foo->walkRate = 1.0f / (foo->speed * foo->walkPhaseReset);
        hal_SetTrackDuration_583F20(foo->AnimationObjectHandle, foo->walkRate);
        foo->walkPhase = dt / foo->walkRate + foo->walkPhase;
        if ( foo->walkPhase > 1.0f )
            foo->walkPhase = foo->walkPhase - 1.0f;
        hal_SetTrackTime_583E90(foo->AnimationObjectHandle, foo->walkPhase * foo->walkRate);
    }
    else if ( !(foo->speed >= 0.0f) )
    {
        foo->walkRate = -1.0f / (foo->speed * foo->walkPhaseReset);
        hal_SetTrackDuration_583F20(foo->AnimationObjectHandle, foo->walkRate);
        foo->walkPhase = foo->walkPhase - dt / foo->walkRate;
        if ( !(foo->walkPhase >= 0.0f) )
            foo->walkPhase = foo->walkPhase + 1.0f;
        hal_SetTrackTime_583E90(foo->AnimationObjectHandle, foo->walkPhase * foo->walkRate);
    }

    /* Pose integration over the terrain. */
    foo->pose.velocity.x = foo->pose.axisX.x * foo->speed * 0.1f;
    foo->pose.velocity.y = foo->pose.axisX.y * foo->speed * 0.1f;
    foo->pose.velocity.z = foo->pose.axisX.z * foo->speed * 0.1f;
    foo->pose.position.x = foo->pose.velocity.x * dt + foo->pose.position.x;
    foo->pose.position.z = foo->pose.velocity.z * dt + foo->pose.position.z;
    foo->pose.position.y = world_QueryHeightAndNormal_4C8BA0(foo->pose.position.x, foo->pose.position.z,
                                                             &camera_QueryHeightAndNormalContext_7064A4, NULL);

    /* Burst fire: barrel A on the trigger, barrel B forced 0.1 s later, then 0.4 s. */
    if ( foo->fireCooldown < 0.0f || foo->fireCooldown > 0.0f )
    {
        foo->fireCooldown = foo->fireCooldown - dt;
        if ( !(foo->fireCooldown >= 0.0f) )
            foo->fireCooldown = 0.0f;
    }
    if ( !(foo->fireCooldown < 0.0f || foo->fireCooldown > 0.0f)
      && (controller_IsEventActive_46833E(0, KEYFN_FIRE_MAIN) || foo->fireBarrel == 1) )
    {
        rsmath_FireAtstChinGun_479D64(foo, foo->fireBarrel);
        foo->fireBarrel ^= 1u;
        if ( foo->fireBarrel )
            nextFireCooldown = 0.1f;
        else
            nextFireCooldown = 0.40000001f;
        foo->fireCooldown = nextFireCooldown;
    }

    /* Gun recoil ramp. */
    if ( !(foo->recoilT >= 1.0f) )
    {
        foo->recoilT = dt * 5.0f + foo->recoilT;
        if ( foo->recoilT > 1.0f )
        {
            foo->recoilT = 1.0f;
            foo->recoilOffset = 0.0f;
        }
        else if ( !(foo->recoilT >= 0.2f) )
        {
            foo->recoilOffset = foo->recoilT * 5.0f;
        }
        else
        {
            foo->recoilOffset = 1.0f - (foo->recoilT - 0.2f) * 1.25f;
        }
    }
}

int __cdecl rsmath_FireAtstChinGun_479D64(struct rsmath_foo_vars *foo, int useBarrelB)
{
    double angleToTarget;
    math_quat q;
    math_pose targetPose;
    struct message_object *target;
    float maxTurnDeg;
    math_vec3 aimAxis;
    float turnDeg;
    uint16_t projectileId;
    math_pose muzzle;
    struct ai_MultiCategorySearch searchBlock;
    uint8_t categoryList[4];
    math_vec3 modelScaleVec;

    modelScaleVec.x = 1.0f;
    modelScaleVec.y = 1.0f;
    modelScaleVec.z = 1.5f;
    categoryList[0] = 14;
    categoryList[1] = 0xFF;
    if ( useBarrelB )
    {
        object_GetAnchorTransform_471F3F(foo->inst, rsmath_AnchorMuzzleB_5FA18C, 0, &muzzle.position, NULL, 0);
        foo->recoilT = 0.0f;
    }
    else
    {
        object_GetAnchorTransform_471F3F(foo->inst, rsmath_AnchorMuzzleA_5FA188, 0, &muzzle.position, NULL, 0);
        foo->recoilT = 0.0f;
    }
    muzzle.position.x = muzzle.position.x - muzzle.axisX.x * 0.2f;
    muzzle.position.y = muzzle.position.y - muzzle.axisX.y * 0.2f;
    muzzle.position.z = muzzle.position.z - muzzle.axisX.z * 0.2f;
    searchBlock.origin = muzzle.position;
    searchBlock.coneAxis = muzzle.axisX;
    searchBlock.coneHalfAngleDeg = 6.0f;
    searchBlock.maxRange = 15.0f;
    searchBlock.minRange = 0.0f;
    searchBlock.categoryListPtr = categoryList;
    searchBlock.excludeMsgId = foo->msgId;
    searchBlock.enforceStuckCheck = 0;
    if ( ai_PickTargetFromMultiCategory_40318D(&searchBlock) )
    {
        maxTurnDeg = 3.5f;
        target = message_GetById_46E422(searchBlock.resultIds[0]);
        if ( target->target )
        {
            memcpy(&targetPose, target->positionPtr, sizeof(targetPose));
            raytest_GetWorldBoundingCenter_466142(target->target, &targetPose.position);
        }
        else
        {
            memcpy(&targetPose, target->positionPtr, sizeof(targetPose));
        }
        ai_ComputeLeadAimPoint_4037D7(&muzzle.position, &targetPose, 10.0f, &aimAxis);
        targetPose.position = aimAxis;
        angleToTarget = ai_AngleAxisToTarget_40141C(&muzzle, &targetPose.position, &aimAxis);
        turnDeg = (float)angleToTarget;
        if ( fabs(angleToTarget) > (double)0.01f )
        {
            if ( turnDeg > maxTurnDeg )
                turnDeg = maxTurnDeg;
            else if ( -maxTurnDeg > turnDeg )
                turnDeg = -maxTurnDeg;
            math_QuatFromAxisAngle_568C50(&q, &aimAxis, turnDeg);
            math_QuatRotateVector_568D90(&q, &muzzle.axisX, &muzzle.axisX);
            math_QuatRotateVector_568D90(&q, &muzzle.axisY, &muzzle.axisY);
        }
        projectileId = weapons_SpawnProjectile_4C3D33(WPN_TYPE_LASER_VARIANT_3, foo->msgId, &muzzle, &modelScaleVec,
                                                      1, 10.0f, 1.0f);
    }
    else
    {
        projectileId = weapons_SpawnProjectile_4C3D33(WPN_TYPE_LASER_VARIANT_3, foo->msgId, &muzzle, &modelScaleVec,
                                                      1, 10.0f, 1.0f);
    }
    (void)projectileId;
    snd_PlayOneShot3D_58A6E3(NULL, &foo->pose.position, &foo->pose.velocity, 20.0f, 0.40000001f, 0, 13, 0x78u, 0x28u);
    return 0;
}

char __cdecl rsmath_IsAtstStepBlocked_47A0BB(struct rsmath_foo_vars *foo, float dt)
{
    math_vec3 probe;
    uint16_t id;
    math_vec3 rayDir;
    struct message_object *other;
    float overshoot;
    float groundHeight;
    uint16_t iterState[4];
    struct world_query_result outResult;

    (void)dt;

    if ( foo->speed >= 0.0f )
    {
        probe.x = foo->pose.axisX.x * 1.0f + foo->pose.position.x;
        probe.z = foo->pose.axisX.z * 1.0f + foo->pose.position.z;
    }
    else
    {
        probe.x = foo->pose.axisX.x * -1.0f + foo->pose.position.x;
        probe.z = foo->pose.axisX.z * -1.0f + foo->pose.position.z;
    }
    overshoot = 0.0f;
    if ( !(probe.x >= world_hmap_703FA0.worldOriginX) )
        overshoot = world_hmap_703FA0.worldOriginX - probe.x;
    if ( probe.x > world_hmap_703FA0.worldMaxX )
        overshoot = probe.x - world_hmap_703FA0.worldMaxX;
    if ( !(probe.z >= world_hmap_703FA0.worldOriginZ) )
        overshoot = world_hmap_703FA0.worldOriginZ - probe.z;
    if ( probe.z > world_hmap_703FA0.worldMaxZ )
        overshoot = probe.z - world_hmap_703FA0.worldMaxZ;
    if ( overshoot > 0.0f )
        return 1;
    /* The binary also pushes &camera_QueryHeightAndNormalContext_7064A4; the callee reads two arguments. */
    if ( world_IsWaterAt_4CA7E6(probe.x, probe.z) == 1 )
        return 1;
    /* The binary compares the height with 0.8 and never uses the flags. */
    groundHeight = world_QueryHeightAndNormal_4C8BA0(probe.x, probe.z, &camera_QueryHeightAndNormalContext_7064A4, NULL);
    (void)groundHeight;
    probe = foo->pose.position;
    probe.y = probe.y - 0.12f;
    rayDir.x = foo->pose.axisX.x * 0.2f;
    rayDir.y = foo->pose.axisX.y * 0.2f;
    rayDir.z = foo->pose.axisX.z * 0.2f;
    if ( !(foo->speed >= 0.0f) )
    {
        rayDir.x = -rayDir.x;
        rayDir.y = -rayDir.y;
        rayDir.z = -rayDir.z;
    }
    for ( id = message_FirstByCategory_46E464(message_GroupIds_7071A0[14], iterState);
          id != 0xFFFF;
          id = message_NextByCategory_46E537(iterState) )
    {
        if ( id == foo->msgId )
            continue;
        other = message_GetById_46E422(id);
        if ( other->target && raytest_TestSphereVsRay_464840(other->target, &probe, &rayDir, &outResult) )
            return 1;
    }
    return 0;
}
