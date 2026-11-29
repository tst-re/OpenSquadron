/**
 * @file camera_transform.c
 * @brief Per-frame camera translation / matrix update, the subtype-4 orbit
 *        camera and the target-message release helper.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include "internal/camera_internal.h"

void __cdecl camera_StepTransform_45E03B(camera_state *cam, float dt)
{
    double         lengthExact;
    double         ratio;
    double         accel;
    float          dampStep;
    float          blendT;
    float          maxStep;
    float          transDstY;
    float          transDstZ;
    float          distDelta;
    float          targetDamping;
    math_vec3      vec;
    math_vec3      camFwd;
    math_vec3      transSrcPos;
    float          dist;
    math_vec3      anchor;
    math_vec3      toAnchor;
    math_matrix4x3 srcFrame;
    math_vec3      savedPos;

    targetDamping = 0.0f;
    if ( !camera_FreezeAll_7051F5 && (!camera_PausedExceptBlend_704FED || cam->type == CAM_HANDOFF) )
    {
        if ( !cam )
            _assert(CAM_NEQ_NULL_5F7BB0, CAMERA_C_5F7B84, 777);
        savedPos = cam->pos;
        switch ( cam->type )
        {
            case CAM_LOOK_AT:
                math_BuildTransform_477ED2(&cam->matrix, &cam->pos, &cam->hpr);
                break;
            case CAM_FOLLOW:
                if ( (cam->flagWord & CAM_FLAG_BANK_STABLE) != 0 )
                {
                    math_DecomposeTransform_477ADC(cam->matrixSrc, &cam->pos, &cam->hpr);
                    cam->hpr.y = 0.0f;
                    cam->hpr.z = 0.0f;
                    math_BuildTransform_477ED2(&cam->matrix, &cam->pos, &cam->hpr);
                }
                else
                {
                    memcpy(&cam->matrix, cam->matrixSrc, sizeof(cam->matrix));
                }
                if ( cam->altPos )
                {
                    cam->hpr = *cam->altPos;
                    cam->pos = *(math_vec3 *)&cam->matrixSrc->m[9];
                }
                else
                {
                    math_DecomposeTransform_477ADC(&cam->matrix, &cam->pos, &cam->hpr);
                }
                vec = cam->targetOffset;
                /* 0x45E13C targetOffset zero test (test ah,40h): a NaN component counts as zero. */
                if ( !CAM_X87_EQ_OR_UNORD(vec.x, 0.0f) || !CAM_X87_EQ_OR_UNORD(vec.y, 0.0f)
                  || !CAM_X87_EQ_OR_UNORD(vec.z, 0.0f) )
                {
                    math_TransformPoint_568950(&cam->matrix, &vec, &anchor);
                    *(math_vec3 *)&cam->matrix.m[9] = anchor;
                }
                break;
            case CAM_FOLLOW_TARGET:
                vec = cam->targetOffset;
                math_BuildTransform_477ED2(&cam->matrix, &cam->pos, &cam->hpr);
                /* 0x45E2A0 targetOffset zero test: a NaN component counts as zero. */
                if ( !CAM_X87_EQ_OR_UNORD(vec.x, 0.0f) || !CAM_X87_EQ_OR_UNORD(vec.y, 0.0f)
                  || !CAM_X87_EQ_OR_UNORD(vec.z, 0.0f) )
                {
                    math_TransformPoint_568950(&cam->matrix, &vec, &anchor);
                    *(math_vec3 *)&cam->matrix.m[9] = anchor;
                }
                break;
            case CAM_FOLLOW_INTERP:
                memcpy(&srcFrame, cam->matrixSrc, sizeof(srcFrame));
                vec = cam->targetOffset;
                /* 0x45E329 targetOffset zero test: all components == 0 or NaN -> translation only. */
                if ( CAM_X87_EQ_OR_UNORD(vec.x, 0.0f) && CAM_X87_EQ_OR_UNORD(vec.y, 0.0f)
                  && CAM_X87_EQ_OR_UNORD(vec.z, 0.0f) )
                {
                    anchor = *(math_vec3 *)&srcFrame.m[9];
                }
                else
                {
                    math_TransformPoint_568950(&srcFrame, &vec, &anchor);
                    *(math_vec3 *)&srcFrame.m[9] = anchor;
                }
                /* dt > catchUpTimer: NaN -> false; catchUpTimer != 0 (test ah,40h): NaN counts as 0. */
                if ( dt > cam->catchUpTimer && !CAM_X87_EQ_OR_UNORD(cam->catchUpTimer, 0.0f) )
                {
                    vec.x = anchor.x - cam->pos.x;
                    vec.y = anchor.y - cam->pos.y;
                    vec.z = anchor.z - cam->pos.z;
                    math_Vec3Normalize_477A20(&vec);
                    cam->pos.x = (dt - cam->catchUpTimer) * cam->dampingFactor * vec.x + cam->pos.x;
                    cam->pos.y = (dt - cam->catchUpTimer) * cam->dampingFactor * vec.y + cam->pos.y;
                    cam->pos.z = (dt - cam->catchUpTimer) * cam->dampingFactor * vec.z + cam->pos.z;
                    *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                    dt = cam->catchUpTimer;
                }
                cam->catchUpTimer = dt;
                toAnchor.x = anchor.x - cam->pos.x;
                toAnchor.y = anchor.y - cam->pos.y;
                toAnchor.z = anchor.z - cam->pos.z;
                lengthExact = (double)math_Vec3Length_568A50(&toAnchor);
                dist = (float)lengthExact;
                /* 0x45E4C3: unrounded length vs 0.01f (flt_5C0210); <= or NaN -> snap. */
                if ( CAM_X87_LE_OR_UNORD(lengthExact, (double)0.01f) )
                {
                    cam->matrix.m[9] = srcFrame.m[9];
                    cam->matrix.m[10] = srcFrame.m[10];
                    cam->matrix.m[11] = srcFrame.m[11];
                    cam->pos = *(math_vec3 *)&cam->matrix.m[9];
                }
                else
                {
                    /* 0x45E4F4: fabs of the float-stored dist, compared unrounded with 1.0f; NaN not clamped. */
                    ratio = fabs((double)dist - (double)cam->prevTargetDist);
                    distDelta = (float)ratio;
                    if ( ratio > (double)1.0f )
                        distDelta = 1.0f;
                    targetDamping = distDelta * cam->maxAccelFactor;
                    maxStep = (float)(fabs((double)targetDamping - (double)cam->dampingFactor) * (double)dt);
                    /* 0x45E552: maxAccelFactor * dt compared unrounded; NaN keeps it. */
                    accel = (double)cam->maxAccelFactor * (double)dt;
                    dampStep = (float)accel;
                    if ( accel > (double)maxStep )
                        dampStep = maxStep;
                    /* 0x45E571: dampStep < 0.01f or NaN -> 0. */
                    if ( CAM_X87_LT_OR_UNORD(dampStep, 0.01f) )
                        dampStep = 0.0f;
                    /* 0x45E594: > 0 adds; <= 0 or NaN subtracts. */
                    if ( CAM_X87_LE_OR_UNORD(targetDamping - cam->dampingFactor, 0.0f) )
                        cam->dampingFactor = cam->dampingFactor - dampStep;
                    else
                        cam->dampingFactor = cam->dampingFactor + dampStep;
                    if ( cam->dampingFactor > targetDamping )
                        cam->dampingFactor = targetDamping;
                    math_Vec3Normalize_477A20(&toAnchor);
                    cam->pos.x = cam->dampingFactor * dt * toAnchor.x + cam->pos.x;
                    cam->pos.y = cam->dampingFactor * dt * toAnchor.y + cam->pos.y;
                    cam->pos.z = cam->dampingFactor * dt * toAnchor.z + cam->pos.z;
                    *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                }
                if ( viewport_States_705000[cam->viewport].activeCamera->type == CAM_HANDOFF
                  && viewport_States_705000[cam->viewport].activeCamera->transDst == cam )
                {
                    cam->dampingFactor = targetDamping;
                }
                break;
            case CAM_HANDOFF:
                /* 0x45E726: > 0 skips; <= 0 or NaN blends. */
                if ( CAM_X87_LE_OR_UNORD(cam->postTransTimer, 0.0f) )
                {
                    /* 0x45E750: ratio compared unrounded with 1.0 (dbl_5C0218); NaN not clamped. */
                    ratio = (double)cam->transProgress / (double)cam->transDuration;
                    blendT = (float)ratio;
                    if ( ratio > 1.0 )
                        blendT = 1.0f;
                    transSrcPos = *(math_vec3 *)&cam->transSrc->matrix.m[9];
                    transDstY = cam->transDst->matrix.m[10];
                    transDstZ = cam->transDst->matrix.m[11];
                    cam->pos.x = cam->transDst->matrix.m[9] - transSrcPos.x;
                    cam->pos.y = transDstY - transSrcPos.y;
                    cam->pos.z = transDstZ - transSrcPos.z;
                    math_Vec3ScaledAdd_477A9B(&cam->pos, &transSrcPos, blendT, &cam->pos);
                    *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                    if ( cam == viewport_States_705000[cam->viewport].activeCamera )
                        audio_PublishEyePosition_45D89B();
                }
                break;
            default:
                break;
        }
        if ( cam->subtype == 4 )
            camera_TickOrbitFollow_45EEA3(cam, dt);
        if ( (cam->flagWord & CAM_FLAG_WORLD_ALIGN) != 0 )
        {
            vec.x = cam->targetMatrix->m[2];
            vec.y = cam->targetMatrix->m[5];
            vec.z = cam->targetMatrix->m[8];
            vec.y = 0.0f;
            math_Vec3Normalize_477A20(&vec);
            camFwd.x = cam->matrix.m[2];
            camFwd.y = cam->matrix.m[5];
            camFwd.z = cam->matrix.m[8];
            camFwd.y = 0.0f;
            math_Vec3Normalize_477A20(&camFwd);
            /* dot >= 0 tethers; < 0 or NaN (test ah,1) restores savedPos. */
            if ( math_Vec3Dot_568B00(&vec, &camFwd) >= 0.0 )
            {
                math_TransformPoint_568950(cam->targetMatrix, &cam->targetVec, &anchor);
                toAnchor.x = cam->pos.x - anchor.x;
                toAnchor.y = cam->pos.y - anchor.y;
                toAnchor.z = cam->pos.z - anchor.z;
                /* 0x45E982 toAnchor zero test: a NaN component counts as zero. */
                if ( !CAM_X87_EQ_OR_UNORD(toAnchor.x, 0.0f) || !CAM_X87_EQ_OR_UNORD(toAnchor.y, 0.0f)
                  || !CAM_X87_EQ_OR_UNORD(toAnchor.z, 0.0f) )
                {
                    lengthExact = (double)math_Vec3Length_568A50(&toAnchor);
                    dist = (float)lengthExact;
                    /* 0x45E9BA: unrounded >= 2.5f (flt_5C0220); < or NaN keeps. */
                    if ( lengthExact >= (double)2.5f )
                    {
                        math_Vec3Normalize_477A20(&toAnchor);
                        math_Vec3ScaledAdd_477A9B(&cam->pos, &anchor, 2.5f, &toAnchor);
                        *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                    }
                }
            }
            else
            {
                cam->pos = savedPos;
                *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
            }
        }
        if ( !cam->subtype && (cam->flagWord & CAM_FLAG_CINEMATIC) == 0 && (cam->flagWord & CAM_FLAG_NO_VELOCITY) == 0 )
        {
            math_TransformPoint_568950(cam->targetMatrix, &cam->targetVec, &anchor);
            toAnchor.x = cam->pos.x - anchor.x;
            toAnchor.y = cam->pos.y - anchor.y;
            toAnchor.z = cam->pos.z - anchor.z;
            /* 0x45EA89 toAnchor zero test: a NaN component counts as zero. */
            if ( !CAM_X87_EQ_OR_UNORD(toAnchor.x, 0.0f) || !CAM_X87_EQ_OR_UNORD(toAnchor.y, 0.0f)
              || !CAM_X87_EQ_OR_UNORD(toAnchor.z, 0.0f) )
            {
                lengthExact = (double)math_Vec3Length_568A50(&toAnchor);
                dist = (float)lengthExact;
                /* 0x45EAC1: unrounded >= 8.75f (flt_5C0224); < or NaN keeps. */
                if ( lengthExact >= (double)8.75f )
                {
                    memcpy(&cam->matrix, cam->targetMatrix, sizeof(cam->matrix));
                    cam->pos = *(math_vec3 *)&cam->matrix.m[9];
                    audio_PublishEyePosition_45D89B();
                }
            }
        }
        (void)dist;
        camera_ConstrainToTerrain_45EB30(cam);
    }
}

void __cdecl camera_TickOrbitFollow_45EEA3(camera_state *cam, float dt)
{
    math_quat      orbitQuat;
    math_quat      pitchQuat;
    math_vec3      offset;
    math_vec3      targetPos;
    math_vec3      anchor;
    math_matrix4x3 frame;
    math_quat      yawQuat;

    memcpy(&frame, cam->targetMatrix, sizeof(frame));
    offset = cam->targetOffset;
    /* 0x45EED8 targetOffset zero test (NaN counts as zero); the anchor is dead. */
    if ( CAM_X87_EQ_OR_UNORD(offset.x, 0.0f) && CAM_X87_EQ_OR_UNORD(offset.y, 0.0f)
      && CAM_X87_EQ_OR_UNORD(offset.z, 0.0f) )
    {
        anchor = *(math_vec3 *)&frame.m[9];
    }
    else
    {
        math_TransformPoint_568950(&frame, &offset, &anchor);
        *(math_vec3 *)&frame.m[9] = anchor;
    }
    (void)anchor;
    math_QuatFromAxisIndex_568BB0(&yawQuat, 1u, cam->yawAxisInput);
    math_QuatFromAxisIndex_568BB0(&pitchQuat, 0, cam->pitchAxisInput);
    math_QuatMultiply_568D10(&yawQuat, &pitchQuat, &orbitQuat);
    math_QuatToMatrix_568E40(&orbitQuat, &frame);
    cam->prevTargetDist = cam->orbitDistanceRate * dt + cam->prevTargetDist;
    /* 0x45EFA9: radius < 1.5f (flt_5C0248) or NaN -> 1.5f. */
    if ( CAM_X87_LT_OR_UNORD(cam->prevTargetDist, 1.5f) )
    {
        cam->prevTargetDist = 1.5f;
        cam->orbitDistanceRate = 0.0f;
    }
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = cam->prevTargetDist;
    math_TransformVector_5689D0(&frame, &offset, &offset);
    if ( (cam->flagWord & 4) != 0 )
    {
        math_TransformPoint_568950(cam->targetMatrix, &offset, &offset);
    }
    else
    {
        targetPos = *(math_vec3 *)&cam->targetMatrix->m[9];
        offset.x = offset.x + targetPos.x;
        offset.y = offset.y + targetPos.y;
        offset.z = offset.z + targetPos.z;
    }
    *(math_vec3 *)&cam->matrix.m[9] = offset;
    cam->pos = offset;
    cam->yawAxisInput = cam->orbitYawRate * dt + cam->yawAxisInput;
    (void)fmod((double)cam->yawAxisInput, 180.0);  /* result popped, the yaw is not wrapped */
}

void __cdecl camera_ReleaseTargetMessage_45F0D1(camera_state *cam)
{
    if ( cam->targetId != 0xFFFF )
    {
        message_ReleaseSubscription_46E945(cam->targetId);
        cam->targetId = 0xFFFF;
    }
}
