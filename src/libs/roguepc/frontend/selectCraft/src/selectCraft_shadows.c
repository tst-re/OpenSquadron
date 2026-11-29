/**
 * @file selectCraft_shadows.c
 * @brief Shadow-material table load + per-object shadow projection and
 *        tinting for the hangar craft-selection screen.
 *
 * Faithful port of the original selectCraft module.
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "internal/selectCraft_internal.h"

/** @brief Per-frame: place the floor shadows of the 8 player craft and of every shadow-casting prop,
 *  and push the visible ones onto the hangar camera scene list. */
void __cdecl selectCraft_ProjectPlayerCraftShadows_443637(void)
{
    char tintByte;
    uint8_t visible;
    float negRotZ;
    float flippedRotY;
    math_vec3 shadowPos;
    float sz;
    float sx;
    unsigned int objIdx;
    unsigned int idx;
    selectCraft_shadow_material *p_shadow;
    float outDepth;

    for ( idx = 0; idx < 8u; idx = (uint8_t)(idx + 1) )
    {
        objIdx = selectCraft_SlotToHangarObj_5F1B88[idx];
        p_shadow = &selectCraft_HangarObjs_6482FC[objIdx].shadow;
        shadowPos = selectCraft_HangarObjs_6482FC[objIdx].translate;
        /* Skipped when equal or unordered. */
        if ( selectCraft_CraftLastShadowY_648410[idx] < shadowPos.y
          || selectCraft_CraftLastShadowY_648410[idx] > shadowPos.y )
        {
            tintByte = (char)(int32_t)((shadowPos.y - 26.0f) / 3.3500004f * 128.0f + 130.0f);
            selectCraft_SetShadowRecordTints_446F39(&selectCraft_HangarObjs_6482FC[objIdx].shadow.recordsSection, tintByte);
            selectCraft_CraftLastShadowY_648410[idx] = shadowPos.y;
        }
        sx = selectCraft_ShadowScale_5F1BA0[idx].x;
        sz = selectCraft_ShadowScale_5F1BA0[idx].z;
        shadowPos.y = 29.35f;
        math_SetScaleMatrix_568670(&p_shadow->sceneNode.localTransform, sx, 1.0f, sz);
        negRotZ = -selectCraft_HangarObjs_6482FC[objIdx].rotation.z;
        math_RotateMatrixZ_568870(&p_shadow->sceneNode.localTransform, negRotZ);
        flippedRotY = selectCraft_HangarObjs_6482FC[objIdx].rotation.y + 180.0f;
        math_RotateMatrixY_568790(&p_shadow->sceneNode.localTransform, flippedRotY);
        math_TranslateMatrix_568580(&p_shadow->sceneNode.localTransform, shadowPos.x, shadowPos.y, shadowPos.z);
        /* Radius sx only when sx > sz (ordered); NaN picks sz. */
        if ( sx > sz )
            visible = (uint8_t)view_IsVisibleInFrustum_569100((struct hal_scene_view *)&selectCraft_Camera_648430, 0, &shadowPos, sx, &outDepth);
        else
            visible = (uint8_t)view_IsVisibleInFrustum_569100((struct hal_scene_view *)&selectCraft_Camera_648430, 0, &shadowPos, sz, &outDepth);
        if ( visible )
        {
            if ( (selectCraft_CraftIdToTextIdx_5F1A58[objIdx] != 6 || selectCraft_TieUnlocked_6482F8)
              && (selectCraft_CraftIdToTextIdx_5F1A58[objIdx] != 8 || selectCraft_KoelschPresent_648694) )
            {
                p_shadow->sceneNode.nextSibling = selectCraft_Camera_648430.sceneRoot;
                if ( selectCraft_Camera_648430.sceneRoot )
                    p_shadow->sceneNode.nextSibling->prev_scene_node = &p_shadow->sceneNode.nextSibling;
                p_shadow->sceneNode.prev_scene_node = 0;
                selectCraft_Camera_648430.sceneRoot = &p_shadow->sceneNode;
            }
        }
    }
    for ( idx = 0; idx < (unsigned int)selectCraft_AnimObjCount_6484DC; idx = (uint8_t)(idx + 1) )
    {
        if ( (selectCraft_HangarObjs_6482FC[idx].flags & 0xC0) != 0 )
        {
            shadowPos = selectCraft_HangarObjs_6482FC[idx].translate;
            sx = (float)fabs(
                     selectCraft_HangarObjs_6482FC[idx].Inst->header.modelData->bbox[3]
                   - selectCraft_HangarObjs_6482FC[idx].Inst->header.modelData->bbox[0]);
            sz = (float)fabs(
                     selectCraft_HangarObjs_6482FC[idx].Inst->header.modelData->bbox[5]
                   - selectCraft_HangarObjs_6482FC[idx].Inst->header.modelData->bbox[2]);
            p_shadow = &selectCraft_HangarObjs_6482FC[idx].shadow;
            if ( (selectCraft_HangarObjs_6482FC[idx].flags & 0x100) != 0 )
            {
                sx = sx * 2.5f;
                sz = sz * 2.5f;
            }
            if ( (selectCraft_HangarObjs_6482FC[idx].flags & 0x1000) != 0 )
            {
                sx = sx * 0.34999999f;
                sz = sz * 0.34999999f;
            }
            math_SetScaleMatrix_568670(&p_shadow->sceneNode.localTransform, sx, 1.0f, sz);
            math_RotateMatrixX_5686B0(&p_shadow->sceneNode.localTransform, selectCraft_HangarObjs_6482FC[idx].rotation.x);
            math_RotateMatrixY_568790(&p_shadow->sceneNode.localTransform, selectCraft_HangarObjs_6482FC[idx].rotation.y);
            math_RotateMatrixZ_568870(&p_shadow->sceneNode.localTransform, selectCraft_HangarObjs_6482FC[idx].rotation.z);
            math_TranslateMatrix_568580(&p_shadow->sceneNode.localTransform, shadowPos.x, 29.35f, shadowPos.z);
            if ( selectCraft_IsBoundingBoxVisible_43DA43(
                     &selectCraft_Camera_648430,
                     &p_shadow->sceneNode.localTransform,
                     (math_vec3 *)selectCraft_HangarObjs_6482FC[idx].Inst->header.modelData->bbox,
                     (math_vec3 *)&selectCraft_HangarObjs_6482FC[idx].Inst->header.modelData->bbox[3],
                     0,
                     NULL) )
            {
                p_shadow->sceneNode.nextSibling = selectCraft_Camera_648430.sceneRoot;
                if ( selectCraft_Camera_648430.sceneRoot )
                    p_shadow->sceneNode.nextSibling->prev_scene_node = &p_shadow->sceneNode.nextSibling;
                p_shadow->sceneNode.prev_scene_node = 0;
                selectCraft_Camera_648430.sceneRoot = &p_shadow->sceneNode;
            }
        }
    }
}

/** @brief Load pl_crafts/shadows_TM and create the 14 shadow materials
 *  shadows_MaterialByClass_704CA0[0..13]. */
void __cdecl selectCraft_LoadShadowMaterialsTable_446B6D(void)
{
    int16_t texFormatWord;
    int classIdx;
    hal_material material;
    int skipIdx;
    char *record;
    void *rawData;

    rawData = data_LoadRawDataDefault_469116(PL_CRAFTS_SHADOWS_TM_PATH_5F24A4);
    for ( classIdx = 0; classIdx < 14; ++classIdx )
    {
        record = (char *)rawData;
        for ( skipIdx = 0; skipIdx < classIdx; ++skipIdx )
            record = (char *)((uintptr_t)&record[*(uint32_t *)record + 7] & 0xFFFFFFFC);
        halHelper_FixupTexInfoPointers_46C2D0(record + 4, record + 4);
        /* `or dh,20h` on the word at rec + 0x32 (texInfo + 0x2E). */
        texFormatWord = *(int16_t *)(record + 0x32);
        BYTE1(texFormatWord) |= 0x20u;
        *(int16_t *)(record + 0x32) = texFormatWord;
        material.type = 1;
        shadows_MaterialByClass_704CA0[classIdx] = hal_CreateMaterial_5698B0(&material, record + 4, 1);
    }
    gsys_free_584960(rawData);
}

/** @brief Build the projected-shadow render object of one hangar object. */
void __cdecl selectCraft_CopyShadowMaterialToObj_446C2D(
        selectCraft_shadow_material *dst,
        uint16_t materialHandle,
        const hal_color_rgba *color)
{
    int recRow;
    int gridRow;
    int recCol;
    int gridCol;
    float *vertex;
    selectCraft_shadow_record *record;

    dst->sceneNode.firstChild = 0;
    dst->sceneNode.field_08 = 0;
    dst->sceneNode.prev_scene_node = 0;
    dst->sceneNode.nextSibling = 0;
    dst->sceneNode.renderList = &dst->halObject;
    dst->sceneNode.field_14 = 0;
    dst->halObject.prev = 0;
    dst->halObject.next = 0;
    dst->halObject.indirectObject = 0;
    dst->halObject.flags = 0x02860021u;
    LODWORD(dst->halObject.distance) = 0;
    dst->halObject.lightList = 0;
    dst->halObject.vertexCount = 9;
    dst->halObject.normalCount = 0;
    dst->halObject.meshGroupList = &dst->recordsSection;
    dst->halObject.vertexBuffer = dst->recordsSection.grid;
    dst->halObject.normalBuffer = 0;
    hal_ClearCacheRef_56E960(&dst->halObject);
    dst->recordsSection.field_4 = 0;
    dst->recordsSection.field_0 = 0;
    dst->recordsSection.records = dst->recordsSection.recordsArr;
    dst->recordsSection.count = 4;
    memcpy(dst->recordsSection.recordsArr, selectCraft_byte_5F1CC8, 0xA0u);
    *(uint32_t *)&dst->recordsSection.recordsArr[3].field_8 = (uint32_t)materialHandle << 16;
    *(uint32_t *)&dst->recordsSection.recordsArr[2].field_8 = *(uint32_t *)&dst->recordsSection.recordsArr[3].field_8;
    *(uint32_t *)&dst->recordsSection.recordsArr[1].field_8 = *(uint32_t *)&dst->recordsSection.recordsArr[2].field_8;
    *(uint32_t *)&dst->recordsSection.recordsArr[0].field_8 = *(uint32_t *)&dst->recordsSection.recordsArr[1].field_8;
    if ( materialHandle == shadows_MaterialByClass_704CA0[5] || materialHandle == shadows_MaterialByClass_704CA0[12] )
    {
        dst->recordsSection.recordsArr[3].uv[1].u = 2048;
        dst->recordsSection.recordsArr[3].uv[0].u = 2048;
        dst->recordsSection.recordsArr[2].uv[3].u = 2048;
        dst->recordsSection.recordsArr[2].uv[2].u = 2048;
        dst->recordsSection.recordsArr[1].uv[1].u = 2048;
        dst->recordsSection.recordsArr[1].uv[0].u = 2048;
        dst->recordsSection.recordsArr[0].uv[3].u = 2048;
        dst->recordsSection.recordsArr[0].uv[2].u = 2048;
        dst->recordsSection.recordsArr[3].uv[3].u = 4096;
        dst->recordsSection.recordsArr[3].uv[2].u = 4096;
        dst->recordsSection.recordsArr[1].uv[3].u = 4096;
        dst->recordsSection.recordsArr[1].uv[2].u = 4096;
    }
    record = dst->recordsSection.recordsArr;
    for ( recRow = 0; recRow < 2; ++recRow )
    {
        for ( recCol = 0; recCol < 2; ++recCol )
        {
            record->color.r = 0;
            record->color.g = 0;
            record->color.b = 0;
            record->color.a = color->a;
            ++record;
        }
    }
    vertex = (float *)dst->halObject.vertexBuffer;
    for ( gridRow = 0; gridRow < 3; ++gridRow )
    {
        for ( gridCol = 0; gridCol < 3; ++gridCol )
        {
            vertex[0] = (float)((double)(gridCol - 1) * 0.5);
            LODWORD(vertex[1]) = 0;
            vertex[2] = (float)((double)(gridRow - 1) * 0.5);
            vertex += 3;
        }
    }
}

/** @brief Write the alpha byte of every face record in a shadow mesh group.
 *  Original: select_craft.c */
void __cdecl selectCraft_SetShadowRecordTints_446F39(selectCraft_shadow_records *section, char tintByte)
{
    unsigned int recIdx;
    selectCraft_shadow_record *record;

    record = section->records;
    for ( recIdx = 0; recIdx < (unsigned int)section->count; ++recIdx )
    {
        record->color.a = (uint8_t)tintByte;
        ++record;
    }
}
