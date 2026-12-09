/**
 * @file object_query.c
 * @brief Runtime query paths for the object module: per-frame visibility
 *        submission, named-part / named-mesh lookup, and the named-anchor
 *        transform + iteration API.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include "internal/object_internal.h"


#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


int __cdecl object_QueueIfVisible_4715B2(
        struct hal_scene_view *camera,
        struct object_instance_hdr *header,
        struct math_vec3 *point,
        float radius)
{
    unsigned __int16 flagWord;
    int a2a;
    int a2b;
    float *lodDepths;
    float outDepth = 0.0f;
    struct hob_object *modelData;

    a2a = -1;
    modelData = header->modelData;
    if ( header->poolSlotIdx && (header->flagWord & 0x20) == 0 )
    {
        object_InstancePoolFreeList_707A00[++object_InstancePoolFreeListHead_7079E0] = header->poolSlotIdx;
        header->poolSlotIdx = 0;
    }
    if ( game_CutsceneActive_7041CF )
    {
        if ( view_IsVisibleInFrustum_569100(camera, 0, point, radius, &outDepth) != 0 )
        {
            flagWord = header->flagWord;
            flagWord = (unsigned __int16)((flagWord & 0x00FF) | (((flagWord >> 8) | 2) << 8));
        }
        else
        {
            flagWord = header->flagWord & 0xFDFF;
        }
        header->flagWord = flagWord;
    }
    else if ( (render_FrameCounter_704FE4 & 1) == 0 || (header->flagWord & 0x80) != 0 )
    {
        if ( (render_FrameCounter_704FE4 & 1) == 0 && (header->flagWord & 0x100) == 0 )
        {
            if ( (header->flagWord & 0x180) == 0 )
            {
                if ( object_FlagBit7Count_64B274 >= object_FlagBit8Count_64B280 )
                {
                    header->flagWord = (unsigned __int16)(header->flagWord | 0x100);
                    ++object_FlagBit8Count_64B280;
                }
                else
                {
                    header->flagWord = (unsigned __int16)(header->flagWord | 0x80);
                    ++object_FlagBit7Count_64B274;
                }
            }
            if ( !view_IsVisibleInFrustum_569100(camera, 0, point, radius, &outDepth) )
            {
                header->flagWord &= ~0x200u;
                return 0;
            }
            header->flagWord = (unsigned __int16)(header->flagWord | 0x200);
            a2a = 0;
        }
    }
    else
    {
        if ( (header->flagWord & 0x180) == 0 )
        {
            if ( object_FlagBit7Count_64B274 >= object_FlagBit8Count_64B280 )
            {
                header->flagWord = (unsigned __int16)(header->flagWord | 0x100);
                ++object_FlagBit8Count_64B280;
            }
            else
            {
                header->flagWord = (unsigned __int16)(header->flagWord | 0x80);
                ++object_FlagBit7Count_64B274;
            }
        }
        if ( !view_IsVisibleInFrustum_569100(camera, 0, point, radius, &outDepth) )
        {
            header->flagWord &= ~0x200u;
            return 0;
        }
        header->flagWord = (unsigned __int16)(header->flagWord | 0x200);
        a2a = 0;
    }
    if ( (header->flagWord & 0x200) == 0 )
    {
        return 0;
    }
    if ( modelData->fgLOD1 && !a2a )
    {
        lodDepths = header->lodDepths;
        if ( !lodDepths )
            lodDepths = (float *)object_DefaultLodDepths_5F9570;
        for ( a2b = 0; a2b < 4 && (&modelData->fgLOD1)[a2b] && lodDepths[a2b] <= outDepth; ++a2b )
            ;
        if ( a2b != header->currentLod )
            object_SetInstanceLod_47147E(header, a2b);
    }
    if ( (header->flagWord & 8) != 0 && !header->currentLod && modelData->loadFrameCounter <= (unsigned int)render_FrameCounter_704FE4 )
    {
        modelData->loadFrameCounter = render_FrameCounter_704FE4 + 1;
        modelData->loadFlag1 ^= 0x10u;
        if ( (modelData->loadFlag1 & 0x10) != 0 )
            object_ApplyFlagsToLod0_472574(modelData->sceneRoot, 0x120u, 0x100000u);
        else
            object_ApplyFlagsToLod0_472574(modelData->sceneRoot, 0xA0u, 0x100000u);
    }
    header[1].modelData = (struct hob_object *)camera->sceneRoot;
    if ( header[1].modelData )
        *(struct object_instance_hdr **)&header[1].modelData->name[4] = header + 1;
    header[1].lodDepths = 0;
    camera->sceneRoot = (struct hal_scene_node *)(header + 1);
    return 1;
}

BOOL __cdecl object_IsVisible_4719A6(struct hal_scene_view *camera, int unused, struct math_vec3 *point, float radius)
{
    float outDepth;

    (void)unused;
    return view_IsVisibleInFrustum_569100(camera, 0, point, radius, &outDepth);
}

int __cdecl object_QueuePartIfVisible_4719C9(
        struct hal_scene_view *camera,
        struct object_instance_hdr *part,
        struct math_pose *point,
        float radius_base,
        float radius_lod_scale)
{
    double v5;
    float radius;
    float scale;
    int a2;
    float *lodDepths;
    float outDepth;
    struct hob_object *modelData;

    modelData = part->modelData;
    if ( part->poolSlotIdx && (part->flagWord & 0x20) == 0 )
    {
        object_InstancePoolFreeList_707A00[++object_InstancePoolFreeListHead_7079E0] = part->poolSlotIdx;
        part->poolSlotIdx = 0;
    }
    radius = (radius_base + radius_lod_scale) * modelData->boundingRadius;
    if ( view_IsVisibleInFrustum_569100(camera, 0, &point->position, radius, &outDepth) )
    {
        if ( modelData->fgLOD1 )
        {
            lodDepths = part->lodDepths;
            if ( !lodDepths )
                lodDepths = (float *)object_DefaultLodDepths_5F9570;
            for ( a2 = 0; a2 < 4 && (&modelData->fgLOD1)[a2] && lodDepths[a2] <= outDepth; ++a2 )
                ;
            if ( a2 != part->currentLod )
                object_SetInstanceLod_47147E(part, a2);
        }
        if ( (part->flagWord & 8) != 0 && !part->currentLod && modelData->loadFrameCounter <= (unsigned int)render_FrameCounter_704FE4 )
        {
            modelData->loadFrameCounter = render_FrameCounter_704FE4 + 1;
            modelData->loadFlag1 ^= 0x10u;
            if ( (modelData->loadFlag1 & 0x10) != 0 )
                object_ApplyFlagsToLod0_472574(modelData->sceneRoot, 0x120u, 0x100000u);
            else
                object_ApplyFlagsToLod0_472574(modelData->sceneRoot, 0xA0u, 0x100000u);
        }
        v5 = outDepth / camera->farClip;
        outDepth = (float)v5;
        if ( v5 <= 1.0 )
            outDepth = outDepth * radius_lod_scale;
        else
            outDepth = radius_lod_scale;
        scale = radius_base + outDepth;
        math_BuildMatrix4x3FromPose_46F260((struct math_matrix4x3 *)&part[3].lodDepths, point, scale);
        part[1].modelData = (struct hob_object *)camera->sceneRoot;
        if ( part[1].modelData )
            *(struct object_instance_hdr **)&part[1].modelData->name[4] = part + 1;
        part[1].lodDepths = 0;
        camera->sceneRoot = (struct hal_scene_node *)(part + 1);
        return 1;
    }
    else
    {
        math_BuildMatrix4x3FromPose_46F260((struct math_matrix4x3 *)&part[3].lodDepths, point, radius_base);
        return 0;
    }
}

struct object_part *__cdecl object_FindPartByName_471C50(
        struct object_instance_hdr *instance,
        const char *name,
        struct hob_node **outScenePtr)
{
    _BYTE *partNameTable;
    int i;

    partNameTable = instance->modelData->partNameTable;
    if ( !partNameTable )
        return 0;
LABEL_3:
    if ( !*partNameTable )
        return 0;
    for ( i = 0; ; ++i )
    {
        if ( i >= 9 || partNameTable[i] != name[i] )
        {
            partNameTable += 10;
            goto LABEL_3;
        }
        if ( !name[i] )
            break;
    }
    if ( outScenePtr )
        *outScenePtr = *(struct hob_node **)((_DWORD *)instance->modelData->partsHeader + 2 * partNameTable[9] + 2);
    return (struct object_part *)((char *)&instance[1] + 76 * partNameTable[9]);
}

struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(struct object_instance_hdr *instance, const char *name)
{
    struct object_mesh_dir_entry *meshDirectory;
    unsigned int i;

    meshDirectory = instance->modelData->meshDirectory;
    if ( !meshDirectory )
        return 0;
    while ( meshDirectory->meshPtr )
    {
        for ( i = 0; i < 7 && meshDirectory->name[i] == name[i]; ++i )
        {
            if ( !name[i] )
                return meshDirectory;
        }
        ++meshDirectory;
    }
    return 0;
}

int __cdecl object_GetAnchorItemCount_471E76(struct object_instance_hdr *instance, const char *name, _DWORD *outAnchorIdx)
{
    int anchorIdx;
    struct object_anchor_header *entry;
    int cmpIdx;

    entry = instance->modelData->anchorTable;
    for ( anchorIdx = 0; ; ++anchorIdx )
    {
        if ( !entry->name[0] )
            return 0;
        for ( cmpIdx = 0; cmpIdx < 6 && entry->name[cmpIdx] == name[cmpIdx] && name[cmpIdx]; ++cmpIdx )
            ;
        if ( entry->name[cmpIdx] == name[cmpIdx] && !name[cmpIdx] )
            break;
        entry = (struct object_anchor_header *)((char *)entry + 36 * entry->itemCount + 8);
    }
    if ( outAnchorIdx )
        *outAnchorIdx = anchorIdx;
    return entry->itemCount;
}

int __cdecl object_GetAnchorTransform_471F3F(
        struct object_simple_instance *instance,
        const char *name,
        int itemIdx,
        struct math_vec3 *dst,
        struct math_matrix4x3 *outMatrix,
        int useCallerMatrix)
{
    struct math_matrix4x3 *tmpAccum;
    struct math_matrix4x3 mtxScratch[2];
    struct object_anchor_header *entry;
    int i = 0;
    struct math_matrix4x3 *prevAccum;
    struct math_matrix4x3 *accumMtx = NULL; /* silence C4703: the NULL-retaining path is unreachable (loop entry gated by the 388/486 child-ptr check) */
    char *curPart;
    struct math_vec3 *src;

    for ( entry = instance->header.modelData->anchorTable; ; entry = (struct object_anchor_header *)((char *)entry + 36 * entry->itemCount + 8) )
    {
        if ( !entry->name[0] )
        {
            return 0;
        }
        for ( i = 0; i < 6 && entry->name[i] == name[i] && name[i]; ++i )
            ;
        if ( entry->name[i] == name[i] && !name[i] )
            break;
    }
    if ( itemIdx >= entry->itemCount )
        src = (struct math_vec3 *)((char *)&entry[-3] + 36 * entry->itemCount - 4);
    else
        src = (struct math_vec3 *)((char *)&entry[1] + 36 * itemIdx);
    if ( outMatrix && useCallerMatrix )
    {
        accumMtx = outMatrix;
    }
    else
    {
        curPart = (char *)&instance->part0 + 76 * entry->partIdx;
        if ( *((void **)curPart + 2) )
        {
            for ( prevAccum = (struct math_matrix4x3 *)(curPart + 28); ; prevAccum = accumMtx )
            {
                curPart = *((char **)curPart + 2);
                if ( !curPart )
                    break;
                if ( *((void **)curPart + 2) || !outMatrix )
                    tmpAccum = &mtxScratch[++i & 1];
                else
                    tmpAccum = outMatrix;
                accumMtx = tmpAccum;
                math_MultiplyMatrix4x3_5682E0((struct math_matrix4x3 *)(curPart + 28), prevAccum, tmpAccum);
            }
        }
        else if ( outMatrix )
        {
            accumMtx = outMatrix;
            memcpy(outMatrix, curPart + 28, 0x30u);
        }
        else
        {
            accumMtx = (struct math_matrix4x3 *)(curPart + 28);
        }
    }
    math_TransformPoint_568950(accumMtx, src, dst);
    math_TransformVector_5689D0(accumMtx, src + 1, dst + 1);
    math_Vec3Normalize_568A80(dst + 1);
    math_TransformVector_5689D0(accumMtx, src + 2, dst + 2);
    math_Vec3Normalize_568A80(dst + 2);
    return 1;
}

int __cdecl object_GetAnchorTransformEx_47213F(
        struct object_instance_hdr *instance,
        const char *name,
        int itemIdx,
        int *anchorIdxRef,
        struct math_vec3 *dst,
        struct math_matrix4x3 *outMatrix,
        int useCallerMatrix)
{
    struct math_matrix4x3 *tmpAccum;
    int anchorIdx;
    struct math_matrix4x3 mtxScratch[2];
    struct object_anchor_header *entry;
    int i = 0;
    struct math_matrix4x3 *prevAccum;
    struct math_matrix4x3 *accumMtx = NULL; /* silence C4703: the NULL-retaining path is unreachable (loop entry gated by the 388/486 child-ptr check) */
    char *curPart;
    struct math_vec3 *src;

    entry = instance->modelData->anchorTable;
    anchorIdx = 0;
    if ( name )
    {
        while ( entry->name[0] )
        {
            for ( i = 0; i < 6 && entry->name[i] == name[i] && name[i]; ++i )
                ;
            if ( entry->name[i] == name[i] && !name[i] )
                goto LABEL_15;
            entry = (struct object_anchor_header *)((char *)entry + 36 * entry->itemCount + 8);
            ++anchorIdx;
        }
        return 0;
    }
    else
    {
        for ( anchorIdx = *anchorIdxRef; anchorIdx > 0; --anchorIdx )
            entry = (struct object_anchor_header *)((char *)entry + 36 * entry->itemCount + 8);
LABEL_15:
        if ( itemIdx >= entry->itemCount )
            src = (struct math_vec3 *)((char *)&entry[-3] + 36 * entry->itemCount - 4);
        else
            src = (struct math_vec3 *)((char *)&entry[1] + 36 * itemIdx);
        if ( outMatrix && useCallerMatrix )
        {
            accumMtx = outMatrix;
        }
        else
        {
            curPart = (char *)&instance[1] + 76 * entry->partIdx;
            if ( *((void **)curPart + 2) )
            {
                for ( prevAccum = (struct math_matrix4x3 *)(curPart + 28); ; prevAccum = accumMtx )
                {
                    curPart = *((char **)curPart + 2);
                    if ( !curPart )
                        break;
                    if ( *((void **)curPart + 2) || !outMatrix )
                        tmpAccum = &mtxScratch[++i & 1];
                    else
                        tmpAccum = outMatrix;
                    accumMtx = tmpAccum;
                    math_MultiplyMatrix4x3_5682E0((struct math_matrix4x3 *)(curPart + 28), prevAccum, tmpAccum);
                }
            }
            else if ( outMatrix )
            {
                accumMtx = outMatrix;
                memcpy(outMatrix, curPart + 28, 0x30u);
            }
            else
            {
                accumMtx = (struct math_matrix4x3 *)(curPart + 28);
            }
        }
        math_TransformPoint_568950(accumMtx, src, dst);
        math_TransformVector_5689D0(accumMtx, src + 1, dst + 1);
        math_Vec3Normalize_568A80(dst + 1);
        math_TransformVector_5689D0(accumMtx, src + 2, dst + 2);
        math_Vec3Normalize_568A80(dst + 2);
        if ( name )
            *anchorIdxRef = anchorIdx;
        return 1;
    }
}

struct object_anchor_item *__cdecl object_FindAnchorItem_472398(struct object_instance_hdr *instance, const char *name, int itemIdx)
{
    unsigned __int8 *i;
    int j;

    for ( i = (unsigned __int8 *)instance->modelData->anchorTable; *(char *)i; i += 36 * i[7] + 8 )
    {
        for ( j = 0; j < 6 && (char)i[j] == name[j] && name[j]; ++j )
            ;
        if ( (char)i[j] == name[j] && !name[j] )
            return (struct object_anchor_item *)&i[36 * itemIdx + 8];
    }
    return 0;
}

char __cdecl object_FirstAnchor_47244E(struct object_instance_hdr *instance, struct object_anchor_iter *iter)
{
    struct object_anchor_header *entry;

    iter->nextEntry = 0;
    iter->name[0] = 0;
    iter->itemCount = 0;
    entry = instance->modelData->anchorTable;
    if ( !entry || !entry->name[0] )
        return 0;
    strcpy(iter->name, entry->name);
    iter->itemCount = entry->itemCount;
    iter->nextEntry = (char *)&entry[1] + 36 * entry->itemCount;
    return 1;
}

char __cdecl object_NextAnchor_4724C7(struct object_anchor_iter *iter)
{
    struct object_anchor_header *entry;

    entry = iter->nextEntry;
    if ( entry && entry->name[0] )
    {
        strcpy(iter->name, entry->name);
        iter->itemCount = entry->itemCount;
        iter->nextEntry = (char *)&entry[1] + 36 * entry->itemCount;
        return 1;
    }
    else
    {
        iter->nextEntry = 0;
        iter->name[0] = 0;
        iter->itemCount = 0;
        return 0;
    }
}
