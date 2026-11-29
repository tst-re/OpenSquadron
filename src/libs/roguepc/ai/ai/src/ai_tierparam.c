/**
 * @file ai_tierparam.c
 * @brief Hit points per difficulty and the cone / angle / frustum geometry
 *        of the AI helper layer.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\ai\ai.c.
 */

#include "internal/ai_internal.h"

int __cdecl ai_LoadOrCacheTierParam_401000(
        struct aiSys_AiVars *aiVars,
        unsigned int *paramArray,
        struct l3d_object_def_header *def)
{
    if ( aiVars->forcedOverrideFlag423 )
    {
        aiVars->hitPointsRef = (unsigned int *)(uintptr_t)paramArray[game_DifficultyIndex_705508];
        aiVars->maxHitPoints = (int)paramArray[game_DifficultyIndex_705508];
    }
    else
    {
        aiVars->hitPointsRef = paramArray;
        if ( def->objCfg.maxHitPoints == 0x80000000u )
            def->objCfg.maxHitPoints = paramArray[game_DifficultyIndex_705508];
        aiVars->maxHitPoints = (int)def->objCfg.maxHitPoints;
    }
    return (int)paramArray[game_DifficultyIndex_705508];
}

int __cdecl ai_GetTierParam_40108C(struct aiSys_AiVars *aiVars)
{
    if ( aiVars->forcedOverrideFlag423 )
        return (int)(uintptr_t)aiVars->hitPointsRef;
    else
        return (int)aiVars->hitPointsRef[game_DifficultyIndex_705508];
}

int __cdecl ai_SubtractTierParam_4010BD(struct aiSys_AiVars *aiVars, int delta)
{
    if ( aiVars->forcedOverrideFlag423 )
    {
        /* 0x4010D2..0x4010E7: 32-bit sub on the field used as an int. */
        aiVars->hitPointsRef = (unsigned int *)(uintptr_t)((int)(uintptr_t)aiVars->hitPointsRef - delta);
        return (int)(uintptr_t)aiVars->hitPointsRef;
    }
    else
    {
        aiVars->hitPointsRef[game_DifficultyIndex_705508] -= (unsigned int)delta;
        return (int)aiVars->hitPointsRef[game_DifficultyIndex_705508];
    }
}

int __cdecl ai_GetTierParamConsumed_40112A(struct aiSys_AiVars *aiVars)
{
    if ( aiVars->forcedOverrideFlag423 )
        return aiVars->maxHitPoints - (int)(uintptr_t)aiVars->hitPointsRef;
    else
        return aiVars->maxHitPoints - (int)aiVars->hitPointsRef[game_DifficultyIndex_705508];
}

double __cdecl ai_GetTierParamPercent_401171(struct aiSys_AiVars *aiVars)
{
    /* fild / fidiv signed int32, fmul flt_5BF2C0 (100.0f) */
    if ( aiVars->forcedOverrideFlag423 )
        return (double)(int)(uintptr_t)aiVars->hitPointsRef / (double)aiVars->maxHitPoints * (double)100.0f;
    else
        return (double)(int)aiVars->hitPointsRef[game_DifficultyIndex_705508] / (double)aiVars->maxHitPoints * (double)100.0f;
}

uint8_t __cdecl ai_PointInCone_4011BF(math_pose *origin, float maxRange, float minDot, math_vec3 *target)
{
    double distSqXZ;
    float axisLen;
    float dotAxisDelta;
    float cosAngle;
    float distSqXZf;
    math_vec3 delta;

    delta.x = target->x - origin->position.x;
    delta.y = target->y - origin->position.y;
    delta.z = target->z - origin->position.z;
    distSqXZ = (double)delta.x * (double)delta.x + (double)delta.z * (double)delta.z;
    distSqXZf = (float)distSqXZ;
    /* 0x401207: fcompp maxRange^2 vs the unrounded sum, test ah,1: reject when
     * maxRange^2 < distSqXZ or unordered. */
    if ( AI_X87_LT_OR_UNORD((double)maxRange * (double)maxRange, distSqXZ) )
        return 0;
    dotAxisDelta = (float)math_Vec3Dot_568B00(&origin->axisX, &delta);
    axisLen = (float)math_Vec3Length_568A50(&origin->axisX);
    cosAngle = (float)((double)dotAxisDelta / (math_Vec3Length_568A50(&delta) * (double)axisLen));
    /* 0x401247: near field when distSqXZf < 1.0f or unordered; 0x401257: then
     * true only when cosAngle >= 0.0f (ordered). */
    if ( AI_X87_LT_OR_UNORD(distSqXZf, 1.0f) && cosAngle >= 0.0f )
        return 1;
    /* 0x40126B: cosAngle >= minDot (ordered; NaN gives 0). */
    return cosAngle >= minDot;
}

char __cdecl ai_PointInConeWithDist_40127F(
        math_pose *origin,
        float maxRange,
        float minDot,
        math_vec3 *target,
        float *outDist)
{
    double distSqXZ;
    double cosAngle;
    float axisLen;
    float dotAxisDelta;
    math_vec3 delta;

    delta.x = target->x - origin->position.x;
    delta.y = target->y - origin->position.y;
    delta.z = target->z - origin->position.z;
    distSqXZ = (double)delta.x * (double)delta.x + (double)delta.z * (double)delta.z;
    /* 0x4012C4: reject when maxRange^2 < distSqXZ or unordered. */
    if ( AI_X87_LT_OR_UNORD((double)maxRange * (double)maxRange, distSqXZ) )
        return 0;
    dotAxisDelta = (float)math_Vec3Dot_568B00(&origin->axisX, &delta);
    axisLen = (float)math_Vec3Length_568A50(&origin->axisX);
    cosAngle = (double)((double)dotAxisDelta / (math_Vec3Length_568A50(&delta) * (double)axisLen));
    /* 0x401301: fcomp minDot on the unrounded quotient, test ah,1: return 0
     * when cos < minDot or unordered. */
    if ( !(cosAngle >= (double)minDot) )
        return 0;
    *outDist = (float)math_Vec3Length_568A50(&delta);
    return 1;
}

char __cdecl ai_PointInConeGetAxis_401322(
        math_pose *origin,
        float maxRange,
        float minDot,
        math_vec3 *target,
        int unusedArg5,
        math_vec3 *outAxis)
{
    double distSqXZ;
    double cosAngle;
    double rotAxisLen;
    float axisLen;
    float dotAxisDir;
    float cosAngleF;
    math_vec3 dir;
    math_vec3 rotAxis;

    (void)unusedArg5;

    dir.x = target->x - origin->position.x;
    dir.y = target->y - origin->position.y;
    dir.z = target->z - origin->position.z;
    distSqXZ = (double)dir.x * (double)dir.x + (double)dir.z * (double)dir.z;
    /* 0x401367: reject when maxRange^2 < distSqXZ or unordered. */
    if ( AI_X87_LT_OR_UNORD((double)maxRange * (double)maxRange, distSqXZ) )
        return 0;
    math_Vec3Normalize_568A80(&dir);
    dotAxisDir = (float)math_Vec3Dot_568B00(&origin->axisX, &dir);
    axisLen = (float)math_Vec3Length_568A50(&origin->axisX);
    cosAngle = (double)((double)dotAxisDir / (math_Vec3Length_568A50(&dir) * (double)axisLen));
    /* 0x4013B1: return 0 when cos < minDot or unordered. */
    if ( AI_X87_LT_OR_UNORD(cosAngle, (double)minDot) )
        return 0;
    cosAngleF = (float)cosAngle;
    /* acos(cos) * flt_5BF2CC is stored to a local that is never read. */
    math_Acos_568110(cosAngleF);
    math_Vec3Cross_568B20(&rotAxis, &origin->axisX, &dir);
    rotAxisLen = (double)math_Vec3Length_568A50(&rotAxis);
    /* 0x4013EB: test ah,40h, skip the normalise when the length == 0.0f or unordered. */
    if ( !AI_X87_EQ_OR_UNORD(rotAxisLen, 0.0) )
        math_Vec3Normalize_568A80(&rotAxis);
    *outAxis = rotAxis;
    return 1;
}

double __cdecl ai_AngleAxisToTarget_40141C(math_pose *origin, math_vec3 *target, math_vec3 *outAxis)
{
    double rotAxisLen;
    float axisLen;
    float dotAxisDelta;
    float cosAngle;
    float angleDeg;
    math_vec3 delta;
    math_vec3 rotAxis;

    delta.x = target->x - origin->position.x;
    delta.y = target->y - origin->position.y;
    delta.z = target->z - origin->position.z;
    dotAxisDelta = (float)math_Vec3Dot_568B00(&origin->axisX, &delta);
    axisLen = (float)math_Vec3Length_568A50(&origin->axisX);
    cosAngle = (float)((double)dotAxisDelta / (math_Vec3Length_568A50(&delta) * (double)axisLen));
    /* flt_5BF2CC = 57.29578f (0x42652EE1), product stored as float */
    angleDeg = (float)(math_Acos_568110(cosAngle) * (double)57.29578f);
    math_Vec3Cross_568B20(&rotAxis, &origin->axisX, &delta);
    rotAxisLen = (double)math_Vec3Length_568A50(&rotAxis);
    /* 0x4014A9: test ah,40h, skip the normalise when the length == 0.0f or unordered. */
    if ( !AI_X87_EQ_OR_UNORD(rotAxisLen, 0.0) )
        math_Vec3Normalize_568A80(&rotAxis);
    *outAxis = rotAxis;
    return angleDeg;
}

double __cdecl ai_AngleAxisDistToTarget_4014DB(
        math_pose *origin,
        math_vec3 *target,
        math_vec3 *outAxis,
        float *outDist)
{
    double rotAxisLen;
    float axisLen;
    float dotAxisDelta;
    float cosAngle;
    float angleDeg;
    math_vec3 delta;
    math_vec3 rotAxis;

    delta.x = target->x - origin->position.x;
    delta.y = target->y - origin->position.y;
    delta.z = target->z - origin->position.z;
    *outDist = (float)math_Vec3Length_568A50(&delta);
    dotAxisDelta = (float)math_Vec3Dot_568B00(&origin->axisX, &delta);
    axisLen = (float)math_Vec3Length_568A50(&origin->axisX);
    cosAngle = (float)((double)dotAxisDelta / (math_Vec3Length_568A50(&delta) * (double)axisLen));
    angleDeg = (float)(math_Acos_568110(cosAngle) * (double)57.29578f);
    math_Vec3Cross_568B20(&rotAxis, &origin->axisX, &delta);
    rotAxisLen = (double)math_Vec3Length_568A50(&rotAxis);
    /* 0x401575: test ah,40h, skip the normalise when the length == 0.0f or unordered. */
    if ( !AI_X87_EQ_OR_UNORD(rotAxisLen, 0.0) )
        math_Vec3Normalize_568A80(&rotAxis);
    *outAxis = rotAxis;
    return angleDeg;
}

char __cdecl ai_PointInActiveFrustum_4015A7(math_vec3 *point, float radius)
{
    int viewportIdx;
    float outDepth;

    for ( viewportIdx = 0; viewportIdx < 1; ++viewportIdx )
    {
        if ( viewport_States_705000[viewportIdx].activeFlag
          && view_IsVisibleInFrustum_569100((struct hal_scene_view *)&viewport_States_705000[viewportIdx].viewCamera, 0, point, radius, &outDepth) )
        {
            return 1;
        }
    }
    return 0;
}
