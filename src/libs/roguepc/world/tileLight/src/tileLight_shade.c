/**
 * @file tileLight_shade.c
 * @brief Per-vertex shading of terrain tiles: static lighting (sun, ambient
 *        and heightmap lights) into the tile's vertexColor, and the dynamic
 *        lights on top into a per-frame colour buffer.
 *
 * tileLight_ShadeTile_4D3205 is the per-frame entry point for every visible
 * tile. It brings the tile's normals up to the lighting LOD its draw LOD
 * needs (tileLight_CalcCornerNormals_4D0920 / _CalcMidNormals_4D0EBA /
 * _CalcFullNormals_4D139E), refreshes the static colours with
 * tileLight_FinalizeTileLighting_4D1D3B (-> tileLight_ShadeVertex_4D27E1 per
 * vertex) and adds the dynamic lights with tileLight_AccumDiffuseRGB_4D3E73.
 * Composite child tiles go through tileLight_BuildTileNormals_4D3101 and
 * share their parent's colours.
 *
 * Floating-point notes. The build is x87 (/arch:IA32), like the original.
 * The original's compares are fcomp + fnstsw + test ah,1 / test ah,41h,
 * which send a NaN into the "less than" / "less or equal" branch. The C
 * conditions below are written as negations (!(a >= b), !(a > b)) so a NaN
 * takes the same branch under IEEE compare semantics. Where the original
 * stores an intermediate to a float variable the port assigns to a float;
 * where it keeps the value on the FPU stack the port uses a double.
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include "internal/tileLight_internal.h"

//----- (004D1D3B) --------------------------------------------------------
void __cdecl tileLight_FinalizeTileLighting_4D1D3B(struct tileCache_Tile *tile)
{
    struct math_vec3 *slot0Normals;
    struct math_vec3 *slot1Normals;
    struct math_vec3 *slot2Normals;
    struct math_vec3 *slot3Normals;
    struct math_vec3 *slot4Normals;
    int8_t *heights;
    float tileXf;
    int omapEntry;
    int nodeIdx;
    float heightScale;
    int lightCount;
    struct world_HMapLightEntry *lightList[10];
    float tileZf;

    lightCount = 0;
    /* Up to 9 static lights (map node kind 2) linked to this tile's cell. */
    if ( world_hmap_703FA0.omap )
    {
        omapEntry = world_hmap_703FA0.omap[world_hmap_703FA0.gridWidth * tile->tileZ + tile->tileX];
        if ( omapEntry != 0xFFFF )
        {
            /* Bit 15 of the omap entry is a marker; the head node itself is skipped. */
            for ( nodeIdx = world_MapNode_703F8C[omapEntry & 0x7FFF].nextIndex;
                  nodeIdx != 0xFFFF;
                  nodeIdx = world_MapNode_703F8C[nodeIdx].nextIndex )
            {
                if ( world_MapNode_703F8C[nodeIdx].kind == 2 )
                    lightList[lightCount++] = (struct world_HMapLightEntry *)world_MapNode_703F8C[nodeIdx].value;
                if ( lightCount > 8 )
                    break;
            }
        }
    }
    lightList[lightCount] = NULL;
    heights = tile->heights;
    tileXf = (float)tile->tileX;
    tileZf = (float)tile->tileZ;
    /* Stencil height -> Y in grid units: h * vScale / 512, scale rounded to float. */
    heightScale = world_hmap_703FA0.vScale / 256.0f / 2.0f;
    slot0Normals = &tileLight_CNormPool_704024[tile->cnormSlots[0]];
    tileLight_ShadeVertex_4D27E1(&tile->vertexColor[0], slot0Normals, lightList,
        tileXf + 0.0f, heights[0] * heightScale, tileZf + 0.0f);
    tileLight_ShadeVertex_4D27E1(&tile->vertexColor[4], &slot0Normals[1], lightList,
        tileXf + 1.0f, heights[4] * heightScale, tileZf + 0.0f);
    tileLight_ShadeVertex_4D27E1(&tile->vertexColor[20], &slot0Normals[2], lightList,
        tileXf + 0.0f, heights[20] * heightScale, tileZf + 1.0f);
    tileLight_ShadeVertex_4D27E1(&tile->vertexColor[24], &slot0Normals[3], lightList,
        tileXf + 1.0f, heights[24] * heightScale, tileZf + 1.0f);
    /* Draw LOD 0/1: also the 3x3 midpoints from block 1. */
    if ( tile->draw.lod[0] < 2u )
    {
        slot1Normals = &tileLight_CNormPool_704024[tile->cnormSlots[1]];
        tileLight_ShadeVertex_4D27E1(&tile->vertexColor[2], slot1Normals, lightList,
            tileXf + 0.5f, heights[2] * heightScale, tileZf + 0.0f);
        tileLight_ShadeVertex_4D27E1(&tile->vertexColor[10], &slot1Normals[1], lightList,
            tileXf + 0.0f, heights[10] * heightScale, tileZf + 0.5f);
        tileLight_ShadeVertex_4D27E1(&tile->vertexColor[12], &slot1Normals[2], lightList,
            tileXf + 0.5f, heights[12] * heightScale, tileZf + 0.5f);
        tileLight_ShadeVertex_4D27E1(&tile->vertexColor[14], &slot1Normals[3], lightList,
            tileXf + 1.0f, heights[14] * heightScale, tileZf + 0.5f);
        tileLight_ShadeVertex_4D27E1(&tile->vertexColor[22], &slot1Normals[4], lightList,
            tileXf + 0.5f, heights[22] * heightScale, tileZf + 1.0f);
        /* Draw LOD 0: the remaining 16 vertices from blocks 2, 3, 4 and block0[4]. */
        if ( !tile->draw.lod[0] )
        {
            slot2Normals = &tileLight_CNormPool_704024[tile->cnormSlots[2]];
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[5], slot2Normals, lightList,
                tileXf + 0.0f, heights[5] * heightScale, tileZf + 0.25f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[6], &slot2Normals[1], lightList,
                tileXf + 0.25f, heights[6] * heightScale, tileZf + 0.25f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[7], &slot2Normals[2], lightList,
                tileXf + 0.5f, heights[7] * heightScale, tileZf + 0.25f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[8], &slot2Normals[3], lightList,
                tileXf + 0.75f, heights[8] * heightScale, tileZf + 0.25f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[9], &slot2Normals[4], lightList,
                tileXf + 1.0f, heights[9] * heightScale, tileZf + 0.25f);
            slot3Normals = &tileLight_CNormPool_704024[tile->cnormSlots[3]];
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[15], slot3Normals, lightList,
                tileXf + 0.0f, heights[15] * heightScale, tileZf + 0.75f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[16], &slot3Normals[1], lightList,
                tileXf + 0.25f, heights[16] * heightScale, tileZf + 0.75f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[17], &slot3Normals[2], lightList,
                tileXf + 0.5f, heights[17] * heightScale, tileZf + 0.75f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[18], &slot3Normals[3], lightList,
                tileXf + 0.75f, heights[18] * heightScale, tileZf + 0.75f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[19], &slot3Normals[4], lightList,
                tileXf + 1.0f, heights[19] * heightScale, tileZf + 0.75f);
            slot4Normals = &tileLight_CNormPool_704024[tile->cnormSlots[4]];
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[1], slot4Normals, lightList,
                tileXf + 0.25f, heights[1] * heightScale, tileZf + 0.0f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[3], &slot4Normals[1], lightList,
                tileXf + 0.75f, heights[3] * heightScale, tileZf + 0.0f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[11], &slot4Normals[2], lightList,
                tileXf + 0.25f, heights[11] * heightScale, tileZf + 0.5f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[13], &slot4Normals[3], lightList,
                tileXf + 0.75f, heights[13] * heightScale, tileZf + 0.5f);
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[21], &slot4Normals[4], lightList,
                tileXf + 0.25f, heights[21] * heightScale, tileZf + 1.0f);
            /* Vertex 23 = (3,4) uses the 5th normal of block 0. */
            tileLight_ShadeVertex_4D27E1(&tile->vertexColor[23], &tileLight_CNormPool_704024[tile->cnormSlots[0] + 4], lightList,
                tileXf + 0.75f, heights[23] * heightScale, tileZf + 1.0f);
        }
    }
}

//----- (004D27E1) --------------------------------------------------------
void __cdecl tileLight_ShadeVertex_4D27E1(
        struct hal_color_rgba *outRGB,
        struct math_vec3 *normal,
        struct world_HMapLightEntry **lightList,
        float worldX,
        float worldY,
        float worldZ)
{
    struct world_HMapLightEntry *sun;
    double sunDot;
    double dxFull;
    double dzFull;
    float clampBLow;
    float clampB;
    float clampGLow;
    float clampG;
    float clampRLow;
    float clampR;
    float g;
    float r;
    float b;
    float absDx;
    float dx;
    float distSqX;
    float distSqXY;
    float distSq;
    struct world_HMapLightEntry *light;
    float dy;
    float dz;
    float lightRadius;
    float radius;
    float sunDotF;
    float absDz;
    float boxFalloff;
    float nDotLX;
    float nDotLXY;
    float nDotL;
    float atten;

    sun = world_hmap_703FA0.dirLights[0];
    sunDot = (double)normal->x * sun->vec.x
           + (double)normal->y * sun->vec.y
           + (double)normal->z * sun->vec.z;
    sunDotF = (float)sunDot;
    /* Branch on the unrounded dot; d <= 0 or NaN -> ambient only. */
    if ( !(sunDot > 0.0) )
    {
        r = world_hmap_703FA0.ambientColor.r;
        g = world_hmap_703FA0.ambientColor.g;
        b = world_hmap_703FA0.ambientColor.b;
    }
    else
    {
        r = sun->color.r * sunDotF + world_hmap_703FA0.ambientColor.r;
        g = sun->color.g * sunDotF + world_hmap_703FA0.ambientColor.g;
        b = sun->color.b * sunDotF + world_hmap_703FA0.ambientColor.b;
    }
    while ( 1 )
    {
        light = *lightList++;
        if ( !light )
            break;
        if ( light->coverageFlag )
        {
            /* Square XZ footprint light: ignores Y and the normal. The sign
             * tests use the unrounded difference; a NaN is negated. */
            dxFull = (double)worldX - light->vec.x;
            absDx = (float)dxFull;
            if ( !(dxFull >= 0.0) )
                absDx = -absDx;
            dzFull = (double)worldZ - light->vec.z;
            absDz = (float)dzFull;
            if ( !(dzFull >= 0.0) )
                absDz = -absDz;
            lightRadius = light->radius;
            /* |dx| < r && |dz| < r; a NaN passes. */
            if ( !(absDx >= lightRadius) && !(absDz >= lightRadius) )
            {
                /* |dx| <= |dz| (or NaN) -> falloff from |dz|, i.e. max(|dx|, |dz|). */
                if ( !(absDx > absDz) )
                    boxFalloff = (float)sqrt(1.0 - (double)absDz / light->radius);
                else
                    boxFalloff = (float)sqrt(1.0 - (double)absDx / light->radius);
                r = light->color.r * boxFalloff + r;
                g = light->color.g * boxFalloff + g;
                b = light->color.b * boxFalloff + b;
            }
        }
        else
        {
            /* Point light: vector P - L; each partial sum is rounded to float. */
            dx = worldX - light->vec.x;
            nDotLX = normal->x * dx;
            distSqX = dx * dx;
            dy = worldY - light->vec.y;
            nDotLXY = normal->y * dy + nDotLX;
            distSqXY = dy * dy + distSqX;
            dz = worldZ - light->vec.z;
            nDotL = normal->z * dz + nDotLXY;
            distSq = dz * dz + distSqXY;
            if ( nDotL > 0.01f )
            {
                radius = light->radius;
                /* radius * radius is kept at FPU precision, not rounded to float. */
                if ( (double)radius * radius > distSq )
                {
                    /* distSq < 1e-4f (or NaN): add the plain colour (avoids 1/sqrt(0)). */
                    if ( !(distSq >= 1e-4f) )
                    {
                        r = r + light->color.r;
                        g = g + light->color.g;
                        b = b + light->color.b;
                    }
                    else
                    {
                        atten = (float)((1.0 / sqrt(distSq) - 1.0 / (double)radius) * nDotL);
                        r = light->color.r * atten + r;
                        g = light->color.g * atten + g;
                        b = light->color.b * atten + b;
                    }
                }
            }
        }
    }
    /* >= 256 -> 255; < 0 or NaN -> 0; truncate; low byte stored. */
    if ( !(r >= 256.0f) )
    {
        if ( !(r >= 0.0f) )
            clampRLow = 0.0f;
        else
            clampRLow = r;
        clampR = clampRLow;
    }
    else
    {
        clampR = 255.0f;
    }
    outRGB->r = (uint8_t)(int32_t)clampR;
    if ( !(g >= 256.0f) )
    {
        if ( !(g >= 0.0f) )
            clampGLow = 0.0f;
        else
            clampGLow = g;
        clampG = clampGLow;
    }
    else
    {
        clampG = 255.0f;
    }
    outRGB->g = (uint8_t)(int32_t)clampG;
    if ( !(b >= 256.0f) )
    {
        if ( !(b >= 0.0f) )
            clampBLow = 0.0f;
        else
            clampBLow = b;
        clampB = clampBLow;
    }
    else
    {
        clampB = 255.0f;
    }
    outRGB->b = (uint8_t)(int32_t)clampB;
}

//----- (004D3101) --------------------------------------------------------
void __cdecl tileLight_BuildTileNormals_4D3101(struct tileCache_Tile *childTile)
{
    struct tileCache_Tile *parentTile;

    /* Water child: colours come from the water animation. */
    if ( (childTile->flags & 0x40) != 0 )
    {
        childTile->colors = worldWater_GetTileVertexColors_4D98ED(childTile);
    }
    else
    {
        parentTile = &tileCache_Pool_704034[childTile->compParentRef];
        if ( (parentTile->flags & 0x40) == 0 && (parentTile->flags & 3) != 0 )
        {
            if ( parentTile->draw.lod[0] <= 2u && (parentTile->flags & 3) == 3 )
                tileLight_CalcCornerNormals_4D0920(parentTile, &world_hmap_703FA0);
            if ( parentTile->draw.lod[0] <= 1u && (parentTile->flags & 3) == 2 )
                tileLight_CalcMidNormals_4D0EBA(parentTile, &world_hmap_703FA0);
            if ( !parentTile->draw.lod[0] )
                tileLight_CalcFullNormals_4D139E(parentTile, &world_hmap_703FA0);
            tileLight_FinalizeTileLighting_4D1D3B(parentTile);
        }
        /* The child shares the parent's vertex colours. */
        childTile->colors = parentTile->vertexColor;
    }
}

//----- (004D3205) --------------------------------------------------------
void __cdecl tileLight_ShadeTile_4D3205(struct tileCache_Tile *tile)
{
    struct math_vec3 *slot0Normals;
    struct math_vec3 *slot1Normals;
    struct math_vec3 *slot2Normals;
    struct math_vec3 *slot3Normals;
    struct math_vec3 *slot4Normals;
    int lightCount;
    int8_t *heights;
    float tileX;
    struct hal_color_rgba *outColors;
    int nodeIndex;
    float heightScale;
    struct hal_color_rgba *baseColors;
    struct tileLight_LightVars *lightList[10];
    float tileZ;

    if ( (tile->flags & 0x20) != 0 )
    {
        /* Composite child: normals / parent colours only. */
        tileLight_BuildTileNormals_4D3101(tile);
    }
    else
    {
        /* Static relight: draw.lod[0] below the lighting LOD state, non-water tiles only. */
        if ( (tile->flags & 0x40) == 0 && tile->draw.lod[0] < (tile->flags & 3) )
        {
            if ( tile->draw.lod[0] <= 2u && (tile->flags & 3) == 3 )
                tileLight_CalcCornerNormals_4D0920(tile, &world_hmap_703FA0);
            if ( tile->draw.lod[0] <= 1u && (tile->flags & 3) == 2 )
                tileLight_CalcMidNormals_4D0EBA(tile, &world_hmap_703FA0);
            if ( !tile->draw.lod[0] )
                tileLight_CalcFullNormals_4D139E(tile, &world_hmap_703FA0);
            tileLight_FinalizeTileLighting_4D1D3B(tile);
            tile->vertexColor[0].a = 1;
        }
        baseColors = tile->vertexColor;
        if ( (tile->flags & 0xC0) != 0 )
            baseColors = worldWater_GetTileVertexColors_4D98ED(tile);
        /* Dynamic lights need the first node after the tile node to be kind 1. */
        nodeIndex = world_MapNode_703F8C[tile->mapNodeIdx].nextIndex;
        if ( nodeIndex != 0xFFFF && world_MapNode_703F8C[nodeIndex].kind == 1 )
        {
            if ( tileLight_DColBufFree_704028 > 0 )
            {
                /* Buffers are taken top-down from this frame's half (25 RGBA each). */
                --tileLight_DColBufFree_704028;
                outColors = &tileLight_DColBufCurrent_704030[25 * tileLight_DColBufFree_704028];
                tile->colors = outColors;
                lightCount = 0;
                /* Contiguous kind-1 nodes only, at most 8 lights. */
                do
                {
                    lightList[lightCount++] = (struct tileLight_LightVars *)world_MapNode_703F8C[nodeIndex].value;
                    nodeIndex = world_MapNode_703F8C[nodeIndex].nextIndex;
                }
                while ( nodeIndex != 0xFFFF && world_MapNode_703F8C[nodeIndex].kind == 1 && lightCount < 8 );
                lightList[lightCount] = NULL;
                heights = tile->heights;
                tileX = (float)tile->tileX;
                tileZ = (float)tile->tileZ;
                heightScale = world_hmap_703FA0.vScale / 256.0f / 2.0f;
                slot0Normals = &tileLight_CNormPool_704024[tile->cnormSlots[0]];
                tileLight_AccumDiffuseRGB_4D3E73(&outColors[0], slot0Normals, lightList, &baseColors[0],
                    tileX + 0.0f, heights[0] * heightScale, tileZ + 0.0f);
                tileLight_AccumDiffuseRGB_4D3E73(&outColors[4], &slot0Normals[1], lightList, &baseColors[4],
                    tileX + 1.0f, heights[4] * heightScale, tileZ + 0.0f);
                tileLight_AccumDiffuseRGB_4D3E73(&outColors[20], &slot0Normals[2], lightList, &baseColors[20],
                    tileX + 0.0f, heights[20] * heightScale, tileZ + 1.0f);
                tileLight_AccumDiffuseRGB_4D3E73(&outColors[24], &slot0Normals[3], lightList, &baseColors[24],
                    tileX + 1.0f, heights[24] * heightScale, tileZ + 1.0f);
                /* lod < 2: the midpoints 2, 10, 12, 14, 22 (block 1). */
                if ( tile->draw.lod[0] < 2u )
                {
                    slot1Normals = &tileLight_CNormPool_704024[tile->cnormSlots[1]];
                    tileLight_AccumDiffuseRGB_4D3E73(&outColors[2], slot1Normals, lightList, &baseColors[2],
                        tileX + 0.5f, heights[2] * heightScale, tileZ + 0.0f);
                    tileLight_AccumDiffuseRGB_4D3E73(&outColors[10], &slot1Normals[1], lightList, &baseColors[10],
                        tileX + 0.0f, heights[10] * heightScale, tileZ + 0.5f);
                    tileLight_AccumDiffuseRGB_4D3E73(&outColors[12], &slot1Normals[2], lightList, &baseColors[12],
                        tileX + 0.5f, heights[12] * heightScale, tileZ + 0.5f);
                    tileLight_AccumDiffuseRGB_4D3E73(&outColors[14], &slot1Normals[3], lightList, &baseColors[14],
                        tileX + 1.0f, heights[14] * heightScale, tileZ + 0.5f);
                    tileLight_AccumDiffuseRGB_4D3E73(&outColors[22], &slot1Normals[4], lightList, &baseColors[22],
                        tileX + 0.5f, heights[22] * heightScale, tileZ + 1.0f);
                    /* lod 0: 5..9 (block 2), 15..19 (block 3), 1, 3, 11, 13, 21 (block 4), 23. */
                    if ( !tile->draw.lod[0] )
                    {
                        slot2Normals = &tileLight_CNormPool_704024[tile->cnormSlots[2]];
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[5], slot2Normals, lightList, &baseColors[5],
                            tileX + 0.0f, heights[5] * heightScale, tileZ + 0.25f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[6], &slot2Normals[1], lightList, &baseColors[6],
                            tileX + 0.25f, heights[6] * heightScale, tileZ + 0.25f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[7], &slot2Normals[2], lightList, &baseColors[7],
                            tileX + 0.5f, heights[7] * heightScale, tileZ + 0.25f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[8], &slot2Normals[3], lightList, &baseColors[8],
                            tileX + 0.75f, heights[8] * heightScale, tileZ + 0.25f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[9], &slot2Normals[4], lightList, &baseColors[9],
                            tileX + 1.0f, heights[9] * heightScale, tileZ + 0.25f);
                        slot3Normals = &tileLight_CNormPool_704024[tile->cnormSlots[3]];
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[15], slot3Normals, lightList, &baseColors[15],
                            tileX + 0.0f, heights[15] * heightScale, tileZ + 0.75f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[16], &slot3Normals[1], lightList, &baseColors[16],
                            tileX + 0.25f, heights[16] * heightScale, tileZ + 0.75f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[17], &slot3Normals[2], lightList, &baseColors[17],
                            tileX + 0.5f, heights[17] * heightScale, tileZ + 0.75f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[18], &slot3Normals[3], lightList, &baseColors[18],
                            tileX + 0.75f, heights[18] * heightScale, tileZ + 0.75f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[19], &slot3Normals[4], lightList, &baseColors[19],
                            tileX + 1.0f, heights[19] * heightScale, tileZ + 0.75f);
                        slot4Normals = &tileLight_CNormPool_704024[tile->cnormSlots[4]];
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[1], slot4Normals, lightList, &baseColors[1],
                            tileX + 0.25f, heights[1] * heightScale, tileZ + 0.0f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[3], &slot4Normals[1], lightList, &baseColors[3],
                            tileX + 0.75f, heights[3] * heightScale, tileZ + 0.0f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[11], &slot4Normals[2], lightList, &baseColors[11],
                            tileX + 0.25f, heights[11] * heightScale, tileZ + 0.5f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[13], &slot4Normals[3], lightList, &baseColors[13],
                            tileX + 0.75f, heights[13] * heightScale, tileZ + 0.5f);
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[21], &slot4Normals[4], lightList, &baseColors[21],
                            tileX + 0.25f, heights[21] * heightScale, tileZ + 1.0f);
                        /* Vertex 23 = (3,4) uses the 5th normal of block 0. */
                        tileLight_AccumDiffuseRGB_4D3E73(&outColors[23], &tileLight_CNormPool_704024[tile->cnormSlots[0] + 4], lightList, &baseColors[23],
                            tileX + 0.75f, heights[23] * heightScale, tileZ + 1.0f);
                    }
                }
            }
            else
            {
                /* Out of dynamic colour buffers this frame: static vertexColor,
                 * water colours dropped. */
                tile->colors = tile->vertexColor;
            }
        }
        else
        {
            /* No dynamic light: the base colours are drawn. */
            tile->colors = baseColors;
        }
    }
}

//----- (004D3E73) --------------------------------------------------------
void __cdecl tileLight_AccumDiffuseRGB_4D3E73(
        struct hal_color_rgba *outRGB,
        struct math_vec3 *normal,
        struct tileLight_LightVars **lightList,
        struct hal_color_rgba *baseColor,
        float worldX,
        float worldY,
        float worldZ)
{
    float clampBLow;
    float clampB;
    float clampGLow;
    float clampG;
    float clampRLow;
    float clampR;
    float g;
    float r;
    float b;
    float dx;
    float distSqX;
    float distSqXY;
    float distSq;
    struct tileLight_LightVars *light;
    float dy;
    float dz;
    float radius;
    float nDotLX;
    float nDotLXY;
    float nDotL;
    float atten;

    r = (float)baseColor->r;
    g = (float)baseColor->g;
    b = (float)baseColor->b;
    while ( 1 )
    {
        light = *lightList++;
        if ( !light )
            break;
        /* Every light is a point light: vector P - L, partial sums rounded to float. */
        dx = worldX - light->light.vec.x;
        nDotLX = normal->x * dx;
        distSqX = dx * dx;
        dy = worldY - light->light.vec.y;
        nDotLXY = normal->y * dy + nDotLX;
        distSqXY = dy * dy + distSqX;
        dz = worldZ - light->light.vec.z;
        nDotL = normal->z * dz + nDotLXY;
        distSq = dz * dz + distSqXY;
        if ( nDotL > 0.01f )
        {
            radius = light->light.radius;
            /* radius * radius is kept at FPU precision, not rounded to float. */
            if ( (double)radius * radius > distSq )
            {
                /* distSq < 1e-4f (or NaN): add the plain colour (avoids 1/sqrt(0)). */
                if ( !(distSq >= 1e-4f) )
                {
                    r = r + light->light.color.r;
                    g = g + light->light.color.g;
                    b = b + light->light.color.b;
                }
                else
                {
                    atten = (float)((1.0 / sqrt(distSq) - 1.0 / (double)radius) * nDotL);
                    r = light->light.color.r * atten + r;
                    g = light->light.color.g * atten + g;
                    b = light->light.color.b * atten + b;
                }
            }
        }
    }
    /* >= 256 -> 255; < 0 or NaN -> 0; truncate; low byte stored. */
    if ( !(r >= 256.0f) )
    {
        if ( !(r >= 0.0f) )
            clampRLow = 0.0f;
        else
            clampRLow = r;
        clampR = clampRLow;
    }
    else
    {
        clampR = 255.0f;
    }
    outRGB->r = (uint8_t)(int32_t)clampR;
    if ( !(g >= 256.0f) )
    {
        if ( !(g >= 0.0f) )
            clampGLow = 0.0f;
        else
            clampGLow = g;
        clampG = clampGLow;
    }
    else
    {
        clampG = 255.0f;
    }
    outRGB->g = (uint8_t)(int32_t)clampG;
    if ( !(b >= 256.0f) )
    {
        if ( !(b >= 0.0f) )
            clampBLow = 0.0f;
        else
            clampBLow = b;
        clampB = clampBLow;
    }
    else
    {
        clampB = 255.0f;
    }
    outRGB->b = (uint8_t)(int32_t)clampB;
}
