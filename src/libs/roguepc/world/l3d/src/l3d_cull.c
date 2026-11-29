/**
 * @file l3d_cull.c
 * @brief Per-frame spatial-hash cull against the active camera, the
 *        camera-range proximity tests, and the spline-node raycast.
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include "internal/l3d_internal.h"

int __cdecl l3d_IsWithin12CellRadius_4CC0A3(const struct math_vec3 *cameraPos, const struct math_vec3 *targetPos)
{
    float v3;   // [esp+0h] [ebp-Ch]
    float v4;   // [esp+4h] [ebp-8h]

    v3 = (cameraPos->x - targetPos->x) / 4.0f;
    v4 = (cameraPos->z - targetPos->z) / 4.0f;
    /* The binary `fcomp`s a float32: 0x5C1488 = `01 00 10 43` =
     * 144.0000153f. Written as a C double the literal promotes the compare to
     * double precision; no float lies between the two values so the predicate
     * is identical for all finite inputs, but the `f` suffix makes the operand
     * bit-for-bit the binary's. */
    return v3 * v3 + v4 * v4 <= 144.00002f;
}

int __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(struct math_vec3 *worldPos)
{
    struct math_vec3 *CraftPositionVec_4D9D30;  // [esp+0h] [ebp-8h]
    struct math_vec3 *cameraPos;                // [esp+4h] [ebp-4h]

    if ( game_CutsceneActive_7041CF )
    {
        cameraPos = cutscene_GetActiveViewPos_42A0A8();
        return l3d_IsWithin12CellRadius_4CC0A3(cameraPos, worldPos);
    }
    else
    {
        if ( (l3d_VisibilityFlags_704D24 & 8) != 0 )
            CraftPositionVec_4D9D30 = &l3d_AltCameraPos_704060;
        else
            CraftPositionVec_4D9D30 = world_GetCraftPositionVec_4D9D30(0);
        return l3d_IsWithin12CellRadius_4CC0A3(CraftPositionVec_4D9D30, worldPos);
    }
}

void __cdecl l3d_CullObjectsForView_4CBBCC(const struct math_vec3 *viewPos)
{
    int v1;                 // v3 branch (cutscene)  -- [esp+0h] [ebp-44h]
    int v2;                 // v3 branch (normal)    -- [esp+4h] [ebp-40h]
    int v3;                 // [esp+8h] [ebp-3Ch]
    int v4;                 // [esp+Ch] [ebp-38h]
    float v5;               // [esp+10h] [ebp-34h]
    int v6;                 // [esp+14h] [ebp-30h]
    uint16_t nextIndex;     // [esp+18h] [ebp-2Ch]
    int v8;                 // [esp+1Ch] [ebp-28h]
    int v9;                 // [esp+20h] [ebp-24h]
    uint16_t prevIndex;     // [esp+24h] [ebp-20h]
    int v11;                // [esp+28h] [ebp-1Ch]
    int i;                  // [esp+2Ch] [ebp-18h]
    uint16_t v13;           // [esp+30h] [ebp-14h]
    int v14;                // [esp+34h] [ebp-10h]
    float v15;              // [esp+3Ch] [ebp-8h]
    uint16_t v16;           // [esp+40h] [ebp-4h]

    v5 = (viewPos->x - l3d_GridOriginX_704044) / 4.0f;
    v15 = (viewPos->z - l3d_GridOriginZ_704048) / 4.0f;
    v8 = (int32_t)(v5 - 10.0f);
    if ( v8 >= 0 )
    {
        if ( v8 >= l3d_GridWidth_704054 )
            v8 = l3d_GridWidth_704054 - 1;
    }
    else
    {
        v8 = 0;
    }
    v11 = (int32_t)(v15 - 10.0f);
    if ( v11 >= 0 )
    {
        if ( v11 >= l3d_GridHeight_704058 )
            v11 = l3d_GridHeight_704058 - 1;
    }
    else
    {
        v11 = 0;
    }
    v6 = (int32_t)(v5 + 10.0f);
    if ( v6 >= 0 )
    {
        if ( v6 >= l3d_GridWidth_704054 )
            v6 = l3d_GridWidth_704054 - 1;
    }
    else
    {
        v6 = 0;
    }
    v9 = (int32_t)(v15 + 10.0f);
    if ( v9 >= 0 )
    {
        if ( v9 >= l3d_GridHeight_704058 )
            v9 = l3d_GridHeight_704058 - 1;
    }
    else
    {
        v9 = 0;
    }
    while ( v11 < v9 )
    {
        v14 = v8;
        v13 = (uint16_t)(l3d_GridWidth_704054 * v11 + v8);
        while ( v14 < v6 )
        {
            v16 = l3d_GridCellHeads_70405C[v13];
            while ( v16 != 0xFFFF )
            {
                v4 = *(uint16_t *)world_MapNode_703F8C[v16].value;
                if ( game_CutsceneActive_7041CF )
                {
                    v1 = world_MapNode_703F8C[v16].kind == 3
                      && l3d_IsWithin12CellRadius_4CC0A3(viewPos,
                             (struct math_vec3 *)((char *)world_MapNode_703F8C[v16].value + 16));
                    v3 = v1;
                }
                else
                {
                    v2 = world_MapNode_703F8C[v16].kind == 3
                      && l3d_IsWithin12CellRadius_4CC0A3(viewPos,
                             (struct math_vec3 *)((char *)world_MapNode_703F8C[v16].value + 16))
                      && worldObjects_ShouldSpawnObject_4C1435((struct l3d_object *)world_MapNode_703F8C[v16].value);
                    v3 = v2;
                }
                if ( v3 )
                {
                    nextIndex = world_MapNode_703F8C[v16].nextIndex;
                    prevIndex = world_MapNode_703F8C[v16].prevIndex;
                    if ( nextIndex != 0xFFFF )
                        world_MapNode_703F8C[nextIndex].prevIndex = prevIndex;
                    if ( prevIndex == 0xFFFF )
                        l3d_GridCellHeads_70405C[v13] = nextIndex;
                    else
                        world_MapNode_703F8C[prevIndex].nextIndex = nextIndex;
                    if ( v4 != 0xFFFF )
                        worldObjects_SpawnObject_4C0CB6((struct l3d_object *)world_MapNode_703F8C[v16].value);
                    world_MapNode_703F8C[v16].nextIndex = world_CurrentMapNode_703DCC;
                    if ( world_CurrentMapNode_703DCC != 0xFFFF )
                        world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = v16;
                    world_MapNode_703F8C[v16].prevIndex = (uint16_t)-1;
                    world_CurrentMapNode_703DCC = v16;
                    v16 = nextIndex;
                }
                else
                {
                    v16 = world_MapNode_703F8C[v16].nextIndex;
                }
            }
            ++v14;
            ++v13;
        }
        ++v11;
    }
    for ( i = 0; i < l3d_NonGridObjectCount_64C730; ++i )
    {
        if ( ((void **)l3d_NonGridObjects_64C72C)[i]
          && worldObjects_ShouldSpawnObject_4C1435((struct l3d_object *)((void **)l3d_NonGridObjects_64C72C)[i]) )
        {
            worldObjects_SpawnObject_4C0CB6((struct l3d_object *)((void **)l3d_NonGridObjects_64C72C)[i]);
            ((void **)l3d_NonGridObjects_64C72C)[i] = 0;
        }
    }
}

void __cdecl l3d_CullForActiveCamera_4CBB8E(void)
{
    struct math_vec3 *CraftPositionVec_4D9D30;  // [esp+0h] [ebp-8h]

    if ( (l3d_VisibilityFlags_704D24 & 8) != 0 )
        CraftPositionVec_4D9D30 = &l3d_AltCameraPos_704060;
    else
        CraftPositionVec_4D9D30 = world_GetCraftPositionVec_4D9D30(0);
    l3d_CullObjectsForView_4CBBCC(CraftPositionVec_4D9D30);
}

int __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs)
{
    double v4;                          // st7
    double v5;                          // st6
    double v6;                          // st7
    double v7;                          // st6
    double v8;                          // st7
    double v9;                          // st6
    float distSq;                          // [esp+8h] [ebp-24h]
    float pointX;                          // [esp+Ch] [ebp-20h]
    uint16_t ref;                       // [esp+10h] [ebp-1Ch]
    struct l3d_spline_node **splines;   // [esp+14h] [ebp-18h]
    float v14;                          // [esp+18h] [ebp-14h]
    float v15;                          // [esp+1Ch] [ebp-10h]
    float v16;                          // [esp+1Ch] [ebp-10h]
    float v17;                          // [esp+1Ch] [ebp-10h]
    float v18;                          // [esp+1Ch] [ebp-10h]
    float v19;                          // [esp+1Ch] [ebp-10h]
    struct l3d_spline_node *splineNode; // [esp+20h] [ebp-Ch]
    float pointZ;                          // [esp+24h] [ebp-8h]
    float pointY;                          // [esp+28h] [ebp-4h]

    if ( *splineNodeRefs == 0xFFFF )
        return 0;
    splines = l3d_LevelData_704040->splines;
    pointX = origin[9] * t + *origin;
    pointY = origin[10] * t + origin[1];
    pointZ = origin[11] * t + origin[2];
    while ( 1 )
    {
        ref = *splineNodeRefs;
        if ( *splineNodeRefs == 0xFFFF )
            break;
        splineNode = splines[ref & 0xFFF];
        v4 = pointX - splineNode->position.x;
        v14 = (float)v4;
        if ( (ref & 0x4000) != 0 )
        {
            v5 = pointZ - splineNode->position.z;
            v15 = (float)v5;
            v6 = v4 * v14 + v5 * v15;
        }
        else
        {
            v7 = pointY - splineNode->position.y;
            v16 = (float)v7;
            v8 = v4 * v14 + v7 * v16;
            v9 = pointZ - splineNode->position.z;
            v17 = (float)v9;
            v6 = v8 + v9 * v17;
        }
        distSq = (float)v6;
        v18 = splineNode->radius * splineNode->radius;
        if ( (ref & 0x8000) != 0 )
        {
            v19 = (float)(v18 + 0.01); /* hysteresis band */
            if ( distSq > v19 )
            {
                *splineNodeRefs = ref & 0x7FFF;
                if ( splineNode->type >= 0x18u && splineNode->type <= 0x19u )
                    worldObjects_ApplySplineNodeEvent_4C17FD(splineNode, 0);
            }
        }
        else if ( distSq < v18 )
        {
            *splineNodeRefs = ref | 0x8000;
            if ( splineNode->type >= 0x18u && splineNode->type <= 0x19u )
                worldObjects_ApplySplineNodeEvent_4C17FD(splineNode, 1);
        }
        ++splineNodeRefs;
    }
    return 0;
}
