/**
 * @file speeder.c
 * @brief speeder.lib translation unit -- the Snowspeeder (T-47 airspeeder)
 *        flyable-craft driver: session setup, per-tick flight + secondary
 *        (tow-cable) driver, wing-flap matrix composition, primary-laser fire
 *        + auto-aim, message dispatcher, owner-death cable-release hook.
 *
 * Faithful 1:1 port of speeder.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 *
 * Float compares follow the x87 flag tests of the original: where the
 * original takes a branch on "less than or unordered" (fcomp + test ah,1) or
 * "less-or-equal or unordered" (test ah,41h), the port writes the negated
 * opposite compare (!(a >= b), !(a > b)) so a NaN operand takes the same
 * branch. Products and differences that the original keeps in an x87
 * register before passing them on as doubles are computed in double here.
 */

#include "internal/speeder_internal.h"

/**
 * @brief Speech cue for the tow-cable lines: @p baseId on the Calamari level,
 *        @p baseId - 228 elsewhere (521/526/524 vs 293/298/296).
 */
#define SPEEDER_CABLE_CUE(baseId) \
    (game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? (baseId) - 228 : (baseId))

void __cdecl speeder_BeginSession_41A4B0(struct speeder_vars *sv, int cv_slot, uint16_t stateBits)
{
    float boostDecayStep;
    float riseStep;
    float minThrottle;
    float neutralThrottle;
    float maxThrottle;
    float boostDecayBandMax;
    float riseBandMax;
    float decelBandMax;
    float accelBandMax;
    float targetSpeedInit;
    float velMagInit;
    struct craft_state *cv;

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = stateBits;
    sv->cv_slot = cv_slot;
    cv->craftType = 4;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 150);
    cv->maxHealth = cv->health;
    if ( sv->linked_flag )
        velMagInit = 1.3125f;
    else
        velMagInit = 2.625f;
    cv->velMag = velMagInit;
    if ( sv->linked_flag )
        targetSpeedInit = 1.3125f;
    else
        targetSpeedInit = 2.625f;
    cv->targetSpeed = targetSpeedInit;
    if ( sv->linked_flag )
        accelBandMax = 1.78125f;
    else
        accelBandMax = 3.5625f;
    /* fld / fdiv 10.0f / fdiv 3.0f / fstp: both divisions at register precision. */
    cv->speedAccelStep = (float)((double)accelBandMax / 10.0 / 3.0);
    if ( sv->linked_flag )
        decelBandMax = 1.78125f;
    else
        decelBandMax = 3.5625f;
    cv->speedDecelStep = (float)((double)decelBandMax / 10.0 / 3.0);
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
    cv->laser_cooldown_base = 0.13699999f;
    cv->laser_cooldown_dual_or_quad = 0.0f;
    cv->field_174 = 0.0f;
    loadsave_Flags_70423C[cv_slot] &= ~0x2000000;
    sv->brakeAccumL = 0.0f;
    sv->brakeAccumR = 0.0f;
    sv->flap_a_part = object_FindPartByName_471C50(&cv->inst->header, BOTRNS_L_5E9BF8, &sv->flap_a_node);
    if ( !sv->flap_a_part )
        _assert(SV_FLAP_A_NEQ_NULL_5E9C34, SPEEDER_C_5E9C04, 147);
    sv->flap_b_part = object_FindPartByName_471C50(&cv->inst->header, BOTRNS_R_5E9C48, &sv->flap_b_node);
    if ( !sv->flap_b_part )
        _assert(SV_FLAP_B_NEQ_NULL_5E9C84, SPEEDER_C_5E9C54, 149);
    sv->flap_c_part = object_FindPartByName_471C50(&cv->inst->header, UPTRNS_L_5E9C98, &sv->flap_c_node);
    if ( !sv->flap_c_part )
        _assert(SV_FLAP_C_NEQ_NULL_5E9CD4, SPEEDER_C_5E9CA4, 151);
    sv->flap_d_part = object_FindPartByName_471C50(&cv->inst->header, UPTRNS_R_5E9CE8, &sv->flap_d_node);
    if ( !sv->flap_d_part )
        _assert(SV_FLAP_D_NEQ_NULL_5E9D24, SPEEDER_C_5E9CF4, 153);
    cv->field_194 = 4;
    towCable_ResetState_41D61F();
    sv->fired_flag = 0;
    /* linked_flag cleared here: the reads above use the previous value, the reads below always see 0. */
    sv->linked_flag = 0;
    sv->secondaryFireLatched = 0;
    sv->cableShotsLeft = 0xFF;
    camera_SpectacleCamPending_64AEA8 = 0;
    sv->target_msg_id = 0xFFFF;
    if ( sv->linked_flag )
        riseBandMax = 1.78125f;
    else
        riseBandMax = 3.5625f;
    if ( sv->linked_flag )
        boostDecayBandMax = 1.78125f;
    else
        boostDecayBandMax = 3.5625f;
    if ( sv->linked_flag )
        maxThrottle = 1.78125f;
    else
        maxThrottle = 3.5625f;
    if ( sv->linked_flag )
        neutralThrottle = 1.3125f;
    else
        neutralThrottle = 2.625f;
    if ( sv->linked_flag )
        minThrottle = 0.9375f;
    else
        minThrottle = 1.875f;
    riseStep = riseBandMax / 10.0f;
    boostDecayStep = boostDecayBandMax / 10.0f;
    craft_ConfigureFlightModel_419F00(minThrottle, neutralThrottle, maxThrottle, 0.09375f, boostDecayStep, riseStep, cv);
}

void __cdecl speeder_TickFlight_41A9C4(struct speeder_vars *sv, float dt)
{
    uint8_t sideDotDown;
    int    slotReg;
    double stickYReg;
    double upperFlapFracReg;
    float flapADeg;
    float flapBDeg;
    float flapCDeg;
    float flapDDeg;
    float v10;
    float v11;
    float v12;
    float v13;
    float v14;
    float v15;
    float v16;
    float v17;
    float v18;
    float v19;
    float v20;
    float v21;
    float v22;
    float v23;
    float v24;
    float v25;
    float v26;
    float v27;
    float speedDecelStep;
    float speedAccelStep;
    float throttle;
    struct craft_state *cv;
    math_vec3 sideAxis;
    math_vec3 downVec;
    float throttleAccum;
    float stickY;
    int   yawGainMul;
    float accelScale;

    sideDotDown = 0;
    yawGainMul = 1;
    cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
    throttleAccum = 0.046875f;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        sideAxis.x = world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[0];
        sideAxis.y = world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[3];
        sideAxis.z = world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[6];
        downVec.x = 0.0f;
        downVec.y = -1.0f;
        downVec.z = 0.0f;
        if ( math_Vec3Dot_568B00(&sideAxis, &downVec) > 0.0 )
            sideDotDown = 1;
        cv->yawInputGain = 35.0f;
        if ( craft_ClassifyThrottleAxis_41A148() > 0
          && (!controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE)
           || !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE))
          && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_THRUST) )
        {
            if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE)
              || controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE) )
            {
                if ( (game_CheatFlags_704248[0] & CHEATF_UNK_29) != 0 )
                    yawGainMul = 2;
            }
            else
            {
                craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
            }
        }
        if ( craft_ClassifyThrottleAxis_41A148() >= 0
          || controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE)
          || controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE)
          || controller_IsEventActive_46833E(sv->cv_slot, KEYFN_BRAKES)
          || controller_IsEventActive_46833E(sv->cv_slot, KEYFN_THRUST) )
        {
            if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_BRAKES) )
            {
                if ( sv->linked_flag )
                    v27 = 0.9375f;
                else
                    v27 = 1.875f;
                throttle = v27;
                throttleAccum = throttleAccum - 0.09375f;
                sv->brakeAccumL = sv->brakeAccumL + dt;
                if ( sv->brakeAccumL > 0.5f )
                    sv->brakeAccumL = 0.5f;
                throttleAccum = throttleAccum - 0.09375f;
                sv->brakeAccumR = sv->brakeAccumR + dt;
                if ( sv->brakeAccumR > 0.5f )
                    sv->brakeAccumR = 0.5f;
            }
            else if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE)
                   || controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE) )
            {
                if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE) )
                {
                    if ( sv->linked_flag )
                        v26 = 0.9375f;
                    else
                        v26 = 1.875f;
                    if ( sv->linked_flag )
                        v25 = 1.3125f;
                    else
                        v25 = 2.625f;
                    if ( sv->linked_flag )
                        v24 = 0.9375f;
                    else
                        v24 = 1.875f;
                    throttle = (v25 - v24) / 3.0f + v26;
                    throttleAccum = throttleAccum - 0.09375f;
                    sv->brakeAccumL = sv->brakeAccumL + dt;
                    if ( sv->brakeAccumL > 0.5f )
                        sv->brakeAccumL = 0.5f;
                    if ( sideDotDown && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE) )
                        cv->yawInputGain = (float)(yawGainMul * 60.0);
                }
                else
                {
                    sv->brakeAccumL = sv->brakeAccumL - dt;
                    if ( !(sv->brakeAccumL >= 0.0f) )
                        sv->brakeAccumL = 0.0f;
                    cv->yawInputGain = 35.0f;
                }
                if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE) )
                {
                    if ( sv->linked_flag )
                        v23 = 0.9375f;
                    else
                        v23 = 1.875f;
                    if ( sv->linked_flag )
                        v22 = 1.3125f;
                    else
                        v22 = 2.625f;
                    if ( sv->linked_flag )
                        v21 = 0.9375f;
                    else
                        v21 = 1.875f;
                    throttle = (v22 - v21) / 3.0f + v23;
                    throttleAccum = throttleAccum - 0.09375f;
                    sv->brakeAccumR = sv->brakeAccumR + dt;
                    if ( sv->brakeAccumR > 0.5f )
                        sv->brakeAccumR = 0.5f;
                    if ( !sideDotDown && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE) )
                        cv->yawInputGain = (float)(yawGainMul * 60.0);
                }
                else
                {
                    sv->brakeAccumR = sv->brakeAccumR - dt;
                    if ( !(sv->brakeAccumR >= 0.0f) )
                        sv->brakeAccumR = 0.0f;
                }
                if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE)
                  && controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE) )
                {
                    if ( sv->linked_flag )
                        v20 = 0.9375f;
                    else
                        v20 = 1.875f;
                    throttle = v20;
                }
            }
            else
            {
                sv->brakeAccumL = sv->brakeAccumL - dt;
                if ( !(sv->brakeAccumL >= 0.0f) )
                    sv->brakeAccumL = 0.0f;
                cv->yawInputGain = 35.0f;
                sv->brakeAccumR = sv->brakeAccumR - dt;
                if ( !(sv->brakeAccumR >= 0.0f) )
                    sv->brakeAccumR = 0.0f;
            }
        }
        else
        {
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
            sv->brakeAccumL = sv->brakeAccumL + dt;
            if ( sv->brakeAccumL > 0.5f )
                sv->brakeAccumL = 0.5f;
            sv->brakeAccumR = sv->brakeAccumR + dt;
            if ( sv->brakeAccumR > 0.5f )
                sv->brakeAccumR = 0.5f;
        }
        flapADeg = sv->brakeAccumL / 0.5f * -90.0f;
        speeder_ComposeFlapMatrix_41B57B(&sv->flap_a_part->matrix, sv->flap_a_node, flapADeg);
        flapBDeg = sv->brakeAccumR / 0.5f * -90.0f;
        speeder_ComposeFlapMatrix_41B57B(&sv->flap_b_part->matrix, sv->flap_b_node, flapBDeg);
        if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_CAMERA_ROTATE) )
        {
            speeder_ComposeFlapMatrix_41B57B(&sv->flap_c_part->matrix, sv->flap_c_node, 0.0f);
            speeder_ComposeFlapMatrix_41B57B(&sv->flap_d_part->matrix, sv->flap_d_node, 0.0f);
        }
        else
        {
            slotReg = sv->cv_slot;
            stickYReg = controller_DeviceSmoothedAxes_706920[slotReg][1];
            stickY = controller_DeviceSmoothedAxes_706920[slotReg][1];
            if ( stickYReg >= 0.0 )
            {
                stickY = (float)(1.0 - cos((double)stickY * (double)speeder_HalfPi_5BF70C));
                speeder_ComposeFlapMatrix_41B57B(&sv->flap_c_part->matrix, sv->flap_c_node, 0.0f);
                flapDDeg = stickY * 45.0f;
                speeder_ComposeFlapMatrix_41B57B(&sv->flap_d_part->matrix, sv->flap_d_node, flapDDeg);
            }
            else
            {
                /* fst keeps the unrounded value in st0 for the * 45. */
                upperFlapFracReg = 1.0 - cos(-(double)stickY * (double)speeder_HalfPi_5BF70C);
                stickY = (float)upperFlapFracReg;
                flapCDeg = (float)(upperFlapFracReg * 45.0f);
                speeder_ComposeFlapMatrix_41B57B(&sv->flap_c_part->matrix, sv->flap_c_node, flapCDeg);
                speeder_ComposeFlapMatrix_41B57B(&sv->flap_d_part->matrix, sv->flap_d_node, 0.0f);
            }
        }
        if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_THRUST) )
        {
            if ( sv->linked_flag )
                v19 = 1.78125f;
            else
                v19 = 3.5625f;
            throttle = v19;
            throttleAccum = throttleAccum + 0.1875f;
        }
        if ( craft_ClassifyThrottleAxis_41A148() > -1
          && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_RIGHT_BRAKE)
          && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_LEFT_BRAKE)
          && !controller_IsEventActive_46833E(sv->cv_slot, KEYFN_THRUST) )
        {
            v18 = sv->linked_flag ? 1.3125f : 2.625f;
            if ( !(cv->velMag >= v18) )
            {
                if ( sv->linked_flag )
                    v17 = 1.3125f;
                else
                    v17 = 2.625f;
                throttle = v17;
            }
        }
        if ( sv->linked_flag )
            v16 = 0.9375f;
        else
            v16 = 1.875f;
        if ( !(throttle >= v16) )
        {
            if ( sv->linked_flag )
                v15 = 0.9375f;
            else
                v15 = 1.875f;
            throttle = v15;
        }
        if ( sv->linked_flag )
            v14 = 1.78125f;
        else
            v14 = 3.5625f;
        if ( throttle > v14 )
        {
            if ( sv->linked_flag )
                v13 = 1.78125f;
            else
                v13 = 3.5625f;
            throttle = v13;
        }
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, 1.0f, 1, 0);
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
    }
    else
    {
        speeder_ComposeFlapMatrix_41B57B(&sv->flap_a_part->matrix, sv->flap_a_node, 0.0f);
        speeder_ComposeFlapMatrix_41B57B(&sv->flap_b_part->matrix, sv->flap_b_node, 0.0f);
        speeder_ComposeFlapMatrix_41B57B(&sv->flap_c_part->matrix, sv->flap_c_node, 0.0f);
        speeder_ComposeFlapMatrix_41B57B(&sv->flap_d_part->matrix, sv->flap_d_node, 0.0f);
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    /* throttleAccum reset; its brake / thrust edits above are dead. */
    throttleAccum = 0.046875f;
    if ( sv->linked_flag )
        v12 = 0.9375f;
    else
        v12 = 1.875f;
    if ( sv->linked_flag )
        v11 = 1.78125f;
    else
        v11 = 3.5625f;
    if ( sv->linked_flag )
        v10 = 0.9375f;
    else
        v10 = 1.875f;
    if ( (v11 - v10) * 0.25f + v12 >= cv->velMag )
        accelScale = 1.0f;
    else
        accelScale = cv->velMag / 2.0f;
    if ( sv->linked_flag )
        accelScale = 0.75f;
    else
        accelScale = 1.0f;
    camera_TickFollowInterpForAnchor_46127B(
        sv->cv_slot,
        throttleAccum,
        0.046875f,
        &world_CraftSlots_704D40[sv->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
}

void __cdecl speeder_ComposeFlapMatrix_41B57B(math_matrix4x3 *m, struct hob_node *node, float degrees)
{
    float dx;
    float dxa;
    float dy;
    float dya;
    float dz;
    float dza;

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
    math_RotateMatrixX_5686B0(m, degrees);
    if ( (node->flags & 4) != 0 )
        math_RotateMatrixByQuat_5690D0(m, &node->quat);
    if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
    {
        dza = node->altTranslate.z + node->translate.z;
        dya = node->altTranslate.y + node->translate.y;
        dxa = node->altTranslate.x + node->translate.x;
        math_TranslateMatrix_568580(m, dxa, dya, dza);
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

void __cdecl speeder_FirePrimaryLaser_41B6CF(struct speeder_vars *sv, struct craft_state *cv)
{
    math_pose muzzleXform;
    math_matrix4x3 outMatrix;
    math_vec3 firstMuzzlePos;

    if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3 )
    {
        object_GetAnchorTransform_471F3F(cv->inst, aAb, 0, &muzzleXform.position, &outMatrix, 0);
        craft_OffsetPositionInCraftFrame_40E38B(&muzzleXform.position, &speeder_CockpitMuzzleOffsetA_5E9BE0, cv);
        speeder_AimLaserAtTarget_41B90A(sv, &muzzleXform);
        weapons_SpawnProjectile_4C3D33(WPN_TYPE_LASER_BASIC, cv->msgObjectId, &muzzleXform,
                                       &speeder_LaserSpawnScale_5E9BD0, 1, 12.5f, cv->laserPowerScale);
        firstMuzzlePos = muzzleXform.position;
        object_GetAnchorTransform_471F3F(cv->inst, aAb_0, 1, &muzzleXform.position, &outMatrix, 1);
        craft_OffsetPositionInCraftFrame_40E38B(&muzzleXform.position, &speeder_CockpitMuzzleOffsetB_5E9BEC, cv);
        speeder_AimLaserAtTarget_41B90A(sv, &muzzleXform);
    }
    else
    {
        object_GetAnchorTransform_471F3F(cv->inst, aAb_1, 0, &muzzleXform.position, &outMatrix, 0);
        weapons_SpawnProjectile_4C3D33(WPN_TYPE_LASER_BASIC, cv->msgObjectId, &muzzleXform,
                                       &speeder_LaserSpawnScale_5E9BD0, 1, 12.5f, cv->laserPowerScale);
        firstMuzzlePos = muzzleXform.position;
        object_GetAnchorTransform_471F3F(cv->inst, aAb_2, 1, &muzzleXform.position, &outMatrix, 1);
    }
    weapons_SpawnProjectile_4C3D33(WPN_TYPE_LASER_BASIC, cv->msgObjectId, &muzzleXform,
                                   &speeder_LaserSpawnScale_5E9BD0, 1, 12.5f, cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    firstMuzzlePos.x = (muzzleXform.position.x + firstMuzzlePos.x) * 0.5f;
    firstMuzzlePos.y = (muzzleXform.position.y + firstMuzzlePos.y) * 0.5f;
    firstMuzzlePos.z = (muzzleXform.position.z + firstMuzzlePos.z) * 0.5f;
    snd_PlayOneShot3D_58A6E3(0, &firstMuzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
}

void __cdecl speeder_AimLaserAtTarget_41B90A(struct speeder_vars *sv, math_pose *xform)
{
    float cosAngle;
    float aimDeg;
    float angleDeg;
    math_vec3 dir;
    math_vec3 axis;
    math_quat q;

    if ( sv->target_msg_id != 0xFFFF )
    {
        dir.x = sv->target_pos.x - xform->position.x;
        dir.y = sv->target_pos.y - xform->position.y;
        dir.z = sv->target_pos.z - xform->position.z;
        math_Vec3Normalize_568A80(&dir);
        cosAngle = (float)math_Vec3Dot_568B00(&xform->axisX, &dir);
        angleDeg = (float)(math_Acos_568110(cosAngle) * (double)speeder_RadToDeg_5BF728);
        math_Vec3Cross_568B20(&axis, &xform->axisX, &dir);
        aimDeg = angleDeg * speeder_LaserAimDamping_5BF72C;
        math_QuatFromAxisAngle_568C50(&q, &axis, aimDeg);
        dir = xform->axisX;
        math_QuatRotateVector_568D90(&q, &dir, &xform->axisX);
        dir = xform->axisY;
        math_QuatRotateVector_568D90(&q, &dir, &xform->axisY);
    }
}

void __cdecl speeder_TickSecondary_41BA07(struct speeder_vars *sv, float dt)
{
    float minDistInOut;
    /* MSG_EVENT_COMMAND payload (speeder_towcable_ping): only tag and, for
     * tag 14, slots[0] (word) / slots[1] are written; the rest stays zero. */
    struct speeder_towcable_ping cablePing = {0};
    struct craft_state *cv;
    math_pose scndXform;
    uint16_t outTargetId;

    cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        if ( !(cv->laser_cooldown > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_FIRE_MAIN) )
            {
                cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                speeder_FirePrimaryLaser_41B6CF(sv, cv);
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        object_GetAnchorTransform_471F3F(cv->inst, SCND_5E9D48, 0, &scndXform.position, 0, 0);
        if ( !sv->fired_flag && !(craft_SpeechCooldown_645F68 > 0.0f) )
        {
            sv->atatTargetLegId = atat_FindClosestLegAnchor_48CE80(
                                    2.5f,
                                    &minDistInOut,
                                    sv->atatLegQuery,
                                    &sv->atatBestAnchorIdx);
            if ( sv->atatTargetLegId == 0xFFFF )
                craft_ClearSpokenFlag_40E6B7(SPEEDER_CABLE_CUE(521));
            else
                craft_SaySpeechLineOnce_40E5F2(SPEEDER_CABLE_CUE(521), SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
        }
        if ( controller_IsEventActive_46833E(sv->cv_slot, KEYFN_FIRE_SECONDARY) )
        {
            if ( !sv->secondaryFireLatched )
            {
                sv->secondaryFireLatched = 1;
                if ( sv->fired_flag || !(uint8_t)towCable_IsIdleOrReleased_41E33C() )
                {
                    if ( sv->fired_flag )
                        goto release_cable;
                }
                else
                {
                    if ( sv->cableShotsLeft )
                    {
                        sv->atatTargetLegId = atat_FindClosestLegAnchor_48CE80(
                                                2.5f,
                                                &minDistInOut,
                                                sv->atatLegQuery,
                                                &sv->atatBestAnchorIdx);
                        if ( sv->atatTargetLegId == 0xFFFF )
                        {
                            sv->linked_flag = 0;
                        }
                        else if ( fabs((double)sv->atatLegQuery->anchors[0].y - (double)cv->pose.position.y) > 1.5 )
                        {
                            sv->linked_flag = 0;
                        }
                        else
                        {
                            towCable_FireCable_41D634(&scndXform, 0, sv->cableWrapState);
                            sv->fired_flag = 1;
                            sv->linked_flag = 1;
                            sv->lapCueSaid = 0;
                            sv->cableTimer = 0.0f;
                            sv->cableLapCount = 0;
                            sv->lockedFiringPos = cv->pose.position;
                            /* velocity argument = atatLegQuery[0].anchors[3] */
                            snd_PlayOneShot3D_58A6E3(
                                0,
                                sv->atatLegQuery->anchors,
                                &sv->atatLegQuery->anchors[3],
                                20.0f,
                                0.2f,
                                0,
                                106,
                                0x78u,
                                0x3Cu);
                            pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 2);
                            camera_SetupForMessageTarget_463AA8(cv->worldSlot, sv->atatTargetLegId);
                            cablePing.tag = 12;
                            message_PingTarget_46D80A(sv->atatTargetLegId, MSG_EVENT_COMMAND, &cablePing);
                            if ( sv->cableShotsLeft != 0xFF )
                                --sv->cableShotsLeft;
                        }
                    }
                    snd_KeyOnPageLocked_58EE59(103, 90, 0xFFu);
                }
            }
        }
        else
        {
            sv->secondaryFireLatched = 0;
        }
        while ( 1 )
        {
            if ( sv->fired_flag )
                camera_UpdateTargetCamLead_4638EB(cv->worldSlot, dt);
            towCable_TickFrame_41D6C0(&scndXform.position, sv->atatLegQuery, dt);
            if ( !sv->linked_flag )
                break;
            if ( (uint8_t)towCable_TrackLegWrap_41E377(
                     &cv->pose.position,
                     sv->cableWrapState,
                     sv->atatLegQuery,
                     3.2f,
                     &sv->cableLapCount)
              && !(fabs((double)sv->lockedFiringPos.y - (double)cv->pose.position.y) > (double)2.6f) )
            {
                if ( sv->cableLapCount >= 3u )
                    sv->cableTimer = sv->cableTimer + dt;
                if ( sv->cableLapCount == 2 && !sv->lapCueSaid )
                {
                    sv->lapCueSaid = 1;
                    craft_SaySpeechLine_40E5B0(SPEEDER_CABLE_CUE(526), SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                }
                if ( sv->cableTimer > 0.5f )
                {
                    cablePing.tag = 14;
                    *(uint16_t *)&cablePing.slots[0] = cv->msgObjectId;
                    cablePing.slots[1] = (int32_t)towCable_GetFireSerial_41D6B6();
                    message_PingTarget_46D80A(sv->atatTargetLegId, MSG_EVENT_COMMAND, &cablePing);
                    towCable_MarkCaught_41E2EE();
                    sv->fired_flag = 0;
                    sv->linked_flag = 0;
                    if ( (rand() & 7) != 0 )
                        craft_SaySpeechLine_40E5B0(SPEEDER_CABLE_CUE(524), SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                    else
                        craft_SaySpeechLine_40E5B0(SPEEDER_CABLE_CUE(524), SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                    pcCifr_PlayEffect_4DE1DD(0xAu, -1, -1, -1, 2);
                    camera_TriggerCableCam_463A47(cv->worldSlot);
                    l3d_VisibilityFlags_704D24 &= ~0x100u;
                }
                break;
            }
release_cable:
            if ( sv->linked_flag )
            {
                cablePing.tag = 13;
                message_PingTarget_46D80A(sv->atatTargetLegId, MSG_EVENT_COMMAND, &cablePing);
                pcCifr_PlayEffect_4DE1DD(0xAu, -1, -1, -1, 2);
            }
            towCable_ReleaseCable_41E2C3();
            sv->fired_flag = 0;
            sv->linked_flag = 0;
            camera_SetActiveByIndex_45DE4D(cv->worldSlot, cv->defaultCamRingIdx, 1);
            l3d_VisibilityFlags_704D24 &= ~0x100u;
        }
    }
    weapons2_TickSecondaryWeaponFire_4218B4(0, dt, &cv->pose, cv->inst, 0, &outTargetId, cv->msgObjectId);
    outTargetId = craft_AcquireTargetForward_40C8FC(
                    &cv->pose,
                    &sv->target_pos,
                    sv->target_msg_id,
                    10.0f,
                    0.98699999f,
                    12.5f);
    if ( outTargetId == 0xFFFF )
        sv->target_msg_id = 0xFFFF;
    else
        sv->target_msg_id = outTargetId;
    trails_TickFrame_41EF0D(0, dt);
}

int __cdecl speeder_HandleMessage_41C0B8(struct message_object *message, uint16_t eventType, void *data)
{
    int slotIdx;
    struct craft_engine_sound_initData initData;
    struct speeder_towcable_ping *ping;
    math_pose scndXform;
    struct speeder_vars *sv;
    struct craft_state *cv;
    uint16_t stateBits;

    sv = message->vars;
    if ( camera_SpectacleCamPending_64AEA8 )
    {
        switch ( eventType )
        {
            case MSG_EVENT_DESTROY:
                cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
                craft_EndPlayerSession_40E450(cv);
                gsys_free_584960(cv->shadow);
                object_DisposeInstance_4710E0(&cv->inst->header);
                weapons2_ShutdownSecondaryWeapons_423B20();
                trails_FreeBuffers_41EE5A(0);
                towCable_Shutdown_41E5F0();
                break;
            case MSG_EVENT_TICK:
                cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
                object_GetAnchorTransform_471F3F(cv->inst, SCND_5E9D50, 0, &scndXform.position, 0, 0);
                towCable_TickFrame_41D6C0(&scndXform.position, sv->atatLegQuery, *(float *)data);
                trails_TickFrame_41EF0D(0, *(float *)data);
                break;
            case MSG_EVENT_RENDER:
                object_ReleasePoolSlot_471C01(&world_CraftSlots_704D40[sv->cv_slot].cv.inst->header);
                towCable_RenderSegments_41E12E((struct view_render_context *)data);
                break;
            case MSG_EVENT_COMMAND:
                ping = (struct speeder_towcable_ping *)data;
                if ( ping->tag == 14 )
                    towCable_OnTargetToppled_41E319((uint32_t)ping->slots[1]);
                break;
            default:
                return 1;
        }
        return 1;
    }
    else if ( eventType == MSG_EVENT_DESTROY || (l3d_VisibilityFlags_704D24 & 4) == 0 )
    {
        switch ( eventType )
        {
            case MSG_EVENT_INIT:
                sv = gsys_Malloc_5846F0(0x120u, 0);
                message->vars = sv;
                speeder_ActiveVars_646190 = sv;
                if ( !sv )
                    _assert(SV_NEQ_NULL_5E9D88, SPEEDER_C_5E9D58, 911);
                cv = &world_CraftSlots_704D40[(int32_t)(*(float *)data)].cv;
                cv->inst = object_LookupAndAllocInstance_4706D7(SNOWSPEEDER_5E9D94);
                if ( !cv->inst )
                    _assert(CV_INST_NEQ_NULL_5E9DD0, SPEEDER_C_5E9DA0, 920);
                cv->msgObjectId = message->Id;
                message->target = cv->inst;
                message->positionPtr = &cv->pose.position;
                if ( !(*(float *)data >= 0.0f) )
                {
                    stateBits = 0;
                }
                else
                {
                    world_CraftSlots_704D40[(int32_t)(*(float *)data)].playerCraftMsgId = message->Id;
                    cv->worldSlot = (int32_t)(*(float *)data);
                    stateBits = 1;
                }
                craft_PlaceAtSpawnPoint_40E765(cv, 0);
                slotIdx = (int32_t)(*(float *)data);
                speeder_BeginSession_41A4B0(sv, slotIdx, stateBits);
                cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
                towCable_InitFleet_41D560();
                trails_BindDescriptor_41E8E7(cv, 0, &speeder_TrailDescriptor_646198);
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
                cv->shadow = shadows_AllocState_48785B(0.125f, 0.125f, 4);
                initData.msgTargetId = message->Id;
                initData.craftType = cv->craftType;
                message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
                message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
                break;
            case MSG_EVENT_DESTROY:
                cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
                pcCifr_LoadEffectSet_4DE0E0(-1);
                craft_EndPlayerSession_40E450(cv);
                gsys_free_584960(cv->shadow);
                object_DisposeInstance_4710E0(&cv->inst->header);
                weapons2_ShutdownSecondaryWeapons_423B20();
                trails_FreeBuffers_41EE5A(0);
                towCable_Shutdown_41E5F0();
                break;
            case MSG_EVENT_TICK:
                speeder_TickFlight_41A9C4(sv, *(float *)data);
                speeder_TickSecondary_41BA07(sv, *(float *)data);
                break;
            case MSG_EVENT_RENDER:
                cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
                object_ReleasePoolSlot_471C01(&cv->inst->header);
                if ( (cv->stateFlags & 0x100) == 0 )
                {
                    if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
                    {
                        object_QueueIfVisible_4715B2(((struct view_render_context *)data)->camera, &cv->inst->header,
                                                     &cv->pose.position, 1.0f);
                        if ( (cv->stateFlags & 0x80) == 0 )
                            shadows_TickAndProject_487B58((struct hal_scene_node **)((struct view_render_context *)data)->shadowList,
                                                          ((struct view_render_context *)data)->camera,
                                                          &cv->pose, cv->shadow);
                    }
                    weapons2_RenderSecondaryWeaponHud_422AC6(0, (struct view_render_context *)data, &cv->pose);
                    towCable_RenderSegments_41E12E((struct view_render_context *)data);
                }
                break;
            case MSG_EVENT_HIT:
                cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
                craft_HandleCollision_413AD6(cv, (struct damage_event *)data);
                if ( ((struct damage_event *)data)->projectileMsgId != 0xFFFF )
                    message_DestroyObject_46E051(((struct damage_event *)data)->projectileMsgId);
                break;
            case MSG_EVENT_COMMAND:
                ping = (struct speeder_towcable_ping *)data;
                if ( ping->tag == 14 )
                    towCable_OnTargetToppled_41E319((uint32_t)ping->slots[1]);
                break;
            case MSG_EVENT_RESPAWN:
                cv = &world_CraftSlots_704D40[sv->cv_slot].cv;
                cv->stateFlags &= ~0x20u;
                cv->stateFlags |= 0x40u;
                cv->phaseTimer = 2.0f;
                craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
                speeder_BeginSession_41A4B0(sv, cv->worldSlot, 0x40u);
                weapons2_SoftResetSecondaryWeapons_421821();
                trails_ResetSlot_41E852(0);
                break;
            default:
                return 1;
        }
        return 1;
    }
    else
    {
        return 1;
    }
}

void speeder_OnOwnerDeath_41C71D(void)
{
    /* Only the tag byte is meaningful; the rest of the payload stays zero. */
    struct speeder_towcable_ping cablePing = {0};

    if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4 && speeder_ActiveVars_646190->fired_flag )
    {
        if ( speeder_ActiveVars_646190->linked_flag )
        {
            cablePing.tag = 13;
            message_PingTarget_46D80A(speeder_ActiveVars_646190->atatTargetLegId, MSG_EVENT_COMMAND, &cablePing);
        }
    }
}
