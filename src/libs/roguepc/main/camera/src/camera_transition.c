/**
 * @file camera_transition.c
 * @brief Camera hand-off start, view-matrix publication, pose-from-HPR
 *        construction, look-at-to-HPR conversion and the instant
 *        active-camera switch.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include "internal/camera_internal.h"

void __cdecl camera_BeginTransition_45D8F0(
        int v,
        camera_state *src,
        camera_state *dst,
        math_matrix4x3 *targetMatrix,
        float duration,
        float postTimer)
{
    camera_state *scratch;

    if ( src != dst )
    {
        if ( v || !src || !dst )
            _assert(ZERO_LTEQ_V_AND_V_LT_MAX_VIEWPORTS_AND_SRC_NEQ_NULL_AND_DST_NEQ_NULL_5F7874, CAMERA_C_5F7848, 1094);
        if ( src->type == CAM_HANDOFF || dst->type == CAM_HANDOFF )
            _assert(SRC_TYPE_NEQ_CAM_HAND_OFF_AND_DST_TYPE_NEQ_CAM_HAND_OFF_5F78E0, CAMERA_C_5F78B4, 1098);
        scratch = camera_TransitionScratch_7064C0[v];
        scratch->flagWord |= CAM_FLAG_ACTIVE;  /* byte OR on the low byte */
        scratch->type = CAM_HANDOFF;
        scratch->transSrc = src;
        scratch->transDst = dst;
        scratch->transProgress = 0.0f;
        scratch->transDuration = duration;
        scratch->postTransTimer = postTimer;
        scratch->targetMatrix = targetMatrix;
        if ( camera_SecondaryViewActive_7051F8 == 1 )
            camera_AltViewportPtr_7064A8->activeCamera = scratch;
        viewport_States_705000[v].activeCamera = scratch;
        memcpy(&scratch->matrix, &src->matrix, sizeof(scratch->matrix));
        scratch->pos = src->pos;
        scratch->hpr = src->hpr;
        src->flagWord |= CAM_FLAG_ACTIVE;
        dst->flagWord |= CAM_FLAG_ACTIVE;
        memcpy(&dst->matrix, &src->matrix, sizeof(dst->matrix));
        dst->pos = *(math_vec3 *)&dst->matrix.m[9];
        dst->dampingFactor = dst->defaultDamping;
        dst->maxAccelFactor = dst->defaultDamping;
        viewport_States_705000[v].activeCamera = scratch;  /* second store of the same value */
        audio_PublishEyePosition_45D89B();
    }
}

void __cdecl camera_PublishViewMatrix_45DAF0(hal_scene_view *vc, camera_state *cam)
{
    if ( !cam )
        _assert(CAM_NEQ_NULL_5F7948, CAMERA_C_5F791C, 1177);
    if ( camera_SecondaryViewActive_7051F8 == 1 )
        camera_AltViewportPtr_7064A8->activeCamera = cam;
    else
        viewport_States_705000[cam->viewport].activeCamera = cam;
    math_InvertMatrix4x3_568400(&vc->matrix, &cam->matrix);
}

void __cdecl camera_BuildTransformFromPosHpr_45DB4F(camera_state *cam, math_vec3 *pos, math_vec3 *hpr)
{
    if ( !cam || !pos || !hpr )
        _assert(CAM_NEQ_NULL_AND_POS_NEQ_NULL_AND_HPR_NEQ_NULL_5F7980, CAMERA_C_5F7954, 1197);
    math_BuildTransform_477ED2(&cam->matrix, pos, hpr);
    cam->pos = *pos;
    cam->hpr = *hpr;
}

void __cdecl camera_LookAtToHpr_45DBC6(math_matrix4x3 *eye, math_matrix4x3 *target, math_vec3 *hpr, float roll)
{
    float     negDeltaX;
    float     length;
    math_vec3 delta;

    if ( !eye )
        _assert(EYE_NEQ_NULL_5F79D8, CAMERA_C_5F79AC, 1210);
    if ( !target )
        _assert(TARGET_NULL_5F7A10, CAMERA_C_5F79E4, 1211);
    if ( !hpr )
        _assert(HPR_NEQ_NULL_5F7A4C, CAMERA_C_5F7A20, 1212);
    if ( fabs((double)roll) > 180.0 )  /* dbl_5C01F8 */
        _assert(RS_ABSLE_ROLL_180_5F7A84, CAMERA_C_5F7A58, 1213);
    delta.x = target->m[9] - eye->m[9];
    delta.y = target->m[10] - eye->m[10];
    delta.z = target->m[11] - eye->m[11];
    length = (float)math_Vec3Length_568A50(&delta);
    hpr->z = roll;
    if ( length > 1.0e-4f )  /* flt_5C0200 = 0x38D1B717, on the float-stored length */
    {
        delta.x = 1.0f / length * delta.x;
        delta.y = 1.0f / length * delta.y;
        delta.z = 1.0f / length * delta.z;
        hpr->y = (float)(math_Asin_568020(delta.y) * (double)57.29578f);  /* flt_5C0208 */
        negDeltaX = -delta.x;
        hpr->x = (float)(math_Atan2_568130(negDeltaX, delta.z) * (double)57.29578f);
    }
}

void __cdecl camera_SetActiveByIndex_45DE4D(int viewport, int camIdx, char inheritPose)
{
    float         pingDt;
    camera_state *prevCam;
    camera_state *cam;

    prevCam = viewport_States_705000[viewport].activeCamera;
    cam = &camera_Ring_705520[viewport][camIdx];
    if ( prevCam != cam )
    {
        prevCam->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
        if ( prevCam->type == CAM_HANDOFF )
        {
            camera_ReleaseTargetMessage_45F0D1(prevCam->transSrc);
            prevCam->transSrc->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
            camera_ReleaseTargetMessage_45F0D1(prevCam->transDst);
            prevCam->transDst->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
        }
        camera_ReleaseTargetMessage_45F0D1(prevCam);
        viewport_States_705000[viewport].activeCamera = cam;
        cam->flagWord |= CAM_FLAG_ACTIVE;  /* byte OR on the low byte */
        if ( inheritPose )
        {
            memcpy(&cam->matrix, &prevCam->matrix, sizeof(cam->matrix));
            cam->pos.x = cam->matrix.m[9];
            cam->pos.y = cam->matrix.m[10];
            cam->pos.z = cam->matrix.m[11];
        }
        cam->dampingFactor = cam->defaultDamping;
        cam->maxAccelFactor = cam->defaultDamping;
        camera_StepTransform_45E03B(cam, 0.033333335f);  /* 0x3D088889 */
        camera_StepWithInput_45F109(&viewport_States_705000[cam->viewport], cam, 0.033333335f);
        audio_PublishEyePosition_45D89B();
        if ( viewport_States_705000[viewport].activeCamera->subtype == 3
          && world_CraftSlots_704D40[viewport].cv.cockpitMsgId != 0xFFFF )
        {
            pingDt = 0.033333335f;
            message_PingTarget_46D80A(world_CraftSlots_704D40[viewport].cv.cockpitMsgId, MSG_EVENT_TICK, &pingDt);
        }
    }
}
