/**
 * @file object_scene.c
 * @brief Scene-tree fixup + traversal helpers for the object module:
 *        pointer rebasing, per-node transform build, flag-mask fan-out,
 *        RGB tinting, face-material remap, and HAL cache / uncache walks.
 *
 * These are the LOD0 / LOD1+ dispatch helpers invoked by
 * object_LoadModel plus the public flag/tint/remap/cache/uncache entry
 * points.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include "internal/object_internal.h"

void __cdecl object_CacheUnlistedMeshes_46F9BA(struct hob_node *sceneNode, struct object_mesh_dir_entry *keptList)
{
    struct hal_object *object;
    int keptIdx;

    while ( sceneNode )
    {
        if ( sceneNode->meshdef0 )
        {
            for ( object = (struct hal_object *)sceneNode->meshdef0; object; object = object->next )
            {
                for ( keptIdx = 0; keptList[keptIdx].meshPtr && (void *)object != keptList[keptIdx].meshPtr; ++keptIdx )
                    ;
                if ( !keptList[keptIdx].meshPtr )
                    hal_CacheObject_56B4B0(object, 0, 0);
            }
        }
        if ( sceneNode->child )
            object_CacheUnlistedMeshes_46F9BA((struct hob_node *)sceneNode->child, keptList);
        sceneNode = (struct hob_node *)sceneNode->next;
    }
}

void __cdecl object_SetMeshFlagBits_47253E(struct hob_meshdef0 *mesh, unsigned int setMask, unsigned int clearMask)
{
    while ( mesh )
    {
        mesh->flags = setMask | (~clearMask & mesh->flags);
        mesh = mesh->next;
    }
}

void __cdecl object_ApplyFlagsToLod0_472574(struct hob_node *sceneNode, unsigned int setMask, unsigned int clearMask)
{
    while ( sceneNode )
    {
        if ( sceneNode->meshdef0 )
            object_SetMeshFlagBits_47253E(sceneNode->meshdef0, setMask, clearMask);
        if ( sceneNode->child )
            object_ApplyFlagsToLod0_472574((struct hob_node *)sceneNode->child, setMask, clearMask);
        sceneNode = (struct hob_node *)sceneNode->next;
    }
}

void __cdecl object_FixupMeshChain_4725D4(
        struct hob_meshdef0 *mesh,
        int bufferBase,
        int origBase,
        unsigned __int16 *matIdMap,
        struct object_mesh_dir_entry *keptList)
{
    unsigned int faceIdx;
    char *facePtr;
    struct hob_face_chain_node *faceChain;
    int rebaseDelta;
    int keptIdx;

    while ( mesh )
    {
        rebaseDelta = origBase;
        for ( keptIdx = 0; keptList[keptIdx].meshPtr; ++keptIdx )
        {
            if ( (void *)mesh == keptList[keptIdx].meshPtr )
            {
                rebaseDelta = bufferBase;
                break;
            }
        }
        *(int *)&mesh[-1].body[84] -= (int)((char *)mesh - (uintptr_t)bufferBase);
        mesh->flags |= 0x100008u;
        if ( mesh->next )
            mesh->next = (char *)mesh->next + bufferBase;
        if ( mesh->prev )
            mesh->prev = (char *)mesh->prev + bufferBase;
        if ( mesh->primDescriptor )
        {
            mesh->primDescriptor = (struct hob_face_chain_node *)((char *)mesh->primDescriptor + rebaseDelta);
            for ( faceChain = mesh->primDescriptor; faceChain; faceChain = faceChain->next )
            {
                if ( faceChain->next )
                    faceChain->next = (struct hob_face_chain_node *)((char *)faceChain->next + rebaseDelta);
                if ( faceChain->prev )
                    faceChain->prev = (struct hob_face_chain_node *)((char *)faceChain->prev + rebaseDelta);
                if ( faceChain->faceData && matIdMap )
                {
                    faceChain->faceData = (struct hob_face_header *)((char *)faceChain->faceData + rebaseDelta);
                    faceIdx = 0;
                    facePtr = (char *)faceChain->faceData;
                    while ( faceIdx < faceChain->faceCount )
                    {
                        *((_DWORD *)facePtr + 2) = (_DWORD)matIdMap[HIWORD(*((_DWORD *)facePtr + 2))] << 16;
                        facePtr += (*((_DWORD *)facePtr + 1) & 0x3F000000u) >> 22;
                        ++faceIdx;
                    }
                }
            }
        }
        if ( mesh->positions )
            mesh->positions = (struct hob_vertex *)((char *)mesh->positions + rebaseDelta);
        if ( mesh->normals )
            mesh->normals = (struct hob_vertex *)((char *)mesh->normals + rebaseDelta);
        mesh = mesh->next;
    }
}

void __cdecl object_SetupLod0Mesh_4727A4(
        struct hob_node *sceneNode,
        int bufferBase,
        int origBase,
        unsigned __int16 *matIdMap,
        struct object_mesh_dir_entry *keptList)
{
    float preTransX;
    float postTransX;
    float preTransY;
    float postTransY;
    float preTransZ;
    float postTransZ;

    while ( sceneNode )
    {
        if ( sceneNode->next )
            sceneNode->next = (char *)sceneNode->next + bufferBase;
        if ( sceneNode->prev )
            sceneNode->prev = (char *)sceneNode->prev + bufferBase;
        if ( sceneNode->parent )
            sceneNode->parent = (char *)sceneNode->parent + bufferBase;
        if ( sceneNode->child )
            sceneNode->child = (char *)sceneNode->child + bufferBase;
        if ( sceneNode->meshdef0 )
        {
            sceneNode->meshdef0 = (struct hob_meshdef0 *)((char *)sceneNode->meshdef0 + bufferBase);
            object_FixupMeshChain_4725D4(sceneNode->meshdef0, bufferBase, origBase, matIdMap, keptList);
        }
        if ( sceneNode->child )
            object_SetupLod0Mesh_4727A4((struct hob_node *)sceneNode->child, bufferBase, origBase, matIdMap, keptList);
        math_SetIdentity_568550(&sceneNode->matrix);
        if ( (sceneNode->flags & 1) != 0 )
        {
            preTransZ = -sceneNode->translate.z;
            preTransY = -sceneNode->translate.y;
            preTransX = -sceneNode->translate.x;
            math_TranslateMatrix_568580(&sceneNode->matrix, preTransX, preTransY, preTransZ);
        }
        if ( (sceneNode->flags & 2) != 0 )
            math_ScaleMatrix_5685F0(&sceneNode->matrix, sceneNode->scale.x, sceneNode->scale.y, sceneNode->scale.z);
        if ( (sceneNode->flags & 4) != 0 )
            math_RotateMatrixByQuat_5690D0(&sceneNode->matrix, &sceneNode->quat);
        if ( (sceneNode->flags & 8) != 0 && (sceneNode->flags & 1) != 0 )
        {
            postTransZ = sceneNode->altTranslate.z + sceneNode->translate.z;
            postTransY = sceneNode->altTranslate.y + sceneNode->translate.y;
            postTransX = sceneNode->altTranslate.x + sceneNode->translate.x;
            math_TranslateMatrix_568580(&sceneNode->matrix, postTransX, postTransY, postTransZ);
        }
        else if ( (sceneNode->flags & 8) == 0 || (sceneNode->flags & 1) != 0 )
        {
            if ( (sceneNode->flags & 1) != 0 )
                math_TranslateMatrix_568580(
                    &sceneNode->matrix,
                    sceneNode->translate.x,
                    sceneNode->translate.y,
                    sceneNode->translate.z);
        }
        else
        {
            math_TranslateMatrix_568580(
                &sceneNode->matrix,
                sceneNode->altTranslate.x,
                sceneNode->altTranslate.y,
                sceneNode->altTranslate.z);
        }
        sceneNode = (struct hob_node *)sceneNode->next;
    }
}

void __cdecl object_ApplyColorTint_4729D4(struct hob_meshdef0 *mesh, const float *tintRGB)
{
    /* Every channel below is clamped to [0, 255]: the product is narrowed to float
     * BEFORE it is compared against 256.0 (a product within one float ulp below
     * 256 rounds up to 256.0f and is clamped to 255, instead of wrapping to 0 in
     * the byte store). */
    double prod;
    float clamped;
    struct hob_face_chain_node *faceChain;
    unsigned __int8 *colorPtr;
    unsigned int faceIdx;
    _DWORD *face;

    while ( mesh )
    {
        if ( mesh->primDescriptor )
        {
            for ( faceChain = mesh->primDescriptor; faceChain; faceChain = faceChain->next )
            {
                if ( faceChain->faceData )
                {
                    faceIdx = 0;
                    face = (_DWORD *)faceChain->faceData;
                    while ( faceIdx < faceChain->faceCount )
                    {
                        colorPtr = (unsigned __int8 *)face + ((face[1] & 0x3F000u) >> 10);
                        if ( (*face & 0x10) != 0 )
                        {
                            static const int vtxOff[3] = { 0, 4, 8 };
                            int vi;
                            for ( vi = 0; vi < 3; ++vi )
                            {
                                int ci;
                                for ( ci = 0; ci < 3; ++ci )
                                {
                                    prod = (double)colorPtr[vtxOff[vi] + ci] * tintRGB[ci];
                                    if ( prod >= 0.0 )
                                        clamped = ((float)prod < 256.0) ? (float)prod : 255.0f;
                                    else
                                        clamped = 0.0f;
                                    colorPtr[vtxOff[vi] + ci] = (unsigned __int8)(int32_t)(clamped);
                                }
                            }
                            if ( (*face & 8) != 0 )
                            {
                                int ci;
                                for ( ci = 0; ci < 3; ++ci )
                                {
                                    prod = (double)colorPtr[12 + ci] * tintRGB[ci];
                                    if ( prod >= 0.0 )
                                        clamped = ((float)prod < 256.0) ? (float)prod : 255.0f;
                                    else
                                        clamped = 0.0f;
                                    colorPtr[12 + ci] = (unsigned __int8)(int32_t)(clamped);
                                }
                            }
                        }
                        else
                        {
                            int ci;
                            for ( ci = 0; ci < 3; ++ci )
                            {
                                prod = (double)colorPtr[ci] * tintRGB[ci];
                                if ( prod >= 0.0 )
                                    clamped = ((float)prod < 256.0) ? (float)prod : 255.0f;
                                else
                                    clamped = 0.0f;
                                colorPtr[ci] = (unsigned __int8)(int32_t)(clamped);
                            }
                        }
                        face = (_DWORD *)((char *)face + ((face[1] & 0x3F000000u) >> 22));
                        ++faceIdx;
                    }
                }
            }
        }
        mesh = mesh->next;
    }
}

int *__cdecl object_ApplyTintToLod0_4730EC(struct hob_node *sceneNode, const float *tintRGB)
{
    int *result = 0;

    while ( sceneNode )
    {
        if ( sceneNode->meshdef0 )
            object_ApplyColorTint_4729D4(sceneNode->meshdef0, tintRGB);
        if ( sceneNode->child )
            object_ApplyTintToLod0_4730EC((struct hob_node *)sceneNode->child, tintRGB);
        result = (int *)sceneNode->next;
        sceneNode = (struct hob_node *)sceneNode->next;
    }
    return result;
}

void __cdecl object_RemapFaceMaterials_471DCC(
        struct hob_meshdef0 *mesh,
        unsigned __int16 matchMatIdx,
        unsigned __int16 newMatIdx)
{
    struct hob_face_chain_node *faceChain;
    int faceIdx;
    struct hob_face_header *face;

    for ( faceChain = mesh->primDescriptor; faceChain; faceChain = faceChain->next )
    {
        face = faceChain->faceData;
        for ( faceIdx = faceChain->faceCount; faceIdx > 0; --faceIdx )
        {
            if ( matchMatIdx == 0xFFFF || HIWORD(*(_DWORD *)&face->reserved08) == matchMatIdx )
                /* The old material index must be cleared out of the high word
                 * before the new one is OR-ed in -- 0x00471E39 masks with
                 * `and edx, 0FFFFh`. Without the mask this is an accumulating
                 * OR rather than a replace: a caller that remaps the same face
                 * every frame (sfxImpact's shock rings walk explosions_Explo2Mats
                 * as the effect ages) drives the index monotonically upward
                 * until it saturates on an untextured material. */
                *(_DWORD *)&face->reserved08 =
                    ((_DWORD)newMatIdx << 16) | (*(_DWORD *)&face->reserved08 & 0xFFFF);
            face = (struct hob_face_header *)((char *)face + ((face->layoutWord & 0x3F000000u) >> 22));
        }
    }
}

float __cdecl object_GetAlpha_471D73(struct object_instance_hdr *instance)
{
    return instance->modelData->alpha;
}

void __cdecl object_SetFlags_471D89(
        struct object_instance_hdr *instance,
        struct hob_meshdef0 *mesh,
        unsigned int setMask,
        unsigned int clearMask)
{
    if ( instance )
        object_ApplyFlagsToLod0_472574(instance->modelData->sceneRoot, setMask, clearMask);
    else
        object_SetMeshFlagBits_47253E(mesh, setMask, clearMask);
}

void __cdecl object_UncacheInstance_473139(struct object_instance_hdr *instance)
{
    object_UncacheSceneTree_47314F(instance->modelData->sceneRoot);
}

void __cdecl object_UncacheSceneTree_47314F(struct hob_node *node)
{
    struct hal_object *halObject;

    while ( node )
    {
        if ( node->meshdef0 )
        {
            for ( halObject = (struct hal_object *)node->meshdef0; halObject; halObject = halObject->next )
            {
                if ( (halObject->flags & 0x10) != 0 )
                {
                    hal_UncacheObject_56E970(halObject);
                    halObject->flags |= 8u;
                }
            }
        }
        if ( node->child )
            object_UncacheSceneTree_47314F((struct hob_node *)node->child);
        node = (struct hob_node *)node->next;
    }
}
