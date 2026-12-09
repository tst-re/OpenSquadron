/**
 * @file cutscene_camera.c
 * @brief cutscene.lib per-frame scene/camera path: scene-frame setup, scene-node
 *        ping pass, draw-command submission, spline-camera resolve, Catmull-Rom
 *        channel interpolation, keyframe lookup, Y-Wing HUD overlay, and the
 *        environment-map reflection-UV generator.
 *
 * Faithful 1:1 port of cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

void __cdecl cutscene_BeginSceneFrame_42A728(struct hal_scene_view *sceneView, math_matrix4x3 *cameraMatrix)
{
    uint8_t i;

    sceneView->sceneRoot = 0;
    for ( i = 0; i < 4u; ++i )
        cutscene_SceneListHeads_646798[i] = 0;
    cutscene_RenderCache_6467B0.sceneView = sceneView;
    cutscene_RenderCache_6467B0.sceneListHead = cutscene_SceneListHeads_646798;
    cutscene_RenderCache_6467B0.auxListHead = &cutscene_AuxSceneRoot_64679C;
    cutscene_RenderCache_6467B0.unkPtr2 = &cutscene_AuxScratchA_6467A0;
    cutscene_RenderCache_6467B0.unkPtr3 = &cutscene_AuxScratchB_6467A4;
    cutscene_RenderCache_6467B0.clipList = &cutscene_clipList_6465A8;
    cutscene_dword_6467F8 = (struct hal_cache_ref *)&cutscene_HalObject_647760;
    cutscene_clipList_6465A8.count = 0;
    cutscene_clipList_6465A8.regions = cutscene_ClipRegions_6466F0;
    math_BuildPoseFromMatrix4x3_46F44C((math_pose *)&cutscene_CameraPose_6467C8, cameraMatrix);
    cutscene_TransientFrameState3_6475DC = 0;
    cutscene_TransientFrameState2_6475D8 = 0;
    cutscene_TransientFrameState1_6475D4 = 0;
    cutscene_CurrentSceneRoot_6475D0 = 0;
    cutscene_TransientFrameState4_6475E4 = 0;
    cutscene_HalCacheRefAlias_6475E0 = (struct hal_cache_ref *)&cutscene_HalObject_647760;
    math_SetIdentityWithTranslation_5685B0(&cutscene_OriginMatrix_6475EC, cutscene_CameraPose_6467C8.m[0], cutscene_CameraPose_6467C8.m[1], cutscene_CameraPose_6467C8.m[2]);
    cutscene_HalObject_647760.consumerState[2] = 0;
    cutscene_HalObject_647760.consumerState[1] = 0;
    cutscene_HalObject_647760.consumerState[0] = 0;
    cutscene_HalObject_647760.consumerState[3] = 1224736768;
    cutscene_HalObject_647760.consumerState[4] = 0;
    cutscene_HalObject_647760.consumerState[6] = 0;
    cutscene_HalObject_647760.consumerState[5] = 0;
    cutscene_HalObject_647760.consumerState[8] = 0;
    hal_ClearCacheRef_56E960((struct hal_object *)&cutscene_HalObject_647760);
}

void __cdecl cutscene_TickSceneNodes_42A891(struct hal_scene_view *sceneView)
{
    message_PingTarget_46D80A(message_GroupIds_7071A0[3], MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    message_PingTarget_46D80A(message_GroupIds_7071A0[4], MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    message_PingTarget_46D80A(message_GroupIds_7071A0[6], MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    message_PingTarget_46D80A(message_GroupIds_7071A0[8], MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    message_PingTarget_46D80A(message_GroupIds_7071A0[10], MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    message_PingTarget_46D80A(message_GroupIds_7071A0[7], MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    message_PingTarget_46D80A(world_NodeId_704260, MSG_EVENT_RENDER, &cutscene_RenderCache_6467B0);
    cutscene_CurrentSceneRoot_6475D0 = sceneView->sceneRoot;
    if ( cutscene_CurrentSceneRoot_6475D0 )
        cutscene_CurrentSceneRoot_6475D0->prev_scene_node = &cutscene_CurrentSceneRoot_6475D0;
    cutscene_TransientFrameState1_6475D4 = 0;
    /* The 0x6475D0 block is itself a hal_scene_node whose nextSibling is the
     * object-list head collected above. */
    sceneView->sceneRoot = (struct hal_scene_node *)&cutscene_SceneRootBlock_6475D0;
}

void __cdecl cutscene_RenderFrame_42A96D(struct hal_scene_view *view, uint8_t levelIndex)
{
    float farClip;
    float nearClip;
    struct hal_scene_node *sceneRoot;

    if ( cutscene_RenderFreezeFrames_6474B8 )
    {
        hal_SetClearColor_56EA70(0, 0, 0);
        hal_SetClipRegionList_56DF70(0);
        hal_SetClearEnabled_56EA90(1u);
        view->sceneRoot = 0;
        view->overlayPass1 = 0;
        view->overlayPass0 = 0;
        subtitles_PrepareForRender_48BD5C((struct hal_scene_view *)view);
        hal_BuildViewportCommands_56D110(view);
        --cutscene_RenderFreezeFrames_6474B8;
    }
    else
    {
        if ( levelIndex == GAME_LV_LEC_LOGO )
        {
            hal_SetClearEnabled_56EA90(1u);
        }
        else if ( levelIndex == GAME_LV_TALORAAN || !cutscene_clipList_6465A8.count )
        {
            hal_SetClearEnabled_56EA90(0);
        }
        else
        {
            hal_SetClipRegionList_56DF70(&cutscene_clipList_6465A8);
            hal_SetClearEnabled_56EA90(1u);
        }
        sceneRoot = view->sceneRoot;
        view->sceneRoot = cutscene_SceneListHeads_646798[0];
        view->overlayPass1 = 0;
        view->overlayPass0 = layers_BuildRenderList_43AA6F(cutscene_pool_647644);
        hal_SetClearColor_56EA70(world_ClearColor_703F88.r, world_ClearColor_703F88.g, world_ClearColor_703F88.b);
        hal_BuildViewportCommands_56D110(view);
        hal_FlushPass_56E330();
        hal_SetClearEnabled_56EA90(0);
        view->overlayPass0 = 0;
        view->sceneRoot = cutscene_AuxSceneRoot_64679C;
        if ( cutscene_DoubleSceneRoot_646820 )
            view->sceneRoot = view->sceneRoot->nextSibling;
        hal_BuildViewportCommands_56D110(view);
        hal_FlushPass_56E330();
        view->sceneRoot = sceneRoot;
        view->overlayPass1 = layers_BuildRenderList_43AA6F(cutscene_TopLayerPool_64623C);
        subtitles_PrepareForRender_48BD5C((struct hal_scene_view *)view);
        hal_BuildViewportCommands_56D110(view);
        if ( cutscene_CutYWng_646824 && cutscene_YWingOverlayEnabled_647754 )
        {
            hal_FlushPass_56E330();
            hal_BuildViewportCommands_56D110(view);
            nearClip = view->nearClip;
            farClip = view->farClip;
            view->nearClip = 0.1171875f;
            view->farClip = 27.34375f;
            hal_SetClearEnabled_56EA90(1u);
            hal_SetClearColorEnabled_56EAB0(0);
            hal_SetClearDepthEnabled_56EAA0(1);
            hal_SetClipRegionList_56DF70(0);
            view->sceneRoot = 0;
            cutscene_CutYWng_646824->part0.links[0] = view->sceneRoot;
            if ( cutscene_CutYWng_646824->part0.links[0] )
                *((void **)cutscene_CutYWng_646824->part0.links[0] + 1) = &cutscene_CutYWng_646824->part0;
            cutscene_CutYWng_646824->part0.links[1] = 0;
            view->sceneRoot = (struct hal_scene_node *)&cutscene_CutYWng_646824->part0;
            hal_BuildViewportCommands_56D110(view);
            hal_SetClearColorEnabled_56EAB0(1);
            hal_SetClearEnabled_56EA90(0);
            view->nearClip = nearClip;
            view->farClip = farClip;
        }
    }
}

math_vec3 *__cdecl cutscene_ResolveCameraSpline_42ABE1(
        struct hal_scene_view *sceneView,
        struct cutscene_data *data,
        uint8_t shotIndex,
        math_matrix4x3 *outMatrix,
        float t)
{
    float sy;
    float degrees;
    math_vec3 axis;
    math_quat q;

    cutscene_InterpolateChannel_42AED3(
        &data->keyframePool[data->cameraShots[shotIndex].chFov],
        &sceneView->fov, t, 8.0f, 1);
    cutscene_InterpolateChannel_42AED3(
        &data->keyframePool[data->cameraShots[shotIndex].chPosX],
        &cutscene_out_647638.x, t, 8.0f, 0);
    cutscene_InterpolateChannel_42AED3(
        &data->keyframePool[data->cameraShots[shotIndex].chPosY],
        &cutscene_out_647638.y, t, 8.0f, 0);
    cutscene_InterpolateChannel_42AED3(
        &data->keyframePool[data->cameraShots[shotIndex].chPosZ],
        &cutscene_out_647638.z, t, 8.0f, 0);
    cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->cameraShots[shotIndex].chAngle], &degrees, t, 2.5f, 1);
    cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->cameraShots[shotIndex].chAxisX], &axis.x, t, 2.5f, 1);
    cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->cameraShots[shotIndex].chAxisY], &axis.y, t, 2.5f, 1);
    cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->cameraShots[shotIndex].chAxisZ], &axis.z, t, 2.5f, 1);
    cutscene_out_647638.x = cutscene_out_647638.x * 0.25f;
    cutscene_out_647638.y = cutscene_out_647638.y * 0.25f;
    cutscene_out_647638.z = cutscene_out_647638.z * 0.25f;
    sy = cutscene_LetterboxHeight_646250 / (float)cutscene_BaseYResolution_6475C4;
    math_SetScaleMatrix_568670(outMatrix, sy, sy, 1.0f);
    math_QuatFromAxisAngle_568C50(&q, &axis, degrees);
    math_RotateMatrixByQuat_5690D0(outMatrix, &q);
    math_TranslateMatrix_568580(outMatrix, cutscene_out_647638.x, cutscene_out_647638.y, cutscene_out_647638.z);
    viewport_States_705000[0].activeCamera = &cutscene_CameraState_647658;
    cutscene_CameraState_647658.pos = cutscene_out_647638;
    math_InvertMatrix4x3_568400(&sceneView->matrix, outMatrix);
    cutscene_UpdateCutYWngTransform_42F09F(&cutscene_out_647638.x, &q);
    return &cutscene_out_647638;
}

void __cdecl cutscene_InterpolateChannel_42AED3(
        struct cutscene_keyframe *keyframeBase,
        float *out,
        float t,
        float maxFps,
        char allowEndpoint)
{
    double segSpan;
    double uTmp;
    double u2Tmp;
    uint16_t k;
    float u;
    float u2;
    float u3;
    int frameIndex;
    float w0;
    float w1;
    float w2;
    float w3;
    float segSpanClamped;
    uint16_t sampleKeyIdx[4];
    float sampleTimes[4];
    float samples[4];

    frameIndex = (int32_t)((double)cutscene_Data_6475C0->totalFrames / maxFps * t);
    sampleTimes[0] = (float)((double)(frameIndex - 1) / ((double)cutscene_Data_6475C0->totalFrames / maxFps));
    sampleTimes[1] = (float)((double)frameIndex / ((double)cutscene_Data_6475C0->totalFrames / maxFps));
    sampleTimes[2] = (float)((double)(frameIndex + 1) / ((double)cutscene_Data_6475C0->totalFrames / maxFps));
    sampleTimes[3] = (float)((double)(frameIndex + 2) / ((double)cutscene_Data_6475C0->totalFrames / maxFps));
    if ( sampleTimes[0] >= 0.0f
      && sampleTimes[2] <= 1.0f
      && sampleTimes[3] <= 1.0f
      && (!cutscene_TimeLockFlag_647628 || allowEndpoint) )
    {
        for ( k = 0; k < 4u; ++k )
            sampleKeyIdx[k] = cutscene_FindKeyframe_42B12F(keyframeBase, &samples[k], sampleTimes[k]);
        segSpan = (double)sampleTimes[2] - sampleTimes[1];
        segSpanClamped = (float)segSpan;
        if ( segSpan < 0.000049999999f )
            segSpanClamped = 0.000049999999f;
        uTmp = ((double)t - sampleTimes[1]) / segSpanClamped;
        u = (float)uTmp;
        u2Tmp = uTmp * u;
        u2 = (float)u2Tmp;
        u3 = (float)(u2Tmp * u);
        w0 = (float)(-0.5f * (double)u3 + u2 + -0.5f * (double)u);
        w1 = (float)(1.5f * (double)u3 + -2.5f * (double)u2 + 1.0f);
        w2 = (float)(-1.5f * (double)u3 + 2.0f * (double)u2 + 0.5f * (double)u);
        w3 = (float)(0.5f * (double)u3 + -0.5f * (double)u2);
        *out = (float)((double)w0 * samples[0] + (double)w1 * samples[1] + (double)w2 * samples[2] + (double)w3 * samples[3]);
    }
    else
    {
        cutscene_FindKeyframe_42B12F(keyframeBase, out, t);
    }
    (void)sampleKeyIdx;
}

uint16_t __cdecl cutscene_FindKeyframe_42B12F(struct cutscene_keyframe *keyframeBase, float *out, float t)
{
    uint16_t i;

    for ( i = 0; keyframeBase[i].time <= t; ++i )
        ;
    if ( i )
        --i;
    *out = (float)(((double)t - keyframeBase[i].time) * keyframeBase[i].slope + keyframeBase[i].value);
    return i;
}

void __cdecl cutscene_LoadYWingOverlay_42F033(uint8_t levelIndex, uint8_t cutsceneTypeId)
{
    cutscene_CutYWng_646824 = 0;
    if ( levelIndex == GAME_LV_GERRARD_V && cutsceneTypeId == CUTSCENE_EXTRP
      || levelIndex == GAME_LV_KILE_II && cutsceneTypeId == CUTSCENE_INTRO )
    {
        object_LoadModel_46FA6C(FRONTEND_CUT_YWNG_CUT_YWNG_PATH_5EE440, 0, 1, 0x10000);
        cutscene_CutYWng_646824 = object_LookupAndAllocInstance_4706D7(CUT_YWNG_5EE45C);
    }
}

void __cdecl cutscene_UpdateCutYWngTransform_42F09F(float *cameraPos, math_quat *cameraOrientation)
{
    float v2;
    float v3;
    math_matrix4x3 *m;

    if ( cutscene_CutYWng_646824 )
    {
        m = &cutscene_CutYWng_646824->part0.matrix;
        math_SetScaleMatrix_568670(&cutscene_CutYWng_646824->part0.matrix, 0.1f, 0.1f, 0.1f);
        v3 = (float)(sin((double)cutscene_PlaybackTime_647634 * 1.2f) * 4.0);
        math_RotateMatrixZ_568870(m, v3);
        v2 = (float)(sin((double)cutscene_PlaybackTime_647634 * 2.0f) * 1.5);
        math_RotateMatrixX_5686B0(m, v2);
        math_TranslateMatrix_568580(m, 0.0f, 0.089999996f, 0.49000001f);
        math_RotateMatrixByQuat_5690D0(m, cameraOrientation);
        math_TranslateMatrix_568580(m, *cameraPos, cameraPos[1], cameraPos[2]);
    }
}

void __cdecl cutscene_BuildReflectionUVs_431CBB(
        struct hob_meshdef0 *meshNode,
        math_matrix4x3 *worldXform,
        math_vec3 *referencePos,
        float intensity)
{
    int16_t normalIdxTmp;
    int16_t uFixed;
    int16_t vFixed;
    math_vec3 *cachedNormal;
    int primRemaining;
    int vtxRemaining;
    math_vec3 srcVec;
    int normalIdx;
    float twoNdotV;
    uint16_t *uvOut;
    struct hob_vertex *posSrc;
    struct hob_face_header *prim;
    uint16_t *normalIdxPtr;
    uint16_t *posIdxPtr;
    struct hob_vertex *normalArray;
    math_vec3 reflVec;

    for ( normalIdx = 0; normalIdx < 64; ++normalIdx )
        cutscene_ReflectionNormalIndexCache_646718[normalIdx] = (uint16_t)-1;
    prim = meshNode->primDescriptor->faceData;
    normalArray = meshNode->normals;
    for ( primRemaining = (int)meshNode->primDescriptor->faceCount; primRemaining > 0; --primRemaining )
    {
        /* The three offsets are byte offsets from the block start
         * (0x431D2F, 0x431D45); the UV list is the only one in dwords. */
        normalIdxPtr = (uint16_t *)((char *)prim + ((prim->layoutWord & 0xFC0u) >> 4));
        posIdxPtr = (uint16_t *)((char *)prim + ((prim->layoutWord & 0xFC0000u) >> 16));
        uvOut = (uint16_t *)((uint32_t *)prim + (prim->layoutWord & 0x3F));
        if ( (prim->flags & 4) != 0 )
        {
            for ( vtxRemaining = ((prim->flags & 8) != 0) + 2; vtxRemaining >= 0; --vtxRemaining )
            {
                normalIdxTmp = *normalIdxPtr;
                normalIdx = *normalIdxPtr++;
                cachedNormal = &cutscene_ReflectionNormalCache_6462A0[normalIdxTmp & 0x3F];
                if ( cutscene_ReflectionNormalIndexCache_646718[normalIdxTmp & 0x3F] != normalIdx )
                {
                    cutscene_ReflectionNormalIndexCache_646718[normalIdx & 0x3F] = (uint16_t)normalIdx;
                    normalArray = &meshNode->normals[normalIdx];
                    srcVec.x = normalArray->x;
                    srcVec.y = normalArray->y;
                    srcVec.z = normalArray->z;
                    math_TransformVector_5689D0(worldXform, &srcVec, cachedNormal);
                    math_Vec3Normalize_568A80(cachedNormal);
                }
                posSrc = &meshNode->positions[*posIdxPtr++];
                srcVec.x = posSrc->x / 256.0f;
                srcVec.y = posSrc->y / 256.0f;
                srcVec.z = posSrc->z / 256.0f;
                math_TransformPoint_568950(worldXform, &srcVec, &reflVec);
                reflVec.x = reflVec.x - referencePos->x;
                reflVec.y = reflVec.y - referencePos->y;
                reflVec.z = reflVec.z - referencePos->z;
                math_Vec3Normalize_568A80(&reflVec);
                twoNdotV = (float)(((double)cachedNormal->x * reflVec.x + (double)cachedNormal->y * reflVec.y
                                  + (double)cachedNormal->z * reflVec.z) * 2.0f);
                reflVec.x = (float)(reflVec.x - (double)twoNdotV * cachedNormal->x);
                reflVec.y = (float)(reflVec.y - (double)twoNdotV * cachedNormal->y);
                reflVec.z = (float)(reflVec.z - (double)twoNdotV * cachedNormal->z);
                uFixed = (int16_t)(int32_t)((1.0f - (double)reflVec.x) * intensity * 4096.0f);
                *uvOut = uFixed;
                vFixed = (int16_t)(int32_t)((1.0f - (double)reflVec.z) * intensity * 4096.0f);
                uvOut[1] = vFixed;
                uvOut += 2;
            }
        }
        prim = (struct hob_face_header *)((char *)prim + ((prim->layoutWord & 0x3F000000u) >> 22));   /* byte size, 0x431F81 */
    }
    (void)normalArray;
}
