/**
 * @file camera_setup.c
 * @brief Camera subsystem lifecycle, ring initialisation and the scripted /
 *        cinematic camera setups (random orbit / scenic / death views,
 *        message-target camera, control-point camera, cable cam, script
 *        events).
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include "internal/camera_internal.h"

void __cdecl camera_ResetDeepCopyInstances_461624(void)
{
    struct object_deepcopy_instance *inst;
    int                              slotIdx;
    int                              vpIdx;

    for ( vpIdx = 0; vpIdx < 1; ++vpIdx )
    {
        for ( slotIdx = 0; slotIdx < 2; ++slotIdx )
        {
            inst = &camera_DeepCopyInstances_705140[vpIdx][slotIdx];
            inst->header.modelData = 0;
            inst->header.lodDepths = 0;
            inst->header.flagWord = (uint16_t)(inst->header.flagWord & 0xFF00u);  /* byte store on the low byte */
            inst->part0.links[0] = 0;
            inst->part0.links[1] = 0;
            inst->part0.links[2] = 0;
            inst->part0.links[3] = 0;
            inst->part0.extras = 0;
            inst->part0.unused14 = 0;
            inst->part0.matrix.m[1] = 1.0f;
            inst->part0.matrix.m[0] = 1.0f;
            inst->part0.unused18 = 1.0f;
            inst->part0.matrix.m[2] = 0.0f;
            inst->part0.matrix.m[3] = 1.0f;
        }
    }
}

void __cdecl camera_InitSubsystem_461711(void)
{
    int             viewport;
    int             activateIdx;
    hal_scene_view    *altView;
    viewport_state *vp;

    camera_SecondaryViewActive_7051F8 = 1;
    for ( viewport = 0; viewport < 1; ++viewport )
    {
        camera_ResetViewport_46253D(viewport);
        vp = &viewport_States_705000[viewport];
        vp->activeFlag = 0;
        vp->activeCamera = camera_Ring_705520[viewport];
        vp->viewCamera.sceneRoot = NULL;
        vp->viewCamera.lightList = NULL;
        vp->viewCamera.overlayPass0 = NULL;
        vp->viewCamera.overlayPass1 = NULL;
        vp->viewCamera.viewportWidth = camera_DefaultViewportRects_5F5640[viewport].viewportWidth;
        vp->viewCamera.viewportHeight = camera_DefaultViewportRects_5F5640[viewport].viewportHeight;
        vp->viewCamera.centerX = camera_DefaultViewportRects_5F5640[viewport].halfWidth;
        vp->viewCamera.centerY = camera_DefaultViewportRects_5F5640[viewport].halfHeight;
        vp->viewCamera.fov = 65.0f;          /* 0x42820000 */
        vp->viewCamera.nearClip = 0.1171875f; /* 0x3DF00000 */
        vp->viewCamera.farClip = 93.75f;     /* 0x42BB8000 */
        math_SetIdentity_568550(&vp->viewCamera.matrix);
    }
    camera_AltViewportPtr_7064A8 = viewport_States_705000;
    if ( camera_SecondaryViewActive_7051F8 == 1 )
    {
        camera_AltViewportPtr_7064A8->activeFlag = 1;
        altView = &camera_AltViewportPtr_7064A8->viewCamera;
        altView->viewportWidth = app_GetXResolution_46CA7A();   /* 16-bit unsigned */
        altView->viewportHeight = app_GetYResolution_46CA85();
        altView->centerX = altView->viewportWidth / 2;        /* signed int / 2 */
        altView->centerY = altView->viewportHeight / 2;
    }
    else
    {
        for ( activateIdx = 0; activateIdx < 1; ++activateIdx )
            viewport_States_705000[activateIdx].activeFlag = 1;
    }
}

void __cdecl camera_ActivateScratchSlot_46227F(int viewport, int scratchIdx, char inheritPose)
{
    camera_state *outgoing;
    camera_state *cam;

    outgoing = viewport_States_705000[viewport].activeCamera;
    cam = &camera_TransitionScratch_7064C0[viewport][scratchIdx];
    if ( outgoing != cam )
    {
        outgoing->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
        if ( outgoing->type == CAM_HANDOFF )
        {
            camera_ReleaseTargetMessage_45F0D1(outgoing->transSrc);
            outgoing->transSrc->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
            camera_ReleaseTargetMessage_45F0D1(outgoing->transDst);
            outgoing->transDst->flagWord &= (uint16_t)~CAM_FLAG_ACTIVE;
        }
        camera_ReleaseTargetMessage_45F0D1(outgoing);
        viewport_States_705000[viewport].activeCamera = cam;
        cam->flagWord |= CAM_FLAG_ACTIVE;  /* byte OR on the low byte */
        if ( (cam->flagWord & CAM_FLAG_CYCLE_TIMER) == 0 )
        {
            if ( inheritPose )
            {
                memcpy(&cam->matrix, &outgoing->matrix, sizeof(cam->matrix));
                cam->pos.x = cam->matrix.m[9];
                cam->pos.y = cam->matrix.m[10];
                cam->pos.z = cam->matrix.m[11];
                cam->dampingFactor = cam->defaultDamping;
                cam->maxAccelFactor = cam->defaultDamping;
            }
        }
        camera_StepTransform_45E03B(cam, 0.033333335f);  /* 0x3D088889 */
        camera_StepWithInput_45F109(&viewport_States_705000[cam->viewport], cam, 0.033333335f);
        audio_PublishEyePosition_45D89B();
    }
}

int __cdecl camera_SpawnAtstCheatCraft_462421(int viewport)
{
    uint16_t                   cockpitMsgId;
    float                      initData[8];
    char                       path[80];
    viewport_controller_state *slot;

    if ( (game_CheatFlags_704248[0] & CHEATF_AT_ST) == 0 )
        return camera_Ring_705520[viewport][0].mode & 0x100;
    if ( game_levelId_704264 == GAME_LV_TALORAAN
      || game_levelId_704264 == GAME_LV_CALAMARI
      || game_levelId_704264 == GAME_LV_DEATH_STAR )
    {
        return camera_Ring_705520[viewport][0].mode & 0x10;
    }
    slot = &world_CraftSlots_704D40[viewport];
    slot->cv.selectedCraftIdx = 0;
    sprintf(path, IMP_STUFF_ATST_HI_PATH_5F7C84);
    object_LoadModel_46FA6C(path, 0, 0, 0);
    initData[0] = 0.0f;  /* only [0] is written; the same buffer feeds both objects */
    message_NewObject_46DB96(rsmath_HandleMessage_4783A7, initData, (enum message_FlagWord)2, 0x64u);
    sprintf(path, PL_CRAFTS_C_XWG_PATH_5F7C98);
    object_LoadModel_46FA6C(path, 0, 0, 0);
    cockpitMsgId = message_NewObject_46DB96(cockpit_HandleMessage_40D762, initData, MSG_OMEM_SKIP, 0x64u);
    slot->cv.cockpitMsgId = cockpitMsgId;
    return (camera_Ring_705520[viewport][0].mode & 8) == 0;
}

void __cdecl camera_ResetViewport_46253D(int viewport)
{
    int           ringIdx;
    int           scratchIdx;
    camera_state *cam;
    camera_state *scratchCam;

    viewport_States_705000[viewport].activeCamera = &camera_Ring_705520[viewport][2];
    for ( ringIdx = 0; ringIdx < 16; ++ringIdx )
    {
        cam = &camera_Ring_705520[viewport][ringIdx];
        cam->mode = ringIdx;
        cam->viewport = viewport;
        camera_ResetState_462633(cam);
    }
    for ( scratchIdx = 0; scratchIdx < 4; ++scratchIdx )
    {
        scratchCam = &camera_TransitionScratch_7064C0[viewport][scratchIdx];
        scratchCam->mode = scratchIdx;
        scratchCam->viewport = viewport;
        camera_ResetState_462633(scratchCam);
        scratchCam->flagWord = CAM_FLAG_CINEMATIC;
    }
    audio_PublishEyePosition_45D89B();
    camera_SpectacleCamPending_64AEA8 = 0;
    camera_LastTargetMessageId_5F7838 = 0xFFFF;
    math_SetIdentity_568550(&camera_ScratchMatrix_64AE78);
}

void __cdecl camera_ResetState_462633(camera_state *cam)
{
    cam->type = CAM_LOOK_AT;
    cam->subtype = 0;
    cam->flagWord = 0;
    math_SetIdentity_568550(&cam->matrix);
    cam->targetOffset.x = 0.0f;
    cam->targetOffset.y = 0.0f;
    cam->targetOffset.z = 0.0f;
    cam->targetOffsetDefault.x = 0.0f;
    cam->targetOffsetDefault.y = 0.0f;
    cam->targetOffsetDefault.z = 0.0f;
    cam->targetVec.x = 0.0f;
    cam->targetVec.y = 0.0f;
    cam->targetVec.z = 0.0f;
    cam->targetVecDefault.x = 0.0f;
    cam->targetVecDefault.y = 0.0f;
    cam->targetVecDefault.z = 0.0f;
    cam->pos.x = 0.0f;
    cam->pos.y = 0.0f;
    cam->pos.z = 0.0f;
    cam->hpr.x = 0.0f;
    cam->hpr.y = 0.0f;
    cam->hpr.z = 0.0f;
    cam->matrixSrc = &math_IdentityMatrix_5F8468;
    cam->targetMatrix = &math_IdentityMatrix_5F8468;
    cam->altPos = NULL;
    cam->prevTargetDist = 0.0f;
    cam->dampingFactor = 0.0f;
    cam->maxAccelFactor = 0.0f;
    cam->defaultDamping = 0.0f;
    cam->transSrc = camera_Ring_705520[0];
    cam->transDst = camera_Ring_705520[0];
    cam->transProgress = 0.0f;
    cam->transDuration = 1.0f;
    cam->postTransTimer = 0.0f;
    cam->yawAxisInput = 0.0f;
    cam->orbitYawRate = 0.0f;
    cam->pitchAxisInput = 0.0f;
    cam->orbitDistanceRate = 0.0f;
    cam->yawAxisInputLimit = 80.0f;
    cam->pitchAxisInputLimitMin = -45.0f;
    cam->pitchAxisInputLimitMax = 45.0f;
    cam->catchUpTimer = 0.033333335f;    /* 0x3D088889 */
    cam->rollOverride = 0.0f;
    cam->rollMultiplier = 0.075000003f;  /* 0x3D99999A */
    cam->unknown_B0 = 10.0f;
    cam->cycleTimer = 0.0f;
    cam->targetId = 0xFFFF;
    cam->scriptedActionName = NULL;
    cam->losDebounceTimer = 0.0f;
    cam->minTerrainClearance = 0.3515625f;  /* 0x3EB40000 */
}

void __cdecl camera_FinalizeRingInit_462882(int viewport)
{
    camera_state *firstPersonCam;
    camera_state *lastUsedCam;

    firstPersonCam = &camera_Ring_705520[viewport][13];
    firstPersonCam->flagWord |= CAM_FLAG_NO_VELOCITY;
    viewport_States_705000[viewport].activeCamera = firstPersonCam;
    camera_StepWithInput_45F109(&viewport_States_705000[viewport], firstPersonCam, 0.0f);
    lastUsedCam = &camera_Ring_705520[viewport][world_CraftSlots_704D40[viewport].cv.defaultCamRingIdx];
    if ( world_CraftSlots_704D40[lastUsedCam->viewport].cv.craftType == 8 )
        camera_SetActiveByIndex_45DE4D(viewport, lastUsedCam->mode, 0);
    else
        camera_BeginTransition_45D8F0(
            viewport,
            viewport_States_705000[viewport].activeCamera,
            lastUsedCam,
            &world_CraftSlots_704D40[viewport].cv.matrixSlot,
            1.0f,
            1.0f);
}

void __cdecl camera_InitRing_46296C(
        camera_template *table,
        int viewport,
        math_pose *craftPose,
        float scale,
        int defaultCamRingIdx)
{
    int           craftType;
    int           slotIdx;
    camera_state *cam;
    math_vec3     localOffset;
    math_vec3     worldPos;

    (void)craftPose;
    camera_ResetViewport_46253D(viewport);
    if ( !table )
        _assert(TABLE_NULL_5F7CD4, CAMERA_C_5F7CA8, 3320);
    if ( viewport < 0 )
        _assert(ZERO_LTEQ_V_5F7D10, CAMERA_C_5F7CE4, 3321);
    if ( viewport >= 1 )
        _assert(V_LT_MAX_VIEWPORTS_5F7D44, CAMERA_C_5F7D18, 3322);
    if ( defaultCamRingIdx < 0 )
        _assert(ZERO_LTEQ_NUM_5F7D84, CAMERA_C_5F7D58, 3323);
    if ( defaultCamRingIdx >= 16 )
        _assert(NUM_LT_MAX_CAMERAS_5F7DBC, CAMERA_C_5F7D90, 3324);
    for ( slotIdx = 0; slotIdx < 16; ++slotIdx )
    {
        cam = &camera_Ring_705520[viewport][slotIdx];
        cam->subtype = table->subtype;
        cam->type = table->type;
        cam->flagWord = table->flagWord;
        cam->maxAccelFactor = table->damping;
        cam->defaultDamping = table->damping;
        cam->dampingFactor = table->damping;
        math_Vec3Scale_477A6B(&cam->pos, scale, &table->pos);
        cam->matrix.m[9] = cam->pos.x;
        cam->matrix.m[10] = cam->pos.y;
        cam->matrix.m[11] = cam->pos.z;
        math_Vec3Scale_477A6B(&cam->hpr, scale, &table->hpr);
        math_Vec3Scale_477A6B(&cam->targetOffset, scale, &table->anchorOffset);
        math_Vec3Scale_477A6B(&cam->targetOffsetDefault, scale, &table->anchorOffset);
        math_Vec3Scale_477A6B(&cam->targetVec, scale, &table->anchorVec);
        math_Vec3Scale_477A6B(&cam->targetVecDefault, scale, &table->anchorVec);
        if ( cam->type == CAM_FOLLOW )
        {
            cam->matrixSrc = &world_CraftSlots_704D40[viewport].cv.matrixSlot;
            if ( cam->subtype == 3 )
            {
                cam->targetMatrix = NULL;
                cam->yawAxisInputLimit = camera_InputLimitsByType_5E8D98[world_CraftSlots_704D40[viewport].cv.craftType].yawLimit;
                cam->pitchAxisInputLimitMin = camera_InputLimitsByType_5E8D98[world_CraftSlots_704D40[viewport].cv.craftType].pitchLimitMin;
                cam->pitchAxisInputLimitMax = 5.0f;
            }
            else
            {
                cam->targetMatrix = &world_CraftSlots_704D40[viewport].cv.matrixSlot;
            }
            cam->altPos = &world_CraftSlots_704D40[viewport].cv.lastAngDeltaEuler;
            memcpy(&cam->matrix, cam->matrixSrc, sizeof(cam->matrix));
            localOffset = cam->targetOffset;
            math_TransformPoint_568950(&cam->matrix, &localOffset, &worldPos);
            *(math_vec3 *)&cam->matrix.m[9] = worldPos;
            cam->pos = worldPos;
            if ( (cam->flagWord & CAM_FLAG_BANKED_ORBIT) != 0 )
            {
                cam->yawAxisInput = table->hpr.x;    /* unscaled template values */
                cam->pitchAxisInput = table->hpr.y;
            }
        }
        else if ( cam->type > CAM_FOLLOW && cam->type <= CAM_FOLLOW_INTERP )
        {
            if ( cam->subtype == 2 )
                cam->altPos = &world_CraftSlots_704D40[viewport].cv.lastAngDeltaEuler;
            cam->dampingFactor = cam->maxAccelFactor;
            cam->matrixSrc = &world_CraftSlots_704D40[viewport].cv.matrixSlot;
            cam->targetMatrix = &world_CraftSlots_704D40[viewport].cv.matrixSlot;
            memcpy(&cam->matrix, cam->targetMatrix, sizeof(cam->matrix));
            math_Vec3Scale_477A6B(&localOffset, 0.25f, &table->pos);  /* unscaled template pos */
            math_TransformPoint_568950(&cam->matrix, &localOffset, &worldPos);
            *(math_vec3 *)&cam->matrix.m[9] = worldPos;
            cam->pos = worldPos;
        }
        else
        {
            cam->targetMatrix = &math_IdentityMatrix_5F8468;
        }
        craftType = world_CraftSlots_704D40[viewport].cv.craftType;
        if ( craftType == 3 )
            cam->rollMultiplier = 0.050000001f;  /* 0x3D4CCCCD */
        else if ( craftType == 4 )
            cam->rollMultiplier = 0.064999998f;  /* 0x3D851EB8 */
        else
            cam->rollMultiplier = 0.075000003f;  /* 0x3D99999A */
        camera_ConstrainToTerrain_45EB30(cam);
        ++table;
    }
    camera_FinalizeRingInit_462882(viewport);
    audio_PublishEyePosition_45D89B();
    camera_SpectacleCamPending_64AEA8 = 0;
    camera_LastTargetMessageId_5F7838 = 0xFFFF;
    math_SetIdentity_568550(&camera_ScratchMatrix_64AE78);
}

void __cdecl camera_InitForCraftType_462E52(int viewport, int craftType, math_pose *craftPose)
{
    if ( viewport )
        _assert(ZERO_LTEQ_V_AND_V_LT_MAX_VIEWPORTS_5F7DFC, CAMERA_C_5F7DD0, 3464);
    if ( craftType >= 9 )
        _assert(TYPE_LT_MAX_PLAYER_CRAFTS_5F7E48, CAMERA_C_5F7E1C, 3465);
    camera_InitRing_46296C(
        camera_TablesByCraftType_5F7810[craftType],
        viewport,
        craftPose,
        0.046875f,  /* 0x3D400000 */
        world_CraftSlots_704D40[viewport].cv.defaultCamRingIdx);
}

void __cdecl camera_SetupRandomOrbitCam_462EC7(struct craft_state *cv)
{
    int             rndPitch;
    int             rndYaw;
    int             rndDist;
    camera_state   *cam;
    math_matrix4x3 *craftMatrix;

    craftMatrix = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
    cam = &camera_TransitionScratch_7064C0[cv->worldSlot][1];
    camera_ResetState_462633(cam);
    cam->flagWord = CAM_FLAG_ACTIVE | CAM_FLAG_ROLL_OVERRIDE | CAM_FLAG_CINEMATIC | CAM_FLAG_LOS_ADJUST;  /* 16-bit store 0x53 */
    cam->prevTargetDist = 1.0f;
    cam->minTerrainClearance = 1.5f;
    cam->type = CAM_FOLLOW_TARGET;
    cam->subtype = 0;
    cam->maxAccelFactor = 0.0f;
    cam->dampingFactor = 0.0f;
    /* rand #1 (0x462F73): (r - 64.0f) / 6.4000001f in x87, rounded to double for fabs; + 10.0 * 0.25 (doubles) */
    rndDist = rand() & 0x7F;
    cam->prevTargetDist = (float)((fabs(((double)rndDist - (double)64.0f) / (double)6.4000001f) + 10.0) * 0.25);
    cam->orbitDistanceRate = 0.0f;
    cam->rollMultiplier = 0.075000003f;
    /* rand #2 (0x462FCA) */
    rndYaw = rand() & 0x7F;
    cam->yawAxisInput = (float)fabs(((double)rndYaw - (double)64.0f) / (double)0.17777778f);
    cam->orbitYawRate = 0.0f;
    /* rand #3 (0x463008) */
    rndPitch = rand() & 0x7F;
    cam->pitchAxisInput = (float)fabs(((double)rndPitch - (double)64.0f) / (double)1.0666667f);
    cam->targetOffset.x = 0.0f;
    cam->targetOffset.y = 0.0f;
    cam->targetOffset.z = 0.0f;
    cam->targetOffsetDefault.x = cam->targetOffset.x;
    cam->targetOffsetDefault.y = cam->targetOffset.y;
    cam->targetOffsetDefault.z = cam->targetOffset.z;
    memcpy(&cam->matrix, &viewport_States_705000[cv->worldSlot].activeCamera->matrix, sizeof(cam->matrix));
    cam->pos.x = cam->matrix.m[9];
    cam->pos.y = cam->matrix.m[10];
    cam->pos.z = cam->matrix.m[11];
    camera_ConstrainToTerrain_45EB30(cam);
    cam->matrixSrc = craftMatrix;
    cam->targetMatrix = craftMatrix;
    cam->targetVec.x = 0.0f;
    cam->targetVec.y = 0.0f;
    cam->targetVec.z = 0.0f;
    cam->targetVecDefault.x = 0.0f;
    cam->targetVecDefault.y = 0.0f;
    cam->targetVecDefault.z = 0.0f;
    camera_TickOrbitFollow_45EEA3(cam, 0.033333335f);
    camera_ActivateScratchSlot_46227F(cv->worldSlot, 1, 0);
}

void __cdecl camera_SetupRandomScenicCam_46314F(struct craft_state *cv)
{
    float           velScale;
    float           yawDegrees;
    int             rndPitch2;
    int             rndYawSign2;
    int             rndYaw2;
    int             rndDist2;
    int             rndYawSign1;
    int             rndYaw1;
    int             rndDist1;
    int             rndOffsetX;
    int             rndYawDeg;
    float           offsetScale;
    int             rndOffsetScale;
    camera_state   *cam;
    math_vec3       offset;
    math_vec3       fwdDir;
    math_vec3       shotPos;
    uint16_t        shotKind;
    float           unusedShotParam;
    math_matrix4x3 *craftMatrix;
    math_quat       yawQuat;

    if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3 || (rand() & 3) == 0 )  /* rand #0 (0x463177) */
    {
        craftMatrix = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
        cam = &camera_TransitionScratch_7064C0[cv->worldSlot][1];
        camera_ResetState_462633(cam);
        cam->flagWord |= 0x53u;  /* byte OR on the low byte */
        cam->prevTargetDist = 1.0f;
        cam->minTerrainClearance = 1.5f;
        shotKind = (uint16_t)(rand() & 3);  /* 0x4631ED */
        if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype == 2 )
            shotKind = 3;
        fwdDir.x = craftMatrix->m[2];
        fwdDir.y = craftMatrix->m[5];
        fwdDir.z = craftMatrix->m[8];
        switch ( shotKind )
        {
            case 1u:
                cam->type = CAM_FOLLOW_TARGET;
                cam->subtype = 4;
                rndDist1 = rand() & 0x7F;  /* 0x463410 */
                cam->prevTargetDist = (float)((fabs(((double)rndDist1 - (double)64.0f) / (double)6.4000001f) + 10.0) * 0.25);
                cam->orbitDistanceRate = -0.125f;
                rndYaw1 = rand() & 0x7F;   /* 0x46345A */
                cam->yawAxisInput = (float)fabs(((double)rndYaw1 - (double)64.0f) / (double)0.17777778f);
                rndYawSign1 = rand() & 0x7F;  /* 0x46348B */
                /* 0x4634B3 fcomp 0.5 + test ah,1: x < 0.5 or NaN -> +45 */
                if ( fabs(((double)rndYawSign1 - (double)64.0f) / (double)64.0f) >= 0.5 )
                    cam->orbitYawRate = -45.0f;
                else
                    cam->orbitYawRate = 45.0f;
                cam->pitchAxisInput = 45.0f;
                cam->targetOffset.x = 0.0f;
                cam->targetOffset.y = 0.0f;
                cam->targetOffset.z = 0.0f;
                unusedShotParam = -1.0f;
                memcpy(&cam->matrix, &viewport_States_705000[cv->worldSlot].activeCamera->matrix, sizeof(cam->matrix));
                break;
            case 2u:
                cam->type = CAM_FOLLOW_TARGET;
                cam->subtype = 4;
                cam->maxAccelFactor = 5.0f;
                cam->dampingFactor = 5.0f;
                rndDist2 = rand() & 0x7F;  /* 0x463564 */
                cam->prevTargetDist = (float)((fabs(((double)rndDist2 - (double)64.0f) / (double)6.4000001f) + 10.0) * 0.25);
                cam->orbitDistanceRate = 0.0f;
                cam->rollMultiplier = 0.075000003f;
                cam->flagWord |= CAM_FLAG_LOS_ADJUST;  /* byte OR */
                rndYaw2 = rand() & 0x7F;   /* 0x4635C9 */
                cam->yawAxisInput = (float)fabs(((double)rndYaw2 - (double)64.0f) / (double)0.17777778f);
                cam->orbitYawRate = 0.0f;
                rndYawSign2 = rand() & 0x7F;  /* 0x463607 */
                /* 0x46362F test ah,1: x < 0.5 or NaN negates */
                if ( CAM_X87_LT_OR_UNORD(fabs(((double)rndYawSign2 - (double)64.0f) / (double)64.0f), 0.5) )
                    cam->yawAxisInput = -cam->yawAxisInput;
                rndPitch2 = rand() & 0x7F;  /* 0x463650 */
                cam->pitchAxisInput = (float)fabs(((double)rndPitch2 - (double)64.0f) / (double)1.0666667f);
                cam->targetOffset.x = 0.0f;
                cam->targetOffset.y = 0.0f;
                cam->targetOffset.z = 0.0f;
                unusedShotParam = -1.0f;
                memcpy(&cam->matrix, &viewport_States_705000[cv->worldSlot].activeCamera->matrix, sizeof(cam->matrix));
                break;
            case 3u:
                cam->type = CAM_FOLLOW_INTERP;
                cam->subtype = 1;
                cam->maxAccelFactor = 6.0f;
                cam->dampingFactor = 6.0f;
                cam->prevTargetDist = 0.625f;
                cam->orbitDistanceRate = 0.0f;
                rndOffsetX = rand() & 0x7F;  /* 0x463716: float constants only, one fstp float */
                cam->targetOffset.x = (float)(((double)rndOffsetX - (double)64.0f) / (double)21.333334f * (double)0.25f);
                cam->targetOffset.y = -0.375f;
                cam->targetOffset.z = -0.75f;
                cam->rollMultiplier = 0.050000001f;
                unusedShotParam = 1.0f;
                memcpy(&cam->matrix, &viewport_States_705000[cv->worldSlot].activeCamera->matrix, sizeof(cam->matrix));
                break;
            default:
                cam->type = CAM_FOLLOW_TARGET;
                cam->subtype = 0;
                cam->flagWord |= 0x48u;  /* byte OR */
                memcpy(&cam->matrix, craftMatrix, sizeof(cam->matrix));
                cam->targetVec.x = 0.0f;
                cam->targetVec.y = 0.0f;
                cam->targetVec.z = 0.0f;
                fwdDir.y = 0.0f;
                math_Vec3Normalize_477A20(&fwdDir);
                velScale = cv->velMag * 2.0f;
                math_Vec3Scale_477A6B(&offset, velScale, &fwdDir);
                shotPos = *(math_vec3 *)&craftMatrix->m[9];
                shotPos.x = offset.x + shotPos.x;
                shotPos.y = offset.y + shotPos.y;
                shotPos.z = offset.z + shotPos.z;
                rndYawDeg = rand() & 0x7F;  /* 0x463321: degrees, float constants */
                yawDegrees = (float)(((double)rndYawDeg - (double)64.0f) / (double)0.71111113f);
                math_QuatFromAxisIndex_568BB0(&yawQuat, 1u, yawDegrees);
                fwdDir.y = 0.0f;
                math_Vec3Normalize_477A20(&fwdDir);  /* redundant second normalise */
                rndOffsetScale = rand() & 0x7F;  /* 0x463360 */
                offsetScale = (float)(fabs(((double)rndOffsetScale - (double)64.0f) / (double)64.0f) + 1.0);
                math_Vec3Scale_477A6B(&fwdDir, offsetScale, &fwdDir);
                math_QuatRotateVector_568D90(&yawQuat, &fwdDir, &offset);
                shotPos.x = offset.x + shotPos.x;
                shotPos.y = offset.y + shotPos.y;
                shotPos.z = offset.z + shotPos.z;
                *(math_vec3 *)&cam->matrix.m[9] = shotPos;
                camera_ConstrainToTerrain_45EB30(cam);
                unusedShotParam = 0.0f;
                break;
        }
        if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3
          || !viewport_States_705000[cv->worldSlot].activeCamera->subtype
          || (viewport_States_705000[cv->worldSlot].activeCamera->flagWord & CAM_FLAG_CINEMATIC) != 0 )
        {
            unusedShotParam = 0.0f;
        }
        (void)unusedShotParam;
        cam->pos.x = cam->matrix.m[9];
        cam->pos.y = cam->matrix.m[10];
        cam->pos.z = cam->matrix.m[11];
        cam->targetOffsetDefault.x = cam->targetOffset.x;
        cam->targetOffsetDefault.y = cam->targetOffset.y;
        cam->targetOffsetDefault.z = cam->targetOffset.z;
        camera_ConstrainToTerrain_45EB30(cam);
        cam->matrixSrc = craftMatrix;
        cam->targetMatrix = craftMatrix;
        cam->targetVec.x = 0.0f;
        cam->targetVec.y = 0.0f;
        cam->targetVec.z = 0.0f;
        cam->targetVecDefault.x = 0.0f;
        cam->targetVecDefault.y = 0.0f;
        cam->targetVecDefault.z = 0.0f;
        cam->minTerrainClearance = 0.3515625f;
        cam->defaultDamping = cam->maxAccelFactor;
        cam->altPos = NULL;
        cam->catchUpTimer = 0.0f;
        camera_ActivateScratchSlot_46227F(cv->worldSlot, 1, 0);
    }
}

void __cdecl camera_UpdateTargetCamLead_4638EB(int viewport, float dt)
{
    math_vec3     horizDir;
    camera_state *leadCam;
    math_vec3     leadPos;
    math_vec3     targetPos;

    (void)dt;
    if ( !camera_SpectacleCamPending_64AEA8 )
    {
        leadCam = &camera_TransitionScratch_7064C0[viewport][3];
        if ( (leadCam->flagWord & CAM_FLAG_ACTIVE) != 0 )
        {
            memcpy(leadCam->matrixSrc, &world_CraftSlots_704D40[viewport].cv.matrixSlot, sizeof(math_matrix4x3));
            leadPos.x = 0.0f;
            leadPos.y = -1.0f;
            leadPos.z = 0.75f;
            math_TransformPoint_568950(leadCam->matrixSrc, &leadPos, &leadPos);
            targetPos = *(math_vec3 *)&leadCam->targetMatrix->m[9];
            leadPos.x = leadPos.x - targetPos.x;
            leadPos.y = leadPos.y - targetPos.y;
            leadPos.z = leadPos.z - targetPos.z;
            horizDir.x = leadPos.x;
            horizDir.z = leadPos.z;
            horizDir.y = 0.0f;
            math_Vec3Normalize_477A20(&horizDir);
            math_Vec3Scale_477A6B(&horizDir, 2.0f, &horizDir);
            horizDir.x = leadPos.x + horizDir.x;
            horizDir.y = leadPos.y + horizDir.y;
            horizDir.z = leadPos.z + horizDir.z;
            leadPos.x = targetPos.x + horizDir.x;
            leadPos.y = targetPos.y + horizDir.y;
            leadPos.z = targetPos.z + horizDir.z;
            leadPos.y = leadPos.y - 0.25f;  /* Y-down: the lead point moves up */
            *(math_vec3 *)&camera_ScratchMatrix_64AE78.m[9] = leadPos;
        }
    }
}

void __cdecl camera_TriggerCableCam_463A47(int viewport)
{
    if ( !mission_PauseFlag_704D28
      && ((viewport_States_705000[viewport].activeCamera->flagWord & CAM_FLAG_CINEMATIC) == 0
       || viewport_States_705000[viewport].activeCamera->mode == 3) )
    {
        camera_SpectacleCamPending_64AEA8 = 1;
        camera_CutsceneCameraName_64AF08 = camera_CableCamName_5F7834;
        mission_ModeFlags_704D38 |= 0x40;  /* byte OR on the low byte */
    }
}

void __cdecl camera_SetupForMessageTarget_463AA8(int viewport, uint16_t targetId)
{
    struct message_object        *obj;
    camera_state                 *dst;
    struct object_simple_instance *target;

    if ( targetId == 0xFFFF )
        _assert(TARGET_ID_NODE_NIL_5F7E90, CAMERA_C_5F7E64, 3857);
    dst = &camera_TransitionScratch_7064C0[viewport][3];
    camera_ResetState_462633(dst);
    obj = message_GetById_46E422(targetId);
    if ( !obj )
        _assert(OBJ_NOT_NULL_5F7ED4, CAMERA_C_5F7EA8, 3865);
    target = obj->target;
    if ( target )
    {
        dst->targetId = message_Subscribe_46E8D2(0xFFFFu, targetId);
        dst->flagWord = CAM_FLAG_ACTIVE | CAM_FLAG_ROLL_OVERRIDE | CAM_FLAG_CINEMATIC;  /* word store 0x13 */
        dst->targetMatrix = &target->part0.matrix;
        dst->matrixSrc = &camera_ScratchMatrix_64AE78;
        dst->targetOffset.x = 0.0f;
        dst->targetOffset.y = 0.0f;
        dst->targetOffset.z = 0.0f;
        dst->targetOffsetDefault.x = dst->targetOffset.x;
        dst->targetOffsetDefault.y = dst->targetOffset.y;
        dst->targetOffsetDefault.z = dst->targetOffset.z;
        dst->targetVec.x = 0.0f;
        dst->targetVec.y = -7.5f;  /* 0xC0F00000 */
        dst->targetVec.z = 0.0f;
        dst->targetVecDefault.x = dst->targetVec.x;
        dst->targetVecDefault.y = dst->targetVec.y;
        dst->targetVecDefault.z = dst->targetVec.z;
        dst->altPos = NULL;
        dst->rollOverride = 0.0f;
        dst->catchUpTimer = 0.0f;
        dst->cycleTimer = 0.0f;
        camera_SpectacleCamPending_64AEA8 = 0;
        camera_LastTargetMessageId_5F7838 = targetId;
        camera_UpdateTargetCamLead_4638EB(viewport, 0.0f);
        dst->type = CAM_FOLLOW_INTERP;
        dst->subtype = 1;
        dst->prevTargetDist = 0.5f;
        dst->orbitDistanceRate = 0.0f;
        dst->dampingFactor = 0.0f;
        dst->maxAccelFactor = 3.5f;
        dst->defaultDamping = 3.5f;
        dst->minTerrainClearance = 0.3515625f;
        memcpy(&dst->matrix, &viewport_States_705000[viewport].activeCamera->matrix, sizeof(dst->matrix));
        math_DecomposeTransform_477ADC(&dst->matrix, &dst->pos, &dst->hpr);
        if ( viewport_States_705000[viewport].activeCamera->type == CAM_HANDOFF )
            camera_ActivateScratchSlot_46227F(viewport, 3, 1);
        else
            camera_BeginTransition_45D8F0(viewport, viewport_States_705000[viewport].activeCamera, dst, NULL, 1.0f, 0.0f);
    }
}

void __cdecl camera_SetupFromControlPoint_463D33(int viewport, char *cpName)
{
    char                          *targetName;
    camera_state                  *cam;
    math_vec3                      decomposedPos;
    uint16_t                       targetMsgId;
    struct object_simple_instance *target;
    l3d_camera_point              *cp;
    l3d_object_def_header         *targetRec;

    cp = NULL;
    weapons2_TeardownSecondaryWeapons_42171B();
    if ( !mission_PauseFlag_704D28 || mission_PauseFlag_704D28 == 7 )
    {
        cam = &camera_TransitionScratch_7064C0[viewport][2];
        if ( (viewport_States_705000[viewport].activeCamera->flagWord & CAM_FLAG_CYCLE_TIMER) != 0 )
            camera_SpectacleCamPending_64AEA8 = 0;
        camera_ResetState_462633(cam);
        cam->flagWord = CAM_FLAG_ACTIVE | CAM_FLAG_ROLL_OVERRIDE | CAM_FLAG_CINEMATIC | CAM_FLAG_CYCLE_TIMER;  /* 0x33 */
        if ( camera_SpectacleCamPending_64AEA8 )
        {
            camera_SetupRandomDeathView_463FE8(viewport, cam);
        }
        else
        {
            cp = (l3d_camera_point *)l3d_FindBoxByName_4CBA48(cpName);
            if ( !cp )
                _assert(CP_NEQ_NULL_5F7F0C, CAMERA_C_5F7EE0, 4078);
            cam->pos.x = cp->header.spawnPosition.x;
            cam->pos.y = cp->header.spawnPosition.y;
            cam->pos.z = cp->header.spawnPosition.z;
            math_BuildPureRotation_477E97(&cam->matrix, 0.0f, 0.0f, 0.0f);
            math_RotateMatrixX_5686B0(&cam->matrix, cp->header.spawnEulerXYZ.x);
            math_RotateMatrixY_568790(&cam->matrix, cp->header.spawnEulerXYZ.y);
            math_RotateMatrixZ_568870(&cam->matrix, cp->header.spawnEulerXYZ.z);
            cam->matrix.m[9] = cam->pos.x;
            cam->matrix.m[10] = cam->pos.y;
            cam->matrix.m[11] = cam->pos.z;
            math_DecomposeTransform_477ADC(&cam->matrix, &decomposedPos, &cam->hpr);
            camera_ConstrainToTerrain_45EB30(cam);
            cam->cycleTimer = cp->duration;
            targetName = (char *)cp + cp->targetNameOffset;
            if ( *targetName != '-' )
            {
                targetRec = (l3d_object_def_header *)l3d_FindBoxByName_4CBA48(targetName);
                if ( targetRec )
                {
                    targetMsgId = targetRec->spawnedMsgId;
                    if ( targetMsgId != 0xFFFF )
                    {
                        target = message_GetById_46E422(targetMsgId)->target;  /* not NULL-checked */
                        if ( target )
                        {
                            cam->targetMatrix = &target->part0.matrix;
                            cam->targetOffset.x = 0.0f;
                            cam->targetOffset.y = 0.0f;
                            cam->targetOffset.z = 0.0f;
                            cam->targetVec.x = 0.0f;
                            cam->targetVec.y = 0.0f;
                            cam->targetVec.z = 0.0f;
                            cam->targetVecDefault.x = 0.0f;
                            cam->targetVecDefault.y = 0.0f;
                            cam->targetVecDefault.z = 0.0f;
                            cam->type = CAM_FOLLOW_TARGET;
                            cam->subtype = 0;
                            cam->targetId = message_Subscribe_46E8D2(0xFFFFu, targetMsgId);
                        }
                    }
                }
            }
        }
        camera_ActivateScratchSlot_46227F(viewport, 2, 0);
        cam->scriptedActionName = cpName;
    }
}

void __cdecl camera_SetupRandomDeathView_463FE8(int viewport, camera_state *cam)
{
    int                            rndSignA;
    int                            rndSignB;
    int                            rndBranch;
    math_vec3                      anchorOffset;
    float                          side;
    struct object_simple_instance *target;

    if ( (viewport_States_705000[viewport].activeCamera->flagWord & CAM_FLAG_CINEMATIC) == 0
      || viewport_States_705000[viewport].activeCamera->mode == 3 )
    {
        if ( viewport < 0 )
            _assert(V_GTEQ_ZERO_5F7F44, CAMERA_C_5F7F18, 3957);
        if ( viewport >= 1 )
            _assert(V_LT_MAX_VIEWPORTS_5F7F78, CAMERA_C_5F7F4C, 3958);
        memcpy(cam, viewport_States_705000[viewport].activeCamera, sizeof(camera_state));
        viewport_States_705000[viewport].activeCamera->targetId = 0xFFFF;
        cam->mode = 2;
        cam->type = CAM_FOLLOW_TARGET;
        cam->subtype = 0;
        cam->cycleTimer = 7.0f;
        cam->dampingFactor = 0.0f;
        cam->maxAccelFactor = 0.0f;
        rndBranch = rand() & 0x7F;  /* 0x4640DA */
        /* 0x464102 test ah,41h: x <= 0.5 (dbl_5C02B0) or NaN -> branch A */
        if ( CAM_X87_LE_OR_UNORD(fabs(((double)rndBranch - (double)64.0f) / (double)64.0f), 0.5) )
        {
            side = 50.0f;
            rndSignA = rand() & 0x7F;  /* 0x464195 */
            if ( fabs(((double)rndSignA - (double)64.0f) / (double)64.0f) > 0.5 )  /* 0x4641BD: negate only when > 0.5 */
                side = side * -1.0f;
            anchorOffset.x = side;
            anchorOffset.y = 0.0f;
            anchorOffset.z = 112.5f;
            cam->targetVec.x = 0.0f;
            cam->targetVec.y = -12.5f;
            cam->targetVec.z = 50.0f;
        }
        else
        {
            side = 37.5f;
            rndSignB = rand() & 0x7F;  /* 0x464116 */
            if ( fabs(((double)rndSignB - (double)64.0f) / (double)64.0f) > 0.5 )  /* 0x46413E */
                side = side * -1.0f;
            anchorOffset.x = side;
            anchorOffset.y = -100.0f;
            anchorOffset.z = 150.0f;
            cam->targetVec.x = 0.0f;
            cam->targetVec.y = 0.0f;
            cam->targetVec.z = 0.0f;
        }
        if ( camera_LastTargetMessageId_5F7838 != 0xFFFF )
        {
            target = message_GetById_46E422(camera_LastTargetMessageId_5F7838)->target;  /* not NULL-checked */
            if ( target )
            {
                cam->flagWord = CAM_FLAG_ACTIVE | CAM_FLAG_ROLL_OVERRIDE | CAM_FLAG_CINEMATIC | CAM_FLAG_CYCLE_TIMER;  /* 0x33 */
                cam->targetMatrix = &target->part0.matrix;
                math_TransformPoint_568950(cam->targetMatrix, &anchorOffset, &cam->pos);
                cam->targetVecDefault = cam->targetVec;
                cam->matrixSrc = NULL;
                cam->altPos = NULL;
                *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                camera_ConstrainToTerrain_45EB30(cam);
            }
        }
    }
    else
    {
        camera_SpectacleCamPending_64AEA8 = 0;
    }
}

void __cdecl camera_HandleScriptEvent_4642DB(int viewport, char *actionName)
{
    int                    nextType;
    char                  *nextName;
    craft_state           *cv;
    l3d_object_def_header *gp;
    l3d_camera_point      *actionRec;

    cv = &world_CraftSlots_704D40[viewport].cv;
    camera_ReleaseTargetMessage_45F0D1(viewport_States_705000[viewport].activeCamera);
    nextName = NULL;
    if ( actionName
      && (actionRec = (l3d_camera_point *)l3d_FindBoxByName_4CBA48(actionName),  /* not NULL-checked */
          nextName = (char *)actionRec + actionRec->nextActionNameOffset,
          *nextName != '-')
      && *nextName )
    {
        gp = (l3d_object_def_header *)l3d_FindBoxByName_4CBA48(nextName);
        if ( !gp )
            _assert(GP_NEQ_NULL_5F7FB8, CAMERA_C_5F7F8C, 4207);
        nextType = gp->typeCode;  /* 0x464396: 16-bit zero-extended */
        switch ( nextType )
        {
            case 1:
                trails_FlushSpawnedFx_41E640(0);
                craft_PlaceAtSpawnPoint_40E765(cv, NULL);
                mission_ModeFlags_704D38 |= 0x80;  /* byte OR */
                break;
            case 2:
                cv->pose.position = gp->spawnPosition;  /* raw dword copy (0x4643B2..0x4643DB) */
                mission_ModeFlags_704D38 |= 0x80;
                break;
            case 0x26:
                camera_CutsceneCameraName_64AF08 = nextName;
                mission_ModeFlags_704D38 |= 0x40;
                break;
            default:
                mission_ModeFlags_704D38 |= 0x80;
                break;
        }
    }
    else
    {
        mission_ModeFlags_704D38 |= 0x80;
    }
}
