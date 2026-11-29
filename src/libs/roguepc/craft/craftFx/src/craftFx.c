/**
 * @file craftFx.c
 * @brief Per-craft glass glint, vapor and engine-flicker effects.
 *
 * Port of craft_fx.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 * Signatures, control flow, and struct field order mirror the original binary.
 */

#include "internal/craftFx_internal.h"

#include "math/vec.h"

uint16_t __cdecl craftFx_LoadMaterialFromPath_414850(char *path)
{
    int16_t formatWord;
    struct hal_material material;
    unsigned int handleIndex;
    unsigned int size;
    struct craftFx_material *data;

    size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, path);
    data = (struct craftFx_material *)gsys_Malloc_5846F0(size, 0);
    if ( !data )
        gsys_ReportFatalAssert(DATA_NEQ_NULL_5E9634, CRAFT_FX_X_5E9604, 73);
    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0, game_DataResourceId_7051F0, path, 0);
    gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex, 0, size, data);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
    halHelper_FixupTexInfoPointers_46C2D0(&data->texInfo, &data->texInfo);
    material.type = 1;
    material.ambient = 0.2f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;
    formatWord = data->texInfo.texture_format.formatWord;
    HIBYTE(formatWord) |= 3u;                   /* texture_format word |= 0x0300 */
    data->texInfo.texture_format.formatWord = formatWord;
    craftFx_NewMatIdx_70815C = hal_CreateMaterial_5698B0(&material, &data->texInfo, 1);
    gsys_free_584960(data);
    return craftFx_NewMatIdx_70815C;
}

void __cdecl craftFx_TransformGlowVerts_414948(struct hob_meshdef0 *batch, math_matrix4x3 *m,
                                               math_vec3 *cameraOrigin)
{
    int16_t v3;
    int16_t v4;
    int16_t v5;
    int16_t v6;
    math_vec3 *normalOut;
    int primLeft;
    math_vec3 srcVec;
    int vertLeft;
    int vertIdx;
    int16_t *texCoordOut;
    struct hob_vertex *position;
    struct hob_face_header *primBlock;
    uint16_t *normalIdxSeries;
    uint16_t *positionIdxSeries;
    struct hob_vertex *normal;
    math_vec3 *viewDir;

    for ( vertIdx = 0; vertIdx < 16; ++vertIdx )
    {
        craftFx_GlowViewDirCacheIdx_646060[vertIdx] = (uint16_t)-1;
        craftFx_GlowNormalCacheIdx_646040[vertIdx] = (uint16_t)-1;
    }
    primBlock = batch->primDescriptor->faceData;
    normal = batch->normals;
    for ( primLeft = batch->primDescriptor->faceCount; primLeft > 0; --primLeft )
    {
        normalIdxSeries = (uint16_t *)((char *)primBlock + ((primBlock->layoutWord & 0xFC0u) >> 4));
        positionIdxSeries = (uint16_t *)((char *)primBlock + ((primBlock->layoutWord & 0xFC0000u) >> 16));
        texCoordOut = (int16_t *)((uint32_t *)primBlock + (primBlock->layoutWord & 0x3F));
        for ( vertLeft = ((primBlock->flags & 8) != 0) + 2; vertLeft >= 0; --vertLeft )
        {
            v3 = (int16_t)*normalIdxSeries;
            vertIdx = *normalIdxSeries;
            normalOut = &craftFx_GlowNormalCache_645F80[v3 & 0xF];
            ++normalIdxSeries;
            /* miss when the tag of slot (idx & 15) != idx (zero-extended uint16) */
            if ( craftFx_GlowNormalCacheIdx_646040[v3 & 0xF] != vertIdx )
            {
                craftFx_GlowNormalCacheIdx_646040[vertIdx & 0xF] = (uint16_t)vertIdx;
                normal = &batch->normals[vertIdx];
                srcVec.x = (float)normal->x;
                srcVec.y = (float)normal->y;
                srcVec.z = (float)normal->z;
                math_TransformVector_5689D0(m, &srcVec, normalOut);
                math_Vec3Normalize_568A80(normalOut);
            }
            v4 = (int16_t)*positionIdxSeries;
            vertIdx = *positionIdxSeries;
            viewDir = &craftFx_GlowViewDirCache_646080[v4 & 0xF];
            ++positionIdxSeries;
            if ( craftFx_GlowViewDirCacheIdx_646060[v4 & 0xF] != vertIdx )
            {
                craftFx_GlowViewDirCacheIdx_646060[vertIdx & 0xF] = (uint16_t)vertIdx;
                position = &batch->positions[vertIdx];
                srcVec.x = (float)((double)position->x / (double)256.0f);
                srcVec.y = (float)((double)position->y / (double)256.0f);
                srcVec.z = (float)((double)position->z / (double)256.0f);
                math_TransformPoint_568950(m, &srcVec, viewDir);
                viewDir->x = viewDir->x - cameraOrigin->x;
                viewDir->y = viewDir->y - cameraOrigin->y;
                viewDir->z = viewDir->z - cameraOrigin->z;
                math_Vec3Normalize_568A80(viewDir);
            }
            /* one x87 chain: (1.0f - x) * 4.0f * 4096.0f, __ftol truncates, low word stored */
            v5 = (int16_t)(int32_t)(((double)1.0f - (double)viewDir->x) * (double)4.0f * (double)4096.0f);
            *texCoordOut = v5;
            v6 = (int16_t)(int32_t)(((double)1.0f - (double)viewDir->z) * (double)4.0f * (double)4096.0f);
            texCoordOut[1] = v6;
            texCoordOut += 2;
        }
        primBlock = (struct hob_face_header *)((char *)primBlock + ((primBlock->layoutWord & 0x3F000000u) >> 22));
    }
}

void __cdecl craftFx_TransformVaporVerts_414C25(struct hob_meshdef0 *batch, math_matrix4x3 *m,
                                                math_vec3 *cameraOrigin)
{
    double v3;
    int16_t v4;
    int16_t v5;
    math_vec3 unitNormal;
    int primLeft;
    math_vec3 srcVec;
    int vertLeft;
    int cacheSlot;
    float reflScale;
    int16_t *texCoordOut;
    struct hob_vertex *position;
    struct hob_face_header *primBlock;
    uint16_t *normalIdxSeries;
    uint16_t *positionIdxSeries;
    math_vec3 viewDir;
    math_vec3 reflDir;
    struct hob_vertex *normal;

    for ( cacheSlot = 0; cacheSlot < 16; ++cacheSlot )
    {
        craftFx_GlowViewDirCacheIdx_646060[cacheSlot] = (uint16_t)-1;
        craftFx_GlowNormalCacheIdx_646040[cacheSlot] = (uint16_t)-1;
    }
    primBlock = batch->primDescriptor->faceData;
    normal = batch->normals;
    for ( primLeft = batch->primDescriptor->faceCount; primLeft > 0; --primLeft )
    {
        normalIdxSeries = (uint16_t *)((char *)primBlock + ((primBlock->layoutWord & 0xFC0u) >> 4));
        positionIdxSeries = (uint16_t *)((char *)primBlock + ((primBlock->layoutWord & 0xFC0000u) >> 16));
        texCoordOut = (int16_t *)((uint32_t *)primBlock + (primBlock->layoutWord & 0x3F));
        for ( vertLeft = ((primBlock->flags & 8) != 0) + 2; vertLeft >= 0; --vertLeft )
        {
            position = &batch->positions[*positionIdxSeries];
            normal = &batch->normals[*normalIdxSeries];
            srcVec.x = (float)((double)position->x / (double)256.0f);
            srcVec.y = (float)((double)position->y / (double)256.0f);
            srcVec.z = (float)((double)position->z / (double)256.0f);
            math_TransformPoint_568950(m, &srcVec, &viewDir);
            viewDir.x = viewDir.x - cameraOrigin->x;
            viewDir.y = viewDir.y - cameraOrigin->y;
            viewDir.z = viewDir.z - cameraOrigin->z;
            math_Vec3Normalize_568A80(&viewDir);
            srcVec.x = (float)normal->x;
            srcVec.y = (float)normal->y;
            srcVec.z = (float)normal->z;
            math_Vec3NormalizeTo_568AC0(&unitNormal, &srcVec);  /* model-space normal (not transformed by m) */
            v3 = ((double)unitNormal.x * viewDir.x + (double)unitNormal.y * viewDir.y
                  + (double)unitNormal.z * viewDir.z) * (double)2.0f;
            reflScale = (float)v3;              /* fst: float copy for y/z; x uses the unrounded value */
            reflDir.x = (float)((double)viewDir.x - v3 * unitNormal.x);
            reflDir.y = (float)((double)viewDir.y - (double)reflScale * unitNormal.y);
            reflDir.z = (float)((double)viewDir.z - (double)reflScale * unitNormal.z);
            math_Vec3Normalize_568A80(&reflDir);
            v4 = (int16_t)(int32_t)((double)reflDir.x * (double)4096.0f);  /* __ftol truncates, low word stored */
            *texCoordOut = v4;
            v5 = (int16_t)(int32_t)((double)reflDir.z * (double)4096.0f);
            texCoordOut[1] = v5;
            ++positionIdxSeries;
            ++normalIdxSeries;
            texCoordOut += 2;
        }
        primBlock = (struct hob_face_header *)((char *)primBlock + ((primBlock->layoutWord & 0x3F000000u) >> 22));
    }
}

void __cdecl craftFx_JitterVertexZ_414EA1(struct hob_vertex *dstVerts, struct hob_vertex *srcVerts,
                                          uint16_t range)
{
    int16_t z;
    int i;

    for ( i = 0; ; ++i )
    {
        z = srcVerts[i].z;
        if ( z - srcVerts->z >= 16 )
            break;
        dstVerts[i].z = (int16_t)(z - rand() % (int)range);
    }
}

void __cdecl craftFx_InitState_414F04(struct object_instance_hdr *instance, struct craftFx_state *fx,
                                      uint16_t msgObjId)
{
    int t16Sel;
    int wndFlags;
    struct object_mesh_dir_entry *engDirEntry;
    int engFlags;
    int crmBFlags;
    int16_t condTmp_40;
    int16_t condTmp_3C;
    int16_t condTmp_38;
    int16_t condTmp_34;
    int16_t condTmp_30;
    int16_t condTmp_2C;
    int16_t condTmp_28;
    int16_t condTmp_24;
    char engName[16];
    int i;
    struct hob_vertex *engSrcVerts;
    char *modelName;
    char *Str2;

    (void)msgObjId;
    modelName = instance->modelData->name;
    Str2 = AWING_5E9644;
    if ( strcmp(modelName, AWING_5E9644) )
    {
        Str2 = VWING_5E964C;
        if ( strcmp(modelName, VWING_5E964C) )
        {
            Str2 = XWING_5E9654;
            if ( strcmp(modelName, XWING_5E9654) )
            {
                Str2 = YWING_5E965C;
                if ( strcmp(modelName, YWING_5E965C) )
                {
                    Str2 = SNOWSPEEDER_5E9664;
                    if ( strcmp(modelName, SNOWSPEEDER_5E9664) )
                    {
                        Str2 = FALCON_5E9670;
                        if ( strcmp(modelName, FALCON_5E9670) )
                        {
                            Str2 = TIE_INTER_5E9678;
                            if ( strcmp(modelName, TIE_INTER_5E9678) )
                            {
                                Str2 = KOELSCH_5E9684;
                                if ( strcmp(modelName, KOELSCH_5E9684) )
                                {
                                    Str2 = T16_5E968C;
                                    /* strcmp(modelName, "t16") ? -1 : 7 (neg/sbb/and 0xF8/add 7) */
                                    t16Sel = -(strcmp(modelName, T16_5E968C) != 0);
                                    LOBYTE(t16Sel) = (uint8_t)(t16Sel & 0xF8);
                                    condTmp_40 = (int16_t)(t16Sel + 7);
                                }
                                else
                                {
                                    condTmp_40 = 8;
                                }
                                condTmp_3C = condTmp_40;
                            }
                            else
                            {
                                condTmp_3C = 6;
                            }
                            condTmp_38 = condTmp_3C;
                        }
                        else
                        {
                            condTmp_38 = 5;
                        }
                        condTmp_34 = condTmp_38;
                    }
                    else
                    {
                        condTmp_34 = 4;
                    }
                    condTmp_30 = condTmp_34;
                }
                else
                {
                    condTmp_30 = 3;
                }
                condTmp_2C = condTmp_30;
            }
            else
            {
                condTmp_2C = 2;
            }
            condTmp_28 = condTmp_2C;
        }
        else
        {
            condTmp_28 = 1;
        }
        condTmp_24 = condTmp_28;
    }
    else
    {
        condTmp_24 = 0;
    }
    (void)Str2;
    fx->craftType = condTmp_24;
    if ( fx->craftType >= 0 )                   /* signed: unknown model (-1) leaves every other field unwritten */
    {
        fx->instance = (struct object_simple_instance *)instance;
        fx->wndMesh = object_LookupMeshByName_471CFC(instance, WND_A_5E9690);
        if ( fx->wndMesh )
        {
            wndFlags = (int)fx->wndMesh->meshPtr->flags;
            LOBYTE(wndFlags) = (uint8_t)(wndFlags & 0xF7);  /* meshPtr->flags &= ~0x8 */
            fx->wndMesh->meshPtr->flags = (uint32_t)wndFlags;
            /* matchMatIdx 0xFFFF = every face */
            object_RemapFaceMaterials_471DCC(fx->wndMesh->meshPtr, 0xFFFFu, craftFx_NewMatIdx_70815C);
        }
        fx->crmAMesh = 0;
        fx->crmBMesh = 0;
        for ( i = 0; i < 2; ++i )
        {
            fx->eng_vert[i] = (struct hob_vertex *)gsys_Malloc_5846F0(0x80u, 0);
            if ( !fx->eng_vert[i] )
                gsys_ReportFatalAssert(VAR_ENG_VERT_I_NEQ_NULL_5E96C8, CRAFT_FX_X_5E9698, 274);
            sprintf(engName, ENG_C_5E96E4, i + 'a');
            engDirEntry = object_LookupMeshByName_471CFC(instance, engName);
            fx->eng[i] = engDirEntry;
            if ( fx->eng[i] )
            {
                engFlags = (int)fx->eng[i]->meshPtr->flags;
                LOBYTE(engFlags) = (uint8_t)(engFlags & 0xF7);
                fx->eng[i]->meshPtr->flags = (uint32_t)engFlags;
                engSrcVerts = fx->eng[i]->meshPtr->positions;
                memcpy(fx->eng_vert[i], engSrcVerts, 0x80u);  /* 16 vertices of eng_%c */
            }
            fx->eng_24[i] = 0;
        }
        switch ( fx->craftType )
        {
            case 0:
                fx->glowRampStart = 3.0f;
                fx->glowRampEnd = 5.625f;
                break;
            case 1:
                fx->glowRampStart = 3.0f;
                fx->glowRampEnd = 4.5f;
                break;
            case 2:
                fx->glowRampStart = 1.875f;
                fx->glowRampEnd = 3.75f;
                break;
            case 3:
                fx->glowRampStart = 2.25f;
                fx->glowRampEnd = 3.375f;
                break;
            case 4:
                fx->glowRampStart = 2.625f;
                fx->glowRampEnd = 3.5625f;
                break;
            case 5:
                fx->glowRampStart = 2.25f;
                fx->glowRampEnd = 5.625f;
                break;
            case 6:
                fx->glowRampStart = 2.625f;
                fx->glowRampEnd = 4.5f;
                break;
            case 7:
                fx->glowRampStart = 2.25f;
                fx->glowRampEnd = 6.0f;
                break;
            case 8:
                fx->crmAMesh = object_LookupMeshByName_471CFC(instance, CRM_A_5E96EC);
                if ( fx->crmAMesh )
                    fx->crmAMesh->meshPtr->flags &= ~8u;
                fx->crmBMesh = object_LookupMeshByName_471CFC(instance, CRM_B_5E96F4);
                if ( fx->crmBMesh )
                {
                    crmBFlags = (int)fx->crmBMesh->meshPtr->flags;
                    LOBYTE(crmBFlags) = (uint8_t)(crmBFlags & 0xF7);
                    fx->crmBMesh->meshPtr->flags = (uint32_t)crmBFlags;
                }
                fx->glowRampStart = 2.25f;
                fx->glowRampEnd = 6.0f;
                break;
            default:
                return;
        }
    }
}

void __cdecl craftFx_FreeBuffers_4153AE(struct craftFx_state *fx)
{
    int i;

    for ( i = 0; i < 2; ++i )
        gsys_free_584960(fx->eng_vert[i]);
}

void __cdecl craftFx_TickGlowAndVapor_4153E0(struct craftFx_state *fx, math_vec3 *cameraOrigin, float speed)
{
    double rampRaw;
    math_vec3 vaporEye;
    struct craftFx_state *fxLocal;
    float rampFactor;
    uint16_t range;

    fxLocal = fx;
    rampRaw = ((double)speed + 0.5 - (double)fx->glowRampStart)
            / ((double)fx->glowRampEnd - (double)fx->glowRampStart);
    rampFactor = (float)rampRaw;
    if ( !(rampRaw >= 0.0) )                    /* fcomp 0.0f + test ah,1: < 0 or NaN */
        rampFactor = 0.0f;
    range = (uint16_t)(int32_t)((double)1024.0f * (double)rampFactor + (double)1.0f);
    if ( fxLocal->wndMesh )
        craftFx_TransformGlowVerts_414948(fxLocal->wndMesh->meshPtr, &fxLocal->instance->part0.matrix,
                                          cameraOrigin);
    if ( fxLocal->crmAMesh )
    {
        if ( l3d_PrecacheModeFlag_7041E0 )
        {
            /* eye pulled to 70% of the way from craft to camera; d stored as float, then one x87 chain */
            vaporEye.x = cameraOrigin->x - fxLocal->instance->part0.matrix.m[9];
            vaporEye.y = cameraOrigin->y - fxLocal->instance->part0.matrix.m[10];
            vaporEye.z = cameraOrigin->z - fxLocal->instance->part0.matrix.m[11];
            vaporEye.x = (float)((double)vaporEye.x * (double)0.7f + (double)fxLocal->instance->part0.matrix.m[9]);
            vaporEye.y = (float)((double)vaporEye.y * (double)0.7f + (double)fxLocal->instance->part0.matrix.m[10]);
            vaporEye.z = (float)((double)vaporEye.z * (double)0.7f + (double)fxLocal->instance->part0.matrix.m[11]);
        }
        else
        {
            memcpy(&vaporEye, cameraOrigin, sizeof(vaporEye));  /* integer-mov copy */
        }
        craftFx_TransformVaporVerts_414C25(fxLocal->crmAMesh->meshPtr, &fxLocal->instance->part0.matrix,
                                           &vaporEye);
        if ( fxLocal->crmBMesh )
            craftFx_TransformVaporVerts_414C25(fxLocal->crmBMesh->meshPtr, &fxLocal->instance->part0.matrix,
                                               &vaporEye);
    }
    if ( (render_FrameCounter_704FE4 & 1) != 0 )
    {
        if ( fxLocal->eng[0] )
            craftFx_JitterVertexZ_414EA1(fxLocal->eng[0]->meshPtr->positions, fxLocal->eng_vert[0], range);
    }
    else if ( fxLocal->eng[1] )
    {
        craftFx_JitterVertexZ_414EA1(fxLocal->eng[1]->meshPtr->positions, fxLocal->eng_vert[1], range);
    }
}

struct craftFx_state *__cdecl craftFx_AllocState_4155AD(struct object_simple_instance *instance)
{
    struct craftFx_state *fxState;

    fxState = (struct craftFx_state *)gsys_Malloc_5846F0(0x34u, 0);
    if ( fxState )
        craftFx_InitState_414F04(&instance->header, fxState, 0xFFFFu);
    return fxState;
}

int __cdecl craftFx_GlowEmitterHandler_4155DF(struct message_object *obj, uint16_t eventType, void *data)
{
    math_pose *position;
    float speed;
    math_vec3 cameraOrigin;
    struct craftFx_state *fxState;
    struct object_instance_hdr *instance;

    fxState = (struct craftFx_state *)obj->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            fxState->msgObjId = *(const uint16_t *)data;
            instance = (struct object_instance_hdr *)message_GetById_46E422(fxState->msgObjId)->target;
            if ( !instance )
            {
                message_DestroyObject_46E051(obj->Id);
                return 1;
            }
            craftFx_InitState_414F04(instance, fxState, fxState->msgObjId);
            instance->lodDepths = craftFx_LodDepths_5E95D0.lodMinDepth;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[26], obj);
            break;
        case MSG_EVENT_DESTROY:
            craftFx_FreeBuffers_4153AE(fxState);
            break;
        case MSG_EVENT_RENDER:
            instance = (struct object_instance_hdr *)message_GetById_46E422(fxState->msgObjId)->target;
            if ( instance )
            {
                position = message_GetPositionById_46E438(fxState->msgObjId);
                /* sum of products on the x87 stack, passed to sqrt as double */
                speed = (float)sqrt((double)position->velocity.x * position->velocity.x
                                  + (double)position->velocity.y * position->velocity.y
                                  + (double)position->velocity.z * position->velocity.z);
                /* integer-mov copy of the camera matrix translation (+0x4C..+0x54) */
                memcpy(&cameraOrigin, &viewport_States_705000[0].activeCamera->matrix.m[9], sizeof(cameraOrigin));
                craftFx_TickGlowAndVapor_4153E0(fxState, &cameraOrigin, speed);
            }
            break;
    }
    return 1;
}
