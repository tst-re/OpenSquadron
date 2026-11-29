/**
 * @file ai_raycast.c
 * @brief Category-raycast target ranking, multi-category picker, faction query,
 *        forward/lookahead line friendly-fire tests, aim-lead prediction, and
 *        the composite heightmap+message raycast.
 *
 * Original: ai.c (D:\Scoundrel\Code\RoguePC\src\ai\ai.c).
 */

#include "internal/ai_internal.h"

int __cdecl ai_FillTargetCandidates_402D26(
        math_vec3 *ray,
        uint16_t category,
        struct aiSys_CandidateListState *outList)
{
    uint16_t swapId;
    float swapDist;
    uint16_t hitId;

    for ( hitId = ai_FirstHitFromCategory_402E41(ray, category, outList);
          outList->count < 8 && hitId != 0xFFFF;
          hitId = ai_NextHitFromCategory_402F9D(outList) )
    {
        outList->distances[outList->count] = outList->lastHitFraction;
        outList->ids[outList->count++] = hitId;
    }
    if ( outList->count <= 2 )
    {
        /* 0x402DF3: test ah,41h, swap only when distances[0] > distances[1] (ordered) */
        if ( outList->count == 2 && outList->distances[0] > outList->distances[1] )
        {
            swapDist = outList->distances[0];
            swapId = outList->ids[0];
            outList->distances[0] = outList->distances[1];
            outList->ids[0] = outList->ids[1];
            outList->distances[1] = swapDist;
            outList->ids[1] = swapId;
        }
    }
    else
    {
        ai_QuicksortDistIdPairs_403042(outList->distances, outList->ids, 0, outList->count - 1);
    }
    return outList->count;
}

uint16_t __cdecl ai_FirstHitFromCategory_402E41(
        math_vec3 *ray,
        uint16_t category,
        struct aiSys_CandidateListState *candList)
{
    uint16_t id;
    struct message_object *candidate;
    struct world_query_result outResult;

    candList->iterTerminated = 0;
    candList->rayOrigin = *ray;
    candList->lastHitFraction = 0.0f;
    candList->count = 0;
    candList->rayDir.x = ray[1].x * candList->rayMaxDistance;
    candList->rayDir.y = ray[1].y * candList->rayMaxDistance;
    candList->rayDir.z = ray[1].z * candList->rayMaxDistance;
    if ( world_RaycastHeightmap_4C9973(
             &candList->rayOrigin,
             &candList->rayDir,
             &camera_QueryHeightAndNormalContext_7064A4,
             &outResult) )
    {
        candList->rayDir.x = outResult.position.x - candList->rayOrigin.x;
        candList->rayDir.y = outResult.position.y - candList->rayOrigin.y;
        candList->rayDir.z = outResult.position.z - candList->rayOrigin.z;
        candList->rayMaxDistance = outResult.distance;
    }
    for ( id = message_FirstByCategory_46E464(category, candList->iterState);
          id != 0xFFFF;
          id = message_NextByCategory_46E537(candList->iterState) )
    {
        candidate = message_GetById_46E422(id);
        if ( raytest_TestSphereVsRay_464840(candidate->target, &candList->rayOrigin, &candList->rayDir, &outResult) )
        {
            candList->lastHitFraction = outResult.fraction;
            return id;
        }
    }
    candList->iterTerminated = 1;
    return 0xFFFF;
}

uint16_t __cdecl ai_NextHitFromCategory_402F9D(struct aiSys_CandidateListState *candList)
{
    uint16_t id;
    struct message_object *candidate;
    struct world_query_result outResult;

    if ( !candList->iterTerminated )
    {
        for ( id = message_NextByCategory_46E537(candList->iterState);
              id != 0xFFFF;
              id = message_NextByCategory_46E537(candList->iterState) )
        {
            candidate = message_GetById_46E422(id);
            if ( raytest_TestSphereVsRay_464840(candidate->target, &candList->rayOrigin, &candList->rayDir, &outResult) )
            {
                candList->lastHitFraction = outResult.fraction;
                return id;
            }
        }
        candList->iterTerminated = 1;
    }
    return 0xFFFF;
}

void __cdecl ai_QuicksortDistIdPairs_403042(float *distArray, uint16_t *idArray, int lo, int hi)
{
    int j;
    int i;

    if ( lo < hi )
    {
        ai_QuicksortSwap_403127(distArray, idArray, lo, (hi + lo) / 2);
        i = lo;
        for ( j = lo + 1; j <= hi; ++j )
        {
            /* 0x4030AC: test ah,1, swap when distArray[j] < pivot or unordered */
            if ( AI_X87_LT_OR_UNORD(distArray[j], distArray[lo]) )
                ai_QuicksortSwap_403127(distArray, idArray, ++i, j);
        }
        ai_QuicksortSwap_403127(distArray, idArray, lo, i);
        ai_QuicksortDistIdPairs_403042(distArray, idArray, lo, i - 1);
        ai_QuicksortDistIdPairs_403042(distArray, idArray, i + 1, hi);
    }
}

void __cdecl ai_QuicksortSwap_403127(float *distArray, uint16_t *idArray, int i, int j)
{
    float tmpDist;
    uint16_t tmpId;

    tmpDist = distArray[i];
    distArray[i] = distArray[j];
    distArray[j] = tmpDist;
    tmpId = idArray[i];
    idArray[i] = idArray[j];
    idArray[j] = tmpId;
}

int __cdecl ai_PickTargetFromMultiCategory_40318D(struct ai_MultiCategorySearch *searchBlock)
{
    double distSqExt;
    double cosExt;
    double dist;
    double anglePenalty;
    float dotAxis;
    uint16_t swapId;
    float swapDist;
    uint16_t id;
    math_vec3 toTarget;
    math_vec3 *targetPos;
    struct message_object *candidate;
    float distArray[32];
    float distSq;
    int count;
    uint16_t iterState[4];
    float cosToTarget;
    float cosHalfAngle;
    int categoryIdx;

    count = 0;
    cosHalfAngle = (float)cos((double)searchBlock->coneHalfAngleDeg * (double)0.017453292f);
    searchBlock->resultIds[0] = 0xFFFF;
    categoryIdx = 0;
next_category:
    if ( searchBlock->categoryListPtr[categoryIdx] != 255 )
    {
        for ( id = message_FirstByCategory_46E464(message_GroupIds_7071A0[searchBlock->categoryListPtr[categoryIdx]], iterState);
              ;
              id = message_NextByCategory_46E537(iterState) )
        {
            if ( id == 0xFFFF )
            {
                ++categoryIdx;
                goto next_category;
            }
            if ( id != searchBlock->excludeMsgId )
            {
                candidate = message_GetById_46E422(id);
                if ( !searchBlock->enforceStuckCheck || (candidate->flagWord & MSG_NO_AUTO_TARGET) == 0 )
                {
                    if ( candidate->target )
                    {
                        raytest_GetWorldBoundingCenter_466142(candidate->target, &toTarget);
                        targetPos = &toTarget;
                    }
                    else
                    {
                        if ( !candidate->positionPtr )
                            continue;
                        targetPos = candidate->positionPtr;
                    }
                    toTarget.x = targetPos->x - searchBlock->origin.x;
                    toTarget.y = targetPos->y - searchBlock->origin.y;
                    toTarget.z = targetPos->z - searchBlock->origin.z;
                    distSqExt = (double)toTarget.x * (double)toTarget.x
                              + (double)toTarget.y * (double)toTarget.y
                              + (double)toTarget.z * (double)toTarget.z;
                    distSq = (float)distSqExt;
                    /* 0x40336B: fcompp, test ah,1: maxRange^2 >= the unrounded sum (NaN rejects);
                     * 0x403385: test ah,41h: reject only when minRange^2 > the stored float (NaN accepts) */
                    if ( (double)searchBlock->maxRange * (double)searchBlock->maxRange >= distSqExt
                      && AI_X87_LE_OR_UNORD((double)searchBlock->minRange * (double)searchBlock->minRange, (double)distSq) )
                    {
                        dotAxis = (float)math_Vec3Dot_568B00(&searchBlock->coneAxis, &toTarget);
                        cosExt = (double)((double)dotAxis / math_Vec3Length_568A50(&toTarget));
                        cosToTarget = (float)cosExt;
                        /* 0x4033BE: test ah,1, reject when the unrounded quotient < cosHalfAngle or unordered */
                        if ( cosExt >= (double)cosHalfAngle )
                        {
                            searchBlock->resultIds[count] = id;
                            /* flt_5BF2C4 = 1.0f, flt_5BF2C0 = 100.0f; penalty stored as double */
                            anglePenalty = ((double)1.0f - (double)cosToTarget) * (double)100.0f;
                            dist = sqrt((double)distSq);
                            distArray[count++] = (float)(dist + anglePenalty);
                            if ( count == 32 )
                                break;
                        }
                    }
                }
            }
        }
    }
    if ( count <= 2 )
    {
        /* 0x403461: test ah,41h, swap only when score0 > score1 (ordered) */
        if ( count == 2 && distArray[0] > distArray[1] )
        {
            swapDist = distArray[0];
            swapId = searchBlock->resultIds[0];
            distArray[0] = distArray[1];
            searchBlock->resultIds[0] = searchBlock->resultIds[1];
            distArray[1] = swapDist;
            searchBlock->resultIds[1] = swapId;
        }
    }
    else
    {
        ai_QuicksortDistIdPairs_403042(distArray, searchBlock->resultIds, 0, count - 1);
    }
    return count;
}

int __cdecl ai_GetCraftFaction_4034BB(uint16_t msgId)
{
    struct message_object *msg;
    struct aiSys_AiVars *aiVars;

    msg = message_GetById_46E422(msgId);
    aiVars = msg->aiVars;
    if ( aiVars )
        return aiVars->faction;
    else
        return 3 - ((msg->flagWord & MSG_FACTION_MASK) >> 6);
}

char __cdecl ai_TestForwardLineForFactionHit_403509(
        struct aiSys_AiVars *aiVars,
        math_vec3 *ray,
        int slotSelector,
        float *outClippedDist)
{
    int hitCount;
    struct aiSys_CandidateListState candList;
    int i;
    uint8_t clipped;
    float probeLen;
    struct ai_behavior_callback_slot *extSlot = (struct ai_behavior_callback_slot *)(intptr_t)slotSelector;

    /* fild word (signed) / flt_5BF2C0 (100.0f), rounded to float */
    if ( slotSelector )
    {
        if ( slotSelector == 1 )
            probeLen = (float)((double)aiVars->behaviorCallbackSecondary356.maxRange_x100 / (double)100.0f);
        else
            probeLen = (float)((double)extSlot->maxRange_x100 / (double)100.0f);
    }
    else
    {
        probeLen = (float)((double)aiVars->behaviorCallbackPrimary312.maxRange_x100 / (double)100.0f);
    }
    candList.rayMaxDistance = probeLen;
    clipped = 0;
    hitCount = ai_FillTargetCandidates_402D26(ray, message_GroupIds_7071A0[14], &candList);
    /* 0x4035A1: test ah,40h, not clipped when rayMaxDistance == probeLen or unordered */
    if ( AI_X87_EQ_OR_UNORD(candList.rayMaxDistance, probeLen) )
    {
        if ( outClippedDist )
            *outClippedDist = 0.0f;
    }
    else
    {
        clipped = 1;
        if ( outClippedDist )
            *outClippedDist = candList.rayMaxDistance;
    }
    if ( slotSelector )
    {
        if ( slotSelector == 1 )
        {
            aiVars->behaviorCallbackSecondary356.rayClippedByTerrain = clipped;
            aiVars->behaviorCallbackSecondary356.cachedRayDistance = candList.rayMaxDistance;
        }
        else
        {
            extSlot->rayClippedByTerrain = clipped;
            extSlot->cachedRayDistance = candList.rayMaxDistance;
        }
    }
    else
    {
        aiVars->behaviorCallbackPrimary312.rayClippedByTerrain = clipped;
        aiVars->behaviorCallbackPrimary312.cachedRayDistance = candList.rayMaxDistance;
    }
    if ( !hitCount )
        return 1;
    if ( aiVars->faction == 1 )
    {
        if ( aiVars->aimLockState.factionZeroTarget )
        {
            for ( i = 0; i < hitCount; ++i )
            {
                if ( candList.ids[i] != aiVars->craftMsgId )
                    return !ai_GetCraftFaction_4034BB(candList.ids[i]);
                if ( i + 1 == hitCount )
                    return 1;
            }
        }
        else
        {
            for ( i = 0; i < hitCount; ++i )
            {
                if ( candList.ids[i] != aiVars->craftMsgId )
                    return ai_GetCraftFaction_4034BB(candList.ids[i]) != 1;
                if ( i + 1 == hitCount )
                    return 1;
            }
        }
    }
    else
    {
        for ( i = 0; i < hitCount; ++i )
        {
            if ( candList.ids[i] != aiVars->craftMsgId )
                return ai_GetCraftFaction_4034BB(candList.ids[i]) == 1;
            if ( i + 1 == hitCount )
                return 1;
        }
    }
    return 0;
}

char __cdecl ai_TestLookaheadLineForFactionHit_403784(
        struct aiSys_AiVars *aiVars,
        math_pose *src,
        float lookaheadDist,
        int slotSelector,
        float *outClippedDist)
{
    math_pose shiftedPose;

    memcpy(&shiftedPose, src, 0x30u);
    shiftedPose.position.x = shiftedPose.axisX.x * lookaheadDist + shiftedPose.position.x;
    shiftedPose.position.y = shiftedPose.axisX.y * lookaheadDist + shiftedPose.position.y;
    shiftedPose.position.z = shiftedPose.axisX.z * lookaheadDist + shiftedPose.position.z;
    return ai_TestForwardLineForFactionHit_403509(aiVars, &shiftedPose.position, slotSelector, outClippedDist);
}

void __cdecl ai_ComputeLeadAimPoint_4037D7(
        math_vec3 *origin,
        math_pose *targetXform,
        float projectileSpeed,
        math_vec3 *outLeadPoint)
{
    math_vec3 toTarget;
    float dist;
    float timeToImpact;

    toTarget.x = targetXform->position.x - origin->x;
    toTarget.y = targetXform->position.y - origin->y;
    toTarget.z = targetXform->position.z - origin->z;
    dist = (float)math_Vec3Length_568A50(&toTarget);
    /* 0x40381E: test ah,41h, projectileSpeed <= 0 or unordered -> no lead */
    if ( AI_X87_LE_OR_UNORD(projectileSpeed, 0.0f) )
        timeToImpact = 0.0f;
    else
        timeToImpact = dist / projectileSpeed;
    outLeadPoint->x = targetXform->velocity.x * timeToImpact + targetXform->position.x;
    outLeadPoint->y = targetXform->velocity.y * timeToImpact + targetXform->position.y;
    outLeadPoint->z = targetXform->velocity.z * timeToImpact + targetXform->position.z;
}

float __cdecl ai_CompositeRaycast_403876(
        math_vec3 *rayOrigin,
        math_vec3 *rayDir,
        uint16_t excludeMsgId,
        uint16_t *outHitMsgId,
        float maxDist,
        float earlyOutDist,
        float *outHitDist,
        math_vec3 *outNormal,
        uint8_t modeFlags,
        uint8_t *outHitTypeFlags)
{
    double rawFraction;
    uint16_t id;
    uint16_t idFraction;
    math_vec3 scaledRay;
    struct message_object *candidate;
    float closestDist;
    int i;
    uint16_t iterState[4];
    struct world_query_result outResult;
    float hitFraction;

    closestDist = maxDist;
    *outHitMsgId = excludeMsgId;
    *outHitTypeFlags = 0;
    /* 0x40389D: test ah,40h, maxDist == 0 or unordered -> return 0 */
    if ( AI_X87_EQ_OR_UNORD(maxDist, 0.0f) )
        return 0.0f;
    scaledRay.x = rayDir->x * maxDist;
    scaledRay.y = rayDir->y * maxDist;
    scaledRay.z = rayDir->z * maxDist;
    if ( (modeFlags & 1) == 0
      || !world_RaycastHeightmap_4C9973(rayOrigin, &scaledRay, &camera_QueryHeightAndNormalContext_7064A4, &outResult) )
    {
        goto category_pass;
    }
    scaledRay.x = outResult.position.x - rayOrigin->x;
    scaledRay.y = outResult.position.y - rayOrigin->y;
    scaledRay.z = outResult.position.z - rayOrigin->z;
    *outHitMsgId = 0xFFFF;
    /* writes outResult.position / normal only; distance keeps the heightmap ray distance */
    world_QueryHeightAndNormalSmooth_4C8FB1(
        outResult.position.x,
        outResult.position.z,
        &camera_QueryHeightAndNormalContext_7064A4,
        &outResult);
    *outNormal = outResult.normal;
    *outHitTypeFlags |= 1u;
    if ( outHitDist )
        *outHitDist = outResult.distance;
    closestDist = outResult.distance;
    /* 0x40398A: test ah,41h, return when closestDist <= earlyOutDist or unordered */
    if ( AI_X87_LE_OR_UNORD(closestDist, earlyOutDist) )
        return closestDist;
category_pass:
    if ( (modeFlags & 2) != 0 )
    {
        for ( i = 0; ai_RaycastCategoryFilter_5E8050[2 * i] != 255; ++i )
        {
            if ( ai_RaycastCategoryFilter_5E8050[2 * i + 1] )
            {
                /* excludeMsgId ends the walk of the whole category (original behaviour) */
                for ( idFraction = message_FirstByCategory_46E464(
                                       message_GroupIds_7071A0[ai_RaycastCategoryFilter_5E8050[2 * i]],
                                       iterState);
                      idFraction != 0xFFFF && idFraction != excludeMsgId;
                      idFraction = message_NextByCategory_46E537(iterState) )
                {
                    candidate = message_GetById_46E422(idFraction);
                    if ( candidate->target )
                    {
                        rawFraction = raytest_GetSphereRayHitFraction_465FEB(candidate->target, rayOrigin, &scaledRay);
                        hitFraction = (float)rawFraction;
                        /* 0x403B67: fraction > 0 on the unrounded return (ordered);
                         * 0x403B74: test ah,1, fraction < closestDist or unordered */
                        if ( rawFraction > 0.0 && AI_X87_LT_OR_UNORD(hitFraction, closestDist) )
                        {
                            closestDist = hitFraction;
                            *outHitMsgId = idFraction;
                            *outHitTypeFlags |= 2u;
                            /* 0x403BA1: return when closestDist <= earlyOutDist or unordered */
                            if ( AI_X87_LE_OR_UNORD(closestDist, earlyOutDist) )
                                return closestDist;
                        }
                    }
                }
            }
            else
            {
                /* excludeMsgId ends the walk of the whole category (original behaviour) */
                for ( id = message_FirstByCategory_46E464(
                               message_GroupIds_7071A0[ai_RaycastCategoryFilter_5E8050[2 * i]],
                               iterState);
                      id != 0xFFFF && id != excludeMsgId;
                      id = message_NextByCategory_46E537(iterState) )
                {
                    candidate = message_GetById_46E422(id);
                    if ( candidate->target )
                    {
                        if ( raytest_TestSphereVsRay_464840(candidate->target, rayOrigin, &scaledRay, &outResult) )
                        {
                            /* 0x403A87: test ah,1, accept when distance < closestDist or unordered */
                            if ( AI_X87_LT_OR_UNORD(outResult.distance, closestDist) )
                            {
                                closestDist = outResult.distance;
                                *outHitMsgId = id;
                                *outHitTypeFlags |= 2u;
                                /* 0x403AB3: return when closestDist <= earlyOutDist or unordered */
                                if ( AI_X87_LE_OR_UNORD(closestDist, earlyOutDist) )
                                    return closestDist;
                            }
                        }
                    }
                }
            }
        }
    }
    return closestDist;
}

void __cdecl ai_CountEnemyDestroyed_403BB9(struct message_object *msg)
{
    /* faction 3 - bits == 1 <=> bits == 2 */
    if ( (msg->flagWord & MSG_FACTION_MASK) >> 6 == 2 )
        ++mission_RunStats_7041D0.enemiesDestroyed;
}

int __cdecl ai_RelayEvent7AsHit_403C00(struct message_object *self, struct ai_event7_relay_payload *payload)
{
    /* One 12-byte stack block at [ebp-14h]; of its first dword only the low
     * word (projectileMsgId) is written, senderTargetMsgId is left as is. */
    struct damage_event hitEvent;
    uint16_t *damageAmountPtr;

    (void)self;

    if ( payload->kind != 1 )
        return 0;
    damageAmountPtr = payload->damageAmountPtr;
    hitEvent.projectileMsgId = 0xFFFF;
    hitEvent.weaponClass = 7;
    hitEvent.damageAmount = *damageAmountPtr;
    hitEvent.impactOrigin = 0;
    /* 0x403C46: mov dx, [ecx+2] -- target is the WORD at payload +2 */
    message_PingTarget_46D80A(payload->targetMsgId, MSG_EVENT_HIT, &hitEvent);
    return 1;
}
