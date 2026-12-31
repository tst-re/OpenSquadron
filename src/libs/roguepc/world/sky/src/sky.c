/**
 * @file sky.c
 * @brief sky.lib translation unit -- the per-level sky dome / cloud / moon
 *        rendering subsystem: L3DP message handler, Taloraan cloud init +
 *        per-frame update, dome geometry builder, dome render-list
 *        rotation, moon-direction computation, and the horizon clear
 *        rectangles.
 *
 * Faithful 1:1 port of Sky.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 *
 * Coordinate convention: the engine world is Y-DOWN (the camera is kept at
 * y <= terrainY - clearance, terrain normals point into the ground, the dome
 * model runs from y = -1.19 at the zenith to y = -0.15 at the rim). Negative y
 * is therefore UP.
 */

#include "internal/sky_internal.h"

int __cdecl sky_HandleMessage_4CC990(struct message_object *self, uint16_t eventType, void *data)
{
    struct object_simple_instance *domeInst;
    struct object_simple_instance *jadeMoon;
    struct object_simple_instance *tatSun;
    struct object_simple_instance *tatSun2;
    struct object_simple_instance *barkMoon;
    int levelChar;
    /* STACK-ALIASING: the decomp's cameraPos / dy / dz are one contiguous
     * 12-byte run at [ebp-A4h], [ebp-A0h], [ebp-9Ch], and `&cameraPos` is
     * handed to sky_UpdateClouds_4CD807, which reads it as a 3-float camera
     * position. As three independent locals MSVC placed dy/dz elsewhere, so
     * the cloud-cell world positions were built from stray frame bytes, every
     * cell failed view_IsVisibleInFrustum, and the Taloraan cloud layers never
     * reached the render list. It is one math_vec3. */
    math_vec3 cameraPos;
    struct camera_state *activeCamera;
    struct object_part *p_part0;
    math_pose moonXform;
    math_pose cameraXform;
    char modelName[40];
    struct sky_State *sv;
    int currentLevel;
    struct game_mission_render_payload *payload;

    sv = (struct sky_State *)self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            sv = (struct sky_State *)gsys_Malloc_5846F0(0xD94u, 0);
            self->vars = sv;
            if ( !sv )
                _assert(SV_NEQ_NULL_60226C, SKY_C_602240, 818);
            currentLevel = game_LevelState_704220.currentLevel;
            if ( game_CutsceneActive_7041CF && currentLevel == 19 )
                currentLevel = 0;
            if ( game_CutsceneActive_7041CF && game_CorelliaMedalCutscene_70426C[0] )
                currentLevel = 17;
            switch ( currentLevel )
            {
                case 9:
                    currentLevel = 8;
                    break;
                case 16:
                    currentLevel = 0;
                    break;
                case 17:
                    currentLevel = 5;
                    break;
            }
            if ( currentLevel >= 10 )
                levelChar = currentLevel + 87;      /* 'a' + (level - 10) */
            else
                levelChar = currentLevel + 48;      /* '0' + level */
            sprintf(modelName, "level/sky_%c", levelChar);
            object_LoadModel_46FA6C(modelName, 0, 0, 0);
            domeInst = object_LookupAndAllocInstance_4706D7(SKY_602288);
            sv->inst = domeInst;
            if ( !sv->inst )
                _assert(SV_INST_NEQ_NULL_6022B8, SKY_C_60228C, 843);
            sky_BuildDomeGeometry_4CDF16(sv);
            if ( game_CutsceneActive_7041CF && game_CorelliaMedalCutscene_70426C[0] )
            {
                sv->cameraYOffset = 7.0f;           /* Corellia medal cutscene override */
                sv->cameraYDivisor = 1.5f;
            }
            else
            {
                sv->cameraYOffset = game_GetLevelSkyCameraYOffset_46C9DA() * 18.0f / 18.0f;
                sv->cameraYDivisor = game_GetLevelSkyCameraYDivisor_46C9EF() * 18.0f / 18.0f;
            }
            sv->reserved00 = 0;
            sv->moonCount = 0;
            sv->cloudData = 0;
            switch ( game_levelId_704264 )
            {
                case GAME_LV_MOS_EISLEY:
                case GAME_LV_BEGGARS_CANYON:
                    object_LoadModel_46FA6C(GNRC_STUFF_TAT_SUN_PATH_602334, 0, 0, 0);
                    tatSun = object_LookupAndAllocInstance_4706D7(TAT_SUN_602348);
                    sv->moons[0] = tatSun;
                    if ( !sv->moons[0] )
                        _assert(SV_MOONS_0_NEQ_NULL_60237C, SKY_C_602350, 889);
                    sky_ComputeMoonDirection_4CEA38(sv->moonOffsets, 1.8f, 0.0f, 0.0f, 0.0f);
                    sv->moonScales[0] = 1.4f;
                    object_SetFlags_471D89(&sv->moons[0]->header, 0, 0x9070000u, 0);
                    tatSun2 = object_LookupAndAllocInstance_4706D7(TAT_SUN2_602394);
                    sv->moons[1] = tatSun2;
                    if ( !sv->moons[1] )
                        _assert(SV_MOONS_1_NEQ_NULL_6023CC, SKY_C_6023A0, 895);
                    sky_ComputeMoonDirection_4CEA38(&sv->moonOffsets[1], 1.8f, -10.0f, 15.0f, 0.0f);
                    sv->moonScales[1] = 1.5f;
                    object_SetFlags_471D89(&sv->moons[1]->header, 0, 0x9070000u, 0);
                    sv->moonCount = 2;
                    break;
                case GAME_LV_BARKHESH:
                    object_LoadModel_46FA6C(GNRC_STUFF_BARK_MOON_PATH_6023E4, 0, 0, 0);
                    barkMoon = object_LookupAndAllocInstance_4706D7(MOON_6023FC);
                    sv->moons[0] = barkMoon;
                    if ( !sv->moons[0] )
                        _assert(SV_MOONS_0_NEQ_NULL_602430, SKY_C_602404, 905);
                    sky_ComputeMoonDirection_4CEA38(sv->moonOffsets, 1.8f, 5.0f, 30.0f, 0.0f);
                    sv->moonScales[0] = 1.0f;
                    object_SetFlags_471D89(&sv->moons[0]->header, 0, 0x70000u, 0);
                    sv->moonCount = 1;
                    break;
                case GAME_LV_JADE_MOON:
                    object_LoadModel_46FA6C(GNRC_STUFF_JADE_MOON_PATH_6022CC, 0, 0, 0);
                    jadeMoon = object_LookupAndAllocInstance_4706D7(JADE_MOON_6022E4);
                    sv->moons[0] = jadeMoon;
                    if ( !sv->moons[0] )
                        _assert(SV_MOONS_0_NEQ_NULL_60231C, SKY_C_6022F0, 878);
                    sky_ComputeMoonDirection_4CEA38(sv->moonOffsets, 2.0f, 0.0f, 0.0f, 13.0f);
                    sv->moonScales[0] = 2.0f;
                    object_SetFlags_471D89(&sv->moons[0]->header, 0, 0x470000u, 0);
                    sv->moonCount = 1;
                    break;
                case GAME_LV_TALORAAN:
                    sky_InitClouds_4CD254(sv);
                    break;
                default:
                    break;
            }
            /* direction vector of the first directional light (the one the terrain lighting uses) */
            sv->sunDirCached = world_hmap_703FA0.dirLights[0]->vec;
            sv->field868 = 0;
            break;
        case MSG_EVENT_DESTROY:
            for ( currentLevel = 0; currentLevel < sv->moonCount; ++currentLevel )
                object_DisposeInstance_4710E0(&sv->moons[currentLevel]->header);
            object_DisposeInstance_4710E0(&sv->inst->header);
            if ( sv->cloudData )
            {
                gsys_free_584960(sv->cloudData->c_mat);
                gsys_free_584960(sv->cloudData);
            }
            break;
        case MSG_EVENT_RENDER:
            payload = (struct game_mission_render_payload *)data;
            activeCamera = viewport_States_705000[0].activeCamera;
            math_BuildPoseFromMatrix4x3_46F44C((math_pose *)&cameraXform,
                                                  &viewport_States_705000[0].activeCamera->matrix);
            (void)activeCamera;
            if ( sv->inst )
            {
                p_part0 = &sv->inst->part0;
                sv->domeScale = 18.0f;
                for ( currentLevel = 0; currentLevel < 16; ++currentLevel )
                    /* Dome segment depth sort key = the view camera's far-clip
                     * plane pulled 0.2 in, so the dome is drawn behind
                     * everything. 0x4CCF74:
                     *   mov edx,[ebp-0A8h] / mov eax,[edx] / fld [eax+28h]
                     * -- payload->camera->farClip (+0x28). */
                    sv->segments[currentLevel].distance = payload->camera->farClip - 0.2f;
                cameraPos.x = cameraXform.position.x;
                /* vertical parallax */
                cameraPos.y = cameraXform.position.y / sv->cameraYDivisor + sv->cameraYOffset;
                cameraPos.z = cameraXform.position.z;
                for ( currentLevel = 0; currentLevel < sv->moonCount; ++currentLevel )
                {
                    p_part0 = &sv->moons[currentLevel]->part0;
                    moonXform.position.x = cameraPos.x + sv->moonOffsets[currentLevel].x;
                    moonXform.position.y = cameraPos.y + sv->moonOffsets[currentLevel].y;
                    moonXform.position.z = cameraPos.z + sv->moonOffsets[currentLevel].z;
                    /* view axis: from the moon towards the REAL camera position */
                    moonXform.axisX.x = -(moonXform.position.x - cameraXform.position.x);
                    moonXform.axisX.y = -(moonXform.position.y - cameraXform.position.y);
                    moonXform.axisX.z = -(moonXform.position.z - cameraXform.position.z);
                    if ( game_levelId_704264 )
                    {
                        /* the world Y axis (Y points down in this engine) */
                        moonXform.axisY.x = 0.0f;
                        moonXform.axisY.y = 1.0f;
                        moonXform.axisY.z = 0.0f;
                    }
                    else
                    {
                        /* level 0: the camera up axis (the sun rolls with the camera) */
                        moonXform.axisY = cameraXform.axisY;
                    }
                    math_MatrixOrthonormalize_46F4C8((math_pose *)&moonXform);
                    math_BuildMatrix4x3FromPose_46F260(
                        &p_part0->matrix,
                        &moonXform,
                        sv->moonScales[currentLevel]);
                    /* push the moon part on the background render list (LIFO) */
                    p_part0->links[0] = (struct object_part *)*payload->renderListBackground;
                    if ( p_part0->links[0] )
                        p_part0->links[0]->links[1] = p_part0;
                    *payload->renderListBackground = p_part0;
                    p_part0->links[1] = 0;
                }
                if ( sv->cloudData )
                    sky_UpdateClouds_4CD807(
                        (struct object_part **)payload->renderListBackground,
                        payload->camera,
                        sv,
                        &cameraXform,
                        &cameraPos);
                p_part0 = &sv->inst->part0;
                math_SetScaleMatrix_568670(&p_part0->matrix, sv->domeScale, sv->domeScale, sv->domeScale);
                math_TranslateMatrix_568580(&p_part0->matrix, cameraPos.x, cameraPos.y, cameraPos.z);
                sky_RotateDomeRenderList_4CE8D0(&cameraXform, sv);
                sky_RenderHorizonOverlay_4CEB01(payload, sv, &cameraXform);
                /* push the dome part on the background render list (LIFO) */
                p_part0->links[0] = (struct object_part *)*payload->renderListBackground;
                if ( p_part0->links[0] )
                    p_part0->links[0]->links[1] = p_part0;
                *payload->renderListBackground = p_part0;
                p_part0->links[1] = 0;
            }
            break;
    }
    return 1;
}

void __cdecl sky_InitClouds_4CD254(struct sky_State *sv)
{
    unsigned int flags;
    float scrollSpeed;
    float yOffsetTmp1;
    float yOffsetTmp2;
    float yOffset;
    struct sky_CloudLayer *layer;
    int layerIdx;
    int i;
    int tmplIdx;
    int tileIdx;
    struct sky_CloudState *cv;
    struct sky_CloudQuadPacket *packets;

    cv = (struct sky_CloudState *)gsys_Malloc_5846F0(0x2690u, 0);
    sv->cloudData = cv;
    if ( !cv )
        _assert(CV_NEQ_NULL_602474, SKY_C_602448, 120);
    /* Port change: the clouds take turns with 7 textures. */
    cv->c_mat = halHelper_LoadMaterialList_46C416(GNRC_STUFF_TL_CLOUDS_PATH_602480, 0, 0, 0, 0, 7, 0);
    if ( !cv->c_mat )
        _assert(CV_C_MAT_NEQ_NULL_6024C4, SKY_C_602498, 122);
    for ( i = 0; i < 50; ++i )
    {
        cv->parts[i].links[3] = 0;
        cv->parts[i].links[2] = 0;
        cv->parts[i].links[1] = 0;
        cv->parts[i].links[0] = 0;
        cv->parts[i].extras = &cv->instMesh[i];
        cv->parts[i].unused14 = 0;
        cv->instMesh[i].prev = 0;
        cv->instMesh[i].next = 0;
        cv->instMesh[i].indirectObject = 0;
        cv->instMesh[i].flags = 4;
        cv->instMesh[i].distance = 0.0f;
        cv->instMesh[i].lightList = 0;
        cv->instMesh[i].vertexCount = 4;
        cv->instMesh[i].normalCount = 0;
        cv->instMesh[i].meshGroupList = 0;
        cv->instMesh[i].vertexBuffer = sky_CloudTileQuad_602210;
        cv->instMesh[i].normalBuffer = 0;
        hal_ClearCacheRef_56E960(&cv->instMesh[i]);
        cv->slotOwner[i] = 0xFF;
        cv->slotIndex[i] = (uint8_t)i;
    }
    tmplIdx = 0;
    packets = cv->packets;
    while ( tmplIdx < 14 )
    {
        cv->instMesh[tmplIdx].prev = 0;     /* original writes instMesh[].prev here (copy-paste slip) */
        cv->templMesh[tmplIdx].next = 0;
        cv->templMesh[tmplIdx].indirectObject = 0;
        cv->templMesh[tmplIdx].flags = 43450376;
        cv->templMesh[tmplIdx].distance = 0.0f;
        cv->templMesh[tmplIdx].lightList = 0;
        cv->templMesh[tmplIdx].vertexCount = 4;
        cv->templMesh[tmplIdx].normalCount = 0;
        cv->templMesh[tmplIdx].meshGroupList = &cv->prims[tmplIdx];
        cv->templMesh[tmplIdx].vertexBuffer = sky_CloudTileQuad_602210;
        cv->templMesh[tmplIdx].normalBuffer = 0;
        hal_ClearCacheRef_56E960(&cv->templMesh[tmplIdx]);
        cv->prims[tmplIdx].prev = 0;
        cv->prims[tmplIdx].next = 0;
        cv->prims[tmplIdx].faceData = &cv->packets[tmplIdx].face;
        cv->prims[tmplIdx].faceCount = 1;
        cv->packets[tmplIdx].face.flags = 12;
        /* layout word 0x0A0C9005: size 40 B, index offset 12, colour offset 36, UV offset 20 */
        cv->packets[tmplIdx].face.layoutWord = 168595461;
        *(uint32_t *)&cv->packets[tmplIdx].face.reserved08 = 0;
        flags = packets->face.flags;
        LOBYTE(flags) = (uint8_t)(packets->face.flags | 0x82);   /* 12 | 0x82 = 0x8E: quad + UV + bits 1, 7 */
        packets->face.flags = flags;
        /* dword at +8: low word reserved08 = 0, high word materialIdx = c_mat[template % 7] */
        *(uint32_t *)&packets->face.reserved08 = (uint32_t)(cv->c_mat[tmplIdx % 7] << 16);
        packets->idx[0] = 0;
        packets->idx[3] = 1;
        packets->idx[2] = 2;
        packets->idx[1] = 3;
        packets->uv[0] = 0;
        packets->uv[1] = 0;
        packets->uv[6] = 4096;
        packets->uv[7] = 0;
        packets->uv[4] = 4096;
        packets->uv[5] = 4096;
        packets->uv[2] = 0;
        packets->uv[3] = 4096;
        if ( tmplIdx >= 7 )
        {
            packets->tint.r = 0xB6;             /* dark tint, templates 7..13 */
            packets->tint.g = 0x8C;
            packets->tint.b = 0x57;
        }
        else
        {
            packets->tint.r = 0xC3;             /* light tint, templates 0..6 */
            packets->tint.g = 0xA3;
            packets->tint.b = 0x77;
        }
        packets->tint.a = 0xFF;
        ++tmplIdx;
        ++packets;
    }
    for ( layerIdx = 0; layerIdx < 4; ++layerIdx )
    {
        layer = &cv->layers[layerIdx];
        if ( layerIdx )
        {
            if ( layerIdx == 1 )
            {
                yOffsetTmp2 = -5.0f;
            }
            else
            {
                if ( layerIdx == 2 )
                    yOffsetTmp1 = 15.0f;
                else
                    yOffsetTmp1 = -15.0f;
                yOffsetTmp2 = yOffsetTmp1;
            }
            yOffset = yOffsetTmp2;
        }
        else
        {
            yOffset = 5.0f;
        }
        layer->yOffset = yOffset;               /* 5, -5, 15, -15 (Y points down: positive = below the camera) */
        if ( (unsigned int)layerIdx < 2 )
            scrollSpeed = 1.0f;
        else
            scrollSpeed = 0.5f;
        cv->layers[layerIdx].scrollSpeed = scrollSpeed;
        cv->layers[layerIdx].scrollV = 0.0f;
        cv->layers[layerIdx].scrollU = 0.0f;
        cv->layers[layerIdx].lastCamZ = 0.0f;
        cv->layers[layerIdx].lastCamX = 0.0f;
        for ( tileIdx = 0; tileIdx < 16; ++tileIdx )
            layer->tiles[tileIdx] = 0xFF;
    }
    cv->lastSlot = 49;                          /* slotOwner / slotIndex / lastSlot are never read by the sky code */
}

void __cdecl sky_UpdateClouds_4CD807(
        struct object_part **renderListHead,
        struct hal_scene_view *camera,
        struct sky_State *sv,
        math_pose *cameraMatrix,
        math_vec3 *cameraPos)
{
    double v5;
    float negCamX;
    float negCamY;
    float tiltAngle;
    float negCamZ;
    int tmplIdx;
    struct sky_CloudLayer *layer;
    int layerIdx;
    math_quat tiltQuat;
    math_matrix4x3 tiltMatrix;
    int col;
    float zOff;
    math_vec3 tileCenter;
    int tileIdx;
    float absFwdY;
    float xOff;
    struct sky_CloudState *cv;
    float tiltBlend;
    struct object_part *part;
    math_vec3 tiltAxis;
    math_vec3 fwdXZ;
    int numVisible;

    cv = sv->cloudData;
    numVisible = 0;
    for ( layerIdx = 0; layerIdx < 4; ++layerIdx )
    {
        layer = &cv->layers[layerIdx];
        tileCenter.y = cameraPos->y + layer->yOffset;
        cv->layers[layerIdx].scrollU = cameraPos->x * cv->layers[layerIdx].scrollSpeed
                                     - cv->layers[layerIdx].lastCamX
                                     + cv->layers[layerIdx].scrollU;
        if ( layer->scrollU >= 0.0f )
        {
            if ( layer->scrollU > 30.0f )
            {
                layer->scrollU = (float)fmod(layer->scrollU, 30.0);
                for ( col = 0; col < 4; ++col )
                {
                    for ( tileIdx = 1; tileIdx < 4; ++tileIdx )
                        layer->tiles[4 * col - 1 + tileIdx] = layer->tiles[4 * col + tileIdx];
                    layer->tiles[4 * col - 1 + tileIdx] = 0xFF;
                }
            }
        }
        else
        {
            layer->scrollU = 30.0f - (float)fmod(-layer->scrollU, 30.0);
            for ( col = 0; col < 4; ++col )
            {
                for ( tileIdx = 3; tileIdx > 0; --tileIdx )
                    layer->tiles[4 * col + tileIdx] = layer->tiles[4 * col - 1 + tileIdx];
                layer->tiles[4 * col] = 0xFF;
            }
        }
        layer->lastCamX = cameraPos->x * layer->scrollSpeed;
        layer->scrollV = cameraPos->z * layer->scrollSpeed - layer->lastCamZ + layer->scrollV;
        if ( layer->scrollV >= 0.0f )
        {
            if ( layer->scrollV > 30.0f )
            {
                layer->scrollV = (float)fmod(layer->scrollV, 30.0);
                for ( col = 1; col < 4; ++col )
                {
                    for ( tileIdx = 0; tileIdx < 4; ++tileIdx )
                        layer->tiles[4 * col - 4 + tileIdx] = layer->tiles[4 * col + tileIdx];
                }
                for ( tileIdx = 0; tileIdx < 4; ++tileIdx )
                    layer->tiles[tileIdx + 12] = 0xFF;
            }
        }
        else
        {
            layer->scrollV = 30.0f - (float)fmod(-layer->scrollV, 30.0);
            for ( col = 3; col > 0; --col )
            {
                for ( tileIdx = 0; tileIdx < 4; ++tileIdx )
                    layer->tiles[4 * col + tileIdx] = layer->tiles[4 * col - 4 + tileIdx];
            }
            for ( tileIdx = 0; tileIdx < 4; ++tileIdx )
                layer->tiles[tileIdx] = 0xFF;
        }
        layer->lastCamZ = cameraPos->z * layer->scrollSpeed;
        v5 = fabs(cameraMatrix->axisX.y);
        absFwdY = (float)v5;
        if ( v5 >= 0.99900001 )
        {
            tiltBlend = 0.0f;
        }
        else
        {
            tiltBlend = (float)(1.0 - math_Asin_568020(absFwdY) * 0.63661975);
            tiltBlend = (float)((1.0 - sin((0.5 - tiltBlend) * 3.1415927)) * 0.5);
            fwdXZ.x = cameraMatrix->axisX.x;
            fwdXZ.y = 0.0f;
            fwdXZ.z = cameraMatrix->axisX.z;
            math_Vec3Normalize_568A80(&fwdXZ);
            tiltAxis.x = fwdXZ.z;
            tiltAxis.y = 0.0f;
            tiltAxis.z = -fwdXZ.x;
            tiltAngle = sky_CloudLayerTiltDeg_602230[layerIdx] * tiltBlend;
            math_QuatFromUnitAxisAngle_568CE0(&tiltQuat, &tiltAxis, tiltAngle);
            math_QuatToMatrix_568E40(&tiltQuat, &tiltMatrix);
            math_TranslateMatrix_568580(
                &tiltMatrix,
                cameraMatrix->position.x,
                cameraMatrix->position.y,
                cameraMatrix->position.z);
        }
        zOff = -30.0f;
        tileIdx = 0;
        while ( tileIdx < 16 && numVisible < 50 )
        {
            xOff = -30.0f;
            for ( col = 0; col < 4; ++col )
            {
                if ( layer->tiles[tileIdx] == 255 )
                    layer->tiles[tileIdx] = (uint8_t)(rand() % 7);
                tileCenter.x = cameraPos->x - layer->scrollU + xOff;
                tileCenter.z = cameraPos->z - layer->scrollV + zOff;
                if ( view_IsVisibleInFrustum_569100(camera, 0, &tileCenter, 30.0f, 0) )
                {
                    part = &cv->parts[numVisible];
                    if ( layerIdx <= 2 )
                        tmplIdx = layer->tiles[tileIdx];
                    else
                        tmplIdx = layer->tiles[tileIdx] + 7;
                    cv->instMesh[numVisible].indirectObject = &cv->templMesh[tmplIdx];
                    math_SetScaleMatrix_568670(&part->matrix, 30.0f, 1.0f, 30.0f);
                    math_TranslateMatrix_568580(&part->matrix, tileCenter.x, tileCenter.y, tileCenter.z);
                    if ( tiltBlend != 0.0f )
                    {
                        negCamZ = -cameraMatrix->position.z;
                        negCamY = -cameraMatrix->position.y;
                        negCamX = -cameraMatrix->position.x;
                        math_TranslateMatrix_568580(&part->matrix, negCamX, negCamY, negCamZ);
                        math_MultiplyMatrix4x3_5682E0(&tiltMatrix, &part->matrix, &part->matrix);
                    }
                    part->links[0] = *renderListHead;
                    if ( part->links[0] )
                        part->links[0]->links[1] = part;
                    part->links[1] = 0;
                    *renderListHead = part;
                    if ( ++numVisible >= 50 )
                        break;
                }
                xOff = xOff + 30.0f;
                ++tileIdx;
            }
            zOff = zOff + 30.0f;
        }
    }
}

void __cdecl sky_BuildDomeGeometry_4CDF16(struct sky_State *sv)
{
    double angle;
    unsigned int hdrTmp;
    uint16_t vertIdx;
    int v4;
    int v5;
    struct sky_HorizonQuadVerts *v6;
    int v7;
    struct sky_HorizonQuadVerts *v8;
    int v9;
    int v10;
    struct sky_HorizonQuadVerts *v11;
    int v12;
    struct sky_HorizonQuadVerts *v13;
    float x;
    float y;
    unsigned int segFlags;
    struct hob_face_chain_node *primDescriptor;
    int vtxIdx;
    int octant;
    int copyIdx;
    int quadIdx;
    int skirtFaceCount;
    int skirtQuadIdx;
    /* The 16 per-bucket face-offset lists are ONE contiguous 64-byte run at
     * [ebp-0A4h]. Index [0..7] = octant faces, [8..15] = the skirt faces of
     * octant i - 8. */
    uint16_t *pieFaces[16];
    struct hal_color_rgba skyMaterial;
    int rimVtx;
    int i;
    uint16_t horizonMaterial;
    struct hob_vertex *positions;
    struct sky_HorizonQuadVerts *skirtVerts;
    uint16_t pieCount[16];
    int streamOffset;
    int maxHorizonY;
    struct hob_object *skyModel;
    struct sky_HorizonQuadPacket *dst;
    void *streamCopy;
    int flagsOctant;
    int maxHorizonX;
    int16_t edgeMidX;
    int16_t edgeMidZ;
    uint16_t *faceVerts;
    int flagsSkirt;

    maxHorizonY = -20000;
    maxHorizonX = -20000;
    flagsOctant = (int)(game_GetLevelSkyDomeFlags_46C9B0() | 0x3D0008);
    flagsSkirt = (int)(game_GetLevelSkySkirtFlags_46C9C5() | 0x3D0008);
    game_GetLevelHorizonColor_46CA4A(&skyMaterial);
    skyModel = object_LookupSimpleModel_47136C(SKY_6024D8);
    primDescriptor = skyModel->sceneRoot->meshdef0->primDescriptor;
    positions = skyModel->sceneRoot->meshdef0->positions;
    horizonMaterial = hal_FindMaterialByName_569B00(SKY_HORIZON_6024DC);
    (void)horizonMaterial;
    for ( i = 0; i < 16; ++i )
    {
        pieFaces[i] = (uint16_t *)gsys_Malloc_5846F0(2 * primDescriptor->faceCount, 0);
        if ( !pieFaces[i] )
            _assert(PIE_FACES_I_NEQ_NULL_602514, SKY_C_6024E8, 386);
        pieCount[i] = 0;
    }
    i = 0;
    LOWORD(streamOffset) = 0;
    /* pass 1: dst walks the MODEL's HOB face stream (really a hob_face_header *;
     * typed as sky_HorizonQuadPacket * only because dst later holds the skirt
     * packet being written) */
    dst = (struct sky_HorizonQuadPacket *)primDescriptor->faceData;
    while ( (unsigned int)i < (unsigned int)primDescriptor->faceCount )
    {
        /* model face: index array at + ((word1 >> 18) & 0x3F) * 4 bytes */
        faceVerts = (uint16_t *)((char *)dst + ((dst->face.layoutWord & 0xFC0000u) >> 16));
        /* model face flags: bit 3 (8) = isQuad; the dome model's horizon band is the quad faces */
        if ( (dst->face.flags & 8) != 0 )
        {
            for ( vtxIdx = 0; vtxIdx < 4; ++vtxIdx )
            {
                if ( maxHorizonY < positions[faceVerts[vtxIdx]].y )
                    maxHorizonY = positions[faceVerts[vtxIdx]].y;
                if ( maxHorizonX < positions[faceVerts[vtxIdx]].x )
                    maxHorizonX = positions[faceVerts[vtxIdx]].x;
            }
        }
        /* next model face = this + ((word1 >> 24) & 0x3F) * 4 bytes (HOB face size) */
        dst = (struct sky_HorizonQuadPacket *)((char *)dst + ((dst->face.layoutWord & 0x3F000000u) >> 22));
        ++i;
    }
    sv->horizonHeight = (float)((double)maxHorizonY / 256.0);
    sv->horizonRadius = (float)((double)maxHorizonX / 256.0);
    i = 0;
    skirtFaceCount = 0;
    LOWORD(streamOffset) = 0;
    /* pass 2: model face stream again (bucket faces by octant and collect skirt faces) */
    dst = (struct sky_HorizonQuadPacket *)primDescriptor->faceData;
    while ( (unsigned int)i < (unsigned int)primDescriptor->faceCount )
    {
        faceVerts = (uint16_t *)((char *)dst + ((dst->face.layoutWord & 0xFC0000u) >> 16));
        edgeMidX = (int16_t)((positions[faceVerts[2]].x + positions[faceVerts[1]].x - 2 * positions[faceVerts[0]].x) / 2
                           + positions[faceVerts[0]].x);
        edgeMidZ = (int16_t)((positions[faceVerts[2]].z + positions[faceVerts[1]].z - 2 * positions[faceVerts[0]].z) / 2
                           + positions[faceVerts[0]].z);
        y = (float)edgeMidZ;
        x = (float)edgeMidX;
        angle = math_Atan2_568130(x, y);
        octant = (int32_t)(angle / 0.78539819) & 7;
        pieFaces[octant][pieCount[octant]++] = (uint16_t)streamOffset;
        /* model face isQuad (horizon band); at most 30 skirt quads over all octants */
        if ( (dst->face.flags & 8) != 0 && skirtFaceCount < 30 )
        {
            for ( rimVtx = 0; rimVtx < 4; ++rimVtx )
            {
                if ( abs(maxHorizonY - positions[faceVerts[rimVtx]].y) < 10 )
                {
                    pieFaces[octant + 8][pieCount[octant + 8]++] = (uint16_t)streamOffset;
                    ++skirtFaceCount;
                    break;
                }
            }
        }
        /* streamOffset += model face size; pieFaces stores byte offsets */
        LOWORD(streamOffset) = (uint16_t)(((dst->face.layoutWord & 0x3F000000u) >> 22) + streamOffset);
        dst = (struct sky_HorizonQuadPacket *)((char *)dst + ((dst->face.layoutWord & 0x3F000000u) >> 22));
        ++i;
    }
    streamCopy = gsys_Malloc_5846F0((uint16_t)streamOffset, 0);
    if ( !streamCopy )
        _assert(NF_NEQ_NULL_602558, SKY_C_60252C, 447);
    memcpy(streamCopy, primDescriptor->faceData, (uint16_t)streamOffset);
    /* maxHorizonX is reused from here: it now holds game_GetLevelSkySkirtDepth (skirt depth) */
    maxHorizonX = game_GetLevelSkySkirtDepth_46CA64();
    i = 0;
    skirtQuadIdx = 0;
    /* pass 3: dst = model stream WRITE cursor for the in-place octant rewrite
     * (segments 0..7); for segments 8..15 it is reused as the skirt packet pointer */
    dst = (struct sky_HorizonQuadPacket *)primDescriptor->faceData;
    while ( i < 16 )
    {
        memcpy(&sv->segments[i], skyModel->sceneRoot->meshdef0, 0x44u);
        sv->segments[i].next = 0;
        sv->segments[i].prev = 0;
        if ( i >= 8 )
            segFlags = (unsigned int)flagsSkirt;
        else
            segFlags = (unsigned int)flagsOctant;
        sv->segments[i].flags = segFlags;
        sv->segments[i].distance = 1.0f;
        sv->segments[i].meshGroupList = &sv->segPrims[i];
        hal_ClearCacheRef_56E960(&sv->segments[i]);
        sv->segPrims[i].next = 0;
        sv->segPrims[i].prev = 0;
        /* octant segments: faceData = current position in the rewritten model stream;
         * skirt segments overwrite it below */
        sv->segPrims[i].faceData = &dst->face;
        sv->segPrims[i].faceCount = pieCount[i];
        if ( i >= 8 )
        {
            if ( game_levelId_704264 == GAME_LV_TALORAAN )
            {
                sv->segPrims[i].faceData = &sv->horizonPackets[skirtQuadIdx].face;
                sv->segPrims[i].faceCount = 0;
                skirtVerts = &sv->horizonVerts[skirtQuadIdx];
                sv->segments[i].vertexBuffer = skirtVerts;
            }
            else
            {
                sv->segPrims[i].faceData = &sv->horizonPackets[skirtQuadIdx].face;
                sv->segPrims[i].faceCount = pieCount[i];
                skirtVerts = &sv->horizonVerts[skirtQuadIdx];
                sv->segments[i].vertexBuffer = skirtVerts;
                for ( quadIdx = 0; quadIdx < pieCount[i]; ++quadIdx )
                {
                    /* dst = model face from the saved copy (read only: pieFaces holds byte
                     * offsets); the skirt packet is written only after the next line */
                    dst = (struct sky_HorizonQuadPacket *)((char *)streamCopy + pieFaces[i][quadIdx]);
                    faceVerts = (uint16_t *)((char *)dst + ((dst->face.layoutWord & 0xFC0000u) >> 16));
                    /* from here dst is the skirt packet being written */
                    dst = &sv->horizonPackets[skirtQuadIdx];
                    dst->face.flags = 24;
                    dst->face.layoutWord = 151801856;
                    *(uint32_t *)&dst->face.reserved08 = 0;
                    hdrTmp = dst->face.flags;
                    LOBYTE(hdrTmp) = (uint8_t)(dst->face.flags | 0x80);
                    dst->face.flags = hdrTmp;
                    dst->vertexColors[0] = world_ClearColor_703F88;
                    dst->vertexColors[1] = world_ClearColor_703F88;
                    dst->vertexColors[2] = skyMaterial;
                    dst->vertexColors[3] = skyMaterial;
                    dst->idx[0] = (uint16_t)(4 * quadIdx + 3);
                    dst->idx[1] = (uint16_t)(4 * quadIdx + 2);
                    dst->idx[2] = (uint16_t)(4 * quadIdx + 1);
                    dst->idx[3] = (uint16_t)(4 * quadIdx);
                    for ( rimVtx = 0; rimVtx < 4; ++rimVtx )
                    {
                        if ( abs(maxHorizonY - positions[faceVerts[rimVtx]].y) < 10 )
                        {
                            vertIdx = faceVerts[rimVtx];
                            v4 = *(int *)&positions[vertIdx].x;
                            v5 = *(int *)&positions[vertIdx].z;
                            v6 = skirtVerts;
                            *(int *)&skirtVerts->v[3].x = v4;
                            *(int *)&v6->v[3].z = v5;
                            v7 = *(int *)&skirtVerts->v[3].z;
                            v8 = skirtVerts;
                            *(int *)&skirtVerts->v[0].x = *(int *)&skirtVerts->v[3].x;
                            *(int *)&v8->v[0].z = v7;
                            LOWORD(v8) = faceVerts[rimVtx + 1];
                            v9 = *(int *)&positions[(uint16_t)(size_t)v8].x;
                            v10 = *(int *)&positions[(uint16_t)(size_t)v8].z;
                            v11 = skirtVerts;
                            *(int *)&skirtVerts->v[2].x = v9;
                            *(int *)&v11->v[2].z = v10;
                            v12 = *(int *)&skirtVerts->v[2].z;
                            v13 = skirtVerts;
                            *(int *)&skirtVerts->v[1].x = *(int *)&skirtVerts->v[2].x;
                            *(int *)&v13->v[1].z = v12;
                            /* the skirt bottom edge (v[2], v[3]) is the rim lowered by skyParamC in Y */
                            skirtVerts->v[2].y = (int16_t)(skirtVerts->v[2].y + maxHorizonX);
                            skirtVerts->v[3].y = (int16_t)(skirtVerts->v[3].y + maxHorizonX);
                            break;
                        }
                    }
                    ++skirtVerts;
                    ++skirtQuadIdx;
                }
                sv->segments[i].vertexCount = 4 * quadIdx;
            }
        }
        else
        {
            for ( copyIdx = 0; copyIdx < pieCount[i]; ++copyIdx )
            {
                /* copy this octant's faces from the saved copy over the model stream:
                 * faces end up sorted by octant */
                memcpy(
                    dst,
                    (char *)streamCopy + pieFaces[i][copyIdx],
                    (*(uint32_t *)((uint8_t *)streamCopy + pieFaces[i][copyIdx] + 4) & 0x3F000000u) >> 22);
                dst = (struct sky_HorizonQuadPacket *)((char *)dst + ((dst->face.layoutWord & 0x3F000000u) >> 22));
            }
        }
        ++i;
    }
    gsys_free_584960(streamCopy);
    for ( i = 0; i < 16; ++i )
        gsys_free_584960(pieFaces[i]);
}

void __cdecl sky_RotateDomeRenderList_4CE8D0(math_pose *cameraMatrix, struct sky_State *sv)
{
    double heading;
    struct hal_object *nextLink;
    struct hal_object *prevLink;
    struct hal_object *segments;
    int i;
    int lastOct;
    int firstOct;

    segments = sv->segments;
    /* view direction y = sin(pitch); up to about 44 degrees: heading window, steeper: all 8 octants */
    if ( fabs(cameraMatrix->axisX.y) <= 0.699999988079071 )
    {
        heading = math_Atan2_568130(cameraMatrix->axisX.x, cameraMatrix->axisX.z);
        /* heading octant; window = octants heading-2 .. heading+2 (firstOct may be
         * negative; indices use & 7) */
        firstOct = ((int32_t)(heading / 0.78539819) & 7) - 2;
        lastOct = firstOct + 4;
    }
    else
    {
        firstOct = 0;                           /* looking steeply up/down: all 8 octants */
        lastOct = 7;
    }
    for ( i = firstOct; i <= lastOct; ++i )
    {
        if ( i == firstOct )
            prevLink = 0;
        else
            prevLink = &segments[(((uint8_t)i - 1) & 7) + 8];
        /* octant o = i & 7: chain is octant mesh segments[o] -> its skirt segments[o + 8]
         * -> next octant mesh; first prev = NULL, last next = NULL */
        segments[i & 7].prev = prevLink;
        segments[i & 7].next = &segments[(i & 7) + 8];
        segments[(i & 7) + 8].prev = &segments[i & 7];
        if ( i == lastOct )
            nextLink = 0;
        else
            nextLink = &segments[((uint8_t)i + 1) & 7];
        segments[(i & 7) + 8].next = nextLink;
    }
    /* chain head = first octant mesh; the part renders this list */
    sv->inst->part0.extras = &sv->segments[firstOct & 7];
}

void __cdecl sky_ComputeMoonDirection_4CEA38(
        math_vec3 *out,
        float divisor,
        float pitchDeg,
        float yawDeg,
        float rollDeg)
{
    math_matrix4x3 m;
    math_vec3 dir;

    dir.x = -world_hmap_703FA0.dirLights[0]->vec.x;
    dir.z = -world_hmap_703FA0.dirLights[0]->vec.z;
    if ( dir.x == 0.0f )
        dir.x = 1.0f;                           /* guard against a zero vector; only x is tested (as in the original) */
    /* Y points down, so negative y is ABOVE the horizon: elevation atan(1 / divisor) */
    dir.y = (float)(-sqrt(dir.x * dir.x + dir.z * dir.z) / divisor);
    math_Vec3Normalize_568A80(&dir);
    math_SetScaleMatrix_568670(&m, 18.0f, 18.0f, 18.0f);   /* 18.0 = dome radius (sky_State::domeScale) */
    math_RotateMatrixX_5686B0(&m, pitchDeg);
    math_RotateMatrixZ_568870(&m, rollDeg);
    math_RotateMatrixY_568790(&m, yawDeg);
    math_TransformVector_5689D0(&m, &dir, out);            /* out = m * dir: length 18 */
}

void __cdecl sky_RenderHorizonOverlay_4CEB01(
        struct game_mission_render_payload *payload,
        struct sky_State *sv,
        math_pose *cameraXform)
{
    double fwdLen;
    double halfFovRad;
    int16_t rect1Left;
    int16_t rect0Left;
    int16_t rect1RightEnd;
    int16_t rect0RightEnd;
    int16_t rect1Bottom;
    int16_t rect0Bottom;
    int16_t rect1Top;
    int16_t rect0Top;
    double absM4;
    float yawDeg;
    double cosHalfFov;
    int marginY;
    int bandMax;
    int bandMin;
    int yRight;
    int yRightLow;
    int yRightHigh;
    /* The three projected rim samples (x, y, depth) are ONE contiguous 36-byte
     * run at [ebp-0A8h]; the loop below fills projected[0..2]. The decompiler
     * split it into separate floats indexed across the whole run. */
    math_vec3 projected[3];
    int xTop;
    int viewTop;
    math_vec3 rimView;
    math_matrix4x3 rotM;
    math_vec3 rimDir;
    int marginX;
    int i;
    int rimY;
    int yLeft;
    float focal;
    struct hal_clip_rect *rects;
    int viewBottom;
    math_vec3 rimWorld;
    int rimX;
    int xBottom;
    float rimDist;

    marginY = app_GetYResolution_46CA85() / 30;
    marginX = app_GetXResolution_46CA7A() / 20;
    rimDist = (float)(sqrt(sv->horizonRadius * sv->horizonRadius + sv->horizonHeight * sv->horizonHeight)
                      * sv->domeScale);
    rimDir.x = cameraXform->axisX.x;
    rimDir.y = 0.0f;
    rimDir.z = cameraXform->axisX.z;
    fwdLen = sqrt(rimDir.x * rimDir.x + rimDir.z * rimDir.z);
    focal = (float)fwdLen;                      /* focal first holds the horizontal heading length; reused as cot(fov / 2) below */
    if ( fwdLen >= 0.5 )
    {
        rimDir.x = rimDir.x / focal;
        rimDir.y = sv->horizonHeight / sv->horizonRadius / focal;
        rimDir.z = rimDir.z / focal;
        math_Vec3Normalize_568A80(&rimDir);
        rimDir.x = rimDir.x * rimDist;
        rimDir.y = rimDir.y * rimDist;
        rimDir.z = rimDir.z * rimDist;
        halfFovRad = payload->camera->fov * 0.0087266462;
        rimDist = (float)halfFovRad;            /* rimDist is reused: now the half fov in radians */
        cosHalfFov = cos(halfFovRad);
        focal = (float)(cosHalfFov / sin(rimDist));   /* cot(fov / 2), the projection scale */
        for ( i = 0; i < 3; ++i )
        {
            if ( i )
            {
                if ( i == 2 )
                    yawDeg = 25.0f;
                else
                    yawDeg = 0.0f;
                math_SetRotationMatrixY_568820(&rotM, yawDeg);
            }
            else
            {
                math_SetRotationMatrixY_568820(&rotM, -25.0f);
            }
            math_TranslateMatrix_568580(
                &rotM,
                sv->inst->part0.matrix.m[9],
                sv->inst->part0.matrix.m[10],
                sv->inst->part0.matrix.m[11]);
            math_TransformPoint_568950(&rotM, &rimDir, &rimWorld);
            math_TransformPoint_568950(&payload->camera->matrix, &rimWorld, &rimView);
            projected[i].x = rimView.x * focal / rimView.z * 0.75f;
            projected[i].y = rimView.y * focal / rimView.z;
            projected[i].z = rimView.z;
        }
        rects = &payload->clipRegionList->regions[payload->clipRegionList->count];
        rimX = (int32_t)((double)(payload->camera->viewportWidth / 2)
                       + (double)(payload->camera->viewportWidth / 2) * projected[1].x);
        rimY = (int32_t)((double)(payload->camera->viewportHeight / 2)
                       + (double)(payload->camera->viewportHeight / 2) * projected[1].y);
        absM4 = fabs(payload->camera->matrix.m[4]);
        if ( fabs(payload->camera->matrix.m[3]) >= absM4 )
        {
            xTop = (int32_t)((double)rimX - (double)rimY
                                          * ((projected[1].x - projected[0].x)
                                           / (projected[1].y - projected[0].y)));
            xBottom = (int32_t)((double)rimX
                              + (double)(payload->camera->viewportHeight - rimY)
                              * ((projected[2].x - projected[1].x)
                               / (projected[2].y - projected[1].y)));
            if ( projected[0].y >= (double)projected[2].y )
            {
                rimX -= marginY;
                if ( rimX >= 0 )
                {
                    if ( rimX >= payload->camera->viewportWidth )
                        rimX = payload->camera->viewportWidth - 1;
                }
                else
                {
                    rimX = 0;
                }
                xTop -= marginX;
                if ( xTop >= 0 )
                {
                    if ( xTop >= payload->camera->viewportWidth )
                        xTop = payload->camera->viewportWidth - 1;
                }
                else
                {
                    xTop = 0;
                }
                xBottom -= marginX;
                if ( xBottom >= 0 )
                {
                    if ( xBottom >= payload->camera->viewportWidth )
                        xBottom = payload->camera->viewportWidth - 1;
                }
                else
                {
                    xBottom = 0;
                }
                rimX &= 0xFFFC;
                xTop &= 0xFFFC;
                xBottom &= 0xFFFC;
                if ( xTop >= rimX )
                    rect0Left = (int16_t)rimX;
                else
                    rect0Left = (int16_t)xTop;
                rects->left = rect0Left;
                rects->right = (int16_t)(payload->camera->viewportWidth - 1);
                rects->top = 0;
                rects->bottom = (int16_t)rimY;
                if ( xBottom >= rimX )
                    rect1Left = (int16_t)rimX;
                else
                    rect1Left = (int16_t)xBottom;
                rects[1].left = rect1Left;
                rects[1].right = (int16_t)(payload->camera->viewportWidth - 1);
                rects[1].top = (int16_t)(rimY + 1);
                rects[1].bottom = (int16_t)(payload->camera->viewportHeight - 1);
            }
            else
            {
                rimX += marginY;
                if ( rimX >= 0 )
                {
                    if ( rimX >= payload->camera->viewportWidth )
                        rimX = payload->camera->viewportWidth - 1;
                }
                else
                {
                    rimX = 0;
                }
                xTop += marginX;
                if ( xTop >= 0 )
                {
                    if ( xTop >= payload->camera->viewportWidth )
                        xTop = payload->camera->viewportWidth - 1;
                }
                else
                {
                    xTop = 0;
                }
                xBottom += marginX;
                if ( xBottom >= 0 )
                {
                    if ( xBottom >= payload->camera->viewportWidth )
                        xBottom = payload->camera->viewportWidth - 1;
                }
                else
                {
                    xBottom = 0;
                }
                if ( (rimX & 3) != 0 )
                    rimX = (rimX + 4) & 0xFFFC;
                if ( (xTop & 3) != 0 )
                    xTop = (xTop + 4) & 0xFFFC;
                if ( (xBottom & 3) != 0 )
                    xBottom = (xBottom + 4) & 0xFFFC;
                rects->left = 0;
                if ( xTop <= rimX )
                    rect0RightEnd = (int16_t)rimX;
                else
                    rect0RightEnd = (int16_t)xTop;
                rects->right = (int16_t)(rect0RightEnd - 1);
                rects->top = 0;
                rects->bottom = (int16_t)rimY;
                rects[1].left = 0;
                if ( xBottom <= rimX )
                    rect1RightEnd = (int16_t)rimX;
                else
                    rect1RightEnd = (int16_t)xBottom;
                rects[1].right = (int16_t)(rect1RightEnd - 1);
                rects[1].top = (int16_t)(rimY + 1);
                rects[1].bottom = (int16_t)(payload->camera->viewportHeight - 1);
            }
            payload->clipRegionList->count += 2;
        }
        else
        {
            if ( (rimX & 3) != 0 )
                rimX = (rimX + 4) & 0xFFFC;
            yLeft = (int32_t)((double)rimY - (double)rimX
                                           * ((projected[1].y - projected[0].y)
                                            / (projected[1].x - projected[0].x)));
            yRight = (int32_t)((double)rimY
                             + (double)(payload->camera->viewportWidth - rimX)
                             * ((projected[2].y - projected[1].y)
                              / (projected[2].x - projected[1].x)));
            viewTop = payload->camera->centerY - payload->camera->viewportHeight / 2;
            viewBottom = payload->camera->viewportHeight / 2 + payload->camera->centerY;
            if ( projected[0].x >= (double)projected[2].x )
            {
                rimY += marginY;
                if ( rimY >= viewTop )
                {
                    if ( rimY >= viewBottom )
                        rimY = viewBottom - 1;
                }
                else
                {
                    rimY = viewTop;
                }
                yRightHigh = marginY + yRight;
                if ( yRightHigh >= viewTop )
                {
                    if ( yRightHigh >= viewBottom )
                        yRightHigh = viewBottom - 1;
                }
                else
                {
                    yRightHigh = viewTop;
                }
                yLeft += marginY;
                if ( yLeft >= viewTop )
                {
                    if ( yLeft >= viewBottom )
                        yLeft = viewBottom - 1;
                }
                else
                {
                    yLeft = viewTop;
                }
                bandMin = payload->camera->viewportHeight / 10 + viewTop;
                if ( yLeft < bandMin )
                    yLeft = payload->camera->viewportHeight / 10 + viewTop;
                if ( yRightHigh < bandMin )
                    yRightHigh = bandMin;
                rects->left = (int16_t)rimX;
                rects->right = (int16_t)(LOWORD(payload->camera->viewportWidth) - 1);
                rects->top = (int16_t)viewTop;
                if ( yRightHigh <= rimY )
                    rect0Bottom = (int16_t)rimY;
                else
                    rect0Bottom = (int16_t)yRightHigh;
                rects->bottom = rect0Bottom;
                rects[1].left = 0;
                rects[1].right = (int16_t)(rimX - 1);
                rects[1].top = (int16_t)viewTop;
                if ( yLeft <= rimY )
                    rect1Bottom = (int16_t)rimY;
                else
                    rect1Bottom = (int16_t)yLeft;
                rects[1].bottom = rect1Bottom;
            }
            else
            {
                rimY -= marginY;
                if ( rimY >= viewTop )
                {
                    if ( rimY >= viewBottom )
                        rimY = viewBottom - 1;
                }
                else
                {
                    rimY = viewTop;
                }
                yRightLow = yRight - marginY;
                if ( yRightLow >= viewTop )
                {
                    if ( yRightLow >= viewBottom )
                        yRightLow = viewBottom - 1;
                }
                else
                {
                    yRightLow = viewTop;
                }
                yLeft -= marginY;
                if ( yLeft >= viewTop )
                {
                    if ( yLeft >= viewBottom )
                        yLeft = viewBottom - 1;
                }
                else
                {
                    yLeft = viewTop;
                }
                bandMax = viewBottom - payload->camera->viewportHeight / 10;
                if ( yLeft > bandMax )
                    yLeft = viewBottom - payload->camera->viewportHeight / 10;
                if ( yRightLow > bandMax )
                    yRightLow = bandMax;
                rects->left = (int16_t)rimX;
                rects->right = (int16_t)(LOWORD(payload->camera->viewportWidth) - 1);
                if ( yRightLow >= rimY )
                    rect0Top = (int16_t)rimY;
                else
                    rect0Top = (int16_t)yRightLow;
                rects->top = rect0Top;
                rects->bottom = (int16_t)(viewBottom - 1);
                rects[1].left = 0;
                rects[1].right = (int16_t)(rimX - 1);
                if ( yLeft >= rimY )
                    rect1Top = (int16_t)rimY;
                else
                    rect1Top = (int16_t)yLeft;
                rects[1].top = rect1Top;
                rects[1].bottom = (int16_t)(viewBottom - 1);
            }
            payload->clipRegionList->count += 2;
        }
    }
}
