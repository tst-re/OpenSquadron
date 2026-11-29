/**
 * @file t16.c
 * @brief t16.lib translation unit -- the T-16 Skyhopper flyable-craft driver
 *        (craft type 7): session setup, per-tick flight driver, primary-laser
 *        fire, per-tick weapons driver, and the message dispatcher.
 *
 * Faithful 1:1 port of t16.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 *
 * x87 comparisons: the binary tests the fcomp status word so that several
 * branches are also taken for an unordered (NaN) operand. Those sites are
 * written as negated opposite comparisons (`!(a > b)` for "<= or NaN",
 * `!(a >= b)` for "< or NaN").
 */

#include "internal/t16_internal.h"

/*----- (0041C780) --------------------------------------------------------*/
void __cdecl t16_BeginSession_41C780(struct t16_vars *vars, int cv_slot, uint16_t stateBits)
{
    struct craft_state *cv;

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = stateBits;
    vars->cv_slot = cv_slot;
    cv->craftType = 7;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)(((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0) ? 40 : 80);
    cv->maxHealth = cv->health;
    cv->velMag = 3.0f;
    cv->targetSpeed = 3.0f;
    vars->throttleScale = 1.0f;
    cv->speedAccelStep = 0.2f;
    cv->speedDecelStep = 0.1f;
    cv->stickInputScale = 1.8f;
    cv->steerRateScale = 2.0f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -30.0f;
    cv->pitchInputGain = -35.0f;
    cv->yawInputGain = 30.0f;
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
    cv->laser_cooldown_base = 0.30000001f;
    cv->laser_cooldown_dual_or_quad = 0.5f;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.30000001f;
    controller_SetEventAxisValue_46855C(vars->cv_slot, KEYFN_THRUST, 0);
    craft_ConfigureFlightModel_419F00(1.875f, 3.0f, 6.0f, 0.375f, 0.30000001f, 0.60000002f, cv);
}

/*----- (0041CA09) --------------------------------------------------------*/
void __cdecl t16_TickFlight_41CA09(struct t16_vars *vars, float dt)
{
    float thrustAxis;
    float trailTimer;
    float speedDecelStep;
    float speedAccelStep;
    float throttle;
    struct craft_state *cv;
    float throttleAccum;
    float accelScale;

    cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        throttleAccum = 0.375f;
        if ( !controller_IsEventActive_46833E(vars->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(vars->cv_slot, KEYFN_THRUST) )
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
        if ( controller_IsEventActive_46833E(vars->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(vars->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle - 0.30000001f;
            /* Dead store: the accumulator is not read again before the reset to 0.375. */
            throttleAccum = throttleAccum - 0.375f;
        }
        if ( 1.875 * vars->throttleScale > throttle )
            throttle = (float)(1.875 * vars->throttleScale);
        thrustAxis = controller_GetEventAxisValue_46841C(vars->cv_slot, KEYFN_THRUST);
        /* x87: the whole sum stays at register precision and is rounded once
         * at the store; the multiplier is its float literal. */
        throttle = (float)((double)thrustAxis / 1.0 * (double)0.60000002f + (double)throttle);
        /* Second read of axis 12; the binary clamps it to 1.0 into a local
         * that is never read again. */
        controller_GetEventAxisValue_46841C(vars->cv_slot, KEYFN_THRUST);
        if ( (craft_ClassifyThrottleAxis_41A148() <= 0 || controller_IsEventActive_46833E(vars->cv_slot, KEYFN_BRAKES))
          && !controller_IsEventActive_46833E(vars->cv_slot, KEYFN_THRUST) )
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
          && !controller_IsEventActive_46833E(vars->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(vars->cv_slot, KEYFN_THRUST)
          && !(cv->velMag >= 3.0f) )
        {
            throttle = throttle + 0.30000001f;
            if ( !(3.0 * vars->throttleScale >= throttle) )
                throttle = (float)(3.0 * vars->throttleScale);
        }
        if ( !(throttleAccum >= 0.0f) )
            throttleAccum = 0.0f;
        if ( !(6.0 * vars->throttleScale > cv->velMag) )
            throttleAccum = 0.0f;
        if ( !(6.0 * vars->throttleScale >= throttle) )
            throttle = (float)(6.0 * vars->throttleScale);
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, vars->throttleScale, 1, 0);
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
        vars->throttleScale = 1.0f;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    accelScale = (float)((cv->velMag - 1.875 * vars->throttleScale) / (4.125 * vars->throttleScale) + 1.0);
    throttleAccum = 0.375f;
    camera_TickFollowInterpForAnchor_46127B(
        vars->cv_slot,
        throttleAccum,
        0.375f,
        &world_CraftSlots_704D40[vars->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
}

/*----- (0041CE38) --------------------------------------------------------*/
void __cdecl t16_FireLaser_41CE38(struct t16_vars *vars, char side)
{
    uint16_t projectileMsgId;
    struct weapons_ProjectileCommand ping;
    struct craft_state *cv;
    math_pose dst;

    cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
    object_GetAnchorTransform_471F3F(cv->inst, t16_GunAnchorKey_5E9E50, side & 1, &dst.position, 0, 0);
    projectileMsgId = weapons_SpawnProjectile_4C3D33(
                          WPN_TYPE_LASER_BASIC,
                          cv->msgObjectId,
                          &dst,
                          &t16_LaserModelScale_5E9E30,
                          1,
                          12.5f,
                          cv->laserPowerScale);
    /* Only command and value are written; the rest of the payload is left as is. */
    ping.command = 1;
    ping.value = 0.69999999f;
    message_PingTarget_46D80A(projectileMsgId, MSG_EVENT_PROJECTILE_COMMAND, &ping);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    snd_PlayOneShot3D_58A6E3(0, &dst.position, &cv->pose.velocity, 20.0f, 0.2f, 0, 49, 0x64u, 0x32u);
}

/*----- (0041CF00) --------------------------------------------------------*/
void __cdecl t16_TickSecondary_41CF00(struct t16_vars *vars, float dt)
{
    char fireSecondaryPressed;
    uint16_t msgObjectId;
    struct craft_state *cv;
    /* Read even when TickSecondaryWeaponFire did not write it (the binary
     * leaves the slot uninitialised as well). */
    uint16_t lockTargetMsgId;

    cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        if ( !(cv->laser_cooldown > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(vars->cv_slot, KEYFN_FIRE_MAIN) )
            {
                cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                t16_FireLaser_41CE38(vars, (char)cv->primaryWeaponAnchor);
                cv->primaryWeaponAnchor ^= 1u;
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        msgObjectId = cv->msgObjectId;
        fireSecondaryPressed = (char)controller_IsEventActive_46833E(vars->cv_slot, KEYFN_FIRE_SECONDARY);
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
        if ( controller_IsEventActive_46833E(vars->cv_slot, KEYFN_FIRE_MODE) )
        {
            cv->laser_fire_mode = (enum craft_laser_fire_mode)((cv->laser_fire_mode + 1) & 3);
            cv->primaryWeaponAnchor = 0;
        }
    }
    trails_TickFrame_41EF0D(0, dt);
}

/*----- (0041D0A8) --------------------------------------------------------*/
int __cdecl t16_HandleMessage_41D0A8(struct message_object *message, enum message_event_type eventType, void *data)
{
    int cvSlot;
    struct craft_engine_sound_initData initData;
    struct t16_vars *vars;
    struct craft_state *cv;
    uint16_t stateBits;

    vars = message->vars;
    if ( (eventType & 0xFFFF) != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType & 0xFFFF )
    {
        case MSG_EVENT_INIT:
            vars = gsys_Malloc_5846F0(8u, 0);
            message->vars = vars;
            if ( !vars )
                _assert(TV_NEQ_NULL_5E9E80, T16_C_5E9E54, 438);
            cv = &world_CraftSlots_704D40[(int32_t)(*(float *)data)].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(T16_5E9E8C);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5E9EBC, T16_C_5E9E90, 447);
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
            cvSlot = (int32_t)(*(float *)data);
            t16_BeginSession_41C780(vars, cvSlot, stateBits);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &t16_TrailDescriptor_5E9E28);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            cv->shadow = shadows_AllocState_48785B(0.25f, 0.25f, 6);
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
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            pcCifr_LoadEffectSet_4DE0E0(-1);
            craft_EndPlayerSession_40E450(cv);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            break;
        case MSG_EVENT_TICK:
            t16_TickFlight_41CA09(vars, *(float *)data);
            t16_TickSecondary_41CF00(vars, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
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
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, (struct damage_event *)data);
            if ( ((struct damage_event *)data)->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(((struct damage_event *)data)->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[vars->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            cv->stateFlags |= 0x40u;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            t16_BeginSession_41C780(vars, (int)cv->worldSlot, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
