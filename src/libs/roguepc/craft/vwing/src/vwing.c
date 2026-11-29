/**
 * @file vwing.c
 * @brief vwing.lib translation unit -- the V-wing player-flyable craft:
 *        session setup, per-tick flight driver (throttle band, booster burst,
 *        trail FX, aileron flaps), flap-part matrix composition, primary laser
 *        fire (single / rapid-fire mode with a heat meter) plus secondary
 *        weapon, laser cooling, and the message dispatcher.
 *
 * Faithful 1:1 port of vwing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/vwing_internal.h"

void __cdecl vwing_BeginSession_41F990(struct vwing_vars *vars, int cv_slot, uint16_t stateBits)
{
    struct craft_state *cv; /* [esp+4h] [ebp-4h] */

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = stateBits;
    vars->cv_slot = cv_slot;
    cv->craftType = 3;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 150);
    cv->maxHealth = cv->health;
    cv->velMag = 3.0f;
    cv->targetSpeed = 3.0f;
    cv->speedAccelStep = 0.15000001f;
    cv->speedDecelStep = 0.33333334f;
    cv->stickInputScale = 1.6f;
    cv->steerRateScale = 1.5f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 20.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -40.0f;
    cv->pitchInputGain = -45.0f;
    cv->yawInputGain = 50.0f;
    cv->bankLimitDeg = 45.0f;
    cv->pitchLimitDeg = 75.0f;
    cv->autoLevelPitchRate = 0.75f;
    cv->autoLevelRollRate = 1.75f;
    cv->hitRollKick = 20.0f;
    cv->rollDecay = 10.0f;
    cv->field_144 = 60.0f;
    cv->hitPitchKick = 10.0f;
    cv->pitchDecay = 5.0f;
    cv->field_154 = 50.0f;
    cv->field_11C = 0.0f;
    cv->stickXDeadzone = 0.25f;
    cv->stickYDeadzone = 0.25f;
    cv->angAccumEuler.x = 0.0f;
    cv->angAccumEuler.y = 0.0f;
    cv->angAccumEuler.z = 0.0f;
    cv->primaryWeaponAnchor = 0;
    cv->laser_cooldown = 0.0f;
    cv->laser_cooldown_base = 0.2f;
    cv->laser_cooldown_dual_or_quad = 0.050000001f;
    vars->laser_heat = 0.0f;
    vars->laser_overheated = 0;
    vars->trigger_latched = 0;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.2f;
    cv->boostTimer = 0.0f;
    vars->flap_l_part = object_FindPartByName_471C50(&cv->inst->header, F_TRNS_L_5EA228, &vars->flap_l_node);
    if ( !vars->flap_l_part )
        _assert(VV_FLAP_L_TN_NEQ_NULL_5EA260, VWING_C_5EA234, 147);
    vars->flap_r_part = object_FindPartByName_471C50(&cv->inst->header, F_TRNS_R_5EA278, &vars->flap_r_node);
    if ( !vars->flap_r_part )
        _assert(VV_FLAP_R_TN_NEQ_NULL_5EA2B0, VWING_C_5EA284, 149);
    vars->target_msg_id = (uint16_t)-1;
    craft_ConfigureFlightModel_419F00(2.25f, 3.0f, 4.5f, 0.375f, 1.0f, 0.44999999f, cv);
}

void __cdecl vwing_TickFlight_41FCAE(struct vwing_vars *vars, float dt)
{
    char v2;   /* al */
    double v3; /* st7 */
    int v4;    /* eax */
    int v5;    /* eax */
    float flapLDeg; /* [esp+0h] [ebp-68h] */
    float flapRDeg; /* [esp+0h] [ebp-68h] */
    float speedDecelStep; /* [esp+1Ch] [ebp-4Ch] */
    float speedAccelStep; /* [esp+20h] [ebp-48h] */
    float throttle;       /* [esp+24h] [ebp-44h] BYREF */
    struct craft_state *cv; /* [esp+28h] [ebp-40h] */
    math_vec3 a;    /* [esp+2Ch] [ebp-3Ch] BYREF */
    math_vec3 b;    /* [esp+38h] [ebp-30h] BYREF */
    math_vec3 dst;  /* [esp+44h] [ebp-24h] BYREF */
    float defaultDist; /* [esp+50h] [ebp-18h] BYREF */
    math_vec3 src;  /* [esp+54h] [ebp-14h] BYREF */
    float accelScale;  /* [esp+60h] [ebp-8h] */
    math_matrix4x3 *m; /* [esp+64h] [ebp-4h] */

    cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
    defaultDist = 0.375f;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        if ( !controller_IsEventActive_46833E(vars->cv_slot, 9)
          && !controller_IsEventActive_46833E(vars->cv_slot, 12)
          && VWING_X87_EQ_OR_UNORD(cv->boostTimer, 0.0) )
        {
            v2 = (char)(int32_t)(vwing_DeferredBoostFlag_6461A0);
            craft_InterpolateThrottle_419FB3(&throttle, &defaultDist, v2, dt);
            vwing_DeferredBoostFlag_6461A0 = 0.0f;
        }
        a.x = world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[0];
        a.y = world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[3];
        a.z = world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[6];
        b.x = 0.0f;
        b.y = -1.0f;
        b.z = 0.0f;
        /* dot(matrixSlot column 0, (0,-1,0)) > 0 sets a flag that is never read */
        math_Vec3Dot_568B00(&a, &b);
        if ( controller_IsEventActive_46833E(vars->cv_slot, 9)
          && !controller_IsEventActive_46833E(vars->cv_slot, 12)
          && VWING_X87_EQ_OR_UNORD(cv->boostTimer, 0.0f) )
        {
            throttle = throttle - 1.0f;
            defaultDist = defaultDist - 0.375f;
            cv->yawInputGain = 90.0f;
        }
        else
        {
            cv->yawInputGain = 50.0f;
        }
        if ( cv->boostTimer > 0.0f )
            cv->yawInputGain = 30.0f;
        if ( VWING_X87_LT_OR_UNORD(throttle, 2.25f) )
            throttle = 2.25f;
        if ( controller_IsEventActive_46833E(vars->cv_slot, 12)
          && !controller_IsEventActive_46833E(vars->cv_slot, 9)
          && VWING_X87_EQ_OR_UNORD(cv->boostTimer, 0.0f) )
        {
            throttle = throttle + 0.44999999f;
            defaultDist = defaultDist + 0.375f;
        }
        if ( (craft_ClassifyThrottleAxis_41A148() > 0 && !controller_IsEventActive_46833E(vars->cv_slot, 9)
           || controller_IsEventActive_46833E(vars->cv_slot, 12))
          && VWING_X87_EQ_OR_UNORD(cv->boostTimer, 0.0f) )
        {
            if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_OFF )
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.0f);
        }
        else if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_PRIMARY_A && VWING_X87_EQ_OR_UNORD(trails_GetTrailFxTimer_41EEF7(0), 0.0f) )
        {
            trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.5f);
        }
        if ( !controller_IsAxisEngaged_46888A(0, 2)
          && !controller_IsAxisEngaged_46888A(1, 2)
          && !controller_IsEventActive_46833E(vars->cv_slot, 9)
          && !controller_IsEventActive_46833E(vars->cv_slot, 12)
          && VWING_X87_LT_OR_UNORD(cv->velMag, 3.0f)
          && VWING_X87_EQ_OR_UNORD(cv->boostTimer, 0.0f) )
        {
            /* fst stores the rounded sum; the > 3.0 test uses the unrounded value */
            v3 = (double)throttle + 1.0;
            throttle = (float)v3;
            if ( v3 > 3.0 )
                throttle = 3.0f;
        }
        if ( throttle > 4.5f )
            throttle = 4.5f;
        if ( VWING_X87_LE_OR_UNORD(cv->boostTimer, 0.0f) )
        {
            if ( controller_IsEventActive_46833E(vars->cv_slot, 17) )
            {
                cv->boostTimer = 12.0f;
                m = &world_CraftSlots_704D40[vars->cv_slot].cv.matrixSlot;
                src.x = 0.0f;
                src.y = 0.0f;
                src.z = -1.0f;
                math_TransformPoint_568950(m, &src, &dst);
                src.x = m->m[2];
                src.y = m->m[5];
                src.z = m->m[8];
                snd_PlayOneShot3D_58A6E3(0, &dst, &src, 20.0f, 0.0f, 0, 37, 0x78u, 0);
                m = &world_CraftSlots_704D40[vars->cv_slot].cv.matrixSlot;
                src.x = 0.0f;
                src.y = 0.0f;
                src.z = -1.0f;
                math_TransformPoint_568950(m, &src, &dst);
                src.x = m->m[2];
                src.y = m->m[5];
                src.z = m->m[8];
                snd_PlayOneShot3D_58A6E3(0, &dst, &src, 20.0f, 0.0f, 0, 37, 0x78u, 0);
                /* cue base on Calamari (level 15), base - 0xE4 on every other level */
                v5 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
                *(uint8_t *)&v5 = (uint8_t)(v5 & 0x1C);
                craft_SaySpeechLineOnce_40E5F2((v5 + 527), SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                pcCifr_PlayEffect_4DE1DD(6u, -1, -1, -1, 2);
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_B, 10.799999f);
            }
        }
        else
        {
            if ( VWING_X87_LE_OR_UNORD(cv->boostTimer, 6.0f) )
            {
                if ( throttle > 3.0f )
                {
                    throttle = 3.0f;
                    pcCifr_PlayEffect_4DE1DD(7u, -1, -1, -1, 2);
                    vwing_DeferredBoostFlag_6461A0 = 1.0f;
                }
            }
            else
            {
                throttle = 6.0f;
            }
            cv->boostTimer = cv->boostTimer - dt;
            if ( VWING_X87_LT_OR_UNORD(cv->boostTimer, 0.0f) )
                cv->boostTimer = 0.0f;
            if ( controller_IsEventActive_46833E(vars->cv_slot, 17) )
            {
                v4 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
                *(uint8_t *)&v4 = (uint8_t)(v4 & 0x1C);
                craft_SaySpeechLineOnce_40E5F2((v4 + 532), SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
            }
        }
        craft_TickThrottleFfAndPitch_41A183(
            throttle,
            cv->velMag,
            1.0f,
            VWING_X87_EQ_OR_UNORD(cv->boostTimer, 0.0),
            *(int *)&throttle == 0x40C00000);
        cv->targetSpeed = throttle;
        speedAccelStep = cv->speedAccelStep;
        if ( VWING_X87_LE_OR_UNORD((double)throttle - (double)cv->velMag, (double)speedAccelStep) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag + speedAccelStep;
        speedDecelStep = cv->speedDecelStep;
        if ( VWING_X87_LE_OR_UNORD(-(double)speedDecelStep, (double)throttle - (double)cv->velMag) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag - speedDecelStep;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    defaultDist = 0.375f;
    if ( VWING_X87_LE_OR_UNORD(cv->velMag, 2.8125f) )
        accelScale = 1.0f;
    else
        accelScale = cv->velMag / 2.0f;
    /* the computed scale is overwritten: the camera always gets 1.0 */
    accelScale = 1.0f;
    (void)accelScale;
    camera_TickFollowInterpForAnchor_46127B(
        vars->cv_slot,
        defaultDist,
        0.375f,
        &world_CraftSlots_704D40[vars->cv_slot].cv.matrixSlot,
        1.0f,
        dt);
    flapLDeg = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * 45.0f;
    vwing_ComposeFlapNodeTransform_420473(vars->flap_l_part, vars->flap_l_node, flapLDeg);
    flapRDeg = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] * -45.0f;
    vwing_ComposeFlapNodeTransform_420473(vars->flap_r_part, vars->flap_r_node, flapRDeg);
}

void __cdecl vwing_ComposeFlapNodeTransform_420473(struct object_part *part, struct hob_node *node, float degrees)
{
    float v3;  /* [esp+0h] [ebp-10h] */
    float v4;  /* [esp+0h] [ebp-10h] */
    float dy;  /* [esp+4h] [ebp-Ch] */
    float dya; /* [esp+4h] [ebp-Ch] */
    float dz;  /* [esp+8h] [ebp-8h] */
    float dza; /* [esp+8h] [ebp-8h] */
    math_matrix4x3 *m; /* [esp+Ch] [ebp-4h] */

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

void __cdecl vwing_FireLaser_4205D3(
        struct vwing_vars *vars,
        char side,
        float spinDeg,
        uint8_t emitTileLight,
        math_vec3 *outPos)
{
    float xa; /* [esp+0h] [ebp-70h] */
    float xb; /* [esp+0h] [ebp-70h] */
    float x;  /* [esp+0h] [ebp-70h] */
    struct craft_state *cv; /* [esp+4h] [ebp-6Ch] */
    float v9; /* [esp+8h] [ebp-68h] */
    math_vec3 dst; /* [esp+Ch] [ebp-64h] BYREF */
    math_vec3 a3;  /* [esp+18h] [ebp-58h] BYREF */
    math_pose position; /* [esp+24h] [ebp-4Ch] BYREF */
    math_quat q;   /* [esp+54h] [ebp-1Ch] BYREF */
    math_vec3 a1;  /* [esp+64h] [ebp-Ch] BYREF */

    cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
    object_GetAnchorTransform_471F3F(cv->inst, vwing_GunAnchorKey_5EA2C8, side & 1, &position.position, 0, 0);
    if ( viewport_States_705000[vars->cv_slot].activeCamera->subtype == 3 )
        craft_OffsetPositionInCraftFrame_40E38B(&position.position, &vwing_GunBarrelOffsets_5EA1F8[side & 1], cv);
    if ( world_CraftSlots_704D40[vars->cv_slot].cv.laser_fire_mode != CRAFT_LASER_FIRE_DUAL
      || (math_QuatFromUnitAxisAngle_568CE0(&q, &position.axisX, spinDeg),
          math_QuatRotateVector_568D90(&q, &position.axisY, &dst),
          position.position.x = (float)((double)dst.x * 0.015f + position.position.x),
          position.position.y = (float)((double)dst.y * 0.015f + position.position.y),
          position.position.z = (float)((double)dst.z * 0.015f + position.position.z),
          viewport_States_705000[vars->cv_slot].activeCamera->subtype == 3) )
    {
        if ( vars->target_msg_id != 0xFFFF )
        {
            a3.x = vars->target_position.x - position.position.x;
            a3.y = vars->target_position.y - position.position.y;
            a3.z = vars->target_position.z - position.position.z;
            math_Vec3Normalize_568A80(&a3);
            xa = (float)math_Vec3Dot_568B00(&position.axisX, &a3);
            v9 = (float)(math_Acos_568110(xa) * 57.295776f);
            math_Vec3Cross_568B20(&a1, &position.axisX, &a3);
            if ( viewport_States_705000[vars->cv_slot].activeCamera->subtype == 3 )
            {
                if ( world_CraftSlots_704D40[vars->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                    x = v9 * 0.60000002f;
                else
                    x = v9 * 0.80000001f;
                math_QuatFromAxisAngle_568C50(&q, &a1, x);
            }
            else
            {
                xb = v9 * 0.40000001f;
                math_QuatFromAxisAngle_568C50(&q, &a1, xb);
            }
            a3 = position.axisX;
            math_QuatRotateVector_568D90(&q, &a3, &position.axisX);
            a3 = position.axisY;
            math_QuatRotateVector_568D90(&q, &a3, &position.axisY);
        }
    }
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_BASIC,
        cv->msgObjectId,
        &position,
        &vwing_LaserModelScale_5EA1A0,
        emitTileLight,
        12.5f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    *outPos = position.position;
}

void __cdecl vwing_TickSecondary_42085B(struct vwing_vars *vars, float dt)
{
    int v2; /* ecx */
    int v3; /* edx */
    int v4; /* ecx */
    int v5; /* eax */
    float negSpin;       /* [esp+0h] [ebp-20h] */
    char fireSecondary;  /* [esp+0h] [ebp-20h] */
    uint16_t msgObjectId; /* [esp+8h] [ebp-18h] */
    struct craft_state *cv; /* [esp+Ch] [ebp-14h] */
    uint16_t lockTargetId; /* [esp+10h] [ebp-10h] BYREF */
    math_vec3 muzzlePos; /* [esp+14h] [ebp-Ch] BYREF */

    cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        if ( VWING_X87_LE_OR_UNORD(cv->laser_cooldown, 0.0f) )
        {
            if ( controller_IsEventActive_46833E(vars->cv_slot, 13) )
            {
                if ( world_CraftSlots_704D40[vars->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    if ( vars->laser_heat >= 30.0f && vars->laser_overheated )
                    {
                        vwing_CoolLaserHeat_420D39(vars, dt);
                        vars->trigger_latched = 1;
                        v4 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
                        *(uint8_t *)&v4 = (uint8_t)(v4 & 0x1C);
                        craft_SaySpeechLineOnce_40E5F2((v4 + 529), SPEECH_FLAG_SUBTITLES_SHOW);
                    }
                    else
                    {
                        vars->laser_overheated = 0;
                        if ( !vars->trigger_latched )
                        {
                            cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_dual_or_quad;
                            vwing_FireLaser_4205D3(vars, 0, vars->rapid_spin_deg, vars->rapid_shot_counter % 6 == 0, &muzzlePos);
                            ++vars->rapid_shot_counter;
                            negSpin = -vars->rapid_spin_deg;
                            vwing_FireLaser_4205D3(vars, 1, negSpin, vars->rapid_shot_counter % 6 == 0, &muzzlePos);
                            ++vars->rapid_shot_counter;
                            vars->rapid_spin_deg = (float)(800.0f * (double)dt + vars->rapid_spin_deg);
                            if ( vars->rapid_spin_deg > 360.0f )
                                vars->rapid_spin_deg = vars->rapid_spin_deg - 360.0f;
                            vars->laser_heat = (float)(100.0f * (double)dt + vars->laser_heat);
                            if ( vars->laser_heat > 100.0f )
                            {
                                vars->laser_overheated = 1;
                                v2 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
                                *(uint8_t *)&v2 = (uint8_t)(v2 & 0x1C);
                                craft_SaySpeechLineOnce_40E5F2((v2 + 530), SPEECH_FLAG_SUBTITLES_SHOW);
                                v3 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
                                *(uint8_t *)&v3 = (uint8_t)(v3 & 0x1C);
                                craft_SaySpeechLineOnce_40E5F2((v3 + 531), SPEECH_FLAG_SUBTITLES_SHOW);
                            }
                            snd_PlayOneShot3D_58A6E3(0, &muzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
                        }
                    }
                }
                else if ( vars->laser_heat >= 30.0f && vars->laser_overheated )
                {
                    vwing_CoolLaserHeat_420D39(vars, dt);
                    vars->trigger_latched = 1;
                }
                else
                {
                    vars->laser_overheated = 0;
                    if ( !vars->trigger_latched )
                    {
                        cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                        vwing_FireLaser_4205D3(vars, (char)cv->primaryWeaponAnchor, 0.0f, 1u, &muzzlePos);
                        cv->primaryWeaponAnchor ^= 1u;
                        snd_PlayOneShot3D_58A6E3(0, &muzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
                    }
                }
            }
            else
            {
                vwing_CoolLaserHeat_420D39(vars, dt);
                vars->trigger_latched = 0;
            }
            msgObjectId = cv->msgObjectId;
            fireSecondary = (char)controller_IsEventActive_46833E(vars->cv_slot, 14);
            if ( weapons2_TickSecondaryWeaponFire_4218B4(0, dt, &cv->pose, cv->inst, fireSecondary, &lockTargetId, msgObjectId) )
            {
                weapons2_FireSecondaryWeaponProjectile_423BF6(
                    0,
                    cv->msgObjectId,
                    &cv->pose,
                    cv->inst,
                    cv->secondaryWeaponType,
                    cv->primaryWeaponAnchor,
                    lockTargetId);
                pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 0);
            }
            if ( controller_IsEventActive_46833E(vars->cv_slot, 15) )
            {
                cv->laser_fire_mode ^= 1u;
                cv->primaryWeaponAnchor = 0;
                vars->rapid_spin_deg = 0.0f;
                vars->rapid_shot_counter = 0;
                if ( world_CraftSlots_704D40[vars->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    v5 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
                    *(uint8_t *)&v5 = (uint8_t)(v5 & 0x1C);
                    craft_SaySpeechLine_40E5B0(v5 + 528, SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
                }
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
    }
    lockTargetId = craft_AcquireTargetForward_40C8FC(
                &cv->pose,
                &vars->target_position,
                vars->target_msg_id,
                10.0f,
                0.98699999f,
                12.5f);
    if ( lockTargetId == 0xFFFF )
        vars->target_msg_id = (uint16_t)-1;
    else
        vars->target_msg_id = lockTargetId;
    trails_TickFrame_41EF0D(0, dt);
}

void __cdecl vwing_CoolLaserHeat_420D39(struct vwing_vars *vars, float dt)
{
    if ( vars->laser_heat > 0.0f )
    {
        vars->laser_heat = (float)(vars->laser_heat - 20.0f * (double)dt);
        if ( VWING_X87_LT_OR_UNORD(vars->laser_heat, 0.0f) )
            vars->laser_heat = 0.0f;
    }
}

int __cdecl vwing_HandleMessage_420D83(struct message_object *message, uint16_t eventType, void *data)
{
    int v4;                 /* eax */
    uint16_t stateFlags;    /* cx */
    struct shadows_state *v6; /* [esp+0h] [ebp-58h] */
    math_matrix4x3 b;       /* [esp+8h] [ebp-50h] BYREF */
    struct view_render_context *renderCtx; /* [esp+38h] [ebp-20h] */
    struct damage_event *collisionEvent; /* [esp+3Ch] [ebp-1Ch] */
    void *v10;              /* [esp+40h] [ebp-18h] */
    float *v11;             /* [esp+44h] [ebp-14h] */
    struct craft_engine_sound_initData initData; /* [esp+48h] [ebp-10h] BYREF */
    struct craft_state *cv; /* [esp+4Ch] [ebp-Ch] */
    struct vwing_vars *vars; /* [esp+50h] [ebp-8h] */
    uint16_t stateBits;     /* [esp+54h] [ebp-4h] */

    vars = message->vars;
    if ( eventType != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            v11 = data;
            vars = gsys_Malloc_5846F0(0x30u, 0);
            message->vars = vars;
            if ( !vars )
                _assert(VV_NEQ_NULL_5EA2F8, VWING_C_5EA2CC, 674);
            cv = &world_CraftSlots_704D40[(int32_t)(*v11)].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(VWING_5EA304);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5EA338, VWING_C_5EA30C, 683);
            cv->msgObjectId = message->Id;
            message->target = cv->inst;
            message->positionPtr = &cv->pose.position;
            if ( VWING_X87_LT_OR_UNORD(*v11, 0.0f) )
            {
                stateBits = 0;
            }
            else
            {
                world_CraftSlots_704D40[(int32_t)(*v11)].playerCraftMsgId = message->Id;
                cv->worldSlot = (int32_t)(*v11);
                stateBits = 1;
            }
            craft_PlaceAtSpawnPoint_40E765(cv, 0);
            v4 = (int32_t)(*v11);
            vwing_BeginSession_41F990(vars, v4, stateBits);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &vwing_TrailDescriptor_5EA1F0);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            if ( (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 )
                v6 = shadows_AllocState_48785B(0.13f, 0.25999999f, 11);
            else
                v6 = shadows_AllocState_48785B(0.2f, 0.15000001f, 1);
            cv->shadow = v6;
            initData.msgTargetId = message->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            pcCifr_LoadEffectSet_4DE0E0(-1);
            craft_EndPlayerSession_40E450(cv);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            break;
        case MSG_EVENT_TICK:
            v10 = data;
            (void)v10;
            vwing_TickFlight_41FCAE(vars, *(float *)data);
            vwing_TickSecondary_42085B(vars, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            renderCtx = data;
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
                {
                    if ( (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 )
                    {
                        math_SetScaleMatrix_568670(&b, 1.4f, 1.4f, 1.4f);
                        math_MultiplyMatrix4x3_5682E0(&cv->inst->part0.matrix, &b, &cv->inst->part0.matrix);
                    }
                    object_QueueIfVisible_4715B2(renderCtx->camera, &cv->inst->header, &cv->pose.position, 1.0f);
                    if ( (cv->stateFlags & 0x80) == 0 )
                        shadows_TickAndProject_487B58(renderCtx->shadowList, renderCtx->camera, &cv->pose, cv->shadow);
                }
                weapons2_RenderSecondaryWeaponHud_422AC6(0, renderCtx, &cv->pose);
            }
            break;
        case MSG_EVENT_HIT:
            collisionEvent = data;
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, collisionEvent);
            if ( collisionEvent->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(collisionEvent->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            stateFlags = cv->stateFlags;
            *(uint8_t *)&stateFlags = (uint8_t)(stateFlags | 0x40);
            cv->stateFlags = stateFlags;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            /* stateFlags is overwritten with 0x40: input bit 0 stays clear after respawn */
            vwing_BeginSession_41F990(vars, cv->worldSlot, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
