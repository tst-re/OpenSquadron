/**
 * @file ywing.c
 * @brief ywing.lib translation unit -- the Y-Wing (BTL-A4 Y-wing bomber)
 *        flyable-craft driver: session setup, per-tick flight driver, per-tick
 *        weapon dispatcher (primary lasers, loadout secondary weapon, ion
 *        cannon), a top-mounted gun-turret aim driver + turret-matrix composer,
 *        and the message dispatcher.
 *
 * Faithful 1:1 port of ywing.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 *
 * Floating-point compares follow the x87 branch of the original exactly,
 * including the NaN case: `fcomp` + `test ah,41h` / `test ah,1` /
 * `test ah,40h` take the "unordered" path together with <=, < or ==
 * respectively, so those compares are written in the negated form
 * (`!(a > b)`, `!(a >= b)`, `!(a < b || a > b)`).
 */

#include "internal/ywing_internal.h"

/* decompiler pseudocode LOBYTE lvalue accessor (byte 0 of a value). */
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))

void __cdecl ywing_BeginSession_425A80(struct ywing_vars *yv, int cv_slot, uint16_t stateBits)
{
    struct craft_state *cv; /* [ebp-4h] */

    cv = &world_CraftSlots_704D40[cv_slot].cv;
    cv->stateFlags = stateBits;
    yv->cv_slot = cv_slot;
    cv->craftType = 1;
    craft_BeginPlayerSession_413601(cv);
    cv->health = (float)((game_CheatFlags_704248[0] & CHEATF_EXPERT) != 0 ? 40 : 350);
    cv->maxHealth = cv->health;
    cv->velMag = 2.25f;
    cv->targetSpeed = 2.25f;
    cv->speedAccelStep = 0.025f;
    cv->speedDecelStep = 0.1125f;
    cv->stickInputScale = 1.3f;
    cv->steerRateScale = 2.0f;
    cv->field_104 = 15.0f;
    cv->groundFollowClearance = 10.0f;
    cv->rollVel = 0.0f;
    cv->pitchVel = 0.0f;
    cv->rollInputGain = -40.0f;
    cv->pitchInputGain = -35.0f;
    cv->yawInputGain = 60.0f;
    cv->bankLimitDeg = 60.0f;
    cv->pitchLimitDeg = 180.0f;
    cv->autoLevelPitchRate = 0.75f;
    cv->autoLevelRollRate = 2.0f;
    cv->hitRollKick = 10.0f;
    cv->rollDecay = 5.0f;
    cv->field_144 = 40.0f;
    cv->hitPitchKick = 5.0f;
    cv->pitchDecay = 5.0f;
    cv->field_154 = 40.0f;
    cv->field_11C = 0.0f;
    cv->stickXDeadzone = 0.1f;
    cv->stickYDeadzone = 0.15000001f;
    cv->angAccumEuler.x = 0.0f;
    cv->angAccumEuler.y = 0.0f;
    cv->angAccumEuler.z = 0.0f;
    cv->primaryWeaponAnchor = 0;
    cv->laser_cooldown = 0.0f;
    cv->laser_cooldown_base = 0.25f;
    cv->laser_cooldown_dual_or_quad = 0.5f;
    cv->field_170 = 0.0f;
    cv->field_174 = 0.25f;
    yv->target_msg_id = (uint16_t)-1;
    yv->turret_yaw_target = 0.0f;
    yv->turret_yaw_cur = 0.0f;
    yv->gun_part = object_FindPartByName_471C50(&cv->inst->header, TPGN_TRN_5EA7DC, &yv->gun_tn);
    if ( !yv->gun_part )
        _assert(YV_GUN_TN_NEQ_NULL_5EA814, YWING_C_5EA7E8, 139);
    craft_ConfigureFlightModel_419F00(1.6875f, 2.25f, 3.375f, 0.375f, 0.1125f, 0.075000003f, cv);
}

void __cdecl ywing_TickFlight_425D50(struct ywing_vars *yv, float dt)
{
    float speedDecelStep;   /* [ebp-18h] */
    float speedAccelStep;   /* [ebp-14h] */
    float throttle;         /* [ebp-10h] BYREF */
    struct craft_state *cv; /* [ebp-Ch] */
    float throttleAccum;    /* [ebp-8h] BYREF */
    float accelScale;       /* [ebp-4h] */

    cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
    throttleAccum = 0.28125f;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        throttle = cv->targetSpeed;
        if ( !controller_IsEventActive_46833E(yv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(yv->cv_slot, KEYFN_THRUST) )
            craft_InterpolateThrottle_419FB3(&throttle, &throttleAccum, 0, dt);
        /* 0x425DF2: brake only without thrust; the accumulator change is never read. */
        if ( controller_IsEventActive_46833E(yv->cv_slot, KEYFN_BRAKES)
          && !controller_IsEventActive_46833E(yv->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle - 0.1125f;
            throttleAccum = throttleAccum - 0.375f;
        }
        /* 0x425E29 test ah,1: less-than or unordered. */
        if ( !(throttle >= 1.6875f) )
            throttle = 1.6875f;
        if ( controller_IsEventActive_46833E(yv->cv_slot, KEYFN_THRUST) )
        {
            throttle = throttle + 0.075000003f;
            throttleAccum = throttleAccum + 0.375f;
        }
        if ( (craft_ClassifyThrottleAxis_41A148() > 0 && !controller_IsEventActive_46833E(yv->cv_slot, KEYFN_BRAKES))
          || controller_IsEventActive_46833E(yv->cv_slot, KEYFN_THRUST) )
        {
            if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_OFF )
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.0f);
        }
        else if ( trails_GetTrailFxMode_41EEE1(0) == TRAILS_FX_PRIMARY_A )
        {
            /* 0x425EDB test ah,40h: equal or unordered. */
            float fxTimer = trails_GetTrailFxTimer_41EEF7(0);
            if ( !(fxTimer < 0.0f || fxTimer > 0.0f) )
                trails_SetTrailFxParams_41EEB3(0, TRAILS_FX_PRIMARY_A, 0.5f);
        }
        if ( throttle > 3.375f )
            throttle = 3.375f;
        craft_TickThrottleFfAndPitch_41A183(throttle, cv->velMag, 1.0f, 1, 0);
        cv->targetSpeed = throttle;
        speedAccelStep = cv->speedAccelStep;
        /* 0x425F50 test ah,41h: less-or-equal or unordered. */
        if ( !(throttle - cv->velMag > speedAccelStep) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag + speedAccelStep;
        speedDecelStep = cv->speedDecelStep;
        /* 0x425FAB test ah,41h after fcompp(-step, diff): -step <= diff or unordered. */
        if ( !(-speedDecelStep > throttle - cv->velMag) )
            cv->velMag = throttle;
        else
            cv->velMag = cv->velMag - speedDecelStep;
    }
    craft_IntegrateFrame_40ECCE(cv, dt);
    throttleAccum = 0.28125f;
    /* 0x425FFC: dead store, overwritten with 1.0 before the camera call. */
    accelScale = (cv->velMag - 1.6875f) / 5.0625f + 1.0f;
    accelScale = 1.0f;
    camera_TickFollowInterpForAnchor_46127B(
        yv->cv_slot,
        throttleAccum,
        0.28125f,
        &world_CraftSlots_704D40[yv->cv_slot].cv.matrixSlot,
        accelScale,
        dt);
}

void __cdecl ywing_FireSingleLaser_426055(struct ywing_vars *yv, char anchorIdx, math_vec3 *outPos)
{
    struct craft_state *cv; /* [ebp-34h] */
    math_pose muzzleXform;  /* [ebp-30h] BYREF */

    cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
    object_GetAnchorTransform_471F3F(cv->inst, aA_2, anchorIdx & 1, &muzzleXform.position, 0, 0);
    if ( viewport_States_705000[yv->cv_slot].activeCamera->subtype == 3 )
        craft_OffsetPositionInCraftFrame_40E38B(&muzzleXform.position, &ywing_MuzzleOffsets_5EA798[anchorIdx & 1], cv);
    weapons_SpawnProjectile_4C3D33(
        WPN_TYPE_LASER_BASIC,
        cv->msgObjectId,
        &muzzleXform,
        &ywing_LaserSpawnScale_5EA760,
        1,
        12.5f,
        cv->laserPowerScale);
    pcCifr_PlayEffect_4DE1DD(8u, -1, -1, -1, 0);
    *outPos = muzzleXform.position;
}

void __cdecl ywing_AimGunTurret_426126(struct craft_state *craftAxes, struct ywing_vars *yv, float dt)
{
    double pitchDegRaw;           /* st7 */
    float sinYaw;                 /* [ebp-C8h] */
    math_vec3 targetDir;          /* [ebp-C4h] BYREF */
    float pitchDeg;               /* [ebp-B8h] */
    float horizLen;               /* [ebp-B4h] */
    math_matrix4x3 invCraftMtx;   /* [ebp-B0h] BYREF */
    math_vec3 muzzleLocal;        /* [ebp-80h] BYREF */
    float targetDirY;             /* [ebp-74h] */
    math_pose muzzleXform;        /* [ebp-70h] BYREF */
    math_vec3 targetLeadPos;      /* [ebp-40h] BYREF */
    uint16_t targetId;            /* [ebp-34h] */
    math_matrix4x3 craftMtx;      /* [ebp-30h] BYREF */

    targetId = craft_AcquireTargetForward_40C8FC(
                   &craftAxes->pose,
                   &targetLeadPos,
                   yv->target_msg_id,
                   11.0f,
                   0.96499997f,
                   10.0f);
    if ( targetId == 0xFFFF )
    {
        yv->turret_yaw_target = 0.0f;
        pitchDeg = 0.0f;
    }
    else
    {
        yv->target_msg_id = targetId;
        math_BuildMatrix4x3FromPose_46F260(&craftMtx, &craftAxes->pose, 1.0f);
        math_InvertMatrix4x3_568400(&invCraftMtx, &craftMtx);
        object_GetAnchorTransform_471F3F(craftAxes->inst, SCND_5EA82C, 0, &muzzleXform.position, 0, 0);
        if ( viewport_States_705000[yv->cv_slot].activeCamera->subtype == 3 )
            craft_OffsetPositionInCraftFrame_40E38B(&muzzleXform.position, &ywing_SecondaryMuzzleOffset_5EA7C0, craftAxes);
        math_TransformPoint_568950(&invCraftMtx, &targetLeadPos, &targetDir);
        math_TransformPoint_568950(&invCraftMtx, &muzzleXform.position, &muzzleLocal);
        targetDir.x = targetDir.x - muzzleLocal.x;
        targetDir.y = targetDir.y - muzzleLocal.y;
        targetDir.z = targetDir.z - muzzleLocal.z;
        math_Vec3Normalize_568A80(&targetDir);
        targetDirY = targetDir.y;
        targetDir.y = 0.0f;
        horizLen = (float)math_Vec3Normalize_568A80(&targetDir);
        sinYaw = (float)math_Vec3Dot_568B00(&targetDir, &ywing_LocalXAxis_5EA7B0);
        /* 0x42628F fmul dword flt_5BF910: the radians-to-degrees factor is a float. */
        yv->turret_yaw_target = (float)(math_Asin_568020(sinYaw) * 57.295776f);
        /* 0x4262A6 test ah,1: less-than or unordered. */
        if ( !(targetDirY >= 0.0f) )
        {
            pitchDegRaw = math_Acos_568110(horizLen) * 57.295776f;
            /* 0x4262BD fst rounds into pitchDeg; the 22.5 test uses the unrounded value. */
            pitchDeg = (float)pitchDegRaw;
            if ( pitchDegRaw > 22.5 )
                pitchDeg = 22.5f;
        }
        else
        {
            pitchDeg = 0.0f;
        }
    }
    /* 0x42630A test ah,1: slew up when below the target or unordered. */
    if ( !(yv->turret_yaw_cur >= yv->turret_yaw_target) )
    {
        yv->turret_yaw_cur = 15.0f * dt + yv->turret_yaw_cur;
        if ( yv->turret_yaw_cur > yv->turret_yaw_target )
            yv->turret_yaw_cur = yv->turret_yaw_target;
    }
    else
    {
        yv->turret_yaw_cur = yv->turret_yaw_cur - 15.0f * dt;
        /* 0x426368 test ah,1: less-than or unordered. */
        if ( !(yv->turret_yaw_cur >= yv->turret_yaw_target) )
            yv->turret_yaw_cur = yv->turret_yaw_target;
    }
    ywing_ComposeGunMatrix_4263A1(yv->gun_part, yv->gun_tn, yv->turret_yaw_cur, pitchDeg);
}

void __cdecl ywing_ComposeGunMatrix_4263A1(struct object_part *part, struct hob_node *node,
                                           float yawDeg, float pitchDeg)
{
    float negX;        /* [ebp-10h] */
    float sumX;        /* [ebp-10h] */
    float negY;        /* [ebp-Ch] */
    float sumY;        /* [ebp-Ch] */
    float negZ;        /* [ebp-8h] */
    float sumZ;        /* [ebp-8h] */
    math_matrix4x3 *m; /* [ebp-4h] */

    m = &part->matrix;
    math_SetIdentity_568550(&part->matrix);
    if ( (node->flags & 1) != 0 )
    {
        negZ = -node->translate.z;
        negY = -node->translate.y;
        negX = -node->translate.x;
        math_TranslateMatrix_568580(m, negX, negY, negZ);
    }
    if ( (node->flags & 2) != 0 )
        math_ScaleMatrix_5685F0(m, node->scale.x, node->scale.y, node->scale.z);
    if ( (node->flags & 4) != 0 )
        math_RotateMatrixByQuat_5690D0(m, &node->quat);
    math_RotateMatrixX_5686B0(m, pitchDeg);
    math_RotateMatrixY_568790(m, yawDeg);
    if ( (node->flags & 8) != 0 && (node->flags & 1) != 0 )
    {
        sumZ = node->altTranslate.z + node->translate.z;
        sumY = node->altTranslate.y + node->translate.y;
        sumX = node->altTranslate.x + node->translate.x;
        math_TranslateMatrix_568580(m, sumX, sumY, sumZ);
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

void __cdecl ywing_TickSecondary_42650D(struct ywing_vars *yv, float dt)
{
    char fireSecondaryEvent;        /* al */
    char specialEvent;              /* al */
    uint16_t subscriberMsgId;       /* pushed arg */
    uint16_t subscriberMsgId2;      /* pushed arg */
    struct craft_state *cv;         /* [ebp-18h] */
    struct cockpit_state *cockpit;  /* [ebp-14h] */
    uint16_t lockTargetId;          /* [ebp-10h] BYREF */
    math_vec3 muzzlePos;            /* [ebp-Ch] BYREF */

    cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
    cockpit = (struct cockpit_state *)message_GetById_46E422(
                  world_CraftSlots_704D40[cv->worldSlot].cv.cockpitMsgId)->vars;
    if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 1) != 0 )
    {
        /* 0x426586 test ah,41h jnz fire: less-or-equal or unordered. */
        if ( !(cv->laser_cooldown > 0.0f) )
        {
            if ( controller_IsEventActive_46833E(yv->cv_slot, KEYFN_FIRE_MAIN) )
            {
                if ( world_CraftSlots_704D40[yv->cv_slot].cv.laser_fire_mode == CRAFT_LASER_FIRE_DUAL )
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_dual_or_quad;
                    ywing_FireSingleLaser_426055(yv, (char)cv->primaryWeaponAnchor, &muzzlePos);
                    ywing_FireSingleLaser_426055(yv, (char)(cv->primaryWeaponAnchor + 1), &muzzlePos);
                    cv->primaryWeaponAnchor ^= 2u;
                }
                else
                {
                    cv->laser_cooldown = cv->laser_cooldown + cv->laser_cooldown_base;
                    ywing_FireSingleLaser_426055(yv, (char)cv->primaryWeaponAnchor, &muzzlePos);
                    cv->primaryWeaponAnchor = (uint16_t)((cv->primaryWeaponAnchor + 1) & 1);
                }
                /* 0x426697: one fire sound per trigger, at the last bolt's muzzle. */
                snd_PlayOneShot3D_58A6E3(0, &muzzlePos, &cv->pose.velocity, 20.0f, 0.2f, 0, 2, 0x5Au, 0x28u);
            }
        }
        else
        {
            cv->laser_cooldown = cv->laser_cooldown - dt;
        }
        subscriberMsgId = cv->msgObjectId;
        fireSecondaryEvent = (char)controller_IsEventActive_46833E(yv->cv_slot, KEYFN_FIRE_SECONDARY);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(
                 0,
                 dt,
                 &cv->pose,
                 cv->inst,
                 fireSecondaryEvent,
                 &lockTargetId,
                 subscriberMsgId) )
        {
            weapons2_FireSecondaryWeaponProjectile_423BF6(
                0,
                cv->msgObjectId,
                &cv->pose,
                cv->inst,
                cv->secondaryWeaponType,
                cv->primaryWeaponAnchor,
                lockTargetId);
            /* 0x42675C: cockpit camera shakes the cockpit for 2 s. */
            if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3 )
                cockpit->damageShakeTimer = 2.0f;
            pcCifr_PlayEffect_4DE1DD(9u, -1, -1, -1, 0);
        }
        subscriberMsgId2 = cv->msgObjectId;
        specialEvent = (char)controller_IsEventActive_46833E(yv->cv_slot, KEYFN_SPECIAL);
        if ( weapons2_TickSecondaryWeaponFire_4218B4(1u, dt, &cv->pose, cv->inst, specialEvent, &lockTargetId, subscriberMsgId2) )
        {
            weapons2_FireSecondaryWeaponProjectile_423BF6(
                1u,
                cv->msgObjectId,
                &cv->pose,
                cv->inst,
                SECWPN_ION_CANNON,
                cv->primaryWeaponAnchor,
                lockTargetId);
            pcCifr_PlayEffect_4DE1DD(5u, -1, -1, -1, 0);
        }
        if ( controller_IsEventActive_46833E(yv->cv_slot, KEYFN_FIRE_MODE) )
        {
            cv->laser_fire_mode ^= 1u;
            cv->primaryWeaponAnchor = 0;
        }
    }
    ywing_AimGunTurret_426126(cv, yv, dt);
    trails_TickFrame_41EF0D(0, dt);
}

int __cdecl ywing_HandleMessage_42685F(struct message_object *message, uint16_t eventType, void *data)
{
    int slotIdx;                /* eax */
    uint16_t respawnFlags;      /* dx */
    struct craft_engine_sound_initData initData; /* [ebp-10h] BYREF */
    struct craft_state *cv;     /* [ebp-Ch] */
    struct ywing_vars *yv;      /* [ebp-8h] */
    uint16_t stateBits;         /* [ebp-4h] */
    struct view_render_context *renderCtx;
    struct damage_event *collisionEvent;

    yv = message->vars;
    if ( eventType != MSG_EVENT_DESTROY && (l3d_VisibilityFlags_704D24 & 4) != 0 )
        return 1;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            /* data: float craft slot (ftol truncation at each read). */
            yv = gsys_Malloc_5846F0(0x18u, 0);
            message->vars = yv;
            if ( !yv )
                _assert(YV_NEQ_NULL_5EA860, YWING_C_5EA834, 541);
            cv = &world_CraftSlots_704D40[(int32_t)(*(float *)data)].cv;
            cv->inst = object_LookupAndAllocInstance_4706D7(YWING_5EA86C);
            if ( !cv->inst )
                _assert(CV_INST_NEQ_NULL_5EA8A0, YWING_C_5EA874, 551);
            cv->msgObjectId = message->Id;
            message->target = cv->inst;
            message->positionPtr = &cv->pose.position;
            /* 0x426971 test ah,1: less-than or unordered. */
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
            ywing_BeginSession_425A80(yv, slotIdx, stateBits);
            weapons2_InitSecondaryWeaponSlot_4212A0(1u, SECWPN_ION_CANNON, 0xFFu, 0);
            cv->secondaryWeaponType = weapons2_InitSecondaryWeaponSlotFromLoadout_42165B(0);
            trails_BindDescriptor_41E8E7(cv, 0, &ywing_TrailDescriptor_5EA790);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[1], message);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], message);
            cv->shadow = shadows_AllocState_48785B(0.15000001f, 0.30000001f, 3);
            initData.msgTargetId = message->Id;
            initData.craftType = cv->craftType;
            message_NewObject_46DB96((osq_message_callback_cast)craft_EngineSoundHandler_414510, &initData, MSG_OMEM_SMALL, 0x64u);
            message_NewObject_46DB96((osq_message_callback_cast)craftFx_GlowEmitterHandler_4155DF, &message->Id, MSG_OMEM_SMALL, 0x64u);
            break;
        case MSG_EVENT_DESTROY:
            cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
            pcCifr_LoadEffectSet_4DE0E0(-1);
            craft_EndPlayerSession_40E450(cv);
            gsys_free_584960(cv->shadow);
            object_DisposeInstance_4710E0(&cv->inst->header);
            weapons2_ShutdownSecondaryWeapons_423B20();
            trails_FreeBuffers_41EE5A(0);
            break;
        case MSG_EVENT_TICK:
            /* data: float dt. */
            ywing_TickFlight_425D50(yv, *(float *)data);
            ywing_TickSecondary_42650D(yv, *(float *)data);
            break;
        case MSG_EVENT_RENDER:
            renderCtx = (struct view_render_context *)data;
            cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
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
            cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
            craft_HandleCollision_413AD6(cv, collisionEvent);
            if ( collisionEvent->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(collisionEvent->projectileMsgId);
            break;
        case MSG_EVENT_RESPAWN:
            cv = &world_CraftSlots_704D40[yv->cv_slot].cv;
            cv->stateFlags &= ~0x20u;
            respawnFlags = cv->stateFlags;
            LOBYTE(respawnFlags) = (uint8_t)(respawnFlags | 0x40);
            cv->stateFlags = respawnFlags;
            cv->phaseTimer = 2.0f;
            craft_PlaceAtSpawnPoint_40E765(cv, &cv->pose.position);
            ywing_BeginSession_425A80(yv, cv->worldSlot, 0x40u);
            weapons2_SoftResetSecondaryWeapons_421821();
            trails_ResetSlot_41E852(0);
            break;
        default:
            return 1;
    }
    return 1;
}
