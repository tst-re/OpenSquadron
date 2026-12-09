/**
 * @file cutscene_objects.c
 * @brief cutscene.lib per-object systems: per-frame transform + visibility-list
 *        build, per-slot world-transform resolve, scene-graph splice helpers,
 *        parent-relative transform composition, ambient/engine 3D audio spawn +
 *        per-frame listener update, and the named-anchor predicate.
 *
 * Faithful 1:1 port of cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

void __cdecl cutscene_TickObjectsAndShadows_42BCF4(struct hal_scene_view *camera, struct cutscene_data *dataPtr, float t, float dt)
{
    float time;
    unsigned int i;
    unsigned int j;
    unsigned int k;
    unsigned int m;
    float radius;
    math_matrix4x3 xform;
    float outDepth;

    for ( i = 0; i < dataPtr->objectCount; ++i )
    {
        if ( (dataPtr->craftSlots[i].flags & 0x80) == 0x80 )
            cutscene_ResolveObjectTransform_42C402(dataPtr, (uint8_t)i, &cutscene_Objects_647630[i].instance->part0.matrix, t);
        else
            cutscene_ResolveObjectTransform_42C402(dataPtr, (uint8_t)i, &cutscene_Objects_647630[i].scratch.matrix, t);
    }
    cutscene_ComposeObjectTransforms_42D8D6(dataPtr);
    for ( j = 0; j < dataPtr->objectCount; ++j )
    {
        if ( cutscene_Objects_647630[j].instance )
        {
            cutscene_Objects_647630[j].instance->part0.links[1] = 0;
            cutscene_Objects_647630[j].instance->part0.links[0] = 0;
            cutscene_Objects_647630[j].instance->part0.links[2] = 0;
        }
        else
        {
            cutscene_Objects_647630[j].scratch.links[3] = 0;
            cutscene_Objects_647630[j].scratch.links[1] = 0;
            cutscene_Objects_647630[j].scratch.links[0] = 0;
            cutscene_Objects_647630[j].scratch.links[2] = 0;
        }
    }
    for ( k = 0; k < dataPtr->objectCount; ++k )
    {
        if ( (dataPtr->craftSlots[k].flags & 0x80) == 0x80 )
        {
            if ( (dataPtr->craftSlots[k].flags & 0x3F) == 0x3F )
            {
                cutscene_Objects_647630[k].instance->part0.links[0] = camera->sceneRoot;
                if ( cutscene_Objects_647630[k].instance->part0.links[0] )
                    *((void **)cutscene_Objects_647630[k].instance->part0.links[0] + 1) = &cutscene_Objects_647630[k].instance->part0;
                cutscene_Objects_647630[k].instance->part0.links[1] = 0;
                camera->sceneRoot = (struct hal_scene_node *)&cutscene_Objects_647630[k].instance->part0;
            }
            else
            {
                cutscene_AppendInstanceToParent_42C8B3(
                    (struct object_part **)cutscene_Objects_647630[k].instance->part0.links,
                    &cutscene_Objects_647630[dataPtr->craftSlots[k].flags & 0x3F].scratch);
            }
            if ( (cutscene_Objects_647630[k].craftFlags & 4) != 0 && !cutscene_Objects_647630[k].state )
            {
                math_BuildPoseFromMatrix4x3_46F44C((math_pose *)&xform, &cutscene_Objects_647630[k].transform);
                xform.m[0] = xform.m[0] + cutscene_ShadowParams_5EDB08[cutscene_Objects_647630[k].craftTypeIndex].xOffset;
                xform.m[2] = xform.m[2] + cutscene_ShadowParams_5EDB08[cutscene_Objects_647630[k].craftTypeIndex].zOffset;
                shadows_TickAndProject_487B58(&cutscene_AuxSceneRoot_64679C, camera, (math_pose *)&xform, cutscene_Objects_647630[k].extraFx);
            }
        }
        else if ( (dataPtr->craftSlots[k].flags & 0x3F) == 0x3F )
        {
            cutscene_Objects_647630[k].scratch.links[0] = camera->sceneRoot;
            if ( cutscene_Objects_647630[k].scratch.links[0] )
                *((void **)cutscene_Objects_647630[k].scratch.links[0] + 1) = &cutscene_Objects_647630[k].scratch;
            cutscene_Objects_647630[k].scratch.links[1] = 0;
            camera->sceneRoot = (struct hal_scene_node *)&cutscene_Objects_647630[k].scratch;
        }
        else
        {
            cutscene_AppendInstanceToParent_42C8B3(
                (struct object_part **)cutscene_Objects_647630[k].scratch.links,
                &cutscene_Objects_647630[dataPtr->craftSlots[k].flags & 0x3F].scratch);
        }
    }
    for ( m = 0; m < dataPtr->objectCount; ++m )
    {
        if ( (dataPtr->craftSlots[m].flags & 0x80) != 0 )
        {
            radius = cutscene_Objects_647630[m].instance->header.modelData->boundingRadius
                   * cutscene_Objects_647630[m].currentScale;
            if ( view_IsVisibleInFrustum_569100(
                     camera,
                     &camera->matrix,
                     &cutscene_Objects_647630[m].position,
                     radius,
                     &outDepth)
              && !cutscene_Objects_647630[m].state )
            {
                if ( cutscene_Objects_647630[m].animLodIndex != 0xFFFF )
                {
                    time = (float)fmod((double)t * cutscene_Objects_647630[m].animRate, 1.0);
                    hal_SetTrackTime_583E90(cutscene_Objects_647630[m].animLodIndex, time);
                    hal_EvaluateTrackMatrices_583F70(cutscene_Objects_647630[m].animLodIndex);
                }
                if ( (cutscene_Objects_647630[m].craftFlags & 1) != 0 )
                    craftFx_TickGlowAndVapor_4153E0(cutscene_Objects_647630[m].craftFx, cutscene_viewPos_647624, 6.0f);
                if ( !cutscene_Objects_647630[m].simpleInstance && cutscene_Objects_647630[m].glowAnim.typeAndFlags != 255 )
                {
                    sfxHolger_TickGlowAnchor_481C4E(&cutscene_Objects_647630[m].glowAnim, cutscene_Objects_647630[m].instance, dt);
                    sfxHolger_RenderGlowAnchor_481D18(
                        &cutscene_Objects_647630[m].glowAnim,
                        &cutscene_Objects_647630[m].instance->header,
                        (struct game_mission_render_payload *)&cutscene_RenderCache_6467B0); /* the RENDER payload, as the binary passes it */
                }
            }
            else
            {
                cutscene_RemoveInstanceFromScene_42C917(camera, &cutscene_Objects_647630[m].instance->part0);
            }
        }
    }
}

math_vec3 *__cdecl cutscene_ResolveObjectTransform_42C402(
        struct cutscene_data *data,
        uint8_t objectIndex,
        math_matrix4x3 *outMatrix,
        float t)
{
    float x;
    float xa;
    float v7;
    float dya;
    float v9;
    float dza;
    uint8_t craftTypeIndex;
    float scale;
    unsigned int out;
    unsigned int pivot_y;
    unsigned int pivot_z;
    math_quat q;
    float degrees;
    math_vec3 axis;
    float sx;

    if ( (data->craftSlots[objectIndex].flags & 0x40) == 0x40 )
    {
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].pos_x], &cutscene_PositionScratch_646240.x, t, 6.0f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].pos_y], &cutscene_PositionScratch_646240.y, t, 6.0f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].pos_z], &cutscene_PositionScratch_646240.z, t, 6.0f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].scale], &sx, t, 6.0f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].pivot_x], (float *)&out, t, 3.5f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].pivot_y], (float *)&pivot_y, t, 3.5f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].pivot_z], (float *)&pivot_z, t, 3.5f, 0);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].axis_x], &axis.x, t, 3.5f, 1);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].axis_y], &axis.y, t, 3.5f, 1);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].axis_z], &axis.z, t, 3.5f, 1);
        cutscene_InterpolateChannel_42AED3(&data->keyframePool[data->craftSlots[objectIndex].angleDeg], &degrees, t, 3.5f, 1);
    }
    else
    {
        LODWORD(cutscene_PositionScratch_646240.x) = data->craftSlots[objectIndex].pos_x;
        LODWORD(cutscene_PositionScratch_646240.y) = data->craftSlots[objectIndex].pos_y;
        LODWORD(cutscene_PositionScratch_646240.z) = data->craftSlots[objectIndex].pos_z;
        sx = *(float *)&data->craftSlots[objectIndex].scale;
        out = data->craftSlots[objectIndex].pivot_x;
        pivot_y = data->craftSlots[objectIndex].pivot_y;
        pivot_z = data->craftSlots[objectIndex].pivot_z;
        LODWORD(axis.x) = data->craftSlots[objectIndex].axis_x;
        LODWORD(axis.y) = data->craftSlots[objectIndex].axis_y;
        LODWORD(axis.z) = data->craftSlots[objectIndex].axis_z;
        degrees = *(float *)&data->craftSlots[objectIndex].angleDeg;
    }
    cutscene_PositionScratch_646240.x = cutscene_PositionScratch_646240.x * 0.25f;
    cutscene_PositionScratch_646240.y = cutscene_PositionScratch_646240.y * 0.25f;
    cutscene_PositionScratch_646240.z = cutscene_PositionScratch_646240.z * 0.25f;
    *(float *)&out = *(float *)&out * 0.25f;
    *(float *)&pivot_y = *(float *)&pivot_y * 0.25f;
    *(float *)&pivot_z = *(float *)&pivot_z * 0.25f;
    if ( (data->craftSlots[objectIndex].flags & 0x80) != 0 )
    {
        if ( cutscene_StrnDiffer_42BC9E(data->craftSlots[objectIndex].path, L_5EE228, 2u) )
        {
            scale = cutscene_CraftTypes_5ECF88[cutscene_Objects_647630[objectIndex].craftTypeIndex].scale;
            sx = sx * 0.22222222f;
            if ( scale != 0.0f )
                sx = sx * scale;
        }
        else
        {
            sx = cutscene_CraftTypes_5ECF88[cutscene_Objects_647630[objectIndex].craftTypeIndex].scale;
        }
    }
    else
    {
        sx = 1.0f;
    }
    cutscene_Objects_647630[objectIndex].currentScale = sx;
    v9 = -*(float *)&pivot_z;
    v7 = -*(float *)&pivot_y;
    x = -*(float *)&out;
    math_SetIdentityWithTranslation_5685B0(outMatrix, x, v7, v9);
    craftTypeIndex = cutscene_Objects_647630[objectIndex].craftTypeIndex;
    if ( craftTypeIndex == 26 || craftTypeIndex == 27 )
        math_RotateMatrixY_568790(outMatrix, 180.0f);
    math_QuatFromAxisAngle_568C50(&q, &axis, degrees);
    math_RotateMatrixByQuat_5690D0(outMatrix, &q);
    math_ScaleMatrix_5685F0(outMatrix, sx, sx, sx);
    if ( cutscene_Objects_647630[objectIndex].craftTypeIndex == 27 )
        math_ScaleMatrix_5685F0(outMatrix, cutscene_EndMedalScale_64761C, cutscene_EndMedalScale_64761C, cutscene_EndMedalScale_64761C);
    dza = *(float *)&pivot_z + cutscene_PositionScratch_646240.z;
    dya = *(float *)&pivot_y + cutscene_PositionScratch_646240.y;
    xa = *(float *)&out + cutscene_PositionScratch_646240.x;
    math_TranslateMatrix_568580(outMatrix, xa, dya, dza);
    return &cutscene_PositionScratch_646240;
}

void __cdecl cutscene_AppendInstanceToParent_42C8B3(struct object_part **instLinks, struct object_part *parentPart)
{
    struct object_part *tail;

    instLinks[2] = parentPart;
    if ( parentPart->links[3] )
    {
        for ( tail = parentPart->links[3]; tail->links[0]; tail = tail->links[0] )
            ;
        tail->links[0] = instLinks;
        instLinks[1] = tail;
    }
    else
    {
        parentPart->links[3] = instLinks;
        instLinks[1] = 0;
        instLinks[0] = 0;
    }
}

void __cdecl cutscene_RemoveInstanceFromScene_42C917(struct hal_scene_view *camera, struct object_part *inst)
{
    struct object_part *parent;
    struct object_part *node;
    struct object_part *prev;
    struct object_part *next;

    if ( (struct object_part *)camera->sceneRoot == inst )
    {
        camera->sceneRoot = inst->links[0];
        return;
    }
    for ( node = (struct object_part *)camera->sceneRoot; node; node = node->links[0] )
    {
        if ( node == inst )
        {
            prev = inst->links[1];
            next = inst->links[0];
            if ( prev )
                prev->links[0] = inst->links[0];
            if ( next )
                next->links[1] = inst->links[1];
            return;
        }
    }
    parent = inst->links[2];
    if ( !parent )
        _assert(PARENT_5EE260, CUTSCENE_C_5EE22C, 2019);
    if ( parent->links[3] == inst )
    {
        parent->links[3] = inst->links[0];
        return;
    }
    for ( node = parent->links[3]; node; node = node->links[0] )
    {
        if ( node == inst )
        {
            prev = inst->links[1];
            next = inst->links[0];
            if ( prev )
                prev->links[0] = inst->links[0];
            if ( next )
                next->links[1] = inst->links[1];
            return;
        }
    }
    /* Not in the parent's list: assert(FALSE) and return (0x42CA14 -> 0x42CA31),
     * also when the assert is compiled out. */
    _assert(FALSE_5EE29C, CUTSCENE_C_5EE268, 2037);
}

void __cdecl cutscene_ComposeObjectTransforms_42D8D6(struct cutscene_data *dataPtr)
{
    int16_t k;
    int16_t j;
    int16_t i;
    math_matrix4x3 *b[8];
    struct object_part *p_part0;
    math_matrix4x3 a;

    for ( k = 0; k < dataPtr->objectCount; ++k )
    {
        if ( (dataPtr->craftSlots[k].flags & 0x80) != 0 )
        {
            i = 0;
            p_part0 = &cutscene_Objects_647630[k].instance->part0;
            while ( 1 )
            {
                b[i] = &p_part0->matrix;
                if ( !p_part0->links[2] )
                    break;
                p_part0 = p_part0->links[2];
                if ( ++i >= 8 )
                    _assert(I_LT_8_5EE33C, CUTSCENE_C_5EE308, 2528);
            }
            math_SetIdentity_568550(&cutscene_Objects_647630[k].transform);
            for ( j = i; j >= 0; --j )
            {
                qmemcpy(&a, &cutscene_Objects_647630[k].transform, sizeof(a));
                math_MultiplyMatrix4x3_5682E0(&a, b[j], &cutscene_Objects_647630[k].transform);
            }
            cutscene_Objects_647630[k].position.x = cutscene_Objects_647630[k].transform.m[9];
            cutscene_Objects_647630[k].position.y = cutscene_Objects_647630[k].transform.m[10];
            cutscene_Objects_647630[k].position.z = cutscene_Objects_647630[k].transform.m[11];
        }
        else
        {
            cutscene_Objects_647630[k].position.x = 0.0f;
            cutscene_Objects_647630[k].position.y = 0.0f;
            cutscene_Objects_647630[k].position.z = 0.0f;
            math_SetIdentity_568550(&cutscene_Objects_647630[k].transform);
        }
    }
}

void __cdecl cutscene_StartCraftAmbientSounds_42DE1F(struct cutscene_data *data, math_matrix4x3 *cameraMatrix)
{
    math_vec3 pos;
    unsigned int i;
    math_vec3 velocity;
    math_vec3 vel;
    math_vec3 up;

    memset(&velocity, 0, sizeof(velocity));
    for ( i = 0; i < data->objectCount; ++i )
    {
        if ( (cutscene_Objects_647630[i].craftFlags & 2) != 0 )
        {
            cutscene_Objects_647630[i].sndMasterVolume = 0;
            switch ( cutscene_Objects_647630[i].craftTypeIndex )
            {
                case 0u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.30000001f, 15, 15, 0x78u, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 90;
                    break;
                case 1u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.30000001f, 15, 18, 0x78u, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 100;
                    break;
                case 2u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.5f, 15, 14, 0x78u, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 100;
                    break;
                case 3u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.30000001f, 15, 17, 0x78u, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 100;
                    break;
                case 4u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.0f, 15, 19, 0x78u, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 90;
                    break;
                case 5u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 12.0f, 0.60000002f, 15, 46, 0x78u, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 120;
                    break;
                case 6u:
                    snd_PlayOneShot3D_58A6E3(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.69999999f, 15, 111, 0x5Au, 0);
                    cutscene_Objects_647630[i].sndMasterVolume = 110;
                    break;
                case 7u:
                case 8u:
                case 9u:
                case 0xAu:
                    snd_StartLoopSource3D_58AD55(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 21.0f, 0.60000002f, 15, 7, 1u, 0x7Fu, 0x28u);
                    cutscene_Objects_647630[i].sndMasterVolume = 127;
                    break;
                case 0xEu:
                    snd_StartLoopSource3D_58AD55(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 34.0f, 0.80000001f, 15, 56, 1u, 0x7Fu, 0x50u);
                    cutscene_Objects_647630[i].sndMasterVolume = 127;
                    break;
                case 0xFu:
                case 0x10u:
                case 0x11u:
                    snd_StartLoopSource3D_58AD55(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, 10.0f, 0.40000001f, 15, 57, 1u, 0x5Au, 0x28u);
                    cutscene_Objects_647630[i].sndMasterVolume = 120;
                    break;
                default:
                    continue;
            }
        }
    }
    pos = *(math_vec3 *)&cameraMatrix->m[9];
    vel.x = cameraMatrix->m[2];
    vel.y = cameraMatrix->m[5];
    vel.z = cameraMatrix->m[8];
    up.x = -cameraMatrix->m[1];
    up.y = -cameraMatrix->m[4];
    up.z = -cameraMatrix->m[7];
    snd_AddListener_58B021(&listener, &pos, &vel, &vel, &up, 2.0f, 2.0f, 50.0f, 1u, 0x7Fu);
    cutscene_ListenerPosScratch_646230 = pos;
}

void __cdecl cutscene_TickAudioListener_42E358(struct cutscene_data *data, math_vec3 *cameraMatrixCols, float dt)
{
    long double v3;
    uint8_t v4;
    int sndMasterVolume;
    float v6;
    math_vec3 velocity;
    math_vec3 vel;
    math_vec3 pos;
    uint16_t i;
    float v11;
    math_vec3 heading;
    math_vec3 up;

    pos = cameraMatrixCols[3];
    if ( dt <= 0.0f )
    {
        memset(&vel, 0, sizeof(vel));
    }
    else
    {
        vel.x = (float)(((double)pos.x - cutscene_ListenerPosScratch_646230.x) / dt);
        vel.y = (float)(((double)pos.y - cutscene_ListenerPosScratch_646230.y) / dt);
        vel.z = (float)(((double)pos.z - cutscene_ListenerPosScratch_646230.z) / dt);
    }
    cutscene_ListenerPosScratch_646230 = pos;
    v3 = math_Vec3Length_568A50(&vel);
    v11 = (float)v3;
    if ( v3 > 50.0f )
    {
        vel.x = (float)(50.0f / ((double)v11 * 1.5f) * vel.x);
        vel.y = (float)(50.0f / ((double)v11 * 1.5f) * vel.y);
        vel.z = (float)(50.0f / ((double)v11 * 1.5f) * vel.z);
    }
    heading.x = cameraMatrixCols->z;
    heading.y = cameraMatrixCols[1].z;
    heading.z = cameraMatrixCols[2].z;
    up.x = -cameraMatrixCols->y;
    up.y = -cameraMatrixCols[1].y;
    up.z = -cameraMatrixCols[2].y;
    snd_UpdateListener_58AEB7(&listener, &pos, &vel, &heading, &up, 0x7Fu);
    for ( i = 0; i < data->objectCount; ++i )
    {
        if ( (cutscene_Objects_647630[i].craftFlags & 2) != 0 )
        {
            if ( cutscene_Objects_647630[i].state == 1 )
                sndMasterVolume = 0;
            else
                sndMasterVolume = cutscene_Objects_647630[i].sndMasterVolume;
            velocity.x = cutscene_Objects_647630[i].position.x - cutscene_Objects_647630[i].lastPos.x;
            velocity.y = cutscene_Objects_647630[i].position.y - cutscene_Objects_647630[i].lastPos.y;
            velocity.z = cutscene_Objects_647630[i].position.z - cutscene_Objects_647630[i].lastPos.z;
            if ( dt > 0.0f )
            {
                velocity.x = (float)(1.0f / (double)dt * velocity.x);
                velocity.y = (float)(1.0f / (double)dt * velocity.y);
                velocity.z = (float)(1.0f / (double)dt * velocity.z);
            }
            v6 = (float)sndMasterVolume;
            v4 = (uint8_t)((int32_t)(v6));
            snd_Update3DSource_58A620(&cutscene_Objects_647630[i].sndSource, &cutscene_Objects_647630[i].position, &velocity, v4);
            cutscene_Objects_647630[i].lastPos = cutscene_Objects_647630[i].position;
        }
    }
}

bool __cdecl cutscene_HasNamedAnchor_42ECBB(struct object_instance_hdr *instance, const char *name, int subIndex)
{
    int j;
    struct object_anchor_header *entry;

    for ( entry = instance->modelData->anchorTable;
          entry->name[0];
          entry = (struct object_anchor_header *)((char *)entry + 36 * entry->itemCount + 8) )
    {
        for ( j = 0; j < 6 && ((const char *)entry)[j] == name[j] && name[j]; ++j )
            ;
        if ( ((const char *)entry)[j] == name[j] && !name[j] )
            return subIndex < entry->itemCount;
    }
    return false;
}
