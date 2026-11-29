/**
 * @file xwing.c
 * @brief xwing.lib translation unit -- the T-65 X-wing flyable-craft driver:
 *        session setup, per-tick flight driver (throttle band + S-foils state
 *        machine + wing dihedral interpolation + primary trail FX), single-muzzle
 *        laser fire with auto-aim, per-tick weapon driver, and the message-object
 *        dispatcher.
 *
 * Faithful 1:1 port of xwing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 *
 * Floating-point compares follow the x87 branch of the original exactly,
 * including the NaN case: `fcomp` + `test ah,41h` / `test ah,1` /
 * `test ah,40h` take the "unordered" path together with <=, < or ==
 * respectively, so those compares are written in the negated form
 * (`!(a > b)`, `!(a >= b)`, `!(a < b || a > b)`).
 */

#include "internal/xwing_internal.h"

/* decompiler pseudocode LOBYTE lvalue accessor (byte 0 of a value). */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))

void __cdecl xwing_BeginSession_42445A(struct xwing_vars *xv, int cv_slot, uint16_t stateBits)
{
    struct craft_state *cv;  /* [ebp-4h] */

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = stateBits;
    xv->cv_slot = cv_slot;
    cv->craftType = 0;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 150);
    cv->maxHealth = cv->health;
    cv->velMag = 2.625f;
    cv->targetSpeed = 2.625f;
    cv->speedAccelStep = 0.0625f;
    cv->speedDecelStep = 0.0625f;
    cv->stickInputScale = 1.6f;
    cv->steerRateScale = 1.75f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -30.0f;
    cv->pitchInputGain = -30.0f;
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
    cv->laser_cooldown_base = 0.1f;
    cv->laser_cooldown_dual_or_quad = 0.5f;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.1f;
    controller_SetEventAxisValue_46855C(xv->cv_slot, KEYFN_THRUST, 0);
    xv->sfoils_closed_frac = 0.0f;
    xv->sfoils_closed_latched = 0;
    xwing_SFoilsClosedLatched_6461A8[xv->cv_slot] = xv->sfoils_closed_latched;
    xwing_SFoilsClosedFraction_6461B8[xv->cv_slot] = xv->sfoils_closed_frac;
    xv->throttle_gain_cache = 1.0f;
    xv->wing_a_part = object_FindPartByName_471C50(&cv->inst->header, WNGROT_A_5EA640, 0);
    if ( !xv->wing_a_part )
        _assert(XV_WING_A_NEQ_NULL_5EA678, XWING_C_5EA64C, 175);
    xv->wing_b_part = object_FindPartByName_471C50(&cv->inst->header, WNGROT_B_5EA68C, 0);
    if ( !xv->wing_b_part )
        _assert(XV_WING_B_NEQ_NULL_5EA6C4, XWING_C_5EA698, 177);
    math_BuildRotationFromHpr_477D7B(&xv->wing_a_part->matrix, 0.0f, 0.0f, -10.0f);
    math_BuildRotationFromHpr_477D7B(&xv->wing_b_part->matrix, 0.0f, 0.0f, 10.0f);
    xv->secondary_alt_toggle = 0;
    xv->target_msg_id = (uint16_t)-1;
    xv->primary_fire_latched = 0;
    craft_ConfigureFlightModel_419F00(2.25f, 2.625f, 3.75f, 0.375f, 0.1875f, 0.1875f, cv);
}

void __cdecl xwing_TickFlight_4247E1(struct xwing_vars *xv, float dt)
{
    char boostActive;              /* al */
    float throttleAxis;            /* st7 */
    double wingRollDegReg;         /* st7 */
    float wingRollDegNeg;          /* [ebp-30h] (pushed arg) */
    float speedDecelStep;          /* [ebp-20h] */
    float speedAccelStep;          /* [ebp-18h] */
    float throttle;                /* [ebp-14h] BYREF */
    struct craft_state *cv;        /* [ebp-10h] */
    float wingRollDeg;             /* [ebp-Ch] */
    float throttleAccum;           /* [ebp-8h] BYREF; reused as the camera defaultDist */
    float accelScale;              /* [ebp-4h] */

    wingRollDeg = 0.0f;
    (void)wingRollDeg;
    cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        throttleAccum = 0.28125f;
        if ( !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_THRUST)
          && !xv->sfoils_closed_latched )
        {
            /* fld + ftol: truncation of the float flag. */
            boostActive = (char)(int32_t)(xwing_DeferredBoostFlag_6461C8);
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, boostActive, dt);
            xwing_DeferredBoostFlag_6461C8 = 0.0f;
        }
        if ( controller_IsEventActive_46833E(xv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle - 0.1875f;
            throttleAccum = throttleAccum - 0.375f;
        }
        if ( !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_ROLL) || (loadsave_Flags_70423C[xv->cv_slot] & 1) != 0 )
        {
            cv->bankLimitDeg = 60.0f;
        }
        else
        {
            cv->bankLimitDeg = 85.0f;
            throttle = throttle - 0.1875f;
            throttleAccum = throttleAccum - 0.375f;
        }
        /* 0x42493D test ah,41h: assign only when strictly greater. */
        if ( 2.25f * xv->throttle_gain_cache > throttle )
            throttle = 2.25f * xv->throttle_gain_cache;
        throttleAxis = controller_GetEventAxisValue_46841C(xv->cv_slot, KEYFN_THRUST);
        /* x87: the binary keeps the whole sum at register precision and rounds
         * once at the store; the divisor/multiplier are the float literals
         * 1.0f / 0.1875f (exact in double). */
        throttle = (float)((double)throttleAxis / 1.0 * 0.1875 + (double)throttle);
        /* Second read: the binary divides it by 1.0f and clamps it to <= 1.0f
         * into a local that is never read. */
        controller_GetEventAxisValue_46841C(xv->cv_slot, KEYFN_THRUST);
        if ( (craft_ClassifyThrottleAxis_41A148() > 0 && !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_BRAKES)
           || controller_IsEventActive_46833E(xv->cv_slot, KEYFN_THRUST))
          && xwing_AreSFoilsNotClosed_424410((uint8_t)xv->cv_slot) )
        {
            if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_OFF )
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.0f);
        }
        else if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_PRIMARY_A )
        {
            /* 0x424A33 test ah,40h: equal or unordered. */
            float fxTimer = trails_GetTrailFxTimer_41EEF7(0);
            if ( !(fxTimer < 0.0f || fxTimer > 0.0f) )
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.5f);
        }
        /* 0x424AB0 / 0x424AD2 test ah,1: less-than or unordered. */
        if ( !controller_IsAxisEngaged_46888A(0, 2)
          && !controller_IsAxisEngaged_46888A(1, 2)
          && !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(xv->cv_slot, KEYFN_THRUST)
          && !(cv->velMag >= 2.625f) )
        {
            throttle = throttle + 0.1875f;
            if ( !(2.625f * xv->throttle_gain_cache >= throttle) )
                throttle = 2.625f * xv->throttle_gain_cache;
        }
        /* 0x424AF4 test ah,40h jnz skip: assign only when ordered and != 0. */
        if ( xv->sfoils_closed_frac < 0.0f || xv->sfoils_closed_frac > 0.0f )
            throttle = 3.75f * xv->throttle_gain_cache;
        /* 0x424B19 test ah,1: less-than or unordered. */
        if ( !(3.75f * xv->throttle_gain_cache >= throttle) )
            throttle = 3.75f * xv->throttle_gain_cache;
        /* 0x424B38 test ah,1: less-than or unordered. */
        if ( !(throttleAccum >= 0.0f) )
            throttleAccum = 0.0f;
        /* 0x424B5B test ah,41h jz skip: less-or-equal or unordered. */
        if ( !(3.75f * xv->throttle_gain_cache > cv->velMag) )
            throttleAccum = 0.0f;
        craft_TickThrottleFfAndPitch_41A183(
            throttle,
            cv->velMag,
            xv->throttle_gain_cache,
            xv->sfoils_closed_latched == 0,
            xv->sfoils_closed_frac > 0.0f);
        cv->targetSpeed = throttle;
        /* 0x424BE1 / 0x424C3C test ah,41h jnz: less-or-equal or unordered snaps. */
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
        if ( xv->sfoils_closed_latched )
        {
            /* Fully closed (0x424DB1 test ah,40h: equal or unordered). */
            if ( !(xv->sfoils_closed_frac < 1.0f || xv->sfoils_closed_frac > 1.0f) )
            {
                if ( controller_IsEventActive_46833E(xv->cv_slot, KEYFN_SPECIAL)
                  || controller_IsEventActive_46833E(xv->cv_slot, KEYFN_BRAKES) )
                {
                    if ( viewport_States_705000[xv->cv_slot].activeCamera->subtype == 3 )
                        snd_KeyOnPageLocked_58EE59(55, 120, 0x40u);
                    else
                        snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.0f, 0, 31, 0x5Au, 0);
                    xv->sfoils_closed_frac = xv->sfoils_closed_frac - dt;
                    pcCifr_PlayEffect_4DE1DD(4u, -1, -1, -1, 2);
                }
            }
            else
            {
                /* Opening (0x424E71 test ah,1: less-than or unordered snaps). */
                xv->sfoils_closed_frac = xv->sfoils_closed_frac - dt;
                if ( !(xv->sfoils_closed_frac >= 0.0f) )
                {
                    xv->sfoils_closed_frac = 0.0f;
                    xv->sfoils_closed_latched = 0;
                    cv->stickInputScale = 1.6f;
                    xwing_DeferredBoostFlag_6461C8 = 1.0f;
                }
            }
        }
        /* Fully open (0x424C91 test ah,40h: equal or unordered). */
        else if ( !(xv->sfoils_closed_frac < 0.0f || xv->sfoils_closed_frac > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(xv->cv_slot, KEYFN_SPECIAL) )
            {
                if ( viewport_States_705000[xv->cv_slot].activeCamera->subtype == 3 )
                    snd_KeyOnPageLocked_58EE59(77, 120, 0x40u);
                else
                    snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.0f, 0, 32, 0x5Au, 0);
                xv->sfoils_closed_frac = xv->sfoils_closed_frac + dt;
                snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.40000001f, 0, 37, 0x7Au, 0);
                pcCifr_PlayEffect_4DE1DD(3u, -1, -1, -1, 2);
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_B, 1.5f);
            }
        }
        else
        {
            /* Closing (0x424D78 test ah,41h: strictly greater latches). */
            xv->sfoils_closed_frac = xv->sfoils_closed_frac + dt;
            if ( xv->sfoils_closed_frac > 1.0f )
            {
                xv->sfoils_closed_frac = 1.0f;
                xv->sfoils_closed_latched = 1;
                cv->stickInputScale = 1.2800001f;  /* 0x3FA3D70B */
            }
        }
        xv->throttle_gain_cache = xv->sfoils_closed_frac * 0.5f + 1.0f;
        /* fst var_C stores the rounded roll; fchs negates the register value. */
        wingRollDegReg = (1.0f - xv->sfoils_closed_frac) * 10.0f;
        wingRollDeg = (float)wingRollDegReg;
        wingRollDegNeg = -(float)wingRollDegReg;
        math_BuildRotationFromHpr_477D7B(&xv->wing_a_part->matrix, 0.0f, 0.0f, wingRollDegNeg);
        math_BuildRotationFromHpr_477D7B(&xv->wing_b_part->matrix, 0.0f, 0.0f, wingRollDeg);
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    /* Dead store in the binary: overwritten with throttle_gain_cache below. */
    accelScale = (cv->velMag - 2.25f * xv->throttle_gain_cache) / (1.5f * xv->throttle_gain_cache) + 1.0f;
    accelScale = xv->throttle_gain_cache;
    throttleAccum = 0.28125f;
    camera_TickFollowInterpForAnchor_46127B(
        xv->cv_slot,
        throttleAccum,
        0.28125f,
        &world_CraftSlots_704D40[xv->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
}

void __cdecl xwing_FireSingleLaser_424F84(struct xwing_vars *xv, char muzzleIdx, math_vec3 *outPos)
{
    float axisDot;                  /* [ebp-68h] (pushed arg) */
    float scaledAngleDeg;           /* [ebp-68h] (pushed arg) */
    struct craft_state *cv;         /* [ebp-60h] */
    float aimAngleDeg;              /* [ebp-5Ch] */
    math_vec3 src;                  /* [ebp-58h] BYREF */
    math_pose muzzleXform;          /* [ebp-4Ch] BYREF */
    math_vec3 axis;                 /* [ebp-1Ch] BYREF */
    math_quat q;                    /* [ebp-10h] BYREF */

    cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
    if ( (muzzleIdx & 2) != 0 )
        object_GetAnchorTransform_471F3F(cv->inst, aB_0, muzzleIdx & 1, &muzzleXform.position, 0, 0);
    else
        object_GetAnchorTransform_471F3F(cv->inst, aA_1, muzzleIdx & 1, &muzzleXform.position, 0, 0);
    if ( viewport_States_705000[xv->cv_slot].activeCamera->subtype == 3 )
        craft_OffsetPositionInCraftFrame_40E38B(&muzzleXform.position, &xwing_MuzzleOffsets_5EA5D0[(uint8_t)muzzleIdx], cv);
    if ( xv->target_msg_id != 0xFFFF )
    {
        src.x = xv->target_lead_pos.x - muzzleXform.position.x;
        src.y = xv->target_lead_pos.y - muzzleXform.position.y;
        src.z = xv->target_lead_pos.z - muzzleXform.position.z;
        math_Vec3Normalize_568A80(&src);
        axisDot = (float)math_Vec3Dot_568B00(&muzzleXform.axisX, &src);
        aimAngleDeg = (float)(math_Acos_568110(axisDot) * 57.295776f);
        math_Vec3Cross_568B20(&axis, &muzzleXform.axisX, &src);
        if ( viewport_States_705000[xv->cv_slot].activeCamera->subtype == 3 )
            scaledAngleDeg = aimAngleDeg * 0.80000001f;
        else
            scaledAngleDeg = aimAngleDeg * 0.40000001f;
        math_QuatFromAxisAngle_568C50(&q, &axis, scaledAngleDeg);
        src = muzzleXform.axisX;
        math_QuatRotateVector_568D90(&q, &src, &muzzleXform.axisX);
        src = muzzleXform.axisY;
        math_QuatRotateVector_568D90(&q, &src, &muzzleXform.axisY);
    }
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_BASIC,
        cv->msgObjectId,
        &muzzleXform,
        &xwing_LaserSpawnScale_5EA538,
        1,
        12.5f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    if ( outPos )
        *outPos = muzzleXform.position;
}

void __cdecl xwing_TickSecondary_425170(struct xwing_vars *xv, float dt)
{
    uint16_t newTargetId;      /* ax */
    char secondaryPressed;     /* pushed arg */
    uint16_t msgObjectId;      /* pushed arg */
    math_vec3 singleShotPos;   /* [ebp-14h] BYREF */
    struct craft_state *cv;    /* [ebp-8h] */
    uint16_t targetMsgId;      /* [ebp-4h] BYREF */

    cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        xwing_SFoilsClosedLatched_6461A8[xv->cv_slot] = xv->sfoils_closed_latched;
        xwing_SFoilsClosedFraction_6461B8[xv->cv_slot] = xv->sfoils_closed_frac;
        /* 0x4251E2 test ah,41h jnz fire: less-or-equal or unordered. */
        if ( !(cv->laser_cooldown > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(xv->cv_slot, KEYFN_FIRE_MAIN) )
            {
                if ( xv->sfoils_closed_latched == 1 )
                {
                    if ( !xv->primary_fire_latched )
                    {
                        xv->primary_fire_latched = 1;
                        if ( xv->sfoils_closed_frac > 0.94999999f )
                            craft_SaySpeechLineOnce_40E5F2(
                                (game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
                               ? CUE_CAN_T_FIRE_THE_S_FOILS_ARE_CLOSED_308
                               : CUE_NO_LINE_652),
                                SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                    }
                }
                else if ( world_CraftSlots_704D40[xv->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_dual_or_quad;
                    xwing_FireSingleLaser_424F84(xv, (char)cv->primaryWeaponAnchor, 0);
                    xwing_FireSingleLaser_424F84(xv, (char)(cv->primaryWeaponAnchor + 1), 0);
                    cv->primaryWeaponAnchor ^= 2u;
                    snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.2f, 0, 3, 0x5Au, 0x28u);
                }
                else if ( world_CraftSlots_704D40[xv->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_QUAD )
                {
                    /* 0x4252FF fmul qword dbl_5BF8E8: the 1.5 is a double. */
                    cv->laser_cooldown = (float)(cv->laser_cooldown + cv->laser_cooldown_dual_or_quad * 1.5);
                    xwing_FireSingleLaser_424F84(xv, 0, 0);
                    xwing_FireSingleLaser_424F84(xv, 1, 0);
                    xwing_FireSingleLaser_424F84(xv, 2, 0);
                    xwing_FireSingleLaser_424F84(xv, 3, 0);
                    snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.2f, 0, 4, 0x5Au, 0x28u);
                }
                else
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                    xwing_FireSingleLaser_424F84(xv, (char)cv->primaryWeaponAnchor, &singleShotPos);
                    cv->primaryWeaponAnchor = (uint16_t)((cv->primaryWeaponAnchor + 1) & 3);
                    snd_PlayOneShot3D_58A6E3(0, &singleShotPos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
                }
            }
            else
            {
                xv->primary_fire_latched = 0;
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        msgObjectId = cv->msgObjectId;
        secondaryPressed = (char)controller_IsEventActive_46833E(xv->cv_slot, KEYFN_FIRE_SECONDARY);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(
                 0,
                 dt,
                 &cv->pose,
                 cv->inst,
                 secondaryPressed,
                 &targetMsgId,
                 msgObjectId) )
        {
            weapons2_FireSecondaryWeaponProjectile_423BF6(
                0,
                cv->msgObjectId,
                &cv->pose,
                cv->inst,
                cv->secondaryWeaponType,
                xv->secondary_alt_toggle,
                targetMsgId);
            xv->secondary_alt_toggle ^= 1u;
            pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 0);
        }
        if ( controller_IsEventActive_46833E(xv->cv_slot, KEYFN_FIRE_MODE) )
        {
            if ( ++cv->laser_fire_mode >= CRAFT_LASER_FIRE_RESERVED_3 )
                cv->laser_fire_mode = CRAFT_LASER_FIRE_SINGLE;
            cv->primaryWeaponAnchor = 0;
        }
    }
    if ( viewport_States_705000[xv->cv_slot].activeCamera->subtype == 3 )
        newTargetId = craft_AcquireTargetForward_40C8FC(
                        &cv->pose,
                        &xv->target_lead_pos,
                        xv->target_msg_id,
                        16.0f,
                        0.99199998f,
                        12.5f);
    else
        newTargetId = craft_AcquireTargetForward_40C8FC(
                        &cv->pose,
                        &xv->target_lead_pos,
                        xv->target_msg_id,
                        9.0f,
                        0.99199998f,
                        12.5f);
    targetMsgId = newTargetId;
    if ( targetMsgId == 0xFFFF )
        xv->target_msg_id = (uint16_t)-1;
    else
        xv->target_msg_id = targetMsgId;
    trails_TickFrame_41EF0D(0, dt);
}

int __cdecl xwing_HandleMessage_4255C7(struct message_object *message, uint16_t eventType, void *data)
{
    int slotIdx;                /* eax */
    uint16_t respawnFlags;      /* dx */
    struct craft_engine_sound_initData initData; /* [ebp-10h] BYREF */
    struct xwing_vars *xv;      /* [ebp-Ch] */
    struct craft_state *cv;     /* [ebp-8h] */
    uint16_t stateBits;         /* [ebp-4h] */
    struct view_render_context *renderCtx;
    struct damage_event *collisionEvent;

    xv = message->vars;
    if ( eventType != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            /* data: float craft slot (ftol truncation at each read). */
            xv = gsys_Malloc_5846F0(0x28u, 0);
            message->vars = xv;
            if ( !xv )
                _assert(XV_NEQ_NULL_5EA70C, XWING_C_5EA6E0, 668);
            cv = &world_CraftSlots_704D40[(int32_t)(*(float *)data)].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(XWING_5EA718);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5EA74C, XWING_C_5EA720, 677);
            cv->msgObjectId = message->Id;
            message->target = cv->inst;
            message->positionPtr = &cv->pose.position;
            /* 0x4256D9 test ah,1: less-than or unordered. */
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
            xwing_BeginSession_42445A(xv, slotIdx, stateBits);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &xwing_TrailDescriptor_5EA5C8);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            cv->shadow = shadows_AllocState_48785B(0.25f, 0.25f, 2);
            initData.msgTargetId = message->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
            pcCifr_LoadEffectSet_4DE0E0(-1);
            craft_EndPlayerSession_40E450(cv);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            break;
        case MSG_EVENT_TICK:
            /* data: float dt. */
            xwing_TickFlight_4247E1(xv, *(float *)data);
            xwing_TickSecondary_425170(xv, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            renderCtx = (struct view_render_context *)data;
            cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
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
            cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, collisionEvent);
            if ( collisionEvent->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(collisionEvent->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[xv->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            respawnFlags = cv->stateFlags;
            LOBYTE(respawnFlags) = (uint8_t)(respawnFlags | 0x40);
            cv->stateFlags = respawnFlags;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            xwing_BeginSession_42445A(xv, cv->worldSlot, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}

bool __cdecl xwing_AreSFoilsNotClosed_424410(uint8_t craftSlot)
{
    return xwing_SFoilsClosedLatched_6461A8[craftSlot] != 1
        || !(xwing_SFoilsClosedFraction_6461B8[craftSlot] > 0.95f);
}
