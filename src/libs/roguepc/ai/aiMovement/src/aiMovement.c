/**
 * @file aiMovement.c
 * @brief Spline-follow movement of the AI layer (movement state 1) and the
 *        movement-state control helpers: the per-tick state dispatcher, the
 *        spline-follow tick, the spline event dispatch and node handler, the
 *        sway and lean, the path-switch / speed / roll requests and the mode
 *        flags.
 *
 * x87 compares whose unordered (NaN) outcome differs from the C operator use
 * the AI_X87_* macros; each such site carries the address of its fcomp.
 * Float constants of the original are float literals; chains the original
 * keeps on the x87 stack (80 bit) are written in double.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\ai\ai_movement.c.
 */

#include "internal/aiMovement_internal.h"


char __cdecl aiMovement_ConfigureSway_403FBE(
        aiSys_AiVars *aiVars,
        float maxVariance,
        float scratchField0C,
        float turnLimitDeg)
{
    if ( aiVars->movementState != AIMOVE_SPLINE_FOLLOW )
        return 0;
    /* 0x403FD9: test ah,1 -- < 0 or NaN asserts */
    if ( AI_X87_LT_OR_UNORD(maxVariance, 0.0f) )
        _assert(MAXVARIANCE_GTEQ_ZERO_5E8180, AI_MOVEMENT_C_5E8150, 197);
    /* 0x404000: test ah,1 (< 0 or NaN), then 0x404010: test ah,41h (ordered > 360) */
    if ( AI_X87_LT_OR_UNORD(turnLimitDeg, 0.0f) || turnLimitDeg > 360.0f )
        _assert(TURNLIMIT_GTEQ_ZERO_AND_TURNLIMIT_LTEQ_360_5E81C4, AI_MOVEMENT_C_5E8194, 198);
    aiVars->moveView.swayAmplitudeTarget = maxVariance * 0.25f;
    aiVars->moveView.moveScratch.swayBankAtten = scratchField0C;
    aiVars->moveView.leanLimitDeg = turnLimitDeg;
    return 1;
}

void __cdecl aiMovement_RequestStrafeOffset_40406B(struct aiSys_AiVars *aiVars, struct math_vec3 *worldStrafeVec)
{
    double headingRadExt;
    math_matrix4x3 craftMatrix;
    math_matrix4x3 craftToLocal;
    math_pose *craftPose;
    math_vec3 localStrafe;
    float wobbleDeg;
    float headingRad;

    /* 0x404097: test ah,40h -- == 0 or NaN enters */
    if ( aiVars->movementState == AIMOVE_SPLINE_FOLLOW
      && AI_X87_EQ_OR_UNORD(aiVars->moveView.strafeDistance, 0.0f) )
    {
        craftPose = message_GetPositionById_46E438(aiVars->craftMsgId);
        math_BuildMatrix4x3FromPose_46F260(&craftMatrix, craftPose, 1.0f);
        math_InvertMatrix4x3_568400(&craftToLocal, &craftMatrix);
        math_TransformVector_5689D0(&craftToLocal, worldStrafeVec, &localStrafe);
        /* 0x4040F0, 0x404100: test ah,40h on x and y -- NaN counts as zero */
        if ( !AI_X87_EQ_OR_UNORD(localStrafe.x, 0.0f) || !AI_X87_EQ_OR_UNORD(localStrafe.y, 0.0f) )
        {
            math_Vec3Normalize_568A80(&localStrafe);
            headingRadExt = math_Atan2_568130(localStrafe.x, localStrafe.y);
            headingRad = (float)headingRadExt;
            /* sin of the unrounded atan2 result * 2.0f; * 45.0 (double) */
            wobbleDeg = (float)(sin(headingRadExt * (double)2.0f) * 45.0);
            aiVars->moveView.strafeHeadingDeg = headingRad * 57.29578f;
            aiVars->moveView.strafeDistance = (float)math_Vec3Length_568A50(worldStrafeVec);
            aiVars->moveView.strafeTimer = 0.0f;
            aiVars->moveView.strafeRate = 0.5f;
            aiVars->moveView.splineCursor.eulerAngles.z = aiVars->moveView.splineCursor.eulerAngles.z + wobbleDeg;
        }
    }
}

void __cdecl aiMovement_TickByState_404198(struct aiSys_AiVars *aiVars, float dt)
{
    switch ( aiVars->movementState )
    {
        case AIMOVE_SPLINE_FOLLOW:
            aiMovement_TickStateSplineFollow_40421D(aiVars, dt);
            break;
        case AIMOVE_CHASE_POINT:
            aiMovement_TickStateChasePoint_4069C9(aiVars, dt);
            break;
        case AIMOVE_PATROL_BOX:
            aiMovement_TickStatePatrolBox_406FEA(aiVars, dt);
            break;
        case AIMOVE_ROAM_ZONE:
            aiMovement_TickStateRoamZone_407AA4(aiVars, dt);
            break;
        default:
            return;
    }
}

void __cdecl aiMovement_TickStateSplineFollow_40421D(struct aiSys_AiVars *aiVars, float dt)
{
    double sinPhase;
    double strafeHeight;
    double groundHeight;
    double smoothHeight;
    double tiltDegA;
    double alignDegA;
    double tiltDegB;
    double alignDegB;
    float flattenDot;
    float followAngleArg;
    float bankAngleDeg;
    float tiltDotA;
    float alignDotA;
    float tiltDotB;
    float alignDotB;
    float bankCosNeg;
    float bankCosPos;
    double negStrafeDistance;
    double rampStartSpeed;
    math_vec3 tiltAxisB;
    float maxTiltStepB;
    math_quat tiltQuatB;
    float tiltAngleB;
    struct world_query_result groundQueryB;
    math_vec3 tiltAxisA;
    float maxTiltStepA;
    math_quat tiltQuatA;
    float tiltAngleA;
    struct world_query_result groundQueryA;
    math_vec3 bankAxis;
    math_quat bankQuat;
    struct damage_event hitEvent;
    math_vec3 strafeOffset;
    float strafeGroundHeight;
    math_quat strafeQuat;
    math_vec3 followOffsetRotated;
    math_vec3 followOffset;
    math_quat followQuat;
    aiSys_SplineDef *linkSplineDef;
    aiSys_SplineLink *linkTable;
    aiMovement_spline_event_node *eventEntry;
    math_vec3 flattenAxis;
    math_vec3 flattenSide;
    math_vec3 flattenUp;
    math_quat flattenQuat;
    float flattenAngleDeg;
    aiSys_SplineDef *endSplineDef;
    float savedEulerZ;
    struct aiMovement_spline_event_ping eventPing;
    uint8_t pathSwitchHold;
    math_vec3 prevPosition;
    math_matrix4x3 *axes;
    uint8_t sendGlobalPing;
    aiSys_MoveSplineView *moveBase;
    math_matrix4x3 rotation;

    moveBase = &aiVars->moveView;
    axes = (math_matrix4x3 *)message_GetPositionById_46E438(aiVars->craftMsgId);
    prevPosition = moveBase->refPosition;
    pathSwitchHold = 0;
    sendGlobalPing = 0;
    /* 0x40426F: delay != 0 (test ah,40h) -- NaN counts as equal, so a NaN delay does not
     * enter the gate; the indices are u8 */
    if ( !AI_X87_EQ_OR_UNORD(moveBase->pathSwitchDelay, 0.0f)
      || moveBase->pathSwitchFlagIdx
      || moveBase->pathSwitchCounterIdx )
    {
        if ( moveBase->pathSwitchDelay > 0.0f )
        {
            moveBase->pathSwitchDelay = moveBase->pathSwitchDelay - dt;
            if ( moveBase->pathSwitchDelay > 0.0f )
            {
                pathSwitchHold = 1;
                goto followOrientation;
            }
            moveBase->pathSwitchDelay = 0.0f;
        }
        /* hold while the flag differs from the wanted value (u8 vs u8) */
        if ( moveBase->pathSwitchFlagIdx
          && mission_GameSystemFlags_70547F[moveBase->pathSwitchFlagIdx] != moveBase->pathSwitchFlagValue )
        {
            pathSwitchHold = 1;
            goto followOrientation;
        }
        /* hold while the counter is below the threshold (signed) */
        if ( moveBase->pathSwitchCounterIdx
          && mission_Counters_70525C[moveBase->pathSwitchCounterIdx] < moveBase->pathSwitchCounterThreshold )
        {
            pathSwitchHold = 1;
            goto followOrientation;
        }
        if ( (aiVars->modeFlags272 & 2) != 0 )
        {
            moveBase->pathSwitchCounterIdx = 0;
            moveBase->pathSwitchFlagIdx = 0;
            eventPing.tag = 3;
            message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &eventPing);
        }
    }
    /* 0x4043B1: speed != targetSpeed (test ah,40h) -- NaN counts as equal, no ramp */
    if ( !AI_X87_EQ_OR_UNORD(moveBase->speed, moveBase->targetSpeed) )
    {
        moveBase->rampPhase = moveBase->rampRate * dt + moveBase->rampPhase;
        /* 0x4043DA: rampPhase < 1.0f (test ah,1) -- NaN takes the sine branch */
        if ( AI_X87_LT_OR_UNORD(moveBase->rampPhase, 1.0f) )
        {
            rampStartSpeed = moveBase->rampStartSpeed;
            sinPhase = sin((double)moveBase->rampPhase * (double)3.1415927f / (double)2.0f);
            moveBase->speed = (float)(sinPhase * (double)moveBase->speedDelta + rampStartSpeed);
        }
        else
        {
            moveBase->speed = moveBase->targetSpeed;
        }
        moveBase->progressRate = moveBase->speed / moveBase->splineDef->speedReference;
        if ( (aiVars->modeFlags272 & 1) != 0 )
        {
            eventPing.tag = 2;
            memcpy(&eventPing.slot0, &moveBase->speed, sizeof(eventPing.slot0));
            message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &eventPing);
        }
    }
    moveBase->progress = moveBase->progressRate * dt + moveBase->progress;
    if ( moveBase->progress > 1.0f )
    {
        ++moveBase->eventCounter;
        endSplineDef = moveBase->splineDef;
        if ( endSplineDef->endReachedCounterIdx )
        {
            if ( endSplineDef->endReachedCounterIdx <= 0 || endSplineDef->endReachedCounterIdx > 128 )
                _assert(
                    L3DSP_ENDREACHED_MODCOUNT_GT_ZERO_AND_L3DSP_ENDREACHED_MODCOUNT_LTEQ_MAX_GAME_COUNTERS_5E8224,
                    AI_MOVEMENT_C_5E81F4,
                    884);
            mission_Counters_70525C[endSplineDef->endReachedCounterIdx] += endSplineDef->endReachedCounterDelta;
        }
        if ( endSplineDef->endReachedFlagIdx )
        {
            if ( endSplineDef->endReachedFlagIdx <= 0 || endSplineDef->endReachedFlagIdx > 128 )
                _assert(
                    L3DSP_ENDREACHED_SETFLAG_GT_ZERO_AND_L3DSP_ENDREACHED_SETFLAG_LTEQ_MAX_GAME_FLAGS_5E82A8,
                    AI_MOVEMENT_C_5E8278,
                    889);
            if ( (unsigned int)endSplineDef->endReachedFlagVal >= 2u )
                _assert(
                    L3DSP_ENDREACHED_SETFLAG_TO_EQ_ZERO_OR_L3DSP_ENDREACHED_SETFLAG_TO_EQ_ONE_5E8328,
                    AI_MOVEMENT_C_5E82F8,
                    890);
            /* stores the low byte of endReachedFlagVal */
            mission_GameSystemFlags_70547F[endSplineDef->endReachedFlagIdx] = (uint8_t)endSplineDef->endReachedFlagVal;
        }
        if ( !aiMovement_DispatchSplineEvents_405339(aiVars, moveBase) )
        {
            aiVars->splineEndReached = 1;
            return;
        }
        /* overshoot rescaled to the new spline; one x87 chain, no zero checks */
        moveBase->progress = (float)(((double)moveBase->progress - (double)1.0f)
                                     / (double)moveBase->progressRate
                                     * ((double)moveBase->speed / (double)moveBase->nextSplineDef->speedReference));
        moveBase->progressRate = moveBase->speed / moveBase->nextSplineDef->speedReference;
        moveBase->splineDef = moveBase->nextSplineDef;
        moveBase->nextSplineDef = 0;
        moveBase->splineCursor.spline.field_0 = moveBase->splineDef->nodeCount;
        moveBase->splineCursor.spline.controlPoints = moveBase->splineDef->controlPoints;
        moveBase->splineCursor.spline.knots = &moveBase->splineDef->controlPoints[3 * moveBase->splineCursor.spline.field_0];
        savedEulerZ = moveBase->splineCursor.eulerAngles.z;
        mathUtility_ComputeSplineOrientationNoBank_43D5F5(
            &moveBase->splineCursor.spline,
            &moveBase->splineDef->origin,
            &moveBase->refPosition,
            &moveBase->splineCursor.eulerAngles,
            moveBase->progress);
        moveBase->splineCursor.eulerAngles.z = savedEulerZ;
        moveBase->attachmentIdx = 0;
        if ( moveBase->splineDef->attachmentCount )
            moveBase->nextAttachmentDist = moveBase->splineDef->attachments->distance;
        else
            moveBase->nextAttachmentDist = 10.0f;
    }
followOrientation:
    mathUtility_ComputeSplineFollowOrientation_43D62A(
        &moveBase->splineCursor.spline,
        &moveBase->splineDef->origin,
        &moveBase->refPosition,
        &moveBase->splineCursor.eulerAngles,
        moveBase->bankGain,
        1.0f,
        moveBase->progress);
    /* velocity = (refPosition - prevPosition) / dt, no dt zero check */
    axes->m[9] = (moveBase->refPosition.x - prevPosition.x) / dt;
    axes->m[10] = (moveBase->refPosition.y - prevPosition.y) / dt;
    axes->m[11] = (moveBase->refPosition.z - prevPosition.z) / dt;
    math_SetRotationMatrixZ_568900(&rotation, moveBase->splineCursor.eulerAngles.z);
    math_RotateMatrixX_5686B0(&rotation, moveBase->splineCursor.eulerAngles.x);
    math_RotateMatrixY_568790(&rotation, moveBase->splineCursor.eulerAngles.y);
    axes->m[6] = rotation.m[1];
    axes->m[7] = rotation.m[4];
    axes->m[8] = rotation.m[7];
    axes->m[3] = rotation.m[2];
    axes->m[4] = rotation.m[5];
    axes->m[5] = rotation.m[8];
    /* level the basis: rotate m[6] and m[3] about cross(m[6], m[3]) by
     * asin(dot(m[3], up')) * 57.29578f deg, up' derived from world (0,1,0) */
    if ( (aiVars->modeFlags272 & 8) != 0 )
    {
        flattenUp.x = 0.0f;
        flattenUp.y = 1.0f;
        flattenUp.z = 0.0f;
        math_Vec3Cross_568B20(&flattenAxis, (math_vec3 *)&axes->m[6], (math_vec3 *)&axes->m[3]);
        math_Vec3Cross_568B20(&flattenSide, &flattenUp, &flattenAxis);
        math_Vec3Normalize_568A80(&flattenSide);
        math_Vec3Cross_568B20(&flattenUp, &flattenAxis, &flattenSide);
        math_Vec3Normalize_568A80(&flattenUp);
        flattenDot = (float)math_Vec3Dot_568B00((math_vec3 *)&axes->m[3], &flattenUp);
        flattenAngleDeg = (float)(math_Asin_568020(flattenDot) * (double)57.29578f);
        math_QuatFromUnitAxisAngle_568CE0(&flattenQuat, &flattenAxis, flattenAngleDeg);
        math_QuatRotateVector_568D90(&flattenQuat, (math_vec3 *)&axes->m[6], &flattenUp);
        *(math_vec3 *)&axes->m[6] = flattenUp;
        math_QuatRotateVector_568D90(&flattenQuat, (math_vec3 *)&axes->m[3], &flattenUp);
        *(math_vec3 *)&axes->m[3] = flattenUp;
    }
    if ( moveBase->progress >= moveBase->nextAttachmentDist )
    {
        linkSplineDef = moveBase->splineDef;
        linkTable = (aiSys_SplineLink *)&linkSplineDef->_padD4[linkSplineDef->linkTableOffset];
        /* line 981 tests link[attachmentIdx].ObjectCategory == 7 (sphere) while the dispatch
         * below uses link[attachment.linkIdx]; continues. u16 reads, zero-extended. */
        if ( linkTable[moveBase->attachmentIdx].objectCategory != 7 )
            _assert(LINK_SP_EVENTIDX_OBJECTCATEGORY_EQ_L3D_CAT_TYPE_SPHERE_5E83A0, AI_MOVEMENT_C_5E8370, 981);
        eventEntry = (aiMovement_spline_event_node *)l3d_LevelData_704040->splines[
            linkTable[moveBase->splineDef->attachments[moveBase->attachmentIdx].linkIdx].splineIdx];
        sendGlobalPing = (uint8_t)aiMovement_HandleSplineEvent_406104(aiVars, eventEntry);
        /* 0x4049B1: signed jge */
        if ( ++moveBase->attachmentIdx >= moveBase->splineDef->attachmentCount )
            moveBase->nextAttachmentDist = 10.0f;
        else
            moveBase->nextAttachmentDist = moveBase->splineDef->attachments[moveBase->attachmentIdx].distance;
    }
    /* 0x4049E0: followParamA > 0.0f (test ah,41h) -- <= 0 or NaN copies refPosition */
    if ( AI_X87_LE_OR_UNORD(moveBase->followParamA, 0.0f) )
    {
        axes->m[0] = moveBase->refPosition.x;
        axes->m[1] = moveBase->refPosition.y;
        axes->m[2] = moveBase->refPosition.z;
    }
    else
    {
        followOffset.x = 0.0f;
        followOffset.y = moveBase->followParamA * 0.25f;
        followOffset.z = 0.0f;
        followAngleArg = -moveBase->followParamB;
        math_QuatFromUnitAxisAngle_568CE0(&followQuat, (math_vec3 *)&axes->m[3], followAngleArg);
        math_QuatRotateVector_568D90(&followQuat, &followOffset, &followOffsetRotated);
        axes->m[0] = moveBase->refPosition.x + followOffsetRotated.x;
        axes->m[1] = moveBase->refPosition.y + followOffsetRotated.y;
        axes->m[2] = moveBase->refPosition.z + followOffsetRotated.z;
    }
    if ( moveBase->strafeDistance > 0.0f )
    {
        moveBase->strafeTimer = dt * moveBase->strafeRate + moveBase->strafeTimer;
        /* strafeTimer < 1.0f or NaN applies the strafe */
        if ( moveBase->strafeTimer >= 1.0f )
        {
            moveBase->strafeDistance = 0.0f;
        }
        else
        {
            strafeOffset.z = 0.0f;
            strafeOffset.x = 0.0f;
            negStrafeDistance = -(double)moveBase->strafeDistance;
            /* cos(timer * 2.0f * 3.1415927f); 1.0 and 2.0 after the cosine are doubles */
            strafeOffset.y = (float)((1.0 - (cos((double)moveBase->strafeTimer * (double)2.0f * (double)3.1415927f) + 1.0) / 2.0)
                                     * negStrafeDistance);
            math_QuatFromUnitAxisAngle_568CE0(&strafeQuat, (math_vec3 *)&axes->m[3], moveBase->strafeHeadingDeg);
            math_QuatRotateVector_568D90(&strafeQuat, &strafeOffset, &strafeOffset);
            axes->m[0] = axes->m[0] + strafeOffset.x;
            axes->m[1] = axes->m[1] + strafeOffset.y;
            axes->m[2] = axes->m[2] + strafeOffset.z;
            strafeHeight = world_QueryHeightAndNormal_4C8BA0(
                               axes->m[0],
                               axes->m[2],
                               &camera_QueryHeightAndNormalContext_7064A4,
                               0);
            strafeGroundHeight = (float)strafeHeight;
            (void)strafeGroundHeight;
            /* 0x404BF3: unrounded height < y (test ah,1) -- NaN also sends; craft below the
             * terrain (Y-down) */
            if ( AI_X87_LT_OR_UNORD(strafeHeight, (double)axes->m[1]) )
            {
                hitEvent.projectileMsgId = 0xFFFF;
                hitEvent.senderTargetMsgId = 0xFFFF;
                hitEvent.weaponClass = 7;
                hitEvent.damageAmount = 0xFFFF;
                hitEvent.impactOrigin = 0;
                message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_HIT, &hitEvent);
            }
        }
    }
    /* sway and lean skipped while the path-switch gate holds */
    if ( !pathSwitchHold )
        aiMovement_ApplySwayAndLean_405788(aiVars, moveBase, axes, dt);
    /* 0x404C83, 0x404C99: != 0 (test ah,40h) -- NaN counts as 0 */
    if ( !AI_X87_EQ_OR_UNORD(moveBase->rollPhase, 0.0f) || !AI_X87_EQ_OR_UNORD(moveBase->rollRate, 0.0f) )
    {
        if ( moveBase->rollRate > 0.0f )
        {
            moveBase->rollPhase = moveBase->rollRate * dt + moveBase->rollPhase;
            if ( moveBase->rollPhase > 1.0f )
            {
                moveBase->rollPhase = 1.0f;
                moveBase->rollRate = 0.0f;
            }
        }
        /* 0x404D19: rollRate < 0.0f (test ah,1) -- NaN taken */
        else if ( AI_X87_LT_OR_UNORD(moveBase->rollRate, 0.0f) )
        {
            moveBase->rollPhase = moveBase->rollRate * dt + moveBase->rollPhase;
            /* 0x404D4D: rollPhase < 0.0f (test ah,1) -- NaN clamps */
            if ( AI_X87_LT_OR_UNORD(moveBase->rollPhase, 0.0f) )
            {
                moveBase->rollPhase = 0.0f;
                moveBase->rollRate = 0.0f;
            }
        }
        math_Vec3Cross_568B20(&bankAxis, (math_vec3 *)&axes->m[6], (math_vec3 *)&axes->m[3]);
        /* angle = acos(cos(phase * 3.1415927f)) * 57.29578f / 2.0f, cosine rounded to float first */
        if ( moveBase->splineDef->bankDirFlag )
        {
            bankCosNeg = (float)cos((double)moveBase->rollPhase * (double)3.1415927f);
            bankAngleDeg = (float)(-math_Acos_568110(bankCosNeg) * (double)57.29578f / (double)2.0f);
        }
        else
        {
            bankCosPos = (float)cos((double)moveBase->rollPhase * (double)3.1415927f);
            bankAngleDeg = (float)(math_Acos_568110(bankCosPos) * (double)57.29578f / (double)2.0f);
        }
        math_QuatFromUnitAxisAngle_568CE0(&bankQuat, &bankAxis, bankAngleDeg);
        math_QuatRotateVector_568D90(&bankQuat, (math_vec3 *)&axes->m[3], &bankAxis);
        *(math_vec3 *)&axes->m[3] = bankAxis;
        math_QuatRotateVector_568D90(&bankQuat, (math_vec3 *)&axes->m[6], &bankAxis);
        *(math_vec3 *)&axes->m[6] = bankAxis;
    }
    /* node opcode 0x4E: send the tag-7 ping and return; terrain follow skipped */
    if ( sendGlobalPing )
    {
        message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &aiMovement_SplineAllegiancePing_645A18);
    }
    else if ( (aiVars->modeFlags272 & 4) != 0 )
    {
        if ( (aiVars->modeFlags272 & 0x10) != 0 )
        {
            smoothHeight = world_QueryHeightAndNormalSmooth_4C8FB1(
                               axes->m[0],
                               axes->m[2],
                               &camera_QueryHeightAndNormalContext_7064A4,
                               &groundQueryA);
            axes->m[1] = (float)(smoothHeight - (double)moveBase->groundClearance * (double)0.25f);
            tiltDotA = (float)math_Vec3Dot_568B00(&moveBase->splineCursor.terrainUpAxis, &groundQueryA.normal);
            tiltDegA = math_Acos_568110(tiltDotA) * (double)57.29578f;
            tiltAngleA = (float)tiltDegA;
            /* 0x404F8E: unrounded angle vs 9.9999997e-05f (test ah,41h) -- <= or NaN copies the normal */
            if ( AI_X87_LE_OR_UNORD(tiltDegA, (double)0.000099999997f) )
            {
                moveBase->splineCursor.terrainUpAxis = groundQueryA.normal;
            }
            else
            {
                maxTiltStepA = 30.0f * dt;
                if ( tiltAngleA > maxTiltStepA )
                    tiltAngleA = maxTiltStepA;
                math_Vec3Cross_568B20(&tiltAxisA, &moveBase->splineCursor.terrainUpAxis, &groundQueryA.normal);
                math_QuatFromAxisAngle_568C50(&tiltQuatA, &tiltAxisA, tiltAngleA);
                math_QuatRotateVector_568D90(&tiltQuatA, &moveBase->splineCursor.terrainUpAxis, &tiltAxisA);
                moveBase->splineCursor.terrainUpAxis = tiltAxisA;
            }
            alignDotA = (float)math_Vec3Dot_568B00(&moveBase->splineCursor.terrainUpAxis, (math_vec3 *)&axes->m[6]);
            alignDegA = math_Acos_568110(alignDotA) * (double)57.29578f;
            tiltAngleA = (float)alignDegA;
            /* unrounded angle, ordered > (NaN skips) */
            if ( alignDegA > (double)0.000099999997f )
            {
                math_Vec3Cross_568B20(&tiltAxisA, (math_vec3 *)&axes->m[6], &moveBase->splineCursor.terrainUpAxis);
                math_QuatFromAxisAngle_568C50(&tiltQuatA, &tiltAxisA, tiltAngleA);
                math_QuatRotateVector_568D90(&tiltQuatA, (math_vec3 *)&axes->m[3], &tiltAxisA);
                *(math_vec3 *)&axes->m[3] = tiltAxisA;
                math_QuatRotateVector_568D90(&tiltQuatA, (math_vec3 *)&axes->m[6], &tiltAxisA);
                *(math_vec3 *)&axes->m[6] = tiltAxisA;
            }
        }
        else
        {
            groundHeight = world_QueryHeightAndNormal_4C8BA0(
                               axes->m[0],
                               axes->m[2],
                               &camera_QueryHeightAndNormalContext_7064A4,
                               0);
            axes->m[1] = (float)(groundHeight - (double)moveBase->groundClearance * (double)0.25f);
        }
    }
    /* only modeFlags272 & 0x10: orient to the smooth normal, height untouched */
    else if ( (aiVars->modeFlags272 & 0x10) != 0 )
    {
        world_QueryHeightAndNormalSmooth_4C8FB1(
            axes->m[0],
            axes->m[2],
            &camera_QueryHeightAndNormalContext_7064A4,
            &groundQueryB);
        tiltDotB = (float)math_Vec3Dot_568B00(&moveBase->splineCursor.terrainUpAxis, &groundQueryB.normal);
        tiltDegB = math_Acos_568110(tiltDotB) * (double)57.29578f;
        tiltAngleB = (float)tiltDegB;
        /* 0x405193: unrounded angle vs 9.9999997e-05f (test ah,41h) -- <= or NaN copies the normal */
        if ( AI_X87_LE_OR_UNORD(tiltDegB, (double)0.000099999997f) )
        {
            moveBase->splineCursor.terrainUpAxis = groundQueryB.normal;
        }
        else
        {
            maxTiltStepB = 30.0f * dt;
            if ( tiltAngleB > maxTiltStepB )
                tiltAngleB = maxTiltStepB;
            math_Vec3Cross_568B20(&tiltAxisB, &moveBase->splineCursor.terrainUpAxis, &groundQueryB.normal);
            math_QuatFromAxisAngle_568C50(&tiltQuatB, &tiltAxisB, tiltAngleB);
            math_QuatRotateVector_568D90(&tiltQuatB, &moveBase->splineCursor.terrainUpAxis, &tiltAxisB);
            moveBase->splineCursor.terrainUpAxis = tiltAxisB;
        }
        alignDotB = (float)math_Vec3Dot_568B00(&moveBase->splineCursor.terrainUpAxis, (math_vec3 *)&axes->m[6]);
        alignDegB = math_Acos_568110(alignDotB) * (double)57.29578f;
        tiltAngleB = (float)alignDegB;
        if ( alignDegB > (double)0.000099999997f )
        {
            math_Vec3Cross_568B20(&tiltAxisB, (math_vec3 *)&axes->m[6], &moveBase->splineCursor.terrainUpAxis);
            math_QuatFromAxisAngle_568C50(&tiltQuatB, &tiltAxisB, tiltAngleB);
            math_QuatRotateVector_568D90(&tiltQuatB, (math_vec3 *)&axes->m[3], &tiltAxisB);
            *(math_vec3 *)&axes->m[3] = tiltAxisB;
            math_QuatRotateVector_568D90(&tiltQuatB, (math_vec3 *)&axes->m[6], &tiltAxisB);
            *(math_vec3 *)&axes->m[6] = tiltAxisB;
        }
    }
}

char __cdecl aiMovement_DispatchSplineEvents_405339(
        aiSys_AiVars *aiVars,
        aiSys_MoveSplineView *moveBase)
{
    int flagIdx;
    int flagState;
    int counterIdx;
    aiSys_SplineDef *jumpSplineDef;
    char name[64];
    aiSys_SplineEventEntry *event;
    int eventIdx;
    const char *eventString;

    event = moveBase->splineDef->events;
    for ( eventIdx = 0; eventIdx < 8; ++event, ++eventIdx )
    {
        eventString = (const char *)&moveBase->splineDef->_pad0[event->stringOffset];
        switch ( event->type )
        {
            case 1u:
                /* eventCounter > ftol(param1) (signed jg) -> next entry */
                if ( moveBase->eventCounter > (int)event->param1 )
                    continue;
                moveBase->nextSplineDef = moveBase->splineDef;
                return 1;
            case 2u:
                /* 0x4053CE: opt1 < 0.0f (test ah,1, NaN asserts) or ordered > 256.0f; continues */
                if ( AI_X87_LT_OR_UNORD(event->param1, 0.0f) || event->param1 > 256.0f )
                    _assert(CHOICE_OPT1_GTEQ_ZERO_AND_CHOICE_OPT1_LTEQ_LAST_GAME_SYSTEM_FLAG_5E840C, AI_MOVEMENT_C_5E83DC, 258);
                /* 0x40540B, 0x40541E: opt2 != 0.0f && opt2 != 1.0f (test ah,40h) -- NaN counts as
                 * equal, no assert; continues */
                if ( !AI_X87_EQ_OR_UNORD(event->param2, 0.0f) && !AI_X87_EQ_OR_UNORD(event->param2, 1.0f) )
                    _assert(CHOICE_OPT2_EQ_ZERO_OR_CHOICE_OPT2_EQ_ONE_5E8478, AI_MOVEMENT_C_5E8448, 259);
                flagIdx = (int)event->param1;
                flagState = (uint8_t)aiMovement_GetGameSystemFlag_40572E(aiVars, flagIdx);
                if ( (unsigned int)flagState != (unsigned int)(int)event->param2 )
                    continue;
                ai_PipeStringTokenN_401610(eventString, 0, name);
                moveBase->nextSplineDef = (aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(name);
                if ( !moveBase->nextSplineDef )
                    _assert(SPLINE_NEXT_NEQ_NULL_5E84D0, AI_MOVEMENT_C_5E84A0, 265);
                moveBase->eventCounter = 0;
                return 1;
            case 3u:
                /* 0x4054D1: opt1 < 0.0f (test ah,1, NaN asserts) or ordered > 128.0f; continues */
                if ( AI_X87_LT_OR_UNORD(event->param1, 0.0f) || event->param1 > 128.0f )
                    _assert(CHOICE_OPT1_GTEQ_ZERO_AND_CHOICE_OPT1_LTEQ_MAX_GAME_COUNTERS_5E8518, AI_MOVEMENT_C_5E84E8, 272);
                /* index not range-checked; signed jl */
                if ( (int)event->param1 <= 0
                  || (counterIdx = (int)event->param1,
                      mission_Counters_70525C[counterIdx] < (int)event->param2) )
                    continue;
                ai_PipeStringTokenN_401610(eventString, 0, name);
                moveBase->nextSplineDef = (aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(name);
                if ( !moveBase->nextSplineDef )
                    _assert(SPLINE_NEXT_NEQ_NULL_5E8580, AI_MOVEMENT_C_5E8550, 277);
                moveBase->eventCounter = 0;
                return 1;
            case 4u:
                ai_PipeStringPickRandom_4016D0(eventString, name);
                moveBase->nextSplineDef = (aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(name);
                if ( !moveBase->nextSplineDef )
                    _assert(SPLINE_NEXT_NEQ_NULL_5E85C8, AI_MOVEMENT_C_5E8598, 286);
                moveBase->eventCounter = 0;
                return 1;
            case 5u:
                ai_PipeStringTokenN_401610(eventString, 0, name);
                moveBase->nextSplineDef = (aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(name);
                if ( !moveBase->nextSplineDef )
                    _assert(SPLINE_NEXT_NEQ_NULL_5E8610, AI_MOVEMENT_C_5E85E0, 293);
                moveBase->eventCounter = 0;
                return 1;
            case 6u:
                if ( (unsigned int)(int)event->param1 == 1 )
                    aiVars->destroyOnDeathFlag = 1;
                return 0;
            case 7u:
                ai_PipeStringTokenN_401610(eventString, 0, name);
                moveBase->nextSplineDef = (aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(name);
                if ( !moveBase->nextSplineDef )
                    _assert(SPLINE_NEXT_NEQ_NULL_5E8658, AI_MOVEMENT_C_5E8628, 308);
                jumpSplineDef = moveBase->nextSplineDef;
                moveBase->eventCounter = 0;
                /* raw dword copy of param1 */
                memcpy(&moveBase->pathSwitchDelay, &event->param1, sizeof(moveBase->pathSwitchDelay));
                if ( jumpSplineDef->bankDirFlag == 1 )
                    moveBase->splineCursor.eulerAngles.z = moveBase->splineCursor.eulerAngles.z + 180.0f;
                return 1;
            default:
                /* type 0 or > 7 */
                moveBase->nextSplineDef = moveBase->splineDef;
                return 1;
        }
    }
    /* all 8 entries passed: repeat the current spline */
    moveBase->nextSplineDef = moveBase->splineDef;
    return 1;
}

char __cdecl aiMovement_GetGameSystemFlag_40572E(aiSys_AiVars *aiVars, int flagIdx)
{
    (void)aiVars;
    /* signed jge */
    if ( flagIdx < 0 )
        _assert(FLAG_GTEQ_ZERO_5E86A0, AI_MOVEMENT_C_5E8670, 223);
    if ( !flagIdx )
        return 1;
    /* signed jg */
    if ( flagIdx > 128 )
        return ai_null_401711();
    return mission_GameSystemFlags_70547F[flagIdx] != 0;
}

void __cdecl aiMovement_ApplySwayAndLean_405788(
        aiSys_AiVars *aiVars,
        aiSys_MoveSplineView *splineCursorAlias,
        math_matrix4x3 *axes,
        float dt)
{
    double swayBSpanExt;
    double bankAttenDegExt;
    double leanDegExt;
    float slerpT;
    float swayHeadingArg;
    float leanCos;
    float leanQuatArg;
    double swayBStartSpill;
    int randSwayBNeg;
    int randSwayBPos;
    double swayAStartSpill;
    int randSwayA;
    math_quat slerpQuat;
    math_vec3 moveVec;
    math_vec3 leanAxis;
    math_vec3 moveDelta;
    math_quat leanQuat;
    float leanDeg;
    float swayBMinStep;
    float swayBStep;
    float swayBRange;
    float swayAMinStep;
    float swayAStep;
    float swayARange;
    math_vec3 swayOffsetWorld;
    float targetAmplitude;
    float bankAttenDeg;
    math_vec3 swayOffsetLocal;
    math_quat swayHeadingQuat;
    aiSys_MoveSplineView *view = splineCursorAlias;
    aiSys_MoveScratch *scratch = &splineCursorAlias->moveScratch;

    (void)aiVars;
    /* 0x405797, 0x4057AA, 0x4057BD: == 0 (test ah,40h) x3 -- NaN counts as zero */
    if ( AI_X87_EQ_OR_UNORD(view->swayAmplitudeTarget, 0.0f)
      && AI_X87_EQ_OR_UNORD(view->swayAmplitudeOverride, 0.0f)
      && AI_X87_EQ_OR_UNORD(view->swayAmplitude, 0.0f) )
    {
        math_QuatFromAxisIndex_568BB0(&view->leanQuat, 2u, 0.0f);
        scratch->prevMoveX = 0.0f;
        scratch->prevMoveY = 0.0f;
        scratch->prevMoveZ = 0.0f;
        return;
    }
    /* 0x4057D4: override == 0 (test ah,40h) -- NaN counts as zero */
    if ( AI_X87_EQ_OR_UNORD(view->swayAmplitudeOverride, 0.0f) )
        targetAmplitude = view->swayAmplitudeTarget;
    else
        targetAmplitude = view->swayAmplitudeOverride;
    /* 0x4057FB: swayAmplitude != target (test ah,40h) -- NaN counts as equal, no ramp */
    if ( !AI_X87_EQ_OR_UNORD(view->swayAmplitude, targetAmplitude) )
    {
        /* 0x40580F: rate == 0 (test ah,40h) -- NaN counts as zero */
        if ( AI_X87_EQ_OR_UNORD(view->swayAmplitudeRate, 0.0f) )
        {
            /* 0x405822: swayRampTime == 0 (test ah,40h) -- NaN counts as zero */
            if ( AI_X87_EQ_OR_UNORD(scratch->swayRampTime, 0.0f) )
                view->swayAmplitudeRate = 100000.0f;
            else
                view->swayAmplitudeRate = (float)(fabs((double)targetAmplitude - (double)view->swayAmplitude)
                                                  / (double)scratch->swayRampTime);
        }
        /* swayAmplitude < target or NaN takes the increase branch */
        if ( view->swayAmplitude >= targetAmplitude )
        {
            view->swayAmplitude = view->swayAmplitude - view->swayAmplitudeRate * dt;
            /* snaps only when ordered > */
            if ( (double)targetAmplitude + (double)0.0099999998f > (double)view->swayAmplitude )
            {
                view->swayAmplitude = targetAmplitude;
                view->swayAmplitudeRate = 0.0f;
            }
        }
        else
        {
            view->swayAmplitude = view->swayAmplitudeRate * dt + view->swayAmplitude;
            /* 0x40588F: target - 0.01f < swayAmplitude (test ah,1) -- NaN snaps */
            if ( AI_X87_LT_OR_UNORD((double)targetAmplitude - (double)0.0099999998f, (double)view->swayAmplitude) )
            {
                view->swayAmplitude = targetAmplitude;
                view->swayAmplitudeRate = 0.0f;
            }
        }
    }
    scratch->swayATimer = scratch->swayATimer - dt;
    /* 0x40590A: swayATimer <= 0 (test ah,41h) -- NaN fires; first rand() of the call */
    if ( AI_X87_LE_OR_UNORD(scratch->swayATimer, 0.0f) )
    {
        scratch->swayATimer = 120.0f;
        swayARange = 0.40000001f;   /* 0x3ECCCCCD */
        swayAMinStep = 0.1f;        /* 0x3DCCCCCD */
        randSwayA = rand() & 0x7F;
        swayAStep = (float)(fabs(((double)randSwayA - (double)64.0f) / ((double)64.0f / (double)swayARange))
                            + (double)swayAMinStep);
        /* 0x405978: swayADelta <= 0 (test ah,41h) -- NaN takes the add branch */
        if ( AI_X87_LE_OR_UNORD(scratch->swayADelta, 0.0f) )
        {
            scratch->swayATarget = scratch->swayATarget + swayAStep;
            if ( scratch->swayATarget > 1.0f )
                scratch->swayATarget = 1.0f;
        }
        else
        {
            scratch->swayATarget = scratch->swayATarget - swayAStep;
            /* 0x4059A3: swayATarget < 0 (test ah,1) -- NaN clamps */
            if ( AI_X87_LT_OR_UNORD(scratch->swayATarget, 0.0f) )
                scratch->swayATarget = 0.0f;
        }
        scratch->swayAPhase = 0.0f;
        scratch->swayAStart = scratch->swayAValue;
        scratch->swayADelta = scratch->swayATarget - scratch->swayAStart;
    }
    /* 0x405A3D: swayAValue == swayATarget (test ah,40h) -- NaN counts as equal */
    if ( AI_X87_EQ_OR_UNORD(scratch->swayAValue, scratch->swayATarget) )
    {
        scratch->swayATimer = 0.0f;
    }
    else
    {
        /* phase step s * swayAPhaseStep per call, not dt-scaled */
        scratch->swayAPhase = (float)((double)view->speed / (double)4.0f * (double)scratch->swayAPhaseStep
                                      + (double)scratch->swayAPhase);
        /* 0x405A7B: swayAPhase < 1 (test ah,1) -- NaN takes the cosine branch */
        if ( AI_X87_LT_OR_UNORD(scratch->swayAPhase, 1.0f) )
        {
            swayAStartSpill = scratch->swayAStart;
            scratch->swayAValue = (float)((1.0 - cos((double)scratch->swayAPhase * (double)3.1415927f))
                                          / 2.0
                                          * (double)scratch->swayADelta
                                          + swayAStartSpill);
        }
        else
        {
            scratch->swayAValue = scratch->swayATarget;
            scratch->swayATimer = 0.0f;
        }
    }
    scratch->swayBTimer = scratch->swayBTimer - dt;
    /* 0x405B26: swayBTimer <= 0 (test ah,41h) -- NaN fires; rand() after sway A's */
    if ( AI_X87_LE_OR_UNORD(scratch->swayBTimer, 0.0f) )
    {
        scratch->swayBTimer = 120.0f;
        swayBRange = 170.0f;
        swayBMinStep = 10.0f;
        /* swayBDelta < 0 or NaN takes the positive branch */
        if ( scratch->swayBDelta >= 0.0f )
        {
            randSwayBNeg = rand() & 0x7F;
            swayBStep = (float)-(fabs(((double)randSwayBNeg - (double)64.0f) / ((double)64.0f / (double)swayBRange))
                                 + (double)swayBMinStep);
        }
        else
        {
            randSwayBPos = rand() & 0x7F;
            swayBStep = (float)(fabs(((double)randSwayBPos - (double)64.0f) / ((double)64.0f / (double)swayBRange))
                                + (double)swayBMinStep);
        }
        swayBStep = (float)((double)view->speed / (double)4.0f * (double)swayBStep);
        scratch->swayBTarget = (float)fmod((double)scratch->swayBHeadingDeg + (double)swayBStep + (double)360.0f,
                                           360.0);
        scratch->swayBPhase = 0.0f;
        scratch->swayBStart = scratch->swayBHeadingDeg;
        swayBSpanExt = fabs((double)scratch->swayBTarget - (double)scratch->swayBStart);
        swayBStep = (float)swayBSpanExt;
        /* unrounded fabs result vs 180.0f; 360 - uses the float */
        if ( swayBSpanExt > (double)180.0f )
            swayBStep = 360.0f - swayBStep;
        /* end heading fmod(start + d, 360) */
        swayBRange = (float)fmod((double)scratch->swayBStart + (double)swayBStep, 360.0);
        /* 0x405CA8 ordered >, then 0x405CC1: target + 1 < end (test ah,1) -- NaN negates */
        if ( (double)scratch->swayBTarget - (double)1.0f > (double)swayBRange
          || AI_X87_LT_OR_UNORD((double)scratch->swayBTarget + (double)1.0f, (double)swayBRange) )
        {
            swayBStep = swayBStep * -1.0f;
        }
        scratch->swayBDelta = swayBStep;
    }
    /* 0x405CF5: swayBHeadingDeg == swayBTarget (test ah,40h) -- NaN counts as equal */
    if ( AI_X87_EQ_OR_UNORD(scratch->swayBHeadingDeg, scratch->swayBTarget) )
    {
        scratch->swayBTimer = 0.0f;
    }
    else
    {
        /* phase step swayBPhaseStep per call, not dt-scaled */
        scratch->swayBPhase = scratch->swayBPhase + scratch->swayBPhaseStep;
        /* 0x405D27: swayBPhase < 1 (test ah,1) -- NaN takes the cosine branch */
        if ( AI_X87_LT_OR_UNORD(scratch->swayBPhase, 1.0f) )
        {
            swayBStartSpill = scratch->swayBStart;
            scratch->swayBHeadingDeg = (float)((1.0 - cos((double)scratch->swayBPhase * (double)3.1415927f))
                                               / 2.0
                                               * (double)scratch->swayBDelta
                                               + swayBStartSpill);
        }
        else
        {
            scratch->swayBHeadingDeg = scratch->swayBTarget;
            scratch->swayBTimer = 0.0f;
        }
    }
    scratch->swayBHeadingDeg = (float)fmod((double)scratch->swayBHeadingDeg, 360.0);
    swayOffsetLocal.x = 0.0f;
    /* cos(swayAValue * 3.14159274f) * swayAmplitude * 0.25 (double 0.25) */
    swayOffsetLocal.y = (float)(cos((double)scratch->swayAValue * (double)3.1415927f)
                                * (double)view->swayAmplitude
                                * 0.25);
    bankAttenDegExt = (double)view->speed
                    / (double)4.0f
                    * (double)scratch->swayBankAtten
                    * (double)view->splineCursor.eulerAngles.z;
    bankAttenDeg = (float)bankAttenDegExt;
    /* unrounded product vs 90.0f: < 90 or NaN takes the cosine of the float * 0.0174532924f */
    if ( bankAttenDegExt >= (double)90.0f )
        swayOffsetLocal.y = 0.0f;
    else
        swayOffsetLocal.y = (float)(cos((double)bankAttenDeg * (double)0.017453292f) * (double)swayOffsetLocal.y);
    swayOffsetLocal.y = (float)((double)view->speed / (double)4.0f * (double)swayOffsetLocal.y);
    swayOffsetLocal.z = 0.0f;
    swayHeadingArg = -scratch->swayBHeadingDeg;
    math_QuatFromUnitAxisAngle_568CE0(&swayHeadingQuat, (math_vec3 *)&axes->m[3], swayHeadingArg);
    math_QuatRotateVector_568D90(&swayHeadingQuat, &swayOffsetLocal, &swayOffsetWorld);
    axes->m[0] = axes->m[0] + swayOffsetWorld.x;
    axes->m[1] = axes->m[1] + swayOffsetWorld.y;
    axes->m[2] = axes->m[2] + swayOffsetWorld.z;
    moveVec.x = axes->m[9] + swayOffsetWorld.x;
    moveVec.y = axes->m[10] + swayOffsetWorld.y;
    moveVec.z = axes->m[11] + swayOffsetWorld.z;
    moveDelta.x = moveVec.x - scratch->prevMoveX;
    moveDelta.y = moveVec.y - scratch->prevMoveY;
    moveDelta.z = moveVec.z - scratch->prevMoveZ;
    scratch->prevMoveX = moveVec.x;
    scratch->prevMoveY = moveVec.y;
    scratch->prevMoveZ = moveVec.z;
    /* both lengths ordered > 1e-5f */
    if ( math_Vec3Length_568A50(&moveVec) > (long double)0.0000099999997f
      && math_Vec3Length_568A50(&moveDelta) > (long double)0.0000099999997f )
    {
        math_Vec3Normalize_568A80(&moveVec);
        math_Vec3Normalize_568A80(&moveDelta);
        math_Vec3Cross_568B20(&leanAxis, &moveDelta, (math_vec3 *)&axes->m[3]);
        leanCos = (float)math_Vec3Dot_568B00(&moveVec, (math_vec3 *)&axes->m[3]);
        /* acos result * 57.29578f, rounded to float before * s */
        leanDeg = (float)(math_Acos_568110(leanCos) * (double)57.29578f);
        leanDegExt = (double)view->speed / (double)4.0f * (double)leanDeg;
        leanDeg = (float)leanDegExt;
        leanQuatArg = (float)-leanDegExt;
        math_QuatFromUnitAxisAngle_568CE0(&leanQuat, &leanAxis, leanQuatArg);
        /* slerp only when ordered > */
        if ( leanDeg > view->leanLimitDeg )
        {
            slerpT = view->leanLimitDeg / leanDeg;
            math_QuatSlerp_568F60(&view->leanQuat, &leanQuat, slerpT, &slerpQuat);
            leanQuat = slerpQuat;
        }
        view->leanQuat = leanQuat;
        /* moveDelta reused as the rotated-axis output */
        math_QuatRotateVector_568D90(&leanQuat, (math_vec3 *)&axes->m[3], &moveDelta);
        *(math_vec3 *)&axes->m[3] = moveDelta;
        math_QuatRotateVector_568D90(&leanQuat, (math_vec3 *)&axes->m[6], &moveDelta);
        *(math_vec3 *)&axes->m[6] = moveDelta;
        math_MatrixOrthonormalize_46F4C8((math_pose *)axes);
    }
}

char __cdecl aiMovement_HandleSplineEvent_406104(aiSys_AiVars *aiVars, aiMovement_spline_event_node *eventEntry)
{
    float newVariance;
    const char *targetName;
    struct aiMovement_spline_event_ping eventPing;
    aiMovement_spline_event_node *node;
    uint8_t *slot2Bytes = (uint8_t *)&eventPing.slot2;

    node = eventEntry;
    if ( eventEntry->gate.flagId && !aiMovement_GetGameSystemFlag_40572E(aiVars, node->gate.flagId) )
        return 0;
    /* signed jge; ids not range-checked */
    if ( node->gate.counterId && mission_Counters_70525C[node->gate.counterId] < node->gate.counterThreshold )
        return 0;
    /* the effects run for every opcode, also unknown ones */
    if ( node->effect.flagId )
    {
        mission_GameSystemFlags_70547F[node->effect.flagId] = (uint8_t)node->effect.flagValue;
    }
    if ( node->effect.counterId )
        mission_Counters_70525C[node->effect.counterId] += node->effect.counterDelta;
    /* opcode: u16 at +0, zero-extended */
    switch ( eventEntry->type )
    {
        case 0x1Au:
            eventPing.tag = 0;
            eventPing.slot0 = eventEntry->params[0];
            eventPing.slot1 = eventEntry->params[1];
            eventPing.slot2 = eventEntry->params[2];
            eventPing.slot3 = eventEntry->params[3];
            eventPing.slot4 = eventEntry->params[4];
            eventPing.slot5 = eventEntry->params[5];
            message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &eventPing);
            return 0;
        case 0x1Bu:
            if ( (aiVars->modeFlags272 & 0x20) == 0 )
            {
                if ( eventEntry->params[1] )
                    aiVars->moveView.targetSpeed = aiVars->moveView.speed * *(const float *)&eventEntry->params[0];
                else
                    memcpy(&aiVars->moveView.targetSpeed, &eventEntry->params[0], sizeof(float));
                /* 0x406289: targetSpeed <= 0.0f (test ah,41h) -- NaN also becomes 0.1f */
                if ( AI_X87_LE_OR_UNORD(aiVars->moveView.targetSpeed, 0.0f) )
                    aiVars->moveView.targetSpeed = 0.1f;
                aiVars->moveView.rampStartSpeed = aiVars->moveView.speed;
                aiVars->moveView.speedDelta = aiVars->moveView.targetSpeed - aiVars->moveView.speed;
                /* 0x4062C4: speedDelta != 0 (test ah,40h) -- NaN counts as 0, ramp not restarted */
                if ( !AI_X87_EQ_OR_UNORD(aiVars->moveView.speedDelta, 0.0f) )
                {
                    aiVars->moveView.rampPhase = 0.0f;
                    /* 0x4062E1: ramp time <= 0.0f (test ah,41h) -- NaN also snaps (no zero check on
                     * speedReference) */
                    if ( AI_X87_LE_OR_UNORD(*(const float *)&eventEntry->params[2], 0.0f) )
                    {
                        aiVars->moveView.speed = aiVars->moveView.targetSpeed;
                        aiVars->moveView.progressRate = aiVars->moveView.speed / aiVars->moveView.splineDef->speedReference;
                    }
                    else
                    {
                        aiVars->moveView.rampRate = 1.0f / *(const float *)&eventEntry->params[2];
                    }
                }
            }
            return 0;
        case 0x1Cu:
            if ( (aiVars->modeFlags272 & 0x20) == 0 )
            {
                if ( eventEntry->params[1] )
                    newVariance = (float)((double)*(const float *)&eventEntry->params[0] * (double)0.25f
                                          * (double)aiVars->moveView.swayAmplitudeTarget);
                else
                    newVariance = *(const float *)&eventEntry->params[0] * 0.25f;
                aiVars->moveView.swayAmplitudeTarget = newVariance;
                /* raw dword copy */
                memcpy(&aiVars->moveView.moveScratch.swayRampTime, &eventEntry->params[2], sizeof(float));
            }
            return 0;
        case 0x1Du:
            if ( eventEntry->params[0] )
                aiVars->destroyOnDeathFlag = 1;
            aiVars->scriptedReleaseFlag = 1;
            return 0;
        case 0x20u:
            aiVars->aimLockState.targetPriorityA = (int8_t)eventEntry->params[0];
            aiVars->aimLockState.targetPriorityB = (int8_t)eventEntry->params[1];
            ai_SetWeaponPowerScale_402B36(aiVars, *(const float *)&eventEntry->params[4]);
            targetName = (const char *)eventEntry + eventEntry->params[2];
            /* first char (movsx) 0 or '-' -> no target name */
            if ( *targetName && *targetName != '-' )
                aiVars->aimLockState.currentTargetName = targetName;
            else
                aiVars->aimLockState.currentTargetName = 0;
            aiVars->aimLockState.cooldownTimer = 0.0f;
            eventPing.tag = 4;
            eventPing.slot0 = eventEntry->params[3];
            eventPing.slot1 = eventEntry->params[4];
            message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &eventPing);
            return 0;
        case 0x22u:
            if ( (aiVars->modeFlags272 & 0x20) == 0 )
            {
                eventPing.tag = 1;
                eventPing.slot0 = eventEntry->params[0];
                /* slot2 byte1 = flagIdx, byte2 = flagValue; both 0 when the flag already has the value
                 * (zero-extended byte vs dword) */
                if ( eventEntry->params[1]
                  && mission_GameSystemFlags_70547F[eventEntry->params[1]] == eventEntry->params[2] )
                {
                    slot2Bytes[1] = 0;
                    slot2Bytes[2] = 0;
                }
                else
                {
                    slot2Bytes[1] = (uint8_t)eventEntry->params[1];
                    slot2Bytes[2] = (uint8_t)eventEntry->params[2];
                }
                /* slot2 byte0 = counterIdx, slot1 = threshold; both 0 when the counter is already
                 * >= threshold (signed); slot2 byte3 and slots 3..5 are not written */
                if ( eventEntry->params[3] && mission_Counters_70525C[eventEntry->params[3]] >= eventEntry->params[4] )
                {
                    slot2Bytes[0] = 0;
                    eventPing.slot1 = 0;
                }
                else
                {
                    slot2Bytes[0] = (uint8_t)eventEntry->params[3];
                    eventPing.slot1 = eventEntry->params[4];
                }
                /* 0x40650E: delay != 0.0f (test ah,40h, NaN counts as 0) or byte0 or byte1;
                 * byte2 (flagValue) is not tested */
                if ( !AI_X87_EQ_OR_UNORD(*(const float *)&eventPing.slot0, 0.0f)
                  || (uint16_t)eventPing.slot2 != 0 )
                    message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &eventPing);
            }
            return 0;
        case 0x23u:
            if ( eventEntry->params[0] )
            {
                /* 0x406567: time <= 0.0f (test ah,41h) -- NaN asserts; the division is still done */
                if ( AI_X87_LE_OR_UNORD(*(const float *)&eventEntry->params[1], 0.0f) )
                    _assert(NUPF_TIME_GT_ZERO_5E86DC, AI_MOVEMENT_C_5E86AC, 756);
                aiVars->moveView.rollRate = 1.0f / *(const float *)&eventEntry->params[1];
                aiVars->moveView.rollPhase = 0.0f;
            }
            else
            {
                /* 0x4065B5: time <= 0.0f (test ah,41h) -- NaN asserts; the division is still done */
                if ( AI_X87_LE_OR_UNORD(*(const float *)&eventEntry->params[1], 0.0f) )
                    _assert(NUPF_TIME_GT_ZERO_5E8720, AI_MOVEMENT_C_5E86F0, 762);
                aiVars->moveView.rollRate = -1.0f / *(const float *)&eventEntry->params[1];
                aiVars->moveView.rollPhase = 1.0f;
            }
            return 0;
        case 0x4Eu:
            aiMovement_SplineAllegiancePing_645A18.tag = 7;
            aiMovement_SplineAllegiancePing_645A18.splineDataPtr =
                (int32_t)(intptr_t)((const char *)eventEntry + eventEntry->params[0]);
            return 1;
        default:
            return 0;
    }
}

char __cdecl aiMovement_RequestPathSwitch_40667C(
        aiSys_AiVars *aiVars,
        float delay,
        uint8_t flagIdx,
        uint8_t flagValue,
        uint8_t counterIdx,
        int counterThreshold)
{
    if ( aiVars->movementState != AIMOVE_SPLINE_FOLLOW )
        return 0;
    aiVars->moveView.pathSwitchDelay = delay;
    aiVars->moveView.pathSwitchFlagIdx = flagIdx;
    aiVars->moveView.pathSwitchFlagValue = flagValue;
    aiVars->moveView.pathSwitchCounterIdx = counterIdx;
    aiVars->moveView.pathSwitchCounterThreshold = counterThreshold;
    return 1;
}

void __cdecl aiMovement_SetClearModeFlags_4066DC(struct aiSys_AiVars *aiVars, int16_t setMask, int16_t clearMask)
{
    aiVars->modeFlags272 = (uint16_t)(aiVars->modeFlags272 | (uint16_t)setMask);
    aiVars->modeFlags272 = (uint16_t)(aiVars->modeFlags272 & (uint16_t)~clearMask);
}

void __cdecl aiMovement_CompleteRollTransition_40671A(struct aiSys_AiVars *aiVars)
{
    if ( aiVars->movementState == AIMOVE_SPLINE_FOLLOW )
    {
        aiVars->moveView.rollRate = 0.0f;
        aiVars->moveView.rollPhase = 1.0f;
    }
}

void __cdecl aiMovement_RequestSpeedChange_406749(
        struct aiSys_AiVars *aiVars,
        float speedMultiplier,
        float minSpeed,
        float transitionTime,
        char isMultiplier)
{
    if ( aiVars->movementState == AIMOVE_SPLINE_FOLLOW )
    {
        if ( isMultiplier == 1 )
            aiVars->moveView.targetSpeed = aiVars->moveView.speed * speedMultiplier;
        else
            aiVars->moveView.targetSpeed = speedMultiplier;
        /* 0x40679C: targetSpeed < minSpeed (test ah,1) -- NaN clamps */
        if ( AI_X87_LT_OR_UNORD(aiVars->moveView.targetSpeed, minSpeed) )
            aiVars->moveView.targetSpeed = minSpeed;
        aiVars->moveView.rampStartSpeed = aiVars->moveView.speed;
        aiVars->moveView.speedDelta = aiVars->moveView.targetSpeed - aiVars->moveView.speed;
        /* 0x4067D3: speedDelta != 0 (test ah,40h) -- NaN counts as 0 */
        if ( !AI_X87_EQ_OR_UNORD(aiVars->moveView.speedDelta, 0.0f) )
        {
            aiVars->moveView.rampPhase = 0.0f;
            /* 0x4067ED: transitionTime <= 0 (test ah,41h) -- NaN switches at once */
            if ( AI_X87_LE_OR_UNORD(transitionTime, 0.0f) )
            {
                aiVars->moveView.speed = aiVars->moveView.targetSpeed;
                aiVars->moveView.progressRate = aiVars->moveView.speed / aiVars->moveView.splineDef->speedReference;
            }
            else
            {
                aiVars->moveView.rampRate = 1.0f / transitionTime;
            }
        }
    }
}

double __cdecl aiMovement_GetCurrentSpeed_406830(struct aiSys_AiVars *aiVars)
{
    uint8_t movementState;

    movementState = aiVars->movementState;
    if ( movementState == AIMOVE_SPLINE_FOLLOW )
        return aiVars->moveView.speed;
    else if ( movementState == AIMOVE_ROAM_ZONE )
        return ((aiSys_MoveRoamView *)&aiVars->moveView)->currentSpeed;
    else
        return 0.0;
}

void __cdecl aiMovement_SetStateInactive_406874(struct aiSys_AiVars *aiVars)
{
    aiVars->movementState = AIMOVE_INACTIVE;
}

float __cdecl aiMovement_SetSplineFollowField64_406883(aiSys_AiVars *aiVars, float newValue)
{
    float previousValue;

    previousValue = 0.0f;
    if ( aiVars->movementState == AIMOVE_SPLINE_FOLLOW )
    {
        previousValue = aiVars->moveView.groundClearance;
        aiVars->moveView.groundClearance = newValue;
    }
    return previousValue;
}
