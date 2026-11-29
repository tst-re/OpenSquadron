/**
 * @file ai_targeting.c
 * @brief Aim-lock state machine, faction handling, cone target tests, and the
 *        per-tick category target picker.
 *
 * Original: ai.c (D:\Scoundrel\Code\RoguePC\src\ai\ai.c).
 */

#include "internal/ai_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


int __cdecl ai_PipeStringTokenN_401610(const char *strBase, int tokenIdx, char *outBuf)
{
    int tokenCounter;
    const char *cursor;

    tokenCounter = 0;
    for ( cursor = strBase + 1; ; ++cursor )
    {
        if ( !*cursor )
            return 0;
        if ( *cursor == '|' )
        {
            ++cursor;
            ++tokenCounter;
        }
        else if ( !cursor[1] )
        {
            ++tokenCounter;
        }
        if ( tokenCounter == tokenIdx )
            break;
    }
    while ( *cursor && *cursor != '|' )
        *outBuf++ = *cursor++;
    *outBuf = 0;
    if ( *cursor )
        return tokenIdx + 1;
    else
        return 0;
}

int __cdecl ai_PipeStringPickRandom_4016D0(const char *strBase, char *outBuf)
{
    int randValue;

    if ( *strBase )
    {
        randValue = rand();
        return ai_PipeStringTokenN_401610(strBase, randValue % (signed char)*strBase, outBuf);
    }
    else
    {
        *outBuf = 0;
        return 0;
    }
}

char __cdecl ai_null_401711(void)
{
    return 0;
}

void __cdecl ai_ReleaseLevelObjectSlot_401718(
        struct aiSys_AiVars *aiVars,
        char isDestroyed,
        struct l3d_object_def_header *l3dParam,
        char rebaseSpawnToOwner,
        struct worldObjects_game_event *deathEvent)
{
    if ( aiVars->forcedOverrideFlag423 )
    {
        if ( l3dParam->spawnedMsgId == aiVars->craftMsgId )
            l3dParam->spawnedMsgId = 0xFFFF;
        if ( isDestroyed || aiVars->splineEndReached || aiVars->scriptedReleaseFlag )
        {
            if ( aiVars->lifeCounterDecPtr412 )
                --*aiVars->lifeCounterDecPtr412;
            if ( aiVars->lifeCounterIncPtr416 )
                ++*aiVars->lifeCounterIncPtr416;
        }
        else if ( aiVars->lifeCounterDecPtr412 )
        {
            --*aiVars->lifeCounterDecPtr412;
        }
    }
    else
    {
        if ( !l3dParam )
            _assert(L3DPARAM_NEQ_NULL_5E8088, AI_C_5E8060, 403);
        l3dParam->spawnedMsgId = 0xFFFF;
        if ( !isDestroyed && !aiVars->splineEndReached && !aiVars->scriptedReleaseFlag )
        {
            if ( rebaseSpawnToOwner == 1 )
                l3dParam->spawnPosition = message_GetPositionById_46E438(aiVars->craftMsgId)->position;
            l3d_InsertObjectIntoGrid_4CA9D0(l3dParam, &l3dParam->spawnPosition);
        }
    }
    if ( aiVars->destroyOnDeathFlag )
    {
        if ( deathEvent )
            worldObjects_ApplyGameEvent_4C1717(
                deathEvent->counterAId,
                (unsigned int)deathEvent->counterADelta,
                deathEvent->flagId,
                deathEvent->flagValue,
                deathEvent->counterBId,
                deathEvent->counterBDelta);
    }
}

void __cdecl ai_StoreSpawnPlacement_4018DF(struct aiSys_AiVars *aiVars, struct l3d_object_def_header *def)
{
    math_vec3 eulerXYZ;
    math_pose *pose;

    if ( !aiVars->forcedOverrideFlag423 )
    {
        pose = message_GetPositionById_46E438(aiVars->craftMsgId);
        math_ExtractPitchYawAndFlip_46F68A(pose, &eulerXYZ);
        def->spawnPosition.x = pose->position.x;
        def->spawnPosition.y = pose->position.y;
        def->spawnPosition.z = pose->position.z;
        def->spawnEulerXYZ = eulerXYZ;
    }
}

void __cdecl ai_SetFaction_401954(struct aiSys_AiVars *aiVars, int faction)
{
    struct message_object *msgObj;

    aiVars->faction = (int16_t)faction;
    msgObj = message_GetById_46E422(aiVars->craftMsgId);
    msgObj->flagWord &= 0xFF3Fu;
    /* sub ecx, dword [faction]: 32-bit subtraction, low 16 bits ORed in */
    msgObj->flagWord |= (uint16_t)((3 - faction) << 6);
}

int __cdecl ai_GetFaction_4019AF(struct aiSys_AiVars *aiVars)
{
    return aiVars->faction;
}

void __cdecl ai_BeginTargetSearch_4019BE(
        struct aiSys_AiVars *aiVars,
        float angleDegPrim,
        float rangePrim,
        float angleDegSec,
        float rangeSec)
{
    /* flt_5BF2D0 = 0.017453292f: product in x87 precision, cos(double), result stored as float */
    aiVars->aimLockState.aimConeCosPrimary = (float)cos((double)angleDegPrim * (double)0.017453292f);
    aiVars->aimLockState.aimRangePrimary = (float)((double)rangePrim * (double)0.25f);
    aiVars->aimLockState.aimConeCosSecondary = (float)cos((double)angleDegSec * (double)0.017453292f);
    aiVars->aimLockState.aimRangeSecondary = (float)((double)rangeSec * (double)0.25f);
    /* flt_5BF2D8 = 0.033333335f; signed idiv */
    aiVars->aimLockState.cooldownTimer = (float)((double)(rand() % 30) * (double)0.033333335f);
    aiVars->aimLockState.enabledFlag = 1;
    aiVars->aimLockState.factionZeroTarget = 0;
    aiVars->aimLockState.retriggerFlag = 0;
}

char __cdecl ai_PickTargetFromCategories_401A6A(
        struct aiSys_AiVars *aiVars,
        int primaryCategory,
        int secondaryCategory,
        float dt)
{
    math_pose *ownPose;
    int bestMsgIdInt;
    float aimRangePrimary;
    float aimConeCosPrimary;
    uint8_t doRetargetScan;
    uint8_t useSecondaryCone;
    float scanRange;
    float scanMinDot;
    struct l3d_object_def_header *box;
    struct aiSys_AimLockState *lockState;
    uint16_t candidateId;
    uint16_t scanCandidateId;
    float outDist;
    int i;
    uint16_t iterState[3];
    /* Four consecutive words at [ebp-28h] walked by index; loaded zero-extended
     * (0x401CDD). The switch default leaves element 0 unwritten. */
    uint16_t categoryGroups[4];
    uint8_t factionZeroTarget;
    float bestDist;
    int groupCount;
    math_vec3 *candidatePos;
    uint16_t bestMsgId;
    uint8_t skipDifficultyPass;

    lockState = &aiVars->aimLockState;
    if ( !aiVars->aimLockState.enabledFlag )
        return 0;
    aiVars->aimLockState.cooldownTimer = aiVars->aimLockState.cooldownTimer - dt;
    /* 0x401AA4: fcomp 0.0f, test ah,41h: the search runs when cooldown <= 0 or
     * unordered; return 0 only when cooldown > 0. */
    if ( aiVars->aimLockState.cooldownTimer > 0.0f )
        return 0;
    aiVars->aimLockState.cooldownTimer = 1.0f;
    if ( aiVars->aimLockState.currentTargetName )
    {
        box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(aiVars->aimLockState.currentTargetName);
        if ( box )
        {
            if ( box->spawnedMsgId != 0xFFFF && (message_GetById_46E422(box->spawnedMsgId)->flagWord & MSG_NOT_TARGETABLE) == 0 )
            {
                ai_TargetLockClear_40208F(lockState);
                if ( ai_TargetLockSet_402109(lockState, box->spawnedMsgId) == 1 )
                    return 1;
            }
        }
    }
    if ( aiVars->aimLockState.targetPriorityA != 6 )
        primaryCategory = aiVars->aimLockState.targetPriorityA;
    if ( aiVars->aimLockState.targetPriorityB != 6 )
        secondaryCategory = aiVars->aimLockState.targetPriorityB;
    while ( 1 )
    {
        groupCount = 1;
        skipDifficultyPass = 0;
        factionZeroTarget = 0;
        switch ( primaryCategory )
        {
            case 0:
                goto category_0;
            case 1:
                goto category_1;
            case 2:
                goto category_2;
            case 3:
                goto category_3;
            case 4:
                if ( aiVars->faction == 1 )
                {
                    categoryGroups[0] = 12;
                    categoryGroups[1] = 0;
                    categoryGroups[2] = 9;
                    categoryGroups[3] = 8;
                }
                else
                {
                    categoryGroups[0] = 13;
                    categoryGroups[1] = 5;
                    categoryGroups[2] = 7;
                    categoryGroups[3] = 6;
                }
                groupCount = 4;
                break;
            case 5:
                if ( aiVars->faction == 1 )
                    categoryGroups[0] = 12;
                else
                    categoryGroups[0] = 13;
                break;
            case 6:
                ai_TargetLockClear_40208F(lockState);
                return 0;
            case 7:
                factionZeroTarget = 1;
category_0:
                categoryGroups[0] = 1;
                skipDifficultyPass = 1;
                break;
            case 8:
                skipDifficultyPass = 1;
                factionZeroTarget = 1;
category_1:
                if ( aiVars->faction == 1 )
                    categoryGroups[0] = 9;
                else
                    categoryGroups[0] = 7;
                break;
            case 9:
                skipDifficultyPass = 1;
                factionZeroTarget = 1;
category_2:
                if ( aiVars->faction == 1 )
                    categoryGroups[0] = 0;
                else
                    categoryGroups[0] = 5;
                break;
            case 10:
                skipDifficultyPass = 1;
                factionZeroTarget = 1;
category_3:
                if ( aiVars->faction == 1 )
                    categoryGroups[0] = 8;
                else
                    categoryGroups[0] = 6;
                break;
            default:
                break;
        }
        bestMsgId = 0xFFFF;
        bestDist = 0.0f;
        for ( i = 0; i < groupCount; ++i )
        {
            candidateId = message_FirstByCategory_46E464(message_GroupIds_7071A0[categoryGroups[i]], iterState);
            if ( candidateId == aiVars->craftMsgId )
                _assert(TARGET_ID_NEQ_AI_COMMON_MY_ID_5E80C4, AI_C_5E809C, 723);
            while ( candidateId != 0xFFFF && (message_GetById_46E422(candidateId)->flagWord & MSG_NOT_TARGETABLE) == 0 )
            {
                if ( !factionZeroTarget || !ai_GetCraftFaction_4034BB(candidateId) )
                {
                    candidatePos = (math_vec3 *)message_GetPositionById_46E438(candidateId);
                    aimConeCosPrimary = lockState->aimConeCosPrimary;
                    aimRangePrimary = aiVars->aimLockState.aimRangePrimary;
                    ownPose = message_GetPositionById_46E438(aiVars->craftMsgId);
                    /* 0x401DDB: fcomp bestDist, test ah,1: take when
                     * outDist < bestDist or unordered. */
                    if ( ai_PointInConeWithDist_40127F(ownPose, aimRangePrimary, aimConeCosPrimary, candidatePos, &outDist) == 1
                      && (bestMsgId == 0xFFFF || AI_X87_LT_OR_UNORD(outDist, bestDist)) )
                    {
                        bestDist = outDist;
                        bestMsgId = candidateId;
                    }
                }
                candidateId = message_NextByCategory_46E537(iterState);
            }
        }
        if ( bestMsgId != 0xFFFF || secondaryCategory == 6 )
            break;
        primaryCategory = secondaryCategory;
        secondaryCategory = 6;
    }
    if ( !skipDifficultyPass && aiVars->faction == 1 )
    {
        useSecondaryCone = 0;
        /* rand #1 (0x401E7B) only when a target exists; rand #2 (0x401E9A) always */
        doRetargetScan = bestMsgId == 0xFFFF
                      || rand() % 100 < ai_RetargetMissProbability_5E8030[game_DifficultyIndex_705508];
        if ( rand() % 100 >= ai_SecondaryConeProbability_5E8040[game_DifficultyIndex_705508] )
        {
            scanRange = aiVars->aimLockState.aimRangePrimary;
            scanMinDot = lockState->aimConeCosPrimary;
        }
        else
        {
            doRetargetScan = 1;
            useSecondaryCone = 1;
            scanRange = aiVars->aimLockState.aimRangeSecondary;
            scanMinDot = aiVars->aimLockState.aimConeCosSecondary;
        }
        if ( doRetargetScan )
        {
            for ( scanCandidateId = message_FirstByCategory_46E464(message_GroupIds_7071A0[1], iterState);
                  scanCandidateId != 0xFFFF && (message_GetById_46E422(scanCandidateId)->flagWord & MSG_NOT_TARGETABLE) == 0;
                  scanCandidateId = message_NextByCategory_46E537(iterState) )
            {
                candidatePos = (math_vec3 *)message_GetPositionById_46E438(scanCandidateId);
                ownPose = message_GetPositionById_46E438(aiVars->craftMsgId);
                if ( ai_PointInConeWithDist_40127F(ownPose, scanRange, scanMinDot, candidatePos, &outDist) == 1 )
                {
                    if ( useSecondaryCone == 1 )
                    {
                        useSecondaryCone = 0;
                        bestMsgId = 0xFFFF;
                    }
                    /* 0x401FAB: take when outDist < bestDist or unordered. */
                    if ( bestMsgId == 0xFFFF || AI_X87_LT_OR_UNORD(outDist, bestDist) )
                    {
                        bestDist = outDist;
                        bestMsgId = scanCandidateId;
                        factionZeroTarget = 1;
                    }
                }
            }
        }
    }
    bestMsgIdInt = bestMsgId;
    if ( bestMsgIdInt == world_GetPlayerCraftMsgId_4D9D7D(0) || aiVars->aimLockState.retriggerFlag == 1 )
    {
        aiVars->aimLockState.retriggerFlag = aiVars->aimLockState.retriggerFlag == 0;
        aiVars->aimLockState.cooldownTimer = 5.0f;
    }
    aiVars->aimLockState.factionZeroTarget = factionZeroTarget;
    ai_TargetLockClear_40208F(lockState);
    if ( bestMsgId == 0xFFFF )
        return 0;
    else
        return ai_TargetLockSet_402109(lockState, bestMsgId);
}

void __cdecl ai_TargetLockClear_40208F(struct aiSys_AimLockState *lockState)
{
    struct message_object *lockNodeMsg;

    if ( lockState->activeFlag == 1 && lockState->currentTargetMsgId != 0xFFFF )
    {
        if ( message_FirstByCategory_46E464(lockState->targetGroup, 0) != 0xFFFF )
        {
            lockNodeMsg = message_GetById_46E422(lockState->lockNodeId);
            message_RemoveFromGroup_46D679(lockState->lockNodeId, lockNodeMsg);
        }
        lockState->currentTargetMsgId = 0xFFFF;
        lockState->lockNodeId = 0xFFFF;
        lockState->activeFlag = 0;
    }
}

char __cdecl ai_TargetLockSet_402109(struct aiSys_AimLockState *lockState, uint16_t targetMsgId)
{
    struct message_object *targetMsg;

    if ( targetMsgId != 0xFFFF )
    {
        targetMsg = message_GetById_46E422(targetMsgId);
        lockState->lockNodeId = message_AddToGroupSorted_46D459(lockState->targetGroup, targetMsg);
        if ( lockState->lockNodeId != 0xFFFF )
        {
            lockState->currentTargetMsgId = targetMsgId;
            lockState->activeFlag = 1;
            return 1;
        }
        lockState->currentTargetMsgId = 0xFFFF;
        lockState->activeFlag = 0;
    }
    return 0;
}

char __cdecl ai_HasValidTarget_40217A(struct aiSys_AiVars *aiVars)
{
    uint16_t targetMsgId;

    if ( !aiVars->aimLockState.enabledFlag
      || !aiVars->aimLockState.activeFlag
      || aiVars->aimLockState.targetGroup == 0xFFFF
      || aiVars->aimLockState.lockNodeId == 0xFFFF
      || aiVars->aimLockState.currentTargetMsgId == 0xFFFF )
    {
        return 0;
    }
    targetMsgId = message_FirstByCategory_46E464(aiVars->aimLockState.targetGroup, 0);
    if ( targetMsgId != 0xFFFF && (message_GetById_46E422(targetMsgId)->flagWord & MSG_NOT_TARGETABLE) == 0 )
        return 1;
    ai_TargetLockClear_40208F(&aiVars->aimLockState);
    return 0;
}

uint8_t __cdecl ai_TargetInSecondaryCone_402230(struct aiSys_AiVars *aiVars)
{
    math_pose *ownPose;
    float aimRangeSecondary;
    float aimConeCosSecondary;
    math_pose *targetPose;
    uint16_t targetMsgId;

    if ( !aiVars->aimLockState.enabledFlag
      || !aiVars->aimLockState.activeFlag
      || aiVars->aimLockState.targetGroup == 0xFFFF
      || aiVars->aimLockState.lockNodeId == 0xFFFF
      || aiVars->aimLockState.currentTargetMsgId == 0xFFFF )
    {
        return 0;
    }
    targetMsgId = message_FirstByCategory_46E464(aiVars->aimLockState.targetGroup, 0);
    if ( targetMsgId == 0xFFFF || (message_GetById_46E422(targetMsgId)->flagWord & MSG_NOT_TARGETABLE) != 0 )
    {
        ai_TargetLockClear_40208F(&aiVars->aimLockState);
        return 0;
    }
    else
    {
        targetPose = message_GetPositionById_46E438(targetMsgId);
        aimConeCosSecondary = aiVars->aimLockState.aimConeCosSecondary;
        aimRangeSecondary = aiVars->aimLockState.aimRangeSecondary;
        ownPose = message_GetPositionById_46E438(aiVars->craftMsgId);
        return ai_PointInCone_4011BF(ownPose, aimRangeSecondary, aimConeCosSecondary, &targetPose->position);
    }
}

uint8_t __cdecl ai_TargetInPrimaryCone_40232F(struct aiSys_AiVars *aiVars)
{
    math_pose *ownPose;
    float aimRangePrimary;
    float aimConeCosPrimary;
    math_pose *targetPose;
    struct aiSys_AimLockState *lockState;
    uint16_t targetMsgId;

    lockState = &aiVars->aimLockState;
    if ( !aiVars->aimLockState.enabledFlag
      || !aiVars->aimLockState.activeFlag
      || aiVars->aimLockState.targetGroup == 0xFFFF
      || aiVars->aimLockState.lockNodeId == 0xFFFF
      || aiVars->aimLockState.currentTargetMsgId == 0xFFFF )
    {
        return 0;
    }
    targetMsgId = message_FirstByCategory_46E464(aiVars->aimLockState.targetGroup, 0);
    if ( targetMsgId == 0xFFFF || (message_GetById_46E422(targetMsgId)->flagWord & MSG_NOT_TARGETABLE) != 0 )
    {
        ai_TargetLockClear_40208F(lockState);
        return 0;
    }
    else
    {
        targetPose = message_GetPositionById_46E438(targetMsgId);
        aimConeCosPrimary = lockState->aimConeCosPrimary;
        aimRangePrimary = aiVars->aimLockState.aimRangePrimary;
        ownPose = message_GetPositionById_46E438(aiVars->craftMsgId);
        return ai_PointInCone_4011BF(ownPose, aimRangePrimary, aimConeCosPrimary, &targetPose->position);
    }
}

uint8_t __cdecl ai_TargetInCustomCone_40242D(struct aiSys_AiVars *aiVars, float range, float angleDeg)
{
    math_pose *ownPose;
    float maxRangeArg;
    math_pose *targetPose;
    float minDot;
    uint16_t targetMsgId;

    if ( !aiVars->aimLockState.enabledFlag
      || !aiVars->aimLockState.activeFlag
      || aiVars->aimLockState.targetGroup == 0xFFFF
      || aiVars->aimLockState.lockNodeId == 0xFFFF
      || aiVars->aimLockState.currentTargetMsgId == 0xFFFF )
    {
        return 0;
    }
    targetMsgId = message_FirstByCategory_46E464(aiVars->aimLockState.targetGroup, 0);
    if ( targetMsgId == 0xFFFF || (message_GetById_46E422(targetMsgId)->flagWord & MSG_NOT_TARGETABLE) != 0 )
    {
        ai_TargetLockClear_40208F(&aiVars->aimLockState);
        return 0;
    }
    else
    {
        targetPose = message_GetPositionById_46E438(targetMsgId);
        minDot = (float)cos((double)angleDeg * (double)0.017453292f);
        maxRangeArg = (float)((double)range * (double)0.25f);
        ownPose = message_GetPositionById_46E438(aiVars->craftMsgId);
        return ai_PointInCone_4011BF(ownPose, maxRangeArg, minDot, &targetPose->position);
    }
}

math_pose *__cdecl ai_GetTargetGroupPosition_402549(struct aiSys_AiVars *aiVars, math_pose *dst)
{
    uint16_t firstMsgId;
    struct message_object *targetObj;
    uint16_t targetGroup;

    targetGroup = aiVars->aimLockState.targetGroup;
    if ( targetGroup == 0xFFFF )
        _assert(GRP_NEQ_NODE_NIL_5E8108, AI_C_5E80E0, 966);
    firstMsgId = message_FirstByCategory_46E464(targetGroup, 0);
    targetObj = message_GetById_46E422(firstMsgId);
    if ( !dst || !targetObj->target )
        return (math_pose *)targetObj->positionPtr;
    memcpy(dst, targetObj->positionPtr, 0x30u);
    raytest_GetWorldBoundingCenter_466142(targetObj->target, &dst->position);
    return dst;
}

uint16_t __cdecl ai_GetTargetGroupFirstMsgId_4025E1(struct aiSys_AiVars *aiVars)
{
    uint16_t targetGroup;

    targetGroup = aiVars->aimLockState.targetGroup;
    if ( targetGroup == 0xFFFF )
        _assert(GRP_NEQ_NODE_NIL_5E8140, AI_C_5E8118, 991);
    return message_FirstByCategory_46E464(targetGroup, 0);
}

void __cdecl ai_TargetingClearLockState_40262E(struct aiSys_AiVars *aiVars)
{
    ai_TargetLockClear_40208F(&aiVars->aimLockState);
}

void __cdecl ai_MarkMessageUntargetable_402644(struct message_object *msg)
{
    uint16_t flagWord;

    /* or cl, 10h: low byte only */
    flagWord = msg->flagWord;
    flagWord = (uint16_t)((flagWord & 0xFF00u) | (uint8_t)((flagWord & 0xFFu) | MSG_NOT_TARGETABLE));
    msg->flagWord = flagWord;
}

void __cdecl ai_MarkMessageTargetable_40265A(struct message_object *msg)
{
    msg->flagWord &= (uint16_t)~MSG_NOT_TARGETABLE;
}
