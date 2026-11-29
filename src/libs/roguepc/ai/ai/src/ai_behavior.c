/**
 * @file ai_behavior.c
 * @brief Behaviour-callback timing slots, projectile spawn, weapon power scale,
 *        target-aim turning, and aim jitter.
 *
 * Original: ai.c (D:\Scoundrel\Code\RoguePC\src\ai\ai.c).
 */

#include <intrin.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "internal/ai_internal.h"

void __cdecl ai_InitBehaviorCallbackSlot_402672(
        struct ai_behavior_callback_slot *slot,
        float intervalBase,
        float intervalAfterTrigger,
        float maxCounter,
        float intervalJitterScale,
        ai_behavior_callback_fn callback,
        float scalar,
        float maxRange,
        float initAngle)
{
    slot->intervalBase = intervalBase;
    slot->intervalAfterTrigger = intervalAfterTrigger;
    slot->maxCounter = (int16_t)(int)maxCounter;
    if ( !slot->maxCounter )
        ++slot->maxCounter;
    slot->intervalJitterScale = intervalJitterScale;
    slot->callback = callback;
    slot->cooldownTimer = 0.0f;
    slot->active = 1;
    slot->currentCounter = 0;
    slot->subTimer = 0.0f;
    slot->subCounter = 0;
    slot->powerScale = 1.0f;
    /* flt_5BF2C0 = 100.0f; product kept in x87 precision up to the ftol */
    slot->maxRange_x100 = (int16_t)(int)((double)maxRange * (double)100.0f);
    slot->scalar_x100 = (int16_t)(int)((double)scalar * (double)100.0f);
    /* 0x402726: flt_5BF2DC = 45.0f, test ah,41h: clamp only when initAngle > 45 (NaN kept) */
    if ( initAngle > 45.0f )
        initAngle = 45.0f;
    /* flt_5BF2E0 = 2.8222222f (127/45); ftol low byte -> signed angleEncoded */
    slot->angleEncoded = (int8_t)(int)((double)initAngle * (double)2.8222222f);
    slot->rayClippedByTerrain = 0;
    slot->cachedRayDistance = 0.0f;
}

void __cdecl ai_RegisterBehaviorCallback_402761(
        struct aiSys_AiVars *aiVars,
        float intervalBase,
        float intervalAfterTrigger,
        float maxCounter,
        float intervalJitterScale,
        ai_behavior_callback_fn callback,
        int useSecondarySlot,
        float scalar,
        float maxRange,
        float initAngle)
{
    struct ai_behavior_callback_slot *slot;

    if ( useSecondarySlot )
        slot = &aiVars->behaviorCallbackSecondary356;
    else
        slot = &aiVars->behaviorCallbackPrimary312;
    ai_InitBehaviorCallbackSlot_402672(
        slot,
        intervalBase,
        intervalAfterTrigger,
        maxCounter,
        intervalJitterScale,
        callback,
        scalar,
        maxRange,
        initAngle);
}

void __cdecl ai_TickBehaviorCallback_4027BC(
        struct aiSys_AiVars *aiVars,
        struct ai_behavior_callback_slot *slot,
        float dt,
        int unusedArg)
{
    struct message_object *subSelf;
    double jitterNumerator;
    struct message_object *mainSelf;
    int subCounterArg;
    double baseCooldown;

    (void)unusedArg;

    if ( slot->callback )
    {
        slot->cooldownTimer = slot->cooldownTimer - dt;
        /* 0x4027E4: test ah,41h, go on when cooldown <= 0 or unordered;
         * 0x4027F7: otherwise go on only when subTimer > 0 (ordered). */
        if ( AI_X87_LE_OR_UNORD(slot->cooldownTimer, 0.0f) || slot->subTimer > 0.0f )
        {
            /* 0x40280E: subTimer <= 0 or unordered -> main fire */
            if ( AI_X87_LE_OR_UNORD(slot->subTimer, 0.0f) )
            {
                if ( slot->active )
                {
                    slot->subTimer = 0.0f;
                    slot->subCounter = 0;
                    mainSelf = message_GetById_46E422(aiVars->craftMsgId);
                    if ( slot->callback(mainSelf, 0) )
                        slot->callback = 0;
                    if ( ++slot->currentCounter >= slot->maxCounter )
                    {
                        /* 0x402912: test ah,40h, == 0 or unordered wraps the counter */
                        if ( !AI_X87_EQ_OR_UNORD(slot->intervalAfterTrigger, 0.0f) )
                        {
                            slot->active = 0;
                            slot->cooldownTimer = slot->intervalAfterTrigger;
                            return;
                        }
                        slot->currentCounter = 0;
                    }
                    /* fild maxCounter; quotient rounded to float at the store */
                    slot->cooldownTimer = (float)((double)slot->intervalBase / (double)slot->maxCounter);
                    /* 0x40295F: == 0 or unordered -> no jitter */
                    if ( !AI_X87_EQ_OR_UNORD(slot->intervalJitterScale, 0.0f) )
                    {
                        baseCooldown = slot->cooldownTimer;
                        /* flt_5BF2E4 = 64.0f */
                        jitterNumerator = (double)(rand() & 0x7F) - (double)64.0f;
                        slot->cooldownTimer = (float)(fabs(jitterNumerator / ((double)64.0f / (double)slot->intervalJitterScale))
                                                      + baseCooldown);
                    }
                }
                else
                {
                    slot->cooldownTimer = 0.0f;
                    slot->active = 1;
                    slot->currentCounter = 0;
                    slot->subTimer = 0.0f;
                    slot->subCounter = 0;
                }
            }
            else
            {
                slot->subTimer = slot->subTimer - dt;
                /* 0x402830: subTimer <= 0 or unordered -> sub-fire when active */
                if ( AI_X87_LE_OR_UNORD(slot->subTimer, 0.0f) && slot->active )
                {
                    slot->subTimer = 0.0f;
                    subCounterArg = ++slot->subCounter;
                    subSelf = message_GetById_46E422(aiVars->craftMsgId);
                    if ( slot->callback(subSelf, subCounterArg) )
                        slot->callback = 0;
                }
            }
        }
    }
}

void __cdecl ai_TickBehaviorCallbackByIdx_4029DF(
        struct aiSys_AiVars *aiVars,
        float dt,
        int unusedArg,
        int useSecondarySlot)
{
    struct ai_behavior_callback_slot *slot;

    if ( useSecondarySlot )
        slot = &aiVars->behaviorCallbackSecondary356;
    else
        slot = &aiVars->behaviorCallbackPrimary312;
    ai_TickBehaviorCallback_4027BC(aiVars, slot, dt, unusedArg);
}

uint16_t __cdecl ai_FireProjectile_402A26(
        struct aiSys_AiVars *aiVars,
        enum weapons_ProjectileType weaponType,
        math_pose *xformPtr,
        math_vec3 *modelScaleVec,
        uint8_t emitTileLight,
        float velocityScalar,
        float clippedRange)
{
    float powerScale;
    uint8_t mode;
    /* Only command, value and mode are written (as in the original). */
    struct weapons_ProjectileCommand cmd;
    uint16_t projectileMsgId;

    powerScale = (float)ai_GetWeaponPowerScale_402B28(aiVars);
    projectileMsgId = weapons_SpawnProjectile_4C3D33(
                          weaponType,
                          aiVars->craftMsgId,
                          xformPtr,
                          modelScaleVec,
                          emitTileLight,
                          velocityScalar,
                          powerScale);
    /* 0x402A6C: test ah,1: clippedRange < 0 or unordered -> no command */
    if ( clippedRange >= 0.0f )
    {
        cmd.value = clippedRange;
        /* 0x402A82: == 0 -> mode 2 */
        if ( clippedRange == 0.0f )
            mode = 2;
        else
            mode = 1;
        cmd.mode = mode;
        cmd.command = 2;
        message_PingTarget_46D80A(projectileMsgId, MSG_EVENT_PROJECTILE_COMMAND, &cmd);
    }
    return projectileMsgId;
}

void __cdecl ai_SetCallbackSubTimer_402AC6(struct ai_behavior_callback_slot *slot, float subTimerSec)
{
    if ( slot->callback )
    {
        if ( slot->active )
            slot->subTimer = subTimerSec;
    }
}

void __cdecl ai_SetCallbackSubTimerByIdx_402AE9(struct aiSys_AiVars *aiVars, float subTimerSec, int useSecondarySlot)
{
    struct ai_behavior_callback_slot *slot;

    if ( useSecondarySlot )
        slot = &aiVars->behaviorCallbackSecondary356;
    else
        slot = &aiVars->behaviorCallbackPrimary312;
    ai_SetCallbackSubTimer_402AC6(slot, subTimerSec);
}

double __cdecl ai_GetWeaponPowerScale_402B28(struct aiSys_AiVars *aiVars)
{
    return aiVars->behaviorCallbackPrimary312.powerScale;
}

void __cdecl ai_SetWeaponPowerScale_402B36(struct aiSys_AiVars *aiVars, float powerScale)
{
    aiVars->behaviorCallbackPrimary312.powerScale = powerScale;
}

void __cdecl ai_TurnAxesTowardTarget_402B49(
        struct aiSys_AiVars *aiVars,
        math_pose *pose,
        float projectileSpeed,
        float maxTurnDegrees)
{
    double angleDeg;
    math_quat q;
    math_pose targetPose;
    math_pose *targetPosePtr;
    math_vec3 leadPointOrAxis;
    float turnDeg;

    targetPosePtr = ai_GetTargetGroupPosition_402549(aiVars, &targetPose);
    ai_ComputeLeadAimPoint_4037D7(&pose->position, targetPosePtr, projectileSpeed, &leadPointOrAxis);
    targetPose.position = leadPointOrAxis;
    angleDeg = ai_AngleAxisToTarget_40141C(pose, &targetPose.position, &leadPointOrAxis);
    /* fst: turnDeg rounded to float; fabs receives the unrounded value */
    turnDeg = (float)angleDeg;
    /* 0x402BB1: dbl_5BF2E8 = (double)0.1f, test ah,41h: fabs <= 0.1 or unordered -> no turn */
    if ( fabs(angleDeg) > (double)0.1f )
    {
        /* 0x402BC1: turnDeg > max -> +max; else -max > turnDeg -> -max */
        if ( turnDeg > maxTurnDegrees )
        {
            turnDeg = maxTurnDegrees;
        }
        else if ( -maxTurnDegrees > turnDeg )
        {
            turnDeg = -maxTurnDegrees;
        }
        math_QuatFromAxisAngle_568C50(&q, &leadPointOrAxis, turnDeg);
        math_QuatRotateVector_568D90(&q, &pose->axisX, &pose->axisX);
        math_QuatRotateVector_568D90(&q, &pose->axisY, &pose->axisY);
    }
}

void __cdecl ai_ApplyAimJitter_402C27(struct aiSys_AiVars *aiVars, math_pose *pose, uint8_t useExistingJitter)
{
    math_quat yawQuat;
    math_quat pitchQuat;
    math_vec3 pitchAxis;
    float maxJitterDeg;
    math_quat jitterQuat;

    if ( aiVars->behaviorCallbackPrimary312.angleEncoded )
    {
        math_Vec3Cross_568B20(&pitchAxis, &pose->axisY, &pose->axisX);
        if ( !useExistingJitter )
        {
            /* flt_5BF2F0 = 0.35433072f; rand order: pitch first, then yaw */
            maxJitterDeg = (float)((double)aiVars->behaviorCallbackPrimary312.angleEncoded * (double)0.35433072f);
            ai_AimJitterPitch_645A14 = (float)(((double)(rand() & 0x7F) - (double)64.0f) / ((double)64.0f / (double)maxJitterDeg));
            ai_AimJitterYaw_645A10 = (float)(((double)(rand() & 0x7F) - (double)64.0f) / ((double)64.0f / (double)maxJitterDeg));
        }
        math_QuatFromUnitAxisAngle_568CE0(&pitchQuat, &pitchAxis, ai_AimJitterPitch_645A14);
        math_QuatFromUnitAxisAngle_568CE0(&yawQuat, &pose->axisY, ai_AimJitterYaw_645A10);
        math_QuatMultiply_568D10(&yawQuat, &pitchQuat, &jitterQuat);
        math_QuatRotateVector_568D90(&jitterQuat, &pose->axisX, &pose->axisX);
        math_QuatRotateVector_568D90(&jitterQuat, &pose->axisY, &pose->axisY);
    }
}
