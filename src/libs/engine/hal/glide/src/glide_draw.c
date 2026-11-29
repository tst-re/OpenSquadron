/**
 * @file glide_draw.c
 * @brief Glide command interpreter + vertex transform / frustum clip /
 *        rasteriser front-end + fog state.
 *
 * Faithful port of the rendering half of Glide.c
 * (D:\Scoundrel\Code\RoguePC\src\Hal\). glide_DispatchCommands walks a HAL
 * command buffer and issues Glide 2.x calls; the transform stage projects
 * vertices into the per-frame scratch buffers; the clip stage performs
 * Sutherland-Hodgman clipping against the 6 frustum planes; the draw entry
 * points lower HAL triangle / quad / billboard / height-map commands into
 * grDrawTriangle / grDrawPolygon submissions.
 */

#include "internal/glide_internal.h"

void glide_SwapBuffers_573D50(void)
{
    glide_api_6D1330.grBufferSwap((glide_RenderFlags_72E074 & 8) != 0);
    glide_RenderFlags_72E074 &= ~0x80000000;
}

/** @brief Normalise a world distance into Glide depth [near,far] space. */
double __stdcall glide_NormalizeFogDist_573D70(float a1)
{
    return (a1 - *(float *)&glide_NearClip_72E088)
         / (*(float *)&glide_FarClip_72E08C - *(float *)&glide_NearClip_72E088);
}

char glide_DispatchCommands_573D90(uint8_t *data, float wBias)
{
    struct hal_command_block *v3;
    uint8_t v4;
    int v5;
    int v6;
    int16_t v7;
    int16_t v8;
    double v10;
    int v11;
    struct hal_material *v14;
    void *v15;
    float v16;
    struct glide_texture *v18;
    char v19;
    GrTexInfo *p_mipTexInfo;
    float v23;
    char v24;
    char v25;
    uint8_t v26;
    void *v28[17];

    glide_RenderFlags_72E074 |= 0x80000000;
    v23 = wBias;
    hal_SnapshotDispatchTSC_569F10();
    v3 = hal_CmdPtrToBlock_569F00((char *)data);
    v26 = 0;
    while ( 1 )
    {
        while ( *data == 255 )
        {
            v3 = v3->next;
            data = (uint8_t *)v3->data;
        }
        switch ( *data )
        {
            case 0u:
                v4 = v26;
                if ( v26 )
                {
                    --v26;
                    v5 = 2 * (uint8_t)(v4 - 1);
                    v3 = (struct hal_command_block *)v28[v5 + 1];
                    data = (uint8_t *)v28[v5];
                    continue;
                }
                hal_UpdateDispatchTime_569F20();
                return 1;
            case 1u:
                goto LABEL_7;
            case 2u:
                v6 = 2 * v26;
                v28[v6 + 1] = v3;
                v28[v6] = data + 8;
                ++v26;
LABEL_7:
                data = *(uint8_t **)(data + 4);
                v3 = hal_CmdPtrToBlock_569F00((char *)data);
                continue;
            case 3u:
                glide_api_6D1330.grColorMask(data[1], 1);
                glide_api_6D1330.grDepthMask(data[2]);
                glide_api_6D1330.grBufferClear(*(unsigned int *)(data + 4), 0, 0xFFFFu);
                glide_api_6D1330.grColorMask(1, 0);
                glide_api_6D1330.grDepthMask(1);
                data += 8;
                continue;
            case 4u:
                v7 = *(int16_t *)(data + 4);
                if ( v7 < 0 )
                    goto LABEL_15;
                v8 = *(int16_t *)(data + 6);
                if ( v8 < 0 || *(uint16_t *)(data + 8) >= hal_DisplayState_7907E0.width )
                    goto LABEL_15;
                if ( *(uint16_t *)(data + 10) < hal_DisplayState_7907E0.totalHeight
                  && (uint16_t)v7 <= *(uint16_t *)(data + 8)
                  && (uint16_t)v8 <= *(uint16_t *)(data + 10) )
                {
                    /* accept as-is */
                }
                else
                {
LABEL_15:
                    *(int16_t *)(data + 6) = 0;
                    *(int16_t *)(data + 4) = 0;
                    *(int16_t *)(data + 8) = hal_DisplayState_7907E0.width - 1;
                    *(int16_t *)(data + 10) = hal_DisplayState_7907E0.totalHeight - 1;
                }
                glide_api_6D1330.grClipWindow(
                    *(uint16_t *)(data + 4),
                    *(uint16_t *)(data + 6),
                    *(uint16_t *)(data + 8) + 1,
                    *(uint16_t *)(data + 10) + 1);
                glide_NearClip_72E088 = *(int *)(data + 12);
                glide_FarClip_72E08C = *(int *)(data + 16);
                glide_ClipScale_72E090 = (float)(*(float *)&glide_NearClip_72E088 * 52428.0 / *(float *)&glide_FarClip_72E08C);
                glide_ClipScaleInv_72E094 = (float)(1.0 / glide_ClipScale_72E090);
                glide_SetFogState_576680();
                data += 20;
                continue;
            case 5u:
                math_MultiplyMatrix4x4by4x3_568390(glide_CurrentVPMatrix_6D0650, *(math_matrix4x3 **)(data + 4), &glide_WorldViewProjMatrix_6D0660);
                data += 8;
                continue;
            case 6u:
                glide_CurrentVPMatrix_6D0650 = *(math_matrix4x4 **)(data + 4);
                data += 8;
                continue;
            case 7u:
                if ( (data[2] & 2) != 0 )
                {
                    v10 = *(float *)(data + 16) / (*(float *)(data + 12) * 52428.0);
                    if ( *(float *)(data + 4) >= 0.0 )
                        v10 = v10 * *(float *)(data + 8);
                    glide_WBias_72E084 = (float)v10;
                    glide_RenderFlags_72E074 |= 1u;
                    glide_api_6D1330.grHints(0, 0xAu);
                }
                else
                {
                    glide_RenderFlags_72E074 &= ~1u;
                    glide_api_6D1330.grHints(0, 0);
                }
                v11 = (data[2] & 1) == 0;
                glide_api_6D1330.grTexFilterMode(0, v11, v11);
                if ( glide_TextureFlags_72DFC0[0] > 1u )
                    glide_api_6D1330.grTexFilterMode(1, v11, v11);
                if ( (data[2] & 4) != 0 )
                {
                    glide_api_6D1330.grFogMode(1);
                    glide_RenderFlags_72E074 |= 0x10;
                }
                else
                {
                    glide_api_6D1330.grFogMode(0);
                    glide_RenderFlags_72E074 &= ~0x10;
                }
                switch ( data[1] )
                {
                    case 0u:
                        glide_api_6D1330.grDitherMode(0);
                        break;
                    case 1u:
                        glide_api_6D1330.grDitherMode(1);
                        break;
                    case 2u:
                    case 3u:
                        glide_api_6D1330.grDitherMode(2);
                        break;
                    default:
                        break;
                }
                data += 20;
                continue;
            case 8u:
                if ( data[1] )
                    glide_RenderFlags_72E074 |= 2;
                else
                    glide_RenderFlags_72E074 &= ~2;
                data += 4;
                continue;
            case 9u:
                if ( data[2] )
                    glide_api_6D1330.grDepthBufferFunction(3);
                else
                    glide_api_6D1330.grDepthBufferFunction(7);
                if ( data[1] )
                    glide_api_6D1330.grDepthMask(1);
                else
                    glide_api_6D1330.grDepthMask(0);
                data += 4;
                continue;
            case 0xAu:
                if ( (glide_RenderFlags_72E074 & 2) != 0 )
                {
                    glide_api_6D1330.grColorCombine(1, 0, 0, 2, 0);
                    if ( (glide_RenderFlags_72E074 & 0x10) == 0 )
                    {
                        glide_api_6D1330.grAlphaCombine(1, 0, 0, 2, 0);
                        goto LABEL_57;
                    }
                }
                else
                {
                    glide_api_6D1330.grColorCombine(1, 0, 1, 2, 0);
                }
                glide_api_6D1330.grAlphaCombine(1, 0, 1, 2, 0);
LABEL_57:
                glide_api_6D1330.grAlphaTestFunction(7);
                v14 = &hal_Materials_79AE80[*(uint16_t *)(data + 2)];
                goto LABEL_58;
            case 0xBu:
                glide_TransformVertices_574850(*(float **)(data + 4), *(int *)(data + 12), data[1]);
                if ( glide_LightingEnabled_72E0E0 )
                {
                    v15 = *(void **)(data + 16);
                    if ( v15 )
                        hal_SetLightGeometry_581E50(
                            *(void **)(data + 4),
                            *(int *)(data + 12),
                            data[1],
                            *(void **)(data + 8),
                            v15,
                            data[2]);
                }
                data += 20;
                continue;
            case 0xCu:
                v16 = *(float *)(data + 4);
                data += 20;
                glide_BillboardX_72E0B0 = *(int *)&v16;
                glide_BillboardY_72E0B4 = *((int *)data - 3);
                glide_BillboardHalfW_72E0C0 = (float)(*((float *)data - 2) * 0.5);
                glide_BillboardHalfH_72E0C4 = (float)(*((float *)data - 1) * 0.5);
                glide_BillboardSnapX_72E0B8 = (float)(v16 + 786432.0);
                glide_BillboardSnapY_72E0BC = (float)(*(float *)&glide_BillboardY_72E0B4 + 786432.0);
                continue;
            case 0xDu:
                if ( data[1] )
                {
                    glide_api_6D1330.grCullMode(2);
                    glide_RenderFlags_72E074 |= 4;
                }
                else
                {
                    glide_api_6D1330.grCullMode(0);
                    glide_RenderFlags_72E074 &= ~4;
                }
                data += 4;
                continue;
            case 0xEu:
                if ( data[1] )
                {
                    if ( data[1] == 1 )
                    {
                        glide_api_6D1330.grAlphaBlendFunction(1, 5, 4, 0);
                        data += 4;
                        continue;
                    }
                    if ( data[1] == 2 )
                    {
                        glide_api_6D1330.grAlphaBlendFunction(4, 4, 4, 0);
                        data += 4;
                        continue;
                    }
                }
                else
                {
                    glide_api_6D1330.grAlphaBlendFunction(4, 0, 4, 0);
                }
                data += 4;
                continue;
            case 0xFu:
                glide_CurrentTexture_72E0D4 = glide_Textures_732500[hal_Materials_79AE80[*(uint16_t *)(data + 2)].index];
                if ( !glide_UploadTexture_56FD90(glide_CurrentTexture_72E0D4) )
                    goto LABEL_60;
                v18 = glide_CurrentTexture_72E0D4;
                if ( glide_CurrentTexture_72E0D4->tmuHandle )
                {
                    glide_TexFlags_72E0D8 = (glide_TexFlags_72E0D8 & ~0xFF);
                    v19 = 1;
                }
                else
                {
                    glide_TexFlags_72E0D8 = (glide_TexFlags_72E0D8 & ~0xFF) | 1;
                    v19 = 0;
                }
                if ( glide_CurrentTexture_72E0D4->tmuHandleMip )
                    v19 |= 2u;
                v24 = v19 & 1;
                if ( (v19 & 1) != 0 )
                {
                    glide_api_6D1330.grTexSource(
                        0,
                        glide_CurrentTexture_72E0D4->tmuHandle->tmuAddress,
                        3u,
                        &glide_CurrentTexture_72E0D4->baseTexInfo);
                    v18 = glide_CurrentTexture_72E0D4;
                }
                v25 = v19 & 2;
                if ( (v19 & 2) != 0 )
                {
                    p_mipTexInfo = &v18->mipTexInfo;
                    if ( !v18->multiTMU )
                        p_mipTexInfo = &v18->baseTexInfo;
                    glide_api_6D1330.grTexSource(1, v18->tmuHandleMip->tmuAddress, 3u, p_mipTexInfo);
                    v18 = glide_CurrentTexture_72E0D4;
                }
                if ( v24 )
                {
                    glide_api_6D1330.grTexClampMode(
                        0,
                        ((uint16_t)~v18->format >> 9) & 1,
                        ((uint16_t)~v18->format >> 8) & 1);
                    v18 = glide_CurrentTexture_72E0D4;
                }
                if ( v25 )
                {
                    glide_api_6D1330.grTexClampMode(
                        1,
                        ((uint16_t)~v18->format >> 9) & 1,
                        ((uint16_t)~v18->format >> 8) & 1);
                    v18 = glide_CurrentTexture_72E0D4;
                }
                if ( v19 == 3 )
                {
                    if ( !v18->multiTMU )
                        goto LABEL_101;
                    glide_api_6D1330.grTexCombine(0, 8, 8, 8, 8, 0, 0);
                }
                else
                {
                    if ( v24 )
                    {
                        glide_api_6D1330.grTexCombine(0, 1, 0, 1, 0, 0, 0);
                        goto LABEL_100;
                    }
                    glide_api_6D1330.grTexCombine(0, 3, 8, 3, 8, 0, 0);
                }
                glide_api_6D1330.grTexCombine(1, 1, 0, 1, 0, 0, 0);
LABEL_100:
                v18 = glide_CurrentTexture_72E0D4;
LABEL_101:
                if ( (v18->format & 0x4000) != 0 )
                    glide_api_6D1330.grAlphaTestFunction(4);
                else
                    glide_api_6D1330.grAlphaTestFunction(7);
                if ( v24 )
                    glide_api_6D1330.grTexMipMapMode(0, glide_CurrentTexture_72E0D4->hasMipmaps != 1, 0);
                if ( v25 )
                    glide_api_6D1330.grTexMipMapMode(1, glide_CurrentTexture_72E0D4->hasMipmaps != 1, 0);
                v14 = &hal_Materials_79AE80[*(uint16_t *)(data + 2)];
LABEL_58:
                glide_CurrentMaterial_72E0DC = (int)(intptr_t)v14;
                if ( glide_LightingEnabled_72E0E0 )
                    hal_SetLightMaterial_581EC0(v14);
                goto LABEL_60;
            case 0x10u:
                if ( !data[1] )
                {
                    glide_api_6D1330.grColorCombine(3, 8, 1, 1, 0);
                    if ( !data[2] )
                    {
LABEL_120:
                        if ( (glide_CurrentTexture_72E0D4->format & 0x4000) == 0 )
                            goto LABEL_60;
                        goto LABEL_122;
                    }
LABEL_122:
                    glide_api_6D1330.grAlphaCombine(3, 8, 1, 1, 0);
                    data += 4;
                    continue;
                }
                if ( data[1] != 1 )
                    goto LABEL_60;
                if ( (glide_RenderFlags_72E074 & 2) == 0 )
                {
                    glide_api_6D1330.grColorCombine(3, 1, 1, 1, 0);
                    if ( data[2] )
                    {
                        if ( (glide_CurrentTexture_72E0D4->format & 0xAC00u) != 0 )
                        {
LABEL_115:
                            glide_api_6D1330.grAlphaCombine(3, 1, 1, 1, 0);
                            data += 4;
                            continue;
                        }
                        glide_api_6D1330.grAlphaCombine(1, 0, 1, 2, 0);
                        data += 4;
                        continue;
                    }
                    if ( (glide_CurrentTexture_72E0D4->format & 0x4000) == 0 )
                        goto LABEL_60;
                    goto LABEL_122;
                }
                glide_api_6D1330.grColorCombine(3, 1, 0, 1, 0);
                if ( !data[2] )
                    goto LABEL_120;
                if ( (glide_CurrentTexture_72E0D4->format & 0xAC00u) != 0 )
                {
                    if ( (glide_RenderFlags_72E074 & 0x10) != 0 )
                        goto LABEL_115;
                    glide_api_6D1330.grAlphaCombine(3, 1, 0, 1, 0);
                    data += 4;
                }
                else
                {
                    if ( (glide_RenderFlags_72E074 & 0x10) != 0 )
                    {
                        glide_api_6D1330.grAlphaCombine(1, 0, 1, 2, 0);
                        data += 4;
                        continue;
                    }
                    glide_api_6D1330.grAlphaCombine(1, 0, 0, 2, 0);
                    data += 4;
                }
                continue;
            case 0x11u:
                glide_api_6D1330.grDepthBufferMode(2);
                glide_api_6D1330.grAlphaTestReferenceValue(128);
                glide_api_6D1330.grColorMask(1, 0);
                data += 4;
                hal_ResetLightPool_581ED0();
                glide_LightingEnabled_72E0E0 = 0;
                if ( glide_BackHeight_72E078 )
                {
                    glide_api_6D1330.grDepthMask(0);
                    glide_api_6D1330.grClipWindow(0, 0, hal_DisplayState_7907E0.width, glide_BackHeight_72E078);
                    glide_api_6D1330.grBufferClear(0, 0, 0xFFFFu);
                }
                if ( glide_ExtraHeight_72E07A )
                {
                    glide_api_6D1330.grDepthMask(0);
                    glide_api_6D1330.grClipWindow(
                        0,
                        hal_DisplayState_7907E0.totalHeight - glide_ExtraHeight_72E07A - 1,
                        hal_DisplayState_7907E0.width,
                        hal_DisplayState_7907E0.totalHeight);
                    glide_api_6D1330.grBufferClear(0, 0, 0xFFFFu);
                }
                glide_api_6D1330.grDepthMask(1);
                continue;
            case 0x20u:
                glide_DrawTriangle_574EB0((struct hal_cmd_tri *)data);
                data += 32;
                continue;
            case 0x21u:
                glide_DrawTriangleUV_5758F0((struct hal_cmd_tri_uv *)data);
                data += 56;
                continue;
            case 0x22u:
                glide_DrawTriangle_574EB0((struct hal_cmd_tri *)data);
                data += 20;
                continue;
            case 0x23u:
                glide_DrawTriangleUVNoColor_5759C0((struct hal_cmd_tri_uv_nocolor *)data);
                data += 44;
                continue;
            case 0x30u:
                glide_DrawQuad_575AC0((struct hal_cmd_quad_ext *)data);
                data += 40;
                continue;
            case 0x31u:
                glide_DrawQuadUV_575E20((struct hal_cmd_quad_uv *)data);
                data += 72;
                continue;
            case 0x32u:
                glide_DrawQuadSimple_575DE0((struct hal_cmd_quad *)data);
                data += 20;
                continue;
            case 0x33u:
                glide_DrawQuadUVNoColor_575F00((struct hal_cmd_quad_uv_nocolor *)data);
                data += 52;
                continue;
            case 0x40u:
                glide_DrawBillboard_574BD0(
                    (struct hal_vertex_color *)(data + 36),
                    *(float *)(data + 4),
                    *(float *)(data + 8),
                    *(float *)(data + 12),
                    *(float *)(data + 16),
                    *(float *)(data + 20),
                    *(float *)(data + 24),
                    *(float *)(data + 28),
                    *(float *)(data + 32),
                    v23);
                data += 40;
                continue;
            case 0x41u:
                glide_DrawHeightmapMesh_575F90((struct hal_cmd_heightmap_data *)(data + 4), data[1]);
                data += 52;
                continue;
            case 0x50u:
                hal_AddLight_581F60(data + 4, data[1]);
                data += 92;
                continue;
            case 0x51u:
                hal_ClearSecondaryLights_581F10();
                data += 4;
                continue;
            case 0x52u:
                glide_LightingEnabled_72E0E0 = data[1];
                if ( !glide_LightingEnabled_72E0E0 )
                    goto LABEL_60;
                hal_TransformAllLights_581FB0();
                data += 4;
                continue;
            case 0x53u:
                hal_SetLightMatrix_581E90(*(const math_matrix4x3 **)(data + 4));
                data += 8;
                continue;
            default:
                continue;
LABEL_60:
                data += 4;
                continue;
        }
    }
}

/** @brief Apply the world-view-projection matrix to a vertex array + project.
 *  Original: Glide.c */
void __cdecl glide_TransformVertices_574850(float *a1, int a2, char a3)
{
    float *v3;
    float *v4;
    struct glide_screen_vertex *v5;
    int v6;
    double v7;
    double v8;
    double v9;
    int16_t *v10;
    float *v11;
    struct glide_screen_vertex *v12;
    int v13;
    double v14;
    double v15;
    double v16;
    double v17;
    double v18;
    double v19;

    if ( a3 )
    {
        v3 = a1;
        v4 = (float *)glide_ClipVertexBuf_72E0CC;
        v5 = glide_ScreenVertexBuf_72E0D0;
        v6 = a2;
        do
        {
            v7 = v3[2];
            v8 = v3[1];
            v9 = *v3;
            v3 += 3;
            v4[0] = (float)(glide_WorldViewProjMatrix_6D0660.m[0] * v9
                  + glide_WorldViewProjMatrix_6D0660.m[1] * v8
                  + glide_WorldViewProjMatrix_6D0660.m[2] * v7
                  + glide_WorldViewProjMatrix_6D0660.m[3]);
            v4[1] = (float)(glide_WorldViewProjMatrix_6D0660.m[4] * v9
                  + glide_WorldViewProjMatrix_6D0660.m[5] * v8
                  + glide_WorldViewProjMatrix_6D0660.m[6] * v7
                  + glide_WorldViewProjMatrix_6D0660.m[7]);
            v4[2] = (float)(glide_WorldViewProjMatrix_6D0660.m[8] * v9
                  + glide_WorldViewProjMatrix_6D0660.m[9] * v8
                  + glide_WorldViewProjMatrix_6D0660.m[10] * v7
                  + glide_WorldViewProjMatrix_6D0660.m[11]);
            v4[3] = (float)(v9 * glide_WorldViewProjMatrix_6D0660.m[12]
                  + glide_WorldViewProjMatrix_6D0660.m[15]
                  + v7 * glide_WorldViewProjMatrix_6D0660.m[14]
                  + v8 * glide_WorldViewProjMatrix_6D0660.m[13]);
            glide_ProjectVertex_574A70((int)v5, (int)v4);
            v4 += 10;
            ++v5;
            --v6;
        }
        while ( v6 != 0 );
        glide_VertexCount_72E0AC = a2;
    }
    else
    {
        v10 = (int16_t *)a1;
        v11 = (float *)glide_ClipVertexBuf_72E0CC;
        v12 = glide_ScreenVertexBuf_72E0D0;
        v13 = a2;
        do
        {
            v14 = (double)*v10;
            v15 = (double)v10[1];
            v16 = (double)v10[2];
            v10 += 4;
            v17 = v16 * glide_Int16Scale_63B3AC;
            v18 = v14 * glide_Int16Scale_63B3AC;
            v19 = v15 * glide_Int16Scale_63B3AC;
            v11[0] = (float)(glide_WorldViewProjMatrix_6D0660.m[0] * v18
                   + glide_WorldViewProjMatrix_6D0660.m[1] * v19
                   + glide_WorldViewProjMatrix_6D0660.m[2] * v17
                   + glide_WorldViewProjMatrix_6D0660.m[3]);
            v11[1] = (float)(glide_WorldViewProjMatrix_6D0660.m[4] * v18
                   + glide_WorldViewProjMatrix_6D0660.m[5] * v19
                   + glide_WorldViewProjMatrix_6D0660.m[6] * v17
                   + glide_WorldViewProjMatrix_6D0660.m[7]);
            v11[2] = (float)(glide_WorldViewProjMatrix_6D0660.m[8] * v18
                   + glide_WorldViewProjMatrix_6D0660.m[9] * v19
                   + glide_WorldViewProjMatrix_6D0660.m[10] * v17
                   + glide_WorldViewProjMatrix_6D0660.m[11]);
            v11[3] = (float)(v18 * glide_WorldViewProjMatrix_6D0660.m[12]
                   + glide_WorldViewProjMatrix_6D0660.m[15]
                   + v17 * glide_WorldViewProjMatrix_6D0660.m[14]
                   + v19 * glide_WorldViewProjMatrix_6D0660.m[13]);
            glide_ProjectVertex_574A70((int)v12, (int)v11);
            v11 += 10;
            ++v12;
            --v13;
        }
        while ( v13 != 0 );
        glide_VertexCount_72E0AC = a2;
    }
}

/** @brief Classify a clip-space vertex against the frustum + perspective-project.
 *  Original: Glide.c */
void __cdecl glide_ProjectVertex_574A70(int outVertex, int srcVertex)
{
    int v2;
    int v3;
    char v4;
    int v5;
    double v6;
    double v7;
    double v8;
    double v9;
    double v10;
    double v11;
    int v12;
    int v13;

    v2 = *(int *)(srcVertex + 8);
    v3 = *(int *)(srcVertex + 12);
    if ( v2 > glide_ClipWConst_63B3A0 )
    {
        v4 = 1;
    }
    else
    {
        if ( v2 < 0 )
        {
            v4 = 32;
            goto LABEL_10;
        }
        v4 = 0;
    }
    if ( *(int *)srcVertex > v3 )
    {
        v4 |= 2u;
    }
    else if ( (int)(*(int *)srcVertex ^ 0x80000000) > v3 )
    {
        v4 |= 4u;
    }
    v5 = *(int *)(srcVertex + 4);
    if ( v5 > v3 )
    {
        v4 |= 8u;
    }
    else if ( (int)(v5 ^ 0x80000000) > v3 )
    {
        v4 |= 0x10u;
    }
LABEL_10:
    *(uint8_t *)(srcVertex + 36) = v4;
    if ( !v4 )
    {
        v6 = *(float *)&glide_ClipWConst_63B3A0 / *(float *)(srcVertex + 12);
        v7 = glide_ClipScaleInv_72E094 * v6;
        v8 = v6 * *(float *)(srcVertex + 4);
        v9 = v6 * *(float *)srcVertex;
        *(float *)(srcVertex + 24) = (float)v9;
        v10 = v9 * glide_BillboardHalfW_72E0C0;
        *(float *)(srcVertex + 28) = (float)v8;
        v11 = v8 * glide_BillboardHalfH_72E0C4 + glide_BillboardSnapY_72E0BC - glide_SnapMagic_63B3A8;
        v12 = (glide_RenderFlags_72E074 & 1) == 0;
        *(float *)outVertex = (float)(v10 + glide_BillboardSnapX_72E0B8 - glide_SnapMagic_63B3A8);
        *(float *)(outVertex + 4) = (float)v11;
        if ( v12 )
            *(float *)(outVertex + 32) = (float)v7;
        else
            *(float *)(outVertex + 32) = glide_WBias_72E084;
        *(float *)(srcVertex + 32) = (float)v7;
        if ( (glide_RenderFlags_72E074 & 0x10) != 0 )
        {
            v13 = *(int *)(srcVertex + 8);
            if ( *(int *)&glide_FogStartConverted_72E0A0 > v13 )
            {
                *(float *)(outVertex + 28) = 0.0f;
            }
            else if ( *(int *)&glide_FogEndConverted_72E0A4 < v13 )
            {
                *(float *)(outVertex + 28) = glide_FogMaxValue_63B3A4;
            }
            else
            {
                *(float *)(outVertex + 28) = (float)((*(float *)(srcVertex + 8) - glide_FogStartConverted_72E0A0)
                                          * glide_FogDensityScale_72E0A8);
            }
        }
    }
}

/** @brief Draw a 2D textured billboard quad via Glide.
 *  Original: Glide.c */
void glide_DrawBillboard_574BD0(
        struct hal_vertex_color *color,
        float x0, float y0, float x1, float y1,
        float u0, float v0, float u1, float v1,
        float wBias)
{
    double width;
    double height;
    double backHeight;
    float bb[64];
    float y0a;
    float y0b;
    float y0c;
    float x1a;
    float v14;
    float v16f;
    float y0d;
    float y0e;
    int v15idx;
    int k;

    if ( x0 >= 0.0f )
    {
        width = (double)hal_DisplayState_7907E0.width;
        if ( x1 > width )
        {
            if ( x0 > width )
                return;
            u1 = (float)((width - x0) * (u1 - u0) / (x1 - x0) + u0);
            x1 = (float)width;
        }
    }
    else
    {
        if ( x1 < 0.0f )
            return;
        u0 = (float)((1.0 - x1 / (x1 - x0)) * (u1 - u0) + u0);
    }
    if ( y0 >= 0.0f )
    {
        height = (double)hal_DisplayState_7907E0.height;
        if ( y1 > height )
        {
            if ( y0 > height )
                return;
            v1 = (float)((height - y0) * (v1 - v0) / (y1 - y0) + v0);
            y1 = (float)height;
        }
    }
    else
    {
        if ( y1 < 0.0f )
            return;
        y0 = 0.0f;
        v0 = (float)((1.0 - y1 / (y1 - y0)) * (v1 - v0) + v0);
    }
    glide_api_6D1330.grConstantColorValue(*(unsigned int *)color);
    bb[0] = (float)(y0 + 786432.0 - 786432.0);
    backHeight = (double)hal_DisplayState_7907E0.backHeight;
    bb[1] = (float)(backHeight + x1 + 786432.0 - 786432.0);
    y0a = (float)(y1 + 786432.0 - 786432.0);
    bb[15] = y0a;
    bb[16] = bb[1];
    bb[30] = y0a;
    y0b = (float)(backHeight + u0 + 786432.0 - 786432.0);
    bb[31] = y0b;
    bb[45] = bb[0];
    bb[46] = y0b;
    y0c = glide_WBias_72E084 * glide_CurrentTexture_72E0D4->texUScale;
    x1a = glide_WBias_72E084 * glide_CurrentTexture_72E0D4->texVScale;
    v14 = y0c * v0;
    v15idx = 3 * (uint8_t)glide_TexFlags_72E0D8;
    bb[9 + v15idx] = v14;
    v16f = x1a * u1;
    bb[10 + v15idx] = v16f;
    y0d = y0c * v1;
    bb[24 + v15idx] = y0d;
    bb[25 + v15idx] = v16f;
    bb[39 + v15idx] = y0d;
    y0e = x1a * wBias;
    bb[40 + v15idx] = y0e;
    bb[54 + v15idx] = v14;
    bb[55 + v15idx] = y0e;
    for ( k = 0; k < 4; ++k )
    {
        bb[8 + 15 * k] = glide_WBias_72E084;
        bb[11 + 15 * k] = glide_WBias_72E084;
        bb[14 + 15 * k] = glide_WBias_72E084;
    }
    if ( glide_HwConfig_72DFE0.SSTs[0].type == 1 || glide_HwConfig_72DFE0.SSTs[0].type == 2 )
        glide_api_6D1330.grDrawPolygonVertexList(4, bb);
    else
        glide_api_6D1330.grDrawPlanarPolygonVertexList(4, bb);
}

/** @brief Draw a per-vertex-coloured triangle (opcodes 0x20 / 0x22).
 *  Original: Glide.c */
void __fastcall glide_DrawTriangle_574EB0(struct hal_cmd_tri *cmd)
{
    uint16_t *p_vtx0;
    uint8_t *color;
    uint16_t *v9;
    struct hal_vertex_color *col;
    struct glide_screen_vertex *vertices[3];

    p_vtx0 = &cmd->vtx0;
    vertices[0] = &glide_ScreenVertexBuf_72E0D0[cmd->vtx0];
    vertices[1] = &glide_ScreenVertexBuf_72E0D0[cmd->vtx1];
    vertices[2] = &glide_ScreenVertexBuf_72E0D0[cmd->vtx2];
    color = (uint8_t *)cmd->normals;
    v9 = &cmd->vtx0;
    col = (struct hal_vertex_color *)&cmd[1];
    glide_SetVertexColors_5755B0(vertices, col, (char)cmd->flags, v9, color);
    glide_RenderTriangle_574F30(*p_vtx0, cmd->vtx1, cmd->vtx2, 0, 1);
}

/** @brief Submit one triangle with a frustum trivial-accept / -reject fast path.
 *  Original: Glide.c */
void __fastcall glide_RenderTriangle_574F30(
        uint16_t idx0,
        uint16_t idx1,
        uint16_t idx2,
        char hasUV,
        char hasDiffuse)
{
    int i1;
    int i2;
    int clipOfs1;
    int i0;
    float *clip0;
    char flags0;
    struct glide_screen_vertex *screen;
    double oow0;
    unsigned int si0;
    struct glide_screen_vertex *svtx0;
    float *clip1;
    struct glide_screen_vertex *svtx1;
    double oow1;
    struct glide_screen_vertex *svtx2;
    float *clip2;
    double oow2;
    char flags1;
    int clipOfs2;
    char flags2;

    i1 = idx1;
    ++hal_TriangleCount_73D7B4;
    i2 = idx2;
    clipOfs1 = 40 * idx1;
    i0 = idx0;
    flags1 = *((uint8_t *)glide_ClipVertexBuf_72E0CC + clipOfs1 + 36);
    clipOfs2 = 40 * idx2;
    clip0 = (float *)((char *)glide_ClipVertexBuf_72E0CC + 40 * idx0);
    flags2 = *((uint8_t *)glide_ClipVertexBuf_72E0CC + clipOfs2 + 36);
    flags0 = *((uint8_t *)clip0 + 36);
    if ( (uint8_t)flags0 | (uint8_t)(flags1 | flags2) )
    {
        if ( ((uint8_t)(flags1 & flags2) & (uint8_t)flags0) == 0 )
        {
            glide_ClipIdx0_6D06A4 = i0;
            glide_ClipIdx1_6D06A8 = idx1;
            glide_ClipIdx2_6D06AC = i2;
            glide_ClipTriangle_575110(hasUV, hasDiffuse);
        }
    }
    else
    {
        if ( hasUV )
        {
            screen = glide_ScreenVertexBuf_72E0D0;
            oow0 = clip0[8];
            si0 = i0;
            glide_ScreenVertexBuf_72E0D0[si0].fog = clip0[8];
            screen[si0].sow1 = (float)oow0;
            svtx0 = &screen[i0];
            *(&svtx0->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = clip0[4] * clip0[8];
            *(&svtx0->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = clip0[5] * clip0[8];
            clip1 = (float *)((char *)glide_ClipVertexBuf_72E0CC + clipOfs1);
            svtx1 = &glide_ScreenVertexBuf_72E0D0[i1];
            oow1 = *(float *)((char *)glide_ClipVertexBuf_72E0CC + clipOfs1 + 32);
            svtx1->fog = *(float *)((char *)glide_ClipVertexBuf_72E0CC + clipOfs1 + 32);
            svtx1->sow1 = (float)oow1;
            *(&svtx1->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = clip1[4] * clip1[8];
            *(&svtx1->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = clip1[5] * clip1[8];
            svtx2 = &glide_ScreenVertexBuf_72E0D0[i2];
            clip2 = (float *)((char *)glide_ClipVertexBuf_72E0CC + clipOfs2);
            oow2 = *(float *)((char *)glide_ClipVertexBuf_72E0CC + clipOfs2 + 32);
            svtx2->fog = *(float *)((char *)glide_ClipVertexBuf_72E0CC + clipOfs2 + 32);
            svtx2->sow1 = (float)oow2;
            *(&svtx2->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = clip2[4] * clip2[8];
            *(&svtx2->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = clip2[5] * clip2[8];
        }
        glide_api_6D1330.grDrawTriangle(
            &glide_ScreenVertexBuf_72E0D0[i0],
            &glide_ScreenVertexBuf_72E0D0[i1],
            &glide_ScreenVertexBuf_72E0D0[i2]);
    }
}

/** @brief Sutherland-Hodgman clip of the current polygon against 6 planes.
 *  Original: Glide.c */
void __fastcall glide_ClipTriangle_575110(char a1, char a2)
{
    int v2;
    float *v3;
    int v4;
    struct glide_screen_vertex *v5;
    int v6;
    float *v7;
    float *p_x;
    int v9;
    int v10;
    struct glide_screen_vertex *v11;
    float *v12;
    float *v13;
    double v14;
    double v15;
    double v16;
    double v17;
    double v18;
    double v19;
    double v20;
    double v21;
    int v24;
    int v25;
    int v26;
    float v32;
    int v33;
    int *v34;
    char v35;
    float *v36;
    struct glide_screen_vertex *v37;
    int *v38;
    int *v39;
    int *v40;
    int i;
    int v42;
    int v43;
    float *outVertex;

    v2 = glide_VertexCount_72E0AC;
    v3 = (float *)glide_ClipVertexBuf_72E0CC;
    v4 = 0;
    v5 = glide_ScreenVertexBuf_72E0D0;
    glide_ClipIdxTail_6D06B0[0] = -1;
    for ( i = 0; ; v4 = i )
    {
        v35 = glide_ClipPlaneMasks_63B3B0[v4];
        if ( (v4 & 1) != 0 )
        {
            v40 = glide_ClipIdxAlt_6D06CC;
            v39 = &glide_ClipIdx0_6D06A4;
        }
        else
        {
            v40 = &glide_ClipIdx0_6D06A4;
            v39 = glide_ClipIdxAlt_6D06CC;
        }
        v6 = *v40;
        if ( *v40 == -1 )
            break;
        v38 = v40;
        v7 = &v3[10 * v6];
        v33 = 0;
        v34 = v39;
        p_x = &v5[v6].x;
        v43 = v2;
        v42 = 10 * v2;
        do
        {
            if ( ((int)v7[9] & (uint8_t)v35) == 0 )
            {
                *v34 = *v38;
                ++v33;
                ++v34;
            }
            v9 = *++v38;
            if ( *v38 == -1 )
                v9 = *v40;
            v36 = &v3[10 * v9];
            v37 = &v5[v9];
            if ( ((uint8_t)v35 & (uint8_t)(*((uint8_t *)v7 + 36) ^ *((uint8_t *)v36 + 36))) != 0 )
            {
                *v34 = v2;
                ++v33;
                ++v34;
                v10 = (int)&v3[v42];
                v11 = &v5[v43];
                v42 += 10;
                ++v43;
                outVertex = &v11->x;
                if ( ((int)v7[9] & (uint8_t)v35) != 0 )
                {
                    v12 = v36;
                    v13 = &v37->x;
                }
                else
                {
                    v12 = v7;
                    v7 = v36;
                    v13 = p_x;
                    p_x = &v37->x;
                }
                v32 = 0.0f;
                switch ( v35 )
                {
                    case 1:
                        v32 = (float)((1.0 - v12[2]) / (v7[2] - v12[2]));
                        *(float *)v10 = (v7[0] - v12[0]) * v32 + v12[0];
                        v21 = (v7[1] - v12[1]) * v32 + v12[1];
                        *(int *)(v10 + 8) = 1065353216;
                        *(float *)(v10 + 4) = (float)v21;
                        goto LABEL_24;
                    case 2:
                        v15 = v7[3] - v12[3];
                        v32 = (float)((v12[3] - v12[0]) / (v7[0] - v12[0] - v15));
                        v16 = v15 * v32 + v12[3];
                        *(float *)(v10 + 12) = (float)v16;
                        *(float *)v10 = (float)v16;
                        v17 = (v7[1] - v12[1]) * v32 + v12[1];
                        goto LABEL_22;
                    case 4:
                        v18 = v7[3] - v12[3];
                        v32 = (float)((v12[3] + v12[0]) / (v12[0] - v7[0] - v18));
                        v19 = v18 * v32 + v12[3];
                        *(float *)(v10 + 12) = (float)v19;
                        *(float *)v10 = (float)-v19;
                        v17 = (v7[1] - v12[1]) * v32 + v12[1];
                        goto LABEL_22;
                    case 8:
                        v32 = (float)((v12[3] - v12[1]) / (v7[1] - v12[1] - (v7[3] - v12[3])));
                        *(float *)v10 = (v7[0] - v12[0]) * v32 + v12[0];
                        v17 = (v7[3] - v12[3]) * v32 + v12[3];
                        *(float *)(v10 + 12) = (float)v17;
                        goto LABEL_22;
                    case 16:
                        v32 = (float)((v12[3] + v12[1]) / (v12[1] - v7[1] - (v7[3] - v12[3])));
                        *(float *)v10 = (v7[0] - v12[0]) * v32 + v12[0];
                        v20 = (v7[3] - v12[3]) * v32 + v12[3];
                        *(float *)(v10 + 12) = (float)v20;
                        v17 = -v20;
LABEL_22:
                        *(float *)(v10 + 4) = (float)v17;
                        *(float *)(v10 + 8) = (v7[2] - v12[2]) * v32 + v12[2];
                        break;
                    case 32:
                        v32 = (float)(-v12[2] / (v7[2] - v12[2]));
                        *(float *)v10 = (v7[0] - v12[0]) * v32 + v12[0];
                        v14 = (v7[1] - v12[1]) * v32 + v12[1];
                        *(int *)(v10 + 8) = 0;
                        *(float *)(v10 + 4) = (float)v14;
LABEL_24:
                        *(float *)(v10 + 12) = (v7[3] - v12[3]) * v32 + v12[3];
                        break;
                    default:
                        break;
                }
                if ( a2 )
                {
                    outVertex[3] = (p_x[3] - v13[3]) * v32 + v13[3];
                    outVertex[4] = (p_x[4] - v13[4]) * v32 + v13[4];
                    outVertex[5] = (p_x[5] - v13[5]) * v32 + v13[5];
                    outVertex[7] = (p_x[7] - v13[7]) * v32 + v13[7];
                }
                if ( a1 )
                {
                    *(float *)(v10 + 16) = (v7[4] - v12[4]) * v32 + v12[4];
                    *(float *)(v10 + 20) = (v7[5] - v12[5]) * v32 + v12[5];
                }
                glide_ProjectVertex_574A70((int)outVertex, v10);
                v5 = glide_ScreenVertexBuf_72E0D0;
                v3 = (float *)glide_ClipVertexBuf_72E0CC;
                ++v2;
            }
            v7 = v36;
            p_x = &v37->x;
        }
        while ( *v38 != -1 );
        v39[v33] = -1;
        if ( ++i >= 6 )
        {
            if ( v33 )
            {
                if ( a1 && v33 > 0 )
                {
                    int *v23 = v39;
                    v24 = v33;
                    while ( 1 )
                    {
                        v25 = *v23++;
                        v26 = 3 * v25;
                        v25 *= 5;
                        {
                            double v27 = v3[2 * v25 + 8];
                            float *v28p = &v3[2 * v25];
                            char *v29;
                            v26 *= 5;
                            *(&v5->fog + v26) = (float)v27;
                            *(&v5->sow1 + v26) = (float)v27;
                            v29 = (char *)(&v5->x + v26);
                            *(float *)&v29[12 * (uint8_t)glide_TexFlags_72E0D8 + 36] = v28p[4] * v28p[8];
                            --v24;
                            *(float *)&v29[12 * (uint8_t)glide_TexFlags_72E0D8 + 40] = v28p[5] * v28p[8];
                            v5 = glide_ScreenVertexBuf_72E0D0;
                            if ( !v24 )
                                break;
                            v3 = (float *)glide_ClipVertexBuf_72E0CC;
                        }
                    }
                }
                glide_api_6D1330.grDrawPolygon(v33, v39, v5);
            }
            return;
        }
    }
}

/** @brief Write per-vertex colours onto Glide screen vertices.
 *  Original: Glide.c */
void __fastcall glide_SetVertexColors_5755B0(
        struct glide_screen_vertex **vertices,
        struct hal_vertex_color *colors,
        char flags,
        uint16_t *vtxIndices,
        void *normalData)
{
    unsigned int lastIdx;
    struct glide_screen_vertex **vtxPtr;
    int colorOffset;
    unsigned int remaining;
    float *colorPtr;
    struct glide_screen_vertex *vtx;
    float rValue;
    unsigned int lastIdxB;
    struct glide_screen_vertex **vtxPtrB;
    float *colorPtrB;
    unsigned int remainingB;
    struct glide_screen_vertex *vtxB;
    float rValueB;
    float outColors[16];

    if ( glide_LightingEnabled_72E0E0 && (flags & 0x40) != 0 )
    {
        hal_ComputeLighting_581510(outColors, vtxIndices, colors, normalData, flags);
        if ( (glide_RenderFlags_72E074 & 0x10) != 0 )
        {
            lastIdx = (flags & 8 | 0x10u) >> 3;
            vtxPtr = &vertices[lastIdx];
            colorOffset = 4 * lastIdx;
            remaining = lastIdx + 1;
            colorPtr = &outColors[colorOffset + 1];
            do
            {
                vtx = *vtxPtr;
                rValue = *(colorPtr - 1);
                colorPtr -= 4;
                --vtxPtr;
                vtx->r = rValue;
                --remaining;
                vtxPtr[1]->g = colorPtr[4];
                vtxPtr[1]->b = colorPtr[5];
            }
            while ( remaining );
            glide_api_6D1330.grConstantColorValue(*(unsigned int *)colors);
        }
        else
        {
            lastIdxB = (flags & 8 | 0x10u) >> 3;
            vtxPtrB = &vertices[lastIdxB];
            colorPtrB = &outColors[4 * lastIdxB + 1];
            remainingB = lastIdxB + 1;
            do
            {
                vtxB = *vtxPtrB;
                rValueB = *(colorPtrB - 1);
                colorPtrB -= 4;
                --vtxPtrB;
                vtxB->r = rValueB;
                --remainingB;
                vtxPtrB[1]->g = colorPtrB[4];
                vtxPtrB[1]->b = colorPtrB[5];
                vtxPtrB[1]->a = colorPtrB[6];
            }
            while ( remainingB );
        }
    }
    else if ( (flags & 8) != 0 )
    {
        if ( (flags & 2) != 0 )
        {
            if ( (glide_RenderFlags_72E074 & 0x10) != 0 )
            {
                glide_api_6D1330.grConstantColorValue(*(unsigned int *)colors);
            }
            else
            {
                (*vertices)->a = (float)colors->a;
                vertices[1]->a = (float)colors[1].a;
                vertices[2]->a = (float)colors[2].a;
                vertices[3]->a = (float)colors[3].a;
            }
        }
        (*vertices)->r = (float)colors->r;
        (*vertices)->g = (float)colors->g;
        (*vertices)->b = (float)colors->b;
        vertices[1]->r = (float)colors[1].r;
        vertices[1]->g = (float)colors[1].g;
        vertices[1]->b = (float)colors[1].b;
        vertices[2]->r = (float)colors[2].r;
        vertices[2]->g = (float)colors[2].g;
        vertices[2]->b = (float)colors[2].b;
        vertices[3]->r = (float)colors[3].r;
        vertices[3]->g = (float)colors[3].g;
        vertices[3]->b = (float)colors[3].b;
    }
    else
    {
        if ( (flags & 2) != 0 )
        {
            if ( (glide_RenderFlags_72E074 & 0x10) != 0 )
            {
                glide_api_6D1330.grConstantColorValue(*(unsigned int *)colors);
            }
            else
            {
                (*vertices)->a = (float)colors->a;
                vertices[1]->a = (float)colors[1].a;
                vertices[2]->a = (float)colors[2].a;
            }
        }
        (*vertices)->r = (float)colors->r;
        (*vertices)->g = (float)colors->g;
        (*vertices)->b = (float)colors->b;
        vertices[1]->r = (float)colors[1].r;
        vertices[1]->g = (float)colors[1].g;
        vertices[1]->b = (float)colors[1].b;
        vertices[2]->r = (float)colors[2].r;
        vertices[2]->g = (float)colors[2].g;
        vertices[2]->b = (float)colors[2].b;
    }
}

/** @brief Draw a triangle with explicit UV (opcode 0x21).
 *  Original: Glide.c */
void __fastcall glide_DrawTriangleUV_5758F0(struct hal_cmd_tri_uv *cmd)
{
    uint16_t *pVtx0;
    uint8_t *colorData;
    uint16_t *p_vtx0;
    struct hal_vertex_color *vertexColors;
    float *uvPtr;
    uint16_t *idxPtr;
    int remaining;
    uint16_t vtxIdx;
    double u;
    struct glide_clip_vertex *clipVtx;
    struct glide_screen_vertex *vertices[3];

    pVtx0 = &cmd->base.vtx0;
    vertices[0] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx0];
    vertices[1] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx1];
    vertices[2] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx2];
    colorData = (uint8_t *)cmd->base.normals;
    p_vtx0 = &cmd->base.vtx0;
    vertexColors = cmd->vertexColors;
    glide_SetVertexColors_5755B0(vertices, vertexColors, (char)cmd->base.flags, p_vtx0, colorData);
    uvPtr = &cmd->v0;
    idxPtr = pVtx0;
    remaining = 3;
    do
    {
        vtxIdx = *idxPtr++;
        u = *(uvPtr - 1);
        uvPtr += 2;
        --remaining;
        clipVtx = (struct glide_clip_vertex *)((char *)glide_ClipVertexBuf_72E0CC + 40 * vtxIdx);
        clipVtx->tu = (float)((u + glide_CurrentTexture_72E0D4->texUHalfPixel) * glide_CurrentTexture_72E0D4->texUScale);
        clipVtx->tv = (glide_CurrentTexture_72E0D4->texVHalfPixel + *(uvPtr - 2)) * glide_CurrentTexture_72E0D4->texVScale;
    }
    while ( remaining );
    glide_RenderTriangle_574F30(*pVtx0, cmd->base.vtx1, cmd->base.vtx2, 1, 1);
}

/** @brief Draw a triangle with UV, no per-vertex colour (opcode 0x23).
 *  Original: Glide.c */
void __fastcall glide_DrawTriangleUVNoColor_5759C0(struct hal_cmd_tri_uv_nocolor *cmd)
{
    uint16_t *p_vtx0;
    float *v3;
    uint16_t *v4;
    int v5;
    uint16_t v6;
    double v7;
    struct glide_clip_vertex *v8;

    p_vtx0 = &cmd->vtx0;
    glide_SetVertexAttribs_575A40((struct hal_vertex_color *)&cmd->color, (char)cmd->flags, &cmd->vtx0, &cmd->normal);
    v3 = &cmd->v0;
    v4 = p_vtx0;
    v5 = 3;
    do
    {
        v6 = *v4++;
        v7 = *(v3 - 1);
        v3 += 2;
        --v5;
        v8 = (struct glide_clip_vertex *)((char *)glide_ClipVertexBuf_72E0CC + 40 * v6);
        v8->tu = (float)((v7 + glide_CurrentTexture_72E0D4->texUHalfPixel) * glide_CurrentTexture_72E0D4->texUScale);
        v8->tv = (glide_CurrentTexture_72E0D4->texVHalfPixel + *(v3 - 2)) * glide_CurrentTexture_72E0D4->texVScale;
    }
    while ( v5 );
    glide_RenderTriangle_574F30(*p_vtx0, cmd->vtx1, cmd->vtx2, 1, 0);
}

/** @brief Lightweight vertex-colour setup (single constant colour).
 *  Original: Glide.c */
void __fastcall glide_SetVertexAttribs_575A40(
        struct hal_vertex_color *a1,
        char a2,
        uint16_t *vtxIndices,
        void *normalData)
{
    float outColors[4];
    unsigned int normalDataa;

    if ( glide_LightingEnabled_72E0E0 && (a2 & 0x40) != 0 )
    {
        hal_ComputeLighting_581510(outColors, vtxIndices, a1, normalData, a2);
        normalDataa = (uint8_t)(int32_t)(outColors[0]);
        normalDataa |= (unsigned int)(uint8_t)(int32_t)(outColors[1]) << 8;
        normalDataa |= (unsigned int)(uint8_t)(int32_t)(outColors[2]) << 16;
        normalDataa |= (unsigned int)(uint8_t)(int32_t)(outColors[3]) << 24;
        glide_api_6D1330.grConstantColorValue(normalDataa);
    }
    else
    {
        glide_api_6D1330.grConstantColorValue(*(unsigned int *)a1);
    }
}

/** @brief Draw a per-vertex-coloured quad (opcode 0x30).
 *  Original: Glide.c */
void __fastcall glide_DrawQuad_575AC0(struct hal_cmd_quad_ext *cmd)
{
    uint16_t *p_vtx0;
    uint8_t *color;
    uint16_t *v11;
    struct hal_vertex_color *vertexColors;
    struct glide_screen_vertex *vertices[4];

    p_vtx0 = &cmd->base.vtx0;
    vertices[0] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx0];
    vertices[1] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx1];
    vertices[2] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx2];
    color = (uint8_t *)cmd->base.normals;
    v11 = &cmd->base.vtx0;
    vertexColors = cmd->vertexColors;
    vertices[3] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx3];
    glide_SetVertexColors_5755B0(vertices, vertexColors, (char)cmd->base.flags, v11, color);
    glide_RenderQuad_575B60(*p_vtx0, cmd->base.vtx1, cmd->base.vtx2, cmd->base.vtx3, 0, 1);
}

/** @brief Submit one quad (two triangles) with trivial-accept / -reject.
 *  Original: Glide.c */
void __fastcall glide_RenderQuad_575B60(
        uint16_t a1,
        uint16_t a2,
        uint16_t a3,
        uint16_t a4,
        char a5,
        char a6)
{
    int v6;
    int v7;
    int v8;
    int v9;
    float *v10;
    char v11;
    struct glide_screen_vertex *v12;
    double v13;
    unsigned int v14;
    struct glide_screen_vertex *v15;
    struct glide_screen_vertex *v16;
    float *v17;
    double v18;
    struct glide_screen_vertex *v19;
    float *v20;
    double v21;
    struct glide_screen_vertex *v22;
    float *v23;
    double v24;
    char v25;
    int v26;
    int v27;
    int v28;
    int v29[4];
    char v30;
    char v31;

    v6 = a2;
    hal_TriangleCount_73D7B4 += 2;
    v26 = 40 * a2;
    v7 = a3;
    v25 = *((uint8_t *)glide_ClipVertexBuf_72E0CC + v26 + 36);
    v8 = a4;
    v9 = a1;
    v27 = 40 * a3;
    v30 = *((uint8_t *)glide_ClipVertexBuf_72E0CC + v27 + 36);
    v10 = (float *)((char *)glide_ClipVertexBuf_72E0CC + 40 * a1);
    v28 = 40 * a4;
    v31 = *((uint8_t *)glide_ClipVertexBuf_72E0CC + v28 + 36);
    v11 = *((uint8_t *)v10 + 36);
    if ( (uint8_t)v11 | (uint8_t)(v25 | v30 | v31) )
    {
        if ( ((uint8_t)(v25 & v30 & v31) & (uint8_t)v11) == 0 )
        {
            glide_ClipIdx0_6D06A4 = v9;
            glide_ClipIdx1_6D06A8 = a2;
            glide_ClipIdx2_6D06AC = v7;
            glide_ClipTriangle_575110(a5, a6);
            glide_ClipIdx0_6D06A4 = v9;
            glide_ClipIdx1_6D06A8 = v7;
            glide_ClipIdx2_6D06AC = v8;
            glide_ClipTriangle_575110(a5, a6);
        }
    }
    else
    {
        if ( a5 )
        {
            v12 = glide_ScreenVertexBuf_72E0D0;
            v13 = v10[8];
            v14 = v9;
            glide_ScreenVertexBuf_72E0D0[v14].fog = v10[8];
            v12[v14].sow1 = (float)v13;
            v15 = &v12[v9];
            *(&v15->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v10[4] * v10[8];
            *(&v15->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v10[5] * v10[8];
            v16 = &glide_ScreenVertexBuf_72E0D0[v6];
            v17 = (float *)((char *)glide_ClipVertexBuf_72E0CC + v26);
            v18 = *(float *)((char *)glide_ClipVertexBuf_72E0CC + v26 + 32);
            v16->fog = *(float *)((char *)glide_ClipVertexBuf_72E0CC + v26 + 32);
            v16->sow1 = (float)v18;
            *(&v16->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v17[4] * v17[8];
            *(&v16->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v17[5] * v17[8];
            v19 = &glide_ScreenVertexBuf_72E0D0[v7];
            v20 = (float *)((char *)glide_ClipVertexBuf_72E0CC + v27);
            v21 = *(float *)((char *)glide_ClipVertexBuf_72E0CC + v27 + 32);
            v19->fog = *(float *)((char *)glide_ClipVertexBuf_72E0CC + v27 + 32);
            v19->sow1 = (float)v21;
            *(&v19->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v20[4] * v20[8];
            *(&v19->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v20[5] * v20[8];
            v22 = &glide_ScreenVertexBuf_72E0D0[v8];
            v23 = (float *)((char *)glide_ClipVertexBuf_72E0CC + v28);
            v24 = *(float *)((char *)glide_ClipVertexBuf_72E0CC + v28 + 32);
            v22->fog = *(float *)((char *)glide_ClipVertexBuf_72E0CC + v28 + 32);
            v22->sow1 = (float)v24;
            *(&v22->tow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v23[4] * v23[8];
            *(&v22->oow0 + 3 * (uint8_t)glide_TexFlags_72E0D8) = v23[5] * v23[8];
        }
        v29[0] = v9;
        v29[1] = v6;
        v29[2] = v7;
        v29[3] = v8;
        glide_api_6D1330.grDrawPolygon(4, v29, glide_ScreenVertexBuf_72E0D0);
    }
}

/** @brief Draw a quad without UV or per-vertex colour (opcode 0x32).
 *  Original: Glide.c */
void __fastcall glide_DrawQuadSimple_575DE0(struct hal_cmd_quad *cmd)
{
    uint16_t *p_vtx0;

    p_vtx0 = &cmd->vtx0;
    glide_SetVertexAttribs_575A40((struct hal_vertex_color *)cmd->normals, (char)cmd->flags, &cmd->vtx0, &((struct hal_cmd_quad_simple *)cmd)->normal);
    glide_RenderQuad_575B60(*p_vtx0, cmd->vtx1, cmd->vtx2, cmd->vtx3, 0, 0);
}

/** @brief Draw a per-vertex-coloured quad with UV (opcode 0x31).
 *  Original: Glide.c */
void __fastcall glide_DrawQuadUV_575E20(struct hal_cmd_quad_uv *cmd)
{
    uint16_t *p_vtx0;
    uint8_t *color;
    uint16_t *v17;
    struct hal_vertex_color *vertexColors;
    float *v11;
    uint16_t *v12;
    int v13;
    uint16_t v14;
    double v15;
    float *v16;
    struct glide_screen_vertex *vertices[4];

    p_vtx0 = &cmd->base.vtx0;
    vertices[0] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx0];
    vertices[1] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx1];
    vertices[2] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx2];
    color = (uint8_t *)cmd->base.normals;
    v17 = &cmd->base.vtx0;
    vertexColors = cmd->vertexColors;
    vertices[3] = &glide_ScreenVertexBuf_72E0D0[cmd->base.vtx3];
    glide_SetVertexColors_5755B0(vertices, vertexColors, (char)cmd->base.flags, v17, color);
    v11 = &cmd->v0;
    v12 = p_vtx0;
    v13 = 4;
    do
    {
        v14 = *v12++;
        v15 = *(v11 - 1);
        v11 += 2;
        --v13;
        v16 = (float *)((char *)glide_ClipVertexBuf_72E0CC + 40 * v14);
        v16[4] = (float)((v15 + glide_CurrentTexture_72E0D4->texUHalfPixel) * glide_CurrentTexture_72E0D4->texUScale);
        v16[5] = (glide_CurrentTexture_72E0D4->texVHalfPixel + *(v11 - 2)) * glide_CurrentTexture_72E0D4->texVScale;
    }
    while ( v13 );
    glide_RenderQuad_575B60(*p_vtx0, cmd->base.vtx1, cmd->base.vtx2, cmd->base.vtx3, 1, 1);
}

/** @brief Draw a quad with UV, no per-vertex colour (opcode 0x33).
 *  Original: Glide.c */
void __fastcall glide_DrawQuadUVNoColor_575F00(struct hal_cmd_quad_uv_nocolor *cmd)
{
    uint16_t *p_vtx0;
    float *v3;
    uint16_t *v4;
    int v5;
    uint16_t v6;
    double v7;
    float *v8;

    p_vtx0 = &cmd->vtx0;
    glide_SetVertexAttribs_575A40((struct hal_vertex_color *)&cmd->color, (char)cmd->flags, &cmd->vtx0, &cmd->normal);
    v3 = &cmd->v0;
    v4 = p_vtx0;
    v5 = 4;
    do
    {
        v6 = *v4++;
        v7 = *(v3 - 1);
        v3 += 2;
        --v5;
        v8 = (float *)((char *)glide_ClipVertexBuf_72E0CC + 40 * v6);
        v8[4] = (float)((v7 + glide_CurrentTexture_72E0D4->texUHalfPixel) * glide_CurrentTexture_72E0D4->texUScale);
        v8[5] = (glide_CurrentTexture_72E0D4->texVHalfPixel + *(v3 - 2)) * glide_CurrentTexture_72E0D4->texVScale;
    }
    while ( v5 );
    glide_RenderQuad_575B60(*p_vtx0, cmd->vtx1, cmd->vtx2, cmd->vtx3, 1, 0);
}

/** @brief Draw a height-map terrain mesh with LOD edge stitching (opcode 0x41).
 *  Original: Glide.c */
void __fastcall glide_DrawHeightmapMesh_575F90(struct hal_cmd_heightmap_data *data, char hasUV)
{
    struct hal_cmd_heightmap_data *v2;
    float *v3;
    uint16_t *v4;
    int v5;
    uint16_t v6;
    int v8;
    int v9;
    int v10;
    struct glide_screen_vertex *v14;
    float *v15;
    int v16;
    uint16_t v17;
    int v18;
    int v19;
    int v20;
    int v21;
    int v22;
    int v23;
    int v24;
    int v25;
    uint16_t v26;
    int v27;
    int v28;
    uint16_t v29;
    int v30;
    int16_t v31;
    char v32;
    float startX;
    float baseY;
    float startZ;
    int i;
    int v38;
    int MeshVerts_5837D0;
    float blendWeights[5];

    v2 = data;
    v3 = blendWeights;
    v4 = data->blendWeights;
    v5 = 5;
    do
    {
        ++v3;
        v6 = *v4++;
        --v5;
        *(v3 - 1) = (float)((double)v6 * 0.000015258789);
    }
    while ( v5 );
    hal_SetupHeightmap_582110(
        (int)v2->heightmapData,
        (int)v2->colorData,
        (char *)v2->lod,
        blendWeights,
        (uint8_t)(*(uint16_t *)&v2->lod[4] >> 8),
        v2->tileSize);
    startZ = (float)((double)v2->originZ * 0.00390625);
    baseY = (float)((double)v2->originY * 0.00390625);
    startX = (float)((double)v2->originX * 0.00390625);
    /* hal_GenerateMeshVerts reads the low word of tileParam, typed int. */
    MeshVerts_5837D0 = hal_GenerateMeshVerts_5837D0(
        (int16_t)(uint16_t)(*(int *)&v2->tileSize >> 16), startX, baseY, startZ);
    v8 = hal_MeshGridSize_72B574;
    v9 = 0;
    for ( i = hal_MeshGridSize_72B574 - 1; i >= 0; --i )
    {
        v10 = 0;
        v38 = 0;
        if ( v8 > 0 )
        {
            int v11 = 40 * v9;
            int v12 = 16 * v9;
            int v13 = v9;
            do
            {
                v14 = &glide_ScreenVertexBuf_72E0D0[v13];
                v14->r = *(float *)((char *)hal_MeshColorBuf_72B564 + v12);
                v14->g = *(float *)((char *)hal_MeshColorBuf_72B564 + v12 + 4);
                v14->b = *(float *)((char *)hal_MeshColorBuf_72B564 + v12 + 8);
                v14->a = *(float *)((char *)hal_MeshColorBuf_72B564 + v12 + 12);
                if ( hasUV )
                {
                    v15 = (float *)((char *)glide_ClipVertexBuf_72E0CC + v11);
                    v15[4] = (float)(((double)v38 / (double)(hal_MeshGridSize_72B574 - 1) + glide_CurrentTexture_72E0D4->texUHalfPixel)
                           * glide_CurrentTexture_72E0D4->texUScale);
                    v15[5] = (float)(((double)i / (double)(hal_MeshGridSize_72B574 - 1) + glide_CurrentTexture_72E0D4->texVHalfPixel)
                           * glide_CurrentTexture_72E0D4->texVScale);
                }
                ++v10;
                v8 = hal_MeshGridSize_72B574;
                ++v9;
                ++v13;
                v12 += 16;
                v11 += 40;
                v38 = v10;
            }
            while ( v10 < hal_MeshGridSize_72B574 );
            v2 = data;
        }
    }
    glide_TransformVertices_574850(&hal_MeshVertexBuf_72B56C->x, MeshVerts_5837D0, 1);
    v16 = 0;
    glide_TriSortFlags_6D06A0 = (glide_TriSortFlags_6D06A0 & ~0xFF) | (((char)v2->sortFlags & 1) == 0);
    v17 = hal_MeshGridSize_72B574;
    v18 = hal_MeshGridSize_72B574;
    glide_TriSortHead_6D0654 = -1;
    glide_TriSortCount_6D0658 = 0;
    v19 = hal_MeshGridSize_72B574 - 1;
    if ( v19 > 0 )
    {
        do
        {
            v20 = 0;
            if ( v19 > 0 )
            {
                do
                {
                    v21 = v20 + v16 * v18;
                    glide_AddSortedTriangle_5763F0(v21, v21 + 1, v18 + v21 + 1, 0);
                    glide_AddSortedTriangle_5763F0(v21, v21 + hal_MeshGridSize_72B574 + 1, v21 + hal_MeshGridSize_72B574, 0);
                    v17 = hal_MeshGridSize_72B574;
                    v18 = hal_MeshGridSize_72B574;
                    ++v20;
                }
                while ( v20 < hal_MeshGridSize_72B574 - 1 );
            }
            ++v16;
            v18 = v17;
            v19 = v17 - 1;
        }
        while ( v16 < v19 );
    }
    if ( v2->lod[0] != (uint8_t)(*(uint16_t *)&v2->lod[2] >> 8) )
    {
        v22 = 1;
        if ( v17 - 1 > 1 )
        {
            do
            {
                glide_AddSortedTriangle_5763F0(v22 - 1, v22 + 1, v22, 1);
                v17 = hal_MeshGridSize_72B574;
                v22 += 2;
            }
            while ( v22 < hal_MeshGridSize_72B574 - 1 );
        }
    }
    if ( v2->lod[0] != v2->lod[4] )
    {
        v23 = 1;
        if ( v17 - 1 > 1 )
        {
            v24 = v17 * (v17 - 1) + 1;
            do
            {
                glide_AddSortedTriangle_5763F0(v24, v24 + 1, v24 - 1, 1);
                v17 = hal_MeshGridSize_72B574;
                v23 += 2;
                v24 += 2;
            }
            while ( v23 < hal_MeshGridSize_72B574 - 1 );
        }
    }
    if ( v2->lod[0] != v2->lod[1] )
    {
        v25 = 1;
        v26 = v17;
        v27 = v17;
        if ( v17 - 1 > 1 )
        {
            do
            {
                glide_AddSortedTriangle_5763F0(v27 - v26, v27, v26 + v27, 1);
                v17 = hal_MeshGridSize_72B574;
                v26 = hal_MeshGridSize_72B574;
                v25 += 2;
                v27 += 2 * hal_MeshGridSize_72B574;
            }
            while ( v25 < hal_MeshGridSize_72B574 - 1 );
        }
    }
    if ( v2->lod[0] != v2->lod[2] )
    {
        v28 = 1;
        v29 = v17;
        v30 = 2 * v17 - 1;
        if ( v17 - 1 > 1 )
        {
            do
            {
                glide_AddSortedTriangle_5763F0(v30, v29 + v30, v30 - v29, 1);
                v28 += 2;
                v29 = hal_MeshGridSize_72B574;
                v30 += 2 * hal_MeshGridSize_72B574;
            }
            while ( v28 < hal_MeshGridSize_72B574 - 1 );
        }
    }
    v31 = glide_TriSortTail_6D065A;
    glide_TriSortHead_6D0654 = glide_TriSortTail_6D065A;
    if ( (glide_RenderFlags_72E074 & 4) != 0 )
    {
        v32 = 1;
        while ( 1 )
        {
            if ( glide_TriSortList_6D06F8[v31].backface )
            {
                if ( v32 )
                {
                    glide_api_6D1330.grCullMode(0);
                    v32 = 0;
LABEL_35:
                    v31 = glide_TriSortHead_6D0654;
                }
            }
            else if ( !v32 )
            {
                glide_api_6D1330.grCullMode(2);
                v32 = 1;
                goto LABEL_35;
            }
            glide_RenderTriangle_574F30(
                (uint16_t)glide_TriSortList_6D06F8[v31].vtx0,
                (uint16_t)glide_TriSortList_6D06F8[v31].vtx1,
                (uint16_t)glide_TriSortList_6D06F8[v31].vtx2,
                hasUV,
                1);
            glide_TriSortHead_6D0654 = glide_TriSortList_6D06F8[glide_TriSortHead_6D0654].next;
            v31 = glide_TriSortHead_6D0654;
            if ( glide_TriSortHead_6D0654 == -1 )
            {
                if ( !v32 )
                    glide_api_6D1330.grCullMode(2);
                return;
            }
        }
    }
    do
    {
        glide_RenderTriangle_574F30(
            (uint16_t)glide_TriSortList_6D06F8[v31].vtx0,
            (uint16_t)glide_TriSortList_6D06F8[v31].vtx1,
            (uint16_t)glide_TriSortList_6D06F8[v31].vtx2,
            hasUV,
            1);
        glide_TriSortHead_6D0654 = glide_TriSortList_6D06F8[glide_TriSortHead_6D0654].next;
        v31 = glide_TriSortHead_6D0654;
    }
    while ( glide_TriSortHead_6D0654 != -1 );
}

/** @brief Insert a triangle into the Z-sorted linked list (insertion sort).
 *  Original: Glide.c */
int16_t __fastcall glide_AddSortedTriangle_5763F0(int idx0, int idx1, int idx2, char backface)
{
    int v4;
    int16_t prev;
    double v6;
    int v7;
    int16_t v8;
    int16_t v9;
    int v10;
    int16_t result;
    int16_t v12;
    int v13;

    v4 = idx2;
    prev = glide_TriSortHead_6D0654;
    v6 = (*((float *)glide_ClipVertexBuf_72E0CC + 10 * idx0 + 2)
        + *((float *)glide_ClipVertexBuf_72E0CC + 10 * idx1 + 2)
        + *((float *)glide_ClipVertexBuf_72E0CC + 10 * idx2 + 2))
       * 0.33333334;
    if ( glide_TriSortHead_6D0654 == -1 )
    {
        glide_TriSortList_6D06F8[0].sortKey = (float)v6;
        glide_TriSortList_6D06F8[0].next = -1;
        glide_TriSortList_6D06F8[0].prev = -1;
        glide_TriSortList_6D06F8[0].vtx0 = idx0;
        glide_TriSortHead_6D0654 = glide_TriSortCount_6D0658;
        glide_TriSortList_6D06F8[0].vtx2 = idx2;
        result = glide_TriSortCount_6D0658 + 1;
        glide_TriSortTail_6D065A = 0;
        glide_TriSortList_6D06F8[0].vtx1 = idx1;
        glide_TriSortList_6D06F8[0].backface = backface;
        ++glide_TriSortCount_6D0658;
    }
    else
    {
        v7 = glide_TriSortHead_6D0654;
        if ( (v6 < glide_TriSortList_6D06F8[v7].sortKey) != (uint8_t)glide_TriSortFlags_6D06A0 )
        {
            while ( 1 )
            {
                v8 = prev;
                prev = glide_TriSortList_6D06F8[v7].prev;
                glide_TriSortCursor_6D0656 = v8;
                if ( prev == -1 )
                    break;
                v7 = prev;
                if ( (v6 < glide_TriSortList_6D06F8[v7].sortKey) == (uint8_t)glide_TriSortFlags_6D06A0 )
                {
                    v8 = glide_TriSortCursor_6D0656;
                    break;
                }
            }
            v9 = glide_TriSortCount_6D0658;
            v10 = glide_TriSortCount_6D0658;
            glide_TriSortList_6D06F8[v10].sortKey = (float)v6;
            glide_TriSortList_6D06F8[v10].vtx0 = idx0;
            glide_TriSortList_6D06F8[v10].vtx1 = idx1;
            glide_TriSortList_6D06F8[v10].vtx2 = idx2;
            glide_TriSortList_6D06F8[v10].backface = backface;
            glide_TriSortList_6D06F8[v10].next = v8;
            glide_TriSortList_6D06F8[v10].prev = (int16_t)prev;
            if ( prev == -1 )
                glide_TriSortTail_6D065A = v9;
            else
                glide_TriSortList_6D06F8[prev].next = v9;
            result = (int16_t)(3 * v8);
            glide_TriSortList_6D06F8[v8].prev = v9;
        }
        else
        {
            do
            {
                v12 = prev;
                prev = glide_TriSortList_6D06F8[v7].next;
                glide_TriSortCursor_6D0656 = v12;
                if ( prev == -1 )
                    break;
                v7 = prev;
                v4 = idx2;
            }
            while ( (v6 >= glide_TriSortList_6D06F8[v7].sortKey) != (uint8_t)glide_TriSortFlags_6D06A0 );
            v9 = glide_TriSortCount_6D0658;
            v13 = glide_TriSortCount_6D0658;
            glide_TriSortList_6D06F8[v13].sortKey = (float)v6;
            glide_TriSortList_6D06F8[v13].vtx0 = idx0;
            glide_TriSortList_6D06F8[v13].vtx1 = idx1;
            glide_TriSortList_6D06F8[v13].vtx2 = v4;
            glide_TriSortList_6D06F8[v13].backface = backface;
            glide_TriSortList_6D06F8[v13].prev = v12;
            glide_TriSortList_6D06F8[v13].next = (int16_t)prev;
            if ( prev != -1 )
                glide_TriSortList_6D06F8[prev].prev = v9;
            result = (int16_t)(3 * v12);
            glide_TriSortList_6D06F8[v12].next = v9;
        }
        glide_TriSortHead_6D0654 = v9;
        glide_TriSortCount_6D0658 = v9 + 1;
    }
    return result;
}

/** @brief Set the Glide fog colour (ABGR, alpha = 255). */
void __fastcall glide_SetFogColor_576630(char r, char g, char b)
{
    unsigned int v3;

    v3 = (uint8_t)r;
    v3 |= (unsigned int)(uint8_t)g << 8;
    v3 |= (unsigned int)(uint8_t)b << 16;
    v3 |= 0xFF000000u;
    glide_api_6D1330.grFogColorValue(v3);
}

/** @brief Set fog start distance and derive the fog end. */
void __stdcall glide_SetFogDistance_576660(float fogStart, float fogDensity)
{
    glide_FogStart_72E098 = fogStart;
    glide_FogEnd_72E09C = (float)(32.0 / fogDensity + fogStart);
}

/** @brief Recompute the per-vertex fog interpolation parameters.
 *  Original: Glide.c */
void glide_SetFogState_576680(void)
{
    double v0;

    glide_FogStartConverted_72E0A0 = (float)glide_NormalizeFogDist_573D70(glide_FogStart_72E098);
    v0 = glide_NormalizeFogDist_573D70(glide_FogEnd_72E09C);
    glide_FogEndConverted_72E0A4 = (float)v0;
    glide_FogDensityScale_72E0A8 = (float)(255.0 / (v0 - glide_FogStartConverted_72E0A0));
}
