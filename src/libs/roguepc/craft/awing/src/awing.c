/**
 * @file awing.c
 * @brief awing.lib translation unit -- the A-wing flyable-craft driver:
 *        session setup, per-tick flight tick, flap-bone + gun-bone matrix
 *        composition, primary-laser fire + gun-pitch auto-aim, per-tick
 *        fire/secondary driver, and the message dispatcher.
 *
 * Faithful 1:1 port of awing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/awing_internal.h"

void __cdecl awing_BeginSession_40BBC0(struct awing_vars *av, int cvSlot, uint16_t stateBits)
{
    struct craft_state *cv;

    cv = &world_CraftSlots_704D40[cvSlot].cv;
    cv->stateFlags = stateBits;
    av->cv_slot = cvSlot;
    cv->craftType = 2;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)(((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0) ? 40 : 75);
    cv->maxHealth = cv->health;
    cv->velMag = 3.0f;
    cv->targetSpeed = 3.0f;
    cv->speedAccelStep = 0.046875f;
    cv->speedDecelStep = 0.03125f;
    cv->stickInputScale = 1.6f;
    cv->steerRateScale = 1.8f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -40.0f;
    cv->pitchInputGain = -38.23f;
    cv->yawInputGain = 40.0f;
    cv->bankLimitDeg = 65.0f;
    cv->pitchLimitDeg = 180.0f;
    cv->autoLevelPitchRate = 0.75f;
    cv->autoLevelRollRate = 2.0f;
    cv->hitRollKick = 20.0f;
    cv->rollDecay = 10.0f;
    cv->field_144 = 60.0f;
    cv->hitPitchKick = 10.0f;
    cv->pitchDecay = 5.0f;
    cv->field_154 = 50.0f;
    cv->field_11C = 0.0f;
    cv->stickXDeadzone = 0.1f;
    cv->stickYDeadzone = 0.1f;
    cv->angAccumEuler.x = 0.0f;
    cv->angAccumEuler.y = 0.0f;
    cv->angAccumEuler.z = 0.0f;
    cv->primaryWeaponAnchor = 0;
    av->secondary_anchor = 0;
    cv->laser_cooldown = 0.0f;
    cv->laser_cooldown_base = 0.1f;
    cv->laser_cooldown_dual_or_quad = 0.40000001f;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.1f;
    av->flap_l_part = object_FindPartByName_471C50(&cv->inst->header, F_TRNS_L_5E8A74, &av->flap_l_node);
    if ( !av->flap_l_part )
        _assert(AV_FLAP_L_TN_NEQ_NULL_5E8AAC, AWING_C_5E8A80, 141);
    av->flap_r_part = object_FindPartByName_471C50(&cv->inst->header, F_TRNS_R_5E8AC4, &av->flap_r_node);
    if ( !av->flap_r_part )
        _assert(AV_FLAP_R_TN_NEQ_NULL_5E8AFC, AWING_C_5E8AD0, 143);
    av->eng_l_part = object_FindPartByName_471C50(&cv->inst->header, ROT_B_5E8B14, &av->eng_l_node);
    if ( !av->eng_l_part )
        _assert(AV_ENG_L_TN_NEQ_NULL_5E8B48, AWING_C_5E8B1C, 146);
    av->eng_r_part = object_FindPartByName_471C50(&cv->inst->header, ROT_A_5E8B60, &av->eng_r_node);
    if ( !av->eng_r_part )
        _assert(AV_ENG_R_TN_NEQ_NULL_5E8B94, AWING_C_5E8B68, 148);
    av->gun_l_part = object_FindPartByName_471C50(&cv->inst->header, L_GN_TRN_5E8BAC, &av->gun_l_node);
    if ( !av->gun_l_part )
        _assert(AV_GUN_L_TN_NEQ_NULL_5E8BE4, AWING_C_5E8BB8, 151);
    av->gun_r_part = object_FindPartByName_471C50(&cv->inst->header, R_GN_TRN_5E8BFC, &av->gun_r_node);
    if ( !av->gun_r_part )
        _assert(AV_GUN_R_TN_NEQ_NULL_5E8C34, AWING_C_5E8C08, 153);
    av->current_target_id = (uint16_t)-1;
    av->gun_pitch_current = 0.0f;
    av->gun_pitch_target_y = 0.0f;
    craft_ConfigureFlightModel_419F00(2.25f, 3.0f, 5.625f, 0.375f, 0.09375f, 0.09375f, cv);
}

void __cdecl awing_TickFlight_40BFD1(struct awing_vars *av, float dt)
{
    double cruiseThrottle; /* x87 sum, compared before rounding */
    float degrees;
    float degreesa;
    float degreesb;
    float degreesc;
    float speedDecelStep;
    float speedAccelStep;
    float throttle;        /* BYREF */
    struct craft_state *cv;
    float defaultDist;     /* BYREF; throttle accumulator, then the camera distance */
    float accelScale;

    cv = &world_CraftSlots_704D40[av->cv_slot].cv;
    defaultDist = 0.28125f;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        if ( !controller_IsEventActive_46833E(av->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(av->cv_slot, KEYFN_THRUST) )
            craft_InterpolateThrottle_419FB3(&throttle, &defaultDist, 0, dt);
        if ( controller_IsEventActive_46833E(av->cv_slot, KEYFN_BRAKES) )
        {
            throttle = throttle - 0.09375f;
            defaultDist = defaultDist - 0.375f;
        }
        /* fcomp + test ah,1: NaN is clamped too. */
        if ( AWING_X87_LT_OR_UNORD(throttle, 2.25f) )
            throttle = 2.25f;
        if ( controller_IsEventActive_46833E(av->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle + 0.09375f;
            defaultDist = defaultDist + 0.375f;
        }
        if ( (craft_ClassifyThrottleAxis_41A148() <= 0 || controller_IsEventActive_46833E(av->cv_slot, KEYFN_BRAKES))
          && !controller_IsEventActive_46833E(av->cv_slot, KEYFN_THRUST) )
        {
            /* fcomp + test ah,40h: a NaN timer counts as zero. */
            if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_PRIMARY_A
              && AWING_X87_EQ_OR_UNORD(trails_GetTrailFxTimer_41EEF7(0), 0.0f) )
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.5f);
        }
        else if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_OFF )
        {
            trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.0f);
        }
        if ( !controller_IsAxisEngaged_46888A(0, 2)
          && !controller_IsAxisEngaged_46888A(1, 2)
          && !controller_IsEventActive_46833E(av->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(av->cv_slot, KEYFN_THRUST)
          && AWING_X87_LT_OR_UNORD(cv->velMag, 3.0f) )
        {
            /* fst stores the rounded sum; the > 3.0 test reads the unrounded one. */
            cruiseThrottle = (double)throttle + 0.09375;
            throttle = (float)cruiseThrottle;
            if ( cruiseThrottle > 3.0 )
                throttle = 3.0f;
        }
        if ( throttle > 5.625f )
            throttle = 5.625f;
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, 1.0f, 1, 0);
        cv->targetSpeed = throttle;
        /* Both steps compare the unrounded difference; NaN snaps velMag to throttle. */
        speedAccelStep = cv->speedAccelStep;
        if ( AWING_X87_LE_OR_UNORD((double)throttle - (double)cv->velMag, (double)speedAccelStep) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag + speedAccelStep;
        speedDecelStep = cv->speedDecelStep;
        if ( AWING_X87_LE_OR_UNORD(-(double)speedDecelStep, (double)throttle - (double)cv->velMag) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag - speedDecelStep;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    /* fsub / fdiv / fadd on the x87 stack, one rounding at fstp. */
    accelScale = (float)(((double)cv->velMag - 2.25) / 3.375 + 1.5);
    defaultDist = 0.28125f;
    camera_TickFollowInterpForAnchor_46127B(
        av->cv_slot,
        defaultDist,
        0.28125f,
        &world_CraftSlots_704D40[av->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
    if ( !controller_IsEventActive_46833E(av->cv_slot, KEYFN_CAMERA_ROTATE)
      && (!controller_IsEventActive_46833E(av->cv_slot, KEYFN_ROLL)
       || ((loadsave_Flags_70423C[av->cv_slot] & 1) == 0 && !camera_PausedExceptBlend_704FED)) )
    {
        degrees = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * -20.25f * 0.5f;
        awing_ComposeFlapNodeTransform_40C476(av->flap_l_part, av->flap_l_node, degrees);
        degreesa = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * -31.5f * 0.5f;
        awing_ComposeFlapNodeTransform_40C476(av->eng_l_part, av->eng_l_node, degreesa);
        degreesb = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * -20.25f * 0.5f;
        awing_ComposeFlapNodeTransform_40C476(av->flap_r_part, av->flap_r_node, degreesb);
        degreesc = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * -31.5f * 0.5f;
        awing_ComposeFlapNodeTransform_40C476(av->eng_r_part, av->eng_r_node, degreesc);
    }
}

void __cdecl awing_ComposeFlapNodeTransform_40C476(struct object_part *part, struct hob_node *node, float degrees)
{
    float v3;
    float v4;
    float dy;
    float dya;
    float dz;
    float dza;
    math_matrix4x3 *m;

    m = &part->matrix;
    math_SetIdentity_568550(&part->matrix);
    if ( (node->flags & 1) != 0 )
    {
        dz = -node->translate.z;
        dy = -node->translate.y;
        v3 = -node->translate.x;
        math_TranslateMatrix_568580(m, v3, dy, dz);
    }
    if ( (node->flags & 2) != 0 )
        math_ScaleMatrix_5685F0(m, node->scale.x, node->scale.y, node->scale.z);
    if ( (node->flags & 4) != 0 )
        math_RotateMatrixByQuat_5690D0(m, &node->quat);
    math_RotateMatrixY_568790(m, degrees);
    if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
    {
        dza = node->altTranslate.z + node->translate.z;
        dya = node->altTranslate.y + node->translate.y;
        v4 = node->altTranslate.x + node->translate.x;
        math_TranslateMatrix_568580(m, v4, dya, dza);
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

void __cdecl awing_FireLaser_40C924(struct awing_vars *av, char side, math_vec3 *outPos)
{
    float degrees;
    float degreesa;
    struct craft_state *cv;
    math_vec3 src;
    math_pose muzzle;       /* velocity (+0x24) stays unwritten up to the spawn */
    math_quat q;

    cv = &world_CraftSlots_704D40[av->cv_slot].cv;
    if ( (side & 1) != 0 )
        object_GetAnchorTransform_471F3F(cv->inst, aB, 0, &muzzle.position, 0, 0);
    else
        object_GetAnchorTransform_471F3F(cv->inst, aA, 0, &muzzle.position, 0, 0);
    if ( viewport_States_705000[av->cv_slot].activeCamera->subtype == 3 )
    {
        craft_OffsetPositionInCraftFrame_40E38B(&muzzle.position, &awing_GunAnchorOffsets_5E8A10[side & 1], cv);
        if ( (side & 1) != 0 )
        {
            if ( av->gun_pitch_target_xR > 0.0f && av->gun_pitch_target_xR < 18.0f )
            {
                degrees = -av->gun_pitch_target_xR * 0.80000001f;
                math_QuatFromUnitAxisAngle_568CE0(&q, &muzzle.axisY, degrees);
                src = muzzle.axisX;
                math_QuatRotateVector_568D90(&q, &src, &muzzle.axisX);
            }
        }
        else if ( av->gun_pitch_target_xL < 0.0f && av->gun_pitch_target_xL > -18.0f )
        {
            degreesa = -av->gun_pitch_target_xL * 0.80000001f;
            math_QuatFromUnitAxisAngle_568CE0(&q, &muzzle.axisY, degreesa);
            src = muzzle.axisX;
            math_QuatRotateVector_568D90(&q, &src, &muzzle.axisX);
        }
    }
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_BASIC,
        cv->msgObjectId,
        &muzzle,
        &awing_ModelScaleVec_5E8988,
        1,
        15.0f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    *outPos = muzzle.position;
}

void __cdecl awing_TickSecondary_40CAF1(struct awing_vars *av, float dt)
{
    char fireSecondaryEvent;
    float xa;
    float xb;
    float xc;
    math_vec3 targetLocal;          /* BYREF */
    math_vec3 leftDir;              /* BYREF */
    struct craft_state *cv;
    math_vec3 targetLeadPos;        /* BYREF */
    uint16_t targetId;              /* BYREF */
    math_vec3 rightDir;             /* BYREF */
    math_matrix4x3 craftMtx;        /* BYREF */
    math_matrix4x3 invCraftMtx;     /* BYREF */
    math_vec3 muzzlePos;            /* BYREF */

    cv = &world_CraftSlots_704D40[av->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        /* craft_state +0x158 / +0x15C / +0x160..+0x168 hold the primary laser
         * anchor, fire mode and cooldowns. fcomp + test ah,41h: a NaN
         * cooldown counts as expired. */
        if ( AWING_X87_LE_OR_UNORD(cv->laser_cooldown, 0.0f) )
        {
            if ( controller_IsEventActive_46833E(av->cv_slot, KEYFN_FIRE_MAIN) )
            {
                if ( world_CraftSlots_704D40[av->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_dual_or_quad;
                    awing_FireLaser_40C924(av, (char)cv->primaryWeaponAnchor, &muzzlePos);
                    snd_PlayOneShot3D_58A6E3(0, &muzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
                    awing_FireLaser_40C924(av, (char)(cv->primaryWeaponAnchor + 1), &muzzlePos);
                    snd_PlayOneShot3D_58A6E3(0, &muzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
                    /* Both guns fire (anchor & 1 = 0 then 1); xor 2 leaves the side bit unchanged. */
                    cv->primaryWeaponAnchor ^= 2u;
                }
                else
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                    awing_FireLaser_40C924(av, (char)cv->primaryWeaponAnchor, &muzzlePos);
                    cv->primaryWeaponAnchor = (cv->primaryWeaponAnchor + 1) & 1;
                    snd_PlayOneShot3D_58A6E3(0, &muzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
                }
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        fireSecondaryEvent = (char)controller_IsEventActive_46833E(av->cv_slot, KEYFN_FIRE_SECONDARY);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(0, dt, &cv->pose, cv->inst, fireSecondaryEvent, &targetId, cv->msgObjectId) )
        {
            weapons2_FireSecondaryWeaponProjectile_423BF6(
                0,
                cv->msgObjectId,
                &cv->pose,
                cv->inst,
                cv->secondaryWeaponType,
                av->secondary_anchor,
                targetId);
            av->secondary_anchor ^= 1u;
            pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 0);
        }
        if ( controller_IsEventActive_46833E(av->cv_slot, KEYFN_FIRE_MODE) )
        {
            cv->laser_fire_mode ^= 1u;
            cv->primaryWeaponAnchor = 0;
        }
    }
    targetId = craft_AcquireTargetForward_40C8FC(&cv->pose, &targetLeadPos, av->current_target_id, 10.0f, 0.96592581f, 15.0f);
    if ( targetId == 0xFFFF )
    {
        /* current_target_id keeps the previous id on a miss. */
        av->gun_pitch_target_xR = 0.0f;
        av->gun_pitch_target_xL = 0.0f;
        av->gun_pitch_target_y = 0.0f;
    }
    else
    {
        av->current_target_id = targetId;
        math_BuildMatrix4x3FromPose_46F260(&craftMtx, &cv->pose, 1.0f);
        if ( viewport_States_705000[av->cv_slot].activeCamera->subtype == 3 )
        {
            /* Cockpit view: translation += axisX * GunAnchorOffsets[0].z (-0.75), one rounding each. */
            craftMtx.m[9] = (float)((double)cv->pose.axisX.x * (double)awing_GunAnchorOffsets_5E8A10[0].z + (double)craftMtx.m[9]);
            craftMtx.m[10] = (float)((double)cv->pose.axisX.y * (double)awing_GunAnchorOffsets_5E8A10[0].z + (double)craftMtx.m[10]);
            craftMtx.m[11] = (float)((double)cv->pose.axisX.z * (double)awing_GunAnchorOffsets_5E8A10[0].z + (double)craftMtx.m[11]);
        }
        math_InvertMatrix4x3_568400(&invCraftMtx, &craftMtx);
        math_TransformPoint_568950(&invCraftMtx, &targetLeadPos, &targetLocal);
        /* fcomp + test ah,41h: a NaN length zeroes the aim targets too. */
        if ( AWING_X87_LE_OR_UNORD(math_Vec3Length_568A50(&targetLocal), 0.0) )
        {
            av->gun_pitch_target_xR = 0.0f;
            av->gun_pitch_target_xL = 0.0f;
            av->gun_pitch_target_y = 0.0f;
        }
        else
        {
            leftDir.x = targetLocal.x + -0.40000001f;
            leftDir.y = 0.0f;
            leftDir.z = targetLocal.z;
            math_Vec3Normalize_568A80(&leftDir);
            xa = (float)math_Vec3Dot_568B00(&leftDir, &awing_RightAxis_5E8A38);
            av->gun_pitch_target_xL = (float)(math_Asin_568020(xa) * 57.295776f);
            rightDir.x = targetLocal.x + 0.40000001f;
            rightDir.y = 0.0f;
            rightDir.z = targetLocal.z;
            math_Vec3Normalize_568A80(&rightDir);
            xb = (float)math_Vec3Dot_568B00(&rightDir, &awing_RightAxis_5E8A38);
            av->gun_pitch_target_xR = (float)(math_Asin_568020(xb) * 57.295776f);
            targetLocal.x = 0.0f;
            math_Vec3Normalize_568A80(&targetLocal);
            xc = (float)math_Vec3Dot_568B00(&targetLocal, &awing_DownAxis_5E8A28);
            av->gun_pitch_target_y = (float)(math_Asin_568020(xc) * 57.295776f);
        }
    }
    /* Slew at 21 deg/s; 21*dt and the add/sub round once (x87). */
    if ( av->gun_pitch_current >= av->gun_pitch_target_y )
    {
        av->gun_pitch_current = (float)((double)av->gun_pitch_current - 21.0 * (double)dt);
        if ( AWING_X87_LT_OR_UNORD(av->gun_pitch_current, av->gun_pitch_target_y) )
            av->gun_pitch_current = av->gun_pitch_target_y;
    }
    else
    {
        av->gun_pitch_current = (float)(21.0 * (double)dt + (double)av->gun_pitch_current);
        if ( av->gun_pitch_current > av->gun_pitch_target_y )
            av->gun_pitch_current = av->gun_pitch_target_y;
    }
    awing_ComposeGunNodeTransform_40D047(av->gun_l_part, av->gun_l_node, av->gun_pitch_current);
    awing_ComposeGunNodeTransform_40D047(av->gun_r_part, av->gun_r_node, av->gun_pitch_current);
    trails_TickFrame_41EF0D(0, dt);
}

void __cdecl awing_ComposeGunNodeTransform_40D047(struct object_part *part, struct hob_node *node, float degrees)
{
    float v3;
    float dx;
    float dy;
    float dya;
    float dz;
    float dza;
    math_matrix4x3 *m;

    m = &part->matrix;
    math_SetIdentity_568550(&part->matrix);
    if ( (node->flags & 1) != 0 )
    {
        dz = -node->translate.z;
        dy = -node->translate.y;
        v3 = -node->translate.x;
        math_TranslateMatrix_568580(m, v3, dy, dz);
    }
    if ( (node->flags & 2) != 0 )
        math_ScaleMatrix_5685F0(m, node->scale.x, node->scale.y, node->scale.z);
    if ( (node->flags & 4) != 0 )
        math_RotateMatrixByQuat_5690D0(m, &node->quat);
    math_RotateMatrixX_5686B0(m, degrees);
    if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
    {
        dza = node->altTranslate.z + node->translate.z;
        dya = node->altTranslate.y + node->translate.y;
        dx = node->altTranslate.x + node->translate.x;
        math_TranslateMatrix_568580(m, dx, dya, dza);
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

int __cdecl awing_HandleMessage_40D1A7(struct message_object *obj, enum message_event_type eventType, void *data)
{
    const float *initArgs;                       /* MSG_EVENT_INIT: float[8], [0] = viewport index */
    struct damage_event *collisionEvent;         /* MSG_EVENT_HIT */
    void **renderCtx;                            /* MSG_EVENT_RENDER: [0] camera, [2] shadow chain head */
    struct craft_engine_sound_initData initData; /* BYREF */
    struct craft_state *cv;
    struct awing_vars *av;
    int16_t stateBits;

    av = obj->vars;
    if ( (eventType & 0xFFFF) != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType & 0xFFFF )
    {
        case MSG_EVENT_INIT:
            /* Payload built by gameLoop_SpawnPlayerCraft_46B8EE; ftol truncates. */
            initArgs = (const float *)data;
            av = gsys_Malloc_5846F0(0x4Cu, 0);
            obj->vars = av;
            if ( !av )
                _assert(AV_NEQ_NULL_5E8C80, AWING_C_5E8C54, 740);
            cv = &world_CraftSlots_704D40[(int32_t)initArgs[0]].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(AWING_5E8C8C);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5E8CC0, AWING_C_5E8C94, 749);
            cv->msgObjectId = obj->Id;
            obj->target = cv->inst;
            obj->positionPtr = &cv->pose.position;
            /* fcomp + test ah,1: a NaN viewport index takes the "no viewport" path. */
            if ( AWING_X87_LT_OR_UNORD(initArgs[0], 0.0f) )
            {
                stateBits = 0;
            }
            else
            {
                world_CraftSlots_704D40[(int32_t)initArgs[0]].playerCraftMsgId = obj->Id;
                cv->worldSlot = (int32_t)initArgs[0];
                stateBits = 1;
            }
            craft_PlaceAtSpawnPoint_40E765(cv, 0);
            awing_BeginSession_40BBC0(av, (int32_t)initArgs[0], (uint16_t)stateBits);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &awing_TrailDescriptor_5E89F8);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], obj);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], obj);
            cv->shadow = shadows_AllocState_48785B(0.125f, 0.125f, 0);
            initData.msgTargetId = obj->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &obj->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            /* av itself is freed by the message layer. */
            cv = &world_CraftSlots_704D40[av->cv_slot].cv;
            craft_EndPlayerSession_40E450(cv);
            pcCifr_LoadEffectSet_4DE0E0(-1);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            break;
        case MSG_EVENT_TICK:
            awing_TickFlight_40BFD1(av, *(float *)data);
            awing_TickSecondary_40CAF1(av, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            renderCtx = (void **)data;
            cv = &world_CraftSlots_704D40[av->cv_slot].cv;
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                /* Camera subtype 3 (cockpit view) hides the hull and its shadow. */
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
                {
                    object_QueueIfVisible_4715B2(renderCtx[0], &cv->inst->header, &cv->pose.position, 1.0f);
                    if ( (cv->stateFlags & 0x80) == 0 )
                        shadows_TickAndProject_487B58(renderCtx[2], renderCtx[0], &cv->pose, cv->shadow);
                }
                weapons2_RenderSecondaryWeaponHud_422AC6(0, data, &cv->pose);
            }
            break;
        case MSG_EVENT_HIT:
            collisionEvent = (struct damage_event *)data;
            cv = &world_CraftSlots_704D40[av->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, collisionEvent);
            if ( collisionEvent->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(collisionEvent->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[av->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            cv->stateFlags |= 0x40u;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            /* BeginSession overwrites stateFlags with 0x40: bit 0 (input) is clear after a respawn. */
            awing_BeginSession_40BBC0(av, cv->worldSlot, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
