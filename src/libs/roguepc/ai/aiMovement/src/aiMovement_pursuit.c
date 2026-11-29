/**
 * @file aiMovement_pursuit.c
 * @brief aiMovement.lib -- the chase-point (state 2), patrol-box (state 3) and
 *        roam-zone (state 4) movement states, the forward obstacle scan with
 *        its clearance grid, the clear-direction pick and the contact sweep.
 *
 * The chase and patrol states work on aiSys_MoveChaseView / aiSys_MovePatrolView
 * and the roam state on aiSys_MoveRoamView, each a view of the per-mode area
 * &aiVars->moveView.
 *
 * x87 compares whose unordered (NaN) outcome differs from the C operator use
 * the AI_X87_* macros; each such site carries the address of its fcomp. Float
 * constants of the original are float literals; chains the original keeps on
 * the x87 stack (80 bit) are written in double.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\ai\ai_movement.c.
 */

#include "internal/aiMovement_internal.h"

/* ================================================================== */
/*  Chase point (movement state 2)                                     */
/* ================================================================== */

char __cdecl aiMovement_BeginStateChasePoint_4068B7(
        struct aiSys_AiVars *aiVars,
        struct l3d_spline_node *targetNode,
        float speed,
        float turnRate)
{
    aiSys_MoveChaseView *cursor = (aiSys_MoveChaseView *)&aiVars->moveView;

    aiVars->movementState = AIMOVE_CHASE_POINT;
    cursor->steerDir = message_GetPositionById_46E438(aiVars->craftMsgId)->axisX;
    cursor->activeTurnRate = turnRate;
    cursor->turnRateBase = turnRate;
    cursor->speed = speed;
    cursor->targetNode = targetNode;
    cursor->turnDone = 0;
    cursor->turning = 0;
    cursor->wanderTimer = 0.0f;
    cursor->wanderIntervalSpread = 0.0f;
    cursor->wanderIntervalBase = 0.0f;
    cursor->wanderAngleSpread = 0.0f;
    cursor->wanderAngleBase = 0.0f;
    cursor->wanderTurnRate = 0.0f;
    return 1;
}

char __cdecl aiMovement_UpdateChasePointParams_40696B(
        struct aiSys_AiVars *aiVars,
        float wanderIntervalBase,
        float wanderIntervalSpread,
        float wanderAngleBase,
        float wanderAngleSpread,
        float wanderTurnRate)
{
    aiSys_MoveChaseView *cursor = (aiSys_MoveChaseView *)&aiVars->moveView;

    if ( aiVars->movementState != AIMOVE_CHASE_POINT )
        return 0;
    cursor->wanderTimer = 0.0f;
    cursor->wanderIntervalBase = wanderIntervalBase;
    cursor->wanderIntervalSpread = wanderIntervalSpread;
    cursor->wanderAngleBase = wanderAngleBase;
    cursor->wanderAngleSpread = wanderAngleSpread;
    cursor->wanderTurnRate = wanderTurnRate;
    return 1;
}

void __cdecl aiMovement_TickStateChasePoint_4069C9(struct aiSys_AiVars *aiVars, float dt)
{
    aiSys_MoveChaseView *cursor;
    math_pose *pose;
    float lookaheadTime;
    double nodeLength;
    float distToNode;
    math_vec3 nodeToCraft;
    math_vec3 outwardDir;
    math_vec3 inwardAxis;
    math_vec3 steerAxis;
    float dotOut;
    float angleDeg;
    float maxTurnDeg;
    double intervalBaseSpill;
    double angleBaseSpill;
    int randIntervalBits;
    int randAngleBits;
    double turnAngle;
    math_quat q;

    cursor = (aiSys_MoveChaseView *)&aiVars->moveView;
    pose = message_GetPositionById_46E438(aiVars->craftMsgId);
    lookaheadTime = 1.0f;
    nodeToCraft.x = (float)((double)pose->velocity.x * lookaheadTime + pose->position.x - cursor->targetNode->position.x);
    nodeToCraft.y = (float)((double)pose->velocity.y * lookaheadTime + pose->position.y - cursor->targetNode->position.y);
    nodeToCraft.z = (float)((double)pose->velocity.z * lookaheadTime + pose->position.z - cursor->targetNode->position.z);
    nodeLength = (double)math_Vec3Length_568A50(&nodeToCraft);
    distToNode = (float)nodeLength;
    /* 0x406A50: unrounded length == 0 (test ah,40h) -- NaN also divides by 1.0 */
    if ( AI_X87_EQ_OR_UNORD(nodeLength, 0.0) )
        distToNode = 1.0f;
    outwardDir.x = nodeToCraft.x / distToNode;
    outwardDir.y = nodeToCraft.y / distToNode;
    outwardDir.z = nodeToCraft.z / distToNode;
    dotOut = (float)math_Vec3Dot_568B00(&outwardDir, &pose->axisX);
    angleDeg = (float)(math_Acos_568110(dotOut) * (double)57.29578f);
    distToNode = (float)math_Vec3Length_568A50(&nodeToCraft);
    /* 0x406AB3: dist < radius (test ah,1) -- NaN counts as inside */
    if ( AI_X87_LT_OR_UNORD(distToNode, cursor->targetNode->radius) )
    {
        /* 0x406BD5: wanderIntervalBase != 0 (test ah,40h jnz skips) -- NaN skips the wander,
         * unlike a C != which would enter */
        if ( !AI_X87_EQ_OR_UNORD(cursor->wanderIntervalBase, 0.0f) )
        {
            cursor->wanderTimer = cursor->wanderTimer - dt;
            /* 0x406C0B: timer <= 0 (test ah,41h) -- NaN fires */
            if ( !cursor->turning && AI_X87_LE_OR_UNORD(cursor->wanderTimer, 0.0f) )
            {
                intervalBaseSpill = cursor->wanderIntervalBase;
                /* rand 1 of 3: interval */
                randIntervalBits = rand() & 0x7F;
                cursor->wanderTimer = (float)(fabs(((double)randIntervalBits - (double)64.0f)
                                                   / ((double)64.0f / (double)cursor->wanderIntervalSpread))
                                              + intervalBaseSpill);
                angleBaseSpill = cursor->wanderAngleBase;
                /* rand 2 of 3: yaw */
                randAngleBits = rand() & 0x7F;
                angleDeg = (float)(fabs(((double)randAngleBits - (double)64.0f)
                                        / ((double)64.0f / (double)cursor->wanderAngleSpread))
                                   + angleBaseSpill);
                /* rand 3 of 3: odd -> +yaw, even -> -yaw about axisY */
                if ( (rand() & 1) != 0 )
                    math_QuatFromUnitAxisAngle_568CE0(&q, &pose->axisY, angleDeg);
                else
                    math_QuatFromUnitAxisAngle_568CE0(&q, &pose->axisY, -angleDeg);
                math_QuatRotateVector_568D90(&q, &pose->axisX, &cursor->steerDir);
                cursor->turning = 1;
                cursor->activeTurnRate = cursor->wanderTurnRate;
            }
        }
        cursor->turnDone = 0;
    }
    else if ( cursor->turning )
    {
        /* 0x406BB2: radius + 0.25 <= dist (test ah,41h) -- NaN drops the turn */
        if ( AI_X87_LE_OR_UNORD((double)cursor->targetNode->radius + (double)0.25f, (double)distToNode) )
        {
            cursor->turning = 0;
            cursor->turnDone = 0;
        }
    }
    else if ( cursor->turnDone )
    {
        /* 0x406B3E: angle < 112.5 (test ah,1) -- NaN turns toward the centre */
        if ( AI_X87_LT_OR_UNORD(angleDeg, 112.5f) )
        {
            math_Vec3Cross_568B20(&inwardAxis, &outwardDir, &pose->axisX);
            math_QuatFromAxisAngle_568C50(&q, &inwardAxis, 180.0f - angleDeg);
            math_QuatRotateVector_568D90(&q, &pose->axisX, &cursor->steerDir);
            cursor->turning = 1;
            cursor->turnDone = 0;
            cursor->activeTurnRate = cursor->turnRateBase;
        }
    }
    else
    {
        /* mirror axisX on the plane with normal outwardDir (bounce) */
        math_QuatFromUnitAxisAngle_568CE0(&q, &outwardDir, 180.0f);
        math_QuatRotateVector_568D90(&q, &pose->axisX, &outwardDir);
        cursor->steerDir.x = -outwardDir.x;
        cursor->steerDir.y = -outwardDir.y;
        cursor->steerDir.z = -outwardDir.z;
        cursor->turning = 1;
        cursor->turnDone = 0;
        cursor->activeTurnRate = cursor->turnRateBase;
    }
    maxTurnDeg = (float)((double)cursor->activeTurnRate * (double)30.0f * dt);
    if ( (aiVars->modeFlags272 & 4) != 0 )
    {
        cursor->steerDir.y = 0.0f;
        math_Vec3Normalize_568A80(&cursor->steerDir);
    }
    if ( cursor->turning )
    {
        dotOut = (float)math_Vec3Dot_568B00(&cursor->steerDir, &pose->axisX);
        turnAngle = math_Acos_568110(dotOut) * (double)57.29578f;
        angleDeg = (float)turnAngle;
        /* 0x406D60: unrounded angle <= 0.0099999998f (fst + fcomp, test ah,41h) -- NaN snaps */
        if ( AI_X87_LE_OR_UNORD(turnAngle, (double)0.0099999998f) )
        {
            pose->axisX = cursor->steerDir;
            cursor->turning = 0;
            cursor->turnDone = 1;
        }
        else
        {
            math_Vec3Cross_568B20(&steerAxis, &pose->axisX, &cursor->steerDir);
            /* 0x406D86: ordered angle > maxTurnDeg (test ah,41h) */
            if ( angleDeg > maxTurnDeg )
                angleDeg = maxTurnDeg;
            math_QuatFromAxisAngle_568C50(&q, &steerAxis, angleDeg);
            math_QuatRotateVector_568D90(&q, &pose->axisX, &outwardDir);
            pose->axisX = outwardDir;
            math_QuatRotateVector_568D90(&q, &pose->axisY, &outwardDir);
            pose->axisY = outwardDir;
            math_MatrixOrthonormalize_46F4C8(pose);
        }
    }
    pose->velocity.x = pose->axisX.x * cursor->speed;
    pose->velocity.y = pose->axisX.y * cursor->speed;
    pose->velocity.z = pose->axisX.z * cursor->speed;
    pose->position.x = (float)((double)pose->velocity.x * dt + pose->position.x);
    pose->position.y = (float)((double)pose->velocity.y * dt + pose->position.y);
    pose->position.z = (float)((double)pose->velocity.z * dt + pose->position.z);
    if ( (aiVars->modeFlags272 & 4) != 0 )
    {
        pose->position.y = world_QueryHeightAndNormal_4C8BA0(
                               pose->position.x,
                               pose->position.z,
                               &camera_QueryHeightAndNormalContext_7064A4,
                               NULL);
    }
}

/* ================================================================== */
/*  Patrol box (movement state 3)                                      */
/* ================================================================== */

char __cdecl aiMovement_BeginStatePatrolBox_406ED8(
        struct aiSys_AiVars *aiVars,
        struct l3d_box_record *box,
        float speed,
        float turnRate)
{
    aiSys_MovePatrolView *cursor = (aiSys_MovePatrolView *)&aiVars->moveView;

    aiVars->movementState = AIMOVE_PATROL_BOX;
    cursor->steerDir = message_GetPositionById_46E438(aiVars->craftMsgId)->axisX;
    cursor->activeTurnRate = turnRate;
    cursor->turnRateBase = turnRate;
    cursor->speed = speed;
    cursor->box = box;
    cursor->turnDone = 0;
    cursor->turning = 0;
    cursor->wanderTimer = 0.0f;
    cursor->wanderIntervalSpread = 0.0f;
    cursor->wanderIntervalBase = 0.0f;
    cursor->wanderAngleSpread = 0.0f;
    cursor->wanderAngleBase = 0.0f;
    cursor->wanderTurnRate = 0.0f;
    return 1;
}

char __cdecl aiMovement_UpdatePatrolBoxParams_406F8C(
        struct aiSys_AiVars *aiVars,
        float wanderIntervalBase,
        float wanderIntervalSpread,
        float wanderAngleBase,
        float wanderAngleSpread,
        float wanderTurnRate)
{
    aiSys_MovePatrolView *cursor = (aiSys_MovePatrolView *)&aiVars->moveView;

    if ( aiVars->movementState != AIMOVE_PATROL_BOX )
        return 0;
    cursor->wanderTimer = 0.0f;
    cursor->wanderIntervalBase = wanderIntervalBase;
    cursor->wanderIntervalSpread = wanderIntervalSpread;
    cursor->wanderAngleBase = wanderAngleBase;
    cursor->wanderAngleSpread = wanderAngleSpread;
    cursor->wanderTurnRate = wanderTurnRate;
    return 1;
}

void __cdecl aiMovement_TickStatePatrolBox_406FEA(struct aiSys_AiVars *aiVars, float dt)
{
    aiSys_MovePatrolView *cursor;
    math_pose *pose;
    float lookaheadTime;
    float relX;
    float relY;
    float relZ;
    math_vec3 fromCentre;
    math_vec3 wallNormal;
    math_vec3 inwardAxis;
    math_vec3 steerAxis;
    int outsideMask;
    int turnToCentre;
    float dotOut;
    float angleDeg;
    float maxTurnDeg;
    double intervalBaseSpill;
    double angleBaseSpill;
    int randIntervalBits;
    int randAngleBits;
    double turnAngle;
    math_quat q;

    cursor = (aiSys_MovePatrolView *)&aiVars->moveView;
    pose = message_GetPositionById_46E438(aiVars->craftMsgId);
    lookaheadTime = 1.0f;
    relX = (float)((double)pose->velocity.x * lookaheadTime + pose->position.x - cursor->box->minCorner.x);
    relY = (float)((double)pose->velocity.y * lookaheadTime + pose->position.y - cursor->box->minCorner.y);
    (void)relY; /* computed and not used */
    relZ = (float)((double)pose->velocity.z * lookaheadTime + pose->position.z - cursor->box->minCorner.z);
    fromCentre.x = (float)((double)pose->position.x
                           - ((double)cursor->box->size.x / (double)2.0f + cursor->box->minCorner.x));
    fromCentre.y = (float)((double)pose->position.y
                           - ((double)cursor->box->size.y / (double)2.0f + cursor->box->minCorner.y));
    fromCentre.z = (float)((double)pose->position.z
                           - ((double)cursor->box->size.z / (double)2.0f + cursor->box->minCorner.z));
    math_Vec3Normalize_568A80(&fromCentre);
    outsideMask = 0;
    /* 0x4070DF: relX < 0 (test ah,1) -- NaN sets bit 1; 0x4070FF: ordered relX > size.x */
    if ( AI_X87_LT_OR_UNORD(relX, 0.0f) )
        outsideMask |= 1;
    else if ( relX > cursor->box->size.x )
        outsideMask |= 2;
    /* 0x407114: relZ < 0 (test ah,1) -- NaN sets bit 4; 0x407135: ordered relZ > size.z */
    if ( AI_X87_LT_OR_UNORD(relZ, 0.0f) )
        outsideMask |= 4;
    else if ( relZ > cursor->box->size.z )
        outsideMask |= 8;
    if ( outsideMask )
    {
        wallNormal.y = 0.0f;
        switch ( outsideMask )
        {
            case 1:
                wallNormal.x = 1.0f;
                wallNormal.z = 0.0f;
                break;
            case 2:
                wallNormal.x = -1.0f;
                wallNormal.z = 0.0f;
                break;
            case 4:
                wallNormal.x = 0.0f;
                wallNormal.z = 1.0f;
                break;
            case 5:
                wallNormal.z = 0.70710677f;
                wallNormal.x = 0.70710677f;
                break;
            case 6:
                wallNormal.x = -0.70710677f;
                wallNormal.z = 0.70710677f;
                break;
            case 8:
                wallNormal.x = 0.0f;
                wallNormal.z = -1.0f;
                break;
            case 9:
                wallNormal.x = 0.70710677f;
                wallNormal.z = -0.70710677f;
                break;
            case 10:
                wallNormal.z = -0.70710677f;
                wallNormal.x = -0.70710677f;
                break;
            default:
                /* 3, 7, 11..15 cannot occur (bits 1/2 and 4/8 exclude each other); x/z stay unset */
                break;
        }
        dotOut = (float)math_Vec3Dot_568B00(&fromCentre, &pose->axisX);
        angleDeg = (float)(math_Acos_568110(dotOut) * (double)57.29578f);
        turnToCentre = 0;
        if ( cursor->turning )
        {
            /* 0x4072FD relX < -0.25, 0x407319 size.x + 0.25 < relX, 0x407326 relZ < -0.25,
             * 0x407342 size.z + 0.25 < relZ (each test ah,1) -- NaN counts as outside */
            if ( AI_X87_LT_OR_UNORD(relX, -0.25f)
              || AI_X87_LT_OR_UNORD((double)cursor->box->size.x + (double)0.25f, (double)relX)
              || AI_X87_LT_OR_UNORD(relZ, -0.25f)
              || AI_X87_LT_OR_UNORD((double)cursor->box->size.z + (double)0.25f, (double)relZ) )
            {
                turnToCentre = 1;
            }
        }
        else if ( !cursor->turnDone )
        {
            /* mirror axisX on the wall plane (bounce) */
            math_QuatFromUnitAxisAngle_568CE0(&q, &wallNormal, 180.0f);
            math_QuatRotateVector_568D90(&q, &pose->axisX, &fromCentre);
            cursor->steerDir.x = -fromCentre.x;
            cursor->steerDir.y = -fromCentre.y;
            cursor->steerDir.z = -fromCentre.z;
            cursor->turning = 1;
            cursor->turnDone = 0;
            cursor->activeTurnRate = cursor->turnRateBase;
        }
        /* 0x407295: angle < 112.5 (test ah,1) -- NaN turns toward the centre */
        else if ( AI_X87_LT_OR_UNORD(angleDeg, 112.5f) )
        {
            turnToCentre = 1;
        }
        if ( turnToCentre )
        {
            math_Vec3Cross_568B20(&inwardAxis, &fromCentre, &pose->axisX);
            math_QuatFromAxisAngle_568C50(&q, &inwardAxis, 180.0f - angleDeg);
            math_QuatRotateVector_568D90(&q, &pose->axisX, &cursor->steerDir);
            cursor->turning = 1;
            cursor->turnDone = 0;
            cursor->activeTurnRate = cursor->turnRateBase;
        }
    }
    else
    {
        /* 0x40735C: wanderIntervalBase != 0 (test ah,40h jnz skips) -- NaN skips the wander,
         * unlike a C != which would enter */
        if ( !AI_X87_EQ_OR_UNORD(cursor->wanderIntervalBase, 0.0f) )
        {
            cursor->wanderTimer = cursor->wanderTimer - dt;
            /* 0x407392: timer <= 0 (test ah,41h) -- NaN fires */
            if ( !cursor->turning && AI_X87_LE_OR_UNORD(cursor->wanderTimer, 0.0f) )
            {
                intervalBaseSpill = cursor->wanderIntervalBase;
                /* rand 1 of 3: interval */
                randIntervalBits = rand() & 0x7F;
                cursor->wanderTimer = (float)(fabs(((double)randIntervalBits - (double)64.0f)
                                                   / ((double)64.0f / (double)cursor->wanderIntervalSpread))
                                              + intervalBaseSpill);
                angleBaseSpill = cursor->wanderAngleBase;
                /* rand 2 of 3: yaw */
                randAngleBits = rand() & 0x7F;
                angleDeg = (float)(fabs(((double)randAngleBits - (double)64.0f)
                                        / ((double)64.0f / (double)cursor->wanderAngleSpread))
                                   + angleBaseSpill);
                /* rand 3 of 3: odd -> +yaw, even -> -yaw about axisY */
                if ( (rand() & 1) != 0 )
                    math_QuatFromUnitAxisAngle_568CE0(&q, &pose->axisY, angleDeg);
                else
                    math_QuatFromUnitAxisAngle_568CE0(&q, &pose->axisY, -angleDeg);
                math_QuatRotateVector_568D90(&q, &pose->axisX, &cursor->steerDir);
                cursor->turning = 1;
                cursor->activeTurnRate = cursor->wanderTurnRate;
            }
        }
        cursor->turnDone = 0;
    }
    maxTurnDeg = (float)((double)cursor->activeTurnRate * (double)30.0f * dt);
    if ( (aiVars->modeFlags272 & 4) != 0 )
    {
        cursor->steerDir.y = 0.0f;
        math_Vec3Normalize_568A80(&cursor->steerDir);
    }
    if ( cursor->turning )
    {
        dotOut = (float)math_Vec3Dot_568B00(&cursor->steerDir, &pose->axisX);
        turnAngle = math_Acos_568110(dotOut) * (double)57.29578f;
        angleDeg = (float)turnAngle;
        /* 0x4074F0: unrounded angle <= 0.0099999998f (fst + fcomp, test ah,41h) -- NaN snaps */
        if ( AI_X87_LE_OR_UNORD(turnAngle, (double)0.0099999998f) )
        {
            pose->axisX = cursor->steerDir;
            cursor->turning = 0;
            cursor->turnDone = 1;
        }
        else
        {
            math_Vec3Cross_568B20(&steerAxis, &pose->axisX, &cursor->steerDir);
            /* 0x407516: ordered angle > maxTurnDeg (test ah,41h) */
            if ( angleDeg > maxTurnDeg )
                angleDeg = maxTurnDeg;
            math_QuatFromAxisAngle_568C50(&q, &steerAxis, angleDeg);
            math_QuatRotateVector_568D90(&q, &pose->axisX, &fromCentre);
            pose->axisX = fromCentre;
            math_QuatRotateVector_568D90(&q, &pose->axisY, &fromCentre);
            pose->axisY = fromCentre;
            math_MatrixOrthonormalize_46F4C8(pose);
        }
    }
    pose->velocity.x = pose->axisX.x * cursor->speed;
    pose->velocity.y = pose->axisX.y * cursor->speed;
    pose->velocity.z = pose->axisX.z * cursor->speed;
    pose->position.x = (float)((double)pose->velocity.x * dt + pose->position.x);
    pose->position.y = (float)((double)pose->velocity.y * dt + pose->position.y);
    pose->position.z = (float)((double)pose->velocity.z * dt + pose->position.z);
    if ( (aiVars->modeFlags272 & 4) != 0 )
    {
        pose->position.y = world_QueryHeightAndNormal_4C8BA0(
                               pose->position.x,
                               pose->position.z,
                               &camera_QueryHeightAndNormalContext_7064A4,
                               NULL);
    }
}

/* ================================================================== */
/*  Roam zone (movement state 4)                                       */
/* ================================================================== */

char __cdecl aiMovement_BeginStateRoamZone_407690(
        struct aiSys_AiVars *aiVars,
        char *zoneBoxName,
        float initialSpeed,
        float maxTurnDeg,
        int agressiveness)
{
    aiSys_MoveRoamView *roam = (aiSys_MoveRoamView *)&aiVars->moveView;
    aiSys_ClearanceGrid *clearanceGrid = &roam->clearanceGrid;
    void *zoneRecord = NULL;
    int8_t boxKind = 0;
    math_pose *craftPose;

    aiVars->movementState = AIMOVE_ROAM_ZONE;
    if ( *zoneBoxName )
        zoneRecord = l3d_FindBoxByName_4CBA48(zoneBoxName);
    if ( zoneRecord )
        boxKind = *((int8_t *)zoneRecord + 2); /* record byte +2, kind */
    if ( zoneRecord && boxKind == 6 )
    {
        struct l3d_box_record *box = (struct l3d_box_record *)zoneRecord;

        roam->zoneKind = 1;
        roam->zoneCorner = box->minCorner;
        roam->zoneSize = box->size;
        roam->zoneCenter.x = (float)((double)box->size.x / (double)2.0f + box->minCorner.x);
        roam->zoneCenter.y = (float)((double)box->size.y / (double)2.0f + box->minCorner.y);
        roam->zoneCenter.z = (float)((double)box->size.z / (double)2.0f + box->minCorner.z);
    }
    else if ( zoneRecord && boxKind == 7 )
    {
        struct l3d_spline_node *sphere = (struct l3d_spline_node *)zoneRecord;

        roam->zoneKind = 2;
        roam->zoneCorner = sphere->position;
        roam->zoneSize.x = sphere->radius;
        roam->zoneCenter.x = roam->zoneCorner.x;
        /* fsubr: half a radius above the centre (Y-down) */
        roam->zoneCenter.y = (float)((double)roam->zoneCorner.y - (double)roam->zoneSize.x / (double)2.0f);
        roam->zoneCenter.z = roam->zoneCorner.z;
    }
    else
    {
        craftPose = message_GetPositionById_46E438(aiVars->craftMsgId);
        roam->zoneCenter.x = craftPose->position.x;
        roam->zoneCenter.y = craftPose->position.y;
        roam->zoneCenter.z = craftPose->position.z;
        roam->zoneCorner.x = roam->zoneCenter.x;
        roam->zoneCorner.y = roam->zoneCenter.y;
        roam->zoneCorner.z = roam->zoneCenter.z;
        roam->zoneKind = 0;
    }
    /* fallback target pose: position = zoneCenter, axisX (0,0,1), axisY (0,1,0), velocity 0 */
    roam->fallbackPosition.x = roam->zoneCenter.x;
    roam->fallbackPosition.y = roam->zoneCenter.y;
    roam->fallbackPosition.z = roam->zoneCenter.z;
    roam->fallbackAxisX.x = 0.0f;
    roam->fallbackAxisX.y = 0.0f;
    roam->fallbackAxisX.z = 1.0f;
    roam->fallbackAxisY.x = 0.0f;
    roam->fallbackAxisY.y = 1.0f;
    roam->fallbackAxisY.z = 0.0f;
    roam->fallbackVelocity.x = 0.0f;
    roam->fallbackVelocity.y = 0.0f;
    roam->fallbackVelocity.z = 0.0f;
    roam->evadeActive = 0;
    roam->cruiseSpeed = initialSpeed;
    roam->currentSpeed = initialSpeed;
    roam->rampTargetSpeed = initialSpeed;
    roam->avoidSpeed = 0.0f;
    roam->pursuitSpeed = 0.0f;
    /* 0x407956: maxTurnDeg < 10.0f (test ah,1) -- NaN is raised to 10.0f */
    if ( AI_X87_LT_OR_UNORD(maxTurnDeg, 10.0f) )
        maxTurnDeg = 10.0f;
    /* 0x40796D: ordered maxTurnDeg > 180.0f (test ah,41h) */
    if ( maxTurnDeg > 180.0f )
        maxTurnDeg = 180.0f;
    roam->maxTurnDeg = maxTurnDeg;
    roam->turnRateDeg = maxTurnDeg;
    roam->carefulness = (float)((double)1.0f - (double)agressiveness / (double)10.0f);
    /* 0x4079AE: carefulness < 0.1f (test ah,1) -- NaN is raised to 0.1f */
    if ( AI_X87_LT_OR_UNORD(roam->carefulness, 0.1f) )
        roam->carefulness = 0.1f;
    roam->aggression = (float)((double)agressiveness / (double)10.0f + (double)1.0f);
    roam->straightTime = 0.0f;
    roam->lastSteerDistance = 1e7f;
    roam->playerDistance = 1e7f;
    roam->returningToCenter = 0;
    clearanceGrid->coneFullAngleDeg = 11.25f;
    clearanceGrid->coneVerticalSweepDeg = 22.5f;
    clearanceGrid->maxScanDistance = roam->carefulness * 5.0f;
    /* 0x407A35: maxScanDistance < 1.79999995f (test ah,1) -- NaN sets 1.0f */
    if ( AI_X87_LT_OR_UNORD(clearanceGrid->maxScanDistance, 1.79999995f) )
        clearanceGrid->maxScanDistance = 1.0f;
    clearanceGrid->threshold = roam->carefulness * 2.0f;
    /* 0x407A64: threshold < 1.0f (test ah,1) -- NaN sets 0.40000001f */
    if ( AI_X87_LT_OR_UNORD(clearanceGrid->threshold, 1.0f) )
        clearanceGrid->threshold = 0.40000001f;
    roam->closeRangeTimer = 0.0f;
    memset(clearanceGrid->intensity, 255, 0x15u);
    return 1;
}

void __cdecl aiMovement_TickStateRoamZone_407AA4(struct aiSys_AiVars *aiVars, float dt)
{
    aiSys_MoveRoamView *roam;
    aiSys_ClearanceGrid *clearanceGrid;
    math_pose *craftPose;
    math_pose *targetPose;
    math_vec3 *playerPos;
    uint8_t hasPlayerTarget;
    int evadeDir;
    float evadePitchDeg;
    float evadeYawDeg;
    float evadeReachScale;
    int startEvade;
    float work;
    float workAngle;
    float turnScale;
    float requestedSpeed;
    float groundHeight;
    double groundHeight80;
    double halfExtent80;
    double margin80;
    double playerDot;
    double steerLength;
    double steerAngle;
    double bankLength;
    double bankAngle;
    double ram80;
    float innerHalfX;
    float innerHalfY;
    float innerHalfZ;
    float bankSign;
    float dotOut;
    float jitterDeg;
    int zoneKind;
    uint8_t specialCamera;
    uint8_t specialCameraCopy;
    int sendPing;
    math_vec3 workVec;
    math_vec3 axis;
    math_vec3 rotated;
    math_vec3 toPoint;
    math_quat pitchQuat;
    math_quat yawQuat;
    math_quat rotQuat;
    struct object_simple_instance *ramTarget;
    struct damage_event ramHit;
    struct aiMovement_spline_event_ping allegiancePing;

    roam = (aiSys_MoveRoamView *)&aiVars->moveView;
    clearanceGrid = &roam->clearanceGrid;
    craftPose = message_GetPositionById_46E438(aiVars->craftMsgId);
    if ( (message_GetById_46E422(world_GetPlayerCraftMsgId_4D9D7D(0))->flagWord & 0x10) != 0 )
    {
        targetPose = (math_pose *)&roam->fallbackPosition;
        roam->playerPosX = roam->fallbackPosition.x;
        roam->playerPosY = roam->fallbackPosition.y;
        roam->playerPosZ = roam->fallbackPosition.z;
        hasPlayerTarget = 0;
    }
    else
    {
        playerPos = world_GetCraftPositionVec_4D9D30(0);
        roam->playerPosX = playerPos->x;
        roam->playerPosY = playerPos->y;
        roam->playerPosZ = playerPos->z;
        targetPose = world_GetCraftXform_4D9D43(0);
        hasPlayerTarget = 1;
    }
    /* the original pushes (aiVars, dt); the scan does not read dt */
    aiMovement_ScanForwardObstacles_408F2A(aiVars);
    /* the unused int parameter receives the bits of dt */
    evadeDir = aiMovement_PickClearDirection_40A37C(aiVars, SLODWORD(dt), &evadePitchDeg, &evadeYawDeg);
    evadeReachScale = 0.40000001f * roam->carefulness;
    roam->turnRateDeg = roam->maxTurnDeg;
    work = 0.0f;
    /* 0x407B9A: signed jl 0 / jg 7 -- outside 0..7 means no blocked direction */
    if ( evadeDir < 0 || evadeDir > 7 )
    {
        if ( roam->evadeActive )
        {
            roam->evadeTimeLeft = roam->evadeTimeLeft - dt;
            /* 0x407F24: evadeTimeLeft <= 0 (test ah,41h) -- NaN ends the evade */
            if ( AI_X87_LE_OR_UNORD(roam->evadeTimeLeft, 0.0f) )
            {
                roam->evadeActive = 0;
            }
            else
            {
                roam->evadePointX = (float)((double)craftPose->axisX.x * roam->currentSpeed * evadeReachScale
                                            * roam->carefulness + craftPose->position.x);
                roam->evadePointY = (float)((double)craftPose->axisX.y * roam->currentSpeed * evadeReachScale
                                            * roam->carefulness + craftPose->position.y);
                roam->evadePointZ = (float)((double)craftPose->axisX.z * roam->currentSpeed * evadeReachScale
                                            * roam->carefulness + craftPose->position.z);
                roam->steerPoint.x = roam->evadePointX;
                roam->steerPoint.y = roam->evadePointY;
                roam->steerPoint.z = roam->evadePointZ;
            }
        }
        else
        {
            roam->steerPoint.x = roam->playerPosX;
            roam->steerPoint.y = roam->playerPosY;
            roam->steerPoint.z = roam->playerPosZ;
        }
        roam->avoidSpeed = 0.0f;
    }
    else
    {
        startEvade = 0;
        if ( !roam->evadeActive )
        {
            startEvade = 1;
        }
        else
        {
            roam->evadeTime = roam->evadeTime + dt;
            /* current centre-ray obstacle distance */
            work = (float)((double)clearanceGrid->intensity[3][1] * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
            /* movsx byte evadeDir (int8) compared as int */
            if ( evadeDir == roam->evadeDir )
            {
                ++roam->evadeSameDirTicks;
                roam->evadeRecheckTimer = roam->evadeRecheckTimer - dt;
                /* 0x407E0A: ordered recheck timer > 0 (test ah,41h jz) -- NaN re-aims */
                if ( roam->evadeRecheckTimer > 0.0f )
                {
                    roam->pendingDirTicks = 0;
                    roam->pendingDir = roam->evadeDir;
                }
                else
                {
                    roam->evadeRecheckTimer = 0.2f;
                    /* 0x407E2A: work <= evadeStartDistance (test ah,41h) -- NaN counts as not receding */
                    if ( AI_X87_LE_OR_UNORD(work, roam->evadeStartDistance) )
                    {
                        evadeReachScale = 1.0f * roam->carefulness;
                        roam->turnRateDeg = 100.0f;
                    }
                    else
                    {
                        evadeReachScale = 0.40000001f * roam->carefulness;
                    }
                    startEvade = 1;
                }
            }
            /* movsx byte pendingDir (int8) compared as int */
            else if ( evadeDir != roam->pendingDir )
            {
                roam->pendingDir = (int8_t)evadeDir;
                roam->pendingDirTicks = 1;
            }
            /* movsx word pendingDirTicks >= 20 (signed); 0x407EC2: work < 1.0f (test ah,1) -- NaN restarts */
            else if ( ++roam->pendingDirTicks >= 20 || AI_X87_LT_OR_UNORD(work, 1.0f) )
            {
                startEvade = 1;
            }
        }
        if ( startEvade )
        {
            roam->evadeActive = 1;
            roam->pendingDir = (int8_t)evadeDir;
            roam->evadeDir = (int8_t)evadeDir;
            roam->evadeSameDirTicks = 1;
            roam->pendingDirTicks = 0;
            roam->evadeStartDistance = (float)((double)clearanceGrid->intensity[3][1]
                                               * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
            /* 0x407C32: evadeStartDistance < threshold (test ah,1) -- NaN slows down */
            if ( AI_X87_LT_OR_UNORD(roam->evadeStartDistance, clearanceGrid->threshold) )
                roam->avoidSpeed = roam->currentSpeed / 3.0f;
            roam->evadeRecheckTimer = 0.2f;
            roam->evadeTime = 0.0f;
            roam->evadePitchDeg = evadePitchDeg;
            roam->evadeYawDeg = evadeYawDeg;
            math_Vec3Cross_568B20(&axis, &craftPose->axisY, &craftPose->axisX);
            math_QuatFromUnitAxisAngle_568CE0(&pitchQuat, &axis, evadePitchDeg);
            math_QuatFromUnitAxisAngle_568CE0(&yawQuat, &craftPose->axisY, evadeYawDeg);
            math_QuatMultiply_568D10(&yawQuat, &pitchQuat, &rotQuat);
            math_QuatRotateVector_568D90(&rotQuat, &craftPose->axisX, &workVec);
            roam->evadePointX = (float)((double)workVec.x * roam->currentSpeed * evadeReachScale
                                        * roam->carefulness + craftPose->position.x);
            roam->evadePointY = (float)((double)workVec.y * roam->currentSpeed * evadeReachScale
                                        * roam->carefulness + craftPose->position.y);
            roam->evadePointZ = (float)((double)workVec.z * roam->currentSpeed * evadeReachScale
                                        * roam->carefulness + craftPose->position.z);
            roam->steerPoint.x = roam->evadePointX;
            roam->steerPoint.y = roam->evadePointY;
            roam->steerPoint.z = roam->evadePointZ;
            roam->evadeTimeLeft = clearanceGrid->maxScanDistance / roam->currentSpeed;
        }
    }

    groundHeight80 = world_QueryHeightAndNormal_4C8BA0(
                         craftPose->position.x,
                         craftPose->position.z,
                         &camera_QueryHeightAndNormalContext_7064A4,
                         NULL);
    groundHeight = (float)groundHeight80;
    /* 0x40802D: fcompp of pos.y + 0.5f against the returned height (not the float copy);
     * ordered >= (NaN skips). Y-down: within 0.5 of or below ground */
    if ( (double)craftPose->position.y + (double)0.5f >= groundHeight80 )
    {
        roam->steerPoint.x = craftPose->position.x;
        roam->steerPoint.y = groundHeight - 10.0f;
        roam->steerPoint.z = craftPose->position.z;
        roam->turnRateDeg = 100.0f;
    }

    /* movsx word zoneKind: 0 none, 1 box, 2 sphere */
    if ( roam->zoneKind )
    {
        zoneKind = roam->zoneKind;
        if ( zoneKind == 1 )
        {
            if ( roam->returningToCenter == 1 )
            {
                halfExtent80 = (double)roam->zoneSize.x / (double)2.0f - (double)4.0f;
                innerHalfX = (float)halfExtent80;
                /* 0x4081E0: unrounded half - 4 <= 0 (test ah,41h) -- NaN takes 0.5f */
                if ( AI_X87_LE_OR_UNORD(halfExtent80, 0.0) )
                    innerHalfX = 0.5f;
                halfExtent80 = (double)roam->zoneSize.y / (double)2.0f - (double)4.0f;
                innerHalfY = (float)halfExtent80;
                /* 0x408212: same, NaN takes 0.5f */
                if ( AI_X87_LE_OR_UNORD(halfExtent80, 0.0) )
                    innerHalfY = 0.5f;
                halfExtent80 = (double)roam->zoneSize.z / (double)2.0f - (double)4.0f;
                innerHalfZ = (float)halfExtent80;
                /* 0x408244: same, NaN takes 0.5f */
                if ( AI_X87_LE_OR_UNORD(halfExtent80, 0.0) )
                    innerHalfZ = 0.5f;
                /* 0x408270 / 0x4082B4 / 0x4082F2: ordered >= (test ah,1 jz);
                 * 0x408292 / 0x4082D3 / 0x408311: <= (test ah,41h jnz), NaN counts as outside */
                if ( (double)roam->zoneCenter.x - innerHalfX >= (double)craftPose->position.x
                  || AI_X87_LE_OR_UNORD((double)roam->zoneCenter.x + innerHalfX, (double)craftPose->position.x)
                  || (double)roam->zoneCenter.y - innerHalfY >= (double)craftPose->position.y
                  || AI_X87_LE_OR_UNORD((double)roam->zoneCenter.y + innerHalfY, (double)craftPose->position.y)
                  || (double)roam->zoneCenter.z - innerHalfZ >= (double)craftPose->position.z
                  || AI_X87_LE_OR_UNORD((double)roam->zoneCenter.z + innerHalfZ, (double)craftPose->position.z) )
                {
                    roam->steerPoint = roam->zoneCenter;
                }
                else
                {
                    roam->returningToCenter = 0;
                }
            }
            /* 0x408357 / 0x408380 / 0x408395 / 0x4083BA / 0x4083D0 / 0x4083F5: every <
             * (test ah,1) counts NaN as outside the zone */
            else if ( AI_X87_LT_OR_UNORD(craftPose->position.x, roam->zoneCorner.x)
                   || AI_X87_LT_OR_UNORD((double)roam->zoneCorner.x + roam->zoneSize.x, (double)craftPose->position.x)
                   || AI_X87_LT_OR_UNORD(craftPose->position.y, roam->zoneCorner.y)
                   || AI_X87_LT_OR_UNORD((double)roam->zoneCorner.y + roam->zoneSize.y, (double)craftPose->position.y)
                   || AI_X87_LT_OR_UNORD(craftPose->position.z, roam->zoneCorner.z)
                   || AI_X87_LT_OR_UNORD((double)roam->zoneCorner.z + roam->zoneSize.z, (double)craftPose->position.z) )
            {
                roam->returningToCenter = 1;
                roam->steerPoint = roam->zoneCenter;
            }
        }
        else if ( zoneKind == 2 )
        {
            workVec.x = craftPose->position.x - roam->zoneCorner.x;
            workVec.y = craftPose->position.y - roam->zoneCorner.y;
            workVec.z = craftPose->position.z - roam->zoneCorner.z;
            work = (float)math_Vec3Length_568A50(&workVec);
            if ( roam->returningToCenter == 1 )
            {
                margin80 = (double)roam->zoneSize.x - (double)4.0f;
                workAngle = (float)margin80;
                /* 0x40811F: unrounded radius - 4 <= 0 (test ah,41h) -- NaN takes 0.5f */
                if ( AI_X87_LE_OR_UNORD(margin80, 0.0) )
                    workAngle = 0.5f;
                /* 0x408136: ordered work >= margin (test ah,1 jz) -- NaN clears returningToCenter */
                if ( work >= workAngle )
                    roam->steerPoint = roam->zoneCenter;
                else
                    roam->returningToCenter = 0;
            }
            /* 0x408175: ordered work >= radius (test ah,1 jnz) -- NaN stays inside */
            else if ( work >= roam->zoneSize.x )
            {
                roam->returningToCenter = 1;
                roam->steerPoint = roam->zoneCenter;
            }
        }
    }

    toPoint.x = roam->playerPosX - craftPose->position.x;
    toPoint.y = roam->playerPosY - craftPose->position.y;
    toPoint.z = roam->playerPosZ - craftPose->position.z;
    /* 0x408467: ordered closeRangeTimer > 0 (test ah,41h) */
    if ( roam->closeRangeTimer > 0.0f )
    {
        roam->closeRangeTimer = roam->closeRangeTimer - dt;
        /* 0x408492: closeRangeTimer < 0 (test ah,1) -- NaN is clamped to 0 */
        if ( AI_X87_LT_OR_UNORD(roam->closeRangeTimer, 0.0f) )
            roam->closeRangeTimer = 0.0f;
    }
    if ( hasPlayerTarget )
    {
        roam->playerDistance = (float)math_Vec3Length_568A50(&toPoint);
        playerDot = math_Vec3Dot_568B00(&toPoint, &craftPose->axisX);
        /* 0x4084DC: dot < 0 (test ah,1) -- NaN counts as behind */
        if ( AI_X87_LT_OR_UNORD(playerDot, 0.0) )
        {
            turnScale = roam->aggression;
            roam->pursuitSpeed = 0.0f;
        }
        else
        {
            turnScale = 1.0f;
            workAngle = clearanceGrid->maxScanDistance + 0.1f;
            specialCamera = viewport_States_705000[0].activeCamera->mode >= 4
                         || (viewport_States_705000[0].activeCamera->flagWord & 0x10) != 0;
            specialCameraCopy = specialCamera; /* dead store */
            (void)specialCameraCopy;
            if ( specialCamera )
            {
                /* 0x408558: workAngle < 3.0f (test ah,1) -- NaN takes 3.0f */
                if ( AI_X87_LT_OR_UNORD(workAngle, 3.0f) )
                    workAngle = 3.0f;
                /* 0x408572: ordered playerDistance > workAngle -- NaN takes the speed-match path */
                if ( roam->playerDistance > workAngle )
                {
                    /* 0x4085C0: playerDistance < 18.0f (test ah,1) -- NaN stops pursuit */
                    if ( AI_X87_LT_OR_UNORD(roam->playerDistance, 18.0f) )
                        roam->pursuitSpeed = 0.0f;
                    else
                        roam->pursuitSpeed = roam->cruiseSpeed + 1.0f;
                }
                else
                {
                    roam->pursuitSpeed = (float)math_Vec3Length_568A50(&targetPose->velocity);
                    /* 0x40859C: cruiseSpeed + 1 < pursuitSpeed (test ah,1) -- NaN caps */
                    if ( AI_X87_LT_OR_UNORD((double)roam->cruiseSpeed + (double)1.0f, (double)roam->pursuitSpeed) )
                        roam->pursuitSpeed = roam->cruiseSpeed + 1.0f;
                }
            }
            else
            {
                /* 0x4085F9: closeRangeTimer <= 0 (test ah,41h) -- NaN takes 3.0f */
                if ( AI_X87_LE_OR_UNORD(roam->closeRangeTimer, 0.0f) )
                    work = 3.0f;
                else
                    work = roam->carefulness + 4.0f;
                /* 0x408621: workAngle < work (test ah,1) -- NaN takes work */
                if ( AI_X87_LT_OR_UNORD(workAngle, work) )
                    workAngle = work;
                /* 0x408637: ordered playerDistance > workAngle -- NaN takes the speed-match path */
                if ( roam->playerDistance > workAngle )
                {
                    /* 0x4086CE: playerDistance < 18.0f (test ah,1) -- NaN counts as near */
                    if ( AI_X87_LT_OR_UNORD(roam->playerDistance, 18.0f) )
                    {
                        /* 0x4086F8: closeRangeTimer == 0 (test ah,40h) -- NaN stops pursuit */
                        if ( AI_X87_EQ_OR_UNORD(roam->closeRangeTimer, 0.0f) )
                            roam->pursuitSpeed = 0.0f;
                        else
                            roam->closeRangeTimer = 0.0f;
                    }
                    else
                    {
                        roam->pursuitSpeed = roam->cruiseSpeed + 1.0f;
                    }
                }
                else
                {
                    roam->pursuitSpeed = (float)math_Vec3Length_568A50(&targetPose->velocity);
                    /* 0x40865F: closeRangeTimer <= 0 (test ah,41h) -- NaN arms the timer */
                    if ( AI_X87_LE_OR_UNORD(roam->closeRangeTimer, 0.0f) )
                        roam->closeRangeTimer = roam->carefulness + 2.0f;
                    else
                        /* original quirk, kept: speed - speed / 0.075f (about -12.3 * speed);
                         * only the upper clamp follows, the ramp raises it to 1.0f */
                        roam->pursuitSpeed = (float)((double)roam->pursuitSpeed
                                                     - (double)roam->pursuitSpeed / (double)0.075f);
                    /* 0x4086AA: cruiseSpeed + 1 < pursuitSpeed (test ah,1) -- NaN caps */
                    if ( AI_X87_LT_OR_UNORD((double)roam->cruiseSpeed + (double)1.0f, (double)roam->pursuitSpeed) )
                        roam->pursuitSpeed = roam->cruiseSpeed + 1.0f;
                }
            }
        }
    }
    else
    {
        turnScale = 1.0f;
        roam->playerDistance = 1e6f;
        roam->pursuitSpeed = 0.0f;
    }

    /* 0x408759: currentSpeed == rampTargetSpeed (test ah,40h) -- NaN counts as ramp finished */
    if ( AI_X87_EQ_OR_UNORD(roam->currentSpeed, roam->rampTargetSpeed) )
    {
        /* 0x4087B3 / 0x4087C6: both == 0 (test ah,40h) -- NaN counts as 0 */
        if ( AI_X87_EQ_OR_UNORD(roam->pursuitSpeed, 0.0f) && AI_X87_EQ_OR_UNORD(roam->avoidSpeed, 0.0f) )
        {
            work = 0.0f;
        }
        /* 0x4087E5 pursuitSpeed != 0 (NaN false) || 0x4087F8 avoidSpeed == 0 (NaN true) */
        else if ( !AI_X87_EQ_OR_UNORD(roam->pursuitSpeed, 0.0f) || AI_X87_EQ_OR_UNORD(roam->avoidSpeed, 0.0f) )
        {
            /* 0x408816 pursuitSpeed == 0 (NaN true) || 0x408829 avoidSpeed != 0 (NaN false) */
            if ( AI_X87_EQ_OR_UNORD(roam->pursuitSpeed, 0.0f) || !AI_X87_EQ_OR_UNORD(roam->avoidSpeed, 0.0f) )
            {
                /* 0x40884A: avoidSpeed <= pursuitSpeed (test ah,41h) -- NaN takes pursuitSpeed */
                if ( AI_X87_LE_OR_UNORD(roam->avoidSpeed, roam->pursuitSpeed) )
                    requestedSpeed = roam->pursuitSpeed;
                else
                    requestedSpeed = roam->avoidSpeed;
                work = requestedSpeed;
            }
            else
            {
                work = roam->pursuitSpeed;
            }
        }
        else
        {
            work = roam->avoidSpeed;
        }
        /* 0x40887A: work == 0 (test ah,40h) -- NaN returns to cruiseSpeed */
        if ( AI_X87_EQ_OR_UNORD(work, 0.0f) )
        {
            /* 0x408919: rampTargetSpeed == cruiseSpeed (test ah,40h) -- NaN counts as equal */
            if ( AI_X87_EQ_OR_UNORD(roam->rampTargetSpeed, roam->cruiseSpeed) )
            {
                roam->currentSpeed = roam->rampTargetSpeed;
            }
            else
            {
                roam->rampTargetSpeed = roam->cruiseSpeed;
                /* 0x408939: rampTargetSpeed < 1.0f (test ah,1) -- NaN takes 1.0f */
                if ( AI_X87_LT_OR_UNORD(roam->rampTargetSpeed, 1.0f) )
                    roam->rampTargetSpeed = 1.0f;
                /* 0x408959: rampTargetSpeed <= currentSpeed (test ah,41h) -- NaN counts as slowing down */
                if ( AI_X87_LE_OR_UNORD(roam->rampTargetSpeed, roam->currentSpeed) )
                    roam->rampTimeLeft = (float)((double)1.79999995f * roam->carefulness / (double)2.0f);
                else
                    roam->rampTimeLeft = (float)((double)2.0f * roam->carefulness / (double)2.0f);
                roam->rampRate = (roam->rampTargetSpeed - roam->currentSpeed) / roam->rampTimeLeft;
            }
        }
        else
        {
            roam->rampTargetSpeed = work;
            /* 0x408897: work < 1.0f (test ah,1) -- NaN takes 1.0f */
            if ( AI_X87_LT_OR_UNORD(work, 1.0f) )
                roam->rampTargetSpeed = 1.0f;
            /* 0x4088B7: rampTargetSpeed <= currentSpeed (test ah,41h) -- NaN counts as slowing down */
            if ( AI_X87_LE_OR_UNORD(roam->rampTargetSpeed, roam->currentSpeed) )
                roam->rampTimeLeft = (float)((double)1.0f * roam->carefulness / (double)2.0f);
            else
                roam->rampTimeLeft = (float)((double)2.0f * roam->carefulness / (double)2.0f);
            roam->rampRate = (roam->rampTargetSpeed - roam->currentSpeed) / roam->rampTimeLeft;
        }
    }
    else
    {
        roam->rampTimeLeft = roam->rampTimeLeft - dt;
        /* 0x408778: rampTimeLeft <= 0 (test ah,41h) -- NaN finishes the ramp */
        if ( AI_X87_LE_OR_UNORD(roam->rampTimeLeft, 0.0f) )
            roam->currentSpeed = roam->rampTargetSpeed;
        else
            roam->currentSpeed = (float)((double)roam->rampRate * dt + roam->currentSpeed);
    }

    toPoint.x = roam->steerPoint.x - craftPose->position.x;
    toPoint.y = roam->steerPoint.y - craftPose->position.y;
    toPoint.z = roam->steerPoint.z - craftPose->position.z;
    steerLength = (double)math_Vec3Length_568A50(&toPoint);
    work = (float)steerLength;
    /* 0x4089FB: unrounded length != 0 (test ah,40h jnz skips) -- NaN does not steer */
    if ( !AI_X87_EQ_OR_UNORD(steerLength, 0.0) )
    {
        math_Vec3Normalize_568A80(&toPoint);
        dotOut = (float)math_Vec3Dot_568B00(&toPoint, &craftPose->axisX);
        steerAngle = math_Acos_568110(dotOut) * (double)57.29578018f;
        workAngle = (float)steerAngle;
        /* 0x408A39: unrounded angle == 0 (test ah,40h) -- NaN flies straight */
        if ( AI_X87_EQ_OR_UNORD(steerAngle, 0.0) )
        {
            roam->straightTime = roam->straightTime + dt;
            /* 0x408B39 / 0x408B53: both ordered > (test ah,41h) */
            if ( work > roam->lastSteerDistance && roam->straightTime > 0.5f )
            {
                /* rand at 0x408B64, the only rand of this function */
                jitterDeg = (float)(((double)(rand() & 0x7F) - (double)64.0f)
                                    / ((double)64.0f / ((double)roam->turnRateDeg * dt)));
                math_QuatFromUnitAxisAngle_568CE0(&rotQuat, &craftPose->axisY, jitterDeg);
                math_QuatRotateVector_568D90(&rotQuat, &craftPose->axisX, &rotated);
                craftPose->axisX = rotated;
                math_QuatRotateVector_568D90(&rotQuat, &craftPose->axisY, &rotated);
                craftPose->axisY = rotated;
                math_MatrixOrthonormalizeClean_46F513(craftPose);
            }
            roam->lastSteerDistance = work;
        }
        else
        {
            /* 0x408A56: turnRateDeg * turnScale * dt < angle (test ah,1) -- NaN limits */
            if ( AI_X87_LT_OR_UNORD((double)roam->turnRateDeg * turnScale * dt, (double)workAngle) )
                workAngle = (float)((double)roam->turnRateDeg * turnScale * dt);
            math_Vec3Cross_568B20(&rotated, &craftPose->axisX, &toPoint);
            math_QuatFromAxisAngle_568C50(&rotQuat, &rotated, workAngle);
            math_QuatRotateVector_568D90(&rotQuat, &craftPose->axisX, &rotated);
            craftPose->axisX = rotated;
            math_QuatRotateVector_568D90(&rotQuat, &craftPose->axisY, &rotated);
            craftPose->axisY = rotated;
            math_MatrixOrthonormalizeClean_46F513(craftPose);
            roam->straightTime = 0.0f;
            roam->lastSteerDistance = work;
        }
    }
    craftPose->velocity.x = craftPose->axisX.x * roam->currentSpeed;
    craftPose->velocity.y = craftPose->axisX.y * roam->currentSpeed;
    craftPose->velocity.z = craftPose->axisX.z * roam->currentSpeed;
    craftPose->position.x = (float)((double)craftPose->velocity.x * dt + craftPose->position.x);
    craftPose->position.y = (float)((double)craftPose->velocity.y * dt + craftPose->position.y);
    craftPose->position.z = (float)((double)craftPose->velocity.z * dt + craftPose->position.z);

    /* bank toward level */
    toPoint.x = 0.0f;
    toPoint.y = 1.0f;
    toPoint.z = 0.0f;
    math_Vec3Cross_568B20(&workVec, &craftPose->axisY, &craftPose->axisX);
    math_Vec3Cross_568B20(&axis, &toPoint, &craftPose->axisX);
    bankLength = (double)math_Vec3Length_568A50(&axis);
    work = (float)bankLength;
    /* 0x408D10: ordered unrounded length > 9.99999997e-07f (test ah,41h) */
    if ( bankLength > (double)9.99999997e-07f )
    {
        axis.x = axis.x / work;
        axis.y = axis.y / work;
        axis.z = axis.z / work;
        math_Vec3Cross_568B20(&toPoint, &craftPose->axisX, &axis);
        math_Vec3Normalize_568A80(&toPoint);
        dotOut = (float)math_Vec3Dot_568B00(&workVec, &toPoint);
        bankAngle = -math_Asin_568020(dotOut) * (double)57.29578018f;
        workAngle = (float)bankAngle;
        {
            double bankStep = (double)roam->turnRateDeg * dt;
            double bankAbs = fabs(bankAngle);

            /* 0x408D94: fcompp turnRateDeg * dt < fabs(bank) (test ah,1) -- NaN limits */
            if ( AI_X87_LT_OR_UNORD(bankStep, bankAbs) )
            {
                /* 0x408DA0: ordered bank >= 0 (test ah,1 jz) -- NaN takes -1.0f */
                if ( workAngle >= 0.0f )
                    bankSign = 1.0f;
                else
                    bankSign = -1.0f;
                workAngle = (float)((double)roam->turnRateDeg * dt * bankSign);
            }
        }
        math_QuatFromUnitAxisAngle_568CE0(&rotQuat, &craftPose->axisX, workAngle);
        math_QuatRotateVector_568D90(&rotQuat, &craftPose->axisY, &axis);
        craftPose->axisY = axis;
    }

    /* crash / ram */
    sendPing = 0;
    /* 0x408E25: float groundHeight <= pos.y (test ah,41h) -- NaN pings. Y-down: at or below
     * the terrain -> skip the ram, send the event-9 ping */
    if ( AI_X87_LE_OR_UNORD(groundHeight, craftPose->position.y) )
    {
        sendPing = 1;
    }
    /* intensity[3][1] == 0: centre forward ray blocked; forwardHitMsgId 0xFFFF = none */
    else if ( !clearanceGrid->intensity[3][1] && roam->forwardHitMsgId != 0xFFFF )
    {
        ramTarget = message_GetById_46E422(roam->forwardHitMsgId)->target;
        if ( ramTarget )
        {
            ram80 = (double)3.0f - (double)ramTarget->header.modelData->boundingRadiusSquared;
            work = (float)ram80;
            /* 0x408EBE: ordered unrounded 3 - r^2 > 0 (test ah,41h) -- NaN: no ram damage */
            if ( ram80 > 0.0 )
            {
                ramHit.projectileMsgId = 0xFFFF;
                ramHit.senderTargetMsgId = 0xFFFF;
                ramHit.weaponClass = 0;
                ramHit.damageAmount = (uint16_t)(int)((double)66.66666412f * work);
                ramHit.impactOrigin = NULL;
                message_PingTarget_46D80A(roam->forwardHitMsgId, MSG_EVENT_HIT, &ramHit);
            }
        }
        sendPing = 1;
    }
    if ( sendPing )
    {
        /* tag 6 and slot0 = 0xFFFFFFFF; slot1..slot5 not written */
        allegiancePing.tag = 6;
        allegiancePing.slot0 = -1;
        message_PingTarget_46D80A(aiVars->craftMsgId, MSG_EVENT_COMMAND, &allegiancePing);
    }
}

/* ================================================================== */
/*  Forward obstacle scan and clearance grid                           */
/* ================================================================== */

void __cdecl aiMovement_ScanForwardObstacles_408F2A(struct aiSys_AiVars *aiVars)
{
    aiSys_MoveRoamView *roam;
    aiSys_ClearanceGrid *clearanceGrid;
    uint16_t craftMsgId;
    uint8_t pitchQuatReady;
    uint8_t terrainRayMask;
    math_pose poseCopy;
    math_pose *pose;
    math_matrix4x3 poseMatrix;
    math_matrix4x3 invPoseMatrix;
    math_quat pitchQuat;
    math_quat yawLeftQuat;
    math_quat yawRightQuat;
    math_quat rayQuat;
    math_vec3 rayDir;
    math_vec3 pitchAxis;
    math_vec3 hitPoint[3];
    float hitDist[3];
    uint8_t hitFlags[4];
    uint16_t hitMsgId[2];
    float rayDist;
    float objectHitDist;
    float maxDist;
    int rayIdx;

    roam = (aiSys_MoveRoamView *)&aiVars->moveView;
    clearanceGrid = &roam->clearanceGrid;
    craftMsgId = aiVars->craftMsgId;
    pitchQuatReady = 0;
    pose = &poseCopy;
    qmemcpy(&poseCopy, message_GetPositionById_46E438(craftMsgId), sizeof(poseCopy));
    math_BuildMatrix4x3FromPose_46F260(&poseMatrix, &poseCopy, 1.0f);
    math_InvertMatrix4x3_568400(&invPoseMatrix, &poseMatrix);
    memset(clearanceGrid->intensity, 255, 0x15u);

    /* modeFlags272 bit 0x40 set: skip the terrain rays (mask 1) */
    if ( (aiVars->modeFlags272 & 0x40) == 0 )
    {
        terrainRayMask = 1;
        rayDist = ai_CompositeRaycast_403876(
                      &pose->position, &pose->axisX, aiVars->craftMsgId, hitMsgId,
                      clearanceGrid->maxScanDistance, 0.0f, hitDist, hitPoint, 1u, hitFlags);
        clearanceGrid->intensity[3][1] = (uint8_t)(int)((double)rayDist * ((double)255.0f / (double)clearanceGrid->maxScanDistance));
        math_QuatFromUnitAxisAngle_568CE0(&yawLeftQuat, &pose->axisY, -0.66666669f * clearanceGrid->coneFullAngleDeg);
        math_QuatRotateVector_568D90(&yawLeftQuat, &pose->axisX, &rayDir);
        rayDist = ai_CompositeRaycast_403876(
                      &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                      clearanceGrid->maxScanDistance, 0.0f, &hitDist[1], &hitPoint[1], terrainRayMask, &hitFlags[1]);
        clearanceGrid->intensity[1][1] = (uint8_t)(int)((double)rayDist * ((double)255.0f / (double)clearanceGrid->maxScanDistance));
        math_QuatFromUnitAxisAngle_568CE0(&yawRightQuat, &pose->axisY, 0.66666669f * clearanceGrid->coneFullAngleDeg);
        math_QuatRotateVector_568D90(&yawRightQuat, &pose->axisX, &rayDir);
        rayDist = ai_CompositeRaycast_403876(
                      &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                      clearanceGrid->maxScanDistance, 0.0f, &hitDist[2], &hitPoint[2], terrainRayMask, &hitFlags[2]);
        clearanceGrid->intensity[5][1] = (uint8_t)(int)((double)rayDist * ((double)255.0f / (double)clearanceGrid->maxScanDistance));
        for ( rayIdx = 0; rayIdx < 3; ++rayIdx )
        {
            if ( (hitFlags[rayIdx] & 1) != 0 )
            {
                math_TransformVector_5689D0(&invPoseMatrix, &hitPoint[rayIdx], &hitPoint[rayIdx]);
                aiMovement_EstimateClearanceA_409A08(rayIdx, &hitPoint[rayIdx], hitDist[rayIdx], clearanceGrid);
            }
            else if ( rayIdx == 0 )
            {
                if ( !pitchQuatReady )
                {
                    pitchQuatReady = 1;
                    math_Vec3Cross_568B20(&pitchAxis, &pose->axisY, &pose->axisX);
                    math_QuatFromUnitAxisAngle_568CE0(&pitchQuat, &pitchAxis, -clearanceGrid->coneVerticalSweepDeg);
                }
                math_QuatRotateVector_568D90(&pitchQuat, &pose->axisX, &rayDir);
                rayDist = ai_CompositeRaycast_403876(
                              &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                              clearanceGrid->maxScanDistance, 0.0f, hitDist, hitPoint, terrainRayMask, hitFlags);
                clearanceGrid->intensity[3][2] = (uint8_t)(int)((double)rayDist * ((double)255.0f / (double)clearanceGrid->maxScanDistance));
                if ( (hitFlags[rayIdx] & 1) != 0 )
                {
                    math_TransformVector_5689D0(&invPoseMatrix, &hitPoint[rayIdx], &hitPoint[rayIdx]);
                    aiMovement_EstimateClearanceB_409FF0(rayIdx, &hitPoint[rayIdx], hitDist[rayIdx], clearanceGrid);
                }
            }
            else if ( rayIdx == 1 )
            {
                if ( !pitchQuatReady )
                {
                    pitchQuatReady = 1;
                    math_Vec3Cross_568B20(&pitchAxis, &pose->axisY, &pose->axisX);
                    math_QuatFromUnitAxisAngle_568CE0(&pitchQuat, &pitchAxis, -clearanceGrid->coneVerticalSweepDeg);
                }
                math_QuatMultiply_568D10(&yawLeftQuat, &pitchQuat, &rayQuat);
                math_QuatRotateVector_568D90(&rayQuat, &pose->axisX, &rayDir);
                rayDist = ai_CompositeRaycast_403876(
                              &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                              clearanceGrid->maxScanDistance, 0.0f, &hitDist[1], &hitPoint[1], terrainRayMask, &hitFlags[1]);
                clearanceGrid->intensity[1][2] = (uint8_t)(int)((double)rayDist * ((double)255.0f / (double)clearanceGrid->maxScanDistance));
                if ( (hitFlags[rayIdx] & 1) != 0 )
                {
                    math_TransformVector_5689D0(&invPoseMatrix, &hitPoint[rayIdx], &hitPoint[rayIdx]);
                    aiMovement_EstimateClearanceB_409FF0(rayIdx, &hitPoint[rayIdx], hitDist[rayIdx], clearanceGrid);
                }
            }
            else if ( rayIdx == 2 )
            {
                if ( !pitchQuatReady )
                {
                    pitchQuatReady = 1;
                    math_Vec3Cross_568B20(&pitchAxis, &pose->axisY, &pose->axisX);
                    math_QuatFromUnitAxisAngle_568CE0(&pitchQuat, &pitchAxis, -clearanceGrid->coneVerticalSweepDeg);
                }
                math_QuatMultiply_568D10(&yawRightQuat, &pitchQuat, &rayQuat);
                math_QuatRotateVector_568D90(&rayQuat, &pose->axisX, &rayDir);
                rayDist = ai_CompositeRaycast_403876(
                              &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                              clearanceGrid->maxScanDistance, 0.0f, &hitDist[2], &hitPoint[2], terrainRayMask, &hitFlags[2]);
                clearanceGrid->intensity[5][2] = (uint8_t)(int)((double)rayDist * ((double)255.0f / (double)clearanceGrid->maxScanDistance));
                if ( (hitFlags[rayIdx] & 1) != 0 )
                {
                    math_TransformVector_5689D0(&invPoseMatrix, &hitPoint[rayIdx], &hitPoint[rayIdx]);
                    aiMovement_EstimateClearanceB_409FF0(rayIdx, &hitPoint[rayIdx], hitDist[rayIdx], clearanceGrid);
                }
            }
        }
    }

    /* modeFlags272 bit 0x80 set: skip the object rays (mask 2); forwardHitMsgId is then not written */
    if ( (aiVars->modeFlags272 & 0x80) == 0 )
    {
        if ( !pitchQuatReady )
            math_Vec3Cross_568B20(&pitchAxis, &pose->axisY, &pose->axisX);
        /* each object ray is limited to the terrain distance of its cell */
        maxDist = (float)((double)clearanceGrid->intensity[3][1] * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
        objectHitDist = ai_CompositeRaycast_403876(
                            &pose->position, &pose->axisX, aiVars->craftMsgId, hitMsgId,
                            maxDist, 0.0f, NULL, NULL, 2u, hitFlags);
        if ( (hitFlags[0] & 2) != 0 )
        {
            clearanceGrid->intensity[3][1] = (uint8_t)(int)((double)255.0f / (double)clearanceGrid->maxScanDistance * objectHitDist);
            roam->forwardHitMsgId = hitMsgId[0];
        }
        else
        {
            roam->forwardHitMsgId = 0xFFFF;
        }
        math_QuatFromUnitAxisAngle_568CE0(&rayQuat, &pitchAxis, clearanceGrid->coneVerticalSweepDeg);
        math_QuatRotateVector_568D90(&rayQuat, &pose->axisX, &rayDir);
        maxDist = (float)((double)clearanceGrid->intensity[3][0] * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
        objectHitDist = ai_CompositeRaycast_403876(
                            &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                            maxDist, 0.0f, NULL, NULL, 2u, hitFlags);
        if ( (hitFlags[0] & 2) != 0 )
            clearanceGrid->intensity[3][0] = (uint8_t)(int)((double)255.0f / (double)clearanceGrid->maxScanDistance * objectHitDist);
        math_QuatFromUnitAxisAngle_568CE0(&rayQuat, &pitchAxis, -clearanceGrid->coneVerticalSweepDeg);
        math_QuatRotateVector_568D90(&rayQuat, &pose->axisX, &rayDir);
        maxDist = (float)((double)clearanceGrid->intensity[3][2] * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
        objectHitDist = ai_CompositeRaycast_403876(
                            &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                            maxDist, 0.0f, NULL, NULL, 2u, hitFlags);
        if ( (hitFlags[0] & 2) != 0 )
            clearanceGrid->intensity[3][2] = (uint8_t)(int)((double)255.0f / (double)clearanceGrid->maxScanDistance * objectHitDist);
        math_QuatFromUnitAxisAngle_568CE0(&rayQuat, &pose->axisY, -0.33333334f * clearanceGrid->coneFullAngleDeg);
        math_QuatRotateVector_568D90(&rayQuat, &pose->axisX, &rayDir);
        maxDist = (float)((double)clearanceGrid->intensity[2][1] * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
        objectHitDist = ai_CompositeRaycast_403876(
                            &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                            maxDist, 0.0f, NULL, NULL, 2u, hitFlags);
        if ( (hitFlags[0] & 2) != 0 )
            clearanceGrid->intensity[2][1] = (uint8_t)(int)((double)255.0f / (double)clearanceGrid->maxScanDistance * objectHitDist);
        math_QuatFromUnitAxisAngle_568CE0(&rayQuat, &pose->axisY, 0.33333334f * clearanceGrid->coneFullAngleDeg);
        math_QuatRotateVector_568D90(&rayQuat, &pose->axisX, &rayDir);
        maxDist = (float)((double)clearanceGrid->intensity[4][1] * ((double)clearanceGrid->maxScanDistance / (double)255.0f));
        objectHitDist = ai_CompositeRaycast_403876(
                            &pose->position, &rayDir, aiVars->craftMsgId, hitMsgId,
                            maxDist, 0.0f, NULL, NULL, 2u, hitFlags);
        if ( (hitFlags[0] & 2) != 0 )
            clearanceGrid->intensity[4][1] = (uint8_t)(int)((double)255.0f / (double)clearanceGrid->maxScanDistance * objectHitDist);
    }
}

/* Grid byte of a clearance distance: ftol (truncating) of value * scale, low byte stored. */
#define AIMOVE_GRID_BYTE(value, scale)   ((uint8_t)(int)((double)(value) * (double)(scale)))
/* Average of two grid bytes: fild + fiadd, / 2.0f, ftol, low byte stored. */
#define AIMOVE_GRID_AVG(a, b)            ((uint8_t)(int)((double)((int)(a) + (int)(b)) / (double)2.0f))

void __cdecl aiMovement_EstimateClearanceA_409A08(
        int mode,
        struct math_vec3 *targetDir,
        float distance,
        struct aiSys_ClearanceGrid *clearanceGrid)
{
    float maxScanDistance;
    float toByteScale;
    float zFrac;
    float xFrac;
    double col80;
    double diag80;
    float distColLow;
    float distColHigh;
    float distRowLow;
    float distRowHigh;
    float diag;

    maxScanDistance = clearanceGrid->maxScanDistance;
    toByteScale = (float)((double)255.0f / (double)maxScanDistance);
    zFrac = (float)(math_Asin_568020(targetDir->z) / (double)1.5707964f);
    col80 = ((double)1.0f - (double)zFrac) * distance + distance;
    distColLow = (float)col80;
    /* 0x409A4D: unrounded colLow < 0 (test ah,1) -- NaN clamps to 0 */
    if ( AI_X87_LT_OR_UNORD(col80, 0.0) )
        distColLow = 0.0f;
    /* 0x409A64: stored colLow > maxScanDistance, strict (test ah,41h), NaN not clamped */
    if ( distColLow > maxScanDistance )
        distColLow = maxScanDistance;
    col80 = (double)distance - ((double)1.0f - (double)zFrac) * distance;
    distColHigh = (float)col80;
    /* 0x409A86: unrounded colHigh < 0 (test ah,1) -- NaN clamps to 0 */
    if ( AI_X87_LT_OR_UNORD(col80, 0.0) )
        distColHigh = 0.0f;
    /* 0x409A9D: strict >, NaN not clamped */
    if ( distColHigh > maxScanDistance )
        distColHigh = maxScanDistance;
    xFrac = (float)(math_Asin_568020(targetDir->x) / (double)1.5707964f);
    distRowLow = (float)(((double)maxScanDistance - distance) * xFrac + distance);
    distRowHigh = (float)((double)distance - ((double)maxScanDistance - distance) * xFrac);

    /* diagonals: unrounded value > maxScanDistance, strict (test ah,41h), NaN not clamped */
    if ( mode == 0 )
    {
        clearanceGrid->intensity[3][0] = AIMOVE_GRID_BYTE(distColLow, toByteScale);
        clearanceGrid->intensity[3][2] = AIMOVE_GRID_BYTE(distColHigh, toByteScale);
        if ( clearanceGrid->intensity[1][1] == 255 )
            clearanceGrid->intensity[2][1] = AIMOVE_GRID_BYTE(distRowLow, toByteScale);
        else
            clearanceGrid->intensity[2][1] = AIMOVE_GRID_AVG(clearanceGrid->intensity[1][1], clearanceGrid->intensity[3][1]);
        if ( clearanceGrid->intensity[5][1] == 255 )
            clearanceGrid->intensity[4][1] = AIMOVE_GRID_BYTE(distRowHigh, toByteScale);
        else
            clearanceGrid->intensity[4][1] = AIMOVE_GRID_AVG(clearanceGrid->intensity[5][1], clearanceGrid->intensity[3][1]);
        diag80 = (double)distRowLow / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409BD4 */
            diag = maxScanDistance;
        clearanceGrid->intensity[2][0] = AIMOVE_GRID_BYTE(diag, toByteScale);
        diag80 = (double)distRowHigh / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409C01 */
            diag = maxScanDistance;
        clearanceGrid->intensity[4][0] = AIMOVE_GRID_BYTE(diag, toByteScale);
        diag80 = (double)distRowLow / distance * distColHigh;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409C2E */
            diag = maxScanDistance;
        clearanceGrid->intensity[2][2] = AIMOVE_GRID_BYTE(diag, toByteScale);
        diag80 = (double)distRowHigh / distance * distColHigh;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409C5B */
            diag = maxScanDistance;
        clearanceGrid->intensity[4][2] = AIMOVE_GRID_BYTE(diag, toByteScale);
    }
    else if ( mode == 1 )
    {
        /* anchor row 1; row 0 = rowLow side, row 2 = rowHigh side */
        clearanceGrid->intensity[1][0] = AIMOVE_GRID_BYTE(distColLow, toByteScale);
        clearanceGrid->intensity[1][2] = AIMOVE_GRID_BYTE(distColHigh, toByteScale);
        if ( clearanceGrid->intensity[3][1] == 255 )
            clearanceGrid->intensity[2][1] = AIMOVE_GRID_BYTE(distRowHigh, toByteScale);
        else
            clearanceGrid->intensity[2][1] = AIMOVE_GRID_AVG(clearanceGrid->intensity[3][1], clearanceGrid->intensity[1][1]);
        clearanceGrid->intensity[0][1] = AIMOVE_GRID_BYTE(distRowLow, toByteScale);
        if ( clearanceGrid->intensity[2][0] == 255 )
        {
            diag80 = (double)distRowHigh / distance * distColLow;
            diag = (float)diag80;
            if ( diag80 > maxScanDistance ) /* 0x409D1F */
                diag = maxScanDistance;
            clearanceGrid->intensity[2][0] = AIMOVE_GRID_BYTE(diag, toByteScale);
        }
        else
        {
            clearanceGrid->intensity[2][0] = AIMOVE_GRID_AVG(clearanceGrid->intensity[1][0], clearanceGrid->intensity[3][0]);
        }
        if ( clearanceGrid->intensity[2][2] == 255 )
        {
            diag80 = (double)distRowHigh / distance * distColHigh;
            diag = (float)diag80;
            if ( diag80 > maxScanDistance ) /* 0x409D8A */
                diag = maxScanDistance;
            clearanceGrid->intensity[2][2] = AIMOVE_GRID_BYTE(diag, toByteScale);
        }
        else
        {
            clearanceGrid->intensity[2][2] = AIMOVE_GRID_AVG(clearanceGrid->intensity[1][2], clearanceGrid->intensity[3][2]);
        }
        diag80 = (double)distRowLow / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409DE6 */
            diag = maxScanDistance;
        clearanceGrid->intensity[0][0] = AIMOVE_GRID_BYTE(diag, toByteScale);
        diag80 = (double)distRowLow / distance * distColHigh;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409E13 */
            diag = maxScanDistance;
        clearanceGrid->intensity[0][2] = AIMOVE_GRID_BYTE(diag, toByteScale);
    }
    else if ( mode == 2 )
    {
        /* anchor row 5; row 4 = rowLow side, row 6 = rowHigh side */
        clearanceGrid->intensity[5][0] = AIMOVE_GRID_BYTE(distColLow, toByteScale);
        clearanceGrid->intensity[5][2] = AIMOVE_GRID_BYTE(distColHigh, toByteScale);
        if ( clearanceGrid->intensity[3][1] == 255 )
            clearanceGrid->intensity[4][1] = AIMOVE_GRID_BYTE(distRowLow, toByteScale);
        else
            clearanceGrid->intensity[4][1] = AIMOVE_GRID_AVG(clearanceGrid->intensity[3][1], clearanceGrid->intensity[5][1]);
        clearanceGrid->intensity[6][1] = AIMOVE_GRID_BYTE(distRowHigh, toByteScale);
        if ( clearanceGrid->intensity[4][0] == 255 )
        {
            diag80 = (double)distRowLow / distance * distColLow;
            diag = (float)diag80;
            if ( diag80 > maxScanDistance ) /* 0x409ED7 */
                diag = maxScanDistance;
            clearanceGrid->intensity[4][0] = AIMOVE_GRID_BYTE(diag, toByteScale);
        }
        else
        {
            clearanceGrid->intensity[4][0] = AIMOVE_GRID_AVG(clearanceGrid->intensity[5][0], clearanceGrid->intensity[3][0]);
        }
        if ( clearanceGrid->intensity[4][2] == 255 )
        {
            diag80 = (double)distRowLow / distance * distColHigh;
            diag = (float)diag80;
            if ( diag80 > maxScanDistance ) /* 0x409F42 */
                diag = maxScanDistance;
            clearanceGrid->intensity[4][2] = AIMOVE_GRID_BYTE(diag, toByteScale);
        }
        else
        {
            clearanceGrid->intensity[4][2] = AIMOVE_GRID_AVG(clearanceGrid->intensity[5][2], clearanceGrid->intensity[3][2]);
        }
        diag80 = (double)distRowHigh / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409F9E */
            diag = maxScanDistance;
        clearanceGrid->intensity[6][0] = AIMOVE_GRID_BYTE(diag, toByteScale);
        diag80 = (double)distRowHigh / distance * distColHigh;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x409FCB */
            diag = maxScanDistance;
        clearanceGrid->intensity[6][2] = AIMOVE_GRID_BYTE(diag, toByteScale);
    }
}

void __cdecl aiMovement_EstimateClearanceB_409FF0(
        int mode,
        struct math_vec3 *targetDir,
        float distance,
        struct aiSys_ClearanceGrid *clearanceGrid)
{
    float maxScanDistance;
    float toByteScale;
    float zFrac;
    float xFrac;
    double col80;
    double diag80;
    float distColLow;
    float distColHigh;
    float distRowLow;
    float distRowHigh;
    float diag;

    maxScanDistance = clearanceGrid->maxScanDistance;
    toByteScale = (float)((double)255.0f / (double)maxScanDistance);
    zFrac = (float)(math_Asin_568020(targetDir->z) / (double)1.5707964f);
    col80 = ((double)1.0f - (double)zFrac) * distance + distance;
    distColLow = (float)col80;
    /* 0x40A035: unrounded colLow < 0 (test ah,1) -- NaN clamps to 0 */
    if ( AI_X87_LT_OR_UNORD(col80, 0.0) )
        distColLow = 0.0f;
    /* 0x40A04C: strict >, NaN not clamped */
    if ( distColLow > maxScanDistance )
        distColLow = maxScanDistance;
    /* colHigh: computed and clamped, never read */
    col80 = (double)distance - ((double)1.0f - (double)zFrac) * distance;
    distColHigh = (float)col80;
    /* 0x40A06E: unrounded colHigh < 0 (test ah,1) -- NaN clamps to 0 */
    if ( AI_X87_LT_OR_UNORD(col80, 0.0) )
        distColHigh = 0.0f;
    /* 0x40A085: strict >, NaN not clamped */
    if ( distColHigh > maxScanDistance )
        distColHigh = maxScanDistance;
    (void)distColHigh;
    xFrac = (float)(math_Asin_568020(targetDir->x) / (double)1.5707964f);
    distRowLow = (float)(((double)maxScanDistance - distance) * xFrac + distance);
    distRowHigh = (float)((double)distance - ((double)maxScanDistance - distance) * xFrac);

    /* diagonals: unrounded value > maxScanDistance, strict (test ah,41h), NaN not clamped */
    if ( mode == 0 )
    {
        clearanceGrid->intensity[3][1] = AIMOVE_GRID_BYTE(distColLow, toByteScale);
        clearanceGrid->intensity[2][2] = AIMOVE_GRID_BYTE(distRowLow, toByteScale);
        clearanceGrid->intensity[4][2] = AIMOVE_GRID_BYTE(distRowHigh, toByteScale);
        diag80 = (double)distRowLow / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x40A12E */
            diag = maxScanDistance;
        clearanceGrid->intensity[2][1] = AIMOVE_GRID_BYTE(diag, toByteScale);
        diag80 = (double)distRowHigh / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x40A15B */
            diag = maxScanDistance;
        clearanceGrid->intensity[4][1] = AIMOVE_GRID_BYTE(diag, toByteScale);
    }
    else if ( mode == 1 )
    {
        clearanceGrid->intensity[1][1] = AIMOVE_GRID_BYTE(distColLow, toByteScale);
        /* [3][1] == 255 (centre level probe clear) -> extrapolate, else average rows 3 and 1 */
        if ( clearanceGrid->intensity[3][1] == 255 )
        {
            clearanceGrid->intensity[2][2] = AIMOVE_GRID_BYTE(distRowHigh, toByteScale);
            diag80 = (double)distRowHigh / distance * distColLow;
            diag = (float)diag80;
            if ( diag80 > maxScanDistance ) /* 0x40A1BF */
                diag = maxScanDistance;
            clearanceGrid->intensity[2][1] = AIMOVE_GRID_BYTE(diag, toByteScale);
        }
        else
        {
            clearanceGrid->intensity[2][1] = AIMOVE_GRID_AVG(clearanceGrid->intensity[3][1], clearanceGrid->intensity[1][1]);
            clearanceGrid->intensity[2][2] = AIMOVE_GRID_AVG(clearanceGrid->intensity[3][2], clearanceGrid->intensity[1][2]);
        }
        clearanceGrid->intensity[0][2] = AIMOVE_GRID_BYTE(distRowLow, toByteScale);
        diag80 = (double)distRowLow / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x40A259 */
            diag = maxScanDistance;
        clearanceGrid->intensity[0][1] = AIMOVE_GRID_BYTE(diag, toByteScale);
    }
    else if ( mode == 2 )
    {
        clearanceGrid->intensity[5][1] = AIMOVE_GRID_BYTE(distColLow, toByteScale);
        /* [3][1] == 255 -> extrapolate, else average rows 3 and 5 */
        if ( clearanceGrid->intensity[3][1] == 255 )
        {
            clearanceGrid->intensity[4][2] = AIMOVE_GRID_BYTE(distRowLow, toByteScale);
            diag80 = (double)distRowLow / distance * distColLow;
            diag = (float)diag80;
            if ( diag80 > maxScanDistance ) /* 0x40A2BD */
                diag = maxScanDistance;
            clearanceGrid->intensity[4][1] = AIMOVE_GRID_BYTE(diag, toByteScale);
        }
        else
        {
            clearanceGrid->intensity[4][1] = AIMOVE_GRID_AVG(clearanceGrid->intensity[3][1], clearanceGrid->intensity[5][1]);
            clearanceGrid->intensity[4][2] = AIMOVE_GRID_AVG(clearanceGrid->intensity[3][2], clearanceGrid->intensity[5][2]);
        }
        clearanceGrid->intensity[6][2] = AIMOVE_GRID_BYTE(distRowHigh, toByteScale);
        diag80 = (double)distRowHigh / distance * distColLow;
        diag = (float)diag80;
        if ( diag80 > maxScanDistance ) /* 0x40A357 */
            diag = maxScanDistance;
        clearanceGrid->intensity[6][1] = AIMOVE_GRID_BYTE(diag, toByteScale);
    }
}

int __cdecl aiMovement_PickClearDirection_40A37C(struct aiSys_AiVars *aiVars, int unused, float *outX, float *outY)
{
    aiSys_MoveRoamView *roam;
    aiSys_ClearanceGrid *clearanceGrid;
    int pitchSign;
    int bestRow;
    int dirCode;
    int i;
    int col;
    float pitchDeg;
    float yawDeg;
    float bestDist;
    float cellDist;
    float centreDist;
    double centre80;
    double pitch80;
    int negBestRow[3];
    int posBestRow[3];
    int negFirstClearRow[3];
    int posFirstClearRow[3];
    float negBestDist[3];
    float posBestDist[3];
    float negFirstClearDist[3];
    float posFirstClearDist[3];

    (void)unused;
    bestRow = 0;
    pitchSign = 0;
    roam = (aiSys_MoveRoamView *)&aiVars->moveView;
    clearanceGrid = &roam->clearanceGrid;
    pitchDeg = 0.0f;
    yawDeg = 0.0f;
    dirCode = 8;
    /* unsigned byte [3][1]; 255 = centre clear -> 8 */
    if ( clearanceGrid->intensity[3][1] != 255 )
    {
        centre80 = (double)clearanceGrid->intensity[3][1] / (double)255.0f * clearanceGrid->maxScanDistance;
        centreDist = (float)centre80;
        /* 0x40A3F6: unrounded centre < threshold (test ah,1) -- NaN enters the search */
        if ( AI_X87_LT_OR_UNORD(centre80, (double)clearanceGrid->threshold) )
        {
            for ( i = 0; i < 3; ++i )
            {
                posBestRow[i] = 3;
                negBestRow[i] = 3;
                posFirstClearRow[i] = -1;
                negFirstClearRow[i] = -1;
            }
            posFirstClearDist[1] = centreDist;
            negFirstClearDist[1] = centreDist;
            posBestDist[1] = centreDist;
            negBestDist[1] = centreDist;
            posFirstClearDist[0] = (float)((double)clearanceGrid->intensity[3][0] / (double)255.0f * clearanceGrid->maxScanDistance);
            negFirstClearDist[0] = posFirstClearDist[0];
            posBestDist[0] = posFirstClearDist[0];
            negBestDist[0] = posFirstClearDist[0];
            posFirstClearDist[2] = (float)((double)clearanceGrid->intensity[3][2] / (double)255.0f * clearanceGrid->maxScanDistance);
            negFirstClearDist[2] = posFirstClearDist[2];
            posBestDist[2] = posFirstClearDist[2];
            negBestDist[2] = posFirstClearDist[2];
            for ( i = 2; i >= 0; --i )
            {
                for ( col = 0; col < 3; ++col )
                {
                    cellDist = (float)((double)clearanceGrid->intensity[i][col] / (double)255.0f * clearanceGrid->maxScanDistance);
                    /* scan compares are strict > (test ah,41h): NaN is never clear and never best */
                    if ( cellDist > clearanceGrid->threshold && negFirstClearRow[col] == -1 )
                    {
                        negFirstClearRow[col] = i;
                        negFirstClearDist[col] = cellDist;
                    }
                    if ( cellDist > negBestDist[col] )
                    {
                        negBestDist[col] = cellDist;
                        negBestRow[col] = i;
                    }
                    cellDist = (float)((double)clearanceGrid->intensity[6 - i][col] / (double)255.0f * clearanceGrid->maxScanDistance);
                    if ( cellDist > clearanceGrid->threshold && posFirstClearRow[col] == -1 )
                    {
                        posFirstClearRow[col] = 6 - i;
                        posFirstClearDist[col] = cellDist;
                    }
                    if ( cellDist > posBestDist[col] )
                    {
                        posBestDist[col] = cellDist;
                        posBestRow[col] = 6 - i;
                    }
                }
            }
            /* no clear row in columns 1 and 0 on either side (column 2 is not tested here) */
            if ( negFirstClearRow[1] == -1
              && posFirstClearRow[1] == -1
              && negFirstClearRow[0] == -1
              && posFirstClearRow[0] == -1 )
            {
                bestDist = -1.0f;
                /* first candidate: strict > -1.0f, no rand */
                if ( negBestDist[1] > -1.0f )
                {
                    bestRow = negBestRow[1];
                    bestDist = negBestDist[1];
                    pitchSign = 0;
                }
                /* 0x40A791 greater / 0x40A79E equal-or-NaN -> rand at 0x40A7A0 */
                if ( posBestDist[1] > bestDist
                  || (AI_X87_EQ_OR_UNORD(posBestDist[1], bestDist) && (rand() & 1) != 0) )
                {
                    bestRow = posBestRow[1];
                    bestDist = posBestDist[1];
                    pitchSign = 0;
                }
                /* 0x40A7CD / 0x40A7DA -> rand at 0x40A7DC */
                if ( negBestDist[0] > bestDist
                  || (AI_X87_EQ_OR_UNORD(negBestDist[0], bestDist) && (rand() & 1) != 0) )
                {
                    bestRow = negBestRow[0];
                    bestDist = negBestDist[0];
                    pitchSign = 1;
                }
                /* 0x40A809 / 0x40A816 -> rand at 0x40A818 */
                if ( posBestDist[0] > bestDist
                  || (AI_X87_EQ_OR_UNORD(posBestDist[0], bestDist) && (rand() & 1) != 0) )
                {
                    bestRow = posBestRow[0];
                    bestDist = posBestDist[0];
                    pitchSign = 1;
                }
                /* 0x40A840: best < threshold (test ah,1) -- NaN continues */
                if ( AI_X87_LT_OR_UNORD(bestDist, clearanceGrid->threshold) )
                {
                    /* strict >, no rand */
                    if ( negFirstClearRow[2] != -1 && negFirstClearDist[2] > bestDist )
                    {
                        bestRow = negFirstClearRow[2];
                        bestDist = negFirstClearDist[2];
                        pitchSign = -1;
                    }
                    /* 0x40A88E / 0x40A89B -> rand at 0x40A89D (only when posFirstClearRow[2] != -1) */
                    if ( posFirstClearRow[2] != -1
                      && (posFirstClearDist[2] > bestDist
                       || (AI_X87_EQ_OR_UNORD(posFirstClearDist[2], bestDist) && (rand() & 1) != 0)) )
                    {
                        bestRow = posFirstClearRow[2];
                        bestDist = posFirstClearDist[2];
                        pitchSign = -1;
                    }
                    /* 0x40A8C5: best < threshold (test ah,1) -- NaN continues */
                    if ( AI_X87_LT_OR_UNORD(bestDist, clearanceGrid->threshold) )
                    {
                        /* 0x40A8DA / 0x40A8E7 -> rand at 0x40A8E9 */
                        if ( negBestDist[2] > bestDist
                          || (AI_X87_EQ_OR_UNORD(negBestDist[2], bestDist) && (rand() & 1) != 0) )
                        {
                            bestRow = negBestRow[2];
                            bestDist = negBestDist[2];
                            pitchSign = -1;
                        }
                        /* 0x40A916 / 0x40A923 -> rand at 0x40A925 */
                        if ( posBestDist[2] > bestDist
                          || (AI_X87_EQ_OR_UNORD(posBestDist[2], bestDist) && (rand() & 1) != 0) )
                        {
                            bestRow = posBestRow[2];
                            bestDist = posBestDist[2];
                            pitchSign = -1;
                        }
                    }
                }
            }
            else
            {
                bestDist = -1.0f;
                /* first candidate: strict > -1.0f, no rand */
                if ( negFirstClearRow[1] != -1 && negFirstClearDist[1] > bestDist )
                {
                    bestRow = negFirstClearRow[1];
                    bestDist = negFirstClearDist[1];
                    pitchSign = 0;
                }
                /* 0x40A699 greater (test ah,41h jz) / 0x40A6A6 equal-or-NaN (test ah,40h) -> rand at 0x40A6A8 */
                if ( posFirstClearRow[1] != -1
                  && (posFirstClearDist[1] > bestDist
                   || (AI_X87_EQ_OR_UNORD(posFirstClearDist[1], bestDist) && (rand() & 1) != 0)) )
                {
                    bestRow = posFirstClearRow[1];
                    bestDist = posFirstClearDist[1];
                    pitchSign = 0;
                }
                /* 0x40A6DE / 0x40A6EE -> rand at 0x40A6F0 */
                if ( negFirstClearRow[0] != -1
                  && (negFirstClearDist[0] > bestDist
                   || (AI_X87_EQ_OR_UNORD(negFirstClearDist[0], bestDist) && (rand() & 1) != 0)) )
                {
                    bestRow = negFirstClearRow[0];
                    bestDist = negFirstClearDist[0];
                    pitchSign = 1;
                }
                /* 0x40A726 / 0x40A733 -> rand at 0x40A735 */
                if ( posFirstClearRow[0] != -1
                  && (posFirstClearDist[0] > bestDist
                   || (AI_X87_EQ_OR_UNORD(posFirstClearDist[0], bestDist) && (rand() & 1) != 0)) )
                {
                    bestRow = posFirstClearRow[0];
                    bestDist = posFirstClearDist[0];
                    pitchSign = 1;
                }
            }
            yawDeg = (float)((double)clearanceGrid->coneFullAngleDeg / (double)3.0f * (double)(bestRow - 3));
            pitch80 = (double)pitchSign * clearanceGrid->coneVerticalSweepDeg;
            pitchDeg = (float)pitch80;
            /* 0x40A976: unrounded pitch == 0 (test ah,40h) -- NaN counts as 0 */
            if ( AI_X87_EQ_OR_UNORD(pitch80, 0.0) )
            {
                /* 0x40A986: yaw == 0 (test ah,40h) -- NaN -> 8 */
                if ( AI_X87_EQ_OR_UNORD(yawDeg, 0.0f) )
                    dirCode = 8;
                /* 0x40A99F: yaw < 0 (test ah,1) -- NaN counts as < */
                else if ( AI_X87_LT_OR_UNORD(yawDeg, 0.0f) )
                    dirCode = 6;
                else
                    dirCode = 2;
            }
            /* 0x40A9C4: pitch <= 0 (test ah,41h) -- NaN counts as <= */
            else if ( AI_X87_LE_OR_UNORD(pitchDeg, 0.0f) )
            {
                /* 0x40A9D4: yaw == 0 -- NaN -> 4 */
                if ( AI_X87_EQ_OR_UNORD(yawDeg, 0.0f) )
                    dirCode = 4;
                /* 0x40A9ED: yaw < 0 -- NaN -> 5 */
                else if ( AI_X87_LT_OR_UNORD(yawDeg, 0.0f) )
                    dirCode = 5;
                else
                    dirCode = 3;
            }
            /* 0x40AA0F: yaw == 0 -- NaN -> 0 */
            else if ( AI_X87_EQ_OR_UNORD(yawDeg, 0.0f) )
            {
                dirCode = 0;
            }
            /* 0x40AA28: yaw < 0 -- NaN -> 7 */
            else if ( AI_X87_LT_OR_UNORD(yawDeg, 0.0f) )
            {
                dirCode = 7;
            }
            else
            {
                dirCode = 1;
            }
        }
    }
    *outX = pitchDeg;
    *outY = yawDeg;
    return dirCode;
}

/* ================================================================== */
/*  Contact sweep                                                      */
/* ================================================================== */

char __cdecl aiMovement_SweepShoveFirstCraft_40AA5C(struct aiSys_AiVars *aiVars, float maxDistance, int damageAmount)
{
    uint16_t targetCategory;
    uint16_t craftMsgId;
    uint16_t hitMsgId;
    char hit;
    struct message_shove_payload shove;
    struct damage_event hitEvent;

    hit = 0;
    targetCategory = message_GroupIds_7071A0[14];
    craftMsgId = aiVars->craftMsgId;
    hitMsgId = weapons_FindFirstTargetHit_4C3B73(
                   message_GetPositionById_46E438(craftMsgId),
                   craftMsgId,
                   maxDistance,
                   0xFFFFu,
                   targetCategory,
                   NULL);
    /* `and 0FFFFh; cmp 0FFFFh`: 0xFFFF = no hit */
    if ( hitMsgId != 0xFFFF )
    {
        /* SHOVE first: only senderMsgId written; the receiver may set handled (+2) */
        shove.senderMsgId = aiVars->craftMsgId;
        message_PingTarget_46D80A(hitMsgId, MSG_EVENT_COLLISION_SHOVE, &shove);
        if ( damageAmount )
        {
            hitEvent.projectileMsgId = 0xFFFF;
            hitEvent.senderTargetMsgId = 0xFFFF;
            hitEvent.weaponClass = 7;
            hitEvent.damageAmount = (uint16_t)damageAmount;
            hitEvent.impactOrigin = NULL;
            message_PingTarget_46D80A(hitMsgId, MSG_EVENT_HIT, &hitEvent);
        }
        return 1;
    }
    return hit;
}
