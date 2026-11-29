/**
 * @file selectCraft_visibility.c
 * @brief Frustum-visibility + scene-attach helpers and the shared
 *        decorated-path model-key extractor.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <math.h>
#include "internal/selectCraft_internal.h"

/** @brief Test whether an object's axis-aligned bounding box is visible in a scene view. */
char __cdecl selectCraft_IsBoundingBoxVisible_43DA43(
        hal_scene_view *view,
        math_matrix4x3 *modelXform,
        math_vec3 *boundsMin,
        math_vec3 *boundsMax,
        char edgesOnly,
        const char *debugName)
{
    float cornerZ;
    float cornerY;
    float cornerX;
    char outcodeA;
    char outcodeB;
    float projX;
    float projY;
    float projZ;
    math_vec3 corners[8];
    unsigned int i;
    math_matrix4x3 viewModel;

    (void)debugName;
    math_MultiplyMatrix4x3_5682E0(&view->matrix, modelXform, &viewModel);
    for ( i = 0; i < 8u; i = (uint8_t)(i + 1) )
    {
        /* Corner components are moved as integers (no FPU round trip). */
        if ( selectCraft_AabbCornerSigns_5F1220[i].x >= 0.0f )
            LODWORD(cornerX) = LODWORD(boundsMax->x);
        else
            LODWORD(cornerX) = LODWORD(boundsMin->x);
        LODWORD(corners[i].x) = LODWORD(cornerX);
        if ( selectCraft_AabbCornerSigns_5F1220[i].y >= 0.0f )
            LODWORD(cornerY) = LODWORD(boundsMax->y);
        else
            LODWORD(cornerY) = LODWORD(boundsMin->y);
        LODWORD(corners[i].y) = LODWORD(cornerY);
        if ( selectCraft_AabbCornerSigns_5F1220[i].z >= 0.0f )
            LODWORD(cornerZ) = LODWORD(boundsMax->z);
        else
            LODWORD(cornerZ) = LODWORD(boundsMin->z);
        LODWORD(corners[i].z) = LODWORD(cornerZ);
        math_TransformPoint_568950(&viewModel, &corners[i], &corners[i]);
        if ( !edgesOnly )
        {
            /* Equal-or-unordered: a NaN z also accepts. */
            if ( !(corners[i].z < 0.0f || corners[i].z > 0.0f) )
                return 1;
            projY = 1.0f / corners[i].z * corners[i].y;
            projZ = 1.0f / corners[i].z * corners[i].z;
            if ( projZ > view->nearClip )
            {
                projX = 1.0f / corners[i].z * corners[i].x;
                /* Less-or-unordered: a NaN quotient passes. */
                if ( !(fabs(projX) >= 1.0) && !(fabs(projY) >= 1.0) )
                    return 1;
            }
        }
        corners[i].x = corners[i].x * 1.3333334f;
        corners[i].y = corners[i].y * 1.3333334f;
    }
    for ( i = 0; i < 0xCu; i = (uint8_t)(i + 1) )
    {
        outcodeB = 0;
        outcodeA = 0;
        if ( corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].z > view->nearClip
          || corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].z > view->nearClip )
        {
            if ( -corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].z > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].x )
                outcodeA = 1;
            if ( corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].x > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].z )
                outcodeA |= 2u;
            if ( -corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].z > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].y )
                outcodeA |= 4u;
            if ( corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].y > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i]].z )
                outcodeA |= 8u;
            if ( -corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].z > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].x )
                outcodeB = 1;
            if ( corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].x > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].z )
                outcodeB |= 2u;
            if ( -corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].z > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].y )
                outcodeB |= 4u;
            if ( corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].y > corners[selectCraft_AabbEdgeCorners_5F1280[2 * i + 1]].z )
                outcodeB |= 8u;
            if ( ((uint8_t)outcodeB & (uint8_t)outcodeA) == 0 )
                return 1;
        }
    }
    return 0;
}

/** @brief Extract the model lookup key from a decorated scene-object path. */
char *__cdecl selectCraft_ExtractModelKey_441360(const char *path)
{
    int dstLen;
    int srcPos;

    srcPos = 1;
    dstLen = 0;
    while ( path[srcPos] && path[srcPos] != '#' && path[srcPos] != '*' )
        selectCraft_NameScratch_648130[dstLen++] = path[srcPos++];
    selectCraft_NameScratch_648130[dstLen] = 0;
    return selectCraft_NameScratch_648130;
}

/** @brief Link one hangar object into selectCraft_Camera_648430's scene list if it is visible. */
void __cdecl selectCraft_AttachToSceneIfVisible_44341D(uint16_t hangarObjIdx)
{
    selectCraft_HangarObj *obj = &selectCraft_HangarObjs_6482FC[hangarObjIdx];

    if ( (obj->flags & 8) != 0
      || selectCraft_IsBoundingBoxVisible_43DA43(
             &selectCraft_Camera_648430,
             &obj->Inst->part0.matrix,
             (math_vec3 *)obj->Inst->header.modelData->bbox,
             (math_vec3 *)&obj->Inst->header.modelData->bbox[3],
             (obj->flags & 0x10) == 16,
             obj->path) )
    {
        obj->Inst->part0.links[0] = selectCraft_Camera_648430.sceneRoot;
        if ( selectCraft_Camera_648430.sceneRoot )
            ((object_part *)obj->Inst->part0.links[0])->links[1] = &obj->Inst->part0;
        obj->Inst->part0.links[1] = 0;
        selectCraft_Camera_648430.sceneRoot = (hal_scene_node *)&obj->Inst->part0;
        obj->sceneAttached = 1;
    }
    else
    {
        obj->sceneAttached = 0;
    }
}
