/**
 * @file weapons2_fire.c
 * @brief Secondary-weapon trigger state machine, lock-on cone search, bomb
 *        impact prediction and projectile spawning.
 *
 * Functions: weapons2_TickSecondaryWeaponFire_4218B4,
 * weapons2_AcquireTargetInCone_42268F, weapons2_PredictBombImpact_42292C,
 * weapons2_FireSecondaryWeaponProjectile_423BF6.
 *
 * Floating-point compares follow the x87 sequences of the original
 * (fcomp + fnstsw + test ah,1 / test ah,41h): where the original takes a
 * branch for "less than or unordered", the port writes the negated
 * opposite compare (e.g. !(x >= y)) so a NaN operand takes the same branch.
 * Every constant is a float pool entry in the original, so all literals are
 * float literals; where the original compares an unrounded x87 result
 * against a constant before storing it to a float, the port keeps the
 * value in a double.
 *
 * Original source file: weapons2.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/weapons2_internal.h"

char __cdecl weapons2_TickSecondaryWeaponFire_4218B4(
        uint8_t slot,
        float dt,
        math_pose *craftPose,
        struct object_simple_instance *instance,
        char fireBtnPressed,
        uint16_t *outTargetId,
        uint16_t subscriberMsgId)
{
    struct weapons2_secondary_weapon_slot *slotState;
    struct message_object *lockedObj;
    math_vec3 *lockedObjPos;
    unsigned int voiceId;
    double ionChargeFracRaw;
    uint16_t pitch14;
    uint8_t ionSubstate;
    uint8_t simpleSubstate;
    uint16_t acquiredTargetId;
    uint8_t outCategoryIdx;
    uint8_t fired;
    uint8_t weaponsBlocked;
    float ionChargeFrac;
    math_vec3 outPosition;

    slotState = &weapons2_SecondaryWeaponSlots_707AE0[slot];
    fired = 0;
    slotState->activeFlag = (loadsave_Flags_70423C[0] & 0x100) != 0;
    if ( world_GetCraftSelectedCraftIdx_4D9D56(0) || xwing_AreSFoilsNotClosed_424410(0) )
    {
        /* usable: HUD fades in */
        if ( !(slotState->fadeAlpha >= 1.0f) )
        {
            slotState->fadeAlpha = 4.0f * dt + slotState->fadeAlpha;
            if ( slotState->fadeAlpha > 1.0f )
                slotState->fadeAlpha = 1.0f;
        }
        weaponsBlocked = 0;
    }
    else
    {
        /* blocked (X-wing with closed S-foils): HUD fades out */
        if ( slotState->fadeAlpha > 0.0f )
        {
            slotState->fadeAlpha = slotState->fadeAlpha - 4.0f * dt;
            if ( !(slotState->fadeAlpha >= 0.0f) )
                slotState->fadeAlpha = 0.0f;
        }
        weaponsBlocked = 1;
    }
    switch ( slotState->weaponType )
    {
        case SECWPN_ION_CANNON:
            ionSubstate = slotState->substate;
            if ( ionSubstate )
            {
                if ( ionSubstate == 1 )
                {
                    slotState->ionChargeTime = slotState->ionChargeTime + dt;
                    /* fraction = min(t/3 + 0.1, 1); the clamp tests the unrounded sum */
                    ionChargeFracRaw = (double)slotState->ionChargeTime / 3.0f + 0.1f;
                    ionChargeFrac = (float)ionChargeFracRaw;
                    if ( ionChargeFracRaw > 1.0 )
                        ionChargeFrac = 1.0f;
                    if ( fireBtnPressed && !weaponsBlocked )
                    {
                        snd_Update3DSource_58A620(&slotState->ionChargeSound, &craftPose->position,
                                                  &craftPose->velocity, 0x64u);
                        pitch14 = (uint16_t)(int32_t)(16383.0f * ionChargeFrac);
                        voiceId = (unsigned int)snd_GetVoiceId_58AE40(&slotState->ionChargeSound);
                        snd_BroadcastPitchWheel14Locked_58F4A0(voiceId, pitch14);
                    }
                    else
                    {
                        snd_StopSource_58ADA8(&slotState->ionChargeSound);
                        slotState->soundActive = 0;
                        if ( weaponsBlocked )
                        {
                            slotState->substate = 2;
                        }
                        else
                        {
                            slotState->substate = 0;
                            if ( slotState->ionChargeTime > 0.0f )
                                fired = 1;
                        }
                    }
                }
                else if ( ionSubstate == 2 && !fireBtnPressed )
                {
                    slotState->substate = 0;
                }
            }
            else if ( fireBtnPressed )
            {
                if ( !slotState->ammo || weaponsBlocked )
                {
                    snd_KeyOnPageLocked_58EE59(103, 90, 0x40u);
                    slotState->substate = 2;
                }
                else
                {
                    slotState->substate = 1;
                    slotState->ionChargeTime = 0.0f;
                    /* ion charge hum: sound 58, flags 7, maxDist 18, falloff 0.2, volume 100..60 */
                    snd_PlayOneShot3D_58A6E3(&slotState->ionChargeSound, &craftPose->position,
                                             &craftPose->velocity, 18.0f, 0.2f, 7, 58, 0x64u, 0x3Cu);
                    voiceId = (unsigned int)snd_GetVoiceId_58AE40(&slotState->ionChargeSound);
                    snd_BroadcastPitchWheel14Locked_58F4A0(voiceId, 0);
                    slotState->soundActive = 1;
                }
            }
            break;
        case SECWPN_MISSILE:
        case SECWPN_TORP_HVY:
        case SECWPN_CLUSTER:
        case SECWPN_CLUSTER_HOMING:
            simpleSubstate = slotState->substate;
            if ( simpleSubstate )
            {
                if ( simpleSubstate == 1 && !fireBtnPressed )
                    slotState->substate = 0;
            }
            else if ( fireBtnPressed )
            {
                if ( !slotState->ammo || weaponsBlocked )
                    snd_KeyOnPageLocked_58EE59(103, 90, 0x40u);
                else
                    fired = 1;
                slotState->substate = 1;
            }
            break;
        case SECWPN_MISSILE_SEEK:
        case SECWPN_TORP_HVY_SEEK:
            switch ( slotState->substate )
            {
                case 0u:
                    if ( fireBtnPressed )
                    {
                        if ( !slotState->ammo || weaponsBlocked )
                        {
                            snd_KeyOnPageLocked_58EE59(103, 90, 0x40u);
                            slotState->substate = 4;
                        }
                        else
                        {
                            /* OPENING: 0.5 s, ramp 0 -> 190 */
                            slotState->substate = 1;
                            slotState->rampLevel = 0;
                            slotState->phaseTimer = 0.5f;
                            slotState->buttonEdgeFlag = 0;
                            slotState->openElapsed = 0.0f;
                        }
                    }
                    break;
                case 1u:
                    if ( weaponsBlocked )
                        goto seekClose;
                    slotState->openElapsed = slotState->openElapsed + dt;
                    slotState->phaseTimer = slotState->phaseTimer - dt;
                    if ( !(slotState->phaseTimer > 0.0f) )
                    {
                        /* ramp complete -> SEEKING without a lock */
                        slotState->rampLevel = 190;
                        slotState->substate = 2;
                        slotState->lockedTargetMsgId = 0xFFFF;
                        slotState->lockOnActive = 0;
                        slotState->subscriptionMsgId = 0xFFFF;
                    }
                    else
                    {
                        slotState->rampLevel = (uint8_t)(190 - (int32_t)(190.0f * slotState->phaseTimer / 0.5f));
                        if ( slotState->fireOnReleaseFlag )
                        {
                            if ( fireBtnPressed )
                                break;
                            slotState->buttonEdgeFlag = 1;
                            goto seekClose;
                        }
                        if ( !fireBtnPressed )
                        {
                            slotState->buttonEdgeFlag = 1;
                            break;
                        }
                        if ( slotState->buttonEdgeFlag )
                        {
                            slotState->buttonEdgeFlag = 0;
                            /* second press within 0.42 s: unguided shot */
                            if ( !(slotState->openElapsed >= 0.42f) )
                            {
                                fired = 1;
                                slotState->unguidedShotFlag = 1;
                            }
seekClose:
                            slotState->substate = 3;
                            slotState->phaseTimer = 0.5f - slotState->phaseTimer;
                            break;
                        }
                    }
                    break;
                case 2u:
                    if ( weaponsBlocked )
                    {
                        if ( slotState->lockOnActive )
                            message_ReleaseSubscription_46E945(slotState->subscriptionMsgId);
                        slotState->lockOnActive = 0;
                        slotState->lockedTargetMsgId = 0xFFFF;
                        slotState->substate = 3;
                        slotState->phaseTimer = 0.5f;
                        break;
                    }
                    acquiredTargetId = weapons2_AcquireTargetInCone_42268F(
                                           craftPose,
                                           slotState->lockedTargetMsgId,
                                           &outPosition,
                                           slotState,
                                           &outCategoryIdx,
                                           dt);
                    if ( !slotState->lockOnActive )
                    {
                        if ( acquiredTargetId == 0xFFFF || acquiredTargetId != slotState->lockedTargetMsgId )
                        {
                            slotState->lockOnTimer = 0.8f;
                            slotState->lockedTargetMsgId = acquiredTargetId;
                        }
                        else
                        {
                            slotState->lockOnTimer = slotState->lockOnTimer - dt;
                            if ( !(slotState->lockOnTimer >= 0.0f) )
                            {
                                slotState->lockOnActive = 1;
                                slotState->lockTargetPos = outPosition;
                                slotState->lockOnTimer = 2.5f;
                                slotState->subscriptionMsgId =
                                    message_Subscribe_46E8D2(subscriberMsgId, slotState->lockedTargetMsgId);
                                /* The category index is 0..3 (four-entry list), so the
                                 * sound-105 branch is unreachable. */
                                if ( outCategoryIdx < 4u )
                                    snd_KeyOnPageLocked_58EE59(104, 110, 0xFFu);
                                else
                                    snd_KeyOnPageLocked_58EE59(105, 110, 0xFFu);
                            }
                        }
                        goto seekFire;
                    }
                    if ( acquiredTargetId != slotState->lockedTargetMsgId )
                    {
                        /* locked target left the cone: grace while the subscription resolves */
                        slotState->lockOnTimer = slotState->lockOnTimer - dt;
                        if ( slotState->lockOnTimer >= 0.0f )
                        {
                            if ( message_GetSubscriptionTarget_46EACF(slotState->subscriptionMsgId) != 0xFFFF )
                            {
                                lockedObj = message_GetById_46E422(slotState->lockedTargetMsgId);
                                if ( lockedObj )
                                {
                                    if ( lockedObj->target )
                                    {
                                        raytest_GetWorldBoundingCenter_466142(lockedObj->target, &slotState->lockTargetPos);
                                    }
                                    else
                                    {
                                        lockedObjPos = lockedObj->positionPtr;
                                        slotState->lockTargetPos.x = lockedObjPos->x;
                                        slotState->lockTargetPos.y = lockedObjPos->y;
                                        slotState->lockTargetPos.z = lockedObjPos->z;
                                    }
                                }
                                goto seekFire;
                            }
                            slotState->lockOnTimer = 0.8f;
                        }
seekDropLock:
                        slotState->lockOnActive = 0;
                        slotState->lockedTargetMsgId = 0xFFFF;
                        message_ReleaseSubscription_46E945(slotState->subscriptionMsgId);
                        goto seekFire;
                    }
                    slotState->lockTargetPos = outPosition;
                    slotState->lockOnTimer = 2.5f;
                    if ( message_GetSubscriptionTarget_46EACF(slotState->subscriptionMsgId) == 0xFFFF )
                    {
                        slotState->lockOnTimer = 0.8f;
                        goto seekDropLock;
                    }
seekFire:
                    if ( slotState->fireOnReleaseFlag )
                    {
                        if ( fireBtnPressed )
                            break;
                        goto seekShoot;
                    }
                    if ( !fireBtnPressed )
                    {
                        slotState->buttonEdgeFlag = 1;
                        break;
                    }
                    if ( slotState->buttonEdgeFlag )
                    {
                        slotState->buttonEdgeFlag = 0;
seekShoot:
                        /* without a lock the press only closes the reticle */
                        if ( slotState->lockOnActive )
                        {
                            fired = 1;
                            *outTargetId = slotState->lockedTargetMsgId;
                            message_ReleaseSubscription_46E945(slotState->subscriptionMsgId);
                        }
                        slotState->lockOnActive = 0;
                        slotState->lockedTargetMsgId = 0xFFFF;
                        slotState->substate = 3;
                        slotState->phaseTimer = 0.5f;
                    }
                    break;
                case 3u:
                    /* CLOSING: ramp 190 -> 0; a press reopens when ammo is left */
                    slotState->phaseTimer = slotState->phaseTimer - dt;
                    if ( !(slotState->phaseTimer > 0.0f) )
                    {
                        slotState->rampLevel = 0;
                        slotState->substate = 0;
                        break;
                    }
                    slotState->rampLevel = (uint8_t)(int32_t)(190.0f * slotState->phaseTimer / 0.5f);
                    if ( weaponsBlocked )
                        break;
                    if ( slotState->fireOnReleaseFlag )
                    {
                        if ( !fireBtnPressed )
                            break;
                    }
                    else
                    {
                        if ( !fireBtnPressed )
                        {
                            slotState->buttonEdgeFlag = 1;
                            break;
                        }
                        if ( !slotState->buttonEdgeFlag )
                            break;
                        slotState->buttonEdgeFlag = 0;
                    }
                    if ( slotState->ammo )
                    {
                        slotState->substate = 1;
                        slotState->phaseTimer = 0.5f;
                    }
                    break;
                case 4u:
                    /* DENIED: back to idle on release */
                    if ( !fireBtnPressed )
                        slotState->substate = 0;
                    break;
                default:
                    break;
            }
            break;
        case SECWPN_BOMB:
            switch ( slotState->substate )
            {
                case 0u:
                    if ( fireBtnPressed )
                    {
                        if ( !slotState->ammo || weaponsBlocked )
                        {
                            snd_KeyOnPageLocked_58EE59(103, 90, 0x40u);
                            slotState->substate = 4;
                        }
                        else if ( craftPose->axisY.y > 0.0f )
                        {
                            /* opens only while axisY.y > 0; no buzz otherwise */
                            slotState->substate = 1;
                            slotState->rampLevel = 0;
                            slotState->phaseTimer = 0.5f;
                            slotState->buttonEdgeFlag = 0;
                        }
                    }
                    break;
                case 1u:
                    if ( weaponsBlocked )
                        goto bombCloseRemaining;
                    slotState->phaseTimer = slotState->phaseTimer - dt;
                    if ( !(slotState->phaseTimer > 0.0f) )
                    {
                        slotState->rampLevel = 200;
                        slotState->substate = 2;
                    }
                    else
                    {
                        slotState->rampLevel = (uint8_t)(200 - (int32_t)(200.0f * slotState->phaseTimer / 0.5f));
                    }
                    slotState->impactPredicted =
                        (uint8_t)weapons2_PredictBombImpact_42292C(&slotState->lockTargetPos, craftPose, instance);
                    if ( slotState->fireOnReleaseFlag )
                    {
                        if ( !fireBtnPressed )
                        {
                            fired = 1;
                            goto bombCloseRemaining;
                        }
                    }
                    else if ( fireBtnPressed )
                    {
                        if ( slotState->buttonEdgeFlag )
                        {
                            slotState->buttonEdgeFlag = 0;
                            fired = 1;
                            goto bombCloseRemaining;
                        }
                    }
                    else
                    {
                        slotState->buttonEdgeFlag = 1;
                    }
                    if ( craftPose->axisY.y > 0.0f )
                        break;
bombCloseRemaining:
                    /* fired, blocked, or axisY.y <= 0 (or NaN): close */
                    slotState->substate = 3;
                    slotState->phaseTimer = 0.5f - slotState->phaseTimer;
                    break;
                case 2u:
                    slotState->impactPredicted =
                        (uint8_t)weapons2_PredictBombImpact_42292C(&slotState->lockTargetPos, craftPose, instance);
                    if ( weaponsBlocked )
                        goto bombCloseFull;
                    if ( slotState->fireOnReleaseFlag )
                    {
                        if ( !fireBtnPressed )
                        {
                            fired = 1;
                            goto bombCloseFull;
                        }
                    }
                    else if ( fireBtnPressed )
                    {
                        if ( slotState->buttonEdgeFlag )
                        {
                            slotState->buttonEdgeFlag = 0;
                            fired = 1;
                            goto bombCloseFull;
                        }
                    }
                    else
                    {
                        slotState->buttonEdgeFlag = 1;
                    }
                    if ( craftPose->axisY.y > 0.0f )
                        break;
bombCloseFull:
                    slotState->substate = 3;
                    slotState->phaseTimer = 0.5f;
                    break;
                case 3u:
                    slotState->phaseTimer = slotState->phaseTimer - dt;
                    if ( !(slotState->phaseTimer > 0.0f) )
                    {
                        /* end of closing: idle, or DENIED while the button is still held */
                        slotState->rampLevel = 0;
                        slotState->substate = fireBtnPressed != 0 ? 4 : 0;
                    }
                    else
                    {
                        slotState->rampLevel = (uint8_t)(int32_t)(200.0f * slotState->phaseTimer / 0.5f);
                    }
                    slotState->impactPredicted =
                        (uint8_t)weapons2_PredictBombImpact_42292C(&slotState->lockTargetPos, craftPose, instance);
                    if ( weaponsBlocked || !slotState->ammo || !(craftPose->axisY.y > 0.0f) )
                        break;
                    if ( slotState->fireOnReleaseFlag )
                    {
                        if ( !fireBtnPressed )
                            break;
                    }
                    else
                    {
                        if ( !fireBtnPressed )
                        {
                            slotState->buttonEdgeFlag = 1;
                            break;
                        }
                        if ( !slotState->buttonEdgeFlag )
                            break;
                        slotState->buttonEdgeFlag = 0;
                    }
                    slotState->substate = 1;
                    slotState->phaseTimer = 0.5f;
                    break;
                case 4u:
                    if ( !fireBtnPressed )
                        slotState->substate = 0;
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
    /* one round per shot; ammo 0xFF = unlimited */
    if ( slotState->ammo != 255 && fired && slotState->ammo )
        --slotState->ammo;
    return (char)fired;
}

uint16_t __cdecl weapons2_AcquireTargetInCone_42268F(
        math_pose *aimPose,
        uint16_t currentTargetId,
        math_vec3 *outPosition,
        struct weapons2_secondary_weapon_slot *slotState,
        uint8_t *outCategoryIdx,
        float dt)
{
    long double distRaw;
    uint16_t bestId;
    math_vec3 bestPos = {0};
    struct message_object *obj;
    uint16_t id;
    int categoryIdx;
    uint8_t currentInCone;
    uint8_t bestCategoryIdx = 0;
    float dist;
    math_vec3 currentPos = {0};
    math_vec3 toTarget;
    uint8_t currentCategoryIdx = 0;
    float bestDist = 0.0f;
    uint16_t iterState[4];
    math_vec3 targetPos;

    bestId = 0xFFFF;
    currentInCone = 0;
    for ( categoryIdx = 0; weapons2_TargetCategoryList_5EA418[categoryIdx] != 0xFFFF; ++categoryIdx )
    {
        for ( id = message_FirstByCategory_46E464(message_GroupIds_7071A0[weapons2_TargetCategoryList_5EA418[categoryIdx]],
                                                  iterState);
              id != 0xFFFF;
              id = message_NextByCategory_46E537(iterState) )
        {
            obj = message_GetById_46E422(id);
            if ( (obj->flagWord & 0x100) == 0 )
            {
                if ( obj->target )
                    raytest_GetWorldBoundingCenter_466142(obj->target, &targetPos);
                else
                    targetPos = *obj->positionPtr;
                toTarget.x = targetPos.x - aimPose->position.x;
                toTarget.y = targetPos.y - aimPose->position.y;
                toTarget.z = targetPos.z - aimPose->position.z;
                /* the 0 test uses the unrounded length, the 20 test the float one */
                distRaw = math_Vec3Length_568A50(&toTarget);
                dist = (float)distRaw;
                if ( distRaw > 0.0 && dist < 20.0f )
                {
                    toTarget.x = toTarget.x / dist;
                    toTarget.y = toTarget.y / dist;
                    toTarget.z = toTarget.z / dist;
                    if ( math_Vec3Dot_568B00(&toTarget, &aimPose->axisX) > 0.985f )
                    {
                        if ( id == currentTargetId )
                        {
                            currentInCone = 1;
                            currentPos = targetPos;
                            currentCategoryIdx = (uint8_t)categoryIdx;
                        }
                        if ( bestId == 0xFFFF || bestDist >= dist )
                        {
                            bestPos = targetPos;
                            bestId = id;
                            bestDist = dist;
                            bestCategoryIdx = (uint8_t)categoryIdx;
                        }
                    }
                }
            }
        }
    }
    if ( currentInCone && bestId != currentTargetId )
    {
        /* a nearer object exists but the current target is still in the cone:
         * keep it until the grace timer reaches 2 s */
        slotState->targetSwitchGraceTimer = slotState->targetSwitchGraceTimer + dt;
        if ( !(slotState->targetSwitchGraceTimer >= 2.0f) )
        {
            *outPosition = currentPos;
            *outCategoryIdx = currentCategoryIdx;
            return currentTargetId;
        }
    }
    slotState->targetSwitchGraceTimer = 0.0f;
    if ( bestId != 0xFFFF )
    {
        *outPosition = bestPos;
        *outCategoryIdx = bestCategoryIdx;
    }
    return bestId;
}

char __cdecl weapons2_PredictBombImpact_42292C(
        math_vec3 *outImpactPos,
        math_pose *craftPose,
        struct object_simple_instance *instance)
{
    math_vec3 nextPos;
    math_vec3 rayOrigin;
    struct world_query_result hit;
    math_vec3 rayDir;
    float simTime;
    float velX;
    float velY;
    float velZ;
    math_vec3 anchorFrame[3];   /* the anchor query writes position + two axes (36 B) */
    math_matrix4x3 anchorMatrix;

    object_GetAnchorTransform_471F3F(instance, aA_0, 0, anchorFrame, &anchorMatrix, 0);
    rayOrigin = anchorFrame[0];
    velX = craftPose->axisX.x * 4.0f + craftPose->velocity.x;
    velY = craftPose->axisX.y * 4.0f + craftPose->velocity.y + 2.0f;
    velZ = craftPose->axisX.z * 4.0f + craftPose->velocity.z;
    for ( simTime = 0.0f; simTime < 5.0f; simTime = simTime + 0.1f )
    {
        nextPos.x = velX * 0.1f + rayOrigin.x;
        nextPos.y = velY * 0.1f + rayOrigin.y;
        nextPos.z = velZ * 0.1f + rayOrigin.z;
        velY = velY + 1.2f;
        rayDir.x = nextPos.x - rayOrigin.x;
        rayDir.y = nextPos.y - rayOrigin.y;
        rayDir.z = nextPos.z - rayOrigin.z;
        if ( world_RaycastHeightmap_4C9973(&rayOrigin, &rayDir, &camera_QueryHeightAndNormalContext_7064A4, &hit) )
        {
            *outImpactPos = hit.position;
            return 1;
        }
        rayOrigin = nextPos;
    }
    return 0;
}

void __cdecl weapons2_FireSecondaryWeaponProjectile_423BF6(
        uint8_t slot,
        uint16_t sourceMsgId,
        math_pose *craftPose,
        struct object_simple_instance *instance,
        int secondaryType,
        int anchorIdx,
        uint16_t lockTargetMsgId)
{
    double chargeRaw;
    double chargeBoostRaw;
    float powerScale;
    float modelScaleFactor;
    uint16_t guidedMsgId;
    uint16_t clusterMsgId;
    struct weapons_ProjectileCommand cmd;
    float charge;
    math_matrix4x3 unusedLaunchMatrix;
    math_pose launchPose;
    math_vec3 modelScaleVec;
    math_matrix4x3 anchorMatrix;

    switch ( secondaryType )
    {
        case 1:
            object_GetAnchorTransform_471F3F(instance, SCND_5EA530, anchorIdx, &launchPose.position, &anchorMatrix, 0);
            if ( viewport_States_705000[world_CraftSlots_704D40[0].cv.worldSlot].activeCamera->subtype == 3
              && world_CraftSlots_704D40[0].cv.craftType == 1 )
            {
                craft_OffsetPositionInCraftFrame_40E38B(&launchPose.position, &weapons2_ChaseShotOffset_5EA438,
                                                        &world_CraftSlots_704D40[0].cv);
            }
            /* built into a local that is never read */
            math_BuildMatrix4x3FromPose_46F260(&unusedLaunchMatrix, &launchPose, 1.0f);
            chargeRaw = (double)weapons2_SecondaryWeaponSlots_707AE0[slot].ionChargeTime / 3.0f;
            charge = (float)chargeRaw;
            if ( chargeRaw > 1.0 )
                charge = 1.0f;
            if ( charge >= 0.25f )
                modelScaleFactor = charge;
            else
                modelScaleFactor = 0.25f;
            modelScaleVec.x = 3.0f * modelScaleFactor;
            modelScaleVec.y = 3.0f * modelScaleFactor;
            modelScaleVec.z = 5.0f * modelScaleFactor;
            chargeBoostRaw = (double)charge + 0.1f;
            charge = (float)chargeBoostRaw;
            if ( chargeBoostRaw > 1.0 )
                charge = 1.0f;
            powerScale = 4.0f * charge;
            weapons_SpawnProjectile_4C3D33(WPN_TYPE_ION_CANNON, sourceMsgId, &launchPose, &modelScaleVec, 1,
                                           10.0f, powerScale);
            snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 20.0f, 0.2f, 0, 52,
                                     0x78u, 0x3Cu);
            return;
        case 2:
        case 5:
            goto unguidedLaunch;
        case 3:
        case 8:
            if ( weapons2_SecondaryWeaponSlots_707AE0[slot].unguidedShotFlag )
            {
                /* one unguided shot of a seeking type (see the type-13 branch below) */
                weapons2_SecondaryWeaponSlots_707AE0[slot].unguidedShotFlag = 0;
unguidedLaunch:
                object_GetAnchorTransform_471F3F(instance, SCND_5EA520, anchorIdx, &launchPose.position, &anchorMatrix, 0);
                if ( viewport_States_705000[world_CraftSlots_704D40[0].cv.worldSlot].activeCamera->subtype == 3 )
                {
                    if ( world_CraftSlots_704D40[0].cv.craftType == 5 )
                    {
                        math_Vec3Cross_568B20(&modelScaleVec, &launchPose.axisX, &launchPose.axisY);
                        launchPose.axisX.x = launchPose.axisX.x - modelScaleVec.x * 0.05f;
                        launchPose.axisX.y = launchPose.axisX.y - modelScaleVec.y * 0.05f;
                        launchPose.axisX.z = launchPose.axisX.z - modelScaleVec.z * 0.05f;
                        launchPose.axisX.x = launchPose.axisX.x - launchPose.axisY.x * 0.01f;
                        launchPose.axisX.y = launchPose.axisX.y - launchPose.axisY.y * 0.01f;
                        launchPose.axisX.z = launchPose.axisX.z - launchPose.axisY.z * 0.01f;
                    }
                    else
                    {
                        launchPose.axisX.x = launchPose.axisX.x - launchPose.axisY.x * 0.02f;
                        launchPose.axisX.y = launchPose.axisX.y - launchPose.axisY.y * 0.02f;
                        launchPose.axisX.z = launchPose.axisX.z - launchPose.axisY.z * 0.02f;
                    }
                }
                /* Every type except 2 takes the torpedo branch: an unguided shot of a
                 * seeking missile (type 3) spawns a proton torpedo with torpedo tuning. */
                if ( secondaryType == 2 )
                {
                    weapons_SpawnProjectile_4C3D33(
                        WPN_TYPE_MISSILE_FAST,
                        sourceMsgId,
                        &launchPose,
                        &weapons2_UnitScaleVec3_5EA428,
                        1,
                        weapons2_ArmedTuning_5EA3B0[0].speed[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier],
                        weapons2_ArmedTuning_5EA3B0[0].power[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier]);
                    snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 18.0f, 0.2f, 0, 70,
                                             0x78u, 0);
                }
                else
                {
                    weapons_SpawnProjectile_4C3D33(
                        WPN_TYPE_PROTON_TORP,
                        sourceMsgId,
                        &launchPose,
                        &weapons2_UnitScaleVec3_5EA428,
                        1,
                        weapons2_ArmedTuning_5EA3B0[1].speed[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier],
                        weapons2_ArmedTuning_5EA3B0[1].power[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier]);
                    snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 18.0f, 0.2f, 0, 70,
                                             0x78u, 0);
                }
            }
            else
            {
                /* guided launch at speed 4; the lock command sets the seeker limits */
                object_GetAnchorTransform_471F3F(instance, SCND_5EA514, anchorIdx, &launchPose.position, &anchorMatrix, 0);
                if ( secondaryType == 3 )
                {
                    guidedMsgId = weapons_SpawnProjectile_4C3D33(
                                      WPN_TYPE_MISSILE_FAST,
                                      sourceMsgId,
                                      &launchPose,
                                      &weapons2_UnitScaleVec3_5EA428,
                                      1,
                                      4.0f,
                                      weapons2_SeekerTuning_5EA3D0[0].power[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier]);
                    cmd.lockParam0C = weapons2_SeekerTuning_5EA3D0[0].maxSpeed[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier];
                    cmd.lockParam10 = weapons2_SeekerTuning_5EA3D0[0].maneuverFactor[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier];
                }
                else
                {
                    guidedMsgId = weapons_SpawnProjectile_4C3D33(
                                      WPN_TYPE_PROTON_TORP,
                                      sourceMsgId,
                                      &launchPose,
                                      &weapons2_UnitScaleVec3_5EA428,
                                      1,
                                      4.0f,
                                      weapons2_SeekerTuning_5EA3D0[1].power[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier]);
                    cmd.lockParam0C = weapons2_SeekerTuning_5EA3D0[1].maxSpeed[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier];
                    cmd.lockParam10 = weapons2_SeekerTuning_5EA3D0[1].maneuverFactor[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier];
                }
                /* payload: weapons_ProjectileCommand, command 0 = lock on. Fields
                 * +0x00..+0x14 are written; value / mode (+0x18, +0x1C) are not. */
                cmd.command = 0;
                cmd.targetMsgId = lockTargetMsgId;
                cmd.trackingPeriod = 0.0f;
                cmd.maxActiveTime = 10.0f;
                cmd.trackingMode = 0;
                message_PingTarget_46D80A(guidedMsgId, MSG_EVENT_PROJECTILE_COMMAND, &cmd);
                if ( secondaryType == 3 )
                    snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 18.0f, 0.2f, 0, 70,
                                             0x78u, 0);
                else
                    snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 18.0f, 0.2f, 0, 70,
                                             0x78u, 0);
            }
            return;
        case 4:
            object_GetAnchorTransform_471F3F(instance, ZB_5EA51C, 0, &launchPose.position, &anchorMatrix, 0);
            /* bomb velocity = 4 * craft forward + craft velocity + (0, 2, 0) (Y-down: downward) */
            launchPose.velocity.x = craftPose->axisX.x * 4.0f + craftPose->velocity.x;
            launchPose.velocity.y = craftPose->axisX.y * 4.0f + craftPose->velocity.y + 2.0f;
            launchPose.velocity.z = craftPose->axisX.z * 4.0f + craftPose->velocity.z;
            weapons_SpawnProjectile_4C3D33(
                WPN_TYPE_BOMB_FAST,
                sourceMsgId,
                &launchPose,
                NULL,
                0,
                0.0f,
                weapons2_BombPower_5EA410[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier]);
            snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 18.0f, 0.2f, 0, 71,
                                     0x78u, 0);
            return;
        case 7:
        case 9:
            object_GetAnchorTransform_471F3F(instance, SCND_5EA528, anchorIdx, &launchPose.position, &anchorMatrix, 0);
            clusterMsgId = weapons_SpawnProjectile_4C3D33(
                               WPN_TYPE_CLUSTER_MISSILE,
                               sourceMsgId,
                               &launchPose,
                               &weapons2_UnitScaleVec3_5EA428,
                               1,
                               weapons2_ClusterTuning_5EA400.speed[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier],
                               weapons2_ClusterTuning_5EA400.power[weapons2_SecondaryWeaponSlots_707AE0[slot].upgradeTier]);
            if ( secondaryType == 9 )
            {
                /* payload: weapons_ProjectileCommand, command 0 -> the missile handler
                 * sets its cluster fan-out flag. Only the command word is written; the
                 * rest of cmd is whatever the stack holds (the handler does not read
                 * it for weapon type 14). Deliberately left uninitialised. */
                cmd.command = 0;
                message_PingTarget_46D80A(clusterMsgId, MSG_EVENT_PROJECTILE_COMMAND, &cmd);
            }
            snd_PlayOneShot3D_58A6E3(NULL, &craftPose->position, &craftPose->velocity, 18.0f, 0.2f, 0, 70,
                                     0x78u, 0);
            return;
        default:
            return;
    }
}
