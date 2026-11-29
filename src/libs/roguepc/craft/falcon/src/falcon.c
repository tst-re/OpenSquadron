/**
 * @file falcon.c
 * @brief falcon.lib translation unit -- the Millennium Falcon flyable-craft
 *        driver (craft type 5): session setup, per-tick flight driver, twin
 *        laser fire, dual-turret aim solver, per-tick weapons driver, and the
 *        message dispatcher.
 *
 * Faithful 1:1 port of falcon.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 *
 * x87 comparisons: the binary tests the fcomp status word so that several
 * branches are also taken for an unordered (NaN) operand. Those sites are
 * written as negated opposite comparisons (`!(a > b)` for "<= or NaN",
 * `!(a >= b)` for "< or NaN").
 */

#include "internal/falcon_internal.h"

/*----- (00416690) --------------------------------------------------------*/
void __cdecl falcon_BeginSession_416690(struct falcon_vars *fv, int cv_slot, int16_t initStateFlags)
{
    struct craft_state *cv;

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = (uint16_t)initStateFlags;
    fv->cv_slot = cv_slot;
    cv->craftType = 5;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 400);
    cv->maxHealth = cv->health;
    cv->velMag = 3.0f;
    cv->targetSpeed = 3.0f;
    fv->throttleScale = 1.0f;
    cv->speedAccelStep = 0.0625f;
    cv->speedDecelStep = 0.03125f;
    cv->stickInputScale = 1.3f;
    cv->steerRateScale = 2.0f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -30.0f;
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
    cv->laser_cooldown_base = 0.1f;
    cv->laser_cooldown_dual_or_quad = 0.5f;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.1f;
    controller_SetEventAxisValue_46855C(fv->cv_slot, KEYFN_THRUST, 0);
    falcon_BindGunNodes_416F79(cv, fv);
    craft_ConfigureFlightModel_419F00(2.25f, 3.0f, 5.625f, 0.65625f, 0.09375f, 0.1875f, cv);
}

/*----- (0041692F) --------------------------------------------------------*/
void __cdecl falcon_TickFlight_41692F(struct falcon_vars *fv, float dt)
{
    float thrustAxis;
    float trailTimer;
    float speedDecelStep;
    float speedAccelStep;
    float throttle;
    struct craft_state *cv;
    float throttleAccum;
    float accelScale;

    cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        throttleAccum = 0.65625f;
        if ( !controller_IsEventActive_46833E(fv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(fv->cv_slot, KEYFN_THRUST) )
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
        if ( controller_IsEventActive_46833E(fv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(fv->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle - 0.09375f;
            /* Dead store: the accumulator is not read again before the reset to 0.65625. */
            throttleAccum = throttleAccum - 0.65625f;
        }
        if ( 2.25 * fv->throttleScale > throttle )
            throttle = (float)(2.25 * fv->throttleScale);
        thrustAxis = controller_GetEventAxisValue_46841C(fv->cv_slot, KEYFN_THRUST);
        /* x87: the whole sum stays at register precision and is rounded once
         * at the store. */
        throttle = (float)((double)thrustAxis / 1.0 * 0.1875 + (double)throttle);
        /* Second read of axis 12; the binary clamps it to 1.0 into a local
         * that is never read again. */
        controller_GetEventAxisValue_46841C(fv->cv_slot, KEYFN_THRUST);
        if ( (craft_ClassifyThrottleAxis_41A148() <= 0 || controller_IsEventActive_46833E(fv->cv_slot, KEYFN_BRAKES))
          && !controller_IsEventActive_46833E(fv->cv_slot, KEYFN_THRUST) )
        {
            if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_PRIMARY_A )
            {
                trailTimer = trails_GetTrailFxTimer_41EEF7(0);
                /* fcomp + test ah,40h: taken for == 0.0 and for NaN. */
                if ( !(trailTimer < 0.0f || trailTimer > 0.0f) )
                    trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.5f);
            }
        }
        else if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_OFF )
        {
            trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.0f);
        }
        if ( !controller_IsAxisEngaged_46888A(0, 2)
          && !controller_IsAxisEngaged_46888A(1, 2)
          && !controller_IsEventActive_46833E(fv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(fv->cv_slot, KEYFN_THRUST)
          && !(cv->velMag >= 3.0f) )
        {
            throttle = throttle + 0.09375f;
            if ( !(3.0 * fv->throttleScale >= throttle) )
                throttle = (float)(3.0 * fv->throttleScale);
        }
        if ( !(throttleAccum >= 0.0f) )
            throttleAccum = 0.0f;
        if ( !(5.625 * fv->throttleScale > cv->velMag) )
            throttleAccum = 0.0f;
        if ( !(5.625 * fv->throttleScale >= throttle) )
            throttle = (float)(5.625 * fv->throttleScale);
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, fv->throttleScale, 1, 0);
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
        fv->throttleScale = 1.0f;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    accelScale = (float)((cv->velMag - 2.25 * fv->throttleScale) / (3.375 * fv->throttleScale) + 1.0);
    throttleAccum = 0.65625f;
    camera_TickFollowInterpForAnchor_46127B(
        fv->cv_slot,
        throttleAccum,
        0.65625f,
        &world_CraftSlots_704D40[fv->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
}

/*----- (00416D5E) --------------------------------------------------------*/
void __cdecl falcon_FireLasers_416D5E(struct falcon_vars *fv, uint8_t anchorIdx)
{
    math_matrix4x3 outMatrix;
    struct craft_state *cv;
    math_pose pose;

    cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
    object_GetAnchorTransform_471F3F(cv->inst, falcon_LaserAnchorTable_5E9740[anchorIdx], 0, &pose.position, &outMatrix, 0);
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_BASIC,
        cv->msgObjectId,
        &pose,
        &falcon_LaserSpawnVec_5E9748,
        1,
        12.5f,
        cv->laserPowerScale);
    object_GetAnchorTransform_471F3F(cv->inst, falcon_LaserAnchorTable_5E9740[anchorIdx], 1, &pose.position, &outMatrix, 1);
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_BASIC,
        cv->msgObjectId,
        &pose,
        &falcon_LaserSpawnVec_5E9748,
        1,
        12.5f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    snd_PlayOneShot3D_58A6E3(0, &pose.position, &cv->pose.velocity, 20.0f, 0.2f, 0, 47, 0x6Eu, 0x3Cu);
    craft_SaySpeechLineOnce_40E5F2(
        game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
      ? CUE_THOSE_QUAD_GUNS_PACK_A_PUNCH_307
      : CUE_NO_LINE_652,
        SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_IDLE_ONLY);
}

/*----- (00416E8A) --------------------------------------------------------*/
double __cdecl falcon_SmoothAngleToward_416E8A(float currentDeg, float targetDeg, float dt)
{
    double sum;
    float  stepDown;
    float  stepUp;
    float  step;
    float  wrappedDeg;

    /* The difference is pushed to fabs as a double (no float rounding). */
    if ( !(fabs((double)targetDeg - (double)currentDeg) > 0.3499999940395355) )
    {
        wrappedDeg = targetDeg;
    }
    else
    {
        if ( !(targetDeg > currentDeg) )
        {
            if ( !((double)currentDeg - (double)targetDeg > 180.0) )
                stepDown = -70.0f * dt;
            else
                stepDown = 70.0f * dt;
            step = stepDown;
        }
        else
        {
            if ( !((double)targetDeg - (double)currentDeg > 180.0) )
                stepUp = 70.0f * dt;
            else
                stepUp = -70.0f * dt;
            step = stepUp;
        }
        /* fst: the float is stored, the unrounded sum is compared. */
        sum = (double)currentDeg + (double)step;
        wrappedDeg = (float)sum;
        if ( !(sum >= 0.0) )
        {
            wrappedDeg = wrappedDeg + 360.0f;
        }
        else if ( wrappedDeg > 360.0f )
        {
            wrappedDeg = wrappedDeg - 360.0f;
        }
    }
    return wrappedDeg;
}

/*----- (00416F79) --------------------------------------------------------*/
void __cdecl falcon_BindGunNodes_416F79(struct craft_state *cv, struct falcon_vars *fv)
{
    fv->gun_t1_tn = object_FindPartByName_471C50(&cv->inst->header, TOP_TRNS_5E975C, &fv->gun_t1_pn);
    if ( !fv->gun_t1_tn )
        _assert(FV_GUN_T1_TN_NEQ_NULL_5E9798, FALCON_C_5E9768, 433);
    fv->gun_t2_tn = object_FindPartByName_471C50(&cv->inst->header, ROHR_T_1_5E97B0, &fv->gun_t2_pn);
    if ( !fv->gun_t2_tn )
        _assert(FV_GUN_T2_TN_NEQ_NULL_5E97EC, FALCON_C_5E97BC, 435);
    fv->gun_b1_tn = object_FindPartByName_471C50(&cv->inst->header, TOP_TR_2_5E9804, &fv->gun_b1_pn);
    if ( !fv->gun_b1_tn )
        _assert(FV_GUN_B1_TN_NEQ_NULL_5E9840, FALCON_C_5E9810, 438);
    fv->gun_b2_tn = object_FindPartByName_471C50(&cv->inst->header, ROHR_T_2_5E9858, &fv->gun_b2_pn);
    if ( !fv->gun_b2_tn )
        _assert(FV_GUN_B2_TN_NEQ_NULL_5E9894, FALCON_C_5E9864, 440);
    falcon_ComposeParentChainTransform_4171EB(fv->turretBaseTransform, fv->gun_t1_tn, &cv->inst->part0);
    falcon_ComposeParentChainTransform_4171EB(&fv->turretBaseTransform[1], fv->gun_b1_tn, &cv->inst->part0);
    if ( (fv->gun_t1_pn->flags & 1) != 0 )
    {
        fv->turretAnchorPos[0] = fv->gun_t1_pn->translate;
    }
    else
    {
        fv->turretAnchorPos[0].z = 0.0f;
        fv->turretAnchorPos[0].y = 0.0f;
        fv->turretAnchorPos[0].x = 0.0f;
    }
    if ( (fv->gun_b1_pn->flags & 1) != 0 )
    {
        fv->turretAnchorPos[1] = fv->gun_b1_pn->translate;
    }
    else
    {
        fv->turretAnchorPos[1].z = 0.0f;
        fv->turretAnchorPos[1].y = 0.0f;
        fv->turretAnchorPos[1].x = 0.0f;
    }
    fv->turretTargetId[1] = 0xFFFF;
    fv->turretTargetId[0] = 0xFFFF;
    fv->turretYawSmoothed[1] = 0.0f;
    fv->turretYawSmoothed[0] = 0.0f;
    fv->turretYaw[1] = 0.0f;
    fv->turretYaw[0] = 0.0f;
    fv->turretPitchSmoothed[1] = 0.0f;
    fv->turretPitchSmoothed[0] = 0.0f;
    fv->turretPitch[1] = 0.0f;
    fv->turretPitch[0] = 0.0f;
}

/*----- (004171EB) --------------------------------------------------------*/
void __cdecl falcon_ComposeParentChainTransform_4171EB(math_matrix4x3 *m, struct object_part *startNode, struct object_part *stopNode)
{
    struct object_part *p;
    math_matrix4x3 b;

    math_SetIdentity_568550(m);
    for ( p = (struct object_part *)startNode->links[2]; p && p != stopNode; p = (struct object_part *)p->links[2] )
    {
        memcpy(&b, m, sizeof(b));
        math_MultiplyMatrix4x3_5682E0(&p->matrix, &b, m);
    }
}

/*----- (00417244) --------------------------------------------------------*/
void __cdecl falcon_AimTurrets_417244(struct craft_state *cv, struct falcon_vars *fv, float dt)
{
    double yawAcos;
    double pitchAcos;
    double yawSmoothed;
    double pitchSmoothed;
    float  bottomPitchNeg;
    uint16_t lockedId;
    math_vec3 targetLeadPos;
    float  horizLen;
    unsigned int turretIdx;
    math_vec3 targetLocal;
    math_matrix4x3 worldToTurret;
    float  dirY;
    math_vec3 dir;
    math_matrix4x3 turretToWorld;

    for ( turretIdx = 0; turretIdx < 2; ++turretIdx )
    {
        lockedId = craft_AcquireTargetLockOn_40C5D6(
                       &cv->pose,
                       &targetLeadPos,
                       fv->turretTargetId[turretIdx],
                       18.0f,
                       0.88999999f,
                       12.5f,
                       (char)(turretIdx + 1));
        if ( lockedId == 0xFFFF )
        {
            fv->turretYaw[turretIdx] = 0.0f;
            fv->turretPitch[turretIdx] = 0.0f;
        }
        else
        {
            fv->turretTargetId[turretIdx] = lockedId;
            math_MultiplyMatrix4x3_5682E0(&cv->inst->part0.matrix, &fv->turretBaseTransform[turretIdx], &turretToWorld);
            math_InvertMatrix4x3_568400(&worldToTurret, &turretToWorld);
            math_TransformPoint_568950(&worldToTurret, &targetLeadPos, &targetLocal);
            dir.x = targetLocal.x - fv->turretAnchorPos[turretIdx].x;
            dir.y = targetLocal.y - fv->turretAnchorPos[turretIdx].y;
            dir.z = targetLocal.z - fv->turretAnchorPos[turretIdx].z;
            math_Vec3Normalize_568A80(&dir);
            dirY = dir.y;
            dir.y = 0.0f;
            horizLen = (float)math_Vec3Normalize_568A80(&dir);
            yawAcos = math_Acos_568110(dir.z);
            fv->turretYaw[turretIdx] = (float)(yawAcos * 57.295776f);
            if ( !(dir.x >= 0.0f) )
                fv->turretYaw[turretIdx] = 360.0f - fv->turretYaw[turretIdx];
            /* Top turret pitches only for y < 0 (or NaN), bottom turret only
             * for y > 0 (NaN -> 0). */
            if ( (!(dirY >= 0.0f) && turretIdx == 0) || (dirY > 0.0f && turretIdx == 1) )
            {
                pitchAcos = math_Acos_568110(horizLen);
                fv->turretPitch[turretIdx] = (float)(pitchAcos * 57.295776f);
            }
            else
            {
                fv->turretPitch[turretIdx] = 0.0f;
            }
        }
        yawSmoothed = falcon_SmoothAngleToward_416E8A(fv->turretYawSmoothed[turretIdx], fv->turretYaw[turretIdx], dt);
        fv->turretYawSmoothed[turretIdx] = (float)yawSmoothed;
        pitchSmoothed = falcon_SmoothAngleToward_416E8A(fv->turretPitchSmoothed[turretIdx], fv->turretPitch[turretIdx], dt);
        fv->turretPitchSmoothed[turretIdx] = (float)pitchSmoothed;
    }
    falcon_ComposeGunNodeTransform_417542(fv->gun_t1_tn, fv->gun_t1_pn, fv->turretYawSmoothed[0], 0);
    falcon_ComposeGunNodeTransform_417542(fv->gun_t2_tn, fv->gun_t2_pn, fv->turretPitchSmoothed[0], 1);
    falcon_ComposeGunNodeTransform_417542(fv->gun_b1_tn, fv->gun_b1_pn, fv->turretYawSmoothed[1], 0);
    bottomPitchNeg = -fv->turretPitchSmoothed[1];
    falcon_ComposeGunNodeTransform_417542(fv->gun_b2_tn, fv->gun_b2_pn, bottomPitchNeg, 1);
}

/*----- (00417542) --------------------------------------------------------*/
void __cdecl falcon_ComposeGunNodeTransform_417542(
        struct object_part *gunNode,
        struct hob_node *gunRefNode,
        float degrees,
        uint8_t rotateAxis)
{
    float dx;
    float dxAlt;
    float dy;
    float dyAlt;
    float dz;
    float dzAlt;
    math_matrix4x3 *m;

    m = &gunNode->matrix;
    math_SetIdentity_568550(&gunNode->matrix);
    if ( (gunRefNode->flags & 1) != 0 )
    {
        dz = -gunRefNode->translate.z;
        dy = -gunRefNode->translate.y;
        dx = -gunRefNode->translate.x;
        math_TranslateMatrix_568580(m, dx, dy, dz);
    }
    if ( (gunRefNode->flags & 2) != 0 )
        math_ScaleMatrix_5685F0(m, gunRefNode->scale.x, gunRefNode->scale.y, gunRefNode->scale.z);
    if ( (gunRefNode->flags & 4) != 0 )
        math_RotateMatrixByQuat_5690D0(m, &gunRefNode->quat);
    if ( rotateAxis )
    {
        if ( rotateAxis == 1 )
            math_RotateMatrixX_5686B0(m, degrees);
    }
    else
    {
        math_RotateMatrixY_568790(m, degrees);
    }
    if ( (gunRefNode->flags & 8) != 0 && (gunRefNode->flags & 1) != 0 )
    {
        dzAlt = gunRefNode->altTranslate.z + gunRefNode->translate.z;
        dyAlt = gunRefNode->altTranslate.y + gunRefNode->translate.y;
        dxAlt = gunRefNode->altTranslate.x + gunRefNode->translate.x;
        math_TranslateMatrix_568580(m, dxAlt, dyAlt, dzAlt);
    }
    else if ( (gunRefNode->flags & 8) == 0 || (gunRefNode->flags & 1) != 0 )
    {
        if ( (gunRefNode->flags & 1) != 0 )
            math_TranslateMatrix_568580(m, gunRefNode->translate.x, gunRefNode->translate.y, gunRefNode->translate.z);
    }
    else
    {
        math_TranslateMatrix_568580(m, gunRefNode->altTranslate.x, gunRefNode->altTranslate.y, gunRefNode->altTranslate.z);
    }
}

/*----- (004176C6) --------------------------------------------------------*/
void __cdecl falcon_TickTurretAndSecondary_4176C6(struct falcon_vars *fv, float dt)
{
    char fireSecondaryPressed;
    uint16_t msgObjectId;
    struct craft_state *cv;
    /* Read even when TickSecondaryWeaponFire did not write it (the binary
     * leaves the slot uninitialised as well). */
    uint16_t lockTargetMsgId;

    cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        if ( !(cv->laser_cooldown > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(fv->cv_slot, KEYFN_FIRE_MAIN) )
            {
                cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                falcon_FireLasers_416D5E(fv, (uint8_t)cv->primaryWeaponAnchor);
                cv->primaryWeaponAnchor ^= 1u;
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        msgObjectId = cv->msgObjectId;
        fireSecondaryPressed = (char)controller_IsEventActive_46833E(fv->cv_slot, KEYFN_FIRE_SECONDARY);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(
                 0,
                 dt,
                 &cv->pose,
                 cv->inst,
                 fireSecondaryPressed,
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
        if ( controller_IsEventActive_46833E(fv->cv_slot, KEYFN_FIRE_MODE) )
        {
            cv->laser_fire_mode = (enum craft_laser_fire_mode)((cv->laser_fire_mode + 1) & 3);
            cv->primaryWeaponAnchor = 0;
        }
    }
    falcon_AimTurrets_417244(cv, fv, dt);
    trails_TickFrame_41EF0D(0, dt);
}

/*----- (0041787F) --------------------------------------------------------*/
int __cdecl falcon_HandleMessage_41787F(struct message_object *message, enum message_event_type eventType, void *data)
{
    int slotArg;
    struct craft_engine_sound_initData initData;
    struct craft_state *cv;
    struct falcon_vars *fv;
    int16_t stateBits;

    fv = message->vars;
    if ( (eventType & 0xFFFF) != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType & 0xFFFF )
    {
        case MSG_EVENT_INIT:
            fv = gsys_Malloc_5846F0(0xC4u, 0);
            message->vars = fv;
            if ( !fv )
                _assert(FV_NEQ_NULL_5E98DC, FALCON_C_5E98AC, 621);
            cv = &world_CraftSlots_704D40[(int32_t)(*(float *)data)].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(FALCON_5E98E8);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5E9920, FALCON_C_5E98F0, 630);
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
            slotArg = (int32_t)(*(float *)data);
            falcon_BeginSession_416690(fv, slotArg, stateBits);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &falcon_TrailDescriptor_646140);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            cv->shadow = shadows_AllocState_48785B(0.61250001f, 0.61250001f, 5);
            initData.msgTargetId = message->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96(
                (osq_message_callback_cast)craft_EngineSoundHandler_414510,
                &initData,
                MSG_OMEM_SMALL,
                0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
            craft_EndPlayerSession_40E450(cv);
            pcCifr_LoadEffectSet_4DE0E0(-1);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            break;
        case MSG_EVENT_TICK:
            falcon_TickFlight_41692F(fv, *(float *)data);
            falcon_TickTurretAndSecondary_4176C6(fv, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
            object_ReleasePoolSlot_471C01(&cv->inst->header);
            if ( (cv->stateFlags & 0x100) == 0 )
            {
                if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 )
                {
                    object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &cv->inst->header, &cv->pose.position, 1.0f);
                    if ( (cv->stateFlags & 0x80) == 0 )
                        shadows_TickAndProject_487B58(
                            ((struct hal_scene_node ***)data)[2],
                            *(struct hal_scene_view **)data,
                            &cv->pose,
                            cv->shadow);
                }
                weapons2_RenderSecondaryWeaponHud_422AC6(0, (struct view_render_context *)data, &cv->pose);
            }
            break;
        case MSG_EVENT_HIT:
            cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, (struct damage_event *)data);
            if ( ((struct damage_event *)data)->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(((struct damage_event *)data)->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[fv->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            cv->stateFlags |= 0x40u;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            falcon_BeginSession_416690(fv, (int)cv->worldSlot, 0x40);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
