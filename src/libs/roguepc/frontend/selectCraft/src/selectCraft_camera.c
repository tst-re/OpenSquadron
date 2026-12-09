/**
 * @file selectCraft_camera.c
 * @brief Hangar-camera transition begin/advance (smoothstep dolly
 *        between cursor positions).
 *
 * Faithful port of the original selectCraft module.
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <string.h>
#include "internal/selectCraft_internal.h"

/** @brief Begin a hangar-camera transition: capture current camera position + look-target as lerp start
 *  endpoints, reset timers. */
void __cdecl selectCraft_BeginCameraTransition_4470B1(math_vec3 *startCameraPos, math_vec3 *startCameraTarget)
{
    selectCraft_cameraLerpTargetT_6484B4 = 0.0f;
    selectCraft_cameraLerpPosT_648154 = 0.0f;
    /* integer-mov copy in the original: keep the exact bit patterns */
    memcpy(&selectCraft_cameraLerpSrcPos_6481E0, startCameraPos, sizeof(math_vec3));
    memcpy(&selectCraft_cameraLerpSrcTarget_6482D8, startCameraTarget, sizeof(math_vec3));
}

/** @brief Advance a hangar-camera transition by one frame: smoothstep- interpolate the camera position
 *  + look-target from cached starts toward the supplied ends. */
bool __cdecl selectCraft_AdvanceCameraTransition_447102(
        math_vec3 *endCameraPos,
        math_vec3 *endCameraTarget,
        float tickDeltaTime)
{
    double v3;
    double v4;
    float a4;
    float a4a;

    if ( !(selectCraft_cameraLerpPosT_648154 >= 1.0f) )
    {
        v3 = tickDeltaTime / 7.5 + selectCraft_cameraLerpPosT_648154;
        selectCraft_cameraLerpPosT_648154 = (float)v3;
        if ( v3 > 1.0 )
            selectCraft_cameraLerpPosT_648154 = 1.0f;
    }
    if ( !(selectCraft_cameraLerpTargetT_6484B4 >= 1.0f) )
    {
        v4 = tickDeltaTime / 5.0 + selectCraft_cameraLerpTargetT_6484B4;
        selectCraft_cameraLerpTargetT_6484B4 = (float)v4;
        if ( v4 >= 1.0 )
            selectCraft_cameraLerpTargetT_6484B4 = 1.0f;
    }
    a4 = math_SmoothStep_43D9C4(selectCraft_cameraLerpPosT_648154);
    mathUtility_Vec3Lerp_43E04E(
        &selectCraft_cameraLerpCurPos_6484B8,
        &selectCraft_cameraLerpSrcPos_6481E0,
        endCameraPos,
        a4);
    a4a = math_SmoothStep_43D9C4(selectCraft_cameraLerpTargetT_6484B4);
    mathUtility_Vec3Lerp_43E04E(
        &selectCraft_cameraLerpCurTarget_6486A0,
        &selectCraft_cameraLerpSrcTarget_6482D8,
        endCameraTarget,
        a4a);
    return selectCraft_cameraLerpTargetT_6484B4 >= 1.0f && selectCraft_cameraLerpPosT_648154 >= 1.0f;
}
