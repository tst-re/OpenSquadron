/**
 * @file camera_input.c
 * @brief Per-frame rotation update of a camera (look-at, roll alignment,
 *        hand-off rotation blend), free look, look-around input and the
 *        player camera selection.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include "internal/camera_internal.h"

void __cdecl camera_StepWithInput_45F109(viewport_state *viewport, camera_state *cam, float dt)
{
    double         ratio;
    double         angle;
    float          dotFwd;
    float          dotUp;
    float          dotRoll;
    float          negAngle;
    math_vec3      targetHpr;
    math_quat      orbitQuat;
    math_quat      pitchQuat;
    math_matrix4x3 rotation;
    float          blendT;
    math_vec3      axis;
    math_vec3      targetPos;
    float          savedRoll;
    math_vec3      src;
    math_vec3      dst;
    math_vec3      hprA;
    float          degrees;
    math_vec3      hprB;
    math_matrix4x3 targetFrame;
    math_quat      quat;

    if ( !camera_FreezeAll_7051F5 )
    {
        if ( !viewport || !cam )
            _assert(MV_NEQ_NULL_AND_CAM_NEQ_NULL_5F7BE8, CAMERA_C_5F7BBC, 1541);
        savedRoll = cam->hpr.z;  /* dead store */
        (void)savedRoll;
        /* 0x45F168: ratio compared unrounded with 1.0 (dbl_5C0218); NaN not clamped. */
        ratio = (double)cam->transProgress / (double)cam->transDuration;
        blendT = (float)ratio;
        if ( ratio > 1.0 )
            blendT = 1.0f;
        if ( (cam->flagWord & CAM_FLAG_CYCLE_TIMER) != 0 )
        {
            cam->cycleTimer = cam->cycleTimer - dt;
            /* 0x45F1B0: <= 0 or NaN (test ah,41h) fires. */
            if ( CAM_X87_LE_OR_UNORD(cam->cycleTimer, 0.0f) )
            {
                if ( camera_SpectacleCamPending_64AEA8 && cam->mode == 3 )
                {
                    camera_SpectacleCamPending_64AEA8 = 0;
                    camera_HandleScriptEvent_4642DB(cam->viewport, NULL);
                }
                else
                {
                    camera_HandleScriptEvent_4642DB(cam->viewport, cam->scriptedActionName);
                }
                cam->cycleTimer = 1000.0f;  /* 0x447A0000 */
            }
        }
        if ( (camera_FreeLookEnableA_7051F6 || camera_FreeLookEnableB_7064A0)
          && camera_PausedExceptBlend_704FED
          && (cam->flagWord & CAM_FLAG_CINE_INPUT) != 0 )
        {
            camera_TickFreeLook_45FD56(cam, dt);
        }
        else
        {
            switch ( cam->type )
            {
                case CAM_FOLLOW:
                    if ( cam->targetMatrix )
                    {
                        memcpy(&targetFrame, cam->targetMatrix, sizeof(targetFrame));
                        src = cam->targetVec;
                        /* 0x45F2xx targetVec zero test: a NaN component counts as zero. */
                        if ( !CAM_X87_EQ_OR_UNORD(src.x, 0.0f) || !CAM_X87_EQ_OR_UNORD(src.y, 0.0f)
                          || !CAM_X87_EQ_OR_UNORD(src.z, 0.0f) )
                        {
                            math_TransformPoint_568950(&targetFrame, &src, &dst);
                            *(math_vec3 *)&targetFrame.m[9] = dst;
                        }
                        math_DecomposeTransform_477ADC(&targetFrame, &targetPos, &targetHpr);
                        if ( (cam->flagWord & CAM_FLAG_BANKED_ORBIT) != 0 )
                        {
                            src = *(math_vec3 *)&cam->matrix.m[9];
                            cam->matrix.m[9] = 0.0f;
                            cam->matrix.m[10] = 0.0f;
                            cam->matrix.m[11] = 0.0f;
                            math_QuatFromAxisIndex_568BB0(&quat, 1u, cam->yawAxisInput);
                            math_QuatFromAxisIndex_568BB0(&pitchQuat, 0, cam->pitchAxisInput);
                            math_QuatMultiply_568D10(&quat, &pitchQuat, &orbitQuat);
                            math_QuatToMatrix_568E40(&orbitQuat, &rotation);
                            math_MultiplyMatrix4x3_5682E0(&targetFrame, &rotation, &cam->matrix);
                            *(math_vec3 *)&cam->matrix.m[9] = src;
                        }
                        else
                        {
                            camera_LookAtToHpr_45DBC6(&cam->matrix, &targetFrame, &cam->hpr, targetHpr.z);
                            math_BuildRotationFromHpr_477D7B(&cam->matrix, cam->hpr.x, cam->hpr.y, cam->hpr.z);
                        }
                    }
                    break;
                case CAM_FOLLOW_TARGET:
                case CAM_FOLLOW_INTERP:
                    if ( !cam->targetMatrix )
                        _assert(CAM_TERAGET_MATRIX_NEQ_NULL_5F7C30, CAMERA_C_5F7C04, 1611);
                    memcpy(&targetFrame, cam->targetMatrix, sizeof(targetFrame));
                    src = cam->targetVec;
                    math_TransformPoint_568950(&targetFrame, &src, &dst);
                    *(math_vec3 *)&targetFrame.m[9] = dst;
                    if ( cam->subtype == 1 )
                    {
                        src.x = cam->matrix.m[2];
                        src.y = cam->matrix.m[5];
                        src.z = cam->matrix.m[8];
                        math_Vec3Normalize_477A20(&src);
                        dst = *(math_vec3 *)&cam->matrix.m[9];
                        axis = *(math_vec3 *)&targetFrame.m[9];
                        dst.x = targetFrame.m[9] - dst.x;
                        dst.y = targetFrame.m[10] - dst.y;
                        dst.z = targetFrame.m[11] - dst.z;
                        math_Vec3Normalize_477A20(&dst);
                        math_Vec3Cross_568B20(&axis, &src, &dst);
                        math_Vec3Normalize_477A20(&axis);
                        dotFwd = (float)math_Vec3Dot_568B00(&src, &dst);
                        /* 90.0f - asin(dot) * 57.29578f in st0 (flt_5C024C / 5C0208). */
                        angle = (double)90.0f - math_Asin_568020(dotFwd) * (double)57.29578f;
                        degrees = (float)angle;
                        /* 0x45F3EC: fabs of the unrounded angle > 0.01 (dbl_5C0250 = (double)0.01f); NaN skips. */
                        if ( fabs(angle) > (double)0.01f )
                        {
                            math_QuatFromAxisAngle_568C50(&quat, &axis, degrees);
                            math_QuatToMatrix_568E40(&quat, &rotation);
                            memset(&rotation.m[9], 0, 12);
                            src = *(math_vec3 *)&cam->matrix.m[9];
                            math_MultiplyMatrix4x3_5682E0(&rotation, &cam->matrix, &cam->matrix);
                            *(math_vec3 *)&cam->matrix.m[9] = src;
                        }
                        src.x = cam->matrix.m[2];
                        src.y = cam->matrix.m[5];
                        src.z = cam->matrix.m[8];
                        math_Vec3Normalize_477A20(&src);
                        dst.x = targetFrame.m[2];
                        dst.y = targetFrame.m[5];
                        dst.z = targetFrame.m[8];
                        math_Vec3Normalize_477A20(&dst);
                        math_Vec3Cross_568B20(&axis, &dst, &src);
                        math_Vec3Normalize_477A20(&axis);
                        dotUp = (float)math_Vec3Dot_568B00(&src, &dst);
                        angle = (double)90.0f - math_Asin_568020(dotUp) * (double)57.29578f;
                        degrees = (float)angle;
                        negAngle = (float)-angle;
                        math_QuatFromAxisAngle_568C50(&quat, &axis, negAngle);
                        dst.x = cam->matrix.m[1];
                        dst.y = cam->matrix.m[4];
                        dst.z = cam->matrix.m[7];
                        math_Vec3Normalize_477A20(&dst);
                        math_QuatRotateVector_568D90(&quat, &dst, &src);
                        math_Vec3Normalize_477A20(&src);
                        dst.x = targetFrame.m[1];
                        dst.y = targetFrame.m[4];
                        dst.z = targetFrame.m[7];
                        math_Vec3Normalize_477A20(&dst);
                        dotRoll = (float)math_Vec3Dot_568B00(&src, &dst);
                        degrees = (float)((double)90.0f - math_Asin_568020(dotRoll) * (double)57.29578f);
                        math_Vec3Cross_568B20(&src, &src, &dst);
                        dst.x = targetFrame.m[2];
                        dst.y = targetFrame.m[5];
                        dst.z = targetFrame.m[8];
                        math_Vec3Normalize_477A20(&dst);
                        /* 0x45F5E1: dot < 0 or NaN (test ah,1) negates. */
                        if ( !(math_Vec3Dot_568B00(&src, &dst) >= 0.0) )
                            degrees = -degrees;
                        if ( (loadsave_Flags_70423C[cam->viewport] & 0x2000000) != 0 )
                        {
                            /* 0x45F64B: rollOverride == 0 or NaN (test ah,40h) -> multiply. */
                            if ( (!controller_IsEventActive_46833E(cam->viewport, 16)
                               || ((loadsave_Flags_70423C[cam->viewport] & 1) == 0 && !camera_PausedExceptBlend_704FED))
                              && CAM_X87_EQ_OR_UNORD(cam->rollOverride, 0.0f) )
                            {
                                degrees = degrees * cam->rollMultiplier;
                            }
                        }
                        else
                        {
                            degrees = degrees * cam->rollMultiplier;
                        }
                        /* 0x45F6CD: rollOverride != 0 and ordered; craft state bit 2 blocks. */
                        if ( (loadsave_Flags_70423C[cam->viewport] & 0x2000000) != 0
                          && controller_IsEventActive_46833E(cam->viewport, 16)
                          && ((loadsave_Flags_70423C[cam->viewport] & 1) != 0 || camera_PausedExceptBlend_704FED)
                          && !CAM_X87_EQ_OR_UNORD(cam->rollOverride, 0.0f)
                          && (world_CraftSlots_704D40[cam->viewport].cv.stateFlags & 2) == 0 )
                        {
                            degrees = cam->rollOverride / 1.0f * degrees;
                        }
                        /* 0x45F71C: fabs(degrees) > 0.01 (dbl_5C0250), NaN skips. */
                        if ( fabs((double)degrees) > (double)0.01f )
                        {
                            axis.x = cam->matrix.m[2];
                            axis.y = cam->matrix.m[5];
                            axis.z = cam->matrix.m[8];
                            math_Vec3Normalize_477A20(&axis);
                            math_QuatFromAxisAngle_568C50(&quat, &axis, degrees);
                            math_QuatToMatrix_568E40(&quat, &targetFrame);
                            memset(&targetFrame.m[9], 0, 12);
                            src = *(math_vec3 *)&cam->matrix.m[9];
                            math_MultiplyMatrix4x3_5682E0(&targetFrame, &cam->matrix, &cam->matrix);
                            *(math_vec3 *)&cam->matrix.m[9] = src;
                        }
                    }
                    else
                    {
                        camera_LookAtToHpr_45DBC6(&cam->matrix, &targetFrame, &cam->hpr, 0.0f);
                        math_BuildRotationFromHpr_477D7B(&cam->matrix, cam->hpr.x, cam->hpr.y, 0.0f);
                    }
                    if ( cam->altPos && cam->subtype == 2 )
                    {
                        cam->matrix.m[0] = targetFrame.m[0];
                        cam->matrix.m[1] = targetFrame.m[1];
                        cam->matrix.m[2] = targetFrame.m[2];
                        cam->matrix.m[3] = targetFrame.m[3];
                        cam->matrix.m[4] = targetFrame.m[4];
                        cam->matrix.m[5] = targetFrame.m[5];
                        cam->matrix.m[6] = targetFrame.m[6];
                        cam->matrix.m[7] = targetFrame.m[7];
                        cam->matrix.m[8] = targetFrame.m[8];
                        math_DecomposeTransform_477ADC(&cam->matrix, &cam->pos, &cam->hpr);
                    }
                    break;
                case CAM_HANDOFF:
                    /* 0x45FA6A: > 0 holds; <= 0 or NaN blends. */
                    if ( CAM_X87_LE_OR_UNORD(cam->postTransTimer, 0.0f) )
                    {
                        /* 0x45FA9B: blendT < 1 or NaN (test ah,1) blends. */
                        if ( CAM_X87_LT_OR_UNORD(blendT, 1.0f) )
                        {
                            if ( cam->transSrc->type == CAM_FOLLOW_TARGET
                              && cam->transDst->type == CAM_FOLLOW_TARGET
                              && cam->transSrc->targetMatrix == cam->transDst->targetMatrix )
                            {
                                memcpy(&targetFrame, cam->transSrc->targetMatrix, sizeof(targetFrame));
                                src = cam->transSrc->targetVec;
                                /* 0x45FB8B targetVec zero test: a NaN component counts as zero. */
                                if ( !CAM_X87_EQ_OR_UNORD(src.x, 0.0f) || !CAM_X87_EQ_OR_UNORD(src.y, 0.0f)
                                  || !CAM_X87_EQ_OR_UNORD(src.z, 0.0f) )
                                {
                                    math_TransformPoint_568950(&targetFrame, &src, &dst);
                                    *(math_vec3 *)&targetFrame.m[9] = dst;
                                }
                                camera_LookAtToHpr_45DBC6(&cam->matrix, &targetFrame, &cam->hpr, cam->hpr.z);
                                math_BuildRotationFromHpr_477D7B(&cam->matrix, cam->hpr.x, cam->hpr.y, cam->hpr.z);
                            }
                            else
                            {
                                math_DecomposeTransform_477ADC(&cam->transSrc->matrix, &src, &hprA);
                                math_DecomposeTransform_477ADC(&cam->transDst->matrix, &src, &hprB);
                                math_LerpHpr_477F1A(&hprA, &hprB, blendT, &cam->hpr);
                                math_BuildRotationFromHpr_477D7B(&cam->matrix, cam->hpr.x, cam->hpr.y, cam->hpr.z);
                            }
                        }
                        else
                        {
                            cam->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
                            camera_ReleaseTargetMessage_45F0D1(cam);
                            viewport->activeCamera = cam->transDst;
                            cam->transSrc->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
                            camera_ReleaseTargetMessage_45F0D1(cam->transSrc);
                        }
                    }
                    else
                    {
                        memcpy(&cam->matrix, &cam->transSrc->matrix, sizeof(cam->matrix));
                    }
                    break;
                default:
                    math_BuildTransform_477ED2(&cam->matrix, &cam->pos, &cam->hpr);
                    break;
            }
            math_DecomposeTransform_477ADC(&cam->matrix, &cam->pos, &cam->hpr);
            if ( (cam->flagWord & CAM_FLAG_ROLL_OVERRIDE) != 0
              || ((loadsave_Flags_70423C[cam->viewport] & 0x40) != 0 && cam->subtype != 3 && cam->mode <= 4) )
            {
                cam->hpr.z = 0.0f;
                math_BuildRotationFromHpr_477D7B(&cam->matrix, cam->hpr.x, cam->hpr.y, cam->hpr.z);
            }
        }
    }
}

void __cdecl camera_TickFreeLook_45FD56(camera_state *cam, float dt)
{
    float          heading;
    math_vec3      vec;
    float          fwdY;
    float          fwdZ;
    float          roll;
    math_matrix4x3 rotation;
    float          speed;
    float          pitch;

    if ( !cam->subtype )
    {
        speed = 0.0f;
        roll = 0.0f;
        pitch = 0.0f;
        heading = 0.0f;
        /* deadzone: fabs(axis) > 0.1 (dbl_5C0258 = (double)0.1f), strictly greater, NaN -> false. */
        if ( controller_IsEventActive_46833E(0, 3)
          && (fabs((double)controller_DeviceSmoothedAxes_706920[0][1]) > (double)0.1f
           || fabs((double)controller_DeviceSmoothedAxes_706920[0][0]) > (double)0.1f) )
        {
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][1]) > (double)0.1f )
                heading = controller_DeviceSmoothedAxes_706920[0][1] * -90.0f * dt;  /* flt_5C0260 */
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][0]) > (double)0.1f )
                pitch = controller_DeviceSmoothedAxes_706920[0][0] * 90.0f * dt;     /* flt_5C024C */
        }
        else if ( controller_IsAxisEngaged_46888A(0, 3)
               || controller_IsAxisEngaged_46888A(1, 3)
               || controller_IsAxisEngaged_46888A(0, 4)
               || controller_IsAxisEngaged_46888A(1, 4) )
        {
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][4]) > (double)0.1f )
                heading = controller_DeviceSmoothedAxes_706920[0][4] * -90.0f * dt;
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][3]) > (double)0.1f )
                pitch = controller_DeviceSmoothedAxes_706920[0][3] * 90.0f * dt;
        }
        else if ( controller_IsEventActive_46833E(0, 22)
               || controller_IsEventActive_46833E(0, 23)
               || controller_IsEventActive_46833E(0, 24)
               || controller_IsEventActive_46833E(0, 25) )
        {
            if ( controller_IsEventActive_46833E(0, 22) )
                heading = 45.0f * dt;
            if ( controller_IsEventActive_46833E(0, 23) )
                heading = -45.0f * dt;
            if ( controller_IsEventActive_46833E(0, 24) )
                pitch = -45.0f * dt;
            if ( controller_IsEventActive_46833E(0, 25) )
                pitch = 45.0f * dt;
        }
        else if ( controller_IsEventActive_46833E(0, 16)
               && ((loadsave_Flags_70423C[0] & 1) != 0 || camera_PausedExceptBlend_704FED) )
        {
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][1]) > (double)0.1f )
                roll = controller_DeviceSmoothedAxes_706920[0][1] * -90.0f * dt;
        }
        else
        {
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][0]) > (double)0.1f )
                speed = (float)((double)controller_DeviceSmoothedAxes_706920[0][0] * 2.5);  /* dbl_5C0270 */
            if ( fabs((double)controller_DeviceSmoothedAxes_706920[0][1]) > (double)0.1f )
                heading = controller_DeviceSmoothedAxes_706920[0][1] * -90.0f * dt;
        }
        if ( controller_IsJoystickButtonDown_4688EC(0, 1) )
            speed = speed * 10.0f;  /* flt_5C0278 */
        if ( controller_IsJoystickButtonDown_4688EC(0, 1) )
            speed = speed / 10.0f;
        math_BuildPureRotation_477E97(&rotation, heading, pitch, roll);
        vec = *(math_vec3 *)&cam->matrix.m[9];
        math_MultiplyMatrix4x3_5682E0(&cam->matrix, &rotation, &cam->matrix);
        *(math_vec3 *)&cam->matrix.m[9] = vec;
        math_DecomposeTransform_477ADC(&cam->matrix, &cam->pos, &cam->hpr);
        /* 0x460138: speed != 0 and ordered (test ah,40h: NaN -> no move). */
        if ( !CAM_X87_EQ_OR_UNORD(speed, 0.0f) )
        {
            fwdY = cam->matrix.m[5];
            fwdZ = cam->matrix.m[8];
            cam->pos.x = speed * dt * cam->matrix.m[2] + cam->pos.x;
            cam->pos.y = speed * dt * fwdY + cam->pos.y;
            cam->pos.z = speed * dt * fwdZ + cam->pos.z;
            *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
        }
        camera_ConstrainToTerrain_45EB30(cam);
    }
}

void __cdecl camera_StepPitchYawInput_46078C(camera_state *cam, float dt)
{
    int            subtype;
    double         absPitch;
    math_vec3      savedXlate;
    math_matrix4x3 b;

    if ( (cam->flagWord & CAM_FLAG_BANKED_ORBIT) == 0 )
    {
        if ( cam->subtype == 3 )
        {
            cam->yawAxisInputLimit = camera_InputLimitsByType_5E8D98[world_CraftSlots_704D40[cam->viewport].cv.craftType].yawLimit;
            cam->pitchAxisInputLimitMin = camera_InputLimitsByType_5E8D98[world_CraftSlots_704D40[cam->viewport].cv.craftType].pitchLimitMin;
            cam->pitchAxisInputLimitMax = camera_InputLimitsByType_5E8D98[world_CraftSlots_704D40[cam->viewport].cv.craftType].pitchLimitMax;
        }
        else
        {
            cam->yawAxisInputLimit = 80.0f;
            cam->pitchAxisInputLimitMin = -45.0f;
            cam->pitchAxisInputLimitMax = 45.0f;
        }
        if ( (cam->flagWord & CAM_FLAG_CINEMATIC) == 0
          && !camera_PausedExceptBlend_704FED
          && (world_CraftSlots_704D40[cam->viewport].cv.stateFlags & 1) != 0 )
        {
            if ( !mission_PauseFlag_704D28 )
            {
                subtype = cam->subtype;
                if ( subtype && subtype <= 3 )
                {
                    /* smoothed-axis zero tests (test ah,40h): NaN counts as 0. */
                    if ( !controller_IsEventActive_46833E(cam->viewport, 3)
                      || (CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][1], 0.0f)
                       && CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][0], 0.0f)) )
                    {
                        if ( controller_IsAxisEngaged_46888A(0, 3)
                          || controller_IsAxisEngaged_46888A(1, 3)
                          || controller_IsAxisEngaged_46888A(0, 4)
                          || controller_IsAxisEngaged_46888A(1, 4) )
                        {
                            /* device 0 axes whichever device reported the axis */
                            if ( !CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][4], 0.0f) )
                                cam->yawAxisInput = -controller_DeviceSmoothedAxes_706920[0][4] * 90.0f * dt + cam->yawAxisInput;
                            if ( !CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][3], 0.0f) )
                                cam->pitchAxisInput = controller_DeviceSmoothedAxes_706920[0][3] * 90.0f * dt + cam->pitchAxisInput;
                        }
                        else if ( controller_IsEventActive_46833E(0, 22)
                               || controller_IsEventActive_46833E(0, 23)
                               || controller_IsEventActive_46833E(0, 24)
                               || controller_IsEventActive_46833E(0, 25) )
                        {
                            if ( controller_IsEventActive_46833E(0, 22) )
                                cam->yawAxisInput = 45.0f * dt + cam->yawAxisInput;
                            if ( controller_IsEventActive_46833E(0, 23) )
                                cam->yawAxisInput = cam->yawAxisInput - 45.0f * dt;
                            if ( controller_IsEventActive_46833E(0, 24) )
                                cam->pitchAxisInput = cam->pitchAxisInput - 45.0f * dt;
                            if ( controller_IsEventActive_46833E(0, 25) )
                                cam->pitchAxisInput = 45.0f * dt + cam->pitchAxisInput;
                        }
                    }
                    else
                    {
                        if ( !CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][1], 0.0f) )
                            cam->yawAxisInput = -controller_DeviceSmoothedAxes_706920[cam->viewport][1] * 90.0f * dt
                                              + cam->yawAxisInput;
                        if ( !CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][0], 0.0f) )
                            cam->pitchAxisInput = controller_DeviceSmoothedAxes_706920[cam->viewport][0] * 90.0f * dt
                                                + cam->pitchAxisInput;
                    }
                    if ( (controller_IsEventActive_46833E(cam->viewport, 3)
                       && (!CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][1], 0.0f)
                        || !CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][0], 0.0f)))
                      || controller_IsEventActive_46833E(0, 22)
                      || controller_IsEventActive_46833E(0, 23)
                      || controller_IsEventActive_46833E(0, 24)
                      || controller_IsEventActive_46833E(0, 25)
                      || controller_IsAxisEngaged_46888A(0, 3)
                      || controller_IsAxisEngaged_46888A(1, 3)
                      || controller_IsAxisEngaged_46888A(0, 4)
                      || controller_IsAxisEngaged_46888A(1, 4) )
                    {
                        if ( viewport_States_705000[cam->viewport].activeCamera->subtype == 3 )
                        {
                            /* test ah,1: pitch < min or NaN clamps */
                            if ( CAM_X87_LT_OR_UNORD(cam->pitchAxisInput, cam->pitchAxisInputLimitMin) )
                                cam->pitchAxisInput = cam->pitchAxisInputLimitMin;
                        }
                        else
                        {
                            absPitch = fabs((double)cam->pitchAxisInput);
                            /* |limitMin| < |pitch| or NaN clamps (|pitch| kept as double) */
                            if ( CAM_X87_LT_OR_UNORD(fabs((double)cam->pitchAxisInputLimitMin), absPitch) )
                            {
                                /* pitch < 0 or NaN -> limitMin, else -limitMin */
                                if ( cam->pitchAxisInput >= 0.0f )
                                    cam->pitchAxisInput = -cam->pitchAxisInputLimitMin;
                                else
                                    cam->pitchAxisInput = cam->pitchAxisInputLimitMin;
                            }
                        }
                        /* fcompp: limit < |yaw| or NaN clamps */
                        if ( CAM_X87_LT_OR_UNORD((double)cam->yawAxisInputLimit, fabs((double)cam->yawAxisInput)) )
                        {
                            /* yaw <= 0 or NaN -> -limit */
                            if ( CAM_X87_LE_OR_UNORD(cam->yawAxisInput, 0.0f) )
                                cam->yawAxisInput = -cam->yawAxisInputLimit;
                            else
                                cam->yawAxisInput = cam->yawAxisInputLimit;
                        }
                    }
                    /* test ah,41h: pitch > max clamps, NaN does not */
                    if ( cam->pitchAxisInput > cam->pitchAxisInputLimitMax )
                        cam->pitchAxisInput = cam->pitchAxisInputLimitMax;
                    if ( (loadsave_Flags_70423C[cam->viewport] & 0x200) != 0
                      || viewport_States_705000[cam->viewport].activeCamera->subtype != 3 )
                    {
                        if ( (!controller_IsEventActive_46833E(cam->viewport, 3)
                           || CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][1], 0.0f))
                          && !controller_IsEventActive_46833E(0, 22)
                          && !controller_IsEventActive_46833E(0, 23)
                          && !controller_IsAxisEngaged_46888A(0, 4)
                          && !controller_IsAxisEngaged_46888A(1, 4) )
                        {
                            /* recenter: <= 0 or NaN adds, clamp at > 0; else subtracts, clamp at < 0 or NaN */
                            if ( CAM_X87_LE_OR_UNORD(cam->yawAxisInput, 0.0f) )
                            {
                                cam->yawAxisInput = 90.0f * dt + cam->yawAxisInput;
                                if ( cam->yawAxisInput > 0.0f )
                                    cam->yawAxisInput = 0.0f;
                            }
                            else
                            {
                                cam->yawAxisInput = cam->yawAxisInput - 90.0f * dt;
                                if ( CAM_X87_LT_OR_UNORD(cam->yawAxisInput, 0.0f) )
                                    cam->yawAxisInput = 0.0f;
                            }
                        }
                        if ( (!controller_IsEventActive_46833E(cam->viewport, 3)
                           || CAM_X87_EQ_OR_UNORD(controller_DeviceSmoothedAxes_706920[cam->viewport][0], 0.0f))
                          && !controller_IsEventActive_46833E(0, 24)
                          && !controller_IsEventActive_46833E(0, 25)
                          && !controller_IsAxisEngaged_46888A(0, 3)
                          && !controller_IsAxisEngaged_46888A(1, 3) )
                        {
                            if ( CAM_X87_LE_OR_UNORD(cam->pitchAxisInput, 0.0f) )
                            {
                                cam->pitchAxisInput = 90.0f * dt + cam->pitchAxisInput;
                                if ( cam->pitchAxisInput > 0.0f )
                                    cam->pitchAxisInput = 0.0f;
                            }
                            else
                            {
                                cam->pitchAxisInput = cam->pitchAxisInput - 90.0f * dt;
                                if ( CAM_X87_LT_OR_UNORD(cam->pitchAxisInput, 0.0f) )
                                    cam->pitchAxisInput = 0.0f;
                            }
                        }
                    }
                    /* GetSecondaryWeaponAmmo masked to 8 bits; craft_GetFloat > 0 (NaN -> bomb-sight test) */
                    if ( world_CraftSlots_704D40[cam->viewport].cv.craftType == 1
                      && weapons2_GetSecondaryWeaponAmmo_4243FA()
                      && viewport_States_705000[cam->viewport].activeCamera->subtype == 3
                      && (cockpit_GetDamageShakeTimer_40E438() > 0.0 || weapons2_IsBombSightActive_4243C7()) )
                    {
                        cam->pitchAxisInput = 45.0f;
                    }
                }
                if ( cam->subtype == 3 )
                {
                    if ( cam->mode == 14 )
                    {
                        cam->yawAxisInput = cam->yawAxisInputLimit;
                        cam->pitchAxisInput = 0.0f;
                    }
                    if ( cam->mode == 15 )
                    {
                        cam->yawAxisInput = -cam->yawAxisInputLimit;
                        cam->pitchAxisInput = 0.0f;
                    }
                }
            }
            savedXlate = *(math_vec3 *)&cam->matrix.m[9];
            cam->matrix.m[9] = 0.0f;
            cam->matrix.m[10] = 0.0f;
            cam->matrix.m[11] = 0.0f;
            if ( viewport_States_705000[cam->viewport].activeCamera->subtype == 3 )
            {
                math_BuildPureRotation_477E97(&b, cam->yawAxisInput, cam->pitchAxisInput, 0.0f);
                math_MultiplyMatrix4x3_5682E0(cam->matrixSrc, &b, &cam->matrix);
            }
            else if ( !camera_FreezeAll_7051F5 )
            {
                math_BuildPureRotation_477E97(&b, cam->yawAxisInput, 0.0f, 0.0f);
                math_MultiplyMatrix4x3_5682E0(&cam->matrix, &b, &cam->matrix);
            }
            *(math_vec3 *)&cam->matrix.m[9] = savedXlate;
        }
    }
}

void __cdecl camera_HandleCycleInput_4618B5(void)
{
    camera_state *active;
    camera_state *slot13Cam;
    camera_state *nextCam;
    camera_state *slot2Cam;
    int           viewport;
    craft_state  *cv;

    for ( viewport = 0; viewport < 1; ++viewport )
    {
        cv = &world_CraftSlots_704D40[viewport].cv;
        if ( !cv )
            _assert(CV_NEQ_NULL_5F7C78, CAMERA_C_5F7C4C, 2840);
        active = viewport_States_705000[viewport].activeCamera;
        if ( ((active->flagWord & CAM_FLAG_CINEMATIC) == 0 || (active->mode == 3 && (active->flagWord & CAM_FLAG_CYCLE_TIMER) == 0))
          && world_CraftSlots_704D40[viewport].deviceActive
          && (world_CraftSlots_704D40[viewport].cv.stateFlags & 2) == 0
          && !camera_FreezeAll_7051F5
          && !camera_PausedExceptBlend_704FED
          && (world_CraftSlots_704D40[viewport].cv.stateFlags & 1) != 0 )
        {
            if ( controller_IsEventActive_46833E(viewport, 2) )
            {
                slot13Cam = &camera_Ring_705520[viewport][13];
                slot13Cam->flagWord &= (uint16_t)~CAM_FLAG_NO_VELOCITY;
                slot13Cam->pos.x = world_CraftSlots_704D40[viewport].cv.matrixSlot.m[9];  /* raw dword copies */
                slot13Cam->pos.y = world_CraftSlots_704D40[viewport].cv.matrixSlot.m[10];
                slot13Cam->pos.z = world_CraftSlots_704D40[viewport].cv.matrixSlot.m[11];
                memcpy(&slot13Cam->matrix, &world_CraftSlots_704D40[viewport].cv.matrixSlot, sizeof(slot13Cam->matrix));
                if ( active != slot13Cam )
                {
                    camera_SetActiveByIndex_45DE4D(viewport, slot13Cam->mode, 0);
                    l3d_VisibilityFlags_704D24 |= 0x100u;  /* or dh,1 */
                }
                audio_PublishEyePosition_45D89B();
                controller_SetEventAxisValue_46855C(viewport, 2, 0);
            }
            else if ( controller_IsEventActive_46833E(viewport, 1) )
            {
                if ( !active->subtype )
                    l3d_VisibilityFlags_704D24 &= ~0x100u;  /* and ch,0FEh */
                if ( (active->flagWord & CAM_FLAG_CINEMATIC) != 0 )
                {
                    if ( active->mode == 3 )
                        camera_SetActiveByIndex_45DE4D(viewport, camera_Ring_705520[viewport][cv->defaultCamRingIdx].mode, 1);
                }
                else
                {
                    if ( active->mode < 12 )
                    {
                        nextCam = &camera_Ring_705520[viewport][(active->mode + 1) % 6];  /* signed idiv */
                        if ( active->mode < 4 )
                            camera_BeginTransition_45D8F0(
                                viewport,
                                active,
                                nextCam,
                                &world_CraftSlots_704D40[viewport].cv.matrixSlot,
                                0.75f,
                                0.0f);
                        else
                            camera_SetActiveByIndex_45DE4D(viewport, nextCam->mode, 0);
                    }
                    else
                    {
                        nextCam = camera_Ring_705520[viewport];
                        nextCam->pos.x = world_CraftSlots_704D40[viewport].cv.matrixSlot.m[9];
                        nextCam->pos.y = world_CraftSlots_704D40[viewport].cv.matrixSlot.m[10];
                        nextCam->pos.z = world_CraftSlots_704D40[viewport].cv.matrixSlot.m[11];
                        memcpy(&nextCam->matrix, &world_CraftSlots_704D40[viewport].cv.matrixSlot, sizeof(nextCam->matrix));
                        camera_SetActiveByIndex_45DE4D(viewport, nextCam->mode, 0);
                    }
                    cv->defaultCamRingIdx = nextCam->mode;
                }
            }
            else if ( controller_IsEventActive_46833E(viewport, 4) )
            {
                camera_SetActiveByIndex_45DE4D(viewport, 5, 0);
                cv->defaultCamRingIdx = 5;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 5) )
            {
                camera_BeginTransition_45D8F0(
                    viewport,
                    active,
                    &camera_Ring_705520[viewport][1],
                    &world_CraftSlots_704D40[viewport].cv.matrixSlot,
                    0.75f,
                    0.0f);
                cv->defaultCamRingIdx = 1;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 6) )
            {
                slot2Cam = &camera_Ring_705520[viewport][2];
                if ( world_CraftSlots_704D40[slot2Cam->viewport].cv.craftType == 8 )
                    camera_SetActiveByIndex_45DE4D(viewport, slot2Cam->mode, 0);
                else
                    camera_BeginTransition_45D8F0(
                        viewport,
                        active,
                        slot2Cam,
                        &world_CraftSlots_704D40[viewport].cv.matrixSlot,
                        0.75f,
                        0.0f);
                cv->defaultCamRingIdx = 2;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 30) )
            {
                camera_SetActiveByIndex_45DE4D(viewport, 11, 0);
                cv->defaultCamRingIdx = 11;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 31) )
            {
                camera_SetActiveByIndex_45DE4D(viewport, 10, 0);
                cv->defaultCamRingIdx = 10;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 32) )
            {
                camera_SetActiveByIndex_45DE4D(viewport, 12, 0);
                cv->defaultCamRingIdx = 12;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 33) )
            {
                if ( viewport_States_705000[viewport].activeCamera->subtype == 3 )
                {
                    camera_BeginTransition_45D8F0(
                        viewport,
                        active,
                        &camera_Ring_705520[viewport][2],
                        &world_CraftSlots_704D40[viewport].cv.matrixSlot,
                        0.75f,
                        0.0f);
                    cv->defaultCamRingIdx = 2;
                }
                else
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 0, 0);
                    cv->defaultCamRingIdx = 0;
                }
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 26) )
            {
                if ( viewport_States_705000[viewport].activeCamera->subtype == 3 )
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 14, 0);
                    cv->defaultCamRingIdx = 14;
                }
                else
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 6, 0);
                    cv->defaultCamRingIdx = 6;
                }
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 27) )
            {
                if ( viewport_States_705000[viewport].activeCamera->subtype == 3 )
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 15, 0);
                    cv->defaultCamRingIdx = 15;
                }
                else
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 8, 0);
                    cv->defaultCamRingIdx = 8;
                }
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 28) )
            {
                if ( viewport_States_705000[viewport].activeCamera->subtype == 3 )
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 0, 0);
                    cv->defaultCamRingIdx = 0;
                }
                else
                {
                    camera_SetActiveByIndex_45DE4D(viewport, 7, 0);
                    cv->defaultCamRingIdx = 7;
                }
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
            else if ( controller_IsEventActive_46833E(viewport, 29) )
            {
                camera_SetActiveByIndex_45DE4D(viewport, 9, 0);
                cv->defaultCamRingIdx = 9;
                l3d_VisibilityFlags_704D24 &= ~0x100u;
            }
        }
    }
}
