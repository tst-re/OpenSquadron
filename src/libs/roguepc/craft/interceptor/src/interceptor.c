/**
 * @file interceptor.c
 * @brief interceptor.lib translation unit -- the TIE Interceptor flyable-craft
 *        driver (craft type 6): session setup, per-tick flight driver,
 *        primary-laser fire with cockpit-view target-lead aim, per-tick laser
 *        volley + secondary-weapon driver, and the message dispatcher.
 *
 * Faithful port of interceptor.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 * Floating-point compares keep the x87 unordered outcome of the original
 * (`!(a > b)` where the original branch is taken for `a <= b` or NaN).
 */

#include "internal/interceptor_internal.h"

void __cdecl interceptor_BeginSession_417D30(struct interceptor_vars *iv, int cv_slot, int16_t initStateFlags)
{
    struct craft_state *cv;

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = initStateFlags;
    iv->cv_slot = cv_slot;
    cv->craftType = 6;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 50);
    cv->maxHealth = cv->health;
    cv->velMag = 3.375f;
    cv->targetSpeed = 3.375f;
    iv->throttleScale = 1.0f;
    cv->speedAccelStep = 0.15000001f;
    cv->speedDecelStep = 0.075000003f;
    cv->stickInputScale = 1.6f;
    cv->steerRateScale = 2.0f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -35.0f;
    cv->pitchInputGain = -45.0f;
    cv->yawInputGain = 40.0f;
    cv->bankLimitDeg = 60.0f;
    cv->pitchLimitDeg = 180.0f;
    cv->autoLevelPitchRate = 0.75f;
    cv->autoLevelRollRate = 2.0f;
    cv->hitRollKick = 20.0f;
    cv->rollDecay = 10.0f;
    cv->field_144 = 60.0f;
    cv->hitPitchKick = 10.0f;
    cv->pitchDecay = 5.0f;
    cv->field_154 = 40.0f;
    cv->field_11C = 0.0f;
    cv->stickXDeadzone = 0.1f;
    cv->stickYDeadzone = 0.1f;
    cv->angAccumEuler.x = 0.0f;
    cv->angAccumEuler.y = 0.0f;
    cv->angAccumEuler.z = 0.0f;
    cv->primaryWeaponAnchor = 0;
    cv->laser_cooldown = 0.0f;
    cv->laser_cooldown_base = 0.079999998f;
    cv->laser_cooldown_dual_or_quad = 0.31999999f;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.079999998f;
    controller_SetEventAxisValue_46855C(iv->cv_slot, KEYFN_THRUST, 0);
    iv->targetMsgId = 0xFFFF;
    craft_ConfigureFlightModel_419F00(2.25f, 3.375f, 4.5f, 0.375f, 0.22499999f, 0.44999999f, cv);
}

void __cdecl interceptor_TickFlight_417FC2(struct interceptor_vars *iv, float dt)
{
    float axisValue;
    float speedDecelStep;
    float speedAccelStep;
    float throttle;
    struct craft_state *cv;
    float throttleAccum;
    float accelScale;

    cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        throttleAccum = 0.375f;
        if ( !controller_IsEventActive_46833E(iv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(iv->cv_slot, KEYFN_THRUST) )
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
        if ( controller_IsEventActive_46833E(iv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(iv->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle - 0.22499999f;
            throttleAccum = throttleAccum - 0.375f;
        }
        if ( 2.25f * iv->throttleScale > throttle )
            throttle = 2.25f * iv->throttleScale;
        axisValue = controller_GetEventAxisValue_46841C(iv->cv_slot, KEYFN_THRUST);
        /* The whole sum stays at register precision and is rounded once at
         * the store. */
        throttle = (float)((double)axisValue / 1.0 * (double)0.44999999f + (double)throttle);
        controller_GetEventAxisValue_46841C(iv->cv_slot, KEYFN_THRUST);
        if ( !controller_IsAxisEngaged_46888A(0, 2)
          && !controller_IsAxisEngaged_46888A(1, 2)
          && !controller_IsEventActive_46833E(iv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(iv->cv_slot, KEYFN_THRUST)
          && !(cv->velMag >= 3.375f) )
        {
            throttle = throttle + 0.22499999f;
            if ( !(3.375f * iv->throttleScale >= throttle) )
                throttle = 3.375f * iv->throttleScale;
        }
        if ( !(throttleAccum >= 0.0f) )
            throttleAccum = 0.0f;
        if ( !(4.5f * iv->throttleScale > cv->velMag) )
            throttleAccum = 0.0f;
        if ( !(4.5f * iv->throttleScale >= throttle) )
            throttle = 4.5f * iv->throttleScale;
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, iv->throttleScale, 1, 0);
        cv->targetSpeed = throttle;
        speedAccelStep = cv->speedAccelStep;
        if ( !(throttle - cv->velMag > speedAccelStep) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag + speedAccelStep;
        speedDecelStep = cv->speedDecelStep;
        if ( !(-speedDecelStep > throttle - cv->velMag) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag - speedDecelStep;
        iv->throttleScale = 1.0f;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    accelScale = (cv->velMag - 2.25f * iv->throttleScale) / (2.25f * iv->throttleScale) + 1.0f;
    throttleAccum = 0.375f;
    camera_TickFollowInterpForAnchor_46127B(
        iv->cv_slot,
        throttleAccum,
        0.375f,
        &world_CraftSlots_704D40[iv->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
}

void __cdecl interceptor_FireLaser_418361(struct interceptor_vars *iv, char volleyIdx)
{
    float cosToLead;
    float turnDeg;
    struct craft_state *cv;
    float angleToLeadDeg;
    math_vec3 tmpVec;
    math_pose muzzlePose;
    math_vec3 axis;
    math_quat q;

    cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
    if ( (volleyIdx & 2) != 0 )
        object_GetAnchorTransform_471F3F(
            cv->inst,
            interceptor_anchorName_cd_5E9978,
            volleyIdx & 1,
            &muzzlePose.position,
            0,
            0);
    else
        object_GetAnchorTransform_471F3F(
            cv->inst,
            interceptor_anchorName_ab_5E997C,
            volleyIdx & 1,
            &muzzlePose.position,
            0,
            0);
    if ( viewport_States_705000[iv->cv_slot].activeCamera->subtype == INTERCEPTOR_CAM_SUB_COCKPIT )
    {
        craft_OffsetPositionInCraftFrame_40E38B(
            &muzzlePose.position,
            &interceptor_secondaryMuzzleOffsets_5E9948[volleyIdx & 3],
            cv);
        if ( iv->targetMsgId != 0xFFFF )
        {
            tmpVec.x = iv->targetLeadPos.x - muzzlePose.position.x;
            tmpVec.y = iv->targetLeadPos.y - muzzlePose.position.y;
            tmpVec.z = iv->targetLeadPos.z - muzzlePose.position.z;
            math_Vec3Normalize_568A80(&tmpVec);
            cosToLead = (float)math_Vec3Dot_568B00(&muzzlePose.axisX, &tmpVec);
            angleToLeadDeg = (float)(math_Acos_568110(cosToLead) * 57.295776f);
            math_Vec3Cross_568B20(&axis, &muzzlePose.axisX, &tmpVec);
            turnDeg = angleToLeadDeg * 0.80000001f;
            math_QuatFromAxisAngle_568C50(&q, &axis, turnDeg);
            tmpVec = muzzlePose.axisX;
            math_QuatRotateVector_568D90(&q, &tmpVec, &muzzlePose.axisX);
            tmpVec = muzzlePose.axisY;
            math_QuatRotateVector_568D90(&q, &tmpVec, &muzzlePose.axisY);
        }
    }
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_VARIANT_2,
        cv->msgObjectId,
        &muzzlePose,
        &interceptor_laserScale_5E9938,
        1,
        12.5f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    snd_PlayOneShot3D_58A6E3(NULL, &muzzlePose.position, &cv->pose.velocity, 15.0f, 0.2f, 0, 11, 0x6Eu, 0x3Cu);
}

void __cdecl interceptor_TickSecondary_41853C(struct interceptor_vars *iv, float dt)
{
    int fireSecondaryPressed;
    uint16_t msgObjectId;
    struct craft_state *cv;
    uint16_t lockTargetMsgId;

    cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        if ( !(cv->laser_cooldown > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(iv->cv_slot, KEYFN_FIRE_MAIN) )
            {
                if ( world_CraftSlots_704D40[iv->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_dual_or_quad;
                    interceptor_FireLaser_418361(iv, (char)cv->primaryWeaponAnchor);
                    interceptor_FireLaser_418361(iv, (char)(cv->primaryWeaponAnchor + 1));
                    cv->primaryWeaponAnchor ^= 2u;
                }
                else if ( world_CraftSlots_704D40[iv->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_QUAD )
                {
                    /* 1.5 is a double constant in the original. */
                    cv->laser_cooldown = (float)(cv->laser_cooldown + cv->laser_cooldown_dual_or_quad * 1.5);
                    interceptor_FireLaser_418361(iv, 0);
                    interceptor_FireLaser_418361(iv, 1);
                    interceptor_FireLaser_418361(iv, 2);
                    interceptor_FireLaser_418361(iv, 3);
                }
                else
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                    interceptor_FireLaser_418361(iv, (char)cv->primaryWeaponAnchor);
                    cv->primaryWeaponAnchor = (uint16_t)((cv->primaryWeaponAnchor + 1) & 3);
                }
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        msgObjectId = cv->msgObjectId;
        fireSecondaryPressed = controller_IsEventActive_46833E(iv->cv_slot, KEYFN_FIRE_SECONDARY);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(
                 0,
                 dt,
                 &cv->pose,
                 cv->inst,
                 (char)fireSecondaryPressed,
                 &lockTargetMsgId,
                 msgObjectId) )
        {
            weapons2_FireSecondaryWeaponProjectile_423BF6(
                0,
                cv->msgObjectId,
                &cv->pose,
                cv->inst,
                cv->secondaryWeaponType,
                cv->primaryWeaponAnchor,
                lockTargetMsgId);
            pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 0);
        }
        if ( controller_IsEventActive_46833E(iv->cv_slot, KEYFN_FIRE_MODE) )
        {
            if ( ++cv->laser_fire_mode >= CRAFT_LASER_FIRE_RESERVED_3 )
                cv->laser_fire_mode = CRAFT_LASER_FIRE_SINGLE;
            cv->primaryWeaponAnchor = 0;
        }
    }
    lockTargetMsgId = craft_AcquireTargetForward_40C8FC(
                          &cv->pose,
                          &iv->targetLeadPos,
                          iv->targetMsgId,
                          8.0f,
                          0.99199998f,
                          12.5f);
    if ( lockTargetMsgId == 0xFFFF )
        iv->targetMsgId = 0xFFFF;
    else
        iv->targetMsgId = lockTargetMsgId;
    trails_TickFrame_41EF0D(0, dt);
}

int __cdecl interceptor_HandleMessage_41884F(struct message_object *message, enum message_event_type eventType, void *data)
{
    int cvSlot;
    struct craft_engine_sound_initData initData;
    struct craft_state *cv;
    struct interceptor_vars *iv;
    int16_t initStateFlags;
    float *slotValue;
    struct view_render_context *renderCtx;
    struct damage_event *collisionEvent;

    iv = message->vars;
    if ( (uint16_t)eventType != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( (uint16_t)eventType )
    {
        case MSG_EVENT_INIT:
            slotValue = (float *)data;
            iv = gsys_Malloc_5846F0(0x18u, 0);
            message->vars = iv;
            if ( !iv )
                _assert(IV_NEQ_NULL_5E99B4, INTERCEPTOR_C_5E9980, 479);
            cv = &world_CraftSlots_704D40[(int32_t)*slotValue].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(interceptor_hobModelKey_5E99C0);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5E9A00, INTERCEPTOR_C_5E99CC, 488);
            cv->msgObjectId = message->Id;
            message->target = cv->inst;
            message->positionPtr = &cv->pose.position;
            if ( !(*slotValue >= 0.0f) )
            {
                /* Negative slot: no player binding; the slot still indexes
                 * the craft record above and in BeginSession. */
                initStateFlags = 0;
            }
            else
            {
                world_CraftSlots_704D40[(int32_t)*slotValue].playerCraftMsgId = message->Id;
                cv->worldSlot = (int32_t)*slotValue;
                initStateFlags = 1;
            }
            craft_PlaceAtSpawnPoint_40E765(cv, NULL);
            cvSlot = (int32_t)*slotValue;
            interceptor_BeginSession_417D30(iv, cvSlot, initStateFlags);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &interceptor_TrailDescriptor_646148);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            cv->shadow = shadows_AllocState_48785B(0.125f, 0.125f, 7);
            initData.msgTargetId = message->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
            craft_EndPlayerSession_40E450(cv);
            pcCifr_LoadEffectSet_4DE0E0(-1);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            break;
        case MSG_EVENT_TICK:
            interceptor_TickFlight_417FC2(iv, *(float *)data);
            interceptor_TickSecondary_41853C(iv, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            renderCtx = (struct view_render_context *)data;
            cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != INTERCEPTOR_CAM_SUB_COCKPIT )
                {
                    object_QueueIfVisible_4715B2(renderCtx->camera, &cv->inst->header, &cv->pose.position, 1.0f);
                    if ( (cv->stateFlags & 0x80) == 0 )
                        shadows_TickAndProject_487B58(renderCtx->shadowList, renderCtx->camera, &cv->pose, cv->shadow);
                }
                weapons2_RenderSecondaryWeaponHud_422AC6(0, renderCtx, &cv->pose);
            }
            break;
        case MSG_EVENT_HIT:
            collisionEvent = (struct damage_event *)data;
            cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, collisionEvent);
            if ( collisionEvent->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(collisionEvent->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[iv->cv_slot].cv;
            cv->stateFlags &= 0xFFDFu;
            cv->stateFlags |= 0x40u;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            interceptor_BeginSession_417D30(iv, cv->worldSlot, 0x40);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
