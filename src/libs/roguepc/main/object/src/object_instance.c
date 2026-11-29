/**
 * @file object_instance.c
 * @brief Render-instance allocation, disposal, LOD re-binding, and
 *        per-instance colour retint for the object module.
 *
 * Covers the four alloc paths (malloc / simple-pool / caller-buffer /
 * deep-copy) and their matching disposal + pool-slot recycling, plus
 * the LOD re-bind and the byte-precision instance retint.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include "gsys/log.h"
#include "internal/object_internal.h"

struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name)
{
    struct hal_object *nextExtra;
    struct object_part *graphLink;
    char *graphLink2;
    char *graphLink1;
    char *graphLink0;
    struct hob_meshdef0 **fgLOD0Entry;
    unsigned int graphLinkBits;
    struct hal_object *curExtra;
    int i;
    int j;
    int m;
    struct hob_node *hobNodePtr;
    struct hob_object *modelData;
    struct object_part *parts;
    int nameHash;
    int k;
    int n;
    struct hob_parts_header *partsHeader;
    struct object_simple_instance *instance;
    struct hal_object *prevExtra;

    nameHash = 0;
    for ( i = 0; name[i]; ++i )
        nameHash += name[i];
    for ( j = object_HashBuckets_64B240[nameHash % 25]; j != 0xFFFF; j = object_HashSlots_64B288[j].next )
    {
        modelData = object_HashSlots_64B288[j].modelData;
        for ( k = 0; k < 16 && name[k] && name[k] == modelData->name[k]; ++k )
            ;
        if ( name[k] == modelData->name[k] )
            break;
    }
    if ( j == 0xFFFF )
        return 0;
    partsHeader = object_HashSlots_64B288[j].modelData->partsHeader;
    fgLOD0Entry = object_HashSlots_64B288[j].modelData->fgLOD0->slots;
    if ( (object_HashSlots_64B288[j].modelData->loadFlag1 & 1) != 0 && object_SimplePoolFreeCount_64B708 )
    {
        instance = (struct object_simple_instance *)((char *)object_SimpleBlocks_64B278
                    + 156 * object_SimplePoolFreeList_64B710[--object_SimplePoolFreeCount_64B708]);
        instance->header.flagWord = OBJ_INST_FROM_SIMPLE_POOL;
        ++object_SimplePoolUseCount_704CCC;
    }
    else
    {
        instance = gsys_Malloc_5846F0(76 * partsHeader->partCount + 68 * partsHeader->extraCount + 12, 0);
        if ( !instance )
            object_assert(INST_NEQ_NULL_5F9750, OBJECT_C_5F9724, 598);
        instance->header.flagWord = 0;
    }
    parts = &instance->part0;
    ++object_HashSlots_64B288[j].modelData->instanceCount;
    instance->header.modelData = object_HashSlots_64B288[j].modelData;
    instance->header.lodDepths = 0;
    instance->header.currentLod = 0;
    instance->header.poolSlotIdx = 0;
    curExtra = (struct hal_object *)(&instance->part0 + partsHeader->partCount);
    for ( m = 0; m < partsHeader->extraCount; ++m )
    {
        curExtra[m].flags = 4;
        hal_ClearCacheRef_56E960(&curExtra[m]);
    }
    for ( n = 0; n < partsHeader->partCount; ++n )
    {
        graphLinkBits = partsHeader->parts[n].graphLinkBits;
        if ( (graphLinkBits & 0x3F000000) != 0 )
            graphLink0 = (char *)&parts[((graphLinkBits >> 24) & 0x3F) - 1];
        else
            graphLink0 = 0;
        parts[n].links[0] = graphLink0;
        if ( (graphLinkBits & 0xFC0000) != 0 )
            graphLink1 = (char *)&parts[((graphLinkBits >> 18) & 0x3F) - 1];
        else
            graphLink1 = 0;
        parts[n].links[1] = graphLink1;
        if ( (graphLinkBits & 0x3F000) != 0 )
            graphLink2 = (char *)&parts[((graphLinkBits >> 12) & 0x3F) - 1];
        else
            graphLink2 = 0;
        parts[n].links[2] = graphLink2;
        if ( (graphLinkBits & 0xFC0) != 0 )
            graphLink = &parts[((graphLinkBits >> 6) & 0x3F) - 1];
        else
            graphLink = 0;
        parts[n].links[3] = graphLink;
        hobNodePtr = partsHeader->parts[n].node;
        parts[n].unused14 = hobNodePtr->unused14;
        /* bit copy: the field is a float slot but carries opaque data */
        memcpy(&parts[n].unused18, &hobNodePtr->unused18, sizeof(parts[n].unused18));
        memcpy(&parts[n].matrix, &hobNodePtr->matrix, 0x30u);
        if ( *fgLOD0Entry )
        {
            parts[n].extras = curExtra;
            prevExtra = 0;
            do
            {
                if ( fgLOD0Entry[1] )
                    nextExtra = curExtra + 1;
                else
                    nextExtra = 0;
                curExtra->next = nextExtra;
                curExtra->prev = prevExtra;
                curExtra->indirectObject = (struct hal_object *)*fgLOD0Entry;
                curExtra->flags = 4;
                prevExtra = curExtra++;
                ++fgLOD0Entry;
            }
            while ( *fgLOD0Entry );
        }
        else
        {
            parts[n].extras = 0;
        }
        ++fgLOD0Entry;
    }
    return instance;
}

struct object_instance_hdr *__cdecl object_AllocSimpleInstance_470B6F(struct hob_object *modelData, void *instanceOrNull)
{
    struct object_simple_instance *instance;

    instance = instanceOrNull;
    if ( !instanceOrNull )
    {
        instance = gsys_Malloc_5846F0(0x9Cu, 0);
        if ( !instance )
            object_assert(IN_NEQ_NULL_5F978C, OBJECT_C_5F9760, 680);
    }
    instance->header.modelData = modelData;
    ++modelData->instanceCount;
    instance->header.lodDepths = 0;
    instance->header.flagWord = OBJ_INST_CALLER_BUFFER;
    instance->header.currentLod = 0;
    instance->header.poolSlotIdx = 0;
    instance->part0.links[3] = 0;
    instance->part0.links[2] = 0;
    instance->part0.links[0] = 0;
    instance->part0.links[1] = 0;
    instance->part0.extras = &instance->extra0;
    instance->part0.unused14 = 0;
    instance->extra0.prev = 0;
    instance->extra0.next = 0;
    instance->extra0.indirectObject = (struct hal_object *)modelData->fgLOD0->slots[0];
    instance->extra0.flags = 4;
    hal_ClearCacheRef_56E960(&instance->extra0);
    return &instance->header;
}

struct object_deepcopy_instance *__cdecl object_LookupAndDeepCopy_470C63(const char *name)
{
    unsigned int meshFlags;
    char *srcMesh;
    int i;
    int j;
    struct object_deepcopy_instance *instance;
    struct hob_object *modelData;
    int nameHash;
    int k;

    nameHash = 0;
    for ( i = 0; name[i]; ++i )
        nameHash += name[i];
    for ( j = object_HashBuckets_64B240[nameHash % 25]; j != 0xFFFF; j = object_HashSlots_64B288[j].next )
    {
        modelData = object_HashSlots_64B288[j].modelData;
        for ( k = 0; k < 16 && name[k] && name[k] == modelData->name[k]; ++k )
            ;
        if ( name[k] == modelData->name[k] )
            break;
    }
    if ( j == 0xFFFF )
        return 0;
    srcMesh = (char *)object_HashSlots_64B288[j].modelData->fgLOD0->slots[0];
    instance = gsys_Malloc_5846F0(*((_DWORD *)srcMesh - 1) + 88, 0);
    if ( !instance )
        object_assert(IN_NEQ_NULL_5F97C4, OBJECT_C_5F9798, 734);
    memcpy(&instance[1], srcMesh, *((_DWORD *)srcMesh - 1));
    instance->header.modelData = object_HashSlots_64B288[j].modelData;
    instance->header.lodDepths = 0;
    instance->header.flagWord = OBJ_INST_CALLER_BUFFER | OBJ_INST_OWNS_MESH_DATA;
    instance->header.currentLod = 0;
    instance->header.poolSlotIdx = 0;
    instance->part0.links[3] = 0;
    instance->part0.links[2] = 0;
    instance->part0.links[0] = 0;
    instance->part0.links[1] = 0;
    instance->part0.extras = (struct hal_object *)&instance[1];
    instance->part0.unused14 = 0;
    instance[1].header.lodDepths = 0;
    instance[1].header.modelData = 0;
    meshFlags = (unsigned int)(uintptr_t)instance[1].part0.links[0];
    meshFlags = (meshFlags & ~0xFFu) | (meshFlags & 0xF7u);
    instance[1].part0.links[0] = (void *)(uintptr_t)meshFlags;
    instance[1].part0.unused14 = (unsigned int)(uintptr_t)((char *)&instance[1]
                                  + instance[1].part0.unused14 - (uintptr_t)srcMesh);
    *(char **)((char *)(uintptr_t)instance[1].part0.unused14 + 8) =
        (char *)instance + *(uintptr_t *)((char *)(uintptr_t)instance[1].part0.unused14 + 8)
        - (uintptr_t)srcMesh + 88;
    hal_ClearCacheRef_56E960(&instance[1]);
    return instance;
}

void __cdecl object_RetintInstance_470E81(struct object_simple_instance *instance, const struct hal_color_rgba *tintRGBA)
{
    const struct hob_face_chain_node *instChain;
    struct hal_color_rgba *dstColor;
    int i;
    const unsigned __int8 *srcColor;
    int tintG;
    int tintR;
    int tintB;
    char *modelFaceBase;
    unsigned __int8 *instFace;
    int tintA;
    unsigned int colorByteOff;
    unsigned int faceSize;

    tintR = (tintRGBA->r << 8) / 255;
    tintG = (tintRGBA->g << 8) / 255;
    tintB = (tintRGBA->b << 8) / 255;
    tintA = (tintRGBA->a << 8) / 255;
    instChain = (const struct hob_face_chain_node *)instance->part0.extras->meshGroupList;
    instFace = (unsigned __int8 *)instChain->faceData;
    modelFaceBase = (char *)instance->header.modelData->sceneRoot->meshdef0->primDescriptor->faceData;
    for ( i = (int)instChain->faceCount; i > 0; --i )
    {
        colorByteOff = (*((_DWORD *)instFace + 1) & 0x3F000u) >> 10;
        dstColor = (struct hal_color_rgba *)(instFace + colorByteOff);
        srcColor = (const unsigned __int8 *)(colorByteOff + modelFaceBase);
        /* Source colour bytes are loaded UNSIGNED (0x00470F4F and the three
         * loads after it are `xor ecx,ecx` + `mov cl,[..]`). Reading them
         * through the signed `char *` base made every component >= 0x80
         * negative, so the Q8.8 multiply arithmetic-shifted to -1 and stored
         * 0xFF -- turning the tint into a no-op that forces opaque white on
         * any white-sourced mesh. Go through srcColor, which is already
         * unsigned and is what the binary re-loads for each component. */
        dstColor->r = (unsigned __int8)((tintR * srcColor[0]) >> 8);
        dstColor->g = (unsigned __int8)((tintG * srcColor[1]) >> 8);
        dstColor->b = (unsigned __int8)((tintB * srcColor[2]) >> 8);
        dstColor->a = (unsigned __int8)((tintA * srcColor[3]) >> 8);
        if ( (*(_DWORD *)instFace & 0x10) != 0 )
        {
            dstColor[1].r = (unsigned __int8)((tintR * srcColor[4]) >> 8);
            dstColor[1].g = (unsigned __int8)((tintG * srcColor[5]) >> 8);
            dstColor[1].b = (unsigned __int8)((tintB * srcColor[6]) >> 8);
            dstColor[1].a = (unsigned __int8)((tintA * srcColor[7]) >> 8);
            dstColor[2].r = (unsigned __int8)((tintR * srcColor[8]) >> 8);
            dstColor[2].g = (unsigned __int8)((tintG * srcColor[9]) >> 8);
            dstColor[2].b = (unsigned __int8)((tintB * srcColor[10]) >> 8);
            dstColor[2].a = (unsigned __int8)((tintA * srcColor[11]) >> 8);
            if ( (*(_DWORD *)instFace & 8) != 0 )
            {
                dstColor[3].r = (unsigned __int8)((tintR * *srcColor) >> 8);
                dstColor[3].g = (unsigned __int8)((tintG * srcColor[1]) >> 8);
                dstColor[3].b = (unsigned __int8)((tintB * srcColor[2]) >> 8);
                dstColor[3].a = (unsigned __int8)((tintA * srcColor[3]) >> 8);
            }
        }
        faceSize = (*((_DWORD *)instFace + 1) & 0x3F000000u) >> 22;
        instFace = instFace + faceSize;
        modelFaceBase += faceSize;
    }
}

void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance)
{
    struct hob_object *model;

    model = instance->modelData;
    if ( (instance->flagWord & 0x1000) == 0 && !--model->instanceCount )
        object_UncacheAllLodMeshes_47121D(model);
    if ( instance->poolSlotIdx )
        object_InstancePoolFreeList_707A00[++object_InstancePoolFreeListHead_7079E0] = instance->poolSlotIdx;
    if ( (instance->flagWord & 0x80) != 0 )
        --object_FlagBit7Count_64B274;
    if ( (instance->flagWord & 0x100) != 0 )
        --object_FlagBit8Count_64B280;
    if ( (instance->flagWord & 4) != 0 )
    {
        object_SimplePoolFreeList_64B710[object_SimplePoolFreeCount_64B708++] =
            (char)(((char *)instance - (char *)object_SimpleBlocks_64B278) / 0x9C);
        --object_SimplePoolUseCount_704CCC;
    }
    else if ( (instance->flagWord & 1) == 0 || (instance->flagWord & 0x1000) != 0 )
    {
        gsys_free_584960(instance);
    }
}

int __cdecl object_UncacheAllLodMeshes_47121D(struct hob_object *model)
{
    int result = 0;
    struct hal_object **groupEntry;
    struct hal_object *halObject;
    int lodIdx;
    int groupRemaining;

    for ( lodIdx = 0; lodIdx < 4 && (&model->fgLOD0)[lodIdx]; ++lodIdx )
    {
        groupEntry = (struct hal_object **)((char *)(&model->fgLOD0)[lodIdx] + 4);
        for ( groupRemaining = *(unsigned __int16 *)(&model->fgLOD0)[lodIdx]; groupRemaining > 0; --groupRemaining )
        {
            while ( 1 )
            {
                halObject = *groupEntry;
                if ( !*groupEntry )
                    break;
                if ( (halObject->flags & 0x10) != 0 )
                {
                    hal_UncacheObject_56E970(halObject);
                    halObject->flags |= 8u;
                }
                ++groupEntry;
            }
            ++groupEntry;
        }
        result = lodIdx + 1;
    }
    return result;
}

void __cdecl object_UncacheModel_4712D5(struct hob_object **modelRef)
{
    int slotIdx;
    int bucketIdx;

    if ( modelRef )
    {
        object_UncacheAllLodMeshes_47121D(*modelRef);
    }
    else
    {
        for ( bucketIdx = 0; bucketIdx < 25; ++bucketIdx )
        {
            for ( slotIdx = object_HashBuckets_64B240[bucketIdx];
                  slotIdx != 0xFFFF;
                  slotIdx = object_HashSlots_64B288[slotIdx].next )
            {
                if ( (object_HashSlots_64B288[slotIdx].modelData->loadFlag1 & 2) == 0 )
                    object_UncacheAllLodMeshes_47121D(object_HashSlots_64B288[slotIdx].modelData);
            }
        }
    }
}

void __cdecl object_SetInstanceLod_47147E(struct object_instance_hdr *instance, int lodIdx)
{
    int *nextExtra;
    int *groupEntry;
    int numParts;
    int *lodFgHeader;
    int *curExtra;
    int *curPart;
    struct hob_object *modelData;
    int partIdx;
    int *prevExtra;

    modelData = instance->modelData;
    lodFgHeader = (int *)(&instance->modelData->fgLOD0)[lodIdx];
    if ( lodFgHeader && *((unsigned __int16 *)lodFgHeader + 1) <= *((unsigned __int16 *)modelData->partsHeader + 1) )
    {
        curExtra = (int *)((char *)&instance[1] + 76 * *(unsigned __int16 *)modelData->partsHeader);
        curPart = (int *)&instance[1];
        numParts = *(unsigned __int16 *)modelData->partsHeader;
        groupEntry = lodFgHeader + 1;
        for ( partIdx = 0; partIdx < numParts; ++partIdx )
        {
            if ( *groupEntry )
            {
                curPart[4] = (int)curExtra;
                prevExtra = 0;
                do
                {
                    if ( groupEntry[1] )
                        nextExtra = curExtra + 17;
                    else
                        nextExtra = 0;
                    *curExtra = (int)nextExtra;
                    curExtra[1] = (int)prevExtra;
                    curExtra[2] = *groupEntry;
                    prevExtra = curExtra;
                    curExtra += 17;
                    ++groupEntry;
                }
                while ( *groupEntry );
            }
            else
            {
                curPart[4] = 0;
            }
            curPart += 19;
            ++groupEntry;
        }
        instance->currentLod = (unsigned __int8)lodIdx;
    }
}

void __cdecl object_ReleasePoolSlot_471C01(struct object_instance_hdr *instance)
{
    if ( instance->poolSlotIdx )
    {
        if ( (instance->flagWord & 0x20) == 0 )
        {
            object_InstancePoolFreeList_707A00[++object_InstancePoolFreeListHead_7079E0] = instance->poolSlotIdx;
            instance->poolSlotIdx = 0;
        }
    }
}
