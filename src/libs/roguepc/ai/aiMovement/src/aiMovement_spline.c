/**
 * @file aiMovement_spline.c
 * @brief Spline-follow entry points of the AI movement layer: put an AI craft
 *        into movement state 1 (spline follow) on a level spline definition.
 *
 * The spline-follow fields are those of the per-mode view aiVars->moveView
 * (aiSys_MoveSplineView).
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\ai\ai_movement.c.
 */

#include "internal/aiMovement_internal.h"

char __cdecl aiMovement_BeginSplineFollow_403C70(
        aiSys_AiVars *aiVars,
        aiSys_SplineDef *splineDef,
        float speed,
        float startProgress,
        float followParamA,
        float followParamB,
        float bankGain)
{
    return aiMovement_BeginSplineFollowImpl_403C9B(
               aiVars,
               splineDef,
               speed,
               startProgress,
               followParamA,
               followParamB,
               bankGain,
               1);
}

char __cdecl aiMovement_BeginSplineFollowImpl_403C9B(
        aiSys_AiVars *aiVars,
        aiSys_SplineDef *splineDef,
        float speed,
        float startProgress,
        float followParamA,
        float followParamB,
        float bankGain,
        char clearAux)
{
    math_pose *craftPose;

    aiVars->movementState = AIMOVE_SPLINE_FOLLOW;
    aiVars->moveView.splineDef = splineDef;
    aiVars->moveView.nextSplineDef = 0;
    aiVars->moveView.splineCursor.spline.field_0 = splineDef->nodeCount;
    aiVars->moveView.splineCursor.spline.controlPoints = splineDef->controlPoints;
    aiVars->moveView.splineCursor.spline.knots = &splineDef->controlPoints[3 * splineDef->nodeCount];
    aiVars->moveView.splineCursor.eulerAngles.z = 0.0f;
    aiVars->moveView.splineCursor.eulerAngles.y = 0.0f;
    aiVars->moveView.splineCursor.eulerAngles.x = 0.0f;
    aiVars->moveView.eventCounter = 0;
    aiVars->moveView.splineCursor.terrainUpAxis.z = 0.0f;
    aiVars->moveView.splineCursor.terrainUpAxis.x = 0.0f;
    aiVars->moveView.splineCursor.terrainUpAxis.y = 1.0f;
    aiVars->moveView.speed = speed;
    aiVars->moveView.targetSpeed = speed;
    aiVars->moveView.progressRate = speed / splineDef->speedReference;  /* no zero check */
    aiVars->moveView.pathSwitchDelay = 0.0f;
    aiVars->moveView.pathSwitchFlagIdx = 0;
    aiVars->moveView.pathSwitchCounterIdx = 0;
    aiVars->moveView.progress = startProgress * aiVars->moveView.progressRate;
    /* 0x403D9D: fcomp 1.0f, test ah,41h: reset only when ordered > 1; NaN kept */
    if ( aiVars->moveView.progress > 1.0f )
        aiVars->moveView.progress = 0.0f;
    if ( splineDef->attachmentCount )
        aiVars->moveView.nextAttachmentDist = splineDef->attachments->distance;
    else
        aiVars->moveView.nextAttachmentDist = 10.0f;
    aiVars->moveView.attachmentIdx = 0;
    aiVars->moveView.bankGain = bankGain;
    aiVars->moveView.groundClearance = 0.0f;
    craftPose = message_GetPositionById_46E438(aiVars->craftMsgId);
    /* writes the spline point into the craft pose position (moves the craft) */
    mathUtility_ComputeSplineOrientationNoBank_43D5F5(
        &aiVars->moveView.splineCursor.spline,
        &splineDef->origin,
        &craftPose->position,
        &aiVars->moveView.splineCursor.eulerAngles,
        aiVars->moveView.progress);
    if ( clearAux )
    {
        aiVars->moveView.swayAmplitudeTarget = 0.0f;
        aiVars->moveView.swayAmplitudeOverride = 0.0f;
        aiVars->moveView.swayAmplitude = 0.0f;
        aiVars->moveView.swayAmplitudeRate = 0.0f;
        aiVars->moveView.moveScratch.swayRampTime = 2.0f;
        aiVars->moveView.moveScratch.swayAPhaseStep = 0.050000001f;   /* 0x3D4CCCCD */
        aiVars->moveView.moveScratch.swayBPhaseStep = 0.022f;         /* 0x3CB43958 */
        aiVars->moveView.moveScratch.swayAValue = 0.5f;
        aiVars->moveView.moveScratch.swayATarget = 0.5f;
        aiVars->moveView.moveScratch.swayATimer = 0.0f;
        aiVars->moveView.moveScratch.swayBHeadingDeg = 0.0f;
        aiVars->moveView.moveScratch.swayBTarget = 0.0f;
        aiVars->moveView.moveScratch.swayBTimer = 0.0f;
        aiVars->moveView.moveScratch.swayADelta = 0.0f;
        aiVars->moveView.moveScratch.swayBDelta = 0.0f;
        math_QuatFromAxisIndex_568BB0(&aiVars->moveView.leanQuat, 2u, 0.0f);
        aiVars->moveView.moveScratch.prevMoveX = 0.0f;
        aiVars->moveView.moveScratch.prevMoveY = 0.0f;
        aiVars->moveView.moveScratch.prevMoveZ = 0.0f;
        aiVars->moveView.leanLimitDeg = 360.0f;
        aiVars->moveView.moveScratch.swayBankAtten = 0.0f;
        aiVars->moveView.followParamA = followParamA;
        aiVars->moveView.followParamB = followParamB;
        aiVars->moveView.refPosition = craftPose->position;
        aiVars->moveView.strafeDistance = 0.0f;
    }
    aiVars->moveView.rollRate = 0.0f;
    aiVars->moveView.rollPhase = 0.0f;
    return 1;
}

char __cdecl aiMovement_BeginSplineFollowKeepAux_403F93(
        aiSys_AiVars *aiVars,
        aiSys_SplineDef *splineDef,
        float speed,
        float startProgress,
        float followParamA,
        float followParamB,
        float bankGain)
{
    return aiMovement_BeginSplineFollowImpl_403C9B(
               aiVars,
               splineDef,
               speed,
               startProgress,
               followParamA,
               followParamB,
               bankGain,
               0);
}
