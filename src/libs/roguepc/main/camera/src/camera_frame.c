/**
 * @file camera_frame.c
 * @brief Per-frame camera pipeline: ring stepping, dead-target dropping,
 *        FOLLOW_INTERP anchor ticking, vec3 lerp, restart, render-queue
 *        clearing, the frame entry point and render-command building.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include "internal/camera_internal.h"

void __cdecl camera_StepAllForViewport_4601D3(float dt)
{
    int             ringIdx;
    int             scratchIdx;
    int             vpIdx;
    camera_state   *cam;
    camera_state   *scratchCam;
    viewport_state *viewport;

    for ( vpIdx = 0; vpIdx < 1; ++vpIdx )
    {
        viewport = &viewport_States_705000[vpIdx];
        if ( viewport->activeFlag )
        {
            if ( mission_PauseFlag_704D28 == 5 )
            {
                camera_DropDeadTarget_461223(viewport_States_705000[vpIdx].activeCamera);
                camera_StepTransform_45E03B(viewport_States_705000[vpIdx].activeCamera, dt);
                camera_StepWithInput_45F109(viewport, viewport_States_705000[vpIdx].activeCamera, dt);
            }
            else
            {
                for ( ringIdx = 0; ringIdx < 16; ++ringIdx )
                {
                    cam = &camera_Ring_705520[vpIdx][ringIdx];
                    if ( (cam->flagWord & CAM_FLAG_ACTIVE) != 0 )
                    {
                        /* test ah,41h: count down only when > 0; <= 0 or NaN advances progress */
                        if ( CAM_X87_LE_OR_UNORD(cam->postTransTimer, 0.0f) )
                        {
                            cam->transProgress = cam->transProgress + dt;
                        }
                        else
                        {
                            cam->postTransTimer = cam->postTransTimer - dt;
                            /* test ah,1: < 0 or NaN hands over the overshoot */
                            if ( CAM_X87_LT_OR_UNORD(cam->postTransTimer, 0.0f) )
                            {
                                cam->transProgress = -cam->postTransTimer;
                                cam->postTransTimer = 0.0f;
                            }
                        }
                        camera_DropDeadTarget_461223(cam);
                        camera_StepTransform_45E03B(cam, dt);
                        camera_StepWithInput_45F109(viewport, cam, dt);
                    }
                }
                for ( scratchIdx = 0; scratchIdx < 4; ++scratchIdx )
                {
                    scratchCam = &camera_TransitionScratch_7064C0[vpIdx][scratchIdx];
                    if ( (scratchCam->flagWord & CAM_FLAG_ACTIVE) != 0 )
                    {
                        if ( CAM_X87_LE_OR_UNORD(scratchCam->postTransTimer, 0.0f) )
                        {
                            scratchCam->transProgress = scratchCam->transProgress + dt;
                        }
                        else
                        {
                            scratchCam->postTransTimer = scratchCam->postTransTimer - dt;
                            if ( CAM_X87_LT_OR_UNORD(scratchCam->postTransTimer, 0.0f) )
                            {
                                scratchCam->transProgress = -scratchCam->postTransTimer;
                                scratchCam->postTransTimer = 0.0f;
                            }
                        }
                        camera_DropDeadTarget_461223(scratchCam);
                        camera_StepTransform_45E03B(scratchCam, dt);
                        camera_StepWithInput_45F109(viewport, scratchCam, dt);
                    }
                }
            }
        }
        camera_StepPitchYawInput_46078C(viewport_States_705000[vpIdx].activeCamera, dt);
        if ( (viewport_States_705000[vpIdx].activeCamera->flagWord & CAM_FLAG_LOS_ADJUST) != 0 )
            camera_AdjustForLineOfSight_4604C6(viewport_States_705000[vpIdx].activeCamera, dt);
    }
}

void __cdecl camera_DropDeadTarget_461223(camera_state *cam)
{
    if ( cam->targetId != 0xFFFF && message_GetSubscriptionTarget_46EACF(cam->targetId) == 0xFFFF )
    {
        cam->type = CAM_LOOK_AT;
        cam->subtype = 0;
        camera_ReleaseTargetMessage_45F0D1(cam);
    }
}

void __cdecl camera_TickFollowInterpForAnchor_46127B(
        int viewport,
        float defaultDist,
        float targetDist,
        math_matrix4x3 *anchor,
        float accelScale,
        float dt)
{
    float         lerpT;
    float         lerpT2;
    int           subtype;
    math_vec3     offsetGoal;
    int           slotIdx;
    camera_state *cam;
    math_vec3     vecGoal;

    if ( !camera_FreeLookEnableA_7051F6 && !camera_FreeLookEnableB_7064A0 && !camera_FreezeAll_7051F5 )
    {
        for ( slotIdx = 0; slotIdx < 16; ++slotIdx )
        {
            cam = &camera_Ring_705520[viewport][slotIdx];
            if ( (cam->flagWord & CAM_FLAG_ACTIVE) != 0 && cam->type == CAM_FOLLOW_INTERP && cam->targetMatrix == anchor )
            {
                subtype = cam->subtype;
                if ( subtype == 2 )
                {
                    cam->prevTargetDist = targetDist / 5.0f;
                }
                else if ( subtype == 3 )
                {
                    cam->prevTargetDist = targetDist;
                }
                else
                {
                    cam->prevTargetDist = defaultDist;
                    cam->maxAccelFactor = accelScale * cam->defaultDamping;
                }
                if ( (loadsave_Flags_70423C[viewport] & 0x2000000) != 0
                  && controller_IsEventActive_46833E(viewport, 16)
                  && ((loadsave_Flags_70423C[viewport] & 1) != 0 || camera_PausedExceptBlend_704FED)
                  && (world_CraftSlots_704D40[viewport].cv.stateFlags & 2) == 0
                  && (viewport_States_705000[viewport].activeCamera->flagWord & CAM_FLAG_CINEMATIC) == 0 )
                {
                    cam->rollOverride = cam->rollOverride + dt;
                    if ( cam->rollOverride > 1.0f )  /* test ah,41h: NaN not clamped */
                        cam->rollOverride = 1.0f;
                }
                else
                {
                    cam->rollOverride = cam->rollOverride - dt;
                    /* test ah,1: < 0 or NaN -> 0 */
                    if ( CAM_X87_LT_OR_UNORD(cam->rollOverride, 0.0f) )
                        cam->rollOverride = 0.0f;
                }
                if ( world_CraftSlots_704D40[cam->viewport].cv.craftType == 8 && cam->mode < 2 )
                {
                    if ( controller_IsEventActive_46833E(cam->viewport, 16)
                      && ((loadsave_Flags_70423C[cam->viewport] & 1) != 0 || camera_PausedExceptBlend_704FED) )
                    {
                        cam->prevTargetDist = targetDist / 2.0f;
                        if ( controller_IsEventActive_46833E(cam->viewport, 10)
                          || controller_IsEventActive_46833E(cam->viewport, 11) )
                        {
                            cam->prevTargetDist = targetDist;
                        }
                        offsetGoal.x = 0.0f;
                        offsetGoal.y = 0.0f;
                        offsetGoal.z = cam->targetOffsetDefault.z;
                    }
                    else
                    {
                        offsetGoal.x = 0.0f;
                        offsetGoal.y = 0.0f;
                        offsetGoal.z = cam->targetOffsetDefault.z;
                    }
                }
                else
                {
                    offsetGoal.x = 0.0f;
                    offsetGoal.y = 0.0f;
                    offsetGoal.z = cam->targetOffsetDefault.z;
                }
                vecGoal.x = 0.0f;
                vecGoal.y = 0.0f;
                vecGoal.z = cam->targetVecDefault.z;
                lerpT = cam->rollOverride / 1.0f;
                camera_LerpVec3_4615D7(&cam->targetOffset, &offsetGoal, &cam->targetOffsetDefault, lerpT);
                lerpT2 = cam->rollOverride / 1.0f;
                camera_LerpVec3_4615D7(&cam->targetVec, &vecGoal, &cam->targetVecDefault, lerpT2);
            }
        }
    }
}

void __cdecl camera_LerpVec3_4615D7(math_vec3 *out, math_vec3 *target, math_vec3 *base, float t)
{
    math_vec3 vec;

    vec.x = target->x - base->x;
    vec.y = target->y - base->y;
    vec.z = target->z - base->z;
    math_Vec3ScaledAdd_477A9B(out, base, t, &vec);
}

void __cdecl camera_RestartCameras_46444D(int viewport)
{
    viewport_States_705000[viewport].activeCamera->flagWord &= 0xFFFEu;
    camera_ReleaseTargetMessage_45F0D1(viewport_States_705000[viewport].activeCamera);
    camera_InitForCraftType_462E52(
        viewport,
        world_CraftSlots_704D40[viewport].cv.craftType,
        &world_CraftSlots_704D40[viewport].cv.pose);
}

void __cdecl camera_ClearRenderQueues_4644C2(void)
{
    int             i;
    viewport_state *vp;

    if ( camera_SecondaryViewActive_7051F8 == 1 )
    {
        camera_AltViewportPtr_7064A8->viewCamera.sceneRoot = NULL;
        camera_AltViewportPtr_7064A8->viewCamera.overlayPass0 = NULL;
        camera_AltViewportPtr_7064A8->viewCamera.overlayPass1 = NULL;
        camera_AltViewportPtr_7064A8->renderListHud = NULL;
        camera_AltViewportPtr_7064A8->renderListCockpit = NULL;
        camera_AltViewportPtr_7064A8->renderListSecondary = NULL;
        camera_AltViewportPtr_7064A8->renderListBackground = NULL;
    }
    else
    {
        for ( i = 0; i < 1; ++i )
        {
            vp = &viewport_States_705000[i];
            vp->viewCamera.sceneRoot = NULL;
            vp->viewCamera.overlayPass0 = NULL;
            vp->viewCamera.overlayPass1 = NULL;
            vp->renderListHud = NULL;
            vp->renderListCockpit = NULL;
            vp->renderListSecondary = NULL;
            vp->renderListBackground = NULL;
        }
    }
}

void __cdecl camera_TickFrame_4645A1(float dt)
{
    int i;

    camera_StepAllForViewport_4601D3(dt);
    for ( i = 0; i < 1; ++i )
    {
        if ( viewport_States_705000[i].activeFlag )
            camera_PublishViewMatrix_45DAF0(&viewport_States_705000[i].viewCamera, viewport_States_705000[i].activeCamera);
    }
}

void __cdecl camera_BuildRenderCommands_464604(void)
{
    float                       savedFarClip;
    float                       savedNearClip;
    math_matrix4x3              savedViewMatrix;
    struct hal_scene_node *savedSceneList;
    int                         i;
    viewport_state             *vp;
    struct layer               *savedOverlay1;
    struct layer               *savedOverlay0;

    for ( i = 0; i < 1; ++i )
    {
        vp = &viewport_States_705000[i];
        if ( !vp->activeFlag )
            continue;
        if ( (hal_GetRendererQuirkClass_56F040() & 3) != 0 )
        {
            hal_SetClipRegionList_56DF70(NULL);
            hal_SetClearEnabled_56EA90(1u);
        }
        else if ( game_levelId_704264 == GAME_LV_TALORAAN )
        {
            hal_SetClearEnabled_56EA90(0);
        }
        else if ( vp->clipRegionList.count )
        {
            hal_SetClipRegionList_56DF70(&vp->clipRegionList);
            hal_SetClearEnabled_56EA90(1u);
        }
        else if ( game_levelId_704264 == GAME_LV_KILE_II )
        {
            hal_SetClipRegionList_56DF70(NULL);
            hal_SetClearEnabled_56EA90(1u);
        }
        else
        {
            hal_SetClearEnabled_56EA90(0);
        }
        savedSceneList = vp->viewCamera.sceneRoot;
        vp->viewCamera.sceneRoot = (struct hal_scene_node *)vp->renderListBackground;
        savedOverlay1 = vp->viewCamera.overlayPass1;
        savedOverlay0 = vp->viewCamera.overlayPass0;
        vp->viewCamera.overlayPass0 = NULL;
        vp->viewCamera.overlayPass1 = NULL;
        hal_BuildViewportCommands_56D110((struct hal_scene_view *)&vp->viewCamera);
        hal_FlushPass_56E330();
        hal_SetClearEnabled_56EA90(0);
        vp->viewCamera.sceneRoot = (struct hal_scene_node *)vp->renderListSecondary;
        vp->viewCamera.overlayPass0 = NULL;
        vp->viewCamera.overlayPass1 = NULL;
        hal_BuildViewportCommands_56D110((struct hal_scene_view *)&vp->viewCamera);
        hal_FlushPass_56E330();
        hal_SetClearEnabled_56EA90(0);
        vp->viewCamera.sceneRoot = savedSceneList;
        hal_BuildViewportCommands_56D110((struct hal_scene_view *)&vp->viewCamera);
        vp->viewCamera.sceneRoot = (struct hal_scene_node *)vp->renderListCockpit;
        if ( vp->viewCamera.sceneRoot )
        {
            hal_FlushPass_56E330();
            savedNearClip = vp->viewCamera.nearClip;
            savedFarClip = vp->viewCamera.farClip;
            cockpit_GetClipPlanes_40E371(&vp->viewCamera.nearClip, &vp->viewCamera.farClip);
            hal_SetClearEnabled_56EA90(1u);
            hal_SetClearColorEnabled_56EAB0(0);
            hal_SetClearDepthEnabled_56EAA0(1);
            hal_SetClipRegionList_56DF70(NULL);
            hal_BuildViewportCommands_56D110((struct hal_scene_view *)&vp->viewCamera);
            hal_SetClearColorEnabled_56EAB0(1);
            hal_SetClearEnabled_56EA90(0);
            vp->viewCamera.nearClip = savedNearClip;
            vp->viewCamera.farClip = savedFarClip;
        }
        hal_FlushPass_56E330();
        vp->viewCamera.overlayPass1 = savedOverlay1;
        vp->viewCamera.overlayPass0 = savedOverlay0;
        vp->viewCamera.sceneRoot = (struct hal_scene_node *)vp->renderListHud;
        memcpy(&savedViewMatrix, &vp->viewCamera.matrix, sizeof(savedViewMatrix));
        math_SetIdentity_568550(&vp->viewCamera.matrix);
        hal_BuildViewportCommands_56D110((struct hal_scene_view *)&vp->viewCamera);
        memcpy(&vp->viewCamera.matrix, &savedViewMatrix, sizeof(vp->viewCamera.matrix));
    }
}
