/**
 * @file naboo.c
 * @brief naboo.lib translation unit -- the Naboo N-1 starfighter flyable-craft
 *        driver (loads the "koelsch" HOB model): session setup, per-tick flight
 *        driver (throttle band + velMag integration + symmetric flap
 *        deflection), single/dual laser fire with target-lead aim correction,
 *        per-tick weapon driver, and the message-object dispatcher.
 *
 * Faithful 1:1 port of naboo.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/naboo_internal.h"

/* LOBYTE lvalue accessor (byte 0 of a value): the binary's `or dl, 40h`. */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))

void __cdecl naboo_BeginSession_418D00(struct naboo_vars *nv, int slot, uint16_t stateFlags)
{
    struct craft_state *cv;

    cv = &world_CraftSlots_704D40[slot].cv;
    cv->stateFlags = stateFlags;
    nv->cv_slot = slot;
    cv->craftType = 8;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 150);
    cv->maxHealth = cv->health;
    cv->velMag = 3.0f;
    cv->targetSpeed = 3.0f;
    cv->speedAccelStep = 0.1f;
    cv->speedDecelStep = 0.1f;
    cv->stickInputScale = 1.6f;
    cv->steerRateScale = 3.0f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -40.0f;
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
    controller_SetEventAxisValue_46855C(nv->cv_slot, 12, 0);
    nv->altFireToggle = 0;
    nv->targetMsgId = (uint16_t)-1;
    /* The assert texts name flap_?_tn; the tested value is the returned part. */
    nv->flap_l_part = object_FindPartByName_471C50(&cv->inst->header, F_TRNS_L_5E9AA0, &nv->flap_l_node);
    if ( !nv->flap_l_part )
        _assert(NV_FLAP_L_TN_NEQ_NULL_5E9AD8, NABOO_C_5E9AAC, 156);
    nv->flap_r_part = object_FindPartByName_471C50(&cv->inst->header, F_TRNS_R_5E9AF0, &nv->flap_r_node);
    if ( !nv->flap_r_part )
        _assert(NV_FLAP_R_TN_NEQ_NULL_5E9B28, NABOO_C_5E9AFC, 158);
    craft_ConfigureFlightModel_419F00(1.6875f, 3.0f, 6.0f, 0.375f, 0.30000001f, 0.30000001f, cv);
}

void __cdecl naboo_TickFlight_419012(struct naboo_vars *nv, float dt)
{
    float  thrustAxis;
    double throttleBoosted;
    float  flapDegreesL;
    float  flapDegreesR;
    float  speedDecelStep;
    float  speedAccelStep;
    float  throttle;
    struct craft_state *cv;
    float  throttleAccum;
    float  accelScale;

    cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        throttleAccum = 0.375f;
        if ( !controller_IsEventActive_46833E(nv->cv_slot, 9) && !controller_IsEventActive_46833E(nv->cv_slot, 12) )
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
        if ( controller_IsEventActive_46833E(nv->cv_slot, 9) && !controller_IsEventActive_46833E(nv->cv_slot, 12) )
        {
            throttle = throttle - 0.30000001f;
            throttleAccum = throttleAccum - 0.375f;
        }
        if ( !controller_IsEventActive_46833E(nv->cv_slot, 16) || (loadsave_Flags_70423C[nv->cv_slot] & 1) != 0 )
        {
            cv->bankLimitDeg = 60.0f;
        }
        else
        {
            cv->bankLimitDeg = 85.0f;
            throttle = throttle - 0.30000001f;
            throttleAccum = throttleAccum - 0.375f;
        }
        /* 0x419146: test ah,1 -- less or unordered. */
        if ( NABOO_X87_LT_OR_UNORD(throttle, 1.6875f) )
            throttle = 1.6875f;
        thrustAxis = controller_GetEventAxisValue_46841C(nv->cv_slot, 12);
        /* One x87 chain (fdiv / fmul / fadd), rounded once at the store. */
        throttle = (float)((double)thrustAxis / 1.0 * (double)0.30000001f + (double)throttle);
        /* Second read: the binary clamps it to 1.0 into a local it never reads. */
        controller_GetEventAxisValue_46841C(nv->cv_slot, 12);
        /* 0x419204: velMag < 3.0 -- test ah,1, less or unordered. */
        if ( !controller_IsAxisEngaged_46888A(0, 2)
          && !controller_IsAxisEngaged_46888A(1, 2)
          && !controller_IsEventActive_46833E(nv->cv_slot, 9)
          && !controller_IsEventActive_46833E(nv->cv_slot, 12)
          && NABOO_X87_LT_OR_UNORD(cv->velMag, 3.0f) )
        {
            /* fst throttle; fcomp 3.0: the compare uses the unrounded sum. */
            throttleBoosted = throttle + 0.30000001f;
            throttle = (float)throttleBoosted;
            if ( throttleBoosted > 3.0 )
                throttle = 3.0f;
        }
        if ( throttle > 6.0f )
            throttle = 6.0f;
        /* throttleAccum is not read again before it is reset to 0.375. */
        if ( NABOO_X87_LT_OR_UNORD(throttleAccum, 0.0f) )
            throttleAccum = 0.0f;
        if ( cv->velMag >= 6.0f )
            throttleAccum = 0.0f;
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, 1.0f, 1, 0);
        cv->targetSpeed = throttle;
        speedAccelStep = cv->speedAccelStep;
        /* 0x4192BC: test ah,41h -- less, equal or unordered snaps to throttle. */
        if ( NABOO_X87_LE_OR_UNORD(throttle - cv->velMag, speedAccelStep) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag + speedAccelStep;
        speedDecelStep = cv->speedDecelStep;
        /* 0x419317: fcompp of -speedDecelStep against the difference, test ah,41h. */
        if ( NABOO_X87_LE_OR_UNORD(-speedDecelStep, throttle - cv->velMag) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag - speedDecelStep;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    accelScale = (cv->velMag - 1.6875f) / 4.3125f + 1.0f;
    /* defaultDist is pushed from the throttleAccum slot. */
    throttleAccum = 0.375f;
    camera_TickFollowInterpForAnchor_46127B(
        nv->cv_slot,
        throttleAccum,
        0.375f,
        &world_CraftSlots_704D40[nv->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
    flapDegreesL = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * 45.0f;
    naboo_ComposeFlapNodeTransform_41941F(nv->flap_l_part, nv->flap_l_node, flapDegreesL);
    flapDegreesR = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * -45.0f;
    naboo_ComposeFlapNodeTransform_41941F(nv->flap_r_part, nv->flap_r_node, flapDegreesR);
}

void __cdecl naboo_ComposeFlapNodeTransform_41941F(struct object_part *part, struct hob_node *node, float degrees)
{
    float v3;
    float tx;
    float ty;
    float dya;
    float tz;
    float dza;
    math_matrix4x3 *m;

    m = &part->matrix;
    math_SetIdentity_568550(&part->matrix);
    if ( (node->flags & 1) != 0 )
    {
        tz = -node->translate.z;
        ty = -node->translate.y;
        v3 = -node->translate.x;
        math_TranslateMatrix_568580(m, v3, ty, tz);
    }
    if ( (node->flags & 2) != 0 )
        math_ScaleMatrix_5685F0(m, node->scale.x, node->scale.y, node->scale.z);
    math_RotateMatrixX_5686B0(m, degrees);
    if ( (node->flags & 4) != 0 )
        math_RotateMatrixByQuat_5690D0(m, &node->quat);
    if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
    {
        dza = node->altTranslate.z + node->translate.z;
        dya = node->altTranslate.y + node->translate.y;
        tx = node->altTranslate.x + node->translate.x;
        math_TranslateMatrix_568580(m, tx, dya, dza);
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

void __cdecl naboo_FireLaser_41957F(struct naboo_vars *nv, uint8_t anchorIdx, math_vec3 *outAim)
{
    float axisDot;
    float aimDegrees;
    struct craft_state *cv;
    float rotateDegrees;
    math_vec3 src;
    math_pose shotPose;
    math_vec3 axis;
    math_quat q;

    cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
    object_GetAnchorTransform_471F3F(cv->inst, naboo_AnchorPartName_5E9B40, anchorIdx & 1, &shotPose.position, 0, 0);
    if ( viewport_States_705000[nv->cv_slot].activeCamera->subtype == 3 )
        craft_OffsetPositionInCraftFrame_40E38B(
            &shotPose.position,
            &naboo_LaserAnchorOffsetsLR_5E9A70[anchorIdx & 1],
            cv);
    if ( nv->targetMsgId != 0xFFFF )
    {
        src.x = nv->targetLeadPos.x - shotPose.position.x;
        src.y = nv->targetLeadPos.y - shotPose.position.y;
        src.z = nv->targetLeadPos.z - shotPose.position.z;
        math_Vec3Normalize_568A80(&src);
        axisDot = (float)math_Vec3Dot_568B00(&shotPose.axisX, &src);
        /* 0x41964E: fmul by the float constant 57.2957763671875f. */
        rotateDegrees = (float)(math_Acos_568110(axisDot) * 57.295776f);
        math_Vec3Cross_568B20(&axis, &shotPose.axisX, &src);
        if ( viewport_States_705000[nv->cv_slot].activeCamera->subtype == 3 )
            aimDegrees = rotateDegrees * 0.80000001f;
        else
            aimDegrees = rotateDegrees * 0.40000001f;
        math_QuatFromAxisAngle_568C50(&q, &axis, aimDegrees);
        src = shotPose.axisX;
        math_QuatRotateVector_568D90(&q, &src, &shotPose.axisX);
        src = shotPose.axisY;
        math_QuatRotateVector_568D90(&q, &src, &shotPose.axisY);
    }
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_VARIANT_2,
        cv->msgObjectId,
        &shotPose,
        &naboo_LaserScaleVec_5E9A18,
        1,
        15.0f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    if ( outAim )
        *outAim = shotPose.position;
}

void __cdecl naboo_TickSecondary_419755(struct naboo_vars *nv, float dt)
{
    char active;
    uint16_t msgObjectId;
    math_vec3 shotPos;
    struct craft_state *cv;
    uint16_t acquiredTargetId;

    cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        /* 0x4197A3: test ah,41h -- less, equal or unordered fires. */
        if ( NABOO_X87_LE_OR_UNORD(cv->laser_cooldown, 0.0f) )
        {
            if ( controller_IsEventActive_46833E(nv->cv_slot, 13) )
            {
                if ( world_CraftSlots_704D40[nv->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_dual_or_quad;
                    naboo_FireLaser_41957F(nv, (uint8_t)cv->primaryWeaponAnchor, 0);
                    naboo_FireLaser_41957F(nv, (uint8_t)(cv->primaryWeaponAnchor + 1), 0);
                    snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.2f, 0, 113, 0x5Au, 0x28u);
                }
                else
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                    naboo_FireLaser_41957F(nv, (uint8_t)cv->primaryWeaponAnchor, &shotPos);
                    cv->primaryWeaponAnchor ^= 1u;
                    snd_PlayOneShot3D_58A6E3(0, &shotPos, &cv->pose.velocity, 20.0f, 0.2f, 0, 113, 0x5Au, 0x28u);
                }
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        msgObjectId = cv->msgObjectId;
        active = (char)controller_IsEventActive_46833E(nv->cv_slot, 14);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(
                 0,
                 dt,
                 &cv->pose,
                 cv->inst,
                 active,
                 &acquiredTargetId,
                 msgObjectId) )
        {
            weapons2_FireSecondaryWeaponProjectile_423BF6(
                0,
                cv->msgObjectId,
                &cv->pose,
                cv->inst,
                cv->secondaryWeaponType,
                nv->altFireToggle,
                acquiredTargetId);
            nv->altFireToggle ^= 1u;
            pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 0);
        }
        if ( controller_IsEventActive_46833E(nv->cv_slot, 15) )
        {
            cv->laser_fire_mode ^= 1u;
            cv->primaryWeaponAnchor = 0;
        }
    }
    /* maxDist: both camera-subtype branches of the binary store 8.0f. */
    acquiredTargetId = craft_AcquireTargetForward_40C8FC(
                              &cv->pose,
                              &nv->targetLeadPos,
                              nv->targetMsgId,
                              8.0f,
                              0.99199998f,
                              15.0f);
    if ( acquiredTargetId == 0xFFFF )
        nv->targetMsgId = (uint16_t)-1;
    else
        nv->targetMsgId = acquiredTargetId;
    trails_TickFrame_41EF0D(0, dt);
}

int __cdecl naboo_HandleMessage_419A46(struct message_object *message, uint16_t eventType, void *data)
{
    int initSlot;
    uint16_t respawnStateFlags;
    struct craft_engine_sound_initData initData;
    struct craft_state *cv;
    struct naboo_vars *nv;
    uint16_t stateFlags;

    nv = message->vars;
    if ( eventType != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            nv = gsys_Malloc_5846F0(0x24u, 0);
            message->vars = nv;
            if ( !nv )
                _assert(NV_NEQ_NULL_5E9B70, NABOO_C_5E9B44, 524);
            cv = &world_CraftSlots_704D40[(int32_t)(*(float *)data)].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(KOELSCH_5E9B7C);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5E9BB0, NABOO_C_5E9B84, 533);
            cv->msgObjectId = message->Id;
            message->target = cv->inst;
            message->positionPtr = &cv->pose.position;
            /* 0x419B58: test ah,1 -- less or unordered. */
            if ( NABOO_X87_LT_OR_UNORD(*(float *)data, 0.0f) )
            {
                stateFlags = 0;
            }
            else
            {
                world_CraftSlots_704D40[(int32_t)(*(float *)data)].playerCraftMsgId = message->Id;
                cv->worldSlot = (int32_t)(*(float *)data);
                stateFlags = 1;
            }
            craft_PlaceAtSpawnPoint_40E765(cv, 0);
            initSlot = (int32_t)(*(float *)data);
            naboo_BeginSession_418D00(nv, initSlot, stateFlags);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &naboo_TrailDesc_5E9A68);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            cv->shadow = shadows_AllocState_48785B(0.15000001f, 0.25f, 8);
            initData.msgTargetId = message->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
            craft_EndPlayerSession_40E450(cv);
            pcCifr_LoadEffectSet_4DE0E0(-1);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            break;
        case MSG_EVENT_TICK:
            naboo_TickFlight_419012(nv, *(float *)data);
            naboo_TickSecondary_419755(nv, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
                {
                    object_QueueIfVisible_4715B2(*(void **)data, &cv->inst->header, &cv->pose.position, 1.0f);
                    if ( (cv->stateFlags & 0x80) == 0 )
                        shadows_TickAndProject_487B58(((void **)data)[2], *(void **)data, &cv->pose, cv->shadow);
                }
                weapons2_RenderSecondaryWeaponHud_422AC6(0, data, &cv->pose);
            }
            break;
        case MSG_EVENT_HIT:
            cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, data);
            if ( *(uint16_t *)data != 0xFFFF )
                message_DestroyObject_46E051(*(uint16_t *)data);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[nv->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            respawnStateFlags = cv->stateFlags;
            LOBYTE(respawnStateFlags) = (uint8_t)(respawnStateFlags | 0x40);
            cv->stateFlags = respawnStateFlags;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            naboo_BeginSession_418D00(nv, cv->worldSlot, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
